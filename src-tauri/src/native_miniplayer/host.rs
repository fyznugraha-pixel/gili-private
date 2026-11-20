use std::cell::RefCell;
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, POINT, RECT, WPARAM};
use windows::Win32::UI::Input::KeyboardAndMouse::{
    GetAsyncKeyState, ReleaseCapture, SetCapture, TrackMouseEvent, TME_LEAVE, TRACKMOUSEEVENT, VK_CONTROL,
};
use windows::Win32::UI::WindowsAndMessaging::{
    DefWindowProcW, DestroyWindow, DispatchMessageW, GetCursorPos, GetMessageW, GetWindowRect,
    KillTimer, PostMessageW, PostQuitMessage, SetTimer, SetWindowPos, ShowWindow, TranslateMessage,
    HWND_NOTOPMOST, HWND_TOPMOST, MSG, SWP_NOACTIVATE, SWP_NOMOVE, SWP_NOSIZE, SW_HIDE, WM_DESTROY,
    WM_DISPLAYCHANGE, WM_DPICHANGED, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_MOUSEMOVE, WM_MOUSEWHEEL, WM_TIMER,
};

use crate::media_lyrics_store::{get_current_lyrics, get_current_media};
use crate::native_d2d::{
    create_composited_overlay_window, enumerate_monitors, init_sta_and_dispatcher_queue,
    move_resize_topmost, resolve_monitor_by_id, set_click_through, D2dCompositionSurface, RectF, WM_APP_SYNC,
};
use crate::native_notch::actions::{dispatch_smtc_command, dispatch_smtc_seek_ratio};
use crate::native_notch::desktop_actions::is_foreground_fullscreen;
use crate::widget_state::get_widget_state_snapshot;

use super::layout::{surface_size, MiniHitAction, MiniHitRegion, MiniPlayerMode};
use super::renderer::{render_miniplayer, MiniRenderInput};

const WM_MOUSELEAVE: u32 = 0x02A3;
const TIMER_ID: usize = 1;
const PROVIDERS: &[&str] = &["Auto", "LRCLIB"];

struct MiniHostRuntime {
    hwnd: HWND, surface: D2dCompositionSurface, mode: MiniPlayerMode, is_pinned: bool,
    provider_idx: usize, hover_pos: Option<(f32, f32)>, tracking_leave: bool,
    active_slider: Option<RectF>, dragging: Option<(i32, i32, i32, i32)>, custom_pos: Option<(i32, i32)>,
    card_scroll_offset: isize, scroll_reset_at: Option<Instant>, hits: Vec<MiniHitRegion>,
    scale: f32, timer_ms: u32, last_bg_click: Option<(Instant, f32, f32)>,
    anchor_pos: f64, anchor_at: Instant, last_media_pos: f64,
}

thread_local! { static RUNTIME: RefCell<Option<MiniHostRuntime>> = const { RefCell::new(None) }; }

pub fn start_host_thread() {
    std::thread::Builder::new().name("gili-native-miniplayer".into()).spawn(|| {
        let Ok(_dq) = init_sta_and_dispatcher_queue() else { return; };
        let dpi = resolve_monitor_by_id(&enumerate_monitors(), None).map(|m| m.dpi).unwrap_or(96.0);
        let Ok(hwnd) = create_composited_overlay_window("GiliNativeMiniPlayer", "Gili Mini Player", Some(wnd_proc), 0, 0, 440, 130, false) else { return; };
        super::set_host_hwnd(hwnd.0 as isize);
        let Ok(surface) = D2dCompositionSurface::new(hwnd, 440, 130, dpi) else {
            unsafe { let _ = DestroyWindow(hwnd); }
            return;
        };
        RUNTIME.with(|c| *c.borrow_mut() = Some(MiniHostRuntime {
            hwnd, surface, mode: MiniPlayerMode::Bar, is_pinned: true, provider_idx: 0, hover_pos: None,
            tracking_leave: false, active_slider: None, dragging: None, custom_pos: None, card_scroll_offset: 0,
            scroll_reset_at: None, hits: Vec::new(), scale: (dpi / 96.0).max(1.0), timer_ms: 250,
            last_bg_click: None, anchor_pos: 0.0, anchor_at: Instant::now(), last_media_pos: -1.0,
        }));
        unsafe { SetTimer(hwnd, TIMER_ID, 250, None); }
        render_frame();
        let mut msg = MSG::default();
        unsafe { while GetMessageW(&mut msg, HWND::default(), 0, 0).as_bool() { let _ = TranslateMessage(&msg); DispatchMessageW(&msg); } }
        RUNTIME.with(|c| *c.borrow_mut() = None);
        super::set_host_hwnd(0);
    }).ok();
}

pub fn post_sync(hwnd_raw: isize) {
    if hwnd_raw != 0 { unsafe { let _ = PostMessageW(HWND(hwnd_raw as *mut _), WM_APP_SYNC, WPARAM(0), LPARAM(0)); } }
}

fn render_frame() {
    RUNTIME.with(|c| {
        let mut borrow = c.borrow_mut();
        let Some(rt) = borrow.as_mut() else { return; };
        if !super::is_native_miniplayer_open() || is_foreground_fullscreen(rt.hwnd) {
            unsafe { let _ = ShowWindow(rt.hwnd, SW_HIDE); }
            return;
        }
        set_click_through(rt.hwnd, unsafe { GetAsyncKeyState(VK_CONTROL.0 as i32) < 0 });
        if rt.scroll_reset_at.is_some_and(|t| Instant::now() >= t) { rt.card_scroll_offset = 0; rt.scroll_reset_at = None; }
        let monitors = enumerate_monitors();
        let Some(mon) = resolve_monitor_by_id(&monitors, None).cloned() else { return; };
        let show_tb = rt.hover_pos.is_some() || rt.active_slider.is_some() || rt.dragging.is_some();
        let (lw, lh, _) = surface_size(rt.mode, show_tb);
        let scale = if mon.scale_factor > 0.0 { mon.scale_factor } else { 1.0 };
        let (pw, ph) = ((lw * scale).round() as u32, (lh * scale).round() as u32);
        let (px, py) = rt.custom_pos.unwrap_or_else(|| {
            let m = (16.0 * scale).round() as i32;
            (mon.work_x + mon.work_width - pw as i32 - m, mon.work_y + mon.work_height - ph as i32 - m)
        });
        rt.scale = scale;
        move_resize_topmost(rt.hwnd, px, py, pw as i32, ph as i32, true);
        if !rt.is_pinned { unsafe { let _ = SetWindowPos(rt.hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); } }
        let _ = rt.surface.resize(pw, ph, mon.dpi);
        let (snap, media, lyrics) = (get_widget_state_snapshot(), get_current_media(), get_current_lyrics().unwrap_or_default());
        if (media.position - rt.last_media_pos).abs() > 0.05 { rt.last_media_pos = media.position; rt.anchor_pos = media.position; rt.anchor_at = Instant::now(); }
        let live_pos = if media.is_playing { (rt.anchor_pos + rt.anchor_at.elapsed().as_secs_f64()).min(media.duration.max(rt.anchor_pos)) } else { rt.anchor_pos };
        let now_ms = SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis() as u64).unwrap_or(0);
        let input = MiniRenderInput {
            media: &media, lyrics: &lyrics, mode: rt.mode, show_toolbar: show_tb, is_pinned: rt.is_pinned,
            is_glass: snap.appearance.theme_mode != "solid" || snap.appearance.opacity < 0.95,
            is_en: snap.language == "en", provider_label: PROVIDERS[rt.provider_idx],
            live_pos, card_scroll_offset: rt.card_scroll_offset, hover_pos: rt.hover_pos, now_ms,
        };
        rt.hits = render_miniplayer(&mut rt.surface, &input);
        let want_ms = if media.is_playing { 33 } else if show_tb { 120 } else { 300 };
        if want_ms != rt.timer_ms { rt.timer_ms = want_ms; unsafe { SetTimer(rt.hwnd, TIMER_ID, want_ms, None); } }
    });
}

fn execute_action(rt: &mut MiniHostRuntime, act: MiniHitAction) {
    match act {
        MiniHitAction::SetMode(m) => { rt.mode = m; rt.custom_pos = None; }
        MiniHitAction::ToggleMode => { rt.mode = if rt.mode == MiniPlayerMode::Bar { MiniPlayerMode::Card } else { MiniPlayerMode::Bar }; rt.custom_pos = None; }
        MiniHitAction::MediaPrev => dispatch_smtc_command("prev"),
        MiniHitAction::MediaToggle => dispatch_smtc_command("toggle"),
        MiniHitAction::MediaNext => dispatch_smtc_command("next"),
        MiniHitAction::CycleProvider => { rt.provider_idx = (rt.provider_idx + 1) % PROVIDERS.len(); super::trigger_lyrics_refresh(); }
        MiniHitAction::RefreshLyrics => super::trigger_lyrics_refresh(),
        MiniHitAction::OffsetDelta(d) => super::update_lyrics_offset(Some(d)),
        MiniHitAction::OffsetReset => super::update_lyrics_offset(None),
        MiniHitAction::ShareLyrics => crate::native_lyrics_share::open_current_track_lyrics_share(),
        MiniHitAction::TogglePin => {
            rt.is_pinned = !rt.is_pinned;
            unsafe { let _ = SetWindowPos(rt.hwnd, if rt.is_pinned { HWND_TOPMOST } else { HWND_NOTOPMOST }, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
        }
        MiniHitAction::ReturnToNotch => super::return_to_notch(),
        MiniHitAction::SeekToSec(sec) => {
            let dur = get_current_media().duration;
            if dur > 0.1 { rt.anchor_pos = sec; rt.anchor_at = Instant::now(); dispatch_smtc_seek_ratio((sec / dur).clamp(0.0, 1.0) as f32); }
        }
        MiniHitAction::SeekRatio => {}
    }
}

fn lparam_dip(lp: LPARAM, scale: f32) -> (f32, f32) { ((lp.0 & 0xFFFF) as i16 as f32 / scale, ((lp.0 >> 16) & 0xFFFF) as i16 as f32 / scale) }

unsafe extern "system" fn wnd_proc(hwnd: HWND, msg: u32, wp: WPARAM, lp: LPARAM) -> LRESULT {
    let dirty = match msg {
        WM_APP_SYNC | WM_TIMER | WM_DISPLAYCHANGE | WM_DPICHANGED => true,
        WM_MOUSEMOVE => RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| {
            if !rt.tracking_leave { rt.tracking_leave = TrackMouseEvent(&mut TRACKMOUSEEVENT { cbSize: std::mem::size_of::<TRACKMOUSEEVENT>() as u32, dwFlags: TME_LEAVE, hwndTrack: hwnd, dwHoverTime: 0 }).is_ok(); }
            let (x, y) = lparam_dip(lp, rt.scale);
            rt.hover_pos = Some((x, y));
            if let Some(sr) = rt.active_slider { dispatch_smtc_seek_ratio(((x - sr.x) / sr.w.max(1.0)).clamp(0.0, 1.0)); }
            else if let Some((sx, sy, wx, wy)) = rt.dragging {
                let mut pt = POINT::default();
                if GetCursorPos(&mut pt).is_ok() { rt.custom_pos = Some((wx + pt.x - sx, wy + pt.y - sy)); }
            }
            true
        })),
        WM_MOUSELEAVE => RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| { rt.tracking_leave = false; rt.hover_pos = None; true })),
        WM_LBUTTONDOWN => RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| {
            let (x, y) = lparam_dip(lp, rt.scale);
            if let Some(hit) = rt.hits.iter().rev().find(|h| h.rect.contains(x, y)).cloned() {
                if hit.is_slider { rt.active_slider = Some(hit.rect); let _ = SetCapture(hwnd); dispatch_smtc_seek_ratio(((x - hit.rect.x) / hit.rect.w.max(1.0)).clamp(0.0, 1.0)); }
                else { execute_action(rt, hit.action); }
            } else if rt.last_bg_click.take().is_some_and(|(t, lx, ly)| t.elapsed() <= Duration::from_millis(350) && (x - lx).abs() < 6.0 && (y - ly).abs() < 6.0) {
                execute_action(rt, MiniHitAction::ToggleMode);
            } else {
                rt.last_bg_click = Some((Instant::now(), x, y));
                let (mut pt, mut rc) = (POINT::default(), RECT::default());
                if GetCursorPos(&mut pt).is_ok() && GetWindowRect(hwnd, &mut rc).is_ok() { rt.dragging = Some((pt.x, pt.y, rc.left, rc.top)); let _ = SetCapture(hwnd); }
            }
            true
        })),
        WM_LBUTTONUP => RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| {
            let changed = rt.active_slider.take().is_some() || rt.dragging.take().is_some();
            if changed { let _ = ReleaseCapture(); }
            changed
        })),
        WM_MOUSEWHEEL => RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|rt| {
            if rt.mode != MiniPlayerMode::Card { return false; }
            let delta = ((wp.0 >> 16) & 0xFFFF) as i16;
            rt.card_scroll_offset = (rt.card_scroll_offset + if delta < 0 { 1 } else { -1 }).clamp(-25, 25);
            rt.scroll_reset_at = Some(Instant::now() + Duration::from_secs(3));
            true
        })),
        WM_DESTROY => { let _ = KillTimer(hwnd, TIMER_ID); PostQuitMessage(0); false }
        _ => return DefWindowProcW(hwnd, msg, wp, lp),
    };
    if dirty { render_frame(); }
    LRESULT(0)
}
