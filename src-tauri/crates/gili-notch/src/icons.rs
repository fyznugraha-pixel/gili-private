use crate::model::{ExpandedTabId, NotifHudKind};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF};

pub fn draw_weather_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, code: i32) {
    let cx = rect.center_x();
    let cy = rect.center_y();
    let s = rect.w.min(rect.h);
    let sw = (s * 0.14).max(1.0);

    if code == 0 || code == 1 || (code > 3 && code < 45) {
        let color = RgbaColor::rgb(255, 149, 0);
        let r = s * 0.22;
        canvas.stroke_circle(PointF::new(cx, cy), r, color, sw);
        for i in 0..8 {
            let ang = (i as f32) * std::f32::consts::FRAC_PI_4;
            let r1 = s * 0.34;
            let r2 = s * 0.45;
            canvas.draw_line(
                PointF::new(cx + ang.cos() * r1, cy + ang.sin() * r1),
                PointF::new(cx + ang.cos() * r2, cy + ang.sin() * r2),
                color,
                sw,
                true,
            );
        }
    } else if code == 2 || code == 3 || code == 45 || code == 48 {
        let color = RgbaColor::rgb(156, 163, 175);
        canvas.stroke_rounded_rect(
            RectF::new(rect.x + s * 0.12, rect.y + s * 0.36, s * 0.76, s * 0.40),
            s * 0.20,
            color,
            sw,
        );
    } else if (51..=67).contains(&code) || (80..=82).contains(&code) {
        let color = RgbaColor::rgb(96, 165, 250);
        canvas.stroke_rounded_rect(
            RectF::new(rect.x + s * 0.14, rect.y + s * 0.20, s * 0.72, s * 0.34),
            s * 0.17,
            color,
            sw,
        );
        for dx in [-0.18_f32, 0.0, 0.18] {
            canvas.draw_line(
                PointF::new(cx + s * dx, rect.y + s * 0.68),
                PointF::new(cx + s * (dx - 0.04), rect.y + s * 0.86),
                color,
                sw,
                true,
            );
        }
    } else if (71..=77).contains(&code) || code == 85 || code == 86 {
        let color = RgbaColor::rgb(125, 211, 252);
        for i in 0..3 {
            let ang = (i as f32) * std::f32::consts::PI / 3.0;
            let r = s * 0.40;
            canvas.draw_line(
                PointF::new(cx - ang.cos() * r, cy - ang.sin() * r),
                PointF::new(cx + ang.cos() * r, cy + ang.sin() * r),
                color,
                sw,
                true,
            );
        }
    } else {
        let color = RgbaColor::rgb(192, 132, 252);
        let pts = [
            PointF::new(cx + s * 0.06, rect.y + s * 0.14),
            PointF::new(cx - s * 0.18, cy + s * 0.04),
            PointF::new(cx + s * 0.02, cy + s * 0.04),
            PointF::new(cx - s * 0.08, rect.bottom() - s * 0.12),
        ];
        canvas.draw_polyline(&pts, color, sw, true, false);
    }
}

pub fn draw_chevron_left(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, stroke_w: f32) {
    let cx = rect.center_x();
    let cy = rect.center_y();
    let dx = rect.w * 0.16;
    let dy = rect.h * 0.26;
    canvas.draw_polyline(
        &[
            PointF::new(cx + dx, cy - dy),
            PointF::new(cx - dx, cy),
            PointF::new(cx + dx, cy + dy),
        ],
        color,
        stroke_w,
        true,
        false,
    );
}

pub fn draw_chevron_right(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, stroke_w: f32) {
    let cx = rect.center_x();
    let cy = rect.center_y();
    let dx = rect.w * 0.16;
    let dy = rect.h * 0.26;
    canvas.draw_polyline(
        &[
            PointF::new(cx - dx, cy - dy),
            PointF::new(cx + dx, cy),
            PointF::new(cx - dx, cy + dy),
        ],
        color,
        stroke_w,
        true,
        false,
    );
}

pub fn draw_bell_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, stroke_w: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    let cx = x + s * 0.5;
    let dome = [
        PointF::new(x + s * 0.18, y + s * 0.72),
        PointF::new(x + s * 0.26, y + s * 0.58),
        PointF::new(x + s * 0.26, y + s * 0.36),
        PointF::new(cx, y + s * 0.16),
        PointF::new(x + s * 0.74, y + s * 0.36),
        PointF::new(x + s * 0.74, y + s * 0.58),
        PointF::new(x + s * 0.82, y + s * 0.72),
    ];
    canvas.draw_polyline(&dome, color, stroke_w, true, true);
    canvas.draw_line(
        PointF::new(cx - s * 0.08, y + s * 0.85),
        PointF::new(cx + s * 0.08, y + s * 0.85),
        color,
        stroke_w,
        true,
    );
}

pub fn draw_settings_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, stroke_w: f32) {
    let cx = rect.center_x();
    let cy = rect.center_y();
    let s = rect.w.min(rect.h);
    canvas.stroke_circle(PointF::new(cx, cy), s * 0.14, color, stroke_w);
    canvas.stroke_circle(PointF::new(cx, cy), s * 0.31, color, stroke_w);
    for i in 0..8 {
        let ang = (i as f32) * std::f32::consts::FRAC_PI_4;
        let r1 = s * 0.32;
        let r2 = s * 0.43;
        canvas.draw_line(
            PointF::new(cx + ang.cos() * r1, cy + ang.sin() * r1),
            PointF::new(cx + ang.cos() * r2, cy + ang.sin() * r2),
            color,
            stroke_w,
            true,
        );
    }
}

pub fn draw_house_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, stroke_w: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    let cx = x + s * 0.5;
    let roof = [
        PointF::new(x + s * 0.14, y + s * 0.46),
        PointF::new(cx, y + s * 0.14),
        PointF::new(x + s * 0.86, y + s * 0.46),
    ];
    canvas.draw_polyline(&roof, color, stroke_w, true, false);
    let walls = [
        PointF::new(x + s * 0.22, y + s * 0.40),
        PointF::new(x + s * 0.22, y + s * 0.84),
        PointF::new(x + s * 0.78, y + s * 0.84),
        PointF::new(x + s * 0.78, y + s * 0.40),
    ];
    canvas.draw_polyline(&walls, color, stroke_w, true, false);
}

pub fn draw_volume_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, stroke_w: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    let cy = y + s * 0.5;
    let cone = [
        PointF::new(x + s * 0.14, cy - s * 0.14),
        PointF::new(x + s * 0.32, cy - s * 0.14),
        PointF::new(x + s * 0.52, y + s * 0.20),
        PointF::new(x + s * 0.52, y + s * 0.80),
        PointF::new(x + s * 0.32, cy + s * 0.14),
        PointF::new(x + s * 0.14, cy + s * 0.14),
    ];
    canvas.draw_polyline(&cone, color, stroke_w, true, true);
    canvas.draw_arc(PointF::new(x + s * 0.56, cy), s * 0.16, -42.0, 84.0, color, stroke_w, true);
    canvas.draw_arc(PointF::new(x + s * 0.56, cy), s * 0.30, -48.0, 96.0, color, stroke_w, true);
}

pub fn draw_cpu_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    let sw = (s * 0.13).max(1.0);
    canvas.stroke_rounded_rect(RectF::new(x + s * 0.22, y + s * 0.22, s * 0.56, s * 0.56), s * 0.10, color, sw);
    canvas.stroke_rounded_rect(RectF::new(x + s * 0.38, y + s * 0.38, s * 0.24, s * 0.24), 0.5, color, sw * 0.85);
    for t in [0.38_f32, 0.62] {
        canvas.draw_line(PointF::new(x + s * t, y + s * 0.08), PointF::new(x + s * t, y + s * 0.22), color, sw, true);
        canvas.draw_line(PointF::new(x + s * t, y + s * 0.78), PointF::new(x + s * t, y + s * 0.92), color, sw, true);
        canvas.draw_line(PointF::new(x + s * 0.08, y + s * t), PointF::new(x + s * 0.22, y + s * t), color, sw, true);
        canvas.draw_line(PointF::new(x + s * 0.78, y + s * t), PointF::new(x + s * 0.92, y + s * t), color, sw, true);
    }
}

pub fn draw_music_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, stroke_w: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    canvas.stroke_circle(PointF::new(x + s * 0.30, y + s * 0.74), s * 0.11, color, stroke_w);
    canvas.stroke_circle(PointF::new(x + s * 0.72, y + s * 0.66), s * 0.11, color, stroke_w);
    canvas.draw_polyline(
        &[
            PointF::new(x + s * 0.41, y + s * 0.72),
            PointF::new(x + s * 0.41, y + s * 0.24),
            PointF::new(x + s * 0.83, y + s * 0.16),
            PointF::new(x + s * 0.83, y + s * 0.64),
        ],
        color,
        stroke_w,
        true,
        false,
    );
}

pub fn draw_play_triangle(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let s = rect.w.min(rect.h);
    let cx = rect.center_x() + 0.5;
    let cy = rect.center_y();
    let pts = [
        PointF::new(cx - s * 0.28, cy - s * 0.36),
        PointF::new(cx + s * 0.38, cy),
        PointF::new(cx - s * 0.28, cy + s * 0.36),
    ];
    canvas.fill_polygon(&pts, color);
}

pub fn draw_message_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, stroke_w: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    // Lucide MessageSquare exact silhouette (24x24 viewBox: M21 15a2 2 0 0 1-2 2H7l-4 4V5a2 2 0 0 1 2-2h14a2 2 0 0 1 2 2z)
    let pts = [
        PointF::new(x + s * 0.13, y + s * 0.17),
        PointF::new(x + s * 0.87, y + s * 0.17),
        PointF::new(x + s * 0.87, y + s * 0.71),
        PointF::new(x + s * 0.30, y + s * 0.71),
        PointF::new(x + s * 0.13, y + s * 0.88),
    ];
    canvas.draw_polyline(&pts, color, stroke_w * 0.85, true, true);
}

pub fn draw_zap_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, stroke_w: f32) {
    let s = rect.w.min(rect.h);
    let cx = rect.center_x();
    let cy = rect.center_y();
    let pts = [
        PointF::new(cx + s * 0.06, rect.y + s * 0.12),
        PointF::new(cx - s * 0.24, cy + s * 0.04),
        PointF::new(cx + s * 0.02, cy + s * 0.04),
        PointF::new(cx - s * 0.06, rect.bottom() - s * 0.12),
        PointF::new(cx + s * 0.24, cy - s * 0.04),
        PointF::new(cx - s * 0.02, cy - s * 0.04),
    ];
    canvas.draw_polyline(&pts, color, stroke_w, true, true);
}

pub fn draw_clipboard_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, stroke_w: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    canvas.stroke_rounded_rect(RectF::new(x + s * 0.34, y + s * 0.12, s * 0.32, s * 0.16), s * 0.06, color, stroke_w);
    canvas.stroke_rounded_rect(RectF::new(x + s * 0.20, y + s * 0.22, s * 0.60, s * 0.66), s * 0.10, color, stroke_w);
}

pub fn draw_notif_box_icon(
    canvas: &mut GfxCanvas<'_>,
    box_rect: RectF,
    radius: f32,
    kind: NotifHudKind,
    icon_size: f32,
) {
    let (bg, fg) = match kind {
        NotifHudKind::Volume => (RgbaColor::new(10, 132, 255, 0.15), RgbaColor::rgb(10, 132, 255)),
        NotifHudKind::Brightness => (RgbaColor::new(255, 149, 0, 0.15), RgbaColor::rgb(255, 149, 0)),
        NotifHudKind::Battery => (RgbaColor::new(52, 199, 89, 0.15), RgbaColor::rgb(52, 199, 89)),
        NotifHudKind::Clipboard => (RgbaColor::new(10, 132, 255, 0.15), RgbaColor::rgb(10, 132, 255)),
        NotifHudKind::Message => (RgbaColor::new(56, 130, 246, 0.15), RgbaColor::rgb(141, 184, 255)),
        _ => (RgbaColor::new(56, 130, 246, 0.15), RgbaColor::rgb(141, 184, 255)),
    };
    canvas.fill_rounded_rect(box_rect, radius, bg);
    let icon_rect = RectF::new(
        box_rect.center_x() - icon_size * 0.5,
        box_rect.center_y() - icon_size * 0.5,
        icon_size,
        icon_size,
    );
    let sw = (icon_size * 0.10).max(1.5);
    match kind {
        NotifHudKind::Volume => draw_volume_icon(canvas, icon_rect, fg, sw),
        NotifHudKind::Brightness => draw_weather_icon(canvas, icon_rect, 0),
        NotifHudKind::Battery => draw_zap_icon(canvas, icon_rect, fg, sw),
        NotifHudKind::Clipboard => draw_clipboard_icon(canvas, icon_rect, fg, sw),
        NotifHudKind::Message => draw_message_icon(canvas, icon_rect, fg, sw),
        _ => draw_bell_icon(canvas, icon_rect, fg, sw),
    }
}

pub fn draw_tab_nav_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, tab: ExpandedTabId, color: RgbaColor) {
    let sw = 1.5;
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    match tab {
        ExpandedTabId::MediaExpanded => draw_music_icon(canvas, rect, color, sw),
        ExpandedTabId::QuickControl => {
            for (row_y, knob_x) in [(0.28, 0.62), (0.52, 0.36), (0.76, 0.66)] {
                canvas.draw_line(PointF::new(x + s * 0.14, y + s * row_y), PointF::new(x + s * 0.86, y + s * row_y), color, sw * 0.9, true);
                canvas.fill_circle(PointF::new(x + s * knob_x, y + s * row_y), s * 0.10, color);
            }
        }
        ExpandedTabId::AiChat => draw_message_icon(canvas, rect, color, sw),
        ExpandedTabId::Todo => {
            for row_y in [0.28, 0.52, 0.76] {
                canvas.fill_circle(PointF::new(x + s * 0.22, y + s * row_y), 1.2, color);
                canvas.draw_line(PointF::new(x + s * 0.38, y + s * row_y), PointF::new(x + s * 0.86, y + s * row_y), color, sw * 0.9, true);
            }
        }
        ExpandedTabId::Pomodoro => {
            canvas.stroke_circle(PointF::new(x + s * 0.5, y + s * 0.56), s * 0.32, color, sw);
            canvas.draw_line(PointF::new(x + s * 0.5, y + s * 0.56), PointF::new(x + s * 0.5, y + s * 0.38), color, sw, true);
            canvas.draw_line(PointF::new(x + s * 0.38, y + s * 0.14), PointF::new(x + s * 0.62, y + s * 0.14), color, sw, true);
        }
        ExpandedTabId::DropShelf => {
            canvas.stroke_rounded_rect(RectF::new(x + s * 0.14, y + s * 0.22, s * 0.72, s * 0.60), s * 0.10, color, sw);
            canvas.draw_line(PointF::new(x + s * 0.5, y + s * 0.38), PointF::new(x + s * 0.5, y + s * 0.66), color, sw, true);
        }
        ExpandedTabId::SysMonitor => {
            canvas.draw_polyline(
                &[
                    PointF::new(x + s * 0.10, y + s * 0.52),
                    PointF::new(x + s * 0.32, y + s * 0.52),
                    PointF::new(x + s * 0.44, y + s * 0.22),
                    PointF::new(x + s * 0.58, y + s * 0.80),
                    PointF::new(x + s * 0.70, y + s * 0.52),
                    PointF::new(x + s * 0.90, y + s * 0.52),
                ],
                color,
                sw,
                true,
                false,
            );
        }
        ExpandedTabId::MiniNote => {
            canvas.stroke_rounded_rect(RectF::new(x + s * 0.20, y + s * 0.14, s * 0.60, s * 0.72), s * 0.08, color, sw);
            canvas.draw_line(PointF::new(x + s * 0.34, y + s * 0.40), PointF::new(x + s * 0.66, y + s * 0.40), color, sw * 0.85, true);
            canvas.draw_line(PointF::new(x + s * 0.34, y + s * 0.60), PointF::new(x + s * 0.58, y + s * 0.60), color, sw * 0.85, true);
        }
        ExpandedTabId::Clipboard => draw_clipboard_icon(canvas, rect, color, sw),
        ExpandedTabId::VolumeMixer => draw_volume_icon(canvas, rect, color, sw),
        ExpandedTabId::NotifCenter => draw_bell_icon(canvas, rect, color, sw),
        ExpandedTabId::Settings => draw_settings_icon(canvas, rect, color, sw),
        ExpandedTabId::WaterReminder | ExpandedTabId::PrayerReminder => {
            canvas.stroke_circle(PointF::new(x + s * 0.5, y + s * 0.52), s * 0.30, color, sw);
        }
    }
}
