pub mod card_render;
pub mod export;
pub mod host;
pub mod offscreen_d2d;
pub mod offscreen_ops;
pub mod payload;
pub mod state;
pub mod studio_ui;

use std::sync::atomic::{AtomicBool, AtomicIsize, Ordering};
use std::sync::{Mutex, OnceLock};

use payload::{build_data_from_current_track, build_data_from_json};
use state::LyricsShareData;

static STARTED: AtomicBool = AtomicBool::new(false);
static OPEN: AtomicBool = AtomicBool::new(false);
static HOST_HWND: AtomicIsize = AtomicIsize::new(0);
static APP_HANDLE: OnceLock<Mutex<Option<tauri::AppHandle>>> = OnceLock::new();
static SHARE_DATA: OnceLock<Mutex<LyricsShareData>> = OnceLock::new();

pub fn set_app_handle(app: &tauri::AppHandle) {
    *APP_HANDLE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()) = Some(app.clone());
}

pub(crate) fn set_host_hwnd(raw: isize) {
    HOST_HWND.store(raw, Ordering::SeqCst);
}

pub(crate) fn is_open() -> bool {
    OPEN.load(Ordering::SeqCst)
}

pub(crate) fn snapshot_data() -> LyricsShareData {
    SHARE_DATA
        .get_or_init(|| Mutex::new(LyricsShareData::default()))
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
}

pub(crate) fn update_data(f: impl FnOnce(&mut LyricsShareData)) {
    let lock = SHARE_DATA.get_or_init(|| Mutex::new(LyricsShareData::default()));
    let mut g = lock.lock().unwrap_or_else(|e| e.into_inner());
    f(&mut g);
}

fn ensure_started() {
    if !STARTED.swap(true, Ordering::SeqCst) {
        host::start_host_thread();
    }
}

pub fn open_native_lyrics_share(payload: Option<serde_json::Value>) {
    ensure_started();
    OPEN.store(true, Ordering::SeqCst);
    std::thread::spawn(move || {
        let data = match payload {
            Some(v) => build_data_from_json(&v),
            None => build_data_from_current_track(),
        };
        update_data(|d| *d = data);
        host::post_sync(HOST_HWND.load(Ordering::SeqCst));
    });
    host::post_sync(HOST_HWND.load(Ordering::SeqCst));
}

pub fn open_current_track_lyrics_share() {
    open_native_lyrics_share(None);
}

pub fn close_native_lyrics_share() {
    OPEN.store(false, Ordering::SeqCst);
    host::post_sync(HOST_HWND.load(Ordering::SeqCst));
}

pub fn shutdown_native_lyrics_share() {
    OPEN.store(false, Ordering::SeqCst);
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
