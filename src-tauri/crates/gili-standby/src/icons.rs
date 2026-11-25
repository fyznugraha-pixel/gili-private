use gili_core::color::RgbaColor;
use gili_native_gfx::{GfxCanvas, PointF, RectF};

/// Minimal crisp Lucide-proportioned vector icons rendered directly in Direct2D (24x24 viewBox).
pub fn draw_battery_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
    charging: bool,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;

    canvas.stroke_rounded_rect(
        RectF::new(x + 2.0 * s, y + 7.0 * s, 16.0 * s, 10.0 * s),
        2.0 * s,
        color,
        sw,
    );
    canvas.draw_line(
        PointF::new(x + 22.0 * s, y + 10.5 * s),
        PointF::new(x + 22.0 * s, y + 13.5 * s),
        color,
        sw,
        true,
    );

    if charging {
        let p0 = PointF::new(x + 11.0 * s, y + 7.5 * s);
        let p1 = PointF::new(x + 8.5 * s, y + 12.0 * s);
        let p2 = PointF::new(x + 12.0 * s, y + 12.0 * s);
        let p3 = PointF::new(x + 9.5 * s, y + 16.5 * s);
        canvas.draw_line(p0, p1, color, 1.8 * s, true);
        canvas.draw_line(p1, p2, color, 1.8 * s, true);
        canvas.draw_line(p2, p3, color, 1.8 * s, true);
    }
}

pub fn draw_cloud_sun_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    // Exact Lucide CloudSun 24x24 geometry
    let s = size / 24.0;
    let sw = 2.0 * s;

    // Sun rays
    canvas.draw_line(PointF::new(x + 12.0 * s, y + 2.0 * s), PointF::new(x + 12.0 * s, y + 4.0 * s), color, sw, true);
    canvas.draw_line(PointF::new(x + 4.93 * s, y + 4.93 * s), PointF::new(x + 6.34 * s, y + 6.34 * s), color, sw, true);
    canvas.draw_line(PointF::new(x + 20.0 * s, y + 12.0 * s), PointF::new(x + 22.0 * s, y + 12.0 * s), color, sw, true);
    canvas.draw_line(PointF::new(x + 19.07 * s, y + 4.93 * s), PointF::new(x + 17.66 * s, y + 6.34 * s), color, sw, true);

    // Sun arc behind cloud: center (12, 12), r=4, from (-120 deg) clockwise to (+9.3 deg)
    canvas.draw_arc(PointF::new(x + 12.0 * s, y + 12.0 * s), 4.0 * s, -120.0, 129.3, color, sw, true);

    // Cloud outline: M13 22H7a5 5 0 1 1 4.9-6H13a3 3 0 0 1 0 6Z
    canvas.draw_arc(PointF::new(x + 7.0 * s, y + 17.0 * s), 5.0 * s, 90.0, 258.5, color, sw, true);
    canvas.draw_line(PointF::new(x + 11.9 * s, y + 16.0 * s), PointF::new(x + 13.0 * s, y + 16.0 * s), color, sw, true);
    canvas.draw_arc(PointF::new(x + 13.0 * s, y + 19.0 * s), 3.0 * s, -90.0, 180.0, color, sw, true);
    canvas.draw_line(PointF::new(x + 13.0 * s, y + 22.0 * s), PointF::new(x + 7.0 * s, y + 22.0 * s), color, sw, true);
}

pub fn draw_music_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.stroke_circle(PointF::new(x + 6.5 * s, y + 18.0 * s), 2.8 * s, color, sw);
    canvas.stroke_circle(PointF::new(x + 18.0 * s, y + 16.0 * s), 2.8 * s, color, sw);
    canvas.draw_line(
        PointF::new(x + 9.2 * s, y + 18.0 * s),
        PointF::new(x + 9.2 * s, y + 5.0 * s),
        color,
        sw,
        true,
    );
    canvas.draw_line(
        PointF::new(x + 20.7 * s, y + 16.0 * s),
        PointF::new(x + 20.7 * s, y + 3.5 * s),
        color,
        sw,
        true,
    );
    canvas.draw_line(
        PointF::new(x + 9.2 * s, y + 5.0 * s),
        PointF::new(x + 20.7 * s, y + 3.5 * s),
        color,
        sw,
        true,
    );
}

pub fn draw_check_circle_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.stroke_circle(PointF::new(x + 12.0 * s, y + 12.0 * s), 9.5 * s, color, sw);
    draw_check_icon(canvas, x + 2.0 * s, y + 2.0 * s, size - 4.0 * s, color, 2.0);
}

pub fn draw_check_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
    stroke_scale: f32,
) {
    let s = size / 24.0;
    let sw = stroke_scale * s;
    let p0 = PointF::new(x + 5.0 * s, y + 12.5 * s);
    let p1 = PointF::new(x + 10.0 * s, y + 17.5 * s);
    let p2 = PointF::new(x + 19.5 * s, y + 7.0 * s);
    canvas.draw_line(p0, p1, color, sw, true);
    canvas.draw_line(p1, p2, color, sw, true);
}

pub fn draw_map_pin_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.stroke_circle(PointF::new(x + 12.0 * s, y + 9.5 * s), 6.8 * s, color, sw);
    canvas.stroke_circle(PointF::new(x + 12.0 * s, y + 9.5 * s), 2.5 * s, color, sw);
    canvas.draw_line(
        PointF::new(x + 7.4 * s, y + 14.5 * s),
        PointF::new(x + 12.0 * s, y + 21.2 * s),
        color,
        sw,
        true,
    );
    canvas.draw_line(
        PointF::new(x + 16.6 * s, y + 14.5 * s),
        PointF::new(x + 12.0 * s, y + 21.2 * s),
        color,
        sw,
        true,
    );
}

pub fn draw_timer_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.draw_line(
        PointF::new(x + 10.0 * s, y + 2.5 * s),
        PointF::new(x + 14.0 * s, y + 2.5 * s),
        color,
        sw,
        true,
    );
    canvas.stroke_circle(PointF::new(x + 12.0 * s, y + 14.0 * s), 7.8 * s, color, sw);
    canvas.draw_line(
        PointF::new(x + 12.0 * s, y + 14.0 * s),
        PointF::new(x + 15.2 * s, y + 10.8 * s),
        color,
        sw,
        true,
    );
}

pub fn draw_play_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    canvas.fill_polygon(
        &[
            PointF::new(x + 6.5 * s, y + 4.5 * s),
            PointF::new(x + 19.5 * s, y + 12.0 * s),
            PointF::new(x + 6.5 * s, y + 19.5 * s),
        ],
        color,
    );
}

pub fn draw_pause_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    // Lucide Pause filled+stroked visual bounds (rects x=6,14 w=4 h=16 + 2px stroke)
    let s = size / 24.0;
    canvas.fill_rounded_rect(
        RectF::new(x + 5.3 * s, y + 3.3 * s, 5.4 * s, 17.4 * s),
        1.6 * s,
        color,
    );
    canvas.fill_rounded_rect(
        RectF::new(x + 13.3 * s, y + 3.3 * s, 5.4 * s, 17.4 * s),
        1.6 * s,
        color,
    );
}

pub fn draw_skip_back_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    canvas.draw_line(
        PointF::new(x + 5.0 * s, y + 4.8 * s),
        PointF::new(x + 5.0 * s, y + 19.2 * s),
        color,
        2.2 * s,
        true,
    );
    canvas.fill_polygon(
        &[
            PointF::new(x + 19.6 * s, y + 3.6 * s),
            PointF::new(x + 8.4 * s, y + 12.0 * s),
            PointF::new(x + 19.6 * s, y + 20.4 * s),
        ],
        color,
    );
}

pub fn draw_skip_forward_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    canvas.fill_polygon(
        &[
            PointF::new(x + 4.4 * s, y + 3.6 * s),
            PointF::new(x + 15.6 * s, y + 12.0 * s),
            PointF::new(x + 4.4 * s, y + 20.4 * s),
        ],
        color,
    );
    canvas.draw_line(
        PointF::new(x + 19.0 * s, y + 4.8 * s),
        PointF::new(x + 19.0 * s, y + 19.2 * s),
        color,
        2.2 * s,
        true,
    );
}

pub fn draw_rotate_ccw_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.draw_arc(
        PointF::new(x + 12.0 * s, y + 12.0 * s),
        7.8 * s,
        -150.0,
        285.0,
        color,
        sw,
        true,
    );
    canvas.draw_line(
        PointF::new(x + 4.2 * s, y + 4.8 * s),
        PointF::new(x + 4.2 * s, y + 9.2 * s),
        color,
        sw,
        true,
    );
    canvas.draw_line(
        PointF::new(x + 4.2 * s, y + 9.2 * s),
        PointF::new(x + 8.6 * s, y + 9.2 * s),
        color,
        sw,
        true,
    );
}

pub fn draw_droplets_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    // Exact Lucide Droplets 24x24: smaller left drop + larger right drop
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.draw_arc(PointF::new(x + 7.0 * s, y + 12.3 * s), 4.0 * s, -20.0, 220.0, color, sw, true);
    canvas.draw_line(PointF::new(x + 7.0 * s, y + 5.3 * s), PointF::new(x + 3.4 * s, y + 10.9 * s), color, sw, true);
    canvas.draw_line(PointF::new(x + 7.0 * s, y + 5.3 * s), PointF::new(x + 10.6 * s, y + 10.9 * s), color, sw, true);

    canvas.draw_arc(PointF::new(x + 14.0 * s, y + 15.0 * s), 6.8 * s, -25.0, 175.0, color, sw, true);
    canvas.draw_line(PointF::new(x + 14.0 * s, y + 3.2 * s), PointF::new(x + 20.1 * s, y + 12.1 * s), color, sw, true);
    canvas.draw_line(PointF::new(x + 14.0 * s, y + 3.2 * s), PointF::new(x + 12.6 * s, y + 6.6 * s), color, sw, true);
}

pub fn draw_plus_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.5 * s;
    canvas.draw_line(
        PointF::new(x + 12.0 * s, y + 5.0 * s),
        PointF::new(x + 12.0 * s, y + 19.0 * s),
        color,
        sw,
        true,
    );
    canvas.draw_line(
        PointF::new(x + 5.0 * s, y + 12.0 * s),
        PointF::new(x + 19.0 * s, y + 12.0 * s),
        color,
        sw,
        true,
    );
}

pub fn draw_cpu_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.stroke_rounded_rect(
        RectF::new(x + 5.0 * s, y + 5.0 * s, 14.0 * s, 14.0 * s),
        2.0 * s,
        color,
        sw,
    );
    canvas.stroke_rounded_rect(
        RectF::new(x + 9.0 * s, y + 9.0 * s, 6.0 * s, 6.0 * s),
        1.0 * s,
        color,
        sw,
    );
    for off in [9.0_f32, 15.0_f32] {
        canvas.draw_line(PointF::new(x + off * s, y + 2.0 * s), PointF::new(x + off * s, y + 4.5 * s), color, sw, true);
        canvas.draw_line(PointF::new(x + off * s, y + 19.5 * s), PointF::new(x + off * s, y + 22.0 * s), color, sw, true);
        canvas.draw_line(PointF::new(x + 2.0 * s, y + off * s), PointF::new(x + 4.5 * s, y + off * s), color, sw, true);
        canvas.draw_line(PointF::new(x + 19.5 * s, y + off * s), PointF::new(x + 22.0 * s, y + off * s), color, sw, true);
    }
}

pub fn draw_chevron_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
    up: bool,
) {
    let s = size / 24.0;
    let sw = 2.2 * s;
    let (y_edge, y_tip) = if up { (15.0, 9.0) } else { (9.0, 15.0) };
    canvas.draw_line(
        PointF::new(x + 6.0 * s, y + y_edge * s),
        PointF::new(x + 12.0 * s, y + y_tip * s),
        color,
        sw,
        true,
    );
    canvas.draw_line(
        PointF::new(x + 12.0 * s, y + y_tip * s),
        PointF::new(x + 18.0 * s, y + y_edge * s),
        color,
        sw,
        true,
    );
}

pub fn draw_layout_grid_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    for (rx, ry) in [(3.0_f32, 3.0_f32), (14.0, 3.0), (14.0, 14.0), (3.0, 14.0)] {
        canvas.stroke_rounded_rect(RectF::new(x + rx * s, y + ry * s, 7.0 * s, 7.0 * s), 1.0 * s, color, sw);
    }
}

pub fn draw_clock_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.stroke_circle(PointF::new(x + 12.0 * s, y + 12.0 * s), 10.0 * s, color, sw);
    canvas.draw_line(PointF::new(x + 12.0 * s, y + 6.0 * s), PointF::new(x + 12.0 * s, y + 12.0 * s), color, sw, true);
    canvas.draw_line(PointF::new(x + 12.0 * s, y + 12.0 * s), PointF::new(x + 16.0 * s, y + 14.0 * s), color, sw, true);
}

pub fn draw_moon_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    // Lucide Moon crescent: outer arc + inner concave arc
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.draw_arc(PointF::new(x + 12.0 * s, y + 12.0 * s), 9.0 * s, 0.0, 270.0, color, sw, true);
    canvas.draw_arc(PointF::new(x + 17.4 * s, y + 6.6 * s), 5.6 * s, 90.0, 90.0, color, sw, true);
}

pub fn draw_sun_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.stroke_circle(PointF::new(x + 12.0 * s, y + 12.0 * s), 4.0 * s, color, sw);
    for deg in [0.0_f32, 45.0, 90.0, 135.0, 180.0, 225.0, 270.0, 315.0] {
        let rad = deg.to_radians();
        let (dx, dy) = (rad.cos(), rad.sin());
        canvas.draw_line(
            PointF::new(x + (12.0 + dx * 8.0) * s, y + (12.0 + dy * 8.0) * s),
            PointF::new(x + (12.0 + dx * 10.0) * s, y + (12.0 + dy * 10.0) * s),
            color,
            sw,
            true,
        );
    }
}

pub fn draw_settings_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.stroke_circle(PointF::new(x + 12.0 * s, y + 12.0 * s), 3.0 * s, color, sw);
    canvas.stroke_circle(PointF::new(x + 12.0 * s, y + 12.0 * s), 7.2 * s, color, sw);
    for deg in [0.0_f32, 60.0, 120.0, 180.0, 240.0, 300.0] {
        let rad = deg.to_radians();
        let (dx, dy) = (rad.cos(), rad.sin());
        canvas.draw_line(
            PointF::new(x + (12.0 + dx * 7.6) * s, y + (12.0 + dy * 7.6) * s),
            PointF::new(x + (12.0 + dx * 10.0) * s, y + (12.0 + dy * 10.0) * s),
            color,
            sw * 1.15,
            true,
        );
    }
}

pub fn draw_x_icon(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    size: f32,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    canvas.draw_line(PointF::new(x + 18.0 * s, y + 6.0 * s), PointF::new(x + 6.0 * s, y + 18.0 * s), color, sw, true);
    canvas.draw_line(PointF::new(x + 6.0 * s, y + 6.0 * s), PointF::new(x + 18.0 * s, y + 18.0 * s), color, sw, true);
}
