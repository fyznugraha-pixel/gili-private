use crate::model::{NotchShape, NotchSurfaceConfig, NotchThemeMode};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::{GfxCanvas, GradientStop};
use gili_native_gfx::frosted_glass::{frosted_grain_tile, perceived_luminance};
use gili_native_gfx::geometry::{PointF, RectF};
use gili_native_gfx::notch_geometry::{
    build_notch_fill_geometry, build_notch_outline_geometry, get_notch_surface_metrics,
    NotchPathParams, NotchPosition,
};

#[derive(Debug, Clone, Copy)]
pub struct NotchRadii {
    pub ear_radius: f32,
    pub corner_radius: f32,
}

pub fn is_bottom_position(pos: NotchPosition) -> bool {
    matches!(pos, NotchPosition::Bottom | NotchPosition::BottomLeft | NotchPosition::BottomRight)
}

pub fn is_side_center_position(pos: NotchPosition) -> bool {
    matches!(pos, NotchPosition::Left | NotchPosition::Right)
}

/// Exact port of `NotchSurface.tsx` radius & ear formulas (lines 216-245).
pub fn compute_notch_radii(
    body_w: f32,
    body_h: f32,
    cfg: &NotchSurfaceConfig,
    is_expanded: bool,
) -> NotchRadii {
    let is_side = is_side_center_position(cfg.position);
    let thickness = if is_side { body_w.min(body_h) } else { body_h };

    if cfg.shape == NotchShape::Island {
        let r = if thickness <= 10.0 {
            4.0
        } else if is_expanded || (if is_side { body_w > 95.0 } else { body_h > 70.0 }) {
            if body_h >= 200.0 { 32.0 } else { 28.0 }
        } else {
            let half = (body_w.min(body_h) * 0.5).round();
            if is_side { half.min(18.0) } else { half }
        };
        return NotchRadii { ear_radius: 0.0, corner_radius: r };
    }

    let progress = if is_expanded {
        1.0
    } else {
        ((thickness - 32.0) / (120.0 - 32.0)).clamp(0.0, 1.0)
    };
    let ear_radius = if cfg.with_ears {
        if thickness <= 10.0 { 0.0 } else { (14.0 + progress * 10.0).round() }
    } else {
        0.0
    };
    let corner_radius = if cfg.with_ears {
        (12.0 + progress * 12.0).round()
    } else if is_expanded {
        if body_h >= 200.0 { 32.0 } else { 24.0 }
    } else if thickness <= 36.0 {
        12.0
    } else if thickness <= 60.0 {
        16.0
    } else {
        20.0
    };

    NotchRadii { ear_radius, corner_radius }
}

fn glass_stops(cfg: &NotchSurfaceConfig, is_expanded: bool) -> ([f32; 3], [f32; 3]) {
    let op = cfg.opacity.clamp(0.15, 1.0);
    let boost = if is_expanded { 0.04 } else { 0.0 };
    let dark = [
        (op * 0.56 + boost).clamp(0.18, 0.88),
        (op * 0.62 + boost).clamp(0.22, 0.90),
        (op * 0.68 + boost).clamp(0.26, 0.92),
    ];
    let light = [
        (op * 0.54 + boost).clamp(0.18, 0.88),
        (op * 0.48 + boost).clamp(0.16, 0.86),
        (op * 0.52 + boost).clamp(0.18, 0.88),
    ];
    (dark, light)
}

fn paint_base_fill(canvas: &mut GfxCanvas<'_>, rect: RectF, cfg: &NotchSurfaceConfig, is_expanded: bool) {
    if cfg.drag_over {
        let stops = [
            GradientStop { pos: 0.0, color: RgbaColor::new(8, 51, 68, 0.96) },
            GradientStop { pos: 0.5, color: RgbaColor::new(12, 74, 110, 0.94) },
            GradientStop { pos: 1.0, color: RgbaColor::new(8, 51, 68, 0.96) },
        ];
        canvas.fill_linear_gradient_rect(rect, PointF::new(rect.x, rect.y), PointF::new(rect.right(), rect.y), &stops);
        return;
    }

    let is_translucent = matches!(cfg.theme_mode, NotchThemeMode::Glass | NotchThemeMode::Clear);
    if let Some(c) = cfg.custom_color {
        let fill = if is_translucent { c.with_alpha(cfg.opacity.clamp(0.15, 1.0)) } else { c };
        canvas.fill_rect(rect, fill);
        return;
    }

    if !is_translucent {
        let solid = if cfg.is_light {
            RgbaColor::new(246, 246, 250, 0.96)
        } else {
            RgbaColor::BLACK
        };
        canvas.fill_rect(rect, solid);
        return;
    }

    let (dark, light) = glass_stops(cfg, is_expanded);
    if cfg.is_light {
        let bot_rgb = if cfg.theme_mode == NotchThemeMode::Clear { (240, 240, 246) } else { (235, 235, 242) };
        let stops = [
            GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, light[0]) },
            GradientStop { pos: 0.45, color: RgbaColor::new(246, 246, 250, light[1]) },
            GradientStop { pos: 1.0, color: RgbaColor::new(bot_rgb.0, bot_rgb.1, bot_rgb.2, light[2]) },
        ];
        canvas.fill_linear_gradient_rect(rect, PointF::new(rect.x, rect.y), PointF::new(rect.x, rect.bottom()), &stops);
    } else {
        let stops = [
            GradientStop { pos: 0.0, color: RgbaColor::new(24, 24, 34, dark[0]) },
            GradientStop { pos: 0.45, color: RgbaColor::new(16, 16, 24, dark[1]) },
            GradientStop { pos: 1.0, color: RgbaColor::new(10, 10, 15, dark[2]) },
        ];
        canvas.fill_linear_gradient_rect(rect, PointF::new(rect.x, rect.y), PointF::new(rect.x, rect.bottom()), &stops);
    }
}

fn paint_rim_glint(canvas: &mut GfxCanvas<'_>, rect: RectF, is_bottom: bool, opacity: f32) {
    if opacity <= 0.005 {
        return;
    }
    let rim_y = if is_bottom { rect.bottom() - 1.0 } else { rect.y };
    let rim_rect = RectF::new(rect.x, rim_y, rect.w, 1.0);
    let stops = [
        GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.0) },
        GradientStop { pos: 0.25, color: RgbaColor::new(255, 255, 255, 0.20 * opacity) },
        GradientStop { pos: 0.50, color: RgbaColor::new(255, 255, 255, 0.40 * opacity) },
        GradientStop { pos: 0.75, color: RgbaColor::new(255, 255, 255, 0.20 * opacity) },
        GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.0) },
    ];
    canvas.fill_linear_gradient_rect(rim_rect, PointF::new(rim_rect.x, rim_rect.y), PointF::new(rim_rect.right(), rim_rect.y), &stops);
}

fn paint_surface_overlays(canvas: &mut GfxCanvas<'_>, rect: RectF, cfg: &NotchSurfaceConfig) {
    let is_translucent = matches!(cfg.theme_mode, NotchThemeMode::Glass | NotchThemeMode::Clear);
    let is_bottom = is_bottom_position(cfg.position);

    if is_translucent {
        let blur = cfg.blur.clamp(0.0, 100.0);
        let blur_ratio = blur / 100.0;
        if blur > 0.0 {
            let diff_stops = if cfg.is_light {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::new(240, 240, 248, blur_ratio * 0.14) },
                    GradientStop { pos: 1.0, color: RgbaColor::new(224, 224, 236, blur_ratio * 0.18) },
                ]
            } else {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::new(18, 18, 24, blur_ratio * 0.16) },
                    GradientStop { pos: 1.0, color: RgbaColor::new(10, 10, 16, blur_ratio * 0.22) },
                ]
            };
            canvas.fill_linear_gradient_rect(rect, PointF::new(rect.x, rect.y), PointF::new(rect.x, rect.bottom()), &diff_stops);
            canvas.push_translate(rect.x, rect.y);
            canvas.fill_tiled_bitmap_bgra(
                RectF::new(0.0, 0.0, rect.w, rect.h),
                64,
                64,
                frosted_grain_tile(),
                (blur_ratio * 1.15).min(1.0),
            );
            canvas.pop_transform();
        }

        // Apple Glass Top Lustre (NotchSurface.tsx: cx=50%, cy=0%, r=85%)
        let spec_stops = [
            GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.14) },
            GradientStop { pos: 0.35, color: RgbaColor::new(255, 255, 255, 0.03) },
            GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.0) },
        ];
        canvas.fill_radial_gradient_rect(
            rect,
            PointF::new(rect.center_x(), rect.y),
            rect.w * 0.85,
            rect.h * 0.85,
            &spec_stops,
        );

        paint_rim_glint(canvas, rect, is_bottom, if cfg.is_light { 0.35 } else { 0.50 });

        let refl_op = if cfg.theme_mode == NotchThemeMode::Clear {
            if cfg.is_light { 0.25 } else { 0.35 }
        } else if cfg.is_light {
            0.55
        } else {
            0.75
        };
        let refl_cy = if is_bottom { rect.y + rect.h * 0.08 } else { rect.y + rect.h * 0.92 };
        let refl_stops = [
            GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.14 * refl_op) },
            GradientStop { pos: 0.50, color: RgbaColor::new(255, 255, 255, 0.03 * refl_op) },
            GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.0) },
        ];
        canvas.fill_radial_gradient_rect(
            rect,
            PointF::new(rect.x + rect.w * 0.96, refl_cy),
            rect.w * 0.32,
            rect.h * 0.32,
            &refl_stops,
        );
    } else if cfg.shape == NotchShape::Island {
        paint_rim_glint(canvas, rect, is_bottom, if cfg.is_light { 0.25 } else { 0.40 });
    }
}

fn glass_bevel_stops(is_custom_light: bool, is_clear: bool) -> Vec<GradientStop> {
    if is_custom_light {
        vec![
            GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.85) },
            GradientStop { pos: 0.35, color: RgbaColor::new(255, 255, 255, 0.25) },
            GradientStop { pos: 0.70, color: RgbaColor::new(255, 255, 255, 0.40) },
            GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.80) },
        ]
    } else if is_clear {
        vec![
            GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.38) },
            GradientStop { pos: 0.25, color: RgbaColor::new(255, 255, 255, 0.16) },
            GradientStop { pos: 0.60, color: RgbaColor::new(255, 255, 255, 0.08) },
            GradientStop { pos: 0.85, color: RgbaColor::new(255, 255, 255, 0.20) },
            GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.38) },
        ]
    } else {
        vec![
            GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.38) },
            GradientStop { pos: 0.25, color: RgbaColor::new(255, 255, 255, 0.16) },
            GradientStop { pos: 0.70, color: RgbaColor::new(255, 255, 255, 0.08) },
            GradientStop { pos: 0.90, color: RgbaColor::new(255, 255, 255, 0.18) },
            GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.38) },
        ]
    }
}

/// Paints the unified Notch or Floating Island surface matching `NotchSurface.tsx` 1:1.
pub fn paint_notch_surface(
    canvas: &mut GfxCanvas<'_>,
    body_rect: RectF,
    cfg: &NotchSurfaceConfig,
    is_expanded: bool,
) -> NotchRadii {
    let radii = compute_notch_radii(body_rect.w, body_rect.h, cfg, is_expanded);
    let is_translucent = matches!(cfg.theme_mode, NotchThemeMode::Glass | NotchThemeMode::Clear);
    let is_custom_light = cfg
        .custom_color
        .map(|c| perceived_luminance(c) >= 0.55)
        .unwrap_or(cfg.is_light);

    if cfg.shape == NotchShape::Island {
        let clipped = canvas.push_clip_rounded_rect(body_rect, radii.corner_radius);
        paint_base_fill(canvas, body_rect, cfg, is_expanded);
        paint_surface_overlays(canvas, body_rect, cfg);
        if clipped {
            canvas.pop_layer();
        }

        // SVG stroke is centered on the path boundary (0..w, 0..h) with 1px strokeWidth
        if cfg.drag_over {
            canvas.stroke_rounded_rect(body_rect, radii.corner_radius, RgbaColor::new(34, 211, 238, 0.75), 1.0);
        } else if is_translucent {
            let stops = glass_bevel_stops(is_custom_light, cfg.theme_mode == NotchThemeMode::Clear);
            canvas.stroke_linear_gradient_rounded_rect(
                body_rect,
                radii.corner_radius,
                PointF::new(body_rect.x, body_rect.y),
                PointF::new(body_rect.right(), body_rect.bottom()),
                &stops,
                1.0,
            );
        } else {
            let stroke = if is_custom_light {
                RgbaColor::new(0, 0, 0, 0.12)
            } else {
                RgbaColor::new(255, 255, 255, 0.08)
            };
            canvas.stroke_rounded_rect(body_rect, radii.corner_radius, stroke, 1.0);
        }
        return radii;
    }

    let params = NotchPathParams {
        width: body_rect.w,
        height: body_rect.h,
        ear_radius: radii.ear_radius,
        bottom_radius: radii.corner_radius,
        is_island: false,
        position: cfg.position,
        dpr: 1.0,
    };
    let m = get_notch_surface_metrics(params);
    let ox = body_rect.x + m.offset_left;
    let oy = body_rect.y + m.offset_top;
    let full_rect = RectF::new(ox, oy, m.total_w, m.total_h);

    if let Some(fill_geo) = build_notch_fill_geometry(canvas.d2d_factory(), ox, oy, params) {
        canvas.push_clip_geometry(full_rect, &fill_geo);
        paint_base_fill(canvas, full_rect, cfg, is_expanded);
        paint_surface_overlays(canvas, full_rect, cfg);
        canvas.pop_layer();
    }

    // Solid Notch (m=0) hides outer stroke (NotchSurface.tsx line 364); translucent/drag_over renders stroke
    if is_translucent || cfg.drag_over {
        if let Some(outline_geo) = build_notch_outline_geometry(canvas.d2d_factory(), ox, oy, params) {
            if cfg.drag_over {
                canvas.stroke_geometry(&outline_geo, RgbaColor::new(34, 211, 238, 0.75), 1.0);
            } else {
                let stops = glass_bevel_stops(is_custom_light, cfg.theme_mode == NotchThemeMode::Clear);
                canvas.stroke_geometry_linear_gradient(
                    &outline_geo,
                    PointF::new(full_rect.x, full_rect.y),
                    PointF::new(full_rect.right(), full_rect.bottom()),
                    &stops,
                    1.0,
                );
            }
        }
    }

    radii
}
