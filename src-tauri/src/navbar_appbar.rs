#[cfg(windows)]
use std::cell::RefCell;
#[cfg(windows)]
use std::collections::HashMap;
#[cfg(windows)]
use std::sync::atomic::{AtomicBool, AtomicU32, AtomicU64, Ordering};
#[cfg(windows)]
use std::sync::mpsc::{self, Receiver, Sender, SyncSender};
#[cfg(windows)]
use std::sync::OnceLock;
#[cfg(windows)]
use std::time::Duration;

#[cfg(windows)]
use windows::core::w;
#[cfg(windows)]
use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, RECT, WPARAM};
#[cfg(windows)]
use windows::Win32::System::LibraryLoader::GetModuleHandleW;
#[cfg(windows)]
use windows::Win32::UI::Shell::{
    SHAppBarMessage, ABE_BOTTOM, ABE_LEFT, ABE_RIGHT, ABE_TOP, ABM_GETSTATE, ABM_NEW, ABM_QUERYPOS,
    ABM_REMOVE, ABM_SETPOS, ABN_POSCHANGED, ABS_AUTOHIDE, APPBARDATA,
};
#[cfg(windows)]
use windows::Win32::UI::WindowsAndMessaging::{
    CreateWindowExW, DefWindowProcW, DestroyWindow, DispatchMessageW, FindWindowExW, FindWindowW,
    GetMessageW, GetWindowRect, IsWindow, KillTimer, PostMessageW, RegisterClassW,
    RegisterWindowMessageW, SetTimer, SetWindowPos, TranslateMessage, HMENU, MSG, SWP_NOACTIVATE,
    SWP_NOREDRAW, SWP_NOZORDER, WM_APP, WM_TIMER, WNDCLASSW, WS_DISABLED, WS_EX_NOACTIVATE,
    WS_EX_TOOLWINDOW, WS_EX_TRANSPARENT, WS_POPUP,
};

#[cfg(windows)]
const WM_APPBAR_WAKE: u32 = WM_APP + 1;
#[cfg(windows)]
const WM_APPBAR_CALLBACK: u32 = WM_APP + 20;
#[cfg(windows)]
const WM_APPBAR_EXPLORER_RESTART: u32 = WM_APP + 21;
#[cfg(windows)]
const TIMER_POS_CHANGED: usize = 1;
#[cfg(windows)]
const TIMER_RETRY_SYNC: usize = 2;
#[cfg(windows)]
const MAX_RETRY_ATTEMPTS: u8 = 6;

#[cfg(windows)]
static APPBAR_SHUTTING_DOWN: AtomicBool = AtomicBool::new(false);
#[cfg(windows)]
static MIN_VALID_LIFECYCLE_GEN: AtomicU64 = AtomicU64::new(0);
#[cfg(windows)]
static TASKBAR_CREATED_MSG: AtomicU32 = AtomicU32::new(0);

#[cfg(windows)]
pub fn edge_from_position(position: &str) -> u32 {
    match position {
        "top" => ABE_TOP,
        "left" => ABE_LEFT,
        "right" => ABE_RIGHT,
        _ => ABE_BOTTOM,
    }
}

#[cfg(windows)]
pub fn should_reserve_workarea(
    navbar_enabled: bool,
    is_full_width: bool,
    auto_hide_enabled: bool,
    native_occupying_same_edge: bool,
) -> bool {
    navbar_enabled && is_full_width && !auto_hide_enabled && !native_occupying_same_edge
}

#[cfg(windows)]
pub fn compute_appbar_edge_rect(
    mon_rect: (i32, i32, i32, i32),
    edge: u32,
    thickness_phys: i32,
) -> RECT {
    let (mon_l, mon_t, mon_r, mon_b) = mon_rect;
    let mon_w = (mon_r - mon_l).max(1);
    let mon_h = (mon_b - mon_t).max(1);
    let safe_thick = thickness_phys.max(1);

    match edge {
        ABE_TOP => {
            let h = safe_thick.min((mon_h / 2).max(1));
            RECT {
                left: mon_l,
                top: mon_t,
                right: mon_r,
                bottom: mon_t + h,
            }
        }
        ABE_LEFT => {
            let w = safe_thick.min((mon_w / 2).max(1));
            RECT {
                left: mon_l,
                top: mon_t,
                right: mon_l + w,
                bottom: mon_b,
            }
        }
        ABE_RIGHT => {
            let w = safe_thick.min((mon_w / 2).max(1));
            RECT {
                left: mon_r - w,
                top: mon_t,
                right: mon_r,
                bottom: mon_b,
            }
        }
        _ => {
            let h = safe_thick.min((mon_h / 2).max(1));
            RECT {
                left: mon_l,
                top: mon_b - h,
                right: mon_r,
                bottom: mon_b,
            }
        }
    }
}

#[cfg(windows)]
pub fn apply_thickness_after_query(rc: &mut RECT, edge: u32, thickness_phys: i32) {
    let safe_thick = thickness_phys.max(1);
    match edge {
        ABE_TOP => {
            rc.bottom = rc.top + safe_thick;
        }
        ABE_LEFT => {
            rc.right = rc.left + safe_thick;
        }
        ABE_RIGHT => {
            rc.left = rc.right - safe_thick;
        }
        _ => {
            rc.top = rc.bottom - safe_thick;
        }
    }
}

/// Infers which edge of `mon_rect` a Windows taskbar HWND (`Shell_TrayWnd` or `Shell_SecondaryTrayWnd`)
/// occupies based on its actual window rect, handling Windows 10 asymmetric multi-monitor taskbars cleanly.
#[cfg(windows)]
pub fn infer_tray_edge_in_mon(rc: &RECT, mon_rect: (i32, i32, i32, i32)) -> Option<u32> {
    let w = rc.right - rc.left;
    let h = rc.bottom - rc.top;
    if w <= 4 || h <= 4 {
        return None;
    }
    let (mon_l, mon_t, mon_r, mon_b) = mon_rect;
    let mon_w = mon_r - mon_l;
    let mon_h = mon_b - mon_t;
    if mon_w <= 0 || mon_h <= 0 {
        return None;
    }
    let cx = rc.left + w / 2;
    let cy = rc.top + h / 2;
    if cx < mon_l || cx >= mon_r || cy < mon_t || cy >= mon_b {
        return None;
    }

    if w >= h {
        if (cy - mon_t) < (mon_b - cy) {
            Some(ABE_TOP)
        } else {
            Some(ABE_BOTTOM)
        }
    } else if (cx - mon_l) < (mon_r - cx) {
        Some(ABE_LEFT)
    } else {
        Some(ABE_RIGHT)
    }
}

/// Checks whether Explorer is currently holding a non-autohide native taskbar work-area reservation
/// on `(edge, mon_rect)`. Uses Shell's actual `ABS_AUTOHIDE` state rather than Gili's global
/// `TASKBAR_HIDDEN` flag, because cloaking/SW_HIDE on a secondary monitor without `ABS_AUTOHIDE`
/// still leaves Explorer's 48px work-area reservation intact.
#[cfg(windows)]
fn is_native_taskbar_occupying_edge(edge: u32, mon_rect: (i32, i32, i32, i32)) -> bool {
    unsafe {
        let Ok(primary) = FindWindowW(w!("Shell_TrayWnd"), None) else {
            return false;
        };
        if primary.0.is_null() {
            return false;
        }

        let mut state_abd = APPBARDATA {
            cbSize: std::mem::size_of::<APPBARDATA>() as u32,
            hWnd: primary,
            ..Default::default()
        };
        let state = SHAppBarMessage(ABM_GETSTATE, &mut state_abd) as u32;
        if (state & ABS_AUTOHIDE) != 0 {
            return false;
        }

        let mut primary_rc = RECT::default();
        if GetWindowRect(primary, &mut primary_rc).is_ok()
            && infer_tray_edge_in_mon(&primary_rc, mon_rect) == Some(edge)
        {
            return true;
        }

        let mut prev = HWND::default();
        loop {
            let Ok(sec) = FindWindowExW(None, prev, w!("Shell_SecondaryTrayWnd"), None) else {
                break;
            };
            if sec.0.is_null() {
                break;
            }
            let mut rc = RECT::default();
            if GetWindowRect(sec, &mut rc).is_ok()
                && infer_tray_edge_in_mon(&rc, mon_rect) == Some(edge)
            {
                return true;
            }
            prev = sec;
        }
    }

    false
}

#[cfg(windows)]
fn rects_equal(a: RECT, b: RECT) -> bool {
    a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom
}

#[cfg(windows)]
enum AppBarCommand {
    Sync {
        label: String,
        mon_rect: (i32, i32, i32, i32),
        edge: u32,
        thickness_phys: i32,
        lifecycle_gen: u64,
    },
    Remove {
        label: String,
    },
    RemoveAll {
        ack: Option<SyncSender<()>>,
    },
}

#[cfg(windows)]
struct AppBarDispatcher {
    tx: Sender<AppBarCommand>,
    coord_hwnd: isize,
}

#[cfg(windows)]
static APPBAR_DISPATCHER: OnceLock<Option<AppBarDispatcher>> = OnceLock::new();

#[cfg(windows)]
#[derive(Clone, Copy)]
struct SentinelEntry {
    hwnd: HWND,
    mon_rect: (i32, i32, i32, i32),
    edge: u32,
    thickness_phys: i32,
    registered: bool,
    granted_rc: RECT,
    retry_count: u8,
}

#[cfg(windows)]
struct ThreadAppBarState {
    coord_hwnd: HWND,
    entries: HashMap<String, SentinelEntry>,
    rx: Receiver<AppBarCommand>,
}

#[cfg(windows)]
thread_local! {
    static THREAD_STATE: RefCell<Option<ThreadAppBarState>> = const { RefCell::new(None) };
}

#[cfg(windows)]
unsafe fn create_sentinel_hwnd() -> Option<HWND> {
    let hinstance = GetModuleHandleW(None).ok()?;
    let hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
        w!("GiliNavbarAppBarSentinel"),
        w!(""),
        WS_POPUP,
        0,
        0,
        1,
        1,
        None,
        HMENU::default(),
        hinstance,
        None,
    )
    .ok()?;
    if hwnd.0.is_null() {
        None
    } else {
        Some(hwnd)
    }
}

/// Performs Win32 AppBar removal strictly outside any `THREAD_STATE` RefCell borrow.
#[cfg(windows)]
unsafe fn unregister_appbar_hwnd(hwnd: HWND, was_registered: bool) {
    if !hwnd.0.is_null() && IsWindow(hwnd).as_bool() && was_registered {
        let mut abd = APPBARDATA {
            cbSize: std::mem::size_of::<APPBARDATA>() as u32,
            hWnd: hwnd,
            ..Default::default()
        };
        let _ = SHAppBarMessage(ABM_REMOVE, &mut abd);
    }
}

#[cfg(windows)]
unsafe fn destroy_sentinel_entry(entry: SentinelEntry) {
    unregister_appbar_hwnd(entry.hwnd, entry.registered);
    if !entry.hwnd.0.is_null() && IsWindow(entry.hwnd).as_bool() {
        let _ = DestroyWindow(entry.hwnd);
    }
}

/// Applies `ABM_NEW` + `ABM_QUERYPOS` + `ABM_SETPOS` on an owned sentinel snapshot outside any
/// `THREAD_STATE` borrow, preventing Win32 `SendMessageW` re-entrancy panics (`BorrowMutError`).
#[cfg(windows)]
unsafe fn apply_sentinel_pos_unborrowed(entry: &mut SentinelEntry) -> bool {
    if entry.hwnd.0.is_null() || !IsWindow(entry.hwnd).as_bool() {
        return false;
    }

    let desired_rc = compute_appbar_edge_rect(entry.mon_rect, entry.edge, entry.thickness_phys);
    let _ = SetWindowPos(
        entry.hwnd,
        None,
        desired_rc.left,
        desired_rc.top,
        (desired_rc.right - desired_rc.left).max(1),
        (desired_rc.bottom - desired_rc.top).max(1),
        SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOREDRAW,
    );

    if !entry.registered {
        let mut new_abd = APPBARDATA {
            cbSize: std::mem::size_of::<APPBARDATA>() as u32,
            hWnd: entry.hwnd,
            uCallbackMessage: WM_APPBAR_CALLBACK,
            ..Default::default()
        };
        if SHAppBarMessage(ABM_NEW, &mut new_abd) == 0 {
            entry.granted_rc = RECT::default();
            return false;
        }
        entry.registered = true;
    }

    let mut abd = APPBARDATA {
        cbSize: std::mem::size_of::<APPBARDATA>() as u32,
        hWnd: entry.hwnd,
        uCallbackMessage: WM_APPBAR_CALLBACK,
        uEdge: entry.edge,
        rc: desired_rc,
        ..Default::default()
    };
    let _ = SHAppBarMessage(ABM_QUERYPOS, &mut abd);
    apply_thickness_after_query(&mut abd.rc, entry.edge, entry.thickness_phys);
    let _ = SHAppBarMessage(ABM_SETPOS, &mut abd);
    entry.granted_rc = abd.rc;

    let _ = SetWindowPos(
        entry.hwnd,
        None,
        abd.rc.left,
        abd.rc.top,
        (abd.rc.right - abd.rc.left).max(1),
        (abd.rc.bottom - abd.rc.top).max(1),
        SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOREDRAW,
    );

    rects_equal(abd.rc, desired_rc)
}

#[cfg(windows)]
fn get_coord_hwnd() -> HWND {
    THREAD_STATE.with(|cell| {
        cell.borrow()
            .as_ref()
            .map(|s| s.coord_hwnd)
            .unwrap_or_default()
    })
}

#[cfg(windows)]
unsafe fn arm_retry_timer_if_needed() {
    let needs_retry = THREAD_STATE.with(|cell| {
        cell.borrow().as_ref().is_some_and(|st| {
            st.entries.values().any(|e| {
                let desired = compute_appbar_edge_rect(e.mon_rect, e.edge, e.thickness_phys);
                (!e.registered || !rects_equal(e.granted_rc, desired))
                    && e.retry_count < MAX_RETRY_ATTEMPTS
            })
        })
    });
    let coord = get_coord_hwnd();
    if coord.0.is_null() {
        return;
    }
    if needs_retry {
        let _ = SetTimer(coord, TIMER_RETRY_SYNC, 180, None);
    } else {
        let _ = KillTimer(coord, TIMER_RETRY_SYNC);
    }
}

#[cfg(windows)]
unsafe fn sync_single_label(
    label: String,
    mon_rect: (i32, i32, i32, i32),
    edge: u32,
    thickness_phys: i32,
    lifecycle_gen: u64,
) {
    if APPBAR_SHUTTING_DOWN.load(Ordering::Acquire)
        || lifecycle_gen < MIN_VALID_LIFECYCLE_GEN.load(Ordering::Acquire)
    {
        return;
    }

    // Re-check native taskbar occupation on the AppBar thread right before mutating Shell state.
    if is_native_taskbar_occupying_edge(edge, mon_rect) {
        let removed = THREAD_STATE.with(|cell| {
            cell.borrow_mut()
                .as_mut()
                .and_then(|st| st.entries.remove(&label))
        });
        if let Some(entry) = removed {
            destroy_sentinel_entry(entry);
        }
        return;
    }

    let desired_rc = compute_appbar_edge_rect(mon_rect, edge, thickness_phys);
    let existing_opt = THREAD_STATE.with(|cell| {
        cell.borrow_mut()
            .as_mut()
            .and_then(|st| st.entries.remove(&label))
    });

    let mut entry = if let Some(mut existing) = existing_opt {
        let hwnd_alive = !existing.hwnd.0.is_null() && IsWindow(existing.hwnd).as_bool();
        if existing.registered
            && hwnd_alive
            && existing.mon_rect == mon_rect
            && existing.edge == edge
            && existing.thickness_phys == thickness_phys
            && rects_equal(existing.granted_rc, desired_rc)
        {
            THREAD_STATE.with(|cell| {
                if let Some(st) = cell.borrow_mut().as_mut() {
                    st.entries.insert(label, existing);
                }
            });
            return;
        }

        // Changing monitor or edge on a registered AppBar must ABM_REMOVE first so Explorer
        // releases the previous monitor/edge work-area cleanly.
        if existing.registered
            && hwnd_alive
            && (existing.mon_rect != mon_rect || existing.edge != edge)
        {
            unregister_appbar_hwnd(existing.hwnd, true);
            existing.registered = false;
            existing.granted_rc = RECT::default();
        }

        if !hwnd_alive {
            let Some(new_hwnd) = create_sentinel_hwnd() else {
                return;
            };
            existing.hwnd = new_hwnd;
            existing.registered = false;
            existing.granted_rc = RECT::default();
        }
        existing.mon_rect = mon_rect;
        existing.edge = edge;
        existing.thickness_phys = thickness_phys;
        existing.retry_count = 0;
        existing
    } else {
        let Some(hwnd) = create_sentinel_hwnd() else {
            return;
        };
        SentinelEntry {
            hwnd,
            mon_rect,
            edge,
            thickness_phys,
            registered: false,
            granted_rc: RECT::default(),
            retry_count: 0,
        }
    };

    let exact_match = apply_sentinel_pos_unborrowed(&mut entry);
    if exact_match {
        entry.retry_count = 0;
    } else {
        entry.retry_count = entry.retry_count.saturating_add(1);
    }

    // Re-check shutdown / invalidation in case hide/exit arrived while SHAppBarMessage was in flight.
    if APPBAR_SHUTTING_DOWN.load(Ordering::Acquire)
        || lifecycle_gen < MIN_VALID_LIFECYCLE_GEN.load(Ordering::Acquire)
    {
        destroy_sentinel_entry(entry);
        return;
    }

    THREAD_STATE.with(|cell| {
        if let Some(st) = cell.borrow_mut().as_mut() {
            st.entries.insert(label, entry);
        }
    });
    arm_retry_timer_if_needed();
}

#[cfg(windows)]
unsafe fn revalidate_all_entries(reset_registration: bool, only_incomplete: bool) {
    if APPBAR_SHUTTING_DOWN.load(Ordering::Acquire) {
        return;
    }
    let snapshot: Vec<(String, SentinelEntry)> = THREAD_STATE.with(|cell| {
        cell.borrow_mut()
            .as_mut()
            .map(|st| st.entries.drain().collect())
            .unwrap_or_default()
    });

    for (label, mut entry) in snapshot {
        if APPBAR_SHUTTING_DOWN.load(Ordering::Acquire) {
            destroy_sentinel_entry(entry);
            continue;
        }
        if reset_registration {
            entry.registered = false;
            entry.granted_rc = RECT::default();
            entry.retry_count = 0;
        }
        if is_native_taskbar_occupying_edge(entry.edge, entry.mon_rect) {
            destroy_sentinel_entry(entry);
            continue;
        }
        let desired = compute_appbar_edge_rect(entry.mon_rect, entry.edge, entry.thickness_phys);
        if only_incomplete && entry.registered && rects_equal(entry.granted_rc, desired) {
            THREAD_STATE.with(|cell| {
                if let Some(st) = cell.borrow_mut().as_mut() {
                    st.entries.insert(label, entry);
                }
            });
            continue;
        }

        if entry.hwnd.0.is_null() || !IsWindow(entry.hwnd).as_bool() {
            if let Some(new_hwnd) = create_sentinel_hwnd() {
                entry.hwnd = new_hwnd;
                entry.registered = false;
                entry.granted_rc = RECT::default();
            } else {
                continue;
            }
        }

        let exact_match = apply_sentinel_pos_unborrowed(&mut entry);
        if exact_match {
            entry.retry_count = 0;
        } else {
            entry.retry_count = entry.retry_count.saturating_add(1);
        }

        if APPBAR_SHUTTING_DOWN.load(Ordering::Acquire) {
            destroy_sentinel_entry(entry);
            continue;
        }
        THREAD_STATE.with(|cell| {
            if let Some(st) = cell.borrow_mut().as_mut() {
                st.entries.insert(label, entry);
            }
        });
    }

    arm_retry_timer_if_needed();
}

#[cfg(windows)]
unsafe fn drain_commands() {
    loop {
        let next_cmd = THREAD_STATE.with(|cell| {
            cell.borrow_mut()
                .as_mut()
                .and_then(|st| st.rx.try_recv().ok())
        });
        let Some(cmd) = next_cmd else {
            break;
        };

        match cmd {
            AppBarCommand::Sync {
                label,
                mon_rect,
                edge,
                thickness_phys,
                lifecycle_gen,
            } => {
                sync_single_label(label, mon_rect, edge, thickness_phys, lifecycle_gen);
            }
            AppBarCommand::Remove { label } => {
                let removed = THREAD_STATE.with(|cell| {
                    cell.borrow_mut()
                        .as_mut()
                        .and_then(|st| st.entries.remove(&label))
                });
                if let Some(entry) = removed {
                    destroy_sentinel_entry(entry);
                }
                arm_retry_timer_if_needed();
            }
            AppBarCommand::RemoveAll { ack } => {
                let drained: Vec<SentinelEntry> = THREAD_STATE.with(|cell| {
                    cell.borrow_mut()
                        .as_mut()
                        .map(|st| st.entries.drain().map(|(_, v)| v).collect())
                        .unwrap_or_default()
                });
                for entry in drained {
                    destroy_sentinel_entry(entry);
                }
                let coord = get_coord_hwnd();
                if !coord.0.is_null() {
                    let _ = KillTimer(coord, TIMER_POS_CHANGED);
                    let _ = KillTimer(coord, TIMER_RETRY_SYNC);
                }
                if let Some(tx) = ack {
                    let _ = tx.send(());
                }
            }
        }
    }
}

#[cfg(windows)]
unsafe extern "system" fn appbar_wnd_proc(
    hwnd: HWND,
    msg: u32,
    wparam: WPARAM,
    lparam: LPARAM,
) -> LRESULT {
    if msg == WM_APPBAR_WAKE {
        drain_commands();
        return LRESULT(0);
    }

    let tb_created = TASKBAR_CREATED_MSG.load(Ordering::Relaxed);
    if tb_created != 0 && msg == tb_created {
        let coord = get_coord_hwnd();
        if hwnd == coord && !coord.0.is_null() {
            let _ = PostMessageW(coord, WM_APPBAR_EXPLORER_RESTART, WPARAM(0), LPARAM(0));
        }
        return LRESULT(0);
    }

    if msg == WM_APPBAR_EXPLORER_RESTART {
        revalidate_all_entries(true, false);
        return LRESULT(0);
    }

    if msg == WM_APPBAR_CALLBACK && (wparam.0 as u32) == ABN_POSCHANGED {
        // Coalesce ABN_POSCHANGED via timer on coord_hwnd so we never call SHAppBarMessage
        // re-entrantly inside Explorer's SendMessageW callback.
        let coord = get_coord_hwnd();
        if !coord.0.is_null() {
            let _ = SetTimer(coord, TIMER_POS_CHANGED, 140, None);
        }
        return LRESULT(0);
    }

    if msg == WM_TIMER {
        let coord = get_coord_hwnd();
        if hwnd == coord {
            if wparam.0 == TIMER_POS_CHANGED {
                let _ = KillTimer(coord, TIMER_POS_CHANGED);
                revalidate_all_entries(false, false);
                return LRESULT(0);
            }
            if wparam.0 == TIMER_RETRY_SYNC {
                revalidate_all_entries(false, true);
                return LRESULT(0);
            }
        }
    }

    DefWindowProcW(hwnd, msg, wparam, lparam)
}

#[cfg(windows)]
fn dispatcher() -> Option<&'static AppBarDispatcher> {
    APPBAR_DISPATCHER
        .get_or_init(|| {
            let (tx, rx) = mpsc::channel::<AppBarCommand>();
            let (ready_tx, ready_rx) = mpsc::sync_channel::<Option<isize>>(1);

            let spawn_res = std::thread::Builder::new()
                .name("gili-navbar-appbar".to_string())
                .spawn(move || unsafe {
                    let Ok(hinstance) = GetModuleHandleW(None) else {
                        let _ = ready_tx.send(None);
                        return;
                    };
                    let tb_msg = RegisterWindowMessageW(w!("TaskbarCreated"));
                    TASKBAR_CREATED_MSG.store(tb_msg, Ordering::Relaxed);

                    let class_name = w!("GiliNavbarAppBarSentinel");
                    let wc = WNDCLASSW {
                        lpfnWndProc: Some(appbar_wnd_proc),
                        hInstance: hinstance.into(),
                        lpszClassName: class_name,
                        ..Default::default()
                    };
                    let _ = RegisterClassW(&wc);

                    // Top-level hidden WS_POPUP coordinator receives broadcast TaskbarCreated messages
                    // on Explorer restart (unlike HWND_MESSAGE windows).
                    let Ok(coord) = CreateWindowExW(
                        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                        class_name,
                        w!(""),
                        WS_POPUP | WS_DISABLED,
                        0,
                        0,
                        0,
                        0,
                        None,
                        HMENU::default(),
                        hinstance,
                        None,
                    ) else {
                        let _ = ready_tx.send(None);
                        return;
                    };

                    if coord.0.is_null() {
                        let _ = ready_tx.send(None);
                        return;
                    }

                    THREAD_STATE.with(|cell| {
                        *cell.borrow_mut() = Some(ThreadAppBarState {
                            coord_hwnd: coord,
                            entries: HashMap::new(),
                            rx,
                        });
                    });

                    let _ = ready_tx.send(Some(coord.0 as isize));

                    let mut msg = MSG::default();
                    while GetMessageW(&mut msg, HWND::default(), 0, 0).0 > 0 {
                        let _ = TranslateMessage(&msg);
                        DispatchMessageW(&msg);
                    }
                });

            if spawn_res.is_err() {
                return None;
            }
            let coord_hwnd = ready_rx
                .recv_timeout(Duration::from_secs(2))
                .ok()
                .flatten()?;
            Some(AppBarDispatcher { tx, coord_hwnd })
        })
        .as_ref()
}

#[cfg(windows)]
fn dispatch(cmd: AppBarCommand) {
    if let Some(d) = dispatcher() {
        let _ = d.tx.send(cmd);
        unsafe {
            let _ = PostMessageW(
                HWND(d.coord_hwnd as *mut _),
                WM_APPBAR_WAKE,
                WPARAM(0),
                LPARAM(0),
            );
        }
    }
}

/// Invalidates any older in-flight AppBar sync commands (called on navbar disable/hide).
pub fn invalidate_appbar_generation(min_gen: u64) {
    #[cfg(windows)]
    {
        MIN_VALID_LIFECYCLE_GEN.fetch_max(min_gen, Ordering::SeqCst);
    }
    #[cfg(not(windows))]
    {
        let _ = min_gen;
    }
}

/// Synchronizes per-monitor Windows work-area reservation for a navbar window.
/// Reserves work-area strictly when Full Width is active, Auto-Hide is OFF, and no non-autohide
/// native Windows taskbar already owns that edge; immediately removes the reservation otherwise.
#[allow(clippy::too_many_arguments)]
pub fn sync_navbar_appbar(
    label: &str,
    navbar_enabled: bool,
    is_full_width: bool,
    auto_hide_enabled: bool,
    position: &str,
    mon_rect: (i32, i32, i32, i32),
    thickness_phys: i32,
    lifecycle_gen: u64,
) {
    #[cfg(windows)]
    {
        if APPBAR_SHUTTING_DOWN.load(Ordering::Acquire) {
            return;
        }
        if mon_rect.2 <= mon_rect.0 || mon_rect.3 <= mon_rect.1 || thickness_phys <= 0 {
            remove_appbar(label);
            return;
        }
        let edge = edge_from_position(position);
        let native_same_edge = if navbar_enabled && is_full_width && !auto_hide_enabled {
            is_native_taskbar_occupying_edge(edge, mon_rect)
        } else {
            false
        };
        if should_reserve_workarea(
            navbar_enabled,
            is_full_width,
            auto_hide_enabled,
            native_same_edge,
        ) {
            if APPBAR_SHUTTING_DOWN.load(Ordering::Acquire)
                || lifecycle_gen < MIN_VALID_LIFECYCLE_GEN.load(Ordering::Acquire)
            {
                return;
            }
            dispatch(AppBarCommand::Sync {
                label: label.to_string(),
                mon_rect,
                edge,
                thickness_phys,
                lifecycle_gen,
            });
        } else {
            remove_appbar(label);
        }
    }
    #[cfg(not(windows))]
    {
        let _ = (
            label,
            navbar_enabled,
            is_full_width,
            auto_hide_enabled,
            position,
            mon_rect,
            thickness_phys,
            lifecycle_gen,
        );
    }
}

pub fn remove_appbar(label: &str) {
    #[cfg(windows)]
    {
        if APPBAR_DISPATCHER.get().is_none() {
            return;
        }
        dispatch(AppBarCommand::Remove {
            label: label.to_string(),
        });
    }
    #[cfg(not(windows))]
    {
        let _ = label;
    }
}

pub fn remove_all_appbars() {
    #[cfg(windows)]
    {
        if APPBAR_DISPATCHER.get().is_none() {
            return;
        }
        let (ack_tx, ack_rx) = mpsc::sync_channel::<()>(1);
        dispatch(AppBarCommand::RemoveAll { ack: Some(ack_tx) });
        let _ = ack_rx.recv_timeout(Duration::from_millis(350));
    }
}

pub fn remove_all_appbars_on_exit() {
    #[cfg(windows)]
    {
        APPBAR_SHUTTING_DOWN.store(true, Ordering::SeqCst);
        remove_all_appbars();
    }
}

#[cfg(all(test, windows))]
mod tests {
    use super::*;

    #[test]
    fn test_compute_appbar_edge_rect_all_edges_and_negative_monitor() {
        let b = compute_appbar_edge_rect((0, 0, 1920, 1080), ABE_BOTTOM, 48);
        assert_eq!((b.left, b.top, b.right, b.bottom), (0, 1032, 1920, 1080));

        let t = compute_appbar_edge_rect((-1920, 0, 0, 1080), ABE_TOP, 56);
        assert_eq!((t.left, t.top, t.right, t.bottom), (-1920, 0, 0, 56));

        let l = compute_appbar_edge_rect((0, 0, 2560, 1440), ABE_LEFT, 48);
        assert_eq!((l.left, l.top, l.right, l.bottom), (0, 0, 48, 1440));
        let r = compute_appbar_edge_rect((0, 0, 2560, 1440), ABE_RIGHT, 64);
        assert_eq!((r.left, r.top, r.right, r.bottom), (2496, 0, 2560, 1440));

        let mut queried = RECT {
            left: 0,
            top: 900,
            right: 1920,
            bottom: 1080,
        };
        apply_thickness_after_query(&mut queried, ABE_BOTTOM, 48);
        assert_eq!(queried.top, 1032);
        assert_eq!(queried.bottom, 1080);
    }

    #[test]
    fn test_should_reserve_workarea_gates() {
        assert!(should_reserve_workarea(true, true, false, false));
        assert!(!should_reserve_workarea(true, true, true, false));
        assert!(!should_reserve_workarea(true, false, false, false));
        assert!(!should_reserve_workarea(false, true, false, false));
        assert!(!should_reserve_workarea(true, true, false, true));
    }

    #[test]
    fn test_infer_tray_edge_in_mon_handles_asymmetric_multi_monitor() {
        let mon1 = (0, 0, 1920, 1080);
        let mon2 = (1920, 0, 3840, 1080);

        // Primary taskbar at bottom of Monitor 1
        let primary_bot = RECT {
            left: 0,
            top: 1032,
            right: 1920,
            bottom: 1080,
        };
        assert_eq!(infer_tray_edge_in_mon(&primary_bot, mon1), Some(ABE_BOTTOM));
        assert_eq!(infer_tray_edge_in_mon(&primary_bot, mon2), None);

        // Secondary taskbar docked to TOP of Monitor 2 (Windows 10 asymmetric edge)
        let sec_top = RECT {
            left: 1920,
            top: 0,
            right: 3840,
            bottom: 48,
        };
        assert_eq!(infer_tray_edge_in_mon(&sec_top, mon2), Some(ABE_TOP));
        assert_eq!(infer_tray_edge_in_mon(&sec_top, mon1), None);

        // Vertical left taskbar on Monitor 2
        let sec_left = RECT {
            left: 1920,
            top: 0,
            right: 1982,
            bottom: 1080,
        };
        assert_eq!(infer_tray_edge_in_mon(&sec_left, mon2), Some(ABE_LEFT));
    }
}
