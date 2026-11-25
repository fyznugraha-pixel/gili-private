use crate::lyrics_layout::{
    clamp_extreme_text, find_active_lyric_index, prevent_orphan_word, sanitize_lyric_text,
    BASE_LYRICS_OFFSET,
};
use crate::model::{LyricsState, MiniPlayerState};
use crate::renderer::toolbar::paint_miniplayer_toolbar;
use crate::renderer::{
    paint_album_art, paint_equalizer, paint_progress_bar, MiniPlayerHitAction, MiniPlayerHitMap,
};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, GradientStop, PointF, RectF, TextAlign, TextStyle, VAlign};

/// Paints MiniPlayerCardMode inside the shell's inner rect (378x296 collapsed, 378x338 hovered).
pub fn paint_card_mode(
    canvas: &mut GfxCanvas<'_>,
    inner: RectF,
    state: &MiniPlayerState,
    hits: &mut MiniPlayerHitMap,
) {
    let white = RgbaColor::WHITE;
    let pad_l = 18.0;
    let pad_r = 18.0;
    let pad_t = 14.0;
    let pad_b = 20.0;
    let content_x = inner.x + pad_l;
    let content_w = (inner.w - pad_l - pad_r).max(0.0);
    let mut cursor_y = inner.y + pad_t;

    // 1. Optional Hover Toolbar (h=36, mb=6)
    if state.show_toolbar {
        let tb_rect = RectF::new(content_x, cursor_y, content_w, 36.0);
        paint_miniplayer_toolbar(canvas, tb_rect, state, hits);
        cursor_y += 42.0;
    }

    // 2. Header: 60x60 Album Art + 14px gap + Title/Artist + 14px gap + Equalizer
    let header_h = 60.0_f32;
    let art_rect = RectF::new(content_x, cursor_y, 60.0, 60.0);
    paint_album_art(canvas, art_rect, 13.0, state);

    let eq_rect = RectF::new(
        content_x + content_w - 20.0,
        cursor_y + (header_h - 22.0) * 0.5,
        20.0,
        22.0,
    );
    paint_equalizer(canvas, eq_rect, state.media.is_playing, state.eq_phase_sec);

    let meta_x = art_rect.right() + 14.0;
    let meta_w = (eq_rect.x - 14.0 - meta_x).max(40.0);
    let title_str = if state.media.title.trim().is_empty() {
        "Gili Mini Player"
    } else {
        &state.media.title
    };
    let artist_str = if state.media.artist.trim().is_empty() {
        if state.language == Language::En { "No active media" } else { "Belum ada media aktif" }
    } else {
        &state.media.artist
    };

    // Matches ScrollingText inline-block line boxes inside the 60px header
    let title_y = cursor_y + 4.4;
    let artist_y = cursor_y + 34.5;

    canvas.draw_text_ellipsis(
        RectF::new(meta_x, title_y, meta_w, 19.5),
        title_str,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 15.0,
            weight: 600,
            color: white,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tracking_em: -0.01,
            no_wrap: true,
            ..Default::default()
        },
    );
    canvas.draw_text_ellipsis(
        RectF::new(meta_x, artist_y, meta_w, 15.6),
        artist_str,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.0,
            weight: 400,
            color: white.with_alpha(0.60),
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );

    cursor_y += header_h;

    // 3. Lyrics Viewport (`flex-1 my-[8px]`, vertical mask 0% -> 14% -> 86% -> 100%)
    let vp_top = cursor_y + 8.0;
    let vp_bottom = inner.bottom() - pad_b - 8.0;
    let vp = RectF::new(content_x, vp_top, content_w, (vp_bottom - vp_top).max(20.0));
    paint_card_lyrics_viewport(canvas, vp, state, hits);

    // 4. Bottom progress bar: left-18px right-18px bottom-6px h-14px
    let prog_rect = RectF::new(inner.x + 18.0, inner.bottom() - 6.0 - 14.0, inner.w - 36.0, 14.0);
    paint_progress_bar(canvas, prog_rect, state, hits);
}

fn paint_card_lyrics_viewport(
    canvas: &mut GfxCanvas<'_>,
    vp: RectF,
    state: &MiniPlayerState,
    hits: &mut MiniPlayerHitMap,
) {
    let white = RgbaColor::WHITE;
    let en = state.language == Language::En;

    let mask_stops = [
        GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.0) },
        GradientStop { pos: 0.14, color: RgbaColor::new(255, 255, 255, 1.0) },
        GradientStop { pos: 0.86, color: RgbaColor::new(255, 255, 255, 1.0) },
        GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.0) },
    ];
    let masked = canvas.push_opacity_mask_linear(
        vp,
        PointF::new(vp.x, vp.y),
        PointF::new(vp.x, vp.bottom()),
        &mask_stops,
    );
    canvas.push_clip_rect(vp);

    match state.lyrics.state {
        LyricsState::Loading => {
            draw_status_text(
                canvas,
                vp,
                if en { "Loading lyrics..." } else { "Memuat lirik..." },
                13.5,
                400,
                0.55,
            );
        }
        LyricsState::Instrumental => {
            draw_status_text(
                canvas,
                vp,
                if en { "♪ Instrumental Track" } else { "♪ Lagu Instrumental" },
                14.5,
                500,
                0.65,
            );
        }
        LyricsState::NotFound => {
            draw_status_text(
                canvas,
                vp,
                if en { "Lyrics not found" } else { "Lirik tidak ditemukan" },
                13.5,
                400,
                0.50,
            );
        }
        _ if state.lyrics.synced && !state.lyrics.lines.is_empty() => {
            paint_synced_card_lines(canvas, vp, state, hits);
        }
        _ if state.lyrics.plain_lyrics.as_deref().map(|s| !s.trim().is_empty()).unwrap_or(false) => {
            let text = state.lyrics.plain_lyrics.as_deref().unwrap_or("");
            let style = TextStyle {
                family: FontFamilyKind::Sans,
                size: 13.0,
                weight: 400,
                color: white.with_alpha(0.75),
                align: TextAlign::Left,
                valign: VAlign::Top,
                no_wrap: false,
                ..Default::default()
            };
            let tm = canvas.measure_text(text, style, (vp.w - 8.0).max(40.0));
            hits.lyrics_base_scroll_y = 0.0;
            hits.lyrics_min_scroll_y = (vp.h - tm.height - 24.0).min(0.0);
            let scroll = state.manual_scroll_y.unwrap_or(0.0);
            canvas.draw_text(
                RectF::new(vp.x, vp.y + 8.0 + scroll, vp.w - 8.0, tm.height.max(vp.h) + 40.0),
                text,
                style,
            );
        }
        _ => {
            let msg = if state.media.has_track() {
                if en { "Lyrics unavailable" } else { "Lirik tidak tersedia" }
            } else if en {
                "Waiting for music playback..."
            } else {
                "Menunggu pemutaran musik..."
            };
            draw_status_text(canvas, vp, msg, 13.5, 400, 0.45);
        }
    }

    canvas.pop_clip();
    if masked {
        canvas.pop_layer();
    }
}

fn draw_status_text(
    canvas: &mut GfxCanvas<'_>,
    vp: RectF,
    text: &str,
    size: f32,
    weight: u32,
    alpha: f32,
) {
    canvas.draw_text(
        vp,
        text,
        TextStyle {
            family: FontFamilyKind::Sans,
            size,
            weight,
            color: RgbaColor::WHITE.with_alpha(alpha),
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
}

fn paint_synced_card_lines(
    canvas: &mut GfxCanvas<'_>,
    vp: RectF,
    state: &MiniPlayerState,
    hits: &mut MiniPlayerHitMap,
) {
    let pos = state.scrub_position_sec.unwrap_or(state.media.position_sec);
    let eff_time = pos + state.lyrics.offset_sec + BASE_LYRICS_OFFSET;
    let active_idx = find_active_lyric_index(&state.lyrics.lines, eff_time);
    let effective_idx = if active_idx >= 0 { active_idx as usize } else { 0 };
    let line_w = (vp.w - 8.0).max(40.0);

    // Pre-measure every line height so active line centers mathematically 1:1 with DOM offsetTop
    let mut measured: Vec<(String, f32, f32, f32, bool)> = Vec::with_capacity(state.lyrics.lines.len());
    let mut y_acc = 8.0_f32; // py-2
    for (idx, line) in state.lyrics.lines.iter().enumerate() {
        let is_active = active_idx >= 0 && idx == active_idx as usize;
        let cleaned = sanitize_lyric_text(&line.text);
        let display = if cleaned.is_empty() {
            "♪ •••".to_string()
        } else {
            prevent_orphan_word(&clamp_extreme_text(&cleaned, 200))
        };
        let font_size = if is_active { 14.5 } else { 13.0 };
        let weight = if is_active { 700 } else { 500 };
        let style = TextStyle {
            family: FontFamilyKind::Sans,
            size: font_size,
            weight,
            no_wrap: false,
            ..Default::default()
        };
        let tm = canvas.measure_text(&display, style, line_w);
        let single_line_h = font_size * 1.35;
        let line_count = (tm.height / (font_size * 1.15)).round().clamp(1.0, 3.0);
        let content_h = (line_count * single_line_h).max(single_line_h);
        let box_h = content_h + 10.0; // py-[5px]
        measured.push((display, y_acc, box_h, content_h, is_active));
        y_acc += box_h;
    }

    let auto_translate_y = if let Some((_, top, h, _, _)) = measured.get(effective_idx) {
        (vp.h * 0.5 - (top + h * 0.5)).round()
    } else {
        0.0
    };
    hits.lyrics_base_scroll_y = auto_translate_y;
    hits.lyrics_min_scroll_y = (vp.h * 0.5 - y_acc).min(0.0);
    let translate_y = state.manual_scroll_y.unwrap_or(auto_translate_y);
    let can_seek = state.media.has_track() && state.media.duration_sec > 0.0 && state.media.can_seek;

    for (idx, (display, top, box_h, _content_h, is_active)) in measured.into_iter().enumerate() {
        let draw_y = vp.y + translate_y + top;
        if draw_y + box_h < vp.y - 4.0 || draw_y > vp.bottom() + 4.0 {
            continue;
        }
        let dist = idx.abs_diff(effective_idx);
        let opacity = if is_active {
            1.0
        } else if dist == 1 {
            0.55
        } else if dist == 2 {
            0.30
        } else {
            0.16
        };
        let scale: f32 = if state.reduced_motion {
            1.0
        } else if is_active {
            1.0
        } else if dist == 1 {
            0.97
        } else if dist == 2 {
            0.95
        } else {
            0.93
        };

        let scaled = (scale - 1.0).abs() > 0.001;
        if scaled {
            canvas.push_scale(scale, PointF::new(vp.x, draw_y + box_h * 0.5));
        }

        let font_size = if is_active { 14.5 } else { 13.0 };
        let weight = if is_active { 700 } else { 500 };
        let text_rect = RectF::new(vp.x, draw_y, line_w, box_h);
        let style = TextStyle {
            family: FontFamilyKind::Sans,
            size: font_size,
            weight,
            color: RgbaColor::WHITE.with_alpha(opacity),
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: false,
            ..Default::default()
        };
        canvas.draw_text(text_rect, &display, style);

        if scaled {
            canvas.pop_transform();
        }

        if can_seek {
            let hit_top = draw_y.max(vp.y);
            let hit_bottom = (draw_y + box_h).min(vp.bottom());
            if hit_bottom > hit_top {
                hits.push(
                    RectF::new(vp.x, hit_top, vp.w, hit_bottom - hit_top),
                    MiniPlayerHitAction::SeekToSec(state.lyrics.lines[idx].time),
                );
            }
        }
    }
}
