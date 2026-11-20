use windows::Win32::Foundation::HWND;
use windows::Win32::UI::Input::KeyboardAndMouse::{
    ReleaseCapture, SetCapture, TrackMouseEvent, TME_LEAVE, TRACKMOUSEEVENT, VK_ESCAPE, VK_LEFT,
    VK_RETURN, VK_RIGHT,
};

use crate::native_d2d::RectF;
use crate::widget_state::get_widget_state_snapshot;

use super::actions::dispatch_smtc_command;
use super::expanded::{HitAction, HitRegion, TextInputTarget};
use super::hit_dispatch::{apply_slider_ratio, execute_hit_action};
use super::layout::NotchVariant;
use super::text_input::{clear_input_focus, submit_current_input};

#[derive(Default)]
pub struct NotchUiState {
    pub hover_pos: Option<(f32, f32)>,
    pub tracking_leave: bool,
    pub active_slider: Option<(RectF, HitAction)>,
    pub focused_input: Option<TextInputTarget>,
    pub input_buffer: String,
    pub pending_surrogate: Option<u16>,
    pub selected_note_id: Option<String>,
    pub hit_regions: Vec<HitRegion>,
    pub body_rect: RectF,
    pub variant: Option<NotchVariant>,
}

pub fn handle_mouse_move(hwnd: HWND, state: &mut NotchUiState, x_dip: f32, y_dip: f32) -> bool {
    if !state.tracking_leave && !hwnd.0.is_null() {
        let mut tme = TRACKMOUSEEVENT {
            cbSize: std::mem::size_of::<TRACKMOUSEEVENT>() as u32,
            dwFlags: TME_LEAVE,
            hwndTrack: hwnd,
            dwHoverTime: 0,
        };
        unsafe {
            if TrackMouseEvent(&mut tme).is_ok() {
                state.tracking_leave = true;
            }
        }
    }
    state.hover_pos = Some((x_dip, y_dip));
    if let Some((rect, action)) = &state.active_slider {
        let ratio = if rect.h > rect.w * 1.4 {
            1.0 - ((y_dip - rect.y) / rect.h.max(1.0)).clamp(0.0, 1.0)
        } else {
            ((x_dip - rect.x) / rect.w.max(1.0)).clamp(0.0, 1.0)
        };
        apply_slider_ratio(action, ratio);
        return true;
    }
    true
}

pub fn handle_mouse_leave(state: &mut NotchUiState) -> bool {
    state.tracking_leave = false;
    state.hover_pos = None;
    true
}

pub fn handle_lbutton_down(hwnd: HWND, state: &mut NotchUiState, x_dip: f32, y_dip: f32) -> bool {
    state.hover_pos = Some((x_dip, y_dip));
    if matches!(state.variant, Some(NotchVariant::Expanded(_))) {
        if let Some(hit) = state.hit_regions.iter().rev().find(|h| h.rect.contains(x_dip, y_dip)).cloned() {
            if hit.is_slider {
                let ratio = if hit.rect.h > hit.rect.w * 1.4 {
                    1.0 - ((y_dip - hit.rect.y) / hit.rect.h.max(1.0)).clamp(0.0, 1.0)
                } else {
                    ((x_dip - hit.rect.x) / hit.rect.w.max(1.0)).clamp(0.0, 1.0)
                };
                state.active_slider = Some((hit.rect, hit.action.clone()));
                unsafe { let _ = SetCapture(hwnd); }
                apply_slider_ratio(&hit.action, ratio);
                return true;
            }
            execute_hit_action(hwnd, state, &hit.action);
            return true;
        }
        clear_input_focus(hwnd, state);
        return true;
    }

    if let Some(hit) = state.hit_regions.iter().rev().find(|h| h.rect.contains(x_dip, y_dip)).cloned() {
        execute_hit_action(hwnd, state, &hit.action);
        return true;
    }
    if state.body_rect.contains(x_dip, y_dip) {
        let target = match state.variant {
            Some(NotchVariant::Media | NotchVariant::LyricsIdle) => Some("media_expanded"),
            _ => None,
        };
        if matches!(state.variant, Some(NotchVariant::Media)) && x_dip > state.body_rect.x + state.body_rect.w - 42.0 {
            dispatch_smtc_command("toggle");
        } else {
            super::expand_native_notch(target);
        }
        return true;
    }
    false
}

pub fn handle_lbutton_up(state: &mut NotchUiState) -> bool {
    if state.active_slider.take().is_some() {
        unsafe { let _ = ReleaseCapture(); }
        return true;
    }
    false
}

pub fn handle_mouse_wheel(state: &NotchUiState, delta: i16) -> bool {
    if !matches!(state.variant, Some(NotchVariant::Expanded(_))) {
        return false;
    }
    let step = if delta < 0 { 1isize } else { -1isize };
    cycle_tab_by(step)
}

pub fn handle_keydown(hwnd: HWND, state: &mut NotchUiState, vk: u16) -> bool {
    if vk == VK_ESCAPE.0 {
        if state.focused_input.is_some() {
            clear_input_focus(hwnd, state);
        } else {
            super::collapse_native_notch();
        }
        return true;
    }
    if vk == VK_RETURN.0 && state.focused_input.is_some() {
        return submit_current_input(hwnd, state);
    }
    if state.focused_input.is_none() && matches!(state.variant, Some(NotchVariant::Expanded(_))) {
        if vk == VK_LEFT.0 {
            return cycle_tab_by(-1);
        }
        if vk == VK_RIGHT.0 {
            return cycle_tab_by(1);
        }
    }
    false
}

fn cycle_tab_by(delta: isize) -> bool {
    let tabs = get_widget_state_snapshot().tabs.enabled_tabs;
    if tabs.len() <= 1 {
        return false;
    }
    let cur = super::get_active_tab();
    let idx = tabs.iter().position(|t| t == &cur).unwrap_or(0) as isize;
    let next = (idx + delta).rem_euclid(tabs.len() as isize) as usize;
    super::set_native_notch_tab(&tabs[next]);
    true
}
