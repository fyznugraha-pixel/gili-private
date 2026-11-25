use crate::host::input::{StandbyInputController, TransitionPhase};
use crate::host::{HostCommand, NativeStandbyAction, SharedHostInner, StandbyMonitorPlacement};
use crate::overlay::{paint_standby_overlay, StandbyHitMap};
use gili_native_gfx::{DCompSurface, GfxDevice};
use std::cell::RefCell;
use std::rc::Rc;
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex, Once};
use windows::core::w;
use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, POINT, RECT, WPARAM};
use windows::Win32::Graphics::Gdi::ScreenToClient;
use windows::Win32::System::Com::{CoInitializeEx, CoUninitialize, COINIT_APARTMENTTHREADED};
use windows::Win32::System::LibraryLoader::GetModuleHandleW;
use windows::Win32::System::Threading::{AttachThreadInput, GetCurrentThreadId};
use windows::Win32::UI::HiDpi::GetDpiForWindow;
use windows::Win32::UI::Input::KeyboardAndMouse::SetFocus;
use windows::Win32::UI::WindowsAndMessaging::{
    CreateWindowExW, DefWindowProcW, DestroyWindow, DispatchMessageW, GetClientRect,
    GetForegroundWindow, GetWindowThreadProcessId, LoadCursorW, MsgWaitForMultipleObjects,
    PeekMessageW, PostThreadMessageW, RegisterClassW, SetForegroundWindow, SetWindowPos,
    ShowCursor, ShowWindow, TranslateMessage, CS_HREDRAW, CS_VREDRAW, HWND_NOTOPMOST,
    HWND_TOPMOST, IDC_ARROW, MSG, PM_REMOVE, QS_ALLINPUT, SWP_FRAMECHANGED, SWP_NOACTIVATE,
    SWP_SHOWWINDOW, SW_SHOW, SW_SHOWNOACTIVATE, WM_CLOSE, WM_DESTROY, WM_DPICHANGED,
    WM_KEYDOWN, WM_LBUTTONDOWN, WM_MOUSEMOVE, WM_MOUSEWHEEL, WM_NULL, WM_SIZE, WNDCLASSW,
    WS_CLIPCHILDREN, WS_CLIPSIBLINGS, WS_EX_NOREDIRECTIONBITMAP, WS_EX_TOOLWINDOW, WS_EX_TOPMOST,
    WS_POPUP,
};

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

struct ThreadWindowContext {
    shared: Arc<Mutex<SharedHostInner>>,
    controller: StandbyInputController,
    hits: StandbyHitMap,
    dpi: f32,
    dpi_dirty: bool,
    logical_w: f32,
    needs_render: bool,
    should_quit: bool,
    cursor_hidden: bool,
}

thread_local! {
    static ACTIVE_CTX: RefCell<Option<Rc<RefCell<ThreadWindowContext>>>> = const { RefCell::new(None) };
}

struct TlsCtxGuard;

impl Drop for TlsCtxGuard {
    fn drop(&mut self) {
        ACTIVE_CTX.with(|c| *c.borrow_mut() = None);
    }
}

pub fn post_wake(tid: u32) {
    unsafe {
        let _ = PostThreadMessageW(tid, WM_NULL, WPARAM(0), LPARAM(0));
    }
}

pub fn is_hwnd_foreground(raw: isize) -> bool {
    let fg = unsafe { GetForegroundWindow() };
    fg.0 as isize == raw
}

fn emit_action(shared: &Arc<Mutex<SharedHostInner>>, action: NativeStandbyAction) {
    let cb = shared.lock().ok().and_then(|g| g.on_action.clone());
    if let Some(f) = cb {
        f(action);
    }
}

unsafe extern "system" fn wnd_proc(hwnd: HWND, msg: u32, wparam: WPARAM, lparam: LPARAM) -> LRESULT {
    let Some(ctx_rc) = ACTIVE_CTX.with(|cell| cell.borrow().clone()) else {
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    };

    let (handled, pending_emit) = {
        let Ok(mut ctx) = ctx_rc.try_borrow_mut() else {
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        };
        let scale = (ctx.dpi / 96.0).max(1.0);
        let mut handled = false;
        let mut action: Option<NativeStandbyAction> = None;

        match msg {
            WM_DPICHANGED => {
                // Keep explicit fullscreen monitor placement bounds instead of applying Win32's
                // scaled suggested rect, which otherwise clobbers cross-DPI Reposition/Open bounds.
                let new_dpi = ((wparam.0 & 0xFFFF) as u32).max(96) as f32;
                ctx.dpi = new_dpi;
                ctx.dpi_dirty = true;
                ctx.needs_render = true;
                handled = true;
            }
            WM_MOUSEMOVE => {
                let x = (lparam.0 & 0xFFFF) as i16 as i32;
                let y = ((lparam.0 >> 16) & 0xFFFF) as i16 as i32;
                let close_on_act = ctx
                    .shared
                    .lock()
                    .map(|g| g.state.close_on_activity)
                    .unwrap_or(false);
                let was_hud_vis = ctx.controller.hud_visible;
                action = ctx.controller.on_pointer_move(x, y, close_on_act);
                if (!was_hud_vis && ctx.controller.hud_visible) || action.is_some() {
                    ctx.needs_render = true;
                }
                handled = true;
            }
            WM_LBUTTONDOWN => {
                let x = ((lparam.0 & 0xFFFF) as i16 as f32) / scale;
                let y = (((lparam.0 >> 16) & 0xFFFF) as i16 as f32) / scale;
                let shared = Arc::clone(&ctx.shared);
                let hits_ptr: *const StandbyHitMap = &ctx.hits;
                action = shared
                    .lock()
                    .ok()
                    .and_then(|mut g| ctx.controller.on_click(x, y, &*hits_ptr, &mut g.state));
                ctx.needs_render = true;
                handled = true;
            }
            WM_MOUSEWHEEL => {
                let delta = ((wparam.0 >> 16) & 0xFFFF) as i16 as i32;
                let mut pt = POINT {
                    x: (lparam.0 & 0xFFFF) as i16 as i32,
                    y: ((lparam.0 >> 16) & 0xFFFF) as i16 as i32,
                };
                let _ = ScreenToClient(hwnd, &mut pt);
                let x_logical = pt.x as f32 / scale;
                let logical_w = ctx.logical_w;
                let shared = Arc::clone(&ctx.shared);
                action = shared
                    .lock()
                    .ok()
                    .and_then(|mut g| ctx.controller.on_wheel(x_logical, logical_w, delta, &mut g.state));
                ctx.needs_render = true;
                handled = true;
            }
            WM_KEYDOWN => {
                let vk = wparam.0 as u32;
                let shared = Arc::clone(&ctx.shared);
                action = shared
                    .lock()
                    .ok()
                    .and_then(|mut g| ctx.controller.on_key_down(vk, &mut g.state));
                ctx.needs_render = true;
                handled = true;
            }
            WM_SIZE => {
                ctx.needs_render = true;
            }
            WM_CLOSE => {
                action = Some(NativeStandbyAction::CloseRequested);
                handled = true;
            }
            WM_DESTROY => {
                ctx.should_quit = true;
                handled = true;
            }
            _ => {}
        }

        let pending = action.map(|a| (Arc::clone(&ctx.shared), a));
        (handled, pending)
    };

    if let Some((shared, act)) = pending_emit {
        emit_action(&shared, act);
    }

    if handled {
        LRESULT(0)
    } else {
        DefWindowProcW(hwnd, msg, wparam, lparam)
    }
}

fn apply_placement(hwnd: HWND, p: StandbyMonitorPlacement) {
    unsafe {
        let insert_after = if p.top_most { HWND_TOPMOST } else { HWND_NOTOPMOST };
        let flags = if p.focus {
            SWP_SHOWWINDOW | SWP_FRAMECHANGED
        } else {
            SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_FRAMECHANGED
        };
        let _ = SetWindowPos(hwnd, insert_after, p.left, p.top, p.width, p.height, flags);
        if p.focus {
            let fg = GetForegroundWindow();
            let fg_tid = if !fg.0.is_null() {
                GetWindowThreadProcessId(fg, None)
            } else {
                0
            };
            let cur_tid = GetCurrentThreadId();
            let attached = fg_tid != 0
                && fg_tid != cur_tid
                && AttachThreadInput(cur_tid, fg_tid, true).as_bool();
            let _ = SetForegroundWindow(hwnd);
            let _ = SetFocus(hwnd);
            if attached {
                let _ = AttachThreadInput(cur_tid, fg_tid, false);
            }
        }
    }
}

fn recreate_graphics(
    device: &mut Option<GfxDevice>,
    surface: &mut Option<DCompSurface>,
    hwnd: HWND,
    w: u32,
    h: u32,
    dpi: f32,
) -> bool {
    if let (Some(old_surf), Some(old_dev)) = (surface.take(), device.as_ref()) {
        old_surf.release_for_recreate(old_dev);
    }
    *device = None;
    let Ok(new_dev) = GfxDevice::new() else {
        return false;
    };
    let Ok(new_surf) = DCompSurface::create(&new_dev, hwnd, w, h, dpi) else {
        return false;
    };
    *device = Some(new_dev);
    *surface = Some(new_surf);
    true
}

pub(crate) fn run_host_loop(
    initial_placement: StandbyMonitorPlacement,
    shared: Arc<Mutex<SharedHostInner>>,
    open: Arc<AtomicBool>,
    closing: Arc<AtomicBool>,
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
    let class_name = w!("GiliNativeStandbyHostV1");
    REGISTER_CLASS.call_once(|| unsafe {
        let wc = WNDCLASSW {
            style: CS_HREDRAW | CS_VREDRAW,
            lpfnWndProc: Some(wnd_proc),
            hInstance: hinstance.into(),
            hCursor: LoadCursorW(None, IDC_ARROW).unwrap_or_default(),
            lpszClassName: class_name,
            ..Default::default()
        };
        RegisterClassW(&wc);
    });

    let ex_style = WS_EX_NOREDIRECTIONBITMAP
        | WS_EX_TOOLWINDOW
        | if initial_placement.top_most {
            WS_EX_TOPMOST
        } else {
            windows::Win32::UI::WindowsAndMessaging::WINDOW_EX_STYLE(0)
        };

    let hwnd_res = unsafe {
        CreateWindowExW(
            ex_style,
            class_name,
            w!("Gili StandBy Native"),
            WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
            initial_placement.left,
            initial_placement.top,
            initial_placement.width.max(1),
            initial_placement.height.max(1),
            None,
            None,
            hinstance,
            None,
        )
    };

    let Ok(hwnd) = hwnd_res else {
        if session_id.load(Ordering::Acquire) == my_session {
            open.store(false, Ordering::SeqCst);
            closing.store(false, Ordering::SeqCst);
            thread_id.store(0, Ordering::Release);
            emit_action(&shared, NativeStandbyAction::WindowDestroyed);
        }
        return;
    };

    if session_id.load(Ordering::Acquire) == my_session {
        hwnd_raw.store(hwnd.0 as isize, Ordering::Release);
    }

    let dpi = unsafe { GetDpiForWindow(hwnd).max(96) as f32 };
    let reduced_motion = shared.lock().map(|g| g.state.reduced_motion).unwrap_or(false);
    let ctx = Rc::new(RefCell::new(ThreadWindowContext {
        shared: Arc::clone(&shared),
        controller: StandbyInputController::new(reduced_motion),
        hits: StandbyHitMap::new(),
        dpi,
        dpi_dirty: false,
        logical_w: initial_placement.width.max(1) as f32 / (dpi / 96.0).max(1.0),
        needs_render: true,
        should_quit: false,
        cursor_hidden: false,
    }));
    ACTIVE_CTX.with(|c| *c.borrow_mut() = Some(Rc::clone(&ctx)));
    let _tls_guard = TlsCtxGuard;

    let mut cur_w = initial_placement.width.max(1) as u32;
    let mut cur_h = initial_placement.height.max(1) as u32;
    let mut device: Option<GfxDevice> = match GfxDevice::new() {
        Ok(d) => Some(d),
        Err(err) => {
            eprintln!("[gili-standby] GfxDevice init failed: {err}");
            drop(_tls_guard);
            cleanup_window(hwnd, &open, &closing, &thread_id, &hwnd_raw, &shared, my_session, &session_id);
            return;
        }
    };
    let mut surface: Option<DCompSurface> =
        match DCompSurface::create(device.as_ref().unwrap(), hwnd, cur_w, cur_h, dpi) {
            Ok(s) => Some(s),
            Err(err) => {
                eprintln!("[gili-standby] DCompSurface init failed: {err}");
                drop(device);
                drop(_tls_guard);
                cleanup_window(hwnd, &open, &closing, &thread_id, &hwnd_raw, &shared, my_session, &session_id);
                return;
            }
        };

    unsafe {
        let _ = ShowWindow(
            hwnd,
            if initial_placement.focus {
                SW_SHOW
            } else {
                SW_SHOWNOACTIVATE
            },
        );
    }
    apply_placement(hwnd, initial_placement);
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
            if guard.dirty {
                ctx.borrow_mut().needs_render = true;
                guard.dirty = false;
            }
            cmds.append(&mut guard.commands);
        }

        let mut need_recreate = false;
        for cmd in cmds {
            match cmd {
                HostCommand::Reopen(p) | HostCommand::Reposition(p) => {
                    let is_reopen = matches!(cmd, HostCommand::Reopen(_));
                    apply_placement(hwnd, p);
                    let next_dpi = unsafe { GetDpiForWindow(hwnd).max(96) as f32 };
                    cur_w = p.width.max(1) as u32;
                    cur_h = p.height.max(1) as u32;
                    let mut logical_w = cur_w as f32 / (next_dpi / 96.0).max(1.0);
                    if let (Some(surf), Some(dev)) = (surface.as_mut(), device.as_ref()) {
                        match surf.resize(dev, cur_w, cur_h, next_dpi) {
                            Ok(true) => need_recreate = true,
                            Ok(false) => logical_w = surf.logical_size().0,
                            Err(err) => eprintln!("[gili-standby] Resize error: {err}"),
                        }
                    }
                    let rm = shared.lock().map(|g| g.state.reduced_motion).unwrap_or(false);
                    let mut c = ctx.borrow_mut();
                    c.dpi = next_dpi;
                    c.logical_w = logical_w;
                    if is_reopen {
                        c.controller.reset_for_reopen(rm);
                    } else if c.controller.phase == TransitionPhase::Exiting {
                        c.controller.phase = TransitionPhase::Visible;
                    }
                    c.needs_render = true;
                }
                HostCommand::RequestSmoothClose => {
                    let rm = shared.lock().map(|g| g.state.reduced_motion).unwrap_or(false);
                    let mut c = ctx.borrow_mut();
                    c.controller.begin_exit(rm);
                    c.needs_render = true;
                }
                HostCommand::DestroyImmediate => {
                    ctx.borrow_mut().should_quit = true;
                }
            }
        }

        if ctx.borrow().should_quit {
            break;
        }

        if ctx.borrow().dpi_dirty {
            let mut cr = RECT::default();
            if unsafe { GetClientRect(hwnd, &mut cr).is_ok() } {
                cur_w = (cr.right - cr.left).max(1) as u32;
                cur_h = (cr.bottom - cr.top).max(1) as u32;
            }
            let next_dpi = {
                let mut c = ctx.borrow_mut();
                c.dpi_dirty = false;
                c.logical_w = cur_w as f32 / (c.dpi / 96.0).max(1.0);
                c.needs_render = true;
                c.dpi
            };
            if let (Some(surf), Some(dev)) = (surface.as_mut(), device.as_ref()) {
                match surf.resize(dev, cur_w, cur_h, next_dpi) {
                    Ok(true) => need_recreate = true,
                    Ok(false) => {
                        ctx.borrow_mut().logical_w = surf.logical_size().0;
                    }
                    Err(err) => eprintln!("[gili-standby] DPI resize error: {err}"),
                }
            }
        }

        let missing_gfx = surface.is_none() || device.is_none();
        let retry_due = next_recreate_at.is_none_or(|t| std::time::Instant::now() >= t);
        if need_recreate || (missing_gfx && retry_due) {
            let cur_dpi = ctx.borrow().dpi;
            if recreate_graphics(&mut device, &mut surface, hwnd, cur_w, cur_h, cur_dpi) {
                ctx.borrow_mut().needs_render = true;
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

        let (close_done, wake_ms, should_render, state_snapshot) = {
            let mut guard = match shared.lock() {
                Ok(g) => g,
                Err(_) => break,
            };
            let mut c = ctx.borrow_mut();
            let (done, wms) = c.controller.tick(&mut guard.state);
            let want_hide_cursor = guard.state.close_on_activity || !c.controller.hud_visible;
            if want_hide_cursor != c.cursor_hidden {
                unsafe {
                    ShowCursor(!want_hide_cursor);
                }
                c.cursor_hidden = want_hide_cursor;
            }
            let render = c.needs_render || c.controller.last_visual_changed;
            let snap = if render {
                Some(guard.state.clone())
            } else {
                None
            };
            (done, wms, render, snap)
        };

        if close_done {
            break;
        }

        let mut lost = false;
        if should_render {
            if let (Some(surf), Some(dev), Some(snap)) =
                (surface.as_mut(), device.as_ref(), state_snapshot.as_ref())
            {
                match surf.render_frame(dev, |canvas, lw, lh| {
                    paint_standby_overlay(canvas, lw, lh, snap)
                }) {
                    Ok((new_hits, device_lost)) => {
                        let mut c = ctx.borrow_mut();
                        c.hits = new_hits;
                        c.needs_render = false;
                        lost = device_lost;
                    }
                    Err(err) => {
                        eprintln!("[gili-standby] Render error: {err}");
                    }
                }
            }
        }

        if lost {
            let cur_dpi = ctx.borrow().dpi;
            if recreate_graphics(&mut device, &mut surface, hwnd, cur_w, cur_h, cur_dpi) {
                ctx.borrow_mut().needs_render = true;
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

        let wait_ms = if recreate_backoff_ms > 0 {
            wake_ms.max(16).min(recreate_backoff_ms)
        } else {
            wake_ms.max(16)
        };
        unsafe {
            let _ = MsgWaitForMultipleObjects(None, false, wait_ms, QS_ALLINPUT);
        }
    }

    if ctx.borrow().cursor_hidden {
        unsafe {
            ShowCursor(true);
        }
    }
    if let (Some(old_surf), Some(old_dev)) = (surface.take(), device.as_ref()) {
        old_surf.release_for_recreate(old_dev);
    }
    drop(surface);
    drop(device);
    drop(_tls_guard);
    cleanup_window(hwnd, &open, &closing, &thread_id, &hwnd_raw, &shared, my_session, &session_id);
}

fn cleanup_window(
    hwnd: HWND,
    open: &AtomicBool,
    closing: &AtomicBool,
    thread_id: &AtomicU32,
    hwnd_raw: &AtomicIsize,
    shared: &Arc<Mutex<SharedHostInner>>,
    my_session: u64,
    session_id: &AtomicU64,
) {
    unsafe {
        let _ = DestroyWindow(hwnd);
    }
    if session_id.load(Ordering::Acquire) == my_session {
        hwnd_raw.store(0, Ordering::Release);
        thread_id.store(0, Ordering::Release);
        open.store(false, Ordering::SeqCst);
        closing.store(false, Ordering::SeqCst);
        emit_action(shared, NativeStandbyAction::WindowDestroyed);
    }
}
