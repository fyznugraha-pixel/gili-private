use std::collections::HashMap;
use std::io::Cursor;
use std::time::Duration;

use base64::{engine::general_purpose::STANDARD, Engine as _};
use image::imageops::FilterType;
use serde_json::Value;

use crate::media_lyrics_store::{get_current_lyrics, get_current_media};
use crate::native_miniplayer::layout::{find_active_lyric_index, BASE_LYRICS_OFFSET};

use super::state::{fallback_palettes, pal, BgBlurMode, CardPalette, LyricsShareData, MAX_SELECTED_LINES};

pub fn build_data_from_current_track() -> LyricsShareData {
    let media = get_current_media();
    let lyrics = get_current_lyrics();
    let (mut lines, mut active_idx) = (Vec::new(), -1isize);
    if let Some(ref lyr) = lyrics {
        if !lyr.lines.is_empty() {
            lines = lyr.lines.iter().map(|l| l.text.trim().to_string()).filter(|s| !s.is_empty()).collect();
            if lyr.synced {
                let eff = media.position + lyr.offset + BASE_LYRICS_OFFSET;
                if let Some(idx) = find_active_lyric_index(&lyr.lines, eff) { active_idx = idx as isize; }
            }
        } else if let Some(ref plain) = lyr.plain_lyrics {
            lines = plain.lines().map(|s| s.trim().to_string()).filter(|s| !s.is_empty()).collect();
        }
    }
    let selected_indices = default_selected_indices(&lines, active_idx);
    let art_raw = media.thumbnail.clone().filter(|s| !s.trim().is_empty());
    let (artwork_b64, palettes, blur_cache) = resolve_artwork_bundle(art_raw.as_deref());
    LyricsShareData { title: media.title, artist: media.artist, album: media.album, artwork_b64, lines, selected_indices, palettes, blur_cache }
}

pub fn build_data_from_json(val: &Value) -> LyricsShareData {
    let title = val.get("title").and_then(|v| v.as_str()).unwrap_or("").to_string();
    let artist = val.get("artist").and_then(|v| v.as_str()).unwrap_or("").to_string();
    let album = val.get("album").and_then(|v| v.as_str()).map(str::to_string);
    let art_raw = val.get("artworkUrl").or_else(|| val.get("thumbnail")).and_then(|v| v.as_str()).map(str::to_string);
    let lines: Vec<String> = val.get("lines").and_then(|v| v.as_array()).map(|arr| {
        arr.iter().filter_map(|i| i.as_str().or_else(|| i.get("text").and_then(|t| t.as_str())).map(|s| s.trim().to_string())).filter(|s| !s.is_empty()).collect()
    }).unwrap_or_default();
    let mut selected_indices: Vec<usize> = val.get("selectedIndices").and_then(|v| v.as_array()).map(|arr| {
        arr.iter().filter_map(|v| v.as_u64().map(|n| n as usize)).filter(|&i| i < lines.len()).take(MAX_SELECTED_LINES).collect()
    }).unwrap_or_default();
    if selected_indices.is_empty() { selected_indices = default_selected_indices(&lines, -1); }
    let (artwork_b64, palettes, blur_cache) = resolve_artwork_bundle(art_raw.as_deref());
    LyricsShareData { title, artist, album, artwork_b64, lines, selected_indices, palettes, blur_cache }
}

pub fn default_selected_indices(lines: &[String], active_idx: isize) -> Vec<usize> {
    if lines.is_empty() { return Vec::new(); }
    let start = if active_idx >= 0 { (active_idx as usize).min(lines.len() - 1) } else { 0 };
    (start..(start + 2).min(lines.len())).collect()
}

pub fn toggle_line_selection(current: &mut Vec<usize>, idx: usize) {
    if let Some(pos) = current.iter().position(|&x| x == idx) {
        if current.len() > 1 { current.remove(pos); }
    } else if current.len() < MAX_SELECTED_LINES {
        current.push(idx);
        current.sort_unstable();
    }
}

pub fn extract_palettes_from_b64(data_uri_or_b64: &str) -> Vec<CardPalette> {
    let b64 = data_uri_or_b64.trim().find(";base64,").map_or(data_uri_or_b64.trim(), |i| &data_uri_or_b64.trim()[i + 8..]);
    let Ok(bytes) = STANDARD.decode(b64) else { return fallback_palettes(); };
    let Ok(img) = image::ImageReader::new(Cursor::new(&bytes)).with_guessed_format().and_then(|r| r.decode().map_err(|e| std::io::Error::new(std::io::ErrorKind::Other, e))) else { return fallback_palettes(); };
    let small = img.resize_exact(24, 24, FilterType::Triangle).to_rgba8();
    let (mut best_vivid, mut best_score) = (None::<[f32; 3]>, -1.0f32);
    let (mut sr, mut sg, mut sb, mut cnt) = (0.0f32, 0.0f32, 0.0f32, 0.0f32);
    for px in small.pixels() {
        if px[3] < 200 { continue; }
        let [r, g, b] = [px[0] as f32, px[1] as f32, px[2] as f32];
        let (max, min) = (r.max(g).max(b), r.min(g).min(b));
        let chroma = max - min;
        if max > 20.0 && min < 240.0 { sr += r; sg += g; sb += b; cnt += 1.0; }
        let score = chroma * (1.0 - ((r + g + b) / 765.0 - 0.52).abs());
        if chroma > 18.0 && score > best_score { best_score = score; best_vivid = Some([r, g, b]); }
    }
    if cnt == 0.0 && best_vivid.is_none() { return fallback_palettes(); }
    let avg = if cnt > 0.0 { [sr / cnt, sg / cnt, sb / cnt] } else { best_vivid.unwrap_or([56.0, 130.0, 246.0]) };
    let v = best_vivid.unwrap_or(avg);
    let ds = (86.0 / avg[0].max(avg[1]).max(avg[2]).max(1.0)).min(0.68);
    let d = [(avg[0] * ds).max(22.0) as u8, (avg[1] * ds).max(22.0) as u8, (avg[2] * ds).max(28.0) as u8];
    let br = [(v[0] * 1.1 + 26.0).min(245.0) as u8, (v[1] * 1.1 + 26.0).min(245.0) as u8, (v[2] * 1.1 + 26.0).min(245.0) as u8];
    vec![
        pal("vibrant", "Vibrant", [v[0] as u8, v[1] as u8, v[2] as u8], [(v[0] * 0.58) as u8, (v[1] * 0.58) as u8, (v[2] * 0.58) as u8]),
        pal("deep", "Deep", d, [(d[0] as f32 * 0.55) as u8, (d[1] as f32 * 0.55) as u8, (d[2] as f32 * 0.55) as u8]),
        pal("bright", "Vivid", br, [v[0] as u8, v[1] as u8, v[2] as u8]),
        pal("noir", "Obsidian", [24, 24, 27], [9, 9, 11]),
    ]
}

pub fn resolve_artwork_bundle(raw: Option<&str>) -> (Option<String>, Vec<CardPalette>, HashMap<String, String>) {
    let Some(src) = raw.map(str::trim).filter(|s| !s.is_empty()) else {
        return (None, fallback_palettes(), HashMap::new());
    };
    let data_uri = if src.starts_with("data:image/") || (!src.starts_with("http://") && !src.starts_with("https://")) {
        Some(src.to_string())
    } else { fetch_http_artwork_b64(src) };
    let Some(b64) = data_uri else { return (None, fallback_palettes(), HashMap::new()); };
    let palettes = extract_palettes_from_b64(&b64);
    let mut blur_cache = HashMap::new();
    if let Some(soft) = build_blurred_b64(&b64, BgBlurMode::Soft) { blur_cache.insert("soft".into(), soft); }
    if let Some(heavy) = build_blurred_b64(&b64, BgBlurMode::Heavy) { blur_cache.insert("heavy".into(), heavy); }
    (Some(b64), palettes, blur_cache)
}

fn fetch_http_artwork_b64(url: &str) -> Option<String> {
    use std::io::Read;
    crate::http_guard::validate_ai_url(url).ok()?;
    let resp = ureq::get(url).timeout(Duration::from_secs(5)).call().ok()?;
    let mut buf = Vec::new();
    resp.into_reader().take(6 * 1024 * 1024).read_to_end(&mut buf).ok()?;
    if buf.is_empty() { return None; }
    Some(format!("data:image/jpeg;base64,{}", STANDARD.encode(&buf)))
}

fn build_blurred_b64(data_uri_or_b64: &str, mode: BgBlurMode) -> Option<String> {
    if mode == BgBlurMode::None { return None; }
    let trimmed = data_uri_or_b64.trim();
    let b64 = trimmed.find(";base64,").map_or(trimmed, |i| &trimmed[i + 8..]);
    let bytes = STANDARD.decode(b64).ok()?;
    let img = image::ImageReader::new(Cursor::new(&bytes)).with_guessed_format().ok()?.decode().ok()?;
    let blurred = img.resize(140, 140, FilterType::Triangle).blur(if mode == BgBlurMode::Heavy { 16.0 } else { 9.5 });
    let mut out = Vec::new();
    blurred.write_to(&mut Cursor::new(&mut out), image::ImageFormat::Png).ok()?;
    Some(format!("data:image/png;base64,{}", STANDARD.encode(&out)))
}
