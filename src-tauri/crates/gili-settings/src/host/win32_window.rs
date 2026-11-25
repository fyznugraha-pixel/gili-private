use crate::host::controller::{SettingsController, WindowCmd};
use crate::host::{HostCommand, NativeSettingsAction, SharedHostInner};
use crate::model::{SettingsHitMap, SettingsWindowState};
use crate::renderer::paint_settings_window;
use gili_native_gfx::{DCompSurface, GfxDevice};
use std::cell::RefCell;
use std::rc::Rc;
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex, Once};
use windows::core::w;
use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, POINT, RECT, WPARAM};
use windows::Win32::Graphics::Gdi::{
    GetMonitorInfoW, MonitorFromPoint, MonitorFromWindow, ScreenToClient, MONITORINFO,
    MONITOR_DEFAULTTOPRIMARY, MONITOR_DEFAULTTONEAREST,
};
use windows::Win32::System::Com::{CoInitializeEx, CoUninitialize, COINIT_APARTMENTTHREADED};
use windows::Win32::System::LibraryLoader::GetModuleHandleW;
use windows::Win32::System::Threading::GetCurrentThreadId;
use windows::Win32::UI::HiDpi::{GetDpiForMonitor, GetDpiForWindow, MDT_EFFECTIVE_DPI};
use windows::Win32::UI::Input::KeyboardAndMouse::{
    ReleaseCapture, SetCapture, TrackMouseEvent, TME_LEAVE, TRACKMOUSEEVENT,
};
use windows::Win32::UI::WindowsAndMessaging::{
    CreateWindowExW, DefWindowProcW, DestroyWindow, DispatchMessageW, GetClientRect, GetWindowRect,
    IsIconic, IsZoomed, KillTimer, LoadCursorW, MsgWaitForMultipleObjects, PeekMessageW,
    PostThreadMessageW, RegisterClassW, SendMessageW, SetCursor, SetForegroundWindow, SetTimer,
    SetWindowPos, ShowWindow, TranslateMessage, CS_DBLCLKS, CS_HREDRAW, CS_VREDRAW, HTBOTTOM,
    HTBOTTOMLEFT, HTBOTTOMRIGHT, HTCAPTION, HTCLIENT, HTLEFT, HTRIGHT, HTTOP, HTTOPLEFT,
    HTTOPRIGHT, IDC_ARROW, IDC_HAND, MINMAXINFO, MSG, NCCALCSIZE_PARAMS, PM_REMOVE, QS_ALLINPUT,
    SIZE_MINIMIZED, SWP_FRAMECHANGED, SWP_NOMOVE, SWP_NOSIZE, SWP_NOZORDER, SWP_SHOWWINDOW,
    SW_HIDE, SW_MAXIMIZE, SW_MINIMIZE, SW_RESTORE, SW_SHOW, WM_CAPTURECHANGED, WM_CHAR, WM_CLOSE,
    WM_DESTROY, WM_DPICHANGED, WM_ENTERSIZEMOVE, WM_EXITSIZEMOVE, WM_GETMINMAXINFO,
    WM_LBUTTONDBLCLK, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_MOUSEMOVE, WM_MOUSEWHEEL, WM_NCCALCSIZE,
    WM_NCHITTEST, WM_NCLBUTTONDOWN, WM_NULL, WM_SETCURSOR, WM_SIZE, WM_TIMER, WNDCLASSW,
    WS_CLIPCHILDREN, WS_CLIPSIBLINGS, WS_EX_APPWINDOW, WS_EX_NOREDIRECTIONBITMAP, WS_MAXIMIZEBOX,
    WS_MINIMIZEBOX, WS_POPUP, WS_THICKFRAME,
};

const WM_MOUSELEAVE: u32 = 0x02A3;

static REGISTER_CLASS: Once = Once::new();
const LIVE_RESIZE_TIMER_ID: usize = 1;

struct ComGuard(bool);

impl ComGuard {
    fn init() -> Self {
        let ok = unsafe { CoInitializeEx(None, COINIT_APARTMENTTHREADED).is_ok() };
        Self(ok)
    }
}

impl Drop for ComGuard {
    fn drop(&mut self) {
        if self.0 {
            unsafe { CoUninitialize() };
        }
    }
}

struct GfxState {
    device: Option<GfxDevice>,
    surface: Option<DCompSurface>,
}

impl GfxState {
    fn recreate(&mut self, hwnd: HWND, w: u32, h: u32, dpi: f32) -> bool {
        if let (Some(old_surf), Some(old_dev)) = (self.surface.take(), self.device.as_ref()) {
            old_surf.release_for_recreate(old_dev);
        }
        self.device = None;
        let Ok(new_dev) = GfxDevice::new() else {
            return false;
        };
        let Ok(new_surf) = DCompSurface::create(&new_dev, hwnd, w, h, dpi) else {
            return false;
        };
        self.device = Some(new_dev);
        self.surface = Some(new_surf);
        true
    }

    fn teardown(&mut self) {
        if let (Some(old_surf), Some(old_dev)) = (self.surface.take(), self.device.as_ref()) {
            old_surf.release_for_recreate(old_dev);
        }
        self.surface = None;
        self.device = None;
    }
}

struct ThreadWindowContext {
    shared: Arc<Mutex<SharedHostInner>>,
    controller: SettingsController,
    hits: SettingsHitMap,
    dpi: f32,
    width_px: u32,
    height_px: u32,
    size_dirty: bool,
    is_minimized: bool,
    tracking_leave: bool,
    dirty: bool,
    cursor_hand: bool,
    should_quit: bool,
}

thread_local! {
    static ACTIVE_CTX: RefCell<Option<Rc<RefCell<ThreadWindowContext>>>> = const { RefCell::new(None) };
    static ACTIVE_GFX: RefCell<Option<Rc<RefCell<GfxState>>>> = const { RefCell::new(None) };
}

struct TlsCtxGuard;

impl Drop for TlsCtxGuard {
    fn drop(&mut self) {
        ACTIVE_GFX.with(|g| *g.borrow_mut() = None);
        ACTIVE_CTX.with(|c| *c.borrow_mut() = None);
    }
}

pub fn post_wake(tid: u32) {
    unsafe {
        let _ = PostThreadMessageW(tid, WM_NULL, WPARAM(0), LPARAM(0));
    }
}

fn emit_action(shared: &Arc<Mutex<SharedHostInner>>, action: NativeSettingsAction) {
    let cb = shared.lock().ok().and_then(|g| g.on_action.clone());
    if let Some(f) = cb {
        f(action);
    }
}

fn render_if_needed(
    hwnd: HWND,
    ctx_rc: &Rc<RefCell<ThreadWindowContext>>,
    gfx_rc: &Rc<RefCell<GfxState>>,
    shared: &Arc<Mutex<SharedHostInner>>,
) {
    let Ok(mut gfx) = gfx_rc.try_borrow_mut() else {
        return;
    };

    let (is_minimized, resize_req) = {
        let Ok(mut c) = ctx_rc.try_borrow_mut() else {
            return;
        };
        if c.is_minimized {
            return;
        }
        let req = if c.size_dirty {
            c.size_dirty = false;
            Some((c.width_px.max(1), c.height_px.max(1), c.dpi))
        } else {
            None
        };
        (c.is_minimized, req)
    };
    if is_minimized {
        return;
    }

    if let Some((w_px, h_px, cur_dpi)) = resize_req {
        let mut need_recreate = false;
        {
            let gfx_inner = &mut *gfx;
            if let (Some(surf), Some(dev)) = (gfx_inner.surface.as_mut(), gfx_inner.device.as_ref()) {
                match surf.resize(dev, w_px, h_px, cur_dpi) {
                    Ok(true) => need_recreate = true,
                    Ok(false) => {}
                    Err(err) => eprintln!("[gili-settings] Resize error: {err}"),
                }
            }
        }
        if need_recreate {
            let _ = gfx.recreate(hwnd, w_px, h_px, cur_dpi);
        }
        if let Ok(mut c) = ctx_rc.try_borrow_mut() {
            c.dirty = true;
        }
    }

    let should_render = {
        let Ok(mut c) = ctx_rc.try_borrow_mut() else {
            return;
        };
        if c.dirty {
            c.dirty = false;
            true
        } else {
            false
        }
    };
    if !should_render {
        return;
    }

    let state_snapshot: SettingsWindowState = match shared.lock() {
        Ok(g) => g.state.clone(),
        Err(_) => return,
    };

    let mut lost = false;
    {
        let gfx_inner = &mut *gfx;
        if let (Some(surf), Some(dev)) = (gfx_inner.surface.as_mut(), gfx_inner.device.as_ref()) {
            match surf.render_frame(dev, |canvas, lw, lh| {
                paint_settings_window(canvas, lw, lh, &state_snapshot)
            }) {
                Ok((hit_map, device_lost)) => {
                    let max_scroll = hit_map.max_scroll_y;
                    let max_sb_scroll = hit_map.max_sidebar_scroll_y;
                    if let Ok(mut c) = ctx_rc.try_borrow_mut() {
                        c.hits = hit_map;
                    }
                    let mut scroll_clamped = false;
                    if let Ok(mut g) = shared.lock() {
                        if g.state.scroll_y > max_scroll {
                            g.state.scroll_y = max_scroll;
                            scroll_clamped = true;
                        }
                        if g.state.sidebar_scroll_y > max_sb_scroll {
                            g.state.sidebar_scroll_y = max_sb_scroll;
                            scroll_clamped = true;
                        }
                    }
                    if scroll_clamped {
                        if let Ok(mut c) = ctx_rc.try_borrow_mut() {
                            c.dirty = true;
                        }
                    }
                    lost = device_lost;
                }
                Err(err) => eprintln!("[gili-settings] Render error: {err}"),
            }
        }
    }

    if lost {
        let (w_px, h_px, cur_dpi) = {
            let Ok(c) = ctx_rc.try_borrow() else {
                return;
            };
            (c.width_px.max(1), c.height_px.max(1), c.dpi)
        };
        if gfx.recreate(hwnd, w_px, h_px, cur_dpi) {
            if let Ok(mut c) = ctx_rc.try_borrow_mut() {
                c.dirty = true;
            }
        }
    }
}

fn run_window_cmd(
    hwnd: HWND,
    ctx_rc: &Rc<RefCell<ThreadWindowContext>>,
    shared: &Arc<Mutex<SharedHostInner>>,
    cmd: WindowCmd,
) {
    match cmd {
        WindowCmd::DragMove => unsafe {
            let _ = ReleaseCapture();
            let _ = SendMessageW(hwnd, WM_NCLBUTTONDOWN, WPARAM(HTCAPTION as usize), LPARAM(0));
        },
        WindowCmd::Minimize => unsafe {
            let _ = ShowWindow(hwnd, SW_MINIMIZE);
        },
        WindowCmd::ToggleMaximize => unsafe {
            let zoomed = IsZoomed(hwnd).as_bool();
            let _ = ShowWindow(hwnd, if zoomed { SW_RESTORE } else { SW_MAXIMIZE });
            if let Ok(mut g) = shared.lock() {
                g.state.is_maximized = !zoomed;
            }
        },
        WindowCmd::Close => {
            if let Ok(mut c) = ctx_rc.try_borrow_mut() {
                c.should_quit = true;
            }
        }
        WindowCmd::CaptureMouse => unsafe {
            SetCapture(hwnd);
        },
        WindowCmd::ReleaseCapture => unsafe {
            let _ = ReleaseCapture();
        },
    }
}

unsafe extern "system" fn wnd_proc(
    hwnd: HWND,
    msg: u32,
    wparam: WPARAM,
    lparam: LPARAM,
) -> LRESULT {
    if msg == WM_NCCALCSIZE && wparam.0 != 0 {
        if IsZoomed(hwnd).as_bool() {
            let mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            let mut mi = MONITORINFO {
                cbSize: std::mem::size_of::<MONITORINFO>() as u32,
                ..Default::default()
            };
            if GetMonitorInfoW(mon, &mut mi).as_bool() {
                let params = &mut *(lparam.0 as *mut NCCALCSIZE_PARAMS);
                params.rgrc[0] = mi.rcWork;
            }
        }
        return LRESULT(0);
    }

    let Some(ctx_rc) = ACTIVE_CTX.with(|c| c.borrow().clone()) else {
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    };

    if msg == WM_TIMER && wparam.0 == LIVE_RESIZE_TIMER_ID {
        if let Some(gfx_rc) = ACTIVE_GFX.with(|g| g.borrow().clone()) {
            let shared_opt = ctx_rc.try_borrow().ok().map(|c| Arc::clone(&c.shared));
            if let Some(shared) = shared_opt {
                render_if_needed(hwnd, &ctx_rc, &gfx_rc, &shared);
            }
        }
        return LRESULT(0);
    }

    let mut deferred_dpi_rect: Option<RECT> = None;
    let mut deferred_cmd: Option<(Arc<Mutex<SharedHostInner>>, WindowCmd)> = None;
    let mut deferred_emit: Option<(Arc<Mutex<SharedHostInner>>, NativeSettingsAction)> = None;
    let mut track_leave = false;
    let mut start_resize_timer = false;
    let mut stop_resize_timer = false;

    let result = {
        let Ok(mut ctx) = ctx_rc.try_borrow_mut() else {
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        };
        let sf = (ctx.dpi / 96.0).max(1.0);

        match msg {
            WM_GETMINMAXINFO => {
                let mmi = &mut *(lparam.0 as *mut MINMAXINFO);
                mmi.ptMinTrackSize.x = (680.0 * sf).round() as i32;
                mmi.ptMinTrackSize.y = (480.0 * sf).round() as i32;
                let mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                let mut mi = MONITORINFO {
                    cbSize: std::mem::size_of::<MONITORINFO>() as u32,
                    ..Default::default()
                };
                if GetMonitorInfoW(mon, &mut mi).as_bool() {
                    let wk = mi.rcWork;
                    let rc = mi.rcMonitor;
                    mmi.ptMaxPosition.x = wk.left - rc.left;
                    mmi.ptMaxPosition.y = wk.top - rc.top;
                    mmi.ptMaxSize.x = wk.right - wk.left;
                    mmi.ptMaxSize.y = wk.bottom - wk.top;
                }
                Some(LRESULT(0))
            }
            WM_NCHITTEST => {
                if !IsZoomed(hwnd).as_bool() {
                    let mut wr = RECT::default();
                    if GetWindowRect(hwnd, &mut wr).is_ok() {
                        let sx = (lparam.0 & 0xFFFF) as i16 as i32;
                        let sy = ((lparam.0 >> 16) & 0xFFFF) as i16 as i32;
                        let b = (6.0 * sf).round() as i32;
                        let left = sx < wr.left + b;
                        let right = sx >= wr.right - b;
                        let top = sy < wr.top + b;
                        let bottom = sy >= wr.bottom - b;
                        let code = match (left, right, top, bottom) {
                            (true, false, true, false) => Some(HTTOPLEFT),
                            (false, true, true, false) => Some(HTTOPRIGHT),
                            (true, false, false, true) => Some(HTBOTTOMLEFT),
                            (false, true, false, true) => Some(HTBOTTOMRIGHT),
                            (true, false, false, false) => Some(HTLEFT),
                            (false, true, false, false) => Some(HTRIGHT),
                            (false, false, true, false) => Some(HTTOP),
                            (false, false, false, true) => Some(HTBOTTOM),
                            _ => None,
                        };
                        if let Some(hit) = code {
                            return LRESULT(hit as isize);
                        }
                    }
                }
                Some(LRESULT(HTCLIENT as isize))
            }
            WM_SETCURSOR => {
                if (lparam.0 & 0xFFFF) as u32 == HTCLIENT {
                    let id = if ctx.cursor_hand { IDC_HAND } else { IDC_ARROW };
                    if let Ok(cur) = LoadCursorW(None, id) {
                        SetCursor(cur);
                        return LRESULT(1);
                    }
                }
                None
            }
            WM_ENTERSIZEMOVE => {
                start_resize_timer = true;
                Some(LRESULT(0))
            }
            WM_EXITSIZEMOVE => {
                stop_resize_timer = true;
                ctx.dirty = true;
                Some(LRESULT(0))
            }
            WM_SIZE => {
                let mut cr = RECT::default();
                let size_type = wparam.0 as u32;
                let has_rect = GetClientRect(hwnd, &mut cr).is_ok();
                let raw_w = if has_rect { cr.right - cr.left } else { 0 };
                let raw_h = if has_rect { cr.bottom - cr.top } else { 0 };
                if size_type == SIZE_MINIMIZED || raw_w <= 0 || raw_h <= 0 {
                    ctx.is_minimized = true;
                } else {
                    ctx.is_minimized = false;
                    let nw = raw_w as u32;
                    let nh = raw_h as u32;
                    if nw != ctx.width_px || nh != ctx.height_px {
                        ctx.width_px = nw;
                        ctx.height_px = nh;
                        ctx.size_dirty = true;
                    }
                    let zoomed = IsZoomed(hwnd).as_bool();
                    if let Ok(mut g) = ctx.shared.lock() {
                        g.state.is_maximized = zoomed;
                    }
                    ctx.dirty = true;
                }
                Some(LRESULT(0))
            }
            WM_DPICHANGED => {
                let new_dpi = ((wparam.0 & 0xFFFF) as u32).max(96) as f32;
                ctx.dpi = new_dpi;
                deferred_dpi_rect = Some(*(lparam.0 as *const RECT));
                ctx.size_dirty = true;
                ctx.dirty = true;
                Some(LRESULT(0))
            }
            WM_MOUSEMOVE => {
                if !ctx.tracking_leave {
                    ctx.tracking_leave = true;
                    track_leave = true;
                }
                let lx = (lparam.0 & 0xFFFF) as i16 as f32 / sf;
                let ly = ((lparam.0 >> 16) & 0xFFFF) as i16 as f32 / sf;
                let shared = Arc::clone(&ctx.shared);
                let hits_ptr: *const SettingsHitMap = &ctx.hits;
                let (changed, hand) = if let Ok(mut g) = shared.lock() {
                    ctx.controller.handle_mouse_move(lx, ly, &*hits_ptr, &mut g.state)
                } else {
                    (false, false)
                };
                ctx.cursor_hand = hand;
                if changed {
                    ctx.dirty = true;
                }
                Some(LRESULT(0))
            }
            WM_MOUSELEAVE => {
                ctx.tracking_leave = false;
                ctx.cursor_hand = false;
                let shared = Arc::clone(&ctx.shared);
                if let Ok(mut g) = shared.lock() {
                    if ctx.controller.handle_mouse_leave(&mut g.state) {
                        ctx.dirty = true;
                    }
                }
                Some(LRESULT(0))
            }
            WM_LBUTTONDBLCLK => {
                let lx = (lparam.0 & 0xFFFF) as i16 as f32 / sf;
                let ly = ((lparam.0 >> 16) & 0xFFFF) as i16 as f32 / sf;
                if let Some(hit) = ctx.hits.hit_test(lx, ly) {
                    if matches!(hit.action, crate::model::HitAction::DragTitlebar) {
                        deferred_cmd = Some((Arc::clone(&ctx.shared), WindowCmd::ToggleMaximize));
                        ctx.dirty = true;
                    }
                }
                Some(LRESULT(0))
            }
            WM_LBUTTONDOWN => {
                let lx = (lparam.0 & 0xFFFF) as i16 as f32 / sf;
                let ly = ((lparam.0 >> 16) & 0xFFFF) as i16 as f32 / sf;
                let shared = Arc::clone(&ctx.shared);
                let hits_ptr: *const SettingsHitMap = &ctx.hits;
                let outcome = if let Ok(mut g) = shared.lock() {
                    ctx.controller.handle_left_down(lx, ly, &*hits_ptr, &mut g.state)
                } else {
                    Default::default()
                };
                if let Some(wcmd) = outcome.window_cmd {
                    deferred_cmd = Some((Arc::clone(&shared), wcmd));
                }
                if let Some(act) = outcome.action {
                    deferred_emit = Some((shared, act));
                }
                if outcome.needs_redraw {
                    ctx.dirty = true;
                }
                Some(LRESULT(0))
            }
            WM_LBUTTONUP => {
                let shared = Arc::clone(&ctx.shared);
                let outcome = if let Ok(g) = shared.lock() {
                    ctx.controller.handle_left_up(&g.state)
                } else {
                    Default::default()
                };
                if let Some(wcmd) = outcome.window_cmd {
                    deferred_cmd = Some((Arc::clone(&shared), wcmd));
                }
                if let Some(act) = outcome.action {
                    deferred_emit = Some((shared, act));
                }
                if outcome.needs_redraw {
                    ctx.dirty = true;
                }
                Some(LRESULT(0))
            }
            WM_CAPTURECHANGED => {
                if ctx.controller.cancel_slider() {
                    ctx.dirty = true;
                }
                Some(LRESULT(0))
            }
            WM_MOUSEWHEEL => {
                let delta = ((wparam.0 >> 16) & 0xFFFF) as i16 as i32;
                let mut pt = POINT {
                    x: (lparam.0 & 0xFFFF) as i16 as i32,
                    y: ((lparam.0 >> 16) & 0xFFFF) as i16 as i32,
                };
                let _ = ScreenToClient(hwnd, &mut pt);
                let lx = pt.x as f32 / sf;
                let ly = pt.y as f32 / sf;
                let shared = Arc::clone(&ctx.shared);
                let hits_ptr: *const SettingsHitMap = &ctx.hits;
                if let Ok(mut g) = shared.lock() {
                    if ctx.controller.handle_wheel(lx, ly, delta, &*hits_ptr, &mut g.state) {
                        ctx.dirty = true;
                    }
                }
                Some(LRESULT(0))
            }
            WM_CHAR => {
                if let Some(ch) = char::from_u32((wparam.0 & 0xFFFF) as u32) {
                    let shared = Arc::clone(&ctx.shared);
                    let was_greeting = ctx.controller.greeting_focused;
                    if let Ok(mut g) = shared.lock() {
                        if ctx.controller.handle_char(ch, &mut g.state) {
                            ctx.dirty = true;
                            if was_greeting {
                                deferred_emit = Some((
                                    Arc::clone(&shared),
                                    NativeSettingsAction::StateChanged(g.state.clone()),
                                ));
                            }
                        }
                    };
                }
                Some(LRESULT(0))
            }
            WM_CLOSE | WM_DESTROY => {
                ctx.should_quit = true;
                Some(LRESULT(0))
            }
            _ => None,
        }
    };

    if start_resize_timer {
        let _ = SetTimer(hwnd, LIVE_RESIZE_TIMER_ID, 16, None);
    }
    if stop_resize_timer {
        let _ = KillTimer(hwnd, LIVE_RESIZE_TIMER_ID);
    }
    if track_leave {
        let mut tme = TRACKMOUSEEVENT {
            cbSize: std::mem::size_of::<TRACKMOUSEEVENT>() as u32,
            dwFlags: TME_LEAVE,
            hwndTrack: hwnd,
            dwHoverTime: 0,
        };
        let _ = TrackMouseEvent(&mut tme);
    }
    if let Some(rc) = deferred_dpi_rect {
        let _ = SetWindowPos(
            hwnd,
            None,
            rc.left,
            rc.top,
            (rc.right - rc.left).max(1),
            (rc.bottom - rc.top).max(1),
            SWP_NOZORDER | SWP_FRAMECHANGED,
        );
    }
    if let Some((shared, wcmd)) = deferred_cmd {
        run_window_cmd(hwnd, &ctx_rc, &shared, wcmd);
    }
    if let Some((shared, act)) = deferred_emit {
        emit_action(&shared, act);
    }

    match result {
        Some(r) => r,
        None => DefWindowProcW(hwnd, msg, wparam, lparam),
    }
}

fn primary_centered_rect() -> (i32, i32, u32, u32, f32) {
    unsafe {
        let pt = POINT { x: 0, y: 0 };
        let mon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        let mut dpi_x: u32 = 96;
        let mut dpi_y: u32 = 96;
        let dpi = if GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &mut dpi_x, &mut dpi_y).is_ok()
            && dpi_x >= 96
        {
            dpi_x as f32
        } else {
            96.0
        };
        let sf = (dpi / 96.0).max(1.0);
        let pw = (860.0 * sf).round() as u32;
        let ph = (600.0 * sf).round() as u32;
        if GetMonitorInfoW(mon, &mut mi).as_bool() {
            let wk = mi.rcWork;
            let x = wk.left + ((wk.right - wk.left) - pw as i32) / 2;
            let y = wk.top + ((wk.bottom - wk.top) - ph as i32) / 2;
            return (x, y, pw, ph, dpi);
        }
        (120, 80, pw, ph, dpi)
    }
}

pub fn run_host_loop(
    shared: Arc<Mutex<SharedHostInner>>,
    running: Arc<AtomicBool>,
    visible: Arc<AtomicBool>,
    thread_id: Arc<AtomicU32>,
    hwnd_raw: Arc<AtomicIsize>,
    my_session: u64,
    session_id: Arc<AtomicU64>,
) {
    if session_id.load(Ordering::Acquire) != my_session {
        return;
    }
    let _com_guard = ComGuard::init();
    let tid = unsafe { GetCurrentThreadId() };
    if session_id.load(Ordering::Acquire) == my_session {
        thread_id.store(tid, Ordering::Release);
    }

    let hinstance = unsafe { GetModuleHandleW(None).unwrap_or_default() };
    let class_name = w!("GiliNativeSettingsHost");
    REGISTER_CLASS.call_once(|| unsafe {
        let wc = WNDCLASSW {
            style: CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS,
            lpfnWndProc: Some(wnd_proc),
            hInstance: hinstance.into(),
            hCursor: LoadCursorW(None, IDC_ARROW).unwrap_or_default(),
            lpszClassName: class_name,
            ..Default::default()
        };
        let _ = RegisterClassW(&wc);
    });

    let (init_x, init_y, init_w, init_h, init_dpi) = primary_centered_rect();
    let style = WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
    let ex_style = WS_EX_NOREDIRECTIONBITMAP | WS_EX_APPWINDOW;

    let hwnd = match unsafe {
        CreateWindowExW(
            ex_style,
            class_name,
            w!("Gili Settings"),
            style,
            init_x,
            init_y,
            init_w as i32,
            init_h as i32,
            None,
            None,
            hinstance,
            None,
        )
    } {
        Ok(h) => h,
        Err(err) => {
            eprintln!("[gili-settings] CreateWindowExW failed: {err}");
            if session_id.load(Ordering::Acquire) == my_session {
                thread_id.store(0, Ordering::Release);
                running.store(false, Ordering::SeqCst);
                visible.store(false, Ordering::SeqCst);
                emit_action(&shared, NativeSettingsAction::WindowClosed);
            }
            return;
        }
    };

    if session_id.load(Ordering::Acquire) == my_session {
        hwnd_raw.store(hwnd.0 as isize, Ordering::Release);
    }
    let win_dpi = unsafe { GetDpiForWindow(hwnd).max(96) as f32 };
    let dpi = if win_dpi > 0.0 { win_dpi } else { init_dpi };

    let ctx = Rc::new(RefCell::new(ThreadWindowContext {
        shared: Arc::clone(&shared),
        controller: SettingsController::default(),
        hits: SettingsHitMap::default(),
        dpi,
        width_px: init_w,
        height_px: init_h,
        size_dirty: false,
        is_minimized: false,
        tracking_leave: false,
        dirty: true,
        cursor_hand: false,
        should_quit: false,
    }));
    let gfx_dev = match GfxDevice::new() {
        Ok(d) => d,
        Err(err) => {
            eprintln!("[gili-settings] GfxDevice init failed: {err}");
            cleanup_window(hwnd, &running, &visible, &thread_id, &hwnd_raw, &shared, my_session, &session_id);
            return;
        }
    };
    let gfx_surf = match DCompSurface::create(&gfx_dev, hwnd, init_w, init_h, dpi) {
        Ok(s) => s,
        Err(err) => {
            eprintln!("[gili-settings] DCompSurface init failed: {err}");
            drop(gfx_dev);
            cleanup_window(hwnd, &running, &visible, &thread_id, &hwnd_raw, &shared, my_session, &session_id);
            return;
        }
    };
    let gfx = Rc::new(RefCell::new(GfxState {
        device: Some(gfx_dev),
        surface: Some(gfx_surf),
    }));

    ACTIVE_CTX.with(|c| *c.borrow_mut() = Some(Rc::clone(&ctx)));
    ACTIVE_GFX.with(|g| *g.borrow_mut() = Some(Rc::clone(&gfx)));
    let _tls_guard = TlsCtxGuard;

    unsafe {
        let _ = ShowWindow(hwnd, SW_SHOW);
        let _ = SetForegroundWindow(hwnd);
    }

    let mut recreate_backoff_ms: u32 = 0;
    let mut next_recreate_at: Option<std::time::Instant> = None;

    loop {
        if session_id.load(Ordering::Acquire) != my_session {
            break;
        }
        let mut msg = MSG::default();
        while unsafe { PeekMessageW(&mut msg, None, 0, 0, PM_REMOVE).as_bool() } {
            unsafe {
                let _ = TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }

        let mut cmds = Vec::new();
        if let Ok(mut guard) = shared.lock() {
            cmds.append(&mut guard.commands);
        }

        for cmd in cmds {
            match cmd {
                HostCommand::Show(section) => {
                    if let Some(sec) = section {
                        if let Ok(mut g) = shared.lock() {
                            g.state.active_section = sec;
                            g.state.scroll_y = 0.0;
                            g.state.search_query.clear();
                        }
                    }
                    unsafe {
                        let _ = SetWindowPos(
                            hwnd,
                            None,
                            0,
                            0,
                            0,
                            0,
                            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW | SWP_FRAMECHANGED,
                        );
                        let show_cmd = if IsIconic(hwnd).as_bool() {
                            SW_RESTORE
                        } else {
                            SW_SHOW
                        };
                        let _ = ShowWindow(hwnd, show_cmd);
                        let _ = SetForegroundWindow(hwnd);
                    }
                    visible.store(true, Ordering::SeqCst);
                    let mut c = ctx.borrow_mut();
                    c.is_minimized = false;
                    c.dirty = true;
                }
                HostCommand::Hide => {
                    visible.store(false, Ordering::SeqCst);
                    unsafe {
                        let _ = ShowWindow(hwnd, SW_HIDE);
                    }
                }
                HostCommand::Invalidate => {
                    ctx.borrow_mut().dirty = true;
                }
                HostCommand::Destroy => {
                    ctx.borrow_mut().should_quit = true;
                }
            }
        }

        if ctx.borrow().should_quit {
            break;
        }

        if visible.load(Ordering::Acquire) && !ctx.borrow().is_minimized {
            let missing_gfx = {
                let g = gfx.borrow();
                g.device.is_none() || g.surface.is_none()
            };
            if missing_gfx && next_recreate_at.is_none_or(|t| std::time::Instant::now() >= t) {
                let (w_px, h_px, cur_dpi) = {
                    let c = ctx.borrow();
                    (c.width_px.max(1), c.height_px.max(1), c.dpi)
                };
                if gfx.borrow_mut().recreate(hwnd, w_px, h_px, cur_dpi) {
                    ctx.borrow_mut().dirty = true;
                    recreate_backoff_ms = 0;
                    next_recreate_at = None;
                } else {
                    recreate_backoff_ms = (recreate_backoff_ms.max(100) * 2).min(2000);
                    next_recreate_at = Some(
                        std::time::Instant::now()
                            + std::time::Duration::from_millis(recreate_backoff_ms as u64),
                    );
                }
            }
            render_if_needed(hwnd, &ctx, &gfx, &shared);
            let still_missing = {
                let g = gfx.borrow();
                g.device.is_none() || g.surface.is_none()
            };
            if still_missing && recreate_backoff_ms == 0 {
                recreate_backoff_ms = 100;
                next_recreate_at = Some(
                    std::time::Instant::now() + std::time::Duration::from_millis(100),
                );
            } else if !still_missing {
                recreate_backoff_ms = 0;
                next_recreate_at = None;
            }
        }

        let base_wait = if ctx.borrow().dirty && visible.load(Ordering::Acquire) && !ctx.borrow().is_minimized {
            8
        } else {
            500
        };
        let wait_ms = if recreate_backoff_ms > 0 {
            base_wait.min(recreate_backoff_ms)
        } else {
            base_wait
        };
        unsafe {
            let _ = MsgWaitForMultipleObjects(None, false, wait_ms, QS_ALLINPUT);
        }
    }

    gfx.borrow_mut().teardown();
    drop(_tls_guard);
    cleanup_window(hwnd, &running, &visible, &thread_id, &hwnd_raw, &shared, my_session, &session_id);
}

fn cleanup_window(
    hwnd: HWND,
    running: &AtomicBool,
    visible: &AtomicBool,
    thread_id: &AtomicU32,
    hwnd_raw: &AtomicIsize,
    shared: &Arc<Mutex<SharedHostInner>>,
    my_session: u64,
    session_id: &AtomicU64,
) {
    unsafe {
        let _ = KillTimer(hwnd, LIVE_RESIZE_TIMER_ID);
        let _ = DestroyWindow(hwnd);
    }
    if session_id.load(Ordering::Acquire) == my_session {
        hwnd_raw.store(0, Ordering::Release);
        thread_id.store(0, Ordering::Release);
        visible.store(false, Ordering::SeqCst);
        running.store(false, Ordering::SeqCst);
        emit_action(shared, NativeSettingsAction::WindowClosed);
    }
}
