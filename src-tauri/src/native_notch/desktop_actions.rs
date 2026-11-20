use std::os::windows::process::CommandExt;
use std::path::Path;
use std::process::Command;

use windows::core::{w, HSTRING, PWSTR};
use windows::Win32::Foundation::GlobalFree;
use windows::Win32::System::Com::{
    CoCreateInstance, CoInitializeEx, CoTaskMemFree, CoUninitialize, CLSCTX_INPROC_SERVER,
    COINIT_APARTMENTTHREADED,
};
use windows::Win32::System::DataExchange::{
    CloseClipboard, EmptyClipboard, OpenClipboard, SetClipboardData,
};
use windows::Win32::System::Memory::{GlobalAlloc, GlobalLock, GlobalUnlock, GMEM_MOVEABLE};
use windows::Win32::System::Power::{GetSystemPowerStatus, SYSTEM_POWER_STATUS};
use windows::Win32::UI::Shell::{
    FileOpenDialog, IFileOpenDialog, ShellExecuteW, FOS_ALLOWMULTISELECT, FOS_FILEMUSTEXIST,
    SIGDN_FILESYSPATH,
};
use windows::Win32::UI::WindowsAndMessaging::SW_SHOWNORMAL;

const CF_UNICODETEXT: u32 = 13;

pub fn copy_text_to_clipboard(text: &str) -> bool {
    let wide: Vec<u16> = text.encode_utf16().chain(std::iter::once(0)).collect();
    let byte_len = wide.len() * 2;
    unsafe {
        if OpenClipboard(None).is_err() {
            return false;
        }
        let _ = EmptyClipboard();
        let Ok(hmem) = GlobalAlloc(GMEM_MOVEABLE, byte_len) else {
            let _ = CloseClipboard();
            return false;
        };
        let ptr = GlobalLock(hmem) as *mut u16;
        if ptr.is_null() {
            let _ = GlobalFree(hmem);
            let _ = CloseClipboard();
            return false;
        }
        std::ptr::copy_nonoverlapping(wide.as_ptr(), ptr, wide.len());
        let _ = GlobalUnlock(hmem);
        let ok = SetClipboardData(CF_UNICODETEXT, windows::Win32::Foundation::HANDLE(hmem.0)).is_ok();
        if !ok {
            let _ = GlobalFree(hmem);
        }
        let _ = CloseClipboard();
        ok
    }
}

pub fn open_or_reveal_file(path: &str) {
    let clean = path.trim().trim_matches('"').replace('/', "\\");
    if clean.is_empty() {
        return;
    }
    let p = Path::new(&clean);
    if p.exists() {
        let h_path = HSTRING::from(clean.as_str());
        unsafe {
            let _ = ShellExecuteW(None, w!("open"), &h_path, None, None, SW_SHOWNORMAL);
        }
    }
}

pub fn pick_files_sync() -> Vec<String> {
    unsafe {
        let com_ok = CoInitializeEx(None, COINIT_APARTMENTTHREADED).is_ok();
        let res = (|| -> windows::core::Result<Vec<String>> {
            let dlg: IFileOpenDialog = CoCreateInstance(&FileOpenDialog, None, CLSCTX_INPROC_SERVER)?;
            let mut opts = dlg.GetOptions()?;
            opts |= FOS_FILEMUSTEXIST | FOS_ALLOWMULTISELECT;
            dlg.SetOptions(opts)?;
            dlg.Show(None)?;
            let items = dlg.GetResults()?;
            let count = items.GetCount()?;
            let mut out = Vec::with_capacity(count as usize);
            for i in 0..count {
                let item = items.GetItemAt(i)?;
                let name: PWSTR = item.GetDisplayName(SIGDN_FILESYSPATH)?;
                if let Ok(s) = name.to_string() {
                    out.push(s);
                }
                CoTaskMemFree(Some(name.as_ptr() as *const _));
            }
            Ok(out)
        })();
        if com_ok {
            CoUninitialize();
        }
        res.unwrap_or_default()
    }
}

pub fn run_power_action(action: &str) {
    match action {
        "lock" => { let _ = Command::new("rundll32.exe").creation_flags(0x08000000).args(["user32.dll,LockWorkStation"]).spawn(); }
        "sleep" => { let _ = Command::new("rundll32.exe").creation_flags(0x08000000).args(["powrprof.dll,SetSuspendState", "0,1,0"]).spawn(); }
        "restart" => { let _ = Command::new("shutdown").creation_flags(0x08000000).args(["/r", "/t", "0"]).spawn(); }
        "shutdown" => { let _ = Command::new("shutdown").creation_flags(0x08000000).args(["/s", "/t", "0"]).spawn(); }
        "screenshot" => { let _ = Command::new("cmd.exe").creation_flags(0x08000000).args(["/c", "start", "ms-screenclip:"]).spawn(); }
        "wifi" => { crate::system_quick_state::open_windows_uri("ms-settings:network-wifi"); }
        "bluetooth" => { crate::system_quick_state::open_windows_uri("ms-settings:bluetooth"); }
        "hotspot" => { crate::system_quick_state::open_windows_uri("ms-settings:network-mobilehotspot"); }
        "focus" => { crate::system_quick_state::open_windows_uri("ms-settings:quiethours"); }
        "win_settings" => { crate::system_quick_state::open_windows_uri("ms-settings:"); }
        _ => {}
    }
}

pub fn get_battery_status() -> Option<(bool, u8)> {
    let mut ps = SYSTEM_POWER_STATUS::default();
    if unsafe { GetSystemPowerStatus(&mut ps).is_ok() } {
        if (ps.BatteryFlag & 128 != 0) || ps.BatteryLifePercent > 100 {
            return None;
        }
        return Some((ps.ACLineStatus == 1, ps.BatteryLifePercent));
    }
    None
}

pub fn get_privacy_status() -> (bool, bool) {
    let procs = crate::privacy::get_running_process_entries();
    let (cam, _, _) = crate::privacy::check_cam_active_with_procs(&procs);
    let (mic, _, _) = crate::privacy::check_mic_active_with_procs(&procs, true, false);
    (cam, mic)
}

pub fn is_foreground_fullscreen(own: windows::Win32::Foundation::HWND) -> bool {
    use windows::Win32::Foundation::RECT;
    use windows::Win32::Graphics::Gdi::{GetMonitorInfoW, MonitorFromWindow, MONITORINFO, MONITOR_DEFAULTTONEAREST};
    use windows::Win32::UI::WindowsAndMessaging::{GetClassNameW, GetDesktopWindow, GetForegroundWindow, GetShellWindow, GetWindowRect};
    unsafe {
        let fg = GetForegroundWindow();
        if fg.0.is_null() || fg == own || fg == GetDesktopWindow() || fg == GetShellWindow() { return false; }
        let mut cls = [0u16; 64];
        let n = GetClassNameW(fg, &mut cls);
        if n > 0 && matches!(String::from_utf16_lossy(&cls[..n as usize]).as_str(), "Progman" | "WorkerW" | "Shell_TrayWnd") {
            return false;
        }
        let mut rc = RECT::default();
        if GetWindowRect(fg, &mut rc).is_ok() {
            let mut mi = MONITORINFO { cbSize: std::mem::size_of::<MONITORINFO>() as u32, ..Default::default() };
            if GetMonitorInfoW(MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST), &mut mi).as_bool() {
                let mr = mi.rcMonitor;
                return rc.left <= mr.left && rc.top <= mr.top && rc.right >= mr.right && rc.bottom >= mr.bottom;
            }
        }
        false
    }
}
