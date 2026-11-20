pub mod actions;
pub mod cache;
pub mod controls_panel;
pub mod host;
pub mod layout;
pub mod start_search;
pub mod tray_calendar;
pub mod ui;

use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU64, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::{SystemTime, UNIX_EPOCH};

use crate::widget_state::{init_widget_state, subscribe_state_changed};

static STARTED: AtomicBool = AtomicBool::new(false);
static FLYOUT_OPEN: AtomicBool = AtomicBool::new(false);
static HOST_HWND: AtomicIsize = AtomicIsize::new(0);
static OPENED_AT_MS: AtomicU64 = AtomicU64::new(0);

static APP_HANDLE: OnceLock<Mutex<Option<tauri::AppHandle>>> = OnceLock::new();
static CONTEXT: OnceLock<Mutex<FlyoutContext>> = OnceLock::new();

#[derive(Clone, Debug, Default)]
pub(crate) struct FlyoutContext {
    pub target: String,
    pub trigger_xywh: Option<(f64, f64, f64, f64)>,
    pub position: String,
    pub theme: Option<String>,
}

fn ctx_lock() -> &'static Mutex<FlyoutContext> {
    CONTEXT.get_or_init(|| Mutex::new(FlyoutContext {
        target: "start".to_string(),
        position: "bottom".to_string(),
        ..Default::default()
    }))
}

pub(crate) fn now_epoch_ms() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_millis() as u64)
        .unwrap_or(0)
}

pub fn set_app_handle(app: &tauri::AppHandle) {
    let lock = APP_HANDLE.get_or_init(|| Mutex::new(None));
    *lock.lock().unwrap_or_else(|e| e.into_inner()) = Some(app.clone());
}

pub(crate) fn get_app_handle() -> Option<tauri::AppHandle> {
    APP_HANDLE
        .get_or_init(|| Mutex::new(None))
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
}

pub(crate) fn set_host_hwnd(raw: isize) {
    HOST_HWND.store(raw, Ordering::SeqCst);
}

#[allow(dead_code)]
pub(crate) fn get_host_hwnd() -> isize {
    HOST_HWND.load(Ordering::SeqCst)
}

pub(crate) fn opened_at_ms() -> u64 {
    OPENED_AT_MS.load(Ordering::SeqCst)
}

pub(crate) fn active_flyout_context() -> FlyoutContext {
    ctx_lock().lock().unwrap_or_else(|e| e.into_inner()).clone()
}

fn ensure_started() {
    let _ = init_widget_state();
    if !STARTED.swap(true, Ordering::SeqCst) {
        subscribe_state_changed(notify_flyout_state_changed);
        host::start_host_thread();
    }
}

pub fn open_native_flyout(
    target: &str,
    trigger_xywh: Option<(f64, f64, f64, f64)>,
    position: Option<&str>,
    theme: Option<&str>,
) {
    ensure_started();
    let norm = layout::normalize_flyout_target(target);
    {
        let mut g = ctx_lock().lock().unwrap_or_else(|e| e.into_inner());
        g.target = norm.to_string();
        g.trigger_xywh = trigger_xywh;
        g.position = position.unwrap_or("bottom").to_ascii_lowercase();
        g.theme = theme.map(|t| t.to_string());
    }
    OPENED_AT_MS.store(now_epoch_ms(), Ordering::SeqCst);
    FLYOUT_OPEN.store(true, Ordering::SeqCst);
    cache::request_refresh_for_target(norm);
    notify_flyout_state_changed();
}

pub fn toggle_native_flyout(
    target: &str,
    trigger_xywh: Option<(f64, f64, f64, f64)>,
    position: Option<&str>,
    theme: Option<&str>,
) {
    let norm = layout::normalize_flyout_target(target);
    if is_native_flyout_open() && current_flyout_target() == norm {
        close_native_flyout();
        return;
    }
    open_native_flyout(norm, trigger_xywh, position, theme);
}

pub(crate) fn switch_target_internal(target: &str) {
    let norm = layout::normalize_flyout_target(target);
    {
        let mut g = ctx_lock().lock().unwrap_or_else(|e| e.into_inner());
        g.target = norm.to_string();
    }
    OPENED_AT_MS.store(now_epoch_ms(), Ordering::SeqCst);
    cache::request_refresh_for_target(norm);
    notify_flyout_state_changed();
}

pub fn close_native_flyout() {
    if !FLYOUT_OPEN.swap(false, Ordering::SeqCst) {
        return;
    }
    notify_flyout_state_changed();
}

pub fn is_native_flyout_open() -> bool {
    FLYOUT_OPEN.load(Ordering::SeqCst)
}

pub fn current_flyout_target() -> String {
    if !is_native_flyout_open() {
        return String::new();
    }
    ctx_lock().lock().unwrap_or_else(|e| e.into_inner()).target.clone()
}

pub fn notify_flyout_state_changed() {
    host::post_sync(HOST_HWND.load(Ordering::SeqCst));
}

pub fn shutdown_native_flyout() {
    FLYOUT_OPEN.store(false, Ordering::SeqCst);
    let hwnd_raw = HOST_HWND.swap(0, Ordering::SeqCst);
    if hwnd_raw != 0 {
        unsafe {
            let _ = windows::Win32::UI::WindowsAndMessaging::PostMessageW(
                windows::Win32::Foundation::HWND(hwnd_raw as *mut _),
                windows::Win32::UI::WindowsAndMessaging::WM_CLOSE,
                windows::Win32::Foundation::WPARAM(0),
                windows::Win32::Foundation::LPARAM(0),
            );
        }
    }
}
