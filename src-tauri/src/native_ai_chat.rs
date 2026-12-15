use crate::native_ai_tools::{
    build_notch_tools_system_instruction, execute_gili_actions, extract_and_strip_gili_actions,
    ExecutedNotchAction,
};
use serde::{Deserialize, Serialize};
use serde_json::{json, Value};
use std::collections::HashMap;
use std::io::{BufReader, Read};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Arc, Mutex, OnceLock};
use std::time::{Duration, Instant};

const MAX_CONVERSATIONS: usize = 20;
const MAX_MESSAGES_PER_CONV: usize = 32;
const HISTORY_WINDOW_MESSAGES: usize = 10;
const STREAM_PUSH_INTERVAL_MS: u64 = 40;
const DEFAULT_MAX_TOKENS: u32 = 1800;

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct NativeAiMessage {
    pub id: String,
    pub role: String,
    pub content: String,
    #[serde(default)]
    pub model_name: String,
    #[serde(default)]
    pub is_error: bool,
    #[serde(default)]
    pub is_streaming: bool,
    #[serde(default)]
    pub actions: Vec<ExecutedNotchAction>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct NativeAiConversation {
    pub id: String,
    pub title: String,
    #[serde(default)]
    pub provider: String,
    #[serde(default)]
    pub model_id: String,
    #[serde(default)]
    pub updated_at_ms: u64,
    #[serde(default)]
    pub messages: Vec<NativeAiMessage>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "camelCase")]
pub struct NativeAiModelOption {
    pub provider: String,
    pub model_id: String,
    pub label: String,
    #[serde(default)]
    pub is_free: bool,
}

#[derive(Debug, Clone, Default)]
struct NativeAiRuntime {
    conversations: Vec<NativeAiConversation>,
    active_conv_id: String,
    active_provider: String,
    active_model_id: String,
    active_model_label: String,
    active_stream_id: u64,
    is_streaming: bool,
    error_banner: String,
    last_raw_prompt: String,
    last_clip_context: Option<String>,
    initialized: bool,
}

static RUNTIME: OnceLock<Mutex<NativeAiRuntime>> = OnceLock::new();
static ACTIVE_CANCEL: OnceLock<Mutex<Option<Arc<AtomicBool>>>> = OnceLock::new();
static MSG_SEQ: AtomicU64 = AtomicU64::new(1);

fn runtime_mutex() -> &'static Mutex<NativeAiRuntime> {
    RUNTIME.get_or_init(|| Mutex::new(NativeAiRuntime::default()))
}

fn cancel_mutex() -> &'static Mutex<Option<Arc<AtomicBool>>> {
    ACTIVE_CANCEL.get_or_init(|| Mutex::new(None))
}

fn next_id(prefix: &str) -> String {
    let seq = MSG_SEQ.fetch_add(1, Ordering::Relaxed);
    format!("{}_{}_{}", prefix, crate::native_stores::now_epoch_ms(), seq)
}

fn title_from_prompt(prompt: &str, is_id: bool) -> String {
    let clean: String = prompt.split_whitespace().collect::<Vec<_>>().join(" ");
    if clean.is_empty() {
        return if is_id {
            "Obrolan Baru".to_string()
        } else {
            "New Chat".to_string()
        };
    }
    let truncated: String = clean.chars().take(36).collect();
    if clean.chars().count() > 36 {
        format!("{}...", truncated.trim_end())
    } else {
        truncated
    }
}

fn provider_api_key(provider: &str) -> String {
    let aliases: &[&str] = match provider {
        "claude" => &["claude", "anthropic"],
        "grok" => &["grok", "xai"],
        other => &[other],
    };
    for name in aliases {
        if let Ok(key) = crate::ai_credentials::get_secure_ai_key((*name).to_string()) {
            let trimmed = key.trim();
            if !trimmed.is_empty() {
                return trimmed.to_string();
            }
        }
    }
    String::new()
}

fn resolve_effective_api_key(provider: &str, model_id: &str) -> String {
    if !model_id.is_empty() {
        if let Ok(model_keys) = crate::ai_credentials::get_all_secure_ai_model_keys() {
            if let Some(k) = model_keys.get(model_id) {
                let trimmed = k.trim();
                if !trimmed.is_empty() {
                    return trimmed.to_string();
                }
            }
        }
    }
    provider_api_key(provider)
}

fn gili_free_config(cfg: &Value) -> (String, String, String) {
    let synced_url = cfg
        .get("giliFreeUrl")
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .trim()
        .trim_end_matches('/')
        .to_string();
    let url = if !synced_url.is_empty() {
        synced_url
    } else {
        std::env::var("VITE_GILI_FREE_URL")
            .ok()
            .or_else(|| option_env!("VITE_GILI_FREE_URL").map(|s| s.to_string()))
            .unwrap_or_default()
            .trim()
            .trim_end_matches('/')
            .to_string()
    };

    let synced_token = cfg
        .get("giliClientToken")
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .trim()
        .to_string();
    let token = if !synced_token.is_empty() {
        synced_token
    } else {
        std::env::var("VITE_GILI_CLIENT_TOKEN")
            .ok()
            .or_else(|| option_env!("VITE_GILI_CLIENT_TOKEN").map(|s| s.to_string()))
            .unwrap_or_default()
            .trim()
            .to_string()
    };

    let install_id = cfg
        .get("installId")
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .trim()
        .to_string();

    (url, token, install_id)
}

fn default_models_for_provider(provider: &str) -> Vec<(&'static str, &'static str)> {
    match provider {
        "openai" => vec![("gpt-4o-mini", "GPT-4o Mini"), ("gpt-4o", "GPT-4o")],
        "claude" => vec![
            ("claude-3-5-haiku-latest", "Claude Haiku 3.5"),
            ("claude-3-5-sonnet-latest", "Claude Sonnet 3.5"),
            ("claude-3-7-sonnet-20250219", "Claude Sonnet 3.7"),
        ],
        "gemini" => vec![
            ("gemini-2.5-flash", "Gemini 2.5 Flash"),
            ("gemini-2.0-flash", "Gemini 2.0 Flash"),
            ("gemini-2.5-pro", "Gemini 2.5 Pro"),
        ],
        "deepseek" => vec![
            ("deepseek-chat", "DeepSeek V3"),
            ("deepseek-reasoner", "DeepSeek R1"),
        ],
        "openrouter" => vec![
            ("openrouter/auto", "OpenRouter Auto"),
            ("anthropic/claude-3.5-sonnet", "Claude 3.5 (OR)"),
        ],
        "grok" => vec![("grok-2-latest", "Grok 2")],
        "custom" => vec![("gpt-4o-mini", "Custom Model")],
        _ => Vec::new(),
    }
}

fn infer_provider_from_model_id(model_id: &str) -> &'static str {
    let low = model_id.to_ascii_lowercase();
    if low.starts_with("claude") {
        "claude"
    } else if low.starts_with("gemini") || low.starts_with("models/gemini") {
        "gemini"
    } else if low.starts_with("deepseek") {
        "deepseek"
    } else if low.starts_with("grok") {
        "grok"
    } else if low.contains('/') {
        "openrouter"
    } else {
        "openai"
    }
}

fn friendly_model_label(model_id: &str) -> String {
    let clean = model_id.trim().trim_start_matches("models/");
    for prov in ["openai", "claude", "gemini", "deepseek", "openrouter", "grok"] {
        for (id, label) in default_models_for_provider(prov) {
            if id.eq_ignore_ascii_case(clean) {
                return label.to_string();
            }
        }
    }
    clean.to_string()
}

fn base_url_for_provider(cfg: &Value, provider: &str) -> String {
    cfg.get("baseUrls")
        .and_then(|v| v.as_object())
        .and_then(|m| m.get(provider))
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .trim()
        .to_string()
}

fn is_local_custom_endpoint(url: &str) -> bool {
    let low = url.trim().to_ascii_lowercase();
    low.starts_with("http://localhost")
        || low.starts_with("http://127.0.0.1")
        || low.starts_with("http://[::1]")
}

fn discover_available_models(cfg: &Value) -> (Vec<NativeAiModelOption>, bool, bool) {
    let mut out: Vec<NativeAiModelOption> = Vec::new();
    let mut seen: Vec<(String, String)> = Vec::new();
    let mut has_byok = false;

    let mut push_unique = |opt: NativeAiModelOption| {
        let key = (opt.provider.clone(), opt.model_id.clone());
        if !seen.contains(&key) {
            seen.push(key);
            out.push(opt);
        }
    };

    let model_keys = crate::ai_credentials::get_all_secure_ai_model_keys().unwrap_or_default();

    for provider in [
        "openai",
        "claude",
        "gemini",
        "deepseek",
        "openrouter",
        "grok",
        "custom",
    ] {
        let prov_key = provider_api_key(provider);
        let base_url = base_url_for_provider(cfg, provider);
        let has_local = is_local_custom_endpoint(&base_url);
        let has_model_key_for_prov = model_keys
            .keys()
            .any(|mid| infer_provider_from_model_id(mid) == provider);

        if prov_key.is_empty() && !has_local && !has_model_key_for_prov {
            continue;
        }
        has_byok = true;

        let mut added = 0usize;
        for field in ["registeredModels", "customModels"] {
            if let Some(arr) = cfg
                .get(field)
                .and_then(|m| m.get(provider))
                .and_then(|v| v.as_array())
            {
                for item in arr {
                    let Some(id) = item.get("id").and_then(|v| v.as_str()) else {
                        continue;
                    };
                    let id_clean = id.trim();
                    if id_clean.is_empty() {
                        continue;
                    }
                    let label = item
                        .get("name")
                        .and_then(|v| v.as_str())
                        .filter(|s| !s.trim().is_empty())
                        .map(|s| s.trim().to_string())
                        .unwrap_or_else(|| friendly_model_label(id_clean));
                    push_unique(NativeAiModelOption {
                        provider: provider.to_string(),
                        model_id: id_clean.to_string(),
                        label,
                        is_free: false,
                    });
                    added += 1;
                    if added >= 8 {
                        break;
                    }
                }
            }
        }

        if added == 0 {
            for (id, label) in default_models_for_provider(provider) {
                push_unique(NativeAiModelOption {
                    provider: provider.to_string(),
                    model_id: id.to_string(),
                    label: label.to_string(),
                    is_free: false,
                });
            }
        }
    }

    for model_id in model_keys.keys() {
        let trimmed = model_id.trim();
        if trimmed.is_empty() {
            continue;
        }
        has_byok = true;
        let prov = infer_provider_from_model_id(trimmed);
        push_unique(NativeAiModelOption {
            provider: prov.to_string(),
            model_id: trimmed.to_string(),
            label: friendly_model_label(trimmed),
            is_free: false,
        });
    }

    let (free_url, _, _) = gili_free_config(cfg);
    let gili_free_available = !free_url.is_empty();
    if gili_free_available {
        let is_id = crate::native_settings_sync::is_language_id();
        push_unique(NativeAiModelOption {
            provider: "gili_free".to_string(),
            model_id: "gili-free".to_string(),
            label: if is_id {
                "Gemini Flash-Lite (Gratis)".to_string()
            } else {
                "Gemini Flash-Lite (Free)".to_string()
            },
            is_free: true,
        });
    }

    (out, has_byok, gili_free_available)
}

fn ensure_active_conv_locked(rt: &mut NativeAiRuntime) -> usize {
    if let Some(pos) = rt
        .conversations
        .iter()
        .position(|c| c.id == rt.active_conv_id)
    {
        return pos;
    }
    if !rt.conversations.is_empty() {
        rt.active_conv_id = rt.conversations[0].id.clone();
        return 0;
    }
    let is_id = crate::native_settings_sync::is_language_id();
    let fresh = NativeAiConversation {
        id: next_id("conv"),
        title: if is_id {
            "Obrolan Baru".to_string()
        } else {
            "New Chat".to_string()
        },
        provider: rt.active_provider.clone(),
        model_id: rt.active_model_id.clone(),
        updated_at_ms: crate::native_stores::now_epoch_ms(),
        messages: Vec::new(),
    };
    rt.active_conv_id = fresh.id.clone();
    rt.conversations.insert(0, fresh);
    0
}

fn ensure_initialized_locked(rt: &mut NativeAiRuntime) {
    if rt.initialized {
        return;
    }
    rt.initialized = true;
    let is_id = crate::native_settings_sync::is_language_id();
    let stores = crate::native_stores::get_stores_snapshot();

    if let Ok(mut convs) =
        serde_json::from_value::<Vec<NativeAiConversation>>(stores.ai_chat_conversations.clone())
    {
        for c in &mut convs {
            for m in &mut c.messages {
                m.is_streaming = false;
            }
            if c.messages.len() > MAX_MESSAGES_PER_CONV {
                let drop_n = c.messages.len() - MAX_MESSAGES_PER_CONV;
                c.messages.drain(0..drop_n);
            }
        }
        convs.sort_by(|a, b| b.updated_at_ms.cmp(&a.updated_at_ms));
        convs.truncate(MAX_CONVERSATIONS);
        rt.conversations = convs;
    }

    // Migrate legacy single-thread ai_chat_messages into conversation #1 if needed
    if rt.conversations.is_empty() {
        if let Ok(mut legacy) =
            serde_json::from_value::<Vec<NativeAiMessage>>(stores.ai_chat_messages.clone())
        {
            if !legacy.is_empty() {
                for m in &mut legacy {
                    m.is_streaming = false;
                }
                let first_user = legacy
                    .iter()
                    .find(|m| m.role == "user")
                    .map(|m| m.content.as_str())
                    .unwrap_or("");
                let conv = NativeAiConversation {
                    id: next_id("conv"),
                    title: title_from_prompt(first_user, is_id),
                    provider: String::new(),
                    model_id: String::new(),
                    updated_at_ms: crate::native_stores::now_epoch_ms(),
                    messages: legacy,
                };
                rt.active_conv_id = conv.id.clone();
                rt.conversations.push(conv);
            }
        }
    }

    if let Some(obj) = stores.ai_chat_config.as_object() {
        if let Some(p) = obj.get("activeProvider").and_then(|v| v.as_str()) {
            rt.active_provider = p.trim().to_string();
        }
        if let Some(m) = obj.get("activeModelId").and_then(|v| v.as_str()) {
            rt.active_model_id = m.trim().to_string();
        }
        if let Some(l) = obj.get("activeModelName").and_then(|v| v.as_str()) {
            rt.active_model_label = l.trim().to_string();
        }
    }
    ensure_active_conv_locked(rt);
}

fn resolve_active_model_locked(
    rt: &mut NativeAiRuntime,
    available: &[NativeAiModelOption],
    cfg: &Value,
) {
    if available.is_empty() {
        rt.active_provider.clear();
        rt.active_model_id.clear();
        rt.active_model_label.clear();
        return;
    }

    if let Some(found) = available
        .iter()
        .find(|m| m.provider == rt.active_provider && m.model_id == rt.active_model_id)
    {
        rt.active_model_label = found.label.clone();
        return;
    }

    let synced_prov = cfg
        .get("activeProvider")
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .trim();
    let synced_model = cfg
        .get("activeModelId")
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .trim();
    if !synced_prov.is_empty() && !synced_model.is_empty() {
        if let Some(found) = available
            .iter()
            .find(|m| m.provider == synced_prov && m.model_id == synced_model)
        {
            rt.active_provider = found.provider.clone();
            rt.active_model_id = found.model_id.clone();
            rt.active_model_label = found.label.clone();
            return;
        }
    }

    if !rt.active_provider.is_empty() {
        if let Some(found) = available.iter().find(|m| m.provider == rt.active_provider) {
            rt.active_provider = found.provider.clone();
            rt.active_model_id = found.model_id.clone();
            rt.active_model_label = found.label.clone();
            return;
        }
    }

    let first = &available[0];
    rt.active_provider = first.provider.clone();
    rt.active_model_id = first.model_id.clone();
    rt.active_model_label = first.label.clone();
}

fn persist_conversations(
    convs: &[NativeAiConversation],
    active_msgs: &[NativeAiMessage],
    emit_to_webview: bool,
) {
    let mut to_save: Vec<NativeAiConversation> = convs
        .iter()
        .filter(|c| !c.messages.is_empty())
        .take(MAX_CONVERSATIONS)
        .cloned()
        .collect();
    for c in &mut to_save {
        for m in &mut c.messages {
            m.is_streaming = false;
        }
        if c.messages.len() > MAX_MESSAGES_PER_CONV {
            let drop_n = c.messages.len() - MAX_MESSAGES_PER_CONV;
            c.messages.drain(0..drop_n);
        }
    }
    if let Ok(val) = serde_json::to_value(&to_save) {
        let _ = crate::native_stores::update_store_section("ai_chat_conversations", val);
    }
    let mut flat_msgs: Vec<NativeAiMessage> = active_msgs.to_vec();
    for m in &mut flat_msgs {
        m.is_streaming = false;
    }
    if let Ok(val) = serde_json::to_value(&flat_msgs) {
        let _ = crate::native_stores::update_store_section("ai_chat_messages", val);
    }
    if emit_to_webview {
        if let Some(app) = crate::taskbar_sidecar::sidecar_app_handle() {
            use tauri::Emitter;
            let _ = app.emit("ai-native-conversations-updated", json!({ "count": to_save.len() }));
        }
    }
}

pub fn build_ai_chat_snapshot_json() -> Value {
    let cfg = crate::native_stores::get_stores_snapshot().ai_chat_config;
    let (available, has_byok, gili_free_available) = discover_available_models(&cfg);

    let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
    ensure_initialized_locked(&mut rt);
    resolve_active_model_locked(&mut rt, &available, &cfg);
    let idx = ensure_active_conv_locked(&mut rt);

    let active_messages = rt.conversations[idx].messages.clone();
    let history_summaries: Vec<Value> = rt
        .conversations
        .iter()
        .filter(|c| !c.messages.is_empty())
        .take(MAX_CONVERSATIONS)
        .map(|c| {
            let preview: String = c
                .messages
                .last()
                .map(|m| m.content.split_whitespace().collect::<Vec<_>>().join(" "))
                .unwrap_or_default()
                .chars()
                .take(64)
                .collect();
            json!({
                "id": c.id,
                "title": c.title,
                "preview": preview,
                "messageCount": c.messages.len(),
                "updatedAtMs": c.updated_at_ms,
                "active": c.id == rt.active_conv_id,
            })
        })
        .collect();

    let can_retry = !rt.is_streaming
        && (!rt.last_raw_prompt.is_empty()
            || active_messages.iter().any(|m| m.role == "user"));
    let using_gili_free = rt.active_provider == "gili_free";

    json!({
        "activeConversationId": rt.active_conv_id,
        "activeProvider": rt.active_provider,
        "activeModelId": rt.active_model_id,
        "activeModelLabel": rt.active_model_label,
        "hasApiKey": has_byok,
        "giliFreeAvailable": gili_free_available,
        "usingGiliFree": using_gili_free,
        "isStreaming": rt.is_streaming,
        "canRetry": can_retry,
        "errorBanner": rt.error_banner,
        "availableModels": available,
        "conversations": history_summaries,
        "messages": active_messages,
    })
}

pub fn push_ai_chat_state_to_notch() {
    if !crate::taskbar_sidecar_notch::is_cpp_notch_mode()
        || !crate::taskbar_sidecar::is_sidecar_connected()
    {
        return;
    }
    let snap = build_ai_chat_snapshot_json();
    crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({ "aiChat": snap }));
}

pub fn select_model(provider: String, model_id: String) {
    let cfg = crate::native_stores::get_stores_snapshot().ai_chat_config;
    let (available, _, _) = discover_available_models(&cfg);
    let mut chosen_label = friendly_model_label(&model_id);
    {
        let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
        ensure_initialized_locked(&mut rt);
        if let Some(found) = available
            .iter()
            .find(|m| m.provider == provider && m.model_id == model_id)
        {
            rt.active_provider = found.provider.clone();
            rt.active_model_id = found.model_id.clone();
            rt.active_model_label = found.label.clone();
            chosen_label = found.label.clone();
            rt.error_banner.clear();
        }
    }
    let mut cfg_obj = cfg.as_object().cloned().unwrap_or_default();
    cfg_obj.insert("activeProvider".to_string(), Value::String(provider.clone()));
    cfg_obj.insert("activeModelId".to_string(), Value::String(model_id.clone()));
    cfg_obj.insert("activeModelName".to_string(), Value::String(chosen_label.clone()));
    let _ = crate::native_stores::update_store_section("ai_chat_config", Value::Object(cfg_obj));
    if let Some(app) = crate::taskbar_sidecar::sidecar_app_handle() {
        use tauri::Emitter;
        let _ = app.emit(
            "ai-native-model-changed",
            json!({
                "provider": provider,
                "modelId": model_id,
                "modelName": chosen_label,
            }),
        );
    }
    push_ai_chat_state_to_notch();
}

pub fn on_external_config_updated() {
    let cfg = crate::native_stores::get_stores_snapshot().ai_chat_config;
    {
        let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
        ensure_initialized_locked(&mut rt);
        if let Some(p) = cfg.get("activeProvider").and_then(|v| v.as_str()) {
            let trimmed = p.trim();
            if !trimmed.is_empty() {
                rt.active_provider = trimmed.to_string();
            }
        }
        if let Some(m) = cfg.get("activeModelId").and_then(|v| v.as_str()) {
            let trimmed = m.trim();
            if !trimmed.is_empty() {
                rt.active_model_id = trimmed.to_string();
            }
        }
        rt.error_banner.clear();
    }
    push_ai_chat_state_to_notch();
}

pub fn stop_active_stream() {
    if let Ok(mut guard) = cancel_mutex().lock() {
        if let Some(flag) = guard.take() {
            flag.store(true, Ordering::SeqCst);
        }
    }
    let (convs, active_msgs) = {
        let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
        ensure_initialized_locked(&mut rt);
        rt.is_streaming = false;
        let idx = ensure_active_conv_locked(&mut rt);
        for m in &mut rt.conversations[idx].messages {
            m.is_streaming = false;
        }
        (rt.conversations.clone(), rt.conversations[idx].messages.clone())
    };
    persist_conversations(&convs, &active_msgs, true);
    push_ai_chat_state_to_notch();
}

/// Archives current chat into history and starts a fresh empty conversation.
pub fn start_new_conversation() {
    if let Ok(mut guard) = cancel_mutex().lock() {
        if let Some(flag) = guard.take() {
            flag.store(true, Ordering::SeqCst);
        }
    }
    let is_id = crate::native_settings_sync::is_language_id();
    let (convs, active_msgs) = {
        let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
        ensure_initialized_locked(&mut rt);
        rt.is_streaming = false;
        rt.error_banner.clear();
        rt.last_raw_prompt.clear();
        rt.last_clip_context = None;

        // Reuse an already-empty conversation at top if one exists
        if let Some(empty_pos) = rt.conversations.iter().position(|c| c.messages.is_empty()) {
            let conv = rt.conversations.remove(empty_pos);
            rt.active_conv_id = conv.id.clone();
            rt.conversations.insert(0, conv);
        } else {
            let fresh = NativeAiConversation {
                id: next_id("conv"),
                title: if is_id {
                    "Obrolan Baru".to_string()
                } else {
                    "New Chat".to_string()
                },
                provider: rt.active_provider.clone(),
                model_id: rt.active_model_id.clone(),
                updated_at_ms: crate::native_stores::now_epoch_ms(),
                messages: Vec::new(),
            };
            rt.active_conv_id = fresh.id.clone();
            rt.conversations.insert(0, fresh);
            if rt.conversations.len() > MAX_CONVERSATIONS {
                rt.conversations.truncate(MAX_CONVERSATIONS);
            }
        }
        let idx = ensure_active_conv_locked(&mut rt);
        (rt.conversations.clone(), rt.conversations[idx].messages.clone())
    };
    persist_conversations(&convs, &active_msgs, true);
    push_ai_chat_state_to_notch();
}

pub fn select_conversation(conv_id: String) {
    if conv_id.trim().is_empty() {
        return;
    }
    if let Ok(mut guard) = cancel_mutex().lock() {
        if let Some(flag) = guard.take() {
            flag.store(true, Ordering::SeqCst);
        }
    }
    let (convs, active_msgs) = {
        let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
        ensure_initialized_locked(&mut rt);
        rt.is_streaming = false;
        rt.error_banner.clear();
        if let Some(pos) = rt.conversations.iter().position(|c| c.id == conv_id) {
            rt.active_conv_id = rt.conversations[pos].id.clone();
        }
        let idx = ensure_active_conv_locked(&mut rt);
        (rt.conversations.clone(), rt.conversations[idx].messages.clone())
    };
    persist_conversations(&convs, &active_msgs, true);
    push_ai_chat_state_to_notch();
}

pub fn delete_conversation(conv_id: String) {
    if conv_id.trim().is_empty() {
        return;
    }
    let (convs, active_msgs) = {
        let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
        ensure_initialized_locked(&mut rt);
        if rt.active_conv_id == conv_id {
            if let Ok(mut guard) = cancel_mutex().lock() {
                if let Some(flag) = guard.take() {
                    flag.store(true, Ordering::SeqCst);
                }
            }
            rt.is_streaming = false;
        }
        rt.conversations.retain(|c| c.id != conv_id);
        let idx = ensure_active_conv_locked(&mut rt);
        (rt.conversations.clone(), rt.conversations[idx].messages.clone())
    };
    persist_conversations(&convs, &active_msgs, true);
    push_ai_chat_state_to_notch();
}

pub fn retry_last_prompt() {
    let retry_payload = {
        let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
        ensure_initialized_locked(&mut rt);
        if rt.is_streaming {
            return;
        }
        let idx = ensure_active_conv_locked(&mut rt);
        let conv = &mut rt.conversations[idx];

        // Drop trailing assistant reply (error or completed) and the matching last user turn
        if conv.messages.last().is_some_and(|m| m.role == "assistant") {
            conv.messages.pop();
        }
        let popped_user = if conv.messages.last().is_some_and(|m| m.role == "user") {
            conv.messages.pop().map(|m| m.content)
        } else {
            None
        };
        let prompt = if !rt.last_raw_prompt.is_empty() {
            rt.last_raw_prompt.clone()
        } else {
            popped_user.unwrap_or_default()
        };
        let clip = rt.last_clip_context.clone();
        (prompt, clip)
    };

    if !retry_payload.0.trim().is_empty() || retry_payload.1.is_some() {
        send_prompt(retry_payload.0, retry_payload.1);
    }
}

/// Filters out inline `<think>...</think>` reasoning blocks across arbitrary stream chunks.
#[derive(Default)]
struct ThinkTagFilter {
    in_think: bool,
    buf: String,
}

impl ThinkTagFilter {
    fn push(&mut self, chunk: &str) -> String {
        if chunk.is_empty() {
            return String::new();
        }
        self.buf.push_str(chunk);
        let mut out = String::new();

        loop {
            if self.in_think {
                if let Some(end_idx) = self.buf.find("</think>") {
                    self.buf.drain(..end_idx + 8);
                    self.in_think = false;
                } else {
                    if self.buf.len() > 8 {
                        let keep_from = self.buf.len() - 8;
                        let mut cut = keep_from;
                        while cut < self.buf.len() && !self.buf.is_char_boundary(cut) {
                            cut += 1;
                        }
                        self.buf.drain(..cut);
                    }
                    break;
                }
            } else if let Some(open_idx) = self.buf.find("<think>") {
                out.push_str(&self.buf[..open_idx]);
                self.buf.drain(..open_idx + 7);
                self.in_think = true;
            } else {
                const PARTIALS: [&str; 6] = ["<", "<t", "<th", "<thi", "<thin", "<think"];
                if PARTIALS.iter().any(|p| self.buf.ends_with(p)) {
                    if let Some(lt) = self.buf.rfind('<') {
                        out.push_str(&self.buf[..lt]);
                        self.buf.drain(..lt);
                    }
                } else {
                    out.push_str(&self.buf);
                    self.buf.clear();
                }
                break;
            }
        }
        out
    }

    fn flush(&mut self) -> String {
        if self.in_think {
            self.buf.clear();
            String::new()
        } else {
            std::mem::take(&mut self.buf)
        }
    }
}

fn sha256(data: &[u8]) -> [u8; 32] {
    const K: [u32; 64] = [
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
        0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
        0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
        0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
        0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
        0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
        0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
        0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
        0xc67178f2,
    ];
    let mut h: [u32; 8] = [
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab,
        0x5be0cd19,
    ];

    let bit_len = (data.len() as u64).wrapping_mul(8);
    let mut msg = data.to_vec();
    msg.push(0x80);
    while (msg.len() % 64) != 56 {
        msg.push(0);
    }
    msg.extend_from_slice(&bit_len.to_be_bytes());

    for block in msg.chunks_exact(64) {
        let mut w = [0u32; 64];
        for i in 0..16 {
            w[i] = u32::from_be_bytes([
                block[i * 4],
                block[i * 4 + 1],
                block[i * 4 + 2],
                block[i * 4 + 3],
            ]);
        }
        for i in 16..64 {
            let s0 = w[i - 15].rotate_right(7) ^ w[i - 15].rotate_right(18) ^ (w[i - 15] >> 3);
            let s1 = w[i - 2].rotate_right(17) ^ w[i - 2].rotate_right(19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16]
                .wrapping_add(s0)
                .wrapping_add(w[i - 7])
                .wrapping_add(s1);
        }
        let [mut a, mut b, mut c, mut d, mut e, mut f, mut g, mut hh] = h;
        for i in 0..64 {
            let s1 = e.rotate_right(6) ^ e.rotate_right(11) ^ e.rotate_right(25);
            let ch = (e & f) ^ ((!e) & g);
            let temp1 = hh
                .wrapping_add(s1)
                .wrapping_add(ch)
                .wrapping_add(K[i])
                .wrapping_add(w[i]);
            let s0 = a.rotate_right(2) ^ a.rotate_right(13) ^ a.rotate_right(22);
            let maj = (a & b) ^ (a & c) ^ (b & c);
            let temp2 = s0.wrapping_add(maj);

            hh = g;
            g = f;
            f = e;
            e = d.wrapping_add(temp1);
            d = c;
            c = b;
            b = a;
            a = temp1.wrapping_add(temp2);
        }
        h[0] = h[0].wrapping_add(a);
        h[1] = h[1].wrapping_add(b);
        h[2] = h[2].wrapping_add(c);
        h[3] = h[3].wrapping_add(d);
        h[4] = h[4].wrapping_add(e);
        h[5] = h[5].wrapping_add(f);
        h[6] = h[6].wrapping_add(g);
        h[7] = h[7].wrapping_add(hh);
    }

    let mut out = [0u8; 32];
    for (i, word) in h.iter().enumerate() {
        out[i * 4..i * 4 + 4].copy_from_slice(&word.to_be_bytes());
    }
    out
}

fn hmac_sha256(key: &[u8], msg: &[u8]) -> [u8; 32] {
    let mut key_block = [0u8; 64];
    if key.len() > 64 {
        let hashed = sha256(key);
        key_block[..32].copy_from_slice(&hashed);
    } else {
        key_block[..key.len()].copy_from_slice(key);
    }
    let mut ipad = [0x36u8; 64];
    let mut opad = [0x5cu8; 64];
    for i in 0..64 {
        ipad[i] ^= key_block[i];
        opad[i] ^= key_block[i];
    }
    let mut inner = Vec::with_capacity(64 + msg.len());
    inner.extend_from_slice(&ipad);
    inner.extend_from_slice(msg);
    let inner_hash = sha256(&inner);

    let mut outer = Vec::with_capacity(96);
    outer.extend_from_slice(&opad);
    outer.extend_from_slice(&inner_hash);
    sha256(&outer)
}

fn to_hex_lower(bytes: &[u8]) -> String {
    let mut s = String::with_capacity(bytes.len() * 2);
    for b in bytes {
        use std::fmt::Write;
        let _ = write!(&mut s, "{:02x}", b);
    }
    s
}

fn ensure_install_id(cfg: &Value) -> String {
    let (_, _, existing) = gili_free_config(cfg);
    if !existing.is_empty() {
        return existing;
    }
    let seed = format!(
        "gili-native-{}::{}",
        std::env::var("COMPUTERNAME").unwrap_or_default(),
        std::env::var("USERNAME").unwrap_or_default()
    );
    let mut h = sha256(seed.as_bytes());
    h[6] = (h[6] & 0x0f) | 0x40;
    h[8] = (h[8] & 0x3f) | 0x80;
    format!(
        "{}-{}-{}-{}-{}",
        to_hex_lower(&h[0..4]),
        to_hex_lower(&h[4..6]),
        to_hex_lower(&h[6..8]),
        to_hex_lower(&h[8..10]),
        to_hex_lower(&h[10..16])
    )
}

fn system_instruction(is_id: bool) -> String {
    let lang = if is_id {
        "Always respond directly to the user in Indonesian unless the user explicitly requests another language."
    } else {
        "Always respond directly to the user in English unless the user explicitly requests another language."
    };
    let tools = build_notch_tools_system_instruction(is_id);
    format!(
        "You are a helpful, smart, and concise AI assistant embedded inside Gili desktop notch on Windows.\n{}\nKeep answers clear, concise, and cleanly formatted in Markdown. Never output meta-instructions or internal monologue. Begin immediately with your answer.\n{}",
        lang, tools
    )
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum ApiDialect {
    Anthropic,
    Gemini,
    OpenAiCompat,
}

struct PreparedRequest {
    dialect: ApiDialect,
    url: String,
    headers: HashMap<String, String>,
    body: String,
    est_input_tokens: u64,
}

fn estimate_tokens(text: &str) -> u64 {
    ((text.chars().count() as f64) / 3.8).ceil().max(1.0) as u64
}

fn resolve_openai_compat_url(provider: &str, custom_base: &str, free_url: &str) -> String {
    if provider == "gili_free" {
        return format!("{}/v1/chat/completions", free_url.trim_end_matches('/'));
    }
    if !custom_base.is_empty() {
        let mut clean = custom_base.trim_end_matches('/').to_string();
        if clean.ends_with("/chat/completions") {
            return clean;
        }
        if clean.ends_with("/models") {
            clean = clean.trim_end_matches("/models").to_string();
        }
        if clean.ends_with("/v1") || clean.to_ascii_lowercase().ends_with("/openai") {
            return format!("{}/chat/completions", clean);
        }
        return format!("{}/v1/chat/completions", clean);
    }
    match provider {
        "deepseek" => "https://api.deepseek.com/chat/completions".to_string(),
        "grok" => "https://api.x.ai/v1/chat/completions".to_string(),
        "openrouter" => "https://openrouter.ai/api/v1/chat/completions".to_string(),
        _ => "https://api.openai.com/v1/chat/completions".to_string(),
    }
}

fn build_provider_request(
    provider: &str,
    model_id: &str,
    api_key: &str,
    cfg: &Value,
    history: &[NativeAiMessage],
    is_id: bool,
) -> Result<PreparedRequest, String> {
    let use_free = provider == "gili_free";
    let custom_base = if use_free {
        String::new()
    } else {
        base_url_for_provider(cfg, provider)
    };
    let sys = system_instruction(is_id);

    let start = history.len().saturating_sub(HISTORY_WINDOW_MESSAGES);
    let windowed: Vec<&NativeAiMessage> = history[start..]
        .iter()
        .filter(|m| !m.is_error && !m.content.trim().is_empty())
        .collect();

    let mut est_input_tokens = estimate_tokens(&sys);
    for m in &windowed {
        est_input_tokens += estimate_tokens(&m.content) + 4;
    }

    let is_anthropic = !use_free
        && provider == "claude"
        && (custom_base.is_empty()
            || custom_base.contains("anthropic.com")
            || custom_base.ends_with("/messages"));

    if is_anthropic {
        let url = if custom_base.is_empty() {
            "https://api.anthropic.com/v1/messages".to_string()
        } else if custom_base.ends_with("/messages") {
            custom_base
        } else {
            format!("{}/v1/messages", custom_base.trim_end_matches('/'))
        };

        let mut msgs: Vec<Value> = Vec::new();
        for m in &windowed {
            let role = if m.role == "assistant" { "assistant" } else { "user" };
            if let Some(last) = msgs.last_mut() {
                if last.get("role").and_then(|v| v.as_str()) == Some(role) {
                    let prev_txt = last
                        .get("content")
                        .and_then(|v| v.as_str())
                        .unwrap_or("")
                        .to_string();
                    last["content"] = Value::String(format!("{}\n\n{}", prev_txt, m.content));
                    continue;
                }
            }
            msgs.push(json!({ "role": role, "content": m.content }));
        }
        while msgs
            .first()
            .and_then(|m| m.get("role"))
            .and_then(|v| v.as_str())
            == Some("assistant")
        {
            msgs.remove(0);
        }

        let mut headers = HashMap::new();
        headers.insert("x-api-key".to_string(), api_key.to_string());
        headers.insert("anthropic-version".to_string(), "2023-06-01".to_string());
        headers.insert("content-type".to_string(), "application/json".to_string());

        let body = json!({
            "model": model_id,
            "system": sys,
            "messages": msgs,
            "max_tokens": DEFAULT_MAX_TOKENS,
            "stream": true,
        })
        .to_string();

        return Ok(PreparedRequest {
            dialect: ApiDialect::Anthropic,
            url,
            headers,
            body,
            est_input_tokens,
        });
    }

    let is_gemini_openai = !custom_base.is_empty()
        && custom_base.to_ascii_lowercase().contains("/openai");
    let is_gemini_native = !use_free
        && provider == "gemini"
        && !is_gemini_openai
        && (custom_base.is_empty()
            || custom_base.contains("googleapis.com")
            || custom_base.to_ascii_lowercase().contains("/v1beta"));

    if is_gemini_native {
        let base = if custom_base.is_empty() {
            "https://generativelanguage.googleapis.com/v1beta".to_string()
        } else {
            let trimmed = custom_base
                .trim_end_matches('/')
                .trim_end_matches("/models")
                .trim_end_matches("/interactions");
            if trimmed.ends_with("/v1beta") {
                trimmed.to_string()
            } else {
                format!("{}/v1beta", trimmed)
            }
        };
        let clean_model = model_id.trim().trim_start_matches("models/");
        let url = format!("{}/models/{}:streamGenerateContent?alt=sse", base, clean_model);

        let mut contents: Vec<Value> = Vec::new();
        for m in &windowed {
            let role = if m.role == "assistant" { "model" } else { "user" };
            contents.push(json!({
                "role": role,
                "parts": [{ "text": m.content }]
            }));
        }

        let mut headers = HashMap::new();
        headers.insert("Content-Type".to_string(), "application/json".to_string());
        headers.insert("x-goog-api-key".to_string(), api_key.to_string());

        let body = json!({
            "systemInstruction": { "parts": [{ "text": sys }] },
            "contents": contents,
            "generationConfig": { "maxOutputTokens": DEFAULT_MAX_TOKENS },
        })
        .to_string();

        return Ok(PreparedRequest {
            dialect: ApiDialect::Gemini,
            url,
            headers,
            body,
            est_input_tokens,
        });
    }

    let (free_url, free_token, _) = gili_free_config(cfg);
    if use_free && free_url.is_empty() {
        return Err(if is_id {
            "Gili Free tidak tersedia. Hubungkan API key terlebih dahulu.".to_string()
        } else {
            "Gili Free is unavailable. Please connect an API key first.".to_string()
        });
    }

    let url = resolve_openai_compat_url(provider, &custom_base, &free_url);
    let mut messages = vec![json!({ "role": "system", "content": sys })];
    for m in &windowed {
        let role = if m.role == "assistant" { "assistant" } else { "user" };
        messages.push(json!({ "role": role, "content": m.content }));
    }

    let low_model = model_id.to_ascii_lowercase();
    let is_openai_reasoning = !use_free
        && (provider == "openai" || custom_base.contains("openai.com"))
        && (low_model.starts_with("o1")
            || low_model.starts_with("o3")
            || low_model.starts_with("o4")
            || low_model.starts_with("gpt-5"));

    let mut req_obj = serde_json::Map::new();
    req_obj.insert("model".to_string(), Value::String(model_id.to_string()));
    req_obj.insert("messages".to_string(), Value::Array(messages));
    req_obj.insert("stream".to_string(), Value::Bool(true));
    if is_openai_reasoning {
        req_obj.insert(
            "max_completion_tokens".to_string(),
            Value::Number(DEFAULT_MAX_TOKENS.into()),
        );
    } else {
        req_obj.insert(
            "max_tokens".to_string(),
            Value::Number(DEFAULT_MAX_TOKENS.into()),
        );
    }
    let body = Value::Object(req_obj).to_string();

    let mut headers = HashMap::new();
    headers.insert("Content-Type".to_string(), "application/json".to_string());
    if use_free {
        let install_id = ensure_install_id(cfg);
        headers.insert("X-Gili-Install-Id".to_string(), install_id.clone());
        if !free_token.is_empty() {
            let ts = crate::native_stores::now_epoch_ms().to_string();
            let body_hash = to_hex_lower(&sha256(body.as_bytes()));
            let sig_payload = format!("{}.{}.{}", ts, install_id, body_hash);
            let sig = to_hex_lower(&hmac_sha256(free_token.as_bytes(), sig_payload.as_bytes()));
            headers.insert("X-Gili-Timestamp".to_string(), ts);
            headers.insert("X-Gili-Signature".to_string(), sig);
        }
    } else if !api_key.is_empty() {
        headers.insert("Authorization".to_string(), format!("Bearer {}", api_key));
    }

    Ok(PreparedRequest {
        dialect: ApiDialect::OpenAiCompat,
        url,
        headers,
        body,
        est_input_tokens,
    })
}

fn parse_sse_text_delta(dialect: ApiDialect, data_str: &str) -> Result<Option<String>, String> {
    if data_str.is_empty() || data_str == "[DONE]" {
        return Ok(None);
    }
    let Ok(val) = serde_json::from_str::<Value>(data_str) else {
        return Ok(None);
    };
    if let Some(err_msg) = val
        .get("error")
        .and_then(|e| e.get("message").and_then(|m| m.as_str()).or_else(|| e.as_str()))
    {
        return Err(err_msg.to_string());
    }

    match dialect {
        ApiDialect::Anthropic => {
            if val.get("type").and_then(|v| v.as_str()) == Some("content_block_delta") {
                if let Some(t) = val
                    .get("delta")
                    .and_then(|d| d.get("text"))
                    .and_then(|v| v.as_str())
                {
                    return Ok(Some(t.to_string()));
                }
            }
            Ok(None)
        }
        ApiDialect::Gemini => {
            let mut joined = String::new();
            if let Some(parts) = val
                .get("candidates")
                .and_then(|c| c.get(0))
                .and_then(|c| c.get("content"))
                .and_then(|c| c.get("parts"))
                .and_then(|p| p.as_array())
            {
                for part in parts {
                    if part.get("thought").and_then(|v| v.as_bool()) == Some(true) {
                        continue;
                    }
                    if let Some(t) = part.get("text").and_then(|v| v.as_str()) {
                        joined.push_str(t);
                    }
                }
            }
            if joined.is_empty() {
                Ok(None)
            } else {
                Ok(Some(joined))
            }
        }
        ApiDialect::OpenAiCompat => {
            if let Some(t) = val
                .get("choices")
                .and_then(|c| c.get(0))
                .and_then(|c| c.get("delta"))
                .and_then(|d| d.get("content"))
                .and_then(|v| v.as_str())
            {
                return Ok(Some(t.to_string()));
            }
            Ok(None)
        }
    }
}

fn friendly_http_error(status: u16, body: &str, is_id: bool) -> String {
    let parsed_msg = serde_json::from_str::<Value>(body).ok().and_then(|v| {
        v.get("error")
            .and_then(|e| e.get("message").and_then(|m| m.as_str()).or_else(|| e.as_str()))
            .or_else(|| v.get("message").and_then(|m| m.as_str()))
            .map(|s| s.to_string())
    });
    if let Some(code) = serde_json::from_str::<Value>(body)
        .ok()
        .and_then(|v| v.get("error")?.get("code")?.as_str().map(|s| s.to_string()))
    {
        if code == "daily_limit" {
            return if is_id {
                "Batas chat gratis harian tercapai. Hubungkan API key kamu untuk lanjut tanpa batas."
                    .to_string()
            } else {
                "Daily free chat limit reached. Connect your API key for unlimited chat."
                    .to_string()
            };
        }
    }
    if status == 401 || status == 403 {
        return if is_id {
            "API key tidak valid atau ditolak (HTTP 401/403). Periksa di AI Chat Full.".to_string()
        } else {
            "Invalid or unauthorized API key (HTTP 401/403). Check in full AI Chat.".to_string()
        };
    }
    let detail = parsed_msg
        .unwrap_or_else(|| body.chars().take(180).collect::<String>())
        .trim()
        .to_string();
    crate::http_guard::redact_url_secrets(&format!("HTTP {}: {}", status, detail))
}

pub fn send_prompt(raw_prompt: String, clipboard_context: Option<String>) {
    let clean_prompt = raw_prompt.trim().to_string();
    let clean_clip = clipboard_context
        .map(|s| s.trim().to_string())
        .filter(|s| !s.is_empty());
    if clean_prompt.is_empty() && clean_clip.is_none() {
        return;
    }

    let is_id = crate::native_settings_sync::is_language_id();
    let cfg = crate::native_stores::get_stores_snapshot().ai_chat_config;
    let (available, _, _) = discover_available_models(&cfg);

    let (provider, model_id, model_label, stream_id, conv_id, assistant_id, request_history) = {
        let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
        ensure_initialized_locked(&mut rt);
        resolve_active_model_locked(&mut rt, &available, &cfg);

        if rt.active_provider.is_empty() || rt.active_model_id.is_empty() {
            rt.error_banner = if is_id {
                "Belum ada API key AI yang terhubung. Klik tombol API Key untuk menghubungkan."
                    .to_string()
            } else {
                "No AI API key connected yet. Click Connect API Key to set one up.".to_string()
            };
            drop(rt);
            push_ai_chat_state_to_notch();
            return;
        }

        if let Ok(mut cguard) = cancel_mutex().lock() {
            if let Some(prev) = cguard.take() {
                prev.store(true, Ordering::SeqCst);
            }
        }

        let idx = ensure_active_conv_locked(&mut rt);
        let active_label = rt.active_model_label.clone();
        let active_prov = rt.active_provider.clone();
        let active_mid = rt.active_model_id.clone();

        let display_user_text = if clean_prompt.is_empty() {
            if is_id {
                "Ringkas teks papan klip ini.".to_string()
            } else {
                "Summarize this clipboard text.".to_string()
            }
        } else {
            clean_prompt.clone()
        };

        rt.last_raw_prompt = display_user_text.clone();
        rt.last_clip_context = clean_clip.clone();

        let conv = &mut rt.conversations[idx];
        for m in &mut conv.messages {
            m.is_streaming = false;
        }

        let mut model_history = conv.messages.clone();
        let prompt_for_api = if let Some(ref clip_text) = clean_clip {
            let clipped: String = clip_text.chars().take(4000).collect();
            if is_id {
                format!(
                    "[Konteks Papan Klip]:\n\"\"\"\n{}\n\"\"\"\n\nInstruksi: {}",
                    clipped, display_user_text
                )
            } else {
                format!(
                    "[Clipboard Context]:\n\"\"\"\n{}\n\"\"\"\n\nInstruction: {}",
                    clipped, display_user_text
                )
            }
        } else {
            display_user_text.clone()
        };

        model_history.push(NativeAiMessage {
            id: next_id("u"),
            role: "user".to_string(),
            content: prompt_for_api,
            model_name: String::new(),
            is_error: false,
            is_streaming: false,
            actions: Vec::new(),
        });

        let user_msg_display = if clean_clip.is_some() {
            format!("[Clipboard] {}", display_user_text)
        } else {
            display_user_text.clone()
        };

        if conv.messages.is_empty() {
            conv.title = title_from_prompt(&display_user_text, is_id);
        }
        conv.provider = active_prov.clone();
        conv.model_id = active_mid.clone();
        conv.updated_at_ms = crate::native_stores::now_epoch_ms();

        let assistant_id = next_id("a");
        conv.messages.push(NativeAiMessage {
            id: next_id("u"),
            role: "user".to_string(),
            content: user_msg_display,
            model_name: String::new(),
            is_error: false,
            is_streaming: false,
            actions: Vec::new(),
        });
        conv.messages.push(NativeAiMessage {
            id: assistant_id.clone(),
            role: "assistant".to_string(),
            content: String::new(),
            model_name: active_label.clone(),
            is_error: false,
            is_streaming: true,
            actions: Vec::new(),
        });
        if conv.messages.len() > MAX_MESSAGES_PER_CONV {
            let drop_n = conv.messages.len() - MAX_MESSAGES_PER_CONV;
            conv.messages.drain(0..drop_n);
        }

        let conv_id = conv.id.clone();
        if idx > 0 {
            let moved = rt.conversations.remove(idx);
            rt.conversations.insert(0, moved);
        }

        rt.active_stream_id = rt.active_stream_id.wrapping_add(1).max(1);
        rt.is_streaming = true;
        rt.error_banner.clear();

        (
            active_prov,
            active_mid,
            active_label,
            rt.active_stream_id,
            conv_id,
            assistant_id,
            model_history,
        )
    };

    push_ai_chat_state_to_notch();

    let cancel_flag = Arc::new(AtomicBool::new(false));
    if let Ok(mut cguard) = cancel_mutex().lock() {
        *cguard = Some(Arc::clone(&cancel_flag));
    }

    std::thread::spawn(move || {
        let api_key = if provider == "gili_free" {
            String::new()
        } else {
            resolve_effective_api_key(&provider, &model_id)
        };
        let custom_base = base_url_for_provider(&cfg, &provider);
        if provider != "gili_free" && api_key.is_empty() && !is_local_custom_endpoint(&custom_base)
        {
            finish_stream_with_error(
                stream_id,
                &conv_id,
                &assistant_id,
                if is_id {
                    "API key tidak ditemukan. Hubungkan API key di jendela AI Chat.".to_string()
                } else {
                    "API key not found. Connect your API key in the AI Chat window.".to_string()
                },
            );
            return;
        }

        let prepared = match build_provider_request(
            &provider,
            &model_id,
            &api_key,
            &cfg,
            &request_history,
            is_id,
        ) {
            Ok(p) => p,
            Err(e) => {
                finish_stream_with_error(stream_id, &conv_id, &assistant_id, e);
                return;
            }
        };

        if let Err(e) = crate::http_guard::validate_ai_url(&prepared.url) {
            finish_stream_with_error(stream_id, &conv_id, &assistant_id, e);
            return;
        }
        let clean_headers = match crate::http_guard::sanitize_headers(Some(prepared.headers)) {
            Ok(h) => h,
            Err(e) => {
                finish_stream_with_error(stream_id, &conv_id, &assistant_id, e);
                return;
            }
        };

        let agent = ureq::AgentBuilder::new()
            .redirects(0)
            .timeout_connect(Duration::from_secs(12))
            .timeout_read(Duration::from_secs(60))
            .timeout_write(Duration::from_secs(15))
            .build();

        let mut req = agent.post(&prepared.url);
        for (k, v) in clean_headers {
            req = req.set(&k, &v);
        }

        if cancel_flag.load(Ordering::SeqCst) {
            return;
        }

        match req.send_string(&prepared.body) {
            Ok(resp) => {
                let capped = resp
                    .into_reader()
                    .take(crate::http_guard::MAX_AI_STREAM_TOTAL_BYTES as u64);
                let mut reader = BufReader::new(capped);
                let mut filter = ThinkTagFilter::default();
                let mut full_raw_output = String::new();
                let mut last_push = Instant::now();
                let mut pushed_first = false;

                loop {
                    if cancel_flag.load(Ordering::SeqCst) {
                        break;
                    }
                    match crate::http_guard::read_bounded_line(
                        &mut reader,
                        crate::http_guard::MAX_AI_STREAM_LINE_BYTES,
                    ) {
                        Ok(Some(line)) => {
                            let trimmed = line.trim();
                            if !trimmed.starts_with("data:") {
                                continue;
                            }
                            let data_str = trimmed[5..].trim();
                            match parse_sse_text_delta(prepared.dialect, data_str) {
                                Ok(Some(raw_chunk)) => {
                                    let clean_chunk = filter.push(&raw_chunk);
                                    if !clean_chunk.is_empty() {
                                        full_raw_output.push_str(&clean_chunk);
                                        if !pushed_first
                                            || last_push.elapsed()
                                                >= Duration::from_millis(STREAM_PUSH_INTERVAL_MS)
                                        {
                                            let (display_so_far, _) =
                                                extract_and_strip_gili_actions(&full_raw_output);
                                            set_stream_content(
                                                stream_id,
                                                &conv_id,
                                                &assistant_id,
                                                &display_so_far,
                                            );
                                            push_ai_chat_state_to_notch();
                                            last_push = Instant::now();
                                            pushed_first = true;
                                        }
                                    }
                                }
                                Ok(None) => {}
                                Err(err_msg) => {
                                    finish_stream_with_error(
                                        stream_id,
                                        &conv_id,
                                        &assistant_id,
                                        crate::http_guard::redact_url_secrets(&err_msg),
                                    );
                                    return;
                                }
                            }
                        }
                        Ok(None) => break,
                        Err(e) => {
                            if !cancel_flag.load(Ordering::SeqCst) {
                                finish_stream_with_error(
                                    stream_id,
                                    &conv_id,
                                    &assistant_id,
                                    crate::http_guard::redact_url_secrets(&e),
                                );
                                return;
                            }
                            break;
                        }
                    }
                }

                let tail = filter.flush();
                if !tail.is_empty() {
                    full_raw_output.push_str(&tail);
                }

                let (clean_final, raw_actions) = extract_and_strip_gili_actions(&full_raw_output);
                let executed_actions = if !raw_actions.is_empty() && !cancel_flag.load(Ordering::SeqCst) {
                    execute_gili_actions(&raw_actions, is_id)
                } else {
                    Vec::new()
                };

                let est_output_tokens = estimate_tokens(&full_raw_output);
                record_native_usage(&provider, &model_id, &model_label, prepared.est_input_tokens, est_output_tokens);

                finish_stream_success(
                    stream_id,
                    &conv_id,
                    &assistant_id,
                    &clean_final,
                    executed_actions,
                    &model_label,
                    is_id,
                );
            }
            Err(ureq::Error::Status(status, resp)) => {
                if !cancel_flag.load(Ordering::SeqCst) {
                    let body = resp.into_string().unwrap_or_default();
                    finish_stream_with_error(
                        stream_id,
                        &conv_id,
                        &assistant_id,
                        friendly_http_error(status, &body, is_id),
                    );
                }
            }
            Err(e) => {
                if !cancel_flag.load(Ordering::SeqCst) {
                    finish_stream_with_error(
                        stream_id,
                        &conv_id,
                        &assistant_id,
                        crate::http_guard::redact_url_secrets(&format!("Network error: {}", e)),
                    );
                }
            }
        }
    });
}

fn record_native_usage(
    provider: &str,
    model_id: &str,
    model_name: &str,
    input_tokens: u64,
    output_tokens: u64,
) {
    if provider == "gili_free" || (input_tokens == 0 && output_tokens == 0) {
        return;
    }
    let event_payload = json!({
        "provider": provider,
        "modelId": model_id,
        "modelName": model_name,
        "inputTokens": input_tokens,
        "outputTokens": output_tokens,
        "timestampMs": crate::native_stores::now_epoch_ms(),
    });
    let _ = crate::native_stores::mutate_stores_and_save(|s| {
        let mut arr = s.ai_chat_usage_queue.as_array().cloned().unwrap_or_default();
        arr.push(event_payload.clone());
        if arr.len() > 100 {
            let drop_n = arr.len() - 100;
            arr.drain(0..drop_n);
        }
        s.ai_chat_usage_queue = Value::Array(arr);
        true
    });
    if let Some(app) = crate::taskbar_sidecar::sidecar_app_handle() {
        use tauri::Emitter;
        let _ = app.emit("ai-native-usage-recorded", event_payload);
    }
}

fn set_stream_content(stream_id: u64, conv_id: &str, assistant_id: &str, content: &str) {
    let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
    if rt.active_stream_id != stream_id {
        return;
    }
    if let Some(conv) = rt.conversations.iter_mut().find(|c| c.id == conv_id) {
        if let Some(msg) = conv.messages.iter_mut().rev().find(|m| m.id == assistant_id) {
            msg.content = content.to_string();
        }
    }
}

fn finish_stream_success(
    stream_id: u64,
    conv_id: &str,
    assistant_id: &str,
    clean_content: &str,
    actions: Vec<ExecutedNotchAction>,
    model_label: &str,
    is_id: bool,
) {
    let result = {
        let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
        if rt.active_stream_id != stream_id {
            return;
        }
        rt.is_streaming = false;
        let now = crate::native_stores::now_epoch_ms();
        if let Some(conv) = rt.conversations.iter_mut().find(|c| c.id == conv_id) {
            conv.updated_at_ms = now;
            if let Some(msg) = conv.messages.iter_mut().rev().find(|m| m.id == assistant_id) {
                msg.is_streaming = false;
                msg.model_name = model_label.to_string();
                msg.actions = actions;
                if clean_content.trim().is_empty() && msg.actions.is_empty() {
                    msg.content = if is_id {
                        "(Tidak ada respons dari model)".to_string()
                    } else {
                        "(No response from model)".to_string()
                    };
                } else {
                    msg.content = clean_content.to_string();
                }
            }
        }
        let idx = ensure_active_conv_locked(&mut rt);
        (rt.conversations.clone(), rt.conversations[idx].messages.clone())
    };
    persist_conversations(&result.0, &result.1, true);
    push_ai_chat_state_to_notch();
}

fn finish_stream_with_error(
    stream_id: u64,
    conv_id: &str,
    assistant_id: &str,
    error_text: String,
) {
    let result = {
        let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
        if rt.active_stream_id != stream_id {
            return;
        }
        rt.is_streaming = false;
        let now = crate::native_stores::now_epoch_ms();
        if let Some(conv) = rt.conversations.iter_mut().find(|c| c.id == conv_id) {
            conv.updated_at_ms = now;
            if let Some(msg) = conv.messages.iter_mut().rev().find(|m| m.id == assistant_id) {
                msg.is_streaming = false;
                if msg.content.trim().is_empty() {
                    msg.content = error_text;
                    msg.is_error = true;
                } else {
                    rt.error_banner = error_text;
                }
            }
        }
        let idx = ensure_active_conv_locked(&mut rt);
        (rt.conversations.clone(), rt.conversations[idx].messages.clone())
    };
    persist_conversations(&result.0, &result.1, true);
    push_ai_chat_state_to_notch();
}

#[tauri::command]
pub fn get_native_ai_chat_sync_bundle() -> Value {
    let stores = crate::native_stores::get_stores_snapshot();
    let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
    ensure_initialized_locked(&mut rt);
    let convs: Vec<NativeAiConversation> = rt
        .conversations
        .iter()
        .filter(|c| !c.messages.is_empty())
        .cloned()
        .collect();
    json!({
        "activeConversationId": rt.active_conv_id,
        "activeProvider": rt.active_provider,
        "activeModelId": rt.active_model_id,
        "activeModelLabel": rt.active_model_label,
        "conversations": convs,
        "usageQueue": stores.ai_chat_usage_queue,
    })
}

#[tauri::command]
pub fn consume_native_ai_usage_queue() -> Value {
    let mut popped = Value::Array(Vec::new());
    let _ = crate::native_stores::mutate_stores_and_save(|s| {
        if s.ai_chat_usage_queue.as_array().is_some_and(|a| !a.is_empty()) {
            popped = std::mem::replace(&mut s.ai_chat_usage_queue, Value::Array(Vec::new()));
            return true;
        }
        false
    });
    popped
}

#[tauri::command]
pub fn sync_webview_ai_conversations(conversations: Vec<NativeAiConversation>, active_id: Option<String>) {
    let snapshot = {
        let mut rt = runtime_mutex().lock().unwrap_or_else(|e| e.into_inner());
        ensure_initialized_locked(&mut rt);
        if rt.is_streaming {
            return;
        }

        // Merge incoming WebView conversations by id using newest updated_at_ms
        let mut by_id: HashMap<String, NativeAiConversation> = HashMap::new();
        for c in rt.conversations.drain(..) {
            if !c.messages.is_empty() {
                by_id.insert(c.id.clone(), c);
            }
        }
        for mut inc in conversations {
            if inc.messages.is_empty() || inc.id.trim().is_empty() {
                continue;
            }
            for m in &mut inc.messages {
                m.is_streaming = false;
            }
            if inc.messages.len() > MAX_MESSAGES_PER_CONV {
                let drop_n = inc.messages.len() - MAX_MESSAGES_PER_CONV;
                inc.messages.drain(0..drop_n);
            }
            let replace = match by_id.get(&inc.id) {
                None => true,
                Some(existing) => {
                    inc.updated_at_ms > existing.updated_at_ms
                        || (inc.updated_at_ms == existing.updated_at_ms
                            && inc.messages.len() > existing.messages.len())
                }
            };
            if replace {
                by_id.insert(inc.id.clone(), inc);
            }
        }

        let mut merged: Vec<NativeAiConversation> = by_id.into_values().collect();
        merged.sort_by(|a, b| b.updated_at_ms.cmp(&a.updated_at_ms));
        merged.truncate(MAX_CONVERSATIONS);
        rt.conversations = merged;
        if let Some(aid) = active_id.filter(|s| !s.trim().is_empty()) {
            if rt.conversations.iter().any(|c| c.id == aid) {
                rt.active_conv_id = aid;
            }
        }
        let idx = ensure_active_conv_locked(&mut rt);
        (rt.conversations.clone(), rt.conversations[idx].messages.clone())
    };
    persist_conversations(&snapshot.0, &snapshot.1, false);
    push_ai_chat_state_to_notch();
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_think_tag_filter_strips_reasoning_across_split_chunks() {
        let mut f = ThinkTagFilter::default();
        let mut out = String::new();
        out.push_str(&f.push("Hello <thi"));
        out.push_str(&f.push("nk>secret plan</th"));
        out.push_str(&f.push("ink>World!"));
        out.push_str(&f.flush());
        assert_eq!(out, "Hello World!");
    }

    #[test]
    fn test_sha256_and_hmac_vectors() {
        let digest = to_hex_lower(&sha256(b"abc"));
        assert_eq!(
            digest,
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
        );
        let mac = to_hex_lower(&hmac_sha256(b"Jefe", b"what do ya want for nothing?"));
        assert_eq!(
            mac,
            "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"
        );
    }

    #[test]
    fn test_sse_parsers_for_all_three_dialects() {
        let oa = parse_sse_text_delta(
            ApiDialect::OpenAiCompat,
            r#"{"choices":[{"delta":{"content":"Halo"}}]}"#,
        )
        .unwrap();
        assert_eq!(oa.as_deref(), Some("Halo"));

        let cl = parse_sse_text_delta(
            ApiDialect::Anthropic,
            r#"{"type":"content_block_delta","delta":{"type":"text_delta","text":"Hi Claude"}}"#,
        )
        .unwrap();
        assert_eq!(cl.as_deref(), Some("Hi Claude"));

        let gm = parse_sse_text_delta(
            ApiDialect::Gemini,
            r#"{"candidates":[{"content":{"parts":[{"text":"thinking","thought":true},{"text":"Gemini OK"}]}}]}"#,
        )
        .unwrap();
        assert_eq!(gm.as_deref(), Some("Gemini OK"));
    }
}
