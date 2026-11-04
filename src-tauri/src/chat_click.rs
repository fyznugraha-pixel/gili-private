use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::fs;
use std::path::PathBuf;
use std::sync::Mutex;
use std::time::{Instant, SystemTime, UNIX_EPOCH};
use tauri::{AppHandle, Manager};

#[cfg(target_os = "windows")]
use std::os::windows::ffi::OsStrExt;
#[cfg(target_os = "windows")]
use windows::core::PCWSTR;
#[cfg(target_os = "windows")]
use windows::Win32::Foundation::HWND;
#[cfg(target_os = "windows")]
use windows::Win32::UI::Shell::ShellExecuteW;
#[cfg(target_os = "windows")]
use windows::Win32::UI::WindowsAndMessaging::SW_SHOW;
#[cfg(target_os = "windows")]
use winreg::enums::*;
#[cfg(target_os = "windows")]
use winreg::RegKey;

pub mod quick_switcher;
pub mod uia;

static CONFIG_LOCK: Mutex<()> = Mutex::new(());
static RECENT_CLICK_TIMINGS: Mutex<Vec<ClickTimingReport>> = Mutex::new(Vec::new());

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct StageTimingRecord {
    pub stage: String,
    pub duration_ms: u64,
    pub success: bool,
    pub detail: Option<String>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ClickTimingReport {
    pub timestamp_ms: u64,
    pub app_id: String,
    pub strategy_used: Option<ClickStrategy>,
    pub cache_hit: bool,
    pub banner_enabled: bool,
    pub total_ms: u64,
    pub stages: Vec<StageTimingRecord>,
}

fn record_click_timing(report: ClickTimingReport) {
    if let Ok(mut list) = RECENT_CLICK_TIMINGS.lock() {
        list.insert(0, report);
        if list.len() > 25 {
            list.truncate(25);
        }
    }
}

/// Called by the notification listener in `lib.rs` immediately when a notification arrives.
/// If it belongs to a supported chat app and toast banners are active, pre-caches the
/// active toast `IUIAutomationElement` + `InvokePattern` on the background UIA worker thread.
pub fn on_notification_received(app_name: &str, aumid: &str, title: &str, body: &str) {
    if is_browser_notification(aumid, app_name, body) {
        return;
    }
    let Some(adapter) = match_chat_adapter(aumid, app_name, body) else {
        return;
    };
    if !is_app_toast_banner_enabled(aumid) {
        return;
    }
    let parsed = adapter.parse(title, body);
    let body_snippet = uia::extract_body_snippet(body);
    uia::prefetch_active_toast(parsed.sender, title.to_string(), body_snippet);
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum HandleType {
    Phone,
    Username,
    Id,
    Email,
    None,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
pub enum ClickStrategy {
    #[serde(rename = "active_toast", alias = "original_toast")]
    ActiveToast,
    #[serde(rename = "notification_center")]
    NotificationCenter,
    #[serde(rename = "in_app_search", alias = "quick_switcher")]
    InAppSearch,
    #[serde(rename = "activate_app")]
    ActivateApp,
    #[serde(rename = "deep_link")]
    DeepLink,
}

impl Default for ClickStrategy {
    fn default() -> Self {
        ClickStrategy::ActivateApp
    }
}

pub fn default_strategy_order() -> Vec<ClickStrategy> {
    vec![
        ClickStrategy::ActiveToast,
        ClickStrategy::NotificationCenter,
        ClickStrategy::InAppSearch,
        ClickStrategy::ActivateApp,
    ]
}

#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct ParsedChatNotif {
    pub sender: String,
    pub is_group: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ChatContactEntry {
    pub app_id: String,
    pub normalized_name: String,
    pub display_name: String,
    pub handle: String,
    pub updated_at: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ChatClickConfig {
    pub adapters_enabled: HashMap<String, bool>,
    pub strategy_order: Vec<ClickStrategy>,
    #[serde(default)]
    pub contacts: Vec<ChatContactEntry>,
}

impl Default for ChatClickConfig {
    fn default() -> Self {
        let mut adapters_enabled = HashMap::new();
        adapters_enabled.insert("whatsapp".to_string(), true);
        adapters_enabled.insert("telegram".to_string(), true);
        adapters_enabled.insert("discord".to_string(), true);
        adapters_enabled.insert("slack".to_string(), true);

        Self {
            adapters_enabled,
            strategy_order: default_strategy_order(),
            contacts: Vec::new(),
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ChatAdapterMeta {
    pub id: String,
    pub display_name: String,
    pub handle_type: HandleType,
    pub enabled: bool,
    pub aumid_patterns: Vec<String>,
    pub process_patterns: Vec<String>,
    pub protocol_scheme: Option<String>,
    pub protocol_registered: bool,
    pub supports_quick_switcher: bool,
    pub quick_switcher_label: Option<String>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ChatClickSettingsPayload {
    pub adapters: Vec<ChatAdapterMeta>,
    pub strategy_order: Vec<ClickStrategy>,
    pub contacts: Vec<ChatContactEntry>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ChatClickResponse {
    /// Always "opened" in the zero-input flow (never prompts the user)
    pub status: String,
    pub strategy_used: Option<ClickStrategy>,
    pub app_id: Option<String>,
    pub app_display_name: Option<String>,
    pub sender: Option<String>,
    pub normalized_sender: Option<String>,
    pub handle_type: Option<HandleType>,
    pub is_group: bool,
    pub message: Option<String>,
    pub timings: Option<ClickTimingReport>,
}

// ============================================================================
// Adapter Trait & Built-in Adapters
// ============================================================================

pub trait ChatAdapter: Send + Sync {
    fn id(&self) -> &'static str;
    fn display_name(&self) -> &'static str;
    fn aumid_patterns(&self) -> &'static [&'static str];
    fn process_patterns(&self) -> &'static [&'static str];
    fn window_title_keywords(&self) -> &'static [&'static str];
    fn handle_type(&self) -> HandleType;
    fn strategies(&self) -> Vec<ClickStrategy> {
        default_strategy_order()
    }
    fn protocol_scheme(&self) -> Option<&'static str>;
    fn build_deep_link(&self, handle: &str, is_group: bool) -> Option<String>;
    /// Returns `(virtual_key, press_down_before_enter, shortcut_label)`
    fn quick_switcher_shortcut(&self) -> Option<(u16, bool, &'static str)>;
    fn parse(&self, title: &str, body: &str) -> ParsedChatNotif;

    fn matches(&self, aumid: &str, app_name: &str) -> bool {
        let aumid_low = aumid.to_lowercase();
        let name_low = app_name.to_lowercase();

        for pat in self.aumid_patterns() {
            if aumid_low.contains(pat) || name_low.contains(pat) {
                return true;
            }
        }
        for pat in self.process_patterns() {
            if aumid_low.contains(pat) || name_low.contains(pat) {
                return true;
            }
        }
        false
    }
}

pub struct WhatsAppAdapter;
pub struct TelegramAdapter;
pub struct DiscordAdapter;
pub struct SlackAdapter;

impl ChatAdapter for WhatsAppAdapter {
    fn id(&self) -> &'static str {
        "whatsapp"
    }

    fn display_name(&self) -> &'static str {
        "WhatsApp"
    }

    fn aumid_patterns(&self) -> &'static [&'static str] {
        &[
            "5319275a.whatsappdesktop",
            "whatsappdesktop",
            "whatsapp",
        ]
    }

    fn process_patterns(&self) -> &'static [&'static str] {
        &["whatsapp.root", "whatsapp"]
    }

    fn window_title_keywords(&self) -> &'static [&'static str] {
        &["whatsapp"]
    }

    fn handle_type(&self) -> HandleType {
        HandleType::Phone
    }

    fn protocol_scheme(&self) -> Option<&'static str> {
        Some("whatsapp")
    }

    fn build_deep_link(&self, handle: &str, is_group: bool) -> Option<String> {
        if is_group {
            return None;
        }
        let clean = normalize_phone_number(handle)?;
        Some(format!("whatsapp://send?phone={}", clean))
    }

    fn quick_switcher_shortcut(&self) -> Option<(u16, bool, &'static str)> {
        Some((0x46, true, "Ctrl+F"))
    }

    fn parse(&self, title: &str, body: &str) -> ParsedChatNotif {
        parse_whatsapp_notification(title, body)
    }
}

impl ChatAdapter for TelegramAdapter {
    fn id(&self) -> &'static str {
        "telegram"
    }

    fn display_name(&self) -> &'static str {
        "Telegram"
    }

    fn aumid_patterns(&self) -> &'static [&'static str] {
        &[
            "telegram.telegramdesktop",
            "a278ab0d.telegrammessenger",
            "telegram",
        ]
    }

    fn process_patterns(&self) -> &'static [&'static str] {
        &["telegram"]
    }

    fn window_title_keywords(&self) -> &'static [&'static str] {
        &["telegram"]
    }

    fn handle_type(&self) -> HandleType {
        HandleType::Username
    }

    fn protocol_scheme(&self) -> Option<&'static str> {
        Some("tg")
    }

    fn build_deep_link(&self, handle: &str, is_group: bool) -> Option<String> {
        if is_group {
            return None;
        }
        let trimmed = handle.trim();
        if trimmed.is_empty() {
            return None;
        }
        if let Some(phone) = normalize_phone_number(trimmed) {
            return Some(format!("tg://resolve?phone={}", phone));
        }
        let username = normalize_username_handle(trimmed)?;
        Some(format!("tg://resolve?domain={}", username))
    }

    fn quick_switcher_shortcut(&self) -> Option<(u16, bool, &'static str)> {
        Some((0x4B, false, "Ctrl+K"))
    }

    fn parse(&self, title: &str, body: &str) -> ParsedChatNotif {
        parse_generic_chat_notification(title, body, "Telegram")
    }
}

impl ChatAdapter for DiscordAdapter {
    fn id(&self) -> &'static str {
        "discord"
    }

    fn display_name(&self) -> &'static str {
        "Discord"
    }

    fn aumid_patterns(&self) -> &'static [&'static str] {
        &["com.squirrel.discord.discord", "discord"]
    }

    fn process_patterns(&self) -> &'static [&'static str] {
        &["discord"]
    }

    fn window_title_keywords(&self) -> &'static [&'static str] {
        &["discord"]
    }

    fn handle_type(&self) -> HandleType {
        HandleType::None
    }

    fn protocol_scheme(&self) -> Option<&'static str> {
        Some("discord")
    }

    fn build_deep_link(&self, _handle: &str, _is_group: bool) -> Option<String> {
        None
    }

    fn quick_switcher_shortcut(&self) -> Option<(u16, bool, &'static str)> {
        Some((0x4B, false, "Ctrl+K"))
    }

    fn parse(&self, title: &str, body: &str) -> ParsedChatNotif {
        parse_discord_notification(title, body)
    }
}

impl ChatAdapter for SlackAdapter {
    fn id(&self) -> &'static str {
        "slack"
    }

    fn display_name(&self) -> &'static str {
        "Slack"
    }

    fn aumid_patterns(&self) -> &'static [&'static str] {
        &["com.squirrel.slack.slack", "91750d7e.slack", "slack"]
    }

    fn process_patterns(&self) -> &'static [&'static str] {
        &["slack"]
    }

    fn window_title_keywords(&self) -> &'static [&'static str] {
        &["slack"]
    }

    fn handle_type(&self) -> HandleType {
        HandleType::None
    }

    fn protocol_scheme(&self) -> Option<&'static str> {
        Some("slack")
    }

    fn build_deep_link(&self, _handle: &str, _is_group: bool) -> Option<String> {
        None
    }

    fn quick_switcher_shortcut(&self) -> Option<(u16, bool, &'static str)> {
        Some((0x4B, false, "Ctrl+K"))
    }

    fn parse(&self, title: &str, body: &str) -> ParsedChatNotif {
        parse_slack_notification(title, body)
    }
}

pub fn builtin_adapters() -> Vec<Box<dyn ChatAdapter>> {
    vec![
        Box::new(WhatsAppAdapter),
        Box::new(TelegramAdapter),
        Box::new(DiscordAdapter),
        Box::new(SlackAdapter),
    ]
}

pub fn find_adapter_by_id(app_id: &str) -> Option<Box<dyn ChatAdapter>> {
    let target = app_id.trim().to_lowercase();
    builtin_adapters().into_iter().find(|a| a.id() == target)
}

pub fn is_browser_notification(aumid: &str, app_name: &str, body: &str) -> bool {
    let a = aumid.to_lowercase();
    let n = app_name.to_lowercase();
    let browser_tokens = [
        "chrome",
        "msedge",
        "microsoft.microsoftedge",
        "edge",
        "brave",
        "firefox",
        "mozilla",
        "vivaldi",
        "opera",
        "arc",
        "zen",
    ];

    if browser_tokens.iter().any(|tok| {
        a.contains(tok)
            || n == *tok
            || n.contains("google chrome")
            || n.contains("microsoft edge")
    }) {
        return true;
    }

    let first_line = body.lines().next().unwrap_or("").trim().to_lowercase();
    if first_line.starts_with("web.whatsapp.com")
        || first_line.starts_with("web.telegram.org")
        || first_line.starts_with("discord.com")
        || first_line.starts_with("app.slack.com")
    {
        return true;
    }

    false
}

pub fn match_chat_adapter(
    aumid: &str,
    app_name: &str,
    body: &str,
) -> Option<Box<dyn ChatAdapter>> {
    if is_browser_notification(aumid, app_name, body) {
        return None;
    }
    builtin_adapters()
        .into_iter()
        .find(|adapter| adapter.matches(aumid, app_name))
}

// ============================================================================
// Notification Parsing & Normalization
// ============================================================================

pub(crate) fn strip_invisible_marks(s: &str) -> String {
    s.chars()
        .filter(|&c| {
            !matches!(
                c,
                '\u{200B}'..='\u{200F}'
                    | '\u{202A}'..='\u{202E}'
                    | '\u{2060}'..='\u{2069}'
                    | '\u{FE00}'..='\u{FE0F}'
                    | '\u{FEFF}'
            )
        })
        .collect()
}

fn is_emoji_char(c: char) -> bool {
    let u = c as u32;
    matches!(
        u,
        0x1F000..=0x1FAFF
            | 0x2600..=0x27BF
            | 0x2300..=0x23FF
            | 0x2B50..=0x2B55
            | 0xFE00..=0xFE0F
    )
}

pub fn normalize_contact_name(raw: &str) -> String {
    let cleaned: String = strip_invisible_marks(raw)
        .chars()
        .filter(|&c| !is_emoji_char(c))
        .collect();

    cleaned
        .to_lowercase()
        .split_whitespace()
        .collect::<Vec<_>>()
        .join(" ")
}

pub fn normalize_phone_number(raw: &str) -> Option<String> {
    let stripped: String = strip_invisible_marks(raw)
        .chars()
        .filter(|&c| !matches!(c, '+' | ' ' | '-' | '(' | ')' | '.' | '\t' | '\r' | '\n'))
        .collect();

    if stripped.is_empty() || !stripped.chars().all(|c| c.is_ascii_digit()) {
        return None;
    }

    let normalized = if let Some(rest) = stripped.strip_prefix("00") {
        rest.to_string()
    } else if let Some(rest) = stripped.strip_prefix('0') {
        format!("62{}", rest)
    } else {
        stripped
    };

    if normalized.len() < 8 || normalized.len() > 16 {
        return None;
    }

    Some(normalized)
}

pub fn normalize_username_handle(raw: &str) -> Option<String> {
    let trimmed = strip_invisible_marks(raw).trim().to_string();
    let without_at = trimmed.strip_prefix('@').unwrap_or(&trimmed).trim();
    if without_at.len() < 3 || without_at.len() > 64 {
        return None;
    }
    if !without_at
        .chars()
        .all(|c| c.is_ascii_alphanumeric() || c == '_' || c == '.')
    {
        return None;
    }
    Some(without_at.to_lowercase())
}

pub fn normalize_handle_for_type(raw: &str, handle_type: HandleType) -> Result<String, String> {
    match handle_type {
        HandleType::Phone => normalize_phone_number(raw)
            .ok_or_else(|| "Nomor telepon tidak valid (gunakan angka, minimal 8 digit)".to_string()),
        HandleType::Username => {
            if let Some(phone) = normalize_phone_number(raw) {
                return Ok(phone);
            }
            normalize_username_handle(raw).ok_or_else(|| {
                "Username atau nomor tidak valid (minimal 3 karakter huruf/angka/_)".to_string()
            })
        }
        HandleType::Id | HandleType::Email => {
            let clean = strip_invisible_marks(raw).trim().to_string();
            if clean.len() < 2 {
                Err("Handle terlalu pendek".to_string())
            } else {
                Ok(clean)
            }
        }
        HandleType::None => Err("Adapter ini tidak membutuhkan handle".to_string()),
    }
}

pub fn parse_whatsapp_notification(title: &str, body: &str) -> ParsedChatNotif {
    let clean_title = strip_invisible_marks(title).trim().to_string();
    let first_body_line = strip_invisible_marks(body.lines().next().unwrap_or(""))
        .trim()
        .to_string();

    if let Some((_sender_part, group_part)) = clean_title.split_once(" @ ") {
        let group_name = group_part.trim();
        if !group_name.is_empty() {
            return ParsedChatNotif {
                sender: group_name.to_string(),
                is_group: true,
            };
        }
    }

    if let Some((group_part, sender_part)) = clean_title.split_once(": ") {
        let g = group_part.trim();
        let s = sender_part.trim();
        if !g.is_empty() && !s.is_empty() {
            return ParsedChatNotif {
                sender: g.to_string(),
                is_group: true,
            };
        }
    }

    if let Some((prefix, _msg)) = first_body_line.split_once(": ") {
        let p = prefix.trim();
        let looks_like_url = p.ends_with("http") || p.ends_with("https") || p.contains('/');
        let is_system_label = matches!(
            p.to_lowercase().as_str(),
            "balas" | "reply" | "pesan" | "message" | "anda" | "you" | "draft"
        );
        if !p.is_empty()
            && p.len() <= 40
            && !looks_like_url
            && !is_system_label
            && !clean_title.is_empty()
            && p.to_lowercase() != clean_title.to_lowercase()
        {
            return ParsedChatNotif {
                sender: clean_title,
                is_group: true,
            };
        }
    }

    ParsedChatNotif {
        sender: if clean_title.is_empty() {
            "WhatsApp".to_string()
        } else {
            clean_title
        },
        is_group: false,
    }
}

pub fn parse_discord_notification(title: &str, body: &str) -> ParsedChatNotif {
    let clean_title = strip_invisible_marks(title).trim().to_string();
    if clean_title.starts_with('#') || clean_title.contains(" (#") {
        let channel = if let Some(idx) = clean_title.find(" (#") {
            let after = &clean_title[idx + 2..];
            after
                .split(|c| c == ',' || c == ')')
                .next()
                .unwrap_or(&clean_title)
                .trim()
                .to_string()
        } else {
            clean_title
                .split_whitespace()
                .next()
                .unwrap_or(&clean_title)
                .to_string()
        };
        return ParsedChatNotif {
            sender: channel,
            is_group: true,
        };
    }

    parse_generic_chat_notification(&clean_title, body, "Discord")
}

pub fn parse_slack_notification(title: &str, body: &str) -> ParsedChatNotif {
    let clean_title = strip_invisible_marks(title).trim().to_string();
    if let Some(hash_idx) = clean_title.find('#') {
        let channel_part = clean_title[hash_idx..]
            .split_whitespace()
            .next()
            .unwrap_or(&clean_title[hash_idx..])
            .trim_end_matches(|c: char| c == ')' || c == ',' || c == ':')
            .to_string();
        if channel_part.len() > 1 {
            return ParsedChatNotif {
                sender: channel_part,
                is_group: true,
            };
        }
    }

    parse_generic_chat_notification(&clean_title, body, "Slack")
}

pub fn parse_generic_chat_notification(title: &str, body: &str, fallback: &str) -> ParsedChatNotif {
    let clean_title = strip_invisible_marks(title).trim().to_string();
    let first_body_line = strip_invisible_marks(body.lines().next().unwrap_or(""))
        .trim()
        .to_string();

    if let Some((_sender, group)) = clean_title.split_once(" @ ") {
        let g = group.trim();
        if !g.is_empty() {
            return ParsedChatNotif {
                sender: g.to_string(),
                is_group: true,
            };
        }
    }

    if let Some((prefix, _rest)) = first_body_line.split_once(": ") {
        let p = prefix.trim();
        if !p.is_empty()
            && p.len() <= 36
            && !p.contains('/')
            && !clean_title.is_empty()
            && p.to_lowercase() != clean_title.to_lowercase()
        {
            return ParsedChatNotif {
                sender: clean_title,
                is_group: true,
            };
        }
    }

    ParsedChatNotif {
        sender: if clean_title.is_empty() {
            fallback.to_string()
        } else {
            clean_title
        },
        is_group: false,
    }
}

// ============================================================================
// Strategy Selection Logic (Zero-Input 4-Strategy Plan)
// ============================================================================

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum StrategyPlanStep {
    TryActiveToast,
    TryNotificationCenter,
    TryInAppSearch {
        query: String,
        vk_key: u16,
        down_before_enter: bool,
    },
    ActivateAppOnly,
    OpenDeepLink(String),
}

/// Builds the ordered execution plan for a notification click.
/// Zero-input guarantee: never prompts the user for a phone number or username.
pub fn build_execution_plan(
    adapter: &dyn ChatAdapter,
    parsed: &ParsedChatNotif,
    config: &ChatClickConfig,
    toast_banner_enabled: bool,
) -> Vec<StrategyPlanStep> {
    let app_id = adapter.id();
    let adapter_enabled = config.adapters_enabled.get(app_id).copied().unwrap_or(true);
    if !adapter_enabled {
        return vec![StrategyPlanStep::ActivateAppOnly];
    }

    let order = if config.strategy_order.is_empty() {
        default_strategy_order()
    } else {
        config.strategy_order.clone()
    };

    let mut steps = Vec::new();

    for strat in order {
        match strat {
            ClickStrategy::ActiveToast => {
                if toast_banner_enabled {
                    steps.push(StrategyPlanStep::TryActiveToast);
                }
            }
            ClickStrategy::NotificationCenter => {
                steps.push(StrategyPlanStep::TryNotificationCenter);
            }
            ClickStrategy::InAppSearch => {
                if let Some((vk_key, down_before_enter, _label)) = adapter.quick_switcher_shortcut()
                {
                    if !parsed.sender.trim().is_empty() {
                        steps.push(StrategyPlanStep::TryInAppSearch {
                            query: parsed.sender.clone(),
                            vk_key,
                            down_before_enter,
                        });
                    }
                }
            }
            ClickStrategy::ActivateApp => {
                steps.push(StrategyPlanStep::ActivateAppOnly);
            }
            ClickStrategy::DeepLink => {
                // Optional hidden contact table: only used if explicitly present in strategy_order
                // AND contact is already mapped. Never prompts the user.
                if !parsed.is_group && adapter.handle_type() != HandleType::None {
                    let normalized_sender = normalize_contact_name(&parsed.sender);
                    if let Some(entry) = config
                        .contacts
                        .iter()
                        .find(|c| c.app_id == app_id && c.normalized_name == normalized_sender)
                    {
                        if let Some(uri) = adapter.build_deep_link(&entry.handle, parsed.is_group) {
                            steps.push(StrategyPlanStep::OpenDeepLink(uri));
                        }
                    }
                }
            }
        }
    }

    if !steps
        .iter()
        .any(|s| matches!(s, StrategyPlanStep::ActivateAppOnly))
    {
        steps.push(StrategyPlanStep::ActivateAppOnly);
    }

    steps
}

// ============================================================================
// Persistence (App Data JSON Store)
// ============================================================================

fn config_file_path(app: &AppHandle) -> Result<PathBuf, String> {
    let dir = app
        .path()
        .app_data_dir()
        .map_err(|e| format!("Failed to resolve app_data_dir: {}", e))?;
    if !dir.exists() {
        let _ = fs::create_dir_all(&dir);
    }
    Ok(dir.join("chat_click_config.json"))
}

pub fn load_config(app: &AppHandle) -> ChatClickConfig {
    let _guard = CONFIG_LOCK.lock().ok();
    let Ok(path) = config_file_path(app) else {
        return ChatClickConfig::default();
    };
    let Ok(raw) = fs::read_to_string(&path) else {
        return ChatClickConfig::default();
    };
    let mut cfg: ChatClickConfig = serde_json::from_str(&raw).unwrap_or_default();
    for adapter in builtin_adapters() {
        cfg.adapters_enabled
            .entry(adapter.id().to_string())
            .or_insert(true);
    }
    // Migrate legacy v1 strategy_order (which lacked NotificationCenter or included DeepLink)
    // to the zero-input 4-strategy order.
    cfg.strategy_order
        .retain(|s| *s != ClickStrategy::DeepLink);
    if cfg.strategy_order.is_empty()
        || !cfg
            .strategy_order
            .contains(&ClickStrategy::NotificationCenter)
    {
        cfg.strategy_order = default_strategy_order();
    }
    cfg
}

pub fn save_config(app: &AppHandle, config: &ChatClickConfig) -> Result<(), String> {
    let _guard = CONFIG_LOCK
        .lock()
        .map_err(|_| "Config lock poisoned".to_string())?;
    let path = config_file_path(app)?;
    let json = serde_json::to_string_pretty(config)
        .map_err(|e| format!("Failed to serialize chat_click_config: {}", e))?;
    fs::write(path, json).map_err(|e| format!("Failed to write chat_click_config: {}", e))
}

fn current_unix_seconds() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0)
}

fn current_unix_millis() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_millis() as u64)
        .unwrap_or(0)
}

// ============================================================================
// Windows Platform Helpers
// ============================================================================

#[cfg(target_os = "windows")]
pub fn is_protocol_registered(scheme: Option<&str>) -> bool {
    let Some(scheme_str) = scheme else {
        return false;
    };
    let hkcr = RegKey::predef(HKEY_CLASSES_ROOT);
    if let Ok(key) = hkcr.open_subkey(scheme_str) {
        if key.get_value::<String, _>("URL Protocol").is_ok() {
            return true;
        }
        if key.open_subkey("shell\\open\\command").is_ok() {
            return true;
        }
    }
    false
}

#[cfg(not(target_os = "windows"))]
pub fn is_protocol_registered(_scheme: Option<&str>) -> bool {
    false
}

#[cfg(target_os = "windows")]
pub fn is_app_toast_banner_enabled(aumid: &str) -> bool {
    if crate::toast_banners::get_windows_banners_hidden() {
        return false;
    }
    let trimmed = aumid.trim();
    if trimmed.is_empty() {
        return true;
    }
    let hkcu = RegKey::predef(HKEY_CURRENT_USER);
    let path = format!(
        "Software\\Microsoft\\Windows\\CurrentVersion\\Notifications\\Settings\\{}",
        trimmed
    );
    if let Ok(key) = hkcu.open_subkey(&path) {
        if let Ok(val) = key.get_value::<u32, _>("ShowBanner") {
            return val != 0;
        }
    }
    true
}

#[cfg(not(target_os = "windows"))]
pub fn is_app_toast_banner_enabled(_aumid: &str) -> bool {
    false
}

#[cfg(target_os = "windows")]
fn open_deep_link_uri(uri: &str) -> bool {
    let verb: Vec<u16> = std::ffi::OsStr::new("open")
        .encode_wide()
        .chain(std::iter::once(0))
        .collect();
    let file: Vec<u16> = std::ffi::OsStr::new(uri)
        .encode_wide()
        .chain(std::iter::once(0))
        .collect();

    unsafe {
        let res = ShellExecuteW(
            HWND::default(),
            PCWSTR(verb.as_ptr()),
            PCWSTR(file.as_ptr()),
            PCWSTR::null(),
            PCWSTR::null(),
            SW_SHOW,
        );
        (res.0 as isize) > 32
    }
}

#[cfg(not(target_os = "windows"))]
fn open_deep_link_uri(_uri: &str) -> bool {
    false
}

// ============================================================================
// Tauri Commands
// ============================================================================

#[tauri::command]
pub fn handle_chat_notification_click(
    app: AppHandle,
    app_name: String,
    aumid: Option<String>,
    title: String,
    body: Option<String>,
    _skip_handle_prompt: Option<bool>,
) -> Result<ChatClickResponse, String> {
    let click_start = Instant::now();
    let timestamp_ms = current_unix_millis();
    let aumid_str = aumid.unwrap_or_default();
    let body_str = body.unwrap_or_default();

    // Browser / PWA notifications: only activate the browser window, never target tabs or send shortcuts.
    if is_browser_notification(&aumid_str, &app_name, &body_str) {
        let stage_start = Instant::now();
        let _ = quick_switcher::execute_activate_app_fallback(&app_name, &aumid_str);
        let elapsed = stage_start.elapsed().as_millis() as u64;
        let report = ClickTimingReport {
            timestamp_ms,
            app_id: "browser".to_string(),
            strategy_used: Some(ClickStrategy::ActivateApp),
            cache_hit: false,
            banner_enabled: false,
            total_ms: click_start.elapsed().as_millis() as u64,
            stages: vec![StageTimingRecord {
                stage: "activate_app".to_string(),
                duration_ms: elapsed,
                success: true,
                detail: Some("browser_window_only".to_string()),
            }],
        };
        record_click_timing(report.clone());
        return Ok(ChatClickResponse {
            status: "opened".to_string(),
            strategy_used: Some(ClickStrategy::ActivateApp),
            app_id: None,
            app_display_name: Some(app_name),
            sender: None,
            normalized_sender: None,
            handle_type: None,
            is_group: false,
            message: None,
            timings: Some(report),
        });
    }

    let Some(adapter) = match_chat_adapter(&aumid_str, &app_name, &body_str) else {
        let stage_start = Instant::now();
        let _ = quick_switcher::execute_activate_app_fallback(&app_name, &aumid_str);
        let elapsed = stage_start.elapsed().as_millis() as u64;
        let report = ClickTimingReport {
            timestamp_ms,
            app_id: "generic".to_string(),
            strategy_used: Some(ClickStrategy::ActivateApp),
            cache_hit: false,
            banner_enabled: false,
            total_ms: click_start.elapsed().as_millis() as u64,
            stages: vec![StageTimingRecord {
                stage: "activate_app".to_string(),
                duration_ms: elapsed,
                success: true,
                detail: Some("non_chat_app".to_string()),
            }],
        };
        record_click_timing(report.clone());
        return Ok(ChatClickResponse {
            status: "opened".to_string(),
            strategy_used: Some(ClickStrategy::ActivateApp),
            app_id: None,
            app_display_name: Some(app_name),
            sender: None,
            normalized_sender: None,
            handle_type: None,
            is_group: false,
            message: None,
            timings: Some(report),
        });
    };

    // Process message body strictly in memory for parsing and UIA text snippet matching, then drop it.
    let parsed = adapter.parse(&title, &body_str);
    let body_snippet = uia::extract_body_snippet(&body_str);
    drop(body_str);

    let config = load_config(&app);
    let banner_enabled = is_app_toast_banner_enabled(&aumid_str);
    let plan = build_execution_plan(adapter.as_ref(), &parsed, &config, banner_enabled);

    let mut stages: Vec<StageTimingRecord> = Vec::new();
    let mut cache_hit = false;

    for step in plan {
        match step {
            StrategyPlanStep::TryActiveToast => {
                let outcome =
                    uia::try_invoke_active_toast_detailed(&parsed.sender, &title, &body_snippet);
                cache_hit = outcome.cache_hit;
                stages.push(StageTimingRecord {
                    stage: "active_toast".to_string(),
                    duration_ms: outcome.duration_ms,
                    success: outcome.invoked,
                    detail: Some(outcome.detail),
                });
                if outcome.invoked {
                    let report = ClickTimingReport {
                        timestamp_ms,
                        app_id: adapter.id().to_string(),
                        strategy_used: Some(ClickStrategy::ActiveToast),
                        cache_hit,
                        banner_enabled,
                        total_ms: click_start.elapsed().as_millis() as u64,
                        stages,
                    };
                    record_click_timing(report.clone());
                    return Ok(ChatClickResponse {
                        status: "opened".to_string(),
                        strategy_used: Some(ClickStrategy::ActiveToast),
                        app_id: Some(adapter.id().to_string()),
                        app_display_name: Some(adapter.display_name().to_string()),
                        sender: Some(parsed.sender.clone()),
                        normalized_sender: Some(normalize_contact_name(&parsed.sender)),
                        handle_type: Some(adapter.handle_type()),
                        is_group: parsed.is_group,
                        message: None,
                        timings: Some(report),
                    });
                }
            }
            StrategyPlanStep::TryNotificationCenter => {
                let stage_start = Instant::now();
                let ok =
                    uia::try_invoke_notification_center(&parsed.sender, &title, &body_snippet);
                let elapsed = stage_start.elapsed().as_millis() as u64;
                stages.push(StageTimingRecord {
                    stage: "notification_center".to_string(),
                    duration_ms: elapsed,
                    success: ok,
                    detail: Some(if ok {
                        "win_n_invoked".to_string()
                    } else {
                        "win_n_not_found_or_timeout".to_string()
                    }),
                });
                if ok {
                    let report = ClickTimingReport {
                        timestamp_ms,
                        app_id: adapter.id().to_string(),
                        strategy_used: Some(ClickStrategy::NotificationCenter),
                        cache_hit,
                        banner_enabled,
                        total_ms: click_start.elapsed().as_millis() as u64,
                        stages,
                    };
                    record_click_timing(report.clone());
                    return Ok(ChatClickResponse {
                        status: "opened".to_string(),
                        strategy_used: Some(ClickStrategy::NotificationCenter),
                        app_id: Some(adapter.id().to_string()),
                        app_display_name: Some(adapter.display_name().to_string()),
                        sender: Some(parsed.sender.clone()),
                        normalized_sender: Some(normalize_contact_name(&parsed.sender)),
                        handle_type: Some(adapter.handle_type()),
                        is_group: parsed.is_group,
                        message: None,
                        timings: Some(report),
                    });
                }
            }
            StrategyPlanStep::TryInAppSearch {
                query,
                vk_key,
                down_before_enter,
            } => {
                let stage_start = Instant::now();
                let ok = quick_switcher::try_in_app_search(
                    adapter.as_ref(),
                    &aumid_str,
                    adapter.display_name(),
                    &query,
                    vk_key,
                    down_before_enter,
                );
                let elapsed = stage_start.elapsed().as_millis() as u64;
                stages.push(StageTimingRecord {
                    stage: "in_app_search".to_string(),
                    duration_ms: elapsed,
                    success: ok,
                    detail: None,
                });
                if ok {
                    let report = ClickTimingReport {
                        timestamp_ms,
                        app_id: adapter.id().to_string(),
                        strategy_used: Some(ClickStrategy::InAppSearch),
                        cache_hit,
                        banner_enabled,
                        total_ms: click_start.elapsed().as_millis() as u64,
                        stages,
                    };
                    record_click_timing(report.clone());
                    return Ok(ChatClickResponse {
                        status: "opened".to_string(),
                        strategy_used: Some(ClickStrategy::InAppSearch),
                        app_id: Some(adapter.id().to_string()),
                        app_display_name: Some(adapter.display_name().to_string()),
                        sender: Some(parsed.sender.clone()),
                        normalized_sender: Some(normalize_contact_name(&parsed.sender)),
                        handle_type: Some(adapter.handle_type()),
                        is_group: parsed.is_group,
                        message: None,
                        timings: Some(report),
                    });
                }
            }
            StrategyPlanStep::OpenDeepLink(uri) => {
                let stage_start = Instant::now();
                let ok = open_deep_link_uri(&uri);
                let elapsed = stage_start.elapsed().as_millis() as u64;
                stages.push(StageTimingRecord {
                    stage: "deep_link".to_string(),
                    duration_ms: elapsed,
                    success: ok,
                    detail: None,
                });
                if ok {
                    let report = ClickTimingReport {
                        timestamp_ms,
                        app_id: adapter.id().to_string(),
                        strategy_used: Some(ClickStrategy::DeepLink),
                        cache_hit,
                        banner_enabled,
                        total_ms: click_start.elapsed().as_millis() as u64,
                        stages,
                    };
                    record_click_timing(report.clone());
                    return Ok(ChatClickResponse {
                        status: "opened".to_string(),
                        strategy_used: Some(ClickStrategy::DeepLink),
                        app_id: Some(adapter.id().to_string()),
                        app_display_name: Some(adapter.display_name().to_string()),
                        sender: Some(parsed.sender.clone()),
                        normalized_sender: Some(normalize_contact_name(&parsed.sender)),
                        handle_type: Some(adapter.handle_type()),
                        is_group: parsed.is_group,
                        message: None,
                        timings: Some(report),
                    });
                }
            }
            StrategyPlanStep::ActivateAppOnly => {
                let stage_start = Instant::now();
                let target_name = if app_name.trim().is_empty() {
                    adapter.display_name()
                } else {
                    app_name.as_str()
                };
                let ok = quick_switcher::execute_activate_app_fallback(target_name, &aumid_str);
                let elapsed = stage_start.elapsed().as_millis() as u64;
                stages.push(StageTimingRecord {
                    stage: "activate_app".to_string(),
                    duration_ms: elapsed,
                    success: ok,
                    detail: None,
                });
                let report = ClickTimingReport {
                    timestamp_ms,
                    app_id: adapter.id().to_string(),
                    strategy_used: Some(ClickStrategy::ActivateApp),
                    cache_hit,
                    banner_enabled,
                    total_ms: click_start.elapsed().as_millis() as u64,
                    stages,
                };
                record_click_timing(report.clone());
                return Ok(ChatClickResponse {
                    status: "opened".to_string(),
                    strategy_used: Some(ClickStrategy::ActivateApp),
                    app_id: Some(adapter.id().to_string()),
                    app_display_name: Some(adapter.display_name().to_string()),
                    sender: Some(parsed.sender.clone()),
                    normalized_sender: Some(normalize_contact_name(&parsed.sender)),
                    handle_type: Some(adapter.handle_type()),
                    is_group: parsed.is_group,
                    message: None,
                    timings: Some(report),
                });
            }
        }
    }

    let stage_start = Instant::now();
    let ok = quick_switcher::execute_activate_app_fallback(&app_name, &aumid_str);
    stages.push(StageTimingRecord {
        stage: "activate_app".to_string(),
        duration_ms: stage_start.elapsed().as_millis() as u64,
        success: ok,
        detail: Some("final_fallback".to_string()),
    });
    let report = ClickTimingReport {
        timestamp_ms,
        app_id: adapter.id().to_string(),
        strategy_used: Some(ClickStrategy::ActivateApp),
        cache_hit,
        banner_enabled,
        total_ms: click_start.elapsed().as_millis() as u64,
        stages,
    };
    record_click_timing(report.clone());
    Ok(ChatClickResponse {
        status: "opened".to_string(),
        strategy_used: Some(ClickStrategy::ActivateApp),
        app_id: Some(adapter.id().to_string()),
        app_display_name: Some(adapter.display_name().to_string()),
        sender: Some(parsed.sender),
        normalized_sender: None,
        handle_type: Some(adapter.handle_type()),
        is_group: parsed.is_group,
        message: None,
        timings: Some(report),
    })
}

#[tauri::command]
pub fn save_chat_contact_and_open(
    app: AppHandle,
    app_id: String,
    sender: String,
    handle: String,
    aumid: Option<String>,
) -> Result<ChatClickResponse, String> {
    let adapter = find_adapter_by_id(&app_id)
        .ok_or_else(|| format!("Adapter '{}' tidak ditemukan", app_id))?;

    let normalized_handle = normalize_handle_for_type(&handle, adapter.handle_type())?;
    let normalized_name = normalize_contact_name(&sender);
    if normalized_name.is_empty() {
        return Err("Nama kontak tidak valid".to_string());
    }

    let mut config = load_config(&app);
    let now = current_unix_seconds();

    if let Some(existing) = config
        .contacts
        .iter_mut()
        .find(|c| c.app_id == adapter.id() && c.normalized_name == normalized_name)
    {
        existing.display_name = sender.trim().to_string();
        existing.handle = normalized_handle.clone();
        existing.updated_at = now;
    } else {
        config.contacts.push(ChatContactEntry {
            app_id: adapter.id().to_string(),
            normalized_name: normalized_name.clone(),
            display_name: sender.trim().to_string(),
            handle: normalized_handle.clone(),
            updated_at: now,
        });
    }
    save_config(&app, &config)?;

    if let Some(uri) = adapter.build_deep_link(&normalized_handle, false) {
        if open_deep_link_uri(&uri) {
            return Ok(ChatClickResponse {
                status: "opened".to_string(),
                strategy_used: Some(ClickStrategy::DeepLink),
                app_id: Some(adapter.id().to_string()),
                app_display_name: Some(adapter.display_name().to_string()),
                sender: Some(sender),
                normalized_sender: Some(normalized_name),
                handle_type: Some(adapter.handle_type()),
                is_group: false,
                message: None,
                timings: None,
            });
        }
    }

    handle_chat_notification_click(
        app,
        adapter.display_name().to_string(),
        aumid,
        sender,
        None,
        Some(true),
    )
}

#[tauri::command]
pub fn open_whatsapp_chat(
    app: AppHandle,
    sender: String,
    is_group: bool,
) -> Result<ChatClickResponse, String> {
    let synthetic_title = if is_group {
        format!("Pengirim @ {}", sender)
    } else {
        sender
    };
    handle_chat_notification_click(
        app,
        "WhatsApp".to_string(),
        Some("5319275A.WhatsAppDesktop_cv1g1gvanyjgm!App".to_string()),
        synthetic_title,
        None,
        Some(true),
    )
}

#[tauri::command]
pub fn get_chat_click_settings(app: AppHandle) -> Result<ChatClickSettingsPayload, String> {
    let config = load_config(&app);
    let adapters = builtin_adapters()
        .into_iter()
        .map(|a| {
            let id = a.id().to_string();
            let enabled = config.adapters_enabled.get(&id).copied().unwrap_or(true);
            let proto = a.protocol_scheme().map(|s| s.to_string());
            let proto_reg = is_protocol_registered(a.protocol_scheme());
            let qs = a.quick_switcher_shortcut();
            ChatAdapterMeta {
                id,
                display_name: a.display_name().to_string(),
                handle_type: a.handle_type(),
                enabled,
                aumid_patterns: a.aumid_patterns().iter().map(|s| s.to_string()).collect(),
                process_patterns: a.process_patterns().iter().map(|s| s.to_string()).collect(),
                protocol_scheme: proto,
                protocol_registered: proto_reg,
                supports_quick_switcher: qs.is_some(),
                quick_switcher_label: qs.map(|(_, _, label)| label.to_string()),
            }
        })
        .collect();

    Ok(ChatClickSettingsPayload {
        adapters,
        strategy_order: config.strategy_order,
        contacts: config.contacts,
    })
}

#[tauri::command]
pub fn save_chat_click_settings(
    app: AppHandle,
    adapters_enabled: HashMap<String, bool>,
    strategy_order: Vec<ClickStrategy>,
) -> Result<ChatClickSettingsPayload, String> {
    let mut config = load_config(&app);
    for (k, v) in adapters_enabled {
        config.adapters_enabled.insert(k, v);
    }
    if !strategy_order.is_empty() {
        config.strategy_order = strategy_order;
    }
    save_config(&app, &config)?;
    get_chat_click_settings(app)
}

#[tauri::command]
pub fn upsert_chat_contact(
    app: AppHandle,
    app_id: String,
    display_name: String,
    handle: String,
) -> Result<ChatClickSettingsPayload, String> {
    let adapter = find_adapter_by_id(&app_id)
        .ok_or_else(|| format!("Adapter '{}' tidak ditemukan", app_id))?;
    let normalized_name = normalize_contact_name(&display_name);
    if normalized_name.is_empty() {
        return Err("Nama kontak tidak boleh kosong".to_string());
    }
    let normalized_handle = normalize_handle_for_type(&handle, adapter.handle_type())?;

    let mut config = load_config(&app);
    let now = current_unix_seconds();

    if let Some(existing) = config
        .contacts
        .iter_mut()
        .find(|c| c.app_id == adapter.id() && c.normalized_name == normalized_name)
    {
        existing.display_name = display_name.trim().to_string();
        existing.handle = normalized_handle;
        existing.updated_at = now;
    } else {
        config.contacts.push(ChatContactEntry {
            app_id: adapter.id().to_string(),
            normalized_name,
            display_name: display_name.trim().to_string(),
            handle: normalized_handle,
            updated_at: now,
        });
    }

    save_config(&app, &config)?;
    get_chat_click_settings(app)
}

#[tauri::command]
pub fn delete_chat_contact(
    app: AppHandle,
    app_id: String,
    normalized_name: String,
) -> Result<ChatClickSettingsPayload, String> {
    let mut config = load_config(&app);
    config
        .contacts
        .retain(|c| !(c.app_id == app_id && c.normalized_name == normalized_name));
    save_config(&app, &config)?;
    get_chat_click_settings(app)
}

#[tauri::command]
pub fn get_chat_click_debug_timings() -> Vec<ClickTimingReport> {
    RECENT_CLICK_TIMINGS
        .lock()
        .map(|g| g.clone())
        .unwrap_or_default()
}

#[tauri::command]
pub fn clear_chat_click_debug_timings() {
    if let Ok(mut g) = RECENT_CLICK_TIMINGS.lock() {
        g.clear();
    }
}

/// Dev-build-only debug command (`dump_toast_tree`):
/// Finds `ShellExperienceHost` windows (toast banners & Notification Center),
/// dumps their UIA element tree (`ControlType`, `ClassName`, `AutomationId`, censored `Name`, and patterns)
/// to `<app_data_dir>/uia_toast_tree_dump.txt`.
#[tauri::command]
pub fn dump_toast_tree(
    app: AppHandle,
    open_notification_center: Option<bool>,
    delay_ms: Option<u64>,
) -> Result<uia::DumpToastTreeResult, String> {
    #[cfg(not(debug_assertions))]
    {
        let _ = (app, open_notification_center, delay_ms);
        return Err("Command dump_toast_tree hanya tersedia pada build dev (debug_assertions)".to_string());
    }
    #[cfg(debug_assertions)]
    {
        let dir = app
            .path()
            .app_data_dir()
            .map_err(|e| format!("Failed to resolve app_data_dir: {}", e))?;
        uia::dump_shell_experience_host_tree(
            &dir,
            open_notification_center.unwrap_or(false),
            delay_ms.unwrap_or(0),
        )
    }
}

// ============================================================================
// Unit Tests
// ============================================================================

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_normalize_contact_name() {
        assert_eq!(normalize_contact_name("  Dimas   Pratama "), "dimas pratama");
        assert_eq!(
            normalize_contact_name("🔥 Budi  Santoso 🚀✨"),
            "budi santoso"
        );
        assert_eq!(
            normalize_contact_name("\u{202a}Andi\u{202c}   \u{200e}Wijaya"),
            "andi wijaya"
        );
    }

    #[test]
    fn test_normalize_phone_number() {
        assert_eq!(
            normalize_phone_number("0812-3456-7890"),
            Some("6281234567890".to_string())
        );
        assert_eq!(
            normalize_phone_number("+62 812 (3456) 7890"),
            Some("6281234567890".to_string())
        );
        assert_eq!(
            normalize_phone_number("\u{202a}+62 811-2233-4455\u{202c}"),
            Some("6281122334455".to_string())
        );
        assert_eq!(normalize_phone_number("0812abc789"), None);
        assert_eq!(normalize_phone_number("08123"), None);
        assert_eq!(normalize_phone_number(""), None);
    }

    #[test]
    fn test_whatsapp_parse_direct_and_group() {
        let adapter = WhatsAppAdapter;

        let direct = adapter.parse("Dimas", "Halo bro lagi di mana?");
        assert_eq!(direct.sender, "Dimas");
        assert!(!direct.is_group);

        let group_at = adapter.parse("Budi @ Tim Gili Dev", "Siap sudah deploy");
        assert_eq!(group_at.sender, "Tim Gili Dev");
        assert!(group_at.is_group);

        let group_body_prefix = adapter.parse("Keluarga Besar", "Tante Rina: Jangan lupa makan");
        assert_eq!(group_body_prefix.sender, "Keluarga Besar");
        assert!(group_body_prefix.is_group);
    }

    #[test]
    fn test_uia_text_matching_and_utility_button_filter() {
        let snippet = uia::extract_body_snippet("Tante Rina: Jangan lupa makan malam ya");
        assert_eq!(snippet, "jangan lupa makan malam ya");

        let card_text = "WhatsApp, Keluarga Besar, Tante Rina: Jangan lupa makan malam ya, 19:40";
        assert!(uia::matches_notification_text(
            card_text,
            "Keluarga Besar",
            "Keluarga Besar",
            &snippet,
            true
        ));
        assert!(!uia::matches_notification_text(
            card_text,
            "Dimas",
            "Dimas",
            &snippet,
            true
        ));

        assert!(uia::is_utility_button("DismissButton", "Dismiss", "Button"));
        assert!(uia::is_utility_button("ClearButton", "Hapus", "Button"));
        assert!(!uia::is_utility_button(
            "ToastButton",
            "Dimas Halo bro",
            "FlexibleToastView"
        ));
    }

    #[test]
    fn test_zero_input_strategy_plan_with_banner_on_and_off() {
        let adapter = WhatsAppAdapter;
        let parsed = ParsedChatNotif {
            sender: "Dimas".to_string(),
            is_group: false,
        };
        let config = ChatClickConfig::default();

        // When toast banner is ON: Strategy 1 (ActiveToast) -> Strategy 2 (NotificationCenter) -> Strategy 3 (InAppSearch) -> Strategy 4 (ActivateApp)
        let plan_banner_on = build_execution_plan(&adapter, &parsed, &config, true);
        assert_eq!(
            plan_banner_on,
            vec![
                StrategyPlanStep::TryActiveToast,
                StrategyPlanStep::TryNotificationCenter,
                StrategyPlanStep::TryInAppSearch {
                    query: "Dimas".to_string(),
                    vk_key: 0x46,
                    down_before_enter: true,
                },
                StrategyPlanStep::ActivateAppOnly,
            ]
        );

        // When toast banner is OFF: skips ActiveToast and starts directly with NotificationCenter -> InAppSearch -> ActivateApp
        let plan_banner_off = build_execution_plan(&adapter, &parsed, &config, false);
        assert_eq!(
            plan_banner_off,
            vec![
                StrategyPlanStep::TryNotificationCenter,
                StrategyPlanStep::TryInAppSearch {
                    query: "Dimas".to_string(),
                    vk_key: 0x46,
                    down_before_enter: true,
                },
                StrategyPlanStep::ActivateAppOnly,
            ]
        );
    }

    #[test]
    fn test_disabled_adapter_falls_back_to_activate_only() {
        let adapter = WhatsAppAdapter;
        let parsed = ParsedChatNotif {
            sender: "Dimas".to_string(),
            is_group: false,
        };
        let mut config = ChatClickConfig::default();
        config.adapters_enabled.insert("whatsapp".to_string(), false);

        let plan = build_execution_plan(&adapter, &parsed, &config, true);
        assert_eq!(plan, vec![StrategyPlanStep::ActivateAppOnly]);
    }

    #[test]
    fn test_browser_notification_detection() {
        assert!(is_browser_notification(
            "Chrome",
            "Google Chrome",
            "Halo dari WhatsApp Web"
        ));
        assert!(is_browser_notification(
            "MSEdge",
            "Microsoft Edge",
            "web.whatsapp.com\nHalo"
        ));
        assert!(!is_browser_notification(
            "5319275A.WhatsAppDesktop_cv1g1gvanyjgm!App",
            "WhatsApp",
            "Halo"
        ));
    }

    #[test]
    fn test_telegram_discord_slack_adapters_and_strategies() {
        let tg = TelegramAdapter;
        let parsed_tg = tg.parse("Dimas", "Halo dari Telegram");
        let plan_tg = build_execution_plan(&tg, &parsed_tg, &ChatClickConfig::default(), true);
        assert_eq!(
            plan_tg,
            vec![
                StrategyPlanStep::TryActiveToast,
                StrategyPlanStep::TryNotificationCenter,
                StrategyPlanStep::TryInAppSearch {
                    query: "Dimas".to_string(),
                    vk_key: 0x4B,
                    down_before_enter: false,
                },
                StrategyPlanStep::ActivateAppOnly,
            ]
        );

        let discord = DiscordAdapter;
        let parsed_dc = discord.parse("#general (Gili Server)", "budi: halo semua");
        assert_eq!(parsed_dc.sender, "#general");
        assert!(parsed_dc.is_group);
        let plan_dc = build_execution_plan(&discord, &parsed_dc, &ChatClickConfig::default(), false);
        assert_eq!(
            plan_dc,
            vec![
                StrategyPlanStep::TryNotificationCenter,
                StrategyPlanStep::TryInAppSearch {
                    query: "#general".to_string(),
                    vk_key: 0x4B,
                    down_before_enter: false,
                },
                StrategyPlanStep::ActivateAppOnly,
            ]
        );

        let slack = SlackAdapter;
        let parsed_sl = slack.parse("New message in #engineering", "deploy selesai");
        assert_eq!(parsed_sl.sender, "#engineering");
        assert!(parsed_sl.is_group);
        let plan_sl = build_execution_plan(&slack, &parsed_sl, &ChatClickConfig::default(), false);
        assert_eq!(
            plan_sl,
            vec![
                StrategyPlanStep::TryNotificationCenter,
                StrategyPlanStep::TryInAppSearch {
                    query: "#engineering".to_string(),
                    vk_key: 0x4B,
                    down_before_enter: false,
                },
                StrategyPlanStep::ActivateAppOnly,
            ]
        );
    }

    #[test]
    fn test_live_machine_adapters_status() {
        for adapter in builtin_adapters() {
            let proto_reg = is_protocol_registered(adapter.protocol_scheme());
            #[cfg(target_os = "windows")]
            let hwnd_found = quick_switcher::find_adapter_window(adapter.as_ref()).is_some();
            #[cfg(not(target_os = "windows"))]
            let hwnd_found = false;
            println!(
                "[AdapterTest] id={} proto={:?} registered={} window_open={}",
                adapter.id(),
                adapter.protocol_scheme(),
                proto_reg,
                hwnd_found
            );
        }
    }

    #[test]
    fn test_censor_uia_name_redacts_message_and_sender_but_keeps_standard_labels() {
        assert_eq!(uia::censor_uia_name(""), "");
        assert_eq!(uia::censor_uia_name("New notification"), "New notification");
        assert_eq!(
            uia::censor_uia_name("Notification Center"),
            "Notification Center"
        );
        assert_eq!(uia::censor_uia_name("Dismiss"), "Dismiss");
        assert_eq!(uia::censor_uia_name("Clear all"), "Clear all");
        assert_eq!(uia::censor_uia_name("WhatsApp"), "WhatsApp");
        assert_eq!(
            uia::censor_uia_name("Dimas Pratama"),
            "<redacted:len=13>"
        );
        assert_eq!(
            uia::censor_uia_name("Halo bro lagi di mana?"),
            "<redacted:len=22>"
        );
    }

    #[test]
    fn test_banner_default_off_and_latency_bounds() {
        // Verify default banner state is OFF (not hiding Windows banners)
        crate::toast_banners::init_banners_default_off();
        assert!(!crate::toast_banners::get_windows_banners_hidden());
        assert!(is_app_toast_banner_enabled(
            "5319275A.WhatsAppDesktop_cv1g1gvanyjgm!App"
        ));

        // Measure Strategy 1 (Active Toast cache + fast scan) latency (< 300 ms criterion)
        let t1 = Instant::now();
        let outcome = uia::try_invoke_active_toast_detailed("Dimas", "Dimas", "halo bro");
        let elapsed_s1 = t1.elapsed().as_millis();
        println!(
            "[LatencyBenchmark] Strategy 1 (ActiveToast): elapsed={}ms, outcome={:?}",
            elapsed_s1, outcome
        );
        assert!(
            elapsed_s1 < 300,
            "Strategy 1 must complete in < 300 ms (got {} ms)",
            elapsed_s1
        );

        // Measure Strategy 2 (Notification Center event wait + CacheRequest) timeout bound (<= 1600 ms)
        let t2 = Instant::now();
        let nc_ok = uia::try_invoke_notification_center("Dimas", "Dimas", "halo bro");
        let elapsed_s2 = t2.elapsed().as_millis();
        println!(
            "[LatencyBenchmark] Strategy 2 (NotificationCenter): elapsed={}ms, invoked={}",
            elapsed_s2, nc_ok
        );
        assert!(
            elapsed_s2 <= 1650,
            "Strategy 2 must respect the 1.5s timeout budget (got {} ms)",
            elapsed_s2
        );

        // Verify dump_shell_experience_host_tree writes censored file
        let tmp_dir = std::env::temp_dir().join("gili_uia_dump_test");
        if let Ok(dump_res) = uia::dump_shell_experience_host_tree(&tmp_dir, false, 0) {
            println!(
                "[DumpTest] path={}, windows_found={}, elements_dumped={}",
                dump_res.file_path, dump_res.windows_found, dump_res.elements_dumped
            );
            assert!(std::path::Path::new(&dump_res.file_path).exists());
        }
    }
}
