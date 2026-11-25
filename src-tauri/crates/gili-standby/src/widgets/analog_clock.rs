use crate::model::StandbyDateTime;
use gili_core::color::RgbaColor;
use gili_core::i18n::{weekday_short_upper, Language};
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, GradientStop, PointF, RectF, TextAlign, TextStyle, VAlign};
use std::f32::consts::PI;

/// 1:1 Direct2D port of src/components/standby/widgets/StandbyAnalogClockWidget.tsx
/// Renders inside a square `bounds` centered on `bounds.center_x(), bounds.center_y()`.
pub fn paint_analog_clock(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    now: &StandbyDateTime,
    palette: &StandbyPalette,
    show_seconds: bool,
    language: Language,
) {
    let dial_size = bounds.w.min(bounds.h);
    let ox = bounds.x + (bounds.w - dial_size) * 0.5;
    let oy = bounds.y + (bounds.h - dial_size) * 0.5;
    let s = dial_size / 220.0;
    let center = PointF::new(ox + 110.0 * s, oy + 110.0 * s);

    // 1. Dial circle with exact SVG radialGradient (cx=50%, cy=24%, r=76% of r=105 bounding box)
    let dial_r = 105.0 * s;
    let grad_center = PointF::new(ox + 110.0 * s, oy + (5.0 + 210.0 * 0.24) * s);
    let grad_radius = 210.0 * 0.76 * s;
    let stops = if palette.night {
        [
            GradientStop { pos: 0.0, color: RgbaColor::rgb(0x12, 0x04, 0x06) },
            GradientStop { pos: 1.0, color: RgbaColor::BLACK },
        ]
    } else {
        [
            GradientStop { pos: 0.0, color: RgbaColor::rgb(0x15, 0x16, 0x1b) },
            GradientStop { pos: 1.0, color: RgbaColor::rgb(0x07, 0x07, 0x09) },
        ]
    };
    canvas.fill_radial_gradient_circle(center, dial_r, grad_center, grad_radius, &stops);

    let border_col = if palette.night {
        RgbaColor::new(255, 69, 58, 0.24)
    } else {
        RgbaColor::new(255, 255, 255, 0.12)
    };
    canvas.stroke_circle(center, dial_r, border_col, 1.2 * s);

    // 2. 60 railway ticks (isHour: innerR 89..98 w=2.1, else 93..98 w=1.0)
    for idx in 0..60 {
        let is_hour = idx % 5 == 0;
        let angle = (idx as f32) * 6.0 * PI / 180.0;
        let inner_r = if is_hour { 89.0 } else { 93.0 };
        let outer_r = 98.0;
        let p0 = PointF::new(
            ox + (110.0 + angle.sin() * inner_r) * s,
            oy + (110.0 - angle.cos() * inner_r) * s,
        );
        let p1 = PointF::new(
            ox + (110.0 + angle.sin() * outer_r) * s,
            oy + (110.0 - angle.cos() * outer_r) * s,
        );
        let col = if is_hour {
            palette.text_primary.with_alpha(0.92)
        } else {
            palette.text_secondary.with_alpha(0.34)
        };
        canvas.draw_line(p0, p1, col, (if is_hour { 2.1 } else { 1.0 }) * s, true);
    }

    // 3. 12 clock numerals at r = 74, baseline-aligned to match SVG <text y="...">
    for i in 0..12 {
        let num = if i == 0 { 12 } else { i };
        let is_cardinal = num % 3 == 0;
        let angle = (i as f32) * 30.0 * PI / 180.0;
        let r = 74.0;
        let x = ox + (110.0 + angle.sin() * r) * s;
        let y_baseline = oy + (110.0 - angle.cos() * r + if is_cardinal { 5.2 } else { 4.6 }) * s;

        let text = num.to_string();
        let style = TextStyle {
            family: FontFamilyKind::Sans,
            size: (if is_cardinal { 15.5 } else { 13.0 }) * s,
            weight: if is_cardinal { 700 } else { 600 },
            color: palette
                .text_primary
                .with_alpha(if is_cardinal { 0.98 } else { 0.78 }),
            align: TextAlign::Center,
            valign: VAlign::Top,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let m = canvas.measure_text(&text, style, 60.0 * s);
        let box_w = 50.0 * s;
        canvas.draw_text(
            RectF::new(x - box_w * 0.5, y_baseline - m.baseline, box_w, m.height + 4.0),
            &text,
            style,
        );
    }

    // 4. Weekday + Day badge at (110, 148) baseline
    let accent_color = if palette.night {
        palette.text_primary
    } else {
        RgbaColor::rgb(0xff, 0x9f, 0x0a)
    };
    let date_label = format!("{} {}", weekday_short_upper(now.weekday, language), now.day);
    let date_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5 * s,
        weight: 700,
        color: accent_color,
        align: TextAlign::Center,
        valign: VAlign::Top,
        tabular_nums: false,
        tracking_em: 0.14,
        no_wrap: true,
    };
    let dm = canvas.measure_text(&date_label, date_style, 140.0 * s);
    let date_box_w = 140.0 * s;
    canvas.draw_text(
        RectF::new(
            center.x - date_box_w * 0.5,
            oy + 148.0 * s - dm.baseline,
            date_box_w,
            dm.height + 4.0,
        ),
        &date_label,
        date_style,
    );

    // 5. Hour & Minute hands
    let hours = (now.hour % 12) as f32;
    let minutes = now.minute as f32;
    let seconds = now.second as f32;
    let hour_angle = hours * 30.0 + minutes * 0.5;
    let minute_angle = minutes * 6.0;
    let second_angle = seconds * 6.0;

    canvas.push_rotate(hour_angle, center);
    canvas.draw_line(
        center,
        PointF::new(ox + 110.0 * s, oy + 92.0 * s),
        palette.text_primary,
        2.4 * s,
        true,
    );
    canvas.fill_rounded_rect(
        RectF::new(ox + 106.7 * s, oy + 59.0 * s, 6.6 * s, 36.0 * s),
        3.3 * s,
        palette.text_primary,
    );
    canvas.pop_transform();

    canvas.push_rotate(minute_angle, center);
    canvas.draw_line(
        center,
        PointF::new(ox + 110.0 * s, oy + 90.0 * s),
        palette.text_primary,
        2.2 * s,
        true,
    );
    canvas.fill_rounded_rect(
        RectF::new(ox + 107.4 * s, oy + 34.0 * s, 5.2 * s, 58.0 * s),
        2.6 * s,
        palette.text_primary,
    );
    canvas.pop_transform();

    // 6. Second hand & center pin
    if show_seconds {
        canvas.push_rotate(second_angle, center);
        canvas.draw_line(
            PointF::new(ox + 110.0 * s, oy + 127.0 * s),
            PointF::new(ox + 110.0 * s, oy + 25.0 * s),
            accent_color,
            1.6 * s,
            true,
        );
        canvas.fill_circle(PointF::new(ox + 110.0 * s, oy + 127.0 * s), 2.2 * s, accent_color);
        canvas.pop_transform();
    }
    canvas.fill_circle(center, 4.6 * s, accent_color);
    canvas.fill_circle(center, 1.9 * s, RgbaColor::BLACK);
}
