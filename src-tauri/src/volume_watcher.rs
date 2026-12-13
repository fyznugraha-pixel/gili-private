use serde_json::json;
use std::sync::atomic::{AtomicI32, Ordering};
use std::sync::{mpsc, OnceLock};
use std::time::Duration;
use tauri::{AppHandle, Emitter};
use windows::core::{implement, Result as WinResult};
use windows::Win32::Foundation::BOOL;
use windows::Win32::Media::Audio::Endpoints::{
    IAudioEndpointVolume, IAudioEndpointVolumeCallback, IAudioEndpointVolumeCallback_Impl,
};
use windows::Win32::Media::Audio::{
    eMultimedia, eRender, IMMDeviceEnumerator, MMDeviceEnumerator, AUDIO_VOLUME_NOTIFICATION_DATA,
};
use windows::Win32::System::Com::{
    CoCreateInstance, CoInitializeEx, CoTaskMemFree, CoUninitialize, CLSCTX_ALL,
    COINIT_MULTITHREADED,
};

enum VolumeCmd {
    SetMaster(f32),
    EndpointNotify { level: f32, muted: bool },
}

static VOLUME_TX: OnceLock<mpsc::Sender<VolumeCmd>> = OnceLock::new();
static LAST_KNOWN_PCT: AtomicI32 = AtomicI32::new(-1);

#[implement(IAudioEndpointVolumeCallback)]
struct EndpointVolumeCallback {
    tx: mpsc::Sender<VolumeCmd>,
}

impl IAudioEndpointVolumeCallback_Impl for EndpointVolumeCallback_Impl {
    fn OnNotify(&self, pnotify: *mut AUDIO_VOLUME_NOTIFICATION_DATA) -> WinResult<()> {
        if !pnotify.is_null() {
            let data = unsafe { &*pnotify };
            let _ = self.tx.send(VolumeCmd::EndpointNotify {
                level: data.fMasterVolume.clamp(0.0, 1.0),
                muted: data.bMuted.as_bool(),
            });
        }
        Ok(())
    }
}

fn read_default_render_device(
    enumerator: &IMMDeviceEnumerator,
) -> Option<(String, IAudioEndpointVolume)> {
    let device = unsafe { enumerator.GetDefaultAudioEndpoint(eRender, eMultimedia).ok()? };
    let mut id_str = String::new();
    if let Ok(id) = unsafe { device.GetId() } {
        let ptr = id.0;
        if !ptr.is_null() {
            let mut len = 0usize;
            while unsafe { *ptr.add(len) } != 0 {
                len += 1;
            }
            id_str = String::from_utf16_lossy(unsafe { std::slice::from_raw_parts(ptr, len) });
        }
        unsafe {
            CoTaskMemFree(Some(id.0 as *const std::ffi::c_void));
        }
    }
    let ctrl = unsafe { device.Activate::<IAudioEndpointVolume>(CLSCTX_ALL, None).ok()? };
    Some((id_str, ctrl))
}

fn dispatch_volume_change(
    app_handle: &AppHandle,
    level: f32,
    muted: bool,
    last_pct: &mut Option<u32>,
    last_muted: &mut bool,
) {
    let cur_pct = (level * 100.0).round().clamp(0.0, 100.0) as u32;
    let is_initial = last_pct.is_none();
    let changed = last_pct.map_or(true, |prev| prev != cur_pct) || muted != *last_muted;
    if !changed {
        return;
    }

    *last_pct = Some(cur_pct);
    *last_muted = muted;
    LAST_KNOWN_PCT.store(cur_pct as i32, Ordering::Relaxed);

    #[derive(serde::Serialize, Clone)]
    struct VolumeUpdatePayload {
        volume: f32,
        muted: bool,
    }
    let _ = app_handle.emit(
        "master-volume-changed",
        VolumeUpdatePayload {
            volume: level,
            muted,
        },
    );

    if is_initial {
        return;
    }

    crate::native_osd::notify_osd_activity();
    crate::native_background_services::push_volume_hud_to_notch(cur_pct, muted);

    #[derive(serde::Serialize, Clone)]
    struct VolumePayload {
        level: f32,
        muted: bool,
    }
    let _ = app_handle.emit("volume-update", VolumePayload { level, muted });
    crate::taskbar_native_feeder::push_volume_telemetry_now(cur_pct, muted);
}

pub fn set_master_volume_serialized(level: f32) {
    if !level.is_finite() {
        return;
    }
    let clamped = level.clamp(0.0, 1.0);
    if let Some(tx) = VOLUME_TX.get() {
        let _ = tx.send(VolumeCmd::SetMaster(clamped));
        return;
    }

    // Fallback before watcher initializes
    std::thread::spawn(move || unsafe {
        let com_ok = CoInitializeEx(None, COINIT_MULTITHREADED).is_ok();
        if let Ok(enumerator) =
            CoCreateInstance::<_, IMMDeviceEnumerator>(&MMDeviceEnumerator, None, CLSCTX_ALL)
        {
            if let Some((_, ctrl)) = read_default_render_device(&enumerator) {
                let _ = ctrl.SetMasterVolumeLevelScalar(clamped, std::ptr::null());
                if clamped > 0.0 {
                    let _ = ctrl.SetMute(BOOL::from(false), std::ptr::null());
                }
            }
        }
        if com_ok {
            CoUninitialize();
        }
    });
}

pub fn spawn_volume_watcher(app_handle: AppHandle) {
    let (tx, rx) = mpsc::channel::<VolumeCmd>();
    if VOLUME_TX.set(tx.clone()).is_err() {
        return;
    }

    let _ = std::thread::Builder::new()
        .name("gili-volume-watcher".to_string())
        .spawn(move || {
            unsafe {
                let _ = CoInitializeEx(None, COINIT_MULTITHREADED);
            }

            let enumerator = unsafe {
                CoCreateInstance::<_, IMMDeviceEnumerator>(&MMDeviceEnumerator, None, CLSCTX_ALL).ok()
            };
            let callback: IAudioEndpointVolumeCallback = EndpointVolumeCallback { tx: tx.clone() }.into();

            let mut active_device_id = String::new();
            let mut active_ctrl: Option<IAudioEndpointVolume> = None;
            let mut last_pct: Option<u32> = None;
            let mut last_muted = false;

            let attach_default_device =
                |active_id: &mut String,
                 ctrl_slot: &mut Option<IAudioEndpointVolume>,
                 lp: &mut Option<u32>,
                 lm: &mut bool| {
                    let Some(ref enum_ref) = enumerator else {
                        return;
                    };
                    let Some((new_id, new_ctrl)) = read_default_render_device(enum_ref) else {
                        return;
                    };
                    if ctrl_slot.is_some() && new_id == *active_id {
                        return;
                    }
                    if let Some(old) = ctrl_slot.take() {
                        unsafe {
                            let _ = old.UnregisterControlChangeNotify(&callback);
                        }
                    }
                    unsafe {
                        let _ = new_ctrl.RegisterControlChangeNotify(&callback);
                    }
                    if let Ok(lvl) = unsafe { new_ctrl.GetMasterVolumeLevelScalar() } {
                        let muted = unsafe { new_ctrl.GetMute().map(|m| m.as_bool()).unwrap_or(false) };
                        dispatch_volume_change(&app_handle, lvl, muted, lp, lm);
                    }
                    *active_id = new_id;
                    *ctrl_slot = Some(new_ctrl);
                };

            attach_default_device(&mut active_device_id, &mut active_ctrl, &mut last_pct, &mut last_muted);

            let mut last_dev_check = std::time::Instant::now();

            loop {
                match rx.recv_timeout(Duration::from_millis(1500)) {
                    Ok(VolumeCmd::EndpointNotify { level, muted }) => {
                        // Drain burst notifications so rapid key holds stay crisp with zero backlog
                        let mut latest_level = level;
                        let mut latest_muted = muted;
                        let mut pending_set: Option<f32> = None;
                        while let Ok(next_cmd) = rx.try_recv() {
                            match next_cmd {
                                VolumeCmd::EndpointNotify { level: l, muted: m } => {
                                    latest_level = l;
                                    latest_muted = m;
                                }
                                VolumeCmd::SetMaster(v) => {
                                    pending_set = Some(v);
                                }
                            }
                        }
                        dispatch_volume_change(
                            &app_handle,
                            latest_level,
                            latest_muted,
                            &mut last_pct,
                            &mut last_muted,
                        );
                        if let Some(v) = pending_set {
                            if active_ctrl.is_none() {
                                attach_default_device(
                                    &mut active_device_id,
                                    &mut active_ctrl,
                                    &mut last_pct,
                                    &mut last_muted,
                                );
                            }
                            if let Some(ref ctrl) = active_ctrl {
                                unsafe {
                                    let _ = ctrl.SetMasterVolumeLevelScalar(v, std::ptr::null());
                                    if v > 0.0 {
                                        let _ = ctrl.SetMute(BOOL::from(false), std::ptr::null());
                                    }
                                }
                            }
                        }
                    }
                    Ok(VolumeCmd::SetMaster(v)) => {
                        let mut latest_v = v;
                        let mut pending_notify: Option<(f32, bool)> = None;
                        while let Ok(next_cmd) = rx.try_recv() {
                            match next_cmd {
                                VolumeCmd::SetMaster(nv) => latest_v = nv,
                                VolumeCmd::EndpointNotify { level: l, muted: m } => {
                                    pending_notify = Some((l, m));
                                }
                            }
                        }
                        if active_ctrl.is_none() {
                            attach_default_device(
                                &mut active_device_id,
                                &mut active_ctrl,
                                &mut last_pct,
                                &mut last_muted,
                            );
                        }
                        if let Some(ref ctrl) = active_ctrl {
                            unsafe {
                                let _ = ctrl.SetMasterVolumeLevelScalar(latest_v, std::ptr::null());
                                if latest_v > 0.0 {
                                    let _ = ctrl.SetMute(BOOL::from(false), std::ptr::null());
                                }
                            }
                        }
                        if let Some((nl, nm)) = pending_notify {
                            dispatch_volume_change(
                                &app_handle,
                                nl,
                                nm,
                                &mut last_pct,
                                &mut last_muted,
                            );
                        }
                    }
                    Err(mpsc::RecvTimeoutError::Timeout) => {}
                    Err(mpsc::RecvTimeoutError::Disconnected) => break,
                }

                if last_dev_check.elapsed() >= Duration::from_millis(1500) {
                    last_dev_check = std::time::Instant::now();
                    attach_default_device(
                        &mut active_device_id,
                        &mut active_ctrl,
                        &mut last_pct,
                        &mut last_muted,
                    );
                }
            }

            if let Some(old) = active_ctrl.take() {
                unsafe {
                    let _ = old.UnregisterControlChangeNotify(&callback);
                }
            }
            unsafe {
                CoUninitialize();
            }
        });
}

#[allow(dead_code)]
pub fn push_volume_telemetry_payload(vol: u32, muted: bool) -> serde_json::Value {
    json!({
        "volume": vol.min(100),
        "muted": muted,
    })
}
