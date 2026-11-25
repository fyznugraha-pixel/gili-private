use crate::host::controller::{CursorHoverState, MiniPlayerAnimPhase, MiniPlayerController};
use crate::host::{HostCommand, MiniPlayerPlacement, NativeMiniPlayerAction, SharedHostInner};
use crate::model::MiniPlayerMode;
use crate::renderer::{paint_miniplayer, MiniPlayerHitMap};
use gili_native_gfx::{DCompSurface, GfxDevice};
use std::cell::RefCell;
use std::rc::Rc;
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex, Once};
use windows::core::w;
use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, POINT, RECT, WPARAM};
use windows::Win32::Graphics::Gdi::{
    GetMonitorInfoW, MonitorFromPoint, MonitorFromWindow, MONITORINFO, MONITOR_DEFAULTTONEAREST,
};
use windows::Win32::System::Com::{CoInitializeEx, CoUninitialize, COINIT_APARTMENTTHREADED};
use windows::Win32::System::LibraryLoader::GetModuleHandleW;
use windows::Win32::System::Threading::GetCurrentThreadId;
use windows::Win32::UI::HiDpi::GetDpiForWindow;
use windows::Win32::UI::Input::KeyboardAndMouse::{
    GetAsyncKeyState, ReleaseCapture, SetCapture, VK_CONTROL, VK_LBUTTON,
};
use windows::Win32::UI::WindowsAndMessaging::{
    CreateWindowExW, DefWindowProcW, DestroyWindow, DispatchMessageW, GetClientRect, GetCursorPos,
    GetWindowLongPtrW, GetWindowRect, LoadCursorW, MsgWaitForMultipleObjects, PeekMessageW,
    PostThreadMessageW, RegisterClassW, SetWindowLongPtrW, SetWindowPos, ShowWindow,
    TranslateMessage, CS_DBLCLKS, CS_HREDRAW, CS_VREDRAW, GWL_EXSTYLE, HWND_NOTOPMOST,
    HWND_TOPMOST, IDC_ARROW, MSG, PM_REMOVE, QS_ALLINPUT, SWP_FRAMECHANGED, SWP_NOACTIVATE,
    SWP_NOMOVE, SWP_NOSIZE, SWP_NOZORDER, SWP_SHOWWINDOW, SW_HIDE, SW_SHOWNOACTIVATE,
    WM_CAPTURECHANGED, WM_CLOSE, WM_DESTROY, WM_DPICHANGED, WM_LBUTTONDBLCLK, WM_LBUTTONDOWN,
    WM_LBUTTONUP, WM_MOUSEMOVE, WM_MOUSEWHEEL, WM_NULL, WNDCLASSW, WS_CLIPCHILDREN,
    WS_CLIPSIBLINGS, WS_EX_LAYERED, WS_EX_NOACTIVATE, WS_EX_NOREDIRECTIONBITMAP, WS_EX_TOOLWINDOW,
    WS_EX_TOPMOST, WS_EX_TRANSPARENT, WS_POPUP,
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
    controller: MiniPlayerController,
    hits: MiniPlayerHitMap,
    dpi: f32,
    dpi_dirty: bool,
    text_scale: f32,
    drag_start_cursor: POINT,
    drag_start_win: POINT,
    last_prox: (bool, bool),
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

fn emit_action(shared: &Arc<Mutex<SharedHostInner>>, action: NativeMiniPlayerAction) {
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

fn set_topmost(hwnd: HWND, topmost: bool) {
    unsafe {
        let _ = SetWindowPos(
            hwnd,
            if topmost { HWND_TOPMOST } else { HWND_NOTOPMOST },
            0,
            0,
            0,
            0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED,
        );
    }
}

fn snap_window_to_monitor_edges(hwnd: HWND, mode: MiniPlayerMode) {
    unsafe {
        let mut wr = RECT::default();
        if GetWindowRect(hwnd, &mut wr).is_err() {
            return;
        }
        let w = wr.right - wr.left;
        let h = wr.bottom - wr.top;
        let center = POINT {
            x: wr.left + w / 2,
            y: wr.top + h / 2,
        };
        let mon = MonitorFromPoint(center, MONITOR_DEFAULTTONEAREST);
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        if !GetMonitorInfoW(mon, &mut mi).as_bool() {
            return;
        }
        let rc = mi.rcWork;
        let mut x = wr.left;
        let mut y = wr.top;
        const MARGIN: i32 = 12;
        const ATTRACTION: i32 = 24;

        if (x - (rc.left + MARGIN)).abs() <= ATTRACTION {
            x = rc.left + MARGIN;
        }
        if (x - (rc.right - MARGIN - w)).abs() <= ATTRACTION {
            x = rc.right - MARGIN - w;
        }
        let top_empty_offset = if mode == MiniPlayerMode::Bar { (h * 210) / 340 } else { 0 };
        let min_top = rc.top - top_empty_offset;
        if (y - (min_top + MARGIN)).abs() <= ATTRACTION {
            y = min_top + MARGIN;
        }
        if (y - (rc.bottom - MARGIN - h)).abs() <= ATTRACTION {
            y = rc.bottom - MARGIN - h;
        }
        x = x.clamp(rc.left, (rc.right - w).max(rc.left));
        y = y.clamp(min_top, (rc.bottom - h).max(min_top));
        let _ = SetWindowPos(hwnd, None, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

fn reset_window_bottom_right(hwnd: HWND, dpi: f32) {
    unsafe {
        let mut wr = RECT::default();
        if GetWindowRect(hwnd, &mut wr).is_err() {
            return;
        }
        let w = wr.right - wr.left;
        let h = wr.bottom - wr.top;
        let mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        if !GetMonitorInfoW(mon, &mut mi).as_bool() {
            return;
        }
        let sf = (dpi / 96.0).max(1.0);
        let margin = (16.0 * sf).round() as i32;
        let rc = mi.rcWork;
        let x = rc.right - w - margin;
        let y = rc.bottom - h - margin;
        let _ = SetWindowPos(hwnd, None, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

fn check_notch_proximity(hwnd: HWND, mode: MiniPlayerMode, dpi: f32, text_scale: f32) -> (bool, bool) {
    unsafe {
        let mut wr = RECT::default();
        if GetWindowRect(hwnd, &mut wr).is_err() {
            return (false, false);
        }
        let mut cur = POINT::default();
        let has_cur = GetCursorPos(&mut cur).is_ok();
        let win_w = wr.right - wr.left;
        let ref_pt = if has_cur {
            cur
        } else {
            POINT {
                x: wr.left + win_w / 2,
                y: wr.top.max(0),
            }
        };
        let mon = MonitorFromPoint(ref_pt, MONITOR_DEFAULTTONEAREST);
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        if !GetMonitorInfoW(mon, &mut mi).as_bool() {
            return (false, false);
        }
        let sf = (dpi / 96.0).max(1.0);
        let rc = mi.rcWork;
        let mon_cx = rc.left + (rc.right - rc.left) / 2;
        let win_cx = wr.left + win_w / 2;
        let vis_top_off = if mode == MiniPlayerMode::Bar {
            (210.0 * text_scale * sf).round() as i32
        } else {
            0
        };
        let mini_top = wr.top + vis_top_off;

        let dx_win = (win_cx - mon_cx).abs() as f32 / sf;
        let dy_win = (mini_top - rc.top).abs() as f32 / sf;
        let (dx_cur, dy_cur) = if has_cur {
            ((cur.x - mon_cx).abs() as f32 / sf, (cur.y - rc.top).max(0) as f32 / sf)
        } else {
            (9999.0, 9999.0)
        };

        let is_in_zone = (dx_win <= 220.0 * text_scale && dy_win <= 130.0 * text_scale)
            || (dx_cur <= 220.0 && dy_cur <= 115.0);
        let is_near = is_in_zone
            || (dx_win <= 300.0 * text_scale && dy_win <= 190.0 * text_scale)
            || (dx_cur <= 300.0 && dy_cur <= 175.0);
        (is_near, is_in_zone)
    }
}

fn poll_cursor_hover(hwnd: HWND, ctx: &ThreadWindowContext, mode: MiniPlayerMode) -> (CursorHoverState, bool) {
    unsafe {
        let mut cur = POINT::default();
        let mut wr = RECT::default();
        if GetCursorPos(&mut cur).is_err() || GetWindowRect(hwnd, &mut wr).is_err() {
            return (ctx.controller.hover, false);
        }
        let ctrl_down = (GetAsyncKeyState(VK_CONTROL.0 as i32) as u16 & 0x8000) != 0;
        let win_w = (wr.right - wr.left).max(1);
        let win_h = (wr.bottom - wr.top).max(1);
        let mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        let is_right = if GetMonitorInfoW(mon, &mut mi).as_bool() {
            let mon_cx = (mi.rcWork.left + mi.rcWork.right) / 2;
            (wr.left + win_w / 2) > mon_cx
        } else {
            true
        };

        let total_scale = ((ctx.dpi / 96.0).max(1.0)) * ctx.text_scale.max(1.0);
        let win_w_log = win_w as f32 / total_scale;
        let win_h_log = win_h as f32 / total_scale;
        let in_bounds = cur.x >= wr.left && cur.x < wr.right && cur.y >= wr.top && cur.y < wr.bottom;
        let rel_x = (cur.x - wr.left) as f32 / total_scale;
        let rel_y = (cur.y - wr.top) as f32 / total_scale;

        let (shell_w, collapsed_h, expanded_h) = match mode {
            MiniPlayerMode::Bar => (440.0_f32.min(win_w_log), 88.0_f32.min(win_h_log), 130.0_f32.min(win_h_log)),
            MiniPlayerMode::Card => (380.0_f32.min(win_w_log), 298.0_f32.min(win_h_log), 340.0_f32.min(win_h_log)),
        };
        let active_h = if ctx.controller.hover.in_window { expanded_h } else { collapsed_h };
        let shell_x = if is_right { (win_w_log - shell_w).max(0.0) } else { 0.0 };
        let shell_y = (win_h_log - active_h).max(0.0);

        let in_window = in_bounds
            && rel_x >= shell_x
            && rel_x <= shell_x + shell_w
            && rel_y >= shell_y
            && rel_y <= shell_y + active_h;

        let expanded_top = (win_h_log - expanded_h).max(0.0);
        let in_toolbar = in_window && rel_y >= expanded_top && rel_y < expanded_top + 52.0;
        let in_progress = in_window && rel_y >= (win_h_log - 22.0) && rel_y <= win_h_log;

        (
            CursorHoverState {
                in_window,
                in_toolbar,
                in_progress,
                is_anchored_right: is_right,
            },
            ctrl_down,
        )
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

enum DeferredWndOp {
    SetCapture,
    ReleaseCapture,
    DpiResize(RECT),
    MoveWindow { x: i32, y: i32 },
    SnapEdges(MiniPlayerMode),
    Emit(Arc<Mutex<SharedHostInner>>, NativeMiniPlayerAction),
}

unsafe extern "system" fn wnd_proc(hwnd: HWND, msg: u32, wparam: WPARAM, lparam: LPARAM) -> LRESULT {
    let Some(ctx_rc) = ACTIVE_CTX.with(|cell| cell.borrow().clone()) else {
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    };

    let mut ops: Vec<DeferredWndOp> = Vec::new();
    let handled = {
        let Ok(mut ctx) = ctx_rc.try_borrow_mut() else {
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        };
        let total_scale = ((ctx.dpi / 96.0).max(1.0)) * ctx.text_scale.max(1.0);
        let mut handled = false;

        match msg {
            WM_DPICHANGED => {
                let new_dpi = ((wparam.0 & 0xFFFF) as u32).max(96) as f32;
                let rc = *(lparam.0 as *const RECT);
                ctx.dpi = new_dpi;
                ctx.dpi_dirty = true;
                ctx.needs_render = true;
                if ctx.controller.is_dragging {
                    let mut cur = POINT::default();
                    if GetCursorPos(&mut cur).is_ok() {
                        ctx.drag_start_cursor = cur;
                        ctx.drag_start_win = POINT { x: rc.left, y: rc.top };
                    }
                }
                ops.push(DeferredWndOp::DpiResize(rc));
                handled = true;
            }
            WM_LBUTTONDOWN => {
                let x = ((lparam.0 & 0xFFFF) as i16 as f32) / total_scale;
                let y = (((lparam.0 >> 16) & 0xFFFF) as i16 as f32) / total_scale;
                let shared = Arc::clone(&ctx.shared);
                let hits_ptr: *const MiniPlayerHitMap = &ctx.hits;
                let (act, start_drag) = shared
                    .lock()
                    .ok()
                    .map(|mut g| ctx.controller.handle_left_down(x, y, &*hits_ptr, &mut g.state))
                    .unwrap_or((None, false));
                if start_drag {
                    let mut cur = POINT::default();
                    let mut wr = RECT::default();
                    if GetCursorPos(&mut cur).is_ok() && GetWindowRect(hwnd, &mut wr).is_ok() {
                        ctx.drag_start_cursor = cur;
                        ctx.drag_start_win = POINT { x: wr.left, y: wr.top };
                        ops.push(DeferredWndOp::SetCapture);
                    }
                } else if ctx.controller.scrub_track.is_some() {
                    ops.push(DeferredWndOp::SetCapture);
                }
                if let Some(a) = act {
                    ops.push(DeferredWndOp::Emit(shared, a));
                }
                ctx.needs_render = true;
                handled = true;
            }
            WM_LBUTTONDBLCLK => {
                let x = ((lparam.0 & 0xFFFF) as i16 as f32) / total_scale;
                let y = (((lparam.0 >> 16) & 0xFFFF) as i16 as f32) / total_scale;
                let shared = Arc::clone(&ctx.shared);
                let hits_ptr: *const MiniPlayerHitMap = &ctx.hits;
                let act = shared
                    .lock()
                    .ok()
                    .and_then(|mut g| ctx.controller.handle_double_click(x, y, &*hits_ptr, &mut g.state));
                if let Some(a) = act {
                    ctx.needs_render = true;
                    ops.push(DeferredWndOp::Emit(shared, a));
                }
                handled = true;
            }
            WM_MOUSEMOVE => {
                if ctx.controller.is_dragging {
                    let mut cur = POINT::default();
                    if GetCursorPos(&mut cur).is_ok() {
                        let nx = ctx.drag_start_win.x + (cur.x - ctx.drag_start_cursor.x);
                        let ny = ctx.drag_start_win.y + (cur.y - ctx.drag_start_cursor.y);
                        ops.push(DeferredWndOp::MoveWindow { x: nx, y: ny });
                    }
                    handled = true;
                } else if ctx.controller.scrub_track.is_some() {
                    let x = ((lparam.0 & 0xFFFF) as i16 as f32) / total_scale;
                    let shared = Arc::clone(&ctx.shared);
                    if let Ok(mut g) = shared.lock() {
                        ctx.controller.handle_scrub_move(x, &mut g.state);
                    }
                    ctx.needs_render = true;
                    handled = true;
                }
            }
            WM_LBUTTONUP => {
                if ctx.controller.is_dragging {
                    ctx.controller.is_dragging = false;
                    ops.push(DeferredWndOp::ReleaseCapture);
                    let in_zone = ctx.controller.in_notch_zone;
                    ctx.controller.in_notch_zone = false;
                    let shared = Arc::clone(&ctx.shared);
                    if ctx.last_prox != (false, false) {
                        ctx.last_prox = (false, false);
                        ops.push(DeferredWndOp::Emit(
                            Arc::clone(&shared),
                            NativeMiniPlayerAction::DragProximityChanged {
                                is_near: false,
                                is_in_zone: false,
                            },
                        ));
                    }
                    if in_zone {
                        ctx.controller.begin_exit(true);
                        ops.push(DeferredWndOp::Emit(
                            shared,
                            NativeMiniPlayerAction::ReturnToNotchRequested,
                        ));
                    } else {
                        let mode = shared
                            .lock()
                            .map(|g| g.state.mode)
                            .unwrap_or(MiniPlayerMode::Bar);
                        ops.push(DeferredWndOp::SnapEdges(mode));
                    }
                    ctx.needs_render = true;
                    handled = true;
                } else if ctx.controller.scrub_track.is_some() {
                    ops.push(DeferredWndOp::ReleaseCapture);
                    let x = ((lparam.0 & 0xFFFF) as i16 as f32) / total_scale;
                    let shared = Arc::clone(&ctx.shared);
                    let act = shared
                        .lock()
                        .ok()
                        .and_then(|mut g| ctx.controller.handle_scrub_up(x, &mut g.state));
                    if let Some(a) = act {
                        ops.push(DeferredWndOp::Emit(shared, a));
                    }
                    ctx.needs_render = true;
                    handled = true;
                }
            }
            WM_CAPTURECHANGED => {
                let shared = Arc::clone(&ctx.shared);
                let canceled = shared
                    .lock()
                    .ok()
                    .map(|mut g| ctx.controller.cancel_pointer_interaction(&mut g.state))
                    .unwrap_or(false);
                if ctx.last_prox != (false, false) {
                    ctx.last_prox = (false, false);
                    ops.push(DeferredWndOp::Emit(
                        shared,
                        NativeMiniPlayerAction::DragProximityChanged {
                            is_near: false,
                            is_in_zone: false,
                        },
                    ));
                }
                if canceled {
                    ctx.needs_render = true;
                }
                handled = true;
            }
            WM_MOUSEWHEEL => {
                let delta = ((wparam.0 >> 16) & 0xFFFF) as i16 as i32;
                let base_y = ctx.hits.lyrics_base_scroll_y;
                let min_y = ctx.hits.lyrics_min_scroll_y;
                let shared = Arc::clone(&ctx.shared);
                if let Ok(mut g) = shared.lock() {
                    ctx.controller.handle_wheel(delta, base_y, min_y, &mut g.state);
                }
                ctx.needs_render = true;
                handled = true;
            }
            WM_CLOSE => {
                ctx.controller.begin_exit(false);
                ctx.needs_render = true;
                handled = true;
            }
            WM_DESTROY => {
                ctx.should_quit = true;
                handled = true;
            }
            _ => {}
        }
        handled
    };

    for op in ops {
        match op {
            DeferredWndOp::SetCapture => {
                SetCapture(hwnd);
            }
            DeferredWndOp::ReleaseCapture => {
                let _ = ReleaseCapture();
            }
            DeferredWndOp::DpiResize(rc) => {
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
            DeferredWndOp::MoveWindow { x, y } => {
                let _ = SetWindowPos(
                    hwnd,
                    None,
                    x,
                    y,
                    0,
                    0,
                    SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE,
                );
                let prox_emit = if let Ok(mut ctx) = ctx_rc.try_borrow_mut() {
                    let mode = ctx
                        .shared
                        .lock()
                        .map(|g| g.state.mode)
                        .unwrap_or(MiniPlayerMode::Bar);
                    let prox = check_notch_proximity(hwnd, mode, ctx.dpi, ctx.text_scale);
                    ctx.controller.in_notch_zone = prox.1;
                    if prox != ctx.last_prox {
                        ctx.last_prox = prox;
                        Some((
                            Arc::clone(&ctx.shared),
                            NativeMiniPlayerAction::DragProximityChanged {
                                is_near: prox.0,
                                is_in_zone: prox.1,
                            },
                        ))
                    } else {
                        None
                    }
                } else {
                    None
                };
                if let Some((shared, act)) = prox_emit {
                    emit_action(&shared, act);
                }
            }
            DeferredWndOp::SnapEdges(mode) => snap_window_to_monitor_edges(hwnd, mode),
            DeferredWndOp::Emit(shared, act) => emit_action(&shared, act),
        }
    }

    if handled {
        LRESULT(0)
    } else {
        DefWindowProcW(hwnd, msg, wparam, lparam)
    }
}

pub(crate) fn run_host_loop(
    initial: MiniPlayerPlacement,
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
    let class_name = w!("GiliNativeMiniPlayerHostV1");
    REGISTER_CLASS.call_once(|| unsafe {
        let wc = WNDCLASSW {
            style: CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS,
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
        | WS_EX_NOACTIVATE
        | WS_EX_LAYERED
        | WS_EX_TRANSPARENT
        | if initial.always_on_top {
            WS_EX_TOPMOST
        } else {
            windows::Win32::UI::WindowsAndMessaging::WINDOW_EX_STYLE(0)
        };

    let hwnd_res = unsafe {
        CreateWindowExW(
            ex_style,
            class_name,
            w!("Gili MiniPlayer Native"),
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
    };

    let Ok(hwnd) = hwnd_res else {
        if session_id.load(Ordering::Acquire) == my_session {
            running.store(false, Ordering::SeqCst);
            visible.store(false, Ordering::SeqCst);
            thread_id.store(0, Ordering::Release);
            emit_action(&shared, NativeMiniPlayerAction::WindowDestroyed);
        }
        return;
    };

    if session_id.load(Ordering::Acquire) == my_session {
        hwnd_raw.store(hwnd.0 as isize, Ordering::Release);
    }
    let dpi = unsafe { GetDpiForWindow(hwnd).max(96) as f32 };
    let (init_state, init_scale) = shared
        .lock()
        .map(|g| (g.state.clone(), g.text_scale))
        .unwrap_or_default();

    let ctx = Rc::new(RefCell::new(ThreadWindowContext {
        shared: Arc::clone(&shared),
        controller: MiniPlayerController::new(&init_state),
        hits: MiniPlayerHitMap::default(),
        dpi,
        dpi_dirty: false,
        text_scale: init_scale.clamp(1.0, 1.5),
        drag_start_cursor: POINT::default(),
        drag_start_win: POINT::default(),
        last_prox: (false, false),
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
            eprintln!("[gili-miniplayer] GfxDevice init failed: {err}");
            drop(_tls_guard);
            cleanup_window(hwnd, &running, &visible, &thread_id, &hwnd_raw, &shared, my_session, &session_id);
            return;
        }
    };
    let init_surf_dpi = dpi * ctx.borrow().text_scale;
    let mut surface: Option<DCompSurface> =
        match DCompSurface::create(device.as_ref().unwrap(), hwnd, cur_w, cur_h, init_surf_dpi) {
            Ok(s) => Some(s),
            Err(err) => {
                eprintln!("[gili-miniplayer] DCompSurface init failed: {err}");
                drop(device);
                drop(_tls_guard);
                cleanup_window(hwnd, &running, &visible, &thread_id, &hwnd_raw, &shared, my_session, &session_id);
                return;
            }
        };

    unsafe {
        let _ = ShowWindow(hwnd, SW_SHOWNOACTIVATE);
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
            let mut c = ctx.borrow_mut();
            let next_ts = guard.text_scale.clamp(1.0, 1.5);
            if (next_ts - c.text_scale).abs() > 0.001 {
                c.text_scale = next_ts;
                c.dpi_dirty = true;
                c.needs_render = true;
            }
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
                                if p.always_on_top {
                                    HWND_TOPMOST
                                } else {
                                    HWND_NOTOPMOST
                                },
                                p.x,
                                p.y,
                                p.width,
                                p.height,
                                SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_FRAMECHANGED,
                            );
                        }
                        let surf_dpi = {
                            let c = ctx.borrow();
                            c.dpi * c.text_scale
                        };
                        if let (Some(surf), Some(dev)) = (surface.as_mut(), device.as_ref()) {
                            match surf.resize(dev, cur_w, cur_h, surf_dpi) {
                                Ok(true) => need_recreate = true,
                                Ok(false) => {}
                                Err(err) => eprintln!("[gili-miniplayer] Resize error: {err}"),
                            }
                        }
                    } else {
                        unsafe {
                            let _ = ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                        }
                    }
                    visible.store(true, Ordering::SeqCst);
                    if let Ok(guard) = shared.lock() {
                        let mut c = ctx.borrow_mut();
                        c.controller.begin_enter(&guard.state);
                        c.needs_render = true;
                    }
                }
                HostCommand::HideSmooth { to_notch } => {
                    let mut c = ctx.borrow_mut();
                    c.controller.begin_exit(to_notch);
                    c.needs_render = true;
                }
                HostCommand::HideImmediate => {
                    let emit_prox = {
                        let mut c = ctx.borrow_mut();
                        c.controller.phase = MiniPlayerAnimPhase::Hidden;
                        if let Ok(mut g) = shared.lock() {
                            c.controller.cancel_pointer_interaction(&mut g.state);
                        }
                        c.is_click_through = true;
                        let had_prox = c.last_prox != (false, false);
                        c.last_prox = (false, false);
                        had_prox
                    };
                    visible.store(false, Ordering::SeqCst);
                    set_click_through(hwnd, true);
                    unsafe {
                        let _ = ReleaseCapture();
                        let _ = ShowWindow(hwnd, SW_HIDE);
                    }
                    if emit_prox {
                        emit_action(
                            &shared,
                            NativeMiniPlayerAction::DragProximityChanged {
                                is_near: false,
                                is_in_zone: false,
                            },
                        );
                    }
                }
                HostCommand::SetAlwaysOnTop(top) => set_topmost(hwnd, top),
                HostCommand::ResetBottomRight => {
                    let cur_dpi = ctx.borrow().dpi;
                    reset_window_bottom_right(hwnd, cur_dpi);
                }
                HostCommand::ResizeCanvas { width, height } => {
                    cur_w = width.max(1) as u32;
                    cur_h = height.max(1) as u32;
                    unsafe {
                        let _ = SetWindowPos(
                            hwnd,
                            None,
                            0,
                            0,
                            cur_w as i32,
                            cur_h as i32,
                            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE,
                        );
                    }
                    let surf_dpi = {
                        let c = ctx.borrow();
                        c.dpi * c.text_scale
                    };
                    if let (Some(surf), Some(dev)) = (surface.as_mut(), device.as_ref()) {
                        match surf.resize(dev, cur_w, cur_h, surf_dpi) {
                            Ok(true) => need_recreate = true,
                            Ok(false) => {}
                            Err(err) => eprintln!("[gili-miniplayer] Resize error: {err}"),
                        }
                    }
                }
                HostCommand::DestroyImmediate => ctx.borrow_mut().should_quit = true,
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
            let surf_dpi = {
                let mut c = ctx.borrow_mut();
                c.dpi_dirty = false;
                c.needs_render = true;
                c.dpi * c.text_scale
            };
            if let (Some(surf), Some(dev)) = (surface.as_mut(), device.as_ref()) {
                match surf.resize(dev, cur_w, cur_h, surf_dpi) {
                    Ok(true) => need_recreate = true,
                    Ok(false) => {}
                    Err(err) => eprintln!("[gili-miniplayer] DPI resize error: {err}"),
                }
            }
        }

        let missing_gfx = surface.is_none() || device.is_none();
        let retry_due = next_recreate_at.is_none_or(|t| std::time::Instant::now() >= t);
        if need_recreate || (missing_gfx && retry_due) {
            let surf_dpi = {
                let c = ctx.borrow();
                c.dpi * c.text_scale
            };
            if recreate_graphics(&mut device, &mut surface, hwnd, cur_w, cur_h, surf_dpi) {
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

        if ctx.borrow().controller.phase == MiniPlayerAnimPhase::Hidden {
            unsafe {
                let _ = MsgWaitForMultipleObjects(None, false, 500, QS_ALLINPUT);
            }
            continue;
        }

        // Dynamic click-through + hover polling
        let mode = shared
            .lock()
            .map(|g| g.state.mode)
            .unwrap_or(MiniPlayerMode::Bar);
        let (hover, want_ignore, prev_ct) = {
            let c = ctx.borrow();
            let (hover, ctrl_down) = poll_cursor_hover(hwnd, &c, mode);
            let l_down = unsafe { (GetAsyncKeyState(VK_LBUTTON.0 as i32) as u16 & 0x8000) != 0 };
            let in_card_lyrics = mode == MiniPlayerMode::Card && hover.in_window;
            let interactive = !ctrl_down
                && (c.controller.is_dragging
                    || c.controller.scrub_track.is_some()
                    || hover.in_toolbar
                    || hover.in_progress
                    || in_card_lyrics
                    || (l_down && hover.in_window && !c.is_click_through));
            (hover, !interactive, c.is_click_through)
        };
        if want_ignore != prev_ct {
            set_click_through(hwnd, want_ignore);
            ctx.borrow_mut().is_click_through = want_ignore;
        }

        let (hide_done, wake_ms, should_render, state_snapshot) = {
            let Ok(mut guard) = shared.lock() else {
                break;
            };
            let mut c = ctx.borrow_mut();
            let hover_changed = c.controller.apply_cursor_hover(hover, &mut guard.state);
            let (done, wms) = c.controller.tick(&mut guard.state);
            let render = c.needs_render || hover_changed || c.controller.last_visual_changed;
            let snap = if render { Some(guard.state.clone()) } else { None };
            (done, wms, render, snap)
        };

        if hide_done {
            visible.store(false, Ordering::SeqCst);
            set_click_through(hwnd, true);
            ctx.borrow_mut().is_click_through = true;
            unsafe {
                let _ = ShowWindow(hwnd, SW_HIDE);
            }
            emit_action(&shared, NativeMiniPlayerAction::Closed);
            continue;
        }

        let mut lost = false;
        if should_render {
            if let (Some(surf), Some(dev), Some(snap)) =
                (surface.as_mut(), device.as_ref(), state_snapshot.as_ref())
            {
                match surf.render_frame(dev, |canvas, lw, lh| {
                    paint_miniplayer(canvas, lw, lh, snap, None)
                }) {
                    Ok((new_hits, device_lost)) => {
                        let mut c = ctx.borrow_mut();
                        c.hits = new_hits;
                        c.needs_render = false;
                        lost = device_lost;
                    }
                    Err(err) => eprintln!("[gili-miniplayer] Render error: {err}"),
                }
            }
        }

        if lost {
            let surf_dpi = {
                let c = ctx.borrow();
                c.dpi * c.text_scale
            };
            if recreate_graphics(&mut device, &mut surface, hwnd, cur_w, cur_h, surf_dpi) {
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
        emit_action(shared, NativeMiniPlayerAction::WindowDestroyed);
    }
}
