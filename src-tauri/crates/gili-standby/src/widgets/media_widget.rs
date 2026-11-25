use crate::icons::{
    draw_music_icon, draw_pause_icon, draw_play_icon, draw_skip_back_icon, draw_skip_forward_icon,
};
use crate::model::{StandbyLyricsState, StandbyMediaState};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

fn fmt_sec(sec: f64) -> String {
    let safe = sec.max(0.0).floor() as u64;
    format!("{}:{:02}", safe / 60, safe % 60)
}

/// 1:1 Direct2D port of src/components/standby/widgets/StandbyMediaWidget.tsx
pub fn paint_media_widget(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    viewport_w: f32,
    viewport_h: f32,
    palette: &StandbyPalette,
    language: Language,
    media: &StandbyMediaState,
    lyrics: &StandbyLyricsState,
) {
    let pad_x = if viewport_w >= 640.0 { 20.0 } else { 12.0 };
    let inner = bounds.inset(pad_x, 8.0);

    // 1. Header: Art square + Now Playing + Title + Artist
    let art_sz = (viewport_h * 0.075).clamp(58.0, 84.0);
    canvas.fill_rounded_rect(
        RectF::new(inner.x, inner.y, art_sz, art_sz),
        16.0,
        palette.muted_chip_bg,
    );
    draw_music_icon(
        canvas,
        inner.x + (art_sz - 26.0) * 0.5,
        inner.y + (art_sz - 26.0) * 0.5,
        26.0,
        palette.text_secondary,
    );

    let tx = inner.x + art_sz + 16.0;
    let tw = (inner.right() - tx).max(40.0);
    let title_fs = (viewport_w * 0.02).clamp(18.0, 26.0);
    let artist_fs = (viewport_w * 0.0125).clamp(13.0, 17.0);
    let status_h = 16.5;
    let title_h = title_fs * 1.25;
    let artist_h = artist_fs * 1.5;
    let info_h = status_h + 2.0 + title_h + artist_h;
    let header_h = art_sz.max(info_h);
    let info_y = inner.y + (header_h - info_h) * 0.5;

    let status_lbl = if media.is_playing {
        if language.is_id() { "SEDANG DIPUTAR" } else { "NOW PLAYING" }
    } else if language.is_id() {
        "DIJEDA"
    } else {
        "PAUSED"
    };
    canvas.draw_text(
        RectF::new(tx, info_y, tw, status_h),
        status_lbl,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 700,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.1,
            no_wrap: true,
        },
    );
    canvas.draw_text_ellipsis(
        RectF::new(tx, info_y + status_h + 2.0, tw, title_h),
        &media.title,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: title_fs,
            weight: 700,
            color: palette.text_primary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        },
    );
    canvas.draw_text_ellipsis(
        RectF::new(tx, info_y + status_h + 2.0 + title_h, tw, artist_h),
        &media.artist,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: artist_fs,
            weight: 500,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        },
    );

    // 2. Bottom Controls: Seek bar (py-1.5 = 6px) + gap-1 (4px) + timestamps + gap-3 (12px) + Prev/Play/Next
    let transport_h = 48.0;
    let transport_y = inner.bottom() - transport_h;
    let time_h = 17.25;
    let time_y = transport_y - 12.0 - time_h;
    let bar_h = 4.0;
    let bar_y = time_y - 4.0 - 6.0 - bar_h;
    let controls_top = bar_y - 6.0;

    let pct = if media.live_duration_sec > 0.0 {
        (media.live_position_sec / media.live_duration_sec).clamp(0.0, 1.0) as f32
    } else {
        0.0
    };
    let fill_col = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0xf5, 0xf5, 0xf7)
    };
    canvas.fill_rounded_rect(RectF::new(inner.x, bar_y, inner.w, bar_h), 2.0, palette.muted_chip_bg);
    if pct > 0.0 {
        canvas.fill_rounded_rect(RectF::new(inner.x, bar_y, inner.w * pct, bar_h), 2.0, fill_col);
    }

    let time_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.5,
        weight: 500,
        color: palette.text_secondary,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(inner.x, time_y, 70.0, time_h), &fmt_sec(media.live_position_sec), time_style);
    canvas.draw_text(
        RectF::new(inner.right() - 70.0, time_y, 70.0, time_h),
        &fmt_sec(media.live_duration_sec),
        TextStyle { align: TextAlign::Right, ..time_style },
    );

    let cx = inner.center_x();
    let cy = transport_y + transport_h * 0.5;
    draw_skip_back_icon(canvas, cx - 24.0 - 28.0 - 30.5, cy - 10.5, 21.0, palette.text_primary.with_alpha(0.75));
    canvas.fill_circle(PointF::new(cx, cy), 24.0, fill_col);
    if media.is_playing {
        draw_pause_icon(canvas, cx - 10.5, cy - 10.5, 21.0, RgbaColor::BLACK);
    } else {
        draw_play_icon(canvas, cx - 9.5, cy - 10.5, 21.0, RgbaColor::BLACK);
    }
    draw_skip_forward_icon(canvas, cx + 24.0 + 28.0 + 9.5, cy - 10.5, 21.0, palette.text_primary.with_alpha(0.75));

    // 3. Middle Synced Lyrics List (exact py-16 + gap-2.5 + clamped scrollTo center formula)
    let lyr_top = inner.y + header_h + 12.0;
    let lyr_bot = controls_top - 12.0;
    if lyr_bot > lyr_top + 20.0 && lyrics.synced && !lyrics.lines.is_empty() {
        let lyr_rect = RectF::new(inner.x, lyr_top, inner.w, lyr_bot - lyr_top);
        canvas.push_clip_rect(lyr_rect);
        let active_fs = (viewport_w * 0.0155).clamp(16.0, 22.0);
        let other_fs = (viewport_w * 0.013).clamp(14.0, 18.0);
        let active_i = lyrics.active_index.max(0) as usize;
        let gap = 10.0; // gap-2.5
        let pad_y = 64.0; // py-16

        let mut offsets: Vec<(f32, f32)> = Vec::with_capacity(lyrics.lines.len());
        let mut cursor = pad_y;
        for idx in 0..lyrics.lines.len() {
            let fs = if idx == active_i { active_fs } else { other_fs };
            let lh = fs * 1.375; // leading-snug
            offsets.push((cursor, lh));
            cursor += lh + gap;
        }
        let scroll_top = offsets
            .get(active_i)
            .map(|&(off, lh)| (off - lyr_rect.h * 0.5 + lh * 0.5).max(0.0))
            .unwrap_or(0.0);

        for (idx, line) in lyrics.lines.iter().enumerate() {
            let is_active = idx == active_i;
            let is_past = idx < active_i;
            let (off, lh) = offsets[idx];
            let fs = if is_active { active_fs } else { other_fs };
            let y = lyr_rect.y + off - scroll_top;

            let rel = ((y + lh * 0.5) - lyr_rect.y) / lyr_rect.h;
            let edge_fade = if rel < 0.18 {
                (rel / 0.18).clamp(0.0, 1.0)
            } else if rel > 0.82 {
                ((1.0 - rel) / 0.18).clamp(0.0, 1.0)
            } else {
                1.0
            };

            let col = if is_active {
                palette.text_primary.with_alpha(edge_fade)
            } else if palette.night {
                palette.text_secondary.with_alpha((if is_past { 0.34 } else { 0.56 }) * edge_fade)
            } else {
                RgbaColor::new(255, 255, 255, (if is_past { 0.34 } else { 0.56 }) * 0.74 * edge_fade)
            };
            canvas.draw_text_ellipsis(
                RectF::new(inner.x, y, inner.w, lh),
                &line.text,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: fs,
                    weight: if is_active { 700 } else { 600 },
                    color: col,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    tabular_nums: false,
                    tracking_em: -0.015,
                    no_wrap: true,
                },
            );
        }
        canvas.pop_clip();
    }
}
