use crate::icons::draw_battery_icon;
use crate::model::{StandbyBatteryState, StandbyDateTime};
use gili_core::color::RgbaColor;
use gili_core::i18n::{month_short, weekday_long, Language};
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

/// 1:1 Direct2D port of src/components/standby/widgets/StandbyDigitalClockWidget.tsx
pub fn paint_digital_clock_widget(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    viewport_w: f32,
    viewport_h: f32,
    now: &StandbyDateTime,
    palette: &StandbyPalette,
    use_24h: bool,
    show_seconds: bool,
    language: Language,
    battery: Option<&StandbyBatteryState>,
) {
    let pad_x = if viewport_w >= 640.0 { 20.0 } else { 12.0 };
    let inner = bounds.inset(pad_x, 8.0);

    // Top bar: date + battery
    let date_size = (viewport_w * 0.013).min(viewport_h * 0.022).clamp(13.5, 18.0);
    let date_label = if language.is_id() {
        format!(
            "{}, {} {}",
            weekday_long(now.weekday, language),
            now.day,
            month_short(now.month, language)
        )
    } else {
        format!(
            "{}, {} {}",
            weekday_long(now.weekday, language),
            month_short(now.month, language),
            now.day
        )
    };
    let date_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: date_size,
        weight: 600,
        color: palette.text_secondary,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: -0.02,
        no_wrap: true,
    };
    let header_h = 24.0;
    canvas.draw_text(
        RectF::new(inner.x, inner.y, inner.w - 72.0, header_h),
        &date_label,
        date_style,
    );

    if let Some(batt) = battery {
        let batt_col = if batt.is_charging && !palette.night {
            RgbaColor::rgb(0x30, 0xd1, 0x58)
        } else {
            palette.text_secondary
        };
        let pct_str = format!("{}%", batt.percent);
        let pct_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.0,
            weight: 600,
            color: batt_col,
            align: TextAlign::Right,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let pm = canvas.measure_text(&pct_str, pct_style, 60.0);
        let total_w = 15.0 + 6.0 + pm.width;
        let bx = inner.right() - total_w;
        draw_battery_icon(
            canvas,
            bx,
            inner.y + (header_h - 15.0) * 0.5,
            15.0,
            batt_col,
            batt.is_charging,
        );
        canvas.draw_text(
            RectF::new(bx + 21.0, inner.y, pm.width + 2.0, header_h),
            &pct_str,
            pct_style,
        );
    }

    // Center big time + seconds/period baseline aligned
    let (hours, minutes, seconds, period) = now.format_time_parts(use_24h);
    let main_size = (viewport_w * 0.078).min(viewport_h * 0.135).clamp(58.0, 130.0);
    let sec_size = (viewport_w * 0.022).min(viewport_h * 0.04).clamp(18.0, 34.0);
    let per_size = (viewport_w * 0.012).min(viewport_h * 0.02).clamp(12.0, 17.0);
    let main_col = if palette.night {
        palette.text_primary
    } else {
        palette.accent
    };

    let main_text = format!("{}:{}", hours, minutes);
    let colon_opacity = if show_seconds {
        if now.second % 2 == 0 { 0.92 } else { 0.42 }
    } else {
        0.92
    };
    let main_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: main_size,
        weight: 900,
        color: main_col,
        align: TextAlign::Left,
        valign: VAlign::Top,
        tabular_nums: true,
        tracking_em: -0.05,
        no_wrap: true,
    };
    let mm = canvas.measure_text(&main_text, main_style, inner.w);
    let center_y = inner.y + header_h + (inner.h - header_h - 8.0) * 0.5;
    let main_top = center_y - mm.height * 0.5;
    let baseline_y = main_top + mm.baseline;

    canvas.draw_time_text(
        RectF::new(inner.x, main_top, mm.width + 12.0, mm.height + 4.0),
        &main_text,
        main_style,
        hours.chars().count() as u32,
        colon_opacity,
        None,
    );

    let side_x = inner.x + mm.width + 10.0;
    if show_seconds {
        let sec_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: sec_size,
            weight: 700,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: true,
            tracking_em: -0.02,
            no_wrap: true,
        };
        let sm = canvas.measure_text(&seconds, sec_style, 80.0);
        // Matches pb-1 (4px) lift on the seconds/period column
        let y_off = 4.0 + if !period.is_empty() { per_size + 4.0 } else { 0.0 };
        canvas.draw_text(
            RectF::new(side_x, baseline_y - sm.baseline - y_off, sm.width + 6.0, sm.height + 4.0),
            &seconds,
            sec_style,
        );
    }
    if !period.is_empty() {
        let per_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: per_size,
            weight: 700,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: false,
            tracking_em: 0.1,
            no_wrap: true,
        };
        let pm = canvas.measure_text(period, per_style, 60.0);
        canvas.draw_text(
            RectF::new(side_x, baseline_y - pm.baseline, pm.width + 6.0, pm.height + 4.0),
            period,
            per_style,
        );
    }
}
