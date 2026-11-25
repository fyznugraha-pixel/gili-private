use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF};

pub fn draw_skip_back(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    // Lucide SkipBack: bar on left + left-pointing triangle
    let bar = RectF::new(x + s * 0.18, y + s * 0.20, s * 0.10, s * 0.60);
    canvas.fill_rounded_rect(bar, s * 0.04, color);
    let tri = [
        PointF::new(x + s * 0.80, y + s * 0.18),
        PointF::new(x + s * 0.34, y + s * 0.50),
        PointF::new(x + s * 0.80, y + s * 0.82),
    ];
    canvas.fill_polygon(&tri, color);
}

pub fn draw_skip_forward(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    let tri = [
        PointF::new(x + s * 0.20, y + s * 0.18),
        PointF::new(x + s * 0.66, y + s * 0.50),
        PointF::new(x + s * 0.20, y + s * 0.82),
    ];
    canvas.fill_polygon(&tri, color);
    let bar = RectF::new(x + s * 0.72, y + s * 0.20, s * 0.10, s * 0.60);
    canvas.fill_rounded_rect(bar, s * 0.04, color);
}

pub fn draw_pause_bars(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    let bw = s * 0.19;
    let bh = s * 0.64;
    let r = s * 0.06;
    canvas.fill_rounded_rect(RectF::new(x + s * 0.24, y + s * 0.18, bw, bh), r, color);
    canvas.fill_rounded_rect(RectF::new(x + s * 0.57, y + s * 0.18, bw, bh), r, color);
}

pub fn draw_lyrics_quote(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    let bubble = [
        PointF::new(x + s * 0.14, y + s * 0.18),
        PointF::new(x + s * 0.86, y + s * 0.18),
        PointF::new(x + s * 0.86, y + s * 0.70),
        PointF::new(x + s * 0.34, y + s * 0.70),
        PointF::new(x + s * 0.14, y + s * 0.86),
    ];
    canvas.draw_polyline(&bubble, color, sw, true, true);
    canvas.draw_line(PointF::new(x + s * 0.34, y + s * 0.38), PointF::new(x + s * 0.66, y + s * 0.38), color, sw, true);
    canvas.draw_line(PointF::new(x + s * 0.34, y + s * 0.54), PointF::new(x + s * 0.54, y + s * 0.54), color, sw, true);
}

pub fn draw_list_music(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    canvas.draw_line(PointF::new(x + s * 0.14, y + s * 0.26), PointF::new(x + s * 0.54, y + s * 0.26), color, sw, true);
    canvas.draw_line(PointF::new(x + s * 0.14, y + s * 0.50), PointF::new(x + s * 0.48, y + s * 0.50), color, sw, true);
    canvas.draw_line(PointF::new(x + s * 0.14, y + s * 0.74), PointF::new(x + s * 0.42, y + s * 0.74), color, sw, true);
    canvas.stroke_circle(PointF::new(x + s * 0.68, y + s * 0.70), s * 0.11, color, sw);
    canvas.draw_polyline(
        &[
            PointF::new(x + s * 0.79, y + s * 0.68),
            PointF::new(x + s * 0.79, y + s * 0.22),
            PointF::new(x + s * 0.90, y + s * 0.28),
        ],
        color,
        sw,
        true,
        false,
    );
}

pub fn draw_pip_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    canvas.stroke_rounded_rect(RectF::new(x + s * 0.12, y + s * 0.18, s * 0.76, s * 0.60), s * 0.10, color, sw);
    canvas.fill_rounded_rect(RectF::new(x + s * 0.48, y + s * 0.48, s * 0.36, s * 0.28), s * 0.06, color);
}

pub fn draw_wifi_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let cx = rect.center_x();
    let cy = rect.y + s * 0.76;
    canvas.fill_circle(PointF::new(cx, cy), s * 0.075, color);
    canvas.draw_arc(PointF::new(cx, cy), s * 0.23, -135.0, 90.0, color, sw, true);
    canvas.draw_arc(PointF::new(cx, cy), s * 0.40, -135.0, 90.0, color, sw, true);
    canvas.draw_arc(PointF::new(cx, cy), s * 0.57, -135.0, 90.0, color, sw, true);
}

pub fn draw_bluetooth_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let cx = rect.center_x();
    let y = rect.y + (rect.h - s) * 0.5;
    let pts = [
        PointF::new(cx - s * 0.22, y + s * 0.32),
        PointF::new(cx + s * 0.22, y + s * 0.68),
        PointF::new(cx, y + s * 0.86),
        PointF::new(cx, y + s * 0.14),
        PointF::new(cx + s * 0.22, y + s * 0.32),
        PointF::new(cx - s * 0.22, y + s * 0.68),
    ];
    canvas.draw_polyline(&pts, color, sw, true, false);
}

pub fn draw_radio_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let c = PointF::new(rect.center_x(), rect.center_y());
    canvas.fill_circle(c, s * 0.09, color);
    canvas.draw_arc(c, s * 0.24, -45.0, 90.0, color, sw, true);
    canvas.draw_arc(c, s * 0.24, 135.0, 90.0, color, sw, true);
    canvas.draw_arc(c, s * 0.40, -45.0, 90.0, color, sw, true);
    canvas.draw_arc(c, s * 0.40, 135.0, 90.0, color, sw, true);
}

pub fn draw_lock_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    canvas.stroke_rounded_rect(RectF::new(x + s * 0.20, y + s * 0.46, s * 0.60, s * 0.40), s * 0.08, color, sw);
    canvas.draw_arc(PointF::new(x + s * 0.5, y + s * 0.42), s * 0.18, -180.0, 180.0, color, sw, true);
    canvas.draw_line(PointF::new(x + s * 0.32, y + s * 0.42), PointF::new(x + s * 0.32, y + s * 0.46), color, sw, true);
    canvas.draw_line(PointF::new(x + s * 0.68, y + s * 0.42), PointF::new(x + s * 0.68, y + s * 0.46), color, sw, true);
}

pub fn draw_moon_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let c = PointF::new(rect.center_x(), rect.center_y());
    canvas.draw_arc(c, s * 0.34, 25.0, 235.0, color, sw, true);
    canvas.draw_arc(PointF::new(c.x + s * 0.14, c.y - s * 0.12), s * 0.24, 95.0, 115.0, color, sw, true);
}

pub fn draw_power_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let c = PointF::new(rect.center_x(), rect.center_y() + s * 0.04);
    canvas.draw_arc(c, s * 0.34, -48.0, 276.0, color, sw, true);
    canvas.draw_line(PointF::new(c.x, rect.y + s * 0.14), PointF::new(c.x, c.y - s * 0.04), color, sw, true);
}

pub fn draw_chevron_down(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let cx = rect.center_x();
    let cy = rect.center_y();
    let dx = rect.w * 0.26;
    let dy = rect.h * 0.16;
    canvas.draw_polyline(
        &[
            PointF::new(cx - dx, cy - dy),
            PointF::new(cx, cy + dy),
            PointF::new(cx + dx, cy - dy),
        ],
        color,
        sw,
        true,
        false,
    );
}

pub fn draw_scissors_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    canvas.stroke_circle(PointF::new(x + s * 0.26, y + s * 0.28), s * 0.12, color, sw);
    canvas.stroke_circle(PointF::new(x + s * 0.26, y + s * 0.72), s * 0.12, color, sw);
    canvas.draw_line(PointF::new(x + s * 0.36, y + s * 0.36), PointF::new(x + s * 0.84, y + s * 0.78), color, sw, true);
    canvas.draw_line(PointF::new(x + s * 0.36, y + s * 0.64), PointF::new(x + s * 0.84, y + s * 0.22), color, sw, true);
}

pub fn draw_folder_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    let pts = [
        PointF::new(x + s * 0.14, y + s * 0.24),
        PointF::new(x + s * 0.42, y + s * 0.24),
        PointF::new(x + s * 0.50, y + s * 0.34),
        PointF::new(x + s * 0.86, y + s * 0.34),
        PointF::new(x + s * 0.86, y + s * 0.78),
        PointF::new(x + s * 0.14, y + s * 0.78),
    ];
    canvas.draw_polyline(&pts, color, sw, true, true);
}

pub fn draw_sliders_horizontal(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    for (ry, kx) in [(0.26, 0.62), (0.52, 0.36), (0.78, 0.66)] {
        canvas.draw_line(PointF::new(x + s * 0.14, y + s * ry), PointF::new(x + s * 0.86, y + s * ry), color, sw, true);
        canvas.draw_line(PointF::new(x + s * kx, y + s * (ry - 0.08)), PointF::new(x + s * kx, y + s * (ry + 0.08)), color, sw * 1.1, true);
    }
}

pub fn draw_refresh_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let c = PointF::new(rect.center_x(), rect.center_y());
    canvas.draw_arc(c, s * 0.34, -30.0, 290.0, color, sw, true);
    canvas.draw_polyline(
        &[
            PointF::new(c.x + s * 0.32, c.y - s * 0.32),
            PointF::new(c.x + s * 0.32, c.y - s * 0.12),
            PointF::new(c.x + s * 0.14, c.y - s * 0.12),
        ],
        color,
        sw,
        true,
        false,
    );
}

pub fn draw_share_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    let p_l = PointF::new(x + s * 0.25, y + s * 0.50);
    let p_tr = PointF::new(x + s * 0.75, y + s * 0.24);
    let p_br = PointF::new(x + s * 0.75, y + s * 0.76);
    canvas.draw_line(p_l, p_tr, color, sw, true);
    canvas.draw_line(p_l, p_br, color, sw, true);
    for p in [p_l, p_tr, p_br] {
        canvas.fill_circle(p, s * 0.10, color);
    }
}

pub fn draw_speaker_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    canvas.stroke_rounded_rect(RectF::new(x + s * 0.20, y + s * 0.12, s * 0.60, s * 0.76), s * 0.10, color, sw);
    canvas.fill_circle(PointF::new(x + s * 0.50, y + s * 0.30), s * 0.06, color);
    canvas.stroke_circle(PointF::new(x + s * 0.50, y + s * 0.62), s * 0.16, color, sw);
}

pub fn draw_external_link_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let x = rect.x + (rect.w - s) * 0.5;
    let y = rect.y + (rect.h - s) * 0.5;
    let box_pts = [
        PointF::new(x + s * 0.52, y + s * 0.22),
        PointF::new(x + s * 0.20, y + s * 0.22),
        PointF::new(x + s * 0.20, y + s * 0.80),
        PointF::new(x + s * 0.78, y + s * 0.80),
        PointF::new(x + s * 0.78, y + s * 0.48),
    ];
    canvas.draw_polyline(&box_pts, color, sw, true, false);
    canvas.draw_line(PointF::new(x + s * 0.46, y + s * 0.54), PointF::new(x + s * 0.82, y + s * 0.18), color, sw, true);
    canvas.draw_polyline(
        &[
            PointF::new(x + s * 0.60, y + s * 0.18),
            PointF::new(x + s * 0.82, y + s * 0.18),
            PointF::new(x + s * 0.82, y + s * 0.40),
        ],
        color,
        sw,
        true,
        false,
    );
}
