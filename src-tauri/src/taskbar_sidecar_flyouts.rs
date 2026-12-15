use serde_json::{json, Value};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::Mutex;
use std::time::{SystemTime, UNIX_EPOCH};
use tauri::{AppHandle, Emitter};

#[derive(Clone, Debug)]
struct SidecarNotificationItem {
    id: String,
    app_name: String,
    aumid: String,
    windows_id: Option<u32>,
    title: String,
    body: String,
    time_str: String,
    read: bool,
}

static NOTIF_SEQ: AtomicU64 = AtomicU64::new(1);
static RECENT_NOTIFICATIONS: Mutex<Vec<SidecarNotificationItem>> = Mutex::new(Vec::new());
const MUTED_NOTIF_APPS_KEY: &str = "gili_muted_notif_apps_v1";

pub fn get_muted_notif_apps() -> Vec<String> {
    crate::native_settings_sync::get_setting(MUTED_NOTIF_APPS_KEY)
        .and_then(|v| v.as_array().cloned())
        .map(|arr| {
            arr.into_iter()
                .filter_map(|v| v.as_str().map(|s| s.to_string()))
                .filter(|s| !s.trim().is_empty())
                .collect()
        })
        .unwrap_or_default()
}

pub fn is_notif_app_muted(app_name: &str) -> bool {
    let needle = app_name.trim().to_ascii_lowercase();
    if needle.is_empty() {
        return false;
    }
    get_muted_notif_apps()
        .iter()
        .any(|m| m.trim().eq_ignore_ascii_case(&needle))
}

pub fn toggle_mute_notif_app(app_name: &str) -> Vec<String> {
    let clean = app_name.trim();
    if clean.is_empty() {
        return get_muted_notif_apps();
    }
    let mut apps = get_muted_notif_apps();
    if let Some(pos) = apps.iter().position(|a| a.eq_ignore_ascii_case(clean)) {
        apps.remove(pos);
    } else {
        apps.push(clean.to_string());
    }
    crate::native_settings_sync::set_setting_in_cache(
        MUTED_NOTIF_APPS_KEY,
        Value::Array(apps.iter().cloned().map(Value::String).collect()),
        true,
    );
    apps
}

pub fn mark_all_notifications_read() {
    {
        let mut guard = RECENT_NOTIFICATIONS
            .lock()
            .unwrap_or_else(|e| e.into_inner());
        for n in guard.iter_mut() {
            n.read = true;
        }
    }
    if crate::taskbar_sidecar::is_sidecar_connected() {
        push_notifications_snapshot();
    }
}

pub fn mark_notification_read(id: &str) {
    let mut guard = RECENT_NOTIFICATIONS
        .lock()
        .unwrap_or_else(|e| e.into_inner());
    let mut matched = false;
    for n in guard.iter_mut() {
        if n.id == id {
            n.read = true;
            matched = true;
            break;
        }
    }
    if !matched {
        if let Ok(pos_1) = id.trim().parse::<usize>() {
            if pos_1 >= 1 && pos_1 <= guard.len() {
                guard[pos_1 - 1].read = true;
            }
        }
    }
}

#[derive(Clone, Debug)]
struct CachedTrayItem {
    tray_item_id: String,
    name: String,
    exe_path: String,
    pid: u32,
}

static CACHED_TRAY_ITEMS: Mutex<Vec<CachedTrayItem>> = Mutex::new(Vec::new());

fn current_hhmm() -> String {
    let st = unsafe { windows::Win32::System::SystemInformation::GetLocalTime() };
    format!("{:02}:{:02}", st.wHour, st.wMinute)
}

fn format_relative_ts(modified_ts: u64) -> String {
    let is_id = !crate::native_settings_sync::get_setting_str("opt_language", "id")
        .eq_ignore_ascii_case("en");
    let now = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0);
    let age = now.saturating_sub(modified_ts);
    if age < 120 {
        if is_id { "Baru saja".to_string() } else { "Just now".to_string() }
    } else if age < 3600 {
        if is_id { format!("{} mnt lalu", age / 60) } else { format!("{} min ago", age / 60) }
    } else if age < 86400 {
        if is_id { format!("{} jam lalu", age / 3600) } else { format!("{} hr ago", age / 3600) }
    } else if age < 172800 {
        if is_id { "Kemarin".to_string() } else { "Yesterday".to_string() }
    } else if is_id {
        format!("{} hari lalu", age / 86400)
    } else {
        format!("{} days ago", age / 86400)
    }
}

pub fn record_live_notification(
    app_name: &str,
    aumid: &str,
    windows_id: Option<u32>,
    title: &str,
    body: &str,
) -> String {
    let id = format!("notif_{}", NOTIF_SEQ.fetch_add(1, Ordering::Relaxed));
    let item = SidecarNotificationItem {
        id: id.clone(),
        app_name: if app_name.trim().is_empty() {
            "Windows".to_string()
        } else {
            app_name.trim().to_string()
        },
        aumid: aumid.trim().to_string(),
        windows_id,
        title: title.trim().to_string(),
        body: body.trim().to_string(),
        time_str: current_hhmm(),
        read: false,
    };
    {
        let mut guard = RECENT_NOTIFICATIONS
            .lock()
            .unwrap_or_else(|e| e.into_inner());
        guard.insert(0, item);
        if guard.len() > 20 {
            guard.truncate(20);
        }
    }
    if crate::taskbar_sidecar::is_sidecar_connected() {
        push_notifications_snapshot();
    }
    id
}

pub fn lookup_notification_aumid(app_or_id: &str) -> Option<String> {
    let needle = app_or_id.trim();
    if needle.is_empty() {
        return None;
    }
    let guard = RECENT_NOTIFICATIONS
        .lock()
        .unwrap_or_else(|e| e.into_inner());
    guard
        .iter()
        .find(|n| {
            !n.aumid.is_empty()
                && (n.id == needle || n.app_name.eq_ignore_ascii_case(needle))
        })
        .map(|n| n.aumid.clone())
}

pub fn get_recent_notifications_json() -> Vec<Value> {
    let guard = RECENT_NOTIFICATIONS
        .lock()
        .unwrap_or_else(|e| e.into_inner());
    guard
        .iter()
        .enumerate()
        .map(|(idx, n)| {
            json!({
                "id": n.id,
                "numId": (idx + 1) as i64,
                "appName": n.app_name,
                "aumid": n.aumid,
                "title": n.title,
                "body": n.body,
                "timeStr": n.time_str,
                "dateGroup": "TODAY",
                "read": n.read,
            })
        })
        .collect()
}

pub fn get_recent_notifications_count() -> usize {
    RECENT_NOTIFICATIONS
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .iter()
        .filter(|n| !n.read)
        .count()
}

pub fn dismiss_recent_notification(id: &str) -> Option<u32> {
    let removed_win_id = {
        let mut guard = RECENT_NOTIFICATIONS
            .lock()
            .unwrap_or_else(|e| e.into_inner());
        let mut win_id: Option<u32> = None;
        if let Some(pos) = guard.iter().position(|n| n.id == id) {
            win_id = guard.remove(pos).windows_id;
        } else if let Ok(pos_1) = id.trim().parse::<usize>() {
            if pos_1 >= 1 && pos_1 <= guard.len() {
                win_id = guard.remove(pos_1 - 1).windows_id;
            }
        }
        win_id
    };
    if let Some(wid) = removed_win_id {
        crate::notification_watcher::dismiss_windows_notification(wid);
    }
    removed_win_id
}

pub fn clear_recent_notifications() {
    {
        let mut guard = RECENT_NOTIFICATIONS
            .lock()
            .unwrap_or_else(|e| e.into_inner());
        guard.clear();
    }
    crate::notification_watcher::clear_all_windows_notifications();
}

pub fn sync_notifications_to_all_surfaces() {
    push_notifications_snapshot();
    crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
        "notifications": {
            "items": get_recent_notifications_json(),
            "dndActive": crate::windows_dnd::get_windows_dnd(),
            "mutedApps": get_muted_notif_apps(),
        }
    }));
    crate::taskbar_native_feeder::trigger_immediate_refresh();
}

fn push_notifications_snapshot() {
    let items: Vec<Value> = {
        let guard = RECENT_NOTIFICATIONS
            .lock()
            .unwrap_or_else(|e| e.into_inner());
        guard
            .iter()
            .map(|n| {
                json!({
                    "id": n.id,
                    "appName": n.app_name,
                    "aumid": n.aumid,
                    "title": n.title,
                    "body": n.body,
                    "timeStr": n.time_str,
                })
            })
            .collect()
    };
    let dnd = crate::windows_dnd::get_windows_dnd();
    crate::taskbar_sidecar::send_flyout_data(
        "notificationsCalendar",
        &json!({
            "dndActive": dnd,
            "notifications": items,
        }),
    );
}

async fn refresh_and_send_tray_flyout(feedback: Option<(String, bool)>) {
    let apps = crate::tray_apps::get_tray_background_apps().await;
    let cache_entries: Vec<CachedTrayItem> = apps
        .iter()
        .map(|a| CachedTrayItem {
            tray_item_id: a.tray_item_id.clone().unwrap_or_default(),
            name: a.name.clone(),
            exe_path: a.exe_path.clone(),
            pid: a.pid,
        })
        .collect();
    *CACHED_TRAY_ITEMS
        .lock()
        .unwrap_or_else(|e| e.into_inner()) = cache_entries;
    let items: Vec<Value> = apps
        .into_iter()
        .map(|a| {
            json!({
                "pid": a.pid,
                "hwnd": a.hwnd.unwrap_or(0) as i64,
                "name": a.name,
                "process_name": a.process_name,
                "exe_path": a.exe_path,
                "tray_item_id": a.tray_item_id.unwrap_or_default(),
                "tooltip": a.tooltip.unwrap_or_default(),
                "icon": a.icon_base64.unwrap_or_default(),
                "is_system_tray": a.is_system_tray,
                "is_background_tray": a.is_background_tray,
                "is_minimized": a.is_minimized,
                "can_close": a.can_close,
            })
        })
        .collect();
    let (fb_text, fb_err) = feedback.unwrap_or_else(|| (String::new(), false));
    crate::taskbar_sidecar::send_flyout_data(
        "tray",
        &json!({
            "items": items,
            "feedback": fb_text,
            "feedbackIsError": fb_err,
        }),
    );
}

pub fn handle_flyout_request_data(app: AppHandle, target: String) {
    tauri::async_runtime::spawn(async move {
        match target.as_str() {
            "tray" => {
                refresh_and_send_tray_flyout(None).await;
            }
            "volume" => {
                let master_vol = crate::sidecar_get_master_volume().await;
                let master_muted = crate::sidecar_get_master_mute().await;
                let endpoints = crate::audio_endpoints::list_audio_endpoints();
                let input_endpoints = crate::audio_endpoints::list_audio_input_endpoints();
                let mic_vol = crate::get_default_mic_volume();
                let mic_muted = crate::get_default_mic_mute();
                let spatial = crate::audio_endpoints::get_spatial_audio_info();
                let sessions = crate::sidecar_get_audio_sessions().await;
                crate::taskbar_sidecar::send_flyout_data(
                    "volume",
                    &json!({
                        "masterVolume": master_vol,
                        "masterMuted": master_muted,
                        "endpoints": endpoints,
                        "inputEndpoints": input_endpoints,
                        "micVolume": mic_vol,
                        "micMuted": mic_muted,
                        "spatial": spatial,
                        "sessions": sessions,
                    }),
                );
            }
            "quickSettings" => {
                let quick = crate::system_quick_state::get_quick_toggles_state().await;
                let wifi = crate::connectivity::get_wifi_status().await.ok();
                let bt = crate::connectivity::get_bluetooth_status().await.ok();
                let brightness = crate::sidecar_get_brightness(app.clone());
                let master_vol = crate::sidecar_get_master_volume().await;
                let master_muted = crate::sidecar_get_master_mute().await;

                let mut batt_pct = 100i32;
                let mut batt_charging = true;
                unsafe {
                    let mut sps = windows::Win32::System::Power::SYSTEM_POWER_STATUS::default();
                    if windows::Win32::System::Power::GetSystemPowerStatus(&mut sps).is_ok()
                        && sps.BatteryLifePercent <= 100
                    {
                        batt_pct = sps.BatteryLifePercent as i32;
                        batt_charging = sps.ACLineStatus == 1;
                    }
                }

                let wifi_nets: Vec<Value> = wifi
                    .as_ref()
                    .map(|w| {
                        w.networks
                            .iter()
                            .take(10)
                            .map(|n| {
                                json!({
                                    "ssid": n.ssid,
                                    "signal": n.signal,
                                    "secured": n.is_secure,
                                    "connected": n.is_connected,
                                })
                            })
                            .collect()
                    })
                    .unwrap_or_default();

                let bt_devices: Vec<Value> = bt
                    .as_ref()
                    .map(|b| {
                        b.devices
                            .iter()
                            .take(10)
                            .map(|d| {
                                json!({
                                    "name": d.name,
                                    "address": "",
                                    "connected": d.is_connected,
                                    "battery": d.battery.map(|v| v as i32).unwrap_or(-1),
                                })
                            })
                            .collect()
                    })
                    .unwrap_or_default();

                let dnd_enabled = crate::windows_dnd::get_windows_dnd();
                let a11y_state = crate::accessibility_toggles::get_accessibility_state()
                    .await
                    .ok();
                let a11y_active_count = a11y_state
                    .as_ref()
                    .map(|a| {
                        (a.magnifier as i32)
                            + (a.color_filter as i32)
                            + (a.narrator as i32)
                            + (a.mono_audio as i32)
                            + (a.live_captions as i32)
                    })
                    .unwrap_or(0);
                let media = crate::media_lyrics_store::get_current_media();
                let has_media = !media.title.trim().is_empty();
                let media_progress = if media.duration > 0.5 {
                    (media.position / media.duration).clamp(0.0, 1.0)
                } else {
                    0.0
                };

                crate::taskbar_sidecar::send_flyout_data(
                    "quickSettings",
                    &json!({
                        "wifiEnabled": wifi.as_ref().map(|w| w.enabled).unwrap_or(true),
                        "wifiSsid": wifi.as_ref().map(|w| w.connected_ssid.clone()).unwrap_or_default(),
                        "wifiNets": wifi_nets,
                        "btEnabled": bt.as_ref().map(|b| b.enabled).unwrap_or(false),
                        "btConnectedName": bt.as_ref().map(|b| b.connected_name.clone()).unwrap_or_default(),
                        "btDevices": bt_devices,
                        "airplaneMode": quick.airplane_mode,
                        "batterySaver": quick.battery_saver,
                        "nightLight": quick.night_light,
                        "hotspotEnabled": quick.hotspot_enabled,
                        "dndEnabled": dnd_enabled,
                        "accessibilityActiveCount": a11y_active_count,
                        "a11yMagnifier": a11y_state.as_ref().map(|a| a.magnifier).unwrap_or(false),
                        "a11yColorFilter": a11y_state.as_ref().map(|a| a.color_filter).unwrap_or(false),
                        "a11yNarrator": a11y_state.as_ref().map(|a| a.narrator).unwrap_or(false),
                        "a11yMonoAudio": a11y_state.as_ref().map(|a| a.mono_audio).unwrap_or(false),
                        "a11yLiveCaptions": a11y_state.as_ref().map(|a| a.live_captions).unwrap_or(false),
                        "hasMedia": has_media,
                        "mediaPlaying": media.is_playing,
                        "mediaTitle": media.title,
                        "mediaArtist": media.artist,
                        "mediaProgress": media_progress,
                        "brightness": brightness,
                        "masterVolume": master_vol,
                        "masterMuted": master_muted,
                        "batteryPct": batt_pct,
                        "batteryCharging": batt_charging,
                    }),
                );
            }
            "notificationsCalendar" => {
                mark_all_notifications_read();
                sync_notifications_to_all_surfaces();
            }
            "start" => {
                let username = std::env::var("USERNAME").unwrap_or_else(|_| "Windows User".into());
                let pinned = crate::windows_pinned_apps::get_windows_pinned_apps();
                let all_apps = crate::windows_start_search::get_start_menu_apps().await;
                let recent = crate::windows_start_search::get_recent_files(Some(6)).await;

                let mut merged = Vec::with_capacity(18);
                let mut seen_keys = std::collections::HashSet::<String>::new();
                for a in pinned {
                    let key = a.name.trim().to_lowercase();
                    if key.is_empty() || !seen_keys.insert(key) {
                        continue;
                    }
                    merged.push(a);
                    if merged.len() >= 18 {
                        break;
                    }
                }

                if merged.len() < 18 {
                    let is_noise = |name_low: &str| -> bool {
                        name_low.contains("uninstall")
                            || name_low.contains("readme")
                            || name_low.contains("manual")
                            || name_low.contains("documentation")
                            || name_low.contains("release notes")
                            || name_low.contains("license")
                            || name_low.contains("website")
                            || name_low.contains("help")
                    };
                    let priority_score = |name_low: &str| -> u8 {
                        const POPULAR: &[&str] = &[
                            "settings", "file explorer", "explorer", "terminal", "powershell",
                            "visual studio code", "antigravity", "chrome", "edge", "firefox", "brave",
                            "whatsapp", "discord", "telegram", "spotify", "netflix",
                            "calculator", "notepad", "paint", "photos", "microsoft store",
                            "snipping tool", "task manager", "steam", "obsidian", "notion",
                            "figma", "vlc", "obs", "docker", "github", "postman",
                        ];
                        if POPULAR.iter().any(|p| name_low.contains(p)) { 0 } else { 1 }
                    };

                    let mut candidates: Vec<_> = all_apps
                        .into_iter()
                        .filter(|a| {
                            let low = a.name.trim().to_lowercase();
                            !low.is_empty() && !is_noise(&low) && !seen_keys.contains(&low)
                        })
                        .collect();
                    candidates.sort_by_key(|a| {
                        let low = a.name.trim().to_lowercase();
                        (priority_score(&low), a.icon_base64.is_none(), low)
                    });

                    for a in candidates {
                        let key = a.name.trim().to_lowercase();
                        if seen_keys.insert(key) {
                            merged.push(a);
                            if merged.len() >= 18 {
                                break;
                            }
                        }
                    }
                }

                let pinned_json: Vec<Value> = merged
                    .into_iter()
                    .take(18)
                    .map(|a| {
                        json!({
                            "id": a.id,
                            "name": a.name,
                            "lnk_path": a.lnk_path,
                            "target_path": a.target_path,
                            "arguments": a.arguments,
                            "icon": a.icon_base64.unwrap_or_default(),
                        })
                    })
                    .collect();
                let recent_json: Vec<Value> = recent
                    .into_iter()
                    .map(|f| {
                        json!({
                            "name": f.name,
                            "path": if f.path.is_empty() { f.lnk_path } else { f.path },
                            "folder": f.folder,
                            "kind": f.kind,
                            "relativeTime": format_relative_ts(f.modified_ts),
                        })
                    })
                    .collect();
                crate::taskbar_sidecar::send_flyout_data(
                    "start",
                    &json!({
                        "username": username,
                        "pinnedApps": pinned_json,
                        "recentFiles": recent_json,
                    }),
                );
            }
            "search" => {
                let all_apps = crate::windows_start_search::get_start_menu_apps().await;
                let recent = crate::windows_start_search::get_recent_files(Some(10)).await;
                let apps_json: Vec<Value> = all_apps
                    .into_iter()
                    .take(2000)
                    .map(|a| {
                        json!({
                            "id": a.id,
                            "name": a.name,
                            "lnk_path": a.lnk_path,
                            "target_path": a.target_path,
                            "arguments": a.arguments,
                            "icon": a.icon_base64.unwrap_or_default(),
                        })
                    })
                    .collect();
                let recent_json: Vec<Value> = recent
                    .into_iter()
                    .map(|f| {
                        json!({
                            "name": f.name,
                            "path": if f.path.is_empty() { f.lnk_path } else { f.path },
                            "folder": f.folder,
                            "kind": f.kind,
                            "relativeTime": format_relative_ts(f.modified_ts),
                        })
                    })
                    .collect();
                crate::taskbar_sidecar::send_flyout_data(
                    "search",
                    &json!({
                        "allApps": apps_json,
                        "recentFiles": recent_json,
                    }),
                );
            }
            "module:kuota_ai" | "kuota_ai" => {
                let snap = crate::ai_quota_monitor::get_ai_quota_snapshot_internal(true);
                crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[
                    crate::ai_quota_monitor::build_taskbar_module_snapshot(false),
                ]);
                crate::taskbar_sidecar::send_flyout_data(
                    "module:kuota_ai",
                    &json!({ "aiQuota": snap }),
                );
            }
            "module:privasi_kamera_mic" | "privasi_kamera_mic" => {
                let input_endpoints = crate::audio_endpoints::list_audio_input_endpoints();
                let mic_vol = crate::get_default_mic_volume();
                let mic_muted = crate::get_default_mic_mute();
                crate::taskbar_sidecar::send_flyout_data(
                    "module:privasi_kamera_mic",
                    &json!({
                        "inputEndpoints": input_endpoints,
                        "micVolume": mic_vol,
                        "micMuted": mic_muted,
                    }),
                );
            }
            "module:kalender_mini" | "kalender_mini" => {
                if let Ok(payload) = tauri::async_runtime::spawn_blocking(
                    crate::calendar_holidays::build_mini_calendar_payload_current,
                )
                .await
                {
                    crate::taskbar_sidecar::send_flyout_data(
                        "module:kalender_mini",
                        &json!({ "miniCalendar": payload }),
                    );
                    crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
                }
            }
            _ => {}
        }
    });
}

pub fn handle_flyout_action(app: AppHandle, val: Value) {
    let target = val.get("target").and_then(|v| v.as_str()).unwrap_or("").to_string();
    let action = val.get("action").and_then(|v| v.as_str()).unwrap_or("").to_string();
    let id = val.get("id").and_then(|v| v.as_str()).unwrap_or("").to_string();
    let extra = val.get("extra").and_then(|v| v.as_str()).unwrap_or("").to_string();
    let value = val.get("value").and_then(|v| v.as_f64()).unwrap_or(0.0);
    let flag = val.get("flag").and_then(|v| v.as_bool()).unwrap_or(false);
    let pid = val.get("pid").and_then(|v| v.as_u64()).unwrap_or(0) as u32;
    let hwnd = val.get("hwnd").and_then(|v| v.as_i64()).unwrap_or(0) as isize;

    let resolve_tray_name = |item_id: &str, exe_path: &str, p: u32| -> String {
        let guard = CACHED_TRAY_ITEMS
            .lock()
            .unwrap_or_else(|e| e.into_inner());
        if let Some(hit) = guard.iter().find(|it| {
            (!item_id.is_empty() && it.tray_item_id == item_id)
                || (!exe_path.is_empty() && it.exe_path.eq_ignore_ascii_case(exe_path))
                || (p != 0 && it.pid == p)
        }) {
            if !hit.name.trim().is_empty() {
                return hit.name.clone();
            }
        }
        std::path::Path::new(exe_path)
            .file_stem()
            .and_then(|s| s.to_str())
            .unwrap_or("")
            .to_string()
    };

    tauri::async_runtime::spawn(async move {
        match (target.as_str(), action.as_str()) {
            ("tray", "refresh") => {
                handle_flyout_request_data(app, "tray".to_string());
            }
            ("tray", "open_settings") => {
                crate::system_quick_state::open_windows_uri("ms-settings:taskbar");
            }
            ("tray", "open_windows_overflow") => {
                crate::taskbar_hotkey::suppress_flyout_win_guard_for_ms(900);
                crate::taskbar_flyout::sync_native_flyout_visibility(false, "");
                let dock_pos = crate::native_settings_sync::get_setting("opt_navbar_config")
                    .and_then(|v| v.get("position").and_then(|p| p.as_str()).map(|s| s.to_string()))
                    .unwrap_or_else(|| "bottom".to_string());
                crate::windows_tray_overflow::toggle_native_system_tray_overflow(
                    None,
                    1.0,
                    Some(dock_pos),
                );
            }
            ("tray", "invoke_item") => {
                if !flag && hwnd != 0 {
                    let _ = crate::navbar_window::activate_or_toggle_window(
                        app,
                        hwnd,
                        None,
                        Some(false),
                    )
                    .await;
                } else {
                    let name = resolve_tray_name(&id, &extra, pid);
                    let _ = crate::windows_tray_overflow::invoke_system_tray_item(
                        app,
                        (!id.is_empty()).then_some(id),
                        name,
                        (!extra.is_empty()).then_some(extra),
                        (hwnd != 0).then_some(hwnd),
                    )
                    .await;
                }
            }
            ("tray", "context_menu") => {
                let name = resolve_tray_name(&id, &extra, pid);
                let _ = crate::windows_tray_overflow::open_system_tray_item_menu(
                    app,
                    (!id.is_empty()).then_some(id),
                    name,
                    (!extra.is_empty()).then_some(extra),
                    (hwnd != 0).then_some(hwnd),
                )
                .await;
            }
            ("tray", "close_item") => {
                let exe_opt = (!extra.is_empty()).then_some(extra.clone());
                let cached_match = {
                    let guard = CACHED_TRAY_ITEMS.lock().unwrap_or_else(|e| e.into_inner());
                    guard
                        .iter()
                        .find(|c| {
                            (pid != 0 && c.pid == pid)
                                || (!extra.is_empty() && c.exe_path.eq_ignore_ascii_case(&extra))
                                || (!id.is_empty()
                                    && (c.name.eq_ignore_ascii_case(&id)
                                        || std::path::Path::new(&c.exe_path)
                                            .file_name()
                                            .and_then(|n| n.to_str())
                                            .is_some_and(|n| n.eq_ignore_ascii_case(&id))))
                        })
                        .cloned()
                };
                let res = crate::tray_apps::close_tray_background_app(pid, id.clone(), exe_opt).await;
                let is_id = !crate::native_settings_sync::get_setting_str("opt_language", "id")
                    .eq_ignore_ascii_case("en");
                if res.closed {
                    refresh_and_send_tray_flyout(None).await;
                } else if res.requires_admin {
                    let msg_handoff = if is_id {
                        "Butuh izin Admin, membuka menu tray...".to_string()
                    } else {
                        "Admin required, opening native tray menu...".to_string()
                    };
                    refresh_and_send_tray_flyout(Some((msg_handoff, false))).await;
                    let tray_id = cached_match
                        .as_ref()
                        .map(|c| c.tray_item_id.clone())
                        .filter(|s| !s.is_empty());
                    let tray_name = cached_match
                        .as_ref()
                        .map(|c| c.name.clone())
                        .filter(|s| !s.is_empty())
                        .unwrap_or_else(|| resolve_tray_name(&id, &extra, pid));
                    let _ = tauri::async_runtime::spawn_blocking(|| {
                        std::thread::sleep(std::time::Duration::from_millis(120));
                    })
                    .await;
                    let menu_ok = crate::windows_tray_overflow::open_system_tray_item_menu_only(
                        app.clone(),
                        tray_id,
                        tray_name,
                    )
                    .await;
                    if !menu_ok {
                        let msg_err = if is_id {
                            "Butuh izin Administrator. Klik kanan ikon untuk Quit.".to_string()
                        } else {
                            "Administrator privileges required. Right-click to quit.".to_string()
                        };
                        refresh_and_send_tray_flyout(Some((msg_err, true))).await;
                    }
                } else {
                    let msg = res.message.unwrap_or_else(|| {
                        if is_id {
                            "Gagal menutup aplikasi.".to_string()
                        } else {
                            "Failed to close app.".to_string()
                        }
                    });
                    refresh_and_send_tray_flyout(Some((msg, true))).await;
                }
            }
            ("volume", "set_master_volume") | ("quickSettings", "set_master_volume") => {
                crate::sidecar_set_master_volume(value as f32);
            }
            ("volume", "set_master_mute") | ("quickSettings", "set_master_mute") => {
                crate::sidecar_set_master_mute(flag);
            }
            ("volume", "set_endpoint") => {
                let _ = crate::audio_endpoints::set_default_endpoint(&id);
                handle_flyout_request_data(app.clone(), "volume".to_string());
                crate::taskbar_sidecar_notch::spawn_push_notch_os_data(app, "mixer".to_string());
            }
            ("volume", "set_input_endpoint")
            | ("module:privasi_kamera_mic", "set_input_endpoint") => {
                let _ = crate::audio_endpoints::set_default_endpoint(&id);
                handle_flyout_request_data(app.clone(), "volume".to_string());
                handle_flyout_request_data(app.clone(), "module:privasi_kamera_mic".to_string());
                crate::taskbar_sidecar_notch::spawn_push_notch_os_data(app, "mixer".to_string());
            }
            ("volume", "set_mic_volume")
            | ("module:privasi_kamera_mic", "set_mic_volume") => {
                crate::set_default_mic_volume(value as f32);
                crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                    "mixer": { "micVolume": value }
                }));
            }
            ("volume", "set_mic_mute") => {
                crate::set_default_mic_mute(flag);
                crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                    "mixer": { "micMuted": flag }
                }));
                crate::taskbar_sidecar_modules::push_privacy_mic_snapshot_now(flag);
            }
            ("volume", "set_app_volume") => {
                crate::sidecar_set_app_volume(pid, value as f32, (!extra.is_empty()).then_some(extra));
            }
            ("volume", "set_app_mute") => {
                crate::sidecar_set_app_mute(pid, flag, (!extra.is_empty()).then_some(extra));
            }
            ("volume", "open_mixer_settings") => {
                crate::audio_endpoints::open_sound_settings_page(Some("apps-volume"));
            }
            ("volume", "open_sound_settings") => {
                crate::audio_endpoints::open_sound_settings_page(None);
            }
            ("quickSettings", "toggle_wifi") => {
                let _ = crate::connectivity::toggle_wifi(flag).await;
                handle_flyout_request_data(app.clone(), "quickSettings".to_string());
                crate::taskbar_sidecar_notch::spawn_push_notch_os_data(app, "control".to_string());
            }
            ("quickSettings", "connect_wifi") => {
                let _ = crate::connectivity::connect_wifi(id).await;
                handle_flyout_request_data(app.clone(), "quickSettings".to_string());
                crate::taskbar_sidecar_notch::spawn_push_notch_os_data(app, "control".to_string());
            }
            ("quickSettings", "toggle_bluetooth") => {
                let _ = crate::connectivity::toggle_bluetooth(flag).await;
                handle_flyout_request_data(app.clone(), "quickSettings".to_string());
                crate::taskbar_sidecar_notch::spawn_push_notch_os_data(app, "control".to_string());
            }
            ("quickSettings", "toggle_bt_device") => {
                crate::system_quick_state::open_windows_uri("ms-settings:bluetooth");
                handle_flyout_request_data(app, "quickSettings".to_string());
            }
            ("quickSettings", "toggle_airplane") => {
                let _ = crate::system_quick_state::toggle_airplane_mode(Some(flag)).await;
                handle_flyout_request_data(app, "quickSettings".to_string());
            }
            ("quickSettings", "toggle_battery_saver") => {
                let _ = crate::system_quick_state::toggle_battery_saver(Some(flag)).await;
                handle_flyout_request_data(app, "quickSettings".to_string());
            }
            ("quickSettings", "toggle_night_light") => {
                let _ = crate::system_quick_state::toggle_night_light(Some(flag)).await;
                handle_flyout_request_data(app.clone(), "quickSettings".to_string());
                crate::taskbar_sidecar_notch::spawn_push_notch_os_data(app, "control".to_string());
            }
            ("quickSettings", "toggle_hotspot") => {
                let _ = crate::connectivity::toggle_hotspot(flag).await;
                handle_flyout_request_data(app.clone(), "quickSettings".to_string());
                crate::taskbar_sidecar_notch::spawn_push_notch_os_data(app, "control".to_string());
            }
            ("quickSettings", "toggle_a11y") => {
                let _ = crate::accessibility_toggles::toggle_accessibility_feature(id, None).await;
                handle_flyout_request_data(app, "quickSettings".to_string());
            }
            ("quickSettings", "set_brightness") => {
                crate::sidecar_set_brightness(value.round().clamp(0.0, 100.0) as u8);
            }
            ("quickSettings", "open_windows_settings") => {
                crate::system_quick_state::open_windows_uri("ms-settings:");
            }
            ("quickSettings", "open_display_settings") => {
                crate::system_quick_state::open_windows_uri("ms-settings:display");
            }
            ("quickSettings", "open_task_manager") => {
                crate::system_quick_state::open_windows_uri("taskmgr.exe");
            }
            ("quickSettings", "open_submenu_settings") => {
                let uri = match id.as_str() {
                    "wifi" => "ms-settings:network-wifi",
                    "bluetooth" => "ms-settings:bluetooth",
                    _ => "ms-settings:easeofaccess",
                };
                crate::system_quick_state::open_windows_uri(uri);
            }
            ("quickSettings", "power_action") | ("start", "power_action") => {
                crate::sidecar_system_power_action(&id);
            }
            ("quickSettings", "media_action") => {
                let _ = crate::run_smtc_action(id).await;
            }
            ("quickSettings", "media_seek") => {
                let _ = crate::run_smtc_seek(value).await;
            }
            ("module:privasi_kamera_mic", "toggle_mic_mute") => {
                crate::set_default_mic_mute(flag);
                crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                    "mixer": { "micMuted": flag }
                }));
                crate::taskbar_sidecar_modules::push_privacy_mic_snapshot_now(flag);
            }
            (t, a) if t.starts_with("module:") => {
                // Persist core module popover mutations directly in Rust native_stores (works in zero-WebView native mode)
                let mut mutated_section: Option<&'static str> = None;
                match (t, a) {
                    (_, "set_module_view") => {
                        let target_mod = if !id.is_empty() {
                            id.as_str()
                        } else {
                            t.strip_prefix("module:").unwrap_or("")
                        };
                        crate::taskbar_native_feeder::set_sidecar_module_view(target_mod, &extra);
                    }
                    ("module:pomodoro", "toggle_run") => {
                        if let Ok(pomo) = crate::native_stores::apply_pomodoro_command("toggle") {
                            mutated_section = Some("pomodoro");
                            if pomo.mute_notifs_on_focus {
                                let dnd = pomo.is_running && pomo.mode == crate::native_stores::PomodoroMode::Focus;
                                let _ = crate::windows_dnd::set_windows_dnd(dnd);
                                crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                                    "control": { "dndActive": dnd },
                                    "notifications": { "dndActive": dnd }
                                }));
                            }
                        }
                    }
                    ("module:pomodoro", "reset") => {
                        if let Ok(pomo) = crate::native_stores::apply_pomodoro_command("reset") {
                            mutated_section = Some("pomodoro");
                            if pomo.mute_notifs_on_focus {
                                let _ = crate::windows_dnd::set_windows_dnd(false);
                                crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                                    "control": { "dndActive": false },
                                    "notifications": { "dndActive": false }
                                }));
                            }
                        }
                    }
                    ("module:pomodoro", "set_mode") => {
                        let cmd = match id.as_str() {
                            "short" | "short_break" => "mode:short_break",
                            "long" | "long_break" => "mode:long_break",
                            _ => "mode:focus",
                        };
                        if let Ok(pomo) = crate::native_stores::apply_pomodoro_command(cmd) {
                            mutated_section = Some("pomodoro");
                            if pomo.mute_notifs_on_focus {
                                let _ = crate::windows_dnd::set_windows_dnd(false);
                                crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                                    "control": { "dndActive": false },
                                    "notifications": { "dndActive": false }
                                }));
                            }
                        }
                    }
                    ("module:to_do_fokus", "toggle_todo") => {
                        let stores = crate::native_stores::get_stores_snapshot();
                        let wrapped = stores.todos.is_object() && stores.todos.get("items").and_then(|v| v.as_array()).is_some();
                        let mut arr = if wrapped {
                            stores.todos.get("items").and_then(|v| v.as_array()).cloned().unwrap_or_default()
                        } else {
                            stores.todos.as_array().cloned().unwrap_or_default()
                        };
                        for item in arr.iter_mut() {
                            let item_id = item.get("id").map(|v| match v {
                                Value::String(s) => s.clone(),
                                Value::Number(n) => n.to_string(),
                                other => other.to_string(),
                            });
                            if item_id.as_deref() == Some(id.as_str()) {
                                if let Some(obj) = item.as_object_mut() {
                                    obj.insert("completed".to_string(), json!(flag));
                                }
                                break;
                            }
                        }
                        let next_todos = if wrapped {
                            let mut obj = stores.todos.as_object().cloned().unwrap_or_default();
                            obj.insert("items".to_string(), Value::Array(arr));
                            Value::Object(obj)
                        } else {
                            Value::Array(arr)
                        };
                        if crate::native_stores::update_store_section("todos", next_todos).is_ok() {
                            mutated_section = Some("todos");
                        }
                        if flag {
                            crate::native_audio::play_cue("task_complete", None);
                        }
                    }
                    ("module:to_do_fokus", "add_todo") => {
                        let title = extra.trim();
                        if !title.is_empty() {
                            let stores = crate::native_stores::get_stores_snapshot();
                            let wrapped = stores.todos.is_object() && stores.todos.get("items").and_then(|v| v.as_array()).is_some();
                            let mut arr = if wrapped {
                                stores.todos.get("items").and_then(|v| v.as_array()).cloned().unwrap_or_default()
                            } else {
                                stores.todos.as_array().cloned().unwrap_or_default()
                            };
                            let max_num_id = arr
                                .iter()
                                .filter_map(|it| {
                                    it.get("id").and_then(|v| {
                                        v.as_i64().or_else(|| v.as_str().and_then(|s| s.parse::<i64>().ok()))
                                    })
                                })
                                .max()
                                .unwrap_or(0);
                            let numeric_id = id.parse::<i64>().unwrap_or(max_num_id + 1);
                            arr.insert(0, json!({
                                "id": numeric_id,
                                "text": title,
                                "completed": false,
                                "priority": "medium"
                            }));
                            let next_todos = if wrapped {
                                let mut obj = stores.todos.as_object().cloned().unwrap_or_default();
                                obj.insert("items".to_string(), Value::Array(arr));
                                Value::Object(obj)
                            } else {
                                Value::Array(arr)
                            };
                            if crate::native_stores::update_store_section("todos", next_todos).is_ok() {
                                mutated_section = Some("todos");
                            }
                        }
                    }
                    ("module:clipboard", "clear_clipboard") => {
                        let stores = crate::native_stores::get_stores_snapshot();
                        let pinned: Vec<Value> = stores
                            .clipboard
                            .as_array()
                            .cloned()
                            .unwrap_or_default()
                            .into_iter()
                            .filter(|c| c.get("pinned").and_then(|v| v.as_bool()).unwrap_or(false))
                            .collect();
                        if crate::native_stores::update_store_section("clipboard", Value::Array(pinned)).is_ok() {
                            mutated_section = Some("clipboard");
                        }
                    }
                    ("module:water_tracker", "add_water") => {
                        let delta = value.round() as i64;
                        let stores = crate::native_stores::get_stores_snapshot();
                        let mut w = stores.water.clone();
                        let cur = w
                            .get("todayMl")
                            .or_else(|| w.get("todayIntakeMl"))
                            .and_then(|v| v.as_i64())
                            .unwrap_or(0);
                        let goal = w
                            .get("dailyTargetMl")
                            .or_else(|| w.get("dailyGoalMl"))
                            .and_then(|v| v.as_i64())
                            .unwrap_or(2000)
                            .max(250);
                        let next = (cur + delta).max(0);
                        if !w.is_object() {
                            w = json!({});
                        }
                        if let Some(obj) = w.as_object_mut() {
                            obj.insert("todayMl".to_string(), json!(next));
                            obj.insert("todayIntakeMl".to_string(), json!(next));
                            if delta > 0 {
                                let mut recs = obj
                                    .get("todayRecords")
                                    .and_then(|v| v.as_array())
                                    .cloned()
                                    .unwrap_or_default();
                                let next_rec_id = recs
                                    .iter()
                                    .filter_map(|r| r.get("id").and_then(|v| v.as_i64()))
                                    .max()
                                    .unwrap_or(0)
                                    + 1;
                                let (_, _, _, hh, mm, _, _) =
                                    gili_widgets::widgets::local_datetime_parts();
                                recs.push(json!({
                                    "id": next_rec_id,
                                    "amountMl": delta,
                                    "hour": hh,
                                    "minute": mm,
                                    "timeLabel": format!("{:02}:{:02}", hh, mm)
                                }));
                                obj.insert("todayRecords".to_string(), Value::Array(recs));
                            }
                            let mut week = obj
                                .get("weekMl")
                                .and_then(|v| v.as_array())
                                .cloned()
                                .unwrap_or_else(|| vec![json!(0); 7]);
                            while week.len() < 7 {
                                week.push(json!(0));
                            }
                            week[6] = json!(next);
                            obj.insert("weekMl".to_string(), Value::Array(week));
                            let thresh_pct = obj
                                .get("streakThresholdPct")
                                .and_then(|v| v.as_i64())
                                .unwrap_or(80)
                                .clamp(50, 100);
                            let thresh_ml = (goal * thresh_pct) / 100;
                            if cur < thresh_ml && next >= thresh_ml {
                                let cur_streak = obj.get("currentStreak").and_then(|v| v.as_i64()).unwrap_or(0) + 1;
                                let best_streak = obj.get("bestStreak").and_then(|v| v.as_i64()).unwrap_or(0).max(cur_streak);
                                obj.insert("currentStreak".to_string(), json!(cur_streak));
                                obj.insert("bestStreak".to_string(), json!(best_streak));
                            }
                        }
                        if crate::native_stores::update_store_section("water", w).is_ok() {
                            mutated_section = Some("water");
                        }
                        if delta > 0 {
                            if cur < goal && next >= goal {
                                crate::native_audio::play_cue("streak_fanfare", None);
                            } else {
                                crate::native_audio::play_cue("water_drink", None);
                            }
                        }
                    }
                    ("module:water_tracker", "reset_water") => {
                        let stores = crate::native_stores::get_stores_snapshot();
                        let mut w = stores.water.clone();
                        if !w.is_object() {
                            w = json!({});
                        }
                        if let Some(obj) = w.as_object_mut() {
                            obj.insert("todayMl".to_string(), json!(0));
                            obj.insert("todayIntakeMl".to_string(), json!(0));
                            obj.insert("todayRecords".to_string(), json!([]));
                            let mut week = obj
                                .get("weekMl")
                                .and_then(|v| v.as_array())
                                .cloned()
                                .unwrap_or_else(|| vec![json!(0); 7]);
                            while week.len() < 7 {
                                week.push(json!(0));
                            }
                            week[6] = json!(0);
                            obj.insert("weekMl".to_string(), Value::Array(week));
                        }
                        if crate::native_stores::update_store_section("water", w).is_ok() {
                            mutated_section = Some("water");
                        }
                    }
                    ("module:catat_cepat", "update_note") | ("module:catat_cepat", "clear_note") => {
                        let body = if a == "clear_note" { "" } else { extra.as_str() };
                        let stores = crate::native_stores::get_stores_snapshot();
                        let mut arr = stores.notes.as_array().cloned().unwrap_or_default();
                        let first_line = body.lines().next().unwrap_or("").trim();
                        if a == "clear_note" || body.trim().is_empty() {
                            if !arr.is_empty() {
                                arr.remove(0);
                            }
                        } else if let Some(first) = arr.first_mut().and_then(|v| v.as_object_mut()) {
                            first.insert("title".to_string(), json!(first_line));
                            first.insert("content".to_string(), json!(body));
                        } else {
                            let max_num_id = arr
                                .iter()
                                .filter_map(|n| n.get("id").and_then(|v| v.as_i64()))
                                .max()
                                .unwrap_or(0);
                            arr.push(json!({
                                "id": max_num_id + 1,
                                "title": first_line,
                                "content": body
                            }));
                        }
                        if crate::native_stores::update_store_section("notes", Value::Array(arr)).is_ok() {
                            mutated_section = Some("notes");
                        }
                    }
                    ("module:drop_zone_mini", "clear_shelf") => {
                        if crate::native_stores::update_store_section("shelf", json!([])).is_ok() {
                            mutated_section = Some("shelf");
                        }
                    }
                    ("module:drop_zone_mini", "open_notch_shelf") => {
                        crate::native_settings_sync::handle_trigger_notch_action_cpp("open_tab:shelf");
                    }
                    ("module:waktu_sholat", "toggle_prayer") => {
                        let idx = (value.round() as i64).clamp(0, 4) as usize;
                        let stores = crate::native_stores::get_stores_snapshot();
                        let mut pr = stores.prayer.clone();
                        if !pr.is_object() {
                            pr = json!({});
                        }
                        if let Some(obj) = pr.as_object_mut() {
                            let mut comp: Vec<bool> = obj
                                .get("completed")
                                .and_then(|v| v.as_array())
                                .map(|a| a.iter().map(|b| b.as_bool().unwrap_or(false)).collect())
                                .unwrap_or_else(|| vec![false; 5]);
                            while comp.len() < 5 {
                                comp.push(false);
                            }
                            comp[idx] = flag;
                            obj.insert("completed".to_string(), json!(comp));
                        }
                        if crate::native_stores::update_store_section("prayer", pr.clone()).is_ok() {
                            crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({ "prayer": pr }));
                            crate::native_background_services::trigger_prayer_refresh_now();
                        }
                        if flag {
                            crate::native_audio::play_cue("task_complete", None);
                        }
                    }
                    ("module:jadwal_kelas", "open_settings") => {
                        crate::show_or_create_settings_window(&app, Some("navbar".to_string()));
                    }
                    ("module:desktop_virtual", "switch_desktop") => {
                        let target_idx = value.round().max(0.0) as usize;
                        let vd = crate::system_hardware::switch_to_virtual_desktop(target_idx).await;
                        let vd_idx = vd.current.saturating_sub(1);
                        let vd_cnt = vd.count.max(1);
                        crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[json!({
                            "id": "desktop_virtual",
                            "primaryText": format!("Desktop {}", vd_idx + 1),
                            "secondaryText": format!("D{}/{}", vd_idx + 1, vd_cnt),
                            "compactText": format!("D{}", vd_idx + 1),
                            "activeIndex": vd_idx,
                            "totalCount": vd_cnt
                        })]);
                    }
                    ("module:pantau_sistem", "clear_temp") => {
                        let _ = crate::system_monitor::clear_temp_files().await;
                        crate::native_audio::play_cue("task_complete", None);
                    }
                    ("module:streak_kebiasaan", "toggle_habit") => {
                        let stores = crate::native_stores::get_stores_snapshot();
                        let mut obj = stores.habit.as_object().cloned().unwrap_or_default();
                        let mut items = obj
                            .get("items")
                            .and_then(|v| v.as_array())
                            .cloned()
                            .unwrap_or_default();
                        let mut found = false;
                        for it in items.iter_mut() {
                            if it.get("id").and_then(|v| v.as_str()) == Some(id.as_str()) {
                                if let Some(m) = it.as_object_mut() {
                                    m.insert("doneToday".to_string(), json!(flag));
                                    m.insert("streak".to_string(), json!(value.round().max(0.0) as u64));
                                    if !extra.is_empty() {
                                        m.insert("name".to_string(), json!(extra));
                                    }
                                }
                                found = true;
                                break;
                            }
                        }
                        if !found && !id.is_empty() {
                            items.push(json!({
                                "id": id,
                                "name": if extra.is_empty() { "Habit" } else { extra.as_str() },
                                "streak": value.round().max(0.0) as u64,
                                "doneToday": flag,
                            }));
                        }
                        let done_today_count = items
                            .iter()
                            .filter(|it| it.get("doneToday").and_then(|v| v.as_bool()).unwrap_or(false))
                            .count() as u64;
                        let (hy, hm, hd, _, _, _, _) =
                            gili_widgets::widgets::local_datetime_parts();
                        let today_key = format!("{:04}-{:02}-{:02}", hy, hm, hd);
                        let mut hist = obj
                            .get("history")
                            .and_then(|v| v.as_object())
                            .cloned()
                            .unwrap_or_default();
                        if done_today_count > 0 {
                            hist.insert(today_key.clone(), json!(done_today_count));
                            obj.insert("lastChecked".to_string(), json!(today_key));
                        } else {
                            hist.remove(&today_key);
                            if obj.get("lastChecked").and_then(|v| v.as_str()) == Some(today_key.as_str()) {
                                obj.remove("lastChecked");
                            }
                        }
                        obj.insert("history".to_string(), Value::Object(hist));
                        obj.insert("items".to_string(), Value::Array(items));
                        obj.insert("count".to_string(), json!(value.round().max(0.0) as u64));
                        let _ = crate::native_stores::update_store_section("habit", Value::Object(obj));
                        crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
                    }
                    ("module:check_in_mood", "set_mood") => {
                        let st = unsafe { windows::Win32::System::SystemInformation::GetLocalTime() };
                        let today = format!("{:04}-{:02}-{:02}", st.wYear, st.wMonth, st.wDay);
                        crate::native_settings_sync::set_setting_in_cache(
                            "gili_mood_checkin_v1",
                            json!({ "date": today, "moodIndex": value.round() as i32 }),
                            true,
                        );
                    }
                    ("module:suara_ambient", "toggle_track")
                    | ("module:suara_ambient", "set_track_volume") => {
                        crate::native_audio::set_ambient_track(&id, flag, value as f32);
                    }
                    ("module:kuota_ai", "refresh") => {
                        let snap = crate::ai_quota_monitor::get_ai_quota_snapshot_internal(true);
                        crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[
                            crate::ai_quota_monitor::build_taskbar_module_snapshot(false),
                        ]);
                        crate::taskbar_sidecar::send_flyout_data(
                            "module:kuota_ai",
                            &json!({ "aiQuota": snap }),
                        );
                    }
                    ("module:kuota_ai", "toggle_provider") => {
                        let snap = crate::ai_quota_monitor::set_provider_visible_internal(&id, flag);
                        crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[
                            crate::ai_quota_monitor::build_taskbar_module_snapshot(false),
                        ]);
                        crate::taskbar_sidecar::send_flyout_data(
                            "module:kuota_ai",
                            &json!({ "aiQuota": snap }),
                        );
                    }
                    ("module:kuota_ai", "toggle_hook") => {
                        let res = if flag {
                            crate::ai_quota_monitor::install_hook_internal(&id)
                        } else {
                            crate::ai_quota_monitor::uninstall_hook_internal(&id)
                        };
                        if let Ok(snap) = res {
                            crate::native_audio::play_cue("task_complete", None);
                            crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[
                                crate::ai_quota_monitor::build_taskbar_module_snapshot(false),
                            ]);
                            crate::taskbar_sidecar::send_flyout_data(
                                "module:kuota_ai",
                                &json!({ "aiQuota": snap }),
                            );
                        }
                    }
                    ("module:kalender_mini", "load_month") => {
                        let req_y = id.trim().parse::<i32>().unwrap_or(0);
                        let req_m = extra.trim().parse::<u32>().unwrap_or(0);
                        if req_y >= 1970 && (1..=12).contains(&req_m) {
                            tauri::async_runtime::spawn(async move {
                                if let Ok(payload) = tauri::async_runtime::spawn_blocking(move || {
                                    crate::calendar_holidays::build_mini_calendar_payload(req_y, req_m)
                                })
                                .await
                                {
                                    crate::taskbar_sidecar::send_flyout_data(
                                        "module:kalender_mini",
                                        &json!({ "miniCalendar": payload }),
                                    );
                                }
                            });
                        }
                    }
                    ("module:kalender_mini", "open_cal_settings") => {
                        crate::show_or_create_settings_window(&app, Some("widgets".to_string()));
                    }
                    (_, "play_sound") => {
                        let cue = if id.is_empty() { "notification" } else { id.as_str() };
                        crate::native_audio::play_cue(cue, (value > 0.0).then_some(value));
                    }
                    _ => {}
                }
                if let Some(sec) = mutated_section {
                    crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
                    let snap = crate::native_stores::get_stores_snapshot();
                    let payload = match sec {
                        "pomodoro" => json!({ "pomodoro": snap.pomodoro }),
                        "todos" => json!({ "todos": snap.todos }),
                        "water" => json!({ "water": snap.water }),
                        "notes" => json!({ "notes": snap.notes }),
                        "shelf" => json!({ "shelf": snap.shelf }),
                        "clipboard" => json!({ "clipboard": snap.clipboard }),
                        _ => json!({}),
                    };
                    crate::taskbar_sidecar_notch::push_notch_sidecar_data(payload);
                }
                let _ = app.emit(
                    "sidecar-module-action",
                    json!({
                        "target": t,
                        "action": a,
                        "id": id,
                        "extra": extra,
                        "value": value,
                        "flag": flag
                    }),
                );
            }
            ("notificationsCalendar", "toggle_dnd")
            | ("quickSettings", "toggle_dnd")
            | ("notificationsCalendar", "toggle_focus_session") => {
                let _ = crate::windows_dnd::set_windows_dnd(flag);
                crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                    "control": { "dndActive": flag },
                    "notifications": { "dndActive": flag }
                }));
                crate::taskbar_sidecar_modules::push_focus_dnd_snapshot_now(flag);
                handle_flyout_request_data(app.clone(), "quickSettings".to_string());
                push_notifications_snapshot();
            }
            ("notificationsCalendar", "open_notification") => {
                let target_app = if !extra.is_empty() { extra } else { id.clone() };
                let aumid = lookup_notification_aumid(&id)
                    .or_else(|| lookup_notification_aumid(&target_app));
                let _ = crate::sidecar_activate_notification_app(target_app, aumid);
                dismiss_recent_notification(&id);
                sync_notifications_to_all_surfaces();
            }
            ("notificationsCalendar", "dismiss_notification") => {
                dismiss_recent_notification(&id);
                sync_notifications_to_all_surfaces();
            }
            ("notificationsCalendar", "clear_all_notifications") => {
                clear_recent_notifications();
                sync_notifications_to_all_surfaces();
            }
            ("start", "launch_app") | ("search", "launch_app") => {
                let mut lnk_path = String::new();
                let mut target_path = extra.clone();
                let mut arguments = String::new();
                if let Some(pin) = crate::windows_pinned_apps::get_windows_pinned_apps()
                    .into_iter()
                    .find(|p| (!id.is_empty() && p.id == id) || (!extra.is_empty() && (p.lnk_path.eq_ignore_ascii_case(&extra) || p.target_path.eq_ignore_ascii_case(&extra))))
                {
                    lnk_path = pin.lnk_path;
                    target_path = pin.target_path;
                    arguments = pin.arguments;
                } else if let Some(inst) = crate::windows_start_search::get_start_menu_apps()
                    .await
                    .into_iter()
                    .find(|a| (!id.is_empty() && a.id == id) || (!extra.is_empty() && (a.lnk_path.eq_ignore_ascii_case(&extra) || a.target_path.eq_ignore_ascii_case(&extra))))
                {
                    lnk_path = inst.lnk_path;
                    target_path = inst.target_path;
                    arguments = inst.arguments;
                } else if extra.to_ascii_lowercase().ends_with(".lnk") || extra.to_ascii_lowercase().ends_with(".url") {
                    lnk_path = extra.clone();
                }
                let _ = crate::windows_pinned_apps::launch_pinned_app(
                    lnk_path,
                    target_path,
                    arguments,
                )
                .await;
                crate::taskbar_native_feeder::trigger_immediate_refresh();
            }
            ("start", "run_as_admin") | ("search", "run_as_admin") => {
                let target_path = if !extra.is_empty() { extra } else { id };
                if !target_path.is_empty() {
                    use std::os::windows::ffi::OsStrExt;
                    use windows::core::{w, PCWSTR};
                    use windows::Win32::UI::Shell::ShellExecuteW;
                    use windows::Win32::UI::WindowsAndMessaging::SW_SHOWNORMAL;
                    let wide: Vec<u16> = std::ffi::OsStr::new(&target_path)
                        .encode_wide()
                        .chain(std::iter::once(0))
                        .collect();
                    unsafe {
                        let _ = ShellExecuteW(
                            None,
                            w!("runas"),
                            PCWSTR(wide.as_ptr()),
                            PCWSTR::null(),
                            PCWSTR::null(),
                            SW_SHOWNORMAL,
                        );
                    }
                }
            }
            ("start", "open_file_location") | ("search", "open_file_location") => {
                let target_path = if !extra.is_empty() { extra } else { id };
                if !target_path.is_empty() {
                    use std::os::windows::process::CommandExt;
                    let arg = format!("/select,\"{}\"", target_path.replace('"', ""));
                    let _ = std::process::Command::new("explorer.exe")
                        .raw_arg(arg)
                        .spawn();
                }
            }
            ("start", "uninstall_app") | ("search", "uninstall_app") => {
                crate::system_quick_state::open_windows_uri("ms-settings:appsfeatures");
            }
            ("start", "open_file") | ("search", "open_file") | ("start", "open_account") | ("search", "open_setting") => {
                let target_path = if !extra.is_empty() { extra } else { id };
                if !target_path.is_empty() {
                    crate::system_quick_state::open_windows_uri(&target_path);
                }
            }
            ("search", "open_web") => {
                let url = if extra.is_empty() {
                    "https://www.google.com".to_string()
                } else {
                    let mut encoded = String::with_capacity(extra.len() * 2);
                    for &b in extra.as_bytes() {
                        match b {
                            b'A'..=b'Z' | b'a'..=b'z' | b'0'..=b'9' | b'-' | b'_' | b'.' | b'~' => {
                                encoded.push(b as char);
                            }
                            b' ' => encoded.push('+'),
                            _ => encoded.push_str(&format!("%{:02X}", b)),
                        }
                    }
                    format!("https://www.google.com/search?q={}", encoded)
                };
                crate::system_quick_state::open_windows_uri(&url);
            }
            _ => {}
        }
    });
}
