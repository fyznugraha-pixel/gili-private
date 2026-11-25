use gili_core::color::RgbaColor;
use gili_native_gfx::{GfxCanvas, PointF, RectF};

fn line(canvas: &mut GfxCanvas<'_>, p0: PointF, p1: PointF, col: RgbaColor, width: f32) {
    canvas.draw_line(p0, p1, col, width, true);
}

pub fn draw_search_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let r = sz * 0.30;
    let ox = cx - sz * 0.08;
    let oy = cy - sz * 0.08;
    c.stroke_circle(PointF::new(ox, oy), r, col, 1.6);
    line(c, 
        PointF::new(ox + r * 0.72, oy + r * 0.72),
        PointF::new(cx + sz * 0.38, cy + sz * 0.38),
        col,
        1.7,
    );
}

pub fn draw_x_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let h = sz * 0.34;
    line(c, PointF::new(cx - h, cy - h), PointF::new(cx + h, cy + h), col, 1.6);
    line(c, PointF::new(cx + h, cy - h), PointF::new(cx - h, cy + h), col, 1.6);
}

pub fn draw_check_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.42;
    let p1 = PointF::new(cx - s, cy + s * 0.05);
    let p2 = PointF::new(cx - s * 0.22, cy + s * 0.75);
    let p3 = PointF::new(cx + s, cy - s * 0.68);
    line(c, p1, p2, col, 1.7);
    line(c, p2, p3, col, 1.7);
}

pub fn draw_plus_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let h = sz * 0.36;
    line(c, PointF::new(cx - h, cy), PointF::new(cx + h, cy), col, 1.7);
    line(c, PointF::new(cx, cy - h), PointF::new(cx, cy + h), col, 1.7);
}

pub fn draw_minus_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let h = sz * 0.36;
    line(c, PointF::new(cx - h, cy), PointF::new(cx + h, cy), col, 1.7);
}

pub fn draw_chevron_right(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let d = sz * 0.28;
    line(c, PointF::new(cx - d * 0.5, cy - d), PointF::new(cx + d * 0.6, cy), col, 1.6);
    line(c, PointF::new(cx + d * 0.6, cy), PointF::new(cx - d * 0.5, cy + d), col, 1.6);
}

pub fn draw_chevron_left(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let d = sz * 0.28;
    line(c, PointF::new(cx + d * 0.5, cy - d), PointF::new(cx - d * 0.6, cy), col, 1.6);
    line(c, PointF::new(cx - d * 0.6, cy), PointF::new(cx + d * 0.5, cy + d), col, 1.6);
}

pub fn draw_chevron_down(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let d = sz * 0.28;
    line(c, PointF::new(cx - d, cy - d * 0.45), PointF::new(cx, cy + d * 0.55), col, 1.6);
    line(c, PointF::new(cx, cy + d * 0.55), PointF::new(cx + d, cy - d * 0.45), col, 1.6);
}

pub fn draw_power_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let r = sz * 0.36;
    c.stroke_circle(PointF::new(cx, cy + sz * 0.05), r, col, 1.5);
    line(c, PointF::new(cx, cy - r - 1.5), PointF::new(cx, cy + 0.5), col, 1.6);
}

pub fn draw_lock_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let bw = sz * 0.64;
    let bh = sz * 0.46;
    c.stroke_rounded_rect(RectF::new(cx - bw * 0.5, cy - bh * 0.1, bw, bh), 2.0, col, 1.4);
    let sw = sz * 0.36;
    c.stroke_rounded_rect(RectF::new(cx - sw * 0.5, cy - sz * 0.42, sw, sz * 0.36), sw * 0.5, col, 1.4);
}

pub fn draw_refresh_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let r = sz * 0.34;
    c.stroke_circle(PointF::new(cx, cy), r, col, 1.5);
    line(c, PointF::new(cx + r - 2.0, cy - r * 0.7), PointF::new(cx + r + 2.0, cy - 1.0), col, 1.5);
}

pub fn draw_trash_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let hw = sz * 0.32;
    let top = cy - sz * 0.24;
    let bot = cy + sz * 0.36;
    line(c, PointF::new(cx - hw - 1.5, top), PointF::new(cx + hw + 1.5, top), col, 1.4);
    c.stroke_rounded_rect(RectF::new(cx - hw, top, hw * 2.0, bot - top), 1.5, col, 1.3);
    line(c, PointF::new(cx - hw * 0.45, top - 2.2), PointF::new(cx + hw * 0.45, top - 2.2), col, 1.4);
}

pub fn draw_copy_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.46;
    c.stroke_rounded_rect(RectF::new(cx - s * 0.75, cy - s * 0.75, s, s), 1.5, col, 1.3);
    c.stroke_rounded_rect(RectF::new(cx - s * 0.25, cy - s * 0.25, s, s), 1.5, col, 1.3);
}

pub fn draw_external_link_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.36;
    c.stroke_rounded_rect(RectF::new(cx - s, cy - s * 0.55, s * 1.4, s * 1.4), 1.5, col, 1.3);
    line(c, PointF::new(cx - 1.0, cy + 1.0), PointF::new(cx + s, cy - s), col, 1.4);
    line(c, PointF::new(cx + s * 0.3, cy - s), PointF::new(cx + s, cy - s), col, 1.4);
    line(c, PointF::new(cx + s, cy - s), PointF::new(cx + s, cy - s * 0.3), col, 1.4);
}

pub fn draw_wifi_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.42;
    line(c, PointF::new(cx - s, cy - s * 0.45), PointF::new(cx, cy - s * 0.8), col, 1.5);
    line(c, PointF::new(cx, cy - s * 0.8), PointF::new(cx + s, cy - s * 0.45), col, 1.5);
    line(c, PointF::new(cx - s * 0.65, cy), PointF::new(cx, cy - s * 0.28), col, 1.5);
    line(c, PointF::new(cx, cy - s * 0.28), PointF::new(cx + s * 0.65, cy), col, 1.5);
    c.fill_circle(PointF::new(cx, cy + s * 0.48), 1.8, col);
}

pub fn draw_bluetooth_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let h = sz * 0.42;
    let w = sz * 0.26;
    line(c, PointF::new(cx, cy - h), PointF::new(cx, cy + h), col, 1.5);
    line(c, PointF::new(cx, cy - h), PointF::new(cx + w, cy - h * 0.42), col, 1.5);
    line(c, PointF::new(cx + w, cy - h * 0.42), PointF::new(cx - w, cy + h * 0.42), col, 1.5);
    line(c, PointF::new(cx, cy + h), PointF::new(cx + w, cy + h * 0.42), col, 1.5);
    line(c, PointF::new(cx + w, cy + h * 0.42), PointF::new(cx - w, cy - h * 0.42), col, 1.5);
}

pub fn draw_plane_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.40;
    line(c, PointF::new(cx - s, cy), PointF::new(cx + s, cy), col, 1.8);
    line(c, PointF::new(cx - s * 0.1, cy - s), PointF::new(cx + s * 0.35, cy), col, 1.6);
    line(c, PointF::new(cx - s * 0.1, cy + s), PointF::new(cx + s * 0.35, cy), col, 1.6);
    line(c, PointF::new(cx - s, cy - s * 0.42), PointF::new(cx - s * 0.65, cy), col, 1.5);
    line(c, PointF::new(cx - s, cy + s * 0.42), PointF::new(cx - s * 0.65, cy), col, 1.5);
}

pub fn draw_moon_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let r = sz * 0.36;
    c.stroke_circle(PointF::new(cx, cy), r, col, 1.6);
    line(c, PointF::new(cx + 1.0, cy - r * 0.8), PointF::new(cx + 1.0, cy + r * 0.8), col, 1.2);
}

pub fn draw_sun_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let r = sz * 0.22;
    let d1 = sz * 0.34;
    let d2 = sz * 0.46;
    c.stroke_circle(PointF::new(cx, cy), r, col, 1.5);
    for i in 0..8 {
        let ang = (i as f32) * std::f32::consts::FRAC_PI_4;
        line(c, 
            PointF::new(cx + ang.cos() * d1, cy + ang.sin() * d1),
            PointF::new(cx + ang.cos() * d2, cy + ang.sin() * d2),
            col,
            1.4,
        );
    }
}

pub fn draw_volume_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, muted: bool, col: RgbaColor) {
    let s = sz * 0.36;
    c.fill_rounded_rect(RectF::new(cx - s, cy - s * 0.45, s * 0.65, s * 0.9), 1.2, col);
    line(c, PointF::new(cx - s * 0.35, cy - s * 0.45), PointF::new(cx + s * 0.15, cy - s * 0.85), col, 1.5);
    line(c, PointF::new(cx - s * 0.35, cy + s * 0.45), PointF::new(cx + s * 0.15, cy + s * 0.85), col, 1.5);
    line(c, PointF::new(cx + s * 0.15, cy - s * 0.85), PointF::new(cx + s * 0.15, cy + s * 0.85), col, 1.5);
    if muted {
        line(c, PointF::new(cx + s * 0.45, cy - s * 0.42), PointF::new(cx + s * 1.05, cy + s * 0.42), col, 1.6);
        line(c, PointF::new(cx + s * 1.05, cy - s * 0.42), PointF::new(cx + s * 0.45, cy + s * 0.42), col, 1.6);
    } else {
        line(c, PointF::new(cx + s * 0.55, cy - s * 0.4), PointF::new(cx + s * 0.72, cy), col, 1.4);
        line(c, PointF::new(cx + s * 0.72, cy), PointF::new(cx + s * 0.55, cy + s * 0.4), col, 1.4);
    }
}

pub fn draw_battery_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, pct: u8, charging: bool, col: RgbaColor) {
    let bw = 18.0;
    let bh = 10.0;
    let r = RectF::new(cx - bw * 0.5 - 1.0, cy - bh * 0.5, bw, bh);
    c.stroke_rounded_rect(r, 2.2, col, 1.3);
    c.fill_rounded_rect(RectF::new(r.right() + 0.8, cy - 2.2, 2.0, 4.4), 1.0, col);
    let fill_w = ((bw - 4.0) * (pct.min(100) as f32 / 100.0)).max(1.5);
    c.fill_rounded_rect(RectF::new(r.x + 2.0, r.y + 2.0, fill_w, bh - 4.0), 1.0, col);
    if charging {
        line(c, PointF::new(cx + 1.0, cy - 3.5), PointF::new(cx - 2.0, cy + 0.5), RgbaColor::rgb(250, 204, 21), 1.6);
        line(c, PointF::new(cx - 2.0, cy + 0.5), PointF::new(cx + 2.0, cy + 0.5), RgbaColor::rgb(250, 204, 21), 1.4);
        line(c, PointF::new(cx + 2.0, cy + 0.5), PointF::new(cx - 1.0, cy + 3.8), RgbaColor::rgb(250, 204, 21), 1.6);
    }
}

pub fn draw_music_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.36;
    line(c, PointF::new(cx - s * 0.4, cy + s * 0.65), PointF::new(cx - s * 0.4, cy - s * 0.7), col, 1.6);
    line(c, PointF::new(cx + s * 0.6, cy + s * 0.45), PointF::new(cx + s * 0.6, cy - s * 0.9), col, 1.6);
    line(c, PointF::new(cx - s * 0.4, cy - s * 0.7), PointF::new(cx + s * 0.6, cy - s * 0.9), col, 1.8);
    c.fill_circle(PointF::new(cx - s * 0.62, cy + s * 0.72), s * 0.28, col);
    c.fill_circle(PointF::new(cx + s * 0.38, cy + s * 0.52), s * 0.28, col);
}

pub fn draw_play_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.36;
    line(c, PointF::new(cx - s * 0.6, cy - s), PointF::new(cx + s, cy), col, 2.0);
    line(c, PointF::new(cx + s, cy), PointF::new(cx - s * 0.6, cy + s), col, 2.0);
    line(c, PointF::new(cx - s * 0.6, cy - s), PointF::new(cx - s * 0.6, cy + s), col, 2.0);
}

pub fn draw_pause_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let h = sz * 0.66;
    let w = (sz * 0.18).max(2.2);
    let gap = sz * 0.14;
    c.fill_rounded_rect(RectF::new(cx - gap - w, cy - h * 0.5, w, h), 1.0, col);
    c.fill_rounded_rect(RectF::new(cx + gap, cy - h * 0.5, w, h), 1.0, col);
}

pub fn draw_stop_square(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.56;
    c.fill_rounded_rect(RectF::new(cx - s * 0.5, cy - s * 0.5, s, s), 2.0, col);
}

pub fn draw_skip_back(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.34;
    line(c, PointF::new(cx - s, cy - s), PointF::new(cx - s, cy + s), col, 1.8);
    line(c, PointF::new(cx + s, cy - s), PointF::new(cx - s * 0.5, cy), col, 1.8);
    line(c, PointF::new(cx - s * 0.5, cy), PointF::new(cx + s, cy + s), col, 1.8);
}

pub fn draw_skip_fwd(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.34;
    line(c, PointF::new(cx + s, cy - s), PointF::new(cx + s, cy + s), col, 1.8);
    line(c, PointF::new(cx - s, cy - s), PointF::new(cx + s * 0.5, cy), col, 1.8);
    line(c, PointF::new(cx + s * 0.5, cy), PointF::new(cx - s, cy + s), col, 1.8);
}

pub fn draw_bell_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.36;
    c.stroke_rounded_rect(RectF::new(cx - s * 0.72, cy - s * 0.85, s * 1.44, s * 1.35), s * 0.6, col, 1.4);
    line(c, PointF::new(cx - s, cy + s * 0.55), PointF::new(cx + s, cy + s * 0.55), col, 1.5);
    c.fill_circle(PointF::new(cx, cy + s * 0.9), 1.4, col);
}

pub fn draw_settings_gear(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let r_out = sz * 0.34;
    let r_in = sz * 0.16;
    c.stroke_circle(PointF::new(cx, cy), r_out, col, 1.5);
    c.stroke_circle(PointF::new(cx, cy), r_in, col, 1.3);
}

pub fn draw_leaf_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.36;
    c.stroke_rounded_rect(RectF::new(cx - s, cy - s, s * 2.0, s * 1.7), s * 0.7, col, 1.4);
    line(c, PointF::new(cx - s * 0.7, cy + s * 0.7), PointF::new(cx + s * 0.6, cy - s * 0.5), col, 1.4);
}

pub fn draw_accessibility_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.38;
    c.fill_circle(PointF::new(cx, cy - s * 0.72), 1.8, col);
    line(c, PointF::new(cx - s * 0.85, cy - s * 0.2), PointF::new(cx + s * 0.85, cy - s * 0.2), col, 1.5);
    line(c, PointF::new(cx, cy - s * 0.2), PointF::new(cx, cy + s * 0.32), col, 1.5);
    line(c, PointF::new(cx, cy + s * 0.32), PointF::new(cx - s * 0.55, cy + s), col, 1.5);
    line(c, PointF::new(cx, cy + s * 0.32), PointF::new(cx + s * 0.55, cy + s), col, 1.5);
}

pub fn draw_user_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.36;
    c.stroke_circle(PointF::new(cx, cy - s * 0.42), s * 0.45, col, 1.4);
    c.stroke_rounded_rect(RectF::new(cx - s * 0.85, cy + s * 0.25, s * 1.7, s * 0.75), s * 0.38, col, 1.4);
}

pub fn draw_doc_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let w = sz * 0.62;
    let h = sz * 0.78;
    let r = RectF::new(cx - w * 0.5, cy - h * 0.5, w, h);
    c.stroke_rounded_rect(r, 2.0, col, 1.3);
    line(c, PointF::new(r.x + 2.8, cy - 1.0), PointF::new(r.right() - 2.8, cy - 1.0), col, 1.1);
    line(c, PointF::new(r.x + 2.8, cy + 2.2), PointF::new(r.right() - 3.6, cy + 2.2), col, 1.1);
}

pub fn draw_folder_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let w = sz * 0.78;
    let h = sz * 0.58;
    c.stroke_rounded_rect(RectF::new(cx - w * 0.5, cy - h * 0.35, w, h), 2.0, col, 1.4);
    line(c, 
        PointF::new(cx - w * 0.5, cy - h * 0.35),
        PointF::new(cx - w * 0.1, cy - h * 0.55),
        col,
        1.4,
    );
}

pub fn draw_grid_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.28;
    let g = 2.0;
    c.stroke_rounded_rect(RectF::new(cx - s - g * 0.5, cy - s - g * 0.5, s, s), 1.5, col, 1.3);
    c.stroke_rounded_rect(RectF::new(cx + g * 0.5, cy - s - g * 0.5, s, s), 1.5, col, 1.3);
    c.stroke_rounded_rect(RectF::new(cx - s - g * 0.5, cy + g * 0.5, s, s), 1.5, col, 1.3);
    c.stroke_rounded_rect(RectF::new(cx + g * 0.5, cy + g * 0.5, s, s), 1.5, col, 1.3);
}

pub fn draw_swap_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.36;
    line(c, PointF::new(cx - s, cy - s * 0.45), PointF::new(cx + s, cy - s * 0.45), col, 1.5);
    line(c, PointF::new(cx + s * 0.5, cy - s * 0.9), PointF::new(cx + s, cy - s * 0.45), col, 1.5);
    line(c, PointF::new(cx + s, cy + s * 0.45), PointF::new(cx - s, cy + s * 0.45), col, 1.5);
    line(c, PointF::new(cx - s * 0.5, cy + s * 0.9), PointF::new(cx - s, cy + s * 0.45), col, 1.5);
}

pub fn draw_radio_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    c.fill_circle(PointF::new(cx, cy), 2.0, col);
    c.stroke_circle(PointF::new(cx, cy), sz * 0.26, col, 1.3);
    c.stroke_circle(PointF::new(cx, cy), sz * 0.44, col.with_alpha(0.65), 1.2);
}

pub fn draw_shield_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let w = sz * 0.62;
    let h = sz * 0.72;
    c.stroke_rounded_rect(RectF::new(cx - w * 0.5, cy - h * 0.5, w, h * 0.85), 3.0, col, 1.4);
    draw_check_icon(c, cx, cy - 0.5, sz * 0.52, col);
}

pub fn draw_camera_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let w = sz * 0.76;
    let h = sz * 0.56;
    c.stroke_rounded_rect(RectF::new(cx - w * 0.5, cy - h * 0.4, w, h), 2.2, col, 1.4);
    c.stroke_circle(PointF::new(cx, cy + h * 0.08), sz * 0.16, col, 1.3);
}

pub fn draw_mic_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let w = sz * 0.34;
    let h = sz * 0.52;
    c.stroke_rounded_rect(RectF::new(cx - w * 0.5, cy - h * 0.65, w, h), w * 0.5, col, 1.4);
    line(c, PointF::new(cx, cy + h * 0.15), PointF::new(cx, cy + sz * 0.42), col, 1.4);
    line(c, PointF::new(cx - w * 0.6, cy + sz * 0.42), PointF::new(cx + w * 0.6, cy + sz * 0.42), col, 1.4);
}

pub fn draw_flame_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let r = sz * 0.32;
    c.stroke_circle(PointF::new(cx, cy + r * 0.25), r, col, 1.6);
    line(c, PointF::new(cx - r * 0.6, cy), PointF::new(cx, cy - r * 1.1), col, 1.6);
    line(c, PointF::new(cx + r * 0.6, cy), PointF::new(cx, cy - r * 1.1), col, 1.6);
}

pub fn draw_crop_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz * 0.36;
    line(c, PointF::new(cx - s * 0.5, cy - s), PointF::new(cx - s * 0.5, cy + s * 0.65), col, 1.5);
    line(c, PointF::new(cx - s, cy + s * 0.5), PointF::new(cx + s, cy + s * 0.5), col, 1.5);
    line(c, PointF::new(cx - s, cy - s * 0.5), PointF::new(cx + s * 0.5, cy - s * 0.5), col, 1.5);
    line(c, PointF::new(cx + s * 0.5, cy - s * 0.5), PointF::new(cx + s * 0.5, cy + s), col, 1.5);
}

pub fn draw_monitor_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let w = sz * 0.78;
    let h = sz * 0.54;
    c.stroke_rounded_rect(RectF::new(cx - w * 0.5, cy - h * 0.55, w, h), 2.0, col, 1.4);
    line(c, PointF::new(cx, cy + h * 0.05), PointF::new(cx, cy + h * 0.45), col, 1.4);
    line(c, PointF::new(cx - w * 0.26, cy + h * 0.45), PointF::new(cx + w * 0.26, cy + h * 0.45), col, 1.4);
}
