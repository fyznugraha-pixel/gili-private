use std::cell::RefCell;
use std::time::{Duration, Instant};

use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, POINT, WPARAM};
use windows::Win32::UI::Input::KeyboardAndMouse::{TrackMouseEvent, TME_LEAVE, TRACKMOUSEEVENT};
use windows::Win32::UI::WindowsAndMessaging::{
    DefWindowProcW, DestroyWindow, DispatchMessageW, GetCursorPos, GetMessageW, KillTimer,
    PostMessageW, PostQuitMessage, SetTimer, ShowWindow, TranslateMessage, MSG, SW_HIDE,
    WM_DESTROY, WM_DISPLAYCHANGE, WM_DPICHANGED, WM_LBUTTONDOWN, WM_MOUSEMOVE, WM_TIMER,
};

use crate::native_d2d::{
    create_composited_overlay_window, enumerate_monitors, init_sta_and_dispatcher_queue,
    move_resize_topmost, resolve_monitor_by_id, D2dCompositionSurface, RectF, Rgba, TextAlign,
    TextStyle, WM_APP_SYNC,
};
use crate::native_notch::actions::{get_cached_hardware_state, poll_quick_hardware_state};
use crate::native_notch::desktop_actions::{get_battery_status, is_foreground_fullscreen};
use crate::widget_state::get_widget_state_snapshot;

use super::apps::{activate_or_launch_app, get_cached_dock_apps, refresh_dock_apps_cache, DockAppItem};
use super::layout::{compute_dock_layout, format_dock_clock, DockHitAction, DockLayout};
use super::multi_monitor::{shutdown_secondary_monitors, sync_secondary_monitors};
use super::renderer::render_dock;

const WM_MOUSELEAVE: u32 = 0x02A3;
const TIMER_ID: usize = 1;

struct HostRt {
    hwnd: HWND, surface: D2dCompositionSurface, scale: f32, timer_ms: u32, hover: Option<(f32, f32)>,
    tracking: bool, layout: Option<DockLayout>, apps: Vec<DockAppItem>, battery: Option<(bool, u8)>,
}

thread_local! { static HOST_RT: RefCell<Option<HostRt>> = const { RefCell::new(None) }; }

pub fn start_host_thread() {
    std::thread::Builder::new().name("gili-native-navbar-host".into()).spawn(|| {
        let Ok(_dq) = init_sta_and_dispatcher_queue() else { return; };
        let dpi = resolve_monitor_by_id(&enumerate_monitors(), None).map(|m| m.dpi).unwrap_or(96.0);
        let Ok(hwnd) = create_composited_overlay_window("GiliNativeNavbarHost", "Gili Navbar", Some(wnd_proc), 0, 0, 480, 56, false) else { return; };
        super::set_host_hwnd(hwnd.0 as isize);
        let Ok(surface) = D2dCompositionSurface::new(hwnd, 480, 56, dpi) else { unsafe { let _ = DestroyWindow(hwnd); } return; };
        HOST_RT.with(|c| *c.borrow_mut() = Some(HostRt {
            hwnd, surface, scale: (dpi / 96.0).max(1.0), timer_ms: 500, hover: None,
            tracking: false, layout: None, apps: Vec::new(), battery: get_battery_status(),
        }));
        unsafe { SetTimer(hwnd, TIMER_ID, 500, None); }
        spawn_poller();
        render_frame();
        let mut msg = MSG::default();
        unsafe { while GetMessageW(&mut msg, HWND::default(), 0, 0).as_bool() { let _ = TranslateMessage(&msg); DispatchMessageW(&msg); } }
        HOST_RT.with(|c| *c.borrow_mut() = None);
        super::set_host_hwnd(0);
    }).ok();
}

pub fn post_sync(hwnd_raw: isize) {
    if hwnd_raw != 0 { unsafe { let _ = PostMessageW(HWND(hwnd_raw as *mut _), WM_APP_SYNC, WPARAM(0), LPARAM(0)); } }
}

fn spawn_poller() {
    std::thread::Builder::new().name("gili-navbar-poller".into()).spawn(|| {
        let mut last_hw = Instant::now() - Duration::from_secs(10);
        while super::get_host_hwnd() != 0 {
            if super::get_navbar_config().enabled {
                let changed = refresh_dock_apps_cache();
                if last_hw.elapsed() >= Duration::from_secs(2) {
                    last_hw = Instant::now();
                    let _ = poll_quick_hardware_state();
                    super::update_cached_battery(get_battery_status());
                }
                if changed { super::notify_navbar_state_changed(); }
            }
            std::thread::sleep(Duration::from_millis(900));
        }
    }).ok();
}

fn render_frame() {
    HOST_RT.with(|cell| {
        let mut borrow = cell.borrow_mut();
        let Some(rt) = borrow.as_mut() else { return; };
        let (cfg, mons, snap, hw) = (super::get_navbar_config(), enumerate_monitors(), get_widget_state_snapshot(), get_cached_hardware_state());
        let bat = super::cached_battery().or(rt.battery);
        rt.battery = bat;
        let (apps, unread) = (get_cached_dock_apps(), snap.notifications.iter().filter(|n| !n.read).count());
        let (time_txt, date_txt) = format_dock_clock(&cfg, &snap.language);
        let vol_pct = (hw.volume * 100.0).round().clamp(0.0, 100.0) as u8;

        sync_secondary_monitors(&mons, &cfg, &snap.appearance, &apps, vol_pct, hw.muted, bat, unread, &time_txt, &date_txt);
        if !cfg.enabled { unsafe { let _ = ShowWindow(rt.hwnd, SW_HIDE); } return; }
        let Some(mon) = resolve_monitor_by_id(&mons, None).cloned() else { return; };
        rt.scale = if mon.scale_factor > 0.0 { mon.scale_factor } else { 1.0 };

        let want_ms = if cfg.auto_hide { 200 } else { 500 };
        if want_ms != rt.timer_ms { rt.timer_ms = want_ms; unsafe { SetTimer(rt.hwnd, TIMER_ID, want_ms, None); } }

        let t_st = TextStyle { font_family: "Segoe UI", font_size: 11.5, bold: true, color: Rgba::WHITE, align: TextAlign::Left, ellipsis: false };
        let d_st = TextStyle { font_family: "Segoe UI", font_size: 9.5, bold: false, color: Rgba::WHITE, align: TextAlign::Left, ellipsis: false };
        let clock_w = rt.surface.measure_text_width(&time_txt, &t_st).max(rt.surface.measure_text_width(&date_txt, &d_st));
        let vol_w = rt.surface.measure_text_width(&format!("{vol_pct}%"), &t_st);
        let layout = compute_dock_layout(&mon, &cfg, &apps, vol_pct, hw.muted, bat, unread, time_txt, date_txt, clock_w, vol_w);

        let mut auto_hidden = false;
        if cfg.auto_hide && rt.hover.is_none() && !crate::native_flyout::is_native_flyout_open() {
            let mut pt = POINT::default();
            if unsafe { GetCursorPos(&mut pt).is_ok() } {
                auto_hidden = !match cfg.position.as_str() {
                    "top" => pt.y <= mon.y + 4, "left" => pt.x <= mon.x + 4,
                    "right" => pt.x >= mon.x + mon.width - 4, _ => pt.y >= mon.y + mon.height - 4,
                };
            }
        }
        if auto_hidden || is_foreground_fullscreen(rt.hwnd) {
            unsafe { let _ = ShowWindow(rt.hwnd, SW_HIDE); }
            rt.layout = Some(layout); rt.apps = apps; return;
        }
        move_resize_topmost(rt.hwnd, layout.win_x, layout.win_y, layout.win_w as i32, layout.win_h as i32, true);
        let _ = rt.surface.resize(layout.win_w, layout.win_h, mon.dpi);
        render_dock(&mut rt.surface, &cfg, &snap.appearance, &layout, &apps, rt.hover);
        rt.layout = Some(layout); rt.apps = apps;
    });
}

fn handle_click(rt: &HostRt, x: f32, y: f32) {
    let (Some(layout), cfg) = (rt.layout.as_ref(), super::get_navbar_config()) else { return };
    let Some(act) = layout.hit_test(x, y) else { return };
    match act {
        DockHitAction::AppItem(idx) => {
            crate::native_flyout::close_native_flyout();
            if let Some(app) = rt.apps.get(idx) { activate_or_launch_app(app); }
        }
        DockHitAction::SystemButton("task_view") => {
            crate::native_flyout::close_native_flyout();
            crate::navbar_window::switch_virtual_desktop("task_view".into());
        }
        DockHitAction::SystemButton(target) => {
            let r = layout.hit_rect(act).unwrap_or(RectF::new(x, y, 40.0, 40.0));
            let trig = (layout.win_x as f64 + (r.x * rt.scale) as f64, layout.win_y as f64 + (r.y * rt.scale) as f64, (r.w * rt.scale) as f64, (r.h * rt.scale) as f64);
            let theme = if cfg.style == "liquid" { "liquid" } else { "solid" };
            let use_gili = match target {
                "start" => cfg.use_gili_start, "search" => cfg.use_gili_search, "quicksettings" => cfg.use_gili_quick_settings,
                "volume" => cfg.use_gili_volume_output, "notificationscalendar" => cfg.use_gili_notifications_calendar, "tray" => cfg.use_gili_tray, _ => false,
            };
            if use_gili {
                crate::native_flyout::toggle_native_flyout(target, Some(trig), Some(&cfg.position), Some(theme));
            } else if target == "tray" {
                let sr = crate::windows_tray_overflow::ScreenAnchorRect {
                    left: trig.0.round() as i32, top: trig.1.round() as i32,
                    right: (trig.0 + trig.2).round() as i32, bottom: (trig.1 + trig.3).round() as i32,
                };
                crate::windows_tray_overflow::toggle_native_system_tray_overflow(Some(sr), rt.scale as f64, Some(cfg.position));
            } else {
                match target {
                    "start" => crate::navbar_window::trigger_start_menu(),
                    "search" => crate::navbar_window::trigger_windows_search(),
                    "quicksettings" => crate::navbar_window::trigger_quick_settings(),
                    "volume" => crate::navbar_window::trigger_volume_flyout(),
                    "notificationscalendar" => crate::navbar_window::trigger_notification_center(),
                    _ => {}
                }
            }
        }
    }
}

unsafe extern "system" fn wnd_proc(hwnd: HWND, msg: u32, wp: WPARAM, lp: LPARAM) -> LRESULT {
    let dirty = match msg {
        WM_APP_SYNC | WM_TIMER | WM_DISPLAYCHANGE | WM_DPICHANGED => true,
        WM_MOUSEMOVE => HOST_RT.with(|c| c.borrow_mut().as_mut().is_some_and(|r| {
            if !r.tracking {
                let mut tme = TRACKMOUSEEVENT { cbSize: std::mem::size_of::<TRACKMOUSEEVENT>() as u32, dwFlags: TME_LEAVE, hwndTrack: hwnd, dwHoverTime: 0 };
                if TrackMouseEvent(&mut tme).is_ok() { r.tracking = true; }
            }
            r.hover = Some(((lp.0 & 0xFFFF) as i16 as f32 / r.scale, ((lp.0 >> 16) & 0xFFFF) as i16 as f32 / r.scale));
            true
        })),
        WM_MOUSELEAVE => HOST_RT.with(|c| c.borrow_mut().as_mut().is_some_and(|r| { r.tracking = false; r.hover = None; true })),
        WM_LBUTTONDOWN => HOST_RT.with(|c| c.borrow().as_ref().is_some_and(|r| {
            handle_click(r, (lp.0 & 0xFFFF) as i16 as f32 / r.scale, ((lp.0 >> 16) & 0xFFFF) as i16 as f32 / r.scale);
            true
        })),
        WM_DESTROY => { shutdown_secondary_monitors(); let _ = KillTimer(hwnd, TIMER_ID); PostQuitMessage(0); false }
        _ => return DefWindowProcW(hwnd, msg, wp, lp),
    };
    if dirty { render_frame(); }
    LRESULT(0)
}
