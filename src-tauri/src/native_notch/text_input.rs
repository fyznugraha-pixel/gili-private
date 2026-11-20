use windows::Win32::Foundation::HWND;
use windows::Win32::UI::Input::KeyboardAndMouse::SetFocus;
use windows::Win32::UI::WindowsAndMessaging::{
    GetWindowLongW, SetForegroundWindow, SetWindowLongW, SetWindowPos, GWL_EXSTYLE, SWP_FRAMECHANGED,
    SWP_NOMOVE, SWP_NOSIZE, SWP_NOZORDER, WS_EX_NOACTIVATE,
};

use crate::widget_state::get_widget_state_snapshot;
use crate::widget_state::mutations::{add_todo, upsert_note};

use super::expanded::TextInputTarget;
use super::interaction::NotchUiState;

pub fn cursor_blink_visible(now_ms: u64) -> bool {
    (now_ms / 530).is_multiple_of(2)
}

pub fn focus_input(hwnd: HWND, state: &mut NotchUiState, target: TextInputTarget) {
    state.focused_input = Some(target);
    state.pending_surrogate = None;
    state.input_buffer = match target {
        TextInputTarget::NoteTitle | TextInputTarget::NoteBody => {
            let snap = get_widget_state_snapshot();
            let note = state
                .selected_note_id
                .as_deref()
                .and_then(|id| snap.notes.iter().find(|n| n.id == id))
                .or_else(|| snap.notes.first());
            if let Some(n) = note {
                state.selected_note_id = Some(n.id.clone());
                if target == TextInputTarget::NoteTitle { n.title.clone() } else { n.content.clone() }
            } else {
                String::new()
            }
        }
        _ => String::new(),
    };

    if !hwnd.0.is_null() {
        unsafe {
            let cur = GetWindowLongW(hwnd, GWL_EXSTYLE);
            let next = cur & !(WS_EX_NOACTIVATE.0 as i32);
            if next != cur {
                SetWindowLongW(hwnd, GWL_EXSTYLE, next);
                let _ = SetWindowPos(hwnd, HWND::default(), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
            }
            let _ = SetForegroundWindow(hwnd);
            let _ = SetFocus(hwnd);
        }
    }
}

pub fn clear_input_focus(hwnd: HWND, state: &mut NotchUiState) {
    if state.focused_input.take().is_none() {
        return;
    }
    state.input_buffer.clear();
    state.pending_surrogate = None;
    if !hwnd.0.is_null() {
        unsafe {
            let cur = GetWindowLongW(hwnd, GWL_EXSTYLE);
            let next = cur | (WS_EX_NOACTIVATE.0 as i32);
            if next != cur {
                SetWindowLongW(hwnd, GWL_EXSTYLE, next);
                let _ = SetWindowPos(hwnd, HWND::default(), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
            }
        }
    }
}

pub fn submit_current_input(hwnd: HWND, state: &mut NotchUiState) -> bool {
    let Some(target) = state.focused_input else { return false; };
    let text = state.input_buffer.trim().to_string();
    match target {
        TextInputTarget::TodoAdd => {
            if !text.is_empty() {
                add_todo(&text, None);
                state.input_buffer.clear();
            }
            true
        }
        TextInputTarget::NoteTitle | TextInputTarget::NoteBody => {
            let snap = get_widget_state_snapshot();
            let note = state
                .selected_note_id
                .as_deref()
                .and_then(|id| snap.notes.iter().find(|n| n.id == id))
                .or_else(|| snap.notes.first());
            let (id, title, body, color) = if let Some(n) = note {
                if target == TextInputTarget::NoteTitle {
                    (Some(n.id.as_str()), text.as_str(), n.content.as_str(), Some(n.color.as_str()))
                } else {
                    (Some(n.id.as_str()), n.title.as_str(), text.as_str(), Some(n.color.as_str()))
                }
            } else if target == TextInputTarget::NoteTitle {
                (None, text.as_str(), "", None)
            } else {
                (None, "Catatan", text.as_str(), None)
            };
            let saved = upsert_note(id, title, body, color);
            if state.selected_note_id.is_none() {
                state.selected_note_id = saved.notes.first().map(|n| n.id.clone());
            }
            clear_input_focus(hwnd, state);
            true
        }
        TextInputTarget::AiPrompt => {
            if !text.is_empty() {
                state.input_buffer.clear();
                crate::native_ai::send_prompt(&text, super::notify_native_notch_state_changed);
            }
            true
        }
    }
}

pub fn handle_char(hwnd: HWND, state: &mut NotchUiState, code: u32) -> bool {
    if state.focused_input.is_none() {
        return false;
    }
    if code == 0x08 {
        state.pending_surrogate = None;
        state.input_buffer.pop();
        return true;
    }
    if code == 0x0D {
        return submit_current_input(hwnd, state);
    }
    if code == 0x1B {
        clear_input_focus(hwnd, state);
        return true;
    }
    let u = code as u16;
    if (0xD800..=0xDBFF).contains(&u) {
        state.pending_surrogate = Some(u);
        return false;
    }
    if (0xDC00..=0xDFFF).contains(&u) {
        if let Some(hi) = state.pending_surrogate.take() {
            if let Some(Ok(ch)) = char::decode_utf16([hi, u]).next() {
                if !ch.is_control() && state.input_buffer.len() < 400 {
                    state.input_buffer.push(ch);
                    return true;
                }
            }
        }
        return false;
    }
    state.pending_surrogate = None;
    if let Some(ch) = char::from_u32(code).filter(|c| !c.is_control()) {
        if state.input_buffer.len() < 400 {
            state.input_buffer.push(ch);
            return true;
        }
    }
    false
}
