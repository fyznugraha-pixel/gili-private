use crate::lyrics_layout::{
    compute_bar_lyric_layout, find_active_lyric_index, find_context_line_text, sanitize_lyric_text,
    BarLyricDisplayMode, BASE_LYRICS_OFFSET,
};
use crate::model::{LyricsState, MiniPlayerState};
use crate::renderer::toolbar::paint_miniplayer_toolbar;
use crate::renderer::{
    paint_album_art, paint_equalizer, paint_progress_bar, MiniPlayerHitMap,
};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

fn resolve_bar_lyric_texts(state: &MiniPlayerState) -> (String, String) {
    let en = state.language == Language::En;
    let fallback_artist = if state.media.artist.trim().is_empty() {
        if en { "Unknown artist" } else { "Artis tidak diketahui" }.to_string()
    } else {
        state.media.artist.clone()
    };

    if state.media.title.trim().is_empty() {
        return (
            "Gili Mini Player".to_string(),
            if en {
                "Waiting for music playback..."
            } else {
                "Menunggu pemutaran musik..."
            }
            .to_string(),
        );
    }

    match state.lyrics.state {
        LyricsState::Loading => {
            return (
                if en { "Loading lyrics..." } else { "Memuat lirik..." }.to_string(),
                fallback_artist,
            );
        }
        LyricsState::Instrumental => {
            return (
                if en { "♪ Instrumental Track ♪" } else { "♪ Lagu Instrumental ♪" }.to_string(),
                fallback_artist,
            );
        }
        LyricsState::NotFound => {
            return (
                if en { "Lyrics not found" } else { "Lirik tidak ditemukan" }.to_string(),
                fallback_artist,
            );
        }
        _ => {}
    }

    if state.lyrics.synced && !state.lyrics.lines.is_empty() {
        let pos = state.scrub_position_sec.unwrap_or(state.media.position_sec);
        let eff_time = pos + state.lyrics.offset_sec + BASE_LYRICS_OFFSET;
        let idx = find_active_lyric_index(&state.lyrics.lines, eff_time);
        if idx < 0 {
            let first = sanitize_lyric_text(&state.lyrics.lines[0].text);
            let ctx = if first.is_empty() { fallback_artist } else { first };
            return ("♪ •••".to_string(), ctx);
        }
        let raw_active = sanitize_lyric_text(&state.lyrics.lines[idx as usize].text);
        let active = if raw_active.is_empty() {
            "♪ •••".to_string()
        } else {
            raw_active
        };
        let ctx = find_context_line_text(&state.lyrics.lines, idx, &fallback_artist);
        return (active, ctx);
    }

    if let Some(ref plain) = state.lyrics.plain_lyrics {
        let mut non_empty = plain.lines().map(str::trim).filter(|l| !l.is_empty());
        let first = non_empty.next().unwrap_or(&state.media.title).to_string();
        let second = non_empty.next().map(str::to_string).unwrap_or(fallback_artist);
        return (first, second);
    }

    (
        if en { "Lyrics unavailable" } else { "Lirik tidak tersedia" }.to_string(),
        fallback_artist,
    )
}

/// Paints MiniPlayerBarMode inside the shell's inner rect (438x86 collapsed, 438x128 hovered).
pub fn paint_bar_mode(
    canvas: &mut GfxCanvas<'_>,
    inner: RectF,
    state: &MiniPlayerState,
    hits: &mut MiniPlayerHitMap,
) {
    let white = RgbaColor::WHITE;
    let pad_l = 16.0;
    let pad_r = 16.0;
    let pad_b = 18.0;
    let content_w = (inner.w - pad_l - pad_r).max(0.0);
    let content_x = inner.x + pad_l;

    // flex-col justify-end: media row (min-h-14 = 56px) sits right above bottom padding (18px)
    let row_h = 56.0_f32;
    let row_y = inner.bottom() - pad_b - row_h;

    // Optional hover toolbar (36px height + 6px mb directly above the media row)
    if state.show_toolbar {
        let tb_rect = RectF::new(content_x, row_y - 6.0 - 36.0, content_w, 36.0);
        paint_miniplayer_toolbar(canvas, tb_rect, state, hits);
    }

    // Media Row: 56px Album Art + 12px gap + middle slot + 12px gap + 20px Equalizer
    let art_rect = RectF::new(content_x, row_y, 56.0, 56.0);
    paint_album_art(canvas, art_rect, 12.0, state);

    let eq_rect = RectF::new(content_x + content_w - 20.0, row_y + (row_h - 22.0) * 0.5, 20.0, 22.0);
    paint_equalizer(canvas, eq_rect, state.media.is_playing, state.eq_phase_sec);

    let mid_x = art_rect.right() + 12.0;
    let mid_w = (eq_rect.x - 12.0 - mid_x).max(40.0);

    // Top track title · artist line (h = 16px, 11.5px white/60)
    let title_artist = if state.media.title.trim().is_empty() {
        "Gili Mini Player".to_string()
    } else {
        let artist = if state.media.artist.trim().is_empty() {
            if state.language == Language::En { "Unknown artist" } else { "Artis tidak diketahui" }
        } else {
            &state.media.artist
        };
        format!("{} · {}", state.media.title, artist)
    };
    let meta_rect = RectF::new(mid_x, row_y - 1.7, mid_w, 15.0);
    canvas.draw_text_ellipsis(
        meta_rect,
        &title_artist,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 400,
            color: white.with_alpha(0.60),
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );

    // Lyric slot fills remaining 40px below the 16px header (row_y + 16 .. row_y + 56)
    let slot_rect = RectF::new(mid_x, row_y + 16.0, mid_w, 40.0);
    let (active_text, context_text) = resolve_bar_lyric_texts(state);
    let layout = compute_bar_lyric_layout(
        canvas,
        &active_text,
        &context_text,
        mid_w,
        state.reduced_motion,
    );

    let active_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: layout.font_size,
        weight: 600,
        color: white,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tracking_em: -0.01,
        no_wrap: true,
        ..Default::default()
    };

    match layout.mode {
        BarLyricDisplayMode::Wrapped | BarLyricDisplayMode::WrappedClamped => {
            let line_h = (layout.font_size * 1.375).round();
            let count = if layout.lines.get(1).map(|s| !s.is_empty()).unwrap_or(false) { 2 } else { 1 };
            let total_h = line_h * count as f32;
            let start_y = slot_rect.center_y() - total_h * 0.5;
            if let Some(l0) = layout.lines.first() {
                canvas.draw_text_ellipsis(RectF::new(mid_x, start_y, mid_w, line_h), l0, active_style);
            }
            if count == 2 {
                if let Some(l1) = layout.lines.get(1) {
                    canvas.draw_text_ellipsis(
                        RectF::new(mid_x, start_y + line_h, mid_w, line_h),
                        l1,
                        active_style,
                    );
                }
            }
        }
        BarLyricDisplayMode::Single | BarLyricDisplayMode::Marquee => {
            // Active line (19.94px) + context line (16.5px) centered inside 40px slot
            let active_h = (layout.font_size * 1.375).max(19.9);
            let ctx_h = 16.5_f32;
            let start_y = slot_rect.center_y() - (active_h + ctx_h) * 0.5;

            if let Some(l0) = layout.lines.first() {
                let active_rect = RectF::new(mid_x, start_y, mid_w, active_h);
                if layout.mode == BarLyricDisplayMode::Marquee && !state.reduced_motion {
                    let measured_w = canvas.measure_text(l0, active_style, 4000.0).width;
                    let overflow = (measured_w - mid_w + 12.0).max(0.0);
                    if overflow > 2.0 {
                        let speed = 34.0_f32;
                        let scroll_dur = overflow / speed;
                        let hold = 1.2_f32;
                        let cycle = hold + scroll_dur + hold;
                        let phase = state.eq_phase_sec % cycle;
                        let offset_x = if phase < hold {
                            0.0
                        } else if phase < hold + scroll_dur {
                            ((phase - hold) / scroll_dur) * overflow
                        } else {
                            overflow
                        };
                        canvas.push_clip_rect(active_rect);
                        canvas.draw_text(
                            RectF::new(mid_x - offset_x, start_y, measured_w + 16.0, active_h),
                            l0,
                            active_style,
                        );
                        canvas.pop_clip();
                    } else {
                        canvas.draw_text_ellipsis(active_rect, l0, active_style);
                    }
                } else {
                    canvas.draw_text_ellipsis(active_rect, l0, active_style);
                }
            }
            if layout.show_context {
                let ctx_rect = RectF::new(mid_x, start_y + active_h, mid_w, ctx_h);
                canvas.draw_text_ellipsis(
                    ctx_rect,
                    &layout.context_text,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 12.0,
                        weight: 400,
                        color: white.with_alpha(0.50),
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
            }
        }
    }

    // Bottom progress bar: left-4 right-4 bottom-4px h-14px
    let prog_rect = RectF::new(inner.x + 16.0, inner.bottom() - 4.0 - 14.0, inner.w - 32.0, 14.0);
    paint_progress_bar(canvas, prog_rect, state, hits);
}
