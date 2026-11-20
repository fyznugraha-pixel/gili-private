use windows::Win32::Foundation::HWND;

use crate::widget_state::get_widget_state_snapshot;
use crate::widget_state::mutations::{
    clear_clipboard, clear_notifications, clear_shelf_files, cycle_note_color,
    delete_clipboard_item, delete_note, delete_todo, log_water_delta,
    mark_all_notifications_read, pomodoro_control, remove_shelf_file, toggle_pin_clipboard,
    toggle_prayer_completed, toggle_todo, upsert_note,
};

use super::actions::{
    dispatch_smtc_command, dispatch_smtc_seek_ratio, set_display_brightness,
    set_master_volume_scalar, toggle_master_mute, toggle_quick_setting,
};
use super::audio_sessions::{set_session_volume, toggle_session_mute};
use super::desktop_actions::{copy_text_to_clipboard, open_or_reveal_file, pick_files_sync, run_power_action};
use super::dnd::add_paths_to_shelf;
use super::expanded::HitAction;
use super::interaction::NotchUiState;
use super::text_input::{clear_input_focus, focus_input, submit_current_input};

pub fn apply_slider_ratio(action: &HitAction, ratio: f32) {
    let r = ratio.clamp(0.0, 1.0);
    match action {
        HitAction::SeekRatio(_) => dispatch_smtc_seek_ratio(r),
        HitAction::SetVolume(_) => set_master_volume_scalar(r),
        HitAction::SetBrightness(_) => set_display_brightness((r * 100.0).round() as u8),
        HitAction::AppVolume { pid, name, .. } => set_session_volume(*pid, name, r),
        _ => {}
    }
}

pub fn execute_hit_action(hwnd: HWND, state: &mut NotchUiState, action: &HitAction) {
    if !matches!(action, HitAction::FocusInput(_) | HitAction::SubmitInput(_)) {
        clear_input_focus(hwnd, state);
    }

    match action {
        HitAction::SwitchTab(tab) => {
            if tab == "settings" {
                run_power_tab_or_settings("gili_settings");
            } else {
                super::set_native_notch_tab(tab);
            }
        }
        HitAction::CloseExpanded => super::collapse_native_notch(),
        HitAction::MediaAction(cmd) => dispatch_smtc_command(cmd),
        HitAction::SeekRatio(r) => dispatch_smtc_seek_ratio(*r),
        HitAction::ShareLyrics => {
            super::collapse_native_notch();
            if let Some(app) = super::get_app_handle() {
                let media = crate::media_lyrics_store::get_current_media();
                let lyrics = crate::media_lyrics_store::get_current_lyrics();
                let payload = serde_json::json!({
                    "title": media.title,
                    "artist": media.artist,
                    "album": media.album,
                    "thumbnail": media.thumbnail,
                    "lines": lyrics.map(|l| l.lines).unwrap_or_default(),
                });
                tauri::async_runtime::spawn(async move {
                    crate::lyrics_share::open_lyrics_share_window(app, payload).await;
                });
            }
        }
        HitAction::SetVolume(v) => set_master_volume_scalar(*v),
        HitAction::ToggleMute => toggle_master_mute(),
        HitAction::SetBrightness(b) => set_display_brightness((*b * 100.0).round() as u8),
        HitAction::PowerAction(act) => run_power_tab_or_settings(act),
        HitAction::PomoAction(act) => { pomodoro_control(act); }
        HitAction::ToggleTodo(id) => { toggle_todo(id); }
        HitAction::DeleteTodo(id) => { delete_todo(id); }
        HitAction::FocusInput(target) => focus_input(hwnd, state, *target),
        HitAction::SubmitInput(target) => {
            if state.focused_input != Some(*target) {
                state.focused_input = Some(*target);
            }
            submit_current_input(hwnd, state);
        }
        HitAction::WaterDelta(delta) => { log_water_delta(*delta); }
        HitAction::PrayerToggle(id) => { toggle_prayer_completed(id); }
        HitAction::NoteNew => {
            let snap = upsert_note(None, "Catatan Baru", "", Some("blue"));
            state.selected_note_id = snap.notes.first().map(|n| n.id.clone());
        }
        HitAction::NoteSelect(id) => { state.selected_note_id = Some(id.clone()); }
        HitAction::NoteDelete(id) => {
            delete_note(id);
            if state.selected_note_id.as_deref() == Some(id.as_str()) {
                state.selected_note_id = None;
            }
        }
        HitAction::NoteCycleColor(id) => { cycle_note_color(id); }
        HitAction::NoteCopy(id) => {
            if let Some(n) = get_widget_state_snapshot().notes.into_iter().find(|n| n.id == *id) {
                let text = if n.content.is_empty() { n.title } else { format!("{}\n{}", n.title, n.content) };
                copy_text_to_clipboard(&text);
            }
        }
        HitAction::ShelfPickFiles => {
            std::thread::spawn(|| {
                let paths = pick_files_sync();
                if add_paths_to_shelf(paths) {
                    super::notify_native_notch_state_changed();
                }
            });
        }
        HitAction::ShelfOpenFile(path) => {
            let p = path.clone();
            std::thread::spawn(move || open_or_reveal_file(&p));
        }
        HitAction::ShelfRemoveFile(id) => { remove_shelf_file(id); }
        HitAction::ShelfClearAll => { clear_shelf_files(); }
        HitAction::ShelfStartSend => {
            if let Some(app) = super::get_app_handle() {
                let paths: Vec<String> = get_widget_state_snapshot().shelf_files.into_iter().map(|f| f.path).collect();
                if !paths.is_empty() {
                    let _ = crate::shelf_server::start_shelf_send(app, paths);
                }
            }
        }
        HitAction::ShelfStartReceive => {
            if let Some(app) = super::get_app_handle() {
                let _ = crate::shelf_server::start_shelf_receive(app);
            }
        }
        HitAction::ShelfStopTransfer => { let _ = crate::shelf_server::stop_shelf_transfer(); }
        HitAction::ShelfCopyUrl => {
            if let Ok(Some(info)) = crate::shelf_server::get_shelf_transfer_status() {
                copy_text_to_clipboard(&info.url);
            }
        }
        HitAction::ClipCopy(id) => {
            if let Some(item) = get_widget_state_snapshot().clipboard.into_iter().find(|c| c.id == *id) {
                copy_text_to_clipboard(&item.text);
            }
        }
        HitAction::ClipPin(id) => { toggle_pin_clipboard(id); }
        HitAction::ClipDelete(id) => { delete_clipboard_item(id); }
        HitAction::ClipClearAll => { clear_clipboard(); }
        HitAction::AppVolume { pid, name, volume } => set_session_volume(*pid, name, *volume),
        HitAction::AppMute { pid, name } => toggle_session_mute(*pid, name),
        HitAction::NotifMarkAllRead => { mark_all_notifications_read(); }
        HitAction::NotifClearAll => { clear_notifications(); }
        HitAction::AiSend => {
            let txt = state.input_buffer.trim().to_string();
            if !txt.is_empty() {
                state.input_buffer.clear();
                crate::native_ai::send_prompt(&txt, super::notify_native_notch_state_changed);
            }
        }
        HitAction::AiCycleModel => { crate::native_ai::cycle_model(); }
        HitAction::AiClear => { crate::native_ai::clear_conversation(); }
    }
    super::notify_native_notch_state_changed();
}

fn run_power_tab_or_settings(act: &str) {
    match act {
        "gili_settings" => {
            super::collapse_native_notch();
            if let Some(app) = super::get_app_handle() {
                use tauri::Emitter;
                let _ = app.emit("open-settings-request", "appearance");
            }
        }
        "miniplayer" => {
            super::collapse_native_notch();
            if let Some(app) = super::get_app_handle() {
                let _ = crate::miniplayer_window::toggle_miniplayer(app);
            }
        }
        "wifi" | "bluetooth" | "hotspot" | "focus" => toggle_quick_setting(act),
        _ => run_power_action(act),
    }
}
