use crate::renderer::TaskbarPalette;
use gili_core::color::RgbaColor;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

/// Shared rounded-[12px] module container surface matching `.gili-mod-compact` & `.gili-mod-pill`.
pub fn paint_module_shell(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    is_compact: bool,
    is_hovered: bool,
    has_border_in_compact: bool,
    pal: &TaskbarPalette,
    tint_override: Option<(RgbaColor, RgbaColor)>,
) {
    let (bg, border) = if let Some((t_bg, t_bd)) = tint_override {
        (t_bg, Some(t_bd))
    } else if pal.is_light {
        let bg = if is_hovered {
            RgbaColor::new(0, 0, 0, 0.09)
        } else {
            RgbaColor::new(0, 0, 0, 0.06)
        };
        let bd = if !is_compact || has_border_in_compact {
            Some(RgbaColor::new(0, 0, 0, 0.12))
        } else {
            None
        };
        (bg, bd)
    } else {
        let bg = if is_hovered {
            RgbaColor::WHITE.with_alpha(0.11)
        } else {
            RgbaColor::WHITE.with_alpha(0.06)
        };
        let bd = if !is_compact {
            Some(RgbaColor::WHITE.with_alpha(0.07))
        } else if has_border_in_compact {
            Some(RgbaColor::WHITE.with_alpha(0.08))
        } else {
            None
        };
        (bg, bd)
    };

    canvas.fill_rounded_rect(rect, 12.0, bg);
    if let Some(bd) = border {
        canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 11.5, bd, 1.0);
    }
}

/// Exact port of `NavbarPopoverShell.tsx::CircularRingSvg` (`viewBox="0 0 26 26"`, `r=11`, `-rotate-90`).
pub fn paint_circular_ring(
    canvas: &mut GfxCanvas<'_>,
    cx: f32,
    cy: f32,
    size: f32,
    stroke_width: f32,
    progress_01: f32,
    color: RgbaColor,
    pal: &TaskbarPalette,
) {
    let scale = size / 26.0;
    let r = 11.0 * scale;
    let sw = stroke_width * scale;
    let track_color = pal.fg_primary.with_alpha(0.18);
    let center = PointF::new(cx, cy);
    canvas.stroke_circle(center, r, track_color, sw);
    let sweep = progress_01.clamp(0.0, 1.0) * 360.0;
    if sweep >= 359.5 {
        canvas.stroke_circle(center, r, color, sw);
    } else if sweep > 0.5 {
        canvas.draw_arc(center, r, -90.0, sweep, color, sw, true);
    }
}

/// Top-right corner pill badge matching `.gili-mod-badge` (`h=14px`, `top=1px`, `right=1px`).
pub fn paint_corner_badge(
    canvas: &mut GfxCanvas<'_>,
    tile: RectF,
    text: &str,
    bg: RgbaColor,
    fg: RgbaColor,
    font_size: f32,
) {
    let style = TextStyle {
        family: FontFamilyKind::Sans,
        size: font_size,
        weight: 700,
        color: fg,
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: true,
        no_wrap: true,
        ..Default::default()
    };
    let tw = canvas.measure_text(text, style, 36.0).width;
    let w = (tw + 8.0).max(14.0);
    let r = RectF::new(tile.right() - 1.0 - w, tile.y + 1.0, w, 14.0);
    canvas.fill_rounded_rect(r, 7.0, bg);
    canvas.draw_text(r, text, style);
}

/// Six-bar vertical sparkline used in System Monitor & GPU Temp pills.
pub fn paint_sparkline_bars(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    cy: f32,
    values: &[f32; 6],
    base_color: RgbaColor,
    tip_color: RgbaColor,
) {
    let bottom_y = cy + 7.5;
    for (i, &val) in values.iter().enumerate() {
        let h = ((val.clamp(0.0, 100.0) / 100.0) * 15.0).round().max(3.0);
        let bx = x + i as f32 * 4.5;
        let color = if i == 5 { tip_color } else { base_color };
        canvas.fill_rounded_rect(RectF::new(bx, bottom_y - h, 2.5, h), 1.0, color);
    }
}

pub fn measure_two_line_width(
    canvas: &GfxCanvas<'_>,
    top: &str,
    top_size: f32,
    top_weight: u32,
    bot: &str,
    bot_size: f32,
    max_w: f32,
) -> f32 {
    let ts = TextStyle {
        family: FontFamilyKind::Sans,
        size: top_size,
        weight: top_weight,
        tabular_nums: true,
        no_wrap: true,
        ..Default::default()
    };
    let bs = TextStyle {
        family: FontFamilyKind::Sans,
        size: bot_size,
        weight: 400,
        tabular_nums: true,
        no_wrap: true,
        ..Default::default()
    };
    let tw = canvas.measure_text(top, ts, max_w).width;
    let bw = canvas.measure_text(bot, bs, max_w).width;
    tw.max(bw).min(max_w)
}

pub fn paint_two_line_text(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    cy: f32,
    max_w: f32,
    top: &str,
    top_size: f32,
    top_weight: u32,
    top_color: RgbaColor,
    bot: &str,
    bot_size: f32,
    bot_color: RgbaColor,
) {
    let top_h = (top_size * 1.18).ceil();
    let bot_h = (bot_size * 1.2).ceil();
    let total_h = top_h + bot_h;
    let sy = cy - total_h * 0.5;
    canvas.draw_text_ellipsis(
        RectF::new(x, sy, max_w, top_h),
        top,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: top_size,
            weight: top_weight,
            color: top_color,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            no_wrap: true,
            ..Default::default()
        },
    );
    canvas.draw_text_ellipsis(
        RectF::new(x, sy + top_h, max_w, bot_h),
        bot,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: bot_size,
            weight: 400,
            color: bot_color,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            no_wrap: true,
            ..Default::default()
        },
    );
}

// ---------- Lucide-matched vector glyphs ----------

pub fn draw_sun_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = (2.0 * s).max(1.2);
    c.stroke_circle(PointF::new(cx, cy), 4.0 * s, color, sw);
    for deg in (0..360).step_by(45) {
        let rad = (deg as f32).to_radians();
        let (dx, dy) = (rad.cos(), rad.sin());
        c.draw_line(
            PointF::new(cx + dx * 7.5 * s, cy + dy * 7.5 * s),
            PointF::new(cx + dx * 10.0 * s, cy + dy * 10.0 * s),
            color,
            sw,
            true,
        );
    }
}

pub fn draw_cloud_rain_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = (2.0 * s).max(1.2);
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    c.stroke_rounded_rect(RectF::new(ox + 4.0 * s, oy + 6.0 * s, 16.0 * s, 8.0 * s), 4.0 * s, color, sw);
    for rx in [8.0, 12.0, 16.0] {
        c.draw_line(
            PointF::new(ox + rx * s, oy + 16.5 * s),
            PointF::new(ox + (rx - 1.2) * s, oy + 20.5 * s),
            color,
            sw,
            true,
        );
    }
}

pub fn draw_cpu_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = (2.0 * s).max(1.15);
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    c.stroke_rounded_rect(RectF::new(ox + 4.5 * s, oy + 4.5 * s, 15.0 * s, 15.0 * s), 2.0 * s, color, sw);
    c.stroke_rounded_rect(RectF::new(ox + 9.0 * s, oy + 9.0 * s, 6.0 * s, 6.0 * s), 0.8 * s, color, sw);
    for p in [9.0, 15.0] {
        c.draw_line(PointF::new(ox + p * s, oy + 2.0 * s), PointF::new(ox + p * s, oy + 4.5 * s), color, sw, true);
        c.draw_line(PointF::new(ox + p * s, oy + 19.5 * s), PointF::new(ox + p * s, oy + 22.0 * s), color, sw, true);
        c.draw_line(PointF::new(ox + 2.0 * s, oy + p * s), PointF::new(ox + 4.5 * s, oy + p * s), color, sw, true);
        c.draw_line(PointF::new(ox + 19.5 * s, oy + p * s), PointF::new(ox + 22.0 * s, oy + p * s), color, sw, true);
    }
}

pub fn draw_moon_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = (2.0 * s).max(1.25);
    // Crescent moon arc matching Lucide `Moon`
    c.draw_arc(PointF::new(cx, cy), 8.2 * s, 25.0, 225.0, color, sw, true);
    c.draw_arc(PointF::new(cx + 4.5 * s, cy - 3.5 * s), 6.4 * s, 95.0, 95.0, color, sw, true);
}

pub fn draw_droplet_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = (2.2 * s).max(1.1);
    c.draw_polyline(
        &[
            PointF::new(cx, cy - 8.5 * s),
            PointF::new(cx + 5.8 * s, cy + 0.5 * s),
            PointF::new(cx + 4.5 * s, cy + 6.0 * s),
            PointF::new(cx, cy + 8.5 * s),
            PointF::new(cx - 4.5 * s, cy + 6.0 * s),
            PointF::new(cx - 5.8 * s, cy + 0.5 * s),
        ],
        color,
        sw,
        true,
        true,
    );
}

pub fn draw_check_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor, sw_override: f32) {
    let s = size / 24.0;
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    c.draw_polyline(
        &[
            PointF::new(ox + 4.5 * s, oy + 12.5 * s),
            PointF::new(ox + 9.5 * s, oy + 17.5 * s),
            PointF::new(ox + 19.5 * s, oy + 6.5 * s),
        ],
        color,
        (sw_override * s).max(1.3),
        true,
        false,
    );
}

pub fn draw_music_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size / 24.0;
    let sw = (2.0 * s).max(1.2);
    let ox = cx - size * 0.5;
    let oy = cy - size * 0.5;
    c.draw_polyline(
        &[
            PointF::new(ox + 9.0 * s, oy + 18.0 * s),
            PointF::new(ox + 9.0 * s, oy + 5.5 * s),
            PointF::new(ox + 20.0 * s, oy + 3.5 * s),
            PointF::new(ox + 20.0 * s, oy + 16.0 * s),
        ],
        color,
        sw,
        true,
        false,
    );
    c.stroke_circle(PointF::new(ox + 6.5 * s, oy + 18.0 * s), 2.6 * s, color, sw);
    c.stroke_circle(PointF::new(ox + 17.5 * s, oy + 16.0 * s), 2.6 * s, color, sw);
}

pub fn draw_play_tri(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let r = size * 0.44;
    c.fill_polygon(
        &[
            PointF::new(cx - r * 0.65, cy - r),
            PointF::new(cx + r * 0.95, cy),
            PointF::new(cx - r * 0.65, cy + r),
        ],
        color,
    );
}

pub fn draw_play_outline(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let r = size * 0.42;
    c.draw_polyline(
        &[
            PointF::new(cx - r * 0.65, cy - r),
            PointF::new(cx + r * 0.90, cy),
            PointF::new(cx - r * 0.65, cy + r),
        ],
        color,
        1.15,
        true,
        true,
    );
}

pub fn draw_pause_bars(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let bw = (size * 0.24).max(2.0);
    let bh = size * 0.78;
    let gap = (size * 0.22).max(2.0);
    c.fill_rounded_rect(RectF::new(cx - gap * 0.5 - bw, cy - bh * 0.5, bw, bh), 0.8, color);
    c.fill_rounded_rect(RectF::new(cx + gap * 0.5, cy - bh * 0.5, bw, bh), 0.8, color);
}

pub fn draw_skip_back(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size * 0.42;
    let bar_w = (size * 0.14).max(1.5);
    c.fill_rounded_rect(RectF::new(cx - s, cy - s * 0.9, bar_w, s * 1.8), 0.6, color);
    c.fill_polygon(
        &[
            PointF::new(cx + s, cy - s * 0.85),
            PointF::new(cx - s + bar_w + 1.0, cy),
            PointF::new(cx + s, cy + s * 0.85),
        ],
        color,
    );
}

pub fn draw_skip_fwd(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let s = size * 0.42;
    let bar_w = (size * 0.14).max(1.5);
    c.fill_rounded_rect(RectF::new(cx + s - bar_w, cy - s * 0.9, bar_w, s * 1.8), 0.6, color);
    c.fill_polygon(
        &[
            PointF::new(cx - s, cy - s * 0.85),
            PointF::new(cx + s - bar_w - 1.0, cy),
            PointF::new(cx - s, cy + s * 0.85),
        ],
        color,
    );
}

pub fn draw_wifi_off_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    crate::icons::draw_wifi_icon(c, cx, cy, size, color);
    let r = size * 0.42;
    c.draw_line(
        PointF::new(cx - r, cy - r),
        PointF::new(cx + r, cy + r),
        color,
        (size * 0.11).max(1.3),
        true,
    );
}
