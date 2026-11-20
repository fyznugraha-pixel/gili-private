pub mod actions;
pub mod audio_sessions;
pub mod desktop_actions;
pub mod dnd;
pub mod expanded;
pub mod geometry;
pub mod hit_dispatch;
pub mod host;
pub mod interaction;
pub mod layout;
pub mod multi_monitor;
pub mod renderer;
pub mod slots;
pub mod text_input;

use std::sync::atomic::{AtomicBool, AtomicIsize, Ordering};
use std::sync::{Mutex, OnceLock};

use crate::system_monitor::SystemMetrics;
use crate::widget_state::os_ingest::ingest_os_notification;
use crate::widget_state::{get_widget_state_snapshot, init_widget_state, subscribe_state_changed};

static STARTED: AtomicBool = AtomicBool::new(false);
static EXPANDED: AtomicBool = AtomicBool::new(false);
static HOST_HWND: AtomicIsize = AtomicIsize::new(0);
static PRIVACY_CAM: AtomicBool = AtomicBool::new(false);
static PRIVACY_MIC: AtomicBool = AtomicBool::new(false);

static APP_HANDLE: OnceLock<Mutex<Option<tauri::AppHandle>>> = OnceLock::new();
static ACTIVE_TAB: OnceLock<Mutex<String>> = OnceLock::new();
static TARGET_MONITOR: OnceLock<Mutex<Option<String>>> = OnceLock::new();
static SYS_CACHE: OnceLock<Mutex<SystemMetrics>> = OnceLock::new();
static BATTERY_CACHE: OnceLock<Mutex<Option<(bool, u8)>>> = OnceLock::new();
static AUDIO_CACHE: OnceLock<Mutex<Vec<audio_sessions::NativeAudioSession>>> = OnceLock::new();

fn empty_sys_metrics() -> SystemMetrics {
    SystemMetrics {
        cpu_usage: 0.0, cpu_speed_ghz: 0.0, cpu_temp_c: 0, cpu_cores: Vec::new(),
        process_count: 0, top_process: String::new(), top_process_cpu: 0.0,
        gpu_usage: 0.0, gpu_temp_c: 0, gpu_vram_gb: 0.0,
        mem_used_gb: 0.0, mem_total_gb: 0.0, mem_usage: 0.0,
        wifi_down_mbps: 0.0, wifi_up_mbps: 0.0, wifi_usage: 0.0,
    }
}

pub fn set_app_handle(app: &tauri::AppHandle) {
    let lock = APP_HANDLE.get_or_init(|| Mutex::new(None));
    *lock.lock().unwrap_or_else(|e| e.into_inner()) = Some(app.clone());
}

pub(crate) fn get_app_handle() -> Option<tauri::AppHandle> {
    APP_HANDLE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()).clone()
}

pub(crate) fn set_host_hwnd(raw: isize) { HOST_HWND.store(raw, Ordering::SeqCst); }
pub(crate) fn get_host_hwnd() -> isize { HOST_HWND.load(Ordering::SeqCst) }

pub fn init_native_notch(app: Option<&tauri::AppHandle>) {
    if let Some(a) = app { set_app_handle(a); }
    let _ = init_widget_state();
    if !STARTED.swap(true, Ordering::SeqCst) {
        subscribe_state_changed(notify_native_notch_state_changed);
        host::start_host_thread();
        crate::native_services::start_native_services(notify_native_notch_state_changed);
    } else {
        notify_native_notch_state_changed();
    }
}

pub fn notify_native_notch_state_changed() {
    host::post_sync(HOST_HWND.load(Ordering::SeqCst));
}

pub fn sync_native_notch_state() {
    notify_native_notch_state_changed();
}

pub fn is_native_notch_expanded() -> bool {
    EXPANDED.load(Ordering::SeqCst)
}

pub fn get_active_tab() -> String {
    ACTIVE_TAB
        .get_or_init(|| Mutex::new("quick_control".to_string()))
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
}

pub fn set_native_notch_tab(tab: &str) {
    let tabs = get_widget_state_snapshot().tabs.enabled_tabs;
    let resolved = if tabs.iter().any(|t| t == tab) || tab == "notif_center" {
        tab.to_string()
    } else {
        tabs.into_iter().next().unwrap_or_else(|| "quick_control".to_string())
    };
    *ACTIVE_TAB.get_or_init(|| Mutex::new("quick_control".to_string())).lock().unwrap_or_else(|e| e.into_inner()) = resolved;
    notify_native_notch_state_changed();
}

pub fn expand_native_notch(tab: Option<&str>) {
    if let Some(t) = tab {
        set_native_notch_tab(t);
    }
    EXPANDED.store(true, Ordering::SeqCst);
    notify_native_notch_state_changed();
}

pub fn collapse_native_notch() {
    EXPANDED.store(false, Ordering::SeqCst);
    notify_native_notch_state_changed();
}

pub fn toggle_native_notch_expanded() {
    let next = !EXPANDED.load(Ordering::SeqCst);
    EXPANDED.store(next, Ordering::SeqCst);
    notify_native_notch_state_changed();
}

pub fn set_target_monitor_mode(monitor_id: Option<String>) {
    *TARGET_MONITOR.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()) = monitor_id;
    notify_native_notch_state_changed();
}

pub(crate) fn get_target_monitor() -> Option<String> {
    TARGET_MONITOR.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()).clone()
}

pub fn push_native_notch_notification(title: String, body: String, category: Option<String>, _duration_ms: Option<u64>) {
    ingest_os_notification(&title, &body, category.as_deref().unwrap_or("system"), "Gili");
    notify_native_notch_state_changed();
}

pub fn notify_media_changed() {
    notify_native_notch_state_changed();
}

pub fn on_display_topology_changed() {
    notify_native_notch_state_changed();
}

pub fn shutdown_native_notch() {
    multi_monitor::shutdown_secondary_monitors();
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

pub(crate) fn update_privacy_status(cam: bool, mic: bool) {
    PRIVACY_CAM.store(cam, Ordering::Relaxed);
    PRIVACY_MIC.store(mic, Ordering::Relaxed);
}

pub fn cached_privacy_status() -> (bool, bool) {
    (PRIVACY_CAM.load(Ordering::Relaxed), PRIVACY_MIC.load(Ordering::Relaxed))
}

pub(crate) fn update_cached_sys(sys: SystemMetrics) {
    *SYS_CACHE.get_or_init(|| Mutex::new(empty_sys_metrics())).lock().unwrap_or_else(|e| e.into_inner()) = sys;
}

pub(crate) fn cached_sys() -> SystemMetrics {
    SYS_CACHE.get_or_init(|| Mutex::new(empty_sys_metrics())).lock().unwrap_or_else(|e| e.into_inner()).clone()
}

pub(crate) fn update_cached_battery(bat: Option<(bool, u8)>) {
    *BATTERY_CACHE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()) = bat;
}

pub(crate) fn cached_battery() -> Option<(bool, u8)> {
    *BATTERY_CACHE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner())
}

pub(crate) fn update_cached_audio_sessions(list: Vec<audio_sessions::NativeAudioSession>) {
    *AUDIO_CACHE.get_or_init(|| Mutex::new(Vec::new())).lock().unwrap_or_else(|e| e.into_inner()) = list;
}

pub(crate) fn cached_audio_sessions() -> Vec<audio_sessions::NativeAudioSession> {
    AUDIO_CACHE.get_or_init(|| Mutex::new(Vec::new())).lock().unwrap_or_else(|e| e.into_inner()).clone()
}
