use std::collections::HashMap;
use std::fs::{self, File};
use std::io::Read;
use std::path::PathBuf;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex, OnceLock};
use std::time::{Duration, SystemTime};
use tauri::{AppHandle, Emitter, Manager};

#[derive(serde::Serialize, serde::Deserialize, Clone, Debug, Default)]
pub struct MediaPayload {
    pub title: String,
    pub artist: String,
    pub album: Option<String>,
    pub thumbnail: Option<String>,
    pub duration: f64,
    pub position: f64,
    pub is_playing: bool,
    pub playback_type: i32,
    pub app_id: Option<String>,
    pub web_source: Option<String>,
    pub is_browser: bool,
}

#[derive(serde::Serialize, serde::Deserialize, Clone, Debug, Default, PartialEq)]
pub struct LyricWordPayload {
    pub time: f64,
    #[serde(default, skip_serializing_if = "Option::is_none", rename = "endTime")]
    pub end_time: Option<f64>,
    pub text: String,
}

#[derive(serde::Serialize, serde::Deserialize, Clone, Debug, Default, PartialEq)]
pub struct LyricLinePayload {
    pub time: f64,
    pub text: String,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub words: Option<Vec<LyricWordPayload>>,
}

#[derive(serde::Serialize, serde::Deserialize, Clone, Debug, Default)]
pub struct LyricsPayload {
    pub artist: String,
    pub title: String,
    // "loading" | "synced" | "plain" | "not_found" | "instrumental" | "empty"
    pub state: String,
    pub synced: bool,
    pub lines: Vec<LyricLinePayload>,
    pub plain_lyrics: Option<String>,
    pub provider: String,
    pub provider_name: String,
    pub offset: f64,
}

const CURRENT_LYRICS_CACHE_VERSION: u32 = 3;

#[derive(serde::Serialize, serde::Deserialize, Clone, Debug)]
struct CachedLyricsEntry {
    pub artist: String,
    pub title: String,
    pub state: String,
    pub synced: bool,
    pub lines: Vec<LyricLinePayload>,
    pub plain_lyrics: Option<String>,
    pub provider: String,
    pub provider_name: String,
    pub cached_at_secs: u64,
    #[serde(default)]
    pub cache_version: u32,
}

static CURRENT_MEDIA: OnceLock<Arc<Mutex<MediaPayload>>> = OnceLock::new();
static CURRENT_LYRICS: OnceLock<Arc<Mutex<Option<LyricsPayload>>>> = OnceLock::new();
static OFFSETS_CACHE: OnceLock<Arc<Mutex<HashMap<String, f64>>>> = OnceLock::new();
static OFFSETS_LOADED: OnceLock<Arc<Mutex<bool>>> = OnceLock::new();
static LYRICS_FETCH_SEQ: AtomicU64 = AtomicU64::new(0);

fn encode_query_param(raw: &str) -> String {
    let mut out = String::with_capacity(raw.len() * 2);
    for &b in raw.as_bytes() {
        if b.is_ascii_alphanumeric() || matches!(b, b'-' | b'_' | b'.' | b'~') {
            out.push(b as char);
        } else if b == b' ' {
            out.push_str("%20");
        } else {
            out.push_str(&format!("%{b:02X}"));
        }
    }
    out
}

pub fn parse_lrc_lines(raw: &str) -> Vec<LyricLinePayload> {
    let mut out = Vec::new();
    for line in raw.lines() {
        let mut rest = line.trim();
        let mut timestamps = Vec::new();
        while rest.starts_with('[') {
            let Some(end) = rest.find(']') else { break };
            let tag = &rest[1..end];
            if let Some((mm_s, ss_s)) = tag.split_once(':') {
                if let (Ok(mm), Ok(ss)) = (mm_s.trim().parse::<f64>(), ss_s.trim().parse::<f64>()) {
                    if mm.is_finite() && ss.is_finite() && mm >= 0.0 && ss >= 0.0 {
                        timestamps.push(mm * 60.0 + ss);
                    }
                }
            }
            rest = rest[end + 1..].trim_start();
        }
        if timestamps.is_empty() {
            continue;
        }
        let text = rest.trim().to_string();
        for time in timestamps {
            out.push(LyricLinePayload {
                time,
                text: text.clone(),
                words: None,
            });
        }
    }
    out.sort_by(|a, b| a.time.partial_cmp(&b.time).unwrap_or(std::cmp::Ordering::Equal));
    out
}

fn fetch_lrclib_lyrics_blocking(
    artist: &str,
    title: &str,
    provider: &str,
    offset: f64,
) -> LyricsPayload {
    let agent = ureq::AgentBuilder::new()
        .timeout(Duration::from_secs(7))
        .build();
    let get_url = format!(
        "https://lrclib.net/api/get?artist_name={}&track_name={}",
        encode_query_param(artist),
        encode_query_param(title)
    );
    let candidate = agent
        .get(&get_url)
        .set("User-Agent", "Gili-Native/5.2 (https://github.com/fyznugraha-pixel/notch-island)")
        .call()
        .ok()
        .and_then(|r| r.into_string().ok())
        .and_then(|s| serde_json::from_str::<serde_json::Value>(&s).ok())
        .or_else(|| {
            let q = if artist.trim().is_empty() {
                title.to_string()
            } else {
                format!("{artist} {title}")
            };
            let search_url = format!("https://lrclib.net/api/search?q={}", encode_query_param(&q));
            agent
                .get(&search_url)
                .set("User-Agent", "Gili-Native/5.2")
                .call()
                .ok()
                .and_then(|r| r.into_string().ok())
                .and_then(|s| serde_json::from_str::<serde_json::Value>(&s).ok())
                .and_then(|v| {
                    let arr = v.as_array()?;
                    arr.iter()
                        .find(|item| item["syncedLyrics"].as_str().is_some_and(|s| !s.trim().is_empty()))
                        .or_else(|| arr.first())
                        .cloned()
                })
        });

    let prov_id = if provider.trim().is_empty() {
        "lrclib".to_string()
    } else {
        provider.to_string()
    };

    if let Some(v) = candidate {
        if v["instrumental"].as_bool() == Some(true) {
            return LyricsPayload {
                artist: artist.to_string(),
                title: title.to_string(),
                state: "instrumental".to_string(),
                synced: false,
                lines: Vec::new(),
                plain_lyrics: None,
                provider: prov_id,
                provider_name: "LRCLIB".to_string(),
                offset,
            };
        }
        if let Some(synced_raw) = v["syncedLyrics"].as_str().filter(|s| !s.trim().is_empty()) {
            let lines = parse_lrc_lines(synced_raw);
            if !lines.is_empty() {
                return LyricsPayload {
                    artist: artist.to_string(),
                    title: title.to_string(),
                    state: "synced".to_string(),
                    synced: true,
                    lines,
                    plain_lyrics: v["plainLyrics"].as_str().map(|s| s.to_string()),
                    provider: prov_id,
                    provider_name: "LRCLIB".to_string(),
                    offset,
                };
            }
        }
        if let Some(plain) = v["plainLyrics"].as_str().filter(|s| !s.trim().is_empty()) {
            return LyricsPayload {
                artist: artist.to_string(),
                title: title.to_string(),
                state: "plain".to_string(),
                synced: false,
                lines: Vec::new(),
                plain_lyrics: Some(plain.to_string()),
                provider: prov_id,
                provider_name: "LRCLIB".to_string(),
                offset,
            };
        }
    }

    LyricsPayload {
        artist: artist.to_string(),
        title: title.to_string(),
        state: "not_found".to_string(),
        synced: false,
        lines: Vec::new(),
        plain_lyrics: None,
        provider: prov_id,
        provider_name: "LRCLIB".to_string(),
        offset,
    }
}

pub fn spawn_native_lyrics_fetch(
    app: AppHandle,
    artist: String,
    title: String,
    provider: String,
    force_refresh: bool,
) {
    if title.trim().is_empty() {
        return;
    }
    let seq = LYRICS_FETCH_SEQ.fetch_add(1, Ordering::SeqCst) + 1;
    let offset = get_song_offset(&app, &artist, &title);
    if force_refresh {
        remove_disk_cached_lyrics(&app, &artist, &title);
    }
    let loading = LyricsPayload {
        artist: artist.clone(),
        title: title.clone(),
        state: "loading".to_string(),
        synced: false,
        lines: Vec::new(),
        plain_lyrics: None,
        provider: provider.clone(),
        provider_name: String::new(),
        offset,
    };
    if let Ok(mut guard) = get_lyrics_store().lock() {
        *guard = Some(loading.clone());
    }
    let _ = app.emit("lyrics:update", loading);
    crate::miniplayer_native_bridge::notify_media_or_lyrics_changed();
    crate::notch_native_bridge::notify_media_changed();
    crate::standby_window::native_bridge::notify_media_changed();

    std::thread::Builder::new()
        .name("gili-native-lyrics-fetch".into())
        .spawn(move || {
            let result = fetch_lrclib_lyrics_blocking(&artist, &title, &provider, offset);
            if LYRICS_FETCH_SEQ.load(Ordering::Acquire) != seq {
                return;
            }
            let cur_media = get_current_media();
            if normalize_track_key(&cur_media.artist, &cur_media.title)
                != normalize_track_key(&artist, &title)
            {
                return;
            }
            let _ = save_disk_cached_lyrics(&app, &result);
            if let Ok(mut guard) = get_lyrics_store().lock() {
                *guard = Some(result.clone());
            }
            let _ = app.emit("lyrics:update", result);
            crate::miniplayer_native_bridge::notify_media_or_lyrics_changed();
            crate::notch_native_bridge::notify_media_changed();
            crate::standby_window::native_bridge::notify_media_changed();
        })
        .ok();
}

fn get_media_store() -> &'static Arc<Mutex<MediaPayload>> {
    CURRENT_MEDIA.get_or_init(|| Arc::new(Mutex::new(MediaPayload::default())))
}

fn get_lyrics_store() -> &'static Arc<Mutex<Option<LyricsPayload>>> {
    CURRENT_LYRICS.get_or_init(|| Arc::new(Mutex::new(None)))
}

fn get_offsets_store() -> &'static Arc<Mutex<HashMap<String, f64>>> {
    OFFSETS_CACHE.get_or_init(|| Arc::new(Mutex::new(HashMap::new())))
}

fn get_offsets_loaded_flag() -> &'static Arc<Mutex<bool>> {
    OFFSETS_LOADED.get_or_init(|| Arc::new(Mutex::new(false)))
}

pub fn normalize_track_key(artist: &str, title: &str) -> String {
    let a = artist.trim().to_lowercase();
    let t = title.trim().to_lowercase();
    if a.is_empty() {
        t
    } else {
        format!("{} - {}", a, t)
    }
}

fn track_key_to_filename(key: &str) -> String {
    let mut hash: u64 = 0xcbf29ce484222325;
    for b in key.bytes() {
        hash ^= b as u64;
        hash = hash.wrapping_mul(0x100000001b3);
    }
    let safe_prefix: String = key
        .chars()
        .filter(|c| c.is_ascii_alphanumeric() || *c == '_' || *c == '-')
        .take(20)
        .collect();
    format!("{}_{:016x}.json", safe_prefix, hash)
}

fn get_gili_app_dir(app: &AppHandle) -> PathBuf {
    if let Ok(dir) = app.path().app_data_dir() {
        return dir;
    }
    let base = std::env::var("APPDATA").unwrap_or_else(|_| ".".into());
    PathBuf::from(base).join("com.faiz.gili")
}

fn get_lyrics_cache_dir(app: &AppHandle) -> PathBuf {
    let dir = get_gili_app_dir(app).join("lyrics_cache");
    let _ = fs::create_dir_all(&dir);
    dir
}

fn get_lyrics_offsets_path(app: &AppHandle) -> PathBuf {
    let base = get_gili_app_dir(app);
    let _ = fs::create_dir_all(&base);
    base.join("lyrics_offsets.json")
}

fn ensure_offsets_loaded(app: &AppHandle) {
    let flag_arc = get_offsets_loaded_flag();
    let mut flag = flag_arc.lock().unwrap();
    if *flag {
        return;
    }
    let path = get_lyrics_offsets_path(app);
    let mut map: HashMap<String, f64> = HashMap::new();
    if path.exists() {
        if let Ok(mut file) = File::open(&path) {
            let mut content = String::new();
            if file.read_to_string(&mut content).is_ok() {
                if let Ok(parsed) = serde_json::from_str::<HashMap<String, f64>>(&content) {
                    map = parsed;
                }
            }
        }
    }
    let offsets_arc = get_offsets_store();
    let mut offsets = offsets_arc.lock().unwrap();
    *offsets = map;
    *flag = true;
}

pub fn get_song_offset(app: &AppHandle, artist: &str, title: &str) -> f64 {
    ensure_offsets_loaded(app);
    let key = normalize_track_key(artist, title);
    let offsets_arc = get_offsets_store();
    let offsets = offsets_arc.lock().unwrap_or_else(|e| e.into_inner());
    offsets
        .get(&key)
        .copied()
        .or_else(|| offsets.get("__global_default__").copied())
        .unwrap_or(0.0)
}

pub fn set_song_offset(app: &AppHandle, artist: &str, title: &str, offset: f64) -> Result<(), String> {
    ensure_offsets_loaded(app);
    let key = normalize_track_key(artist, title);
    let offsets_arc = get_offsets_store();
    {
        let mut offsets = offsets_arc.lock().unwrap_or_else(|e| e.into_inner());
        offsets.insert(key.clone(), offset);
        offsets.insert("__global_default__".to_string(), offset);
        let path = get_lyrics_offsets_path(app);
        if let Ok(json_str) = serde_json::to_string_pretty(&*offsets) {
            let _ = fs::write(path, json_str);
        }
    }

    // Update in-memory lyrics state if currently playing this track
    let lyrics_arc = get_lyrics_store();
    let mut guard = lyrics_arc.lock().unwrap();
    if let Some(ref mut cur) = *guard {
        if normalize_track_key(&cur.artist, &cur.title) == key {
            cur.offset = offset;
            let _ = app.emit("lyrics:update", cur.clone());
        }
    }

    Ok(())
}

const MAX_CACHE_ENTRIES: usize = 1000;
const MAX_CACHE_SIZE_BYTES: u64 = 25 * 1024 * 1024; // 25 MB

fn enforce_cache_limits(cache_dir: &PathBuf) {
    let Ok(entries) = fs::read_dir(cache_dir) else { return };
    let mut files = Vec::new();
    let mut total_size: u64 = 0;

    for entry in entries.flatten() {
        let path = entry.path();
        if path.is_file() {
            if let Ok(meta) = path.metadata() {
                let size = meta.len();
                total_size += size;
                let modified = meta.modified().unwrap_or(SystemTime::UNIX_EPOCH);
                files.push((path, modified, size));
            }
        }
    }

    if files.len() <= MAX_CACHE_ENTRIES && total_size <= MAX_CACHE_SIZE_BYTES {
        return;
    }

    // Sort by modified ascending (oldest first)
    files.sort_by_key(|(_, modified, _)| *modified);

    for (path, _, size) in files {
        if total_size <= (MAX_CACHE_SIZE_BYTES * 4 / 5) && fs::read_dir(cache_dir).map(|e| e.count()).unwrap_or(0) <= (MAX_CACHE_ENTRIES * 4 / 5) {
            break;
        }
        let _ = fs::remove_file(path);
        total_size = total_size.saturating_sub(size);
    }
}

pub fn remove_disk_cached_lyrics(app: &AppHandle, artist: &str, title: &str) {
    let key = normalize_track_key(artist, title);
    if key.is_empty() {
        return;
    }
    let filename = track_key_to_filename(&key);
    let path = get_lyrics_cache_dir(app).join(filename);
    if path.exists() {
        let _ = fs::remove_file(&path);
    }
}

pub fn get_disk_cached_lyrics(app: &AppHandle, artist: &str, title: &str) -> Option<LyricsPayload> {
    let key = normalize_track_key(artist, title);
    if key.is_empty() {
        return None;
    }
    let filename = track_key_to_filename(&key);
    let path = get_lyrics_cache_dir(app).join(filename);
    if !path.exists() {
        return None;
    }

    let content = fs::read_to_string(&path).ok()?;
    let entry: CachedLyricsEntry = serde_json::from_str(&content).ok()?;

    let is_valid = match entry.state.as_str() {
        "synced" | "plain" => !entry.lines.is_empty() || entry.plain_lyrics.as_ref().map(|s| !s.trim().is_empty()).unwrap_or(false),
        "instrumental" => true,
        _ => false,
    };

    if !is_valid {
        let _ = fs::remove_file(&path);
        return None;
    }

    let has_word_timings = entry
        .lines
        .iter()
        .any(|line| line.words.as_ref().is_some_and(|words| !words.is_empty()));
    if entry.cache_version < CURRENT_LYRICS_CACHE_VERSION
        && entry.state != "instrumental"
        && !has_word_timings
    {
        let _ = fs::remove_file(&path);
        return None;
    }

    let offset = get_song_offset(app, artist, title);

    Some(LyricsPayload {
        artist: entry.artist,
        title: entry.title,
        state: entry.state,
        synced: entry.synced,
        lines: entry.lines,
        plain_lyrics: entry.plain_lyrics,
        provider: entry.provider,
        provider_name: entry.provider_name,
        offset,
    })
}

pub fn save_disk_cached_lyrics(app: &AppHandle, payload: &LyricsPayload) -> Result<(), String> {
    let is_cacheable = match payload.state.as_str() {
        "synced" | "plain" => !payload.lines.is_empty() || payload.plain_lyrics.as_ref().map(|s| !s.trim().is_empty()).unwrap_or(false),
        "instrumental" => true,
        _ => false,
    };
    if !is_cacheable {
        return Ok(());
    }

    let key = normalize_track_key(&payload.artist, &payload.title);
    if key.is_empty() {
        return Ok(());
    }

    let cache_dir = get_lyrics_cache_dir(app);
    let filename = track_key_to_filename(&key);
    let path = cache_dir.join(filename);

    let now_secs = SystemTime::now()
        .duration_since(SystemTime::UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0);

    let entry = CachedLyricsEntry {
        artist: payload.artist.clone(),
        title: payload.title.clone(),
        state: payload.state.clone(),
        synced: payload.synced,
        lines: payload.lines.clone(),
        plain_lyrics: payload.plain_lyrics.clone(),
        provider: payload.provider.clone(),
        provider_name: payload.provider_name.clone(),
        cached_at_secs: now_secs,
        cache_version: CURRENT_LYRICS_CACHE_VERSION,
    };

    let serialized = serde_json::to_string(&entry).map_err(|e| e.to_string())?;
    fs::write(&path, serialized).map_err(|e| e.to_string())?;

    enforce_cache_limits(&cache_dir);
    Ok(())
}

pub fn on_media_state_changed(
    app: &AppHandle,
    title: &str,
    artist: &str,
    is_playing: bool,
    thumbnail: Option<String>,
    playback_type: i32,
    position: f64,
    duration: f64,
    is_browser: bool,
    app_id: Option<String>,
    web_source: Option<String>,
) {
    let new_media = MediaPayload {
        title: title.to_string(),
        artist: artist.to_string(),
        album: None,
        thumbnail: thumbnail.clone(),
        duration,
        position,
        is_playing,
        playback_type,
        app_id: app_id.clone(),
        web_source: web_source.clone(),
        is_browser,
    };

    let mut track_changed = false;
    {
        let media_arc = get_media_store();
        let mut guard = media_arc.lock().unwrap();
        if normalize_track_key(&guard.artist, &guard.title) != normalize_track_key(artist, title) {
            track_changed = true;
        }
        *guard = new_media.clone();
    }

    // Broadcast standard event media:update + backwards compat media-update
    let _ = app.emit("media:update", new_media.clone());
    let _ = app.emit("media-update", new_media);

    if track_changed {
        if title.trim().is_empty() {
            let empty_payload = LyricsPayload {
                artist: String::new(),
                title: String::new(),
                state: "empty".to_string(),
                synced: false,
                lines: Vec::new(),
                plain_lyrics: None,
                provider: String::new(),
                provider_name: String::new(),
                offset: 0.0,
            };
            let lyrics_arc = get_lyrics_store();
            let mut guard = lyrics_arc.lock().unwrap();
            *guard = Some(empty_payload.clone());
            let _ = app.emit("lyrics:update", empty_payload);
        } else {
            // Check disk cache first
            if let Some(cached) = get_disk_cached_lyrics(app, artist, title) {
                let lyrics_arc = get_lyrics_store();
                let mut guard = lyrics_arc.lock().unwrap();
                *guard = Some(cached.clone());
                let _ = app.emit("lyrics:update", cached);
            } else {
                // Not in cache, emit loading state so coordinator fetches it
                let offset = get_song_offset(app, artist, title);
                let loading_payload = LyricsPayload {
                    artist: artist.to_string(),
                    title: title.to_string(),
                    state: "loading".to_string(),
                    synced: false,
                    lines: Vec::new(),
                    plain_lyrics: None,
                    provider: String::new(),
                    provider_name: String::new(),
                    offset,
                };
                let lyrics_arc = get_lyrics_store();
                let mut guard = lyrics_arc.lock().unwrap();
                *guard = Some(loading_payload.clone());
                drop(guard);
                let _ = app.emit("lyrics:update", loading_payload);
                if crate::native_flags::is_native_notch_enabled()
                    || crate::native_flags::is_native_miniplayer_enabled()
                {
                    spawn_native_lyrics_fetch(
                        app.clone(),
                        artist.to_string(),
                        title.to_string(),
                        "auto".to_string(),
                        false,
                    );
                }
            }
        }
    }
    crate::miniplayer_native_bridge::notify_media_or_lyrics_changed();
    crate::notch_native_bridge::notify_media_changed();
    crate::standby_window::native_bridge::notify_media_changed();
}

pub fn on_media_progress(app: &AppHandle, position: f64, duration: f64) {
    {
        let media_arc = get_media_store();
        let mut guard = media_arc.lock().unwrap();
        guard.position = position;
        guard.duration = duration;
    }

    #[derive(serde::Serialize, Clone)]
    struct ProgressPayload {
        position: f64,
        duration: f64,
    }

    let payload = ProgressPayload { position, duration };
    let _ = app.emit("media:progress", payload.clone());
    let _ = app.emit("media-progress", payload);
    crate::miniplayer_native_bridge::notify_progress(position, duration);
    crate::notch_native_bridge::notify_progress(position, duration);
    crate::standby_window::native_bridge::notify_media_changed();
}

// --- Tauri Commands ---

#[tauri::command]
pub fn get_current_media() -> MediaPayload {
    let media_arc = get_media_store();
    let guard = media_arc.lock().unwrap();
    guard.clone()
}

#[tauri::command]
pub fn get_current_lyrics() -> Option<LyricsPayload> {
    let lyrics_arc = get_lyrics_store();
    let guard = lyrics_arc.lock().unwrap();
    guard.clone()
}

#[tauri::command]
pub fn get_lyrics_offset(app: AppHandle, artist: String, title: String) -> f64 {
    get_song_offset(&app, &artist, &title)
}

#[tauri::command]
pub fn set_lyrics_offset(app: AppHandle, artist: String, title: String, offset: f64) -> Result<(), String> {
    set_song_offset(&app, &artist, &title, offset)?;
    {
        let lyrics_arc = get_lyrics_store();
        let mut guard = lyrics_arc.lock().unwrap();
        if let Some(ref mut payload) = *guard {
            if payload.artist.eq_ignore_ascii_case(&artist) && payload.title.eq_ignore_ascii_case(&title) {
                payload.offset = offset;
                let clone = payload.clone();
                drop(guard);
                let _ = app.emit("lyrics:update", clone);
            }
        }
    }
    let _ = app.emit("lyrics:offset-changed", offset);
    crate::miniplayer_native_bridge::notify_media_or_lyrics_changed();
    crate::notch_native_bridge::notify_media_changed();
    Ok(())
}

#[tauri::command]
pub fn store_lyrics_result(app: AppHandle, mut payload: LyricsPayload) -> Result<(), String> {
    // Ensure per-song offset is attached from persistent store
    payload.offset = get_song_offset(&app, &payload.artist, &payload.title);

    // Save to disk cache
    let _ = save_disk_cached_lyrics(&app, &payload);

    // Guard against stale async fetch completing after rapid track skip
    let is_current_track = {
        let media_arc = get_media_store();
        let guard = media_arc.lock().unwrap();
        normalize_track_key(&guard.artist, &guard.title)
            == normalize_track_key(&payload.artist, &payload.title)
    };
    if !is_current_track {
        return Ok(());
    }

    // Update in-memory store
    {
        let lyrics_arc = get_lyrics_store();
        let mut guard = lyrics_arc.lock().unwrap();
        *guard = Some(payload.clone());
    }

    // Broadcast lyrics:update to all windows
    let _ = app.emit("lyrics:update", payload);
    crate::miniplayer_native_bridge::notify_media_or_lyrics_changed();
    crate::notch_native_bridge::notify_media_changed();
    Ok(())
}

#[tauri::command]
pub fn broadcast_lyrics_loading(
    app: AppHandle,
    artist: String,
    title: String,
    provider: Option<String>,
) -> Result<(), String> {
    remove_disk_cached_lyrics(&app, &artist, &title);
    let offset = get_song_offset(&app, &artist, &title);
    let req_provider = provider.unwrap_or_default();
    let payload = LyricsPayload {
        artist,
        title,
        state: "loading".to_string(),
        synced: false,
        lines: Vec::new(),
        plain_lyrics: None,
        provider: req_provider,
        provider_name: String::new(),
        offset,
    };
    {
        let lyrics_arc = get_lyrics_store();
        let mut guard = lyrics_arc.lock().unwrap();
        *guard = Some(payload.clone());
    }
    let _ = app.emit("lyrics:update", payload);
    crate::miniplayer_native_bridge::notify_media_or_lyrics_changed();
    Ok(())
}

#[tauri::command]
pub fn clear_lyrics_disk_cache(app: AppHandle) -> Result<(), String> {
    let dir = get_lyrics_cache_dir(&app);
    if let Ok(entries) = fs::read_dir(dir) {
        for entry in entries.flatten() {
            let _ = fs::remove_file(entry.path());
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn deserializes_legacy_line_without_words() {
        let legacy_json = r#"{"time":12.34,"text":"Hello world"}"#;
        let line: LyricLinePayload = serde_json::from_str(legacy_json).expect("legacy line json");
        assert_eq!(line.time, 12.34);
        assert_eq!(line.text, "Hello world");
        assert!(line.words.is_none());
    }

    #[test]
    fn round_trips_word_timed_line_with_camel_case_end_time() {
        let line = LyricLinePayload {
            time: 10.0,
            text: "Never gonna".to_string(),
            words: Some(vec![
                LyricWordPayload {
                    time: 10.0,
                    end_time: Some(10.45),
                    text: "Never ".to_string(),
                },
                LyricWordPayload {
                    time: 10.45,
                    end_time: None,
                    text: "gonna".to_string(),
                },
            ]),
        };
        let encoded = serde_json::to_string(&line).expect("serialize word line");
        assert!(encoded.contains(r#""endTime":10.45"#));
        assert!(!encoded.contains(r#""endTime":null"#));
        let decoded: LyricLinePayload = serde_json::from_str(&encoded).expect("deserialize word line");
        assert_eq!(decoded, line);
    }

    #[test]
    fn legacy_cached_entry_defaults_cache_version_to_zero() {
        let legacy = r#"{
            "artist":"The Weeknd",
            "title":"Blinding Lights",
            "state":"synced",
            "synced":true,
            "lines":[{"time":12.0,"text":"Yeah"}],
            "plain_lyrics":null,
            "provider":"lrclib",
            "provider_name":"LRCLIB",
            "cached_at_secs":1700000000
        }"#;
        let entry: CachedLyricsEntry = serde_json::from_str(legacy).expect("legacy cache entry");
        assert_eq!(entry.cache_version, 0);
    }

    #[test]
    fn parse_lrc_lines_handles_multi_timestamps_and_sorting() {
        let raw = "[01:02.50][00:12.34]Chorus line\n[00:05.00]Intro\n[ar:Artist]\n";
        let lines = parse_lrc_lines(raw);
        assert_eq!(lines.len(), 3);
        assert!((lines[0].time - 5.0).abs() < 0.01);
        assert_eq!(lines[0].text, "Intro");
        assert!((lines[1].time - 12.34).abs() < 0.01);
        assert_eq!(lines[1].text, "Chorus line");
        assert!((lines[2].time - 62.50).abs() < 0.01);
        assert_eq!(lines[2].text, "Chorus line");
    }
}
