use std::time::{Duration, Instant};

#[cfg(target_os = "windows")]
use windows::Win32::Foundation::{CloseHandle, BOOL, HWND, LPARAM};
#[cfg(target_os = "windows")]
use windows::Win32::System::Threading::{
    AttachThreadInput, GetCurrentThreadId, OpenProcess, QueryFullProcessImageNameW,
    PROCESS_NAME_WIN32, PROCESS_QUERY_LIMITED_INFORMATION,
};
#[cfg(target_os = "windows")]
use windows::Win32::UI::Input::KeyboardAndMouse::{
    SendInput, SetFocus, INPUT, INPUT_0, INPUT_KEYBOARD, KEYBDINPUT, KEYBD_EVENT_FLAGS,
    KEYEVENTF_KEYUP, KEYEVENTF_UNICODE, VIRTUAL_KEY, VK_A, VK_BACK, VK_CONTROL, VK_DOWN, VK_F,
    VK_K, VK_RETURN,
};
#[cfg(target_os = "windows")]
use windows::Win32::UI::WindowsAndMessaging::{
    BringWindowToTop, EnumWindows, GetClassNameW, GetForegroundWindow, GetWindowTextW,
    GetWindowThreadProcessId, IsIconic, IsWindowVisible, SetForegroundWindow, ShowWindow,
    SW_RESTORE, SW_SHOW,
};

use super::ChatAdapter;

#[cfg(target_os = "windows")]
pub fn find_adapter_window(adapter: &dyn ChatAdapter) -> Option<HWND> {
    struct SearchCtx {
        proc_patterns: Vec<String>,
        title_keywords: Vec<String>,
        found: Option<HWND>,
    }

    let mut ctx = SearchCtx {
        proc_patterns: adapter
            .process_patterns()
            .iter()
            .map(|s| s.to_lowercase())
            .collect(),
        title_keywords: adapter
            .window_title_keywords()
            .iter()
            .map(|s| s.to_lowercase())
            .collect(),
        found: None,
    };

    unsafe extern "system" fn enum_proc(hwnd: HWND, lparam: LPARAM) -> BOOL {
        let ctx = &mut *(lparam.0 as *mut SearchCtx);
        if !IsWindowVisible(hwnd).as_bool() {
            return BOOL(1);
        }

        let mut title_buf = [0u16; 512];
        let title_len = GetWindowTextW(hwnd, &mut title_buf);
        if title_len == 0 {
            return BOOL(1);
        }
        let title = String::from_utf16_lossy(&title_buf[..title_len as usize]).to_lowercase();

        let mut class_buf = [0u16; 256];
        let class_len = GetClassNameW(hwnd, &mut class_buf);
        let class_name = String::from_utf16_lossy(&class_buf[..class_len as usize]).to_lowercase();

        let mut pid = 0u32;
        GetWindowThreadProcessId(hwnd, Some(&mut pid));
        if pid == std::process::id() {
            return BOOL(1);
        }

        let mut exe_stem = String::new();
        if let Ok(hproc) = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, false, pid) {
            let mut path_buf = [0u16; 512];
            let mut size = path_buf.len() as u32;
            if QueryFullProcessImageNameW(
                hproc,
                PROCESS_NAME_WIN32,
                windows::core::PWSTR(path_buf.as_mut_ptr()),
                &mut size,
            )
            .is_ok()
            {
                let full_path = String::from_utf16_lossy(&path_buf[..size as usize]);
                exe_stem = full_path
                    .rsplit('\\')
                    .next()
                    .unwrap_or("")
                    .trim_end_matches(".exe")
                    .to_lowercase();
            }
            let _ = CloseHandle(hproc);
        }

        if matches!(
            exe_stem.as_str(),
            "chrome" | "msedge" | "brave" | "firefox" | "opera" | "vivaldi"
        ) {
            return BOOL(1);
        }

        if exe_stem == "applicationframehost" || class_name == "applicationframewindow" {
            if ctx.title_keywords.iter().any(|kw| title.contains(kw)) {
                ctx.found = Some(hwnd);
                return BOOL(0);
            }
            return BOOL(1);
        }

        let proc_matched = ctx
            .proc_patterns
            .iter()
            .any(|pat| !exe_stem.is_empty() && (exe_stem == *pat || exe_stem.contains(pat)));
        let title_matched = ctx.title_keywords.iter().any(|kw| title.contains(kw));

        if proc_matched && (title_matched || !title.is_empty()) {
            ctx.found = Some(hwnd);
            return BOOL(0);
        }

        BOOL(1)
    }

    unsafe {
        let _ = EnumWindows(Some(enum_proc), LPARAM(&mut ctx as *mut SearchCtx as isize));
    }

    ctx.found
}

#[cfg(target_os = "windows")]
fn bring_hwnd_to_foreground_checked(target_hwnd: HWND, deadline: Instant) -> bool {
    unsafe {
        if IsIconic(target_hwnd).as_bool() {
            let _ = ShowWindow(target_hwnd, SW_RESTORE);
        } else {
            let _ = ShowWindow(target_hwnd, SW_SHOW);
        }

        let fg_hwnd = GetForegroundWindow();
        let fg_tid = GetWindowThreadProcessId(fg_hwnd, None);
        let target_tid = GetWindowThreadProcessId(target_hwnd, None);
        let cur_tid = GetCurrentThreadId();

        let attached_fg =
            fg_tid != 0 && fg_tid != cur_tid && AttachThreadInput(cur_tid, fg_tid, true).as_bool();
        let attached_target = target_tid != 0
            && target_tid != cur_tid
            && AttachThreadInput(cur_tid, target_tid, true).as_bool();

        let _ = BringWindowToTop(target_hwnd);
        let _ = SetForegroundWindow(target_hwnd);
        let _ = SetFocus(target_hwnd);

        if attached_target {
            let _ = AttachThreadInput(cur_tid, target_tid, false);
        }
        if attached_fg {
            let _ = AttachThreadInput(cur_tid, fg_tid, false);
        }

        while Instant::now() < deadline {
            if is_target_or_child_foreground(target_hwnd) {
                return true;
            }
            std::thread::sleep(Duration::from_millis(35));
        }
        is_target_or_child_foreground(target_hwnd)
    }
}

#[cfg(target_os = "windows")]
unsafe fn is_target_or_child_foreground(target_hwnd: HWND) -> bool {
    let fg = GetForegroundWindow();
    if fg.0.is_null() {
        return false;
    }
    if fg == target_hwnd {
        return true;
    }
    let mut fg_pid = 0u32;
    let mut target_pid = 0u32;
    GetWindowThreadProcessId(fg, Some(&mut fg_pid));
    GetWindowThreadProcessId(target_hwnd, Some(&mut target_pid));
    if fg_pid != 0 && fg_pid == target_pid {
        return true;
    }
    false
}

#[cfg(target_os = "windows")]
unsafe fn send_key_chord(modifier: Option<VIRTUAL_KEY>, key: VIRTUAL_KEY) {
    let mut inputs: Vec<INPUT> = Vec::with_capacity(4);
    if let Some(m) = modifier {
        inputs.push(INPUT {
            r#type: INPUT_KEYBOARD,
            Anonymous: INPUT_0 {
                ki: KEYBDINPUT {
                    wVk: m,
                    wScan: 0,
                    dwFlags: KEYBD_EVENT_FLAGS(0),
                    time: 0,
                    dwExtraInfo: 0,
                },
            },
        });
    }
    inputs.push(INPUT {
        r#type: INPUT_KEYBOARD,
        Anonymous: INPUT_0 {
            ki: KEYBDINPUT {
                wVk: key,
                wScan: 0,
                dwFlags: KEYBD_EVENT_FLAGS(0),
                time: 0,
                dwExtraInfo: 0,
            },
        },
    });
    inputs.push(INPUT {
        r#type: INPUT_KEYBOARD,
        Anonymous: INPUT_0 {
            ki: KEYBDINPUT {
                wVk: key,
                wScan: 0,
                dwFlags: KEYEVENTF_KEYUP,
                time: 0,
                dwExtraInfo: 0,
            },
        },
    });
    if let Some(m) = modifier {
        inputs.push(INPUT {
            r#type: INPUT_KEYBOARD,
            Anonymous: INPUT_0 {
                ki: KEYBDINPUT {
                    wVk: m,
                    wScan: 0,
                    dwFlags: KEYEVENTF_KEYUP,
                    time: 0,
                    dwExtraInfo: 0,
                },
            },
        });
    }
    let _ = SendInput(&inputs, std::mem::size_of::<INPUT>() as i32);
}

#[cfg(target_os = "windows")]
unsafe fn send_unicode_string(text: &str) {
    let mut inputs: Vec<INPUT> = Vec::with_capacity(text.len() * 2);
    for unit in text.encode_utf16() {
        inputs.push(INPUT {
            r#type: INPUT_KEYBOARD,
            Anonymous: INPUT_0 {
                ki: KEYBDINPUT {
                    wVk: VIRTUAL_KEY(0),
                    wScan: unit,
                    dwFlags: KEYEVENTF_UNICODE,
                    time: 0,
                    dwExtraInfo: 0,
                },
            },
        });
        inputs.push(INPUT {
            r#type: INPUT_KEYBOARD,
            Anonymous: INPUT_0 {
                ki: KEYBDINPUT {
                    wVk: VIRTUAL_KEY(0),
                    wScan: unit,
                    dwFlags: KEYEVENTF_UNICODE | KEYEVENTF_KEYUP,
                    time: 0,
                    dwExtraInfo: 0,
                },
            },
        });
    }
    if !inputs.is_empty() {
        let _ = SendInput(&inputs, std::mem::size_of::<INPUT>() as i32);
    }
}

/// Strategy 3: In-App Search (Quick Switcher) with strict 3-second timeout
/// and foreground verification before every input step so keystrokes are NEVER sent to the wrong window.
#[cfg(target_os = "windows")]
pub fn try_in_app_search(
    adapter: &dyn ChatAdapter,
    aumid: &str,
    app_name: &str,
    query: &str,
    vk_key: u16,
    down_before_enter: bool,
) -> bool {
    let start = Instant::now();
    let deadline = start + Duration::from_secs(3);

    let mut target_hwnd = find_adapter_window(adapter);
    if target_hwnd.is_none() {
        let _ = crate::activate_notification_app(
            app_name.to_string(),
            if aumid.is_empty() {
                None
            } else {
                Some(aumid.to_string())
            },
        );
        while Instant::now() < deadline && target_hwnd.is_none() {
            std::thread::sleep(Duration::from_millis(80));
            target_hwnd = find_adapter_window(adapter);
        }
    }

    let Some(hwnd) = target_hwnd else {
        return false;
    };

    let fg_deadline = std::cmp::min(deadline, Instant::now() + Duration::from_millis(900));
    if !bring_hwnd_to_foreground_checked(hwnd, fg_deadline) {
        return false;
    }

    if Instant::now() >= deadline {
        return false;
    }

    unsafe {
        if !is_target_or_child_foreground(hwnd) {
            return false;
        }

        let shortcut_vk = match vk_key {
            0x46 => VK_F,
            0x4B => VK_K,
            other => VIRTUAL_KEY(other),
        };
        send_key_chord(Some(VK_CONTROL), shortcut_vk);

        std::thread::sleep(Duration::from_millis(180));
        if Instant::now() >= deadline || !is_target_or_child_foreground(hwnd) {
            return false;
        }

        send_key_chord(Some(VK_CONTROL), VK_A);
        send_key_chord(None, VK_BACK);
        std::thread::sleep(Duration::from_millis(40));

        if Instant::now() >= deadline || !is_target_or_child_foreground(hwnd) {
            return false;
        }

        send_unicode_string(query.trim());

        std::thread::sleep(Duration::from_millis(360));
        if Instant::now() >= deadline || !is_target_or_child_foreground(hwnd) {
            return false;
        }

        if down_before_enter {
            send_key_chord(None, VK_DOWN);
            std::thread::sleep(Duration::from_millis(90));
            if Instant::now() >= deadline || !is_target_or_child_foreground(hwnd) {
                return false;
            }
        }

        send_key_chord(None, VK_RETURN);
    }

    true
}

#[cfg(not(target_os = "windows"))]
pub fn try_in_app_search(
    _adapter: &dyn ChatAdapter,
    _aumid: &str,
    _app_name: &str,
    _query: &str,
    _vk_key: u16,
    _down_before_enter: bool,
) -> bool {
    false
}

/// Strategy 4: Open or activate the target application window.
pub fn execute_activate_app_fallback(app_name: &str, aumid: &str) -> bool {
    let aumid_opt = if aumid.trim().is_empty() {
        None
    } else {
        Some(aumid.trim().to_string())
    };
    crate::activate_notification_app(app_name.to_string(), aumid_opt)
}

