use crate::icons::{draw_check_icon, draw_cloud_sun_icon, draw_droplets_icon, draw_map_pin_icon};
use crate::model::StandbyState;
use gili_core::color::RgbaColor;
use gili_core::i18n::describe_weather_code;
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

/// Computes `(grid_y, cell_h)` for the 5-prayer row so paint and hit-testing match across all resolutions.
pub(crate) fn weather_board_prayer_row_bounds(width: f32, height: f32) -> (f32, f32) {
    let temp_fs = (width * 0.078).min(height * 0.13).clamp(64.0, 124.0);
    let desc_fs = (width * 0.022).min(height * 0.038).clamp(20.0, 32.0);
    let hijri_fs = (width * 0.0115).min(height * 0.02).clamp(13.0, 16.0);
    let loc_fs = (width * 0.012).min(height * 0.021).clamp(13.0, 17.0);
    let water_fs = (width * 0.036).min(height * 0.062).clamp(34.0, 54.0);
    let water_sub_fs = (width * 0.0115).min(height * 0.02).clamp(13.0, 15.5);
    let p_name_fs = (width * 0.0125).min(height * 0.022).clamp(13.5, 18.0);
    let p_time_fs = (width * 0.026).min(height * 0.046).clamp(24.0, 40.0);

    let loc_h = loc_fs * 1.5;
    let desc_h = desc_fs * 1.5;
    let hijri_h = hijri_fs * 1.5;
    let water_hdr_h = 20.25;
    let water_val_h = water_fs * 1.25;
    let water_sub_h = water_sub_fs * 1.5;
    let hy_block_h = water_hdr_h + 16.0 + water_val_h + 4.0 + water_sub_h;

    let left_weather_h = loc_h + 8.0 + (temp_fs * 0.855 + desc_h * 0.27 + 4.0 + hijri_h).max(temp_fs);
    let top_h = left_weather_h.max(hy_block_h);

    let p_hdr_h = 19.5;
    let p_name_h = p_name_fs * 1.5;
    let p_cell_h = 8.0 + p_name_h + 8.0 + p_time_fs + 8.0;
    let bot_h = 33.0 + p_hdr_h + 20.0 + p_cell_h;
    let total_h = top_h + 40.0 + bot_h;
    let top_y = (height - total_h) * 0.5;
    let div_y = top_y + top_h + 40.0;
    let p_hdr_y = div_y + 33.0;
    let grid_top = p_hdr_y + p_hdr_h + 20.0;
    (grid_top, p_cell_h)
}

/// 1:1 Direct2D port of src/components/standby/views/StandbyWeatherBoardView.tsx
pub fn paint_weather_board_view(canvas: &mut GfxCanvas<'_>, width: f32, height: f32, state: &StandbyState) {
    let palette = StandbyPalette::resolve(state.night, &state.config.clock_accent);
    canvas.fill_rect(RectF::new(0.0, 0.0, width, height), palette.bg);

    let container_w = (width * 0.90).min(1460.0);
    let pad_x = if width >= 640.0 { 40.0 } else { 24.0 };
    let inner_w = container_w - pad_x * 2.0;
    let inner_x = (width - container_w) * 0.5 + pad_x;

    let temp_fs = (width * 0.078).min(height * 0.13).clamp(64.0, 124.0);
    let desc_fs = (width * 0.022).min(height * 0.038).clamp(20.0, 32.0);
    let hijri_fs = (width * 0.0115).min(height * 0.02).clamp(13.0, 16.0);
    let loc_fs = (width * 0.012).min(height * 0.021).clamp(13.0, 17.0);
    let water_fs = (width * 0.036).min(height * 0.062).clamp(34.0, 54.0);
    let water_sub_fs = (width * 0.0115).min(height * 0.02).clamp(13.0, 15.5);
    let p_name_fs = (width * 0.0125).min(height * 0.022).clamp(13.5, 18.0);
    let p_time_fs = (width * 0.026).min(height * 0.046).clamp(24.0, 40.0);

    let loc_h = loc_fs * 1.5;
    let desc_h = desc_fs * 1.5;
    let hijri_h = hijri_fs * 1.5;
    let water_hdr_h = 20.25;
    let water_val_h = water_fs * 1.25; // leading-tight
    let water_sub_h = water_sub_fs * 1.5;
    let hy_block_h = water_hdr_h + 16.0 + water_val_h + 4.0 + water_sub_h;

    // Left hero height: loc + mt-2 + (temp baseline aligned with desc first child + mt-1 + hijri below)
    let left_weather_h = loc_h + 8.0 + (temp_fs * 0.855 + desc_h * 0.27 + 4.0 + hijri_h).max(temp_fs);
    let top_h = left_weather_h.max(hy_block_h);

    let p_hdr_h = 19.5;
    let p_name_h = p_name_fs * 1.5;
    let p_cell_h = 8.0 + p_name_h + 8.0 + p_time_fs + 8.0; // py-2 + name + gap-2 + time(leading-none) + py-2
    let bot_h = 33.0 + p_hdr_h + 20.0 + p_cell_h; // border-t + pt-8 + hdr + gap-5 + grid
    let total_h = top_h + 40.0 + bot_h;
    let top_y = (height - total_h) * 0.5;

    let grid_gap = 40.0;
    let col_unit = (inner_w - grid_gap * 2.0) / 3.0;
    let left_w = col_unit * 2.0 + grid_gap;
    let right_x = inner_x + left_w + grid_gap;
    let right_w = col_unit;

    // --- Left 2 Cols: Weather Hero ---
    let icon_col = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0xff, 0x9f, 0x0a)
    };
    let left_y = top_y + (top_h - left_weather_h) * 0.5;
    let loc_name = state
        .weather
        .as_ref()
        .map(|w| w.location_name.as_str())
        .unwrap_or(&state.prayer.location_name);
    draw_map_pin_icon(canvas, inner_x, left_y + (loc_h - 16.0) * 0.5, 16.0, palette.text_secondary);
    canvas.draw_text_ellipsis(
        RectF::new(inner_x + 24.0, left_y, left_w - 100.0, loc_h),
        loc_name,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: loc_fs,
            weight: 600,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        },
    );

    if let Some(w) = &state.weather {
        let temp_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: temp_fs,
            weight: 700,
            color: palette.text_primary,
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: true,
            tracking_em: -0.045,
            no_wrap: true,
        };
        let mt = canvas.measure_text(&w.temp, temp_style, left_w);
        let half_lead = (mt.height - temp_fs) * 0.5;
        let temp_y = left_y + loc_h + 8.0 - half_lead;
        let baseline = temp_y + mt.baseline;
        canvas.draw_text(RectF::new(inner_x, temp_y, mt.width + 12.0, mt.height + 6.0), &w.temp, temp_style);

        let dx = inner_x + mt.width + 24.0;
        let dw = (inner_x + left_w - 76.0 - dx).max(60.0);
        let desc = describe_weather_code(w.code, state.language);
        let desc_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: desc_fs,
            weight: 600,
            color: palette.text_primary,
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let hijri_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: hijri_fs,
            weight: 400,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let md = canvas.measure_text(desc, desc_style, dw);
        // CSS flex items-baseline aligns the FIRST child (Partly Cloudy) baseline to temp baseline
        let desc_y = baseline - md.baseline;
        let desc_box_bottom = desc_y + md.height * 0.5 + desc_h * 0.5;
        let hijri_y = desc_box_bottom + 4.0;
        canvas.draw_text_ellipsis(RectF::new(dx, desc_y, dw, md.height + 4.0), desc, desc_style);
        canvas.draw_text_ellipsis(
            RectF::new(dx, hijri_y, dw, hijri_h),
            &state.prayer.hijri_date,
            hijri_style,
        );
    }

    draw_cloud_sun_icon(
        canvas,
        inner_x + left_w - 58.0,
        top_y + (top_h - 58.0) * 0.5,
        58.0,
        icon_col,
    );

    // --- Right 1 Col: Hydration & Tasks with left 1px divider ---
    let hy_y = top_y + (top_h - hy_block_h) * 0.5;
    canvas.draw_line(
        PointF::new(right_x + 0.5, hy_y),
        PointF::new(right_x + 0.5, hy_y + hy_block_h),
        palette.card_border,
        1.0,
        false,
    );
    let rx = right_x + 41.0;
    let rw = (right_w - 41.0).max(80.0);
    let water_accent = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0x32, 0xad, 0xe6)
    };

    draw_droplets_icon(canvas, rx, hy_y + (water_hdr_h - 15.0) * 0.5, 15.0, water_accent);
    canvas.draw_text_ellipsis(
        RectF::new(rx + 21.0, hy_y, rw - 68.0, water_hdr_h),
        if state.language.is_id() { "HIDRASI & TUGAS" } else { "HYDRATION & TASKS" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.5,
            weight: 700,
            color: water_accent,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.08,
            no_wrap: true,
        },
    );
    canvas.draw_text(
        RectF::new(rx + rw - 52.0, hy_y, 52.0, water_hdr_h),
        &format!("{}%", state.hydration.percent),
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.5,
            weight: 700,
            color: palette.text_secondary,
            align: TextAlign::Right,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        },
    );

    canvas.draw_text(
        RectF::new(rx, hy_y + water_hdr_h + 16.0, rw, water_val_h),
        &format!("{:.2} L", state.hydration.total_l),
        TextStyle {
            family: FontFamilyKind::Sans,
            size: water_fs,
            weight: 700,
            color: palette.text_primary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        },
    );
    let goal_str = if state.language.is_id() {
        format!("Target {:.1} L · {} tugas tersisa", state.hydration.target_l, state.pending_todos)
    } else {
        format!("Goal {:.1} L · {} tasks remaining", state.hydration.target_l, state.pending_todos)
    };
    canvas.draw_text_ellipsis(
        RectF::new(rx, hy_y + water_hdr_h + 16.0 + water_val_h + 4.0, rw, water_sub_h),
        &goal_str,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: water_sub_fs,
            weight: 400,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        },
    );

    // --- Bottom Strip: 5-Prayer Daily Schedule ---
    let div_y = top_y + top_h + 40.0;
    canvas.draw_line(
        PointF::new(inner_x, div_y + 0.5),
        PointF::new(inner_x + inner_w, div_y + 0.5),
        palette.card_border,
        1.0,
        false,
    );

    let p_hdr_y = div_y + 33.0;
    let prayer_accent = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0x30, 0xd1, 0x58)
    };
    let next_name = state
        .prayer
        .entries
        .get(state.prayer.next_index)
        .map(|e| if state.language.is_id() { e.name_id } else { e.name_en })
        .unwrap_or("Dhuhr");
    let hdr_left = if state.language.is_id() {
        format!(
            "JADWAL SHOLAT · BERIKUTNYA {} DALAM {}",
            next_name.to_uppercase(),
            state.prayer.countdown_text.to_uppercase()
        )
    } else {
        format!(
            "PRAYER TIMES · NEXT {} IN {}",
            next_name.to_uppercase(),
            state.prayer.countdown_text.to_uppercase()
        )
    };
    canvas.draw_text_ellipsis(
        RectF::new(inner_x, p_hdr_y, inner_w - 130.0, p_hdr_h),
        &hdr_left,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.0,
            weight: 700,
            color: prayer_accent,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.08,
            no_wrap: true,
        },
    );

    let done_prayers = state.prayer.entries.iter().filter(|e| e.completed).count();
    let done_str = if state.language.is_id() {
        format!("{}/5 selesai", done_prayers)
    } else {
        format!("{}/5 completed", done_prayers)
    };
    canvas.draw_text(
        RectF::new(inner_x + inner_w - 130.0, p_hdr_y, 130.0, p_hdr_h),
        &done_str,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.0,
            weight: 500,
            color: palette.text_secondary,
            align: TextAlign::Right,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        },
    );

    let grid_y = p_hdr_y + p_hdr_h + 20.0 + 8.0;
    let p_gap = 24.0;
    let p_col_w = (inner_w - p_gap * 4.0) / 5.0;

    for (idx, entry) in state.prayer.entries.iter().take(5).enumerate() {
        let is_next = idx == state.prayer.next_index;
        let is_done = entry.completed;
        let alpha = if is_next { 1.0 } else if is_done { 0.55 } else { 0.80 };
        let px = inner_x + (idx as f32) * (p_col_w + p_gap);
        let p_name = if state.language.is_id() { entry.name_id } else { entry.name_en };

        let name_col = if is_next {
            prayer_accent
        } else {
            palette.text_secondary.with_alpha(alpha)
        };
        let name_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: p_name_fs,
            weight: 600,
            color: name_col,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let mn = canvas.measure_text(p_name, name_style, p_col_w - 24.0);
        canvas.draw_text(RectF::new(px, grid_y, mn.width + 4.0, p_name_h), p_name, name_style);

        if is_done {
            let cx = px + mn.width + 8.0 + 8.0;
            let cy = grid_y + p_name_h * 0.5;
            canvas.fill_circle(PointF::new(cx, cy), 8.0, prayer_accent.with_alpha(alpha));
            draw_check_icon(canvas, cx - 5.5, cy - 5.5, 11.0, RgbaColor::BLACK, 3.0);
        }

        let time_col = if is_next {
            prayer_accent
        } else {
            palette.text_primary.with_alpha(alpha)
        };
        let time_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: p_time_fs,
            weight: 700,
            color: time_col,
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let mt = canvas.measure_text(&entry.time, time_style, p_col_w);
        let pt_half = (mt.height - p_time_fs) * 0.5;
        canvas.draw_text(
            RectF::new(px, grid_y + p_name_h + 8.0 - pt_half, p_col_w, mt.height + 2.0),
            &entry.time,
            time_style,
        );
    }
}
