use crate::flyouts_native_bridge::hydrate::{
    build_qs_media_snapshot, hydrate_tray_async, resolve_language, spawn_aqi_refresh,
    spawn_prayer_refresh, spawn_weather_refresh,
};
use crate::flyouts_native_bridge::store::{
    add_days_from_today, build_live_calendar, build_live_calendar_mon0, compute_countdown_days,
    compute_next_time_index, compute_world_clock_times, decode_icon_cached, today_date_key,
    update_store, update_store_async, with_store, SavedClass, SavedEvent, SavedNote, SavedSnippet,
    SavedTodo,
};
use crate::flyouts_native_bridge::{
    adjust_focus_minutes, apply_eye_rest_action, apply_pomodoro_action, bump_user_mutation_gen,
    clear_live_notifications, close_native_flyout, current_open_gen, dismiss_live_notification,
    host, set_ambient_playing, set_status_banner_if_gen, switch_native_flyout_for_app,
    toggle_focus_session, update_view_if_gen,
};
use gili_flyouts::popovers::{ModulePopoverData, StorageDriveEntry};
use gili_flyouts::system::quick_settings::{
    AccessibilityToggles, BluetoothDeviceItem, WifiNetworkItem,
};
use gili_flyouts::{FlyoutAction, FlyoutViewState, ModulePopoverId, ModuleViewMode};
use std::collections::HashMap;
use std::sync::atomic::{AtomicBool, AtomicU8, Ordering};
use std::sync::{Mutex, OnceLock};
use tauri::{AppHandle, Emitter};
use tauri_plugin_clipboard_manager::ClipboardExt;

// Coalesced latest-wins workers so rapid slider drags apply hardware/COM writes strictly in order.
static BRIGHTNESS_PENDING: AtomicU8 = AtomicU8::new(255);
static BRIGHTNESS_WORKER_ACTIVE: AtomicBool = AtomicBool::new(false);
static MASTER_VOL_PENDING: AtomicU8 = AtomicU8::new(255);
static MASTER_VOL_WORKER_ACTIVE: AtomicBool = AtomicBool::new(false);
static APP_VOL_PENDING: OnceLock<Mutex<HashMap<u32, u8>>> = OnceLock::new();
static APP_VOL_WORKER_ACTIVE: AtomicBool = AtomicBool::new(false);
static MEDIA_SEEK_PENDING: OnceLock<Mutex<Option<f64>>> = OnceLock::new();
static MEDIA_SEEK_ACTIVE: AtomicBool = AtomicBool::new(false);
static PING_RUNNING: AtomicBool = AtomicBool::new(false);

fn queue_brightness_write(pct: u8) {
    BRIGHTNESS_PENDING.store(pct.min(100), Ordering::SeqCst);
    if BRIGHTNESS_WORKER_ACTIVE.swap(true, Ordering::SeqCst) {
        return;
    }
    std::thread::Builder::new()
        .name("gili-brightness-coalesce".into())
        .spawn(|| loop {
            let val = BRIGHTNESS_PENDING.swap(255, Ordering::SeqCst);
            if val <= 100 {
                crate::apply_brightness_sync(val);
            } else {
                BRIGHTNESS_WORKER_ACTIVE.store(false, Ordering::SeqCst);
                if BRIGHTNESS_PENDING.load(Ordering::SeqCst) <= 100
                    && !BRIGHTNESS_WORKER_ACTIVE.swap(true, Ordering::SeqCst)
                {
                    continue;
                }
                break;
            }
        })
        .ok();
}

fn queue_master_volume_write(pct: u8) {
    MASTER_VOL_PENDING.store(pct.min(100), Ordering::SeqCst);
    if MASTER_VOL_WORKER_ACTIVE.swap(true, Ordering::SeqCst) {
        return;
    }
    std::thread::Builder::new()
        .name("gili-master-vol-coalesce".into())
        .spawn(|| loop {
            let val = MASTER_VOL_PENDING.swap(255, Ordering::SeqCst);
            if val <= 100 {
                crate::apply_master_volume_sync(val as f32 / 100.0);
            } else {
                MASTER_VOL_WORKER_ACTIVE.store(false, Ordering::SeqCst);
                if MASTER_VOL_PENDING.load(Ordering::SeqCst) <= 100
                    && !MASTER_VOL_WORKER_ACTIVE.swap(true, Ordering::SeqCst)
                {
                    continue;
                }
                break;
            }
        })
        .ok();
}

fn queue_app_volume_write(pid: u32, pct: u8) {
    let map = APP_VOL_PENDING.get_or_init(|| Mutex::new(HashMap::new()));
    if let Ok(mut g) = map.lock() {
        g.insert(pid, pct.min(100));
    }
    if APP_VOL_WORKER_ACTIVE.swap(true, Ordering::SeqCst) {
        return;
    }
    std::thread::Builder::new()
        .name("gili-app-vol-coalesce".into())
        .spawn(|| loop {
            let next = {
                let map = APP_VOL_PENDING.get_or_init(|| Mutex::new(HashMap::new()));
                map.lock().ok().and_then(|mut g| {
                    let key = *g.keys().next()?;
                    g.remove(&key).map(|v| (key, v))
                })
            };
            if let Some((pid, val)) = next {
                crate::apply_app_volume_sync(pid, val as f32 / 100.0, None);
            } else {
                APP_VOL_WORKER_ACTIVE.store(false, Ordering::SeqCst);
                let has_more = APP_VOL_PENDING
                    .get_or_init(|| Mutex::new(HashMap::new()))
                    .lock()
                    .map(|g| !g.is_empty())
                    .unwrap_or(false);
                if has_more && !APP_VOL_WORKER_ACTIVE.swap(true, Ordering::SeqCst) {
                    continue;
                }
                break;
            }
        })
        .ok();
}

fn queue_media_seek(target_sec: f64) {
    let slot = MEDIA_SEEK_PENDING.get_or_init(|| Mutex::new(None));
    if let Ok(mut g) = slot.lock() {
        *g = Some(target_sec);
    }
    if MEDIA_SEEK_ACTIVE.swap(true, Ordering::SeqCst) {
        return;
    }
    tauri::async_runtime::spawn(async move {
        loop {
            let next = MEDIA_SEEK_PENDING
                .get_or_init(|| Mutex::new(None))
                .lock()
                .ok()
                .and_then(|mut g| g.take());
            if let Some(sec) = next {
                let _ = crate::smtc_seek(sec).await;
            } else {
                MEDIA_SEEK_ACTIVE.store(false, Ordering::SeqCst);
                let has_more = MEDIA_SEEK_PENDING
                    .get_or_init(|| Mutex::new(None))
                    .lock()
                    .map(|g| g.is_some())
                    .unwrap_or(false);
                if has_more && !MEDIA_SEEK_ACTIVE.swap(true, Ordering::SeqCst) {
                    continue;
                }
                break;
            }
        }
    });
}

pub fn handle_flyout_action(app: &AppHandle, action: FlyoutAction) {
    let gen = current_open_gen();
    match action {
        FlyoutAction::SwitchTarget(next) => {
            switch_native_flyout_for_app(app, &next);
        }
        FlyoutAction::LaunchApp {
            target_path,
            lnk_path,
            ..
        } => {
            close_native_flyout();
            let path = lnk_path
                .filter(|s| !s.trim().is_empty())
                .unwrap_or(target_path);
            let app_c = app.clone();
            tauri::async_runtime::spawn(async move {
                let _ = crate::navbar_window::launch_target(app_c, path, None).await;
            });
        }
        FlyoutAction::OpenRecentFile(path) | FlyoutAction::SystemTarget(path) => {
            close_native_flyout();
            let app_c = app.clone();
            tauri::async_runtime::spawn(async move {
                let _ = crate::navbar_window::launch_target(app_c, path, None).await;
            });
        }
        FlyoutAction::OpenUrl(url) => {
            close_native_flyout();
            crate::system_quick_state::open_windows_uri(&url);
        }
        FlyoutAction::PowerAction(act_id) => {
            close_native_flyout();
            crate::system_power_action(&act_id);
        }
        FlyoutAction::MediaPrev => spawn_smtc_and_refresh("prev", gen),
        FlyoutAction::MediaToggle => {
            spawn_smtc("play_pause");
            host().update_view(|view| match view {
                FlyoutViewState::QuickSettings(q) => {
                    if let Some(ref mut m) = q.media {
                        m.is_playing = !m.is_playing;
                    }
                }
                FlyoutViewState::ModulePopover(p) => match &mut p.data {
                    ModulePopoverData::MediaNowPlaying { is_playing, .. }
                    | ModulePopoverData::MediaControls { is_playing, .. }
                    | ModulePopoverData::Visualizer { is_playing } => {
                        *is_playing = !*is_playing;
                    }
                    _ => {}
                },
                _ => {}
            });
        }
        FlyoutAction::MediaNext => spawn_smtc_and_refresh("next", gen),
        FlyoutAction::MediaSeekPct(pct) => {
            let m = crate::media_lyrics_store::get_current_media();
            if m.duration > 0.0 {
                let target_sec = m.duration * (pct as f64 / 100.0);
                queue_media_seek(target_sec);
            }
        }
        FlyoutAction::ToggleWifi => {
            bump_user_mutation_gen();
            let mut prev = false;
            let mut next = false;
            host().update_view(|view| {
                if let FlyoutViewState::QuickSettings(q) = view {
                    prev = q.wifi_enabled;
                    q.wifi_enabled = !q.wifi_enabled;
                    next = q.wifi_enabled;
                }
            });
            tauri::async_runtime::spawn(async move {
                match crate::connectivity::toggle_wifi(next).await {
                    Ok(actual) => {
                        set_status_banner_if_gen(gen, None);
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.wifi_enabled = actual;
                            }
                        });
                        if actual {
                            refresh_wifi_into_host(gen).await;
                        }
                    }
                    Err(e) => {
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.wifi_enabled = prev;
                            }
                        });
                        set_status_banner_if_gen(gen, Some(e));
                    }
                }
            });
        }
        FlyoutAction::ToggleBluetooth => {
            bump_user_mutation_gen();
            let mut prev = false;
            let mut next = false;
            host().update_view(|view| {
                if let FlyoutViewState::QuickSettings(q) = view {
                    prev = q.bluetooth_enabled;
                    q.bluetooth_enabled = !q.bluetooth_enabled;
                    next = q.bluetooth_enabled;
                }
            });
            tauri::async_runtime::spawn(async move {
                match crate::connectivity::toggle_bluetooth(next).await {
                    Ok(actual) => {
                        set_status_banner_if_gen(gen, None);
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.bluetooth_enabled = actual;
                            }
                        });
                        if actual {
                            refresh_bluetooth_into_host(gen).await;
                        }
                    }
                    Err(e) => {
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.bluetooth_enabled = prev;
                            }
                        });
                        set_status_banner_if_gen(gen, Some(e));
                    }
                }
            });
        }
        FlyoutAction::ToggleAirplane => {
            bump_user_mutation_gen();
            let mut prev = false;
            let mut next = false;
            host().update_view(|view| {
                if let FlyoutViewState::QuickSettings(q) = view {
                    prev = q.airplane_mode;
                    q.airplane_mode = !q.airplane_mode;
                    next = q.airplane_mode;
                }
            });
            tauri::async_runtime::spawn(async move {
                match crate::system_quick_state::toggle_airplane_mode(Some(next)).await {
                    Ok(actual) => {
                        set_status_banner_if_gen(gen, None);
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.airplane_mode = actual;
                            }
                        });
                    }
                    Err(e) => {
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.airplane_mode = prev;
                            }
                        });
                        set_status_banner_if_gen(gen, Some(e));
                    }
                }
            });
        }
        FlyoutAction::ToggleBatterySaver => {
            bump_user_mutation_gen();
            let mut prev = false;
            let mut next = false;
            host().update_view(|view| {
                if let FlyoutViewState::QuickSettings(q) = view {
                    prev = q.battery_saver;
                    q.battery_saver = !q.battery_saver;
                    next = q.battery_saver;
                }
            });
            tauri::async_runtime::spawn(async move {
                match crate::system_quick_state::toggle_battery_saver(Some(next)).await {
                    Ok(actual) => {
                        set_status_banner_if_gen(gen, None);
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.battery_saver = actual;
                            }
                        });
                    }
                    Err(e) => {
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.battery_saver = prev;
                            }
                        });
                        set_status_banner_if_gen(gen, Some(e));
                    }
                }
            });
        }
        FlyoutAction::ToggleNightLight => {
            bump_user_mutation_gen();
            let mut prev = false;
            let mut next = false;
            host().update_view(|view| {
                if let FlyoutViewState::QuickSettings(q) = view {
                    prev = q.night_light;
                    q.night_light = !q.night_light;
                    next = q.night_light;
                }
            });
            tauri::async_runtime::spawn(async move {
                match crate::system_quick_state::toggle_night_light(Some(next)).await {
                    Ok(actual) => {
                        set_status_banner_if_gen(gen, None);
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.night_light = actual;
                            }
                        });
                    }
                    Err(e) => {
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.night_light = prev;
                            }
                        });
                        set_status_banner_if_gen(gen, Some(e));
                    }
                }
            });
        }
        FlyoutAction::ToggleHotspot => {
            bump_user_mutation_gen();
            let mut prev = false;
            let mut next = false;
            host().update_view(|view| match view {
                FlyoutViewState::QuickSettings(q) => {
                    prev = q.hotspot_enabled;
                    q.hotspot_enabled = !q.hotspot_enabled;
                    next = q.hotspot_enabled;
                }
                FlyoutViewState::ModulePopover(p) => {
                    if let ModulePopoverData::HotspotVpn {
                        ref mut hotspot_on,
                        ref mut error,
                        ..
                    } = p.data
                    {
                        prev = *hotspot_on;
                        *hotspot_on = !*hotspot_on;
                        next = *hotspot_on;
                        *error = None;
                    }
                }
                _ => {}
            });
            tauri::async_runtime::spawn(async move {
                match crate::connectivity::toggle_hotspot(next).await {
                    Ok(actual) => {
                        set_status_banner_if_gen(gen, None);
                        update_view_if_gen(gen, |view| match view {
                            FlyoutViewState::QuickSettings(q) => q.hotspot_enabled = actual,
                            FlyoutViewState::ModulePopover(p) => {
                                if let ModulePopoverData::HotspotVpn {
                                    ref mut hotspot_on,
                                    ref mut error,
                                    ..
                                } = p.data
                                {
                                    *hotspot_on = actual;
                                    *error = None;
                                }
                            }
                            _ => {}
                        });
                    }
                    Err(e) => {
                        let e_clone = e.clone();
                        update_view_if_gen(gen, |view| match view {
                            FlyoutViewState::QuickSettings(q) => q.hotspot_enabled = prev,
                            FlyoutViewState::ModulePopover(p) => {
                                if let ModulePopoverData::HotspotVpn {
                                    ref mut hotspot_on,
                                    ref mut error,
                                    ..
                                } = p.data
                                {
                                    *hotspot_on = prev;
                                    *error = Some(e_clone);
                                }
                            }
                            _ => {}
                        });
                        set_status_banner_if_gen(gen, Some(e));
                    }
                }
            });
        }
        FlyoutAction::ToggleDnd => {
            bump_user_mutation_gen();
            let next = !crate::windows_dnd::get_windows_dnd();
            let _ = crate::windows_dnd::set_windows_dnd(next);
            host().update_view(|view| match view {
                FlyoutViewState::QuickSettings(q) => q.dnd_enabled = next,
                FlyoutViewState::NotificationsCalendar(nc) => nc.dnd_active = next,
                FlyoutViewState::ModulePopover(p) => {
                    if let ModulePopoverData::FocusMode { ref mut dnd_enabled } = p.data {
                        *dnd_enabled = next;
                    }
                }
                _ => {}
            });
        }
        FlyoutAction::ToggleAccessibility(feat) => {
            bump_user_mutation_gen();
            let feat_c = feat.clone();
            tauri::async_runtime::spawn(async move {
                let _ = crate::accessibility_toggles::toggle_accessibility_feature(feat_c, None).await;
                if let Ok(a11y) = crate::accessibility_toggles::get_accessibility_state().await {
                    update_view_if_gen(gen, |view| {
                        if let FlyoutViewState::QuickSettings(q) = view {
                            q.accessibility = AccessibilityToggles {
                                magnifier: a11y.magnifier,
                                color_filters: a11y.color_filter,
                                narrator: a11y.narrator,
                                mono_audio: a11y.mono_audio,
                                live_captions: a11y.live_captions,
                            };
                        }
                    });
                }
            });
        }
        FlyoutAction::ConnectWifi(ssid) => {
            bump_user_mutation_gen();
            tauri::async_runtime::spawn(async move {
                if let Err(e) = crate::connectivity::connect_wifi(ssid).await {
                    set_status_banner_if_gen(gen, Some(e));
                } else {
                    set_status_banner_if_gen(gen, None);
                }
                refresh_wifi_into_host(gen).await;
            });
        }
        FlyoutAction::ConnectWifiPassword { ssid, password } => {
            bump_user_mutation_gen();
            tauri::async_runtime::spawn(async move {
                if let Err(e) =
                    crate::connectivity::connect_wifi_with_password(ssid, password).await
                {
                    set_status_banner_if_gen(gen, Some(e));
                } else {
                    set_status_banner_if_gen(gen, None);
                }
                refresh_wifi_into_host(gen).await;
            });
        }
        FlyoutAction::RescanWifi => {
            tauri::async_runtime::spawn(refresh_wifi_into_host(gen));
        }
        FlyoutAction::OpenSubmenu(sub) => {
            if sub == "wifi" {
                tauri::async_runtime::spawn(refresh_wifi_into_host(gen));
            } else if sub == "bluetooth" {
                tauri::async_runtime::spawn(refresh_bluetooth_into_host(gen));
            } else if sub == "accessibility" {
                tauri::async_runtime::spawn(async move {
                    if let Ok(a11y) = crate::accessibility_toggles::get_accessibility_state().await {
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.accessibility = AccessibilityToggles {
                                    magnifier: a11y.magnifier,
                                    color_filters: a11y.color_filter,
                                    narrator: a11y.narrator,
                                    mono_audio: a11y.mono_audio,
                                    live_captions: a11y.live_captions,
                                };
                            }
                        });
                    }
                });
            }
        }
        FlyoutAction::BrightnessSet(pct) => {
            bump_user_mutation_gen();
            queue_brightness_write(pct);
        }
        FlyoutAction::VolumeSet(pct) => {
            bump_user_mutation_gen();
            queue_master_volume_write(pct);
        }
        FlyoutAction::ToggleMasterMute => {
            bump_user_mutation_gen();
            let mut next_mute = false;
            host().update_view(|view| match view {
                FlyoutViewState::QuickSettings(q) => {
                    q.volume_muted = !q.volume_muted;
                    next_mute = q.volume_muted;
                }
                FlyoutViewState::SoundMixer(m) => {
                    m.master_muted = !m.master_muted;
                    next_mute = m.master_muted;
                }
                _ => {}
            });
            crate::set_master_mute(next_mute);
        }
        FlyoutAction::SelectAudioEndpoint(id) => {
            let id_c = id.clone();
            let mut prev_default_id: Option<String> = None;
            host().update_view(|view| match view {
                FlyoutViewState::SoundMixer(m) => {
                    prev_default_id = m
                        .endpoints
                        .iter()
                        .find(|ep| ep.is_default)
                        .map(|ep| ep.id.clone());
                    for ep in &mut m.endpoints {
                        ep.is_default = ep.id == id_c;
                    }
                }
                FlyoutViewState::ModulePopover(p) => {
                    if let ModulePopoverData::AudioOutput {
                        endpoints,
                        ref mut error,
                        ..
                    } = &mut p.data
                    {
                        prev_default_id = endpoints
                            .iter()
                            .find(|ep| ep.is_default)
                            .map(|ep| ep.id.clone());
                        for ep in endpoints {
                            ep.is_default = ep.id == id_c;
                        }
                        *error = None;
                    }
                }
                _ => {}
            });
            std::thread::spawn(move || {
                match crate::audio_endpoints::set_default_endpoint(&id) {
                    Ok(_) => set_status_banner_if_gen(gen, None),
                    Err(e) => {
                        let e_clone = e.clone();
                        let prev = prev_default_id.clone();
                        update_view_if_gen(gen, |view| match view {
                            FlyoutViewState::SoundMixer(m) => {
                                if let Some(ref pid) = prev {
                                    for ep in &mut m.endpoints {
                                        ep.is_default = ep.id == *pid;
                                    }
                                }
                            }
                            FlyoutViewState::ModulePopover(p) => {
                                if let ModulePopoverData::AudioOutput {
                                    endpoints,
                                    ref mut error,
                                    ..
                                } = &mut p.data
                                {
                                    if let Some(ref pid) = prev {
                                        for ep in endpoints {
                                            ep.is_default = ep.id == *pid;
                                        }
                                    }
                                    *error = Some(e_clone);
                                }
                            }
                            _ => {}
                        });
                        set_status_banner_if_gen(gen, Some(e));
                    }
                }
            });
        }
        FlyoutAction::OpenSoundSettings(page) => {
            close_native_flyout();
            let p_opt = (!page.is_empty()).then_some(page);
            crate::audio_endpoints::open_sound_settings_page(p_opt.as_deref());
        }
        FlyoutAction::AppVolumeSet(pid, pct) => {
            bump_user_mutation_gen();
            queue_app_volume_write(pid, pct);
        }
        FlyoutAction::ToggleAppMute(pid) => {
            bump_user_mutation_gen();
            let mut next_muted = false;
            host().update_view(|view| match view {
                FlyoutViewState::SoundMixer(m) => {
                    if let Some(s) = m.sessions.iter_mut().find(|s| s.pid == pid) {
                        s.muted = !s.muted;
                        next_muted = s.muted;
                    }
                }
                FlyoutViewState::ModulePopover(p) => {
                    if let ModulePopoverData::AppMixer { sessions, .. } = &mut p.data {
                        if let Some(s) = sessions.iter_mut().find(|s| s.pid == pid) {
                            s.muted = !s.muted;
                            next_muted = s.muted;
                        }
                    }
                }
                _ => {}
            });
            crate::set_app_mute(pid, next_muted, None);
        }
        FlyoutAction::ActivateNotification { app_name, aumid, .. } => {
            close_native_flyout();
            let _ = crate::activate_notification_app(app_name, aumid);
        }
        FlyoutAction::ClearAllNotifications => {
            clear_live_notifications();
        }
        FlyoutAction::DismissNotification(id) => {
            dismiss_live_notification(&id);
            host().update_view(|view| {
                if let FlyoutViewState::NotificationsCalendar(nc) = view {
                    nc.notifications.retain(|n| n.id != id);
                }
            });
        }
        FlyoutAction::AdjustFocusMinutes(delta) => {
            let snap = adjust_focus_minutes(delta);
            host().update_view(|view| {
                if let FlyoutViewState::NotificationsCalendar(nc) = view {
                    nc.focus_minutes = snap.minutes;
                    nc.focus_seconds_left = snap.seconds_left;
                }
            });
        }
        FlyoutAction::ToggleFocusSession => {
            let snap = toggle_focus_session();
            host().update_view(|view| {
                if let FlyoutViewState::NotificationsCalendar(nc) = view {
                    nc.focus_minutes = snap.minutes;
                    nc.focus_seconds_left = snap.seconds_left;
                    nc.focus_running = snap.running;
                    nc.dnd_active = snap.running;
                }
            });
        }
        FlyoutAction::PrevMonth | FlyoutAction::NextMonth | FlyoutAction::JumpToday => {
            let delta = match action {
                FlyoutAction::PrevMonth => Some(-1),
                FlyoutAction::NextMonth => Some(1),
                _ => None,
            };
            let lang = resolve_language();
            host().update_view(|view| {
                if let FlyoutViewState::NotificationsCalendar(nc) = view {
                    nc.month_offset = match delta {
                        Some(d) => nc.month_offset + d,
                        None => 0,
                    };
                    let (_, month_label, cells) = build_live_calendar(nc.month_offset, lang);
                    nc.month_label = month_label;
                    nc.calendar_cells = cells;
                }
            });
        }
        FlyoutAction::RefreshTray => {
            host().update_view(|view| {
                if let FlyoutViewState::Tray(t) = view {
                    t.loading = true;
                }
            });
            hydrate_tray_async(gen);
        }
        FlyoutAction::OpenNativeTrayOverflow => {
            close_native_flyout();
            let app_c = app.clone();
            std::thread::spawn(move || {
                crate::windows_tray_overflow::open_windows_tray_overflow_from_flyout(app_c);
            });
        }
        FlyoutAction::TrayItemClick {
            pid,
            tray_item_id,
            hwnd,
        } => {
            let (name, exe, meta_hwnd) = lookup_tray_item_meta(pid, tray_item_id.as_deref());
            let app_c = app.clone();
            tauri::async_runtime::spawn(async move {
                let _ = crate::windows_tray_overflow::invoke_system_tray_item(
                    app_c,
                    tray_item_id,
                    name,
                    exe,
                    hwnd.or(meta_hwnd),
                )
                .await;
            });
        }
        FlyoutAction::TrayItemContextMenu {
            pid, tray_item_id, ..
        } => {
            let (name, exe, meta_hwnd) = lookup_tray_item_meta(pid, tray_item_id.as_deref());
            let app_c = app.clone();
            tauri::async_runtime::spawn(async move {
                let _ = crate::windows_tray_overflow::open_system_tray_item_menu(
                    app_c,
                    tray_item_id,
                    name,
                    exe,
                    meta_hwnd,
                )
                .await;
            });
        }
        FlyoutAction::TrayItemClose { pid, process_name } => {
            let (_, exe, _) = lookup_tray_item_meta(pid, None);
            tauri::async_runtime::spawn(async move {
                let res =
                    crate::tray_apps::close_tray_background_app(pid, process_name, exe).await;
                if res.closed {
                    set_status_banner_if_gen(gen, None);
                    hydrate_tray_async(gen);
                } else {
                    let msg = res
                        .message
                        .unwrap_or_else(|| "Unable to close background app".into());
                    set_status_banner_if_gen(gen, Some(msg));
                }
            });
        }
        FlyoutAction::SwitchModuleView { module_id, view } => {
            let is_full = view == ModuleViewMode::Full;
            let view_str = if is_full { "full" } else { "compact" };
            update_store(|st| {
                st.module_views
                    .insert(module_id.canonical_id().to_string(), view_str.to_string());
            });
            crate::taskbar_native_bridge::set_module_view_mode(module_id.canonical_id(), is_full);
            let _ = app.emit(
                "gili:module-view-changed",
                serde_json::json!({
                    "moduleId": module_id.canonical_id(),
                    "view": view_str,
                }),
            );
        }
        FlyoutAction::CopyText(text) => {
            let _ = app.clipboard().write_text(text);
        }
        FlyoutAction::OpenNotchTab(tab) => {
            close_native_flyout();
            if !crate::notch_native_bridge::open_tab_by_id(app, &tab) {
                let _ = app.emit("gili:open-notch-tab", tab);
            }
        }
        FlyoutAction::TriggerFileExplorer => {
            close_native_flyout();
            let app_c = app.clone();
            tauri::async_runtime::spawn(async move {
                crate::navbar_window::trigger_file_explorer(app_c, None).await;
            });
        }
        FlyoutAction::TriggerTaskManager => {
            close_native_flyout();
            let app_c = app.clone();
            tauri::async_runtime::spawn(async move {
                crate::navbar_window::trigger_task_manager(app_c, None).await;
            });
        }
        FlyoutAction::TriggerFullscreenScreenshot => {
            close_native_flyout();
            std::thread::spawn(|| {
                std::thread::sleep(std::time::Duration::from_millis(140));
                crate::navbar_window::trigger_fullscreen_screenshot();
            });
        }
        FlyoutAction::TriggerSnippingTool => {
            close_native_flyout();
            crate::system_power_action("screenshot");
        }
        FlyoutAction::PopoverAction { module_id, action } => {
            handle_popover_action(app, gen, module_id, &action);
        }
        _ => {}
    }
}

fn handle_popover_action(app: &AppHandle, gen: u64, module_id: ModulePopoverId, action: &str) {
    let lang = resolve_language();
    match module_id {
        ModulePopoverId::KalenderMini => {
            host().update_view(|view| {
                if let FlyoutViewState::ModulePopover(p) = view {
                    if let ModulePopoverData::MiniCalendar {
                        ref mut month_label,
                        ref mut month_offset,
                        ref mut cells,
                        ..
                    } = p.data
                    {
                        match action {
                            "prev" | "prev_month" => *month_offset -= 1,
                            "next" | "next_month" => *month_offset += 1,
                            "today" => *month_offset = 0,
                            _ => {}
                        }
                        let (_, lbl, c) = build_live_calendar_mon0(*month_offset, lang);
                        *month_label = lbl;
                        *cells = c;
                    }
                }
            });
        }
        ModulePopoverId::Clipboard => {
            if action == "refresh" {
                if let Ok(txt) = crate::read_clipboard_text(app.clone()) {
                    let trimmed = txt.trim().to_string();
                    if !trimmed.is_empty() {
                        update_store(|st| {
                            st.clipboard.retain(|x| x != &trimmed);
                            st.clipboard.insert(0, trimmed.clone());
                            st.clipboard.truncate(20);
                        });
                        let list = with_store(|st| st.clipboard.clone());
                        host().update_view(|view| {
                            if let FlyoutViewState::ModulePopover(p) = view {
                                if let ModulePopoverData::Clipboard { ref mut items } = p.data {
                                    *items = list;
                                }
                            }
                        });
                    }
                }
            } else if action == "clear" {
                update_store(|st| st.clipboard.clear());
            }
        }
        ModulePopoverId::PantauSistem => {
            if action == "clean" || action == "clean_temp" {
                tauri::async_runtime::spawn(async move {
                    let msg = match crate::system_monitor::clear_temp_files().await {
                        Ok(r) => format!("Freed {} ({} files)", r.freed_formatted, r.deleted_count),
                        Err(e) => e,
                    };
                    update_view_if_gen(gen, |view| {
                        if let FlyoutViewState::ModulePopover(p) = view {
                            if let ModulePopoverData::SystemMonitor {
                                ref mut clean_status, ..
                            } = p.data
                            {
                                *clean_status = Some(msg);
                            }
                        }
                    });
                });
            }
        }
        ModulePopoverId::Jaringan => {
            if action == "ping" || action == "test_ping" || action == "speedtest" {
                if PING_RUNNING.swap(true, Ordering::SeqCst) {
                    return;
                }
                update_view_if_gen(gen, |view| {
                    if let FlyoutViewState::ModulePopover(p) = view {
                        if let ModulePopoverData::Network {
                            ref mut testing, ..
                        } = p.data
                        {
                            *testing = true;
                        }
                    }
                });
                std::thread::spawn(move || {
                    let t0 = std::time::Instant::now();
                    let ok = std::net::TcpStream::connect_timeout(
                        &std::net::SocketAddr::from(([1, 1, 1, 1], 443)),
                        std::time::Duration::from_secs(2),
                    )
                    .is_ok();
                    let ms = ok.then(|| t0.elapsed().as_millis().min(9999) as u32);
                    PING_RUNNING.store(false, Ordering::SeqCst);
                    update_view_if_gen(gen, |view| {
                        if let FlyoutViewState::ModulePopover(p) = view {
                            if let ModulePopoverData::Network {
                                ref mut ping_ms,
                                ref mut testing,
                                ..
                            } = p.data
                            {
                                *ping_ms = ms;
                                *testing = false;
                            }
                        }
                    });
                });
            }
        }
        ModulePopoverId::BateraiDaya => {
            if action == "toggle_saver" {
                tauri::async_runtime::spawn(async move {
                    if let Ok(actual) = crate::system_quick_state::toggle_battery_saver(None).await {
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::ModulePopover(p) = view {
                                if let ModulePopoverData::BatteryPower { ref mut saver, .. } =
                                    p.data
                                {
                                    *saver = actual;
                                }
                            }
                        });
                    }
                });
            }
        }
        ModulePopoverId::Penyimpanan => {
            if action == "refresh" {
                let drives: Vec<StorageDriveEntry> = crate::system_hardware::get_storage_drives()
                    .into_iter()
                    .map(|d| StorageDriveEntry {
                        letter: d.letter,
                        free_gb: d.free_gb,
                        total_gb: d.total_gb,
                        used_pct: d.used_pct,
                    })
                    .collect();
                host().update_view(|view| {
                    if let FlyoutViewState::ModulePopover(p) = view {
                        if let ModulePopoverData::Storage { drives: ref mut list } = p.data {
                            *list = drives;
                        }
                    }
                });
            } else if let Some(letter) = action.strip_prefix("open:") {
                close_native_flyout();
                let target = format!("{letter}\\");
                let app_c = app.clone();
                tauri::async_runtime::spawn(async move {
                    let _ = crate::navbar_window::launch_target(app_c, target, None).await;
                });
            }
        }
        ModulePopoverId::DesktopVirtual => {
            if let Some(idx_s) = action
                .strip_prefix("switch:")
                .or_else(|| action.strip_prefix("goto:"))
            {
                if let Ok(idx) = idx_s.parse::<usize>() {
                    tauri::async_runtime::spawn(async move {
                        let vd = crate::system_hardware::switch_to_virtual_desktop(idx).await;
                        update_view_if_gen(gen, |view| {
                            if let FlyoutViewState::ModulePopover(p) = view {
                                if let ModulePopoverData::VirtualDesktop {
                                    ref mut current,
                                    ref mut names,
                                } = p.data
                                {
                                    *current = vd.current;
                                    *names = vd.names;
                                }
                            }
                        });
                    });
                }
            } else if action == "task_view" {
                close_native_flyout();
                crate::navbar_window::switch_virtual_desktop("task_view".to_string());
            } else if matches!(action, "prev" | "next" | "new") {
                crate::navbar_window::switch_virtual_desktop(action.to_string());
                std::thread::spawn(move || {
                    std::thread::sleep(std::time::Duration::from_millis(80));
                    let vd = crate::system_hardware::get_virtual_desktop_state();
                    update_view_if_gen(gen, |view| {
                        if let FlyoutViewState::ModulePopover(p) = view {
                            if let ModulePopoverData::VirtualDesktop {
                                ref mut current,
                                ref mut names,
                            } = p.data
                            {
                                *current = vd.current;
                                *names = vd.names;
                            }
                        }
                    });
                });
            }
        }
        ModulePopoverId::Pomodoro => {
            let rt = apply_pomodoro_action(action);
            update_view_if_gen(gen, |view| {
                if let FlyoutViewState::ModulePopover(p) = view {
                    if let ModulePopoverData::Pomodoro {
                        ref mut is_break,
                        ref mut running,
                        ref mut remaining_sec,
                        ..
                    } = p.data
                    {
                        *is_break = rt.is_break;
                        *running = rt.running;
                        *remaining_sec = rt.remaining_sec;
                    }
                }
            });
        }
        ModulePopoverId::IstirahatMata => {
            let rt = apply_eye_rest_action(action);
            update_view_if_gen(gen, |view| {
                if let FlyoutViewState::ModulePopover(p) = view {
                    if let ModulePopoverData::EyeRest {
                        ref mut in_break,
                        ref mut running,
                        ref mut remaining_sec,
                        ..
                    } = p.data
                    {
                        *in_break = rt.in_break;
                        *running = rt.running;
                        *remaining_sec = rt.remaining_sec;
                    }
                }
            });
        }
        ModulePopoverId::DropZoneMini => {
            if action == "pick" {
                let app_c = app.clone();
                tauri::async_runtime::spawn(async move {
                    if let Ok(paths) = crate::pick_files_dialog(None, Some(true)).await {
                        if !paths.is_empty() {
                            crate::notch_native_bridge::add_shelf_files(&app_c, paths.clone());
                            update_store(|st| {
                                for path in paths {
                                    if !st.drop_files.iter().any(|p| p.eq_ignore_ascii_case(&path)) {
                                        st.drop_files.push(path);
                                    }
                                }
                                st.drop_files.truncate(12);
                            });
                            let latest = with_store(|st| st.drop_files.clone());
                            update_view_if_gen(gen, |view| {
                                if let FlyoutViewState::ModulePopover(p) = view {
                                    if let ModulePopoverData::DropZone { ref mut files } = p.data {
                                        *files = latest;
                                    }
                                }
                            });
                        }
                    }
                });
            } else if action == "clear" {
                update_store(|st| st.drop_files.clear());
                crate::notch_native_bridge::clear_shelf_files(app);
                update_view_if_gen(gen, |view| {
                    if let FlyoutViewState::ModulePopover(p) = view {
                        if let ModulePopoverData::DropZone { ref mut files } = p.data {
                            files.clear();
                        }
                    }
                });
            } else if let Some(idx) = action
                .strip_prefix("del:")
                .and_then(|s| s.parse::<usize>().ok())
            {
                let mut removed_path: Option<String> = None;
                update_store(|st| {
                    if idx < st.drop_files.len() {
                        removed_path = Some(st.drop_files.remove(idx));
                    }
                });
                if let Some(ref removed) = removed_path {
                    crate::notch_native_bridge::remove_shelf_file_by_path(app, removed);
                }
                let latest = with_store(|st| st.drop_files.clone());
                update_view_if_gen(gen, |view| {
                    if let FlyoutViewState::ModulePopover(p) = view {
                        if let ModulePopoverData::DropZone { ref mut files } = p.data {
                            *files = latest;
                        }
                    }
                });
            }
        }
        ModulePopoverId::JadwalKelas => {
            host().update_view(|view| {
                if let FlyoutViewState::ModulePopover(p) = view {
                    if let ModulePopoverData::ClassSchedule {
                        ref items,
                        ref mut next_idx,
                        ..
                    } = p.data
                    {
                        let refs: Vec<&str> = items.iter().map(|c| c.time.as_str()).collect();
                        *next_idx = compute_next_time_index(&refs);
                    }
                }
            });
            persist_snapshot_to_store();
        }
        ModulePopoverId::Cuaca => {
            if action == "save_city" {
                let req_city = host().snapshot_view().and_then(|v| match v {
                    FlyoutViewState::ModulePopover(p) => match p.data {
                        ModulePopoverData::Weather { city, .. } => Some(city),
                        _ => None,
                    },
                    _ => None,
                });
                if let Some(city) = req_city {
                    spawn_weather_refresh(gen, city, lang);
                }
            }
        }
        ModulePopoverId::KualitasUdara => {
            if action == "search_city" || action.starts_with("city:") {
                let req_city = host().snapshot_view().and_then(|v| match v {
                    FlyoutViewState::ModulePopover(p) => match p.data {
                        ModulePopoverData::AirQuality { city, .. } => Some(city),
                        _ => None,
                    },
                    _ => None,
                });
                if let Some(city) = req_city {
                    spawn_aqi_refresh(gen, city, lang);
                }
            }
        }
        ModulePopoverId::WaktuSholat => {
            if action == "refresh_city" {
                let req_city = host().snapshot_view().and_then(|v| match v {
                    FlyoutViewState::ModulePopover(p) => match p.data {
                        ModulePopoverData::PrayerTimes { location, .. } => Some(location),
                        _ => None,
                    },
                    _ => None,
                });
                if let Some(city) = req_city {
                    spawn_prayer_refresh(gen, city, lang);
                }
            }
        }
        ModulePopoverId::SuaraAmbient => {
            if let Some(FlyoutViewState::ModulePopover(pop)) = host().snapshot_view() {
                if let ModulePopoverData::AmbientSound {
                    active_preset,
                    playing,
                    volume_pct,
                } = pop.data
                {
                    const PRESETS: [&str; 4] = ["rain", "cafe", "waves", "fire"];
                    set_ambient_playing(playing);
                    let _ = app.emit(
                        "gili:ambient-control",
                        serde_json::json!({
                            "preset": PRESETS[active_preset.min(3)],
                            "playing": playing,
                            "volume": volume_pct as f32 / 100.0,
                        }),
                    );
                    update_store_async(|st| {
                        st.ambient_preset = active_preset;
                        st.ambient_playing = false;
                        st.ambient_volume_pct = volume_pct;
                    });
                }
            }
        }
        ModulePopoverId::PeluncurCepat => {
            if action == "clear_history" {
                update_store(|st| st.launcher_history.clear());
                return;
            }
            let cmd = if let Some(c) = action.strip_prefix("launch:") {
                Some(c.to_string())
            } else if action == "launch_input" {
                host().snapshot_view().and_then(|v| match v {
                    FlyoutViewState::ModulePopover(p) => match p.data {
                        ModulePopoverData::QuickLauncher { input, .. }
                            if !input.trim().is_empty() =>
                        {
                            Some(input.trim().to_string())
                        }
                        _ => None,
                    },
                    _ => None,
                })
            } else {
                None
            };
            if let Some(target_cmd) = cmd {
                update_store(|st| {
                    st.launcher_history.retain(|h| h != &target_cmd);
                    st.launcher_history.insert(0, target_cmd.clone());
                    st.launcher_history.truncate(8);
                });
                close_native_flyout();
                let app_c = app.clone();
                tauri::async_runtime::spawn(async move {
                    let _ = crate::navbar_window::launch_target(app_c, target_cmd, None).await;
                });
            }
        }
        ModulePopoverId::JamDunia => {
            host().update_view(|view| {
                if let FlyoutViewState::ModulePopover(p) = view {
                    if let ModulePopoverData::WorldClock {
                        clock_24h,
                        ref mut times,
                        ..
                    } = p.data
                    {
                        *times = compute_world_clock_times(clock_24h);
                    }
                }
            });
            persist_snapshot_to_store();
        }
        ModulePopoverId::HitungMundur => {
            let preset_days = action
                .strip_prefix("preset:")
                .and_then(|s| s.parse::<i32>().ok());
            host().update_view(|view| {
                if let FlyoutViewState::ModulePopover(p) = view {
                    if let ModulePopoverData::Countdown {
                        ref mut target_date,
                        ref mut days_diff,
                        ref mut formatted_target,
                        ..
                    } = p.data
                    {
                        if let Some(days) = preset_days {
                            *target_date = add_days_from_today(days);
                        }
                        let (d, fmt) = compute_countdown_days(target_date);
                        *days_diff = d;
                        *formatted_target = fmt;
                    }
                }
            });
            persist_snapshot_to_store();
        }
        _ => {
            persist_snapshot_to_store();
        }
    }
}

fn is_persisted_popover(data: &ModulePopoverData) -> bool {
    matches!(
        data,
        ModulePopoverData::Events { .. }
            | ModulePopoverData::Todo { .. }
            | ModulePopoverData::QuickNote { .. }
            | ModulePopoverData::ClassSchedule { .. }
            | ModulePopoverData::Countdown { .. }
            | ModulePopoverData::HabitStreak { .. }
            | ModulePopoverData::ScreenTime { .. }
            | ModulePopoverData::TextSnippet { .. }
            | ModulePopoverData::AmbientSound { .. }
            | ModulePopoverData::WorldClock { .. }
            | ModulePopoverData::WaterTracker { .. }
            | ModulePopoverData::DailyQuote { .. }
            | ModulePopoverData::MoodCheckin { .. }
    )
}

fn apply_snapshot_to_state(
    st: &mut crate::flyouts_native_bridge::store::PersistedPopoversState,
    data: &ModulePopoverData,
    today: String,
) {
    match data {
        ModulePopoverData::Events { items, .. } => {
            st.events = items
                .iter()
                .map(|e| SavedEvent {
                    id: e.id.clone(),
                    title: e.title.clone(),
                    time: e.time.clone(),
                })
                .collect();
        }
        ModulePopoverData::Todo { items, .. } => {
            st.todos = items
                .iter()
                .map(|t| SavedTodo {
                    id: t.id.clone(),
                    text: t.text.clone(),
                    completed: t.completed,
                })
                .collect();
        }
        ModulePopoverData::QuickNote { items, .. } => {
            st.notes = items
                .iter()
                .map(|n| SavedNote {
                    id: n.id.clone(),
                    text: n.text.clone(),
                })
                .collect();
        }
        ModulePopoverData::ClassSchedule { items, .. } => {
            st.classes = items
                .iter()
                .map(|c| SavedClass {
                    id: c.id.clone(),
                    subject: c.subject.clone(),
                    room: c.room.clone(),
                    time: c.time.clone(),
                })
                .collect();
        }
        ModulePopoverData::Countdown {
            title, target_date, ..
        } => {
            st.countdown_title = title.clone();
            st.countdown_target = target_date.clone();
        }
        ModulePopoverData::HabitStreak {
            title,
            count,
            checked_today,
        } => {
            st.habit_title = title.clone();
            st.habit_count = *count;
            if *checked_today {
                st.habit_checked_date = today;
            } else if *count == 0 {
                st.habit_checked_date.clear();
            } else if st.habit_checked_date == today {
                st.habit_checked_date = add_days_from_today(-1);
            }
        }
        ModulePopoverData::ScreenTime {
            date_key,
            offset_seconds,
            ..
        } => {
            st.screen_time_offset_date = date_key.clone();
            st.screen_time_offset_secs = *offset_seconds;
        }
        ModulePopoverData::TextSnippet { items, .. } => {
            st.snippets = items
                .iter()
                .map(|s| SavedSnippet {
                    id: s.id.clone(),
                    code: s.code.clone(),
                    text: s.text.clone(),
                })
                .collect();
        }
        ModulePopoverData::AmbientSound {
            active_preset,
            volume_pct,
            ..
        } => {
            st.ambient_preset = *active_preset;
            st.ambient_volume_pct = *volume_pct;
        }
        ModulePopoverData::WorldClock { pair_idx, .. } => {
            st.world_clock_pair = *pair_idx;
        }
        ModulePopoverData::WaterTracker {
            intake_ml,
            target_ml,
        } => {
            st.water_intake_ml = *intake_ml;
            st.water_target_ml = *target_ml;
            st.water_date = today;
        }
        ModulePopoverData::DailyQuote { quote_idx } => {
            st.daily_quote_idx = *quote_idx;
        }
        ModulePopoverData::MoodCheckin { selected_mood } => {
            st.mood_selected = *selected_mood;
            st.mood_date = today;
        }
        _ => {}
    }
}

pub(crate) fn persist_snapshot_to_store() {
    let Some(FlyoutViewState::ModulePopover(pop)) = host().snapshot_view() else {
        return;
    };
    if !is_persisted_popover(&pop.data) {
        return;
    }
    let today = today_date_key();
    update_store(|st| apply_snapshot_to_state(st, &pop.data, today));
}

pub(crate) fn persist_view_snapshot_async(snap: Option<FlyoutViewState>) {
    let Some(FlyoutViewState::ModulePopover(pop)) = snap else {
        return;
    };
    // On dismiss/switch only flush free-typed text fields (Countdown & HabitStreak title)
    // so date-stamped daily counters (Water/Mood/Habit check-in) never carry over past midnight.
    match pop.data {
        ModulePopoverData::Countdown {
            title, target_date, ..
        } => {
            update_store_async(move |st| {
                st.countdown_title = title;
                st.countdown_target = target_date;
            });
        }
        ModulePopoverData::HabitStreak { title, .. } => {
            update_store_async(move |st| {
                st.habit_title = title;
            });
        }
        _ => {}
    }
}

fn spawn_smtc(act: &'static str) {
    tauri::async_runtime::spawn(async move {
        let _ = crate::smtc_action(act.to_string()).await;
    });
}

fn spawn_smtc_and_refresh(act: &'static str, gen: u64) {
    tauri::async_runtime::spawn(async move {
        let _ = crate::smtc_action(act.to_string()).await;
        let _ = tauri::async_runtime::spawn_blocking(|| {
            std::thread::sleep(std::time::Duration::from_millis(260));
        })
        .await;
        let m = crate::media_lyrics_store::get_current_media();
        let art = m.thumbnail.as_deref().and_then(decode_icon_cached);
        let qs_media = build_qs_media_snapshot();
        update_view_if_gen(gen, |view| match view {
            FlyoutViewState::QuickSettings(q) => {
                q.media = qs_media;
            }
            FlyoutViewState::ModulePopover(p) => match &mut p.data {
                ModulePopoverData::MediaNowPlaying {
                    title,
                    artist,
                    source,
                    is_playing,
                    position_sec,
                    duration_sec,
                    artwork,
                } => {
                    *title = m.title;
                    *artist = m.artist;
                    *source = m.web_source.or(m.app_id).unwrap_or_default();
                    *is_playing = m.is_playing;
                    *position_sec = m.position;
                    *duration_sec = m.duration;
                    *artwork = art;
                }
                ModulePopoverData::MediaControls {
                    title,
                    artist,
                    is_playing,
                    artwork,
                } => {
                    *title = m.title;
                    *artist = m.artist;
                    *is_playing = m.is_playing;
                    *artwork = art;
                }
                ModulePopoverData::Visualizer { is_playing } => {
                    *is_playing = m.is_playing;
                }
                _ => {}
            },
            _ => {}
        });
    });
}

async fn refresh_wifi_into_host(gen: u64) {
    if let Ok(wifi) = crate::connectivity::get_wifi_status().await {
        let nets: Vec<WifiNetworkItem> = wifi
            .networks
            .into_iter()
            .map(|n| WifiNetworkItem {
                ssid: n.ssid,
                signal_pct: n.signal.min(100) as u8,
                secured: n.is_secure,
                is_saved: n.is_saved,
                connected: n.is_connected,
            })
            .collect();
        update_view_if_gen(gen, |view| {
            if let FlyoutViewState::QuickSettings(q) = view {
                q.wifi_enabled = wifi.enabled;
                q.wifi_ssid = wifi.connected_ssid;
                q.wifi_networks = nets;
            }
        });
    }
}

async fn refresh_bluetooth_into_host(gen: u64) {
    if let Ok(bt) = crate::connectivity::get_bluetooth_status().await {
        let devs: Vec<BluetoothDeviceItem> = bt
            .devices
            .into_iter()
            .map(|d| BluetoothDeviceItem {
                name: d.name,
                connected: d.is_connected,
                battery_pct: d.battery,
            })
            .collect();
        update_view_if_gen(gen, |view| {
            if let FlyoutViewState::QuickSettings(q) = view {
                q.bluetooth_enabled = bt.enabled;
                q.bluetooth_device = bt.connected_name;
                q.bt_devices = devs;
            }
        });
    }
}

fn lookup_tray_item_meta(pid: u32, tray_item_id: Option<&str>) -> (String, Option<String>, Option<isize>) {
    if let Some(FlyoutViewState::Tray(t)) = host().snapshot_view() {
        let found = tray_item_id
            .and_then(|tid| t.apps.iter().find(|a| a.tray_item_id.as_deref() == Some(tid)))
            .or_else(|| (pid != 0).then(|| t.apps.iter().find(|a| a.pid == pid)).flatten());
        if let Some(item) = found {
            return (item.name.clone(), item.exe_path.clone(), item.hwnd);
        }
    }
    (String::new(), None, None)
}
