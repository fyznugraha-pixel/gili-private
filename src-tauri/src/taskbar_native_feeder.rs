use serde_json::{json, Value};
use std::collections::{HashMap, HashSet};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Condvar, Mutex, OnceLock};
use std::time::{Duration, Instant};
use tauri::Emitter;
use windows::Win32::System::Power::{GetSystemPowerStatus, SYSTEM_POWER_STATUS};

static FEEDER_STARTED: AtomicBool = AtomicBool::new(false);
static FORCE_REFRESH: AtomicBool = AtomicBool::new(false);
static REFRESH_WAKEUP: OnceLock<(Mutex<bool>, Condvar)> = OnceLock::new();
static CUSTOM_APP_ORDER: OnceLock<Mutex<Vec<String>>> = OnceLock::new();

fn refresh_wakeup_signal() -> &'static (Mutex<bool>, Condvar) {
    REFRESH_WAKEUP.get_or_init(|| (Mutex::new(false), Condvar::new()))
}

const APP_ORDER_KEY: &str = "gili_sidecar_app_order_v1";
const APP_UNPINNED_KEY: &str = "gili_navbar_unpinned_ids_v1";
const APP_EXTRA_PINNED_KEY: &str = "gili_navbar_extra_pinned_v1";
static UNPINNED_IDS_STORE: OnceLock<Mutex<Vec<String>>> = OnceLock::new();
static EXTRA_PINNED_STORE: OnceLock<Mutex<Vec<Value>>> = OnceLock::new();

fn is_generic_host_exe(exe: &str) -> bool {
    matches!(
        exe,
        "applicationframehost.exe"
            | "cmd.exe"
            | "powershell.exe"
            | "pwsh.exe"
            | "rundll32.exe"
            | "svchost.exe"
            | "wwahost.exe"
    )
}

fn extract_exe_key(raw: &str) -> String {
    let cleaned = raw.trim().trim_matches('"');
    if cleaned.is_empty() || cleaned.starts_with("shell:") || cleaned.starts_with("uwp:") {
        return String::new();
    }
    let base = cleaned
        .rsplit(|c| c == '\\' || c == '/')
        .next()
        .unwrap_or("")
        .to_ascii_lowercase();
    if base.ends_with(".exe") {
        base
    } else {
        String::new()
    }
}

fn strip_exe_suffix(name: &str) -> String {
    let trimmed = name.trim();
    let bytes = trimmed.as_bytes();
    if bytes.len() >= 4 && bytes[bytes.len() - 4..].eq_ignore_ascii_case(b".exe") {
        trimmed[..bytes.len() - 4].trim().to_string()
    } else {
        trimmed.to_string()
    }
}

fn custom_order_store() -> &'static Mutex<Vec<String>> {
    CUSTOM_APP_ORDER.get_or_init(|| {
        let initial = crate::native_settings_sync::get_setting(APP_ORDER_KEY)
            .and_then(|v| v.as_array().cloned())
            .map(|arr| {
                arr.into_iter()
                    .filter_map(|x| x.as_str().map(|s| s.to_string()))
                    .filter(|s| !s.is_empty())
                    .collect::<Vec<_>>()
            })
            .unwrap_or_default();
        Mutex::new(initial)
    })
}

fn unpinned_ids_store() -> &'static Mutex<Vec<String>> {
    UNPINNED_IDS_STORE.get_or_init(|| {
        let initial = crate::native_settings_sync::get_setting(APP_UNPINNED_KEY)
            .and_then(|v| v.as_array().cloned())
            .map(|arr| {
                arr.into_iter()
                    .filter_map(|x| x.as_str().map(|s| s.to_string()))
                    .filter(|s| !s.is_empty())
                    .collect::<Vec<_>>()
            })
            .unwrap_or_default();
        Mutex::new(initial)
    })
}

fn extra_pinned_store() -> &'static Mutex<Vec<Value>> {
    EXTRA_PINNED_STORE.get_or_init(|| {
        let initial = crate::native_settings_sync::get_setting(APP_EXTRA_PINNED_KEY)
            .and_then(|v| v.as_array().cloned())
            .unwrap_or_default();
        Mutex::new(initial)
    })
}

pub fn handle_sidecar_pin_action(
    action: &str,
    app_id: &str,
    name: &str,
    target_path: &str,
    lnk_path: &str,
    arguments: &str,
) {
    let id_clean = app_id.trim();
    if id_clean.is_empty() && target_path.trim().is_empty() && lnk_path.trim().is_empty() {
        return;
    }

    let is_shared_browser = crate::windows_pinned_apps::is_chromium_browser_exe(target_path);

    if action == "unpin" {
        let mut unpinned = unpinned_ids_store().lock().unwrap_or_else(|e| e.into_inner());
        if !id_clean.is_empty() && !unpinned.iter().any(|x| x == id_clean) {
            unpinned.push(id_clean.to_string());
        }
        let unpinned_clone = unpinned.clone();
        drop(unpinned);

        let mut extra = extra_pinned_store().lock().unwrap_or_else(|e| e.into_inner());
        extra.retain(|v| {
            let v_id = v.get("id").and_then(|x| x.as_str()).unwrap_or("");
            let v_tp = v.get("targetPath").and_then(|x| x.as_str()).unwrap_or("");
            let v_lnk = v.get("lnkPath").and_then(|x| x.as_str()).unwrap_or("");
            let match_id = !id_clean.is_empty() && v_id == id_clean;
            let match_tp = !is_shared_browser && !target_path.is_empty() && v_tp.eq_ignore_ascii_case(target_path);
            let match_lnk = !lnk_path.is_empty() && v_lnk.eq_ignore_ascii_case(lnk_path);
            !(match_id || match_tp || match_lnk)
        });
        let extra_clone = extra.clone();
        drop(extra);

        crate::native_settings_sync::set_setting_in_cache(
            APP_UNPINNED_KEY,
            json!(unpinned_clone),
            true,
        );
        crate::native_settings_sync::set_setting_in_cache(
            APP_EXTRA_PINNED_KEY,
            Value::Array(extra_clone),
            true,
        );
        trigger_immediate_refresh();
        return;
    }

    if action == "pin" {
        let mut unpinned = unpinned_ids_store().lock().unwrap_or_else(|e| e.into_inner());
        unpinned.retain(|x| x != id_clean);
        let unpinned_clone = unpinned.clone();
        drop(unpinned);

        let exe = extract_exe_key(target_path);
        let effective_id = if !id_clean.is_empty() {
            id_clean.to_string()
        } else if !exe.is_empty() {
            format!("pinned_{}", exe)
        } else {
            format!("pinned_{}", name.trim().to_ascii_lowercase())
        };

        let mut extra = extra_pinned_store().lock().unwrap_or_else(|e| e.into_inner());
        let already = extra.iter().any(|v| {
            let match_id = v.get("id").and_then(|x| x.as_str()) == Some(effective_id.as_str());
            let match_lnk = !lnk_path.is_empty()
                && v.get("lnkPath")
                    .and_then(|x| x.as_str())
                    .is_some_and(|p| p.eq_ignore_ascii_case(lnk_path));
            let match_tp = !is_shared_browser
                && !target_path.is_empty()
                && v.get("targetPath")
                    .and_then(|x| x.as_str())
                    .is_some_and(|p| p.eq_ignore_ascii_case(target_path));
            match_id || match_lnk || match_tp
        });
        if !already {
            extra.push(json!({
                "id": effective_id,
                "name": if name.trim().is_empty() { "App" } else { name.trim() },
                "targetPath": target_path,
                "lnkPath": lnk_path,
                "arguments": arguments,
            }));
        }
        let extra_clone = extra.clone();
        drop(extra);

        crate::native_settings_sync::set_setting_in_cache(
            APP_UNPINNED_KEY,
            json!(unpinned_clone),
            true,
        );
        crate::native_settings_sync::set_setting_in_cache(
            APP_EXTRA_PINNED_KEY,
            Value::Array(extra_clone),
            true,
        );
        trigger_immediate_refresh();
    }
}

pub fn trigger_immediate_refresh() {
    FORCE_REFRESH.store(true, Ordering::SeqCst);
    let (mu, cv) = refresh_wakeup_signal();
    let mut ready = mu.lock().unwrap_or_else(|e| e.into_inner());
    *ready = true;
    cv.notify_all();
}

pub fn handle_sidecar_reorder_apps(val: &Value) {
    let Some(order_arr) = val
        .get("orderedIds")
        .or_else(|| val.get("order"))
        .and_then(|v| v.as_array())
    else {
        return;
    };
    let next: Vec<String> = order_arr
        .iter()
        .filter_map(|v| v.as_str().map(|s| s.to_string()))
        .filter(|s| !s.is_empty())
        .collect();
    if next.is_empty() {
        return;
    }
    {
        let mut guard = custom_order_store().lock().unwrap_or_else(|e| e.into_inner());
        *guard = next.clone();
    }
    crate::native_settings_sync::set_setting_in_cache(APP_ORDER_KEY, json!(next), true);
    trigger_immediate_refresh();
}

pub fn handle_sidecar_reorder_modules(val: &Value) {
    let Some(mut nav_cfg) = crate::native_settings_sync::get_setting("opt_navbar_config") else {
        return;
    };
    let has_core_keys = nav_cfg.get("enabled").is_some() || nav_cfg.get("shape").is_some();
    if !has_core_keys {
        return;
    }

    let mut incoming_meta: HashMap<String, &Value> = HashMap::new();
    let mut incoming_canon_meta: HashMap<String, &Value> = HashMap::new();
    let order: Vec<String> = if let Some(mod_arr) = val.get("modules").and_then(|v| v.as_array()) {
        let mut ids = Vec::with_capacity(mod_arr.len());
        for item in mod_arr {
            if let Some(id) = item.get("id").and_then(|v| v.as_str()) {
                incoming_meta.insert(id.to_string(), item);
                incoming_canon_meta.insert(canonicalize_catalog_module_id(id), item);
                ids.push(id.to_string());
            }
        }
        ids
    } else if let Some(order_arr) = val.get("order").and_then(|v| v.as_array()) {
        order_arr
            .iter()
            .filter_map(|v| v.as_str().map(|s| s.to_string()))
            .collect()
    } else {
        return;
    };
    if order.is_empty() {
        return;
    }

    let mods = nav_cfg
        .get("modules")
        .and_then(|v| v.as_array())
        .cloned()
        .or_else(|| val.get("modules").and_then(|v| v.as_array()).cloned());
    let Some(mut sorted) = mods else {
        return;
    };

    let rank: HashMap<String, usize> = order
        .iter()
        .enumerate()
        .flat_map(|(i, id)| {
            let cid = canonicalize_catalog_module_id(id);
            [(id.clone(), i), (cid, i)]
        })
        .collect();

    for m in &mut sorted {
        let Some(obj) = m.as_object_mut() else { continue };
        let id = obj.get("id").and_then(|v| v.as_str()).unwrap_or("").to_string();
        let cid = canonicalize_catalog_module_id(&id);
        if let Some(inc) = incoming_meta.get(&id).or_else(|| incoming_canon_meta.get(&cid)) {
            if let Some(g) = inc.get("group").and_then(|v| v.as_u64()) {
                obj.insert("group".to_string(), json!(g));
            }
            if let Some(en) = inc.get("enabled").and_then(|v| v.as_bool()) {
                obj.insert("enabled".to_string(), json!(en));
            }
            if let Some(vw) = inc.get("view").and_then(|v| v.as_str()) {
                obj.insert("view".to_string(), json!(vw));
            }
            if let Some(fw) = inc.get("fwZone").and_then(|v| v.as_str()) {
                if fw.is_empty() {
                    obj.remove("fwZone");
                } else {
                    obj.insert("fwZone".to_string(), json!(fw));
                }
            }
        }
    }
    sorted.sort_by_key(|m| {
        let id = m.get("id").and_then(|v| v.as_str()).unwrap_or("");
        rank.get(id)
            .or_else(|| rank.get(&canonicalize_catalog_module_id(id)))
            .copied()
            .unwrap_or(usize::MAX)
    });
    if let Some(obj) = nav_cfg.as_object_mut() {
        obj.insert("modules".to_string(), Value::Array(sorted));
    }
    crate::native_settings_sync::persist_navbar_config_from_rust(&nav_cfg);
    if let Some(app) = crate::taskbar_sidecar::sidecar_app_handle() {
        let _ = app.emit("navbar_config_updated", &nav_cfg);
        let _ = app.emit("gili-navbar-config-sync", &nav_cfg);
    }
    let mut cfg_for_sidecar = nav_cfg;
    if let Some(obj) = cfg_for_sidecar.as_object_mut() {
        obj.insert(
            "language".to_string(),
            Value::String(crate::native_settings_sync::get_setting_str("opt_language", "en")),
        );
    }
    crate::taskbar_sidecar::push_taskbar_sidecar_config(cfg_for_sidecar);
}

fn canonicalize_catalog_module_id(raw: &str) -> String {
    let lower = raw.trim().to_ascii_lowercase();
    match lower.as_str() {
        "event" => "acara_berikutnya".to_string(),
        "todo" => "to_do_fokus".to_string(),
        "quicknote" => "catat_cepat".to_string(),
        "water" => "water_tracker".to_string(),
        "system" => "pantau_sistem".to_string(),
        "net" => "jaringan".to_string(),
        "battery" => "baterai_daya".to_string(),
        "audiodevice" | "audio_output" => "output_audio".to_string(),
        "virtual_desktop" => "desktop_virtual".to_string(),
        "focus" => "mode_fokus".to_string(),
        "media" => "sedang_diputar".to_string(),
        "weather" => "cuaca".to_string(),
        "clock" => "jam_dunia".to_string(),
        "streak" => "streak_kebiasaan".to_string(),
        "suhu_gpu" => "gpu_suhu".to_string(),
        "media_control" => "kontrol_media".to_string(),
        "quote" => "kutipan_harian".to_string(),
        "privasi_kamera_mik" => "privasi_kamera_mic".to_string(),
        "mixer" => "mixer_suara".to_string(),
        "prayer" => "waktu_sholat".to_string(),
        "dropzone" => "drop_zone_mini".to_string(),
        _ => lower,
    }
}

pub fn set_sidecar_module_view(module_id: &str, view: &str) -> bool {
    if module_id.is_empty() {
        return false;
    }
    let Some(mut nav_cfg) = crate::native_settings_sync::get_setting("opt_navbar_config") else {
        return false;
    };
    let target_cid = canonicalize_catalog_module_id(module_id);
    let next_view = if view.eq_ignore_ascii_case("full") || view.eq_ignore_ascii_case("pill") {
        "full"
    } else {
        "compact"
    };
    let mut updated = false;
    if let Some(mods) = nav_cfg.get_mut("modules").and_then(|v| v.as_array_mut()) {
        for m in mods.iter_mut() {
            let entry_id = m.get("id").and_then(|v| v.as_str()).unwrap_or("");
            if !entry_id.is_empty() && canonicalize_catalog_module_id(entry_id) == target_cid {
                if let Some(obj) = m.as_object_mut() {
                    obj.insert("view".to_string(), json!(next_view));
                    updated = true;
                }
            }
        }
    }
    if updated {
        crate::native_settings_sync::persist_navbar_config_from_rust(&nav_cfg);
        let mut cfg_for_sidecar = nav_cfg.clone();
        if let Some(obj) = cfg_for_sidecar.as_object_mut() {
            obj.insert(
                "language".to_string(),
                Value::String(crate::native_settings_sync::get_setting_str("opt_language", "en")),
            );
        }
        crate::taskbar_sidecar::push_taskbar_sidecar_config(cfg_for_sidecar);
        if let Some(app) = crate::taskbar_sidecar::sidecar_app_handle() {
            let _ = app.emit("navbar_config_updated", &nav_cfg);
            let _ = app.emit("gili-navbar-config-sync", &nav_cfg);
        }
        return true;
    }
    false
}

pub fn handle_sidecar_module_quick_action(module_id: &str, action: &str) -> bool {
    if action == "toggle_play_pause" && module_id == "pomodoro" {
        if let Ok(pomo) = crate::native_stores::apply_pomodoro_command("toggle") {
            if pomo.mute_notifs_on_focus {
                let dnd = pomo.is_running && pomo.mode == crate::native_stores::PomodoroMode::Focus;
                let _ = crate::windows_dnd::set_windows_dnd(dnd);
                crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                    "control": { "dndActive": dnd },
                    "notifications": { "dndActive": dnd }
                }));
            }
            let snap = crate::native_stores::get_stores_snapshot();
            crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({ "pomodoro": snap.pomodoro }));
        }
        push_stateful_module_snapshots_now();
        return true;
    }
    if action == "context" && !module_id.is_empty() {
        let Some(nav_cfg) = crate::native_settings_sync::get_setting("opt_navbar_config") else {
            return false;
        };
        let target_cid = canonicalize_catalog_module_id(module_id);
        let cur_view = nav_cfg
            .get("modules")
            .and_then(|v| v.as_array())
            .and_then(|mods| {
                mods.iter().find(|m| {
                    m.get("id")
                        .and_then(|v| v.as_str())
                        .is_some_and(|s| canonicalize_catalog_module_id(s) == target_cid)
                })
            })
            .and_then(|m| m.get("view").and_then(|v| v.as_str()))
            .unwrap_or("compact");
        let next_view = if cur_view == "full" { "compact" } else { "full" };
        return set_sidecar_module_view(module_id, next_view);
    }
    false
}

struct MergedAppItem {
    id: String,
    name: String,
    exe: String,
    lnk_path: String,
    target_path: String,
    arguments: String,
    icon_data_url: String,
    is_pinned: bool,
    is_running: bool,
    is_active: bool,
    windows: Vec<Value>,
}

fn read_master_volume_and_mute() -> (f32, bool) {
    unsafe {
        use windows::Win32::Media::Audio::Endpoints::IAudioEndpointVolume;
        use windows::Win32::Media::Audio::{eMultimedia, eRender, IMMDeviceEnumerator, MMDeviceEnumerator};
        use windows::Win32::System::Com::{
            CoCreateInstance, CoInitializeEx, CoUninitialize, CLSCTX_ALL, COINIT_MULTITHREADED,
        };

        struct ComScope(bool);
        impl Drop for ComScope {
            fn drop(&mut self) {
                if self.0 {
                    unsafe { CoUninitialize(); }
                }
            }
        }
        let _com = ComScope(CoInitializeEx(None, COINIT_MULTITHREADED).is_ok());
        let Ok(enumerator): Result<IMMDeviceEnumerator, _> =
            CoCreateInstance(&MMDeviceEnumerator, None, CLSCTX_ALL)
        else {
            return (0.72, false);
        };
        let Ok(device) = enumerator.GetDefaultAudioEndpoint(eRender, eMultimedia) else {
            return (0.72, false);
        };
        let Ok(endpoint): Result<IAudioEndpointVolume, _> = device.Activate(CLSCTX_ALL, None) else {
            return (0.72, false);
        };
        let vol = endpoint.GetMasterVolumeLevelScalar().unwrap_or(0.72).clamp(0.0, 1.0);
        let muted = endpoint.GetMute().map(|b| b.as_bool()).unwrap_or(false) || vol <= 0.005;
        (vol, muted)
    }
}

fn read_battery_telemetry() -> (bool, u8, bool) {
    let mut sps = SYSTEM_POWER_STATUS::default();
    let ok = unsafe { GetSystemPowerStatus(&mut sps).is_ok() };
    if !ok || (sps.BatteryFlag & 128) != 0 || sps.BatteryLifePercent == 255 {
        return (false, 100, false);
    }
    let charging = sps.ACLineStatus == 1 || (sps.BatteryFlag & 8) != 0;
    (true, sps.BatteryLifePercent.min(100), charging)
}

fn read_wifi_connected_fast() -> bool {
    crate::connectivity::is_network_up_fast()
}

fn gregorian_to_jdn(y: i32, m: i32, d: i32) -> i32 {
    let a = (14 - m) / 12;
    let y2 = y + 4800 - a;
    let m2 = m + 12 * a - 3;
    d + (153 * m2 + 2) / 5 + 365 * y2 + y2 / 4 - y2 / 100 + y2 / 400 - 32045
}

fn parse_ymd_prefix(s: &str) -> Option<(i32, i32, i32)> {
    let bytes = s.as_bytes();
    if bytes.len() < 10 || bytes[4] != b'-' || bytes[7] != b'-' {
        return None;
    }
    let y = s.get(0..4)?.parse::<i32>().ok()?;
    let m = s.get(5..7)?.parse::<i32>().ok()?;
    let d = s.get(8..10)?.parse::<i32>().ok()?;
    if !(1..=12).contains(&m) || !(1..=31).contains(&d) {
        return None;
    }
    Some((y, m, d))
}

fn find_next_todo_agenda_label(pending: &[&Value], is_id: bool) -> String {
    let (year, month, day, _, _, _, _) = gili_widgets::widgets::local_datetime_parts();
    let today_jdn = gregorian_to_jdn(year, month as i32, day as i32);
    let tz_offset_secs = (gili_widgets::widgets::local_utc_offset_hours() * 3600.0).round() as i64;
    let unix_epoch_jdn = gregorian_to_jdn(1970, 1, 1);

    let mut best: Option<(i32, String, String)> = None;
    for item in pending {
        let mut target_jdn_opt: Option<i32> = None;
        if let Some(due_ms) = item
            .get("dueAtMs")
            .or_else(|| item.get("due_at_ms"))
            .and_then(|v| v.as_i64())
            .filter(|&ms| ms > 0)
        {
            let local_secs = (due_ms / 1000) + tz_offset_secs;
            let days_since_epoch = local_secs.div_euclid(86400) as i32;
            target_jdn_opt = Some(unix_epoch_jdn + days_since_epoch);
        } else {
            let due_date = item
                .get("dueDate")
                .or_else(|| item.get("due_date"))
                .or_else(|| item.get("deadline"))
                .and_then(|v| v.as_str())
                .unwrap_or("");
            if let Some((y, m, d)) = parse_ymd_prefix(due_date) {
                target_jdn_opt = Some(gregorian_to_jdn(y, m, d));
            }
        }
        let Some(target_jdn) = target_jdn_opt else {
            continue;
        };
        let diff = target_jdn - today_jdn;
        if diff < 0 || diff > 30 {
            continue;
        }
        let title = item
            .get("text")
            .or_else(|| item.get("title"))
            .and_then(|v| v.as_str())
            .unwrap_or("")
            .trim();
        if title.is_empty() {
            continue;
        }
        let due_time = item
            .get("dueTime")
            .or_else(|| item.get("due_time"))
            .and_then(|v| v.as_str())
            .unwrap_or("")
            .trim()
            .to_string();
        let short_title: String = title.chars().take(16).collect();
        let is_better = match &best {
            None => true,
            Some((best_diff, best_time, _)) => {
                diff < *best_diff || (diff == *best_diff && !due_time.is_empty() && (best_time.is_empty() || due_time < *best_time))
            }
        };
        if is_better {
            best = Some((diff, due_time, short_title));
        }
    }

    let Some((diff, due_time, title)) = best else {
        return String::new();
    };
    if diff == 0 {
        if !due_time.is_empty() {
            format!("{} {}", due_time, title)
        } else if is_id {
            format!("Hari ini · {}", title)
        } else {
            format!("Today · {}", title)
        }
    } else if diff == 1 {
        if is_id {
            format!("Besok · {}", title)
        } else {
            format!("Tomorrow · {}", title)
        }
    } else if is_id {
        format!("{}h · {}", diff, title)
    } else {
        format!("{}d · {}", diff, title)
    }
}

fn format_mm_ss(sec: u32) -> String {
    format!("{:02}:{:02}", sec / 60, sec % 60)
}

pub fn build_stateful_module_snapshots() -> Vec<Value> {
    let stores = crate::native_stores::get_stores_snapshot();
    let is_id = crate::native_settings_sync::is_language_id();
    let mut out = Vec::with_capacity(6);

    // 1. Pomodoro
    let pomo = &stores.pomodoro;
    let total = match pomo.mode {
        crate::native_stores::PomodoroMode::Focus => pomo.focus_sec,
        crate::native_stores::PomodoroMode::ShortBreak => pomo.short_break_sec,
        crate::native_stores::PomodoroMode::LongBreak => pomo.long_break_sec,
    }
    .max(1);
    let rem = pomo.remaining_sec.min(total);
    let (mode_idx, mode_lbl) = match pomo.mode {
        crate::native_stores::PomodoroMode::Focus => (
            0,
            if is_id {
                format!("Fokus {}/{}", pomo.cycle_session, pomo.sessions_per_cycle)
            } else {
                format!("Focus {}/{}", pomo.cycle_session, pomo.sessions_per_cycle)
            },
        ),
        crate::native_stores::PomodoroMode::ShortBreak => (
            1,
            if is_id { "Istirahat".to_string() } else { "Break".to_string() },
        ),
        crate::native_stores::PomodoroMode::LongBreak => (
            2,
            if is_id { "Istirahat Panjang".to_string() } else { "Long Break".to_string() },
        ),
    };
    out.push(json!({
        "id": "pomodoro",
        "primaryText": format_mm_ss(rem),
        "secondaryText": mode_lbl,
        "compactText": format!("{}m", ((rem + 59) / 60).max(1)),
        "badgeText": pomo.cycle_session.to_string(),
        "tooltip": format!("{},{},{}", pomo.focus_sec, pomo.short_break_sec, pomo.long_break_sec),
        "progress": (rem as f32 / total as f32).clamp(0.05, 1.0),
        "active": pomo.is_running,
        "activeIndex": mode_idx,
        "totalCount": rem
    }));

    // 2. Todo
    let todos_arr = stores
        .todos
        .as_array()
        .cloned()
        .or_else(|| stores.todos.get("items").and_then(|v| v.as_array()).cloned())
        .unwrap_or_default();
    let pending: Vec<&Value> = todos_arr
        .iter()
        .filter(|t| !t.get("completed").and_then(|v| v.as_bool()).unwrap_or(false))
        .collect();
    let top_text = pending
        .first()
        .and_then(|t| t.get("text").and_then(|v| v.as_str()))
        .map(|s| s.chars().take(26).collect::<String>())
        .unwrap_or_else(|| if is_id { "Semua selesai".into() } else { "All done".into() });
    let pending_count = pending.len();
    let todo_items_json: Vec<Value> = todos_arr
        .iter()
        .take(12)
        .enumerate()
        .map(|(i, t)| {
            let tid = t
                .get("id")
                .map(|v| match v {
                    Value::String(s) => s.clone(),
                    other => other.to_string(),
                })
                .unwrap_or_else(|| format!("t_{}", i));
            let txt = t.get("text").and_then(|v| v.as_str()).unwrap_or("").to_string();
            let done = t.get("completed").and_then(|v| v.as_bool()).unwrap_or(false);
            json!({ "id": tid, "title": txt, "done": done })
        })
        .collect();
    out.push(json!({
        "id": "to_do_fokus",
        "primaryText": top_text,
        "secondaryText": if pending_count > 0 {
            if is_id { format!("{} tugas tersisa", pending_count) } else { format!("{} tasks left", pending_count) }
        } else if is_id {
            "Tidak ada tugas".to_string()
        } else {
            "No tasks".to_string()
        },
        "compactText": pending_count.to_string(),
        "badgeText": if pending_count > 0 { pending_count.to_string() } else { String::new() },
        "progress": if todos_arr.is_empty() { 1.0 } else { ((todos_arr.len() - pending_count) as f32 / todos_arr.len() as f32).clamp(0.0, 1.0) },
        "totalCount": pending_count,
        "items": todo_items_json
    }));

    // 2b. Kalender mini upcoming agenda: scheduled Todo -> Google Calendar -> GPS country holiday
    let mut next_agenda = find_next_todo_agenda_label(&pending, is_id);
    if next_agenda.is_empty() {
        next_agenda = crate::calendar_holidays::next_cached_calendar_pill_label(is_id);
    }
    out.push(json!({
        "id": "kalender_mini",
        "secondaryText": next_agenda,
    }));

    // 3. Water
    let water_ml = stores
        .water
        .get("todayIntakeMl")
        .or_else(|| stores.water.get("todayMl"))
        .or_else(|| stores.water.get("intakeMl"))
        .and_then(|v| v.as_u64())
        .unwrap_or(0);
    let water_goal = stores
        .water
        .get("dailyGoalMl")
        .or_else(|| stores.water.get("dailyTargetMl"))
        .or_else(|| stores.water.get("goalMl"))
        .and_then(|v| v.as_u64())
        .unwrap_or(2000)
        .max(250);
    let water_pct = ((water_ml as f32 / water_goal as f32) * 100.0).round() as u32;
    out.push(json!({
        "id": "water_tracker",
        "primaryText": format!("{} / {} ml", water_ml, water_goal),
        "secondaryText": if is_id { format!("{}% target harian", water_pct) } else { format!("{}% daily goal", water_pct) },
        "compactText": format!("{}%", water_pct.min(100)),
        "progress": (water_ml as f32 / water_goal as f32).clamp(0.0, 1.0),
        "activeIndex": water_ml,
        "totalCount": water_goal
    }));

    // 4. Mini Notes
    let notes_arr = stores.notes.as_array().cloned().unwrap_or_default();
    let first_note = notes_arr
        .first()
        .and_then(|n| {
            n.get("title")
                .and_then(|v| v.as_str())
                .filter(|s| !s.trim().is_empty())
                .or_else(|| n.get("content").and_then(|v| v.as_str()))
        })
        .map(|s| s.chars().take(24).collect::<String>())
        .unwrap_or_else(|| if is_id { "Catatan kosong".into() } else { "No notes".into() });
    let notes_items_json: Vec<Value> = notes_arr
        .iter()
        .take(6)
        .enumerate()
        .map(|(i, n)| {
            let nid = n
                .get("id")
                .map(|v| match v {
                    Value::String(s) => s.clone(),
                    Value::Number(num) => num.to_string(),
                    other => other.to_string(),
                })
                .unwrap_or_else(|| format!("n_{}", i));
            let title = n.get("title").and_then(|v| v.as_str()).unwrap_or("").to_string();
            let mut content = n.get("content").and_then(|v| v.as_str()).unwrap_or("").to_string();
            if content.trim().is_empty() {
                if let Some(cl) = n.get("checklist").and_then(|v| v.as_array()) {
                    let lines: Vec<String> = cl
                        .iter()
                        .filter_map(|ci| {
                            let t = ci.get("text").and_then(|v| v.as_str()).unwrap_or("").trim();
                            if t.is_empty() { return None; }
                            let done = ci.get("checked").and_then(|v| v.as_bool()).unwrap_or(false);
                            Some(format!("{} {}", if done { "[x]" } else { "[ ]" }, t))
                        })
                        .collect();
                    if !lines.is_empty() {
                        content = lines.join("\n");
                    }
                }
            }
            json!({ "id": nid, "title": title, "sub": content })
        })
        .collect();
    out.push(json!({
        "id": "catat_cepat",
        "primaryText": first_note,
        "secondaryText": if is_id { format!("{} catatan", notes_arr.len()) } else { format!("{} notes", notes_arr.len()) },
        "compactText": notes_arr.len().to_string(),
        "totalCount": notes_arr.len(),
        "items": notes_items_json
    }));

    // 5. Drop Shelf
    let shelf_arr = stores.shelf.as_array().cloned().unwrap_or_default();
    let shelf_items_json: Vec<Value> = shelf_arr
        .iter()
        .take(12)
        .enumerate()
        .map(|(i, f)| {
            let fid = f
                .get("id")
                .map(|v| match v {
                    Value::String(s) => s.clone(),
                    Value::Number(num) => num.to_string(),
                    other => other.to_string(),
                })
                .unwrap_or_else(|| format!("f_{}", i));
            let name = f.get("name").and_then(|v| v.as_str()).unwrap_or("").to_string();
            let path = f.get("path").and_then(|v| v.as_str()).unwrap_or("").to_string();
            json!({ "id": fid, "title": name, "sub": path })
        })
        .collect();
    out.push(json!({
        "id": "drop_zone_mini",
        "primaryText": if shelf_arr.is_empty() {
            "Drop Zone".to_string()
        } else if is_id {
            format!("{} file siap", shelf_arr.len())
        } else {
            format!("{} files ready", shelf_arr.len())
        },
        "secondaryText": if is_id { "Tarik file ke sini" } else { "Drop files here" },
        "compactText": shelf_arr.len().to_string(),
        "totalCount": shelf_arr.len(),
        "items": shelf_items_json
    }));

    // 6. Clipboard (always emit even when empty so Clear All in Notch clears Taskbar immediately)
    let clip_arr = stores.clipboard.as_array().cloned().unwrap_or_default();
    let clip_items_json: Vec<Value> = clip_arr
        .iter()
        .take(10)
        .enumerate()
        .filter_map(|(i, c)| {
            let txt = c.get("text").and_then(|v| v.as_str()).unwrap_or("").trim();
            if txt.is_empty() {
                return None;
            }
            let cid = c
                .get("id")
                .map(|v| match v {
                    Value::String(s) => s.clone(),
                    Value::Number(num) => num.to_string(),
                    other => other.to_string(),
                })
                .unwrap_or_else(|| format!("c_{}", i));
            Some(json!({ "id": cid, "title": txt }))
        })
        .collect();
    out.push(json!({
        "id": "clipboard",
        "primaryText": clip_items_json
            .first()
            .and_then(|v| v.get("title").and_then(|s| s.as_str()))
            .map(|s| s.chars().take(22).collect::<String>())
            .unwrap_or_else(|| "Clipboard".to_string()),
        "secondaryText": if clip_items_json.is_empty() {
            if is_id { "Kosong".to_string() } else { "Empty".to_string() }
        } else if is_id {
            format!("{} item", clip_items_json.len())
        } else {
            format!("{} items", clip_items_json.len())
        },
        "compactText": clip_items_json.len().to_string(),
        "totalCount": clip_items_json.len(),
        "items": clip_items_json
    }));

    // 7. Habit Streak
    if let Some(habits_arr) = stores.habit.get("items").and_then(|v| v.as_array()) {
        if !habits_arr.is_empty() {
            let done_cnt = habits_arr
                .iter()
                .filter(|h| h.get("doneToday").and_then(|v| v.as_bool()).unwrap_or(false))
                .count();
            let items_json: Vec<Value> = habits_arr
                .iter()
                .take(8)
                .enumerate()
                .map(|(i, h)| {
                    json!({
                        "id": h.get("id").and_then(|v| v.as_str()).unwrap_or(&format!("h_{}", i)),
                        "title": h.get("name").and_then(|v| v.as_str()).unwrap_or("Habit"),
                        "sub": h.get("streak").and_then(|v| v.as_u64()).unwrap_or(0).to_string(),
                        "done": h.get("doneToday").and_then(|v| v.as_bool()).unwrap_or(false),
                    })
                })
                .collect();
            out.push(json!({
                "id": "streak_kebiasaan",
                "primaryText": format!("{}/{}", done_cnt, habits_arr.len()),
                "secondaryText": if is_id { "Kebiasaan hari ini" } else { "Today's habits" },
                "compactText": format!("{}/{}", done_cnt, habits_arr.len()),
                "items": items_json
            }));
        }
    }

    // 8. Class Schedule (from synced widget/frontend classes)
    let cls_items = crate::desktop_widgets_bridge::get_synced_classes_json();
    if !cls_items.is_empty() {
        let first_subj = cls_items
            .first()
            .and_then(|v| v.get("title").and_then(|s| s.as_str()))
            .unwrap_or("Jadwal")
            .to_string();
        let first_time = cls_items
            .first()
            .and_then(|v| v.get("sub").and_then(|s| s.as_str()))
            .and_then(|s| s.split('|').next())
            .unwrap_or("")
            .to_string();
        out.push(json!({
            "id": "jadwal_kelas",
            "primaryText": first_subj,
            "secondaryText": first_time,
            "compactText": cls_items.len().to_string(),
            "items": cls_items
        }));
    }

    out
}

pub fn push_stateful_module_snapshots_now() {
    let snaps = build_stateful_module_snapshots();
    crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&snaps);
}

pub fn ensure_native_taskbar_feeder_started() {
    if !crate::taskbar_sidecar::is_cpp_sidecar_mode() && !crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
        return;
    }
    if FEEDER_STARTED
        .compare_exchange(false, true, Ordering::SeqCst, Ordering::SeqCst)
        .is_err()
    {
        return;
    }

    std::thread::Builder::new()
        .name("gili_native_taskbar_feeder".into())
        .spawn(|| {
            let mut window_icon_cache: HashMap<isize, String> = HashMap::new();
            let mut window_first_seen: HashMap<isize, u64> = HashMap::new();
            let mut running_first_seen: HashMap<String, u64> = HashMap::new();
            let mut last_windows_pinned_ids: Option<HashSet<String>> = None;
            let mut next_win_seq: u64 = 1;
            let mut next_run_seq: u64 = 1;
            let mut last_apps_digest = String::new();
            let mut last_telemetry_at: Option<Instant> = None;
            let mut tick: u64 = 0;

            loop {
                if !crate::taskbar_sidecar::is_sidecar_connected() {
                    last_apps_digest.clear();
                    last_telemetry_at = None;
                    std::thread::sleep(Duration::from_millis(500));
                    continue;
                }

                let forced = FORCE_REFRESH.swap(false, Ordering::SeqCst);
                let telemetry_due = last_telemetry_at
                    .map(|t| t.elapsed() >= Duration::from_millis(1200))
                    .unwrap_or(true);

                // 1. Pinned + running apps matching (1:1 parity with taskbarSidecarBridge.ts)
                let pinned = crate::windows_pinned_apps::get_taskbar_pinned_apps();
                let known_hwnds: Vec<isize> = window_icon_cache.keys().copied().collect();
                let running =
                    crate::navbar_window::enumerate_running_windows(true, Some(&known_hwnds));

                let mut active_hwnds: HashSet<isize> = HashSet::with_capacity(running.len());
                for w in &running {
                    active_hwnds.insert(w.hwnd);
                    window_first_seen.entry(w.hwnd).or_insert_with(|| {
                        let s = next_win_seq;
                        next_win_seq += 1;
                        s
                    });
                    if let Some(ref ic) = w.icon_base64 {
                        if !ic.is_empty() {
                            window_icon_cache.insert(w.hwnd, ic.clone());
                        }
                    }
                }
                window_icon_cache.retain(|h, _| active_hwnds.contains(h));
                window_first_seen.retain(|h, _| active_hwnds.contains(h));

                // If a brand-new app was just pinned on the Windows Taskbar, clear any old
                // Gili unpin override for that ID so newly pinned Windows apps always appear.
                let current_win_pinned_ids: HashSet<String> = pinned
                    .iter()
                    .map(|p| {
                        if !p.id.is_empty() {
                            p.id.clone()
                        } else {
                            let exe = extract_exe_key(&p.target_path);
                            let nk = p.name.trim().to_ascii_lowercase();
                            format!("pinned_{}", if !exe.is_empty() { exe } else { nk })
                        }
                    })
                    .collect();
                if let Some(ref prev_ids) = last_windows_pinned_ids {
                    let newly_added: Vec<String> = current_win_pinned_ids
                        .difference(prev_ids)
                        .cloned()
                        .collect();
                    if !newly_added.is_empty() {
                        let mut unpinned_guard = unpinned_ids_store()
                            .lock()
                            .unwrap_or_else(|e| e.into_inner());
                        let before = unpinned_guard.len();
                        unpinned_guard.retain(|id| !newly_added.iter().any(|n| n == id));
                        if unpinned_guard.len() != before {
                            let updated = unpinned_guard.clone();
                            drop(unpinned_guard);
                            crate::native_settings_sync::set_setting_in_cache(
                                APP_UNPINNED_KEY,
                                json!(updated),
                                true,
                            );
                        }
                    }
                }
                last_windows_pinned_ids = Some(current_win_pinned_ids);

                let unpinned_set: HashSet<String> = unpinned_ids_store()
                    .lock()
                    .unwrap_or_else(|e| e.into_inner())
                    .iter()
                    .cloned()
                    .collect();
                let extra_pinned = extra_pinned_store()
                    .lock()
                    .unwrap_or_else(|e| e.into_inner())
                    .clone();

                let mut items: Vec<MergedAppItem> = Vec::with_capacity(pinned.len() + extra_pinned.len() + running.len());
                let mut key_to_idx: HashMap<String, usize> = HashMap::new();
                let mut pinned_rank: HashMap<String, usize> = HashMap::new();
                let mut seen_pinned_ids: HashSet<String> = HashSet::new();

                for p in &pinned {
                    let exe = extract_exe_key(&p.target_path);
                    let exe_stem = strip_exe_suffix(&exe);
                    let pwa_key = crate::windows_pinned_apps::extract_pwa_identity_key(
                        &p.target_path,
                        p.aumid.as_deref(),
                        &p.arguments,
                    );
                    let is_webapp = pwa_key.is_some()
                        || exe == "msedge_proxy.exe"
                        || exe == "chrome_proxy.exe"
                        || p.arguments.to_ascii_lowercase().contains("--app=")
                        || p.arguments.to_ascii_lowercase().contains("--app-id=");
                    let name_key = p.name.trim().to_ascii_lowercase();
                    let id = if !p.id.is_empty() {
                        p.id.clone()
                    } else {
                        format!("pinned_{}", if !exe.is_empty() { &exe } else { &name_key })
                    };
                    if unpinned_set.contains(&id) {
                        continue;
                    }
                    seen_pinned_ids.insert(id.clone());
                    let idx = items.len();
                    pinned_rank.insert(id.clone(), idx);
                    items.push(MergedAppItem {
                        id,
                        name: if p.name.is_empty() { "App".into() } else { p.name.clone() },
                        exe: exe.clone(),
                        lnk_path: p.lnk_path.clone(),
                        target_path: p.target_path.clone(),
                        arguments: p.arguments.clone(),
                        icon_data_url: p.icon_base64.clone().unwrap_or_default(),
                        is_pinned: true,
                        is_running: false,
                        is_active: false,
                        windows: Vec::new(),
                    });
                    if let Some(pk) = pwa_key {
                        key_to_idx.entry(pk).or_insert(idx);
                    }
                    if let Some(ref aumid) = p.aumid {
                        let aumid_low = aumid.trim().to_ascii_lowercase();
                        if !aumid_low.is_empty() {
                            key_to_idx.entry(format!("uwp_aumid:{}", aumid_low)).or_insert(idx);
                            if let Some((pfn, _)) = aumid_low.split_once('!') {
                                key_to_idx.entry(format!("uwp_pfn:{}", pfn)).or_insert(idx);
                            }
                        }
                    }
                    if !is_webapp && !exe.is_empty() && !is_generic_host_exe(&exe) {
                        key_to_idx.entry(exe.clone()).or_insert(idx);
                        if !exe_stem.is_empty() {
                            key_to_idx.entry(exe_stem).or_insert(idx);
                        }
                    }
                    if !name_key.is_empty() {
                        if is_webapp {
                            key_to_idx.entry(format!("pwa_name:{}", name_key)).or_insert(idx);
                        } else {
                            key_to_idx.entry(name_key).or_insert(idx);
                        }
                    }
                }

                for ep in &extra_pinned {
                    let target_path = ep.get("targetPath").and_then(|v| v.as_str()).unwrap_or("").to_string();
                    let lnk_path = ep.get("lnkPath").and_then(|v| v.as_str()).unwrap_or("").to_string();
                    let arguments = ep.get("arguments").and_then(|v| v.as_str()).unwrap_or("").to_string();
                    let aumid = ep.get("aumid").and_then(|v| v.as_str()).map(|s| s.to_string());
                    let name = ep.get("name").and_then(|v| v.as_str()).unwrap_or("App").to_string();
                    let exe = extract_exe_key(&target_path);
                    let exe_stem = strip_exe_suffix(&exe);
                    let pwa_key = crate::windows_pinned_apps::extract_pwa_identity_key(
                        &target_path,
                        aumid.as_deref(),
                        &arguments,
                    );
                    let is_webapp = pwa_key.is_some()
                        || exe == "msedge_proxy.exe"
                        || exe == "chrome_proxy.exe"
                        || arguments.to_ascii_lowercase().contains("--app=")
                        || arguments.to_ascii_lowercase().contains("--app-id=");
                    let name_key = name.trim().to_ascii_lowercase();
                    let id = ep
                        .get("id")
                        .and_then(|v| v.as_str())
                        .filter(|s| !s.is_empty())
                        .map(|s| s.to_string())
                        .unwrap_or_else(|| format!("pinned_{}", if !exe.is_empty() { &exe } else { &name_key }));
                    if unpinned_set.contains(&id) || seen_pinned_ids.contains(&id) {
                        continue;
                    }
                    if !is_webapp && !exe.is_empty() && !is_generic_host_exe(&exe) && key_to_idx.contains_key(&exe) {
                        continue;
                    }
                    if let Some(ref pk) = pwa_key {
                        if key_to_idx.contains_key(pk) {
                            continue;
                        }
                    }
                    seen_pinned_ids.insert(id.clone());
                    let icon_path = if !lnk_path.is_empty() { &lnk_path } else { &target_path };
                    let icon_data_url = if !icon_path.is_empty() {
                        crate::windows_pinned_apps::get_cached_or_extract_icon(icon_path).unwrap_or_default()
                    } else {
                        String::new()
                    };
                    let idx = items.len();
                    pinned_rank.insert(id.clone(), idx);
                    items.push(MergedAppItem {
                        id,
                        name,
                        exe: exe.clone(),
                        lnk_path,
                        target_path,
                        arguments,
                        icon_data_url,
                        is_pinned: true,
                        is_running: false,
                        is_active: false,
                        windows: Vec::new(),
                    });
                    if let Some(pk) = pwa_key {
                        key_to_idx.entry(pk).or_insert(idx);
                    }
                    if let Some(ref aumid_val) = aumid {
                        let aumid_low = aumid_val.trim().to_ascii_lowercase();
                        if !aumid_low.is_empty() {
                            key_to_idx.entry(format!("uwp_aumid:{}", aumid_low)).or_insert(idx);
                            if let Some((pfn, _)) = aumid_low.split_once('!') {
                                key_to_idx.entry(format!("uwp_pfn:{}", pfn)).or_insert(idx);
                            }
                        }
                    }
                    if !is_webapp && !exe.is_empty() && !is_generic_host_exe(&exe) {
                        key_to_idx.entry(exe.clone()).or_insert(idx);
                        if !exe_stem.is_empty() {
                            key_to_idx.entry(exe_stem).or_insert(idx);
                        }
                    }
                    if !name_key.is_empty() {
                        if is_webapp {
                            key_to_idx.entry(format!("pwa_name:{}", name_key)).or_insert(idx);
                        } else {
                            key_to_idx.entry(name_key).or_insert(idx);
                        }
                    }
                }

                let mut stable_running = running;
                stable_running.sort_by_key(|w| {
                    window_first_seen.get(&w.hwnd).copied().unwrap_or(u64::MAX)
                });

                let mut active_unpinned: HashSet<String> = HashSet::new();
                for w in &stable_running {
                    let exe = {
                        let e1 = extract_exe_key(&w.process_name);
                        if !e1.is_empty() {
                            e1
                        } else {
                            extract_exe_key(&w.exe_path)
                        }
                    };
                    let proc_stem = strip_exe_suffix(if !exe.is_empty() {
                        &exe
                    } else {
                        &w.process_name
                    })
                    .to_ascii_lowercase();
                    let relaunch_args = w.relaunch_command.as_deref().unwrap_or("");
                    let pwa_key = crate::windows_pinned_apps::extract_pwa_identity_key(
                        if !exe.is_empty() { &exe } else { &w.process_name },
                        w.app_user_model_id.as_deref(),
                        relaunch_args,
                    );
                    let icon_data = w
                        .icon_base64
                        .clone()
                        .filter(|s| !s.is_empty())
                        .or_else(|| window_icon_cache.get(&w.hwnd).cloned())
                        .unwrap_or_default();
                    let win_title = if !w.title.is_empty() {
                        w.title.clone()
                    } else {
                        strip_exe_suffix(&w.process_name)
                    };
                    let win_entry = json!({
                        "hwnd": w.hwnd,
                        "title": win_title,
                        "isActive": w.is_active,
                        "isMinimized": w.is_minimized,
                    });

                    let uwp_running_match = || -> Option<usize> {
                        if let Some(ref aumid) = w.app_user_model_id {
                            let low = aumid.trim().to_ascii_lowercase();
                            if !low.is_empty() {
                                if let Some(&i) = key_to_idx.get(&format!("uwp_aumid:{}", low)) {
                                    return Some(i);
                                }
                                if let Some((pfn, _)) = low.split_once('!') {
                                    if let Some(&i) = key_to_idx.get(&format!("uwp_pfn:{}", pfn)) {
                                        return Some(i);
                                    }
                                }
                            }
                        }
                        if !w.exe_path.is_empty() {
                            if let Some((aumid, _)) =
                                crate::windows_pinned_apps::resolve_uwp_package_from_exe_path(&w.exe_path)
                            {
                                let low = aumid.to_ascii_lowercase();
                                if let Some(&i) = key_to_idx.get(&format!("uwp_aumid:{}", low)) {
                                    return Some(i);
                                }
                                if let Some((pfn, _)) = low.split_once('!') {
                                    if let Some(&i) = key_to_idx.get(&format!("uwp_pfn:{}", pfn)) {
                                        return Some(i);
                                    }
                                }
                            }
                        }
                        None
                    };

                    // Browser PWAs / desktop web shortcuts must NEVER fall back into the base browser's slot.
                    let existing_idx = if let Some(ref pk) = pwa_key {
                        key_to_idx.get(pk).copied().or_else(|| {
                            w.app_display_name
                                .as_deref()
                                .map(|n| format!("pwa_name:{}", n.trim().to_ascii_lowercase()))
                                .and_then(|k| key_to_idx.get(&k).copied())
                        })
                    } else if let Some(uwp_idx) = uwp_running_match() {
                        Some(uwp_idx)
                    } else if !exe.is_empty() && !is_generic_host_exe(&exe) {
                        key_to_idx
                            .get(&exe)
                            .copied()
                            .or_else(|| key_to_idx.get(&proc_stem).copied())
                    } else {
                        None
                    };

                    if let Some(idx) = existing_idx {
                        let it = &mut items[idx];
                        it.is_running = true;
                        if w.is_active {
                            it.is_active = true;
                        }
                        if it.icon_data_url.is_empty() && !icon_data.is_empty() {
                            it.icon_data_url = icon_data;
                        }
                        if it.target_path.is_empty() && !w.exe_path.is_empty() {
                            it.target_path = w.exe_path.clone();
                        }
                        it.windows.push(win_entry);
                        if !it.is_pinned {
                            active_unpinned.insert(it.id.clone());
                        }
                    } else {
                        let proc_exe_probe = if !proc_stem.is_empty() {
                            format!("{}.exe", proc_stem)
                        } else {
                            String::new()
                        };
                        let item_id = if let Some(ref pk) = pwa_key {
                            let tok: String = pk
                                .strip_prefix("crx:")
                                .unwrap_or(pk)
                                .chars()
                                .map(|c| if c.is_ascii_alphanumeric() { c } else { '_' })
                                .take(48)
                                .collect();
                            format!("run_pwa_{}", tok)
                        } else if !exe.is_empty() {
                            if is_generic_host_exe(&exe) {
                                format!("run_{}_{}", exe, w.hwnd)
                            } else {
                                format!("run_{}", exe)
                            }
                        } else if !proc_stem.is_empty() {
                            if is_generic_host_exe(&proc_exe_probe) {
                                format!("run_{}_{}", proc_stem, w.hwnd)
                            } else {
                                format!("run_{}", proc_stem)
                            }
                        } else {
                            format!("run_{}", w.hwnd)
                        };
                        running_first_seen.entry(item_id.clone()).or_insert_with(|| {
                            let s = next_run_seq;
                            next_run_seq += 1;
                            s
                        });
                        active_unpinned.insert(item_id.clone());
                        let display_name = if pwa_key.is_some() {
                            w.app_display_name
                                .clone()
                                .filter(|s| !s.trim().is_empty())
                                .or_else(|| (!w.title.trim().is_empty()).then(|| w.title.clone()))
                                .unwrap_or_else(|| strip_exe_suffix(&w.process_name))
                        } else {
                            let s = strip_exe_suffix(&w.process_name);
                            if !s.is_empty() {
                                s
                            } else if !w.title.is_empty() {
                                w.title.clone()
                            } else {
                                "Window".to_string()
                            }
                        };
                        let pwa_launch_args = if pwa_key.is_some() {
                            w.relaunch_command
                                .as_deref()
                                .and_then(|cmd| {
                                    let trimmed = cmd.trim();
                                    let lower = trimmed.to_ascii_lowercase();
                                    if let Some(pos) = lower.find("--app") {
                                        Some(trimmed[pos..].trim().to_string())
                                    } else {
                                        None
                                    }
                                })
                                .unwrap_or_default()
                        } else {
                            String::new()
                        };
                        let idx = items.len();
                        items.push(MergedAppItem {
                            id: item_id,
                            name: display_name,
                            exe: if !exe.is_empty() { exe.clone() } else { w.process_name.clone() },
                            lnk_path: String::new(),
                            target_path: w.exe_path.clone(),
                            arguments: pwa_launch_args,
                            icon_data_url: icon_data,
                            is_pinned: false,
                            is_running: true,
                            is_active: w.is_active,
                            windows: vec![win_entry],
                        });
                        if let Some(pk) = pwa_key {
                            key_to_idx.entry(pk).or_insert(idx);
                        } else if !exe.is_empty() && !is_generic_host_exe(&exe) {
                            key_to_idx.entry(exe).or_insert(idx);
                            if !proc_stem.is_empty() {
                                key_to_idx.entry(proc_stem).or_insert(idx);
                            }
                        }
                    }
                }
                running_first_seen.retain(|id, _| active_unpinned.contains(id));

                let custom_order = custom_order_store()
                    .lock()
                    .unwrap_or_else(|e| e.into_inner())
                    .clone();
                let custom_rank: HashMap<&str, usize> = custom_order
                    .iter()
                    .enumerate()
                    .map(|(i, id)| (id.as_str(), i))
                    .collect();
                let custom_base = custom_order.len() as u64;
                let pinned_base = custom_base + (pinned_rank.len() as u64) + 1;

                items.sort_by_key(|it| {
                    if let Some(&cr) = custom_rank.get(it.id.as_str()) {
                        return cr as u64;
                    }
                    if it.is_pinned {
                        return custom_base + (*pinned_rank.get(&it.id).unwrap_or(&0) as u64);
                    }
                    pinned_base.saturating_add(*running_first_seen.get(&it.id).unwrap_or(&u64::MAX))
                });

                let apps_json = Value::Array(
                    items
                        .into_iter()
                        .map(|it| {
                            json!({
                                "id": it.id,
                                "name": it.name,
                                "exe": it.exe,
                                "exeName": it.exe,
                                "lnkPath": it.lnk_path,
                                "targetPath": it.target_path,
                                "arguments": it.arguments,
                                "iconDataUrl": it.icon_data_url,
                                "isPinned": it.is_pinned,
                                "isRunning": it.is_running,
                                "isActive": it.is_active,
                                "windows": it.windows,
                            })
                        })
                        .collect(),
                );

                let digest = apps_json.to_string();
                if forced || digest != last_apps_digest {
                    last_apps_digest = digest;
                    crate::taskbar_sidecar::push_taskbar_sidecar_apps(apps_json);
                }

                // 2. Telemetry sync on normal ~1.2s cadence (skipped on rapid window-switch wakeups)
                if telemetry_due {
                    last_telemetry_at = Some(Instant::now());
                    let (vol, muted) = read_master_volume_and_mute();
                    let (bat_present, bat_pct, bat_charging) = read_battery_telemetry();
                    let wifi_ok = read_wifi_connected_fast();
                    let unread_notifs = crate::taskbar_sidecar_flyouts::get_recent_notifications_count();
                    store_and_push_telemetry(
                        vol,
                        muted,
                        wifi_ok,
                        bat_present,
                        bat_pct,
                        bat_charging,
                        unread_notifs,
                    );

                    // 3. Stateful modules sync every 2 ticks (~2.4s)
                    if tick % 2 == 0 {
                        push_stateful_module_snapshots_now();
                    }
                    tick = tick.wrapping_add(1);
                }

                // Wait up to 1.2s, or wake immediately on focus/window/pin changes
                let (mu, cv) = refresh_wakeup_signal();
                let mut ready = mu.lock().unwrap_or_else(|e| e.into_inner());
                if !*ready {
                    let (guard, _) = cv
                        .wait_timeout(ready, Duration::from_millis(1200))
                        .unwrap_or_else(|e| e.into_inner());
                    ready = guard;
                }
                *ready = false;
            }
        })
        .ok();
}

#[derive(Clone, Copy)]
struct CachedTelemetrySnapshot {
    wifi_connected: bool,
    battery_present: bool,
    battery_percent: u8,
    battery_charging: bool,
    unread_notifs: usize,
}

static LAST_TELEMETRY_SNAPSHOT: OnceLock<Mutex<CachedTelemetrySnapshot>> = OnceLock::new();

fn last_telemetry_snapshot() -> &'static Mutex<CachedTelemetrySnapshot> {
    LAST_TELEMETRY_SNAPSHOT.get_or_init(|| {
        Mutex::new(CachedTelemetrySnapshot {
            wifi_connected: true,
            battery_present: false,
            battery_percent: 100,
            battery_charging: false,
            unread_notifs: 0,
        })
    })
}

fn store_and_push_telemetry(
    vol: f32,
    muted: bool,
    wifi_ok: bool,
    bat_present: bool,
    bat_pct: u8,
    bat_charging: bool,
    unread_notifs: usize,
) {
    if let Ok(mut snap) = last_telemetry_snapshot().lock() {
        snap.wifi_connected = wifi_ok;
        snap.battery_present = bat_present;
        snap.battery_percent = bat_pct;
        snap.battery_charging = bat_charging;
        snap.unread_notifs = unread_notifs;
    }
    crate::taskbar_sidecar::push_taskbar_sidecar_telemetry(json!({
        "volume": vol.clamp(0.0, 1.0),
        "muted": muted,
        "wifiConnected": wifi_ok,
        "batteryPresent": bat_present,
        "batteryPercent": bat_pct,
        "batteryCharging": bat_charging,
        "unreadNotifs": unread_notifs,
    }));
}

pub fn push_volume_telemetry_now(vol_pct: u32, muted: bool) {
    let snap = *last_telemetry_snapshot()
        .lock()
        .unwrap_or_else(|e| e.into_inner());
    crate::taskbar_sidecar::push_taskbar_sidecar_telemetry(json!({
        "volume": (vol_pct.min(100) as f32) / 100.0,
        "muted": muted,
        "wifiConnected": snap.wifi_connected,
        "batteryPresent": snap.battery_present,
        "batteryPercent": snap.battery_percent,
        "batteryCharging": snap.battery_charging,
        "unreadNotifs": snap.unread_notifs,
    }));
}
