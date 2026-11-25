use crate::host::{DockCommand, DockPlacement, NativeTaskbarAction, SharedDockInner};
use crate::renderer::{paint_taskbar_dock, TaskbarHitAction, TaskbarHitMap};
use gili_native_gfx::{DCompSurface, GfxDevice};
use std::cell::RefCell;
use std::rc::Rc;
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex, Once};
use windows::core::w;
use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, POINT, RECT, WPARAM};
use windows::Win32::Graphics::Gdi::ClientToScreen;
use windows::Win32::System::Com::{CoInitializeEx, CoUninitialize, COINIT_APARTMENTTHREADED};
use windows::Win32::System::LibraryLoader::GetModuleHandleW;
use windows::Win32::System::Threading::GetCurrentThreadId;
use windows::Win32::UI::HiDpi::GetDpiForWindow;
use windows::Win32::UI::Input::KeyboardAndMouse::{
    TrackMouseEvent, TME_LEAVE, TRACKMOUSEEVENT,
};
use windows::Win32::UI::WindowsAndMessaging::{
    CreateWindowExW, DefWindowProcW, DestroyWindow, DispatchMessageW, GetClientRect, GetCursorPos,
    GetWindowLongPtrW, GetWindowRect, LoadCursorW, MsgWaitForMultipleObjects, PeekMessageW,
    PostThreadMessageW, RegisterClassW, SetWindowLongPtrW, SetWindowPos, ShowWindow,
    TranslateMessage, CS_HREDRAW, CS_VREDRAW, GWL_EXSTYLE, HTTRANSPARENT, HWND_TOPMOST, IDC_ARROW,
    MSG, PM_REMOVE, QS_ALLINPUT, SWP_FRAMECHANGED, SWP_NOACTIVATE, SWP_NOMOVE, SWP_NOSIZE,
    SWP_NOZORDER, SWP_SHOWWINDOW, SW_HIDE, SW_SHOWNOACTIVATE, WM_CLOSE, WM_DESTROY, WM_DPICHANGED,
    WM_LBUTTONDOWN, WM_MOUSEMOVE, WM_NCHITTEST, WM_NULL, WM_RBUTTONDOWN, WNDCLASSW,
    WS_CLIPCHILDREN, WS_CLIPSIBLINGS, WS_EX_LAYERED, WS_EX_NOACTIVATE, WS_EX_NOREDIRECTIONBITMAP,
    WS_EX_TOOLWINDOW, WS_EX_TOPMOST, WS_EX_TRANSPARENT, WS_POPUP,
};

const WM_MOUSELEAVE: u32 = 0x02A3;

static REGISTER_DOCK_CLASS: Once = Once::new();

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

struct DockWindowCtx {
    shared: Arc<Mutex<SharedDockInner>>,
    visible: Arc<AtomicBool>,
    hits: TaskbarHitMap,
    dpi: f32,
    dpi_dirty: bool,
    tracking_leave: bool,
    is_click_through: bool,
    should_quit: bool,
}

thread_local! {
    static DOCK_CTX: RefCell<Option<Rc<RefCell<DockWindowCtx>>>> = const { RefCell::new(None) };
}

struct TlsDockGuard;

impl Drop for TlsDockGuard {
    fn drop(&mut self) {
        DOCK_CTX.with(|c| *c.borrow_mut() = None);
    }
}

pub fn post_wake(tid: u32) {
    if tid != 0 {
        unsafe {
            let _ = PostThreadMessageW(tid, WM_NULL, WPARAM(0), LPARAM(0));
        }
    }
}

fn emit_action(shared: &Arc<Mutex<SharedDockInner>>, action: NativeTaskbarAction) {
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

fn resolve_dock_click(hwnd: HWND, ctx: &DockWindowCtx, lx: f32, ly: f32) -> Option<NativeTaskbarAction> {
    let entry = ctx
        .hits
        .entries
        .iter()
        .rev()
        .find(|e| lx >= e.rect.x && lx <= e.rect.right() && ly >= e.rect.y && ly <= e.rect.bottom())
        .cloned()?;

    let hit_rect = entry.rect;
    let action = entry.action;
    let mut wr = RECT::default();
    let _ = unsafe { GetWindowRect(hwnd, &mut wr) };
    let scale = ctx.dpi / 96.0;
    let ax = wr.left + (hit_rect.x * scale).round() as i32;
    let ay = wr.top + (hit_rect.y * scale).round() as i32;
    let aw = (hit_rect.w * scale).round() as i32;
    let ah = (hit_rect.h * scale).round() as i32;

    Some(match action {
        TaskbarHitAction::Start => NativeTaskbarAction::ToggleFlyout {
            target: "start".into(),
            anchor_x: ax,
            anchor_y: ay,
            anchor_w: aw,
            anchor_h: ah,
        },
        TaskbarHitAction::Search => NativeTaskbarAction::ToggleFlyout {
            target: "search".into(),
            anchor_x: ax,
            anchor_y: ay,
            anchor_w: aw,
            anchor_h: ah,
        },
        TaskbarHitAction::HiddenTray => NativeTaskbarAction::ToggleFlyout {
            target: "tray".into(),
            anchor_x: ax,
            anchor_y: ay,
            anchor_w: aw,
            anchor_h: ah,
        },
        TaskbarHitAction::ControlCenter => NativeTaskbarAction::ToggleFlyout {
            target: "quickSettings".into(),
            anchor_x: ax,
            anchor_y: ay,
            anchor_w: aw,
            anchor_h: ah,
        },
        TaskbarHitAction::Volume => NativeTaskbarAction::ToggleFlyout {
            target: "volume".into(),
            anchor_x: ax,
            anchor_y: ay,
            anchor_w: aw,
            anchor_h: ah,
        },
        TaskbarHitAction::ClockCalendar | TaskbarHitAction::Notifications => {
            NativeTaskbarAction::ToggleFlyout {
                target: "notificationsCalendar".into(),
                anchor_x: ax,
                anchor_y: ay,
                anchor_w: aw,
                anchor_h: ah,
            }
        }
        TaskbarHitAction::AppClick(app_id) => {
            let hwnd_opt = ctx.shared.lock().ok().and_then(|g| {
                g.state
                    .apps
                    .iter()
                    .find(|a| a.id == app_id)
                    .and_then(|a| a.hwnd.map(|h| h as isize))
            });
            NativeTaskbarAction::ActivateApp { app_id, hwnd: hwnd_opt }
        }
        TaskbarHitAction::ModuleClick(mod_id) => NativeTaskbarAction::ModuleClick {
            module_id: mod_id,
            anchor_x: ax,
            anchor_y: ay,
            anchor_w: aw,
            anchor_h: ah,
        },
        TaskbarHitAction::ModuleSubAction { module_id, action } => {
            NativeTaskbarAction::ModuleSubAction { module_id, action }
        }
    })
}

unsafe extern "system" fn dock_wnd_proc(
    hwnd: HWND,
    msg: u32,
    wparam: WPARAM,
    lparam: LPARAM,
) -> LRESULT {
    let Some(ctx_rc) = DOCK_CTX.with(|cell| cell.borrow().clone()) else {
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    };

    let mut hide_window = false;
    let mut deferred_dpi_rect: Option<RECT> = None;
    let mut track_leave = false;
    let mut pending_emit: Option<(Arc<Mutex<SharedDockInner>>, NativeTaskbarAction)> = None;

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
            WM_NCHITTEST => {
                if ctx.is_click_through {
                    Some(LRESULT(HTTRANSPARENT as isize))
                } else {
                    None
                }
            }
            WM_MOUSEMOVE => {
                if !ctx.tracking_leave {
                    ctx.tracking_leave = true;
                    track_leave = true;
                }
                let lx = (lparam.0 as i16) as f32 / scale;
                let ly = ((lparam.0 >> 16) as i16) as f32 / scale;
                let hit = ctx.hits.hit_test(lx, ly);
                let hovered_start = matches!(hit, Some(TaskbarHitAction::Start));
                let hovered_search = matches!(hit, Some(TaskbarHitAction::Search));
                let hovered_tray_id = hit.as_ref().and_then(|a| match a {
                    TaskbarHitAction::HiddenTray => Some("hiddenTray".to_string()),
                    TaskbarHitAction::ControlCenter | TaskbarHitAction::Volume => {
                        Some("systemIcons".to_string())
                    }
                    TaskbarHitAction::Notifications => Some("notifications".to_string()),
                    TaskbarHitAction::ClockCalendar => Some("clockDate".to_string()),
                    _ => None,
                });
                let hovered_app_id = hit.as_ref().and_then(|a| match a {
                    TaskbarHitAction::AppClick(id) => Some(id.as_str()),
                    _ => None,
                });
                let hovered_mod = hit.as_ref().and_then(|a| match a {
                    TaskbarHitAction::ModuleClick(id) => Some(id.clone()),
                    TaskbarHitAction::ModuleSubAction { module_id, .. } => Some(module_id.clone()),
                    _ => None,
                });
                if let Ok(mut g) = ctx.shared.lock() {
                    let hovered_idx = hovered_app_id
                        .and_then(|id| g.state.apps.iter().position(|app| app.id == id));
                    if g.state.hovered_start != hovered_start
                        || g.state.hovered_search != hovered_search
                        || g.state.hovered_tray_id != hovered_tray_id
                        || g.state.hovered_app_index != hovered_idx
                        || g.state.hovered_module_id != hovered_mod
                    {
                        g.state.hovered_start = hovered_start;
                        g.state.hovered_search = hovered_search;
                        g.state.hovered_tray_id = hovered_tray_id;
                        g.state.hovered_app_index = hovered_idx;
                        g.state.hovered_module_id = hovered_mod;
                        g.dirty = true;
                    }
                }
                Some(LRESULT(0))
            }
            WM_MOUSELEAVE => {
                ctx.tracking_leave = false;
                if let Ok(mut g) = ctx.shared.lock() {
                    if g.state.hovered_start
                        || g.state.hovered_search
                        || g.state.hovered_tray_id.is_some()
                        || g.state.hovered_app_index.is_some()
                        || g.state.hovered_module_id.is_some()
                    {
                        g.state.hovered_start = false;
                        g.state.hovered_search = false;
                        g.state.hovered_tray_id = None;
                        g.state.hovered_app_index = None;
                        g.state.hovered_module_id = None;
                        g.dirty = true;
                    }
                }
                Some(LRESULT(0))
            }
            WM_LBUTTONDOWN => {
                let lx = (lparam.0 as i16) as f32 / scale;
                let ly = ((lparam.0 >> 16) as i16) as f32 / scale;
                if let Some(act) = resolve_dock_click(hwnd, &ctx, lx, ly) {
                    pending_emit = Some((Arc::clone(&ctx.shared), act));
                }
                Some(LRESULT(0))
            }
            WM_RBUTTONDOWN => {
                let px = (lparam.0 as i16) as i32;
                let py = ((lparam.0 >> 16) as i16) as i32;
                let lx = px as f32 / scale;
                let ly = py as f32 / scale;
                let mut pt = POINT { x: px, y: py };
                let _ = ClientToScreen(hwnd, &mut pt);
                let hit = ctx.hits.hit_test(lx, ly);
                let (app_id, app_hwnd) = match hit {
                    Some(TaskbarHitAction::AppClick(id)) => {
                        let hw = ctx.shared.lock().ok().and_then(|g| {
                            g.state
                                .apps
                                .iter()
                                .find(|a| a.id == id)
                                .and_then(|a| a.hwnd)
                                .map(|h| h as isize)
                        });
                        (Some(id), hw)
                    }
                    _ => (None, None),
                };
                pending_emit = Some((
                    Arc::clone(&ctx.shared),
                    NativeTaskbarAction::ContextMenu {
                        app_id,
                        hwnd: app_hwnd,
                        screen_x: pt.x,
                        screen_y: pt.y,
                    },
                ));
                Some(LRESULT(0))
            }
            WM_CLOSE => {
                ctx.visible.store(false, Ordering::SeqCst);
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
    if track_leave {
        let mut tme = TRACKMOUSEEVENT {
            cbSize: std::mem::size_of::<TRACKMOUSEEVENT>() as u32,
            dwFlags: TME_LEAVE,
            hwndTrack: hwnd,
            dwHoverTime: 0,
        };
        let _ = TrackMouseEvent(&mut tme);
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

pub(crate) fn run_dock_loop(
    initial: DockPlacement,
    shared: Arc<Mutex<SharedDockInner>>,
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
        REGISTER_DOCK_CLASS.call_once(|| {
            let wc = WNDCLASSW {
                style: CS_HREDRAW | CS_VREDRAW,
                lpfnWndProc: Some(dock_wnd_proc),
                hInstance: hinst.into(),
                hCursor: LoadCursorW(None, IDC_ARROW).unwrap_or_default(),
                lpszClassName: w!("GiliNativeTaskbarDock"),
                ..Default::default()
            };
            RegisterClassW(&wc);
        });

        let mut cur_w = initial.width.max(64) as u32;
        let mut cur_h = initial.height.max(48) as u32;
        let hwnd = match CreateWindowExW(
            WS_EX_NOREDIRECTIONBITMAP
                | WS_EX_TOOLWINDOW
                | WS_EX_NOACTIVATE
                | WS_EX_TOPMOST
                | WS_EX_LAYERED
                | WS_EX_TRANSPARENT,
            w!("GiliNativeTaskbarDock"),
            w!("Gili Native Taskbar"),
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

        let ctx = Rc::new(RefCell::new(DockWindowCtx {
            shared: Arc::clone(&shared),
            visible: Arc::clone(&visible),
            hits: TaskbarHitMap::default(),
            dpi,
            dpi_dirty: false,
            tracking_leave: false,
            is_click_through: true,
            should_quit: false,
        }));
        DOCK_CTX.with(|c| *c.borrow_mut() = Some(Rc::clone(&ctx)));
        let _tls_guard = TlsDockGuard;

        let _ = ShowWindow(hwnd, SW_SHOWNOACTIVATE);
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

            let cmds: Vec<DockCommand> = shared
                .lock()
                .map(|mut g| std::mem::take(&mut g.commands))
                .unwrap_or_default();

            let mut need_recreate = false;
            for cmd in cmds {
                match cmd {
                    DockCommand::Show(opt_p) => {
                        if let Some(p) = opt_p {
                            cur_w = p.width.max(64) as u32;
                            cur_h = p.height.max(48) as u32;
                            let _ = SetWindowPos(
                                hwnd,
                                HWND_TOPMOST,
                                p.x,
                                p.y,
                                cur_w as i32,
                                cur_h as i32,
                                SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_FRAMECHANGED,
                            );
                            let cur_dpi = ctx.borrow().dpi;
                            if let (Some(surf), Some(dev)) = (surface.as_mut(), gfx.as_ref()) {
                                if let Ok(true) = surf.resize(dev, cur_w, cur_h, cur_dpi) {
                                    need_recreate = true;
                                }
                            }
                        } else {
                            let _ = ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                        }
                    }
                    DockCommand::Hide => {
                        let _ = ShowWindow(hwnd, SW_HIDE);
                    }
                    DockCommand::Resize(p) => {
                        cur_w = p.width.max(64) as u32;
                        cur_h = p.height.max(48) as u32;
                        let _ = SetWindowPos(
                            hwnd,
                            HWND_TOPMOST,
                            p.x,
                            p.y,
                            cur_w as i32,
                            cur_h as i32,
                            SWP_NOACTIVATE,
                        );
                        let cur_dpi = ctx.borrow().dpi;
                        if let (Some(surf), Some(dev)) = (surface.as_mut(), gfx.as_ref()) {
                            if let Ok(true) = surf.resize(dev, cur_w, cur_h, cur_dpi) {
                                need_recreate = true;
                            }
                        }
                    }
                    DockCommand::Destroy => {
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
                    cur_w = (cr.right - cr.left).max(64) as u32;
                    cur_h = (cr.bottom - cr.top).max(48) as u32;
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

            // Dynamic cross-process click-through outside the painted dock surface
            if visible.load(Ordering::Acquire) {
                let mut pt = POINT::default();
                let mut wr = RECT::default();
                if GetCursorPos(&mut pt).is_ok() && GetWindowRect(hwnd, &mut wr).is_ok() {
                    let (want_ct, prev_ct) = {
                        let c = ctx.borrow();
                        let scale = (c.dpi / 96.0).max(0.5);
                        let lx = (pt.x - wr.left) as f32 / scale;
                        let ly = (pt.y - wr.top) as f32 / scale;
                        let dr = c.hits.dock_rect;
                        let inside = dr.w > 0.0
                            && lx >= dr.x - 4.0
                            && lx <= dr.right() + 4.0
                            && ly >= dr.y - 4.0
                            && ly <= dr.bottom() + 4.0;
                        (!inside, c.is_click_through)
                    };
                    if want_ct != prev_ct {
                        ctx.borrow_mut().is_click_through = want_ct;
                        set_click_through(hwnd, want_ct);
                        if want_ct {
                            if let Ok(mut g) = shared.lock() {
                                if g.state.hovered_app_index.is_some()
                                    || g.state.hovered_module_id.is_some()
                                {
                                    g.state.hovered_app_index = None;
                                    g.state.hovered_module_id = None;
                                    g.dirty = true;
                                }
                            }
                        }
                    }
                }
            }

            let maybe_state = shared.lock().ok().and_then(|mut g| {
                if g.dirty {
                    g.dirty = false;
                    Some(g.state.clone())
                } else {
                    None
                }
            });

            if let Some(st) = maybe_state {
                let mut lost = false;
                if let (Some(surf), Some(dev)) = (surface.as_mut(), gfx.as_ref()) {
                    if let Ok((next_hits, device_lost)) = surf.render_frame(dev, |canvas, lw, lh| {
                        canvas.clear(gili_core::color::RgbaColor::TRANSPARENT);
                        paint_taskbar_dock(canvas, lw, lh, &st, false)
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
            } else if !ctx.borrow().is_click_through {
                32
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
