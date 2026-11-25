use crate::icons::{
    draw_music_icon, draw_pause_icon, draw_play_icon, draw_skip_back_icon, draw_skip_forward_icon,
};
use crate::model::StandbyState;
use gili_core::color::RgbaColor;
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{
    FontFamilyKind, GfxCanvas, GradientStop, PointF, RectF, TextAlign, TextStyle, VAlign,
};

fn fmt_sec(sec: f64) -> String {
    let safe = sec.max(0.0).floor() as u64;
    format!("{}:{:02}", safe / 60, safe % 60)
}

/// 1:1 Direct2D port of src/components/standby/views/StandbyMediaView.tsx
pub fn paint_media_view(canvas: &mut GfxCanvas<'_>, width: f32, height: f32, state: &StandbyState) {
    let palette = StandbyPalette::resolve(state.night, &state.config.clock_accent);
    let full = RectF::new(0.0, 0.0, width, height);

    if palette.night {
        canvas.fill_rect(full, RgbaColor::BLACK);
    } else {
        canvas.fill_rect(full, RgbaColor::rgb(0x07, 0x07, 0x09));
        let tint = RgbaColor::from_hex_or(&state.media.tint_hex, RgbaColor::rgb(0x1a, 0x14, 0x23))
            .with_alpha(0.533);
        let r = width.hypot(height) * 0.72;
        canvas.fill_radial_gradient_rect(
            full,
            PointF::new(width * 0.26, height * 0.48),
            r,
            r,
            &[
                GradientStop { pos: 0.0, color: tint },
                GradientStop { pos: 0.56, color: RgbaColor::new(7, 7, 11, 0.52) },
                GradientStop { pos: 1.0, color: RgbaColor::new(4, 4, 8, 0.80) },
            ],
        );
        canvas.fill_linear_gradient_rect(
            full,
            PointF::new(0.0, 0.0),
            PointF::new(0.0, height),
            &[
                GradientStop { pos: 0.0, color: RgbaColor::new(0, 0, 0, 0.34) },
                GradientStop { pos: 0.28, color: RgbaColor::new(0, 0, 0, 0.06) },
                GradientStop { pos: 0.74, color: RgbaColor::new(0, 0, 0, 0.12) },
                GradientStop { pos: 1.0, color: RgbaColor::new(0, 0, 0, 0.44) },
            ],
        );
    }

    let container_w = (width * 0.92).min(1540.0);
    let pad_x = if width >= 640.0 { 48.0 } else { 32.0 };
    let inner_w = container_w - pad_x * 2.0;
    let inner_x = (width - container_w) * 0.5 + pad_x;
    let gap = 40.0;
    let col_unit = (inner_w - gap * 11.0) / 12.0;
    let left_col_w = col_unit * 5.0 + gap * 4.0;
    let right_x = inner_x + left_col_w + gap;
    let right_w = col_unit * 7.0 + gap * 6.0;

    // --- Left 5 Cols: Album Cover + Track Info + Seek + Transport ---
    let cover_sz = (width * 0.25).min(height * 0.38).clamp(190.0, 380.0);
    let info_w = cover_sz.max(240.0);
    // Exact CSS stack: cover + gap-5(20) + [info(16.5+4+32.5+2+24=79) + gap-3(12) + seek(24+6+18=48) + gap-3(12) + transport(4+56=60)]
    let left_block_h = cover_sz + 20.0 + 79.0 + 12.0 + 48.0 + 12.0 + 60.0;
    let left_y = (height - left_block_h) * 0.5;

    let cover_rect = RectF::new(inner_x, left_y, cover_sz, cover_sz);
    let rad = (155.0_f32 - 90.0).to_radians();
    let dx = rad.cos();
    let dy = rad.sin();
    let half_len = (cover_rect.w * dx.abs() + cover_rect.h * dy.abs()) * 0.5;
    canvas.fill_linear_gradient_rounded_rect(
        cover_rect,
        32.0,
        PointF::new(cover_rect.center_x() - dx * half_len, cover_rect.center_y() - dy * half_len),
        PointF::new(cover_rect.center_x() + dx * half_len, cover_rect.center_y() + dy * half_len),
        &[
            GradientStop { pos: 0.0, color: palette.card_bg_top },
            GradientStop { pos: 1.0, color: palette.card_bg_bottom },
        ],
    );
    let cover_border = if palette.night {
        palette.card_border
    } else {
        RgbaColor::new(255, 255, 255, 0.24)
    };
    canvas.stroke_rounded_rect(cover_rect.inset(0.5, 0.5), 31.5, cover_border, 1.0);
    draw_music_icon(
        canvas,
        cover_rect.center_x() - 36.0,
        cover_rect.center_y() - 36.0,
        72.0,
        palette.text_secondary,
    );

    let mut cy = left_y + cover_sz + 20.0;
    let status_lbl = if state.media.is_playing {
        if state.language.is_id() { "SEDANG DIPUTAR" } else { "NOW PLAYING" }
    } else if state.language.is_id() {
        "DIJEDA"
    } else {
        "PAUSED"
    };
    canvas.draw_text(
        RectF::new(inner_x, cy, info_w, 16.5),
        status_lbl,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 700,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.12,
            no_wrap: true,
        },
    );
    cy += 20.5;
    canvas.draw_text_ellipsis(
        RectF::new(inner_x, cy, info_w, 32.5),
        &state.media.title,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 26.0,
            weight: 700,
            color: palette.text_primary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: -0.02,
            no_wrap: true,
        },
    );
    cy += 34.5;
    canvas.draw_text_ellipsis(
        RectF::new(inner_x, cy, info_w, 24.0),
        &state.media.artist,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 16.0,
            weight: 500,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        },
    );
    cy += 24.0 + 12.0; // artist + gap-3

    // Seek bar inside py-2 button (8px top + 8px bar + 8px bottom = 24px)
    let track_col = if palette.night {
        palette.muted_chip_bg
    } else {
        RgbaColor::new(255, 255, 255, 0.18)
    };
    let fill_col = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::WHITE
    };
    let pct = if state.media.live_duration_sec > 0.0 {
        (state.media.live_position_sec / state.media.live_duration_sec).clamp(0.0, 1.0) as f32
    } else {
        0.0
    };
    let bar_y = cy + 8.0;
    canvas.fill_rounded_rect(RectF::new(inner_x, bar_y, info_w, 8.0), 4.0, track_col);
    if pct > 0.0 {
        canvas.fill_rounded_rect(RectF::new(inner_x, bar_y, info_w * pct, 8.0), 4.0, fill_col);
    }
    cy += 24.0 + 6.0; // seek button + gap-1.5

    let time_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.0,
        weight: 600,
        color: palette.text_secondary,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(inner_x, cy, 60.0, 18.0), &fmt_sec(state.media.live_position_sec), time_style);
    canvas.draw_text(
        RectF::new(inner_x + info_w - 60.0, cy, 60.0, 18.0),
        &fmt_sec(state.media.live_duration_sec),
        TextStyle { align: TextAlign::Right, ..time_style },
    );
    cy += 18.0 + 12.0 + 4.0; // timestamps + gap-3 + pt-1

    // Transport buttons (left-aligned on desktop md:justify-start, gap-7 = 28px)
    let btn_cy = cy + 28.0;
    let prev_cx = inner_x + 22.0;
    let play_cx = inner_x + 44.0 + 28.0 + 28.0;
    let next_cx = play_cx + 28.0 + 28.0 + 22.0;

    draw_skip_back_icon(canvas, prev_cx - 11.5, btn_cy - 11.5, 23.0, palette.text_primary.with_alpha(0.75));
    canvas.fill_circle(PointF::new(play_cx, btn_cy), 28.0, fill_col);
    if state.media.is_playing {
        draw_pause_icon(canvas, play_cx - 12.0, btn_cy - 12.0, 24.0, RgbaColor::BLACK);
    } else {
        draw_play_icon(canvas, play_cx - 11.0, btn_cy - 12.0, 24.0, RgbaColor::BLACK);
    }
    draw_skip_forward_icon(canvas, next_cx - 11.5, btn_cy - 11.5, 23.0, palette.text_primary.with_alpha(0.75));

    // --- Right 7 Cols: Synced Lyrics Viewport (exact py-36 + gap-5 + clamped scrollTo center) ---
    let lyr_h = (height * 0.66).min(620.0);
    let lyr_rect = RectF::new(right_x + 12.0, (height - lyr_h) * 0.5, right_w - 24.0, lyr_h);
    if state.lyrics.synced && !state.lyrics.lines.is_empty() {
        canvas.push_clip_rect(lyr_rect);
        let lyr_fs = (width * 0.024).min(height * 0.04).clamp(22.0, 40.0);
        let active_i = state.lyrics.active_index.max(0) as usize;
        let btn_pad_y = 2.0;
        let min_line_h = lyr_fs * 1.375;
        let line_gap = 20.0;
        let pad_y = 144.0;
        let text_w = (lyr_rect.w - 16.0).max(80.0);

        let measure_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: lyr_fs,
            weight: 700,
            color: palette.text_primary,
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: false,
            tracking_em: -0.02,
            no_wrap: false,
        };

        let mut measured: Vec<(f32, f32)> = Vec::with_capacity(state.lyrics.lines.len());
        let mut y_acc = pad_y;
        for line in &state.lyrics.lines {
            let tm = canvas.measure_text(&line.text, measure_style, text_w);
            let h = tm.height.max(min_line_h).min(min_line_h * 4.0);
            let box_h = h + btn_pad_y * 2.0;
            measured.push((y_acc, box_h));
            y_acc += box_h + line_gap;
        }

        let scroll_top = measured
            .get(active_i)
            .map(|&(top, box_h)| (top - lyr_rect.h * 0.5 + box_h * 0.5).max(0.0))
            .unwrap_or(0.0);

        for (idx, line) in state.lyrics.lines.iter().enumerate() {
            let (top, box_h) = measured[idx];
            let btn_y = lyr_rect.y + top - scroll_top;
            if btn_y + box_h < lyr_rect.y - 4.0 || btn_y > lyr_rect.bottom() + 4.0 {
                continue;
            }
            let is_active = idx == active_i;
            let is_past = idx < active_i;

            // Smooth vertical edge mask matching CSS linear-gradient(transparent 0%, #000 16%, #000 84%, transparent 100%)
            let rel = ((btn_y + box_h * 0.5) - lyr_rect.y) / lyr_rect.h;
            let edge_fade = if rel < 0.16 {
                (rel / 0.16).clamp(0.0, 1.0)
            } else if rel > 0.84 {
                ((1.0 - rel) / 0.16).clamp(0.0, 1.0)
            } else {
                1.0
            };

            let base_alpha = if is_active { 1.0 } else if is_past { 0.36 } else { 0.56 };
            let col = if is_active {
                palette.text_primary.with_alpha(edge_fade)
            } else if palette.night {
                palette.text_secondary.with_alpha(base_alpha * edge_fade)
            } else {
                RgbaColor::new(255, 255, 255, 0.72 * base_alpha * edge_fade)
            };

            canvas.draw_text(
                RectF::new(lyr_rect.x + 8.0, btn_y + btn_pad_y, text_w, box_h - btn_pad_y * 2.0),
                &line.text,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: lyr_fs,
                    weight: 700,
                    color: col,
                    align: TextAlign::Left,
                    valign: VAlign::Top,
                    tabular_nums: false,
                    tracking_em: -0.02,
                    no_wrap: false,
                },
            );
        }
        canvas.pop_clip();
    }
}
