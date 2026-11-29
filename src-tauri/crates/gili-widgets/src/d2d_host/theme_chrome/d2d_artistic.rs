use super::d2d_core::{
    build_origami_points, build_polygon_geometry, d2d_color, d2d_rect, draw_line,
    fill_rect_shadow_outside_card, fill_rounded_rect_shadow_outside_card, fill_shadow_outside_card,
    shade, with_clipped_geometry, ORIGAMI_FOLD_DP,
};
use super::INK_SKETCH;
use crate::config::{RgbaColor, WidgetVisualStyle};
use crate::d2d_host::device::gpu::D2DDeviceResources;
use crate::layout::{build_chamfered_points, build_superellipse_points, RectF};
use windows::Win32::Graphics::Direct2D::Common::{D2D_POINT_2F, D2D_RECT_F};
use windows::Win32::Graphics::Direct2D::{
    ID2D1Geometry, ID2D1SolidColorBrush, ID2D1StrokeStyle, D2D1_ELLIPSE, D2D1_ROUNDED_RECT,
};

fn sketch_jitter(seed: u32) -> f32 {
    let x = seed.wrapping_mul(747_796_405).wrapping_add(2_891_336_453);
    let word = ((x >> ((x >> 28).wrapping_add(4))) ^ x).wrapping_mul(277_803_737);
    let h = (word >> 22) ^ word;
    ((h & 0xFF) as f32 / 255.0) * 2.0 - 1.0
}

pub(super) fn draw_sketch_crosshatch_shadow(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    frame: RectF,
) {
    let pad = 7.0f32;
    let step = 5.5f32;
    unsafe {
        brush.SetColor(&d2d_color(RgbaColor::new(0x1E, 0x22, 0x2C, 0.45)));
    }
    // Bottom diagonal pen hatch strip
    let mut x = frame.x + 8.0;
    while x < frame.x + frame.w + pad {
        let x1 = x.min(frame.x + frame.w + pad);
        let y1 = frame.y + frame.h;
        let x2 = (x - pad).max(frame.x + 6.0);
        let y2 = frame.y + frame.h + pad;
        draw_line(res, brush, x1, y1, x2, y2, 1.15, None);
        x += step;
    }
    // Right diagonal pen hatch strip
    let mut y = frame.y + 8.0;
    while y < frame.y + frame.h {
        let x1 = frame.x + frame.w;
        let y1 = y + pad;
        let x2 = frame.x + frame.w + pad;
        let y2 = y;
        draw_line(res, brush, x1, y1, x2, y2, 1.15, None);
        y += step;
    }
}

pub(super) fn draw_sketch_double_border(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    round_stroke: &ID2D1StrokeStyle,
    frame: RectF,
    ink: RgbaColor,
) {
    let draw_wobbly_edge = |x0: f32, y0: f32, x1: f32, y1: f32, seed_base: u32, width: f32| {
        let dx = x1 - x0;
        let dy = y1 - y0;
        let len = (dx * dx + dy * dy).sqrt().max(1.0);
        let segs = ((len / 26.0).round() as usize).clamp(3, 14);
        let nx = -dy / len;
        let ny = dx / len;
        let mut px = x0;
        let mut py = y0;
        for i in 1..=segs {
            let t = i as f32 / segs as f32;
            let amp = if i == segs { 0.35 } else { 1.15 };
            let jitter = sketch_jitter(seed_base + i as u32 * 17) * amp;
            let qx = x0 + dx * t + nx * jitter;
            let qy = y0 + dy * t + ny * jitter;
            draw_line(res, brush, px, py, qx, qy, width, Some(round_stroke));
            px = qx;
            py = qy;
        }
    };

    let (x0, y0, x1, y1) = (frame.x, frame.y, frame.x + frame.w, frame.y + frame.h);
    // Primary fineliner pass
    unsafe { brush.SetColor(&d2d_color(ink)); }
    draw_wobbly_edge(x0 + 2.0, y0, x1 - 2.0, y0, 11, 2.0);
    draw_wobbly_edge(x1, y0 + 2.0, x1, y1 - 2.0, 29, 2.0);
    draw_wobbly_edge(x1 - 2.0, y1, x0 + 2.0, y1, 47, 2.0);
    draw_wobbly_edge(x0, y1 - 2.0, x0, y0 + 2.0, 71, 2.0);

    // Lighter second sketch overstroke pass
    unsafe { brush.SetColor(&d2d_color(ink.with_alpha(0.42))); }
    draw_wobbly_edge(x0 + 1.0, y0 + 1.4, x1 - 1.0, y0 + 1.0, 113, 1.0);
    draw_wobbly_edge(x1 - 1.2, y0 + 1.0, x1 - 1.4, y1 - 1.0, 137, 1.0);
    draw_wobbly_edge(x1 - 1.0, y1 - 1.4, x0 + 1.0, y1 - 1.0, 163, 1.0);
    draw_wobbly_edge(x0 + 1.4, y1 - 1.0, x0 + 1.0, y0 + 1.0, 191, 1.0);
}

pub(super) fn draw_chalkboard_wood_border(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    frame: RectF,
) {
    let ctx = &res.d2d_context;
    let outer_rr = D2D1_ROUNDED_RECT {
        rect: d2d_rect(frame),
        radiusX: 8.0,
        radiusY: 8.0,
    };
    let mid_rr = D2D1_ROUNDED_RECT {
        rect: d2d_rect(frame.inset(2.0)),
        radiusX: 6.5,
        radiusY: 6.5,
    };
    let inner_rr = D2D1_ROUNDED_RECT {
        rect: d2d_rect(frame.inset(4.5)),
        radiusX: 4.5,
        radiusY: 4.5,
    };
    unsafe {
        // Rich walnut classroom frame
        brush.SetColor(&d2d_color(RgbaColor::new(0x5C, 0x37, 0x1E, 1.0)));
        ctx.DrawRoundedRectangle(&outer_rr, brush, 5.5, None);
        // Warm wood bevel highlight
        brush.SetColor(&d2d_color(RgbaColor::new(0x9C, 0x67, 0x3A, 0.85)));
        ctx.DrawRoundedRectangle(&mid_rr, brush, 1.6, None);
        // Deep inner shadow groove
        brush.SetColor(&d2d_color(RgbaColor::new(0x2B, 0x18, 0x0C, 0.92)));
        ctx.DrawRoundedRectangle(&inner_rr, brush, 1.2, None);

        // Mini wooden chalk tray + 2 tiny chalk pieces tucked onto the bottom wood rail
        let tray_w = (frame.w * 0.28).clamp(32.0, 62.0);
        let tray_x = frame.x + (frame.w - tray_w) * 0.5;
        let tray_y = frame.y + frame.h - 2.5;
        brush.SetColor(&d2d_color(RgbaColor::new(0x8A, 0x58, 0x30, 1.0)));
        ctx.FillRoundedRectangle(
            &D2D1_ROUNDED_RECT {
                rect: D2D_RECT_F {
                    left: tray_x,
                    top: tray_y,
                    right: tray_x + tray_w,
                    bottom: tray_y + 4.5,
                },
                radiusX: 1.5,
                radiusY: 1.5,
            },
            brush,
        );
        // White & yellow chalk sticks resting on the tray
        brush.SetColor(&d2d_color(RgbaColor::new(0xF5, 0xF5, 0xF0, 0.95)));
        ctx.FillRectangle(
            &D2D_RECT_F {
                left: tray_x + 6.0,
                top: tray_y - 1.5,
                right: tray_x + 17.0,
                bottom: tray_y + 1.0,
            },
            brush,
        );
        brush.SetColor(&d2d_color(RgbaColor::new(0xFD, 0xE0, 0x47, 0.95)));
        ctx.FillRectangle(
            &D2D_RECT_F {
                left: tray_x + 21.0,
                top: tray_y - 1.5,
                right: tray_x + 29.0,
                bottom: tray_y + 1.0,
            },
            brush,
        );
    }
}

pub(super) fn draw_origami_corner_flap(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    frame: RectF,
    fill: RgbaColor,
    accent: RgbaColor,
) {
    let ctx = &res.d2d_context;
    let f = ORIGAMI_FOLD_DP.min(frame.w * 0.22).min(frame.h * 0.22).max(6.0);
    let rx = frame.x + frame.w;
    let ty = frame.y;
    let is_light = crate::contrast::relative_luminance(fill) > 0.42;

    // Cast shadow triangle right under folded flap
    let shadow_pts = [
        (rx - f, ty),
        (rx - f - 2.0, ty + f + 4.0),
        (rx, ty + f + 2.5),
    ];
    if let Some(sgeom) = build_polygon_geometry(res, &shadow_pts) {
        unsafe {
            brush.SetColor(&d2d_color(RgbaColor::new(0x0F, 0x17, 0x2A, 0.20)));
            ctx.FillGeometry(&sgeom, brush, None);
        }
    }

    // Folded corner paper flap
    let flap_pts = [(rx - f, ty), (rx - f, ty + f), (rx, ty + f)];
    let flap_col = if is_light {
        shade(fill, -26, 1.0)
    } else {
        shade(fill, 28, 1.0)
    };
    if let Some(fgeom) = build_polygon_geometry(res, &flap_pts) {
        unsafe {
            brush.SetColor(&d2d_color(flap_col));
            ctx.FillGeometry(&fgeom, brush, None);
            brush.SetColor(&d2d_color(accent.with_alpha(0.75)));
            ctx.DrawGeometry(&fgeom, brush, 1.1, None);
        }
    }
}

pub(super) fn draw_artistic_card_chrome(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    round_stroke: &ID2D1StrokeStyle,
    style: WidgetVisualStyle,
    frame: RectF,
    fill: RgbaColor,
    accent: RgbaColor,
) {
    let ctx = &res.d2d_context;
    let is_translucent = fill.a < 0.98;
    match style {
        WidgetVisualStyle::Sketch => {
            draw_sketch_crosshatch_shadow(res, brush, frame);
            let rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame),
                radiusX: 7.0,
                radiusY: 7.0,
            };
            unsafe {
                brush.SetColor(&d2d_color(fill));
                ctx.FillRoundedRectangle(&rr, brush);
            }
            // Subtle notebook ruled lines on sketchpad
            if let Some(clip_geom) =
                build_polygon_geometry(res, &build_superellipse_points(frame, 7.0, 0.15))
            {
                let is_light = crate::contrast::relative_luminance(fill) > 0.40;
                let rule_col = if is_light {
                    accent.with_alpha(0.08)
                } else {
                    RgbaColor::new(255, 255, 255, 0.06)
                };
                with_clipped_geometry(res, frame, clip_geom, || {
                    unsafe { brush.SetColor(&d2d_color(rule_col)); }
                    let mut y = frame.y + 22.0;
                    while y < frame.y + frame.h - 6.0 {
                        draw_line(res, brush, frame.x + 8.0, y, frame.x + frame.w - 8.0, y, 0.8, None);
                        y += 18.0;
                    }
                });
            }
            let ink = if crate::contrast::relative_luminance(fill) > 0.40 {
                INK_SKETCH
            } else {
                RgbaColor::new(0xE8, 0xEC, 0xF4, 0.85)
            };
            draw_sketch_double_border(res, brush, round_stroke, frame, ink);
        }

        WidgetVisualStyle::Chalkboard => {
            let shadow_rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(RectF::new(frame.x + 3.0, frame.y + 4.5, frame.w, frame.h)),
                radiusX: 8.0,
                radiusY: 8.0,
            };
            let main_rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame),
                radiusX: 8.0,
                radiusY: 8.0,
            };
            fill_rounded_rect_shadow_outside_card(
                res,
                brush,
                &shadow_rr,
                &main_rr,
                RgbaColor::new(0x05, 0x09, 0x07, 0.42),
                is_translucent,
            );
            unsafe {
                brush.SetColor(&d2d_color(fill));
                ctx.FillRoundedRectangle(&main_rr, brush);
            }
            // Faint dusty chalk smudges clipped inside slate surface
            if let Some(clip_geom) =
                build_polygon_geometry(res, &build_superellipse_points(frame.inset(4.0), 4.0, 0.1))
            {
                with_clipped_geometry(res, frame, clip_geom, || unsafe {
                    brush.SetColor(&d2d_color(RgbaColor::new(0xF4, 0xF6, 0xEE, 0.045)));
                    for i in 0..14u32 {
                        let rx = (sketch_jitter(i * 31 + 5) * 0.5 + 0.5) * frame.w;
                        let ry = (sketch_jitter(i * 53 + 19) * 0.5 + 0.5) * frame.h;
                        let rad = 12.0 + (i % 4) as f32 * 7.0;
                        ctx.FillEllipse(
                            &D2D1_ELLIPSE {
                                point: D2D_POINT_2F {
                                    x: frame.x + rx,
                                    y: frame.y + ry,
                                },
                                radiusX: rad,
                                radiusY: rad * 0.55,
                            },
                            brush,
                        );
                    }
                });
            }
            draw_chalkboard_wood_border(res, brush, frame);
        }

        WidgetVisualStyle::Newspaper => {
            let shadow = d2d_rect(RectF::new(frame.x + 4.0, frame.y + 4.0, frame.w, frame.h));
            let main = d2d_rect(frame);
            let is_light = crate::contrast::relative_luminance(fill) > 0.40;
            let ink = if is_light {
                RgbaColor::new(0x14, 0x14, 0x14, 0.94)
            } else {
                RgbaColor::new(0xEC, 0xE7, 0xDD, 0.88)
            };
            fill_rect_shadow_outside_card(
                res,
                brush,
                &shadow,
                &main,
                RgbaColor::new(0x0B, 0x0B, 0x0D, 0.45),
                is_translucent,
            );
            unsafe {
                brush.SetColor(&d2d_color(fill));
                ctx.FillRectangle(&main, brush);
                // Classic thick-over-thin editorial masthead rules tucked inside top edge
                brush.SetColor(&d2d_color(ink));
                ctx.FillRectangle(
                    &D2D_RECT_F {
                        left: frame.x + 6.0,
                        top: frame.y + 3.0,
                        right: frame.x + frame.w - 6.0,
                        bottom: frame.y + 5.5,
                    },
                    brush,
                );
            }
            draw_line(res, brush, frame.x + 6.0, frame.y + 7.5, frame.x + frame.w - 6.0, frame.y + 7.5, 0.85, None);
            // Bottom double editorial rule
            draw_line(
                res,
                brush,
                frame.x + 6.0,
                frame.y + frame.h - 6.5,
                frame.x + frame.w - 6.0,
                frame.y + frame.h - 6.5,
                0.85,
                None,
            );
            draw_line(
                res,
                brush,
                frame.x + 6.0,
                frame.y + frame.h - 4.0,
                frame.x + frame.w - 6.0,
                frame.y + frame.h - 4.0,
                1.6,
                None,
            );
            // Small editorial crimson corner square accent on masthead
            unsafe {
                brush.SetColor(&d2d_color(accent));
                ctx.FillRectangle(
                    &D2D_RECT_F {
                        left: frame.x + 6.0,
                        top: frame.y + 3.0,
                        right: frame.x + 22.0,
                        bottom: frame.y + 5.5,
                    },
                    brush,
                );
                brush.SetColor(&d2d_color(ink));
                ctx.DrawRectangle(&main, brush, 1.4, None);
            }
        }

        WidgetVisualStyle::Origami => {
            let fold = ORIGAMI_FOLD_DP;
            let shadow_rect = RectF::new(frame.x + 3.5, frame.y + 4.5, frame.w, frame.h);
            let pts = build_origami_points(frame, fold);
            let main_geom = build_polygon_geometry(res, &pts);
            if let Some(sgeom) =
                build_polygon_geometry(res, &build_origami_points(shadow_rect, fold))
            {
                let s_base: ID2D1Geometry = sgeom.into();
                let c_base: Option<ID2D1Geometry> = main_geom.clone().map(Into::into);
                fill_shadow_outside_card(
                    res,
                    brush,
                    &s_base,
                    c_base.as_ref(),
                    RgbaColor::new(0x0B, 0x12, 0x22, 0.28),
                    is_translucent,
                );
            }
            if let Some(geom) = main_geom {
                unsafe {
                    brush.SetColor(&d2d_color(fill));
                    ctx.FillGeometry(&geom, brush, None);
                }
                // Subtle diagonal paper valley fold plane across lower-right half
                if let Some(clip_geom) = build_polygon_geometry(res, &pts) {
                    let is_light = crate::contrast::relative_luminance(fill) > 0.42;
                    let facet_col = if is_light {
                        shade(fill, -10, 0.72)
                    } else {
                        shade(fill, 12, 0.55)
                    };
                    let facet_pts = [
                        (frame.x, frame.y + frame.h),
                        (frame.x + frame.w, frame.y + fold),
                        (frame.x + frame.w, frame.y + frame.h),
                    ];
                    with_clipped_geometry(res, frame, clip_geom, || {
                        if let Some(fg) = build_polygon_geometry(res, &facet_pts) {
                            unsafe {
                                brush.SetColor(&d2d_color(facet_col));
                                ctx.FillGeometry(&fg, brush, None);
                            }
                        }
                    });
                }
                let rim = if crate::contrast::relative_luminance(fill) > 0.42 {
                    RgbaColor::new(0x94, 0xA3, 0xB8, 0.55)
                } else {
                    RgbaColor::new(0xE2, 0xE8, 0xF0, 0.28)
                };
                unsafe {
                    brush.SetColor(&d2d_color(rim));
                    ctx.DrawGeometry(&geom, brush, 1.3, None);
                }
                draw_origami_corner_flap(res, brush, frame, fill, accent);
            }
        }

        WidgetVisualStyle::StainedGlass => {
            let bevel = 8.0f32;
            let pts = build_chamfered_points(frame, bevel);
            let lead_col = RgbaColor::new(0x09, 0x0C, 0x14, 1.0);
            if let Some(geom) = build_polygon_geometry(res, &pts) {
                unsafe {
                    brush.SetColor(&d2d_color(fill));
                    ctx.FillGeometry(&geom, brush, None);
                }
                if let Some(clip_geom) = build_polygon_geometry(res, &pts) {
                    with_clipped_geometry(res, frame, clip_geom, || {
                        // Geometric faceted cathedral glass panes tinted gently around edges so center stays legible
                        let panes: [([(f32, f32); 3], RgbaColor); 4] = [
                            (
                                [
                                    (frame.x, frame.y),
                                    (frame.x + frame.w * 0.45, frame.y),
                                    (frame.x, frame.y + frame.h * 0.55),
                                ],
                                shade(fill, 24, 0.48),
                            ),
                            (
                                [
                                    (frame.x + frame.w, frame.y),
                                    (frame.x + frame.w, frame.y + frame.h * 0.52),
                                    (frame.x + frame.w * 0.58, frame.y),
                                ],
                                accent.with_alpha(0.16),
                            ),
                            (
                                [
                                    (frame.x, frame.y + frame.h),
                                    (frame.x + frame.w * 0.42, frame.y + frame.h),
                                    (frame.x, frame.y + frame.h * 0.55),
                                ],
                                accent.with_alpha(0.12),
                            ),
                            (
                                [
                                    (frame.x + frame.w, frame.y + frame.h),
                                    (frame.x + frame.w * 0.52, frame.y + frame.h),
                                    (frame.x + frame.w, frame.y + frame.h * 0.48),
                                ],
                                shade(fill, -18, 0.55),
                            ),
                        ];
                        for (tri, col) in panes {
                            if let Some(pg) = build_polygon_geometry(res, &tri) {
                                unsafe {
                                    brush.SetColor(&d2d_color(col));
                                    ctx.FillGeometry(&pg, brush, None);
                                    brush.SetColor(&d2d_color(lead_col.with_alpha(0.75)));
                                    ctx.DrawGeometry(&pg, brush, 1.8, None);
                                }
                            }
                        }
                    });
                }
                // Bold dark lead-came outer border + thin gold inner filigree
                unsafe {
                    brush.SetColor(&d2d_color(lead_col));
                    ctx.DrawGeometry(&geom, brush, 4.0, None);
                    brush.SetColor(&d2d_color(accent.with_alpha(0.70)));
                    ctx.DrawGeometry(&geom, brush, 1.0, None);
                }
                // 4 small diamond corner jewels
                for (cx, cy) in [
                    (frame.x + bevel + 2.0, frame.y + bevel + 2.0),
                    (frame.x + frame.w - bevel - 2.0, frame.y + bevel + 2.0),
                    (frame.x + bevel + 2.0, frame.y + frame.h - bevel - 2.0),
                    (frame.x + frame.w - bevel - 2.0, frame.y + frame.h - bevel - 2.0),
                ] {
                    let d = 3.2f32;
                    let diamond = [(cx, cy - d), (cx + d, cy), (cx, cy + d), (cx - d, cy)];
                    if let Some(dg) = build_polygon_geometry(res, &diamond) {
                        unsafe {
                            brush.SetColor(&d2d_color(accent));
                            ctx.FillGeometry(&dg, brush, None);
                        }
                    }
                }
            }
        }

        WidgetVisualStyle::Woodcraft => {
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
                RgbaColor::new(0x08, 0x05, 0x03, 0.45),
                is_translucent,
            );
            unsafe {
                brush.SetColor(&d2d_color(fill));
                ctx.FillRoundedRectangle(&main_rr, brush);
            }
            // Organic horizontal timber grain bands clipped inside card
            if let Some(clip_geom) =
                build_polygon_geometry(res, &build_superellipse_points(frame, r, 0.2))
            {
                let is_light = crate::contrast::relative_luminance(fill) > 0.35;
                let grain_dark = shade(fill, if is_light { -18 } else { -12 }, 0.55);
                let grain_light = shade(fill, if is_light { 14 } else { 18 }, 0.36);
                with_clipped_geometry(res, frame, clip_geom, || {
                    let mut y = frame.y + 7.0;
                    let mut idx = 0usize;
                    while y < frame.y + frame.h - 4.0 {
                        let col = if idx % 2 == 0 { grain_dark } else { grain_light };
                        unsafe { brush.SetColor(&d2d_color(col)); }
                        let mut x = frame.x;
                        let step = 28.0f32;
                        while x < frame.x + frame.w {
                            let x2 = (x + step).min(frame.x + frame.w);
                            let dy1 = ((x * 0.045 + idx as f32 * 1.1).sin()) * 1.8;
                            let dy2 = ((x2 * 0.045 + idx as f32 * 1.1).sin()) * 1.8;
                            draw_line(res, brush, x, y + dy1, x2, y + dy2, 1.35, Some(round_stroke));
                            x = x2;
                        }
                        y += 11.0;
                        idx += 1;
                    }
                });
            }
            // Carved outer timber bevel + brass inlay rim + 4 corner brass pins
            let rim_dark = shade(fill, -28, 0.95);
            let rim_hi = shade(fill, 38, 0.65);
            let inner_rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame.inset(2.5)),
                radiusX: 7.5,
                radiusY: 7.5,
            };
            unsafe {
                brush.SetColor(&d2d_color(rim_dark));
                ctx.DrawRoundedRectangle(&main_rr, brush, 3.0, None);
                brush.SetColor(&d2d_color(rim_hi));
                ctx.DrawRoundedRectangle(&inner_rr, brush, 1.0, None);
                brush.SetColor(&d2d_color(accent));
                for (px, py) in [
                    (frame.x + 7.5, frame.y + 7.5),
                    (frame.x + frame.w - 7.5, frame.y + 7.5),
                    (frame.x + 7.5, frame.y + frame.h - 7.5),
                    (frame.x + frame.w - 7.5, frame.y + frame.h - 7.5),
                ] {
                    ctx.FillEllipse(
                        &D2D1_ELLIPSE {
                            point: D2D_POINT_2F { x: px, y: py },
                            radiusX: 2.2,
                            radiusY: 2.2,
                        },
                        brush,
                    );
                }
            }
        }

        _ => {}
    }
}
