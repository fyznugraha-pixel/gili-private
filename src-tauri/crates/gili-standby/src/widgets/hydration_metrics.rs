use crate::icons::{draw_cpu_icon, draw_droplets_icon, draw_plus_icon};
use crate::model::{StandbyHydrationState, StandbySystemMetricsState};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

/// 1:1 Direct2D port of src/components/standby/widgets/StandbyHydrationMetricsWidget.tsx (Hydration mode)
pub fn paint_hydration_widget(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    viewport_w: f32,
    viewport_h: f32,
    palette: &StandbyPalette,
    language: Language,
    water: &StandbyHydrationState,
) {
    let pad_x = if viewport_w >= 640.0 { 20.0 } else { 12.0 };
    let inner = bounds.inset(pad_x, 8.0);
    let accent = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0x32, 0xad, 0xe6)
    };

    // Header
    let hdr_h = 20.25;
    draw_droplets_icon(canvas, inner.x, inner.y + (hdr_h - 15.0) * 0.5, 15.0, accent);
    canvas.draw_text(
        RectF::new(inner.x + 23.0, inner.y, inner.w - 80.0, hdr_h),
        if language.is_id() { "HIDRASI HARI INI" } else { "DAILY HYDRATION" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.5,
            weight: 700,
            color: accent,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.08,
            no_wrap: true,
        },
    );
    let pct_str = format!("{}%", water.percent);
    canvas.draw_text(
        RectF::new(inner.x + inner.w - 64.0, inner.y, 64.0, hdr_h),
        &pct_str,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.5,
            weight: 600,
            color: palette.text_secondary,
            align: TextAlign::Right,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        },
    );

    // Bottom progress bar + +250ml pill button (py-2 + text-[13px] = 35.5px)
    let btn_h = 35.5;
    let btn_y = inner.bottom() - btn_h;
    let btn_text = format!("{}ml", water.cup_ml);
    let btn_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 13.0,
        weight: 600,
        color: RgbaColor::BLACK,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let bm = canvas.measure_text(&btn_text, btn_style, 100.0);
    let btn_w = 16.0 + 14.0 + 4.0 + bm.width + 16.0;
    let btn_x = inner.right() - btn_w;

    let bar_h = 10.0;
    let bar_y = btn_y + (btn_h - bar_h) * 0.5;
    let bar_w = (btn_x - 16.0 - inner.x).max(40.0);
    canvas.fill_rounded_rect(RectF::new(inner.x, bar_y, bar_w, bar_h), bar_h * 0.5, palette.muted_chip_bg);
    let fill_w = bar_w * ((water.percent as f32) / 100.0).clamp(0.0, 1.0);
    if fill_w > 1.0 {
        canvas.fill_rounded_rect(RectF::new(inner.x, bar_y, fill_w, bar_h), bar_h * 0.5, accent);
    }

    canvas.fill_rounded_rect(RectF::new(btn_x, btn_y, btn_w, btn_h), btn_h * 0.5, accent);
    draw_plus_icon(canvas, btn_x + 16.0, btn_y + (btn_h - 14.0) * 0.5, 14.0, RgbaColor::BLACK);
    canvas.draw_text(
        RectF::new(btn_x + 16.0 + 18.0, btn_y, bm.width + 4.0, btn_h),
        &btn_text,
        btn_style,
    );

    // Center big liters number
    let big_fs = (viewport_w * 0.055).min(viewport_h * 0.095).clamp(44.0, 80.0);
    let sub_fs = (viewport_w * 0.016).min(viewport_h * 0.028).clamp(15.0, 22.0);
    let val_str = format!("{:.2}", water.total_l);
    let tgt_str = format!("/ {:.1} L", water.target_l);

    let val_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: big_fs,
        weight: 700,
        color: palette.text_primary,
        align: TextAlign::Left,
        valign: VAlign::Top,
        tabular_nums: true,
        tracking_em: -0.025,
        no_wrap: true,
    };
    let tgt_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: sub_fs,
        weight: 600,
        color: palette.text_secondary,
        align: TextAlign::Left,
        valign: VAlign::Top,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let mv = canvas.measure_text(&val_str, val_style, inner.w);
    let mt = canvas.measure_text(&tgt_str, tgt_style, inner.w);
    let cy = inner.y + hdr_h + (btn_y - (inner.y + hdr_h)) * 0.5;
    let val_top = cy - mv.height * 0.5;
    let baseline = val_top + mv.baseline;

    canvas.draw_text(RectF::new(inner.x, val_top, mv.width + 8.0, mv.height + 4.0), &val_str, val_style);
    canvas.draw_text(
        RectF::new(inner.x + mv.width + 10.0, baseline - mt.baseline, mt.width + 8.0, mt.height + 4.0),
        &tgt_str,
        tgt_style,
    );
}

/// 1:1 Direct2D port of src/components/standby/widgets/StandbyHydrationMetricsWidget.tsx (System mode)
pub fn paint_system_metrics_widget(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    viewport_w: f32,
    viewport_h: f32,
    palette: &StandbyPalette,
    language: Language,
    metrics: Option<&StandbySystemMetricsState>,
) {
    let pad_x = if viewport_w >= 640.0 { 20.0 } else { 12.0 };
    let inner = bounds.inset(pad_x, 8.0);
    let accent = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0x30, 0xd1, 0x58)
    };

    let hdr_h = 19.5;
    draw_cpu_icon(canvas, inner.x, inner.y + (hdr_h - 15.0) * 0.5, 15.0, accent);
    canvas.draw_text(
        RectF::new(inner.x + 23.0, inner.y, inner.w - 90.0, hdr_h),
        if language.is_id() { "PERFORMA SISTEM" } else { "SYSTEM TELEMETRY" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.5,
            weight: 700,
            color: accent,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.08,
            no_wrap: true,
        },
    );

    let Some(m) = metrics else {
        canvas.draw_text(
            RectF::new(inner.x, inner.y + hdr_h, inner.w, inner.h - hdr_h),
            if language.is_id() {
                "Membaca sensor sistem..."
            } else {
                "Reading live system metrics..."
            },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 15.0,
                weight: 500,
                color: palette.text_secondary,
                align: TextAlign::Left,
                valign: VAlign::Center,
                tabular_nums: false,
                tracking_em: 0.0,
                no_wrap: true,
            },
        );
        return;
    };

    let ghz = format!("{:.1} GHz", m.cpu_speed_ghz);
    canvas.draw_text(
        RectF::new(inner.x + inner.w - 86.0, inner.y, 86.0, hdr_h),
        &ghz,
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

    let num_fs = (viewport_w * 0.046).min(viewport_h * 0.08).clamp(38.0, 68.0);
    let col_gap = 24.0;
    let col_w = (inner.w - col_gap) * 0.5;
    let num_line_h = num_fs * 1.25; // leading-tight
    let block_h = 8.0 + 20.0 + 4.0 + num_line_h + 4.0 + 20.25; // pt-2 + inline span line + mt-1 + num + mt-1 + sub
    let top_y = inner.y + hdr_h + (inner.h - hdr_h - block_h) * 0.5 + 10.5;

    let lbl_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.5,
        weight: 600,
        color: palette.text_secondary,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.08,
        no_wrap: true,
    };
    let num_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: num_fs,
        weight: 700,
        color: palette.text_primary,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };

    // CPU col
    canvas.draw_text(RectF::new(inner.x, top_y, col_w, 18.75), "CPU", lbl_style);
    canvas.draw_text(
        RectF::new(inner.x, top_y + 23.0, col_w, num_line_h),
        &format!("{}%", m.cpu_usage.round() as i32),
        num_style,
    );

    // RAM col
    let col2_x = inner.x + col_w + col_gap;
    canvas.draw_text(RectF::new(col2_x, top_y, col_w, 18.75), "RAM", lbl_style);
    canvas.draw_text(
        RectF::new(col2_x, top_y + 23.0, col_w, num_line_h),
        &format!("{}%", m.mem_usage.round() as i32),
        num_style,
    );
    let mem_sub = format!("{:.1} / {:.0} GB", m.mem_used_gb, m.mem_total_gb);
    canvas.draw_text_ellipsis(
        RectF::new(col2_x, top_y + 23.0 + num_line_h + 4.0, col_w, 20.25),
        &mem_sub,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.5,
            weight: 400,
            color: palette.text_secondary,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        },
    );
}
