use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Mutex, OnceLock};

use crate::audio_endpoints::{list_audio_endpoints, AudioEndpointInfo};
use crate::connectivity::{get_bluetooth_status, get_wifi_status};
use crate::native_notch::actions::poll_quick_hardware_state;
use crate::native_notch::audio_sessions::{poll_audio_sessions, NativeAudioSession};
use crate::native_notch::desktop_actions::get_battery_status;
use crate::system_quick_state::get_quick_toggles_state;
use crate::tray_apps::{get_tray_background_apps, TrayBackgroundApp};
use crate::windows_dnd::get_windows_dnd;
use crate::windows_pinned_apps::{get_taskbar_pinned_apps, WindowsPinnedApp};
use crate::windows_start_search::{get_recent_files, get_start_menu_apps, RecentFileItem};

#[derive(Clone, Default)]
pub struct FlyoutDataSnapshot {
    pub pinned_apps: Vec<WindowsPinnedApp>,
    pub start_apps: Vec<WindowsPinnedApp>,
    pub recent_files: Vec<RecentFileItem>,
    pub wifi_on: bool,
    pub wifi_ssid: String,
    pub bt_on: bool,
    pub bt_name: String,
    pub airplane_on: bool,
    pub battery_saver: bool,
    pub night_light: bool,
    pub hotspot_on: bool,
    pub dnd_on: bool,
    pub volume: f32,
    pub muted: bool,
    pub brightness: u8,
    pub battery: Option<(bool, u8)>,
    pub endpoints: Vec<AudioEndpointInfo>,
    pub audio_sessions: Vec<NativeAudioSession>,
    pub tray_apps: Vec<TrayBackgroundApp>,
}

static DATA_CACHE: OnceLock<Mutex<FlyoutDataSnapshot>> = OnceLock::new();
static REFRESHING_START: AtomicBool = AtomicBool::new(false);
static REFRESHING_QS: AtomicBool = AtomicBool::new(false);
static REFRESHING_VOL: AtomicBool = AtomicBool::new(false);
static REFRESHING_TRAY: AtomicBool = AtomicBool::new(false);

fn cache_lock() -> &'static Mutex<FlyoutDataSnapshot> {
    DATA_CACHE.get_or_init(|| {
        Mutex::new(FlyoutDataSnapshot {
            volume: 0.5,
            brightness: 65,
            wifi_on: true,
            ..Default::default()
        })
    })
}

pub fn get_flyout_data() -> FlyoutDataSnapshot {
    cache_lock().lock().unwrap_or_else(|e| e.into_inner()).clone()
}

pub fn update_flyout_data(f: impl FnOnce(&mut FlyoutDataSnapshot)) {
    let mut g = cache_lock().lock().unwrap_or_else(|e| e.into_inner());
    f(&mut g);
}

fn read_wmi_brightness() -> Option<u8> {
    #[derive(serde::Deserialize)]
    #[allow(non_snake_case)]
    struct Row {
        CurrentBrightness: u8,
    }
    let con = wmi::WMIConnection::with_namespace_path("ROOT\\WMI").ok()?;
    let rows = con.raw_query::<Row>("SELECT CurrentBrightness FROM WmiMonitorBrightness").ok()?;
    rows.first().map(|r| r.CurrentBrightness.min(100))
}

pub fn request_refresh_for_target(target: &str) {
    match target {
        "start" | "search" => refresh_start_search(),
        "quicksettings" => refresh_quick_settings(),
        "volume" => refresh_volume(),
        "tray" => refresh_tray(),
        "notificationscalendar" => {
            let dnd = get_windows_dnd();
            update_flyout_data(|d| d.dnd_on = dnd);
        }
        _ => {}
    }
}

fn refresh_start_search() {
    if REFRESHING_START.swap(true, Ordering::SeqCst) {
        return;
    }
    std::thread::spawn(|| {
        let pinned = get_taskbar_pinned_apps();
        update_flyout_data(|d| d.pinned_apps = pinned);
        super::notify_flyout_state_changed();

        let recent = tauri::async_runtime::block_on(get_recent_files(Some(6)));
        let apps = tauri::async_runtime::block_on(get_start_menu_apps());
        update_flyout_data(|d| {
            d.recent_files = recent;
            d.start_apps = apps;
        });
        REFRESHING_START.store(false, Ordering::SeqCst);
        super::notify_flyout_state_changed();
    });
}

fn refresh_quick_settings() {
    if REFRESHING_QS.swap(true, Ordering::SeqCst) {
        return;
    }
    std::thread::spawn(|| {
        let hw = poll_quick_hardware_state();
        let bat = get_battery_status();
        let bright = read_wmi_brightness().unwrap_or(hw.brightness);
        let toggles = tauri::async_runtime::block_on(get_quick_toggles_state());
        let wifi = tauri::async_runtime::block_on(get_wifi_status()).ok();
        let bt = tauri::async_runtime::block_on(get_bluetooth_status()).ok();

        update_flyout_data(|d| {
            d.volume = hw.volume;
            d.muted = hw.muted;
            d.brightness = bright;
            d.battery = bat;
            d.airplane_on = toggles.airplane_mode;
            d.battery_saver = toggles.battery_saver;
            d.night_light = toggles.night_light;
            d.hotspot_on = toggles.hotspot_enabled;
            d.dnd_on = toggles.dnd_enabled;
            if let Some(w) = wifi {
                d.wifi_on = w.enabled;
                d.wifi_ssid = w.connected_ssid;
            }
            if let Some(b) = bt {
                d.bt_on = b.enabled;
                d.bt_name = b.connected_name;
            }
        });
        REFRESHING_QS.store(false, Ordering::SeqCst);
        super::notify_flyout_state_changed();
    });
}

fn refresh_volume() {
    if REFRESHING_VOL.swap(true, Ordering::SeqCst) {
        return;
    }
    std::thread::spawn(|| {
        let hw = poll_quick_hardware_state();
        let eps = list_audio_endpoints();
        let sessions = poll_audio_sessions();
        update_flyout_data(|d| {
            d.volume = hw.volume;
            d.muted = hw.muted;
            d.endpoints = eps;
            d.audio_sessions = sessions;
        });
        REFRESHING_VOL.store(false, Ordering::SeqCst);
        super::notify_flyout_state_changed();
    });
}

fn refresh_tray() {
    if REFRESHING_TRAY.swap(true, Ordering::SeqCst) {
        return;
    }
    std::thread::spawn(|| {
        let apps = tauri::async_runtime::block_on(get_tray_background_apps());
        update_flyout_data(|d| d.tray_apps = apps);
        REFRESHING_TRAY.store(false, Ordering::SeqCst);
        super::notify_flyout_state_changed();
    });
}
