use crate::canvas::{GfxCanvas, GradientStop};
use crate::geometry::{PointF, RectF};
use crate::notch_geometry::{
    build_notch_fill_geometry, build_notch_outline_geometry, get_notch_surface_metrics,
    NotchPathParams, NotchPosition,
};
use gili_core::color::RgbaColor;
use std::sync::OnceLock;

#[derive(Debug, Clone)]
pub struct CalibratedGlassPalette {
    pub effective_opacity: f32,
    pub effective_blur: f32,
    pub blur_ratio: f32,
    pub is_translucent: bool,
    pub is_light: bool,
    pub is_custom_light: bool,
    pub custom_color: Option<RgbaColor>,
    pub dark_stops: [f32; 3],
    pub light_stops: [f32; 3],
    pub diff_dark: [f32; 2],
    pub diff_light: [f32; 2],
    pub grain_opacity: f32,
    pub rim_opacity: f32,
    pub reflection_opacity: f32,
}

pub fn perceived_luminance(c: RgbaColor) -> f32 {
    (0.299 * c.r as f32 + 0.587 * c.g as f32 + 0.114 * c.b as f32) / 255.0
}

pub fn is_hex_light_navbar(hex: &str) -> bool {
    let Some(c) = RgbaColor::from_hex(hex) else {
        return false;
    };
    (c.r as f32 * 299.0 + c.g as f32 * 587.0 + c.b as f32 * 114.0) / 1000.0 > 165.0
}

/// Exact Rust port of `src/utils/frostedGlass.ts::computeCalibratedGlassPalette`.
pub fn compute_calibrated_glass_palette(
    opacity: f32,
    blur: f32,
    is_light: bool,
    is_expanded: bool,
    custom_color_hex: Option<&str>,
    is_translucent: bool,
    is_solid_override: bool,
) -> CalibratedGlassPalette {
    let effective_opacity = opacity.clamp(0.15, 1.0);
    let translucent = is_translucent && !is_solid_override;
    let effective_blur = if translucent { blur.clamp(0.0, 100.0) } else { 0.0 };
    let blur_ratio = effective_blur / 100.0;
    let expand_boost = if is_expanded { 0.04 } else { 0.0 };

    let dark_stops = [
        (effective_opacity * 0.56 + expand_boost).clamp(0.18, 0.88),
        (effective_opacity * 0.62 + expand_boost).clamp(0.22, 0.90),
        (effective_opacity * 0.68 + expand_boost).clamp(0.26, 0.92),
    ];
    let light_stops = [
        (effective_opacity * 0.54 + expand_boost).clamp(0.18, 0.88),
        (effective_opacity * 0.48 + expand_boost).clamp(0.16, 0.86),
        (effective_opacity * 0.52 + expand_boost).clamp(0.18, 0.88),
    ];
    let diff_dark = [blur_ratio * 0.16, blur_ratio * 0.22];
    let diff_light = [blur_ratio * 0.14, blur_ratio * 0.18];

    let custom_color = custom_color_hex.and_then(RgbaColor::from_hex);
    let is_custom_light = custom_color
        .map(|c| perceived_luminance(c) >= 0.55)
        .unwrap_or(is_light);

    let grain_opacity = (blur_ratio * 1.15).min(1.0);
    let rim_opacity = if is_custom_light { 0.35 } else { 0.50 };
    let reflection_opacity = if effective_opacity < 0.66 {
        if is_custom_light { 0.25 } else { 0.35 }
    } else if is_custom_light {
        0.55
    } else {
        0.75
    };

    CalibratedGlassPalette {
        effective_opacity,
        effective_blur,
        blur_ratio,
        is_translucent: translucent,
        is_light,
        is_custom_light,
        custom_color,
        dark_stops,
        light_stops,
        diff_dark,
        diff_light,
        grain_opacity,
        rim_opacity,
        reflection_opacity,
    }
}

/// Deterministic 64x64 frosted grain BGRA premultiplied buffer (matches xorshift32 in frostedGlass.ts).
pub fn frosted_grain_tile() -> &'static [u8] {
    static TILE: OnceLock<Vec<u8>> = OnceLock::new();
    TILE.get_or_init(|| {
        let mut buf = Vec::with_capacity(64 * 64 * 4);
        let mut seed: u32 = 0x9e3779b9;
        for _ in 0..(64 * 64) {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            let noise = seed as f32 / 4294967295.0;
            // Subtle matte grain calibrated to SVG feTurbulence (3 octaves @ 0.085 alpha)
            let a = (noise * 7.0).round().clamp(0.0, 255.0) as u8;
            // Premultiplied white: B=a, G=a, R=a, A=a
            buf.push(a);
            buf.push(a);
            buf.push(a);
            buf.push(a);
        }
        buf
    })
}

fn paint_background_fill(canvas: &mut GfxCanvas<'_>, rect: RectF, pal: &CalibratedGlassPalette) {
    if !pal.is_translucent {
        let fill = if let Some(c) = pal.custom_color {
            c
        } else if pal.is_light {
            RgbaColor::new(255, 255, 255, 0.94)
        } else {
            RgbaColor::BLACK
        };
        canvas.fill_rect(rect, fill);
        return;
    }

    if let Some(c) = pal.custom_color {
        let top_a = (pal.effective_opacity * 0.62).clamp(0.18, 0.88);
        let bot_a = (pal.effective_opacity * 0.72).clamp(0.22, 0.92);
        let stops = [
            GradientStop { pos: 0.0, color: c.with_alpha(top_a) },
            GradientStop { pos: 1.0, color: c.with_alpha(bot_a) },
        ];
        canvas.fill_linear_gradient_rect(rect, PointF::new(rect.x, rect.y), PointF::new(rect.x, rect.bottom()), &stops);
    } else if pal.is_light {
        let stops = [
            GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, pal.light_stops[0]) },
            GradientStop { pos: 0.45, color: RgbaColor::new(246, 246, 250, pal.light_stops[1]) },
            GradientStop { pos: 1.0, color: RgbaColor::new(235, 235, 242, pal.light_stops[2]) },
        ];
        canvas.fill_linear_gradient_rect(rect, PointF::new(rect.x, rect.y), PointF::new(rect.x, rect.bottom()), &stops);
    } else {
        let stops = [
            GradientStop { pos: 0.0, color: RgbaColor::new(24, 24, 34, pal.dark_stops[0]) },
            GradientStop { pos: 0.45, color: RgbaColor::new(16, 16, 24, pal.dark_stops[1]) },
            GradientStop { pos: 1.0, color: RgbaColor::new(10, 10, 15, pal.dark_stops[2]) },
        ];
        canvas.fill_linear_gradient_rect(rect, PointF::new(rect.x, rect.y), PointF::new(rect.x, rect.bottom()), &stops);
    }
}

fn paint_frosted_optics_inside_clip(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    pal: &CalibratedGlassPalette,
    is_bottom: bool,
) {
    if !pal.is_translucent {
        return;
    }

    if pal.effective_blur > 0.0 {
        let diff_stops = if pal.is_light {
            [
                GradientStop { pos: 0.0, color: RgbaColor::new(240, 240, 248, pal.diff_light[0]) },
                GradientStop { pos: 1.0, color: RgbaColor::new(224, 224, 236, pal.diff_light[1]) },
            ]
        } else {
            [
                GradientStop { pos: 0.0, color: RgbaColor::new(18, 18, 24, pal.diff_dark[0]) },
                GradientStop { pos: 1.0, color: RgbaColor::new(10, 10, 16, pal.diff_dark[1]) },
            ]
        };
        canvas.fill_linear_gradient_rect(rect, PointF::new(rect.x, rect.y), PointF::new(rect.x, rect.bottom()), &diff_stops);
        canvas.fill_tiled_bitmap_bgra(rect, 64, 64, frosted_grain_tile(), pal.grain_opacity);
    }

    // Specular lustre radial gradient (cx=50%, cy=0% or 100%, r=85%)
    let spec_cy = if is_bottom { rect.y } else { rect.bottom() };
    let spec_stops = [
        GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.14) },
        GradientStop { pos: 0.35, color: RgbaColor::new(255, 255, 255, 0.03) },
        GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.0) },
    ];
    canvas.fill_radial_gradient_rect(
        rect,
        PointF::new(rect.center_x(), spec_cy),
        rect.w * 0.85,
        rect.h * 0.85,
        &spec_stops,
    );

    // Corner curve reflection (cx=96%, cy=8% or 92%, r=32%)
    let refl_cy = if is_bottom {
        rect.y + rect.h * 0.08
    } else {
        rect.y + rect.h * 0.92
    };
    let refl_stops = [
        GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.14 * pal.reflection_opacity) },
        GradientStop { pos: 0.50, color: RgbaColor::new(255, 255, 255, 0.03 * pal.reflection_opacity) },
        GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.0) },
    ];
    canvas.fill_radial_gradient_rect(
        rect,
        PointF::new(rect.x + rect.w * 0.96, refl_cy),
        rect.w * 0.32,
        rect.h * 0.32,
        &refl_stops,
    );

    // Crisp 1px optical rim glint along top (bottom dock) or bottom (top dock)
    let rim_y = if is_bottom { rect.y } else { rect.bottom() - 1.0 };
    let rim_rect = RectF::new(rect.x, rim_y, rect.w, 1.0);
    let rim_stops = [
        GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.0) },
        GradientStop { pos: 0.25, color: RgbaColor::new(255, 255, 255, 0.20 * pal.rim_opacity) },
        GradientStop { pos: 0.50, color: RgbaColor::new(255, 255, 255, 0.40 * pal.rim_opacity) },
        GradientStop { pos: 0.75, color: RgbaColor::new(255, 255, 255, 0.20 * pal.rim_opacity) },
        GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.0) },
    ];
    canvas.fill_linear_gradient_rect(
        rim_rect,
        PointF::new(rim_rect.x, rim_rect.y),
        PointF::new(rim_rect.right(), rim_rect.y),
        &rim_stops,
    );
}

/// Abramowitz & Stegun 7.1.26 approximation for `erfc(x)` (max error < 1.5e-7).
fn approx_erfc(x: f32) -> f32 {
    let z = x.abs();
    let t = 1.0 / (1.0 + 0.3275911 * z);
    let poly = t
        * (0.254829592
            + t * (-0.284496736
                + t * (1.421413741 + t * (-1.453152027 + t * 1.061405429))));
    let r = poly * (-z * z).exp();
    if x >= 0.0 { r } else { 2.0 - r }
}

/// Analytical Gaussian drop shadow matching CSS `box-shadow: 0 <dy>px <blur>px rgba(0,0,0,<alpha>)`,
/// clipped strictly outside `rect` so nothing bleeds behind translucent glass.
pub fn paint_gaussian_drop_shadow(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    radius: f32,
    dy: f32,
    blur_px: f32,
    base_alpha: f32,
) {
    let sigma = (blur_px * 0.5).max(1.0);
    let inv_s_sqrt2 = 1.0 / (sigma * std::f32::consts::SQRT_2);
    let min_spread = -(rect.w.min(rect.h) * 0.45);
    let max_spread = sigma * 2.1;
    let layers = 10usize;
    let mut prev_t = 1.0_f32;

    for i in 0..layers {
        let frac = i as f32 / (layers - 1) as f32;
        let spread = max_spread + (min_spread - max_spread) * frac;
        let target_a = (base_alpha * 0.5 * approx_erfc(spread * inv_s_sqrt2)).clamp(0.0, 0.98);
        let next_t = 1.0 - target_a;
        let step_a = if prev_t > 1e-4 {
            (1.0 - next_t / prev_t).clamp(0.0, 1.0)
        } else {
            0.0
        };
        prev_t = next_t;
        if step_a < 0.002 {
            continue;
        }
        let sr = RectF::new(
            rect.x - spread,
            rect.y + dy - spread,
            rect.w + spread * 2.0,
            rect.h + spread * 2.0,
        );
        if sr.w <= 1.0 || sr.h <= 1.0 {
            continue;
        }
        let sr_r = (radius + spread * 0.65).max(0.0);
        canvas.fill_rounded_rect_excluding(
            sr,
            sr_r,
            rect,
            radius,
            RgbaColor::new(0, 0, 0, step_a),
        );
    }
}

/// Paints a floating rounded frosted-glass / solid dock surface with drop shadow & 135° bevel border.
pub fn paint_floating_glass_surface(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    radius: f32,
    pal: &CalibratedGlassPalette,
    is_bottom: bool,
    draw_shadow: bool,
) {
    if draw_shadow {
        if pal.is_light {
            paint_gaussian_drop_shadow(canvas, rect, radius, 12.0, 30.0, 0.18);
        } else {
            paint_gaussian_drop_shadow(canvas, rect, radius, 14.0, 34.0, 0.42);
        }
    }

    let clipped = canvas.push_clip_rounded_rect(rect, radius);
    paint_background_fill(canvas, rect, pal);
    paint_frosted_optics_inside_clip(canvas, rect, pal, is_bottom);
    if clipped {
        canvas.pop_layer();
    }

    let border_rect = rect.inset(0.5, 0.5);
    let border_r = (radius - 0.5).max(0.0);
    if pal.is_translucent {
        let stops = if pal.is_custom_light {
            vec![
                GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.85) },
                GradientStop { pos: 0.35, color: RgbaColor::new(255, 255, 255, 0.25) },
                GradientStop { pos: 0.70, color: RgbaColor::new(255, 255, 255, 0.40) },
                GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.80) },
            ]
        } else {
            vec![
                GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.38) },
                GradientStop { pos: 0.25, color: RgbaColor::new(255, 255, 255, 0.16) },
                GradientStop { pos: 0.70, color: RgbaColor::new(255, 255, 255, 0.08) },
                GradientStop { pos: 0.90, color: RgbaColor::new(255, 255, 255, 0.18) },
                GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.38) },
            ]
        };
        let rad = (135.0_f32 - 90.0).to_radians();
        let dx = rad.cos();
        let dy = rad.sin();
        let half_len = (rect.w * dx.abs() + rect.h * dy.abs()) * 0.5;
        let cx = rect.center_x();
        let cy = rect.center_y();
        canvas.stroke_linear_gradient_rounded_rect(
            border_rect,
            border_r,
            PointF::new(cx - dx * half_len, cy - dy * half_len),
            PointF::new(cx + dx * half_len, cy + dy * half_len),
            &stops,
            1.0,
        );
    } else {
        let solid_border = if pal.is_light {
            RgbaColor::new(0, 0, 0, 0.10)
        } else {
            RgbaColor::new(255, 255, 255, 0.08)
        };
        canvas.stroke_rounded_rect(border_rect, border_r, solid_border, 1.0);
    }
}

/// Paints an anchored bezel surface with concave meniscus ears using `notch_geometry`.
pub fn paint_anchored_notch_surface(
    canvas: &mut GfxCanvas<'_>,
    body_rect: RectF,
    ear_radius: f32,
    corner_radius: f32,
    position: NotchPosition,
    pal: &CalibratedGlassPalette,
) {
    let params = NotchPathParams {
        width: body_rect.w,
        height: body_rect.h,
        ear_radius,
        bottom_radius: corner_radius,
        is_island: false,
        position,
        dpr: 1.0,
    };
    let m = get_notch_surface_metrics(params);
    let ox = body_rect.x + m.offset_left;
    let oy = body_rect.y + m.offset_top;
    let full_rect = RectF::new(ox, oy, m.total_w, m.total_h);

    if let Some(fill_geo) = build_notch_fill_geometry(canvas.d2d_factory(), ox, oy, params) {
        canvas.push_clip_geometry(full_rect, &fill_geo);
        paint_background_fill(canvas, full_rect, pal);
        let is_bottom = position == NotchPosition::Bottom;
        paint_frosted_optics_inside_clip(canvas, full_rect, pal, is_bottom);
        canvas.pop_layer();
    }

    if let Some(outline_geo) = build_notch_outline_geometry(canvas.d2d_factory(), ox, oy, params) {
        let stroke = if pal.is_translucent {
            if pal.is_light {
                RgbaColor::new(255, 255, 255, 0.52)
            } else {
                RgbaColor::new(255, 255, 255, 0.20)
            }
        } else if pal.is_light {
            RgbaColor::new(0, 0, 0, 0.08)
        } else {
            RgbaColor::new(255, 255, 255, 0.08)
        };
        canvas.stroke_geometry(&outline_geo, stroke, 1.0);
    }
}
