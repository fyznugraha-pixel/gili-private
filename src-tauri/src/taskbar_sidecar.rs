use serde_json::{json, Value};
use std::os::windows::io::AsRawHandle;
use std::os::windows::process::CommandExt;
use std::path::{Path, PathBuf};
use std::process::{Child, Command};
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::Duration;
use tauri::{AppHandle, Emitter};
use windows::core::PCWSTR;
use windows::Win32::Foundation::{
    CloseHandle, GetLastError, ERROR_IO_PENDING, ERROR_PIPE_CONNECTED, HANDLE, INVALID_HANDLE_VALUE,
};
use windows::Win32::Storage::FileSystem::{
    ReadFile, WriteFile, FILE_FLAG_OVERLAPPED, PIPE_ACCESS_DUPLEX,
};
use windows::Win32::System::IO::{CancelIoEx, GetOverlappedResult, OVERLAPPED};
use windows::Win32::System::JobObjects::{
    AssignProcessToJobObject, CreateJobObjectW, JobObjectExtendedLimitInformation,
    SetInformationJobObject, JOBOBJECT_EXTENDED_LIMIT_INFORMATION,
    JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE,
};
use windows::Win32::System::Pipes::{
    ConnectNamedPipe, CreateNamedPipeW, DisconnectNamedPipe, PIPE_READMODE_BYTE, PIPE_TYPE_BYTE,
    PIPE_WAIT,
};
use windows::Win32::System::Threading::{
    CreateEventW, ResetEvent, WaitForSingleObject, CREATE_NO_WINDOW, INFINITE,
};

const PIPE_BUFFER_BYTES: u32 = 65_536;
const PIPE_WRITE_TIMEOUT_MS: u32 = 2_000;
const PIPE_SHUTDOWN_WRITE_TIMEOUT_MS: u32 = 250;
const MAX_AUTO_RESTARTS: u32 = 5;

static RENDERER_MODE_CPP: AtomicBool = AtomicBool::new(true);
static SIDECAR_RUNNING: AtomicBool = AtomicBool::new(false);
static SIDECAR_CONNECTED: AtomicBool = AtomicBool::new(false);
static SIDECAR_STOP_REQUESTED: AtomicBool = AtomicBool::new(false);
static SIDECAR_CHILD_PID: AtomicU32 = AtomicU32::new(0);
static SIDECAR_RESTART_COUNT: AtomicU32 = AtomicU32::new(0);
static SIDECAR_SESSION_GEN: AtomicU64 = AtomicU64::new(0);
static ACTIVE_PIPE_HANDLE: AtomicIsize = AtomicIsize::new(0);
static SIDECAR_APP_HANDLE: OnceLock<AppHandle> = OnceLock::new();
static PIPE_WRITE_LOCK: Mutex<()> = Mutex::new(());
static PIPE_CANCEL_LOCK: Mutex<()> = Mutex::new(());
static SIDECAR_START_LOCK: Mutex<()> = Mutex::new(());
static LAST_CONFIG_SNAPSHOT: Mutex<Option<Value>> = Mutex::new(None);
static LAST_APPS_SNAPSHOT: Mutex<Option<Value>> = Mutex::new(None);
static LAST_TELEMETRY_SNAPSHOT: Mutex<Option<Value>> = Mutex::new(None);
static LAST_MODULES_SNAPSHOT: Mutex<Option<Value>> = Mutex::new(None);
static ACTIVE_JOB_HANDLE: AtomicIsize = AtomicIsize::new(0);

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum TaskbarRendererMode {
    WebviewLegacy,
    CppSidecar,
}

impl TaskbarRendererMode {
    pub fn as_str(self) -> &'static str {
        match self {
            Self::WebviewLegacy => "webview",
            Self::CppSidecar => "cpp",
        }
    }

    pub fn from_str(s: &str) -> Option<Self> {
        match s.trim().to_ascii_lowercase().as_str() {
            "webview" | "legacy" => Some(Self::WebviewLegacy),
            "cpp" | "native" | "sidecar" => Some(Self::CppSidecar),
            _ => None,
        }
    }
}

pub fn init_renderer_mode_from_env() {
    if let Ok(val) = std::env::var("GILI_TASKBAR_RENDERER") {
        if let Some(mode) = TaskbarRendererMode::from_str(&val) {
            RENDERER_MODE_CPP.store(mode == TaskbarRendererMode::CppSidecar, Ordering::SeqCst);
            return;
        }
    }
    // Default to native C++ UI whenever the in-process DLL or sidecar binary is available.
    let has_native = crate::inproc_ui_host::resolve_ui_dll_path().is_some()
        || resolve_sidecar_binary_path().is_some();
    RENDERER_MODE_CPP.store(has_native, Ordering::SeqCst);
}

pub fn is_cpp_sidecar_mode() -> bool {
    RENDERER_MODE_CPP.load(Ordering::SeqCst)
}

pub fn is_sidecar_connected() -> bool {
    SIDECAR_CONNECTED.load(Ordering::SeqCst)
}

pub fn allow_sidecar_foreground() {
    #[cfg(windows)]
    {
        let pid = SIDECAR_CHILD_PID.load(Ordering::SeqCst);
        if pid != 0 {
            unsafe {
                let _ = windows::Win32::UI::WindowsAndMessaging::AllowSetForegroundWindow(pid);
            }
        }
    }
}

pub(crate) fn sidecar_app_handle() -> Option<AppHandle> {
    SIDECAR_APP_HANDLE.get().cloned()
}

pub fn get_cached_app_hwnds(app_id: &str, target_path: &str, lnk_path: &str) -> Vec<isize> {
    let snap = LAST_APPS_SNAPSHOT
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone();
    let Some(Value::Array(apps)) = snap else {
        return Vec::new();
    };
    let collect_hwnds = |item: &Value, out: &mut Vec<isize>| {
        if let Some(wins) = item.get("windows").and_then(|v| v.as_array()) {
            for w in wins {
                if let Some(h) = w.get("hwnd").and_then(|v| v.as_i64()) {
                    let h = h as isize;
                    if h != 0 && !out.contains(&h) {
                        out.push(h);
                    }
                }
            }
        }
    };
    let mut out = Vec::new();
    // 1. Exact ID match first so Chromium/Edge PWAs sharing msedge.exe never close each other or the browser.
    if !app_id.is_empty() {
        for item in &apps {
            if item.get("id").and_then(|v| v.as_str()) == Some(app_id) {
                collect_hwnds(item, &mut out);
            }
        }
        if !out.is_empty() {
            return out;
        }
    }
    // 2. Fallback to lnkPath (or targetPath ONLY for non-shared-browser executables).
    let is_shared_browser = crate::windows_pinned_apps::is_chromium_browser_exe(target_path);
    for item in &apps {
        let lnk_match = !lnk_path.is_empty()
            && item
                .get("lnkPath")
                .and_then(|v| v.as_str())
                .is_some_and(|p| p.eq_ignore_ascii_case(lnk_path));
        let target_match = !is_shared_browser
            && !target_path.is_empty()
            && item
                .get("targetPath")
                .and_then(|v| v.as_str())
                .is_some_and(|p| p.eq_ignore_ascii_case(target_path));
        if lnk_match || target_match {
            collect_hwnds(item, &mut out);
        }
    }
    out
}

pub fn send_merged_modules_array(modules: &Value) {
    *LAST_MODULES_SNAPSHOT
        .lock()
        .unwrap_or_else(|e| e.into_inner()) = Some(modules.clone());
    if SIDECAR_CONNECTED.load(Ordering::SeqCst) {
        let payload = build_modules_sync_ndjson(modules);
        let _ = send_ndjson_to_sidecar(&payload);
    }
}

pub fn push_audio_spectrum_direct(bands: &[f32], is_playing: bool) {
    if SIDECAR_CONNECTED.load(Ordering::SeqCst) {
        let payload = build_audio_spectrum_ndjson(bands, is_playing);
        let _ = send_ndjson_to_sidecar(&payload);
    }
}

pub fn send_flyout_data(target: &str, data: &Value) {
    if SIDECAR_CONNECTED.load(Ordering::SeqCst) {
        let payload = build_flyout_data_ndjson(target, data);
        let _ = send_ndjson_to_sidecar(&payload);
    }
}

pub fn send_popover_store_sync(store: &Value) {
    if SIDECAR_CONNECTED.load(Ordering::SeqCst) {
        let payload = build_popover_store_sync_ndjson(store);
        let _ = send_ndjson_to_sidecar(&payload);
    }
}

pub fn send_flyout_toggle(target: &str) {
    if SIDECAR_CONNECTED.load(Ordering::SeqCst) {
        let msg = json!({
            "type": "flyout_toggle",
            "target": target
        });
        let _ = send_ndjson_to_sidecar(&format!("{}\n", msg));
    }
}

pub fn send_flyout_close() {
    if SIDECAR_CONNECTED.load(Ordering::SeqCst) {
        let _ = send_ndjson_to_sidecar("{\"type\":\"flyout_close\"}\n");
    }
}

fn to_wide_null(s: &str) -> Vec<u16> {
    s.encode_utf16().chain(std::iter::once(0)).collect()
}

pub fn resolve_sidecar_binary_path() -> Option<PathBuf> {
    // In debug/dev builds, always prefer freshly built cpp-taskbar/build/gili-taskbar.exe over stale target/debug copies
    #[cfg(debug_assertions)]
    {
        let manifest_dev = Path::new(env!("CARGO_MANIFEST_DIR"))
            .parent()
            .map(|p| p.join("cpp-taskbar").join("build").join("gili-taskbar.exe"));
        if let Some(path) = manifest_dev {
            if path.is_file() {
                return Some(path);
            }
        }
    }

    if let Ok(exe_path) = std::env::current_exe() {
        if let Some(dir) = exe_path.parent() {
            let candidates = [
                dir.join("gili-taskbar.exe"),
                dir.join("gili-taskbar-x86_64-pc-windows-msvc.exe"),
                dir.join("binaries").join("gili-taskbar-x86_64-pc-windows-msvc.exe"),
            ];
            for c in candidates {
                if c.is_file() {
                    return Some(c);
                }
            }
            // Dev tree fallback walking up to repository root
            for ancestor in dir.ancestors().take(6) {
                let dev_bin = ancestor
                    .join("cpp-taskbar")
                    .join("build")
                    .join("gili-taskbar.exe");
                if dev_bin.is_file() {
                    return Some(dev_bin);
                }
            }
        }
    }

    let manifest_dev = Path::new(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .map(|p| p.join("cpp-taskbar").join("build").join("gili-taskbar.exe"));
    if let Some(path) = manifest_dev {
        if path.is_file() {
            return Some(path);
        }
    }
    None
}

fn ensure_kill_on_close_job() -> Option<HANDLE> {
    let existing = ACTIVE_JOB_HANDLE.load(Ordering::SeqCst);
    if existing != 0 {
        return Some(HANDLE(existing as *mut _));
    }

    unsafe {
        let job = CreateJobObjectW(None, PCWSTR::null()).ok()?;
        let mut info = JOBOBJECT_EXTENDED_LIMIT_INFORMATION::default();
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        let ok = SetInformationJobObject(
            job,
            JobObjectExtendedLimitInformation,
            &info as *const _ as *const _,
            std::mem::size_of::<JOBOBJECT_EXTENDED_LIMIT_INFORMATION>() as u32,
        );
        if ok.is_err() {
            let _ = CloseHandle(job);
            return None;
        }
        let raw = job.0 as isize;
        if ACTIVE_JOB_HANDLE
            .compare_exchange(0, raw, Ordering::SeqCst, Ordering::SeqCst)
            .is_ok()
        {
            Some(job)
        } else {
            let _ = CloseHandle(job);
            let stored = ACTIVE_JOB_HANDLE.load(Ordering::SeqCst);
            if stored != 0 {
                Some(HANDLE(stored as *mut _))
            } else {
                None
            }
        }
    }
}

fn assign_child_to_job(child: &Child) {
    if let Some(job) = ensure_kill_on_close_job() {
        let child_handle = HANDLE(child.as_raw_handle());
        unsafe {
            let _ = AssignProcessToJobObject(job, child_handle);
        }
    }
}

pub fn build_config_sync_ndjson(config: &Value, is_glass: bool, is_light: bool) -> String {
    let (eff_glass, eff_light, eff_opacity, eff_blur) =
        if crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
            crate::native_settings_sync::get_notch_theme_snapshot()
        } else {
            (is_glass, is_light, if is_glass { 0.78 } else { 1.0 }, if is_glass { 68.0 } else { 0.0 })
        };
    let msg = json!({
        "type": "config_sync",
        "config": config,
        "notchTheme": {
            "isLight": eff_light,
            "isTranslucent": eff_glass,
            "opacity": eff_opacity,
            "blur": eff_blur
        }
    });
    format!("{}\n", msg)
}

pub fn build_window_state_ndjson(
    monitor_id: &str,
    fullscreen: bool,
    window_overlap: bool,
    cursor_hit: bool,
    has_open_flyout: bool,
    active_flyout_target: &str,
) -> String {
    let msg = json!({
        "type": "window_state",
        "monitorId": monitor_id,
        "fullscreen": fullscreen,
        "windowOverlap": window_overlap,
        "cursorHit": cursor_hit,
        "hasOpenFlyout": has_open_flyout,
        "activeFlyoutTarget": active_flyout_target
    });
    format!("{}\n", msg)
}

pub fn build_apps_sync_ndjson(apps: &Value) -> String {
    let msg = json!({
        "type": "apps_sync",
        "apps": apps
    });
    format!("{}\n", msg)
}

pub fn build_telemetry_sync_ndjson(telemetry: &Value) -> String {
    let msg = json!({
        "type": "telemetry_sync",
        "telemetry": telemetry
    });
    format!("{}\n", msg)
}

pub fn build_modules_sync_ndjson(modules: &Value) -> String {
    let msg = json!({
        "type": "modules_sync",
        "modules": modules
    });
    format!("{}\n", msg)
}

pub fn build_audio_spectrum_ndjson(bands: &[f32], is_playing: bool) -> String {
    let msg = json!({
        "type": "audio_spectrum",
        "bands": bands,
        "isPlaying": is_playing
    });
    format!("{}\n", msg)
}

pub fn build_flyout_data_ndjson(target: &str, data: &Value) -> String {
    let msg = json!({
        "type": "flyout_data",
        "target": target,
        "data": data
    });
    format!("{}\n", msg)
}

pub fn build_popover_store_sync_ndjson(store: &Value) -> String {
    let msg = json!({
        "type": "popover_store_sync",
        "store": store
    });
    format!("{}\n", msg)
}

struct ScopedEvent(HANDLE);

impl ScopedEvent {
    fn new() -> Option<Self> {
        let h = unsafe { CreateEventW(None, true, false, PCWSTR::null()).ok()? };
        Some(Self(h))
    }
}

impl Drop for ScopedEvent {
    fn drop(&mut self) {
        if !self.0.is_invalid() && !self.0.0.is_null() {
            unsafe {
                let _ = CloseHandle(self.0);
            }
        }
    }
}

fn write_raw_pipe_locked(pipe: HANDLE, payload: &[u8], timeout_ms: u32) -> bool {
    if pipe.is_invalid() || pipe.0.is_null() {
        return false;
    }
    let Some(ev) = ScopedEvent::new() else {
        return false;
    };
    let mut offset = 0usize;
    while offset < payload.len() {
        unsafe {
            let _ = ResetEvent(ev.0);
        }
        let mut ov = OVERLAPPED {
            hEvent: ev.0,
            ..Default::default()
        };
        let mut written: u32 = 0;
        let ok = unsafe { WriteFile(pipe, Some(&payload[offset..]), Some(&mut written), Some(&mut ov)) };
        if ok.is_err() {
            if unsafe { GetLastError() } != ERROR_IO_PENDING {
                return false;
            }
            let wait = unsafe { WaitForSingleObject(ev.0, timeout_ms) };
            if wait.0 != 0 {
                unsafe {
                    let _ = CancelIoEx(pipe, Some(&ov));
                    let mut dummy: u32 = 0;
                    let _ = GetOverlappedResult(pipe, &ov, &mut dummy, true);
                }
                return false;
            }
            if unsafe { GetOverlappedResult(pipe, &ov, &mut written, false) }.is_err() {
                return false;
            }
        }
        if written == 0 {
            return false;
        }
        offset += written as usize;
    }
    true
}

pub fn send_ndjson_to_sidecar(line_with_newline: &str) -> bool {
    if crate::inproc_ui_host::is_inproc_active() {
        return crate::inproc_ui_host::send_inproc_line(line_with_newline);
    }
    let _guard = PIPE_WRITE_LOCK.lock().unwrap_or_else(|e| e.into_inner());
    let raw = ACTIVE_PIPE_HANDLE.load(Ordering::SeqCst);
    if raw == 0 {
        return false;
    }
    write_raw_pipe_locked(
        HANDLE(raw as *mut _),
        line_with_newline.as_bytes(),
        PIPE_WRITE_TIMEOUT_MS,
    )
}

pub(crate) fn handle_sidecar_incoming_line_pub(line: &str) {
    handle_sidecar_incoming_line(line);
}

fn handle_sidecar_incoming_line(line: &str) {
    let Ok(val) = serde_json::from_str::<Value>(line) else {
        return;
    };
    let msg_type = val.get("type").and_then(|v| v.as_str()).unwrap_or("");
    match msg_type {
        "hello" => {
            SIDECAR_CONNECTED.store(true, Ordering::SeqCst);
            // C++ DockWindow owns native Win32 AppBar reservation; clear any stale WebView AppBar
            crate::navbar_appbar::remove_all_appbars();
            let cfg_opt = LAST_CONFIG_SNAPSHOT
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .clone();
            if let Some(cfg) = cfg_opt {
                let (is_glass, is_light) = crate::window_backdrop::get_shared_theme_hint();
                let payload = build_config_sync_ndjson(&cfg, is_glass, is_light);
                let _ = send_ndjson_to_sidecar(&payload);
            }
            let apps_opt = LAST_APPS_SNAPSHOT
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .clone();
            if let Some(apps) = apps_opt {
                let _ = send_ndjson_to_sidecar(&build_apps_sync_ndjson(&apps));
            }
            let tel_opt = LAST_TELEMETRY_SNAPSHOT
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .clone();
            if let Some(tel) = tel_opt {
                let _ = send_ndjson_to_sidecar(&build_telemetry_sync_ndjson(&tel));
            }
            // Send persisted disk store BEFORE live Notch/OS modules so live state always wins on startup
            crate::taskbar_sidecar_store::push_store_to_sidecar();
            let mods_opt = crate::taskbar_sidecar_modules::get_merged_modules_array().or_else(|| {
                LAST_MODULES_SNAPSHOT
                    .lock()
                    .unwrap_or_else(|e| e.into_inner())
                    .clone()
            });
            if let Some(mods) = mods_opt {
                let _ = send_ndjson_to_sidecar(&build_modules_sync_ndjson(&mods));
            }
            crate::taskbar_sidecar_modules::ensure_native_os_feeder_started();
            crate::taskbar_sidecar_notch::on_sidecar_hello();
        }
        "bounds_sync" => {
            // C++ DockWindow manages its own per-monitor Win32 AppBar reservation directly;
            // do not register a second Rust AppBar on top of it (prevents 2x work-area shrink).
        }
        "inproc_exited" => {
            crate::inproc_ui_host::mark_inproc_exited();
            SIDECAR_CONNECTED.store(false, Ordering::SeqCst);
            SIDECAR_RUNNING.store(false, Ordering::SeqCst);
            crate::standby_window::native_bridge::on_sidecar_disconnected(SIDECAR_APP_HANDLE.get());
            crate::taskbar_flyout::sync_native_flyout_visibility(false, "");
            crate::navbar_appbar::remove_all_appbars();
            let reason = val
                .get("reason")
                .and_then(|v| v.as_str())
                .unwrap_or("unknown");
            if reason != "clean" && !SIDECAR_STOP_REQUESTED.load(Ordering::SeqCst) {
                let restarts = SIDECAR_RESTART_COUNT.fetch_add(1, Ordering::SeqCst) + 1;
                crate::crash_guard::append_crash_log(
                    "inproc_ui_host",
                    &format!(
                        "gili_ui.dll exited unexpectedly (reason={}, attempt={}/{})",
                        reason, restarts, MAX_AUTO_RESTARTS
                    ),
                );
                if restarts <= MAX_AUTO_RESTARTS {
                    if let Some(app) = SIDECAR_APP_HANDLE.get().cloned() {
                        let backoff_ms = 250u64 * (1u64 << (restarts - 1).min(4));
                        let _ = std::thread::Builder::new()
                            .name("gili_inproc_ui_recovery".into())
                            .spawn(move || {
                                std::thread::sleep(Duration::from_millis(backoff_ms));
                                if !SIDECAR_STOP_REQUESTED.load(Ordering::SeqCst) {
                                    let _ = start_taskbar_sidecar(&app);
                                }
                            });
                    }
                } else {
                    crate::crash_guard::append_crash_log(
                        "inproc_ui_host",
                        "max in-process UI restart attempts reached; restoring native Windows taskbar",
                    );
                    crate::taskbar_manager::set_taskbar_visible(true);
                }
            }
        }
        "apps_refresh_request" => {
            crate::taskbar_native_feeder::trigger_immediate_refresh();
        }
        "flyout_visibility" => {
            let open = val.get("open").and_then(|v| v.as_bool()).unwrap_or(false);
            let target = val.get("target").and_then(|v| v.as_str()).unwrap_or("");
            crate::taskbar_flyout::sync_native_flyout_visibility(open, target);
        }
        "flyout_request_data" => {
            let target = val
                .get("target")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .to_string();
            if !target.is_empty() {
                if let Some(app) = SIDECAR_APP_HANDLE.get().cloned() {
                    crate::taskbar_sidecar_flyouts::handle_flyout_request_data(app, target);
                }
            }
        }
        "flyout_action" => {
            if let Some(app) = SIDECAR_APP_HANDLE.get().cloned() {
                crate::taskbar_sidecar_flyouts::handle_flyout_action(app, val);
            }
        }
        "notch_action" => {
            if let Some(app) = SIDECAR_APP_HANDLE.get().cloned() {
                crate::taskbar_sidecar_notch::handle_notch_action(app, val);
            }
        }
        "popover_store_save" => {
            if let Some(store) = val.get("store").cloned() {
                let _ = crate::taskbar_sidecar_store::save_store(store);
            }
        }
        "flyout_trigger" => {
            let target = val
                .get("target")
                .and_then(|v| v.as_str())
                .unwrap_or("start");
            let norm = target.trim().to_ascii_lowercase();
            let handled_native = match norm.as_str() {
                "start" => {
                    crate::navbar_window::trigger_start_menu();
                    true
                }
                "search" => {
                    crate::navbar_window::trigger_windows_search();
                    true
                }
                "quicksettings" | "quick_settings" => {
                    crate::navbar_window::trigger_quick_settings();
                    true
                }
                "volume" => {
                    crate::navbar_window::trigger_volume_flyout();
                    true
                }
                "notificationscalendar" | "notifications_calendar" | "calendar" | "notifications" => {
                    crate::navbar_window::trigger_notification_center();
                    true
                }
                "tray" | "hiddentray" => {
                    if let Some(app) = SIDECAR_APP_HANDLE.get() {
                        crate::windows_tray_overflow::open_windows_tray_overflow_from_flyout(app.clone());
                    }
                    true
                }
                _ => false,
            };
            if handled_native {
                return;
            }
            let pos = val
                .get("anchorRect")
                .and_then(|r| r.get("position"))
                .or_else(|| val.get("position"))
                .and_then(|v| v.as_str())
                .unwrap_or("bottom")
                .to_string();
            let trigger_rect = val.get("triggerRect").map(|r| crate::taskbar_flyout::FlyoutTriggerRect {
                x: r.get("x").and_then(|v| v.as_f64()).unwrap_or(0.0),
                y: r.get("y").and_then(|v| v.as_f64()).unwrap_or(0.0),
                width: r.get("width").and_then(|v| v.as_f64()).unwrap_or(36.0),
                height: r.get("height").and_then(|v| v.as_f64()).unwrap_or(48.0),
            });
            if let Some(app) = SIDECAR_APP_HANDLE.get() {
                crate::taskbar_flyout::open_taskbar_flyout_internal(
                    app,
                    target,
                    trigger_rect,
                    Some(pos),
                    None,
                );
            }
        }
        "app_action" => {
            let action = val.get("action").and_then(|v| v.as_str()).unwrap_or("");
            let app_id = val.get("id").and_then(|v| v.as_str()).unwrap_or("").to_string();
            let app_name = val.get("name").and_then(|v| v.as_str()).unwrap_or("").to_string();
            let hwnd = val.get("hwnd").and_then(|v| v.as_i64()).unwrap_or(0) as isize;
            let lnk_path = val
                .get("lnkPath")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .to_string();
            let target_path = val
                .get("targetPath")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .to_string();
            let arguments = val
                .get("arguments")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .to_string();
            let pos = val
                .get("anchorRect")
                .and_then(|r| r.get("position"))
                .or_else(|| val.get("position"))
                .and_then(|v| v.as_str())
                .unwrap_or("bottom")
                .to_string();
            let anchor = val.get("anchorRect").map(|r| crate::window_dock_anim::DockAnchorRect {
                x: r.get("x").and_then(|v| v.as_f64()).unwrap_or(0.0),
                y: r.get("y").and_then(|v| v.as_f64()).unwrap_or(0.0),
                width: r.get("width").and_then(|v| v.as_f64()).unwrap_or(40.0),
                height: r.get("height").and_then(|v| v.as_f64()).unwrap_or(40.0),
                position: Some(pos),
            });

            match action {
                "activate_or_toggle" | "activate_only" if hwnd != 0 => {
                    crate::window_preview::clear_window_previews();
                    let activate_only = action == "activate_only";
                    if let Some(app) = SIDECAR_APP_HANDLE.get().cloned() {
                        tauri::async_runtime::spawn(async move {
                            let _ = crate::navbar_window::activate_or_toggle_window(
                                app, hwnd, anchor, Some(activate_only),
                            )
                            .await;
                            crate::taskbar_native_feeder::trigger_immediate_refresh();
                        });
                    }
                }
                "launch" | "new_instance" => {
                    if !lnk_path.is_empty() || !target_path.is_empty() {
                        tauri::async_runtime::spawn(async move {
                            let _ = crate::windows_pinned_apps::launch_pinned_app(
                                lnk_path,
                                target_path,
                                arguments,
                            )
                            .await;
                            crate::taskbar_native_feeder::trigger_immediate_refresh();
                            let _ = tauri::async_runtime::spawn_blocking(|| {
                                std::thread::sleep(Duration::from_millis(250));
                                crate::taskbar_native_feeder::trigger_immediate_refresh();
                            });
                        });
                    }
                }
                "close_hwnd" if hwnd != 0 => {
                    crate::window_preview::clear_window_previews();
                    crate::navbar_window::close_window_by_hwnd(hwnd);
                    crate::taskbar_native_feeder::trigger_immediate_refresh();
                }
                "close_all" => {
                    let mut hwnds = get_cached_app_hwnds(&app_id, &target_path, &lnk_path);
                    if hwnd != 0 && !hwnds.contains(&hwnd) {
                        hwnds.push(hwnd);
                    }
                    for h in hwnds {
                        crate::navbar_window::close_window_by_hwnd(h);
                    }
                    crate::taskbar_native_feeder::trigger_immediate_refresh();
                    if let Some(app) = SIDECAR_APP_HANDLE.get() {
                        let _ = app.emit("taskbar-sidecar-app-action", &val);
                    }
                }
                "pin" | "unpin" => {
                    if is_cpp_sidecar_mode() || crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
                        crate::taskbar_native_feeder::handle_sidecar_pin_action(
                            action,
                            &app_id,
                            &app_name,
                            &target_path,
                            &lnk_path,
                            &arguments,
                        );
                    }
                    if let Some(app) = SIDECAR_APP_HANDLE.get() {
                        let _ = app.emit("taskbar-sidecar-app-action", &val);
                    }
                }
                _ => {}
            }
        }
        "reorder_apps" => {
            if is_cpp_sidecar_mode() || crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
                crate::taskbar_native_feeder::handle_sidecar_reorder_apps(&val);
            }
            if let Some(app) = SIDECAR_APP_HANDLE.get() {
                let _ = app.emit("taskbar-sidecar-reorder-apps", &val);
            }
        }
        "module_action" => {
            if let Some(app) = SIDECAR_APP_HANDLE.get() {
                crate::taskbar_sidecar_modules::handle_sidecar_module_action(app, &val);
            }
        }
        "reorder_modules" => {
            if is_cpp_sidecar_mode() || crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
                crate::taskbar_native_feeder::handle_sidecar_reorder_modules(&val);
            } else if let Some(app) = SIDECAR_APP_HANDLE.get() {
                let _ = app.emit("taskbar-sidecar-reorder-modules", &val);
            }
        }
        "preview_request" => {
            let mode = val
                .get("action")
                .or_else(|| val.get("mode"))
                .and_then(|v| v.as_str())
                .unwrap_or("clear");
            if mode == "sync" {
                let slots: Vec<crate::window_preview::WindowPreviewSlotInput> = val
                    .get("slots")
                    .and_then(|v| v.as_array())
                    .map(|arr| {
                        arr.iter()
                            .filter_map(|s| {
                                Some(crate::window_preview::WindowPreviewSlotInput {
                                    hwnd: s.get("hwnd")?.as_i64()? as isize,
                                    x: s.get("x")?.as_f64()?,
                                    y: s.get("y")?.as_f64()?,
                                    width: s.get("width")?.as_f64()?,
                                    height: s.get("height")?.as_f64()?,
                                    corner_radius: Some(6.0),
                                })
                            })
                            .collect()
                    })
                    .unwrap_or_default();
                let _ = crate::window_preview::sync_window_previews_screen_rects(slots);
            } else {
                crate::window_preview::clear_window_previews();
            }
        }
        "standby_opened" => {
            crate::standby_window::native_bridge::handle_native_standby_opened(&val);
        }
        "standby_action" => {
            if let Some(app) = SIDECAR_APP_HANDLE.get() {
                crate::standby_window::native_bridge::handle_native_standby_action(app, &val);
            }
        }
        "standby_closed" => {
            if let Some(app) = SIDECAR_APP_HANDLE.get() {
                crate::standby_window::native_bridge::handle_native_standby_closed(app, &val);
            }
        }
        _ => {}
    }
}

fn create_duplex_pipe(pipe_name: &str) -> Result<HANDLE, String> {
    let wide = to_wide_null(pipe_name);
    let handle = unsafe {
        CreateNamedPipeW(
            PCWSTR(wide.as_ptr()),
            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            1,
            PIPE_BUFFER_BYTES,
            PIPE_BUFFER_BYTES,
            0,
            None,
        )
    };
    if handle == INVALID_HANDLE_VALUE || handle.0.is_null() {
        return Err(format!("CreateNamedPipeW failed: {:?}", unsafe { GetLastError() }));
    }
    Ok(handle)
}

fn connect_pipe_with_timeout(pipe: HANDLE, timeout_ms: u32) -> bool {
    let Some(ev) = ScopedEvent::new() else {
        return false;
    };
    let mut ov = OVERLAPPED {
        hEvent: ev.0,
        ..Default::default()
    };
    let res = unsafe { ConnectNamedPipe(pipe, Some(&mut ov)) };
    if res.is_ok() {
        return true;
    }
    let err = unsafe { GetLastError() };
    if err == ERROR_PIPE_CONNECTED {
        return true;
    }
    if err != ERROR_IO_PENDING {
        return false;
    }
    let wait = unsafe { WaitForSingleObject(ev.0, timeout_ms) };
    if wait.0 != 0 {
        unsafe {
            let _ = CancelIoEx(pipe, Some(&ov));
            let mut dummy: u32 = 0;
            let _ = GetOverlappedResult(pipe, &ov, &mut dummy, true);
        }
        return false;
    }
    let mut transferred: u32 = 0;
    unsafe { GetOverlappedResult(pipe, &ov, &mut transferred, false).is_ok() }
}

fn read_pipe_lines<F>(pipe: HANDLE, read_timeout_ms: u32, mut on_line: F)
where
    F: FnMut(&str) -> bool,
{
    let Some(ev) = ScopedEvent::new() else {
        return;
    };
    let mut buf = [0u8; 4096];
    let mut carry = Vec::<u8>::with_capacity(4096);

    loop {
        unsafe {
            let _ = ResetEvent(ev.0);
        }
        let mut ov = OVERLAPPED {
            hEvent: ev.0,
            ..Default::default()
        };
        let mut read_bytes: u32 = 0;
        let ok = unsafe { ReadFile(pipe, Some(&mut buf), Some(&mut read_bytes), Some(&mut ov)) };
        if ok.is_err() {
            if unsafe { GetLastError() } != ERROR_IO_PENDING {
                break;
            }
            let wait = unsafe { WaitForSingleObject(ev.0, read_timeout_ms) };
            if wait.0 != 0 {
                unsafe {
                    let _ = CancelIoEx(pipe, Some(&ov));
                    let mut dummy: u32 = 0;
                    let _ = GetOverlappedResult(pipe, &ov, &mut dummy, true);
                }
                break;
            }
            if unsafe { GetOverlappedResult(pipe, &ov, &mut read_bytes, false) }.is_err() {
                break;
            }
        }
        if read_bytes == 0 {
            break;
        }
        carry.extend_from_slice(&buf[..read_bytes as usize]);
        let mut start = 0usize;
        while let Some(rel_nl) = carry[start..].iter().position(|&b| b == b'\n') {
            let nl_idx = start + rel_nl;
            let mut slice = &carry[start..nl_idx];
            if slice.last() == Some(&b'\r') {
                slice = &slice[..slice.len() - 1];
            }
            if !slice.is_empty() {
                if let Ok(line) = std::str::from_utf8(slice) {
                    if !on_line(line) {
                        return;
                    }
                }
            }
            start = nl_idx + 1;
        }
        if start > 0 {
            carry.drain(..start);
        }
    }
}

fn spawn_sidecar_process(bin_path: &Path, pipe_name: &str) -> Result<Child, String> {
    let parent_pid = std::process::id().to_string();
    let mut args = vec!["--pipe", pipe_name, "--parent-pid", &parent_pid];
    if crate::taskbar_sidecar_notch::is_cpp_notch_mode() {
        args.push("--enable-notch");
    }
    let child = Command::new(bin_path)
        .args(&args)
        .creation_flags(CREATE_NO_WINDOW.0)
        .spawn()
        .map_err(|e| format!("Failed to spawn {}: {}", bin_path.display(), e))?;
    assign_child_to_job(&child);
    Ok(child)
}

pub fn start_taskbar_sidecar(app: &AppHandle) -> Result<(), String> {
    let _start_guard = SIDECAR_START_LOCK.lock().unwrap_or_else(|e| e.into_inner());
    let _ = SIDECAR_APP_HANDLE.set(app.clone());
    if SIDECAR_RUNNING.load(Ordering::SeqCst) {
        let inproc_dead = crate::inproc_ui_host::resolve_ui_dll_path().is_some()
            && !crate::inproc_ui_host::is_inproc_active();
        if !inproc_dead {
            return Ok(());
        }
        SIDECAR_CONNECTED.store(false, Ordering::SeqCst);
        SIDECAR_RUNNING.store(false, Ordering::SeqCst);
        crate::standby_window::native_bridge::on_sidecar_disconnected(SIDECAR_APP_HANDLE.get());
    }

    // Prefer single-process in-memory gili_ui.dll host (zero extra sidecar process in Task Manager)
    let enable_notch = crate::taskbar_sidecar_notch::is_cpp_notch_mode();
    if let Some(inproc_res) = crate::inproc_ui_host::try_start_inproc_ui(enable_notch) {
        inproc_res?;
        SIDECAR_STOP_REQUESTED.store(false, Ordering::SeqCst);
        SIDECAR_RUNNING.store(true, Ordering::SeqCst);
        return Ok(());
    }

    let bin_path = resolve_sidecar_binary_path()
        .ok_or_else(|| "gili-taskbar.exe not found (run cpp-taskbar/scripts/build.ps1 first)".to_string())?;

    SIDECAR_STOP_REQUESTED.store(false, Ordering::SeqCst);
    SIDECAR_RESTART_COUNT.store(0, Ordering::SeqCst);
    let session_gen = SIDECAR_SESSION_GEN.fetch_add(1, Ordering::SeqCst) + 1;
    SIDECAR_RUNNING.store(true, Ordering::SeqCst);

    std::thread::Builder::new()
        .name("gili_taskbar_sidecar_supervisor".into())
        .spawn(move || {
            let mut restarts = 0u32;
            while !SIDECAR_STOP_REQUESTED.load(Ordering::SeqCst)
                && SIDECAR_SESSION_GEN.load(Ordering::SeqCst) == session_gen
            {
                let pipe_name = format!(
                    r"\\.\pipe\gili-taskbar-{}-{}-{}",
                    std::process::id(),
                    session_gen,
                    restarts
                );
                let Ok(pipe) = create_duplex_pipe(&pipe_name) else {
                    break;
                };

                let mut child = match spawn_sidecar_process(&bin_path, &pipe_name) {
                    Ok(c) => c,
                    Err(_) => {
                        unsafe {
                            let _ = CloseHandle(pipe);
                        }
                        break;
                    }
                };
                SIDECAR_CHILD_PID.store(child.id(), Ordering::SeqCst);

                let connected = connect_pipe_with_timeout(pipe, 10_000);
                if connected {
                    ACTIVE_PIPE_HANDLE.store(pipe.0 as isize, Ordering::SeqCst);
                    read_pipe_lines(pipe, INFINITE, |line| {
                        handle_sidecar_incoming_line(line);
                        !SIDECAR_STOP_REQUESTED.load(Ordering::SeqCst)
                    });
                }

                {
                    let _cancel_guard = PIPE_CANCEL_LOCK.lock().unwrap_or_else(|e| e.into_inner());
                    let raw = ACTIVE_PIPE_HANDLE.swap(0, Ordering::SeqCst);
                    if raw != 0 {
                        unsafe {
                            let _ = CancelIoEx(HANDLE(raw as *mut _), None);
                        }
                    }
                }
                {
                    let _guard = PIPE_WRITE_LOCK.lock().unwrap_or_else(|e| e.into_inner());
                    unsafe {
                        let _ = DisconnectNamedPipe(pipe);
                        let _ = CloseHandle(pipe);
                    }
                }
                SIDECAR_CONNECTED.store(false, Ordering::SeqCst);
                SIDECAR_CHILD_PID.store(0, Ordering::SeqCst);
                crate::standby_window::native_bridge::on_sidecar_disconnected(SIDECAR_APP_HANDLE.get());
                crate::taskbar_flyout::sync_native_flyout_visibility(false, "");

                let _ = child.kill();
                let _ = child.wait();

                if SIDECAR_STOP_REQUESTED.load(Ordering::SeqCst)
                    || SIDECAR_SESSION_GEN.load(Ordering::SeqCst) != session_gen
                {
                    break;
                }

                restarts += 1;
                SIDECAR_RESTART_COUNT.store(restarts, Ordering::SeqCst);
                if restarts > MAX_AUTO_RESTARTS {
                    break;
                }
                let backoff_ms = 150u64 * (1u64 << (restarts - 1).min(4));
                std::thread::sleep(Duration::from_millis(backoff_ms));
            }
            if SIDECAR_SESSION_GEN.load(Ordering::SeqCst) == session_gen {
                SIDECAR_RUNNING.store(false, Ordering::SeqCst);
            }
        })
        .map_err(|e| format!("Failed to spawn sidecar supervisor thread: {}", e))?;

    Ok(())
}

pub fn stop_taskbar_sidecar() {
    SIDECAR_STOP_REQUESTED.store(true, Ordering::SeqCst);
    SIDECAR_SESSION_GEN.fetch_add(1, Ordering::SeqCst);
    if crate::inproc_ui_host::is_inproc_active() {
        crate::inproc_ui_host::stop_inproc_ui();
        SIDECAR_CONNECTED.store(false, Ordering::SeqCst);
        SIDECAR_RUNNING.store(false, Ordering::SeqCst);
        crate::standby_window::native_bridge::on_sidecar_disconnected(SIDECAR_APP_HANDLE.get());
        crate::taskbar_flyout::sync_native_flyout_visibility(false, "");
        crate::navbar_appbar::remove_all_appbars();
        return;
    }
    if let Ok(_write_guard) = PIPE_WRITE_LOCK.try_lock() {
        let raw = ACTIVE_PIPE_HANDLE.load(Ordering::SeqCst);
        if raw != 0 {
            let _ = write_raw_pipe_locked(
                HANDLE(raw as *mut _),
                b"{\"type\":\"shutdown\"}\n",
                PIPE_SHUTDOWN_WRITE_TIMEOUT_MS,
            );
        }
    }
    {
        let _cancel_guard = PIPE_CANCEL_LOCK.lock().unwrap_or_else(|e| e.into_inner());
        let raw = ACTIVE_PIPE_HANDLE.swap(0, Ordering::SeqCst);
        if raw != 0 {
            unsafe {
                let _ = CancelIoEx(HANDLE(raw as *mut _), None);
            }
        }
    }
    SIDECAR_CONNECTED.store(false, Ordering::SeqCst);
    SIDECAR_RUNNING.store(false, Ordering::SeqCst);
    crate::standby_window::native_bridge::on_sidecar_disconnected(SIDECAR_APP_HANDLE.get());
    crate::taskbar_flyout::sync_native_flyout_visibility(false, "");
    crate::navbar_appbar::remove_all_appbars();
}

pub fn cleanup_sidecar_on_exit() {
    stop_taskbar_sidecar();
    let job_raw = ACTIVE_JOB_HANDLE.swap(0, Ordering::SeqCst);
    if job_raw != 0 {
        unsafe {
            let _ = CloseHandle(HANDLE(job_raw as *mut _));
        }
    }
}

#[tauri::command]
pub fn get_taskbar_renderer_mode() -> String {
    if is_cpp_sidecar_mode() {
        TaskbarRendererMode::CppSidecar.as_str().to_string()
    } else {
        TaskbarRendererMode::WebviewLegacy.as_str().to_string()
    }
}

#[tauri::command]
pub fn set_taskbar_renderer_mode(app: AppHandle, mode: String) -> Result<String, String> {
    let parsed = TaskbarRendererMode::from_str(&mode)
        .ok_or_else(|| format!("Unsupported taskbar renderer mode: {}", mode))?;
    match parsed {
        TaskbarRendererMode::CppSidecar => {
            RENDERER_MODE_CPP.store(true, Ordering::SeqCst);
            start_taskbar_sidecar(&app)?;
        }
        TaskbarRendererMode::WebviewLegacy => {
            RENDERER_MODE_CPP.store(false, Ordering::SeqCst);
            stop_taskbar_sidecar();
        }
    }
    Ok(parsed.as_str().to_string())
}

#[tauri::command]
pub fn get_taskbar_sidecar_status() -> Value {
    json!({
        "mode": get_taskbar_renderer_mode(),
        "running": SIDECAR_RUNNING.load(Ordering::SeqCst),
        "connected": SIDECAR_CONNECTED.load(Ordering::SeqCst),
        "pid": SIDECAR_CHILD_PID.load(Ordering::SeqCst),
        "restarts": SIDECAR_RESTART_COUNT.load(Ordering::SeqCst),
        "binaryPath": resolve_sidecar_binary_path().map(|p| p.display().to_string()),
    })
}

#[tauri::command]
pub fn push_taskbar_sidecar_config(config: Value) {
    if config.get("enabled").is_some() {
        crate::taskbar_safety::sync_switches_from_navbar_config_value(&config);
    }
    if let Some(lang) = config.get("language").and_then(|v| v.as_str()) {
        crate::taskbar_sidecar_modules::set_sidecar_ui_language(lang);
    }
    *LAST_CONFIG_SNAPSHOT
        .lock()
        .unwrap_or_else(|e| e.into_inner()) = Some(config.clone());
    if SIDECAR_CONNECTED.load(Ordering::SeqCst) {
        let (is_glass, is_light) = crate::window_backdrop::get_shared_theme_hint();
        let payload = build_config_sync_ndjson(&config, is_glass, is_light);
        let _ = send_ndjson_to_sidecar(&payload);
    }
}

#[tauri::command]
pub fn push_taskbar_sidecar_window_state(
    monitor_id: String,
    fullscreen: bool,
    window_overlap: bool,
    cursor_hit: bool,
    has_open_flyout: bool,
    active_flyout_target: String,
) {
    if SIDECAR_CONNECTED.load(Ordering::SeqCst) {
        let payload = build_window_state_ndjson(
            &monitor_id,
            fullscreen,
            window_overlap,
            cursor_hit,
            has_open_flyout,
            &active_flyout_target,
        );
        let _ = send_ndjson_to_sidecar(&payload);
    }
}

#[tauri::command]
pub fn push_taskbar_sidecar_apps(apps: Value) {
    *LAST_APPS_SNAPSHOT
        .lock()
        .unwrap_or_else(|e| e.into_inner()) = Some(apps.clone());
    if SIDECAR_CONNECTED.load(Ordering::SeqCst) {
        let payload = build_apps_sync_ndjson(&apps);
        let _ = send_ndjson_to_sidecar(&payload);
    }
}

#[tauri::command]
pub fn push_taskbar_sidecar_telemetry(telemetry: Value) {
    *LAST_TELEMETRY_SNAPSHOT
        .lock()
        .unwrap_or_else(|e| e.into_inner()) = Some(telemetry.clone());
    if SIDECAR_CONNECTED.load(Ordering::SeqCst) {
        let payload = build_telemetry_sync_ndjson(&telemetry);
        let _ = send_ndjson_to_sidecar(&payload);
    }
}

#[tauri::command]
pub fn push_taskbar_sidecar_modules(modules: Value) {
    if let Some(arr) = modules.as_array() {
        crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(arr);
    } else {
        send_merged_modules_array(&modules);
    }
}

#[tauri::command]
pub fn push_taskbar_sidecar_audio_spectrum(bands: Vec<f32>, is_playing: bool) {
    if SIDECAR_CONNECTED.load(Ordering::SeqCst) {
        let payload = build_audio_spectrum_ndjson(&bands, is_playing);
        let _ = send_ndjson_to_sidecar(&payload);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_ndjson_config_sync_and_window_state_shapes() {
        let cfg = json!({
            "enabled": true,
            "shape": "anchored",
            "position": "bottom",
            "style": "liquid",
            "blur": 68,
            "opacity": 78
        });
        let cfg_line = build_config_sync_ndjson(&cfg, true, false);
        assert!(cfg_line.ends_with('\n'));
        let parsed: Value = serde_json::from_str(cfg_line.trim()).unwrap();
        assert_eq!(parsed["type"], "config_sync");
        assert_eq!(parsed["config"]["shape"], "anchored");
        assert_eq!(parsed["notchTheme"]["isTranslucent"], true);

        let state_line = build_window_state_ndjson("primary", true, false, false, false, "");
        let parsed_state: Value = serde_json::from_str(state_line.trim()).unwrap();
        assert_eq!(parsed_state["type"], "window_state");
        assert_eq!(parsed_state["fullscreen"], true);

        let apps_val = json!([
            {
                "id": "pinned_code",
                "name": "VS Code",
                "exeName": "Code.exe",
                "isPinned": true,
                "isRunning": true,
                "isActive": true,
                "windows": [{ "hwnd": 1001, "title": "island", "isActive": true, "isMinimized": false }]
            }
        ]);
        let apps_line = build_apps_sync_ndjson(&apps_val);
        let parsed_apps: Value = serde_json::from_str(apps_line.trim()).unwrap();
        assert_eq!(parsed_apps["type"], "apps_sync");
        assert_eq!(parsed_apps["apps"][0]["id"], "pinned_code");

        let tel_val = json!({
            "volume": 0.65,
            "muted": false,
            "wifiConnected": true,
            "batteryPresent": true,
            "batteryPercent": 88,
            "batteryCharging": true,
            "unreadNotifs": 2
        });
        let tel_line = build_telemetry_sync_ndjson(&tel_val);
        let parsed_tel: Value = serde_json::from_str(tel_line.trim()).unwrap();
        assert_eq!(parsed_tel["type"], "telemetry_sync");
        assert_eq!(parsed_tel["telemetry"]["batteryPercent"], 88);

        let mods_val = json!([
            { "id": "pomodoro", "primaryText": "17:40", "secondaryText": "Fokus 2/4", "progress": 0.7, "active": true }
        ]);
        let mods_line = build_modules_sync_ndjson(&mods_val);
        let parsed_mods: Value = serde_json::from_str(mods_line.trim()).unwrap();
        assert_eq!(parsed_mods["type"], "modules_sync");
        assert_eq!(parsed_mods["modules"][0]["id"], "pomodoro");

        let spec_line = build_audio_spectrum_ndjson(&[0.2, 0.5, 0.8], true);
        let parsed_spec: Value = serde_json::from_str(spec_line.trim()).unwrap();
        assert_eq!(parsed_spec["type"], "audio_spectrum");
        assert_eq!(parsed_spec["isPlaying"], true);
    }

    #[test]
    fn test_resolve_sidecar_binary_finds_built_dev_exe() {
        let path = resolve_sidecar_binary_path();
        assert!(
            path.is_some(),
            "Expected compiled dev sidecar at cpp-taskbar/build/gili-taskbar.exe"
        );
    }

    #[test]
    fn test_live_rust_to_cpp_named_pipe_roundtrip() {
        let bin = resolve_sidecar_binary_path().expect("gili-taskbar.exe must be built first");
        let pipe_name = format!(r"\\.\pipe\gili-taskbar-test-{}", std::process::id());
        let pipe = create_duplex_pipe(&pipe_name).expect("create test pipe");

        let mut child = spawn_sidecar_process(&bin, &pipe_name).expect("spawn sidecar");
        let connected = connect_pipe_with_timeout(pipe, 5_000);
        assert!(connected, "C++ sidecar failed to connect to Rust Named Pipe");

        let mut saw_hello = false;
        let mut saw_pong = false;
        let mut bounds_count = 0u32;
        let mut sent_apps = false;

        read_pipe_lines(pipe, 5_000, |line| {
            let val: Value = serde_json::from_str(line).expect("valid NDJSON from C++");
            match val["type"].as_str().unwrap_or("") {
                "hello" => {
                    saw_hello = true;
                    assert!(write_raw_pipe_locked(pipe, b"{\"type\":\"ping\",\"seq\":42}\n", 2_000));
                }
                "pong" => {
                    assert_eq!(val["seq"], 42);
                    saw_pong = true;
                    let cfg = json!({
                        "enabled": true,
                        "shape": "anchored",
                        "position": "bottom",
                        "style": "liquid",
                        "opacity": 78,
                        "blur": 68,
                        "taskbarHeight": 48,
                        "cornerRadius": 15
                    });
                    let payload = build_config_sync_ndjson(&cfg, true, false);
                    assert!(write_raw_pipe_locked(pipe, payload.as_bytes(), 2_000));
                }
                "bounds_sync" => {
                    assert_eq!(val["shape"], "anchored");
                    assert_eq!(val["isAnchored"], true);
                    bounds_count += 1;
                    if !sent_apps {
                        sent_apps = true;
                        let apps = json!([
                            { "id": "a1", "name": "Code", "isPinned": true, "isRunning": true, "isActive": true },
                            { "id": "a2", "name": "Chrome", "isPinned": true, "isRunning": false, "isActive": false },
                            { "id": "a3", "name": "Terminal", "isPinned": true, "isRunning": false, "isActive": false },
                            { "id": "a4", "name": "Explorer", "isPinned": true, "isRunning": false, "isActive": false },
                            { "id": "a5", "name": "Spotify", "isPinned": true, "isRunning": false, "isActive": false }
                        ]);
                        let tel = json!({
                            "volume": 0.8,
                            "muted": false,
                            "wifiConnected": true,
                            "batteryPresent": true,
                            "batteryPercent": 90,
                            "batteryCharging": false,
                            "unreadNotifs": 1
                        });
                        assert!(write_raw_pipe_locked(pipe, build_telemetry_sync_ndjson(&tel).as_bytes(), 2_000));
                        assert!(write_raw_pipe_locked(pipe, build_apps_sync_ndjson(&apps).as_bytes(), 2_000));
                    } else {
                        let _ = write_raw_pipe_locked(pipe, b"{\"type\":\"shutdown\"}\n", 2_000);
                        return false;
                    }
                }
                _ => {}
            }
            true
        });

        let status = child.wait().expect("wait for sidecar exit");
        unsafe {
            let _ = DisconnectNamedPipe(pipe);
            let _ = CloseHandle(pipe);
        }

        assert!(saw_hello, "expected hello handshake from C++");
        assert!(saw_pong, "expected pong(42) from C++");
        assert!(
            bounds_count >= 2,
            "expected initial + dynamic apps_sync bounds_sync from C++, got {}",
            bounds_count
        );
        assert!(status.success(), "expected clean 0 exit code on shutdown, got {:?}", status);
    }
}
