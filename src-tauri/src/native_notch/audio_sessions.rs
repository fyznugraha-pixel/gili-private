use std::path::Path;

use windows::core::Interface;
use windows::Win32::Foundation::CloseHandle;
use windows::Win32::Media::Audio::{
    eMultimedia, eRender, IAudioSessionControl2, IAudioSessionManager2, IMMDeviceEnumerator,
    ISimpleAudioVolume, MMDeviceEnumerator,
};
use windows::Win32::System::Com::{
    CoCreateInstance, CoInitializeEx, CoTaskMemFree, CoUninitialize, CLSCTX_ALL,
    COINIT_MULTITHREADED,
};
use windows::Win32::System::Threading::{
    OpenProcess, QueryFullProcessImageNameW, PROCESS_NAME_FORMAT, PROCESS_QUERY_LIMITED_INFORMATION,
};

#[derive(Clone, Debug)]
pub struct NativeAudioSession {
    pub pid: u32,
    pub name: String,
    pub volume: f32,
    pub muted: bool,
}

struct ComScope(bool);
impl Drop for ComScope {
    fn drop(&mut self) {
        if self.0 {
            unsafe { CoUninitialize(); }
        }
    }
}

fn resolve_proc_name(pid: u32) -> Option<String> {
    unsafe {
        let h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, false, pid).ok()?;
        let mut buf = [0u16; 1024];
        let mut len = buf.len() as u32;
        let out = if QueryFullProcessImageNameW(
            h, PROCESS_NAME_FORMAT(0), windows::core::PWSTR(buf.as_mut_ptr()), &mut len,
        ).is_ok() && len > 0 {
            let full = String::from_utf16_lossy(&buf[..len as usize]);
            Path::new(&full).file_name().map(|n| n.to_string_lossy().into_owned())
        } else {
            None
        };
        let _ = CloseHandle(h);
        out
    }
}

pub fn poll_audio_sessions() -> Vec<NativeAudioSession> {
    let mut out = Vec::new();
    let _com = ComScope(unsafe { CoInitializeEx(None, COINIT_MULTITHREADED).is_ok() });
    unsafe {
        let Ok(enm) = CoCreateInstance::<_, IMMDeviceEnumerator>(&MMDeviceEnumerator, None, CLSCTX_ALL) else { return out };
        let Ok(dev) = enm.GetDefaultAudioEndpoint(eRender, eMultimedia) else { return out };
        let Ok(mgr) = dev.Activate::<IAudioSessionManager2>(CLSCTX_ALL, None) else { return out };
        let Ok(list) = mgr.GetSessionEnumerator() else { return out };
        let count = list.GetCount().unwrap_or(0);
        for i in 0..count {
            let Ok(ctrl) = list.GetSession(i) else { continue };
            let Ok(ctrl2) = ctrl.cast::<IAudioSessionControl2>() else { continue };
            let Ok(pid) = ctrl2.GetProcessId() else { continue };
            if pid == 0 { continue; }
            let mut name = resolve_proc_name(pid).unwrap_or_default();
            if name.is_empty() {
                if let Ok(dp) = ctrl.GetDisplayName() {
                    if !dp.is_null() {
                        name = dp.to_string().unwrap_or_default();
                        CoTaskMemFree(Some(dp.as_ptr() as *const _));
                    }
                }
            }
            if name.is_empty() { name = format!("App ({pid})"); }
            if let Ok(vol_ctrl) = ctrl2.cast::<ISimpleAudioVolume>() {
                if let (Ok(vol), Ok(muted)) = (vol_ctrl.GetMasterVolume(), vol_ctrl.GetMute()) {
                    out.push(NativeAudioSession { pid, name, volume: vol.clamp(0.0, 1.0), muted: muted.as_bool() });
                }
            }
        }
    }
    out
}

fn with_matching_sessions(pid: u32, name: &str, mut f: impl FnMut(&ISimpleAudioVolume) + Send + 'static) {
    let target = name.trim().to_ascii_lowercase();
    std::thread::spawn(move || {
        let _com = ComScope(unsafe { CoInitializeEx(None, COINIT_MULTITHREADED).is_ok() });
        unsafe {
            let Ok(enm) = CoCreateInstance::<_, IMMDeviceEnumerator>(&MMDeviceEnumerator, None, CLSCTX_ALL) else { return };
            let Ok(dev) = enm.GetDefaultAudioEndpoint(eRender, eMultimedia) else { return };
            let Ok(mgr) = dev.Activate::<IAudioSessionManager2>(CLSCTX_ALL, None) else { return };
            let Ok(list) = mgr.GetSessionEnumerator() else { return };
            let count = list.GetCount().unwrap_or(0);
            for i in 0..count {
                let Ok(ctrl) = list.GetSession(i) else { continue };
                let Ok(ctrl2) = ctrl.cast::<IAudioSessionControl2>() else { continue };
                let Ok(spid) = ctrl2.GetProcessId() else { continue };
                if spid == 0 { continue; }
                let mut matched = spid == pid;
                if !matched && !target.is_empty() {
                    if let Some(p) = resolve_proc_name(spid) {
                        let pl = p.to_ascii_lowercase();
                        matched = pl == target || pl.trim_end_matches(".exe") == target.trim_end_matches(".exe");
                    }
                }
                if matched {
                    if let Ok(vol) = ctrl2.cast::<ISimpleAudioVolume>() {
                        f(&vol);
                    }
                }
            }
        }
    });
}

pub fn set_session_volume(pid: u32, name: &str, volume: f32) {
    let v = volume.clamp(0.0, 1.0);
    with_matching_sessions(pid, name, move |ctrl| unsafe {
        let _ = ctrl.SetMasterVolume(v, std::ptr::null());
    });
}

pub fn toggle_session_mute(pid: u32, name: &str) {
    with_matching_sessions(pid, name, move |ctrl| unsafe {
        if let Ok(cur) = ctrl.GetMute() {
            let _ = ctrl.SetMute(!cur.as_bool(), std::ptr::null());
        }
    });
}
