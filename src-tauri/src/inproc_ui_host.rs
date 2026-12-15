use std::ffi::c_int;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::OnceLock;
use windows::core::{PCSTR, PCWSTR};
use windows::Win32::System::LibraryLoader::{GetProcAddress, LoadLibraryW};

type OutgoingCb = extern "C" fn(*const u8, usize);
type StartFn = unsafe extern "C" fn(c_int, OutgoingCb) -> c_int;
type SendFn = unsafe extern "C" fn(*const u8, usize) -> c_int;
type IsRunningFn = unsafe extern "C" fn() -> c_int;
type StopFn = unsafe extern "C" fn();

struct InprocUiApi {
    start: StartFn,
    send: SendFn,
    is_running: IsRunningFn,
    stop: StopFn,
}

unsafe impl Send for InprocUiApi {}
unsafe impl Sync for InprocUiApi {}

static LOADED_API: OnceLock<Option<InprocUiApi>> = OnceLock::new();
static INPROC_ACTIVE: AtomicBool = AtomicBool::new(false);

pub fn is_out_of_process_forced() -> bool {
    std::env::var("GILI_UI_OUT_OF_PROCESS")
        .map(|v| matches!(v.trim(), "1" | "true" | "TRUE" | "yes"))
        .unwrap_or(false)
}

pub fn resolve_ui_dll_path() -> Option<PathBuf> {
    if is_out_of_process_forced() {
        return None;
    }

    #[cfg(debug_assertions)]
    {
        let manifest_dev = Path::new(env!("CARGO_MANIFEST_DIR"))
            .parent()
            .map(|p| p.join("cpp-taskbar").join("build").join("gili_ui.dll"));
        if let Some(path) = manifest_dev {
            if path.is_file() {
                return Some(path);
            }
        }
    }

    if let Ok(exe_path) = std::env::current_exe() {
        if let Some(dir) = exe_path.parent() {
            let direct = dir.join("gili_ui.dll");
            if direct.is_file() {
                return Some(direct);
            }
            for ancestor in dir.ancestors().take(6) {
                let dev_dll = ancestor
                    .join("cpp-taskbar")
                    .join("build")
                    .join("gili_ui.dll");
                if dev_dll.is_file() {
                    return Some(dev_dll);
                }
            }
        }
    }

    let manifest_dev = Path::new(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .map(|p| p.join("cpp-taskbar").join("build").join("gili_ui.dll"));
    manifest_dev.filter(|p| p.is_file())
}

fn load_api() -> Option<&'static InprocUiApi> {
    LOADED_API
        .get_or_init(|| {
            let dll_path = resolve_ui_dll_path()?;
            let wide: Vec<u16> = dll_path
                .as_os_str()
                .to_string_lossy()
                .encode_utf16()
                .chain(std::iter::once(0))
                .collect();
            unsafe {
                let hmod = LoadLibraryW(PCWSTR(wide.as_ptr())).ok()?;
                let p_start = GetProcAddress(hmod, PCSTR(b"gili_ui_start\0".as_ptr()))?;
                let p_send = GetProcAddress(hmod, PCSTR(b"gili_ui_send\0".as_ptr()))?;
                let p_running = GetProcAddress(hmod, PCSTR(b"gili_ui_is_running\0".as_ptr()))?;
                let p_stop = GetProcAddress(hmod, PCSTR(b"gili_ui_stop\0".as_ptr()))?;
                Some(InprocUiApi {
                    start: std::mem::transmute::<_, StartFn>(p_start),
                    send: std::mem::transmute::<_, SendFn>(p_send),
                    is_running: std::mem::transmute::<_, IsRunningFn>(p_running),
                    stop: std::mem::transmute::<_, StopFn>(p_stop),
                })
            }
        })
        .as_ref()
}

extern "C" fn on_inproc_outgoing_line(ptr: *const u8, len: usize) {
    if ptr.is_null() || len == 0 {
        return;
    }
    let _ = std::panic::catch_unwind(|| {
        let bytes = unsafe { std::slice::from_raw_parts(ptr, len) };
        if let Ok(raw) = std::str::from_utf8(bytes) {
            let trimmed = raw.trim();
            if !trimmed.is_empty() {
                crate::taskbar_sidecar::handle_sidecar_incoming_line_pub(trimmed);
            }
        }
    });
}

pub fn is_inproc_active() -> bool {
    if !INPROC_ACTIVE.load(Ordering::SeqCst) {
        return false;
    }
    if let Some(api) = LOADED_API.get().and_then(|o| o.as_ref()) {
        if unsafe { (api.is_running)() } == 0 {
            INPROC_ACTIVE.store(false, Ordering::SeqCst);
            return false;
        }
    }
    true
}

pub fn mark_inproc_exited() {
    INPROC_ACTIVE.store(false, Ordering::SeqCst);
}

pub fn try_start_inproc_ui(enable_notch: bool) -> Option<Result<(), String>> {
    let api = load_api()?;
    if INPROC_ACTIVE.load(Ordering::SeqCst) {
        if unsafe { (api.is_running)() } != 0 {
            return Some(Ok(()));
        }
        INPROC_ACTIVE.store(false, Ordering::SeqCst);
    }
    // Mark active before starting the UI thread so an immediate C++ "hello" callback never drops initial sync.
    INPROC_ACTIVE.store(true, Ordering::SeqCst);
    let ok = unsafe { (api.start)(if enable_notch { 1 } else { 0 }, on_inproc_outgoing_line) };
    if ok != 0 {
        Some(Ok(()))
    } else {
        INPROC_ACTIVE.store(false, Ordering::SeqCst);
        Some(Err("gili_ui_start failed".to_string()))
    }
}

pub fn send_inproc_line(line: &str) -> bool {
    if !INPROC_ACTIVE.load(Ordering::SeqCst) {
        return false;
    }
    let Some(api) = load_api() else {
        return false;
    };
    let bytes = line.as_bytes();
    unsafe { (api.send)(bytes.as_ptr(), bytes.len()) != 0 }
}

pub fn stop_inproc_ui() {
    if !INPROC_ACTIVE.swap(false, Ordering::SeqCst) {
        return;
    }
    if let Some(api) = load_api() {
        unsafe {
            (api.stop)();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::time::Duration;

    #[test]
    fn test_inproc_ui_dll_load_and_roundtrip() {
        let dll = resolve_ui_dll_path().expect("gili_ui.dll should be built");
        assert!(dll.is_file(), "gili_ui.dll must exist at {:?}", dll);

        let res = try_start_inproc_ui(true).expect("gili_ui.dll should load");
        assert!(res.is_ok(), "gili_ui_start failed: {:?}", res);
        assert!(is_inproc_active());

        // Wait up to 3s for the in-process C++ UI thread to emit hello and mark connected
        let mut connected = false;
        for _ in 0..60 {
            if crate::taskbar_sidecar::is_sidecar_connected() {
                connected = true;
                break;
            }
            std::thread::sleep(Duration::from_millis(50));
        }
        assert!(connected, "in-process gili_ui.dll did not send hello in time");

        let sent = send_inproc_line("{\"type\":\"ping\",\"seq\":42}\n");
        assert!(sent, "gili_ui_send should succeed while running");

        stop_inproc_ui();
        assert!(!is_inproc_active());
    }
}
