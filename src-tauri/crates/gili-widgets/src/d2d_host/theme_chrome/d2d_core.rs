use super::{d2d_artistic, d2d_classic, d2d_digital, INK_COMIC, INK_DARK, INK_SKETCH};
use crate::config::{RgbaColor, WidgetVisualStyle};
use crate::d2d_host::device::gpu::D2DDeviceResources;
use crate::layout::{
    build_chamfered_points, build_pixel_notched_points, build_superellipse_points, RectF,
};
use windows::Foundation::Numerics::Matrix3x2;
use windows::Win32::Graphics::Direct2D::Common::{
    D2D1_COLOR_F, D2D1_FIGURE_BEGIN_FILLED, D2D1_FIGURE_END_CLOSED, D2D_POINT_2F, D2D_RECT_F,
};
use windows::Win32::Graphics::Direct2D::{
    ID2D1Geometry, ID2D1PathGeometry, ID2D1SolidColorBrush, ID2D1StrokeStyle,
    D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1_COMBINE_MODE_EXCLUDE, D2D1_LAYER_OPTIONS1_NONE,
    D2D1_LAYER_PARAMETERS1, D2D1_ROUNDED_RECT,
};

pub(super) const ORIGAMI_FOLD_DP: f32 = 15.5;

pub(super) fn d2d_color(c: RgbaColor) -> D2D1_COLOR_F {
    D2D1_COLOR_F {
        r: c.r as f32 / 255.0,
        g: c.g as f32 / 255.0,
        b: c.b as f32 / 255.0,
        a: c.a.clamp(0.0, 1.0),
    }
}

pub(super) fn d2d_rect(r: RectF) -> D2D_RECT_F {
    D2D_RECT_F {
        left: r.x,
        top: r.y,
        right: r.x + r.w,
        bottom: r.y + r.h,
    }
}

pub(super) fn shade(c: RgbaColor, delta: i16, alpha: f32) -> RgbaColor {
    let shift = |ch: u8| -> u8 { (ch as i16 + delta).clamp(0, 255) as u8 };
    RgbaColor::new(shift(c.r), shift(c.g), shift(c.b), alpha.clamp(0.0, 1.0))
}

pub(super) fn build_polygon_geometry(
    res: &D2DDeviceResources,
    pts: &[(f32, f32)],
) -> Option<ID2D1PathGeometry> {
    if pts.len() < 3 {
        return None;
    }
    unsafe {
        let geom = res.d2d_factory.CreatePathGeometry().ok()?;
        let sink = geom.Open().ok()?;
        sink.BeginFigure(
            D2D_POINT_2F {
                x: pts[0].0,
                y: pts[0].1,
            },
            D2D1_FIGURE_BEGIN_FILLED,
        );
        for &(x, y) in &pts[1..] {
            sink.AddLine(D2D_POINT_2F { x, y });
        }
        sink.EndFigure(D2D1_FIGURE_END_CLOSED);
        sink.Close().ok()?;
        Some(geom.into())
    }
}

/// Fills an offset card shadow, excluding the card interior whenever the card fill is translucent
/// so offset drop-shadows never bleed behind Glass or SubtleTint surfaces.
pub(super) fn fill_shadow_outside_card(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    shadow_geom: &ID2D1Geometry,
    card_geom: Option<&ID2D1Geometry>,
    color: RgbaColor,
    card_is_translucent: bool,
) {
    let ctx = &res.d2d_context;
    if card_is_translucent {
        if let Some(cutout) = card_geom {
            unsafe {
                if let Ok(combined) = res.d2d_factory.CreatePathGeometry() {
                    if let Ok(sink) = combined.Open() {
                        if shadow_geom
                            .CombineWithGeometry(cutout, D2D1_COMBINE_MODE_EXCLUDE, None, 0.25, &sink)
                            .is_ok()
                            && sink.Close().is_ok()
                        {
                            brush.SetColor(&d2d_color(color));
                            ctx.FillGeometry(&combined, brush, None);
                            return;
                        }
                    }
                }
            }
        }
    }
    unsafe {
        brush.SetColor(&d2d_color(color));
        ctx.FillGeometry(shadow_geom, brush, None);
    }
}

pub(super) fn fill_rounded_rect_shadow_outside_card(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    shadow_rr: &D2D1_ROUNDED_RECT,
    card_rr: &D2D1_ROUNDED_RECT,
    color: RgbaColor,
    card_is_translucent: bool,
) {
    if !card_is_translucent {
        unsafe {
            brush.SetColor(&d2d_color(color));
            res.d2d_context.FillRoundedRectangle(shadow_rr, brush);
        }
        return;
    }
    unsafe {
        if let (Ok(sgeom), Ok(cgeom)) = (
            res.d2d_factory.CreateRoundedRectangleGeometry(shadow_rr),
            res.d2d_factory.CreateRoundedRectangleGeometry(card_rr),
        ) {
            let s_base: ID2D1Geometry = sgeom.into();
            let c_base: ID2D1Geometry = cgeom.into();
            fill_shadow_outside_card(res, brush, &s_base, Some(&c_base), color, true);
        }
    }
}

pub(super) fn fill_rect_shadow_outside_card(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    shadow_rect: &D2D_RECT_F,
    card_rect: &D2D_RECT_F,
    color: RgbaColor,
    card_is_translucent: bool,
) {
    if !card_is_translucent {
        unsafe {
            brush.SetColor(&d2d_color(color));
            res.d2d_context.FillRectangle(shadow_rect, brush);
        }
        return;
    }
    unsafe {
        if let (Ok(sgeom), Ok(cgeom)) = (
            res.d2d_factory.CreateRectangleGeometry(shadow_rect),
            res.d2d_factory.CreateRectangleGeometry(card_rect),
        ) {
            let s_base: ID2D1Geometry = sgeom.into();
            let c_base: ID2D1Geometry = cgeom.into();
            fill_shadow_outside_card(res, brush, &s_base, Some(&c_base), color, true);
        }
    }
}

pub(super) fn with_clipped_geometry<F>(
    res: &D2DDeviceResources,
    bounds: RectF,
    geom: ID2D1PathGeometry,
    draw_fn: F,
) where
    F: FnOnce(),
{
    unsafe {
        let mut layer_params = D2D1_LAYER_PARAMETERS1 {
            contentBounds: d2d_rect(bounds),
            geometricMask: std::mem::ManuallyDrop::new(Some(geom.into())),
            maskAntialiasMode: D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
            maskTransform: Matrix3x2::identity(),
            opacity: 1.0,
            opacityBrush: std::mem::ManuallyDrop::new(None),
            layerOptions: D2D1_LAYER_OPTIONS1_NONE,
        };
        res.d2d_context.PushLayer(&layer_params, None);
        draw_fn();
        res.d2d_context.PopLayer();
        std::mem::ManuallyDrop::drop(&mut layer_params.geometricMask);
        std::mem::ManuallyDrop::drop(&mut layer_params.opacityBrush);
    }
}

pub(super) fn draw_line(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    x1: f32,
    y1: f32,
    x2: f32,
    y2: f32,
    width: f32,
    stroke_style: Option<&ID2D1StrokeStyle>,
) {
    unsafe {
        res.d2d_context.DrawLine(
            D2D_POINT_2F { x: x1, y: y1 },
            D2D_POINT_2F { x: x2, y: y2 },
            brush,
            width,
            stroke_style,
        );
    }
}

pub(super) fn draw_tech_corner_brackets(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    frame: RectF,
    accent: RgbaColor,
) {
    let arm = 13.0f32.min(frame.w * 0.16).min(frame.h * 0.16);
    let pad = 2.0f32;
    let x0 = frame.x - pad;
    let y0 = frame.y - pad;
    let x1 = frame.x + frame.w + pad;
    let y1 = frame.y + frame.h + pad;
    unsafe {
        brush.SetColor(&d2d_color(accent.with_alpha(0.95)));
    }
    draw_line(res, brush, x0, y0 + arm, x0, y0, 2.2, None);
    draw_line(res, brush, x0, y0, x0 + arm, y0, 2.2, None);
    draw_line(res, brush, x1 - arm, y0, x1, y0, 2.2, None);
    draw_line(res, brush, x1, y0, x1, y0 + arm, 2.2, None);
    draw_line(res, brush, x0, y1 - arm, x0, y1, 2.2, None);
    draw_line(res, brush, x0, y1, x0 + arm, y1, 2.2, None);
    draw_line(res, brush, x1 - arm, y1, x1, y1, 2.2, None);
    draw_line(res, brush, x1, y1 - arm, x1, y1, 2.2, None);
}

pub(super) fn build_origami_points(rect: RectF, fold: f32) -> Vec<(f32, f32)> {
    let f = fold.min(rect.w * 0.22).min(rect.h * 0.22).max(6.0);
    vec![
        (rect.x, rect.y),
        (rect.x + rect.w - f, rect.y),
        (rect.x + rect.w, rect.y + f),
        (rect.x + rect.w, rect.y + rect.h),
        (rect.x, rect.y + rect.h),
    ]
}

/// Renders theme-specific card geometry, surface texture, border, and shadow for non-Modern styles.
pub fn draw_themed_card_chrome(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    round_stroke: &ID2D1StrokeStyle,
    style: WidgetVisualStyle,
    frame: RectF,
    fill: RgbaColor,
    accent: RgbaColor,
) {
    match style {
        WidgetVisualStyle::Modern => {}
        WidgetVisualStyle::Cartoon
        | WidgetVisualStyle::Comic
        | WidgetVisualStyle::Tech
        | WidgetVisualStyle::Retro
        | WidgetVisualStyle::Paper
        | WidgetVisualStyle::Pixel => {
            d2d_classic::draw_classic_card_chrome(res, brush, round_stroke, style, frame, fill, accent);
        }
        WidgetVisualStyle::Sketch
        | WidgetVisualStyle::Chalkboard
        | WidgetVisualStyle::Newspaper
        | WidgetVisualStyle::Origami
        | WidgetVisualStyle::StainedGlass
        | WidgetVisualStyle::Woodcraft => {
            d2d_artistic::draw_artistic_card_chrome(res, brush, round_stroke, style, frame, fill, accent);
        }
        WidgetVisualStyle::Crt
        | WidgetVisualStyle::Blueprint
        | WidgetVisualStyle::Clay
        | WidgetVisualStyle::Synthwave
        | WidgetVisualStyle::Cassette => {
            d2d_digital::draw_digital_card_chrome(res, brush, round_stroke, style, frame, fill, accent);
        }
    }
}

/// Builds a Direct2D clip geometry for `ImageRef` (`photo_frame` and album thumbnails) matching the active theme.
pub fn build_themed_image_clip_geometry(
    res: &D2DDeviceResources,
    rect: RectF,
    default_radius: f32,
    style: WidgetVisualStyle,
) -> Option<ID2D1PathGeometry> {
    let is_full_photo = rect.w >= 110.0 && rect.h >= 110.0;
    let pts = match style {
        WidgetVisualStyle::Modern => build_superellipse_points(rect, default_radius, 0.5),
        WidgetVisualStyle::Cartoon => {
            let r = if is_full_photo { 22.0 } else { default_radius.min(12.0) };
            build_superellipse_points(rect, r, 0.55)
        }
        WidgetVisualStyle::Comic => {
            let r = if is_full_photo { 6.0 } else { default_radius.min(4.0) };
            build_superellipse_points(rect, r, 0.0)
        }
        WidgetVisualStyle::Tech => {
            let bevel = if is_full_photo { 12.0 } else { 5.0 };
            build_chamfered_points(rect, bevel)
        }
        WidgetVisualStyle::Retro
        | WidgetVisualStyle::Blueprint
        | WidgetVisualStyle::Newspaper => build_superellipse_points(rect, 0.0, 0.0),
        WidgetVisualStyle::Paper | WidgetVisualStyle::Woodcraft | WidgetVisualStyle::Cassette => {
            let r = if is_full_photo { 10.0 } else { default_radius.min(5.0) };
            build_superellipse_points(rect, r, 0.2)
        }
        WidgetVisualStyle::Pixel => {
            let px = if is_full_photo { 5.0 } else { 2.0 };
            build_pixel_notched_points(rect, px)
        }
        WidgetVisualStyle::Sketch => {
            let r = if is_full_photo { 8.0 } else { default_radius.min(5.0) };
            build_superellipse_points(rect, r, 0.15)
        }
        WidgetVisualStyle::Crt => {
            let r = if is_full_photo { 18.0 } else { default_radius.min(8.0) };
            build_superellipse_points(rect, r, 0.55)
        }
        WidgetVisualStyle::Chalkboard => {
            let r = if is_full_photo { 8.0 } else { default_radius.min(4.0) };
            build_superellipse_points(rect, r, 0.2)
        }
        WidgetVisualStyle::Clay => {
            let r = if is_full_photo { 24.0 } else { default_radius.min(12.0) };
            build_superellipse_points(rect, r, 0.6)
        }
        WidgetVisualStyle::Synthwave => {
            let r = if is_full_photo { 10.0 } else { default_radius.min(4.0) };
            build_superellipse_points(rect, r, 0.2)
        }
        WidgetVisualStyle::Origami => {
            let fold = if is_full_photo { ORIGAMI_FOLD_DP } else { 7.0 };
            build_origami_points(rect, fold)
        }
        WidgetVisualStyle::StainedGlass => {
            let bevel = if is_full_photo { 8.0 } else { 3.0 };
            build_chamfered_points(rect, bevel)
        }
    };
    build_polygon_geometry(res, &pts)
}

/// Renders behind-photo shadows/halos for `photo_frame` across visual themes.
pub fn draw_themed_photo_backdrop(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    style: WidgetVisualStyle,
    frame: RectF,
) {
    let ctx = &res.d2d_context;
    match style {
        WidgetVisualStyle::Cartoon => {
            let shadow = RectF::new(frame.x + 5.5, frame.y + 5.5, frame.w, frame.h);
            if let Some(geom) =
                build_polygon_geometry(res, &build_superellipse_points(shadow, 22.0, 0.55))
            {
                unsafe {
                    brush.SetColor(&d2d_color(RgbaColor::new(0x06, 0x07, 0x0A, 1.0)));
                    ctx.FillGeometry(&geom, brush, None);
                }
            }
        }
        WidgetVisualStyle::Comic => {
            let rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(RectF::new(frame.x + 6.0, frame.y + 6.0, frame.w, frame.h)),
                radiusX: 6.0,
                radiusY: 6.0,
            };
            unsafe {
                brush.SetColor(&d2d_color(RgbaColor::new(0x06, 0x07, 0x0A, 1.0)));
                ctx.FillRoundedRectangle(&rr, brush);
            }
        }
        WidgetVisualStyle::Paper | WidgetVisualStyle::Woodcraft => {
            let rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(RectF::new(frame.x + 2.5, frame.y + 3.5, frame.w, frame.h)),
                radiusX: 10.0,
                radiusY: 10.0,
            };
            unsafe {
                brush.SetColor(&d2d_color(RgbaColor::new(0x18, 0x12, 0x0C, 0.26)));
                ctx.FillRoundedRectangle(&rr, brush);
            }
        }
        WidgetVisualStyle::Pixel => {
            let shadow = RectF::new(frame.x + 5.0, frame.y + 5.0, frame.w, frame.h);
            if let Some(geom) =
                build_polygon_geometry(res, &build_pixel_notched_points(shadow, 5.0))
            {
                unsafe {
                    brush.SetColor(&d2d_color(RgbaColor::new(0x05, 0x06, 0x0B, 1.0)));
                    ctx.FillGeometry(&geom, brush, None);
                }
            }
        }
        WidgetVisualStyle::Sketch => {
            d2d_artistic::draw_sketch_crosshatch_shadow(res, brush, frame);
        }
        WidgetVisualStyle::Newspaper => {
            let r = d2d_rect(RectF::new(frame.x + 4.0, frame.y + 4.0, frame.w, frame.h));
            unsafe {
                brush.SetColor(&d2d_color(RgbaColor::new(0x14, 0x14, 0x14, 0.72)));
                ctx.FillRectangle(&r, brush);
            }
        }
        WidgetVisualStyle::Clay => {
            d2d_digital::draw_clay_dual_shadows(res, brush, frame, 24.0, false);
        }
        WidgetVisualStyle::Origami => {
            let shadow = RectF::new(frame.x + 3.5, frame.y + 4.5, frame.w, frame.h);
            if let Some(geom) =
                build_polygon_geometry(res, &build_origami_points(shadow, ORIGAMI_FOLD_DP))
            {
                unsafe {
                    brush.SetColor(&d2d_color(RgbaColor::new(0x0F, 0x17, 0x2A, 0.22)));
                    ctx.FillGeometry(&geom, brush, None);
                }
            }
        }
        _ => {}
    }
}

/// Renders matching theme borders/ornaments over `photo_frame` widgets.
pub fn draw_themed_photo_frame(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    round_stroke: &ID2D1StrokeStyle,
    style: WidgetVisualStyle,
    frame: RectF,
    accent: RgbaColor,
) {
    let ctx = &res.d2d_context;
    match style {
        WidgetVisualStyle::Modern => {}
        WidgetVisualStyle::Cartoon => {
            if let Some(geom) =
                build_polygon_geometry(res, &build_superellipse_points(frame, 22.0, 0.55))
            {
                unsafe {
                    brush.SetColor(&d2d_color(INK_DARK));
                    ctx.DrawGeometry(&geom, brush, 3.0, Some(round_stroke));
                }
            }
        }
        WidgetVisualStyle::Comic => {
            let rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame),
                radiusX: 6.0,
                radiusY: 6.0,
            };
            unsafe {
                brush.SetColor(&d2d_color(INK_COMIC));
                ctx.DrawRoundedRectangle(&rr, brush, 3.0, None);
            }
        }
        WidgetVisualStyle::Tech => {
            if let Some(geom) = build_polygon_geometry(res, &build_chamfered_points(frame, 12.0)) {
                unsafe {
                    brush.SetColor(&d2d_color(accent.with_alpha(0.45)));
                    ctx.DrawGeometry(&geom, brush, 1.2, None);
                }
            }
            draw_tech_corner_brackets(res, brush, frame, accent);
        }
        WidgetVisualStyle::Retro => {
            let (x0, y0, x1, y1) = (frame.x, frame.y, frame.x + frame.w, frame.y + frame.h);
            unsafe { brush.SetColor(&d2d_color(RgbaColor::new(0xFF, 0xFF, 0xFF, 1.0))); }
            draw_line(res, brush, x0, y0 + 1.0, x1, y0 + 1.0, 2.0, None);
            draw_line(res, brush, x0 + 1.0, y0, x0 + 1.0, y1, 2.0, None);
            unsafe { brush.SetColor(&d2d_color(RgbaColor::new(0x28, 0x28, 0x28, 1.0))); }
            draw_line(res, brush, x0, y1 - 1.0, x1, y1 - 1.0, 2.0, None);
            draw_line(res, brush, x1 - 1.0, y0, x1 - 1.0, y1, 2.0, None);
        }
        WidgetVisualStyle::Paper => {
            let rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame),
                radiusX: 10.0,
                radiusY: 10.0,
            };
            unsafe {
                brush.SetColor(&d2d_color(RgbaColor::new(0xFA, 0xF6, 0xEE, 0.92)));
                ctx.DrawRoundedRectangle(&rr, brush, 3.0, None);
            }
        }
        WidgetVisualStyle::Pixel => {
            if let Some(geom) =
                build_polygon_geometry(res, &build_pixel_notched_points(frame, 5.0))
            {
                unsafe {
                    brush.SetColor(&d2d_color(accent.with_alpha(0.92)));
                    ctx.DrawGeometry(&geom, brush, 3.0, None);
                }
            }
        }
        WidgetVisualStyle::Sketch => {
            d2d_artistic::draw_sketch_double_border(res, brush, round_stroke, frame, INK_SKETCH);
        }
        WidgetVisualStyle::Crt => {
            let rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame),
                radiusX: 18.0,
                radiusY: 18.0,
            };
            unsafe {
                brush.SetColor(&d2d_color(RgbaColor::new(0x1C, 0x24, 0x20, 0.96)));
                ctx.DrawRoundedRectangle(&rr, brush, 4.5, None);
                brush.SetColor(&d2d_color(accent.with_alpha(0.65)));
                ctx.DrawRoundedRectangle(&rr, brush, 1.2, None);
            }
        }
        WidgetVisualStyle::Blueprint => {
            unsafe {
                brush.SetColor(&d2d_color(RgbaColor::new(0xE2, 0xF0, 0xFF, 0.85)));
                ctx.DrawRectangle(&d2d_rect(frame), brush, 1.6, None);
            }
            d2d_digital::draw_blueprint_crosshairs(res, brush, frame, accent);
        }
        WidgetVisualStyle::Chalkboard => {
            d2d_artistic::draw_chalkboard_wood_border(res, brush, frame);
        }
        WidgetVisualStyle::Newspaper => {
            unsafe {
                brush.SetColor(&d2d_color(RgbaColor::new(0x14, 0x14, 0x14, 0.95)));
                ctx.DrawRectangle(&d2d_rect(frame), brush, 2.2, None);
            }
        }
        WidgetVisualStyle::Clay => {
            let rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame),
                radiusX: 24.0,
                radiusY: 24.0,
            };
            unsafe {
                brush.SetColor(&d2d_color(RgbaColor::new(255, 255, 255, 0.55)));
                ctx.DrawRoundedRectangle(&rr, brush, 2.0, None);
            }
        }
        WidgetVisualStyle::Synthwave => {
            d2d_digital::draw_synthwave_neon_border(res, brush, frame, accent);
        }
        WidgetVisualStyle::Origami => {
            d2d_artistic::draw_origami_corner_flap(res, brush, frame, RgbaColor::new(0xF8, 0xF9, 0xFC, 1.0), accent);
        }
        WidgetVisualStyle::StainedGlass => {
            if let Some(geom) = build_polygon_geometry(res, &build_chamfered_points(frame, 8.0)) {
                unsafe {
                    brush.SetColor(&d2d_color(RgbaColor::new(0x0B, 0x0E, 0x16, 1.0)));
                    ctx.DrawGeometry(&geom, brush, 4.0, None);
                    brush.SetColor(&d2d_color(accent.with_alpha(0.75)));
                    ctx.DrawGeometry(&geom, brush, 1.0, None);
                }
            }
        }
        WidgetVisualStyle::Woodcraft => {
            let rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame),
                radiusX: 10.0,
                radiusY: 10.0,
            };
            unsafe {
                brush.SetColor(&d2d_color(RgbaColor::new(0x4E, 0x33, 0x20, 0.96)));
                ctx.DrawRoundedRectangle(&rr, brush, 4.0, None);
                brush.SetColor(&d2d_color(accent.with_alpha(0.65)));
                ctx.DrawRoundedRectangle(&rr, brush, 1.0, None);
            }
        }
        WidgetVisualStyle::Cassette => {
            let rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame),
                radiusX: 10.0,
                radiusY: 10.0,
            };
            unsafe {
                brush.SetColor(&d2d_color(RgbaColor::new(0x2A, 0x2A, 0x32, 0.96)));
                ctx.DrawRoundedRectangle(&rr, brush, 3.5, None);
            }
            d2d_digital::draw_cassette_corner_screws(res, brush, frame);
        }
    }
}
