use crate::icons::draw_check_circle_icon;
use crate::model::StandbyDateTime;
use gili_core::color::RgbaColor;
use gili_core::i18n::{month_long, Language};
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

/// 1:1 Direct2D port of src/components/standby/widgets/StandbyCalendarWidget.tsx
pub fn paint_calendar_widget(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    viewport_w: f32,
    viewport_h: f32,
    now: &StandbyDateTime,
    palette: &StandbyPalette,
    language: Language,
    pending_count: usize,
) {
    let pad_x = if viewport_w >= 640.0 { 20.0 } else { 12.0 };
    let pad_y = 8.0;
    let inner = bounds.inset(pad_x, pad_y);

    // Header: Month Year (uppercase, crimson/night) + pending badge pill
    let month_size = (viewport_w * 0.013).min(viewport_h * 0.022).clamp(13.0, 18.0);
    let month_label = format!("{} {}", month_long(now.month, language), now.year).to_uppercase();
    let month_color = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0xff, 0x45, 0x3a)
    };
    let month_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: month_size,
        weight: 700,
        color: month_color,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.08,
        no_wrap: true,
    };

    let badge_text = if pending_count > 0 {
        if language.is_id() {
            format!("{} tugas aktif", pending_count)
        } else {
            format!("{} pending", pending_count)
        }
    } else if language.is_id() {
        "Semua selesai".to_string()
    } else {
        "All clear".to_string()
    };
    let badge_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.5,
        weight: 500,
        color: palette.text_secondary,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let bm = canvas.measure_text(&badge_text, badge_style, 220.0);
    let badge_h: f32 = 25.0;
    let badge_w = 12.0 + 13.0 + 6.0 + bm.width + 12.0;
    let header_h = badge_h.max(month_size * 1.4);

    canvas.draw_text(
        RectF::new(inner.x, inner.y, inner.w - badge_w - 8.0, header_h),
        &month_label,
        month_style,
    );

    let badge_x = inner.right() - badge_w;
    let badge_y = inner.y + (header_h - badge_h) * 0.5;
    canvas.fill_rounded_rect(
        RectF::new(badge_x, badge_y, badge_w, badge_h),
        badge_h * 0.5,
        palette.muted_chip_bg,
    );
    draw_check_circle_icon(
        canvas,
        badge_x + 12.0,
        badge_y + (badge_h - 13.0) * 0.5,
        13.0,
        palette.text_secondary,
    );
    canvas.draw_text(
        RectF::new(badge_x + 12.0 + 13.0 + 6.0, badge_y, bm.width + 4.0, badge_h),
        &badge_text,
        badge_style,
    );

    // Calendar 7-column grid centered vertically in remaining height (pt-2 included inside my-auto block)
    let first_day = now.first_day_weekday() as usize;
    let days_in_month = now.days_in_month() as usize;
    let total_cells = ((first_day + days_in_month + 6) / 7) * 7;
    let num_rows = total_cells / 7;

    let day_header_h = 20.0;
    let row_gap = 4.0;
    let cell_h = (viewport_w * 0.04).min(viewport_h * 0.042).clamp(26.0, 40.0);
    let circle_d = (viewport_w * 0.038).min(viewport_h * 0.04).clamp(26.0, 38.0);
    let day_font = (viewport_w * 0.0125).min(viewport_h * 0.021).clamp(12.5, 17.0);

    let pt_grid = 8.0;
    let grid_h = pt_grid
        + day_header_h
        + row_gap
        + (num_rows as f32) * cell_h
        + ((num_rows.saturating_sub(1)) as f32) * row_gap;
    let avail_y = inner.y + header_h;
    let avail_h = (inner.bottom() - avail_y).max(grid_h);
    let grid_top = avail_y + (avail_h - grid_h) * 0.5 + pt_grid;
    let col_w = inner.w / 7.0;

    let day_names: [&str; 7] = if language.is_id() {
        ["M", "S", "S", "R", "K", "J", "S"]
    } else {
        ["S", "M", "T", "W", "T", "F", "S"]
    };
    let sunday_col = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0xff, 0x5a, 0x5f)
    };

    for (idx, name) in day_names.iter().enumerate() {
        let style = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 700,
            color: if idx == 0 && !palette.night {
                sunday_col
            } else {
                palette.text_secondary
            },
            align: TextAlign::Center,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text(
            RectF::new(inner.x + (idx as f32) * col_w, grid_top, col_w, day_header_h),
            name,
            style,
        );
    }

    let cells_top = grid_top + day_header_h + row_gap;
    for idx in 0..total_cells {
        if idx < first_day || idx >= first_day + days_in_month {
            continue;
        }
        let day = (idx - first_day + 1) as u8;
        let row = idx / 7;
        let col = idx % 7;
        let is_today = day == now.day;
        let is_sunday = col == 0;

        let cx = inner.x + (col as f32 + 0.5) * col_w;
        let cy = cells_top + (row as f32) * (cell_h + row_gap) + cell_h * 0.5;

        if is_today {
            let today_bg = if palette.night {
                palette.text_primary
            } else {
                RgbaColor::rgb(0xff, 0x45, 0x3a)
            };
            canvas.fill_circle(PointF::new(cx, cy), circle_d * 0.5, today_bg);
        }

        let style = TextStyle {
            family: FontFamilyKind::Sans,
            size: day_font,
            weight: if is_today { 800 } else { 600 },
            color: if is_today {
                RgbaColor::BLACK
            } else if is_sunday && !palette.night {
                sunday_col
            } else {
                palette.text_primary
            },
            align: TextAlign::Center,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let label = day.to_string();
        canvas.draw_text(
            RectF::new(cx - circle_d * 0.5, cy - circle_d * 0.5, circle_d, circle_d),
            &label,
            style,
        );
    }
}
