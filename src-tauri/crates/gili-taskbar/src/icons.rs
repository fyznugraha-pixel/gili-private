use crate::model::NavbarPosition;
use gili_core::color::RgbaColor;
use gili_native_gfx::{GfxCanvas, PointF, RectF};

fn pt24(cx: f32, cy: f32, size: f32, vx: f32, vy: f32) -> PointF {
    let s = size / 24.0;
    PointF::new(cx - size * 0.5 + vx * s, cy - size * 0.5 + vy * s)
}

/// Windows 11 4-pane Start button SVG (`18x18`, viewBox `0 0 24 24`).
pub fn draw_start_logo(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    c.fill_rect(RectF::new(ox + 1.0 * s, oy + 1.0 * s, 10.2 * s, 10.2 * s), color);
    c.fill_rect(RectF::new(ox + 12.8 * s, oy + 1.0 * s, 10.2 * s, 10.2 * s), color);
    c.fill_rect(RectF::new(ox + 1.0 * s, oy + 12.8 * s, 10.2 * s, 10.2 * s), color);
    c.fill_rect(RectF::new(ox + 12.8 * s, oy + 12.8 * s, 10.2 * s, 10.2 * s), color);
}

/// Lucide `Search` (`size=17, strokeWidth=1.8`).
pub fn draw_search_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = 1.8 * s;
    c.stroke_circle(pt24(cx, cy, size, 11.0, 11.0), 8.0 * s, color, sw);
    c.draw_line(pt24(cx, cy, size, 21.0, 21.0), pt24(cx, cy, size, 16.65, 16.65), color, sw, true);
}

/// Lucide `ChevronUp/Down/Left/Right` (`size=15, strokeWidth=2.1`).
pub fn draw_tray_chevron(
    c: &mut GfxCanvas<'_>,
    cx: f32,
    cy: f32,
    size: f32,
    pos: NavbarPosition,
    color: RgbaColor,
) {
    let s = size / 24.0;
    let sw = 2.1 * s;
    let pts = match pos {
        NavbarPosition::Top => [
            pt24(cx, cy, size, 6.0, 9.0),
            pt24(cx, cy, size, 12.0, 15.0),
            pt24(cx, cy, size, 18.0, 9.0),
        ],
        NavbarPosition::Left => [
            pt24(cx, cy, size, 9.0, 18.0),
            pt24(cx, cy, size, 15.0, 12.0),
            pt24(cx, cy, size, 9.0, 6.0),
        ],
        NavbarPosition::Right => [
            pt24(cx, cy, size, 15.0, 18.0),
            pt24(cx, cy, size, 9.0, 12.0),
            pt24(cx, cy, size, 15.0, 6.0),
        ],
        NavbarPosition::Bottom => [
            pt24(cx, cy, size, 18.0, 15.0),
            pt24(cx, cy, size, 12.0, 9.0),
            pt24(cx, cy, size, 6.0, 15.0),
        ],
    };
    c.draw_polyline(&pts, color, sw, true, false);
}

/// Lucide `Wifi` (`size=15, strokeWidth=2`).
pub fn draw_wifi_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    let origin = pt24(cx, cy, size, 12.0, 20.0);
    c.fill_circle(origin, 1.05 * s, color);
    c.draw_arc(origin, 4.8 * s, -135.0, 90.0, color, sw, true);
    c.draw_arc(origin, 9.2 * s, -135.0, 90.0, color, sw, true);
    c.draw_arc(origin, 13.6 * s, -135.0, 90.0, color, sw, true);
}

/// Lucide `Volume2` (`size=15, strokeWidth=2`).
pub fn draw_volume_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = 2.0 * s;
    let cone = [
        pt24(cx, cy, size, 11.0, 5.0),
        pt24(cx, cy, size, 6.0, 9.0),
        pt24(cx, cy, size, 2.0, 9.0),
        pt24(cx, cy, size, 2.0, 15.0),
        pt24(cx, cy, size, 6.0, 15.0),
        pt24(cx, cy, size, 11.0, 19.0),
    ];
    c.draw_polyline(&cone, color, sw, true, true);
    let wave_origin = pt24(cx, cy, size, 12.5, 12.0);
    c.draw_arc(wave_origin, 4.0 * s, -48.0, 96.0, color, sw, true);
    c.draw_arc(wave_origin, 8.0 * s, -48.0, 96.0, color, sw, true);
}

/// Lucide `Bell` (`size=17, strokeWidth=1.8`).
pub fn draw_bell_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = 1.8 * s;
    // Dome arc + flared body + clapper arc
    c.draw_arc(pt24(cx, cy, size, 12.0, 8.0), 6.0 * s, -180.0, 180.0, color, sw, true);
    let sides = [
        pt24(cx, cy, size, 6.0, 8.0),
        pt24(cx, cy, size, 5.7, 13.8),
        pt24(cx, cy, size, 4.0, 17.0),
        pt24(cx, cy, size, 20.0, 17.0),
        pt24(cx, cy, size, 18.3, 13.8),
        pt24(cx, cy, size, 18.0, 8.0),
    ];
    c.draw_polyline(&sides, color, sw, true, false);
    c.draw_arc(pt24(cx, cy, size, 12.0, 19.2), 2.1 * s, 20.0, 140.0, color, sw, true);
}

/// Exact `SystemTrayGroup` battery icon (`20x10`, viewBox `0 0 22 11`) + charging zap overlay.
pub fn draw_battery_icon(
    c: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    percent: u8,
    is_charging: bool,
    stroke_color: RgbaColor,
) {
    let sx = 20.0 / 22.0;
    let sy = 10.0 / 11.0;
    let body_color = if is_charging {
        RgbaColor::rgb(52, 211, 153) // text-emerald-400
    } else {
        stroke_color
    };
    let fill_color = if is_charging {
        RgbaColor::rgb(34, 197, 94) // #22c55e
    } else {
        stroke_color
    };
    let fill_w = ((percent.min(100) as f32 / 100.0) * 14.0).round().max(2.0);

    c.stroke_rounded_rect(
        RectF::new(x + 0.5 * sx, y + 0.5 * sy, 18.0 * sx, 10.0 * sy),
        3.0 * sx,
        body_color,
        1.0,
    );
    c.fill_rounded_rect(
        RectF::new(x + 2.0 * sx, y + 2.0 * sy, fill_w * sx, 7.0 * sy),
        1.8 * sx,
        fill_color,
    );
    c.fill_rounded_rect(
        RectF::new(x + 19.5 * sx, y + 3.5 * sy, 2.0 * sx, 4.0 * sy),
        1.0 * sx,
        body_color,
    );

    if is_charging {
        let zx = x + 4.0;
        let zy = y + 0.5;
        let zs = 9.0 / 24.0;
        let bolt = [
            PointF::new(zx + 13.0 * zs, zy + 2.0 * zs),
            PointF::new(zx + 3.0 * zs, zy + 14.0 * zs),
            PointF::new(zx + 12.0 * zs, zy + 14.0 * zs),
            PointF::new(zx + 11.0 * zs, zy + 22.0 * zs),
            PointF::new(zx + 21.0 * zs, zy + 10.0 * zs),
            PointF::new(zx + 12.0 * zs, zy + 10.0 * zs),
        ];
        c.fill_polygon(&bolt, RgbaColor::WHITE);
    }
}

/// Exact `FluentExplorerIcon` (viewBox `0 0 48 48`).
pub fn draw_fluent_explorer(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32) {
    let s = size / 48.0;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    // Back tab folder (#FFA000)
    let back = [
        PointF::new(ox + 4.0 * s, oy + 9.0 * s),
        PointF::new(ox + 6.0 * s, oy + 6.0 * s),
        PointF::new(ox + 19.0 * s, oy + 6.0 * s),
        PointF::new(ox + 24.0 * s, oy + 12.0 * s),
        PointF::new(ox + 41.0 * s, oy + 12.0 * s),
        PointF::new(ox + 44.0 * s, oy + 15.0 * s),
        PointF::new(ox + 44.0 * s, oy + 38.0 * s),
        PointF::new(ox + 4.0 * s, oy + 38.0 * s),
    ];
    c.fill_polygon(&back, RgbaColor::rgb(255, 160, 0));
    c.fill_rounded_rect(
        RectF::new(ox + 4.0 * s, oy + 12.0 * s, 40.0 * s, 30.0 * s),
        4.0 * s,
        RgbaColor::rgb(255, 160, 0),
    );
    // Front golden pocket (#FFCA28)
    c.fill_rounded_rect(
        RectF::new(ox + 4.0 * s, oy + 18.0 * s, 40.0 * s, 24.0 * s),
        4.0 * s,
        RgbaColor::rgb(255, 202, 40),
    );
    c.fill_rect(RectF::new(ox + 4.0 * s, oy + 18.0 * s, 40.0 * s, 6.0 * s), RgbaColor::rgb(255, 202, 40));
    // Blue center latch (#0288D1) + white handle
    c.fill_rounded_rect(
        RectF::new(ox + 18.0 * s, oy + 22.0 * s, 12.0 * s, 14.0 * s),
        2.0 * s,
        RgbaColor::rgb(2, 136, 209),
    );
    c.fill_rounded_rect(
        RectF::new(ox + 21.0 * s, oy + 25.0 * s, 6.0 * s, 2.0 * s),
        1.0 * s,
        RgbaColor::WHITE,
    );
}

/// Exact `FluentVSCodeIcon` (viewBox `0 0 256 256`).
pub fn draw_fluent_vscode(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32) {
    let s = size / 256.0;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    let p = |x: f32, y: f32| PointF::new(ox + x * s, oy + y * s);

    // Base silhouette (#0065A9) matching SVG path 1 verbatim
    let base = [
        p(192.5, 247.5),
        p(250.5, 219.5),
        p(250.5, 36.5),
        p(192.5, 8.5),
        p(96.5, 101.5),
        p(42.5, 60.5),
        p(6.5, 78.5),
        p(64.5, 128.0),
        p(6.5, 177.5),
        p(42.5, 195.5),
        p(96.5, 154.5),
    ];
    c.fill_polygon(&base, RgbaColor::rgb(0, 101, 169));

    // Upper ribbon highlight (#1F9CF0)
    let upper = [
        p(192.5, 8.5),
        p(96.5, 101.5),
        p(42.5, 60.5),
        p(6.5, 78.5),
        p(64.5, 128.0),
    ];
    c.fill_polygon(&upper, RgbaColor::rgb(31, 156, 240));

    // Right vertical fold (#007ACC)
    let right = [
        p(192.5, 247.5),
        p(250.5, 219.5),
        p(250.5, 36.5),
        p(192.5, 8.5),
        p(160.5, 128.0),
    ];
    c.fill_polygon(&right, RgbaColor::rgb(0, 122, 204));
}

/// Exact `FluentTerminalIcon` (viewBox `0 0 48 48`).
pub fn draw_fluent_terminal(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32) {
    let s = size / 48.0;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    c.fill_rounded_rect(RectF::new(ox, oy, size, size), 10.0 * s, RgbaColor::rgb(30, 30, 30));
    let prompt = [
        PointF::new(ox + 12.0 * s, oy + 16.0 * s),
        PointF::new(ox + 22.0 * s, oy + 24.0 * s),
        PointF::new(ox + 12.0 * s, oy + 32.0 * s),
    ];
    c.draw_polyline(&prompt, RgbaColor::rgb(74, 246, 38), 4.0 * s, true, false);
    c.draw_line(
        PointF::new(ox + 24.0 * s, oy + 32.0 * s),
        PointF::new(ox + 36.0 * s, oy + 32.0 * s),
        RgbaColor::WHITE,
        4.0 * s,
        true,
    );
}

/// Exact `FluentSettingsIcon` (viewBox `0 0 48 48`).
pub fn draw_fluent_settings(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32) {
    let s = size / 48.0;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    c.fill_circle(PointF::new(cx, cy), 22.0 * s, RgbaColor::rgb(0, 120, 212));
    c.fill_circle(PointF::new(cx, cy), 8.0 * s, RgbaColor::WHITE.with_alpha(0.25));
    c.fill_circle(PointF::new(cx, cy), 5.0 * s, RgbaColor::WHITE);
    for (vx, vy) in [
        (24.0, 8.0),
        (24.0, 40.0),
        (8.0, 24.0),
        (40.0, 24.0),
        (12.7, 12.7),
        (35.3, 35.3),
        (12.7, 35.3),
        (35.3, 12.7),
    ] {
        c.fill_circle(PointF::new(ox + vx * s, oy + vy * s), 3.0 * s, RgbaColor::WHITE);
    }
}

/// Exact `FluentCalculatorIcon` (viewBox `0 0 48 48`).
pub fn draw_fluent_calculator(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32) {
    let s = size / 48.0;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    let body = RectF::new(ox + 8.0 * s, oy + 4.0 * s, 32.0 * s, 40.0 * s);
    c.fill_rounded_rect(body, 6.0 * s, RgbaColor::rgb(43, 45, 51));
    c.stroke_rounded_rect(body, 6.0 * s, RgbaColor::rgb(82, 86, 96), 1.5 * s);
    c.fill_rounded_rect(RectF::new(ox + 13.0 * s, oy + 9.0 * s, 22.0 * s, 9.0 * s), 2.5 * s, RgbaColor::rgb(79, 195, 247));
    let key = RgbaColor::rgb(229, 231, 235);
    for (kx, ky) in [(13.0, 22.0), (21.0, 22.0), (29.0, 22.0), (13.0, 29.0), (21.0, 29.0)] {
        c.fill_rounded_rect(RectF::new(ox + kx * s, oy + ky * s, 6.0 * s, 5.0 * s), 1.5 * s, key);
    }
    c.fill_rounded_rect(RectF::new(ox + 29.0 * s, oy + 29.0 * s, 6.0 * s, 11.0 * s), 1.5 * s, RgbaColor::rgb(0, 120, 212));
    c.fill_rounded_rect(RectF::new(ox + 13.0 * s, oy + 36.0 * s, 14.0 * s, 4.0 * s), 1.5 * s, key);
}
