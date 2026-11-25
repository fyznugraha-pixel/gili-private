use crate::host::controller::{NotchController, NotchTriggerMode};
use crate::host::{HostCommand, NativeNotchAction, NotchPlacement, SharedHostInner};
use crate::model::{ExpandedTabId, NotchHitMap, NotchVariant};
use crate::renderer::paint_notch;
use gili_core::color::RgbaColor;
use gili_native_gfx::{DCompSurface, GfxDevice};
use std::cell::RefCell;
use std::rc::Rc;
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex, Once};
use windows::core::w;
use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, POINT, RECT, WPARAM};
use windows::Win32::System::Com::{CoInitializeEx, CoUninitialize, COINIT_APARTMENTTHREADED};
use windows::Win32::System::LibraryLoader::GetModuleHandleW;
use windows::Win32::System::Threading::GetCurrentThreadId;
use windows::Win32::UI::HiDpi::GetDpiForWindow;
use windows::Win32::UI::Shell::{DragAcceptFiles, DragFinish, DragQueryFileW, HDROP};
use windows::Win32::UI::WindowsAndMessaging::{
    CreateWindowExW, DefWindowProcW, DestroyWindow, DispatchMessageW, GetClientRect, GetCursorPos,
    GetWindowLongPtrW, GetWindowRect, LoadCursorW, MsgWaitForMultipleObjects, PeekMessageW,
    PostThreadMessageW, RegisterClassW, SetWindowLongPtrW, SetWindowPos, ShowWindow,
    TranslateMessage, CS_DBLCLKS, CS_HREDRAW, CS_VREDRAW, GWL_EXSTYLE, HTTRANSPARENT, HWND_TOPMOST,
    IDC_ARROW, MSG, PM_REMOVE, QS_ALLINPUT, SWP_FRAMECHANGED, SWP_NOACTIVATE, SWP_NOMOVE,
    SWP_NOSIZE, SWP_NOZORDER, SWP_SHOWWINDOW, SW_HIDE, SW_SHOWNOACTIVATE, WM_CLOSE, WM_DESTROY,
    WM_DPICHANGED, WM_DROPFILES, WM_LBUTTONDOWN, WM_MOUSEHWHEEL, WM_MOUSEWHEEL, WM_NCHITTEST,
    WM_NULL, WNDCLASSW, WS_CLIPCHILDREN, WS_CLIPSIBLINGS, WS_EX_ACCEPTFILES, WS_EX_LAYERED,
    WS_EX_NOACTIVATE, WS_EX_NOREDIRECTIONBITMAP, WS_EX_TOOLWINDOW, WS_EX_TOPMOST,
    WS_EX_TRANSPARENT, WS_POPUP,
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
    controller: NotchController,
    hits: NotchHitMap,
    dpi: f32,
    dpi_dirty: bool,
    is_click_through: bool,
    needs_render: bool,
    should_quit: bool,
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

fn emit_action(shared: &Arc<Mutex<SharedHostInner>>, action: NativeNotchAction) {
    let cb = shared.lock().ok().and_then(|g| g.on_action.clone());
    if let Some(f) = cb {
        f(action);
    }
}

fn set_click_through(hwnd: HWND, ignore: bool) {
    unsafe {
        let cur = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        let mask = (WS_EX_LAYERED.0 | WS_EX_TRANSPARENT.0) as isize;
        let next = if ignore { cur | mask } else { cur & !mask };
        if next != cur {
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, next);
            let _ = SetWindowPos(
                hwnd,
                None,
                0,
                0,
                0,
                0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED,
            );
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

fn extract_dropped_paths(hdrop: HDROP) -> Vec<String> {
    let mut paths = Vec::new();
    unsafe {
        let count = DragQueryFileW(hdrop, 0xFFFF_FFFF, None);
        for i in 0..count {
            let len = DragQueryFileW(hdrop, i, None);
            if len == 0 {
                continue;
            }
            let mut buf = vec![0u16; (len + 1) as usize];
            let read = DragQueryFileW(hdrop, i, Some(&mut buf));
            if read > 0 {
                paths.push(String::from_utf16_lossy(&buf[..read as usize]));
            }
        }
        DragFinish(hdrop);
    }
    paths
}

unsafe extern "system" fn wnd_proc(
    hwnd: HWND,
    msg: u32,
    wparam: WPARAM,
    lparam: LPARAM,
) -> LRESULT {
    let Some(ctx_rc) = ACTIVE_CTX.with(|cell| cell.borrow().clone()) else {
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    };

    let mut deferred_dpi_rect: Option<RECT> = None;
    let mut pending_emit: Option<(Arc<Mutex<SharedHostInner>>, NativeNotchAction)> = None;
    let handled = {
        let Ok(mut ctx) = ctx_rc.try_borrow_mut() else {
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        };
        let sf = (ctx.dpi / 96.0).max(1.0);

        match msg {
            WM_DPICHANGED => {
                let new_dpi = ((wparam.0 & 0xFFFF) as u32).max(96) as f32;
                ctx.dpi = new_dpi;
                ctx.dpi_dirty = true;
                ctx.needs_render = true;
                deferred_dpi_rect = Some(*(lparam.0 as *const RECT));
                Some(LRESULT(0))
            }
            WM_NCHITTEST => {
                if ctx.is_click_through {
                    Some(LRESULT(HTTRANSPARENT as isize))
                } else {
                    None
                }
            }
            WM_LBUTTONDOWN => {
                let px = (lparam.0 & 0xFFFF) as i16 as f32 / sf;
                let py = ((lparam.0 >> 16) & 0xFFFF) as i16 as f32 / sf;
                let shared = Arc::clone(&ctx.shared);
                let hits_ptr: *const NotchHitMap = &ctx.hits;
                let act = shared
                    .lock()
                    .ok()
                    .and_then(|mut g| ctx.controller.handle_left_down(px, py, &*hits_ptr, &mut g.state));
                if let Some(a) = act {
                    ctx.needs_render = true;
                    pending_emit = Some((shared, a));
                }
                Some(LRESULT(0))
            }
            WM_MOUSEWHEEL | WM_MOUSEHWHEEL => {
                let delta = ((wparam.0 >> 16) & 0xFFFF) as i16 as i32;
                let shared = Arc::clone(&ctx.shared);
                let act = shared
                    .lock()
                    .ok()
                    .and_then(|mut g| ctx.controller.handle_wheel(delta, &mut g.state));
                if let Some(a) = act {
                    ctx.needs_render = true;
                    pending_emit = Some((shared, a));
                }
                Some(LRESULT(0))
            }
            WM_DROPFILES => {
                let hdrop = HDROP(wparam.0 as *mut std::ffi::c_void);
                let paths = extract_dropped_paths(hdrop);
                if !paths.is_empty() {
                    let shared = Arc::clone(&ctx.shared);
                    if let Ok(mut g) = shared.lock() {
                        g.state.variant = NotchVariant::Expanded;
                        g.state.frame.active_tab = ExpandedTabId::DropShelf;
                        g.state.frame.title = ExpandedTabId::DropShelf.default_title(false).to_string();
                        g.state.frame.hide_title_bar = false;
                        g.state.frame.is_music_page = false;
                        g.state.frame.is_notifications_active = false;
                        g.state.frame.is_settings_active = false;
                        if let Some(idx) = g.state.frame.tabs.iter().position(|t| *t == ExpandedTabId::DropShelf) {
                            g.state.frame.current_page_index = idx;
                            g.state.frame.has_prev = idx > 0;
                            g.state.frame.has_next = idx + 1 < g.state.frame.tabs.len();
                        }
                        g.dirty = true;
                    }
                    ctx.needs_render = true;
                    pending_emit = Some((shared, NativeNotchAction::FilesDropped(paths)));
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
    if let Some((shared, act)) = pending_emit {
        emit_action(&shared, act);
    }

    match handled {
        Some(res) => res,
        None => DefWindowProcW(hwnd, msg, wparam, lparam),
    }
}

pub fn run_host_loop(
    initial: NotchPlacement,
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
    let class_name = w!("GiliNativeNotchHost");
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

    let ex_style = WS_EX_NOREDIRECTIONBITMAP
        | WS_EX_TOOLWINDOW
        | WS_EX_TOPMOST
        | WS_EX_NOACTIVATE
        | WS_EX_ACCEPTFILES
        | WS_EX_LAYERED
        | WS_EX_TRANSPARENT;

    let hwnd = match unsafe {
        CreateWindowExW(
            ex_style,
            class_name,
            w!("Gili Native Notch"),
            WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
            initial.x,
            initial.y,
            initial.width.max(1),
            initial.height.max(1),
            None,
            None,
            hinstance,
            None,
        )
    } {
        Ok(h) => h,
        Err(err) => {
            eprintln!("[gili-notch] CreateWindowExW failed: {err}");
            if session_id.load(Ordering::Acquire) == my_session {
                thread_id.store(0, Ordering::Release);
                running.store(false, Ordering::SeqCst);
                visible.store(false, Ordering::SeqCst);
                emit_action(&shared, NativeNotchAction::WindowDestroyed);
            }
            return;
        }
    };

    unsafe { DragAcceptFiles(hwnd, true) };
    if session_id.load(Ordering::Acquire) == my_session {
        hwnd_raw.store(hwnd.0 as isize, Ordering::Release);
    }

    let dpi = unsafe { GetDpiForWindow(hwnd).max(96) as f32 };
    let (init_state, init_trigger) = shared
        .lock()
        .map(|g| (g.state.clone(), g.trigger_mode))
        .unwrap_or_else(|_| (Default::default(), NotchTriggerMode::Hover));

    let mut controller = NotchController::new(&init_state);
    controller.trigger_mode = init_trigger;

    let ctx = Rc::new(RefCell::new(ThreadWindowContext {
        shared: Arc::clone(&shared),
        controller,
        hits: NotchHitMap::default(),
        dpi,
        dpi_dirty: false,
        is_click_through: true,
        needs_render: true,
        should_quit: false,
    }));
    ACTIVE_CTX.with(|c| *c.borrow_mut() = Some(Rc::clone(&ctx)));
    let _tls_guard = TlsCtxGuard;

    let mut cur_w = initial.width.max(1) as u32;
    let mut cur_h = initial.height.max(1) as u32;
    let mut device: Option<GfxDevice> = match GfxDevice::new() {
        Ok(d) => Some(d),
        Err(err) => {
            eprintln!("[gili-notch] GfxDevice init failed: {err}");
            drop(_tls_guard);
            cleanup_window(hwnd, &running, &visible, &thread_id, &hwnd_raw, &shared, my_session, &session_id);
            return;
        }
    };
    let mut surface: Option<DCompSurface> =
        match DCompSurface::create(device.as_ref().unwrap(), hwnd, cur_w, cur_h, dpi) {
            Ok(s) => Some(s),
            Err(err) => {
                eprintln!("[gili-notch] DCompSurface init failed: {err}");
                drop(device);
                drop(_tls_guard);
                cleanup_window(hwnd, &running, &visible, &thread_id, &hwnd_raw, &shared, my_session, &session_id);
                return;
            }
        };

    unsafe {
        let _ = ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    }

    let mut last_was_hidden = false;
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
            let mut c = ctx.borrow_mut();
            c.controller.trigger_mode = guard.trigger_mode;
            if guard.dirty {
                c.needs_render = true;
                guard.dirty = false;
            }
            cmds.append(&mut guard.commands);
        }

        let mut need_recreate = false;
        for cmd in cmds {
            match cmd {
                HostCommand::Show(placement) => {
                    if let Some(p) = placement {
                        cur_w = p.width.max(1) as u32;
                        cur_h = p.height.max(1) as u32;
                        unsafe {
                            let _ = SetWindowPos(
                                hwnd,
                                HWND_TOPMOST,
                                p.x,
                                p.y,
                                p.width,
                                p.height,
                                SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_FRAMECHANGED,
                            );
                        }
                        let cur_dpi = ctx.borrow().dpi;
                        if let (Some(surf), Some(dev)) = (surface.as_mut(), device.as_ref()) {
                            match surf.resize(dev, cur_w, cur_h, cur_dpi) {
                                Ok(true) => need_recreate = true,
                                Ok(false) => {}
                                Err(err) => eprintln!("[gili-notch] Resize error: {err}"),
                            }
                        }
                    } else {
                        unsafe {
                            let _ = ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                        }
                    }
                    visible.store(true, Ordering::SeqCst);
                    ctx.borrow_mut().needs_render = true;
                }
                HostCommand::Reposition(p) => {
                    cur_w = p.width.max(1) as u32;
                    cur_h = p.height.max(1) as u32;
                    unsafe {
                        let _ = SetWindowPos(
                            hwnd,
                            HWND_TOPMOST,
                            p.x,
                            p.y,
                            p.width,
                            p.height,
                            SWP_NOACTIVATE | SWP_FRAMECHANGED,
                        );
                    }
                    let cur_dpi = unsafe { GetDpiForWindow(hwnd).max(96) as f32 };
                    ctx.borrow_mut().dpi = cur_dpi;
                    if let (Some(surf), Some(dev)) = (surface.as_mut(), device.as_ref()) {
                        match surf.resize(dev, cur_w, cur_h, cur_dpi) {
                            Ok(true) => need_recreate = true,
                            Ok(false) => {}
                            Err(err) => eprintln!("[gili-notch] Reposition resize error: {err}"),
                        }
                    }
                    ctx.borrow_mut().needs_render = true;
                }
                HostCommand::Hide => {
                    visible.store(false, Ordering::SeqCst);
                    set_click_through(hwnd, true);
                    ctx.borrow_mut().is_click_through = true;
                    unsafe {
                        let _ = ShowWindow(hwnd, SW_HIDE);
                    }
                }
                HostCommand::Destroy => ctx.borrow_mut().should_quit = true,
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
            let cur_dpi = {
                let mut c = ctx.borrow_mut();
                c.dpi_dirty = false;
                c.needs_render = true;
                c.dpi
            };
            if let (Some(surf), Some(dev)) = (surface.as_mut(), device.as_ref()) {
                match surf.resize(dev, cur_w, cur_h, cur_dpi) {
                    Ok(true) => need_recreate = true,
                    Ok(false) => {}
                    Err(err) => eprintln!("[gili-notch] DPI resize error: {err}"),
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

        if !visible.load(Ordering::Acquire) {
            unsafe {
                let _ = MsgWaitForMultipleObjects(None, false, 200, QS_ALLINPUT);
            }
            continue;
        }

        let sf = (ctx.borrow().dpi / 96.0).max(1.0);
        let canvas_w = cur_w as f32 / sf;
        let canvas_h = cur_h as f32 / sf;

        // Dynamic cross-process click-through outside active notch body
        let mut cur = POINT::default();
        let mut wr = RECT::default();
        let inside_body = unsafe { GetCursorPos(&mut cur).is_ok() && GetWindowRect(hwnd, &mut wr).is_ok() }
            && {
                let lx = (cur.x - wr.left) as f32 / sf;
                let ly = (cur.y - wr.top) as f32 / sf;
                ctx.borrow().controller.is_point_in_active_body(lx, ly)
            };

        let (hover_action, wake_ms, body_rect, animating, state_snapshot) = {
            let Ok(mut guard) = shared.lock() else {
                break;
            };
            let mut c = ctx.borrow_mut();
            let act = c.controller.update_hover(inside_body, &mut guard.state);
            let next_nav_hovered = inside_body && guard.state.variant == NotchVariant::Expanded;
            if guard.state.frame.nav_hovered != next_nav_hovered {
                guard.state.frame.nav_hovered = next_nav_hovered;
                c.needs_render = true;
            }
            let wms = c.controller.tick(canvas_w, canvas_h, &guard.state);
            let anim = c.controller.is_animating(&guard.state);
            if act.is_some() {
                c.needs_render = true;
            }
            (act, wms, c.controller.active_body_rect, anim, guard.state.clone())
        };

        let want_ignore = state_snapshot.variant == NotchVariant::Hidden || !inside_body;
        if want_ignore != ctx.borrow().is_click_through {
            set_click_through(hwnd, want_ignore);
            ctx.borrow_mut().is_click_through = want_ignore;
        }

        if let Some(act) = hover_action {
            emit_action(&shared, act);
        }

        let is_hidden = state_snapshot.variant == NotchVariant::Hidden;
        let should_render = if is_hidden {
            !last_was_hidden
        } else {
            ctx.borrow().needs_render || animating || last_was_hidden
        };

        let mut lost = false;
        if should_render {
            if let (Some(surf), Some(dev)) = (surface.as_mut(), device.as_ref()) {
                match surf.render_frame(dev, |canvas, _lw, _lh| {
                    canvas.clear(RgbaColor::TRANSPARENT);
                    if is_hidden {
                        crate::model::NotchRenderOutput::default()
                    } else {
                        paint_notch(canvas, body_rect, &state_snapshot)
                    }
                }) {
                    Ok((out, device_lost)) => {
                        let mut c = ctx.borrow_mut();
                        c.hits = out.hit_map;
                        c.needs_render = false;
                        last_was_hidden = is_hidden;
                        lost = device_lost;
                    }
                    Err(err) => eprintln!("[gili-notch] Render error: {err}"),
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

        let sleep_ms = if recreate_backoff_ms > 0 {
            wake_ms.max(16).min(recreate_backoff_ms)
        } else {
            wake_ms.max(16)
        };
        unsafe {
            let _ = MsgWaitForMultipleObjects(None, false, sleep_ms, QS_ALLINPUT);
        }
    }

    if let (Some(old_surf), Some(old_dev)) = (surface.take(), device.as_ref()) {
        old_surf.release_for_recreate(old_dev);
    }
    drop(surface);
    drop(device);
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
        let _ = DestroyWindow(hwnd);
    }
    if session_id.load(Ordering::Acquire) == my_session {
        hwnd_raw.store(0, Ordering::Release);
        thread_id.store(0, Ordering::Release);
        visible.store(false, Ordering::SeqCst);
        running.store(false, Ordering::SeqCst);
        emit_action(shared, NativeNotchAction::WindowDestroyed);
    }
}
