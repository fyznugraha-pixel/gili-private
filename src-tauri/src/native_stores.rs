use serde::{Deserialize, Serialize};
use serde_json::{json, Value};
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::{Mutex, OnceLock};
use std::time::{SystemTime, UNIX_EPOCH};

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
pub enum PomodoroMode {
    Focus,
    ShortBreak,
    LongBreak,
}

impl Default for PomodoroMode {
    fn default() -> Self {
        Self::Focus
    }
}

fn default_true() -> bool {
    true
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct PomodoroState {
    pub mode: PomodoroMode,
    pub focus_sec: u32,
    pub short_break_sec: u32,
    pub long_break_sec: u32,
    pub remaining_sec: u32,
    pub is_running: bool,
    pub cycle_session: u32,
    pub sessions_per_cycle: u32,
    pub last_tick_epoch_ms: u64,
    #[serde(default)]
    pub auto_start_next: bool,
    #[serde(default = "default_true")]
    pub sound_on_complete: bool,
    #[serde(default = "default_true")]
    pub show_idle_timer: bool,
    #[serde(default)]
    pub mute_notifs_on_focus: bool,
    #[serde(default)]
    pub completed_sessions_today: u32,
    #[serde(default)]
    pub focus_minutes_today: u32,
}

impl Default for PomodoroState {
    fn default() -> Self {
        Self {
            mode: PomodoroMode::Focus,
            focus_sec: 25 * 60,
            short_break_sec: 5 * 60,
            long_break_sec: 15 * 60,
            remaining_sec: 25 * 60,
            is_running: false,
            cycle_session: 1,
            sessions_per_cycle: 4,
            last_tick_epoch_ms: 0,
            auto_start_next: false,
            sound_on_complete: true,
            show_idle_timer: true,
            mute_notifs_on_focus: false,
            completed_sessions_today: 0,
            focus_minutes_today: 0,
        }
    }
}

impl PomodoroState {
    pub fn total_sec_for(&self, mode: &PomodoroMode) -> u32 {
        match mode {
            PomodoroMode::Focus => self.focus_sec.max(60),
            PomodoroMode::ShortBreak => self.short_break_sec.max(60),
            PomodoroMode::LongBreak => self.long_break_sec.max(60),
        }
    }

    pub fn set_mode(&mut self, mode: PomodoroMode) {
        self.mode = mode.clone();
        self.is_running = false;
        self.remaining_sec = self.total_sec_for(&mode);
        self.last_tick_epoch_ms = 0;
    }

    pub fn toggle(&mut self, now_ms: u64) {
        self.is_running = !self.is_running;
        self.last_tick_epoch_ms = if self.is_running { now_ms } else { 0 };
    }

    pub fn reset(&mut self) {
        self.is_running = false;
        self.remaining_sec = self.total_sec_for(&self.mode);
        self.last_tick_epoch_ms = 0;
    }

    /// Advances the authoritative Pomodoro clock using elapsed wall time (no drift).
    /// Returns true if state changed (including phase completion).
    pub fn tick_to(&mut self, now_ms: u64) -> bool {
        if !self.is_running {
            return false;
        }
        if self.last_tick_epoch_ms == 0 || now_ms <= self.last_tick_epoch_ms {
            self.last_tick_epoch_ms = now_ms;
            return false;
        }
        let elapsed_sec = ((now_ms - self.last_tick_epoch_ms) / 1000) as u32;
        if elapsed_sec == 0 {
            return false;
        }
        self.last_tick_epoch_ms += (elapsed_sec as u64) * 1000;
        if elapsed_sec < self.remaining_sec {
            self.remaining_sec -= elapsed_sec;
            return true;
        }

        // Current phase finished: transition cleanly to next phase
        self.is_running = false;
        self.last_tick_epoch_ms = 0;
        match self.mode {
            PomodoroMode::Focus => {
                if self.cycle_session >= self.sessions_per_cycle.max(1) {
                    self.mode = PomodoroMode::LongBreak;
                    self.cycle_session = 1;
                } else {
                    self.mode = PomodoroMode::ShortBreak;
                    self.cycle_session += 1;
                }
            }
            PomodoroMode::ShortBreak | PomodoroMode::LongBreak => {
                self.mode = PomodoroMode::Focus;
            }
        }
        self.remaining_sec = self.total_sec_for(&self.mode);
        true
    }
}

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
#[serde(rename_all = "camelCase")]
pub struct NativeUnifiedStores {
    pub schema_version: u32,
    pub pomodoro: PomodoroState,
    #[serde(default)]
    pub todos: Value,
    #[serde(default)]
    pub water: Value,
    #[serde(default)]
    pub habit: Value,
    #[serde(default)]
    pub notes: Value,
    #[serde(default)]
    pub clipboard: Value,
    #[serde(default)]
    pub shelf: Value,
    #[serde(default)]
    pub prayer: Value,
    #[serde(default)]
    pub notch_config: Value,
    #[serde(default)]
    pub ai_chat_config: Value,
    #[serde(default)]
    pub ai_chat_messages: Value,
    #[serde(default)]
    pub ai_chat_conversations: Value,
    #[serde(default)]
    pub ai_chat_usage_queue: Value,
}

static UNIFIED_STORE: OnceLock<Mutex<NativeUnifiedStores>> = OnceLock::new();
static STORES_WRITE_LOCK: Mutex<()> = Mutex::new(());
static STORES_WRITE_SEQ: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);

pub fn now_epoch_ms() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_millis() as u64)
        .unwrap_or(0)
}

fn default_stores_path() -> PathBuf {
    if let Ok(appdata) = std::env::var("APPDATA") {
        if !appdata.trim().is_empty() {
            return PathBuf::from(appdata)
                .join("com.faiz.notch")
                .join("stores")
                .join("gili_unified_stores.json");
        }
    }
    std::env::temp_dir().join("gili_unified_stores.json")
}

pub fn load_stores_from_path(path: &Path) -> NativeUnifiedStores {
    match fs::read_to_string(path) {
        Ok(raw) => serde_json::from_str::<NativeUnifiedStores>(&raw).unwrap_or_else(|_| {
            NativeUnifiedStores {
                schema_version: 1,
                ..Default::default()
            }
        }),
        Err(_) => NativeUnifiedStores {
            schema_version: 1,
            ..Default::default()
        },
    }
}

pub fn save_stores_to_path(path: &Path, stores: &NativeUnifiedStores) -> Result<(), String> {
    let _write_guard = STORES_WRITE_LOCK.lock().unwrap_or_else(|e| e.into_inner());
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent).map_err(|e| format!("create_dir_all failed: {}", e))?;
    }
    let body = serde_json::to_string_pretty(stores)
        .map_err(|e| format!("serialize unified stores failed: {}", e))?;
    let seq = STORES_WRITE_SEQ.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
    let tmp = path.with_extension(format!("json.{}.{}.tmp", std::process::id(), seq));
    fs::write(&tmp, body.as_bytes()).map_err(|e| format!("write tmp failed: {}", e))?;
    #[cfg(windows)]
    {
        use std::os::windows::ffi::OsStrExt;
        use windows::core::PCWSTR;
        use windows::Win32::Storage::FileSystem::{MoveFileExW, MOVEFILE_REPLACE_EXISTING};
        let src_w: Vec<u16> = tmp.as_os_str().encode_wide().chain(std::iter::once(0)).collect();
        let dst_w: Vec<u16> = path.as_os_str().encode_wide().chain(std::iter::once(0)).collect();
        if let Err(e) = unsafe {
            MoveFileExW(PCWSTR(src_w.as_ptr()), PCWSTR(dst_w.as_ptr()), MOVEFILE_REPLACE_EXISTING)
        } {
            let _ = fs::remove_file(&tmp);
            return Err(format!("MoveFileExW failed: {}", e));
        }
    }
    #[cfg(not(windows))]
    {
        fs::rename(&tmp, path).map_err(|e| format!("rename tmp failed: {}", e))?;
    }
    Ok(())
}

fn store_mutex() -> &'static Mutex<NativeUnifiedStores> {
    UNIFIED_STORE.get_or_init(|| Mutex::new(load_stores_from_path(&default_stores_path())))
}

pub fn get_stores_snapshot() -> NativeUnifiedStores {
    let mut guard = store_mutex().lock().unwrap_or_else(|e| e.into_inner());
    guard.pomodoro.tick_to(now_epoch_ms());
    guard.clone()
}

pub fn mutate_stores_and_save<F>(f: F) -> Result<NativeUnifiedStores, String>
where
    F: FnOnce(&mut NativeUnifiedStores) -> bool,
{
    let (changed, snapshot) = {
        let mut guard = store_mutex().lock().unwrap_or_else(|e| e.into_inner());
        guard.schema_version = 1;
        let dirty = f(&mut guard);
        (dirty, guard.clone())
    };
    if changed {
        save_stores_to_path(&default_stores_path(), &snapshot)?;
    }
    Ok(snapshot)
}

pub fn update_store_section(section: &str, payload: Value) -> Result<NativeUnifiedStores, String> {
    let snapshot = {
        let mut guard = store_mutex().lock().unwrap_or_else(|e| e.into_inner());
        guard.schema_version = 1;
        match section {
            "todos" => guard.todos = payload,
            "pomodoro" => {
                if let Some(obj) = payload.as_object() {
                    if let Some(m) = obj.get("mode").and_then(|v| v.as_str()) {
                        guard.pomodoro.mode = match m {
                            "short_break" | "shortbreak" => PomodoroMode::ShortBreak,
                            "long_break" | "longbreak" => PomodoroMode::LongBreak,
                            _ => PomodoroMode::Focus,
                        };
                    }
                    if let Some(v) = obj.get("focusSec").and_then(|v| v.as_u64()) {
                        guard.pomodoro.focus_sec = (v as u32).clamp(60, 5400);
                    }
                    if let Some(v) = obj.get("shortBreakSec").and_then(|v| v.as_u64()) {
                        guard.pomodoro.short_break_sec = (v as u32).clamp(60, 1800);
                    }
                    if let Some(v) = obj.get("longBreakSec").and_then(|v| v.as_u64()) {
                        guard.pomodoro.long_break_sec = (v as u32).clamp(300, 3600);
                    }
                    if let Some(v) = obj.get("remainingSec").and_then(|v| v.as_u64()) {
                        guard.pomodoro.remaining_sec = v as u32;
                    }
                    if let Some(v) = obj.get("isRunning").and_then(|v| v.as_bool()) {
                        guard.pomodoro.is_running = v;
                        guard.pomodoro.last_tick_epoch_ms = if v { now_epoch_ms() } else { 0 };
                    }
                    if let Some(v) = obj.get("cycleSession").and_then(|v| v.as_u64()) {
                        guard.pomodoro.cycle_session = (v as u32).max(1);
                    }
                    if let Some(v) = obj.get("sessionsPerCycle").and_then(|v| v.as_u64()) {
                        guard.pomodoro.sessions_per_cycle = (v as u32).clamp(2, 8);
                    }
                    if let Some(v) = obj.get("autoStartNext").and_then(|v| v.as_bool()) {
                        guard.pomodoro.auto_start_next = v;
                    }
                    if let Some(v) = obj.get("soundOnComplete").and_then(|v| v.as_bool()) {
                        guard.pomodoro.sound_on_complete = v;
                    }
                    if let Some(v) = obj.get("showIdleTimer").and_then(|v| v.as_bool()) {
                        guard.pomodoro.show_idle_timer = v;
                    }
                    if let Some(v) = obj.get("muteNotifsOnFocus").and_then(|v| v.as_bool()) {
                        guard.pomodoro.mute_notifs_on_focus = v;
                    }
                    if let Some(v) = obj.get("completedSessionsToday").and_then(|v| v.as_u64()) {
                        guard.pomodoro.completed_sessions_today = v as u32;
                    }
                    if let Some(v) = obj.get("focusMinutesToday").and_then(|v| v.as_u64()) {
                        guard.pomodoro.focus_minutes_today = v as u32;
                    }
                }
            }
            "water" => guard.water = payload,
            "habit" => guard.habit = payload,
            "notes" => guard.notes = payload,
            "clipboard" => guard.clipboard = payload,
            "shelf" => guard.shelf = payload,
            "prayer" => guard.prayer = payload,
            "notch_config" => guard.notch_config = payload,
            "ai_chat_config" => guard.ai_chat_config = payload,
            "ai_chat_messages" => guard.ai_chat_messages = payload,
            "ai_chat_conversations" => guard.ai_chat_conversations = payload,
            "ai_chat_usage_queue" => guard.ai_chat_usage_queue = payload,
            _ => return Err(format!("Unknown store section: {}", section)),
        }
        guard.clone()
    };
    save_stores_to_path(&default_stores_path(), &snapshot)?;
    if matches!(section, "todos" | "notes" | "shelf" | "habit" | "prayer") {
        crate::desktop_widgets_bridge::sync_native_stores_to_widgets();
    }
    if matches!(section, "todos" | "pomodoro" | "water" | "prayer") {
        crate::standby_window::native_bridge::push_native_standby_data_now();
    }
    if section == "ai_chat_config" {
        crate::native_ai_chat::on_external_config_updated();
    }
    Ok(snapshot)
}

pub fn apply_pomodoro_command(cmd: &str) -> Result<PomodoroState, String> {
    let (pomo, snapshot) = {
        let mut guard = store_mutex().lock().unwrap_or_else(|e| e.into_inner());
        let now = now_epoch_ms();
        guard.pomodoro.tick_to(now);
        match cmd {
            "toggle" => guard.pomodoro.toggle(now),
            "reset" => guard.pomodoro.reset(),
            "mode:focus" => guard.pomodoro.set_mode(PomodoroMode::Focus),
            "mode:short_break" => guard.pomodoro.set_mode(PomodoroMode::ShortBreak),
            "mode:long_break" => guard.pomodoro.set_mode(PomodoroMode::LongBreak),
            _ => return Err(format!("Unknown pomodoro command: {}", cmd)),
        }
        (guard.pomodoro.clone(), guard.clone())
    };
    let _ = save_stores_to_path(&default_stores_path(), &snapshot);
    crate::standby_window::native_bridge::push_native_standby_data_now();
    Ok(pomo)
}

pub fn is_native_notch_enabled_from_env() -> bool {
    match std::env::var("GILI_NOTCH_RENDERER") {
        Ok(raw) => {
            let v = raw.trim().to_ascii_lowercase();
            !(v == "webview" || v == "legacy" || v == "react" || v == "false" || v == "0")
        }
        Err(_) => true,
    }
}

#[tauri::command]
pub fn get_native_unified_stores() -> Value {
    serde_json::to_value(get_stores_snapshot()).unwrap_or_else(|_| json!({}))
}

#[tauri::command]
pub fn sync_native_unified_store_section(section: String, payload: Value) -> Result<bool, String> {
    update_store_section(&section, payload)?;
    Ok(true)
}

#[tauri::command]
pub fn get_notch_renderer_mode() -> String {
    crate::taskbar_sidecar_notch::get_notch_renderer_mode_str().to_string()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_pomodoro_state_machine_and_phase_transition() {
        let mut p = PomodoroState::default();
        assert_eq!(p.mode, PomodoroMode::Focus);
        assert_eq!(p.remaining_sec, 1500);

        p.toggle(10_000);
        assert!(p.is_running);
        assert!(p.tick_to(25_000));
        assert_eq!(p.remaining_sec, 1485);

        // Complete focus session -> auto-transitions to ShortBreak & increments cycle
        assert!(p.tick_to(25_000 + 1_500_000));
        assert!(!p.is_running);
        assert_eq!(p.mode, PomodoroMode::ShortBreak);
        assert_eq!(p.cycle_session, 2);
        assert_eq!(p.remaining_sec, 300);

        p.set_mode(PomodoroMode::LongBreak);
        assert_eq!(p.remaining_sec, 900);
    }

    #[test]
    fn test_unified_store_atomic_roundtrip() {
        let tmp = std::env::temp_dir().join(format!(
            "gili_unified_store_test_{}.json",
            std::process::id()
        ));
        let mut s = NativeUnifiedStores {
            schema_version: 1,
            todos: json!([{ "id": "t1", "text": "Native Notch", "completed": false }]),
            water: json!({ "todayMl": 1500, "goalMl": 3000 }),
            ..Default::default()
        };
        s.pomodoro.set_mode(PomodoroMode::ShortBreak);
        save_stores_to_path(&tmp, &s).expect("save should succeed");
        let loaded = load_stores_from_path(&tmp);
        assert_eq!(loaded.schema_version, 1);
        assert_eq!(loaded.pomodoro.mode, PomodoroMode::ShortBreak);
        assert_eq!(loaded.todos[0]["id"], "t1");
        assert_eq!(loaded.water["todayMl"], 1500);
        let _ = fs::remove_file(&tmp);
    }
}
