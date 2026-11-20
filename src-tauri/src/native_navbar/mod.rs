pub mod apps;
pub mod config;
pub mod host;
pub mod layout;
pub mod multi_monitor;
pub mod renderer;

use std::sync::atomic::{AtomicBool, AtomicIsize, Ordering};
use std::sync::{Mutex, OnceLock};

use windows::Win32::Foundation::{HWND, LPARAM, WPARAM};
use windows::Win32::UI::WindowsAndMessaging::{PostMessageW, WM_CLOSE};

pub use config::NavbarConfigData;

static STARTED: AtomicBool = AtomicBool::new(false);
static HOST_HWND: AtomicIsize = AtomicIsize::new(0);
static APP_HANDLE: OnceLock<Mutex<Option<tauri::AppHandle>>> = OnceLock::new();
static NAVBAR_CONFIG: OnceLock<Mutex<NavbarConfigData>> = OnceLock::new();
static BATTERY_CACHE: OnceLock<Mutex<Option<(bool, u8)>>> = OnceLock::new();

fn config_lock() -> &'static Mutex<NavbarConfigData> {
    NAVBAR_CONFIG.get_or_init(|| Mutex::new(config::load_or_init_config()))
}

pub fn set_app_handle(app: &tauri::AppHandle) {
    let lock = APP_HANDLE.get_or_init(|| Mutex::new(None));
    *lock.lock().unwrap_or_else(|e| e.into_inner()) = Some(app.clone());
}

pub(crate) fn set_host_hwnd(raw: isize) { HOST_HWND.store(raw, Ordering::SeqCst); }
pub(crate) fn get_host_hwnd() -> isize { HOST_HWND.load(Ordering::SeqCst) }

pub(crate) fn update_cached_battery(bat: Option<(bool, u8)>) {
    *BATTERY_CACHE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()) = bat;
}

pub(crate) fn cached_battery() -> Option<(bool, u8)> {
    *BATTERY_CACHE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner())
}

fn sync_config_side_effects(cfg: &NavbarConfigData) {
    crate::taskbar_manager::set_windows_taskbar_hidden(cfg.enabled && cfg.hide_windows_taskbar);
    crate::taskbar_safety::set_taskbar_window_switches(crate::taskbar_safety::TaskbarWindowSwitches {
        use_gili_start: cfg.enabled && cfg.use_gili_start,
        use_gili_search: cfg.enabled && cfg.use_gili_search,
        use_gili_quick_settings: cfg.enabled && cfg.use_gili_quick_settings,
        use_gili_volume_output: cfg.enabled && cfg.use_gili_volume_output,
        use_gili_notif_cal: cfg.enabled && cfg.use_gili_notifications_calendar,
        use_gili_tray: cfg.enabled && cfg.use_gili_tray,
    });
}

pub fn init_native_navbar(app: &tauri::AppHandle) {
    set_app_handle(app);
    let cfg = get_navbar_config();
    sync_config_side_effects(&cfg);
    if !STARTED.swap(true, Ordering::SeqCst) {
        crate::widget_state::subscribe_state_changed(notify_navbar_state_changed);
        std::thread::spawn(|| { let _ = apps::refresh_dock_apps_cache(); notify_navbar_state_changed(); });
        host::start_host_thread();
    } else {
        notify_navbar_state_changed();
    }
}

pub fn get_navbar_config() -> NavbarConfigData {
    config_lock().lock().unwrap_or_else(|e| e.into_inner()).clone()
}

pub fn update_navbar_config(f: impl FnOnce(&mut NavbarConfigData)) -> NavbarConfigData {
    let cfg = {
        let mut g = config_lock().lock().unwrap_or_else(|e| e.into_inner());
        f(&mut g);
        g.normalize();
        g.clone()
    };
    if !cfg!(test) {
        if let Some(path) = config::config_file_path() { let _ = config::save_config_to_path(&path, &cfg); }
    }
    sync_config_side_effects(&cfg);
    if cfg.enabled && !STARTED.load(Ordering::SeqCst) {
        if let Some(app) = APP_HANDLE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()).clone() {
            init_native_navbar(&app);
        }
    }
    notify_navbar_state_changed();
    cfg
}

pub fn apply_navbar_config_json(val: &serde_json::Value) -> NavbarConfigData {
    update_navbar_config(|cfg| cfg.apply_json(val))
}

pub fn is_native_navbar_enabled() -> bool {
    get_navbar_config().enabled
}

pub fn show_native_navbar(app: Option<&tauri::AppHandle>) {
    if let Some(a) = app { set_app_handle(a); }
    let cfg = update_navbar_config(|c| c.enabled = true);
    if !STARTED.swap(true, Ordering::SeqCst) {
        crate::widget_state::subscribe_state_changed(notify_navbar_state_changed);
        std::thread::spawn(|| { let _ = apps::refresh_dock_apps_cache(); notify_navbar_state_changed(); });
        host::start_host_thread();
    }
    sync_config_side_effects(&cfg);
    notify_navbar_state_changed();
}

pub fn hide_native_navbar() {
    let _ = update_navbar_config(|c| c.enabled = false);
    crate::native_flyout::close_native_flyout();
    notify_navbar_state_changed();
}

pub fn notify_navbar_state_changed() {
    host::post_sync(HOST_HWND.load(Ordering::SeqCst));
}

pub fn on_display_topology_changed() {
    notify_navbar_state_changed();
}

pub fn shutdown_native_navbar() {
    multi_monitor::shutdown_secondary_monitors();
    crate::taskbar_manager::set_windows_taskbar_hidden(false);
    let hwnd_raw = HOST_HWND.swap(0, Ordering::SeqCst);
    if hwnd_raw != 0 {
        unsafe { let _ = PostMessageW(HWND(hwnd_raw as *mut _), WM_CLOSE, WPARAM(0), LPARAM(0)); }
    }
}
