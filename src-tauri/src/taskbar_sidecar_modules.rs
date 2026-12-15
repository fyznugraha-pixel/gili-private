use serde_json::{json, Value};
use std::collections::{HashMap, VecDeque};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::Duration;
use tauri::{AppHandle, Emitter};
use windows::core::w;
use windows::Win32::Storage::FileSystem::GetDiskFreeSpaceExW;
use windows::Win32::System::Power::{GetSystemPowerStatus, SYSTEM_POWER_STATUS};
use windows::Win32::System::SystemInformation::GetLocalTime;

static MERGED_MODULE_SNAPSHOTS: OnceLock<Mutex<HashMap<String, Value>>> = OnceLock::new();
static FEEDER_STARTED: AtomicBool = AtomicBool::new(false);
static IS_ID_UI: AtomicBool = AtomicBool::new(false);

pub fn set_sidecar_ui_language(lang: &str) {
    IS_ID_UI.store(lang.eq_ignore_ascii_case("id"), Ordering::Relaxed);
}

#[inline]
fn is_id_ui() -> bool {
    IS_ID_UI.load(Ordering::Relaxed)
}

#[inline]
fn tr_os<'a>(id_text: &'a str, en_text: &'a str) -> &'a str {
    if is_id_ui() { id_text } else { en_text }
}

fn snapshot_store() -> &'static Mutex<HashMap<String, Value>> {
    MERGED_MODULE_SNAPSHOTS.get_or_init(|| Mutex::new(HashMap::new()))
}

pub fn merge_and_push_module_snapshots(updates: &[Value]) {
    if updates.is_empty() {
        return;
    }
    let delta: Vec<Value> = {
        let mut map = snapshot_store().lock().unwrap_or_else(|e| e.into_inner());
        let mut out = Vec::with_capacity(updates.len());
        for entry in updates {
            if let Some(id) = entry.get("id").and_then(|v| v.as_str()) {
                if !id.is_empty() {
                    map.insert(id.to_string(), entry.clone());
                    out.push(entry.clone());
                }
            }
        }
        out
    };
    if !delta.is_empty() {
        crate::taskbar_sidecar::send_merged_modules_array(&Value::Array(delta));
    }
}

pub fn get_merged_modules_array() -> Option<Value> {
    let map = snapshot_store().lock().unwrap_or_else(|e| e.into_inner());
    if map.is_empty() {
        None
    } else {
        Some(Value::Array(map.values().cloned().collect()))
    }
}

pub fn handle_sidecar_module_action(app: &AppHandle, val: &Value) {
    let module_id = val
        .get("moduleId")
        .or_else(|| val.get("id"))
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .trim()
        .to_string();
    let action = val
        .get("action")
        .and_then(|v| v.as_str())
        .unwrap_or("click")
        .trim()
        .to_string();

    if module_id.is_empty() {
        return;
    }

    match action.as_str() {
        "media_play_pause" => {
            tauri::async_runtime::spawn(async {
                let _ = crate::run_smtc_action("toggle".to_string()).await;
            });
            return;
        }
        "media_next" => {
            tauri::async_runtime::spawn(async {
                let _ = crate::run_smtc_action("next".to_string()).await;
            });
            return;
        }
        "media_prev" => {
            tauri::async_runtime::spawn(async {
                let _ = crate::run_smtc_action("prev".to_string()).await;
            });
            return;
        }
        "toggle_focus" => {
            let next = !crate::windows_dnd::get_windows_dnd();
            let _ = crate::windows_dnd::set_windows_dnd(next);
            push_focus_dnd_snapshot_now(next);
            crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                "control": { "dndActive": next },
                "notifications": { "dndActive": next }
            }));
            crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app.clone(), "quickSettings".to_string());
            crate::taskbar_sidecar_flyouts::sync_notifications_to_all_surfaces();
            let _ = app.emit("taskbar-sidecar-module-action", val);
            return;
        }
        "toggle_play_pause" | "context" => {
            if crate::taskbar_sidecar_notch::is_cpp_notch_mode()
                && crate::taskbar_native_feeder::handle_sidecar_module_quick_action(&module_id, &action)
            {
                return;
            }
            let _ = app.emit("taskbar-sidecar-module-action", val);
            return;
        }
        _ => {}
    }

    // Default click: open the real interactive module popover anchored to the clicked C++ card
    let rect_val = val.get("triggerRect").or_else(|| val.get("anchorRect"));
    let anchor_rect = rect_val.map(|r| crate::taskbar_flyout::FlyoutTriggerRect {
        x: r.get("x").and_then(|v| v.as_f64()).unwrap_or(0.0),
        y: r.get("y").and_then(|v| v.as_f64()).unwrap_or(0.0),
        width: r.get("width").and_then(|v| v.as_f64()).unwrap_or(42.0),
        height: r.get("height").and_then(|v| v.as_f64()).unwrap_or(42.0),
    });
    let dock_pos = val
        .get("position")
        .and_then(|v| v.as_str())
        .or_else(|| {
            rect_val
                .and_then(|r| r.get("position"))
                .and_then(|v| v.as_str())
        })
        .map(|s| s.to_string());

    let flyout_target = format!("module:{}", module_id);
    crate::taskbar_flyout::open_taskbar_flyout_internal(
        app,
        &flyout_target,
        anchor_rect,
        dock_pos,
        None,
    );
    let _ = app.emit("taskbar-sidecar-module-action", val);
}

fn build_focus_snapshot(dnd: bool) -> Value {
    json!({
        "id": "mode_fokus",
        "primaryText": if dnd { tr_os("Fokus Aktif", "Focus Active") } else { tr_os("Mode Fokus", "Focus Mode") },
        "secondaryText": if dnd { tr_os("DND aktif", "DND active") } else { tr_os("Nonaktif", "Off") },
        "compactText": if dnd { "ON" } else { "OFF" },
        "active": dnd
    })
}

pub(crate) fn push_focus_dnd_snapshot_now(dnd: bool) {
    merge_and_push_module_snapshots(&[build_focus_snapshot(dnd)]);
}

pub(crate) fn push_privacy_mic_snapshot_now(mic_muted: bool) {
    let procs = crate::privacy::get_running_process_entries();
    let (cam_on, _, _) = crate::privacy::check_cam_active_with_procs(&procs);
    let (mic_on, _, _) = crate::privacy::check_mic_active_with_procs(&procs, true, false);
    let mask = (if cam_on { 1 } else { 0 }) | (if mic_on { 2 } else { 0 });
    merge_and_push_module_snapshots(&[json!({
        "id": "privasi_kamera_mic",
        "primaryText": if cam_on { "Cam ON" } else { "Cam" },
        "secondaryText": if mic_on { "Mic ON" } else if mic_muted { "Mic Mute" } else { "Mic" },
        "compactText": if cam_on || mic_on { "ON" } else { tr_os("Aman", "Safe") },
        "badgeText": if mic_muted { "muted" } else { "" },
        "activeIndex": mask,
        "active": cam_on || mic_on,
        "alert": cam_on || mic_on
    })]);
}

fn format_rate_mbps(mbps: f32) -> String {
    if !mbps.is_finite() || mbps <= 0.05 {
        return "0.0 Mb/s".to_string();
    }
    if mbps >= 100.0 {
        format!("{:.0} Mb/s", mbps)
    } else {
        format!("{:.1} Mb/s", mbps)
    }
}

fn read_battery_snapshot() -> Value {
    let mut sps = SYSTEM_POWER_STATUS::default();
    let ok = unsafe { GetSystemPowerStatus(&mut sps).is_ok() };
    if !ok || sps.BatteryLifePercent == 255 {
        return json!({
            "id": "baterai_daya",
            "primaryText": "AC Power",
            "secondaryText": "Desktop",
            "compactText": "AC",
            "progress": 1.0,
            "active": true
        });
    }
    let pct = sps.BatteryLifePercent.min(100);
    let charging = sps.ACLineStatus == 1;
    let rem_str = if charging {
        tr_os("Mengisi daya", "Charging").to_string()
    } else if sps.BatteryLifeTime != u32::MAX && sps.BatteryLifeTime >= 60 {
        let mins = sps.BatteryLifeTime / 60;
        let hrs = mins / 60;
        let rem_m = mins % 60;
        if hrs > 0 {
            if is_id_ui() {
                format!("{}j {}m tersisa", hrs, rem_m)
            } else {
                format!("{}h {}m left", hrs, rem_m)
            }
        } else if is_id_ui() {
            format!("{}m tersisa", rem_m)
        } else {
            format!("{}m left", rem_m)
        }
    } else {
        tr_os("Mode baterai", "On battery").to_string()
    };
    json!({
        "id": "baterai_daya",
        "primaryText": format!("{}%", pct),
        "secondaryText": rem_str,
        "compactText": format!("{}%", pct),
        "progress": (pct as f32 / 100.0).clamp(0.05, 1.0),
        "active": charging,
        "alert": !charging && pct <= 20
    })
}

fn read_storage_snapshot() -> Value {
    let mut free_avail = 0u64;
    let mut total_bytes = 0u64;
    let mut total_free = 0u64;
    let ok = unsafe {
        GetDiskFreeSpaceExW(
            w!("C:\\"),
            Some(&mut free_avail),
            Some(&mut total_bytes),
            Some(&mut total_free),
        )
        .is_ok()
    };
    if !ok || total_bytes == 0 {
        return json!({
            "id": "penyimpanan",
            "primaryText": "C: --",
            "secondaryText": "Drive C:",
            "compactText": "--",
            "progress": 0.5
        });
    }
    let used = total_bytes.saturating_sub(total_free);
    let used_ratio = (used as f64 / total_bytes as f64).clamp(0.02, 0.99);
    let free_gb = (free_avail as f64) / (1024.0 * 1024.0 * 1024.0);
    json!({
        "id": "penyimpanan",
        "primaryText": if is_id_ui() { format!("{:.0} GB bebas", free_gb) } else { format!("{:.0} GB free", free_gb) },
        "secondaryText": "Drive C:",
        "compactText": format!("{:.0}%", used_ratio * 100.0),
        "progress": used_ratio
    })
}

fn read_day_progress_snapshot() -> Value {
    let st = unsafe { GetLocalTime() };
    let total_mins = (st.wHour as f32) * 60.0 + (st.wMinute as f32);
    let ratio = (total_mins / 1440.0).clamp(0.01, 1.0);
    let pct = (ratio * 100.0).round() as u32;
    let rem_h = ((1440.0 - total_mins) / 60.0).max(0.0);
    json!({
        "id": "progres_hari",
        "primaryText": if is_id_ui() { format!("{}% hari", pct) } else { format!("{}% day", pct) },
        "secondaryText": if is_id_ui() { format!("{:.0}j tersisa", rem_h.ceil()) } else { format!("{:.0}h left", rem_h.ceil()) },
        "compactText": format!("{}%", pct),
        "progress": ratio
    })
}

fn read_media_snapshots() -> (Value, Value, bool) {
    let media = crate::media_lyrics_store::get_current_media();
    let has_track = !media.title.trim().is_empty();
    let progress = if media.duration > 0.5 {
        (media.position / media.duration).clamp(0.0, 1.0)
    } else {
        0.0
    };
    let title = if has_track {
        media.title.clone()
    } else {
        tr_os("Tidak ada media", "No media").to_string()
    };
    let artist = if !media.artist.trim().is_empty() {
        media.artist.clone()
    } else if has_track {
        tr_os("Sedang diputar", "Now playing").to_string()
    } else {
        tr_os("Putar musik", "Play music").to_string()
    };

    let thumb = media.thumbnail.clone().unwrap_or_default();
    let now_playing = json!({
        "id": "sedang_diputar",
        "primaryText": title,
        "secondaryText": artist,
        "compactText": if media.is_playing { "Play" } else { tr_os("Jeda", "Paused") },
        "thumbnail": thumb,
        "positionSec": media.position.max(0.0),
        "durationSec": media.duration.max(0.0),
        "progress": progress,
        "active": media.is_playing
    });
    let controls = json!({
        "id": "kontrol_media",
        "primaryText": if media.is_playing { tr_os("Diputar", "Playing") } else { tr_os("Jeda", "Paused") },
        "secondaryText": media.title,
        "compactText": if media.is_playing { "Play" } else { tr_os("Jeda", "Paused") },
        "thumbnail": thumb,
        "positionSec": media.position.max(0.0),
        "durationSec": media.duration.max(0.0),
        "progress": progress,
        "active": media.is_playing
    });
    (now_playing, controls, media.is_playing)
}

pub fn ensure_native_os_feeder_started() {
    if FEEDER_STARTED
        .compare_exchange(false, true, Ordering::SeqCst, Ordering::SeqCst)
        .is_err()
    {
        return;
    }

    std::thread::Builder::new()
        .name("gili_sidecar_os_module_feeder".into())
        .spawn(|| {
            crate::ai_quota_monitor::start_ai_quota_watcher();
            let mut cpu_hist: VecDeque<f32> = VecDeque::from(vec![0.15; 12]);
            let mut net_hist: VecDeque<f32> = VecDeque::from(vec![0.08; 12]);
            let mut tick = 0u64;

            loop {
                if !crate::taskbar_sidecar::is_sidecar_connected() {
                    std::thread::sleep(Duration::from_millis(800));
                    continue;
                }

                let mut batch: Vec<Value> = Vec::with_capacity(12);

                // 1. System metrics (CPU, RAM, Net, GPU) every tick (~1.5s)
                let m = crate::system_monitor::get_system_metrics_internal();
                if crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
                    let mut sm = json!({
                        "cpuUsage": m.cpu_usage.round() as i32,
                        "cpuSpeedGhz": m.cpu_speed_ghz,
                        "cpuTempC": m.cpu_temp_c,
                        "cpuCores": m.cpu_cores.iter().take(8).map(|v| v.round() as i32).collect::<Vec<i32>>(),
                        "processCount": m.process_count,
                        "topProcess": m.top_process,
                        "topProcessCpu": m.top_process_cpu.round() as i32,
                        "gpuUsage": m.gpu_usage.round() as i32,
                        "gpuTempC": m.gpu_temp_c,
                        "gpuVramGb": m.gpu_vram_gb,
                        "memUsedGb": m.mem_used_gb,
                        "memTotalGb": m.mem_total_gb,
                        "memUsage": m.mem_usage.round() as i32,
                        "wifiDownMbps": m.wifi_down_mbps,
                        "wifiUpMbps": m.wifi_up_mbps,
                        "wifiUsage": m.wifi_usage.round() as i32,
                    });
                    if let Some(ping) = crate::get_last_network_ping_ms() {
                        sm["pingMs"] = json!(ping);
                    }
                    crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({ "sysmon": sm }));
                }
                let cpu_norm = (m.cpu_usage / 100.0).clamp(0.02, 1.0);
                cpu_hist.pop_front();
                cpu_hist.push_back(cpu_norm);
                let cpu_bars: Vec<f32> = cpu_hist.iter().copied().collect();

                batch.push(json!({
                    "id": "pantau_sistem",
                    "primaryText": format!("CPU {:.0}%", m.cpu_usage.clamp(0.0, 100.0)),
                    "secondaryText": format!("RAM {:.0}%", m.mem_usage.clamp(0.0, 100.0)),
                    "compactText": format!("{:.0}%", m.cpu_usage.clamp(0.0, 100.0)),
                    "progress": cpu_norm,
                    "bars": cpu_bars
                }));

                let net_norm = ((m.wifi_down_mbps + m.wifi_up_mbps) / 80.0).clamp(0.04, 1.0);
                net_hist.pop_front();
                net_hist.push_back(net_norm);
                let net_bars: Vec<f32> = net_hist.iter().copied().collect();

                let ping_badge = crate::get_last_network_ping_ms()
                    .map(|ms| format!("{} ms", ms))
                    .unwrap_or_default();
                batch.push(json!({
                    "id": "jaringan",
                    "primaryText": format!("\u{2193} {}", format_rate_mbps(m.wifi_down_mbps)),
                    "secondaryText": format!("\u{2191} {}", format_rate_mbps(m.wifi_up_mbps)),
                    "compactText": format!("{:.0}M", m.wifi_down_mbps.max(0.0)),
                    "badgeText": ping_badge,
                    "progress": net_norm,
                    "bars": net_bars
                }));

                let sys_temp_is_f = crate::native_settings_sync::get_setting_str("opt_sys_temp_unit", "celsius")
                    .eq_ignore_ascii_case("fahrenheit");
                let gpu_temp = m.gpu_temp_c;
                let gpu_temp_disp = if sys_temp_is_f {
                    ((gpu_temp as f32) * 9.0 / 5.0 + 32.0).round() as i32
                } else {
                    gpu_temp as i32
                };
                let temp_unit = if sys_temp_is_f { "°F" } else { "°C" };
                let gpu_pct = (m.gpu_usage / 100.0).clamp(0.02, 1.0);
                batch.push(json!({
                    "id": "gpu_suhu",
                    "primaryText": if gpu_temp > 0 { format!("{}{}", gpu_temp_disp, temp_unit) } else { format!("{:.0}%", m.gpu_usage) },
                    "secondaryText": format!("GPU {:.0}%", m.gpu_usage.clamp(0.0, 100.0)),
                    "compactText": if gpu_temp > 0 { format!("{}°", gpu_temp_disp) } else { format!("{:.0}%", m.gpu_usage) },
                    "progress": gpu_pct
                }));

                // 2. Media & WASAPI spectrum lease
                let (now_playing, controls, is_playing) = read_media_snapshots();
                batch.push(now_playing);
                batch.push(controls);
                if is_playing {
                    crate::desktop_widgets_bridge::renew_taskbar_spectrum_lease();
                }

                // 3. Focus Assist & Battery & Day progress every 2nd tick (~3s)
                if tick % 2 == 0 {
                    batch.push(build_focus_snapshot(crate::windows_dnd::get_windows_dnd()));
                    batch.push(read_battery_snapshot());
                    batch.push(read_day_progress_snapshot());
                }

                // 4. Storage, Audio endpoint, Privacy Cam/Mic & AI Quota every 4th tick (~6s)
                if tick % 4 == 0 {
                    batch.push(read_storage_snapshot());
                    batch.push(crate::ai_quota_monitor::build_taskbar_module_snapshot(false));

                    let endpoints = crate::audio_endpoints::list_audio_endpoints();
                    let mvol = tauri::async_runtime::block_on(crate::sidecar_get_master_volume()).clamp(0.0, 1.0);
                    let mmuted = tauri::async_runtime::block_on(crate::sidecar_get_master_mute());
                    if let Some(def_ep) = endpoints.iter().find(|e| e.is_default).or_else(|| endpoints.first()) {
                        batch.push(json!({
                            "id": "output_audio",
                            "primaryText": def_ep.name,
                            "secondaryText": def_ep.desc,
                            "compactText": format!("{:.0}%", if mmuted { 0.0 } else { mvol * 100.0 }),
                            "progress": if mmuted { 0.0 } else { mvol },
                            "active": !mmuted
                        }));
                    }

                    let procs = crate::privacy::get_running_process_entries();
                    let (cam_on, cam_app, _) = crate::privacy::check_cam_active_with_procs(&procs);
                    let (mic_on, mic_app, _) = crate::privacy::check_mic_active_with_procs(&procs, true, false);
                    let mask = (if cam_on { 1 } else { 0 }) | (if mic_on { 2 } else { 0 });
                    let fallback_app = tr_os("aplikasi", "app");
                    let c_lbl = if cam_app.trim().is_empty() { fallback_app } else { cam_app.trim() };
                    let m_lbl = if mic_app.trim().is_empty() { fallback_app } else { mic_app.trim() };
                    let status_detail = match (cam_on, mic_on) {
                        (true, true) => if is_id_ui() {
                            format!("Kamera ({}) & Mic ({}) aktif", c_lbl, m_lbl)
                        } else {
                            format!("Camera ({}) & Mic ({}) active", c_lbl, m_lbl)
                        },
                        (true, false) => if is_id_ui() {
                            format!("Kamera dipakai {}", c_lbl)
                        } else {
                            format!("Camera used by {}", c_lbl)
                        },
                        (false, true) => if is_id_ui() {
                            format!("Mikrofon dipakai {}", m_lbl)
                        } else {
                            format!("Microphone used by {}", m_lbl)
                        },
                        (false, false) => tr_os("Kamera & Mikrofon aman (tidak dipakai)", "Camera & Mic idle (safe)").to_string(),
                    };
                    let mic_muted = crate::get_default_mic_mute();
                    batch.push(json!({
                        "id": "privasi_kamera_mic",
                        "primaryText": if cam_on { "Cam ON" } else { "Cam" },
                        "secondaryText": if mic_on { "Mic ON" } else if mic_muted { "Mic Mute" } else { "Mic" },
                        "compactText": if cam_on || mic_on { "ON" } else { tr_os("Aman", "Safe") },
                        "badgeText": if mic_muted { "muted" } else { "" },
                        "tooltip": status_detail,
                        "activeIndex": mask,
                        "active": cam_on || mic_on,
                        "alert": cam_on || mic_on
                    }));

                    let st_info = crate::compute_windows_screen_time();
                    let st_mins = st_info.active_seconds / 60;
                    let st_h = st_mins / 60;
                    let st_m = st_mins % 60;
                    let st_str = if is_id_ui() {
                        format!("{}j {:02}m", st_h, st_m)
                    } else {
                        format!("{}h {:02}m", st_h, st_m)
                    };
                    let aw_mins = st_info.uptime_awake_seconds / 60;
                    let aw_str = if is_id_ui() {
                        format!("Aktif {}j {:02}m", aw_mins / 60, aw_mins % 60)
                    } else {
                        format!("Awake {}h {:02}m", aw_mins / 60, aw_mins % 60)
                    };
                    batch.push(json!({
                        "id": "waktu_layar",
                        "primaryText": st_str,
                        "secondaryText": aw_str,
                        "compactText": st_str,
                        "progress": (st_info.active_seconds as f32 / (8.0 * 3600.0)).clamp(0.02, 1.0)
                    }));

                    let vd = crate::system_hardware::get_virtual_desktop_state();
                    let vd_idx = vd.current.saturating_sub(1);
                    let vd_cnt = vd.count.max(1);
                    let vd_name = vd
                        .names
                        .get(vd_idx)
                        .cloned()
                        .unwrap_or_else(|| format!("Desktop {}", vd_idx + 1));
                    batch.push(json!({
                        "id": "desktop_virtual",
                        "primaryText": vd_name,
                        "secondaryText": format!("D{}/{}", vd_idx + 1, vd_cnt),
                        "compactText": format!("D{}", vd_idx + 1),
                        "activeIndex": vd_idx,
                        "totalCount": vd_cnt
                    }));

                    let quick = tauri::async_runtime::block_on(crate::system_quick_state::get_quick_toggles_state());
                    let vpn = crate::system_hardware::get_vpn_status();
                    let vpn_name = vpn.name.clone().unwrap_or_default();
                    batch.push(json!({
                        "id": "hotspot_vpn",
                        "primaryText": if quick.hotspot_enabled {
                            "Hotspot".to_string()
                        } else if vpn.connected {
                            "VPN".to_string()
                        } else {
                            "Hotspot".to_string()
                        },
                        "secondaryText": if vpn.connected && !vpn_name.is_empty() {
                            vpn_name
                        } else if quick.hotspot_enabled {
                            tr_os("Aktif", "Active").to_string()
                        } else {
                            tr_os("Siaga", "Standby").to_string()
                        },
                        "compactText": if quick.hotspot_enabled || vpn.connected { "ON" } else { "OFF" },
                        "badgeText": if vpn.connected { "vpn" } else { "" },
                        "active": quick.hotspot_enabled
                    }));

                    if let Ok(bt) = tauri::async_runtime::block_on(crate::connectivity::get_bluetooth_status()) {
                        let mut bt_bars: Vec<f32> = Vec::new();
                        let mut bt_items: Vec<Value> = Vec::new();
                        for (idx, d) in bt.devices.iter().filter(|d| d.is_connected).take(4).enumerate() {
                            let pct = d.battery.unwrap_or(100).min(100);
                            bt_bars.push((pct as f32 / 100.0).clamp(0.05, 1.0));
                            bt_items.push(json!({
                                "id": format!("bt_{}", idx),
                                "title": d.name,
                                "sub": format!("{}%", pct)
                            }));
                        }
                        let first_name = bt_items
                            .first()
                            .and_then(|v| v.get("title").and_then(|s| s.as_str()))
                            .unwrap_or("Bluetooth")
                            .to_string();
                        let first_pct = bt_items
                            .first()
                            .and_then(|v| v.get("sub").and_then(|s| s.as_str()))
                            .unwrap_or("--")
                            .to_string();
                        batch.push(json!({
                            "id": "baterai_perangkat",
                            "primaryText": first_name,
                            "secondaryText": if bt_items.is_empty() {
                                tr_os("Tidak terhubung", "Disconnected").to_string()
                            } else {
                                first_pct.clone()
                            },
                            "compactText": if bt_items.is_empty() { "BT".to_string() } else { first_pct },
                            "bars": bt_bars,
                            "items": bt_items,
                            "active": !bt_items.is_empty()
                        }));
                    }
                }

                merge_and_push_module_snapshots(&batch);
                tick = tick.wrapping_add(1);
                std::thread::sleep(Duration::from_millis(1500));
            }
        })
        .ok();
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_merge_preserves_distinct_modules() {
        merge_and_push_module_snapshots(&[
            json!({ "id": "pomodoro", "primaryText": "24:59", "active": true }),
        ]);
        merge_and_push_module_snapshots(&[
            json!({ "id": "pantau_sistem", "primaryText": "CPU 12%", "progress": 0.12 }),
        ]);
        let arr = get_merged_modules_array().expect("merged array");
        let list = arr.as_array().unwrap();
        assert!(list.iter().any(|v| v["id"] == "pomodoro" && v["primaryText"] == "24:59"));
        assert!(list.iter().any(|v| v["id"] == "pantau_sistem" && v["primaryText"] == "CPU 12%"));
    }

    #[test]
    fn test_storage_and_day_progress_snapshots_valid() {
        let st = read_storage_snapshot();
        assert_eq!(st["id"], "penyimpanan");
        let dp = read_day_progress_snapshot();
        assert_eq!(dp["id"], "progres_hari");
        let p = dp["progress"].as_f64().unwrap();
        assert!(p >= 0.01 && p <= 1.0);
    }
}
