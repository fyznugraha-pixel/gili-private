use crate::host::controller::{FlyoutController, InteractionResult};
use crate::host::{FlyoutPlacement, HostCommand, NativeFlyoutEvent, SharedHostInner};
use crate::model::FlyoutHitMap;
use crate::system::paint_flyout_view;
use gili_native_gfx::{DCompSurface, GfxDevice, RectF};
use std::cell::RefCell;
use std::rc::Rc;
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex, Once};
use std::time::{Duration, Instant};
use windows::core::w;
use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, POINT, RECT, WPARAM};
use windows::Win32::System::Com::{CoInitializeEx, CoUninitialize, COINIT_APARTMENTTHREADED};
use windows::Win32::System::LibraryLoader::GetModuleHandleW;
use windows::Win32::System::Threading::{AttachThreadInput, GetCurrentThreadId};
use windows::Win32::UI::HiDpi::GetDpiForWindow;
use windows::Win32::UI::Input::KeyboardAndMouse::{
    GetAsyncKeyState, ReleaseCapture, SetCapture, TrackMouseEvent, TME_LEAVE, TRACKMOUSEEVENT,
    VK_LBUTTON, VK_MBUTTON, VK_RBUTTON,
};
use windows::Win32::UI::WindowsAndMessaging::{
    BringWindowToTop, CreateWindowExW, DefWindowProcW, DestroyWindow, DispatchMessageW,
    GetClientRect, GetCursorPos, GetForegroundWindow, GetWindowRect, GetWindowThreadProcessId,
    LoadCursorW, MsgWaitForMultipleObjects, PeekMessageW, PostThreadMessageW, RegisterClassW,
    SetForegroundWindow, SetWindowPos, ShowWindow, TranslateMessage, CS_HREDRAW, CS_VREDRAW,
    HWND_TOPMOST, IDC_ARROW, MSG, PM_REMOVE, QS_ALLINPUT, SWP_FRAMECHANGED, SWP_NOACTIVATE,
    SWP_NOZORDER, SW_HIDE, SW_SHOW, WM_ACTIVATE, WM_CAPTURECHANGED, WM_CHAR, WM_CLOSE, WM_DESTROY,
    WM_DPICHANGED, WM_KEYDOWN, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_MOUSEMOVE, WM_MOUSEWHEEL, WM_NULL,
    WM_RBUTTONDOWN, WNDCLASSW, WS_CLIPCHILDREN, WS_CLIPSIBLINGS, WS_EX_NOREDIRECTIONBITMAP,
    WS_EX_TOOLWINDOW, WS_EX_TOPMOST, WS_POPUP,
};

const WM_MOUSELEAVE: u32 = 0x02A3;
static REGISTER_CLASS: Once = Once::new();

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

struct WindowCtx {
    shared: Arc<Mutex<SharedHostInner>>,
    visible: Arc<AtomicBool>,
    my_session: u64,
    session_id: Arc<AtomicU64>,
    applied_open_seq: u64,
    pending_show: bool,
    controller: FlyoutController,
    hits: FlyoutHitMap,
    dpi: f32,
    dpi_dirty: bool,
    suppress_dpi_suggested_rect: bool,
    pending_surrogate: Option<u16>,
    tracking_mouse: bool,
    should_quit: bool,
}

fn is_any_mouse_button_down() -> bool {
    unsafe {
        ((GetAsyncKeyState(VK_LBUTTON.0 as i32) as u16 & 0x8000) != 0)
            || ((GetAsyncKeyState(VK_RBUTTON.0 as i32) as u16 & 0x8000) != 0)
            || ((GetAsyncKeyState(VK_MBUTTON.0 as i32) as u16 & 0x8000) != 0)
    }
}

fn point_in_rect(pt: POINT, rect: RECT) -> bool {
    pt.x >= rect.left && pt.x < rect.right && pt.y >= rect.top && pt.y < rect.bottom
}

fn focus_flyout_window(hwnd: HWND) {
    unsafe {
        let fg = GetForegroundWindow();
        let fg_tid = if !fg.0.is_null() {
            GetWindowThreadProcessId(fg, None)
        } else {
            0
        };
        let cur_tid = GetCurrentThreadId();
        let attached = if fg_tid != 0 && fg_tid != cur_tid {
            AttachThreadInput(cur_tid, fg_tid, true).as_bool()
        } else {
            false
        };
        let _ = BringWindowToTop(hwnd);
        let _ = SetForegroundWindow(hwnd);
        if attached {
            let _ = AttachThreadInput(cur_tid, fg_tid, false);
        }
    }
}

thread_local! {
    static CTX: RefCell<Option<Rc<RefCell<WindowCtx>>>> = const { RefCell::new(None) };
}

struct TlsGuard;
impl Drop for TlsGuard {
    fn drop(&mut self) {
        CTX.with(|c| *c.borrow_mut() = None);
    }
}

pub fn post_wake(tid: u32) {
    if tid != 0 {
        unsafe {
            let _ = PostThreadMessageW(tid, WM_NULL, WPARAM(0), LPARAM(0));
        }
    }
}

fn emit_event(shared: &Arc<Mutex<SharedHostInner>>, ev: NativeFlyoutEvent) {
    let cb = shared.lock().ok().and_then(|g| g.on_event.clone());
    if let Some(f) = cb {
        f(ev);
    }
}

fn recreate_graphics(
    gfx: &mut Option<GfxDevice>,
    surface: &mut Option<DCompSurface>,
    hwnd: HWND,
    w: u32,
    h: u32,
    dpi: f32,
) -> bool {
    if let (Some(old_surf), Some(old_dev)) = (surface.take(), gfx.as_ref()) {
        old_surf.release_for_recreate(old_dev);
    }
    *gfx = None;
    let Ok(new_dev) = GfxDevice::new() else {
        return false;
    };
    let Ok(new_surf) = DCompSurface::create(&new_dev, hwnd, w, h, dpi) else {
        return false;
    };
    *gfx = Some(new_dev);
    *surface = Some(new_surf);
    true
}

unsafe extern "system" fn wnd_proc(
    hwnd: HWND,
    msg: u32,
    wparam: WPARAM,
    lparam: LPARAM,
) -> LRESULT {
    let Some(ctx_rc) = CTX.with(|cell| cell.borrow().clone()) else {
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    };

    let mut hide_window = false;
    let mut deferred_dpi_rect: Option<RECT> = None;
    let mut track_leave = false;
    let mut capture_mouse = false;
    let mut release_capture = false;
    let mut pending_emit: Option<(Arc<Mutex<SharedHostInner>>, NativeFlyoutEvent)> = None;

    let handled = {
        let Ok(mut ctx) = ctx_rc.try_borrow_mut() else {
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        };
        let scale = (ctx.dpi / 96.0).max(0.5);
        let apply_res = |ctx: &mut WindowCtx,
                         res: InteractionResult,
                         hide_window: &mut bool,
                         capture_mouse: &mut bool,
                         release_capture: &mut bool,
                         pending_emit: &mut Option<(Arc<Mutex<SharedHostInner>>, NativeFlyoutEvent)>| {
            if res.capture_mouse {
                *capture_mouse = true;
            }
            if res.release_capture {
                *release_capture = true;
            }
            if res.close_window && ctx.visible.swap(false, Ordering::SeqCst) {
                *hide_window = true;
                *pending_emit = Some((Arc::clone(&ctx.shared), NativeFlyoutEvent::Closed));
            } else if let Some(act) = res.emit {
                *pending_emit = Some((Arc::clone(&ctx.shared), NativeFlyoutEvent::Action(act)));
            }
        };

        match msg {
            WM_DPICHANGED => {
                let new_dpi = ((wparam.0 & 0xFFFF) as u32).max(96) as f32;
                ctx.dpi = new_dpi;
                if !ctx.suppress_dpi_suggested_rect {
                    ctx.dpi_dirty = true;
                    deferred_dpi_rect = Some(*(lparam.0 as *const RECT));
                }
                if let Ok(mut g) = ctx.shared.lock() {
                    g.dirty = true;
                }
                Some(LRESULT(0))
            }
            WM_MOUSEMOVE => {
                if !ctx.tracking_mouse {
                    ctx.tracking_mouse = true;
                    track_leave = true;
                }
                let lx = (lparam.0 as i16) as f32 / scale;
                let ly = ((lparam.0 >> 16) as i16) as f32 / scale;
                let hits = ctx.hits.clone();
                let res = {
                    let shared = Arc::clone(&ctx.shared);
                    let out = if let Ok(mut g) = shared.lock() {
                        let inner = &mut *g;
                        if let Some(ref mut view) = inner.view {
                            let r = ctx.controller.handle_mouse_move(lx, ly, &hits, view, &mut inner.ui);
                            if r.dirty {
                                inner.dirty = true;
                            }
                            r
                        } else {
                            InteractionResult::default()
                        }
                    } else {
                        InteractionResult::default()
                    };
                    out
                };
                apply_res(&mut ctx, res, &mut hide_window, &mut capture_mouse, &mut release_capture, &mut pending_emit);
                Some(LRESULT(0))
            }
            WM_MOUSELEAVE => {
                ctx.tracking_mouse = false;
                let shared = Arc::clone(&ctx.shared);
                if let Ok(mut g) = shared.lock() {
                    if ctx.controller.handle_mouse_leave(&mut g.ui) {
                        g.dirty = true;
                    }
                }
                Some(LRESULT(0))
            }
            WM_MOUSEWHEEL => {
                let delta = ((wparam.0 >> 16) as i16) as i32;
                let hits = ctx.hits.clone();
                let shared = Arc::clone(&ctx.shared);
                if let Ok(mut g) = shared.lock() {
                    if ctx.controller.handle_wheel(delta, &hits, &mut g.ui) {
                        g.dirty = true;
                    }
                }
                Some(LRESULT(0))
            }
            WM_LBUTTONDOWN => {
                let lx = (lparam.0 as i16) as f32 / scale;
                let ly = ((lparam.0 >> 16) as i16) as f32 / scale;
                let hits = ctx.hits.clone();
                let res = {
                    let shared = Arc::clone(&ctx.shared);
                    let out = if let Ok(mut g) = shared.lock() {
                        let inner = &mut *g;
                        if let Some(ref mut view) = inner.view {
                            let r = ctx.controller.handle_left_down(lx, ly, &hits, view, &mut inner.ui);
                            if r.dirty {
                                inner.dirty = true;
                            }
                            r
                        } else {
                            InteractionResult::default()
                        }
                    } else {
                        InteractionResult::default()
                    };
                    out
                };
                apply_res(&mut ctx, res, &mut hide_window, &mut capture_mouse, &mut release_capture, &mut pending_emit);
                Some(LRESULT(0))
            }
            WM_LBUTTONUP => {
                let res = ctx.controller.handle_left_up();
                if res.dirty {
                    if let Ok(mut g) = ctx.shared.lock() {
                        g.dirty = true;
                    }
                }
                apply_res(&mut ctx, res, &mut hide_window, &mut capture_mouse, &mut release_capture, &mut pending_emit);
                Some(LRESULT(0))
            }
            WM_CAPTURECHANGED => {
                if ctx.controller.cancel_capture() {
                    if let Ok(mut g) = ctx.shared.lock() {
                        g.dirty = true;
                    }
                }
                Some(LRESULT(0))
            }
            WM_RBUTTONDOWN => {
                let lx = (lparam.0 as i16) as f32 / scale;
                let ly = ((lparam.0 >> 16) as i16) as f32 / scale;
                let res = ctx.controller.handle_right_down(lx, ly, &ctx.hits);
                apply_res(&mut ctx, res, &mut hide_window, &mut capture_mouse, &mut release_capture, &mut pending_emit);
                Some(LRESULT(0))
            }
            WM_KEYDOWN => {
                let vk = (wparam.0 & 0xFFFF) as u16;
                let res = {
                    let shared = Arc::clone(&ctx.shared);
                    let out = if let Ok(mut g) = shared.lock() {
                        let inner = &mut *g;
                        if let Some(ref mut view) = inner.view {
                            let r = ctx.controller.handle_keydown(vk, &ctx.hits, view, &mut inner.ui);
                            if r.dirty {
                                inner.dirty = true;
                            }
                            r
                        } else {
                            InteractionResult::default()
                        }
                    } else {
                        InteractionResult::default()
                    };
                    out
                };
                apply_res(&mut ctx, res, &mut hide_window, &mut capture_mouse, &mut release_capture, &mut pending_emit);
                Some(LRESULT(0))
            }
            WM_CHAR => {
                let code = (wparam.0 & 0xFFFF) as u32;
                let decoded_char = if (0xD800..=0xDBFF).contains(&code) {
                    ctx.pending_surrogate = Some(code as u16);
                    None
                } else if (0xDC00..=0xDFFF).contains(&code) {
                    ctx.pending_surrogate.take().and_then(|hi| {
                        let cp = 0x10000 + (((hi as u32 - 0xD800) << 10) | (code - 0xDC00));
                        char::from_u32(cp)
                    })
                } else {
                    ctx.pending_surrogate = None;
                    char::from_u32(code)
                };
                if let Some(ch) = decoded_char {
                    let res = {
                        let shared = Arc::clone(&ctx.shared);
                        let out = if let Ok(mut g) = shared.lock() {
                            let inner = &mut *g;
                            if let Some(ref mut view) = inner.view {
                                let r = ctx.controller.handle_char(ch, view, &mut inner.ui);
                                if r.dirty {
                                    inner.dirty = true;
                                }
                                r
                            } else {
                                InteractionResult::default()
                            }
                        } else {
                            InteractionResult::default()
                        };
                        out
                    };
                    apply_res(&mut ctx, res, &mut hide_window, &mut capture_mouse, &mut release_capture, &mut pending_emit);
                }
                Some(LRESULT(0))
            }
            WM_ACTIVATE => {
                let is_current_session = ctx.session_id.load(Ordering::Acquire) == ctx.my_session;
                let no_newer_open = !ctx.pending_show
                    && ctx
                        .shared
                        .lock()
                        .map(|g| g.open_seq == ctx.applied_open_seq)
                        .unwrap_or(false);
                if (wparam.0 & 0xFFFF) == 0
                    && is_current_session
                    && no_newer_open
                    && ctx.visible.swap(false, Ordering::SeqCst)
                {
                    let _ = ctx.controller.cancel_capture();
                    hide_window = true;
                    pending_emit = Some((Arc::clone(&ctx.shared), NativeFlyoutEvent::Closed));
                }
                Some(LRESULT(0))
            }
            WM_CLOSE => {
                if ctx.session_id.load(Ordering::Acquire) == ctx.my_session
                    && ctx.visible.swap(false, Ordering::SeqCst)
                {
                    pending_emit = Some((Arc::clone(&ctx.shared), NativeFlyoutEvent::Closed));
                }
                hide_window = true;
                Some(LRESULT(0))
            }
            WM_DESTROY => {
                ctx.should_quit = true;
                Some(LRESULT(0))
            }
            _ => None,
        }
    };

    if track_leave {
        let mut tme = TRACKMOUSEEVENT {
            cbSize: std::mem::size_of::<TRACKMOUSEEVENT>() as u32,
            dwFlags: TME_LEAVE,
            hwndTrack: hwnd,
            dwHoverTime: 0,
        };
        let _ = TrackMouseEvent(&mut tme);
    }
    if capture_mouse {
        let _ = SetCapture(hwnd);
    }
    if release_capture {
        let _ = ReleaseCapture();
    }
    if let Some(rc) = deferred_dpi_rect {
        let _ = SetWindowPos(
            hwnd,
            None,
            rc.left,
            rc.top,
            (rc.right - rc.left).max(1),
            (rc.bottom - rc.top).max(1),
            SWP_NOZORDER | SWP_NOACTIVATE,
        );
    }
    if hide_window {
        let _ = ShowWindow(hwnd, SW_HIDE);
    }
    if let Some((shared, ev)) = pending_emit {
        emit_event(&shared, ev);
    }

    handled.unwrap_or_else(|| DefWindowProcW(hwnd, msg, wparam, lparam))
}

#[allow(clippy::too_many_arguments)]
pub fn run_flyout_loop(
    initial: FlyoutPlacement,
    shared: Arc<Mutex<SharedHostInner>>,
    running: Arc<AtomicBool>,
    visible: Arc<AtomicBool>,
    tid_slot: Arc<AtomicU32>,
    hwnd_slot: Arc<AtomicIsize>,
    my_session: u64,
    init_open_seq: u64,
    session_id: Arc<AtomicU64>,
) {
    let _com = ComGuard::init();
    unsafe {
        let hmodule = match GetModuleHandleW(None) {
            Ok(h) => h,
            Err(_) => {
                cleanup(None, &running, &visible, &tid_slot, &hwnd_slot, my_session, &session_id);
                return;
            }
        };
        let class_name = w!("GiliNativeFlyoutsClass");
        REGISTER_CLASS.call_once(|| {
            let wc = WNDCLASSW {
                style: CS_HREDRAW | CS_VREDRAW,
                lpfnWndProc: Some(wnd_proc),
                hInstance: hmodule.into(),
                lpszClassName: class_name,
                hCursor: LoadCursorW(None, IDC_ARROW).unwrap_or_default(),
                ..Default::default()
            };
            let _ = RegisterClassW(&wc);
        });

        let mut cur_w = initial.width.max(200) as u32;
        let mut cur_h = initial.height.max(120) as u32;
        let hwnd = match CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP,
            class_name,
            w!("Gili Native Flyout"),
            WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
            initial.x,
            initial.y,
            cur_w as i32,
            cur_h as i32,
            None,
            None,
            hmodule,
            None,
        ) {
            Ok(h) => h,
            Err(e) => {
                eprintln!("[gili-flyouts] CreateWindowExW failed: {e:?}");
                cleanup(None, &running, &visible, &tid_slot, &hwnd_slot, my_session, &session_id);
                return;
            }
        };

        let init_dpi = (GetDpiForWindow(hwnd).max(96)) as f32;
        let mut gfx = GfxDevice::new().ok();
        let mut surface = gfx
            .as_ref()
            .and_then(|d| DCompSurface::create(d, hwnd, cur_w, cur_h, init_dpi).ok());
        if surface.is_none() {
            cleanup(Some(hwnd), &running, &visible, &tid_slot, &hwnd_slot, my_session, &session_id);
            return;
        }

        if session_id.load(Ordering::Acquire) == my_session {
            tid_slot.store(GetCurrentThreadId(), Ordering::Release);
            hwnd_slot.store(hwnd.0 as isize, Ordering::Release);
        }

        let init_pending_show = visible.load(Ordering::Acquire);
        let ctx = Rc::new(RefCell::new(WindowCtx {
            shared: Arc::clone(&shared),
            visible: Arc::clone(&visible),
            my_session,
            session_id: Arc::clone(&session_id),
            applied_open_seq: init_open_seq,
            pending_show: init_pending_show,
            controller: FlyoutController::default(),
            hits: FlyoutHitMap::default(),
            dpi: init_dpi,
            dpi_dirty: false,
            suppress_dpi_suggested_rect: false,
            pending_surrogate: None,
            tracking_mouse: false,
            should_quit: false,
        }));
        CTX.with(|c| *c.borrow_mut() = Some(Rc::clone(&ctx)));
        let _tls = TlsGuard;

        // Keep window hidden until the first Direct2D frame is presented so no blank/stale flash appears.
        let mut pending_show = init_pending_show;
        let mut outside_armed = false;
        let mut prev_mouse_down = is_any_mouse_button_down();
        let mut last_recreate_attempt: Option<Instant> = None;

        loop {
            if session_id.load(Ordering::Acquire) != my_session {
                break;
            }

            // Drain queued host commands BEFORE pumping Win32 messages so a pending Open
            // updates `applied_open_seq` / `pending_show` before any stale WM_ACTIVATE(0) runs.
            let cmds: Vec<HostCommand> = shared
                .lock()
                .map(|mut g| std::mem::take(&mut g.commands))
                .unwrap_or_default();

            let mut need_recreate = false;
            for cmd in cmds {
                match cmd {
                    HostCommand::Open(placement, seq) => {
                        cur_w = placement.width.max(200) as u32;
                        cur_h = placement.height.max(120) as u32;
                        {
                            let mut c = ctx.borrow_mut();
                            let _ = c.controller.cancel_capture();
                            c.hits = FlyoutHitMap::default();
                            c.suppress_dpi_suggested_rect = true;
                            c.applied_open_seq = seq;
                            c.pending_show = true;
                        }
                        let _ = SetWindowPos(
                            hwnd,
                            HWND_TOPMOST,
                            placement.x,
                            placement.y,
                            cur_w as i32,
                            cur_h as i32,
                            SWP_NOACTIVATE | SWP_FRAMECHANGED,
                        );
                        let cur_dpi = (GetDpiForWindow(hwnd).max(96)) as f32;
                        {
                            let mut c = ctx.borrow_mut();
                            c.suppress_dpi_suggested_rect = false;
                            c.dpi = cur_dpi;
                            c.dpi_dirty = false;
                        }
                        if let (Some(surf), Some(dev)) = (surface.as_mut(), gfx.as_ref()) {
                            if let Ok(true) = surf.resize(dev, cur_w, cur_h, cur_dpi) {
                                need_recreate = true;
                            }
                        } else {
                            need_recreate = true;
                        }
                        visible.store(true, Ordering::SeqCst);
                        pending_show = true;
                        outside_armed = false;
                        prev_mouse_down = is_any_mouse_button_down();
                        if let Ok(mut g) = shared.lock() {
                            g.dirty = true;
                        }
                    }
                    HostCommand::Close => {
                        visible.store(false, Ordering::SeqCst);
                        pending_show = false;
                        outside_armed = false;
                        {
                            let mut c = ctx.borrow_mut();
                            c.pending_show = false;
                            let _ = c.controller.cancel_capture();
                        }
                        let _ = ShowWindow(hwnd, SW_HIDE);
                    }
                    HostCommand::Destroy => {
                        ctx.borrow_mut().should_quit = true;
                    }
                }
            }
            if ctx.borrow().should_quit {
                break;
            }

            let mut msg = MSG::default();
            while PeekMessageW(&mut msg, None, 0, 0, PM_REMOVE).as_bool() {
                let _ = TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if ctx.borrow().should_quit || session_id.load(Ordering::Acquire) != my_session {
                break;
            }

            if ctx.borrow().dpi_dirty {
                let mut cr = RECT::default();
                if GetClientRect(hwnd, &mut cr).is_ok() {
                    cur_w = (cr.right - cr.left).max(200) as u32;
                    cur_h = (cr.bottom - cr.top).max(120) as u32;
                }
                let cur_dpi = {
                    let mut c = ctx.borrow_mut();
                    c.dpi_dirty = false;
                    c.dpi
                };
                if let (Some(surf), Some(dev)) = (surface.as_mut(), gfx.as_ref()) {
                    if let Ok(true) = surf.resize(dev, cur_w, cur_h, cur_dpi) {
                        need_recreate = true;
                    }
                } else {
                    need_recreate = true;
                }
                if let Ok(mut g) = shared.lock() {
                    g.dirty = true;
                }
            }

            if (gfx.is_none() || surface.is_none()) && visible.load(Ordering::Acquire) {
                let retry_due = last_recreate_attempt
                    .map(|t| t.elapsed() >= Duration::from_millis(250))
                    .unwrap_or(true);
                if retry_due {
                    need_recreate = true;
                }
            }

            if need_recreate {
                last_recreate_attempt = Some(Instant::now());
                let cur_dpi = (GetDpiForWindow(hwnd).max(96)) as f32;
                ctx.borrow_mut().dpi = cur_dpi;
                if recreate_graphics(&mut gfx, &mut surface, hwnd, cur_w, cur_h, cur_dpi) {
                    if let Ok(mut g) = shared.lock() {
                        g.dirty = true;
                    }
                }
            }

            let snap = if visible.load(Ordering::Acquire) {
                shared.lock().ok().and_then(|mut g| {
                    if g.dirty {
                        g.dirty = false;
                        g.view.clone().map(|v| (v, g.theme, g.is_light, g.ui.clone()))
                    } else {
                        None
                    }
                })
            } else {
                None
            };

            if let Some((view, theme, is_light, ui_snap)) = snap {
                let mut next_hits = None;
                let mut lost = false;
                if let (Some(surf), Some(dev)) = (surface.as_mut(), gfx.as_ref()) {
                    match surf.render_frame(dev, |canvas, lw, lh| {
                        paint_flyout_view(
                            canvas,
                            RectF::new(0.0, 0.0, lw, lh),
                            &view,
                            theme,
                            is_light,
                            &ui_snap,
                        )
                    }) {
                        Ok((hm, device_lost)) => {
                            next_hits = Some(hm);
                            if device_lost {
                                lost = true;
                            }
                        }
                        Err(_) => lost = true,
                    }
                } else {
                    lost = true;
                }
                if lost {
                    last_recreate_attempt = Some(Instant::now());
                    let cur_dpi = (GetDpiForWindow(hwnd).max(96)) as f32;
                    ctx.borrow_mut().dpi = cur_dpi;
                    if recreate_graphics(&mut gfx, &mut surface, hwnd, cur_w, cur_h, cur_dpi) {
                        if let Ok(mut g) = shared.lock() {
                            g.dirty = true;
                        }
                    }
                }
                if let Some(hm) = next_hits {
                    let clamped_needed = ui_snap.scroll_y > hm.max_scroll_y + 0.5;
                    if clamped_needed {
                        if let Ok(mut g) = shared.lock() {
                            g.ui.scroll_y = g.ui.scroll_y.clamp(0.0, hm.max_scroll_y);
                            g.dirty = true;
                        }
                    }
                    ctx.borrow_mut().hits = hm;
                    if pending_show && !lost && visible.load(Ordering::Acquire) {
                        pending_show = false;
                        let _ = ShowWindow(hwnd, SW_SHOW);
                        focus_flyout_window(hwnd);
                        ctx.borrow_mut().pending_show = false;
                        outside_armed = false;
                        prev_mouse_down = is_any_mouse_button_down();
                    }
                }
            }

            // Dismiss when clicking non-activating surfaces (WS_EX_NOACTIVATE dock, notch, widgets)
            // that do not trigger WM_ACTIVATE(WA_INACTIVE).
            if visible.load(Ordering::Acquire) && !pending_show {
                let down = is_any_mouse_button_down();
                if !outside_armed {
                    if !down {
                        outside_armed = true;
                    }
                } else if down && !prev_mouse_down && !ctx.borrow().controller.is_capturing() {
                    let mut wr = RECT::default();
                    let mut pt = POINT::default();
                    let rect_ok = GetWindowRect(hwnd, &mut wr).is_ok();
                    let pt_ok = GetCursorPos(&mut pt).is_ok();
                    if rect_ok && pt_ok && !point_in_rect(pt, wr) {
                        if visible.swap(false, Ordering::SeqCst) {
                            outside_armed = false;
                            let _ = ctx.borrow_mut().controller.cancel_capture();
                            let _ = ShowWindow(hwnd, SW_HIDE);
                            emit_event(&shared, NativeFlyoutEvent::Closed);
                        }
                    }
                }
                prev_mouse_down = down;
            }

            let wait_ms = if visible.load(Ordering::Acquire) { 24 } else { 500 };
            MsgWaitForMultipleObjects(None, false, wait_ms, QS_ALLINPUT);
        }

        if let (Some(surf), Some(dev)) = (surface.take(), gfx.as_ref()) {
            surf.release_for_recreate(dev);
        }
        drop(gfx);
        // Clear TLS BEFORE DestroyWindow so WM_ACTIVATE(WA_INACTIVE) during teardown
        // can never interfere with a newly spawned session's shared visible flag.
        drop(_tls);
        cleanup(Some(hwnd), &running, &visible, &tid_slot, &hwnd_slot, my_session, &session_id);
    }
}

fn cleanup(
    hwnd: Option<HWND>,
    running: &Arc<AtomicBool>,
    visible: &Arc<AtomicBool>,
    tid_slot: &Arc<AtomicU32>,
    hwnd_slot: &Arc<AtomicIsize>,
    my_session: u64,
    session_id: &Arc<AtomicU64>,
) {
    if let Some(h) = hwnd {
        unsafe {
            let _ = DestroyWindow(h);
        }
    }
    if session_id.load(Ordering::Acquire) == my_session {
        visible.store(false, Ordering::SeqCst);
        tid_slot.store(0, Ordering::Release);
        hwnd_slot.store(0, Ordering::Release);
        running.store(false, Ordering::SeqCst);
    }
}
