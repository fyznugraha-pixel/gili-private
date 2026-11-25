use gili_core::i18n::Language;
use gili_miniplayer::artwork::decode_artwork_from_thumbnail;
use gili_miniplayer::host::{MiniPlayerPlacement, NativeMiniPlayerAction, NativeMiniPlayerHost};
use gili_miniplayer::model::{
    DecodedBitmap, LyricLine, LyricsProvider, LyricsState, MiniPlayerLyrics, MiniPlayerMedia,
    MiniPlayerMode, MiniPlayerState, MiniPlayerTheme,
};
use serde::{Deserialize, Serialize};
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Mutex, OnceLock};
use tauri::{AppHandle, Emitter};
use tauri_plugin_clipboard_manager::ClipboardExt;

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
#[serde(default)]
pub struct NativeMiniPlayerPrefs {
    pub theme: Option<String>,
    pub language: Option<String>,
    pub fade_opacity: Option<f32>,
    pub provider: Option<String>,
    pub reduced_motion: Option<bool>,
}

#[derive(Default)]
struct CachedArtworkState {
    source_key: Option<String>,
    cover: Option<DecodedBitmap>,
    backdrop: Option<DecodedBitmap>,
    tint_hex: String,
}

static HOST: OnceLock<NativeMiniPlayerHost> = OnceLock::new();
static PREFS: OnceLock<Mutex<NativeMiniPlayerPrefs>> = OnceLock::new();
static ARTWORK_CACHE: OnceLock<Mutex<CachedArtworkState>> = OnceLock::new();
static ALWAYS_ON_TOP: AtomicBool = AtomicBool::new(true);
static CLOSING_SMOOTH: AtomicBool = AtomicBool::new(false);
static PENDING_RESET_ON_CLOSE: AtomicBool = AtomicBool::new(false);

fn host() -> &'static NativeMiniPlayerHost {
    HOST.get_or_init(|| NativeMiniPlayerHost::new(MiniPlayerState::default()))
}

fn prefs_file_path() -> PathBuf {
    let base = std::env::var("APPDATA").unwrap_or_else(|_| ".".to_string());
    PathBuf::from(base)
        .join("com.faiz.gili")
        .join("native_miniplayer_prefs.json")
}

fn load_prefs_from_disk() -> NativeMiniPlayerPrefs {
    std::fs::read_to_string(prefs_file_path())
        .ok()
        .and_then(|raw| serde_json::from_str::<NativeMiniPlayerPrefs>(&raw).ok())
        .unwrap_or_default()
}

fn save_prefs_to_disk(prefs: &NativeMiniPlayerPrefs) {
    let path = prefs_file_path();
    if let Some(parent) = path.parent() {
        let _ = std::fs::create_dir_all(parent);
    }
    if let Ok(json) = serde_json::to_string_pretty(prefs) {
        let _ = std::fs::write(path, json);
    }
}

fn prefs_store() -> &'static Mutex<NativeMiniPlayerPrefs> {
    PREFS.get_or_init(|| Mutex::new(load_prefs_from_disk()))
}

fn artwork_cache() -> &'static Mutex<CachedArtworkState> {
    ARTWORK_CACHE.get_or_init(|| {
        Mutex::new(CachedArtworkState {
            source_key: None,
            cover: None,
            backdrop: None,
            tint_hex: "#121216".to_string(),
        })
    })
}

pub fn is_native_visible() -> bool {
    HOST.get().map(|h| h.is_visible()).unwrap_or(false)
}

pub fn is_native_running() -> bool {
    HOST.get().map(|h| h.is_running()).unwrap_or(false)
}

pub fn destroy_native() {
    CLOSING_SMOOTH.store(false, Ordering::Release);
    PENDING_RESET_ON_CLOSE.store(false, Ordering::Release);
    if let Some(h) = HOST.get() {
        h.destroy();
    }
}

fn map_lyrics_state(raw: &str) -> LyricsState {
    match raw {
        "loading" => LyricsState::Loading,
        "synced" => LyricsState::Synced,
        "plain" => LyricsState::Plain,
        "instrumental" => LyricsState::Instrumental,
        "not_found" => LyricsState::NotFound,
        _ => LyricsState::Idle,
    }
}

fn sync_artwork_for_thumbnail(thumb: &Option<String>) -> (Option<DecodedBitmap>, Option<DecodedBitmap>, String) {
    let mut cache = artwork_cache().lock().unwrap_or_else(|e| e.into_inner());
    if cache.source_key == *thumb {
        return (
            cache.cover.clone(),
            cache.backdrop.clone(),
            if cache.tint_hex.is_empty() { "#121216".to_string() } else { cache.tint_hex.clone() },
        );
    }

    cache.source_key = thumb.clone();
    if let Some(ref raw) = thumb {
        if let Some(decoded) = decode_artwork_from_thumbnail(raw) {
            cache.cover = Some(decoded.cover.clone());
            cache.backdrop = Some(decoded.blurred_backdrop.clone());
            cache.tint_hex = decoded.dominant_hex.clone();
            return (Some(decoded.cover), Some(decoded.blurred_backdrop), decoded.dominant_hex);
        }
    }

    cache.cover = None;
    cache.backdrop = None;
    cache.tint_hex = "#121216".to_string();
    (None, None, "#121216".to_string())
}

fn populate_live_media_lyrics(st: &mut MiniPlayerState) {
    let m = crate::media_lyrics_store::get_current_media();
    let (cover, backdrop, tint_hex) = sync_artwork_for_thumbnail(&m.thumbnail);

    st.media = MiniPlayerMedia {
        title: m.title,
        artist: m.artist,
        album: m.album.unwrap_or_default(),
        thumbnail: m.thumbnail,
        is_playing: m.is_playing,
        position_sec: m.position,
        duration_sec: m.duration,
        playback_type: m.playback_type,
        app_id: m.app_id.unwrap_or_default(),
        can_seek: true,
    };
    st.cover_bitmap = cover;
    st.blurred_backdrop = backdrop;
    st.tint_hex = tint_hex;

    if let Some(l) = crate::media_lyrics_store::get_current_lyrics() {
        st.lyrics = MiniPlayerLyrics {
            state: map_lyrics_state(&l.state),
            synced: l.synced,
            lines: l
                .lines
                .into_iter()
                .map(|ln| LyricLine {
                    time: ln.time,
                    text: ln.text,
                })
                .collect(),
            plain_lyrics: l.plain_lyrics,
            offset_sec: l.offset,
        };
    } else {
        st.lyrics = MiniPlayerLyrics::default();
    }

    st.language = crate::settings_native_bridge::current_language();
    if let Ok(p) = prefs_store().lock() {
        if let Some(ref theme) = p.theme {
            st.theme = if theme == "liquid" {
                MiniPlayerTheme::Liquid
            } else {
                MiniPlayerTheme::Solid
            };
        }
        if let Some(ref lang) = p.language {
            st.language = if lang == "id" { Language::Id } else { Language::En };
        }
        if let Some(fade) = p.fade_opacity {
            st.fade_opacity = fade.clamp(0.1, 0.9);
        }
        if let Some(ref prov) = p.provider {
            st.provider = LyricsProvider::from_id(prov);
        }
        if let Some(rm) = p.reduced_motion {
            st.reduced_motion = rm;
        }
    }
}

fn compute_bottom_right_physical_placement() -> (MiniPlayerPlacement, f32) {
    let text_scale = crate::miniplayer_window::get_effective_miniplayer_scale() as f32;
    #[cfg(windows)]
    {
        use windows::Win32::Foundation::POINT;
        use windows::Win32::Graphics::Gdi::{
            GetMonitorInfoW, MonitorFromPoint, MONITORINFO, MONITOR_DEFAULTTOPRIMARY,
        };
        use windows::Win32::UI::HiDpi::{GetDpiForMonitor, MDT_EFFECTIVE_DPI};

        let mon = unsafe { MonitorFromPoint(POINT { x: 0, y: 0 }, MONITOR_DEFAULTTOPRIMARY) };
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        if unsafe { GetMonitorInfoW(mon, &mut mi).as_bool() } {
            let mut dpi_x: u32 = 96;
            let mut dpi_y: u32 = 96;
            let sf = if unsafe {
                GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &mut dpi_x, &mut dpi_y).is_ok()
            } && dpi_x >= 96
            {
                (dpi_x as f32 / 96.0).max(1.0)
            } else {
                1.0
            };
            let rc = mi.rcWork;
            let phys_w = (440.0 * text_scale * sf).round() as i32;
            let phys_h = (340.0 * text_scale * sf).round() as i32;
            let margin = (16.0 * sf).round() as i32;
            return (
                MiniPlayerPlacement {
                    x: rc.right - phys_w - margin,
                    y: rc.bottom - phys_h - margin,
                    width: phys_w.max(1),
                    height: phys_h.max(1),
                    always_on_top: ALWAYS_ON_TOP.load(Ordering::Acquire),
                },
                text_scale,
            );
        }
    }
    (
        MiniPlayerPlacement {
            x: 800,
            y: 500,
            width: (440.0 * text_scale).round() as i32,
            height: (340.0 * text_scale).round() as i32,
            always_on_top: ALWAYS_ON_TOP.load(Ordering::Acquire),
        },
        text_scale,
    )
}

pub fn show_or_toggle_native(app: &AppHandle, mode_str: &str) -> Result<bool, String> {
    if is_native_visible() && !CLOSING_SMOOTH.load(Ordering::Acquire) {
        CLOSING_SMOOTH.store(true, Ordering::Release);
        host().hide_smooth(false);
        crate::miniplayer_window::mark_open_flag(false);
        let _ = app.emit("miniplayer:visibility-changed", false);
        return Ok(false);
    }

    CLOSING_SMOOTH.store(false, Ordering::Release);
    PENDING_RESET_ON_CLOSE.store(false, Ordering::Release);
    let (placement, text_scale) = compute_bottom_right_physical_placement();
    let mut state = MiniPlayerState::default();
    state.mode = if mode_str == "card" {
        MiniPlayerMode::Card
    } else {
        MiniPlayerMode::Bar
    };
    state.is_pinned = ALWAYS_ON_TOP.load(Ordering::Acquire);
    populate_live_media_lyrics(&mut state);

    let app_cb = app.clone();
    host().show(placement, text_scale, Some(state), move |action| {
        handle_native_action(&app_cb, action);
    });
    crate::miniplayer_window::mark_open_flag(true);
    let _ = app.emit("miniplayer:visibility-changed", true);
    Ok(true)
}

pub fn close_native(app: &AppHandle) {
    if !is_native_visible() {
        CLOSING_SMOOTH.store(false, Ordering::Release);
        PENDING_RESET_ON_CLOSE.store(false, Ordering::Release);
        crate::miniplayer_window::mark_open_flag(false);
        let _ = app.emit("miniplayer:visibility-changed", false);
        return;
    }
    CLOSING_SMOOTH.store(true, Ordering::Release);
    PENDING_RESET_ON_CLOSE.store(true, Ordering::Release);
    host().hide_smooth(false);
    crate::miniplayer_window::mark_open_flag(false);
    let _ = app.emit("miniplayer:visibility-changed", false);
}

pub fn set_mode_native(mode: &str) {
    let parsed = if mode == "card" {
        MiniPlayerMode::Card
    } else {
        MiniPlayerMode::Bar
    };
    if let Some(h) = HOST.get() {
        h.update_state(|st| {
            st.mode = parsed;
            st.manual_scroll_y = None;
        });
    }
}

pub fn set_always_on_top_native(always_on_top: bool) {
    ALWAYS_ON_TOP.store(always_on_top, Ordering::Release);
    if let Some(h) = HOST.get() {
        h.set_always_on_top(always_on_top);
    }
}

pub fn reset_position_native() {
    if CLOSING_SMOOTH.load(Ordering::Acquire) {
        PENDING_RESET_ON_CLOSE.store(true, Ordering::Release);
        return;
    }
    if let Some(h) = HOST.get() {
        h.reset_bottom_right();
    }
}

pub fn resize_for_text_scale_native() {
    if let Some(h) = HOST.get() {
        if h.is_running() {
            let text_scale = crate::miniplayer_window::get_effective_miniplayer_scale() as f32;
            #[cfg(windows)]
            let sf = {
                use windows::Win32::Foundation::HWND;
                use windows::Win32::UI::HiDpi::GetDpiForWindow;
                let raw = h.hwnd_raw();
                if raw != 0 {
                    let dpi = unsafe { GetDpiForWindow(HWND(raw as *mut _)) };
                    if dpi >= 96 {
                        (dpi as f32 / 96.0).max(1.0)
                    } else {
                        1.0
                    }
                } else {
                    1.0
                }
            };
            #[cfg(not(windows))]
            let sf = 1.0_f32;
            let phys_w = (440.0 * text_scale * sf).round().max(1.0) as i32;
            let phys_h = (340.0 * text_scale * sf).round().max(1.0) as i32;
            h.resize_canvas(phys_w, phys_h, text_scale);
        }
    }
}

pub fn handle_fullscreen_native(app: &AppHandle, is_fullscreen: bool, is_open: &mut bool, was_open_fs: &mut bool) {
    let Some(h) = HOST.get() else {
        return;
    };
    if !h.is_running() {
        return;
    }
    if is_fullscreen {
        if *is_open {
            *was_open_fs = true;
            *is_open = false;
            CLOSING_SMOOTH.store(false, Ordering::Release);
            h.hide_immediate();
            let _ = app.emit("miniplayer:visibility-changed", false);
        }
    } else if *was_open_fs {
        *was_open_fs = false;
        *is_open = true;
        CLOSING_SMOOTH.store(false, Ordering::Release);
        let (placement, text_scale) = compute_bottom_right_physical_placement();
        let app_cb = app.clone();
        h.show_preserving_position(placement, text_scale, None, move |action| {
            handle_native_action(&app_cb, action);
        });
        let _ = app.emit("miniplayer:visibility-changed", true);
    }
}

pub fn notify_media_or_lyrics_changed() {
    let Some(h) = HOST.get() else {
        return;
    };
    if !h.is_running() {
        return;
    }
    h.update_state(|st| {
        populate_live_media_lyrics(st);
    });
}

pub fn notify_progress(position: f64, duration: f64) {
    let Some(h) = HOST.get() else {
        return;
    };
    if !h.is_visible() {
        return;
    }
    h.update_state(|st| {
        if st.scrub_position_sec.is_none() {
            st.media.position_sec = position;
            if duration > 0.0 {
                st.media.duration_sec = duration;
            }
        }
    });
}

fn handle_native_action(app: &AppHandle, action: NativeMiniPlayerAction) {
    match action {
        NativeMiniPlayerAction::ModeChanged(mode) => {
            let mode_str = match mode {
                MiniPlayerMode::Bar => "bar",
                MiniPlayerMode::Card => "card",
            };
            crate::miniplayer_window::set_mode_state_only(mode_str);
            let _ = app.emit("miniplayer:mode-changed", mode_str);
        }
        NativeMiniPlayerAction::ProviderChanged(prov) => {
            let id = prov.id().to_string();
            if let Ok(mut p) = prefs_store().lock() {
                p.provider = Some(id.clone());
                save_prefs_to_disk(&p);
            }
            let m = crate::media_lyrics_store::get_current_media();
            if !m.title.trim().is_empty() {
                crate::media_lyrics_store::spawn_native_lyrics_fetch(
                    app.clone(),
                    m.artist.clone(),
                    m.title.clone(),
                    id.clone(),
                    true,
                );
            }
            let _ = app.emit(
                "miniplayer:provider-changed",
                serde_json::json!({ "provider": id, "artist": m.artist, "title": m.title }),
            );
        }
        NativeMiniPlayerAction::RefreshLyricsRequested => {
            let m = crate::media_lyrics_store::get_current_media();
            let prov = prefs_store()
                .lock()
                .ok()
                .and_then(|p| p.provider.clone())
                .unwrap_or_else(|| "auto".to_string());
            if !m.title.trim().is_empty() {
                crate::media_lyrics_store::spawn_native_lyrics_fetch(
                    app.clone(),
                    m.artist.clone(),
                    m.title.clone(),
                    prov.clone(),
                    true,
                );
            }
            let _ = app.emit(
                "miniplayer:refresh-lyrics",
                serde_json::json!({ "provider": prov, "artist": m.artist, "title": m.title }),
            );
        }
        NativeMiniPlayerAction::OffsetChanged(offset) => {
            let m = crate::media_lyrics_store::get_current_media();
            if !m.title.is_empty() {
                let _ = crate::media_lyrics_store::set_lyrics_offset(
                    app.clone(),
                    m.artist,
                    m.title,
                    offset,
                );
            }
        }
        NativeMiniPlayerAction::PinChanged(pinned) => {
            set_always_on_top_native(pinned);
        }
        NativeMiniPlayerAction::ShareLyricsRequested => {
            let m = crate::media_lyrics_store::get_current_media();
            if let Some(l) = crate::media_lyrics_store::get_current_lyrics() {
                let quote = if l.synced && !l.lines.is_empty() {
                    let eff = m.position + l.offset + 0.12;
                    let mut active_idx: usize = 0;
                    for (i, ln) in l.lines.iter().enumerate() {
                        if eff >= ln.time {
                            active_idx = i;
                        } else {
                            break;
                        }
                    }
                    let start = active_idx.saturating_sub(1);
                    let end = (active_idx + 2).min(l.lines.len());
                    l.lines[start..end]
                        .iter()
                        .map(|ln| ln.text.trim())
                        .filter(|t| !t.is_empty())
                        .collect::<Vec<_>>()
                        .join("\n")
                } else {
                    l.plain_lyrics
                        .as_deref()
                        .unwrap_or("")
                        .lines()
                        .map(str::trim)
                        .filter(|t| !t.is_empty())
                        .take(4)
                        .collect::<Vec<_>>()
                        .join("\n")
                };
                if !quote.is_empty() {
                    let credit = if m.artist.trim().is_empty() {
                        m.title.clone()
                    } else {
                        format!("{} — {}", m.title, m.artist)
                    };
                    let formatted = format!("\"{quote}\"\n— {credit}");
                    let _ = app.clipboard().write_text(formatted);
                }
            }
            let _ = app.emit("miniplayer:share-lyrics", ());
        }
        NativeMiniPlayerAction::SeekRequested(pos) => {
            tauri::async_runtime::spawn(async move {
                let _ = crate::smtc_seek(pos).await;
            });
        }
        NativeMiniPlayerAction::ReturnToNotchRequested => {
            CLOSING_SMOOTH.store(true, Ordering::Release);
            PENDING_RESET_ON_CLOSE.store(true, Ordering::Release);
            let _ = app.emit("miniplayer:return-to-notch", ());
        }
        NativeMiniPlayerAction::DragProximityChanged { is_near, is_in_zone } => {
            let _ = app.emit(
                "miniplayer:drag-proximity",
                serde_json::json!({ "is_near": is_near, "is_in_zone": is_in_zone }),
            );
        }
        NativeMiniPlayerAction::Closed => {
            CLOSING_SMOOTH.store(false, Ordering::Release);
            if PENDING_RESET_ON_CLOSE.swap(false, Ordering::AcqRel) {
                if let Some(h) = HOST.get() {
                    h.reset_bottom_right();
                }
            }
            crate::miniplayer_window::mark_open_flag(false);
            let _ = app.emit("miniplayer:visibility-changed", false);
        }
        NativeMiniPlayerAction::WindowDestroyed => {
            CLOSING_SMOOTH.store(false, Ordering::Release);
            PENDING_RESET_ON_CLOSE.store(false, Ordering::Release);
            crate::miniplayer_window::mark_open_flag(false);
            let _ = app.emit("miniplayer:visibility-changed", false);
        }
    }
}

#[tauri::command]
pub fn sync_native_miniplayer_prefs(prefs: NativeMiniPlayerPrefs) {
    if let Ok(mut guard) = prefs_store().lock() {
        *guard = prefs.clone();
        save_prefs_to_disk(&guard);
    }
    notify_media_or_lyrics_changed();
}
