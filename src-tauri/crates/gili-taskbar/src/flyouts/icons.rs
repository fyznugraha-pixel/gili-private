use gili_core::color::RgbaColor;
use gili_native_gfx::{GfxCanvas, PointF, RectF};

pub fn draw_chevron_left(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor, sw_mul: f32) {
    let s = sz / 24.0;
    c.draw_polyline(
        &[
            PointF::new(cx + 3.0 * s, cy - 6.0 * s),
            PointF::new(cx - 3.0 * s, cy),
            PointF::new(cx + 3.0 * s, cy + 6.0 * s),
        ],
        col,
        (sw_mul * s).max(1.2),
        true,
        false,
    );
}

pub fn draw_chevron_right(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor, sw_mul: f32) {
    let s = sz / 24.0;
    c.draw_polyline(
        &[
            PointF::new(cx - 3.0 * s, cy - 6.0 * s),
            PointF::new(cx + 3.0 * s, cy),
            PointF::new(cx - 3.0 * s, cy + 6.0 * s),
        ],
        col,
        (sw_mul * s).max(1.2),
        true,
        false,
    );
}

pub fn draw_chevron_down(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor, sw_mul: f32) {
    let s = sz / 24.0;
    c.draw_polyline(
        &[
            PointF::new(cx - 6.0 * s, cy - 3.0 * s),
            PointF::new(cx, cy + 3.0 * s),
            PointF::new(cx + 6.0 * s, cy - 3.0 * s),
        ],
        col,
        (sw_mul * s).max(1.2),
        true,
        false,
    );
}

pub fn draw_chevron_up(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    c.draw_polyline(
        &[
            PointF::new(cx - 6.0 * s, cy + 3.0 * s),
            PointF::new(cx, cy - 3.0 * s),
            PointF::new(cx + 6.0 * s, cy + 3.0 * s),
        ],
        col,
        (2.0 * s).max(1.2),
        true,
        false,
    );
}

pub fn draw_power_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.3);
    c.draw_arc(PointF::new(cx, cy + 1.0 * s), 7.5 * s, -52.0, 284.0, col, sw, true);
    c.draw_line(PointF::new(cx, cy - 9.0 * s), PointF::new(cx, cy - 1.0 * s), col, sw, true);
}

pub fn draw_user_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.25);
    c.stroke_circle(PointF::new(cx, cy - 4.5 * s), 3.8 * s, col, sw);
    c.draw_arc(PointF::new(cx, cy + 9.0 * s), 7.2 * s, 200.0, 140.0, col, sw, true);
}

pub fn draw_file_doc_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    c.stroke_rounded_rect(RectF::new(ox + 4.5 * s, oy + 2.5 * s, 15.0 * s, 19.0 * s), 2.0 * s, col, sw);
    c.draw_line(PointF::new(ox + 8.0 * s, oy + 11.5 * s), PointF::new(ox + 16.0 * s, oy + 11.5 * s), col, sw, true);
    c.draw_line(PointF::new(ox + 8.0 * s, oy + 15.5 * s), PointF::new(ox + 14.0 * s, oy + 15.5 * s), col, sw, true);
}

pub fn draw_folder_outline(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    c.stroke_rounded_rect(RectF::new(ox + 2.5 * s, oy + 5.5 * s, 19.0 * s, 14.0 * s), 2.0 * s, col, sw);
    c.draw_line(PointF::new(ox + 3.0 * s, oy + 9.0 * s), PointF::new(ox + 11.0 * s, oy + 9.0 * s), col, sw, true);
}

pub fn draw_code2_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    c.draw_polyline(
        &[PointF::new(cx - 5.5 * s, cy - 4.0 * s), PointF::new(cx - 9.5 * s, cy), PointF::new(cx - 5.5 * s, cy + 4.0 * s)],
        col, sw, true, false,
    );
    c.draw_polyline(
        &[PointF::new(cx + 5.5 * s, cy - 4.0 * s), PointF::new(cx + 9.5 * s, cy), PointF::new(cx + 5.5 * s, cy + 4.0 * s)],
        col, sw, true, false,
    );
    c.draw_line(PointF::new(cx + 2.0 * s, cy - 6.0 * s), PointF::new(cx - 2.0 * s, cy + 6.0 * s), col, sw, true);
}

pub fn draw_image_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    c.stroke_rounded_rect(RectF::new(ox + 3.0 * s, oy + 3.0 * s, 18.0 * s, 18.0 * s), 2.5 * s, col, sw);
    c.fill_circle(PointF::new(ox + 8.5 * s, oy + 8.5 * s), 1.6 * s, col);
    c.draw_polyline(
        &[PointF::new(ox + 5.0 * s, oy + 19.0 * s), PointF::new(ox + 12.0 * s, oy + 12.0 * s), PointF::new(ox + 19.0 * s, oy + 19.0 * s)],
        col, sw, true, false,
    );
}

pub fn draw_clock_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    c.stroke_circle(PointF::new(cx, cy), 9.0 * s, col, sw);
    c.draw_polyline(
        &[PointF::new(cx, cy - 5.0 * s), PointF::new(cx, cy), PointF::new(cx + 4.0 * s, cy + 2.0 * s)],
        col, sw, true, false,
    );
}

pub fn draw_bluetooth_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.3);
    c.draw_polyline(
        &[
            PointF::new(cx - 4.5 * s, cy - 4.5 * s),
            PointF::new(cx + 5.0 * s, cy + 4.5 * s),
            PointF::new(cx, cy + 9.0 * s),
            PointF::new(cx, cy - 9.0 * s),
            PointF::new(cx + 5.0 * s, cy - 4.5 * s),
            PointF::new(cx - 4.5 * s, cy + 4.5 * s),
        ],
        col,
        sw,
        true,
        false,
    );
}

pub fn draw_plane_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.25);
    c.draw_line(PointF::new(cx - 7.5 * s, cy + 7.5 * s), PointF::new(cx + 7.5 * s, cy - 7.5 * s), col, sw, true);
    c.draw_polyline(
        &[PointF::new(cx - 7.0 * s, cy - 2.0 * s), PointF::new(cx + 1.5 * s, cy - 1.5 * s), PointF::new(cx + 2.0 * s, cy + 7.0 * s)],
        col,
        sw,
        true,
        false,
    );
    c.draw_line(PointF::new(cx - 7.5 * s, cy + 3.5 * s), PointF::new(cx - 3.5 * s, cy + 7.5 * s), col, sw, true);
}

pub fn draw_accessibility_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.25);
    c.stroke_circle(PointF::new(cx, cy), 9.2 * s, col, sw);
    c.fill_circle(PointF::new(cx, cy - 4.6 * s), 1.3 * s, col);
    c.draw_line(PointF::new(cx - 4.5 * s, cy - 1.2 * s), PointF::new(cx + 4.5 * s, cy - 1.2 * s), col, sw, true);
    c.draw_polyline(
        &[PointF::new(cx - 3.0 * s, cy + 5.5 * s), PointF::new(cx, cy + 1.2 * s), PointF::new(cx + 3.0 * s, cy + 5.5 * s)],
        col,
        sw,
        true,
        false,
    );
}

pub fn draw_leaf_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.25);
    c.draw_polyline(
        &[
            PointF::new(cx - 6.0 * s, cy + 6.0 * s),
            PointF::new(cx - 6.5 * s, cy - 2.0 * s),
            PointF::new(cx + 1.0 * s, cy - 7.5 * s),
            PointF::new(cx + 8.0 * s, cy - 8.0 * s),
            PointF::new(cx + 7.0 * s, cy + 1.5 * s),
            PointF::new(cx + 1.0 * s, cy + 6.5 * s),
            PointF::new(cx - 6.0 * s, cy + 6.0 * s),
        ],
        col,
        sw,
        true,
        false,
    );
    c.draw_line(PointF::new(cx - 7.5 * s, cy + 7.5 * s), PointF::new(cx + 2.5 * s, cy - 2.5 * s), col, sw, true);
}

pub fn draw_sliders_horizontal(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.25);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    for (y, kx) in [(6.0, 14.0), (12.0, 8.5), (18.0, 15.5)] {
        c.draw_line(PointF::new(ox + 3.5 * s, oy + y * s), PointF::new(ox + 20.5 * s, oy + y * s), col, sw, true);
        c.draw_line(PointF::new(ox + kx * s, oy + (y - 2.3) * s), PointF::new(ox + kx * s, oy + (y + 2.3) * s), col, sw, true);
    }
}

pub fn draw_pencil_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    c.draw_polyline(
        &[
            PointF::new(cx - 7.5 * s, cy + 7.5 * s),
            PointF::new(cx - 6.0 * s, cy + 3.0 * s),
            PointF::new(cx + 4.5 * s, cy - 7.5 * s),
            PointF::new(cx + 7.5 * s, cy - 4.5 * s),
            PointF::new(cx - 3.0 * s, cy + 6.0 * s),
        ],
        col,
        sw,
        true,
        true,
    );
}

pub fn draw_headphones_outline(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (1.8 * s).max(1.2);
    c.draw_arc(PointF::new(cx, cy + 1.0 * s), 8.2 * s, 180.0, 180.0, col, sw, true);
    c.stroke_rounded_rect(RectF::new(cx - 9.2 * s, cy + 1.0 * s, 3.8 * s, 6.8 * s), 1.6 * s, col, sw);
    c.stroke_rounded_rect(RectF::new(cx + 5.4 * s, cy + 1.0 * s, 3.8 * s, 6.8 * s), 1.6 * s, col, sw);
}

pub fn draw_tv_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (1.8 * s).max(1.2);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    c.stroke_rounded_rect(RectF::new(ox + 2.5 * s, oy + 7.0 * s, 19.0 * s, 13.0 * s), 2.0 * s, col, sw);
    c.draw_polyline(
        &[PointF::new(ox + 8.0 * s, oy + 2.5 * s), PointF::new(cx, oy + 7.0 * s), PointF::new(ox + 16.0 * s, oy + 2.5 * s)],
        col, sw, true, false,
    );
}

pub fn draw_trash_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.15);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    c.draw_line(PointF::new(ox + 3.5 * s, oy + 6.5 * s), PointF::new(ox + 20.5 * s, oy + 6.5 * s), col, sw, true);
    c.stroke_rounded_rect(RectF::new(ox + 5.5 * s, oy + 6.5 * s, 13.0 * s, 14.0 * s), 1.8 * s, col, sw);
    c.draw_line(PointF::new(ox + 9.0 * s, oy + 3.5 * s), PointF::new(ox + 15.0 * s, oy + 3.5 * s), col, sw, true);
}

pub fn draw_x_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let r = sz * 0.30;
    let sw = (sz * 0.14).max(1.2);
    c.draw_line(PointF::new(cx - r, cy - r), PointF::new(cx + r, cy + r), col, sw, true);
    c.draw_line(PointF::new(cx + r, cy - r), PointF::new(cx - r, cy + r), col, sw, true);
}

pub fn draw_minus_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let r = sz * 0.36;
    c.draw_line(PointF::new(cx - r, cy), PointF::new(cx + r, cy), col, (sz * 0.14).max(1.3), true);
}

pub fn draw_plus_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let r = sz * 0.36;
    let sw = (sz * 0.14).max(1.3);
    c.draw_line(PointF::new(cx - r, cy), PointF::new(cx + r, cy), col, sw, true);
    c.draw_line(PointF::new(cx, cy - r), PointF::new(cx, cy + r), col, sw, true);
}

pub fn draw_refresh_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    c.draw_arc(PointF::new(cx, cy), 7.8 * s, -45.0, 290.0, col, sw, true);
    c.draw_polyline(
        &[PointF::new(cx + 7.5 * s, cy - 8.0 * s), PointF::new(cx + 7.5 * s, cy - 3.0 * s), PointF::new(cx + 2.5 * s, cy - 3.0 * s)],
        col, sw, true, false,
    );
}

pub fn draw_external_link_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.15);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    c.draw_polyline(
        &[
            PointF::new(ox + 12.0 * s, oy + 5.0 * s),
            PointF::new(ox + 5.0 * s, oy + 5.0 * s),
            PointF::new(ox + 5.0 * s, oy + 19.0 * s),
            PointF::new(ox + 19.0 * s, oy + 19.0 * s),
            PointF::new(ox + 19.0 * s, oy + 12.0 * s),
        ],
        col, sw, true, false,
    );
    c.draw_line(PointF::new(ox + 11.0 * s, oy + 13.0 * s), PointF::new(ox + 19.5 * s, oy + 4.5 * s), col, sw, true);
    c.draw_polyline(
        &[PointF::new(ox + 14.5 * s, oy + 4.5 * s), PointF::new(ox + 19.5 * s, oy + 4.5 * s), PointF::new(ox + 19.5 * s, oy + 9.5 * s)],
        col, sw, true, false,
    );
}

pub fn draw_battery_glyph(c: &mut GfxCanvas<'_>, x: f32, cy: f32, pct: u8, col: RgbaColor) {
    let y = cy - 5.5;
    c.stroke_rounded_rect(RectF::new(x + 0.5, y + 0.5, 18.0, 10.0), 3.0, col, 1.0);
    let fw = ((pct.min(100) as f32 / 100.0) * 15.0).clamp(2.0, 15.0);
    c.fill_rounded_rect(RectF::new(x + 2.0, y + 2.0, fw, 7.0), 1.8, col);
    c.fill_rounded_rect(RectF::new(x + 19.5, y + 3.5, 2.0, 4.0), 1.0, col);
}

pub fn draw_settings_gear(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (1.8 * s).max(1.2);
    c.stroke_circle(PointF::new(cx, cy), 3.2 * s, col, sw);
    c.stroke_circle(PointF::new(cx, cy), 7.2 * s, col, sw);
    for deg in (0..360).step_by(45) {
        let rad = (deg as f32).to_radians();
        let (dx, dy) = (rad.cos(), rad.sin());
        c.draw_line(
            PointF::new(cx + dx * 7.5 * s, cy + dy * 7.5 * s),
            PointF::new(cx + dx * 9.8 * s, cy + dy * 9.8 * s),
            col,
            sw,
            true,
        );
    }
}

pub fn draw_radio_dot(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, selected: bool, accent: RgbaColor, muted: RgbaColor) {
    c.stroke_circle(PointF::new(cx, cy), 8.25, if selected { accent } else { muted }, 1.5);
    if selected {
        c.fill_circle(PointF::new(cx, cy), 4.0, accent);
    }
}
