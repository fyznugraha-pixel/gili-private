use std::sync::atomic::{AtomicBool, AtomicU32, AtomicU64, Ordering};
use std::sync::{Condvar, Mutex, OnceLock};
use std::time::{Duration, SystemTime, UNIX_EPOCH};

#[cfg(windows)]
use windows::core::{w, PWSTR};
#[cfg(windows)]
use windows::Win32::Foundation::{CloseHandle, BOOL, HWND, LPARAM, RECT, WPARAM};
#[cfg(windows)]
use windows::Win32::Graphics::Gdi::{
    GetMonitorInfoW, MonitorFromWindow, MONITORINFO, MONITOR_DEFAULTTONEAREST,
};
#[cfg(windows)]
use windows::Win32::System::Threading::{
    GetCurrentThreadId, OpenProcess, QueryFullProcessImageNameW, PROCESS_NAME_WIN32,
    PROCESS_QUERY_LIMITED_INFORMATION,
};
#[cfg(windows)]
use windows::Win32::UI::Accessibility::{SetWinEventHook, UnhookWinEvent, HWINEVENTHOOK};
#[cfg(windows)]
use windows::Win32::UI::Input::KeyboardAndMouse::{GetAsyncKeyState, VK_LBUTTON};
#[cfg(windows)]
use windows::Win32::UI::WindowsAndMessaging::{
    DispatchMessageW, EnumWindows, FindWindowExW, GetClassNameW, GetForegroundWindow,
    GetMessageW, GetWindowRect, GetWindowTextW, GetWindowThreadProcessId, IsWindowVisible,
    PeekMessageW, PostThreadMessageW, SetWindowPos, ShowWindowAsync, TranslateMessage,
    EVENT_OBJECT_SHOW, MSG, OBJID_WINDOW, PM_REMOVE, SWP_ASYNCWINDOWPOS, SWP_HIDEWINDOW,
    SWP_NOACTIVATE, SWP_NOMOVE, SWP_NOSIZE, SWP_NOZORDER, SW_HIDE, WINEVENT_OUTOFCONTEXT,
    WINEVENT_SKIPOWNPROCESS, WM_QUIT,
};

static HIDE_NATIVE_OSD: AtomicBool = AtomicBool::new(false);
static BURST_UNTIL_MS: AtomicU64 = AtomicU64::new(0);
static WORKER_STARTED: AtomicBool = AtomicBool::new(false);
static HOOK_THREAD_STARTED: AtomicBool = AtomicBool::new(false);
static HOOK_THREAD_ID: AtomicU32 = AtomicU32::new(0);
static HIDDEN_OSD_HWNDS: Mutex<Vec<isize>> = Mutex::new(Vec::new());
static BURST_SIGNAL: OnceLock<(Mutex<u64>, Condvar)> = OnceLock::new();

const OSD_BURST_DURATION_MS: u64 = 1800;

fn now_ms() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_millis() as u64)
        .unwrap_or(0)
}

fn burst_signal() -> &'static (Mutex<u64>, Condvar) {
    BURST_SIGNAL.get_or_init(|| (Mutex::new(0), Condvar::new()))
}

pub fn is_native_osd_hidden() -> bool {
    HIDE_NATIVE_OSD.load(Ordering::Acquire)
}

fn is_osd_class_name(class_name: &str) -> bool {
    class_name == "NativeHWNDHost"
        || class_name == "XamlExplorerHostIslandWindow"
        || class_name == "XamlExplorerHostIslandWindow_WASDK"
}

/// Pure classifier for Windows 10 (`NativeHWNDHost` + `DirectUIHWND`) and
/// Windows 11 (`XamlExplorerHostIslandWindow` / `XamlExplorerHostIslandWindow_WASDK`) OSD windows.
/// Rejects foreground windows, titled shell windows (Alt+Tab, Task View, overflow tray in any UI language),
/// full-size switchers, and non-shell processes.
pub(crate) fn is_candidate_native_osd_window(
    process_name_lower: &str,
    class_name: &str,
    window_title: &str,
    has_directui_child: bool,
    is_foreground: bool,
    win_rect: (i32, i32, i32, i32),
    mon_rect: (i32, i32, i32, i32),
) -> bool {
    let is_shell_owner = process_name_lower == "explorer.exe"
        || process_name_lower == "shellexperiencehost.exe"
        || process_name_lower == "shellhost.exe";
    if !is_shell_owner {
        return false;
    }

    let width = win_rect.2 - win_rect.0;
    let height = win_rect.3 - win_rect.1;
    if width <= 0 || height <= 0 {
        return false;
    }

    // Windows 10 classic volume/brightness/airplane OSD
    if class_name == "NativeHWNDHost" && has_directui_child {
        return width <= 540 && height <= 300;
    }

    // Windows 11 compact hardware flyout (UWP XamlExplorerHostIslandWindow and WinUI3 WASDK host).
    // The hardware OSD host always has an empty title; every localized switcher/overflow window has one.
    if (class_name == "XamlExplorerHostIslandWindow"
        || class_name == "XamlExplorerHostIslandWindow_WASDK")
        && !is_foreground
        && window_title.is_empty()
    {
        let mon_h = mon_rect.3 - mon_rect.1;
        let mon_w = mon_rect.2 - mon_rect.0;
        if mon_h <= 0 || mon_w <= 0 {
            return false;
        }
        let max_w = ((mon_w * 46) / 100).max(640);
        let max_h = ((mon_h * 26) / 100).max(240);
        let compact_size = (60..=max_w).contains(&width) && (20..=max_h).contains(&height);
        if !compact_size {
            return false;
        }
        let win_center_x = (win_rect.0 + win_rect.2) / 2;
        let mon_center_x = (mon_rect.0 + mon_rect.2) / 2;
        let horizontally_centered = (win_center_x - mon_center_x).abs() <= (mon_w / 4);
        let in_lower_half = win_rect.1 >= mon_rect.1 + (mon_h / 2);
        // Win11 24H2+ allows placing the hardware OSD at bottom-center (default), top-center, or top-left
        let in_top_band = win_rect.3 <= mon_rect.1 + (mon_h / 3);
        let near_left_edge = win_rect.0 <= mon_rect.0 + (mon_w / 3);
        return (in_lower_half && horizontally_centered)
            || (in_top_band && (horizontally_centered || near_left_edge));
    }

    false
}

#[cfg(windows)]
fn get_process_basename_lower(hwnd: HWND) -> Option<String> {
    let mut pid: u32 = 0;
    unsafe {
        GetWindowThreadProcessId(hwnd, Some(&mut pid));
        if pid == 0 {
            return None;
        }
        let handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, false, pid).ok()?;
        let mut buf = [0u16; 512];
        let mut len = buf.len() as u32;
        let ok = QueryFullProcessImageNameW(
            handle,
            PROCESS_NAME_WIN32,
            PWSTR(buf.as_mut_ptr()),
            &mut len,
        )
        .is_ok();
        let _ = CloseHandle(handle);
        if !ok || len == 0 {
            return None;
        }
        let full = String::from_utf16_lossy(&buf[..len as usize]);
        let base = full.rsplit(['\\', '/']).next()?.to_ascii_lowercase();
        Some(base)
    }
}

#[cfg(windows)]
fn get_window_class_name(hwnd: HWND) -> String {
    let mut buf = [0u16; 128];
    let len = unsafe { GetClassNameW(hwnd, &mut buf) };
    if len <= 0 {
        return String::new();
    }
    String::from_utf16_lossy(&buf[..len as usize])
}

#[cfg(windows)]
fn get_window_title_string(hwnd: HWND) -> String {
    let mut buf = [0u16; 128];
    let len = unsafe { GetWindowTextW(hwnd, &mut buf) };
    if len <= 0 {
        return String::new();
    }
    String::from_utf16_lossy(&buf[..len as usize])
}

#[cfg(windows)]
fn record_hidden_hwnd(raw: isize) {
    let mut list = HIDDEN_OSD_HWNDS.lock().unwrap_or_else(|e| e.into_inner());
    if !list.contains(&raw) {
        if list.len() >= 16 {
            list.remove(0);
        }
        list.push(raw);
    }
}

#[cfg(windows)]
unsafe fn hide_osd_hwnd(hwnd: HWND) {
    // DWMWA_CLOAK is rejected for windows owned by another process, so only the plain hide path is used.
    let _ = ShowWindowAsync(hwnd, SW_HIDE);
    let _ = SetWindowPos(
        hwnd,
        HWND::default(),
        0,
        0,
        0,
        0,
        SWP_HIDEWINDOW | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_ASYNCWINDOWPOS,
    );
    record_hidden_hwnd(hwnd.0 as isize);
}

#[cfg(windows)]
unsafe fn inspect_and_hide_osd_hwnd(hwnd: HWND, fg_raw: isize) {
    if !IsWindowVisible(hwnd).as_bool() {
        return;
    }

    let class_name = get_window_class_name(hwnd);
    if !is_osd_class_name(&class_name) {
        return;
    }

    let Some(proc_name) = get_process_basename_lower(hwnd) else {
        return;
    };
    let title = get_window_title_string(hwnd);
    let has_directui = if class_name == "NativeHWNDHost" {
        FindWindowExW(hwnd, None, w!("DirectUIHWND"), None)
            .map(|child| !child.0.is_null())
            .unwrap_or(false)
    } else {
        false
    };

    let is_fg = hwnd.0 as isize == fg_raw;

    let mut rect = RECT::default();
    if GetWindowRect(hwnd, &mut rect).is_err() {
        return;
    }

    let hmon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    let mut mi = MONITORINFO {
        cbSize: std::mem::size_of::<MONITORINFO>() as u32,
        ..Default::default()
    };
    let mon_rect = if GetMonitorInfoW(hmon, &mut mi).as_bool() {
        (
            mi.rcMonitor.left,
            mi.rcMonitor.top,
            mi.rcMonitor.right,
            mi.rcMonitor.bottom,
        )
    } else {
        (0, 0, 1920, 1080)
    };

    if is_candidate_native_osd_window(
        &proc_name,
        &class_name,
        &title,
        has_directui,
        is_fg,
        (rect.left, rect.top, rect.right, rect.bottom),
        mon_rect,
    ) {
        hide_osd_hwnd(hwnd);
    }
}

#[cfg(windows)]
unsafe extern "system" fn enum_osd_windows_proc(hwnd: HWND, lparam: LPARAM) -> BOOL {
    inspect_and_hide_osd_hwnd(hwnd, lparam.0);
    BOOL(1)
}

#[cfg(windows)]
unsafe extern "system" fn osd_win_event_proc(
    _hook: HWINEVENTHOOK,
    _event: u32,
    hwnd: HWND,
    id_object: i32,
    id_child: i32,
    _event_thread: u32,
    _event_time: u32,
) {
    if !HIDE_NATIVE_OSD.load(Ordering::Acquire)
        || hwnd.0.is_null()
        || id_object != OBJID_WINDOW.0
        || id_child != 0
        || now_ms() >= BURST_UNTIL_MS.load(Ordering::Acquire)
        || (GetAsyncKeyState(VK_LBUTTON.0 as i32) as u16 & 0x8000) != 0
    {
        return;
    }
    let fg = GetForegroundWindow();
    inspect_and_hide_osd_hwnd(hwnd, fg.0 as isize);
}

#[cfg(windows)]
fn ensure_osd_hook_started() {
    if !HIDE_NATIVE_OSD.load(Ordering::SeqCst) {
        return;
    }
    if HOOK_THREAD_STARTED.swap(true, Ordering::SeqCst) {
        return;
    }
    let spawned = std::thread::Builder::new()
        .name("gili_native_osd_hook".into())
        .spawn(|| unsafe {
            let tid = GetCurrentThreadId();
            loop {
                if !HIDE_NATIVE_OSD.load(Ordering::SeqCst) {
                    break;
                }
                // Force creation of the Win32 message queue and clear any stale WM_QUIT
                // before publishing HOOK_THREAD_ID so PostThreadMessageW never drops WM_QUIT.
                let mut msg = MSG::default();
                while PeekMessageW(&mut msg, HWND::default(), WM_QUIT, WM_QUIT, PM_REMOVE).as_bool()
                {}

                HOOK_THREAD_ID.store(tid, Ordering::SeqCst);
                if !HIDE_NATIVE_OSD.load(Ordering::SeqCst) {
                    HOOK_THREAD_ID.store(0, Ordering::SeqCst);
                    break;
                }

                let flags = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS;
                let h_show = SetWinEventHook(
                    EVENT_OBJECT_SHOW,
                    EVENT_OBJECT_SHOW,
                    None,
                    Some(osd_win_event_proc),
                    0,
                    0,
                    flags,
                );
                if HIDE_NATIVE_OSD.load(Ordering::SeqCst) {
                    while GetMessageW(&mut msg, HWND::default(), 0, 0).0 > 0 {
                        let _ = TranslateMessage(&msg);
                        DispatchMessageW(&msg);
                    }
                }
                if !h_show.is_invalid() {
                    let _ = UnhookWinEvent(h_show);
                }
                HOOK_THREAD_ID.store(0, Ordering::SeqCst);
                if !HIDE_NATIVE_OSD.load(Ordering::SeqCst) {
                    break;
                }
            }
            HOOK_THREAD_STARTED.store(false, Ordering::SeqCst);
            if HIDE_NATIVE_OSD.load(Ordering::SeqCst) {
                ensure_osd_hook_started();
            }
        });
    if spawned.is_err() {
        HOOK_THREAD_STARTED.store(false, Ordering::SeqCst);
    }
}

#[cfg(windows)]
fn stop_osd_hook() {
    let tid = HOOK_THREAD_ID.load(Ordering::SeqCst);
    if tid != 0 {
        unsafe {
            let _ = PostThreadMessageW(tid, WM_QUIT, WPARAM(0), LPARAM(0));
        }
    }
}

#[cfg(not(windows))]
fn ensure_osd_hook_started() {}

#[cfg(windows)]
fn sweep_and_hide_native_osd() {
    if !HIDE_NATIVE_OSD.load(Ordering::Acquire) {
        return;
    }
    unsafe {
        if (GetAsyncKeyState(VK_LBUTTON.0 as i32) as u16 & 0x8000) != 0 {
            return;
        }
        let fg = GetForegroundWindow();
        let _ = EnumWindows(Some(enum_osd_windows_proc), LPARAM(fg.0 as isize));
    }
}

#[cfg(not(windows))]
fn sweep_and_hide_native_osd() {}

fn ensure_worker_started() {
    ensure_osd_hook_started();
    if WORKER_STARTED.swap(true, Ordering::SeqCst) {
        return;
    }

    std::thread::Builder::new()
        .name("gili_native_osd_guard".into())
        .spawn(|| {
            let (lock, cvar) = burst_signal();
            let mut last_gen = 0u64;
            loop {
                let mut gen = lock.lock().unwrap_or_else(|e| e.into_inner());
                while *gen == last_gen {
                    gen = cvar.wait(gen).unwrap_or_else(|e| e.into_inner());
                }
                last_gen = *gen;
                drop(gen);

                while HIDE_NATIVE_OSD.load(Ordering::Acquire)
                    && now_ms() < BURST_UNTIL_MS.load(Ordering::Acquire)
                {
                    sweep_and_hide_native_osd();
                    std::thread::sleep(Duration::from_millis(16));
                }
            }
        })
        .ok();
}

/// Lock-free atomic burst extension safe to call directly from WH_KEYBOARD_LL so
/// osd_win_event_proc immediately honors EVENT_OBJECT_SHOW before the hotkey worker runs.
pub fn extend_osd_burst_lockfree() {
    if HIDE_NATIVE_OSD.load(Ordering::Acquire) {
        BURST_UNTIL_MS.store(
            now_ms().saturating_add(OSD_BURST_DURATION_MS),
            Ordering::Release,
        );
    }
}

/// Wakes the zero-idle-CPU OSD guard for a brief burst right after hardware HUD activity
/// (volume, mute, brightness, airplane mode, or mic mute).
pub fn notify_osd_activity() {
    if !HIDE_NATIVE_OSD.load(Ordering::Acquire) {
        return;
    }
    ensure_worker_started();
    BURST_UNTIL_MS.store(now_ms().saturating_add(OSD_BURST_DURATION_MS), Ordering::Release);
    let (lock, cvar) = burst_signal();
    let mut gen = lock.lock().unwrap_or_else(|e| e.into_inner());
    *gen = gen.wrapping_add(1);
    cvar.notify_one();
}

pub fn restore_native_osd_on_exit() {
    HIDE_NATIVE_OSD.store(false, Ordering::SeqCst);
    BURST_UNTIL_MS.store(0, Ordering::Release);

    // Explorer re-shows its own OSD host on the next hardware key press; forcing it visible here
    // would leave a blank ghost popup on screen, so we only forget the hidden handles.
    #[cfg(windows)]
    {
        HIDDEN_OSD_HWNDS
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .clear();
        stop_osd_hook();
    }
}

#[tauri::command]
pub fn set_native_osd_hidden(hidden: bool) -> bool {
    HIDE_NATIVE_OSD.store(hidden, Ordering::SeqCst);
    if hidden {
        ensure_worker_started();
        notify_osd_activity();
    } else {
        restore_native_osd_on_exit();
    }
    hidden
}

#[tauri::command]
pub fn get_native_osd_hidden() -> bool {
    is_native_osd_hidden()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_win10_and_win11_osd_classifier_safety() {
        let mon = (0, 0, 1920, 1080);

        // Windows 10 NativeHWNDHost + DirectUIHWND owned by explorer.exe -> match
        assert!(is_candidate_native_osd_window(
            "explorer.exe",
            "NativeHWNDHost",
            "",
            true,
            false,
            (56, 56, 220, 196),
            mon
        ));

        // Windows 11 bottom-center compact XamlExplorerHostIslandWindow -> match
        assert!(is_candidate_native_osd_window(
            "explorer.exe",
            "XamlExplorerHostIslandWindow",
            "",
            false,
            false,
            (840, 940, 1080, 1012),
            mon
        ));

        // Windows 11 24H2/25H2 WASDK hardware OSD (bottom-center and top-left) -> match
        assert!(is_candidate_native_osd_window(
            "explorer.exe",
            "XamlExplorerHostIslandWindow_WASDK",
            "",
            false,
            false,
            (840, 940, 1080, 1012),
            mon
        ));
        assert!(is_candidate_native_osd_window(
            "shellhost.exe",
            "XamlExplorerHostIslandWindow_WASDK",
            "",
            false,
            false,
            (48, 48, 288, 112),
            mon
        ));

        // Zero-sized idle WASDK host must NEVER match
        assert!(!is_candidate_native_osd_window(
            "explorer.exe",
            "XamlExplorerHostIslandWindow_WASDK",
            "",
            false,
            false,
            (0, 0, 0, 0),
            mon
        ));

        // Alt+Tab / Task View / Overflow (foreground, titled, or large) must NEVER be hidden
        assert!(!is_candidate_native_osd_window(
            "explorer.exe",
            "XamlExplorerHostIslandWindow",
            "Task Switching",
            false,
            false,
            (840, 940, 1080, 1012),
            mon
        ));
        assert!(!is_candidate_native_osd_window(
            "explorer.exe",
            "XamlExplorerHostIslandWindow",
            "",
            false,
            true,
            (840, 940, 1080, 1012),
            mon
        ));
        assert!(!is_candidate_native_osd_window(
            "explorer.exe",
            "XamlExplorerHostIslandWindow",
            "",
            false,
            false,
            (200, 180, 1720, 900),
            mon
        ));

        // Non-shell process must NEVER be hidden
        assert!(!is_candidate_native_osd_window(
            "chrome.exe",
            "NativeHWNDHost",
            "",
            true,
            false,
            (56, 56, 220, 196),
            mon
        ));
    }
}
