use crate::icons::{draw_battery_icon, draw_cloud_sun_icon, draw_music_icon};
use crate::model::StandbyState;
use crate::widgets::analog_clock::paint_analog_clock;
use gili_core::color::RgbaColor;
use gili_core::config::standby::StandbyClockStyle;
use gili_core::i18n::{describe_weather_code, month_long, weekday_long};
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{
    FontFamilyKind, GfxCanvas, GradientStop, PointF, RectF, TextAlign, TextStyle, VAlign,
};

/// 1:1 Direct2D port of src/components/standby/views/StandbyClockFaceView.tsx
pub fn paint_clock_face_view(canvas: &mut GfxCanvas<'_>, width: f32, height: f32, state: &StandbyState) {
    let palette = StandbyPalette::resolve(state.night, &state.config.clock_accent);
    canvas.fill_rect(RectF::new(0.0, 0.0, width, height), palette.bg);

    let (hours, minutes, seconds, period) = state.now.format_time_parts(state.config.use_24h);
    let primary_color = if palette.night {
        palette.text_primary
    } else {
        palette.accent
    };
    let use_glass_grad = !palette.night && palette.accent_hex_is_mist;
    let colon_opacity = if state.config.show_seconds && !state.reduced_motion && !state.deep_eco_active {
        if state.now.second % 2 == 0 { 0.92 } else { 0.42 }
    } else {
        0.92
    };

    // Measure 3 vertical blocks (top meta row, center clock, bottom media chip) with gap = 24px (gap-6)
    let meta_size = (width * 0.013).min(height * 0.022).clamp(14.0, 18.0);
    let meta_h = (meta_size * 1.45).ceil();

    let clock_h = match state.config.clock_style {
        StandbyClockStyle::AnalogRail => (width * 0.46).min(height * 0.54).clamp(250.0, 480.0) + 24.0,
        StandbyClockStyle::EditorialSerif => {
            let fs = (width * 0.155).min(height * 0.28).clamp(88.0, 275.0);
            fs * 0.98 + 40.0
        }
        StandbyClockStyle::MinimalMono => {
            let fs = (width * 0.14).min(height * 0.26).clamp(82.0, 248.0);
            fs + 32.0
        }
        StandbyClockStyle::BoldDuo => {
            let fs = (width * 0.165).min(height * 0.29).clamp(92.0, 290.0);
            fs * 0.96 + 40.0
        }
    };

    let has_media = !state.media.title.trim().is_empty();
    let media_h = if has_media { 44.0 } else { 0.0 };
    let gap = 24.0;
    let total_h = meta_h + gap + clock_h + if has_media { gap + media_h } else { 0.0 };
    let top_y = (height - total_h) * 0.5;

    // --- 1. Top Metadata Strip (Date · Weather · Battery) ---
    paint_meta_strip(canvas, width, top_y, meta_h, meta_size, state, &palette);

    // --- 2. Center Clock ---
    let clock_top = top_y + meta_h + gap;
    match state.config.clock_style {
        StandbyClockStyle::AnalogRail => {
            let dial = (width * 0.46).min(height * 0.54).clamp(250.0, 480.0);
            let rect = RectF::new((width - dial) * 0.5, clock_top + 12.0, dial, dial);
            paint_analog_clock(
                canvas,
                rect,
                &state.now,
                &palette,
                state.config.show_seconds,
                state.language,
            );
        }
        StandbyClockStyle::EditorialSerif => {
            let main_fs = (width * 0.155).min(height * 0.28).clamp(88.0, 275.0);
            let sec_fs = (width * 0.034).min(height * 0.06).clamp(26.0, 58.0);
            let per_fs = (width * 0.024).min(height * 0.044).clamp(20.0, 40.0);
            paint_digital_face(
                canvas,
                width,
                clock_top,
                clock_h,
                &hours,
                &minutes,
                &seconds,
                period,
                FontFamilyKind::Serif,
                main_fs,
                700,
                -0.03,
                sec_fs,
                600,
                per_fs,
                colon_opacity,
                primary_color,
                use_glass_grad,
                state.config.show_seconds,
                !state.config.use_24h,
                &palette,
            );
        }
        StandbyClockStyle::MinimalMono => {
            let main_fs = (width * 0.14).min(height * 0.26).clamp(82.0, 248.0);
            let sec_fs = (width * 0.032).min(height * 0.055).clamp(24.0, 54.0);
            paint_digital_face(
                canvas,
                width,
                clock_top,
                clock_h,
                &hours,
                &minutes,
                &seconds,
                period,
                FontFamilyKind::Mono,
                main_fs,
                300,
                -0.04,
                sec_fs,
                400,
                0.0,
                colon_opacity,
                primary_color,
                use_glass_grad,
                state.config.show_seconds,
                false,
                &palette,
            );
        }
        StandbyClockStyle::BoldDuo => {
            let main_fs = (width * 0.165).min(height * 0.29).clamp(92.0, 290.0);
            let sec_fs = (width * 0.038).min(height * 0.066).clamp(28.0, 64.0);
            let per_fs = (width * 0.017).min(height * 0.03).clamp(14.0, 24.0);
            paint_digital_face(
                canvas,
                width,
                clock_top,
                clock_h,
                &hours,
                &minutes,
                &seconds,
                period,
                FontFamilyKind::Sans,
                main_fs,
                900,
                -0.05,
                sec_fs,
                700,
                per_fs,
                colon_opacity,
                primary_color,
                use_glass_grad,
                state.config.show_seconds,
                !state.config.use_24h,
                &palette,
            );
        }
    }

    // --- 3. Bottom Media Pill ---
    if has_media {
        let media_top = clock_top + clock_h + gap;
        paint_media_pill(canvas, width, height, media_top, media_h, state, &palette);
    }
}

fn paint_meta_strip(
    canvas: &mut GfxCanvas<'_>,
    width: f32,
    top_y: f32,
    row_h: f32,
    font_size: f32,
    state: &StandbyState,
    palette: &StandbyPalette,
) {
    let full_date = if state.language.is_id() {
        format!(
            "{}, {} {}",
            weekday_long(state.now.weekday, state.language),
            state.now.day,
            month_long(state.now.month, state.language)
        )
    } else {
        format!(
            "{}, {} {}",
            weekday_long(state.now.weekday, state.language),
            month_long(state.now.month, state.language),
            state.now.day
        )
    };

    let base_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: font_size,
        weight: 600,
        color: palette.text_secondary,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.025,
        no_wrap: true,
    };
    let primary_style = TextStyle {
        color: palette.text_primary,
        tabular_nums: true,
        tracking_em: 0.0,
        ..base_style
    };
    let dot_style = TextStyle {
        color: palette.text_secondary.with_alpha(0.35),
        tracking_em: 0.0,
        ..base_style
    };

    let m_date = canvas.measure_text(&full_date, base_style, 600.0);
    let m_dot = canvas.measure_text("·", dot_style, 20.0);

    let weather_parts = state.weather.as_ref().map(|w| {
        let desc = describe_weather_code(w.code, state.language);
        let mt = canvas.measure_text(&w.temp, primary_style, 100.0);
        let md = canvas.measure_text(desc, TextStyle { tracking_em: 0.0, ..base_style }, 240.0);
        (w.temp.as_str(), desc, mt.width, md.width)
    });

    let batt_parts = state.battery.as_ref().map(|b| {
        let pct = format!("{}%", b.percent);
        let col = if b.is_charging && !palette.night {
            RgbaColor::rgb(0x30, 0xd1, 0x58)
        } else {
            palette.text_primary
        };
        let mb = canvas.measure_text(&pct, TextStyle { color: col, ..primary_style }, 80.0);
        (pct, b.is_charging, col, mb.width)
    });

    let gap_group = 20.0;
    let gap_inner = 8.0;
    let mut total_w = m_date.width;
    if let Some((_, _, tw, dw)) = &weather_parts {
        total_w += gap_group + m_dot.width + gap_inner + 17.0 + gap_inner + tw + gap_inner + dw;
    }
    if let Some((_, _, _, bw)) = &batt_parts {
        total_w += gap_group + m_dot.width + gap_inner + 17.0 + gap_inner + bw;
    }

    let mut cur_x = (width - total_w) * 0.5;
    canvas.draw_text(
        RectF::new(cur_x, top_y, m_date.width + 6.0, row_h),
        &full_date,
        base_style,
    );
    cur_x += m_date.width;

    if let Some((temp, desc, tw, dw)) = weather_parts {
        cur_x += gap_group;
        canvas.draw_text(RectF::new(cur_x, top_y, m_dot.width + 4.0, row_h), "·", dot_style);
        cur_x += m_dot.width + gap_inner;
        let icon_col = if palette.night {
            palette.text_primary
        } else {
            RgbaColor::rgb(0xff, 0x9f, 0x0a)
        };
        draw_cloud_sun_icon(canvas, cur_x, top_y + (row_h - 17.0) * 0.5, 17.0, icon_col);
        cur_x += 17.0 + gap_inner;
        canvas.draw_text(RectF::new(cur_x, top_y, tw + 6.0, row_h), temp, primary_style);
        cur_x += tw + gap_inner;
        canvas.draw_text(
            RectF::new(cur_x, top_y, dw + 6.0, row_h),
            desc,
            TextStyle { tracking_em: 0.0, ..base_style },
        );
        cur_x += dw;
    }

    if let Some((pct, is_charging, col, bw)) = batt_parts {
        cur_x += gap_group;
        canvas.draw_text(RectF::new(cur_x, top_y, m_dot.width + 4.0, row_h), "·", dot_style);
        cur_x += m_dot.width + gap_inner;
        draw_battery_icon(canvas, cur_x, top_y + (row_h - 17.0) * 0.5, 17.0, col, is_charging);
        cur_x += 17.0 + gap_inner;
        canvas.draw_text(
            RectF::new(cur_x, top_y, bw + 6.0, row_h),
            &pct,
            TextStyle { color: col, ..primary_style },
        );
    }
}

#[allow(clippy::too_many_arguments)]
fn paint_digital_face(
    canvas: &mut GfxCanvas<'_>,
    width: f32,
    clock_top: f32,
    clock_h: f32,
    hours: &str,
    minutes: &str,
    seconds: &str,
    period: &str,
    family: FontFamilyKind,
    main_fs: f32,
    main_weight: u32,
    tracking_em: f32,
    sec_fs: f32,
    sec_weight: u32,
    per_fs: f32,
    colon_opacity: f32,
    primary_color: RgbaColor,
    use_glass_grad: bool,
    show_seconds: bool,
    show_period: bool,
    palette: &StandbyPalette,
) {
    let main_style = TextStyle {
        family,
        size: main_fs,
        weight: main_weight,
        color: primary_color,
        align: TextAlign::Left,
        valign: VAlign::Top,
        tabular_nums: true,
        tracking_em,
        no_wrap: true,
    };
    let sec_family = match family {
        FontFamilyKind::Mono => FontFamilyKind::Mono,
        _ => FontFamilyKind::Sans,
    };
    let sec_style = TextStyle {
        family: sec_family,
        size: sec_fs,
        weight: sec_weight,
        color: palette.text_secondary,
        align: TextAlign::Left,
        valign: VAlign::Top,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };

    let full_time = format!("{}:{}", hours, minutes);
    let m_main = canvas.measure_text(&full_time, main_style, width);
    let m_s = if show_seconds {
        canvas.measure_text(seconds, sec_style, 200.0)
    } else {
        Default::default()
    };

    // Main span has px-2 (8px each side) + flex gap-4 (16px) => 24px visual distance to seconds
    let main_pad_x = 8.0;
    let gap = 16.0;
    let main_box_w = m_main.width + main_pad_x * 2.0;
    let total_w = main_box_w + if show_seconds { gap + m_s.width } else { 0.0 };
    let start_x = (width - total_w) * 0.5;
    let main_x = start_x + main_pad_x;
    let main_y = clock_top + (clock_h - m_main.height) * 0.5;
    let baseline_y = main_y + m_main.baseline;

    let grad_stops = [
        GradientStop { pos: 0.28, color: RgbaColor::WHITE },
        GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.72) },
    ];
    let colon_stops = [
        GradientStop { pos: 0.28, color: RgbaColor::WHITE.with_alpha(colon_opacity) },
        GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.72 * colon_opacity) },
    ];
    let g_start = PointF::new(0.0, main_y);
    let g_end = PointF::new(0.0, main_y + m_main.height);
    let colon_idx = hours.chars().count() as u32;

    canvas.draw_time_text(
        RectF::new(main_x, main_y, m_main.width + 24.0, m_main.height + 8.0),
        &full_time,
        main_style,
        colon_idx,
        colon_opacity,
        if use_glass_grad {
            Some((g_start, g_end, &grad_stops, &colon_stops))
        } else {
            None
        },
    );

    if show_seconds {
        let sx = start_x + main_box_w + gap;
        canvas.draw_text(
            RectF::new(sx, baseline_y - m_s.baseline, m_s.width + 12.0, m_s.height + 8.0),
            seconds,
            sec_style,
        );
    }

    if show_period && !period.is_empty() && per_fs > 0.0 {
        let per_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: per_fs,
            weight: 700,
            color: palette.accent,
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: false,
            tracking_em: 0.14,
            no_wrap: true,
        };
        let mp = canvas.measure_text(period, per_style, 120.0);
        let px = start_x + main_box_w + gap + if show_seconds { m_s.width + 12.0 } else { 0.0 };
        canvas.draw_text(
            RectF::new(px, baseline_y - mp.baseline, mp.width + 8.0, mp.height + 4.0),
            period,
            per_style,
        );
    }
}

fn paint_media_pill(
    canvas: &mut GfxCanvas<'_>,
    width: f32,
    height: f32,
    top_y: f32,
    row_h: f32,
    state: &StandbyState,
    palette: &StandbyPalette,
) {
    let font_size = (width * 0.0125).min(height * 0.021).clamp(13.5, 17.0);
    let title_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: font_size,
        weight: 600,
        color: palette.text_primary.with_alpha(0.9),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let artist_text = if state.media.artist.trim().is_empty() {
        String::new()
    } else {
        format!("· {}", state.media.artist)
    };
    let artist_style = TextStyle {
        color: palette.text_secondary.with_alpha(0.9),
        ..title_style
    };

    let mt = canvas.measure_text(&state.media.title, title_style, 360.0);
    let ma = if !artist_text.is_empty() {
        canvas.measure_text(&artist_text, artist_style, 240.0)
    } else {
        Default::default()
    };

    let gap = 12.0;
    let total_w = 32.0 + gap + mt.width + if !artist_text.is_empty() { gap + ma.width } else { 0.0 };
    let mut cur_x = (width - total_w) * 0.5;
    let cy = top_y + row_h * 0.5;

    // 32x32 circular chip + Music icon
    canvas.fill_circle(PointF::new(cur_x + 16.0, cy), 16.0, palette.muted_chip_bg);
    let music_col = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0xff, 0x9f, 0x0a)
    };
    draw_music_icon(canvas, cur_x + 8.5, cy - 7.5, 15.0, music_col);
    cur_x += 32.0 + gap;

    canvas.draw_text(
        RectF::new(cur_x, top_y, mt.width + 6.0, row_h),
        &state.media.title,
        title_style,
    );
    if !artist_text.is_empty() {
        cur_x += mt.width + gap;
        canvas.draw_text(
            RectF::new(cur_x, top_y, ma.width + 6.0, row_h),
            &artist_text,
            artist_style,
        );
    }
}
