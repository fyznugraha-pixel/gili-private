use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Condvar, Mutex, OnceLock};
use std::time::{Duration, SystemTime, UNIX_EPOCH};

#[cfg(windows)]
use windows::core::{w, PWSTR};
#[cfg(windows)]
use windows::Win32::Foundation::{CloseHandle, BOOL, HWND, LPARAM, RECT};
#[cfg(windows)]
use windows::Win32::Graphics::Gdi::{
    GetMonitorInfoW, MonitorFromWindow, MONITORINFO, MONITOR_DEFAULTTONEAREST,
};
#[cfg(windows)]
use windows::Win32::System::Threading::{
    OpenProcess, QueryFullProcessImageNameW, PROCESS_NAME_WIN32, PROCESS_QUERY_LIMITED_INFORMATION,
};
#[cfg(windows)]
use windows::Win32::UI::WindowsAndMessaging::{
    EnumWindows, FindWindowExW, GetClassNameW, GetForegroundWindow, GetWindowRect, GetWindowTextW,
    GetWindowThreadProcessId, IsWindow, IsWindowVisible, ShowWindow, SW_HIDE, SW_SHOWNOACTIVATE,
};

static HIDE_NATIVE_OSD: AtomicBool = AtomicBool::new(false);
static BURST_UNTIL_MS: AtomicU64 = AtomicU64::new(0);
static WORKER_STARTED: AtomicBool = AtomicBool::new(false);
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

/// Pure classifier for Windows 10 (`NativeHWNDHost` + `DirectUIHWND`) and
/// Windows 11 (`XamlExplorerHostIslandWindow` bottom-center compact overlay) OSD windows.
/// Rejects foreground windows, full-size switchers (Alt+Tab/Task View), and non-shell processes.
pub(crate) fn is_candidate_native_osd_window(
    process_name_lower: &str,
    class_name: &str,
    window_title: &str,
    has_directui_child: bool,
    is_foreground: bool,
    win_rect: (i32, i32, i32, i32),
    mon_rect: (i32, i32, i32, i32),
) -> bool {
    let is_shell_owner =
        process_name_lower == "explorer.exe" || process_name_lower == "shellexperiencehost.exe";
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

    // Windows 11 compact bottom-center hardware flyout (never hide foreground Alt+Tab / Snap / Task View)
    if class_name == "XamlExplorerHostIslandWindow" && window_title.is_empty() && !is_foreground {
        let mon_h = mon_rect.3 - mon_rect.1;
        let mon_w = mon_rect.2 - mon_rect.0;
        if mon_h <= 0 || mon_w <= 0 {
            return false;
        }
        let compact_size = (80..=560).contains(&width) && (24..=200).contains(&height);
        let in_lower_half = win_rect.1 >= mon_rect.1 + (mon_h / 2);
        let win_center_x = (win_rect.0 + win_rect.2) / 2;
        let mon_center_x = (mon_rect.0 + mon_rect.2) / 2;
        let horizontally_centered = (win_center_x - mon_center_x).abs() <= (mon_w / 4);
        return compact_size && in_lower_half && horizontally_centered;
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
unsafe extern "system" fn enum_osd_windows_proc(hwnd: HWND, lparam: LPARAM) -> BOOL {
    if !IsWindowVisible(hwnd).as_bool() {
        return BOOL(1);
    }

    let class_name = get_window_class_name(hwnd);
    if class_name != "NativeHWNDHost" && class_name != "XamlExplorerHostIslandWindow" {
        return BOOL(1);
    }

    let Some(proc_name) = get_process_basename_lower(hwnd) else {
        return BOOL(1);
    };
    let title = get_window_title_string(hwnd);
    let has_directui = if class_name == "NativeHWNDHost" {
        FindWindowExW(hwnd, None, w!("DirectUIHWND"), None)
            .map(|child| !child.0.is_null())
            .unwrap_or(false)
    } else {
        false
    };

    let fg_raw = lparam.0;
    let is_fg = hwnd.0 as isize == fg_raw;

    let mut rect = RECT::default();
    if GetWindowRect(hwnd, &mut rect).is_err() {
        return BOOL(1);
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
        let _ = ShowWindow(hwnd, SW_HIDE);
        record_hidden_hwnd(hwnd.0 as isize);
    }

    BOOL(1)
}

#[cfg(windows)]
fn sweep_and_hide_native_osd() {
    if !HIDE_NATIVE_OSD.load(Ordering::Acquire) {
        return;
    }
    unsafe {
        let fg = GetForegroundWindow();
        let _ = EnumWindows(Some(enum_osd_windows_proc), LPARAM(fg.0 as isize));
    }
}

#[cfg(not(windows))]
fn sweep_and_hide_native_osd() {}

fn ensure_worker_started() {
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
                    std::thread::sleep(Duration::from_millis(20));
                }
            }
        })
        .ok();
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
    HIDE_NATIVE_OSD.store(false, Ordering::Release);
    BURST_UNTIL_MS.store(0, Ordering::Release);

    #[cfg(windows)]
    {
        let hwnds: Vec<isize> = {
            let mut list = HIDDEN_OSD_HWNDS.lock().unwrap_or_else(|e| e.into_inner());
            std::mem::take(&mut *list)
        };
        for raw in hwnds {
            if raw == 0 {
                continue;
            }
            let hwnd = HWND(raw as *mut _);
            unsafe {
                if IsWindow(hwnd).as_bool() {
                    let _ = ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                }
            }
        }
    }
}

#[tauri::command]
pub fn set_native_osd_hidden(hidden: bool) -> bool {
    HIDE_NATIVE_OSD.store(hidden, Ordering::Release);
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

        // Alt+Tab / Task View (foreground or large) must NEVER be hidden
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
