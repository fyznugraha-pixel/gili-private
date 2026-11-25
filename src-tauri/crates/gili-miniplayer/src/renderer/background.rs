use crate::model::{MiniPlayerState, MiniPlayerTheme};
use gili_core::color::RgbaColor;
use gili_native_gfx::{GfxCanvas, GradientStop, PointF, RectF};

/// Paints the 5-layer MiniPlayerBackground clipped to the shell's rounded rect:
/// 1) Deep solid/liquid foundation, 2) optional blurred artwork, 3) ambient radial tint bloom,
/// 4) vertical readability dark gradient, 5) top 40px specular lustre + 1px optical glint.
pub fn paint_miniplayer_background(
    canvas: &mut GfxCanvas<'_>,
    inner: RectF,
    inner_radius: f32,
    state: &MiniPlayerState,
) {
    let clipped = canvas.push_clip_rounded_rect(inner, inner_radius);

    // 1. Base deep foundation
    let base_fill = match state.theme {
        MiniPlayerTheme::Solid => RgbaColor::rgb(5, 5, 8),
        MiniPlayerTheme::Liquid => RgbaColor::new(10, 10, 14, 0.72),
    };
    canvas.fill_rect(inner, base_fill);

    // 2. Dynamic blurred album artwork (oversized -inset-8 + scale 1.35, opacity 0.50)
    if let Some(ref backdrop) = state.blurred_backdrop {
        let overscan_w = (inner.w + 64.0) * 1.35;
        let overscan_h = (inner.h + 64.0) * 1.35;
        let dest = RectF::new(
            inner.center_x() - overscan_w * 0.5,
            inner.center_y() - overscan_h * 0.5,
            overscan_w,
            overscan_h,
        );
        canvas.draw_bitmap_bgra(dest, backdrop.width, backdrop.height, &backdrop.bgra_premul, 0.50);
    }

    // 3. Ambient dominant tint radial bloom:
    // CSS: radial-gradient(ellipse at 25% 15%, ${tint}55 0%, ${tint}22 45%, transparent 75%)
    if let Some(tint) = RgbaColor::from_hex(&state.tint_hex) {
        let grad_center = PointF::new(inner.x + inner.w * 0.25, inner.y + inner.h * 0.15);
        let rx = inner.w * 0.75 * std::f32::consts::SQRT_2;
        let ry = inner.h * 0.85 * std::f32::consts::SQRT_2;
        let stops = [
            GradientStop { pos: 0.0, color: tint.with_alpha(0x55 as f32 / 255.0) },
            GradientStop { pos: 0.45, color: tint.with_alpha(0x22 as f32 / 255.0) },
            GradientStop { pos: 0.75, color: tint.with_alpha(0.0) },
            GradientStop { pos: 1.0, color: tint.with_alpha(0.0) },
        ];
        canvas.fill_radial_gradient_rect(inner, grad_center, rx, ry, &stops);
    }

    // 4. Balanced soft readability gradient (from-black/10 via-black/25 to-black/55)
    let read_stops = [
        GradientStop { pos: 0.0, color: RgbaColor::new(0, 0, 0, 0.10) },
        GradientStop { pos: 0.5, color: RgbaColor::new(0, 0, 0, 0.25) },
        GradientStop { pos: 1.0, color: RgbaColor::new(0, 0, 0, 0.55) },
    ];
    canvas.fill_linear_gradient_rect(
        inner,
        PointF::new(inner.x, inner.y),
        PointF::new(inner.x, inner.bottom()),
        &read_stops,
    );

    // 5a. Top 40px Glass Specular Lustre (from-white/[0.08] via-white/[0.02] to-transparent)
    let lustre_rect = RectF::new(inner.x, inner.y, inner.w, 40.0_f32.min(inner.h));
    let lustre_stops = [
        GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.08) },
        GradientStop { pos: 0.5, color: RgbaColor::new(255, 255, 255, 0.02) },
        GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.0) },
    ];
    canvas.fill_linear_gradient_rect(
        lustre_rect,
        PointF::new(lustre_rect.x, lustre_rect.y),
        PointF::new(lustre_rect.x, lustre_rect.bottom()),
        &lustre_stops,
    );

    // 5b. Top 1px Optical Glint (from-transparent via-white/25 to-transparent)
    let glint_rect = RectF::new(inner.x, inner.y, inner.w, 1.0);
    let glint_stops = [
        GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.0) },
        GradientStop { pos: 0.5, color: RgbaColor::new(255, 255, 255, 0.25) },
        GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.0) },
    ];
    canvas.fill_linear_gradient_rect(
        glint_rect,
        PointF::new(glint_rect.x, glint_rect.y),
        PointF::new(glint_rect.right(), glint_rect.y),
        &glint_stops,
    );

    if clipped {
        canvas.pop_layer();
    }
}
