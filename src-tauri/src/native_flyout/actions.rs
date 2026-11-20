use std::future::Future;

use windows::Win32::Foundation::HWND;
use windows::Win32::UI::WindowsAndMessaging::{IsIconic, SetForegroundWindow, ShowWindow, SW_RESTORE};

use crate::audio_endpoints::set_default_endpoint;
use crate::connectivity::{toggle_bluetooth, toggle_hotspot, toggle_wifi};
use crate::native_notch::actions::{
    dispatch_smtc_command, set_display_brightness, set_master_volume_scalar, toggle_master_mute,
};
use crate::native_notch::audio_sessions::{set_session_volume, toggle_session_mute};
use crate::native_notch::desktop_actions::{open_or_reveal_file, run_power_action};
use crate::system_quick_state::{
    open_windows_uri, toggle_airplane_mode, toggle_battery_saver, toggle_night_light,
};
use crate::tray_apps::close_tray_background_app;
use crate::widget_state::mutations::{clear_notifications, mark_all_notifications_read};
use crate::windows_dnd::{get_windows_dnd, set_windows_dnd};
use crate::windows_pinned_apps::launch_pinned_app;
use crate::windows_tray_overflow::{invoke_system_tray_item, toggle_native_system_tray_overflow};

use super::cache::{get_flyout_data, request_refresh_for_target, update_flyout_data, FlyoutDataSnapshot};
use super::ui::{FlyoutHitAction, FlyoutUiState};

fn spawn_qs_toggle<F, T, E>(next: bool, set_cache: fn(&mut FlyoutDataSnapshot, bool), fut: F)
where
    F: Future<Output = Result<T, E>> + Send + 'static,
{
    update_flyout_data(|d| set_cache(d, next));
    std::thread::spawn(move || {
        let _ = tauri::async_runtime::block_on(fut);
        request_refresh_for_target("quicksettings");
    });
}

pub fn apply_slider_ratio(action: &FlyoutHitAction, ratio: f32) {
    let r = ratio.clamp(0.0, 1.0);
    match action {
        FlyoutHitAction::SetVolume(_) => {
            update_flyout_data(|d| { d.volume = r; if r > 0.0 { d.muted = false; } });
            set_master_volume_scalar(r);
        }
        FlyoutHitAction::SetBrightness(_) => {
            let lvl = (r * 100.0).round() as u8;
            update_flyout_data(|d| d.brightness = lvl);
            set_display_brightness(lvl);
        }
        FlyoutHitAction::AppVolume { pid, name, .. } => {
            let p = *pid;
            update_flyout_data(|d| {
                for s in &mut d.audio_sessions {
                    if s.pid == p { s.volume = r; if r > 0.0 { s.muted = false; } }
                }
            });
            set_session_volume(p, name, r);
        }
        _ => {}
    }
}

pub fn execute_hit_action(state: &mut FlyoutUiState, action: &FlyoutHitAction) {
    if !matches!(action, FlyoutHitAction::PowerAction("restart")) { state.confirm_power = None; }
    match action {
        FlyoutHitAction::SwitchTarget(target) => {
            state.search_focused = *target == "search";
            if *target != "search" { state.search_query.clear(); }
            super::switch_target_internal(target);
        }
        FlyoutHitAction::CloseFlyout => super::close_native_flyout(),
        FlyoutHitAction::LaunchApp { lnk_path, target_path, arguments } => {
            let (l, t, a) = (lnk_path.clone(), target_path.clone(), arguments.clone());
            std::thread::spawn(move || { let _ = tauri::async_runtime::block_on(launch_pinned_app(l, t, a)); });
            super::close_native_flyout();
        }
        FlyoutHitAction::LaunchFile(path) => {
            let p = path.clone();
            std::thread::spawn(move || open_or_reveal_file(&p));
            super::close_native_flyout();
        }
        FlyoutHitAction::OpenGiliSettings => {
            super::close_native_flyout();
            crate::native_settings::open_native_settings(None);
        }
        FlyoutHitAction::OpenWinSettings(uri) => {
            let u = (*uri).to_string();
            std::thread::spawn(move || open_windows_uri(&u));
            super::close_native_flyout();
        }
        FlyoutHitAction::PowerAction(act) => {
            if *act == "restart" && state.confirm_power != Some("restart") {
                state.confirm_power = Some("restart");
                return;
            }
            state.confirm_power = None;
            let a = (*act).to_string();
            std::thread::spawn(move || run_power_action(&a));
            super::close_native_flyout();
        }
        FlyoutHitAction::FocusSearch => state.search_focused = true,
        FlyoutHitAction::ClearSearch => { state.search_query.clear(); state.search_focused = true; }
        FlyoutHitAction::ToggleWifi => {
            let next = !get_flyout_data().wifi_on;
            spawn_qs_toggle(next, |d, v| d.wifi_on = v, toggle_wifi(next));
        }
        FlyoutHitAction::ToggleBluetooth => {
            let next = !get_flyout_data().bt_on;
            spawn_qs_toggle(next, |d, v| d.bt_on = v, toggle_bluetooth(next));
        }
        FlyoutHitAction::ToggleAirplane => {
            let next = !get_flyout_data().airplane_on;
            spawn_qs_toggle(next, |d, v| d.airplane_on = v, toggle_airplane_mode(Some(next)));
        }
        FlyoutHitAction::ToggleSaver => {
            let next = !get_flyout_data().battery_saver;
            spawn_qs_toggle(next, |d, v| d.battery_saver = v, toggle_battery_saver(Some(next)));
        }
        FlyoutHitAction::ToggleNightLight => {
            let next = !get_flyout_data().night_light;
            spawn_qs_toggle(next, |d, v| d.night_light = v, toggle_night_light(Some(next)));
        }
        FlyoutHitAction::ToggleHotspot => {
            let next = !get_flyout_data().hotspot_on;
            spawn_qs_toggle(next, |d, v| d.hotspot_on = v, toggle_hotspot(next));
        }
        FlyoutHitAction::SetVolume(v) | FlyoutHitAction::SetBrightness(v) => apply_slider_ratio(action, *v),
        FlyoutHitAction::ToggleMute => { update_flyout_data(|d| d.muted = !d.muted); toggle_master_mute(); }
        FlyoutHitAction::MediaAction(cmd) => dispatch_smtc_command(cmd),
        FlyoutHitAction::SelectAudioEndpoint(id) => {
            let id_owned = id.clone();
            update_flyout_data(|d| for ep in &mut d.endpoints { ep.is_default = ep.id == id_owned; });
            std::thread::spawn(move || { let _ = set_default_endpoint(&id_owned); });
        }
        FlyoutHitAction::AppVolume { volume, .. } => apply_slider_ratio(action, *volume),
        FlyoutHitAction::AppMute { pid, name } => {
            let p = *pid;
            update_flyout_data(|d| for s in &mut d.audio_sessions { if s.pid == p { s.muted = !s.muted; } });
            toggle_session_mute(p, name);
        }
        FlyoutHitAction::CalendarPrevMonth => state.month_offset -= 1,
        FlyoutHitAction::CalendarNextMonth => state.month_offset += 1,
        FlyoutHitAction::CalendarToday => state.month_offset = 0,
        FlyoutHitAction::ToggleDnd => {
            let next = !get_windows_dnd();
            let _ = set_windows_dnd(next);
            update_flyout_data(|d| d.dnd_on = next);
        }
        FlyoutHitAction::NotifMarkRead => { mark_all_notifications_read(); }
        FlyoutHitAction::NotifClear => { clear_notifications(); }
        FlyoutHitAction::TrayRefresh => request_refresh_for_target("tray"),
        FlyoutHitAction::TrayOpenWindows => {
            super::close_native_flyout();
            toggle_native_system_tray_overflow(None, 1.0, Some("bottom".into()));
        }
        FlyoutHitAction::TrayActivate { is_system_tray, tray_item_id, name, exe_path, hwnd } => {
            if *is_system_tray {
                let (tid, nm, ex, hw) = (tray_item_id.clone(), name.clone(), exe_path.clone(), *hwnd);
                if let Some(app) = super::get_app_handle() {
                    std::thread::spawn(move || { let _ = tauri::async_runtime::block_on(invoke_system_tray_item(app, tid, nm, Some(ex), hw)); });
                }
            } else if let Some(h) = hwnd {
                let w = HWND(*h as *mut _);
                unsafe { if IsIconic(w).as_bool() { let _ = ShowWindow(w, SW_RESTORE); } let _ = SetForegroundWindow(w); }
            } else if !exe_path.is_empty() {
                let p = exe_path.clone();
                std::thread::spawn(move || open_or_reveal_file(&p));
            }
            super::close_native_flyout();
        }
        FlyoutHitAction::TrayClose { pid, process_name, exe_path } => {
            let (p, pn, ep) = (*pid, process_name.clone(), exe_path.clone());
            std::thread::spawn(move || {
                if tauri::async_runtime::block_on(close_tray_background_app(p, pn.clone(), Some(ep))).closed {
                    update_flyout_data(|d| d.tray_apps.retain(|a| !(a.pid == p && a.process_name.eq_ignore_ascii_case(&pn))));
                    super::notify_flyout_state_changed();
                }
            });
        }
    }
    super::notify_flyout_state_changed();
}
