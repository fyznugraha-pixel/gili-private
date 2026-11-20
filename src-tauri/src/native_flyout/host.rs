use std::cell::RefCell;

use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, POINT, RECT, WPARAM};
use windows::Win32::UI::Input::KeyboardAndMouse::{
    GetAsyncKeyState, ReleaseCapture, SetCapture, SetFocus, TrackMouseEvent, TME_LEAVE,
    TRACKMOUSEEVENT, VK_ESCAPE, VK_LBUTTON, VK_RETURN,
};
use windows::Win32::UI::WindowsAndMessaging::{
    DefWindowProcW, DestroyWindow, DispatchMessageW, GetCursorPos, GetForegroundWindow,
    GetMessageW, GetWindowLongW, KillTimer, PostMessageW, PostQuitMessage, SetForegroundWindow,
    SetTimer, SetWindowLongW, SetWindowPos, ShowWindow, TranslateMessage, GWL_EXSTYLE, MSG,
    SWP_FRAMECHANGED, SWP_NOMOVE, SWP_NOSIZE, SWP_NOZORDER, SW_HIDE, WM_CHAR, WM_DESTROY,
    WM_KEYDOWN, WM_KILLFOCUS, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_MOUSEMOVE, WM_TIMER,
    WS_EX_NOACTIVATE,
};

use crate::media_lyrics_store::get_current_media;
use crate::native_d2d::{
    create_composited_overlay_window, enumerate_monitors, init_sta_and_dispatcher_queue,
    move_resize_topmost, set_click_through, BackdropStyle, D2dCompositionSurface, RectF, Rgba,
    WM_APP_SYNC,
};
use crate::widget_state::get_widget_state_snapshot;

use super::actions::{apply_slider_ratio, execute_hit_action};
use super::cache::get_flyout_data;
use super::controls_panel::{render_quicksettings, render_volume};
use super::layout::{compute_flyout_placement, flyout_dimensions};
use super::start_search::{render_search, render_start, top_search_action};
use super::tray_calendar::{render_notifications_calendar, render_tray};
use super::ui::{build_palette, FlyoutUiState};

const WM_MOUSELEAVE: u32 = 0x02A3;
const TIMER_ID: usize = 1;

struct HostRuntime {
    hwnd: HWND, surface: D2dCompositionSurface, ui: FlyoutUiState, win_rect: RECT, was_open: bool,
}

thread_local! { static FLYOUT_HOST: RefCell<Option<HostRuntime>> = const { RefCell::new(None) }; }

pub fn start_host_thread() {
    std::thread::Builder::new().name("gili-native-flyout-host".into()).spawn(|| {
        let Ok(_dq) = init_sta_and_dispatcher_queue() else { return; };
        let Ok(hwnd) = create_composited_overlay_window("GiliNativeFlyoutHost", "Gili Flyout", Some(wnd_proc), -10000, -10000, 380, 440, true) else { return; };
        unsafe {
            let cur = GetWindowLongW(hwnd, GWL_EXSTYLE);
            SetWindowLongW(hwnd, GWL_EXSTYLE, cur & !(WS_EX_NOACTIVATE.0 as i32));
            let _ = SetWindowPos(hwnd, HWND::default(), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        }
        super::set_host_hwnd(hwnd.0 as isize);
        let Ok(surface) = D2dCompositionSurface::new(hwnd, 380, 440, 96.0) else { unsafe { let _ = DestroyWindow(hwnd); } return; };
        FLYOUT_HOST.with(|c| *c.borrow_mut() = Some(HostRuntime { hwnd, surface, ui: FlyoutUiState { scale: 1.0, ..Default::default() }, win_rect: RECT::default(), was_open: false }));
        unsafe { SetTimer(hwnd, TIMER_ID, 250, None); }
        sync_and_render();
        let mut msg = MSG::default();
        unsafe { while GetMessageW(&mut msg, HWND::default(), 0, 0).as_bool() { let _ = TranslateMessage(&msg); DispatchMessageW(&msg); } }
        FLYOUT_HOST.with(|c| *c.borrow_mut() = None);
        super::set_host_hwnd(0);
    }).ok();
}

pub fn post_sync(hwnd_raw: isize) {
    if hwnd_raw != 0 { unsafe { let _ = PostMessageW(HWND(hwnd_raw as *mut _), WM_APP_SYNC, WPARAM(0), LPARAM(0)); } }
}

fn sync_and_render() {
    FLYOUT_HOST.with(|c| {
        let mut borrow = c.borrow_mut();
        let Some(rt) = borrow.as_mut() else { return; };
        if !super::is_native_flyout_open() {
            if rt.was_open {
                rt.was_open = false;
                rt.ui.active_slider = None; rt.ui.confirm_power = None;
                rt.ui.search_query.clear(); rt.ui.search_focused = false;
                set_click_through(rt.hwnd, true);
                unsafe { let _ = ShowWindow(rt.hwnd, SW_HIDE); }
            }
            return;
        }
        let just_opened = !rt.was_open;
        rt.was_open = true;
        let ctx = super::active_flyout_context();
        if !just_opened && rt.ui.active_slider.is_none() && super::now_epoch_ms().saturating_sub(super::opened_at_ms()) > 320
            && unsafe { GetAsyncKeyState(VK_LBUTTON.0 as i32) < 0 }
        {
            let mut pt = POINT::default();
            if unsafe { GetCursorPos(&mut pt).is_ok() } && (pt.x < rt.win_rect.left || pt.x > rt.win_rect.right || pt.y < rt.win_rect.top || pt.y > rt.win_rect.bottom) {
                super::close_native_flyout(); return;
            }
        }
        let (dw, dh) = flyout_dimensions(&ctx.target);
        let place = compute_flyout_placement(&enumerate_monitors(), ctx.trigger_xywh, &ctx.position, dw, dh);
        rt.ui.scale = place.scale;
        rt.win_rect = RECT { left: place.phys_x, top: place.phys_y, right: place.phys_x + place.phys_w as i32, bottom: place.phys_y + place.phys_h as i32 };
        set_click_through(rt.hwnd, false);
        move_resize_topmost(rt.hwnd, place.phys_x, place.phys_y, place.phys_w as i32, place.phys_h as i32, true);
        if just_opened || ctx.target == "search" {
            unsafe { let _ = SetForegroundWindow(rt.hwnd); let _ = SetFocus(rt.hwnd); }
            if ctx.target == "search" { rt.ui.search_focused = true; }
        }
        let _ = rt.surface.resize(place.phys_w, place.phys_h, place.dpi);
        let (snap, data, media) = (get_widget_state_snapshot(), get_flyout_data(), get_current_media());
        let is_liquid = ctx.theme.as_deref().map_or(snap.appearance.theme_mode != "solid", |t| t == "liquid");
        let accent = Rgba::from_hex(&snap.appearance.accent, 1.0).unwrap_or_else(|| Rgba::from_rgb8(56, 130, 246, 1.0));
        let pal = build_palette(snap.appearance.is_light_mode, is_liquid, accent);

        rt.ui.now_ms = super::now_epoch_ms();
        rt.surface.set_backdrop_style(if is_liquid { BackdropStyle::Glass } else { BackdropStyle::Solid }, 16.0, true);
        rt.surface.begin_draw();
        let full = RectF::new(0.0, 0.0, place.logical_w, place.logical_h);
        rt.surface.draw_rounded_rect(full, 16.0, Some(pal.bg), Some((pal.border, 1.0)));
        let (area, mut hits) = (full.inset(14.0, 14.0), Vec::with_capacity(48));
        match ctx.target.as_str() {
            "search" => render_search(&mut rt.surface, &pal, &rt.ui, &data, area, &mut hits),
            "quicksettings" => render_quicksettings(&mut rt.surface, &pal, &rt.ui, &data, &media, area, &mut hits),
            "volume" => render_volume(&mut rt.surface, &pal, &rt.ui, &data, area, &mut hits),
            "notificationscalendar" => render_notifications_calendar(&mut rt.surface, &pal, &rt.ui, &data, &snap, area, &mut hits),
            "tray" => render_tray(&mut rt.surface, &pal, &rt.ui, &data, area, &mut hits),
            _ => render_start(&mut rt.surface, &pal, &rt.ui, &data, area, &mut hits),
        }
        let _ = rt.surface.end_draw();
        rt.ui.hit_regions = hits;
    });
}

fn handle_pointer(hwnd: HWND, msg: u32, lp: LPARAM) -> bool {
    FLYOUT_HOST.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| {
        let (x, y) = ((lp.0 & 0xFFFF) as i16 as f32 / rt.ui.scale, ((lp.0 >> 16) & 0xFFFF) as i16 as f32 / rt.ui.scale);
        if msg == WM_MOUSEMOVE {
            if !rt.ui.tracking_leave {
                let mut tme = TRACKMOUSEEVENT { cbSize: std::mem::size_of::<TRACKMOUSEEVENT>() as u32, dwFlags: TME_LEAVE, hwndTrack: hwnd, dwHoverTime: 0 };
                rt.ui.tracking_leave = unsafe { TrackMouseEvent(&mut tme).is_ok() };
            }
            rt.ui.hover_pos = Some((x, y));
            if let Some((r, act)) = &rt.ui.active_slider { apply_slider_ratio(act, ((x - r.x) / r.w.max(1.0)).clamp(0.0, 1.0)); }
            return true;
        }
        if let Some(hit) = rt.ui.hit_regions.iter().rev().find(|h| h.rect.contains(x, y)).cloned() {
            if hit.is_slider {
                rt.ui.active_slider = Some((hit.rect, hit.action.clone()));
                unsafe { let _ = SetCapture(hwnd); }
                apply_slider_ratio(&hit.action, ((x - hit.rect.x) / hit.rect.w.max(1.0)).clamp(0.0, 1.0));
            } else {
                execute_hit_action(&mut rt.ui, &hit.action);
            }
            return true;
        }
        false
    }))
}

fn handle_char_or_key(msg: u32, code: u32) -> bool {
    FLYOUT_HOST.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| {
        if msg == WM_KEYDOWN {
            if code as u16 == VK_ESCAPE.0 { super::close_native_flyout(); return true; }
            if code as u16 == VK_RETURN.0 && super::current_flyout_target() == "search" {
                if let Some(act) = top_search_action(&rt.ui.search_query, &get_flyout_data()) { execute_hit_action(&mut rt.ui, &act); return true; }
            }
            return false;
        }
        let target = super::current_flyout_target();
        if target == "search" && code == 0x08 { rt.ui.search_query.pop(); return true; }
        if let Some(ch) = char::from_u32(code).filter(|ch| !ch.is_control()) {
            if target == "start" {
                rt.ui.search_query = ch.to_string(); rt.ui.search_focused = true;
                super::switch_target_internal("search"); return true;
            } else if target == "search" && rt.ui.search_query.len() < 120 { rt.ui.search_query.push(ch); return true; }
        }
        false
    }))
}

unsafe extern "system" fn wnd_proc(hwnd: HWND, msg: u32, wp: WPARAM, lp: LPARAM) -> LRESULT {
    let dirty = match msg {
        WM_APP_SYNC | WM_TIMER => super::is_native_flyout_open(),
        WM_MOUSEMOVE | WM_LBUTTONDOWN => handle_pointer(hwnd, msg, lp),
        WM_MOUSELEAVE => FLYOUT_HOST.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| { rt.ui.tracking_leave = false; rt.ui.hover_pos = None; true })),
        WM_LBUTTONUP => FLYOUT_HOST.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| rt.ui.active_slider.take().is_some_and(|_| { let _ = ReleaseCapture(); true }))),
        WM_KEYDOWN | WM_CHAR => handle_char_or_key(msg, wp.0 as u32),
        WM_KILLFOCUS => { if super::is_native_flyout_open() && super::now_epoch_ms().saturating_sub(super::opened_at_ms()) > 350 && GetForegroundWindow() != hwnd { super::close_native_flyout(); } false }
        WM_DESTROY => { let _ = KillTimer(hwnd, TIMER_ID); PostQuitMessage(0); false }
        _ => return DefWindowProcW(hwnd, msg, wp, lp),
    };
    if dirty { sync_and_render(); }
    LRESULT(0)
}
