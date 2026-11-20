pub mod host;
pub mod layout;
pub mod renderer;

use std::sync::atomic::{AtomicBool, AtomicIsize, Ordering};
use std::sync::{Mutex, OnceLock};

use crate::media_lyrics_store::{
    get_current_lyrics, get_current_media, set_current_lyrics, set_song_offset, LyricsPayload,
};
use crate::native_services::lyrics_fetcher::fetch_lrclib_lyrics;
use crate::widget_state::subscribe_state_changed;

static STARTED: AtomicBool = AtomicBool::new(false);
static OPEN: AtomicBool = AtomicBool::new(false);
static HOST_HWND: AtomicIsize = AtomicIsize::new(0);
static APP_HANDLE: OnceLock<Mutex<Option<tauri::AppHandle>>> = OnceLock::new();

pub fn set_app_handle(app: &tauri::AppHandle) {
    *APP_HANDLE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()) = Some(app.clone());
}

pub(crate) fn get_app_handle() -> Option<tauri::AppHandle> {
    APP_HANDLE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()).clone()
}

pub(crate) fn set_host_hwnd(raw: isize) { HOST_HWND.store(raw, Ordering::SeqCst); }

pub fn init_native_miniplayer(app: Option<&tauri::AppHandle>) {
    if let Some(a) = app { set_app_handle(a); }
    if !STARTED.swap(true, Ordering::SeqCst) {
        subscribe_state_changed(notify_miniplayer_state_changed);
        host::start_host_thread();
    } else {
        notify_miniplayer_state_changed();
    }
}

pub fn show_native_miniplayer() {
    init_native_miniplayer(None);
    OPEN.store(true, Ordering::SeqCst);
    notify_miniplayer_state_changed();
}

pub fn hide_native_miniplayer() {
    OPEN.store(false, Ordering::SeqCst);
    notify_miniplayer_state_changed();
}

pub fn toggle_native_miniplayer() -> bool {
    let next = !OPEN.load(Ordering::SeqCst);
    if next { show_native_miniplayer(); } else { hide_native_miniplayer(); }
    next
}

pub fn is_native_miniplayer_open() -> bool { OPEN.load(Ordering::SeqCst) }

pub fn notify_miniplayer_state_changed() { host::post_sync(HOST_HWND.load(Ordering::SeqCst)); }

pub fn shutdown_native_miniplayer() {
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

pub(crate) fn return_to_notch() {
    hide_native_miniplayer();
    crate::native_notch::expand_native_notch(Some("media_expanded"));
}

pub(crate) fn update_lyrics_offset(delta: Option<f64>) {
    let m = get_current_media();
    let mut l = get_current_lyrics().unwrap_or_default();
    let next = delta.map_or(0.0, |d| ((l.offset + d) * 10.0).round() / 10.0).clamp(-5.0, 5.0);
    l.offset = next;
    set_current_lyrics(l);
    if let Some(app) = get_app_handle() {
        let _ = set_song_offset(&app, &m.artist, &m.title, next);
    }
}

pub(crate) fn trigger_lyrics_refresh() {
    let m = get_current_media();
    if m.title.trim().is_empty() { return; }
    std::thread::spawn(move || {
        let payload = fetch_lrclib_lyrics(&m.artist, &m.title, m.duration).unwrap_or_else(|| LyricsPayload {
            artist: m.artist, title: m.title, state: "not_found".into(),
            provider: "lrclib".into(), provider_name: "LRCLIB".into(), ..Default::default()
        });
        set_current_lyrics(payload);
        notify_miniplayer_state_changed();
    });
}
