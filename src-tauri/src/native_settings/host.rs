use std::cell::RefCell;
use std::time::{SystemTime, UNIX_EPOCH};

use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, WPARAM};
use windows::Win32::UI::Input::KeyboardAndMouse::{
    GetAsyncKeyState, ReleaseCapture, SetCapture, SetFocus, TrackMouseEvent, TME_LEAVE,
    TRACKMOUSEEVENT, VK_BACK, VK_CONTROL, VK_ESCAPE, VK_RETURN, VK_V,
};
use windows::Win32::UI::WindowsAndMessaging::{
    DefWindowProcW, DestroyWindow, DispatchMessageW, GetMessageW, GetWindowLongW, KillTimer,
    PostMessageW, PostQuitMessage, SendMessageW, SetForegroundWindow, SetTimer, SetWindowLongW,
    SetWindowPos, ShowWindow, TranslateMessage, GWL_EXSTYLE, HTCAPTION, MSG, SWP_FRAMECHANGED,
    SWP_NOMOVE, SWP_NOSIZE, SWP_NOZORDER, SW_HIDE, WM_CHAR, WM_CLOSE, WM_DESTROY, WM_DPICHANGED,
    WM_KEYDOWN, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_MOUSEMOVE, WM_NCLBUTTONDOWN, WM_TIMER,
    WS_EX_NOACTIVATE,
};
const WM_MOUSELEAVE: u32 = 0x02A3;

use crate::native_d2d::{
    create_composited_overlay_window, enumerate_monitors, init_sta_and_dispatcher_queue,
    move_resize_topmost, resolve_monitor_by_id, D2dCompositionSurface, RectF, WM_APP_SYNC,
};
use crate::widget_state::get_widget_state_snapshot;

use super::renderer::render_settings;
use super::sections::{apply_action, SettingsAction, SettingsSection, SettingsUiState, WIN_H, WIN_W};

struct SettingsHostRuntime {
    hwnd: HWND,
    surface: D2dCompositionSurface,
    ui: SettingsUiState,
    scale: f32,
    was_open: bool,
}

thread_local! { static HOST_RT: RefCell<Option<SettingsHostRuntime>> = const { RefCell::new(None) }; }

pub fn post_sync(hwnd_raw: isize) {
    if hwnd_raw != 0 { unsafe { let _ = PostMessageW(HWND(hwnd_raw as *mut _), WM_APP_SYNC, WPARAM(0), LPARAM(0)); } }
}

pub fn start_host_thread() {
    std::thread::Builder::new().name("gili-native-settings-host".into()).spawn(|| {
        let Ok(_dq) = init_sta_and_dispatcher_queue() else { super::clear_starting_flag(); return; };
        let monitors = enumerate_monitors();
        let Some(mon) = resolve_monitor_by_id(&monitors, None).cloned() else { super::clear_starting_flag(); return; };
        let scale = if mon.scale_factor > 0.0 { mon.scale_factor } else { 1.0 };
        let (pw, ph) = ((WIN_W * scale).round() as u32, (WIN_H * scale).round() as u32);
        let (px, py) = (mon.work_x + (mon.work_width - pw as i32) / 2, mon.work_y + (mon.work_height - ph as i32) / 2);
        let Ok(hwnd) = create_composited_overlay_window("GiliNativeSettingsHost", "Gili Settings", Some(wnd_proc), px, py, pw as i32, ph as i32, false) else {
            super::clear_starting_flag();
            return;
        };
        unsafe {
            let cur = GetWindowLongW(hwnd, GWL_EXSTYLE);
            let next = cur & !(WS_EX_NOACTIVATE.0 as i32);
            if next != cur {
                SetWindowLongW(hwnd, GWL_EXSTYLE, next);
                let _ = SetWindowPos(hwnd, HWND::default(), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
            }
        }
        super::set_host_hwnd(hwnd.0 as isize);
        let Ok(surface) = D2dCompositionSurface::new(hwnd, pw, ph, mon.dpi) else {
            super::set_host_hwnd(0);
            unsafe { let _ = DestroyWindow(hwnd); }
            return;
        };
        HOST_RT.with(|c| *c.borrow_mut() = Some(SettingsHostRuntime { hwnd, surface, ui: SettingsUiState::default(), scale, was_open: false }));
        unsafe { SetTimer(hwnd, 1, 500, None); }
        render_host_frame();
        let mut msg = MSG::default();
        unsafe {
            while GetMessageW(&mut msg, HWND::default(), 0, 0).as_bool() {
                let _ = TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        HOST_RT.with(|c| *c.borrow_mut() = None);
        super::set_host_hwnd(0);
    }).ok();
}

fn render_host_frame() {
    HOST_RT.with(|cell| {
        let mut borrow = cell.borrow_mut();
        let Some(rt) = borrow.as_mut() else { return; };
        if !super::is_native_settings_open() {
            if rt.was_open {
                rt.was_open = false;
                rt.ui.ai_input_focused = false;
                unsafe { let _ = ShowWindow(rt.hwnd, SW_HIDE); }
            }
            return;
        }
        let sec_changed = if let Some(sec) = super::take_requested_section() {
            rt.ui.section = sec;
            if sec == SettingsSection::Ai { rt.ui.refresh_ai_key_status(); }
            true
        } else { false };
        let first_open = !rt.was_open;
        if first_open {
            rt.was_open = true;
            let monitors = enumerate_monitors();
            if let Some(mon) = resolve_monitor_by_id(&monitors, None) {
                rt.scale = if mon.scale_factor > 0.0 { mon.scale_factor } else { 1.0 };
                let (pw, ph) = ((WIN_W * rt.scale).round() as u32, (WIN_H * rt.scale).round() as u32);
                let (px, py) = (mon.work_x + (mon.work_width - pw as i32) / 2, mon.work_y + (mon.work_height - ph as i32) / 2);
                let _ = rt.surface.resize(pw, ph, mon.dpi);
                move_resize_topmost(rt.hwnd, px, py, pw as i32, ph as i32, true);
            }
        }
        if sec_changed || first_open {
            unsafe { let _ = SetForegroundWindow(rt.hwnd); let _ = SetFocus(rt.hwnd); }
        }
        let now_ms = SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis() as u64).unwrap_or(0);
        let snap = get_widget_state_snapshot();
        render_settings(&mut rt.surface, &mut rt.ui, &snap, (now_ms / 530).is_multiple_of(2));
    });
}

fn slider_ratio(r: &RectF, x: f32) -> f32 { ((x - r.x) / r.w.max(1.0)).clamp(0.0, 1.0) }
fn lparam_dip(lp: LPARAM, s: f32) -> (f32, f32) { ((lp.0 & 0xFFFF) as i16 as f32 / s, ((lp.0 >> 16) & 0xFFFF) as i16 as f32 / s) }

fn on_mouse_move(hwnd: HWND, rt: &mut SettingsHostRuntime, lp: LPARAM) -> bool {
    if !rt.ui.tracking_leave {
        let mut tme = TRACKMOUSEEVENT { cbSize: std::mem::size_of::<TRACKMOUSEEVENT>() as u32, dwFlags: TME_LEAVE, hwndTrack: hwnd, dwHoverTime: 0 };
        if unsafe { TrackMouseEvent(&mut tme).is_ok() } { rt.ui.tracking_leave = true; }
    }
    let (x, y) = lparam_dip(lp, rt.scale);
    rt.ui.hover_pos = Some((x, y));
    if let Some((r, kind)) = rt.ui.active_slider { apply_action(&mut rt.ui, &SettingsAction::Slider(kind, slider_ratio(&r, x))); }
    true
}

fn on_lbutton_down(hwnd: HWND, rt: &mut SettingsHostRuntime, lp: LPARAM) -> bool {
    let (x, y) = lparam_dip(lp, rt.scale);
    rt.ui.hover_pos = Some((x, y));
    if let Some(hit) = rt.ui.hit_regions.iter().rev().find(|h| h.rect.contains(x, y)).cloned() {
        if matches!(hit.action, SettingsAction::DragWindow) {
            unsafe { let _ = ReleaseCapture(); let _ = SendMessageW(hwnd, WM_NCLBUTTONDOWN, WPARAM(HTCAPTION as usize), LPARAM(0)); }
            return true;
        }
        if let (true, SettingsAction::Slider(kind, _)) = (hit.is_slider, &hit.action) {
            rt.ui.active_slider = Some((hit.rect, *kind));
            unsafe { let _ = SetCapture(hwnd); }
            apply_action(&mut rt.ui, &SettingsAction::Slider(*kind, slider_ratio(&hit.rect, x)));
            return true;
        }
        apply_action(&mut rt.ui, &hit.action);
        return true;
    }
    rt.ui.ai_input_focused = false;
    true
}

fn on_keydown(rt: &mut SettingsHostRuntime, vk: u16) -> bool {
    if vk == VK_ESCAPE.0 {
        if rt.ui.ai_input_focused { rt.ui.ai_input_focused = false; } else { super::close_native_settings(); }
        return true;
    }
    if !rt.ui.ai_input_focused { return false; }
    if vk == VK_BACK.0 { rt.ui.ai_key_input.pop(); return true; }
    if vk == VK_RETURN.0 { apply_action(&mut rt.ui, &SettingsAction::AiSaveKey); return true; }
    if ((unsafe { GetAsyncKeyState(VK_CONTROL.0 as i32) } as u16) & 0x8000) != 0 && vk == VK_V.0 {
        if let Some(txt) = super::read_clipboard_text() {
            for ch in txt.trim().chars() { if !ch.is_control() && rt.ui.ai_key_input.len() < 256 { rt.ui.ai_key_input.push(ch); } }
        }
        return true;
    }
    false
}

unsafe extern "system" fn wnd_proc(hwnd: HWND, msg: u32, wp: WPARAM, lp: LPARAM) -> LRESULT {
    let dirty = match msg {
        WM_APP_SYNC | WM_TIMER | WM_DPICHANGED => true,
        WM_MOUSEMOVE => HOST_RT.with(|c| c.borrow_mut().as_mut().is_some_and(|r| on_mouse_move(hwnd, r, lp))),
        WM_MOUSELEAVE => HOST_RT.with(|c| c.borrow_mut().as_mut().is_some_and(|r| { r.ui.tracking_leave = false; r.ui.hover_pos = None; true })),
        WM_LBUTTONDOWN => HOST_RT.with(|c| c.borrow_mut().as_mut().is_some_and(|r| on_lbutton_down(hwnd, r, lp))),
        WM_LBUTTONUP => HOST_RT.with(|c| c.borrow_mut().as_mut().is_some_and(|r| if r.ui.active_slider.take().is_some() { let _ = ReleaseCapture(); true } else { false })),
        WM_KEYDOWN => HOST_RT.with(|c| c.borrow_mut().as_mut().is_some_and(|r| on_keydown(r, wp.0 as u16))),
        WM_CHAR => HOST_RT.with(|c| c.borrow_mut().as_mut().is_some_and(|r| r.ui.ai_input_focused && char::from_u32(wp.0 as u32).filter(|c| !c.is_control()).is_some_and(|ch| { if r.ui.ai_key_input.len() < 256 { r.ui.ai_key_input.push(ch); } true }))),
        WM_CLOSE => { super::mark_closed(); let _ = DestroyWindow(hwnd); false }
        WM_DESTROY => { let _ = KillTimer(hwnd, 1); PostQuitMessage(0); false }
        _ => return DefWindowProcW(hwnd, msg, wp, lp),
    };
    if dirty { render_host_frame(); }
    LRESULT(0)
}
