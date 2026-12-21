use serde_json::{json, Map, Value};
use std::collections::{HashMap, HashSet};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::{Duration, Instant};
use tauri::{AppHandle, Emitter};
use tauri_plugin_global_shortcut::{GlobalShortcutExt, ShortcutState};

static SERVICES_STARTED: AtomicBool = AtomicBool::new(false);
static WEATHER_FORCE_REFRESH: AtomicBool = AtomicBool::new(false);
static SHORTCUTS_SUSPENDED: AtomicBool = AtomicBool::new(false);
static SHORTCUT_STATUSES: OnceLock<Mutex<HashMap<String, String>>> = OnceLock::new();
static CACHED_GEO: OnceLock<Mutex<Option<(String, (String, f64, f64))>>> = OnceLock::new();
static CACHED_GEO_COUNTRY: OnceLock<Mutex<Option<(String, String)>>> = OnceLock::new();
static CACHED_WEATHER_SNAP: OnceLock<Mutex<Option<Value>>> = OnceLock::new();

pub fn invalidate_geo_cache() {
    if let Some(slot) = CACHED_GEO.get() {
        *slot.lock().unwrap_or_else(|e| e.into_inner()) = None;
    }
    if let Some(slot) = CACHED_GEO_COUNTRY.get() {
        *slot.lock().unwrap_or_else(|e| e.into_inner()) = None;
    }
}

pub fn get_cached_geo_country() -> (String, String) {
    CACHED_GEO_COUNTRY
        .get_or_init(|| Mutex::new(None))
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
        .unwrap_or_else(|| ("ID".to_string(), "Indonesia".to_string()))
}

pub fn resolve_geo_country_now() -> (String, String) {
    if let Some(cached) = CACHED_GEO_COUNTRY
        .get_or_init(|| Mutex::new(None))
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
    {
        return cached;
    }
    let _ = resolve_geo_location();
    get_cached_geo_country()
}

pub fn get_cached_weather_for_standby() -> Value {
    if let Some(cached) = CACHED_WEATHER_SNAP
        .get_or_init(|| Mutex::new(None))
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
    {
        return cached;
    }
    let is_id = crate::native_settings_sync::is_language_id();
    json!({
        "locationName": "Jakarta",
        "temp": "29°",
        "condition": if is_id { "Cerah Berawan" } else { "Partly Cloudy" },
        "code": 2,
    })
}

pub fn get_prayer_snapshot_for_standby(completed_mask: u8) -> Value {
    let geo = CACHED_GEO
        .get_or_init(|| Mutex::new(None))
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .as_ref()
        .map(|(_, coords)| coords.clone())
        .unwrap_or_else(|| ("Jakarta".to_string(), -6.2088, 106.8456));
    let stores = crate::native_stores::get_stores_snapshot();
    let pr_store = &stores.prayer;
    let custom_city_enabled = pr_store
        .get("isCustomCity")
        .and_then(|v| v.as_bool())
        .unwrap_or(false);
    let custom_city_name = pr_store
        .get("cityName")
        .and_then(|v| v.as_str())
        .filter(|s| !s.trim().is_empty())
        .map(|s| s.trim().to_string());
    let city_offset_min = if custom_city_enabled {
        pr_store.get("cityOffsetMin").and_then(|v| v.as_i64()).unwrap_or(0) as i32
    } else {
        0
    };
    let (effective_city, eff_lat, eff_lon, eff_offset) = if custom_city_enabled {
        let cname = custom_city_name.as_deref().unwrap_or(&geo.0);
        let ckey = cname.trim().to_ascii_lowercase();
        let cached = CACHED_PRAYER_GEO
            .get_or_init(|| Mutex::new(None))
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .as_ref()
            .filter(|(k, _)| *k == ckey)
            .map(|(_, coords)| coords.clone());
        if let Some((resolved_name, rlat, rlon)) = cached {
            (resolved_name, rlat, rlon, 0)
        } else {
            (cname.to_string(), geo.1, geo.2, city_offset_min)
        }
    } else {
        (geo.0.clone(), geo.1, geo.2, 0)
    };
    let st = unsafe { windows::Win32::System::SystemInformation::GetLocalTime() };
    let empty_holidays = std::path::PathBuf::new();
    let hijri = gili_widgets::providers::prayer_calc::build_hijri_holiday_snapshot(
        st.wYear as i32,
        st.wMonth as i32,
        st.wDay as i32,
        0,
        &empty_holidays,
    );
    let snap = gili_widgets::providers::prayer_calc::build_prayer_snapshot(
        &effective_city,
        eff_lat,
        eff_lon,
        local_tz_offset_hours(),
        st.wYear as i32,
        st.wMonth as i32,
        st.wDay as i32,
        st.wHour as i32,
        st.wMinute as i32,
        hijri.is_ramadan,
    );
    json!({
        "locationName": snap.city_name,
        "hijriDate": hijri.hijri_formatted,
        "completedMask": completed_mask,
        "timings": {
            "Fajr": apply_hhmm_offset(&snap.times.subuh, eff_offset),
            "Dhuhr": apply_hhmm_offset(&snap.times.dzuhur, eff_offset),
            "Asr": apply_hhmm_offset(&snap.times.ashar, eff_offset),
            "Maghrib": apply_hhmm_offset(&snap.times.maghrib, eff_offset),
            "Isha": apply_hhmm_offset(&snap.times.isya, eff_offset),
        }
    })
}

pub fn play_system_cue(cue: &str) {
    crate::native_audio::play_cue(cue, None);
}

pub fn trigger_weather_refresh() {
    WEATHER_FORCE_REFRESH.store(true, Ordering::SeqCst);
}

// --- Hardware HUD & System Device Toast Forwarders (Zero-WebView2 direct path) ---

pub fn push_volume_hud_to_notch(level_0_100: u32, muted: bool) {
    if !crate::taskbar_sidecar_notch::is_cpp_notch_mode()
        || !crate::native_settings_sync::is_volume_hud_enabled()
    {
        return;
    }
    let is_id = crate::native_settings_sync::is_language_id();
    crate::taskbar_sidecar_notch::push_notch_sidecar_toast(json!({
        "kind": "hud",
        "hudKind": "volume",
        "level": level_0_100.min(100),
        "muted": muted,
        "label": if muted {
            if is_id { "Bisu" } else { "Muted" }
        } else {
            "Volume"
        },
        "durationMs": 2200,
    }));
    if !muted {
        crate::native_audio::play_volume_tick(level_0_100);
    }
}

pub fn push_brightness_hud_to_notch(level_0_100: u32) {
    if !crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
        return;
    }
    let is_id = crate::native_settings_sync::is_language_id();
    crate::taskbar_sidecar_notch::push_notch_sidecar_toast(json!({
        "kind": "hud",
        "hudKind": "brightness",
        "level": level_0_100.min(100),
        "muted": false,
        "label": if is_id { "Kecerahan" } else { "Brightness" },
        "durationMs": 2200,
    }));
    crate::native_audio::play_volume_tick(level_0_100);
}

pub fn push_battery_hud_to_notch(level_0_100: u32, charging: bool) {
    if !crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
        return;
    }
    let is_id = crate::native_settings_sync::is_language_id();
    crate::taskbar_sidecar_notch::push_notch_sidecar_toast(json!({
        "kind": "hud",
        "hudKind": "battery",
        "level": level_0_100.min(100),
        "muted": !charging,
        "label": if charging {
            if is_id { "Mengisi Daya" } else { "Charging" }
        } else if is_id {
            "Baterai"
        } else {
            "On Battery"
        },
        "durationMs": 2800,
    }));
    play_system_cue(if charging { "charge" } else { "uncharge" });
}

pub fn push_system_pill_toast(title: &str, body: &str, cue: Option<&str>) {
    if !crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
        return;
    }
    if crate::windows_dnd::get_windows_dnd() {
        return;
    }
    crate::taskbar_sidecar_notch::push_notch_sidecar_toast(json!({
        "kind": "notif",
        "notifKind": "system",
        "appName": "System",
        "title": title,
        "body": body,
        "compactPill": true,
        "durationMs": 2600,
    }));
    if let Some(c) = cue {
        play_system_cue(c);
    }
}

pub fn on_lan_shelf_file_received(file_info: &Value) {
    if !crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
        return;
    }
    let stores = crate::native_stores::get_stores_snapshot();
    let mut arr = stores.shelf.as_array().cloned().unwrap_or_default();
    arr.insert(0, file_info.clone());
    if arr.len() > 24 {
        arr.truncate(24);
    }
    let _ = crate::native_stores::update_store_section("shelf", Value::Array(arr));
    crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({
        "cmd": "add_shelf_item",
        "item": file_info,
    }));
    crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
    let name = file_info
        .get("name")
        .and_then(|v| v.as_str())
        .unwrap_or("File");
    let is_id = crate::native_settings_sync::is_language_id();
    push_system_pill_toast(
        "Drop Shelf",
        &if is_id {
            format!("File diterima: {}", name)
        } else {
            format!("Received: {}", name)
        },
        Some("notification"),
    );
}

// --- Native Global Shortcuts (Zero-WebView2 owner + SettingsWindow RPC) ---

const DEFAULT_SHORTCUTS: &[(&str, Option<&str>)] = &[
    ("toggle_notch", Some("Control+Alt+G")),
    ("quick_task", Some("Control+Alt+T")),
    ("quick_note", Some("Control+Shift+N")),
    ("open_media", None),
    ("toggle_media_playback", None),
    ("toggle_focus_mode", None),
    ("toggle_hide", Some("Control+Shift+D")),
    ("switch_monitor", Some("Control+Shift+M")),
    ("toggle_miniplayer", Some("Control+Alt+M")),
    ("open_ai_chat", Some("Control+Alt+A")),
    ("toggle_standby", Some("Control+Alt+S")),
    ("toggle_widget_board", Some("Control+Alt+W")),
];

fn shortcut_status_map() -> &'static Mutex<HashMap<String, String>> {
    SHORTCUT_STATUSES.get_or_init(|| Mutex::new(HashMap::new()))
}

fn read_shortcuts_config() -> (bool, HashMap<String, Option<String>>) {
    let mut bindings: HashMap<String, Option<String>> = DEFAULT_SHORTCUTS
        .iter()
        .map(|(k, v)| ((*k).to_string(), v.map(|s| s.to_string())))
        .collect();
    let mut enabled = crate::native_settings_sync::get_setting("shortcuts_enabled")
        .and_then(|v| v.as_bool())
        .unwrap_or(true);

    if let Some(val) = crate::native_settings_sync::get_setting("shortcuts") {
        if let Some(obj) = val.as_object() {
            if crate::native_settings_sync::get_setting("shortcuts_enabled").is_none() {
                if let Some(e) = obj.get("enabled").and_then(|v| v.as_bool()) {
                    enabled = e;
                }
            }
            if let Some(b_obj) = obj
                .get("bindings")
                .and_then(|v| v.as_object())
                .or(Some(obj))
            {
                for (k, _) in DEFAULT_SHORTCUTS {
                    if let Some(v) = b_obj.get(*k) {
                        if v.is_null() {
                            bindings.insert((*k).to_string(), None);
                        } else if let Some(s) = v.as_str() {
                            let trimmed = s.trim();
                            bindings.insert(
                                (*k).to_string(),
                                if trimmed.is_empty() {
                                    None
                                } else {
                                    Some(trimmed.to_string())
                                },
                            );
                        }
                    }
                }
            }
        }
    }
    (enabled, bindings)
}

fn persist_shortcuts_config(enabled: bool, bindings: &HashMap<String, Option<String>>) {
    let mut b_map = Map::new();
    for (k, v) in bindings {
        b_map.insert(
            k.clone(),
            match v {
                Some(s) => Value::String(s.clone()),
                None => Value::Null,
            },
        );
    }
    crate::native_settings_sync::set_setting_in_cache(
        "shortcuts_enabled",
        Value::Bool(enabled),
        true,
    );
    crate::native_settings_sync::set_setting_in_cache(
        "shortcuts",
        Value::Object(b_map),
        true,
    );
}

fn format_shortcut_badge_label(action_id: &str, fallback: &str) -> String {
    let (_, bindings) = read_shortcuts_config();
    let Some(raw) = bindings.get(action_id).and_then(|v| v.as_deref()) else {
        return fallback.to_string();
    };
    let formatted: Vec<String> = raw
        .split('+')
        .map(|part| match part.trim().to_ascii_lowercase().as_str() {
            "control" | "ctrl" => "CTRL".to_string(),
            "shift" => "SHIFT".to_string(),
            "alt" => "ALT".to_string(),
            "super" | "meta" | "win" => "WIN".to_string(),
            other => other.to_ascii_uppercase(),
        })
        .filter(|s| !s.is_empty())
        .collect();
    if formatted.is_empty() {
        fallback.to_string()
    } else {
        formatted.join(" ")
    }
}

fn dispatch_native_shortcut_action(app: &AppHandle, action_id: &str) {
    match action_id {
        "toggle_notch" => {
            crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({ "cmd": "toggle" }));
        }
        "quick_task" => {
            crate::taskbar_sidecar::allow_sidecar_foreground();
            let badge = format_shortcut_badge_label("quick_task", "CTRL ALT T");
            crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({
                "cmd": "open_quick_todo",
                "shortcut": badge
            }));
        }
        "quick_note" => {
            crate::taskbar_sidecar::allow_sidecar_foreground();
            let badge = format_shortcut_badge_label("quick_note", "CTRL SHIFT N");
            crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({
                "cmd": "open_quick_note",
                "shortcut": badge
            }));
        }
        "open_media" => {
            crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({ "cmd": "set_tab", "tab": 0, "expand": true }));
        }
        "toggle_media_playback" => {
            tauri::async_runtime::spawn(async {
                let _ = crate::run_smtc_action("toggle".to_string()).await;
            });
        }
        "toggle_focus_mode" => {
            let next = !crate::windows_dnd::get_windows_dnd();
            let _ = crate::windows_dnd::set_windows_dnd(next);
            crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                "control": { "dndActive": next },
                "notifications": { "dndActive": next }
            }));
            crate::taskbar_sidecar_modules::push_focus_dnd_snapshot_now(next);
            crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app.clone(), "quickSettings".to_string());
            let is_id = crate::native_settings_sync::is_language_id();
            push_system_pill_toast(
                if is_id { "Mode Fokus" } else { "Focus Mode" },
                if next {
                    if is_id { "Aktif" } else { "Enabled" }
                } else if is_id {
                    "Nonaktif"
                } else {
                    "Disabled"
                },
                None,
            );
        }
        "toggle_hide" => {
            crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({ "cmd": "toggle_visibility" }));
        }
        "toggle_miniplayer" => {
            let _ = crate::miniplayer_window::toggle_miniplayer(app.clone());
        }
        "open_ai_chat" => {
            crate::show_or_create_ai_chat_window(app, None);
        }
        "toggle_standby" => {
            crate::standby_window::toggle_standby_window(app.clone());
        }
        "toggle_widget_board" => {
            let _ = crate::desktop_widgets_bridge::toggle_desktop_widget_board(None);
        }
        "switch_monitor" => {
            let _ = crate::cycle_target_monitor_cpp(app);
        }
        _ => {}
    }
}

pub fn sync_native_global_shortcuts(app: &AppHandle) -> HashMap<String, String> {
    let gs = app.global_shortcut();
    let _ = gs.unregister_all();

    let (enabled, bindings) = read_shortcuts_config();
    let mut statuses: HashMap<String, String> = HashMap::new();

    if !enabled || SHORTCUTS_SUSPENDED.load(Ordering::SeqCst) {
        for (id, _) in DEFAULT_SHORTCUTS {
            statuses.insert((*id).to_string(), "inactive".to_string());
        }
        let mut guard = shortcut_status_map().lock().unwrap_or_else(|e| e.into_inner());
        *guard = statuses.clone();
        return statuses;
    }

    for (id, _) in DEFAULT_SHORTCUTS {
        let Some(accel) = bindings.get(*id).and_then(|v| v.clone()) else {
            statuses.insert((*id).to_string(), "inactive".to_string());
            continue;
        };
        let action_owned = (*id).to_string();
        let res = gs.on_shortcut(accel.as_str(), move |app_h, _shortcut, event| {
            if event.state() == ShortcutState::Pressed {
                dispatch_native_shortcut_action(app_h, &action_owned);
            }
        });
        statuses.insert(
            (*id).to_string(),
            if res.is_ok() { "ok" } else { "conflict" }.to_string(),
        );
    }

    let mut guard = shortcut_status_map().lock().unwrap_or_else(|e| e.into_inner());
    *guard = statuses.clone();
    statuses
}

pub fn handle_shortcuts_settings_rpc(app: &AppHandle, payload: &Value) {
    let msg_type = payload.get("type").and_then(|v| v.as_str()).unwrap_or("");
    let req_id = payload.get("requestId").cloned();

    match msg_type {
        "request_shortcut_statuses" => {
            let statuses = shortcut_status_map()
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .clone();
            let _ = app.emit(
                "gili-settings-sync",
                json!({ "type": "shortcut_statuses", "statuses": statuses }),
            );
        }
        "shortcuts_suspend_request" => {
            SHORTCUTS_SUSPENDED.store(true, Ordering::SeqCst);
            let _ = app.global_shortcut().unregister_all();
            if let Some(rid) = req_id {
                let _ = app.emit(
                    "gili-settings-sync",
                    json!({ "type": "shortcuts_ipc_reply", "requestId": rid, "result": { "success": true } }),
                );
            }
        }
        "shortcuts_resume_request" => {
            SHORTCUTS_SUSPENDED.store(false, Ordering::SeqCst);
            let statuses = sync_native_global_shortcuts(app);
            let _ = app.emit(
                "gili-settings-sync",
                json!({ "type": "shortcut_statuses", "statuses": statuses }),
            );
            if let Some(rid) = req_id {
                let _ = app.emit(
                    "gili-settings-sync",
                    json!({ "type": "shortcuts_ipc_reply", "requestId": rid, "result": { "success": true } }),
                );
            }
        }
        "shortcuts_update_request" => {
            SHORTCUTS_SUSPENDED.store(false, Ordering::SeqCst);
            let action_id = payload
                .get("actionId")
                .and_then(|v| v.as_str())
                .unwrap_or("");
            let new_shortcut = payload
                .get("newShortcut")
                .and_then(|v| v.as_str())
                .map(|s| s.trim().to_string())
                .filter(|s| !s.is_empty());
            let (enabled, mut bindings) = read_shortcuts_config();
            if !action_id.is_empty() {
                bindings.insert(action_id.to_string(), new_shortcut);
                persist_shortcuts_config(enabled, &bindings);
            }
            let statuses = sync_native_global_shortcuts(app);
            let status_for_action = statuses
                .get(action_id)
                .cloned()
                .unwrap_or_else(|| "ok".to_string());
            let _ = app.emit(
                "gili-settings-sync",
                json!({ "type": "shortcut_statuses", "statuses": statuses }),
            );
            if let Some(rid) = req_id {
                let _ = app.emit(
                    "gili-settings-sync",
                    json!({
                        "type": "shortcuts_ipc_reply",
                        "requestId": rid,
                        "result": { "success": status_for_action != "conflict", "status": status_for_action }
                    }),
                );
            }
        }
        "shortcuts_enabled_request" => {
            SHORTCUTS_SUSPENDED.store(false, Ordering::SeqCst);
            let next_enabled = payload.get("enabled").and_then(|v| v.as_bool()).unwrap_or(true);
            let (_, bindings) = read_shortcuts_config();
            persist_shortcuts_config(next_enabled, &bindings);
            let statuses = sync_native_global_shortcuts(app);
            let _ = app.emit(
                "gili-settings-sync",
                json!({ "type": "shortcut_statuses", "statuses": statuses }),
            );
            if let Some(rid) = req_id {
                let _ = app.emit(
                    "gili-settings-sync",
                    json!({ "type": "shortcuts_ipc_reply", "requestId": rid, "result": { "success": true } }),
                );
            }
        }
        _ => {}
    }
}

// --- Native Weather, Prayer, Water, Todo & Auto-Compact Background Loop ---

pub fn get_cached_geo_location() -> Option<(String, f64, f64)> {
    CACHED_GEO
        .get_or_init(|| Mutex::new(None))
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .as_ref()
        .map(|(_, coords)| coords.clone())
}

fn resolve_geo_location() -> (String, f64, f64) {
    let custom_city = crate::native_settings_sync::get_setting_str("opt_weather_custom_city", "");
    let cache_key = custom_city.trim().to_ascii_lowercase();
    let slot = CACHED_GEO.get_or_init(|| Mutex::new(None));
    if let Some((cached_key, cached_coords)) = slot.lock().unwrap_or_else(|e| e.into_inner()).clone() {
        if cached_key == cache_key {
            return cached_coords;
        }
    }

    if !custom_city.trim().is_empty() {
        let encoded = custom_city.trim().replace(' ', "%20");
        let url = format!(
            "https://geocoding-api.open-meteo.com/v1/search?name={}&count=1&format=json",
            encoded
        );
        if let Ok(resp) = ureq::get(&url).timeout(Duration::from_secs(5)).call() {
            if let Ok(raw) = resp.into_string() {
                if let Ok(v) = serde_json::from_str::<Value>(&raw) {
                    if let Some(first) = v.get("results").and_then(|r| r.as_array()).and_then(|a| a.first()) {
                        let name = first.get("name").and_then(|x| x.as_str()).unwrap_or(custom_city.trim()).to_string();
                        let lat = first.get("latitude").and_then(|x| x.as_f64()).unwrap_or(-6.2088);
                        let lon = first.get("longitude").and_then(|x| x.as_f64()).unwrap_or(106.8456);
                        let cc = first
                            .get("country_code")
                            .and_then(|x| x.as_str())
                            .unwrap_or("ID")
                            .trim()
                            .to_ascii_uppercase();
                        let cname = first
                            .get("country")
                            .and_then(|x| x.as_str())
                            .unwrap_or(&cc)
                            .trim()
                            .to_string();
                        if cc.len() == 2 {
                            *CACHED_GEO_COUNTRY
                                .get_or_init(|| Mutex::new(None))
                                .lock()
                                .unwrap_or_else(|e| e.into_inner()) = Some((cc, cname));
                        }
                        let resolved = (name, lat, lon);
                        *slot.lock().unwrap_or_else(|e| e.into_inner()) =
                            Some((cache_key, resolved.clone()));
                        crate::desktop_widgets_bridge::sync_native_geo_to_widgets(&resolved.0, resolved.1, resolved.2);
                        return resolved;
                    }
                }
            }
        }
    }

    let mut resolved_country: Option<(String, String)> = None;
    let resolved = ureq::get("https://get.geojs.io/v1/ip/geo.json")
        .timeout(Duration::from_secs(5))
        .call()
        .ok()
        .and_then(|r| r.into_string().ok())
        .and_then(|raw| serde_json::from_str::<Value>(&raw).ok())
        .and_then(|v| {
            let city = v.get("city").and_then(|x| x.as_str()).unwrap_or("Jakarta").to_string();
            let lat = v.get("latitude").and_then(|x| x.as_str()).and_then(|s| s.parse::<f64>().ok())?;
            let lon = v.get("longitude").and_then(|x| x.as_str()).and_then(|s| s.parse::<f64>().ok())?;
            if let Some(cc_raw) = v.get("country_code").and_then(|x| x.as_str()) {
                let cc = cc_raw.trim().to_ascii_uppercase();
                if cc.len() == 2 {
                    let cname = v
                        .get("country")
                        .and_then(|x| x.as_str())
                        .unwrap_or(&cc)
                        .trim()
                        .to_string();
                    resolved_country = Some((cc, cname));
                }
            }
            Some((city, lat, lon))
        })
        .unwrap_or_else(|| ("Jakarta".to_string(), -6.2088, 106.8456));

    if let Some(country) = resolved_country {
        *CACHED_GEO_COUNTRY
            .get_or_init(|| Mutex::new(None))
            .lock()
            .unwrap_or_else(|e| e.into_inner()) = Some(country);
    }

    *slot.lock().unwrap_or_else(|e| e.into_inner()) = Some((cache_key, resolved.clone()));
    crate::desktop_widgets_bridge::sync_native_geo_to_widgets(&resolved.0, resolved.1, resolved.2);
    resolved
}

fn wmo_code_condition(code: i32, is_id: bool) -> &'static str {
    match code {
        0 => if is_id { "Cerah" } else { "Clear" },
        1 | 2 => if is_id { "Cerah Berawan" } else { "Partly Cloudy" },
        3 => if is_id { "Mendung" } else { "Overcast" },
        45 | 48 => if is_id { "Berkabut" } else { "Foggy" },
        51..=57 => if is_id { "Gerimis" } else { "Drizzle" },
        61..=65 | 80..=82 => if is_id { "Hujan" } else { "Rain" },
        71..=77 => if is_id { "Salju" } else { "Snow" },
        95..=99 => if is_id { "Badai Petir" } else { "Thunderstorm" },
        _ => if is_id { "Berawan" } else { "Cloudy" },
    }
}

fn fetch_and_push_weather(city: &str, lat: f64, lon: f64) -> bool {
    let url = format!(
        "https://api.open-meteo.com/v1/forecast?latitude={:.4}&longitude={:.4}&current=temperature_2m,weather_code,precipitation&timezone=auto",
        lat, lon
    );
    let Ok(resp) = ureq::get(&url).timeout(Duration::from_secs(6)).call() else {
        return false;
    };
    let Ok(raw) = resp.into_string() else {
        return false;
    };
    let Ok(val) = serde_json::from_str::<Value>(&raw) else {
        return false;
    };
    let Some(cur) = val.get("current") else {
        return false;
    };
    let temp_c = cur.get("temperature_2m").and_then(|v| v.as_f64()).unwrap_or(28.0);
    let mut code = cur.get("weather_code").and_then(|v| v.as_i64()).unwrap_or(1) as i32;
    let precip = cur.get("precipitation").and_then(|v| v.as_f64()).unwrap_or(0.0);
    if code == 51 && precip < 0.25 {
        code = 2;
    }

    let unit = crate::native_settings_sync::get_setting_str("opt_temp_unit", "C");
    let display_temp = if unit.eq_ignore_ascii_case("F") || unit.eq_ignore_ascii_case("fahrenheit") {
        (temp_c * 9.0 / 5.0 + 32.0).round() as i32
    } else {
        temp_c.round() as i32
    };
    let temp_str = format!("{}°", display_temp);
    let is_id = crate::native_settings_sync::is_language_id();
    let cond = wmo_code_condition(code, is_id);

    let wx_payload = json!({
        "temp": temp_str,
        "code": code,
        "condition": cond,
        "locationName": city,
    });
    *CACHED_WEATHER_SNAP
        .get_or_init(|| Mutex::new(None))
        .lock()
        .unwrap_or_else(|e| e.into_inner()) = Some(wx_payload.clone());

    crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
        "weather": wx_payload,
    }));

    crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[json!({
        "id": "cuaca",
        "primaryText": temp_str,
        "secondaryText": cond,
        "compactText": temp_str,
        "badgeText": city,
        "activeIndex": code
    })]);
    crate::standby_window::native_bridge::push_native_standby_data_now();
    true
}

fn local_tz_offset_hours() -> f64 {
    gili_widgets::widgets::local_utc_offset_hours()
}

fn parse_hhmm_minutes(s: &str) -> Option<i32> {
    let mut parts = s.trim().split(':');
    let h: i32 = parts.next()?.parse().ok()?;
    let m: i32 = parts.next()?.parse().ok()?;
    Some(h * 60 + m)
}

fn apply_hhmm_offset(hhmm: &str, offset_min: i32) -> String {
    let Some(base) = parse_hhmm_minutes(hhmm) else {
        return hhmm.to_string();
    };
    let shifted = (base + offset_min).rem_euclid(1440);
    format!("{:02}:{:02}", shifted / 60, shifted % 60)
}

static CACHED_PRAYER_POPOVER: OnceLock<Mutex<Option<Value>>> = OnceLock::new();
static CACHED_AQI_SNAP: OnceLock<Mutex<Option<Value>>> = OnceLock::new();

pub fn get_cached_prayer_popover_data() -> Option<Value> {
    CACHED_PRAYER_POPOVER
        .get_or_init(|| Mutex::new(None))
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
}

pub fn get_cached_aqi_data() -> Option<Value> {
    CACHED_AQI_SNAP
        .get_or_init(|| Mutex::new(None))
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
}

fn fetch_and_push_aqi(city: &str, lat: f64, lon: f64) -> bool {
    let url = format!(
        "https://air-quality-api.open-meteo.com/v1/air-quality?latitude={:.4}&longitude={:.4}&current=us_aqi,pm2_5,pm10",
        lat, lon
    );
    let Ok(resp) = ureq::get(&url).timeout(Duration::from_secs(6)).call() else {
        return false;
    };
    let Ok(raw) = resp.into_string() else {
        return false;
    };
    let Ok(val) = serde_json::from_str::<Value>(&raw) else {
        return false;
    };
    let Some(cur) = val.get("current") else {
        return false;
    };
    let aqi = cur.get("us_aqi").and_then(|v| v.as_f64()).unwrap_or(0.0).round() as i32;
    if aqi <= 0 {
        return false;
    }
    let pm25 = cur.get("pm2_5").and_then(|v| v.as_f64()).unwrap_or(0.0);
    let pm10 = cur.get("pm10").and_then(|v| v.as_f64()).unwrap_or(0.0);
    let is_id = crate::native_settings_sync::is_language_id();
    let label = if aqi <= 50 {
        if is_id { "Baik" } else { "Good" }
    } else if aqi <= 100 {
        if is_id { "Sedang" } else { "Moderate" }
    } else if aqi <= 150 {
        if is_id { "Sensitif" } else { "Sensitive" }
    } else {
        if is_id { "Tidak Sehat" } else { "Unhealthy" }
    };
    let snap = json!({
        "aqi": aqi,
        "pm25": pm25,
        "pm10": pm10,
        "label": label,
        "city": city,
    });
    *CACHED_AQI_SNAP
        .get_or_init(|| Mutex::new(None))
        .lock()
        .unwrap_or_else(|e| e.into_inner()) = Some(snap);

    crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[json!({
        "id": "kualitas_udara",
        "primaryText": format!("AQI {}", aqi),
        "secondaryText": format!("{} \u{00B7} PM2.5 {:.0}", label, pm25),
        "compactText": format!("{}", aqi),
        "badgeText": label,
        "progress": (aqi as f32 / 200.0).clamp(0.05, 1.0),
        "alert": aqi > 150,
        "items": [
            { "id": "pm25", "title": "PM2.5", "sub": format!("{:.1}", pm25) },
            { "id": "pm10", "title": "PM10", "sub": format!("{:.1}", pm10) }
        ]
    })]);
    true
}

static PRAYER_FORCE_REFRESH: AtomicBool = AtomicBool::new(false);
static CACHED_PRAYER_GEO: OnceLock<Mutex<Option<(String, (String, f64, f64))>>> = OnceLock::new();

fn resolve_prayer_city_coords(city_name: &str) -> Option<(String, f64, f64)> {
    let trimmed = city_name.trim();
    if trimmed.is_empty() {
        return None;
    }
    let key = trimmed.to_ascii_lowercase();
    let slot = CACHED_PRAYER_GEO.get_or_init(|| Mutex::new(None));
    if let Some((cached_key, coords)) = slot.lock().unwrap_or_else(|e| e.into_inner()).clone() {
        if cached_key == key {
            return Some(coords);
        }
    }

    let mut encoded = String::with_capacity(trimmed.len() * 2);
    for b in trimmed.as_bytes() {
        if b.is_ascii_alphanumeric() || matches!(*b, b'-' | b'_' | b'.' | b'~') {
            encoded.push(*b as char);
        } else {
            use std::fmt::Write;
            let _ = write!(&mut encoded, "%{:02X}", b);
        }
    }
    let url = format!(
        "https://geocoding-api.open-meteo.com/v1/search?name={}&count=1&format=json",
        encoded
    );
    let resp = ureq::get(&url).timeout(Duration::from_secs(4)).call().ok()?;
    let raw = resp.into_string().ok()?;
    let v: Value = serde_json::from_str(&raw).ok()?;
    let first = v.get("results")?.as_array()?.first()?;
    let name = first
        .get("name")
        .and_then(|x| x.as_str())
        .unwrap_or(trimmed)
        .to_string();
    let lat = first.get("latitude").and_then(|x| x.as_f64())?;
    let lon = first.get("longitude").and_then(|x| x.as_f64())?;
    let coords = (name, lat, lon);
    *slot.lock().unwrap_or_else(|e| e.into_inner()) = Some((key, coords.clone()));
    Some(coords)
}

pub(crate) fn trigger_prayer_refresh_now() {
    PRAYER_FORCE_REFRESH.store(true, Ordering::SeqCst);
}

fn compute_next_prayer_from_shifted(
    is_id: bool,
    now_min: i32,
    subuh: &str,
    dzuhur: &str,
    ashar: &str,
    maghrib: &str,
    isya: &str,
) -> (String, String, String) {
    let parse_min = |s: &str| -> Option<i32> {
        let mut parts = s.split(':');
        let h: i32 = parts.next()?.trim().parse().ok()?;
        let m: i32 = parts.next()?.trim().parse().ok()?;
        Some(h * 60 + m)
    };
    let list: [(&str, &str); 5] = if is_id {
        [
            ("Subuh", subuh),
            ("Dzuhur", dzuhur),
            ("Ashar", ashar),
            ("Maghrib", maghrib),
            ("Isya", isya),
        ]
    } else {
        [
            ("Fajr", subuh),
            ("Dhuhr", dzuhur),
            ("Asr", ashar),
            ("Maghrib", maghrib),
            ("Isha", isya),
        ]
    };
    let mut chosen = (list[0].0.to_string(), list[0].1.to_string(), 24 * 60 - now_min + parse_min(list[0].1).unwrap_or(270));
    for (name, t) in list {
        if let Some(tm) = parse_min(t) {
            if tm > now_min {
                chosen = (name.to_string(), t.to_string(), tm - now_min);
                break;
            }
        }
    }
    let diff = chosen.2.max(0);
    let h = diff / 60;
    let m = diff % 60;
    let cd = if h > 0 {
        if is_id { format!("-{}j {}m", h, m) } else { format!("-{}h {}m", h, m) }
    } else {
        format!("-{}m", m)
    };
    (chosen.0, chosen.1, cd)
}

fn sync_prayer_and_check_alerts(
    city: &str,
    lat: f64,
    lon: f64,
    fired_prayer_keys: &mut HashSet<String>,
) {
    let st = unsafe { windows::Win32::System::SystemInformation::GetLocalTime() };
    let year = st.wYear as i32;
    let month = st.wMonth as i32;
    let day = st.wDay as i32;
    let hour = st.wHour as i32;
    let min = st.wMinute as i32;
    let tz = local_tz_offset_hours();

    let stores = crate::native_stores::get_stores_snapshot();
    let pr_store = &stores.prayer;
    let custom_city_name = pr_store
        .get("cityName")
        .and_then(|v| v.as_str())
        .filter(|s| !s.trim().is_empty())
        .map(|s| s.trim().to_string());
    let custom_city_enabled = pr_store
        .get("isCustomCity")
        .and_then(|v| v.as_bool())
        .unwrap_or(false);
    let city_offset_min = if custom_city_enabled {
        pr_store.get("cityOffsetMin").and_then(|v| v.as_i64()).unwrap_or(0) as i32
    } else {
        0
    };
    let (effective_city, eff_lat, eff_lon, eff_offset) = if custom_city_enabled {
        let cname = custom_city_name.as_deref().unwrap_or(city);
        if let Some((resolved_name, rlat, rlon)) = resolve_prayer_city_coords(cname) {
            (resolved_name, rlat, rlon, 0)
        } else {
            (cname.to_string(), lat, lon, city_offset_min)
        }
    } else {
        (city.to_string(), lat, lon, 0)
    };

    let empty_holidays = std::path::PathBuf::new();
    let hijri = gili_widgets::providers::prayer_calc::build_hijri_holiday_snapshot(
        year,
        month,
        day,
        0,
        &empty_holidays,
    );
    let snap = gili_widgets::providers::prayer_calc::build_prayer_snapshot(
        &effective_city,
        eff_lat,
        eff_lon,
        tz,
        year,
        month,
        day,
        hour,
        min,
        hijri.is_ramadan,
    );

    let imsak = apply_hhmm_offset(&snap.times.imsak, eff_offset);
    let terbit = apply_hhmm_offset(&snap.times.terbit, eff_offset);
    let subuh = apply_hhmm_offset(&snap.times.subuh, eff_offset);
    let dzuhur = apply_hhmm_offset(&snap.times.dzuhur, eff_offset);
    let ashar = apply_hhmm_offset(&snap.times.ashar, eff_offset);
    let maghrib = apply_hhmm_offset(&snap.times.maghrib, eff_offset);
    let isya = apply_hhmm_offset(&snap.times.isya, eff_offset);

    let timings_json = json!({
        "Imsak": imsak,
        "Sunrise": terbit,
        "Fajr": subuh,
        "Dhuhr": dzuhur,
        "Asr": ashar,
        "Maghrib": maghrib,
        "Isha": isya,
    });

    let is_id = crate::native_settings_sync::is_language_id();
    let (next_name, next_time, countdown_label) = compute_next_prayer_from_shifted(
        is_id,
        hour * 60 + min,
        &subuh,
        &dzuhur,
        &ashar,
        &maghrib,
        &isya,
    );

    *CACHED_PRAYER_POPOVER
        .get_or_init(|| Mutex::new(None))
        .lock()
        .unwrap_or_else(|e| e.into_inner()) = Some(json!({
        "city": effective_city,
        "hijriDate": hijri.hijri_formatted,
        "nextName": next_name,
        "nextTime": next_time,
        "countdown": countdown_label,
        "timings": timings_json,
    }));

    crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
        "prayer": {
            "locationName": effective_city,
            "hijriDate": hijri.hijri_formatted,
            "timings": timings_json,
        }
    }));

    let comp_flags: [bool; 5] = {
        let mut out = [false; 5];
        if let Some(arr) = pr_store.get("completed").and_then(|v| v.as_array()) {
            for (i, v) in arr.iter().take(5).enumerate() {
                out[i] = v.as_bool().unwrap_or(false);
            }
        }
        out
    };
    crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[json!({
        "id": "waktu_sholat",
        "primaryText": next_time,
        "secondaryText": next_name,
        "compactText": next_time,
        "badgeText": countdown_label,
        "items": [
            { "id": "fajr", "title": if is_id { "Subuh" } else { "Fajr" }, "sub": subuh, "done": comp_flags[0] },
            { "id": "dhuhr", "title": if is_id { "Dzuhur" } else { "Dhuhr" }, "sub": dzuhur, "done": comp_flags[1] },
            { "id": "asr", "title": if is_id { "Ashar" } else { "Asr" }, "sub": ashar, "done": comp_flags[2] },
            { "id": "maghrib", "title": "Maghrib", "sub": maghrib, "done": comp_flags[3] },
            { "id": "isha", "title": if is_id { "Isya" } else { "Isha" }, "sub": isya, "done": comp_flags[4] }
        ]
    })]);

    if !crate::native_settings_sync::is_notch_tab_enabled("prayer_reminder") {
        return;
    }

    let all_rem_enabled = pr_store
        .get("allRemindersEnabled")
        .and_then(|v| v.as_bool())
        .unwrap_or(true);
    if !all_rem_enabled {
        return;
    }
    let pre_enabled = pr_store
        .get("preReminderEnabled")
        .and_then(|v| v.as_bool())
        .unwrap_or(true);
    let pre_mins = pr_store
        .get("preReminderMinutes")
        .and_then(|v| v.as_i64())
        .unwrap_or(10)
        .clamp(1, 30) as i32;
    let also_at_adzan = pr_store
        .get("alsoAtAdzan")
        .and_then(|v| v.as_bool())
        .unwrap_or(true);
    let adzan_vol = pr_store
        .get("adzanVolume")
        .and_then(|v| v.as_f64())
        .unwrap_or(70.0)
        .clamp(0.0, 100.0);
    let enabled_prayers: [bool; 5] = pr_store
        .get("prayerNotif")
        .and_then(|v| v.as_array())
        .map(|arr| {
            let mut out = [true; 5];
            for (i, item) in arr.iter().take(5).enumerate() {
                out[i] = item.as_bool().unwrap_or(true);
            }
            out
        })
        .unwrap_or([true; 5]);

    let now_m = hour * 60 + min;
    let date_prefix = format!("{:04}-{:02}-{:02}", year, month, day);
    fired_prayer_keys.retain(|k| k.starts_with(&date_prefix));
    let schedule = [
        (0, &subuh),
        (1, &dzuhur),
        (2, &ashar),
        (3, &maghrib),
        (4, &isya),
    ];
    for (idx, t_str) in schedule {
        if !enabled_prayers[idx] {
            continue;
        }
        let Some(p_min) = parse_hhmm_minutes(t_str) else {
            continue;
        };
        let diff = p_min - now_m;
        if pre_enabled && diff >= (pre_mins - 1).max(1) && diff <= pre_mins {
            let key = format!("{}_pre_{}", date_prefix, idx);
            if fired_prayer_keys.insert(key) {
                crate::taskbar_sidecar_notch::push_notch_sidecar_toast(json!({
                    "kind": "prayer",
                    "isPrayerTime": false,
                    "prayerIndex": idx,
                    "minutesLeft": diff,
                    "durationMs": 15000,
                }));
                play_system_cue("reminder");
            }
        } else if also_at_adzan && (-1..=0).contains(&diff) {
            let key = format!("{}_exact_{}", date_prefix, idx);
            if fired_prayer_keys.insert(key) {
                crate::taskbar_sidecar_notch::push_notch_sidecar_toast(json!({
                    "kind": "prayer",
                    "isPrayerTime": true,
                    "prayerIndex": idx,
                    "minutesLeft": 0,
                    "durationMs": 180000,
                }));
                if adzan_vol > 0.0 {
                    crate::native_audio::play_cue("adzan", Some(adzan_vol));
                }
            }
        }
    }
}

fn check_todo_deadline_reminders(fired_todo_keys: &mut HashSet<String>) {
    let stores = crate::native_stores::get_stores_snapshot();
    let arr = stores
        .todos
        .as_array()
        .or_else(|| stores.todos.get("items").and_then(|v| v.as_array()));
    let Some(items) = arr else {
        return;
    };
    let now_ms = crate::native_stores::now_epoch_ms() as i64;
    let is_id = crate::native_settings_sync::is_language_id();
    for item in items {
        if item.get("completed").and_then(|v| v.as_bool()).unwrap_or(false) {
            continue;
        }
        let due_ms = item.get("dueAtMs").and_then(|v| v.as_i64()).unwrap_or(0);
        if due_ms <= 0 {
            continue;
        }
        let text = item.get("text").and_then(|v| v.as_str()).unwrap_or("").trim();
        if text.is_empty() {
            continue;
        }
        let tid = item
            .get("id")
            .map(|v| v.to_string())
            .unwrap_or_else(|| text.to_string());
        let diff_sec = (due_ms - now_ms) / 1000;
        let remind_on_time = item.get("remindOnTime").and_then(|v| v.as_bool()).unwrap_or(true);
        let remind_10m = item.get("remind10m").and_then(|v| v.as_bool()).unwrap_or(true);
        let remind_1h = item.get("remind1h").and_then(|v| v.as_bool()).unwrap_or(false);

        let checks = [
            (remind_1h, 3600, "1h", if is_id { "Tenggat 1 jam lagi" } else { "Due in 1 hour" }),
            (remind_10m, 600, "10m", if is_id { "Tenggat 10 menit lagi" } else { "Due in 10 minutes" }),
            (remind_on_time, 0, "now", if is_id { "Tenggat tugas sekarang!" } else { "Task is due now!" }),
        ];
        for (enabled, target_s, tag, title) in checks {
            if !enabled {
                continue;
            }
            if diff_sec <= target_s && diff_sec >= target_s - 45 {
                let key = format!("{}_{}_{}", tid, due_ms, tag);
                if fired_todo_keys.insert(key) {
                    crate::taskbar_sidecar_notch::push_notch_sidecar_toast(json!({
                        "kind": "notif",
                        "notifKind": "reminder",
                        "appName": "Gili To-Do",
                        "title": title,
                        "body": text,
                        "compactPill": false,
                        "durationMs": 7000,
                    }));
                    play_system_cue("reminder");
                }
            }
        }
    }
    if fired_todo_keys.len() > 200 {
        fired_todo_keys.clear();
    }
}

fn check_water_reminder(last_water_alert: &mut Instant) {
    let stores = crate::native_stores::get_stores_snapshot();
    let enabled = stores
        .water
        .get("reminderEnabled")
        .and_then(|v| v.as_bool())
        .unwrap_or(false);
    if !enabled {
        return;
    }
    let interval_min = stores
        .water
        .get("reminderIntervalMin")
        .and_then(|v| v.as_u64())
        .unwrap_or(60)
        .max(15);
    if last_water_alert.elapsed() < Duration::from_secs(interval_min * 60) {
        return;
    }
    let dnd_focus = stores
        .water
        .get("dndFocus")
        .and_then(|v| v.as_bool())
        .unwrap_or(true);
    if dnd_focus && crate::windows_dnd::get_windows_dnd() {
        return;
    }
    let intake = stores
        .water
        .get("todayMl")
        .or_else(|| stores.water.get("todayIntakeMl"))
        .or_else(|| stores.water.get("intakeMl"))
        .and_then(|v| v.as_u64())
        .unwrap_or(0);
    let goal = stores
        .water
        .get("dailyTargetMl")
        .or_else(|| stores.water.get("dailyGoalMl"))
        .or_else(|| stores.water.get("goalMl"))
        .and_then(|v| v.as_u64())
        .unwrap_or(2000);
    if intake >= goal {
        return;
    }
    let st = unsafe { windows::Win32::System::SystemInformation::GetLocalTime() };
    let start_h = stores.water.get("activeStartHour").and_then(|v| v.as_u64()).unwrap_or(8) as u16;
    let end_h = stores.water.get("activeEndHour").and_then(|v| v.as_u64()).unwrap_or(22) as u16;
    if st.wHour < start_h || st.wHour >= end_h {
        return;
    }
    *last_water_alert = Instant::now();
    crate::taskbar_sidecar_notch::push_notch_sidecar_toast(json!({
        "kind": "water",
        "waterKind": "drink",
        "loggedMl": 250,
        "durationMs": 8000,
    }));
    play_system_cue("water");
}

fn foreground_process_stem_if_external() -> Option<(windows::Win32::Foundation::HWND, String)> {
    unsafe {
        use windows::Win32::Foundation::CloseHandle;
        use windows::Win32::System::Threading::{
            OpenProcess, QueryFullProcessImageNameW, PROCESS_NAME_WIN32,
            PROCESS_QUERY_LIMITED_INFORMATION,
        };
        use windows::Win32::UI::WindowsAndMessaging::{GetForegroundWindow, GetWindowThreadProcessId};

        let fg = GetForegroundWindow();
        if fg.0.is_null() {
            return None;
        }
        let mut pid = 0u32;
        GetWindowThreadProcessId(fg, Some(&mut pid));
        if pid == 0 || pid == std::process::id() {
            return None;
        }
        let Ok(proc_h) = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, false, pid) else {
            return None;
        };
        let mut buf = [0u16; 512];
        let mut len = buf.len() as u32;
        let ok = QueryFullProcessImageNameW(
            proc_h,
            PROCESS_NAME_WIN32,
            windows::core::PWSTR(buf.as_mut_ptr()),
            &mut len,
        )
        .is_ok();
        let _ = CloseHandle(proc_h);
        if !ok || len == 0 {
            return None;
        }
        let path = String::from_utf16_lossy(&buf[..len as usize]);
        let stem = std::path::Path::new(&path)
            .file_stem()
            .and_then(|s| s.to_str())
            .unwrap_or("")
            .to_ascii_lowercase();
        Some((fg, stem))
    }
}

fn is_foreground_window_maximized() -> bool {
    let Some((fg, _)) = foreground_process_stem_if_external() else {
        return false;
    };
    unsafe { windows::Win32::UI::WindowsAndMessaging::IsZoomed(fg).as_bool() }
}

fn is_foreground_browser_window() -> bool {
    let Some((_, stem)) = foreground_process_stem_if_external() else {
        return false;
    };
    matches!(
        stem.as_str(),
        "chrome"
            | "msedge"
            | "firefox"
            | "brave"
            | "opera"
            | "vivaldi"
            | "arc"
            | "zen"
            | "waterfox"
            | "floorp"
            | "chromium"
            | "thorium"
            | "librewolf"
    )
}

pub fn ensure_native_background_services_started(app: &AppHandle) {
    if !crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
        return;
    }
    if SERVICES_STARTED
        .compare_exchange(false, true, Ordering::SeqCst, Ordering::SeqCst)
        .is_err()
    {
        return;
    }

    // 1. Register user global shortcuts natively in Rust
    let _ = sync_native_global_shortcuts(app);

    static SHARED_GEO: OnceLock<Mutex<(String, f64, f64)>> = OnceLock::new();
    let geo_lock = SHARED_GEO.get_or_init(|| Mutex::new(("Jakarta".to_string(), -6.2088, 106.8456)));

    // 2A. Dedicated weather & geo HTTP thread so blocking network calls never stall prayer/auto-compact
    let geo_for_weather = geo_lock;
    std::thread::Builder::new()
        .name("gili_native_weather_geo".into())
        .spawn(move || {
            let mut next_weather_at: Option<Instant> = None;
            let mut geo_resolved = false;
            loop {
                if !crate::taskbar_sidecar::is_sidecar_connected() {
                    std::thread::sleep(Duration::from_millis(600));
                    continue;
                }
                let force_w = WEATHER_FORCE_REFRESH.swap(false, Ordering::SeqCst);
                if !geo_resolved || force_w {
                    let next_geo = resolve_geo_location();
                    *geo_for_weather.lock().unwrap_or_else(|e| e.into_inner()) = next_geo;
                    geo_resolved = true;
                }
                let cur_geo = geo_for_weather
                    .lock()
                    .unwrap_or_else(|e| e.into_inner())
                    .clone();
                let weather_due = next_weather_at
                    .map(|due| Instant::now() >= due)
                    .unwrap_or(true);
                if force_w || weather_due {
                    let ok_w = fetch_and_push_weather(&cur_geo.0, cur_geo.1, cur_geo.2);
                    let _ = fetch_and_push_aqi(&cur_geo.0, cur_geo.1, cur_geo.2);
                    if ok_w {
                        next_weather_at = Some(Instant::now() + Duration::from_secs(600));
                    } else {
                        next_weather_at = Some(Instant::now() + Duration::from_secs(60));
                    }
                }
                std::thread::sleep(Duration::from_millis(800));
            }
        })
        .ok();

    // 2B. Fast local Prayer, Water & Auto-Compact background loop (zero blocking HTTP)
    std::thread::Builder::new()
        .name("gili_native_bg_services".into())
        .spawn(move || {
            let mut last_prayer: Option<Instant> = None;
            let mut last_water_check = Instant::now();
            let mut last_water_alert = Instant::now();
            let mut last_todo_check = Instant::now();
            let mut fired_prayer_keys: HashSet<String> = HashSet::new();
            let mut fired_todo_keys: HashSet<String> = HashSet::new();
            let mut last_compact_active = false;

            loop {
                if !crate::taskbar_sidecar::is_sidecar_connected() {
                    std::thread::sleep(Duration::from_millis(600));
                    continue;
                }

                let force_prayer = PRAYER_FORCE_REFRESH.swap(false, Ordering::SeqCst);
                if force_prayer
                    || last_prayer
                        .map(|t| t.elapsed() >= Duration::from_secs(15))
                        .unwrap_or(true)
                {
                    let cur_geo = geo_lock
                        .lock()
                        .unwrap_or_else(|e| e.into_inner())
                        .clone();
                    sync_prayer_and_check_alerts(&cur_geo.0, cur_geo.1, cur_geo.2, &mut fired_prayer_keys);
                    last_prayer = Some(Instant::now());
                }

                if last_water_check.elapsed() >= Duration::from_secs(30) {
                    check_water_reminder(&mut last_water_alert);
                    last_water_check = Instant::now();
                }

                if last_todo_check.elapsed() >= Duration::from_secs(5) {
                    check_todo_deadline_reminders(&mut fired_todo_keys);
                    last_todo_check = Instant::now();
                }

                // Foreground maximized / browser auto-compact sync to C++ Notch
                let compact_now = if crate::native_settings_sync::is_auto_compact_enabled() {
                    if crate::native_settings_sync::is_auto_compact_maximized_only() {
                        is_foreground_window_maximized()
                    } else {
                        is_foreground_browser_window()
                    }
                } else {
                    false
                };
                if compact_now != last_compact_active {
                    last_compact_active = compact_now;
                    crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({
                        "cmd": "set_compact",
                        "compact": compact_now,
                    }));
                }

                std::thread::sleep(Duration::from_millis(500));
            }
        })
        .ok();
}
