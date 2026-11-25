use crate::model::LyricLine;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, TextStyle};

/// Base latency compensation (+0.2s) matching `src/components/miniplayer/lyricsSync.ts`.
pub const BASE_LYRICS_OFFSET: f64 = 0.2;

const FONT_STEP_SIZES: [f32; 4] = [14.5, 14.0, 13.5, 13.0];
const MIN_FONT_SIZE: f32 = 13.0;
const MAX_CHAR_LIMIT: usize = 200;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum BarLyricDisplayMode {
    Single,
    Wrapped,
    WrappedClamped,
    Marquee,
}

#[derive(Debug, Clone)]
pub struct BarLyricLayout {
    pub mode: BarLyricDisplayMode,
    pub font_size: f32,
    pub lines: Vec<String>,
    pub context_text: String,
    pub show_context: bool,
    pub overflow_px: f32,
}

pub fn find_active_lyric_index(lines: &[LyricLine], live_time: f64) -> isize {
    if lines.is_empty() || live_time < lines[0].time {
        return -1;
    }
    let last = lines.len() - 1;
    if live_time >= lines[last].time {
        return last as isize;
    }
    let mut low = 0usize;
    let mut high = last;
    let mut best = 0usize;
    while low <= high {
        let mid = (low + high) >> 1;
        if lines[mid].time <= live_time {
            best = mid;
            low = mid + 1;
        } else {
            if mid == 0 {
                break;
            }
            high = mid - 1;
        }
    }
    best as isize
}

pub fn sanitize_lyric_text(raw: &str) -> String {
    let collapsed = raw.split_whitespace().collect::<Vec<_>>().join(" ");
    if collapsed.is_empty() || collapsed == "..." || collapsed == "•••" {
        String::new()
    } else {
        collapsed
    }
}

pub fn clamp_extreme_text(text: &str, max_chars: usize) -> String {
    let count = text.chars().count();
    if count <= max_chars {
        return text.to_string();
    }
    let sliced: String = text.chars().take(max_chars).collect();
    if let Some(last_space) = sliced.rfind(' ') {
        if sliced[..last_space].chars().count() as f32 > max_chars as f32 * 0.7 {
            return format!("{}…", &sliced[..last_space]);
        }
    }
    format!("{sliced}…")
}

pub fn prevent_orphan_word(text: &str) -> String {
    let words: Vec<&str> = text.split(' ').filter(|w| !w.is_empty()).collect();
    if words.len() < 4 {
        return text.to_string();
    }
    let mut out = words[..words.len() - 2].join(" ");
    out.push(' ');
    out.push_str(words[words.len() - 2]);
    out.push('\u{00A0}');
    out.push_str(words[words.len() - 1]);
    out
}

pub fn find_context_line_text(lines: &[LyricLine], active_index: isize, fallback: &str) -> String {
    if lines.is_empty() {
        return fallback.to_string();
    }
    let start_next = (active_index + 1).max(0) as usize;
    for line in lines.iter().skip(start_next) {
        let cand = sanitize_lyric_text(&line.text);
        if !cand.is_empty() {
            return clamp_extreme_text(&cand, 90);
        }
    }
    if active_index > 0 {
        for idx in (0..(active_index as usize).min(lines.len())).rev() {
            let cand = sanitize_lyric_text(&lines[idx].text);
            if !cand.is_empty() {
                return clamp_extreme_text(&cand, 90);
            }
        }
    }
    fallback.to_string()
}

fn measure_semibold_width(canvas: &GfxCanvas<'_>, text: &str, font_size: f32) -> f32 {
    let style = TextStyle {
        family: FontFamilyKind::Sans,
        size: font_size,
        weight: 600,
        tracking_em: -0.01,
        no_wrap: true,
        ..Default::default()
    };
    canvas.measure_text(text, style, 4000.0).width
}

fn split_balanced_two_lines(
    canvas: &GfxCanvas<'_>,
    text: &str,
    slot_width: f32,
    font_size: f32,
) -> Option<[String; 2]> {
    let words: Vec<&str> = text.split(' ').filter(|w| !w.is_empty()).collect();
    if words.len() < 2 {
        return None;
    }
    let max_split = if words.len() >= 4 {
        words.len() - 2
    } else {
        words.len() - 1
    };

    let mut best: Option<[String; 2]> = None;
    let mut best_diff = f32::INFINITY;
    for i in 1..=max_split {
        let l1 = words[..i].join(" ");
        let l2 = words[i..].join(" ");
        let w1 = measure_semibold_width(canvas, &l1, font_size);
        let w2 = measure_semibold_width(canvas, &l2, font_size);
        if w1 <= slot_width && w2 <= slot_width {
            let diff = (w1 - w2).abs();
            if diff < best_diff {
                best_diff = diff;
                best = Some([l1, l2]);
            }
        }
    }
    best
}

fn clamp_to_two_lines_ellipsis(
    canvas: &GfxCanvas<'_>,
    text: &str,
    slot_width: f32,
    font_size: f32,
) -> [String; 2] {
    let words: Vec<&str> = text.split(' ').filter(|w| !w.is_empty()).collect();
    let mut line1: Vec<&str> = Vec::new();
    let mut idx = 0usize;
    while idx < words.len() {
        let cand = if line1.is_empty() {
            words[idx].to_string()
        } else {
            format!("{} {}", line1.join(" "), words[idx])
        };
        if measure_semibold_width(canvas, &cand, font_size) <= slot_width || line1.is_empty() {
            line1.push(words[idx]);
            idx += 1;
        } else {
            break;
        }
    }
    let remaining = &words[idx..];
    if remaining.is_empty() {
        return [line1.join(" "), String::new()];
    }
    let mut line2: Vec<&str> = Vec::new();
    for &w in remaining {
        let cand = if line2.is_empty() {
            format!("{w}…")
        } else {
            format!("{} {w}…", line2.join(" "))
        };
        if measure_semibold_width(canvas, &cand, font_size) <= slot_width || line2.is_empty() {
            line2.push(w);
        } else {
            return [line1.join(" "), format!("{}…", line2.join(" "))];
        }
    }
    [line1.join(" "), line2.join(" ")]
}

pub fn compute_bar_lyric_layout(
    canvas: &GfxCanvas<'_>,
    active_text: &str,
    context_text: &str,
    slot_width: f32,
    prefers_reduced_motion: bool,
) -> BarLyricLayout {
    let safe_text = clamp_extreme_text(active_text, MAX_CHAR_LIMIT);
    let fallback_ctx = if context_text.is_empty() {
        "♪ •••".to_string()
    } else {
        context_text.to_string()
    };

    for &font_size in &FONT_STEP_SIZES {
        let w = measure_semibold_width(canvas, &safe_text, font_size);
        if w <= slot_width {
            return BarLyricLayout {
                mode: BarLyricDisplayMode::Single,
                font_size,
                lines: vec![safe_text],
                context_text: fallback_ctx,
                show_context: true,
                overflow_px: 0.0,
            };
        }
    }

    if let Some([l1, l2]) = split_balanced_two_lines(canvas, &safe_text, slot_width, MIN_FONT_SIZE) {
        return BarLyricLayout {
            mode: BarLyricDisplayMode::Wrapped,
            font_size: MIN_FONT_SIZE,
            lines: vec![l1, l2],
            context_text: String::new(),
            show_context: false,
            overflow_px: 0.0,
        };
    }

    if prefers_reduced_motion {
        let [l1, l2] = clamp_to_two_lines_ellipsis(canvas, &safe_text, slot_width, MIN_FONT_SIZE);
        return BarLyricLayout {
            mode: BarLyricDisplayMode::WrappedClamped,
            font_size: MIN_FONT_SIZE,
            lines: vec![l1, l2],
            context_text: String::new(),
            show_context: false,
            overflow_px: 0.0,
        };
    }

    let full_w = measure_semibold_width(canvas, &safe_text, MIN_FONT_SIZE);
    let overflow_px = (full_w - slot_width + 20.0).ceil().max(0.0);
    BarLyricLayout {
        mode: BarLyricDisplayMode::Marquee,
        font_size: MIN_FONT_SIZE,
        lines: vec![safe_text],
        context_text: fallback_ctx,
        show_context: true,
        overflow_px,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn active_lyric_binary_search_matches_timestamps() {
        let lines = vec![
            LyricLine { time: 10.0, text: "First".into() },
            LyricLine { time: 20.0, text: "Second".into() },
            LyricLine { time: 30.0, text: "Third".into() },
        ];
        assert_eq!(find_active_lyric_index(&lines, 5.0), -1);
        assert_eq!(find_active_lyric_index(&lines, 10.0), 0);
        assert_eq!(find_active_lyric_index(&lines, 24.5), 1);
        assert_eq!(find_active_lyric_index(&lines, 42.0), 2);
    }

    #[test]
    fn sanitize_and_orphan_prevention() {
        assert_eq!(sanitize_lyric_text("   ...   "), "");
        assert_eq!(sanitize_lyric_text("  Hello   world  "), "Hello world");
        assert_eq!(
            prevent_orphan_word("One clean rhythm carrying the day"),
            "One clean rhythm carrying the\u{00A0}day"
        );
        assert_eq!(prevent_orphan_word("Three short words"), "Three short words");
    }

    #[test]
    fn context_line_falls_back_cleanly() {
        let lines = vec![
            LyricLine { time: 10.0, text: "Intro line".into() },
            LyricLine { time: 20.0, text: "...".into() },
            LyricLine { time: 30.0, text: "Final chorus".into() },
        ];
        assert_eq!(find_context_line_text(&lines, 0, "Artist"), "Final chorus");
        assert_eq!(find_context_line_text(&lines, 2, "Artist"), "Intro line");
    }
}
