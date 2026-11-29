use super::d2d_core::{
    build_polygon_geometry, d2d_color, d2d_rect, draw_line, fill_rect_shadow_outside_card,
    fill_rounded_rect_shadow_outside_card, fill_shadow_outside_card, shade, with_clipped_geometry,
};
use crate::config::{RgbaColor, WidgetVisualStyle};
use crate::d2d_host::device::gpu::D2DDeviceResources;
use crate::layout::{build_superellipse_points, RectF};
use windows::Win32::Graphics::Direct2D::Common::{D2D_POINT_2F, D2D_RECT_F};
use windows::Win32::Graphics::Direct2D::{
    ID2D1Geometry, ID2D1SolidColorBrush, ID2D1StrokeStyle, D2D1_ELLIPSE, D2D1_ROUNDED_RECT,
};

pub(super) fn draw_clay_dual_shadows(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    frame: RectF,
    radius: f32,
    card_is_translucent: bool,
) {
    let cutout: Option<ID2D1Geometry> = if card_is_translucent {
        build_polygon_geometry(res, &build_superellipse_points(frame, radius, 0.6)).map(Into::into)
    } else {
        None
    };
    // Soft multi-pass top-left light lift + bottom-right clay shadow
    for (dx, dy, col) in [
        (-4.0f32, -4.0f32, RgbaColor::new(255, 255, 255, 0.24)),
        (-2.0, -2.0, RgbaColor::new(255, 255, 255, 0.42)),
        (5.5, 6.0, RgbaColor::new(0x0B, 0x13, 0x24, 0.24)),
        (2.5, 3.0, RgbaColor::new(0x0B, 0x13, 0x24, 0.30)),
    ] {
        let r = RectF::new(frame.x + dx, frame.y + dy, frame.w, frame.h);
        if let Some(geom) =
            build_polygon_geometry(res, &build_superellipse_points(r, radius, 0.6))
        {
            let s_base: ID2D1Geometry = geom.into();
            fill_shadow_outside_card(res, brush, &s_base, cutout.as_ref(), col, card_is_translucent);
        }
    }
}

pub(super) fn draw_blueprint_crosshairs(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    frame: RectF,
    accent: RgbaColor,
) {
    let ctx = &res.d2d_context;
    let inset = 8.0f32;
    let arm = 5.0f32;
    unsafe { brush.SetColor(&d2d_color(accent.with_alpha(0.90))); }
    for (cx, cy) in [
        (frame.x + inset, frame.y + inset),
        (frame.x + frame.w - inset, frame.y + inset),
        (frame.x + inset, frame.y + frame.h - inset),
        (frame.x + frame.w - inset, frame.y + frame.h - inset),
    ] {
        draw_line(res, brush, cx - arm, cy, cx + arm, cy, 1.0, None);
        draw_line(res, brush, cx, cy - arm, cx, cy + arm, 1.0, None);
        unsafe {
            ctx.DrawEllipse(
                &D2D1_ELLIPSE {
                    point: D2D_POINT_2F { x: cx, y: cy },
                    radiusX: 2.6,
                    radiusY: 2.6,
                },
                brush,
                0.9,
                None,
            );
        }
    }
}

pub(super) fn draw_synthwave_neon_border(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    frame: RectF,
    accent: RgbaColor,
) {
    let ctx = &res.d2d_context;
    let outer_glow = D2D1_ROUNDED_RECT {
        rect: d2d_rect(frame),
        radiusX: 10.0,
        radiusY: 10.0,
    };
    let inner_rim = D2D1_ROUNDED_RECT {
        rect: d2d_rect(frame.inset(3.0)),
        radiusX: 7.5,
        radiusY: 7.5,
    };
    unsafe {
        // Soft multi-pass outer neon bloom
        brush.SetColor(&d2d_color(accent.with_alpha(0.22)));
        ctx.DrawRoundedRectangle(&outer_glow, brush, 6.5, None);
        brush.SetColor(&d2d_color(accent.with_alpha(0.48)));
        ctx.DrawRoundedRectangle(&outer_glow, brush, 3.2, None);
        brush.SetColor(&d2d_color(accent.with_alpha(0.98)));
        ctx.DrawRoundedRectangle(&outer_glow, brush, 1.4, None);
        // Electric cyan secondary hairline inside
        brush.SetColor(&d2d_color(RgbaColor::new(0x00, 0xF0, 0xFF, 0.55)));
        ctx.DrawRoundedRectangle(&inner_rim, brush, 0.9, None);
    }
}

pub(super) fn draw_cassette_corner_screws(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    frame: RectF,
) {
    let ctx = &res.d2d_context;
    for (sx, sy) in [
        (frame.x + 8.5, frame.y + 8.5),
        (frame.x + frame.w - 8.5, frame.y + 8.5),
        (frame.x + 8.5, frame.y + frame.h - 8.5),
        (frame.x + frame.w - 8.5, frame.y + frame.h - 8.5),
    ] {
        unsafe {
            brush.SetColor(&d2d_color(RgbaColor::new(0x10, 0x10, 0x15, 0.95)));
            ctx.FillEllipse(
                &D2D1_ELLIPSE {
                    point: D2D_POINT_2F { x: sx, y: sy },
                    radiusX: 3.2,
                    radiusY: 3.2,
                },
                brush,
            );
            brush.SetColor(&d2d_color(RgbaColor::new(0x8E, 0x90, 0x9C, 0.85)));
            ctx.DrawEllipse(
                &D2D1_ELLIPSE {
                    point: D2D_POINT_2F { x: sx, y: sy },
                    radiusX: 2.8,
                    radiusY: 2.8,
                },
                brush,
                0.85,
                None,
            );
        }
        draw_line(res, brush, sx - 1.6, sy, sx + 1.6, sy, 0.8, None);
        draw_line(res, brush, sx, sy - 1.6, sx, sy + 1.6, 0.8, None);
    }
}

pub(super) fn draw_digital_card_chrome(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    _round_stroke: &ID2D1StrokeStyle,
    style: WidgetVisualStyle,
    frame: RectF,
    fill: RgbaColor,
    accent: RgbaColor,
) {
    let ctx = &res.d2d_context;
    let is_translucent = fill.a < 0.98;
    match style {
        WidgetVisualStyle::Crt => {
            let r = 18.0f32;
            let main_rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame),
                radiusX: r,
                radiusY: r,
            };
            let shadow_rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(RectF::new(frame.x + 2.0, frame.y + 4.0, frame.w, frame.h)),
                radiusX: r,
                radiusY: r,
            };
            fill_rounded_rect_shadow_outside_card(
                res,
                brush,
                &shadow_rr,
                &main_rr,
                RgbaColor::new(0x02, 0x05, 0x03, 0.65),
                is_translucent,
            );
            unsafe {
                brush.SetColor(&d2d_color(fill));
                ctx.FillRoundedRectangle(&main_rr, brush);
            }
            // Horizontal phosphor scanlines + double-line ASCII inner frame
            if let Some(clip_geom) =
                build_polygon_geometry(res, &build_superellipse_points(frame, r, 0.55))
            {
                with_clipped_geometry(res, frame, clip_geom, || {
                    unsafe { brush.SetColor(&d2d_color(RgbaColor::new(0, 0, 0, 0.24))); }
                    let mut y = frame.y + 2.0;
                    while y < frame.y + frame.h {
                        draw_line(res, brush, frame.x, y, frame.x + frame.w, y, 1.1, None);
                        y += 3.5;
                    }
                    // Subtle top-left curved glass reflection on CRT tube
                    unsafe {
                        brush.SetColor(&d2d_color(accent.with_alpha(0.06)));
                        ctx.FillRoundedRectangle(
                            &D2D1_ROUNDED_RECT {
                                rect: D2D_RECT_F {
                                    left: frame.x + 10.0,
                                    top: frame.y + 5.0,
                                    right: frame.x + frame.w - 10.0,
                                    bottom: frame.y + 22.0,
                                },
                                radiusX: 8.0,
                                radiusY: 8.0,
                            },
                            brush,
                        );
                    }
                });
            }
            // Thick retro CRT bezel + double-line phosphor inner border
            let inner1 = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame.inset(4.5)),
                radiusX: 13.0,
                radiusY: 13.0,
            };
            let inner2 = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame.inset(7.0)),
                radiusX: 11.0,
                radiusY: 11.0,
            };
            unsafe {
                brush.SetColor(&d2d_color(RgbaColor::new(0x1D, 0x26, 0x22, 1.0)));
                ctx.DrawRoundedRectangle(&main_rr, brush, 4.5, None);
                brush.SetColor(&d2d_color(accent.with_alpha(0.70)));
                ctx.DrawRoundedRectangle(&inner1, brush, 1.1, None);
                brush.SetColor(&d2d_color(accent.with_alpha(0.28)));
                ctx.DrawRoundedRectangle(&inner2, brush, 0.85, None);
            }
        }

        WidgetVisualStyle::Blueprint => {
            let main = d2d_rect(frame);
            let is_light = crate::contrast::relative_luminance(fill) > 0.42;
            let line_col = if is_light {
                RgbaColor::new(0x0D, 0x3B, 0x66, 1.0)
            } else {
                RgbaColor::new(0xE8, 0xF4, 0xFF, 1.0)
            };
            let bp_shadow = d2d_rect(RectF::new(frame.x + 3.0, frame.y + 4.0, frame.w, frame.h));
            fill_rect_shadow_outside_card(
                res,
                brush,
                &bp_shadow,
                &main,
                RgbaColor::new(0x04, 0x10, 0x1E, 0.40),
                is_translucent,
            );
            unsafe {
                brush.SetColor(&d2d_color(fill));
                ctx.FillRectangle(&main, brush);
            }
            if let Some(clip_geom) =
                build_polygon_geometry(res, &build_superellipse_points(frame, 0.0, 0.0))
            {
                with_clipped_geometry(res, frame, clip_geom, || {
                    // Minor drafting grid (10dp)
                    unsafe { brush.SetColor(&d2d_color(line_col.with_alpha(0.08))); }
                    let mut x = frame.x + 10.0;
                    while x < frame.x + frame.w {
                        draw_line(res, brush, x, frame.y, x, frame.y + frame.h, 0.65, None);
                        x += 10.0;
                    }
                    let mut y = frame.y + 10.0;
                    while y < frame.y + frame.h {
                        draw_line(res, brush, frame.x, y, frame.x + frame.w, y, 0.65, None);
                        y += 10.0;
                    }
                    // Major drafting grid (30dp)
                    unsafe { brush.SetColor(&d2d_color(line_col.with_alpha(0.18))); }
                    let mut mx = frame.x + 30.0;
                    while mx < frame.x + frame.w {
                        draw_line(res, brush, mx, frame.y, mx, frame.y + frame.h, 0.9, None);
                        mx += 30.0;
                    }
                    let mut my = frame.y + 30.0;
                    while my < frame.y + frame.h {
                        draw_line(res, brush, frame.x, my, frame.x + frame.w, my, 0.9, None);
                        my += 30.0;
                    }
                    // Micro drafting ruler ticks along top edge
                    unsafe { brush.SetColor(&d2d_color(line_col.with_alpha(0.38))); }
                    let mut tx = frame.x + 16.0;
                    let mut i = 0usize;
                    while tx < frame.x + frame.w - 16.0 {
                        let th = if i % 5 == 0 { 5.0 } else { 2.5 };
                        draw_line(res, brush, tx, frame.y + 1.5, tx, frame.y + 1.5 + th, 0.85, None);
                        tx += 8.0;
                        i += 1;
                    }
                });
            }
            // Double crisp architectural border + 4 corner crosshairs
            unsafe {
                brush.SetColor(&d2d_color(line_col.with_alpha(0.85)));
                ctx.DrawRectangle(&main, brush, 1.5, None);
                brush.SetColor(&d2d_color(line_col.with_alpha(0.32)));
                ctx.DrawRectangle(&d2d_rect(frame.inset(4.0)), brush, 0.85, None);
            }
            draw_blueprint_crosshairs(res, brush, frame, accent);
        }

        WidgetVisualStyle::Clay => {
            let r = 24.0f32;
            draw_clay_dual_shadows(res, brush, frame, r, is_translucent);
            if let Some(geom) =
                build_polygon_geometry(res, &build_superellipse_points(frame, r, 0.6))
            {
                let is_light = crate::contrast::relative_luminance(fill) > 0.38;
                unsafe {
                    brush.SetColor(&d2d_color(fill));
                    ctx.FillGeometry(&geom, brush, None);
                }
                // Soft inner top-left highlight arc & bottom-right ceramic shade
                if let Some(clip_geom) =
                    build_polygon_geometry(res, &build_superellipse_points(frame, r, 0.6))
                {
                    let hi = if is_light {
                        RgbaColor::new(255, 255, 255, 0.72)
                    } else {
                        RgbaColor::new(255, 255, 255, 0.16)
                    };
                    let lo = if is_light {
                        shade(fill, -30, 0.55)
                    } else {
                        RgbaColor::new(0x05, 0x08, 0x10, 0.55)
                    };
                    with_clipped_geometry(res, frame, clip_geom, || {
                        if let Some(hi_g) = build_polygon_geometry(
                            res,
                            &build_superellipse_points(
                                RectF::new(frame.x + 2.0, frame.y + 2.0, frame.w, frame.h),
                                r,
                                0.6,
                            ),
                        ) {
                            unsafe {
                                brush.SetColor(&d2d_color(hi));
                                ctx.DrawGeometry(&hi_g, brush, 3.0, None);
                            }
                        }
                        if let Some(lo_g) = build_polygon_geometry(
                            res,
                            &build_superellipse_points(
                                RectF::new(frame.x - 2.0, frame.y - 2.0, frame.w, frame.h),
                                r,
                                0.6,
                            ),
                        ) {
                            unsafe {
                                brush.SetColor(&d2d_color(lo));
                                ctx.DrawGeometry(&lo_g, brush, 3.0, None);
                            }
                        }
                    });
                }
            }
        }

        WidgetVisualStyle::Synthwave => {
            let r = 10.0f32;
            let main_rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame),
                radiusX: r,
                radiusY: r,
            };
            unsafe {
                brush.SetColor(&d2d_color(fill));
                ctx.FillRoundedRectangle(&main_rr, brush);
            }
            // Retro-futuristic vanishing-point perspective grid on lower 34% of card
            if let Some(clip_geom) =
                build_polygon_geometry(res, &build_superellipse_points(frame, r, 0.2))
            {
                let cyan = RgbaColor::new(0x00, 0xF0, 0xFF, 1.0);
                with_clipped_geometry(res, frame, clip_geom, || {
                    let horizon_y = frame.y + frame.h * 0.66;
                    let bottom_y = frame.y + frame.h;
                    let mid_x = frame.x + frame.w * 0.5;
                    let span_h = (bottom_y - horizon_y).max(1.0);

                    // Subtle glowing horizon tint strip
                    unsafe {
                        brush.SetColor(&d2d_color(accent.with_alpha(0.10)));
                        ctx.FillRectangle(
                            &D2D_RECT_F {
                                left: frame.x,
                                top: horizon_y,
                                right: frame.x + frame.w,
                                bottom: bottom_y,
                            },
                            brush,
                        );
                    }
                    // Horizon glow line
                    unsafe { brush.SetColor(&d2d_color(accent.with_alpha(0.45))); }
                    draw_line(res, brush, frame.x, horizon_y, frame.x + frame.w, horizon_y, 1.25, None);

                    // Perspective horizontal rows (accelerating spacing downward)
                    unsafe { brush.SetColor(&d2d_color(cyan.with_alpha(0.24))); }
                    for frac in [0.16f32, 0.36, 0.62, 0.88] {
                        let y = horizon_y + span_h * frac;
                        draw_line(res, brush, frame.x, y, frame.x + frame.w, y, 0.85, None);
                    }
                    // Perspective radiating rays from center vanishing point
                    for i in -4i32..=4 {
                        let top_x = mid_x + i as f32 * (frame.w * 0.085);
                        let bot_x = mid_x + i as f32 * (frame.w * 0.24);
                        draw_line(res, brush, top_x, horizon_y, bot_x, bottom_y, 0.85, None);
                    }
                });
            }
            draw_synthwave_neon_border(res, brush, frame, accent);
        }

        WidgetVisualStyle::Cassette => {
            let r = 10.0f32;
            let shadow_rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(RectF::new(frame.x + 3.0, frame.y + 4.5, frame.w, frame.h)),
                radiusX: r,
                radiusY: r,
            };
            let main_rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame),
                radiusX: r,
                radiusY: r,
            };
            fill_rounded_rect_shadow_outside_card(
                res,
                brush,
                &shadow_rr,
                &main_rr,
                RgbaColor::new(0x05, 0x05, 0x08, 0.55),
                is_translucent,
            );
            unsafe {
                brush.SetColor(&d2d_color(fill));
                ctx.FillRoundedRectangle(&main_rr, brush);
            }
            if let Some(clip_geom) =
                build_polygon_geometry(res, &build_superellipse_points(frame, r, 0.2))
            {
                with_clipped_geometry(res, frame, clip_geom, || unsafe {
                    // Iconic 3-band vintage cassette label micro-stripes along top edge
                    let stripes = [
                        (frame.y + 3.0, accent.with_alpha(0.95)),
                        (frame.y + 5.0, RgbaColor::new(0xFB, 0xBF, 0x24, 0.88)),
                        (frame.y + 7.0, RgbaColor::new(0xF7, 0xF4, 0xEB, 0.72)),
                    ];
                    for (sy, col) in stripes {
                        brush.SetColor(&d2d_color(col));
                        ctx.FillRectangle(
                            &D2D_RECT_F {
                                left: frame.x + 18.0,
                                top: sy,
                                right: frame.x + frame.w - 18.0,
                                bottom: sy + 1.6,
                            },
                            brush,
                        );
                    }
                    // Molded bottom cassette tape-head trapezoid lip
                    let lip_w = (frame.w * 0.44).clamp(56.0, 140.0);
                    let lx0 = frame.x + (frame.w - lip_w) * 0.5;
                    let lx1 = lx0 + lip_w;
                    let ly1 = frame.y + frame.h;
                    let ly0 = ly1 - 7.5;
                    let trap = [
                        (lx0 + 6.0, ly0),
                        (lx1 - 6.0, ly0),
                        (lx1, ly1),
                        (lx0, ly1),
                    ];
                    if let Some(tg) = build_polygon_geometry(res, &trap) {
                        brush.SetColor(&d2d_color(shade(fill, -14, 0.95)));
                        ctx.FillGeometry(&tg, brush, None);
                        brush.SetColor(&d2d_color(RgbaColor::new(0x90, 0x90, 0x9E, 0.35)));
                        ctx.DrawGeometry(&tg, brush, 1.0, None);
                    }
                });
            }
            // Molded outer cassette shell bevel + 4 corner Philips screws
            let bevel_hi = shade(fill, 34, 0.75);
            let bevel_lo = RgbaColor::new(0x0B, 0x0B, 0x10, 0.96);
            unsafe {
                brush.SetColor(&d2d_color(bevel_lo));
                ctx.DrawRoundedRectangle(&main_rr, brush, 3.0, None);
                brush.SetColor(&d2d_color(bevel_hi));
                ctx.DrawRoundedRectangle(
                    &D2D1_ROUNDED_RECT {
                        rect: d2d_rect(frame.inset(2.0)),
                        radiusX: 8.0,
                        radiusY: 8.0,
                    },
                    brush,
                    1.0,
                    None,
                );
            }
            draw_cassette_corner_screws(res, brush, frame);
        }

        _ => {}
    }
}
