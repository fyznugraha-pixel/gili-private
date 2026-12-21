use serde_json::{json, Map, Value};
use std::collections::HashSet;
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Condvar, Mutex, OnceLock};
use std::time::Duration;
use tauri::{AppHandle, Emitter};
use tauri_plugin_store::StoreExt;

static SETTINGS_CACHE: OnceLock<Mutex<Map<String, Value>>> = OnceLock::new();
static SETTINGS_APP_HANDLE: OnceLock<AppHandle> = OnceLock::new();
static SETTINGS_WRITE_LOCK: Mutex<()> = Mutex::new(());
static SETTINGS_WRITE_SEQ: AtomicU64 = AtomicU64::new(0);
static SETTINGS_RESET_GEN: AtomicU64 = AtomicU64::new(0);
// Lock ordering whenever multiple locks are held:
//   SETTINGS_WRITE_LOCK -> SETTINGS_CACHE -> PENDING_PERSIST
static PENDING_PERSIST: OnceLock<(Mutex<HashSet<String>>, Condvar)> = OnceLock::new();
static PERSIST_WORKER_STARTED: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);

fn pending_persist_signal() -> &'static (Mutex<HashSet<String>>, Condvar) {
    PENDING_PERSIST.get_or_init(|| (Mutex::new(HashSet::new()), Condvar::new()))
}

fn ensure_persist_worker_started() {
    if PERSIST_WORKER_STARTED.swap(true, Ordering::SeqCst) {
        return;
    }
    let _ = std::thread::Builder::new()
        .name("gili_settings_persist".into())
        .spawn(|| {
            let (lock, cvar) = pending_persist_signal();
            loop {
                let mut guard = lock.lock().unwrap_or_else(|e| e.into_inner());
                while guard.is_empty() {
                    guard = cvar.wait(guard).unwrap_or_else(|e| e.into_inner());
                }
                let gen_before = SETTINGS_RESET_GEN.load(Ordering::Acquire);
                drop(guard);
                // Coalesce rapid bursts (e.g. opacity/blur slider drags) into a single disk write
                std::thread::sleep(Duration::from_millis(120));
                persist_merged_settings_inner(&[], false, Some(gen_before));
            }
        });
}

pub fn set_settings_app_handle(app: AppHandle) {
    let _ = SETTINGS_APP_HANDLE.set(app);
}

pub fn settings_json_path() -> PathBuf {
    if let Ok(appdata) = std::env::var("APPDATA") {
        if !appdata.trim().is_empty() {
            return PathBuf::from(appdata)
                .join("com.faiz.notch")
                .join("settings.json");
        }
    }
    std::env::temp_dir().join("gili_settings.json")
}

fn try_load_map_from_disk(path: &Path) -> Option<Map<String, Value>> {
    if !path.exists() {
        return Some(Map::new());
    }
    for attempt in 0..4 {
        if let Ok(raw) = fs::read_to_string(path) {
            if raw.trim().is_empty() {
                if attempt < 3 {
                    std::thread::sleep(std::time::Duration::from_millis(15));
                    continue;
                }
                return None;
            }
            if let Ok(Value::Object(obj)) = serde_json::from_str::<Value>(&raw) {
                return Some(obj);
            }
        }
        if attempt < 3 {
            std::thread::sleep(std::time::Duration::from_millis(15));
        }
    }
    // File exists but remained unreadable/corrupt; back up before returning None so we don't silently wipe it.
    if let Ok(meta) = fs::metadata(path) {
        if meta.len() > 2 {
            let bak = path.with_extension("json.corrupt.bak");
            let _ = fs::copy(path, &bak);
        }
    }
    None
}

fn load_map_from_disk(path: &Path) -> Map<String, Value> {
    try_load_map_from_disk(path).unwrap_or_default()
}

fn save_map_to_disk_unlocked(path: &Path, map: &Map<String, Value>) {
    if let Some(parent) = path.parent() {
        let _ = fs::create_dir_all(parent);
    }
    let Ok(body) = serde_json::to_string_pretty(&Value::Object(map.clone())) else {
        return;
    };
    let seq = SETTINGS_WRITE_SEQ.fetch_add(1, Ordering::Relaxed);
    let tmp = path.with_extension(format!("json.{}.{}.tmp", std::process::id(), seq));
    if fs::write(&tmp, body.as_bytes()).is_ok() {
        #[cfg(windows)]
        {
            use std::os::windows::ffi::OsStrExt;
            use windows::core::PCWSTR;
            use windows::Win32::Storage::FileSystem::{MoveFileExW, MOVEFILE_REPLACE_EXISTING};
            let src_w: Vec<u16> = tmp.as_os_str().encode_wide().chain(std::iter::once(0)).collect();
            let dst_w: Vec<u16> = path.as_os_str().encode_wide().chain(std::iter::once(0)).collect();
            let mut moved = false;
            for attempt in 0..4 {
                moved = unsafe {
                    MoveFileExW(PCWSTR(src_w.as_ptr()), PCWSTR(dst_w.as_ptr()), MOVEFILE_REPLACE_EXISTING).is_ok()
                };
                if moved {
                    break;
                }
                if attempt < 3 {
                    std::thread::sleep(std::time::Duration::from_millis(12));
                }
            }
            if !moved {
                let _ = fs::remove_file(&tmp);
            }
        }
        #[cfg(not(windows))]
        {
            let _ = fs::rename(&tmp, path);
        }
    }
}

fn persist_merged_settings(updated_keys: &[(String, Value)]) {
    persist_merged_settings_inner(updated_keys, true, None);
}

/// Drains dirty keys atomically under SETTINGS_WRITE_LOCK -> SETTINGS_CACHE -> PENDING_PERSIST
/// so concurrent writers never revert newer cache values to stale snapshots.
fn persist_merged_settings_inner(
    direct_keys: &[(String, Value)],
    force_write: bool,
    expected_reset_gen: Option<u64>,
) {
    let _write_guard = SETTINGS_WRITE_LOCK.lock().unwrap_or_else(|e| e.into_inner());
    if let Some(expected) = expected_reset_gen {
        if SETTINGS_RESET_GEN.load(Ordering::Acquire) != expected {
            return;
        }
    }
    let path = settings_json_path();

    // Read plugin-store entries before locking SETTINGS_CACHE to avoid nesting plugin-store locks.
    let plugin_store = SETTINGS_APP_HANDLE
        .get()
        .and_then(|app| app.store("settings.json").ok());
    let plugin_entries: Vec<(String, Value)> = plugin_store
        .as_ref()
        .map(|st| st.entries())
        .unwrap_or_default();

    let (merged, updates_for_plugin_store) = {
        let mut guard = cache().lock().unwrap_or_else(|e| e.into_inner());
        let mut dirty_keys: HashSet<String> = if let Some((lock, _)) = PENDING_PERSIST.get() {
            let mut g = lock.lock().unwrap_or_else(|e| e.into_inner());
            std::mem::take(&mut *g)
        } else {
            HashSet::new()
        };

        for (k, v) in direct_keys {
            guard.insert(k.clone(), v.clone());
            dirty_keys.insert(k.clone());
        }
        if dirty_keys.is_empty() && !force_write {
            return;
        }

        // Pull JS-written store keys without overwriting dirty keys owned by Rust.
        for (k, v) in plugin_entries {
            if !dirty_keys.contains(&k) {
                guard.insert(k, v);
            }
        }

        let updates: Vec<(String, Value)> = dirty_keys
            .iter()
            .filter_map(|k| guard.get(k).map(|v| (k.clone(), v.clone())))
            .collect();
        (guard.clone(), updates)
    };

    if let Some(ref st) = plugin_store {
        for (k, v) in &updates_for_plugin_store {
            if st.get(k).as_ref() != Some(v) {
                st.set(k.clone(), v.clone());
            }
        }
    }

    save_map_to_disk_unlocked(&path, &merged);
}

pub fn flush_settings_to_disk() {
    persist_merged_settings_inner(&[], true, None);
}

/// Cancels queued debounced writes and bumps reset generation so sleeping persist workers
/// never resurrect pre-reset settings onto disk.
fn discard_pending_persist(clear_cache: bool) {
    let _write_guard = SETTINGS_WRITE_LOCK.lock().unwrap_or_else(|e| e.into_inner());
    SETTINGS_RESET_GEN.fetch_add(1, Ordering::SeqCst);
    let mut guard = cache().lock().unwrap_or_else(|e| e.into_inner());
    if clear_cache {
        guard.clear();
    }
    if let Some((lock, _)) = PENDING_PERSIST.get() {
        lock.lock().unwrap_or_else(|e| e.into_inner()).clear();
    }
}

#[tauri::command]
pub async fn flush_all_settings() -> bool {
    let _ = tauri::async_runtime::spawn_blocking(flush_settings_to_disk).await;
    true
}

/// Native taskbar edits (module view toggles, reorder) only land in this cache, so the settings
/// window reads it before editing modules instead of trusting its own possibly stale copy.
#[tauri::command]
pub fn get_navbar_config_snapshot() -> Option<Value> {
    if !crate::taskbar_sidecar::is_cpp_sidecar_mode() {
        return None;
    }
    get_setting("opt_navbar_config")
}

fn cache() -> &'static Mutex<Map<String, Value>> {
    SETTINGS_CACHE.get_or_init(|| Mutex::new(load_map_from_disk(&settings_json_path())))
}

pub fn get_cached_settings_snapshot() -> Map<String, Value> {
    cache().lock().unwrap_or_else(|e| e.into_inner()).clone()
}

pub fn reload_settings_from_disk() -> Map<String, Value> {
    if let Some(loaded) = try_load_map_from_disk(&settings_json_path()) {
        let mut guard = cache().lock().unwrap_or_else(|e| e.into_inner());
        *guard = loaded.clone();
        loaded
    } else {
        cache().lock().unwrap_or_else(|e| e.into_inner()).clone()
    }
}

pub fn get_setting(key: &str) -> Option<Value> {
    let guard = cache().lock().unwrap_or_else(|e| e.into_inner());
    guard.get(key).cloned()
}

pub fn get_setting_bool(key: &str, default: bool) -> bool {
    get_setting(key).and_then(|v| v.as_bool()).unwrap_or(default)
}

pub fn get_setting_str(key: &str, default: &str) -> String {
    get_setting(key)
        .and_then(|v| v.as_str().map(|s| s.to_string()))
        .unwrap_or_else(|| default.to_string())
}

pub fn get_notif_duration_ms() -> u64 {
    let sec = get_setting("opt_notif_time")
        .and_then(|v| v.as_f64().or_else(|| v.as_str().and_then(|s| s.parse::<f64>().ok())))
        .unwrap_or(3.0)
        .clamp(2.0, 15.0);
    (sec * 1000.0).round() as u64
}

pub fn set_setting_in_cache(key: &str, value: Value, persist_disk: bool) {
    if persist_disk {
        ensure_persist_worker_started();
    }
    let mut guard = cache().lock().unwrap_or_else(|e| e.into_inner());
    guard.insert(key.to_string(), value);
    if persist_disk {
        let (lock, cvar) = pending_persist_signal();
        let mut pending = lock.lock().unwrap_or_else(|e| e.into_inner());
        pending.insert(key.to_string());
        cvar.notify_one();
    }
}

pub fn is_language_id() -> bool {
    get_setting_str("opt_language", "en").eq_ignore_ascii_case("id")
}

pub fn is_sound_fx_enabled() -> bool {
    if let Some(v) = get_setting("opt_sound_fx").and_then(|v| v.as_bool()) {
        return v;
    }
    if let Some(s) = get_setting("opt_notif_sound").and_then(|v| v.as_str().map(|x| x.to_string())) {
        return !s.eq_ignore_ascii_case("none") && !s.eq_ignore_ascii_case("off");
    }
    true
}

pub fn is_volume_hud_enabled() -> bool {
    get_setting_bool("opt_volume", true)
}

pub fn is_clipboard_enabled() -> bool {
    get_setting_bool("opt_clipboard", true)
}

pub fn is_ocr_enabled() -> bool {
    get_setting_bool("opt_ocr", false)
}

pub fn is_notch_tab_enabled_in_prefs(prefs: Option<&Value>, tab_id: &str) -> bool {
    if let Some(items) = prefs
        .and_then(|v| v.get("items"))
        .and_then(|v| v.as_array())
    {
        for item in items {
            if item.get("id").and_then(|v| v.as_str()) == Some(tab_id) {
                return item.get("enabled").and_then(|v| v.as_bool()).unwrap_or(true);
            }
        }
    }
    !matches!(tab_id, "clipboard" | "volume_mixer" | "notif_center")
}

pub fn is_notch_tab_enabled(tab_id: &str) -> bool {
    let prefs = get_setting("opt_tabs_preferences");
    is_notch_tab_enabled_in_prefs(prefs.as_ref(), tab_id)
}

pub fn is_auto_compact_enabled() -> bool {
    get_setting_bool("opt_auto_compact", true)
}

pub fn is_auto_compact_maximized_only() -> bool {
    get_setting_str("opt_auto_compact_mode", "browser").eq_ignore_ascii_case("maximized")
}

pub fn notif_sound_choice() -> String {
    get_setting_str("opt_notif_sound", "glass")
}

pub fn show_greeting_enabled() -> bool {
    get_setting_bool("show_greeting", true)
}

pub fn build_greeting_parts() -> (String, String, bool) {
    let mode = get_setting_str("greeting_name_mode", "windows");
    let custom = get_setting_str("custom_greeting_name", "");
    let display_name = if mode.eq_ignore_ascii_case("custom") && !custom.trim().is_empty() {
        custom.trim().to_string()
    } else {
        let raw_user = std::env::var("USERNAME").unwrap_or_else(|_| "User".to_string());
        raw_user
            .split_whitespace()
            .next()
            .unwrap_or("User")
            .to_string()
    };

    let st = unsafe { windows::Win32::System::SystemInformation::GetLocalTime() };
    let hour = st.wHour;
    let is_id = is_language_id();
    let (body, is_night) = if hour >= 5 && hour < 12 {
        (if is_id { "Selamat Pagi!" } else { "Good Morning!" }, false)
    } else if hour >= 12 && hour < 17 {
        (if is_id { "Selamat Siang!" } else { "Good Afternoon!" }, false)
    } else if hour >= 17 && hour < 21 {
        (if is_id { "Selamat Sore!" } else { "Good Evening!" }, false)
    } else {
        (if is_id { "Selamat Malam!" } else { "Good Night!" }, true)
    };
    let prefix = if is_id { "Hai" } else { "Hi" };
    (format!("{}, {}", prefix, display_name), body.to_string(), is_night)
}

pub fn build_notch_config_from_settings(
    settings: &Map<String, Value>,
    existing_store_cfg: Option<&Value>,
) -> Value {
    let mut out = existing_store_cfg
        .and_then(|v| v.as_object().cloned())
        .unwrap_or_default();

    let str_or = |key: &str, fallback: &str| -> String {
        settings
            .get(key)
            .and_then(|v| v.as_str())
            .map(|s| s.to_string())
            .unwrap_or_else(|| fallback.to_string())
    };
    let f64_or = |key: &str, fallback: f64| -> f64 {
        settings
            .get(key)
            .and_then(|v| v.as_f64())
            .unwrap_or(fallback)
    };
    let bool_or = |key: &str, fallback: bool| -> bool {
        settings
            .get(key)
            .and_then(|v| v.as_bool())
            .unwrap_or(fallback)
    };

    if settings.contains_key("opt_position") || !out.contains_key("position") {
        out.insert("position".into(), Value::String(str_or("opt_position", "top")));
    }
    if settings.contains_key("notch_shape") || !out.contains_key("shape") {
        let shape = str_or("notch_shape", "anchored");
        let norm = if shape.eq_ignore_ascii_case("floating") || shape.eq_ignore_ascii_case("island") {
            "island"
        } else {
            "anchored"
        };
        out.insert("shape".into(), Value::String(norm.to_string()));
    }
    if settings.contains_key("opt_idle_style") || !out.contains_key("idleStyle") {
        out.insert("idleStyle".into(), Value::String(str_or("opt_idle_style", "duotone")));
    }
    if settings.contains_key("opt_theme") || !out.contains_key("themeMode") {
        out.insert("themeMode".into(), Value::String(str_or("opt_theme", "dark")));
    }

    let opacity = if settings.contains_key("opt_opacity") {
        f64_or("opt_opacity", 1.0)
    } else {
        out.get("opacity").and_then(|v| v.as_f64()).unwrap_or(1.0)
    };
    let blur = if settings.contains_key("opt_blur") {
        f64_or("opt_blur", 0.0)
    } else {
        out.get("blur").and_then(|v| v.as_f64()).unwrap_or(0.0)
    };
    let opacity_pct = if opacity <= 1.05 {
        opacity * 100.0
    } else {
        opacity
    };
    let surface_mode = if opacity_pct >= 96.0 && blur <= 2.0 {
        "solid"
    } else if opacity_pct >= 66.0 {
        "glass"
    } else {
        "clear"
    };
    out.insert("opacity".into(), json!(opacity));
    out.insert("blur".into(), json!(blur));
    out.insert("surfaceMode".into(), Value::String(surface_mode.to_string()));

    if settings.contains_key("opt_anim_speed") || !out.contains_key("animSpeed") {
        let raw = str_or("opt_anim_speed", "smooth");
        let mapped = match raw.as_str() {
            "snappy" => "smooth",
            "bouncy" => "bouncy",
            _ => "normal",
        };
        out.insert("animSpeed".into(), Value::String(mapped.to_string()));
    }
    if settings.contains_key("opt_idle_size") || !out.contains_key("idleSize") {
        out.insert("idleSize".into(), Value::String(str_or("opt_idle_size", "default")));
    }
    if settings.contains_key("opt_tab_size") || !out.contains_key("tabSize") {
        out.insert("tabSize".into(), Value::String(str_or("opt_tab_size", "default")));
    }
    if settings.contains_key("opt_font_size") || !out.contains_key("fontSize") {
        out.insert("fontSize".into(), Value::String(str_or("opt_font_size", "default")));
    }
    if settings.contains_key("opt_ears") || !out.contains_key("earsEnabled") {
        out.insert("earsEnabled".into(), Value::Bool(bool_or("opt_ears", true)));
    }
    if settings.contains_key("island_top_offset") || !out.contains_key("islandTopOffset") {
        out.insert("islandTopOffset".into(), json!(f64_or("island_top_offset", 8.0)));
    }
    if settings.contains_key("opt_idle_color_enabled") || !out.contains_key("customColorEnabled") {
        out.insert("customColorEnabled".into(), Value::Bool(bool_or("opt_idle_color_enabled", false)));
    }
    if settings.contains_key("opt_idle_color") || !out.contains_key("customColor") {
        out.insert("customColor".into(), Value::String(str_or("opt_idle_color", "#0f172a")));
    }
    if settings.contains_key("opt_idle_text_color_enabled") || !out.contains_key("customTextColorEnabled") {
        out.insert(
            "customTextColorEnabled".into(),
            Value::Bool(bool_or("opt_idle_text_color_enabled", false)),
        );
    }
    if settings.contains_key("opt_idle_text_color") || !out.contains_key("customTextColor") {
        out.insert("customTextColor".into(), Value::String(str_or("opt_idle_text_color", "#ffffff")));
    }
    if let Some(layout) = settings.get("opt_idle_layout").and_then(|v| v.as_object()) {
        if let Some(l) = layout.get("left").and_then(|v| v.as_str()) {
            out.insert("leftSlot".into(), Value::String(l.to_string()));
        }
        if let Some(c) = layout.get("center").and_then(|v| v.as_str()) {
            out.insert("centerSlot".into(), Value::String(c.to_string()));
        }
        if let Some(r) = layout.get("right").and_then(|v| v.as_str()) {
            out.insert("rightSlot".into(), Value::String(r.to_string()));
        }
    }
    if settings.contains_key("opt_auto_compact") || !out.contains_key("autoCompact") {
        out.insert("autoCompact".into(), Value::Bool(bool_or("opt_auto_compact", true)));
    }
    if settings.contains_key("opt_auto_compact_mode") || !out.contains_key("autoCompactMaximized") {
        let max_only = str_or("opt_auto_compact_mode", "browser").eq_ignore_ascii_case("maximized");
        out.insert("autoCompactMaximized".into(), Value::Bool(max_only));
    }
    if settings.contains_key("opt_language") || !out.contains_key("language") {
        out.insert("language".into(), Value::String(str_or("opt_language", "en")));
    }
    if settings.contains_key("opt_close_delay") {
        if let Some(v) = settings.get("opt_close_delay") {
            out.insert("closeDelay".into(), v.clone());
            if let Some(sec) = v.as_f64() {
                let idx = if sec < 0.0 {
                    3
                } else if sec < 0.5 {
                    0
                } else if sec < 2.0 {
                    1
                } else {
                    2
                };
                out.insert("closeDelayIdx".into(), json!(idx));
            }
        }
    }
    {
        let f = str_or("opt_temp_unit", "celsius");
        let is_f = f.eq_ignore_ascii_case("fahrenheit") || f.eq_ignore_ascii_case("f");
        out.insert("weatherTempFahrenheit".into(), Value::Bool(is_f));
    }
    {
        let f = str_or("opt_sys_temp_unit", "celsius");
        let is_f = f.eq_ignore_ascii_case("fahrenheit") || f.eq_ignore_ascii_case("f");
        out.insert("systemTempFahrenheit".into(), Value::Bool(is_f));
    }
    if settings.contains_key("opt_target_monitor") {
        if let Some(v) = settings.get("opt_target_monitor") {
            out.insert("targetMonitor".into(), v.clone());
        }
    }
    out.insert("clipboardEnabled".into(), Value::Bool(bool_or("opt_clipboard", true)));
    out.insert("ocrEnabled".into(), Value::Bool(bool_or("opt_ocr", false)));
    out.insert("mediaEnabled".into(), Value::Bool(bool_or("opt_media", true)));
    let follow_scale = bool_or("opt_follow_system_text_scale", true);
    out.insert("followSystemTextScale".into(), Value::Bool(follow_scale));
    // Always transmit real OS TextScaleFactor so toggling followSystemTextScale ON inside Notch scales immediately
    out.insert("systemTextScale".into(), json!(crate::get_system_text_scale()));
    out.insert(
        "weatherCustomCity".into(),
        Value::String(str_or("opt_weather_custom_city", "")),
    );
    out.insert("soundFx".into(), Value::Bool(is_sound_fx_enabled()));
    apply_tab_preferences(settings.get("opt_tabs_preferences"), &mut out);

    Value::Object(out)
}

/// Ordered, enabled tab ids from the Settings > Tabs screen, plus dock options the native notch honors.
fn apply_tab_preferences(prefs: Option<&Value>, out: &mut Map<String, Value>) {
    let Some(prefs) = prefs.and_then(|v| v.as_object()) else {
        let default_order: Vec<Value> = [
            "media_expanded",
            "quick_control",
            "ai_chat",
            "todo",
            "mini_note",
            "drop_shelf",
            "pomodoro",
            "water_reminder",
            "prayer_reminder",
            "sys_monitor",
        ]
        .iter()
        .map(|s| Value::String((*s).to_string()))
        .collect();
        out.insert("tabOrder".into(), Value::Array(default_order));
        out.insert("showPageDots".into(), Value::Bool(true));
        out.insert("settingsInDock".into(), Value::Bool(true));
        out.insert("preventAutoOpenMedia".into(), Value::Bool(true));
        out.insert("defaultOpenBehavior".into(), Value::String("remember_last".into()));
        return;
    };
    if let Some(items) = prefs.get("items").and_then(|v| v.as_array()) {
        let order: Vec<Value> = items
            .iter()
            .filter(|item| item.get("enabled").and_then(|v| v.as_bool()).unwrap_or(true))
            .filter_map(|item| item.get("id").cloned())
            .collect();
        out.insert("tabOrder".into(), Value::Array(order));
    }
    if let Some(show) = prefs.get("showPageDots").and_then(|v| v.as_bool()) {
        out.insert("showPageDots".into(), Value::Bool(show));
    }
    if let Some(v) = prefs.get("includeSettingsInDock").and_then(|v| v.as_bool()) {
        out.insert("settingsInDock".into(), Value::Bool(v));
    }
    if let Some(v) = prefs.get("preventAutoOpenMediaWhilePlaying").and_then(|v| v.as_bool()) {
        out.insert("preventAutoOpenMedia".into(), Value::Bool(v));
    }
    if let Some(v) = prefs.get("defaultOpenBehavior").and_then(|v| v.as_str()) {
        out.insert("defaultOpenBehavior".into(), Value::String(v.to_string()));
    }
}

pub fn get_navbar_config_with_language() -> Option<Value> {
    let guard = cache().lock().unwrap_or_else(|e| e.into_inner());
    let mut cfg = guard.get("opt_navbar_config")?.clone();
    let lang = guard
        .get("opt_language")
        .and_then(|v| v.as_str())
        .unwrap_or("en")
        .to_string();
    if let Some(obj) = cfg.as_object_mut() {
        obj.insert("language".to_string(), Value::String(lang));
    }
    Some(cfg)
}

pub fn persist_navbar_config_from_rust(config: &Value) {
    set_setting_in_cache("opt_navbar_config", config.clone(), true);
}

pub fn push_current_notch_config_to_sidecar() {
    let settings = {
        let guard = cache().lock().unwrap_or_else(|e| e.into_inner());
        guard.clone()
    };
    let existing = crate::native_stores::get_stores_snapshot().notch_config;
    let merged = build_notch_config_from_settings(&settings, Some(&existing));
    crate::taskbar_sidecar_notch::push_notch_sidecar_config(merged);
}

fn propagate_language_change(lang: &str) {
    let lang_owned = lang.to_string();
    crate::taskbar_sidecar_modules::set_sidecar_ui_language(&lang_owned);
    if let Some(nav_cfg) = get_navbar_config_with_language() {
        crate::taskbar_sidecar::push_taskbar_sidecar_config(nav_cfg);
    }
    crate::native_background_services::trigger_weather_refresh();
    // Offload heavy directory crawls (AI quota JSONL scan) & StandBy process snapshots off UI thread
    let _ = std::thread::Builder::new()
        .name("gili_lang_propagate".into())
        .spawn(move || {
            crate::desktop_widgets_bridge::sync_native_settings_to_widgets();
            crate::ai_quota_monitor::invalidate_cache();
            if crate::taskbar_sidecar::is_sidecar_connected() {
                let ai_snap = crate::ai_quota_monitor::get_ai_quota_snapshot_internal(true);
                crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[
                    crate::ai_quota_monitor::build_taskbar_module_snapshot(false),
                ]);
                crate::taskbar_sidecar::send_flyout_data(
                    "module:kuota_ai",
                    &json!({ "aiQuota": ai_snap }),
                );
                crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
            }
            crate::standby_window::native_bridge::push_native_standby_data_now();
        });
}

pub fn bootstrap_native_settings() {
    let settings = reload_settings_from_disk();
    let lang = settings
        .get("opt_language")
        .and_then(|v| v.as_str())
        .unwrap_or("en");
    crate::taskbar_sidecar_modules::set_sidecar_ui_language(lang);
    crate::desktop_widgets_bridge::sync_native_settings_to_widgets();

    if let Some(hide_osd) = settings.get("opt_hide_native_osd").and_then(|v| v.as_bool()) {
        crate::native_osd::set_native_osd_hidden(hide_osd);
    }

    let existing = crate::native_stores::get_stores_snapshot().notch_config;
    let notch_cfg = build_notch_config_from_settings(&settings, Some(&existing));
    let (is_glass, is_light, _, _) = get_notch_theme_snapshot();
    crate::window_backdrop::set_shared_theme_hint(is_glass, is_light);
    crate::taskbar_sidecar_notch::push_notch_sidecar_config(notch_cfg);

    if let Some(mut nav_cfg) = get_navbar_config_with_language() {
        crate::taskbar_safety::sync_switches_from_navbar_config_value(&nav_cfg);
        if crate::taskbar_sidecar::is_cpp_sidecar_mode() {
            if !crate::store_license::can_use_taskbar() {
                if let Some(obj) = nav_cfg.as_object_mut() {
                    obj.insert("enabled".to_string(), Value::Bool(false));
                }
            }
            crate::taskbar_sidecar::push_taskbar_sidecar_config(nav_cfg);
        }
    }
}

pub fn get_notch_theme_snapshot() -> (bool, bool, f64, f64) {
    let settings = {
        let guard = cache().lock().unwrap_or_else(|e| e.into_inner());
        guard.clone()
    };
    let theme_mode = settings
        .get("opt_theme")
        .and_then(|v| v.as_str())
        .unwrap_or("dark")
        .to_ascii_lowercase();
    let is_light = if theme_mode == "light" {
        true
    } else if theme_mode == "auto" {
        use winreg::enums::HKEY_CURRENT_USER;
        use winreg::RegKey;
        RegKey::predef(HKEY_CURRENT_USER)
            .open_subkey("Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize")
            .ok()
            .and_then(|k| k.get_value::<u32, _>("AppsUseLightTheme").ok())
            .map(|v| v != 0)
            .unwrap_or(false)
    } else {
        false
    };
    let opacity_raw = settings
        .get("opt_opacity")
        .and_then(|v| v.as_f64())
        .unwrap_or(76.0);
    let opacity_pct = if opacity_raw <= 1.05 { opacity_raw * 100.0 } else { opacity_raw };
    let blur = settings
        .get("opt_blur")
        .and_then(|v| v.as_f64())
        .unwrap_or(24.0)
        .clamp(0.0, 100.0);
    let is_glass = !(opacity_pct >= 95.0 && blur <= 2.0);
    let opacity_0_1 = (opacity_pct / 100.0).clamp(0.15, 1.0);
    (is_glass, is_light, opacity_0_1, blur)
}

pub fn sync_notch_theme_to_taskbar() {
    let (is_glass, is_light, _, _) = get_notch_theme_snapshot();
    crate::window_backdrop::set_shared_theme_hint(is_glass, is_light);
    if let Some(mut nav_cfg) = get_navbar_config_with_language() {
        if crate::taskbar_sidecar::is_cpp_sidecar_mode() {
            if !crate::store_license::can_use_taskbar() {
                if let Some(obj) = nav_cfg.as_object_mut() {
                    obj.insert("enabled".to_string(), Value::Bool(false));
                }
            }
            crate::taskbar_sidecar::push_taskbar_sidecar_config(nav_cfg);
        }
    }
}

pub fn mirror_native_notch_config_to_settings(payload: &Value) {
    let Some(obj) = payload.as_object() else {
        return;
    };
    let mut map = {
        let guard = cache().lock().unwrap_or_else(|e| e.into_inner());
        guard.clone()
    };
    let mut changed_keys: Vec<(String, Value)> = Vec::new();
    let push_if_changed = |map: &mut Map<String, Value>, changed: &mut Vec<(String, Value)>, dst: &str, v: Value| {
        if map.get(dst) != Some(&v) {
            map.insert(dst.to_string(), v.clone());
            changed.push((dst.to_string(), v));
        }
    };
    for &(src, dst) in &[
        ("position", "opt_position"),
        ("themeMode", "opt_theme"),
        ("opacity", "opt_opacity"),
        ("blur", "opt_blur"),
        ("islandTopOffset", "island_top_offset"),
        ("customColorEnabled", "opt_idle_color_enabled"),
        ("customColor", "opt_idle_color"),
        ("customTextColorEnabled", "opt_idle_text_color_enabled"),
        ("customTextColor", "opt_idle_text_color"),
        ("idleStyle", "opt_idle_style"),
        ("idleSize", "opt_idle_size"),
        ("tabSize", "opt_tab_size"),
        ("fontSize", "opt_font_size"),
        ("followSystemTextScale", "opt_follow_system_text_scale"),
        ("earsEnabled", "opt_ears"),
        ("autoCompact", "opt_auto_compact"),
        ("soundFx", "opt_sound_fx"),
        ("clipboardEnabled", "opt_clipboard"),
        ("ocrEnabled", "opt_ocr"),
        ("mediaEnabled", "opt_media"),
        ("language", "opt_language"),
    ] {
        if let Some(v) = obj.get(src) {
            push_if_changed(&mut map, &mut changed_keys, dst, v.clone());
        }
    }
    if let Some(sh) = obj.get("shape").and_then(|v| v.as_str()) {
        let mapped = if sh.eq_ignore_ascii_case("island") || sh.eq_ignore_ascii_case("floating") {
            "island"
        } else {
            "notch"
        };
        push_if_changed(&mut map, &mut changed_keys, "notch_shape", Value::String(mapped.to_string()));
    }
    if let Some(sp) = obj.get("animSpeed").and_then(|v| v.as_str()) {
        let mapped = match sp {
            "smooth" => "snappy",
            "bouncy" => "bouncy",
            _ => "smooth",
        };
        push_if_changed(&mut map, &mut changed_keys, "opt_anim_speed", Value::String(mapped.to_string()));
    }
    if let Some(acm) = obj.get("autoCompactMaximized").and_then(|v| v.as_bool()) {
        push_if_changed(
            &mut map,
            &mut changed_keys,
            "opt_auto_compact_mode",
            Value::String(if acm { "maximized" } else { "browser" }.to_string()),
        );
    }
    if let Some(idx) = obj.get("closeDelayIdx").and_then(|v| v.as_i64()) {
        let sec = match idx {
            0 => json!(0.0),
            1 => json!(1.0),
            2 => json!(3.0),
            _ => json!(-1.0),
        };
        push_if_changed(&mut map, &mut changed_keys, "opt_close_delay", sec);
    }
    if obj.contains_key("leftSlot") || obj.contains_key("centerSlot") || obj.contains_key("rightSlot") {
        let norm_slot = |s: &str| -> String {
            if s.eq_ignore_ascii_case("net_speed") {
                "netspeed".to_string()
            } else {
                s.to_string()
            }
        };
        let mut layout = map
            .get("opt_idle_layout")
            .and_then(|v| v.as_object())
            .cloned()
            .unwrap_or_default();
        if let Some(l) = obj.get("leftSlot").and_then(|v| v.as_str()) {
            layout.insert("left".to_string(), Value::String(norm_slot(l)));
        }
        if let Some(c) = obj.get("centerSlot").and_then(|v| v.as_str()) {
            layout.insert("center".to_string(), Value::String(norm_slot(c)));
        }
        if let Some(r) = obj.get("rightSlot").and_then(|v| v.as_str()) {
            layout.insert("right".to_string(), Value::String(norm_slot(r)));
        }
        push_if_changed(&mut map, &mut changed_keys, "opt_idle_layout", Value::Object(layout));
    }
    if let Some(wf) = obj.get("weatherTempFahrenheit").and_then(|v| v.as_bool()) {
        push_if_changed(
            &mut map,
            &mut changed_keys,
            "opt_temp_unit",
            Value::String(if wf { "fahrenheit" } else { "celsius" }.to_string()),
        );
    }
    if let Some(sf) = obj.get("systemTempFahrenheit").and_then(|v| v.as_bool()) {
        push_if_changed(
            &mut map,
            &mut changed_keys,
            "opt_sys_temp_unit",
            Value::String(if sf { "fahrenheit" } else { "celsius" }.to_string()),
        );
    }
    if let Some(city) = obj.get("weatherCustomCity").and_then(|v| v.as_str()) {
        push_if_changed(
            &mut map,
            &mut changed_keys,
            "opt_weather_custom_city",
            Value::String(city.trim().to_string()),
        );
    }

    if !changed_keys.is_empty() {
        persist_merged_settings(&changed_keys);
        let mut lang_changed_to: Option<String> = None;
        let mut units_changed = false;
        let mut city_changed = false;
        let mut theme_changed = false;
        for (key, value) in &changed_keys {
            if key == "opt_language" {
                if let Some(s) = value.as_str() {
                    lang_changed_to = Some(s.to_string());
                }
            } else if key == "opt_temp_unit" || key == "opt_sys_temp_unit" {
                units_changed = true;
            } else if key == "opt_weather_custom_city" {
                city_changed = true;
            } else if matches!(key.as_str(), "opt_theme" | "opt_opacity" | "opt_blur") {
                theme_changed = true;
            }
        }
        if let Some(lang) = lang_changed_to {
            propagate_language_change(&lang);
        } else if units_changed {
            crate::desktop_widgets_bridge::sync_native_settings_to_widgets();
            crate::native_background_services::trigger_weather_refresh();
        }
        if theme_changed {
            sync_notch_theme_to_taskbar();
        }
        if city_changed {
            crate::native_background_services::invalidate_geo_cache();
            crate::native_background_services::trigger_weather_refresh();
        }
        if let Some(app) = crate::taskbar_sidecar::sidecar_app_handle() {
            for (key, value) in changed_keys {
                let _ = app.emit(
                    "gili-settings-sync",
                    json!({ "type": "setting_key", "key": key, "value": value }),
                );
                if key == "opt_follow_system_text_scale" {
                    if let Some(follow) = value.as_bool() {
                        crate::miniplayer_window::update_follow_system_text_scale_flag(follow);
                        let scale = if follow { crate::get_system_text_scale() } else { 1.0 };
                        let _ = app.emit("system:text-scale-changed", scale);
                    }
                }
            }
        }
    }
}

pub fn handle_broadcast_settings_sync(app: &AppHandle, payload: &Value) {
    let Some(msg_type) = payload.get("type").and_then(|v| v.as_str()) else {
        return;
    };

    if matches!(
        msg_type,
        "request_shortcut_statuses"
            | "shortcuts_suspend_request"
            | "shortcuts_resume_request"
            | "shortcuts_update_request"
            | "shortcuts_enabled_request"
    ) {
        if crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
            crate::native_background_services::handle_shortcuts_settings_rpc(app, payload);
        }
        return;
    }

    if msg_type == "settings_reset_begin" {
        discard_pending_persist(true);
        crate::taskbar_sidecar_notch::reset_notch_config_persist_state();
        return;
    }

    if msg_type == "settings_reset" {
        discard_pending_persist(true);
        crate::taskbar_sidecar_notch::reset_notch_config_persist_state();
        reload_settings_from_disk();
        bootstrap_native_settings();
        let _ = crate::native_background_services::sync_native_global_shortcuts(app);
        crate::native_background_services::invalidate_geo_cache();
        crate::native_background_services::trigger_weather_refresh();
        return;
    }

    if msg_type == "pomodoro_settings" {
        if let Some(show_idle) = payload
            .get("data")
            .and_then(|d| d.get("showIdleTimer"))
            .and_then(|v| v.as_bool())
        {
            let mut pomo = crate::native_stores::get_stores_snapshot().pomodoro;
            pomo.show_idle_timer = show_idle;
            if let Ok(val) = serde_json::to_value(&pomo) {
                let _ = crate::native_stores::update_store_section("pomodoro", val);
            }
            if crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
                push_current_notch_config_to_sidecar();
                crate::taskbar_sidecar_notch::push_notch_sidecar_stores_now();
            }
        }
        return;
    }

    if msg_type == "tabs_preferences" {
        if let Some(data) = payload.get("data").cloned() {
            let prayer_enabled = is_notch_tab_enabled_in_prefs(Some(&data), "prayer_reminder");
            set_setting_in_cache("opt_tabs_preferences", data, true);
            if !prayer_enabled {
                crate::native_audio::stop_adzan();
            }
            if crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
                push_current_notch_config_to_sidecar();
            }
        }
        return;
    }

    if msg_type == "opt_target_monitor" {
        if let Some(v) = payload.get("value").cloned() {
            set_setting_in_cache("opt_target_monitor", v, true);
            push_current_notch_config_to_sidecar();
        }
        return;
    }

    if msg_type == "setting_key" {
        let Some(key) = payload.get("key").and_then(|v| v.as_str()) else {
            return;
        };
        let value = payload.get("value").cloned().unwrap_or(Value::Null);
        set_setting_in_cache(key, value.clone(), true);

        if key == "opt_language" {
            if let Some(lang) = value.as_str() {
                propagate_language_change(lang);
            }
        } else if key == "opt_hide_native_osd" {
            if let Some(hide) = value.as_bool() {
                crate::native_osd::set_native_osd_hidden(hide);
            }
        } else if key == "opt_weather_custom_city" {
            crate::native_background_services::invalidate_geo_cache();
            crate::native_background_services::trigger_weather_refresh();
        } else if key == "opt_temp_unit" || key == "opt_sys_temp_unit" {
            crate::desktop_widgets_bridge::sync_native_settings_to_widgets();
            crate::native_background_services::trigger_weather_refresh();
        }

        if crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
            push_current_notch_config_to_sidecar();
            if matches!(key, "opt_theme" | "opt_opacity" | "opt_blur") {
                sync_notch_theme_to_taskbar();
            }
        }
    }
}

pub fn tab_name_to_index(name: &str) -> Option<i32> {
    match name.trim().to_ascii_lowercase().as_str() {
        "media" | "music" | "media_expanded" => Some(0),
        "control" | "control_center" | "controls" | "quick_control" => Some(1),
        "todo" | "tasks" => Some(2),
        "pomodoro" | "pomo" | "timer" => Some(3),
        "shelf" | "dropshelf" | "drop_shelf" => Some(4),
        "sysmon" | "system" | "monitor" | "system_monitor" | "sys_monitor" => Some(5),
        "mixer" | "volume" | "volume_mixer" => Some(6),
        "notes" | "mini_notes" => Some(7),
        "clipboard" => Some(8),
        "water" | "hydration" => Some(9),
        "prayer" | "adzan" => Some(10),
        _ => None,
    }
}

pub fn handle_trigger_notch_action_cpp(action: &str) -> bool {
    if !crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
        return false;
    }
    let act = action.trim();
    if act == "test_greeting" {
        let (title, body, is_night) = build_greeting_parts();
        crate::taskbar_sidecar_notch::push_notch_sidecar_toast(json!({
            "kind": "greeting",
            "title": title,
            "body": body,
            "isNight": is_night,
            "durationMs": 6500,
        }));
        return true;
    }
    if act == "test_notification" {
        let is_id = is_language_id();
        let duration_ms = get_notif_duration_ms();
        crate::taskbar_sidecar_notch::push_notch_sidecar_toast(json!({
            "kind": "notif",
            "notifKind": "message",
            "appName": "Gili",
            "title": if is_id { "Notifikasi Uji Coba" } else { "Test Notification" },
            "body": if is_id { "Notch C++ native siap menampilkan notifikasi." } else { "Native C++ Notch is ready to display notifications." },
            "compactPill": false,
            "durationMs": duration_ms,
        }));
        crate::native_audio::play_cue("test_notification", None);
        return true;
    }
    if act == "close_preview_tab" || act == "collapse" {
        crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({ "cmd": "collapse" }));
        return true;
    }
    if act == "open_notifications" {
        crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({ "cmd": "open_notifications" }));
        return true;
    }
    if act == "open_settings" {
        crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({ "cmd": "open_settings" }));
        return true;
    }
    if act == "toggle_visibility" {
        crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({ "cmd": "toggle_visibility" }));
        return true;
    }
    if let Some(rest) = act
        .strip_prefix("preview_tab:")
        .or_else(|| act.strip_prefix("open_tab:"))
    {
        if let Some(idx) = tab_name_to_index(rest) {
            crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({
                "cmd": "set_tab",
                "tab": idx,
                "expand": true,
            }));
            return true;
        }
    }
    false
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_build_notch_config_maps_settings_fields() {
        let mut s = Map::new();
        s.insert("notch_shape".into(), json!("floating"));
        s.insert("opt_position".into(), json!("top"));
        s.insert("opt_theme".into(), json!("light"));
        s.insert("opt_opacity".into(), json!(96));
        s.insert("opt_blur".into(), json!(0));
        s.insert("opt_anim_speed".into(), json!("snappy"));
        s.insert("opt_idle_layout".into(), json!({ "left": "weather", "center": "clock", "right": "battery" }));
        s.insert("opt_language".into(), json!("id"));

        let cfg = build_notch_config_from_settings(&s, None);
        assert_eq!(cfg["shape"], "island");
        assert_eq!(cfg["themeMode"], "light");
        assert_eq!(cfg["surfaceMode"], "solid");
        assert_eq!(cfg["animSpeed"], "smooth");
        assert_eq!(cfg["leftSlot"], "weather");
        assert_eq!(cfg["centerSlot"], "clock");
        assert_eq!(cfg["rightSlot"], "battery");
        assert_eq!(cfg["language"], "id");
    }

    #[test]
    fn test_tab_name_mapping() {
        assert_eq!(tab_name_to_index("media"), Some(0));
        assert_eq!(tab_name_to_index("control"), Some(1));
        assert_eq!(tab_name_to_index("prayer"), Some(10));
        assert_eq!(tab_name_to_index("unknown"), None);
    }

    #[test]
    fn test_is_notch_tab_enabled_in_prefs() {
        assert!(is_notch_tab_enabled_in_prefs(None, "prayer_reminder"));
        assert!(!is_notch_tab_enabled_in_prefs(None, "clipboard"));

        let prefs = json!({
            "items": [
                { "id": "prayer_reminder", "enabled": false },
                { "id": "clipboard", "enabled": true }
            ]
        });
        assert!(!is_notch_tab_enabled_in_prefs(Some(&prefs), "prayer_reminder"));
        assert!(is_notch_tab_enabled_in_prefs(Some(&prefs), "clipboard"));
    }
}
