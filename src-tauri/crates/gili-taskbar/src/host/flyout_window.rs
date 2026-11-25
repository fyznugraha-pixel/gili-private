use crate::flyouts::{paint_flyout_view, FlyoutHitMap};
use crate::host::{FlyoutCommand, FlyoutPlacement, NativeTaskbarAction, SharedFlyoutInner};
use gili_native_gfx::{DCompSurface, GfxDevice, PointF, RectF};
use std::cell::RefCell;
use std::rc::Rc;
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex, Once};
use windows::core::w;
use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, RECT, WPARAM};
use windows::Win32::System::Com::{CoInitializeEx, CoUninitialize, COINIT_APARTMENTTHREADED};
use windows::Win32::System::LibraryLoader::GetModuleHandleW;
use windows::Win32::System::Threading::GetCurrentThreadId;
use windows::Win32::UI::HiDpi::GetDpiForWindow;
use windows::Win32::UI::Input::KeyboardAndMouse::VK_ESCAPE;
use windows::Win32::UI::WindowsAndMessaging::{
    CreateWindowExW, DefWindowProcW, DestroyWindow, DispatchMessageW, GetClientRect, LoadCursorW,
    MsgWaitForMultipleObjects, PeekMessageW, PostThreadMessageW, RegisterClassW,
    SetForegroundWindow, SetWindowPos, ShowWindow, TranslateMessage, CS_HREDRAW, CS_VREDRAW,
    HWND_TOPMOST, IDC_ARROW, MSG, PM_REMOVE, QS_ALLINPUT, SWP_FRAMECHANGED, SWP_NOACTIVATE,
    SWP_NOZORDER, SWP_SHOWWINDOW, SW_HIDE, SW_SHOW, WM_ACTIVATE, WM_CLOSE, WM_DESTROY,
    WM_DPICHANGED, WM_KEYDOWN, WM_LBUTTONDOWN, WM_NULL, WNDCLASSW, WS_CLIPCHILDREN,
    WS_CLIPSIBLINGS, WS_EX_NOREDIRECTIONBITMAP, WS_EX_TOOLWINDOW, WS_EX_TOPMOST, WS_POPUP,
};

static REGISTER_FLYOUT_CLASS: Once = Once::new();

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

struct FlyoutWindowCtx {
    shared: Arc<Mutex<SharedFlyoutInner>>,
    visible: Arc<AtomicBool>,
    hits: FlyoutHitMap,
    dpi: f32,
    dpi_dirty: bool,
    should_quit: bool,
}

thread_local! {
    static FLYOUT_CTX: RefCell<Option<Rc<RefCell<FlyoutWindowCtx>>>> = const { RefCell::new(None) };
}

struct TlsFlyoutGuard;

impl Drop for TlsFlyoutGuard {
    fn drop(&mut self) {
        FLYOUT_CTX.with(|c| *c.borrow_mut() = None);
    }
}

pub fn post_wake(tid: u32) {
    if tid != 0 {
        unsafe {
            let _ = PostThreadMessageW(tid, WM_NULL, WPARAM(0), LPARAM(0));
        }
    }
}

fn emit_action(shared: &Arc<Mutex<SharedFlyoutInner>>, action: NativeTaskbarAction) {
    let cb = shared.lock().ok().and_then(|g| g.on_action.clone());
    if let Some(f) = cb {
        f(action);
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

unsafe extern "system" fn flyout_wnd_proc(
    hwnd: HWND,
    msg: u32,
    wparam: WPARAM,
    lparam: LPARAM,
) -> LRESULT {
    let Some(ctx_rc) = FLYOUT_CTX.with(|cell| cell.borrow().clone()) else {
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    };

    let mut hide_window = false;
    let mut deferred_dpi_rect: Option<RECT> = None;
    let mut pending_emit: Option<(Arc<Mutex<SharedFlyoutInner>>, NativeTaskbarAction)> = None;

    let handled = {
        let Ok(mut ctx) = ctx_rc.try_borrow_mut() else {
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        };
        let scale = (ctx.dpi / 96.0).max(0.5);
        match msg {
            WM_DPICHANGED => {
                let new_dpi = ((wparam.0 & 0xFFFF) as u32).max(96) as f32;
                ctx.dpi = new_dpi;
                ctx.dpi_dirty = true;
                deferred_dpi_rect = Some(*(lparam.0 as *const RECT));
                if let Ok(mut g) = ctx.shared.lock() {
                    g.dirty = true;
                }
                Some(LRESULT(0))
            }
            WM_LBUTTONDOWN => {
                let lx = (lparam.0 as i16) as f32 / scale;
                let ly = ((lparam.0 >> 16) as i16) as f32 / scale;
                if let Some(act) = ctx.hits.hit_test(PointF::new(lx, ly)).cloned() {
                    pending_emit = Some((
                        Arc::clone(&ctx.shared),
                        NativeTaskbarAction::FlyoutTriggered(act),
                    ));
                }
                Some(LRESULT(0))
            }
            WM_KEYDOWN => {
                if wparam.0 == VK_ESCAPE.0 as usize && ctx.visible.swap(false, Ordering::SeqCst) {
                    hide_window = true;
                    pending_emit = Some((Arc::clone(&ctx.shared), NativeTaskbarAction::FlyoutClosed));
                }
                Some(LRESULT(0))
            }
            WM_ACTIVATE => {
                // WA_INACTIVE == 0 -> auto-dismiss when focus leaves flyout
                if (wparam.0 & 0xFFFF) == 0 && ctx.visible.swap(false, Ordering::SeqCst) {
                    hide_window = true;
                    pending_emit = Some((Arc::clone(&ctx.shared), NativeTaskbarAction::FlyoutClosed));
                }
                Some(LRESULT(0))
            }
            WM_CLOSE => {
                if ctx.visible.swap(false, Ordering::SeqCst) {
                    pending_emit = Some((Arc::clone(&ctx.shared), NativeTaskbarAction::FlyoutClosed));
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

    if let Some(rc) = deferred_dpi_rect {
        let _ = SetWindowPos(
            hwnd,
            None,
            rc.left,
            rc.top,
            (rc.right - rc.left).max(1),
            (rc.bottom - rc.top).max(1),
            SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED,
        );
    }
    if hide_window {
        let _ = ShowWindow(hwnd, SW_HIDE);
    }
    if let Some((shared, act)) = pending_emit {
        emit_action(&shared, act);
    }

    match handled {
        Some(res) => res,
        None => DefWindowProcW(hwnd, msg, wparam, lparam),
    }
}

pub(crate) fn run_flyout_loop(
    initial: FlyoutPlacement,
    shared: Arc<Mutex<SharedFlyoutInner>>,
    running: Arc<AtomicBool>,
    visible: Arc<AtomicBool>,
    tid_out: Arc<AtomicU32>,
    hwnd_out: Arc<AtomicIsize>,
    my_session: u64,
    session_id: Arc<AtomicU64>,
) {
    if session_id.load(Ordering::Acquire) != my_session {
        return;
    }
    let _com_guard = ComGuard::init();
    let clear_session_flags = || {
        if session_id.load(Ordering::Acquire) == my_session {
            hwnd_out.store(0, Ordering::SeqCst);
            tid_out.store(0, Ordering::SeqCst);
            visible.store(false, Ordering::SeqCst);
            running.store(false, Ordering::SeqCst);
        }
    };
    unsafe {
        if session_id.load(Ordering::Acquire) == my_session {
            tid_out.store(GetCurrentThreadId(), Ordering::SeqCst);
        }

        let hinst = GetModuleHandleW(None).unwrap_or_default();
        REGISTER_FLYOUT_CLASS.call_once(|| {
            let wc = WNDCLASSW {
                style: CS_HREDRAW | CS_VREDRAW,
                lpfnWndProc: Some(flyout_wnd_proc),
                hInstance: hinst.into(),
                hCursor: LoadCursorW(None, IDC_ARROW).unwrap_or_default(),
                lpszClassName: w!("GiliNativeTaskbarFlyout"),
                ..Default::default()
            };
            RegisterClassW(&wc);
        });

        let mut cur_w = initial.width.max(200) as u32;
        let mut cur_h = initial.height.max(160) as u32;
        let hwnd = match CreateWindowExW(
            WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
            w!("GiliNativeTaskbarFlyout"),
            w!("Gili Native Flyout"),
            WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
            initial.x,
            initial.y,
            cur_w as i32,
            cur_h as i32,
            None,
            None,
            hinst,
            None,
        ) {
            Ok(h) => h,
            Err(_) => {
                clear_session_flags();
                return;
            }
        };

        if session_id.load(Ordering::Acquire) == my_session {
            hwnd_out.store(hwnd.0 as isize, Ordering::SeqCst);
        }
        let dpi = (GetDpiForWindow(hwnd) as f32).max(96.0);
        let mut gfx: Option<GfxDevice> = match GfxDevice::new() {
            Ok(d) => Some(d),
            Err(_) => {
                let _ = DestroyWindow(hwnd);
                clear_session_flags();
                return;
            }
        };
        let mut surface: Option<DCompSurface> =
            match DCompSurface::create(gfx.as_ref().unwrap(), hwnd, cur_w, cur_h, dpi) {
                Ok(s) => Some(s),
                Err(_) => {
                    drop(gfx);
                    let _ = DestroyWindow(hwnd);
                    clear_session_flags();
                    return;
                }
            };

        let ctx = Rc::new(RefCell::new(FlyoutWindowCtx {
            shared: Arc::clone(&shared),
            visible: Arc::clone(&visible),
            hits: FlyoutHitMap::default(),
            dpi,
            dpi_dirty: false,
            should_quit: false,
        }));
        FLYOUT_CTX.with(|c| *c.borrow_mut() = Some(Rc::clone(&ctx)));
        let _tls_guard = TlsFlyoutGuard;

        let _ = ShowWindow(hwnd, SW_SHOW);
        let _ = SetForegroundWindow(hwnd);
        let mut recreate_backoff_ms: u32 = 0;
        let mut next_recreate_at: Option<std::time::Instant> = None;

        loop {
            if session_id.load(Ordering::Acquire) != my_session {
                break;
            }
            let mut msg = MSG::default();
            while PeekMessageW(&mut msg, None, 0, 0, PM_REMOVE).as_bool() {
                let _ = TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if ctx.borrow().should_quit {
                break;
            }

            let cmds: Vec<FlyoutCommand> = shared
                .lock()
                .map(|mut g| std::mem::take(&mut g.commands))
                .unwrap_or_default();

            let mut need_recreate = false;
            for cmd in cmds {
                match cmd {
                    FlyoutCommand::Open {
                        placement,
                        view,
                        theme,
                        is_light,
                    } => {
                        cur_w = placement.width.max(200) as u32;
                        cur_h = placement.height.max(160) as u32;
                        let _ = SetWindowPos(
                            hwnd,
                            HWND_TOPMOST,
                            placement.x,
                            placement.y,
                            cur_w as i32,
                            cur_h as i32,
                            SWP_SHOWWINDOW | SWP_FRAMECHANGED,
                        );
                        let cur_dpi = ctx.borrow().dpi;
                        if let (Some(surf), Some(dev)) = (surface.as_mut(), gfx.as_ref()) {
                            if let Ok(true) = surf.resize(dev, cur_w, cur_h, cur_dpi) {
                                need_recreate = true;
                            }
                        }
                        let _ = SetForegroundWindow(hwnd);
                        if let Ok(mut g) = shared.lock() {
                            g.view = Some(view);
                            g.theme = theme;
                            g.is_light = is_light;
                            g.dirty = true;
                        }
                    }
                    FlyoutCommand::Close => {
                        visible.store(false, Ordering::SeqCst);
                        let _ = ShowWindow(hwnd, SW_HIDE);
                    }
                    FlyoutCommand::Destroy => {
                        ctx.borrow_mut().should_quit = true;
                    }
                }
            }
            if ctx.borrow().should_quit {
                break;
            }

            if ctx.borrow().dpi_dirty {
                let mut cr = RECT::default();
                if GetClientRect(hwnd, &mut cr).is_ok() {
                    cur_w = (cr.right - cr.left).max(200) as u32;
                    cur_h = (cr.bottom - cr.top).max(160) as u32;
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
                }
                if let Ok(mut g) = shared.lock() {
                    g.dirty = true;
                }
            }

            let missing_gfx = surface.is_none() || gfx.is_none();
            let retry_due = next_recreate_at.is_none_or(|t| std::time::Instant::now() >= t);
            if need_recreate || (missing_gfx && retry_due) {
                let cur_dpi = ctx.borrow().dpi;
                if recreate_graphics(&mut gfx, &mut surface, hwnd, cur_w, cur_h, cur_dpi) {
                    if let Ok(mut g) = shared.lock() {
                        g.dirty = true;
                    }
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

            let render_job = shared.lock().ok().and_then(|mut g| {
                if g.dirty {
                    g.dirty = false;
                    g.view.clone().map(|v| (v, g.theme, g.is_light))
                } else {
                    None
                }
            });

            if let Some((view, theme, is_light)) = render_job {
                let mut lost = false;
                if let (Some(surf), Some(dev)) = (surface.as_mut(), gfx.as_ref()) {
                    if let Ok((next_hits, device_lost)) = surf.render_frame(dev, |canvas, lw, lh| {
                        canvas.clear(gili_core::color::RgbaColor::TRANSPARENT);
                        paint_flyout_view(
                            canvas,
                            RectF::new(0.0, 0.0, lw, lh),
                            &view,
                            theme,
                            is_light,
                        )
                    }) {
                        ctx.borrow_mut().hits = next_hits;
                        lost = device_lost;
                    }
                }
                if lost {
                    let cur_dpi = ctx.borrow().dpi;
                    if recreate_graphics(&mut gfx, &mut surface, hwnd, cur_w, cur_h, cur_dpi) {
                        if let Ok(mut g) = shared.lock() {
                            g.dirty = true;
                        }
                        recreate_backoff_ms = 0;
                        next_recreate_at = None;
                        continue;
                    } else {
                        recreate_backoff_ms = (recreate_backoff_ms.max(100) * 2).min(2000);
                        next_recreate_at = Some(
                            std::time::Instant::now()
                                + std::time::Duration::from_millis(recreate_backoff_ms as u64),
                        );
                    }
                }
            }

            let base_wait = if !visible.load(Ordering::Acquire) {
                500
            } else {
                64
            };
            let wait_ms = if recreate_backoff_ms > 0 {
                base_wait.min(recreate_backoff_ms)
            } else {
                base_wait
            };
            let _ = MsgWaitForMultipleObjects(None, false, wait_ms, QS_ALLINPUT);
        }

        if let (Some(old_surf), Some(old_dev)) = (surface.take(), gfx.as_ref()) {
            old_surf.release_for_recreate(old_dev);
        }
        gfx = None;
        let _ = gfx;
        drop(_tls_guard);
        let _ = DestroyWindow(hwnd);
        clear_session_flags();
    }
}
