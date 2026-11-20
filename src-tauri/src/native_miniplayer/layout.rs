use crate::media_lyrics_store::{LyricLinePayload, LyricsPayload, MediaPayload};
use crate::native_d2d::RectF;

pub const BAR_W: f32 = 440.0;
pub const BAR_H_EXPANDED: f32 = 130.0;
pub const BAR_H_COMPACT: f32 = 110.0;
pub const CARD_W: f32 = 380.0;
pub const CARD_H: f32 = 340.0;
pub const BASE_LYRICS_OFFSET: f64 = 0.2;

#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum MiniPlayerMode { #[default] Bar, Card }

#[derive(Clone, Debug, PartialEq)]
pub enum MiniHitAction {
    SetMode(MiniPlayerMode), MediaPrev, MediaToggle, MediaNext, CycleProvider,
    RefreshLyrics, OffsetDelta(f64), OffsetReset, ShareLyrics, TogglePin,
    ReturnToNotch, SeekRatio, SeekToSec(f64), ToggleMode,
}

#[derive(Clone, Debug, PartialEq)]
pub struct MiniHitRegion { pub rect: RectF, pub action: MiniHitAction, pub is_slider: bool }

#[derive(Clone, Debug, PartialEq)]
pub struct BarLyricText { pub active: String, pub context: String, pub active_index: Option<usize> }

pub fn surface_size(mode: MiniPlayerMode, show_toolbar: bool) -> (f32, f32, f32) {
    match mode {
        MiniPlayerMode::Bar => (BAR_W, if show_toolbar { BAR_H_EXPANDED } else { BAR_H_COMPACT }, 22.0),
        MiniPlayerMode::Card => (CARD_W, CARD_H, 20.0),
    }
}

pub fn toolbar_row_rect(w: f32) -> RectF { RectF::new(16.0, 10.0, (w - 32.0).max(120.0), 36.0) }

pub fn seek_bar_rect(mode: MiniPlayerMode, w: f32, h: f32) -> RectF {
    let px = if mode == MiniPlayerMode::Card { 18.0 } else { 16.0 };
    RectF::new(px, h - 18.0, (w - px * 2.0).max(40.0), 14.0)
}

pub fn card_transport_rects(w: f32, h: f32) -> [RectF; 3] {
    let y = h - 46.0;
    let cx = w * 0.5;
    [RectF::new(cx - 46.0, y, 26.0, 26.0), RectF::new(cx - 14.0, y - 1.0, 28.0, 28.0), RectF::new(cx + 20.0, y, 26.0, 26.0)]
}

pub fn sanitize_lyric_line(raw: &str) -> String {
    let collapsed: String = raw.split_whitespace().collect::<Vec<_>>().join(" ");
    if collapsed.is_empty() || collapsed == "..." || collapsed == "•••" { String::new() } else { collapsed }
}

pub fn find_active_lyric_index(lines: &[LyricLinePayload], live_time: f64) -> Option<usize> {
    if lines.is_empty() || live_time < lines[0].time { return None; }
    let (mut low, mut high, mut best) = (0usize, lines.len() - 1, 0usize);
    while low <= high {
        let mid = (low + high) / 2;
        if lines[mid].time <= live_time { best = mid; low = mid + 1; }
        else if mid == 0 { break; } else { high = mid - 1; }
    }
    Some(best)
}

pub fn find_context_line(lines: &[LyricLinePayload], active_idx: usize, fallback: &str) -> String {
    for line in lines.iter().skip(active_idx + 1) {
        let c = sanitize_lyric_line(&line.text);
        if !c.is_empty() { return c; }
    }
    for line in lines[..active_idx].iter().rev() {
        let c = sanitize_lyric_line(&line.text);
        if !c.is_empty() { return c; }
    }
    fallback.to_string()
}

pub fn resolve_bar_lyrics(media: &MediaPayload, lyrics: &LyricsPayload, live_pos: f64, is_en: bool) -> BarLyricText {
    let has_media = !media.title.trim().is_empty() || !media.artist.trim().is_empty();
    let artist = if media.artist.trim().is_empty() {
        if is_en { "Unknown artist" } else { "Artis tidak diketahui" }
    } else { media.artist.as_str() };
    if !has_media {
        return BarLyricText {
            active: "Gili Mini Player".into(),
            context: if is_en { "Waiting for music playback..." } else { "Menunggu pemutaran musik..." }.into(),
            active_index: None,
        };
    }
    let state_msg = match lyrics.state.as_str() {
        "loading" => Some(if is_en { "Loading lyrics..." } else { "Memuat lirik..." }),
        "instrumental" => Some(if is_en { "♪ Instrumental Track ♪" } else { "♪ Lagu Instrumental ♪" }),
        "not_found" => Some(if is_en { "Lyrics not found" } else { "Lirik tidak ditemukan" }),
        _ => None,
    };
    if let Some(m) = state_msg {
        return BarLyricText { active: m.into(), context: artist.into(), active_index: None };
    }
    if lyrics.synced && !lyrics.lines.is_empty() {
        let eff = live_pos + lyrics.offset + BASE_LYRICS_OFFSET;
        if let Some(idx) = find_active_lyric_index(&lyrics.lines, eff) {
            let clean = sanitize_lyric_line(&lyrics.lines[idx].text);
            return BarLyricText {
                active: if clean.is_empty() { "♪ •••".into() } else { clean },
                context: find_context_line(&lyrics.lines, idx, artist),
                active_index: Some(idx),
            };
        }
        let first = lyrics.lines.first().map(|l| sanitize_lyric_line(&l.text)).filter(|s| !s.is_empty());
        return BarLyricText { active: "♪ •••".into(), context: first.unwrap_or_else(|| artist.into()), active_index: None };
    }
    if let Some(plain) = lyrics.plain_lyrics.as_deref() {
        let mut lines = plain.lines().map(str::trim).filter(|s| !s.is_empty());
        return BarLyricText { active: lines.next().unwrap_or(&media.title).into(), context: lines.next().unwrap_or(artist).into(), active_index: None };
    }
    BarLyricText { active: if is_en { "Lyrics unavailable" } else { "Lirik tidak tersedia" }.into(), context: artist.into(), active_index: None }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn bar_and_card_dimensions_and_hit_regions() {
        assert_eq!(surface_size(MiniPlayerMode::Bar, true), (440.0, 130.0, 22.0));
        assert_eq!(surface_size(MiniPlayerMode::Bar, false), (440.0, 110.0, 22.0));
        assert_eq!(surface_size(MiniPlayerMode::Card, true), (380.0, 340.0, 20.0));
        assert_eq!(toolbar_row_rect(BAR_W).h, 36.0);
        assert!(seek_bar_rect(MiniPlayerMode::Bar, BAR_W, BAR_H_EXPANDED).contains(220.0, 118.0));
        assert_eq!(card_transport_rects(CARD_W, CARD_H).len(), 3);
    }

    #[test]
    fn lyric_line_selection_binary_search_and_context() {
        let lines = vec![
            LyricLinePayload { time: 5.0, text: "Line one".into(), words: None },
            LyricLinePayload { time: 10.0, text: "   ".into(), words: None },
            LyricLinePayload { time: 15.0, text: "Line three".into(), words: None },
        ];
        assert_eq!(find_active_lyric_index(&lines, 2.0), None);
        assert_eq!(find_active_lyric_index(&lines, 5.0), Some(0));
        assert_eq!(find_active_lyric_index(&lines, 12.0), Some(1));
        assert_eq!(find_active_lyric_index(&lines, 25.0), Some(2));
        assert_eq!(find_context_line(&lines, 0, "Artist"), "Line three");
        assert_eq!(find_context_line(&lines, 2, "Artist"), "Line one");
    }
}
