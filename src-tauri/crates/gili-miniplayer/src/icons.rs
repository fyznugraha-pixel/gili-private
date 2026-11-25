use gili_core::color::RgbaColor;
use gili_native_gfx::{GfxCanvas, PointF, RectF};

fn pt(cx: f32, cy: f32, size: f32, vx: f32, vy: f32) -> PointF {
    let s = size / 24.0;
    PointF::new(cx - size * 0.5 + vx * s, cy - size * 0.5 + vy * s)
}

/// Toolbar Bar mode icon: `<rect x="3" y="8" width="18" height="8" rx="3" /><path d="M8 12h8" />`
pub fn draw_bar_mode_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = 1.9 * s;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    c.stroke_rounded_rect(
        RectF::new(ox + 3.0 * s, oy + 8.0 * s, 18.0 * s, 8.0 * s),
        3.0 * s,
        color,
        sw,
    );
    c.draw_line(
        pt(cx, cy, size, 8.0, 12.0),
        pt(cx, cy, size, 16.0, 12.0),
        color,
        sw,
        true,
    );
}

/// Toolbar Card mode icon: `<rect x="6" y="3" width="12" height="18" rx="3" /><path d="M9 9h6M9 13h6M9 17h3" />`
pub fn draw_card_mode_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = 1.9 * s;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    c.stroke_rounded_rect(
        RectF::new(ox + 6.0 * s, oy + 3.0 * s, 12.0 * s, 18.0 * s),
        3.0 * s,
        color,
        sw,
    );
    c.draw_line(pt(cx, cy, size, 9.0, 9.0), pt(cx, cy, size, 15.0, 9.0), color, sw, true);
    c.draw_line(pt(cx, cy, size, 9.0, 13.0), pt(cx, cy, size, 15.0, 13.0), color, sw, true);
    c.draw_line(pt(cx, cy, size, 9.0, 17.0), pt(cx, cy, size, 12.0, 17.0), color, sw, true);
}

/// Lucide `RotateCw` (size=13, strokeWidth=2)
pub fn draw_rotate_cw_icon(
    c: &mut GfxCanvas<'_>,
    cx: f32,
    cy: f32,
    size: f32,
    color: RgbaColor,
    angle_deg: f32,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    let rotated = angle_deg.abs() > 0.01;
    if rotated {
        c.push_rotate(angle_deg, PointF::new(cx, cy));
    }
    c.draw_arc(PointF::new(cx, cy), 9.0 * s, 26.0, 310.0, color, sw, true);
    let arrow = [
        pt(cx, cy, size, 21.0, 3.0),
        pt(cx, cy, size, 21.0, 8.0),
        pt(cx, cy, size, 16.0, 8.0),
    ];
    c.draw_polyline(&arrow, color, sw, true, false);
    if rotated {
        c.pop_transform();
    }
}

/// Lucide `Share2` (size=13, strokeWidth=2)
pub fn draw_share_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    let r = 3.0 * s;
    c.stroke_circle(pt(cx, cy, size, 18.0, 5.0), r, color, sw);
    c.stroke_circle(pt(cx, cy, size, 6.0, 12.0), r, color, sw);
    c.stroke_circle(pt(cx, cy, size, 18.0, 19.0), r, color, sw);
    c.draw_line(
        pt(cx, cy, size, 8.59, 13.51),
        pt(cx, cy, size, 15.42, 17.49),
        color,
        sw,
        true,
    );
    c.draw_line(
        pt(cx, cy, size, 15.41, 6.51),
        pt(cx, cy, size, 8.59, 10.49),
        color,
        sw,
        true,
    );
}

/// Toolbar Pin icon: `<path d="M12 17v5M8 3h8l-1 6 3 3H6l3-3z" />`
pub fn draw_pin_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = 1.9 * s;
    let body = [
        pt(cx, cy, size, 8.0, 3.0),
        pt(cx, cy, size, 16.0, 3.0),
        pt(cx, cy, size, 15.0, 9.0),
        pt(cx, cy, size, 18.0, 12.0),
        pt(cx, cy, size, 6.0, 12.0),
        pt(cx, cy, size, 9.0, 9.0),
    ];
    c.draw_polyline(&body, color, sw, true, true);
    c.draw_line(
        pt(cx, cy, size, 12.0, 17.0),
        pt(cx, cy, size, 12.0, 22.0),
        color,
        sw,
        true,
    );
}

/// Toolbar Return-to-Notch icon: `<path d="M4 4h16M12 20V8M8 12l4-4 4 4" />`
pub fn draw_return_notch_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = 1.9 * s;
    c.draw_line(pt(cx, cy, size, 4.0, 4.0), pt(cx, cy, size, 20.0, 4.0), color, sw, true);
    c.draw_line(pt(cx, cy, size, 12.0, 20.0), pt(cx, cy, size, 12.0, 8.0), color, sw, true);
    let head = [
        pt(cx, cy, size, 8.0, 12.0),
        pt(cx, cy, size, 12.0, 8.0),
        pt(cx, cy, size, 16.0, 12.0),
    ];
    c.draw_polyline(&head, color, sw, true, false);
}

/// Lucide `Music` icon (size=20, strokeWidth=2) used in MediaThumbnail fallback
pub fn draw_music_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    let stem = [
        pt(cx, cy, size, 9.0, 18.0),
        pt(cx, cy, size, 9.0, 5.0),
        pt(cx, cy, size, 21.0, 3.0),
        pt(cx, cy, size, 21.0, 16.0),
    ];
    c.draw_polyline(&stem, color, sw, true, false);
    c.stroke_circle(pt(cx, cy, size, 6.0, 18.0), 3.0 * s, color, sw);
    c.stroke_circle(pt(cx, cy, size, 18.0, 16.0), 3.0 * s, color, sw);
}
