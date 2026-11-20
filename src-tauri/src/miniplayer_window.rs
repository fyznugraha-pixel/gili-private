use std::sync::{Arc, Mutex, OnceLock};
use tauri::{AppHandle, Emitter, Listener};

static IS_MINIPLAYER_OPEN: OnceLock<Arc<Mutex<bool>>> = OnceLock::new();
static WAS_OPEN_BEFORE_FULLSCREEN: OnceLock<Arc<Mutex<bool>>> = OnceLock::new();
static CURRENT_MODE: OnceLock<Arc<Mutex<String>>> = OnceLock::new();
static WAS_RETURNED_TO_NOTCH: OnceLock<Arc<Mutex<bool>>> = OnceLock::new();
static TRACKER_STARTED: OnceLock<bool> = OnceLock::new();

fn get_open_state() -> &'static Arc<Mutex<bool>> {
    IS_MINIPLAYER_OPEN.get_or_init(|| Arc::new(Mutex::new(false)))
}

fn get_fs_state() -> &'static Arc<Mutex<bool>> {
    WAS_OPEN_BEFORE_FULLSCREEN.get_or_init(|| Arc::new(Mutex::new(false)))
}

fn get_mode() -> &'static Arc<Mutex<String>> {
    CURRENT_MODE.get_or_init(|| Arc::new(Mutex::new("bar".into())))
}

static FOLLOW_SYSTEM_TEXT_SCALE: OnceLock<Arc<Mutex<bool>>> = OnceLock::new();

pub fn get_follow_system_text_scale() -> bool {
    *FOLLOW_SYSTEM_TEXT_SCALE
        .get_or_init(|| Arc::new(Mutex::new(true)))
        .lock()
        .unwrap()
}

pub fn get_effective_miniplayer_scale() -> f64 {
    if !get_follow_system_text_scale() {
        return 1.0;
    }
    crate::get_system_text_scale().clamp(1.0, 1.5)
}

fn get_returned_to_notch_state() -> &'static Arc<Mutex<bool>> {
    WAS_RETURNED_TO_NOTCH.get_or_init(|| Arc::new(Mutex::new(false)))
}

#[cfg(windows)]
fn get_hdc_dpi_scale(device: Option<&[u16]>) -> Option<f64> {
    use windows::core::PCWSTR;
    use windows::Win32::Graphics::Gdi::{CreateDCW, DeleteDC, GetDeviceCaps, LOGPIXELSX};
    let hdc = unsafe {
        match device {
            Some(sz) => CreateDCW(
                PCWSTR::from_raw(sz.as_ptr()),
                PCWSTR::null(),
                PCWSTR::null(),
                None,
            ),
            None => CreateDCW(windows::core::w!("DISPLAY"), None, None, None),
        }
    };
    if hdc.is_invalid() {
        return None;
    }
    let dpi = unsafe { GetDeviceCaps(hdc, LOGPIXELSX) } as f64;
    let _ = unsafe { DeleteDC(hdc) };
    if dpi > 0.0 {
        Some(dpi / 96.0)
    } else {
        None
    }
}

pub fn get_bottom_right_position(_mode: &str) -> (f64, f64) {
    #[cfg(windows)]
    {
        use windows::Win32::Foundation::POINT;
        use windows::Win32::Graphics::Gdi::{
            GetMonitorInfoW, MonitorFromPoint, MONITORINFOEXW, MONITOR_DEFAULTTOPRIMARY,
        };
        let pt = POINT { x: 0, y: 0 };
        let monitor = unsafe { MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY) };
        let mut mi = MONITORINFOEXW::default();
        mi.monitorInfo.cbSize = std::mem::size_of::<MONITORINFOEXW>() as u32;
        if unsafe { GetMonitorInfoW(monitor, &mut mi.monitorInfo as *mut _ as *mut _).as_bool() } {
            let sf = get_hdc_dpi_scale(Some(&mi.szDevice)).unwrap_or(1.0);
            let rc = mi.monitorInfo.rcWork;
            let log_right = rc.right as f64 / sf;
            let log_bottom = rc.bottom as f64 / sf;
            let text_scale = get_effective_miniplayer_scale();
            let (w, h) = (440.0 * text_scale, 340.0 * text_scale);
            let margin = 16.0;
            return (log_right - w - margin, log_bottom - h - margin);
        }
    }
    (800.0, 500.0)
}

pub fn reset_miniplayer_position_to_bottom_right(app: &AppHandle) {
    *get_returned_to_notch_state().lock().unwrap_or_else(|e| e.into_inner()) = true;
    crate::native_miniplayer::set_app_handle(app);
    crate::native_miniplayer::notify_miniplayer_state_changed();
}

pub fn ensure_miniplayer_tracker(app: &AppHandle) {
    if TRACKER_STARTED.get().is_some() {
        return;
    }
    let _ = TRACKER_STARTED.set(true);

    let app_handle_return = app.clone();
    let _ = app.listen("miniplayer:return-to-notch", move |_| {
        reset_miniplayer_position_to_bottom_right(&app_handle_return);
    });
}

pub fn show_or_create_miniplayer(app: &AppHandle) -> Result<bool, String> {
    ensure_miniplayer_tracker(app);
    crate::native_miniplayer::set_app_handle(app);
    let next = crate::native_miniplayer::toggle_native_miniplayer();
    *get_open_state().lock().unwrap_or_else(|e| e.into_inner()) = next;
    *get_returned_to_notch_state().lock().unwrap_or_else(|e| e.into_inner()) = !next;
    let _ = app.emit("miniplayer:visibility-changed", next);
    Ok(next)
}

pub fn close_miniplayer_window(app: &AppHandle) -> Result<(), String> {
    crate::native_miniplayer::set_app_handle(app);
    crate::native_miniplayer::hide_native_miniplayer();
    *get_open_state().lock().unwrap_or_else(|e| e.into_inner()) = false;
    *get_returned_to_notch_state().lock().unwrap_or_else(|e| e.into_inner()) = true;
    let _ = app.emit("miniplayer:visibility-changed", false);
    Ok(())
}

pub fn check_fullscreen_and_autohide(app: &AppHandle) {
    #[cfg(windows)]
    {
        use windows::Win32::UI::Shell::{
            SHQueryUserNotificationState, QUNS_RUNNING_D3D_FULL_SCREEN,
        };
        let is_fullscreen = unsafe {
            if let Ok(state) = SHQueryUserNotificationState() {
                state == QUNS_RUNNING_D3D_FULL_SCREEN
            } else {
                false
            }
        };

        let open_arc = get_open_state();
        let fs_arc = get_fs_state();
        let mut is_open = open_arc.lock().unwrap_or_else(|e| e.into_inner());
        let mut was_open_fs = fs_arc.lock().unwrap_or_else(|e| e.into_inner());
        let native_open = crate::native_miniplayer::is_native_miniplayer_open();

        if is_fullscreen {
            if *is_open || native_open {
                *was_open_fs = true;
                *is_open = false;
                crate::native_miniplayer::hide_native_miniplayer();
                let _ = app.emit("miniplayer:visibility-changed", false);
            }
        } else if *was_open_fs {
            *was_open_fs = false;
            *is_open = true;
            crate::native_miniplayer::set_app_handle(app);
            crate::native_miniplayer::show_native_miniplayer();
            let _ = app.emit("miniplayer:visibility-changed", true);
        } else if native_open {
            crate::native_miniplayer::notify_miniplayer_state_changed();
        }
    }
}

fn compute_min_top(work_top: i32, window_h: i32) -> i32 {
    let is_bar = get_mode().lock().map(|m| *m == "bar").unwrap_or(false);
    let top_empty_offset = if is_bar { (window_h * 210) / 340 } else { 0 };
    work_top - top_empty_offset
}

pub fn clamp_and_snap_rect(
    work_left: i32,
    work_top: i32,
    work_right: i32,
    work_bottom: i32,
    mut x: i32,
    mut y: i32,
    w: i32,
    h: i32,
) -> (i32, i32) {
    const MARGIN: i32 = 12;
    const ATTRACTION: i32 = 24;

    // Left edge snapping
    let snap_left = work_left + MARGIN;
    if (x - snap_left).abs() <= ATTRACTION {
        x = snap_left;
    }

    // Right edge snapping
    let snap_right = work_right - MARGIN - w;
    if (x - snap_right).abs() <= ATTRACTION {
        x = snap_right;
    }

    // Top edge snapping (allow Bar Mode's visible top at +210/340 of window height to reach top of monitor)
    let min_top = compute_min_top(work_top, h);
    let snap_top = min_top + MARGIN;
    if (y - snap_top).abs() <= ATTRACTION {
        y = snap_top;
    }

    // Bottom edge snapping
    let snap_bottom = work_bottom - MARGIN - h;
    if (y - snap_bottom).abs() <= ATTRACTION {
        y = snap_bottom;
    }

    // Strict clamping within work area
    let clamped_x = x.clamp(work_left, (work_right - w).max(work_left));
    let clamped_y = y.clamp(min_top, (work_bottom - h).max(min_top));

    (clamped_x, clamped_y)
}

// --- Tauri Commands ---

#[tauri::command]
pub fn toggle_miniplayer(app: AppHandle) -> Result<bool, String> {
    show_or_create_miniplayer(&app)
}

#[tauri::command]
pub fn close_miniplayer(app: AppHandle) -> Result<(), String> {
    close_miniplayer_window(&app)
}

#[tauri::command]
pub fn reset_miniplayer_position(app: AppHandle) -> Result<(), String> {
    reset_miniplayer_position_to_bottom_right(&app);
    Ok(())
}

#[tauri::command]
pub fn is_miniplayer_open() -> bool {
    crate::native_miniplayer::is_native_miniplayer_open()
}

#[tauri::command]
pub fn snap_miniplayer_position(
    _app: AppHandle,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
) -> (i32, i32) {
    #[cfg(windows)]
    {
        use windows::Win32::Foundation::POINT;
        use windows::Win32::Graphics::Gdi::{
            GetMonitorInfoW, MonitorFromPoint, MONITORINFO, MONITOR_DEFAULTTONEAREST,
        };

        let pt = POINT {
            x: x + width / 2,
            y: y + height / 2,
        };
        let monitor = unsafe { MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST) };
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };

        if unsafe { GetMonitorInfoW(monitor, &mut mi).as_bool() } {
            let rc = mi.rcWork;
            return clamp_and_snap_rect(rc.left, rc.top, rc.right, rc.bottom, x, y, width, height);
        }
    }

    (x, y)
}

#[tauri::command]
pub async fn set_miniplayer_mode(app: AppHandle, mode: String) -> Result<(), String> {
    *get_mode().lock().unwrap_or_else(|e| e.into_inner()) = mode.clone();
    crate::native_miniplayer::set_app_handle(&app);
    crate::native_miniplayer::notify_miniplayer_state_changed();
    let _ = app.emit("miniplayer:mode-changed", mode);
    Ok(())
}

#[tauri::command]
pub fn resize_miniplayer(app: AppHandle, _width: f64, _height: f64) -> Result<(), String> {
    crate::native_miniplayer::set_app_handle(&app);
    crate::native_miniplayer::notify_miniplayer_state_changed();
    Ok(())
}

#[tauri::command]
pub fn set_miniplayer_always_on_top(app: AppHandle, _always_on_top: bool) -> Result<(), String> {
    crate::native_miniplayer::set_app_handle(&app);
    crate::native_miniplayer::notify_miniplayer_state_changed();
    Ok(())
}

#[tauri::command]
pub fn set_miniplayer_ignore_cursor(_app: AppHandle, _ignore: bool) -> Result<(), String> {
    Ok(())
}

#[tauri::command]
pub fn is_ctrl_down() -> bool {
    #[cfg(windows)]
    {
        use windows::Win32::UI::Input::KeyboardAndMouse::{GetAsyncKeyState, VK_CONTROL};
        unsafe { (GetAsyncKeyState(VK_CONTROL.0 as i32) as u16 & 0x8000) != 0 }
    }
    #[cfg(not(windows))]
    {
        false
    }
}

#[tauri::command]
pub fn is_lbutton_down() -> bool {
    #[cfg(windows)]
    {
        use windows::Win32::UI::Input::KeyboardAndMouse::{GetAsyncKeyState, VK_LBUTTON};
        unsafe { (GetAsyncKeyState(VK_LBUTTON.0 as i32) as u16 & 0x8000) != 0 }
    }
    #[cfg(not(windows))]
    {
        false
    }
}

#[derive(serde::Serialize)]
pub struct NotchProximity {
    pub is_near: bool,
    pub is_in_zone: bool,
}

#[tauri::command]
pub fn check_notch_proximity(
    _app: AppHandle,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
) -> NotchProximity {
    #[cfg(windows)]
    {
        use windows::Win32::Foundation::POINT;
        use windows::Win32::Graphics::Gdi::{
            GetMonitorInfoW, MonitorFromPoint, MONITORINFO, MONITOR_DEFAULTTONEAREST,
        };
        use windows::Win32::UI::WindowsAndMessaging::GetCursorPos;

        let mut cursor_pt = POINT { x: 0, y: 0 };
        let has_cursor = unsafe { GetCursorPos(&mut cursor_pt).is_ok() };

        let (win_x, win_y, win_w, _win_h, sf) = (x, y, width, height, 1.0);

        let ref_pt = if has_cursor {
            cursor_pt
        } else {
            POINT {
                x: win_x + win_w / 2,
                y: win_y.max(0),
            }
        };
        let monitor = unsafe { MonitorFromPoint(ref_pt, MONITOR_DEFAULTTONEAREST) };
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };

        if unsafe { GetMonitorInfoW(monitor, &mut mi).as_bool() } {
            let rc = mi.rcWork;
            let text_scale = get_effective_miniplayer_scale();
            let mon_center_x = rc.left + (rc.right - rc.left) / 2;
            let mini_center_x = win_x + win_w / 2;
            let is_bar = get_mode().lock().map(|m| *m == "bar").unwrap_or(false);
            let visible_top_offset = if is_bar {
                (210.0 * text_scale * sf).round() as i32
            } else {
                0
            };
            let mini_top_y = win_y + visible_top_offset;

            let dx_win_log = ((mini_center_x - mon_center_x).abs() as f64) / sf;
            let dy_win_log = ((mini_top_y - rc.top).abs() as f64) / sf;

            let (dx_cur_log, dy_cur_log) = if has_cursor {
                (
                    ((cursor_pt.x - mon_center_x).abs() as f64) / sf,
                    ((cursor_pt.y - rc.top).max(0) as f64) / sf,
                )
            } else {
                (9999.0, 9999.0)
            };

            // Target notch zone: within 220px horizontally from center and 120px from top (logical)
            let is_in_zone = (dx_win_log <= 220.0 * text_scale && dy_win_log <= 130.0 * text_scale)
                || (dx_cur_log <= 220.0 && dy_cur_log <= 115.0);
            // Near zone: radius around target notch zone
            let is_near = is_in_zone
                || (dx_win_log <= 300.0 * text_scale && dy_win_log <= 190.0 * text_scale)
                || (dx_cur_log <= 300.0 && dy_cur_log <= 175.0);

            return NotchProximity {
                is_near,
                is_in_zone,
            };
        }
    }

    NotchProximity {
        is_near: false,
        is_in_zone: false,
    }
}

#[tauri::command]
pub fn set_follow_system_text_scale(app: AppHandle, follow: bool) -> Result<(), String> {
    *FOLLOW_SYSTEM_TEXT_SCALE
        .get_or_init(|| Arc::new(Mutex::new(true)))
        .lock()
        .unwrap_or_else(|e| e.into_inner()) = follow;
    crate::native_miniplayer::set_app_handle(&app);
    crate::native_miniplayer::notify_miniplayer_state_changed();
    let raw_scale = if follow {
        crate::get_system_text_scale()
    } else {
        1.0
    };
    let _ = app.emit("system:text-scale-changed", raw_scale);
    Ok(())
}
