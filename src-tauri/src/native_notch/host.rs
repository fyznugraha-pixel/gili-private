use std::cell::RefCell;
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, POINT, RECT, WPARAM};
use windows::Win32::UI::Input::KeyboardAndMouse::{GetAsyncKeyState, VK_LBUTTON};
use windows::Win32::UI::Shell::HDROP;
use windows::Win32::UI::WindowsAndMessaging::{
    DefWindowProcW, DestroyWindow, DispatchMessageW, GetCursorPos, GetMessageW, KillTimer,
    PostMessageW, PostQuitMessage, SetTimer, ShowWindow, TranslateMessage, MSG, SW_HIDE, WM_CHAR,
    WM_DESTROY, WM_DISPLAYCHANGE, WM_DPICHANGED, WM_KEYDOWN, WM_KILLFOCUS, WM_LBUTTONDOWN,
    WM_LBUTTONUP, WM_MOUSEMOVE, WM_MOUSEWHEEL, WM_TIMER,
};

use crate::media_lyrics_store::{get_current_lyrics, get_current_media};
use crate::native_d2d::{
    create_composited_overlay_window, enumerate_monitors, init_sta_and_dispatcher_queue,
    move_resize_topmost, resolve_monitor_by_id, D2dCompositionSurface, WM_APP_SYNC,
};
use crate::shared_sampler::SharedSampler;
use crate::widget_state::get_widget_state_snapshot;

use super::actions::{get_cached_hardware_state, poll_quick_hardware_state};
use super::audio_sessions::poll_audio_sessions;
use super::desktop_actions::{get_battery_status, get_privacy_status, is_foreground_fullscreen};
use super::dnd::{enable_drop_files, handle_drop_files};
use super::interaction::{
    handle_keydown, handle_lbutton_down, handle_lbutton_up, handle_mouse_leave, handle_mouse_move,
    handle_mouse_wheel, NotchUiState,
};
use super::layout::{compute_variant_metrics, compute_window_placement, resolve_notch_state};
use super::multi_monitor::sync_secondary_monitors;
use super::renderer::{render_notch, NotchRenderInput};
use super::slots::local_clock_now;
use super::text_input::{clear_input_focus, cursor_blink_visible, handle_char};

const WM_MOUSELEAVE: u32 = 0x02A3;
const WM_DROPFILES: u32 = 0x0233;
const TIMER_TICK_ID: usize = 1;

struct HostRuntime {
    hwnd: HWND, surface: D2dCompositionSurface, ui: NotchUiState, scale: f32, timer_ms: u32, win_rect: RECT,
}

thread_local! {
    static HOST_RUNTIME: RefCell<Option<HostRuntime>> = const { RefCell::new(None) };
}

pub fn start_host_thread() {
    std::thread::Builder::new().name("gili-native-notch-host".into()).spawn(|| {
        let Ok(_dq) = init_sta_and_dispatcher_queue() else { return; };
        let monitors = enumerate_monitors();
        let dpi = resolve_monitor_by_id(&monitors, None).map(|m| m.dpi).unwrap_or(96.0);
        let Ok(hwnd) = create_composited_overlay_window("GiliNativeNotchHost", "Gili Notch", Some(wnd_proc), 0, 0, 220, 32, false) else { return; };
        enable_drop_files(hwnd);
        super::set_host_hwnd(hwnd.0 as isize);

        let Ok(surface) = D2dCompositionSurface::new(hwnd, 220, 32, dpi) else {
            unsafe { let _ = DestroyWindow(hwnd); }
            return;
        };
        HOST_RUNTIME.with(|cell| {
            *cell.borrow_mut() = Some(HostRuntime {
                hwnd, surface, ui: NotchUiState::default(), scale: (dpi / 96.0).max(1.0), timer_ms: 250, win_rect: RECT::default(),
            });
        });
        unsafe { SetTimer(hwnd, TIMER_TICK_ID, 250, None); }
        spawn_telemetry_poller();
        render_host_frame();

        let mut msg = MSG::default();
        unsafe {
            while GetMessageW(&mut msg, HWND::default(), 0, 0).as_bool() {
                let _ = TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        HOST_RUNTIME.with(|cell| { *cell.borrow_mut() = None; });
        super::set_host_hwnd(0);
    }).ok();
}

pub fn post_sync(hwnd_raw: isize) {
    if hwnd_raw != 0 {
        unsafe { let _ = PostMessageW(HWND(hwnd_raw as *mut _), WM_APP_SYNC, WPARAM(0), LPARAM(0)); }
    }
}

fn spawn_telemetry_poller() {
    std::thread::Builder::new().name("gili-notch-telemetry".into()).spawn(|| {
        let mut last_hw = Instant::now() - Duration::from_secs(10);
        let mut last_priv = Instant::now() - Duration::from_secs(10);
        let mut last_audio = Instant::now() - Duration::from_secs(10);
        while super::get_host_hwnd() != 0 {
            super::update_cached_sys(SharedSampler::global().get_cached_or_sample());
            if last_hw.elapsed() >= Duration::from_secs(2) {
                last_hw = Instant::now();
                let _ = poll_quick_hardware_state();
                super::update_cached_battery(get_battery_status());
            }
            if last_priv.elapsed() >= Duration::from_millis(1500) {
                last_priv = Instant::now();
                let (cam, mic) = get_privacy_status();
                super::update_privacy_status(cam, mic);
            }
            if super::is_native_notch_expanded() && super::get_active_tab() == "volume_mixer" && last_audio.elapsed() >= Duration::from_millis(1200) {
                last_audio = Instant::now();
                super::update_cached_audio_sessions(poll_audio_sessions());
            }
            super::notify_native_notch_state_changed();
            std::thread::sleep(Duration::from_millis(900));
        }
    }).ok();
}

fn render_host_frame() {
    HOST_RUNTIME.with(|cell| {
        let mut borrow = cell.borrow_mut();
        let Some(rt) = borrow.as_mut() else { return; };

        let (snap, media, lyrics) = (get_widget_state_snapshot(), get_current_media(), get_current_lyrics().unwrap_or_default());
        let (sys, battery, hw, audio) = (super::cached_sys(), super::cached_battery(), get_cached_hardware_state(), super::cached_audio_sessions());
        let (cam, mic) = super::cached_privacy_status();
        let (active_tab, target_mon) = (super::get_active_tab(), super::get_target_monitor());

        if super::is_native_notch_expanded() && rt.ui.active_slider.is_none() && unsafe { GetAsyncKeyState(VK_LBUTTON.0 as i32) < 0 } {
            let mut pt = POINT::default();
            if unsafe { GetCursorPos(&mut pt).is_ok() } && (pt.x < rt.win_rect.left || pt.x > rt.win_rect.right || pt.y < rt.win_rect.top || pt.y > rt.win_rect.bottom) {
                super::collapse_native_notch();
                clear_input_focus(rt.hwnd, &mut rt.ui);
            }
        }

        let expanded = super::is_native_notch_expanded();
        let monitors = enumerate_monitors();
        let Some(mon) = resolve_monitor_by_id(&monitors, target_mon.as_deref()).cloned() else { return; };
        let variant = resolve_notch_state(&snap, &media, Some(&lyrics), expanded, &active_tab, false);
        let metrics = compute_variant_metrics(Some(&rt.surface), &snap, &media, &sys, battery, cam, mic, &variant);
        let (px, py, pw, ph) = compute_window_placement(&mon, &metrics, snap.appearance.top_offset);
        let hide_fs = !expanded && is_foreground_fullscreen(rt.hwnd);

        rt.scale = if mon.scale_factor > 0.0 { mon.scale_factor } else { 1.0 };
        rt.win_rect = RECT { left: px, top: py, right: px + pw as i32, bottom: py + ph as i32 };
        if hide_fs {
            unsafe { let _ = ShowWindow(rt.hwnd, SW_HIDE); }
        } else {
            move_resize_topmost(rt.hwnd, px, py, pw as i32, ph as i32, true);
        }
        let _ = rt.surface.resize(pw, ph, mon.dpi);

        let now_ms = SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis() as u64).unwrap_or(0);
        let input = NotchRenderInput {
            snap: &snap, media: &media, lyrics: &lyrics, sys: &sys, battery, hw, audio_sessions: &audio,
            variant: &variant, metrics: &metrics, hover_pos: rt.ui.hover_pos, now_ms,
            now_mins: local_clock_now().mins_of_day, focused_input: rt.ui.focused_input,
            input_buffer: &rt.ui.input_buffer, cursor_blink: cursor_blink_visible(now_ms),
            selected_note_id: rt.ui.selected_note_id.as_deref(), cam_active: cam, mic_active: mic,
        };
        rt.ui.hit_regions = render_notch(&mut rt.surface, &input);
        rt.ui.body_rect = metrics.body_rect();
        rt.ui.variant = Some(variant);

        let want_ms = if media.is_playing || rt.ui.active_slider.is_some() { 33 } else if expanded || rt.ui.focused_input.is_some() { 250 } else { 500 };
        if want_ms != rt.timer_ms {
            rt.timer_ms = want_ms;
            unsafe { SetTimer(rt.hwnd, TIMER_TICK_ID, want_ms, None); }
        }
        sync_secondary_monitors(&monitors, target_mon.as_deref(), &snap, &media, &lyrics, &sys, battery, cam, mic);
    });
}

fn lparam_dip(lp: LPARAM, scale: f32) -> (f32, f32) {
    ((lp.0 & 0xFFFF) as i16 as f32 / scale, ((lp.0 >> 16) & 0xFFFF) as i16 as f32 / scale)
}

unsafe extern "system" fn wnd_proc(hwnd: HWND, msg: u32, wp: WPARAM, lp: LPARAM) -> LRESULT {
    let dirty = match msg {
        WM_APP_SYNC | WM_TIMER | WM_DISPLAYCHANGE | WM_DPICHANGED => true,
        WM_MOUSEMOVE => HOST_RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|r| {
            let (x, y) = lparam_dip(lp, r.scale);
            handle_mouse_move(hwnd, &mut r.ui, x, y)
        })),
        WM_MOUSELEAVE => HOST_RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|r| handle_mouse_leave(&mut r.ui))),
        WM_LBUTTONDOWN => HOST_RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|r| {
            let (x, y) = lparam_dip(lp, r.scale);
            handle_lbutton_down(hwnd, &mut r.ui, x, y)
        })),
        WM_LBUTTONUP => HOST_RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|r| handle_lbutton_up(&mut r.ui))),
        WM_MOUSEWHEEL => HOST_RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|r| handle_mouse_wheel(&r.ui, ((wp.0 >> 16) & 0xFFFF) as i16))),
        WM_DROPFILES => handle_drop_files(HDROP(wp.0 as *mut _)),
        WM_CHAR => HOST_RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|r| handle_char(hwnd, &mut r.ui, wp.0 as u32))),
        WM_KEYDOWN => HOST_RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|r| handle_keydown(hwnd, &mut r.ui, wp.0 as u16))),
        WM_KILLFOCUS => HOST_RUNTIME.with(|c| c.borrow_mut().as_mut().is_some_and(|r| { clear_input_focus(hwnd, &mut r.ui); true })),
        WM_DESTROY => { let _ = KillTimer(hwnd, TIMER_TICK_ID); PostQuitMessage(0); false }
        _ => return DefWindowProcW(hwnd, msg, wp, lp),
    };
    if dirty { render_host_frame(); }
    LRESULT(0)
}
