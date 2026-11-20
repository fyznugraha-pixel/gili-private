use std::sync::{Mutex, OnceLock};

use windows::Media::Control::{
    GlobalSystemMediaTransportControlsSessionManager,
    GlobalSystemMediaTransportControlsSessionPlaybackStatus,
};
use windows::Win32::Media::Audio::Endpoints::IAudioEndpointVolume;
use windows::Win32::Media::Audio::{eMultimedia, eRender, IMMDeviceEnumerator, MMDeviceEnumerator};
use windows::Win32::System::Com::{
    CoCreateInstance, CoInitializeEx, CoUninitialize, CLSCTX_ALL, COINIT_MULTITHREADED,
};

use super::desktop_actions::run_power_action;

#[derive(Clone, Copy, Debug)]
pub struct QuickHardwareState {
    pub volume: f32,
    pub muted: bool,
    pub brightness: u8,
    pub wifi_on: bool,
    pub bt_on: bool,
    pub hotspot_on: bool,
    pub dnd_on: bool,
}

impl Default for QuickHardwareState {
    fn default() -> Self {
        Self { volume: 0.5, muted: false, brightness: 65, wifi_on: true, bt_on: true, hotspot_on: false, dnd_on: false }
    }
}

static HW_CACHE: OnceLock<Mutex<QuickHardwareState>> = OnceLock::new();

fn hw_lock() -> &'static Mutex<QuickHardwareState> {
    HW_CACHE.get_or_init(|| Mutex::new(QuickHardwareState::default()))
}

pub fn get_cached_hardware_state() -> QuickHardwareState {
    *hw_lock().lock().unwrap_or_else(|e| e.into_inner())
}

pub fn poll_quick_hardware_state() -> QuickHardwareState {
    let (volume, muted) = read_master_volume_mute();
    let dnd_on = crate::windows_dnd::get_windows_dnd();
    let mut g = hw_lock().lock().unwrap_or_else(|e| e.into_inner());
    g.volume = volume;
    g.muted = muted;
    g.dnd_on = dnd_on;
    *g
}

fn read_master_volume_mute() -> (f32, bool) {
    unsafe {
        let ok = CoInitializeEx(None, COINIT_MULTITHREADED).is_ok();
        let mut res = (0.5, false);
        if let Ok(enm) = CoCreateInstance::<_, IMMDeviceEnumerator>(&MMDeviceEnumerator, None, CLSCTX_ALL) {
            if let Ok(dev) = enm.GetDefaultAudioEndpoint(eRender, eMultimedia) {
                if let Ok(ep) = dev.Activate::<IAudioEndpointVolume>(CLSCTX_ALL, None) {
                    let v = ep.GetMasterVolumeLevelScalar().unwrap_or(0.5);
                    let m = ep.GetMute().map(|b| b.as_bool()).unwrap_or(false);
                    res = (v.clamp(0.0, 1.0), m);
                }
            }
        }
        if ok { CoUninitialize(); }
        res
    }
}

pub fn set_master_volume_scalar(level: f32) {
    let clamped = level.clamp(0.0, 1.0);
    if let Ok(mut g) = hw_lock().lock() {
        g.volume = clamped;
        if clamped > 0.0 { g.muted = false; }
    }
    std::thread::spawn(move || unsafe {
        let ok = CoInitializeEx(None, COINIT_MULTITHREADED).is_ok();
        if let Ok(enm) = CoCreateInstance::<_, IMMDeviceEnumerator>(&MMDeviceEnumerator, None, CLSCTX_ALL) {
            if let Ok(dev) = enm.GetDefaultAudioEndpoint(eRender, eMultimedia) {
                if let Ok(ep) = dev.Activate::<IAudioEndpointVolume>(CLSCTX_ALL, None) {
                    let _ = ep.SetMasterVolumeLevelScalar(clamped, std::ptr::null());
                    if clamped > 0.0 {
                        let _ = ep.SetMute(windows::Win32::Foundation::BOOL::from(false), std::ptr::null());
                    }
                }
            }
        }
        if ok { CoUninitialize(); }
    });
}

pub fn toggle_master_mute() {
    let next = {
        let mut g = hw_lock().lock().unwrap_or_else(|e| e.into_inner());
        g.muted = !g.muted;
        g.muted
    };
    std::thread::spawn(move || unsafe {
        let ok = CoInitializeEx(None, COINIT_MULTITHREADED).is_ok();
        if let Ok(enm) = CoCreateInstance::<_, IMMDeviceEnumerator>(&MMDeviceEnumerator, None, CLSCTX_ALL) {
            if let Ok(dev) = enm.GetDefaultAudioEndpoint(eRender, eMultimedia) {
                if let Ok(ep) = dev.Activate::<IAudioEndpointVolume>(CLSCTX_ALL, None) {
                    let _ = ep.SetMute(windows::Win32::Foundation::BOOL::from(next), std::ptr::null());
                }
            }
        }
        if ok { CoUninitialize(); }
    });
}

pub fn set_display_brightness(level: u8) {
    let lvl = level.min(100);
    if let Ok(mut g) = hw_lock().lock() { g.brightness = lvl; }
    std::thread::spawn(move || {
        #[derive(serde::Deserialize)]
        #[allow(non_snake_case)]
        struct WmiMethods { __Path: String }
        #[derive(serde::Serialize)]
        #[allow(non_snake_case)]
        struct Params { Timeout: u32, Brightness: u8 }
        if let Ok(con) = wmi::WMIConnection::with_namespace_path("ROOT\\WMI") {
            if let Ok(list) = con.raw_query::<WmiMethods>("SELECT * FROM WmiMonitorBrightnessMethods") {
                if let Some(m) = list.first() {
                    let _ = con.exec_instance_method::<WmiMethods, ()>(&m.__Path, "WmiSetBrightness", &Params { Timeout: 1, Brightness: lvl });
                }
            }
        }
    });
}

pub fn toggle_quick_setting(kind: &str) {
    if kind == "focus" {
        let next = !crate::windows_dnd::get_windows_dnd();
        let _ = crate::windows_dnd::set_windows_dnd(next);
        if let Ok(mut g) = hw_lock().lock() { g.dnd_on = next; }
        super::notify_native_notch_state_changed();
        return;
    }
    run_power_action(kind);
}

pub fn dispatch_smtc_command(action: &str) {
    let act = action.to_string();
    std::thread::spawn(move || unsafe {
        let ok = CoInitializeEx(None, COINIT_MULTITHREADED).is_ok();
        if let Ok(mgr) = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().and_then(|op| op.get()) {
            let session = mgr.GetSessions().ok().and_then(|list| {
                list.into_iter().find(|s| {
                    s.GetPlaybackInfo().ok().and_then(|p| p.PlaybackStatus().ok())
                        == Some(GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing)
                })
            }).or_else(|| mgr.GetCurrentSession().ok());
            if let Some(s) = session {
                match act.as_str() {
                    "toggle" => { let _ = s.TryTogglePlayPauseAsync().and_then(|o| o.get()); }
                    "next" => { let _ = s.TrySkipNextAsync().and_then(|o| o.get()); }
                    "prev" => { let _ = s.TrySkipPreviousAsync().and_then(|o| o.get()); }
                    _ => {}
                }
            }
        }
        if ok { CoUninitialize(); }
    });
}

pub fn dispatch_smtc_seek_ratio(ratio: f32) {
    let dur = crate::media_lyrics_store::get_current_media().duration;
    if dur <= 0.5 { return; }
    let target_sec = (ratio.clamp(0.0, 1.0) as f64) * dur;
    std::thread::spawn(move || unsafe {
        let ok = CoInitializeEx(None, COINIT_MULTITHREADED).is_ok();
        if let Ok(mgr) = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().and_then(|op| op.get()) {
            if let Ok(s) = mgr.GetCurrentSession() {
                let base = s.GetTimelineProperties().ok().and_then(|t| t.StartTime().ok()).map(|d| d.Duration).unwrap_or(0);
                let ticks = base + (target_sec * 10_000_000.0) as i64;
                let _ = s.TryChangePlaybackPositionAsync(ticks).and_then(|o| o.get());
            }
        }
        if ok { CoUninitialize(); }
    });
}
