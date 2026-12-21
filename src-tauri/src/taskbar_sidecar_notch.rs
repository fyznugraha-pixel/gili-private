use serde_json::{json, Value};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::Mutex;
use tauri::{AppHandle, Emitter};

static NOTCH_RENDERER_CPP: AtomicBool = AtomicBool::new(false);
static LAST_NOTCH_CONFIG: Mutex<Option<Value>> = Mutex::new(None);
static LAST_NOTCH_DATA: Mutex<Option<Value>> = Mutex::new(None);
static GREETING_SENT_ONCE: AtomicBool = AtomicBool::new(false);
static PENDING_STARTUP_GREETING: AtomicBool = AtomicBool::new(false);

pub fn init_notch_renderer_mode_from_env() {
    let has_native = crate::inproc_ui_host::resolve_ui_dll_path().is_some()
        || crate::taskbar_sidecar::resolve_sidecar_binary_path().is_some();
    let enabled = crate::native_stores::is_native_notch_enabled_from_env() && has_native;
    NOTCH_RENDERER_CPP.store(enabled, Ordering::SeqCst);
}

pub fn is_cpp_notch_mode() -> bool {
    NOTCH_RENDERER_CPP.load(Ordering::SeqCst)
}

pub fn get_notch_renderer_mode_str() -> &'static str {
    if is_cpp_notch_mode() {
        "cpp"
    } else {
        "webview"
    }
}

pub fn build_notch_config_sync_ndjson_with_flag(
    config: &Value,
    stores: &Value,
    include_stores: bool,
) -> String {
    let msg = json!({
        "type": "notch_config_sync",
        "config": config,
        "stores": stores,
        "includeStores": include_stores,
    });
    format!("{}\n", msg)
}

pub fn build_notch_config_sync_ndjson(config: &Value, stores: &Value) -> String {
    build_notch_config_sync_ndjson_with_flag(config, stores, true)
}

pub fn build_notch_data_sync_ndjson(data: &Value) -> String {
    let msg = json!({
        "type": "notch_data_sync",
        "data": data,
    });
    format!("{}\n", msg)
}

pub fn build_notch_toast_ndjson(toast: &Value) -> String {
    let msg = json!({
        "type": "notch_toast_event",
        "toast": toast,
    });
    format!("{}\n", msg)
}

pub fn build_notch_cmd_ndjson(cmd: &Value) -> String {
    let mut obj = cmd.as_object().cloned().unwrap_or_default();
    obj.insert("type".to_string(), Value::String("notch_cmd".to_string()));
    format!("{}\n", Value::Object(obj))
}

fn maybe_send_startup_greeting() {
    if !is_cpp_notch_mode() || !crate::taskbar_sidecar::is_sidecar_connected() {
        return;
    }
    if !crate::native_settings_sync::show_greeting_enabled() {
        GREETING_SENT_ONCE.store(true, Ordering::SeqCst);
        return;
    }
    if !GREETING_SENT_ONCE.swap(true, Ordering::SeqCst) {
        let (title, body, is_night) = crate::native_settings_sync::build_greeting_parts();
        let toast = json!({
            "kind": "greeting",
            "title": title,
            "body": body,
            "isNight": is_night,
            "durationMs": 6500,
        });
        let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&build_notch_toast_ndjson(&toast));
    }
}

pub fn on_sidecar_hello() {
    if !is_cpp_notch_mode() {
        return;
    }

    let stores_val = serde_json::to_value(crate::native_stores::get_stores_snapshot())
        .unwrap_or_else(|_| json!({}));
    let cfg_val = LAST_NOTCH_CONFIG
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
        .or_else(|| {
            stores_val
                .get("notchConfig")
                .cloned()
                .filter(|v| v.as_object().is_some_and(|m| !m.is_empty()))
        })
        .unwrap_or_else(|| json!({}));

    let has_real_config = cfg_val.as_object().is_some_and(|m| !m.is_empty());

    let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&build_notch_config_sync_ndjson(
        &cfg_val,
        &stores_val,
    ));

    if let Some(last_data) = LAST_NOTCH_DATA
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
    {
        let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&build_notch_data_sync_ndjson(
            &last_data,
        ));
    }

    let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&build_notch_cmd_ndjson(&json!({
        "cmd": "set_miniplayer_open",
        "open": crate::miniplayer_window::is_miniplayer_open(),
    })));

    if let Some(app) = crate::taskbar_sidecar::sidecar_app_handle() {
        spawn_push_notch_os_data(app, "all".to_string());
    }

    crate::taskbar_native_feeder::trigger_immediate_refresh();
    crate::native_background_services::trigger_weather_refresh();

    if has_real_config {
        PENDING_STARTUP_GREETING.store(false, Ordering::SeqCst);
        maybe_send_startup_greeting();
    } else if !GREETING_SENT_ONCE.load(Ordering::SeqCst) {
        // Wait for the first real config from React so greeting opens directly in Floating/Island or Anchored without morphing
        PENDING_STARTUP_GREETING.store(true, Ordering::SeqCst);
    }
}

pub fn push_live_notification_to_notch(
    notif_id: &str,
    app_name: &str,
    aumid: &str,
    windows_id: Option<u32>,
    title: &str,
    body: &str,
) {
    if !is_cpp_notch_mode() || !crate::taskbar_sidecar::is_sidecar_connected() {
        return;
    }

    let dnd = crate::windows_dnd::get_windows_dnd();
    if !dnd {
        let duration_ms = crate::native_settings_sync::get_notif_duration_ms();
        let toast = json!({
            "kind": "notif",
            "notifKind": "message",
            "notifId": notif_id,
            "appName": app_name,
            "aumid": aumid,
            "windowsId": windows_id.unwrap_or(0),
            "title": title,
            "body": body,
            "compactPill": false,
            "durationMs": duration_ms,
        });
        let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&build_notch_toast_ndjson(&toast));
        crate::native_audio::play_cue("notification", None);
    }

    let items = crate::taskbar_sidecar_flyouts::get_recent_notifications_json();
    let data = json!({
        "notifications": {
            "dndActive": dnd,
            "items": items,
        }
    });
    let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&build_notch_data_sync_ndjson(&data));
}

pub(crate) fn spawn_push_notch_os_data(app: AppHandle, scope: String) {
    tauri::async_runtime::spawn(async move {
        let mut root = serde_json::Map::new();

        if scope == "all" || scope == "control" {
            let quick = crate::system_quick_state::get_quick_toggles_state().await;
            let wifi = crate::connectivity::get_wifi_status().await.ok();
            let bt = crate::connectivity::get_bluetooth_status().await.ok();
            let brightness = crate::sidecar_get_brightness(app.clone());
            let master_vol = crate::sidecar_get_master_volume().await;
            let dnd = crate::windows_dnd::get_windows_dnd();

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
                                "connected": d.is_connected,
                                "battery": d.battery.map(|v| v as i32).unwrap_or(-1),
                            })
                        })
                        .collect()
                })
                .unwrap_or_default();

            root.insert(
                "control".to_string(),
                json!({
                    "wifiEnabled": wifi.as_ref().map(|w| w.enabled).unwrap_or(true),
                    "wifiSsid": wifi.as_ref().map(|w| w.connected_ssid.clone()).unwrap_or_default(),
                    "wifiNets": wifi_nets,
                    "btEnabled": bt.as_ref().map(|b| b.enabled).unwrap_or(false),
                    "btConnectedName": bt.as_ref().map(|b| b.connected_name.clone()).unwrap_or_default(),
                    "btDevices": bt_devices,
                    "hotspotEnabled": quick.hotspot_enabled,
                    "dndActive": dnd,
                    "brightness": brightness,
                    "masterVolume": master_vol,
                    "batteryPct": batt_pct,
                    "batteryCharging": batt_charging,
                }),
            );
        }

        if scope == "all" || scope == "mixer" {
            let master_vol = crate::sidecar_get_master_volume().await;
            let master_muted = crate::sidecar_get_master_mute().await;
            let endpoints = crate::audio_endpoints::list_audio_endpoints();
            let input_endpoints = crate::audio_endpoints::list_audio_input_endpoints();
            let mic_vol = crate::get_default_mic_volume();
            let mic_muted = crate::get_default_mic_mute();
            let sessions = crate::sidecar_get_audio_sessions().await;
            root.insert(
                "mixer".to_string(),
                json!({
                    "masterVolume": master_vol,
                    "masterMuted": master_muted,
                    "endpoints": endpoints,
                    "inputEndpoints": input_endpoints,
                    "micVolume": mic_vol,
                    "micMuted": mic_muted,
                    "sessions": sessions,
                }),
            );
        }

        if scope == "all" || scope == "notifications" {
            let items = crate::taskbar_sidecar_flyouts::get_recent_notifications_json();
            let muted_apps = crate::taskbar_sidecar_flyouts::get_muted_notif_apps();
            let dnd = crate::windows_dnd::get_windows_dnd();
            root.insert(
                "notifications".to_string(),
                json!({
                    "dndActive": dnd,
                    "items": items,
                    "mutedApps": muted_apps,
                }),
            );
        }

        if scope == "all" || scope == "ai_chat" {
            root.insert(
                "aiChat".to_string(),
                crate::native_ai_chat::build_ai_chat_snapshot_json(),
            );
        }

        if !root.is_empty() && crate::taskbar_sidecar::is_sidecar_connected() {
            let payload = Value::Object(root);
            let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&build_notch_data_sync_ndjson(
                &payload,
            ));
        }
    });
}

pub fn handle_notch_action(app: AppHandle, val: Value) {
    let action = val
        .get("action")
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .to_string();
    let id = val
        .get("id")
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .to_string();
    let extra = val
        .get("extra")
        .and_then(|v| v.as_str())
        .unwrap_or("")
        .to_string();
    let value = val.get("value").and_then(|v| v.as_f64()).unwrap_or(0.0);
    let flag = val.get("flag").and_then(|v| v.as_bool()).unwrap_or(false);
    let pid = val.get("pid").and_then(|v| v.as_u64()).unwrap_or(0) as u32;
    let payload = val.get("payload").cloned().unwrap_or(Value::Null);

    // Persist store mutations synchronously on the in-proc IPC worker so stop_inproc_ui()'s
    // Flush barrier guarantees final notch edits reach disk before process exit.
    if action == "sync_store_section" {
        if !id.is_empty() && !payload.is_null() {
            let stored_payload = if id == "notch_config" {
                crate::native_settings_sync::mirror_native_notch_config_to_settings(&payload);
                let settings = crate::native_settings_sync::get_cached_settings_snapshot();
                let merged = crate::native_settings_sync::build_notch_config_from_settings(
                    &settings,
                    Some(&payload),
                );
                let _persist_guard = NOTCH_CONFIG_PERSIST_LOCK
                    .lock()
                    .unwrap_or_else(|e| e.into_inner());
                *LAST_NOTCH_CONFIG
                    .lock()
                    .unwrap_or_else(|e| e.into_inner()) = Some(merged.clone());
                let _ = crate::native_stores::update_store_section(&id, merged.clone());
                merged
            } else {
                let _ = crate::native_stores::update_store_section(&id, payload.clone());
                payload.clone()
            };
            tauri::async_runtime::spawn(async move {
                if id == "prayer" {
                    crate::native_background_services::trigger_prayer_refresh_now();
                }
                crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
                let _ = app.emit(
                    "notch-sidecar-action",
                    json!({
                        "action": "sync_store_section",
                        "section": id,
                        "payload": stored_payload,
                    }),
                );
            });
        }
        return;
    }

    tauri::async_runtime::spawn(async move {
        match action.as_str() {
            "request_notch_data" => {
                if id == "weather" {
                    crate::native_background_services::trigger_weather_refresh();
                } else {
                    let scope = if id.is_empty() { "all".to_string() } else { id };
                    spawn_push_notch_os_data(app, scope);
                }
            }
            "set_master_volume" => {
                crate::sidecar_set_master_volume(value as f32);
            }
            "set_master_mute" => {
                crate::sidecar_set_master_mute(flag);
            }
            "select_audio_endpoint" => {
                let _ = crate::audio_endpoints::set_default_endpoint(&id);
                spawn_push_notch_os_data(app.clone(), "mixer".to_string());
                crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app, "volume".to_string());
            }
            "select_audio_input_endpoint" => {
                let _ = crate::audio_endpoints::set_default_endpoint(&id);
                spawn_push_notch_os_data(app.clone(), "mixer".to_string());
                crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app.clone(), "volume".to_string());
                crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app, "module:privasi_kamera_mic".to_string());
            }
            "set_mic_volume" => {
                crate::set_default_mic_volume(value as f32);
            }
            "set_mic_mute" => {
                crate::set_default_mic_mute(flag);
                crate::taskbar_sidecar_modules::push_privacy_mic_snapshot_now(flag);
                crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app.clone(), "volume".to_string());
                crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app, "module:privasi_kamera_mic".to_string());
            }
            "set_app_volume" => {
                crate::sidecar_set_app_volume(
                    pid,
                    value as f32,
                    (!extra.is_empty()).then_some(extra),
                );
            }
            "set_app_mute" => {
                crate::sidecar_set_app_mute(pid, flag, (!extra.is_empty()).then_some(extra));
            }
            "set_brightness" => {
                crate::sidecar_set_brightness(value.round().clamp(0.0, 100.0) as u8);
            }
            "toggle_wifi" => {
                let _ = crate::connectivity::toggle_wifi(flag).await;
                spawn_push_notch_os_data(app.clone(), "control".to_string());
                crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app, "quickSettings".to_string());
            }
            "connect_wifi" => {
                if !id.is_empty() {
                    let _ = crate::connectivity::connect_wifi(id).await;
                    spawn_push_notch_os_data(app.clone(), "control".to_string());
                    crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app, "quickSettings".to_string());
                }
            }
            "disconnect_wifi" => {
                let _ = crate::connectivity::disconnect_wifi().await;
                spawn_push_notch_os_data(app.clone(), "control".to_string());
                crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app, "quickSettings".to_string());
            }
            "toggle_bluetooth" => {
                let _ = crate::connectivity::toggle_bluetooth(flag).await;
                spawn_push_notch_os_data(app.clone(), "control".to_string());
                crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app, "quickSettings".to_string());
            }
            "open_bluetooth_settings" => {
                crate::system_quick_state::open_windows_uri("ms-settings:bluetooth");
            }
            "toggle_hotspot" => {
                let _ = crate::connectivity::toggle_hotspot(flag).await;
                spawn_push_notch_os_data(app.clone(), "control".to_string());
                crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app, "quickSettings".to_string());
            }
            "toggle_night_light" => {
                let _ = crate::system_quick_state::toggle_night_light(Some(flag)).await;
                spawn_push_notch_os_data(app.clone(), "control".to_string());
                crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app, "quickSettings".to_string());
            }
            "toggle_dnd" => {
                let _ = crate::windows_dnd::set_windows_dnd(flag);
                crate::taskbar_sidecar_modules::push_focus_dnd_snapshot_now(flag);
                crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app, "quickSettings".to_string());
                crate::taskbar_sidecar_flyouts::sync_notifications_to_all_surfaces();
            }
            "power_action" => {
                crate::sidecar_system_power_action(&id);
            }
            "activate_notification_app" => {
                if !id.is_empty() {
                    let resolved_aumid = if !extra.trim().is_empty() {
                        Some(extra)
                    } else {
                        crate::taskbar_sidecar_flyouts::lookup_notification_aumid(&id)
                    };
                    let _ = crate::sidecar_activate_notification_app(id, resolved_aumid);
                }
            }
            "dismiss_notification" => {
                let dismissed_wid = if !id.is_empty() {
                    crate::taskbar_sidecar_flyouts::dismiss_recent_notification(&id)
                } else {
                    None
                };
                if dismissed_wid.is_none() && value > 0.5 {
                    crate::notification_watcher::dismiss_windows_notification(value.round() as u32);
                }
                crate::taskbar_sidecar_flyouts::sync_notifications_to_all_surfaces();
            }
            "clear_all_notifications" => {
                crate::taskbar_sidecar_flyouts::clear_recent_notifications();
                crate::taskbar_sidecar_flyouts::sync_notifications_to_all_surfaces();
            }
            "mark_all_notifications_read" => {
                crate::taskbar_sidecar_flyouts::mark_all_notifications_read();
                crate::taskbar_sidecar_flyouts::sync_notifications_to_all_surfaces();
            }
            "mark_notification_read" => {
                if !id.is_empty() {
                    crate::taskbar_sidecar_flyouts::mark_notification_read(&id);
                    crate::taskbar_sidecar_flyouts::sync_notifications_to_all_surfaces();
                }
            }
            "toggle_mute_notif_app" => {
                if !id.is_empty() {
                    let muted = crate::taskbar_sidecar_flyouts::toggle_mute_notif_app(&id);
                    push_notch_sidecar_data(json!({
                        "notifications": { "mutedApps": muted }
                    }));
                }
            }
            "start_shelf_send" => {
                let paths: Vec<String> = payload
                    .get("paths")
                    .and_then(|v| v.as_array())
                    .map(|arr| {
                        arr.iter()
                            .filter_map(|x| x.as_str().map(|s| s.to_string()))
                            .filter(|s| !s.trim().is_empty())
                            .collect()
                    })
                    .unwrap_or_default();
                if !paths.is_empty() {
                    match crate::shelf_server::start_shelf_send(app.clone(), paths) {
                        Ok(info) => {
                            let qr = crate::qr_matrix::encode_qr_byte_l(&info.url);
                            push_notch_sidecar_data(json!({
                                "shelfTransfer": {
                                    "active": true,
                                    "mode": "send",
                                    "url": info.url,
                                    "remainingSec": 300,
                                    "qrSize": qr.as_ref().map(|q| q.size).unwrap_or(0),
                                    "qrBits": qr.as_ref().map(|q| q.bits.as_str()).unwrap_or(""),
                                }
                            }));
                        }
                        Err(err) => {
                            push_notch_sidecar_data(json!({
                                "shelfTransfer": {
                                    "active": false,
                                    "mode": "idle",
                                    "error": err,
                                }
                            }));
                        }
                    }
                }
            }
            "start_shelf_receive" => {
                match crate::shelf_server::start_shelf_receive(app.clone()) {
                    Ok(info) => {
                        let qr = crate::qr_matrix::encode_qr_byte_l(&info.url);
                        push_notch_sidecar_data(json!({
                            "shelfTransfer": {
                                "active": true,
                                "mode": "receive",
                                "url": info.url,
                                "remainingSec": 300,
                                "qrSize": qr.as_ref().map(|q| q.size).unwrap_or(0),
                                "qrBits": qr.as_ref().map(|q| q.bits.as_str()).unwrap_or(""),
                            }
                        }));
                    }
                    Err(err) => {
                        push_notch_sidecar_data(json!({
                            "shelfTransfer": {
                                "active": false,
                                "mode": "idle",
                                "error": err,
                            }
                        }));
                    }
                }
            }
            "stop_shelf_transfer" => {
                let _ = crate::shelf_server::stop_shelf_transfer_sync();
            }
            "open_shelf_folder" => {
                let dir = crate::shelf_server::get_shelf_received_dir();
                let _ = std::fs::create_dir_all(&dir);
                let _ = tauri_plugin_opener::open_path(dir, None::<&str>);
            }
            "clear_shelf_cache" => {
                let dir = crate::shelf_server::get_shelf_received_dir();
                if let Ok(entries) = std::fs::read_dir(&dir) {
                    for entry in entries.flatten() {
                        let p = entry.path();
                        if p.is_file() {
                            let _ = std::fs::remove_file(p);
                        }
                    }
                }
            }
            "open_lyrics_share" => {
                let current_media = crate::media_lyrics_store::get_current_media();
                let current_lyrics = crate::media_lyrics_store::get_current_lyrics();

                let title = payload
                    .get("title")
                    .and_then(|v| v.as_str())
                    .filter(|s| !s.trim().is_empty())
                    .map(|s| s.to_string())
                    .unwrap_or_else(|| current_media.title.clone());
                let artist = payload
                    .get("artist")
                    .and_then(|v| v.as_str())
                    .filter(|s| !s.trim().is_empty())
                    .map(|s| s.to_string())
                    .unwrap_or_else(|| current_media.artist.clone());
                let album = payload
                    .get("album")
                    .and_then(|v| v.as_str())
                    .map(|s| s.to_string())
                    .or_else(|| current_media.album.clone())
                    .unwrap_or_default();

                let mut lines_vec: Vec<String> = Vec::new();
                if let Some(arr) = payload.get("lines").and_then(|v| v.as_array()) {
                    for item in arr {
                        if let Some(s) = item.as_str() {
                            lines_vec.push(s.to_string());
                        } else if let Some(s) = item.get("text").and_then(|v| v.as_str()) {
                            lines_vec.push(s.to_string());
                        }
                    }
                }
                if lines_vec.is_empty() {
                    if let Some(lyr) = current_lyrics {
                        if !lyr.lines.is_empty() {
                            lines_vec = lyr.lines.into_iter().map(|l| l.text).collect();
                        } else if let Some(plain) = lyr.plain_lyrics {
                            lines_vec = plain.lines().map(|l| l.to_string()).collect();
                        }
                    }
                }

                let mut selected_indices: Vec<usize> = Vec::new();
                if let Some(sel) = payload.get("selectedIndices").and_then(|v| v.as_array()) {
                    for v in sel {
                        if let Some(idx) = v.as_u64() {
                            let idx = idx as usize;
                            if idx < lines_vec.len() && !lines_vec[idx].trim().is_empty() {
                                selected_indices.push(idx);
                            }
                        }
                    }
                }
                if selected_indices.is_empty() && !lines_vec.is_empty() {
                    let start = payload
                        .get("activeIndex")
                        .and_then(|v| v.as_u64())
                        .map(|n| (n as usize).min(lines_vec.len().saturating_sub(1)))
                        .unwrap_or(0);
                    for i in start..lines_vec.len() {
                        if !lines_vec[i].trim().is_empty() {
                            selected_indices.push(i);
                            if selected_indices.len() >= 4 {
                                break;
                            }
                        }
                    }
                    if selected_indices.is_empty() {
                        for (i, line) in lines_vec.iter().enumerate() {
                            if !line.trim().is_empty() {
                                selected_indices.push(i);
                                if selected_indices.len() >= 4 {
                                    break;
                                }
                            }
                        }
                    }
                }

                let raw_art = payload
                    .get("artworkUrl")
                    .or_else(|| payload.get("thumbnail"))
                    .and_then(|v| v.as_str())
                    .map(|s| s.trim().to_string())
                    .filter(|s| !s.is_empty());
                let artwork_url: Option<String> = match raw_art {
                    Some(s) if s.starts_with("data:") || s.starts_with("http://") || s.starts_with("https://") => {
                        Some(s)
                    }
                    Some(local_path) => {
                        if let Ok(bytes) = std::fs::read(&local_path) {
                            use base64::Engine;
                            let ext = std::path::Path::new(&local_path)
                                .extension()
                                .and_then(|e| e.to_str())
                                .unwrap_or("")
                                .to_ascii_lowercase();
                            let mime = match ext.as_str() {
                                "jpg" | "jpeg" => "image/jpeg",
                                "webp" => "image/webp",
                                _ => "image/png",
                            };
                            let b64 = base64::engine::general_purpose::STANDARD.encode(bytes);
                            Some(format!("data:{};base64,{}", mime, b64))
                        } else {
                            current_media.thumbnail.clone()
                        }
                    }
                    None => current_media.thumbnail.clone(),
                };

                let share_payload = json!({
                    "title": title,
                    "artist": artist,
                    "album": album,
                    "artworkUrl": artwork_url,
                    "lines": lines_vec,
                    "selectedIndices": selected_indices,
                });
                crate::lyrics_share::open_lyrics_share_window(app.clone(), share_payload).await;
            }
            "set_lyrics_offset" => {
                if !id.is_empty() {
                    let _ = crate::media_lyrics_store::set_song_offset(&app, &extra, &id, value);
                }
            }
            "get_lyrics_offset" => {
                if !id.is_empty() {
                    let off = crate::media_lyrics_store::get_song_offset(&app, &extra, &id);
                    push_notch_sidecar_data(json!({
                        "lyricsOffset": {
                            "title": id,
                            "artist": extra,
                            "offset": off,
                        }
                    }));
                }
            }
            "open_settings_window" => {
                let section = (!id.is_empty()).then_some(id);
                crate::show_or_create_settings_window(&app, section);
            }
            "toggle_miniplayer" => {
                let _ = crate::miniplayer_window::toggle_miniplayer(app);
            }
            "play_sound" => {
                let cue = if id.is_empty() { "notification" } else { id.as_str() };
                crate::native_audio::play_cue(cue, (value > 0.0).then_some(value));
            }
            "stop_adzan" => {
                crate::native_audio::stop_adzan();
            }
            "ocr_clipboard_image" => {
                if !crate::native_settings_sync::is_ocr_enabled()
                    || !crate::native_settings_sync::is_clipboard_enabled()
                {
                    return;
                }
                let app_ocr = app.clone();
                tauri::async_runtime::spawn(async move {
                    if let Ok(raw) = crate::run_clipboard_image_ocr(app_ocr).await {
                        let txt = raw.trim().to_string();
                        if txt.is_empty() {
                            return;
                        }
                        let stores = crate::native_stores::get_stores_snapshot();
                        let mut arr = stores.clipboard.as_array().cloned().unwrap_or_default();
                        arr.retain(|c| c.get("text").and_then(|v| v.as_str()) != Some(txt.as_str()));
                        arr.insert(
                            0,
                            json!({
                                "id": format!("ocr_{}", crate::native_stores::now_epoch_ms()),
                                "text": txt,
                                "pinned": false,
                            }),
                        );
                        if arr.len() > 30 {
                            arr.truncate(30);
                        }
                        let _ = crate::native_stores::update_store_section(
                            "clipboard",
                            serde_json::Value::Array(arr),
                        );
                        push_notch_sidecar_stores_now();
                        crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
                        let is_id = crate::native_settings_sync::is_language_id();
                        let preview: String = txt.chars().take(72).collect();
                        push_notch_sidecar_toast(json!({
                            "kind": "notif",
                            "notifKind": "clipboard",
                            "appName": if is_id { "OCR Clipboard" } else { "Clipboard OCR" },
                            "title": if is_id { "Teks diekstrak dari gambar" } else { "Text extracted from image" },
                            "body": preview,
                            "durationMs": crate::native_settings_sync::get_notif_duration_ms(),
                        }));
                    }
                });
            }
            "sync_store_section" => {}
            "ai_chat_send" => {
                let clip_ctx = payload
                    .get("clipboardContext")
                    .and_then(|v| v.as_str())
                    .map(|s| s.to_string());
                crate::native_ai_chat::send_prompt(extra, clip_ctx);
            }
            "ai_chat_stop" => {
                crate::native_ai_chat::stop_active_stream();
            }
            "ai_chat_clear" | "ai_chat_new" => {
                crate::native_ai_chat::start_new_conversation();
            }
            "ai_chat_select_conv" => {
                if !id.is_empty() {
                    crate::native_ai_chat::select_conversation(id);
                }
            }
            "ai_chat_delete_conv" => {
                if !id.is_empty() {
                    crate::native_ai_chat::delete_conversation(id);
                }
            }
            "ai_chat_retry" => {
                crate::native_ai_chat::retry_last_prompt();
            }
            "ai_chat_select_model" => {
                if !id.is_empty() && !extra.is_empty() {
                    crate::native_ai_chat::select_model(id, extra);
                }
            }
            "ai_chat_open_tab" => {
                if !id.is_empty() {
                    let _ = crate::native_ai_tools::execute_single_action(
                        "open_tab",
                        &json!({ "tab": id }),
                        crate::native_settings_sync::is_language_id(),
                    );
                }
            }
            "ai_chat_open_url" => {
                let clean = extra.trim();
                if clean.starts_with("https://") || clean.starts_with("http://") {
                    crate::system_quick_state::open_windows_uri(clean);
                }
            }
            "open_ai_chat_hybrid" => {
                if tauri::Manager::get_webview_window(&app, "main").is_none() {
                    let prompt = if extra.trim().is_empty() { None } else { Some(extra) };
                    crate::show_or_create_ai_chat_window(&app, prompt);
                } else {
                    let _ = app.emit(
                        "notch-sidecar-action",
                        json!({
                            "action": "open_ai_chat_hybrid",
                            "prompt": extra,
                        }),
                    );
                }
            }
            _ => {
                let _ = app.emit("notch-sidecar-action", &val);
            }
        }
    });
}

#[tauri::command]
pub async fn set_notch_renderer_mode(app: AppHandle, mode: String) -> Result<String, String> {
    let normalized = mode.trim().to_ascii_lowercase();
    let enable_cpp = match normalized.as_str() {
        "cpp" | "native" => true,
        "webview" | "legacy" => false,
        _ => return Err(format!("Unsupported notch renderer mode: {}", mode)),
    };
    let app_clone = app.clone();
    tauri::async_runtime::spawn_blocking(move || -> Result<String, String> {
        NOTCH_RENDERER_CPP.store(enable_cpp, Ordering::SeqCst);
        if enable_cpp {
            if let Some(main_win) = tauri::Manager::get_webview_window(&app_clone, "main") {
                crate::navbar_window::set_overlay_click_through(&main_win, true);
            }
            crate::native_settings_sync::bootstrap_native_settings();
            crate::taskbar_sidecar::start_taskbar_sidecar(&app_clone)?;
            crate::taskbar_native_feeder::ensure_native_taskbar_feeder_started();
            crate::native_background_services::ensure_native_background_services_started(&app_clone);
            if crate::taskbar_sidecar::is_sidecar_connected() {
                on_sidecar_hello();
            }
        } else {
            // Must run off the Tauri main thread to avoid WebView2 CreateCoreWebView2Controller deadlock
            crate::ensure_main_webview_window(&app_clone);
        }
        let _ = app_clone.emit("notch-renderer-mode-changed", get_notch_renderer_mode_str());
        Ok(get_notch_renderer_mode_str().to_string())
    })
    .await
    .map_err(|e| format!("Failed to switch notch renderer mode: {e}"))?
}

#[tauri::command]
pub fn push_notch_sidecar_config(config: Value) {
    let changed = {
        let mut guard = LAST_NOTCH_CONFIG
            .lock()
            .unwrap_or_else(|e| e.into_inner());
        let is_diff = guard.as_ref() != Some(&config);
        *guard = Some(config.clone());
        is_diff
    };
    if is_cpp_notch_mode() && crate::taskbar_sidecar::is_sidecar_connected() {
        let payload = build_notch_config_sync_ndjson_with_flag(&config, &json!({}), false);
        let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&payload);
        if PENDING_STARTUP_GREETING.swap(false, Ordering::SeqCst) {
            maybe_send_startup_greeting();
        }
    }
    if changed && config.as_object().is_some_and(|m| !m.is_empty()) {
        schedule_notch_config_store_persist();
    }
}

static NOTCH_CONFIG_PERSIST_LOCK: Mutex<()> = Mutex::new(());
static NOTCH_CONFIG_RESET_GEN: AtomicU64 = AtomicU64::new(0);
static NOTCH_CONFIG_PERSIST_DIRTY: AtomicBool = AtomicBool::new(false);
static NOTCH_CONFIG_PERSIST_RUNNING: AtomicBool = AtomicBool::new(false);

fn flush_notch_config_store_locked() {
    let latest = LAST_NOTCH_CONFIG
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone();
    if let Some(cfg) = latest.filter(|c| c.as_object().is_some_and(|m| !m.is_empty())) {
        let _ = crate::native_stores::update_store_section("notch_config", cfg);
    }
}

/// Coalesces slider-drag bursts into serialized writes that always read the newest snapshot
/// under NOTCH_CONFIG_PERSIST_LOCK so an older tick or reset race can never overwrite newer state.
fn schedule_notch_config_store_persist() {
    NOTCH_CONFIG_PERSIST_DIRTY.store(true, Ordering::SeqCst);
    if NOTCH_CONFIG_PERSIST_RUNNING.swap(true, Ordering::SeqCst) {
        return;
    }
    let spawned = std::thread::Builder::new()
        .name("gili_notch_cfg_persist".into())
        .spawn(|| {
            loop {
                let gen_before = NOTCH_CONFIG_RESET_GEN.load(Ordering::Acquire);
                std::thread::sleep(std::time::Duration::from_millis(150));
                {
                    let _persist_guard = NOTCH_CONFIG_PERSIST_LOCK
                        .lock()
                        .unwrap_or_else(|e| e.into_inner());
                    if NOTCH_CONFIG_RESET_GEN.load(Ordering::Acquire) == gen_before
                        && NOTCH_CONFIG_PERSIST_DIRTY.swap(false, Ordering::SeqCst)
                    {
                        flush_notch_config_store_locked();
                    }
                }
                if !NOTCH_CONFIG_PERSIST_DIRTY.load(Ordering::SeqCst) {
                    NOTCH_CONFIG_PERSIST_RUNNING.store(false, Ordering::SeqCst);
                    if !NOTCH_CONFIG_PERSIST_DIRTY.load(Ordering::SeqCst)
                        || NOTCH_CONFIG_PERSIST_RUNNING.swap(true, Ordering::SeqCst)
                    {
                        break;
                    }
                }
            }
        });
    if spawned.is_err() {
        NOTCH_CONFIG_PERSIST_RUNNING.store(false, Ordering::SeqCst);
    }
}

pub fn flush_notch_config_store_now() {
    let _persist_guard = NOTCH_CONFIG_PERSIST_LOCK
        .lock()
        .unwrap_or_else(|e| e.into_inner());
    NOTCH_CONFIG_PERSIST_DIRTY.store(false, Ordering::SeqCst);
    flush_notch_config_store_locked();
}

/// Cancels any sleeping notch_config persist and clears cached/persisted notch_config on reset.
pub fn reset_notch_config_persist_state() {
    let _persist_guard = NOTCH_CONFIG_PERSIST_LOCK
        .lock()
        .unwrap_or_else(|e| e.into_inner());
    NOTCH_CONFIG_RESET_GEN.fetch_add(1, Ordering::SeqCst);
    NOTCH_CONFIG_PERSIST_DIRTY.store(false, Ordering::SeqCst);
    *LAST_NOTCH_CONFIG.lock().unwrap_or_else(|e| e.into_inner()) = None;
    let _ = crate::native_stores::update_store_section("notch_config", json!({}));
}

pub fn push_notch_sidecar_stores_now() {
    if !is_cpp_notch_mode() || !crate::taskbar_sidecar::is_sidecar_connected() {
        return;
    }
    let stores_val = serde_json::to_value(crate::native_stores::get_stores_snapshot())
        .unwrap_or_else(|_| json!({}));
    let cfg_val = LAST_NOTCH_CONFIG
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
        .unwrap_or_else(|| json!({}));
    let payload = build_notch_config_sync_ndjson_with_flag(&cfg_val, &stores_val, true);
    let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&payload);
}

#[tauri::command]
pub fn push_notch_sidecar_data(data: Value) {
    {
        let mut guard = LAST_NOTCH_DATA
            .lock()
            .unwrap_or_else(|e| e.into_inner());
        if let (Some(Value::Object(existing)), Some(incoming)) =
            (guard.as_mut(), data.as_object())
        {
            for (k, v) in incoming {
                existing.insert(k.clone(), v.clone());
            }
        } else {
            *guard = Some(data.clone());
        }
    }
    if is_cpp_notch_mode() && crate::taskbar_sidecar::is_sidecar_connected() {
        let payload = build_notch_data_sync_ndjson(&data);
        let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&payload);
    }
}

#[tauri::command]
pub fn push_notch_sidecar_toast(toast: Value) {
    if is_cpp_notch_mode() && crate::taskbar_sidecar::is_sidecar_connected() {
        let payload = build_notch_toast_ndjson(&toast);
        let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&payload);
    }
}

#[tauri::command]
pub fn send_notch_sidecar_cmd(cmd: Value) {
    if is_cpp_notch_mode() && crate::taskbar_sidecar::is_sidecar_connected() {
        let payload = build_notch_cmd_ndjson(&cmd);
        let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&payload);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_notch_ndjson_builders() {
        let cfg_line = build_notch_config_sync_ndjson(
            &json!({ "position": "top", "shape": "island" }),
            &json!({ "todos": [] }),
        );
        assert!(cfg_line.ends_with('\n'));
        let parsed: Value = serde_json::from_str(cfg_line.trim()).unwrap();
        assert_eq!(parsed["type"], "notch_config_sync");
        assert_eq!(parsed["config"]["shape"], "island");

        let data_line = build_notch_data_sync_ndjson(&json!({ "weather": { "temp": "29" } }));
        let d_parsed: Value = serde_json::from_str(data_line.trim()).unwrap();
        assert_eq!(d_parsed["type"], "notch_data_sync");
        assert_eq!(d_parsed["data"]["weather"]["temp"], "29");

        let toast_line = build_notch_toast_ndjson(&json!({ "kind": "hud", "level": 60 }));
        let t_parsed: Value = serde_json::from_str(toast_line.trim()).unwrap();
        assert_eq!(t_parsed["type"], "notch_toast_event");
        assert_eq!(t_parsed["toast"]["level"], 60);

        let cmd_line = build_notch_cmd_ndjson(&json!({ "cmd": "set_tab", "tab": 2 }));
        let c_parsed: Value = serde_json::from_str(cmd_line.trim()).unwrap();
        assert_eq!(c_parsed["type"], "notch_cmd");
        assert_eq!(c_parsed["tab"], 2);
    }
}
