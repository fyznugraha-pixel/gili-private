use std::cell::RefCell;

use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, POINT, RECT, WPARAM};
use windows::Win32::UI::Input::KeyboardAndMouse::{
    ReleaseCapture, SetCapture, TrackMouseEvent, TME_LEAVE, TRACKMOUSEEVENT, VK_ESCAPE,
};
use windows::Win32::UI::WindowsAndMessaging::{
    DefWindowProcW, DestroyWindow, DispatchMessageW, GetCursorPos, GetMessageW, GetWindowRect,
    PostMessageW, PostQuitMessage, ShowWindow, TranslateMessage, MSG, SW_HIDE, WM_DESTROY,
    WM_DPICHANGED, WM_KEYDOWN, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_MOUSEMOVE, WM_MOUSEWHEEL,
};

use crate::native_d2d::{
    create_composited_overlay_window, enumerate_monitors, init_sta_and_dispatcher_queue,
    move_resize_topmost, resolve_monitor_by_id, D2dCompositionSurface, WM_APP_SYNC,
};
use crate::native_notch::desktop_actions::open_or_reveal_file;

use super::export::{copy_card_to_clipboard, save_card_png};
use super::payload::toggle_line_selection;
use super::state::{StudioHitAction, StudioUiState, STUDIO_H, STUDIO_W, VISIBLE_PICKER_ROWS};
use super::studio_ui::render_studio;

const WM_MOUSELEAVE: u32 = 0x02A3;

struct StudioRuntime {
    hwnd: HWND, surface: D2dCompositionSurface, ui: StudioUiState, scale: f32,
    dragging: Option<(i32, i32, i32, i32)>, custom_pos: Option<(i32, i32)>,
}

thread_local! {
    static RUNTIME: RefCell<Option<StudioRuntime>> = const { RefCell::new(None) };
}

pub fn start_host_thread() {
    std::thread::Builder::new().name("gili-native-lyrics-share".into()).spawn(|| {
        let Ok(_dq) = init_sta_and_dispatcher_queue() else { return; };
        let monitors = enumerate_monitors();
        let dpi = resolve_monitor_by_id(&monitors, None).map(|m| m.dpi).unwrap_or(96.0);
        let Ok(hwnd) = create_composited_overlay_window("GiliNativeLyricsShare", "Lyrics Share Studio", Some(wnd_proc), 0, 0, 780, 560, false) else { return; };
        super::set_host_hwnd(hwnd.0 as isize);
        let Ok(surface) = D2dCompositionSurface::new(hwnd, 780, 560, dpi) else {
            unsafe { let _ = DestroyWindow(hwnd); }
            return;
        };
        RUNTIME.with(|c| {
            *c.borrow_mut() = Some(StudioRuntime {
                hwnd, surface, ui: StudioUiState::default(), scale: (dpi / 96.0).max(1.0),
                dragging: None, custom_pos: None,
            });
        });
        render_frame();
        let mut msg = MSG::default();
        unsafe {
            while GetMessageW(&mut msg, HWND::default(), 0, 0).as_bool() {
                let _ = TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        RUNTIME.with(|c| { *c.borrow_mut() = None; });
        super::set_host_hwnd(0);
    }).ok();
}

pub fn post_sync(hwnd_raw: isize) {
    if hwnd_raw != 0 {
        unsafe { let _ = PostMessageW(HWND(hwnd_raw as *mut _), WM_APP_SYNC, WPARAM(0), LPARAM(0)); }
    }
}

fn render_frame() {
    RUNTIME.with(|c| {
        let mut borrow = c.borrow_mut();
        let Some(rt) = borrow.as_mut() else { return; };
        if !super::is_open() {
            unsafe { let _ = ShowWindow(rt.hwnd, SW_HIDE); }
            return;
        }
        let monitors = enumerate_monitors();
        let Some(mon) = resolve_monitor_by_id(&monitors, None).cloned() else { return; };
        let scale = if mon.scale_factor > 0.0 { mon.scale_factor } else { 1.0 };
        let (pw, ph) = ((STUDIO_W * scale).round() as u32, (STUDIO_H * scale).round() as u32);
        let (px, py) = rt.custom_pos.unwrap_or_else(|| {
            (mon.work_x + (mon.work_width - pw as i32) / 2, mon.work_y + (mon.work_height - ph as i32) / 2)
        });
        rt.scale = scale;
        move_resize_topmost(rt.hwnd, px, py, pw as i32, ph as i32, true);
        let _ = rt.surface.resize(pw, ph, mon.dpi);
        let data = super::snapshot_data();
        rt.ui.hit_regions = render_studio(&mut rt.surface, &data, &rt.ui);
    });
}

fn handle_action(rt: &mut StudioRuntime, act: StudioHitAction) {
    match act {
        StudioHitAction::Close => super::close_native_lyrics_share(),
        StudioHitAction::ToggleLine(idx) => { super::update_data(|d| toggle_line_selection(&mut d.selected_indices, idx)); rt.ui.status_msg = None; }
        StudioHitAction::ScrollLines(delta) => {
            let max_off = super::snapshot_data().lines.len().saturating_sub(VISIBLE_PICKER_ROWS);
            rt.ui.scroll_offset = (rt.ui.scroll_offset as isize + delta as isize).clamp(0, max_off as isize) as usize;
        }
        StudioHitAction::SetStyle(s) => { rt.ui.style = s; rt.ui.status_msg = None; }
        StudioHitAction::SetRatio(r) => { rt.ui.ratio = r; rt.ui.status_msg = None; }
        StudioHitAction::SetPalette(i) => { rt.ui.palette_idx = i; rt.ui.status_msg = None; }
        StudioHitAction::SetFontColor(i) => { rt.ui.font_color_idx = i; rt.ui.status_msg = None; }
        StudioHitAction::ToggleWatermark => { rt.ui.show_watermark = !rt.ui.show_watermark; }
        StudioHitAction::SetBlur(b) => { rt.ui.bg_blur = b; }
        StudioHitAction::SavePng => match save_card_png(&super::snapshot_data(), &rt.ui) {
            Ok(path) => { rt.ui.saved_path = Some(path.clone()); rt.ui.status_msg = Some((format!("Saved: {}", path), false)); }
            Err(e) => rt.ui.status_msg = Some((e, true)),
        },
        StudioHitAction::CopyImage => {
            rt.ui.status_msg = Some(match copy_card_to_clipboard(&super::snapshot_data(), &rt.ui) {
                Ok(()) => ("Copied card to clipboard!".into(), false),
                Err(e) => (e, true),
            });
        }
        StudioHitAction::OpenSavedFolder => if let Some(p) = rt.ui.saved_path.clone() {
            std::thread::spawn(move || open_or_reveal_file(&p));
        },
    }
}

fn lparam_dip(lp: LPARAM, scale: f32) -> (f32, f32) {
    ((lp.0 & 0xFFFF) as i16 as f32 / scale, ((lp.0 >> 16) & 0xFFFF) as i16 as f32 / scale)
}

unsafe extern "system" fn wnd_proc(hwnd: HWND, msg: u32, wp: WPARAM, lp: LPARAM) -> LRESULT {
    let dirty = match msg {
        WM_APP_SYNC | WM_DPICHANGED => true,
        WM_MOUSEMOVE => RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| {
            if rt.ui.hover_pos.is_none() {
                let mut tme = TRACKMOUSEEVENT { cbSize: std::mem::size_of::<TRACKMOUSEEVENT>() as u32, dwFlags: TME_LEAVE, hwndTrack: hwnd, dwHoverTime: 0 };
                let _ = TrackMouseEvent(&mut tme);
            }
            rt.ui.hover_pos = Some(lparam_dip(lp, rt.scale));
            if let Some((sx, sy, wx, wy)) = rt.dragging {
                let mut pt = POINT::default();
                if GetCursorPos(&mut pt).is_ok() { rt.custom_pos = Some((wx + pt.x - sx, wy + pt.y - sy)); }
            }
            true
        })),
        WM_MOUSELEAVE => RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| { rt.ui.hover_pos = None; true })),
        WM_LBUTTONDOWN => RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| {
            let (x, y) = lparam_dip(lp, rt.scale);
            if let Some(hit) = rt.ui.hit_regions.iter().rev().find(|h| h.rect.contains(x, y)).cloned() {
                handle_action(rt, hit.action);
            } else if y <= 44.0 {
                let (mut pt, mut rc) = (POINT::default(), RECT::default());
                if GetCursorPos(&mut pt).is_ok() && GetWindowRect(hwnd, &mut rc).is_ok() {
                    rt.dragging = Some((pt.x, pt.y, rc.left, rc.top));
                    let _ = SetCapture(hwnd);
                }
            }
            true
        })),
        WM_LBUTTONUP => RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| {
            let was = rt.dragging.take().is_some();
            if was { let _ = ReleaseCapture(); }
            was
        })),
        WM_MOUSEWHEEL => RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| {
            let delta = ((wp.0 >> 16) & 0xFFFF) as i16;
            handle_action(rt, StudioHitAction::ScrollLines(if delta < 0 { 1 } else { -1 }));
            true
        })),
        WM_KEYDOWN => if wp.0 as u16 == VK_ESCAPE.0 { super::close_native_lyrics_share(); true } else { false },
        WM_DESTROY => { PostQuitMessage(0); false }
        _ => return DefWindowProcW(hwnd, msg, wp, lp),
    };
    if dirty { render_frame(); }
    LRESULT(0)
}
