use super::d2d_core::{
    build_polygon_geometry, d2d_color, d2d_rect, draw_line, draw_tech_corner_brackets,
    fill_rounded_rect_shadow_outside_card, fill_shadow_outside_card, with_clipped_geometry,
};
use super::{INK_COMIC, INK_DARK};
use crate::config::{RgbaColor, WidgetVisualStyle};
use crate::d2d_host::device::gpu::D2DDeviceResources;
use crate::layout::{
    build_chamfered_points, build_pixel_notched_points, build_superellipse_points, RectF,
};
use windows::Win32::Graphics::Direct2D::Common::{D2D_POINT_2F, D2D_RECT_F};
use windows::Win32::Graphics::Direct2D::{
    ID2D1Geometry, ID2D1SolidColorBrush, ID2D1StrokeStyle, D2D1_ELLIPSE, D2D1_ROUNDED_RECT,
};

pub(super) fn draw_classic_card_chrome(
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
        WidgetVisualStyle::Cartoon => {
            let radius = 22.0f32;
            let shadow_rect = RectF::new(frame.x + 5.5, frame.y + 5.5, frame.w, frame.h);
            let main_geom =
                build_polygon_geometry(res, &build_superellipse_points(frame, radius, 0.55));
            if let Some(sgeom) =
                build_polygon_geometry(res, &build_superellipse_points(shadow_rect, radius, 0.55))
            {
                let s_base: ID2D1Geometry = sgeom.into();
                let c_base: Option<ID2D1Geometry> = main_geom.clone().map(Into::into);
                fill_shadow_outside_card(
                    res,
                    brush,
                    &s_base,
                    c_base.as_ref(),
                    RgbaColor::new(0x06, 0x07, 0x0A, 1.0),
                    is_translucent,
                );
            }
            if let Some(geom) = main_geom {
                let ink = if crate::contrast::relative_luminance(fill) > 0.32 {
                    INK_DARK
                } else {
                    RgbaColor::new(0xF4, 0xF4, 0xF8, 0.88)
                };
                unsafe {
                    brush.SetColor(&d2d_color(fill));
                    ctx.FillGeometry(&geom, brush, None);
                }
                let sheen_w = (frame.w * 0.22).clamp(22.0, 50.0);
                unsafe {
                    brush.SetColor(&d2d_color(RgbaColor::new(255, 255, 255, 0.52)));
                    ctx.FillRoundedRectangle(
                        &D2D1_ROUNDED_RECT {
                            rect: D2D_RECT_F {
                                left: frame.x + 18.0,
                                top: frame.y + 4.5,
                                right: frame.x + 18.0 + sheen_w,
                                bottom: frame.y + 7.5,
                            },
                            radiusX: 1.5,
                            radiusY: 1.5,
                        },
                        brush,
                    );
                    ctx.FillEllipse(
                        &D2D1_ELLIPSE {
                            point: D2D_POINT_2F {
                                x: frame.x + 18.0 + sheen_w + 6.0,
                                y: frame.y + 6.0,
                            },
                            radiusX: 1.6,
                            radiusY: 1.6,
                        },
                        brush,
                    );
                    brush.SetColor(&d2d_color(ink));
                    ctx.DrawGeometry(&geom, brush, 3.0, Some(round_stroke));
                }
            }
        }

        WidgetVisualStyle::Comic => {
            let r = 6.0f32;
            let shadow_rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(RectF::new(frame.x + 6.0, frame.y + 6.0, frame.w, frame.h)),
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
                RgbaColor::new(0x06, 0x07, 0x0A, 1.0),
                is_translucent,
            );
            unsafe {
                brush.SetColor(&d2d_color(fill));
                ctx.FillRoundedRectangle(&main_rr, brush);
            }

            if let Some(clip_geom) =
                build_polygon_geometry(res, &build_superellipse_points(frame, r, 0.0))
            {
                let dot_color = accent.with_alpha(0.20);
                with_clipped_geometry(res, frame, clip_geom, || {
                    unsafe {
                        brush.SetColor(&d2d_color(dot_color));
                    }
                    let step = 9.0f32;
                    let start_x = frame.x + frame.w * 0.42;
                    let start_y = frame.y + frame.h * 0.42;
                    let span_x = (frame.x + frame.w - start_x).max(1.0);
                    let span_y = (frame.y + frame.h - start_y).max(1.0);
                    let mut y = start_y;
                    let mut row = 0usize;
                    while y <= frame.y + frame.h + 4.0 {
                        let x_off = if row % 2 == 1 { step * 0.5 } else { 0.0 };
                        let mut x = start_x + x_off;
                        while x <= frame.x + frame.w + 4.0 {
                            let tx = ((x - start_x) / span_x).clamp(0.0, 1.0);
                            let ty = ((y - start_y) / span_y).clamp(0.0, 1.0);
                            let density = (tx * 0.55 + ty * 0.65 - 0.18).clamp(0.0, 1.0);
                            if density > 0.08 {
                                let dot_r = 0.8 + density * 2.4;
                                unsafe {
                                    ctx.FillEllipse(
                                        &D2D1_ELLIPSE {
                                            point: D2D_POINT_2F { x, y },
                                            radiusX: dot_r,
                                            radiusY: dot_r,
                                        },
                                        brush,
                                    );
                                }
                            }
                            x += step;
                        }
                        y += step * 0.88;
                        row += 1;
                    }
                });
            }

            let inner_rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(frame.inset(4.5)),
                radiusX: 3.0,
                radiusY: 3.0,
            };
            let comic_ink = if crate::contrast::relative_luminance(fill) > 0.32 {
                INK_COMIC
            } else {
                RgbaColor::new(0xF6, 0xF2, 0xE6, 0.88)
            };
            unsafe {
                brush.SetColor(&d2d_color(comic_ink.with_alpha(0.32)));
                ctx.DrawRoundedRectangle(&inner_rr, brush, 1.0, None);
                brush.SetColor(&d2d_color(comic_ink));
                ctx.DrawRoundedRectangle(&main_rr, brush, 3.0, None);
            }
        }

        WidgetVisualStyle::Tech => {
            let bevel = 12.0f32;
            let pts = build_chamfered_points(frame, bevel);
            if let Some(geom) = build_polygon_geometry(res, &pts) {
                unsafe {
                    brush.SetColor(&d2d_color(fill));
                    ctx.FillGeometry(&geom, brush, None);
                }
                if let Some(clip_geom) = build_polygon_geometry(res, &pts) {
                    with_clipped_geometry(res, frame, clip_geom, || {
                        unsafe {
                            brush.SetColor(&d2d_color(accent.with_alpha(0.065)));
                        }
                        let step = 20.0f32;
                        let mut x = frame.x + step;
                        while x < frame.x + frame.w {
                            draw_line(res, brush, x, frame.y, x, frame.y + frame.h, 0.75, None);
                            x += step;
                        }
                        let mut y = frame.y + step;
                        while y < frame.y + frame.h {
                            draw_line(res, brush, frame.x, y, frame.x + frame.w, y, 0.75, None);
                            y += step;
                        }
                        unsafe {
                            brush.SetColor(&d2d_color(accent.with_alpha(0.55)));
                        }
                        draw_line(
                            res,
                            brush,
                            frame.x + bevel + 6.0,
                            frame.y + 3.0,
                            frame.x + bevel + 44.0,
                            frame.y + 3.0,
                            2.0,
                            None,
                        );
                    });
                }
                unsafe {
                    brush.SetColor(&d2d_color(accent.with_alpha(0.42)));
                    ctx.DrawGeometry(&geom, brush, 1.2, None);
                }
                draw_tech_corner_brackets(res, brush, frame, accent);
            }
        }

        WidgetVisualStyle::Retro => {
            let r = d2d_rect(frame);
            let is_light = crate::contrast::relative_luminance(fill) > 0.35;
            let hi_outer = if is_light {
                RgbaColor::new(0xFF, 0xFF, 0xFF, 1.0)
            } else {
                RgbaColor::new(0x78, 0x7A, 0x86, 1.0)
            };
            let hi_inner = if is_light {
                RgbaColor::new(0xE8, 0xE6, 0xE0, 1.0)
            } else {
                RgbaColor::new(0x4E, 0x52, 0x60, 1.0)
            };
            let lo_inner = if is_light {
                RgbaColor::new(0x80, 0x80, 0x80, 1.0)
            } else {
                RgbaColor::new(0x16, 0x18, 0x20, 1.0)
            };
            let lo_outer = RgbaColor::new(0x28, 0x28, 0x28, 1.0);

            unsafe {
                brush.SetColor(&d2d_color(fill));
                ctx.FillRectangle(&r, brush);
                brush.SetColor(&d2d_color(accent.with_alpha(0.92)));
                ctx.FillRectangle(
                    &D2D_RECT_F {
                        left: frame.x + 3.0,
                        top: frame.y + 3.0,
                        right: frame.x + frame.w - 3.0,
                        bottom: frame.y + 7.0,
                    },
                    brush,
                );
            }
            let (x0, y0, x1, y1) = (frame.x, frame.y, frame.x + frame.w, frame.y + frame.h);
            unsafe { brush.SetColor(&d2d_color(hi_outer)); }
            draw_line(res, brush, x0, y0 + 0.5, x1, y0 + 0.5, 1.5, None);
            draw_line(res, brush, x0 + 0.5, y0, x0 + 0.5, y1, 1.5, None);
            unsafe { brush.SetColor(&d2d_color(lo_outer)); }
            draw_line(res, brush, x0, y1 - 0.5, x1, y1 - 0.5, 1.5, None);
            draw_line(res, brush, x1 - 0.5, y0, x1 - 0.5, y1, 1.5, None);
            unsafe { brush.SetColor(&d2d_color(hi_inner)); }
            draw_line(res, brush, x0 + 2.0, y0 + 2.0, x1 - 2.0, y0 + 2.0, 1.0, None);
            draw_line(res, brush, x0 + 2.0, y0 + 2.0, x0 + 2.0, y1 - 2.0, 1.0, None);
            unsafe { brush.SetColor(&d2d_color(lo_inner)); }
            draw_line(res, brush, x0 + 2.0, y1 - 2.0, x1 - 2.0, y1 - 2.0, 1.0, None);
            draw_line(res, brush, x1 - 2.0, y0 + 2.0, x1 - 2.0, y1 - 2.0, 1.0, None);
        }

        WidgetVisualStyle::Paper => {
            let r = 12.0f32;
            let shadow_rr = D2D1_ROUNDED_RECT {
                rect: d2d_rect(RectF::new(frame.x + 2.5, frame.y + 3.5, frame.w, frame.h)),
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
                RgbaColor::new(0x22, 0x1C, 0x14, 0.18),
                is_translucent,
            );
            unsafe {
                brush.SetColor(&d2d_color(fill));
                ctx.FillRoundedRectangle(&main_rr, brush);
            }

            if let Some(clip_geom) =
                build_polygon_geometry(res, &build_superellipse_points(frame, r, 0.25))
            {
                let is_light = crate::contrast::relative_luminance(fill) > 0.4;
                let dot_col = if is_light {
                    RgbaColor::new(0x4A, 0x42, 0x38, 0.14)
                } else {
                    RgbaColor::new(0xF5, 0xF0, 0xE4, 0.11)
                };
                with_clipped_geometry(res, frame, clip_geom, || {
                    unsafe { brush.SetColor(&d2d_color(dot_col)); }
                    let step = 14.0f32;
                    let mut y = frame.y + 14.0;
                    while y < frame.y + frame.h - 6.0 {
                        let mut x = frame.x + 14.0;
                        while x < frame.x + frame.w - 6.0 {
                            unsafe {
                                ctx.FillEllipse(
                                    &D2D1_ELLIPSE {
                                        point: D2D_POINT_2F { x, y },
                                        radiusX: 0.95,
                                        radiusY: 0.95,
                                    },
                                    brush,
                                );
                            }
                            x += step;
                        }
                        y += step;
                    }
                    unsafe { brush.SetColor(&d2d_color(accent.with_alpha(0.24))); }
                    draw_line(
                        res,
                        brush,
                        frame.x + 7.5,
                        frame.y + 8.0,
                        frame.x + 7.5,
                        frame.y + frame.h - 8.0,
                        1.0,
                        None,
                    );
                });
            }

            let border_col = if crate::contrast::relative_luminance(fill) > 0.4 {
                RgbaColor::new(0x3A, 0x33, 0x2A, 0.28)
            } else {
                RgbaColor::new(0xF5, 0xF0, 0xE4, 0.20)
            };
            unsafe {
                brush.SetColor(&d2d_color(border_col));
                ctx.DrawRoundedRectangle(&main_rr, brush, 1.25, None);
            }
        }

        WidgetVisualStyle::Pixel => {
            let px = 5.0f32;
            let shadow_rect = RectF::new(frame.x + px, frame.y + px, frame.w, frame.h);
            let pts = build_pixel_notched_points(frame, px);
            let main_geom = build_polygon_geometry(res, &pts);
            if let Some(sgeom) =
                build_polygon_geometry(res, &build_pixel_notched_points(shadow_rect, px))
            {
                let s_base: ID2D1Geometry = sgeom.into();
                let c_base: Option<ID2D1Geometry> = main_geom.clone().map(Into::into);
                fill_shadow_outside_card(
                    res,
                    brush,
                    &s_base,
                    c_base.as_ref(),
                    RgbaColor::new(0x05, 0x06, 0x0B, 1.0),
                    is_translucent,
                );
            }
            if let Some(geom) = main_geom {
                unsafe {
                    brush.SetColor(&d2d_color(fill));
                    ctx.FillGeometry(&geom, brush, None);
                }
                if let Some(clip_geom) = build_polygon_geometry(res, &pts) {
                    let is_light = crate::contrast::relative_luminance(fill) > 0.40;
                    let inner_frame_col = if is_light {
                        RgbaColor::new(0x2A, 0x26, 0x3D, 0.85)
                    } else {
                        RgbaColor::new(
                            fill.r.saturating_add(72),
                            fill.g.saturating_add(68),
                            fill.b.saturating_add(92),
                            1.0,
                        )
                    };
                    let lo_col = if is_light {
                        RgbaColor::new(
                            fill.r.saturating_sub(42),
                            fill.g.saturating_sub(42),
                            fill.b.saturating_sub(42),
                            0.90,
                        )
                    } else {
                        RgbaColor::new(0x0C, 0x0B, 0x16, 0.95)
                    };
                    let dither_col = accent.with_alpha(if is_light { 0.22 } else { 0.16 });
                    with_clipped_geometry(res, frame, clip_geom, || unsafe {
                        brush.SetColor(&d2d_color(inner_frame_col));
                        ctx.FillRectangle(
                            &D2D_RECT_F {
                                left: frame.x + 2.0 * px,
                                top: frame.y + 3.0,
                                right: frame.x + frame.w - 2.0 * px,
                                bottom: frame.y + 3.0 + px,
                            },
                            brush,
                        );
                        ctx.FillRectangle(
                            &D2D_RECT_F {
                                left: frame.x + 3.0,
                                top: frame.y + 2.0 * px,
                                right: frame.x + 3.0 + px,
                                bottom: frame.y + frame.h - 2.0 * px,
                            },
                            brush,
                        );
                        brush.SetColor(&d2d_color(lo_col));
                        ctx.FillRectangle(
                            &D2D_RECT_F {
                                left: frame.x + 2.0 * px,
                                top: frame.y + frame.h - 3.0 - px,
                                right: frame.x + frame.w - 2.0 * px,
                                bottom: frame.y + frame.h - 3.0,
                            },
                            brush,
                        );
                        ctx.FillRectangle(
                            &D2D_RECT_F {
                                left: frame.x + frame.w - 3.0 - px,
                                top: frame.y + 2.0 * px,
                                right: frame.x + frame.w - 3.0,
                                bottom: frame.y + frame.h - 2.0 * px,
                            },
                            brush,
                        );
                        brush.SetColor(&d2d_color(dither_col));
                        let dither_y0 = frame.y + frame.h - 3.0 - px * 3.0;
                        for row in 0..2 {
                            let y = dither_y0 + row as f32 * px;
                            let mut col_i = 0usize;
                            let mut x = frame.x + 2.0 * px;
                            while x + px <= frame.x + frame.w - 2.0 * px {
                                if (row + col_i) % 2 == 0 {
                                    ctx.FillRectangle(
                                        &D2D_RECT_F {
                                            left: x,
                                            top: y,
                                            right: x + px,
                                            bottom: y + px,
                                        },
                                        brush,
                                    );
                                }
                                x += px;
                                col_i += 1;
                            }
                        }
                        brush.SetColor(&d2d_color(accent.with_alpha(1.0)));
                        for (rx, ry) in [
                            (frame.x + px + 1.0, frame.y + px + 1.0),
                            (frame.x + frame.w - 2.0 * px - 1.0, frame.y + px + 1.0),
                            (frame.x + px + 1.0, frame.y + frame.h - 2.0 * px - 1.0),
                            (
                                frame.x + frame.w - 2.0 * px - 1.0,
                                frame.y + frame.h - 2.0 * px - 1.0,
                            ),
                        ] {
                            ctx.FillRectangle(
                                &D2D_RECT_F {
                                    left: rx,
                                    top: ry,
                                    right: rx + px,
                                    bottom: ry + px,
                                },
                                brush,
                            );
                        }
                    });
                }

                let outer_rim = if crate::contrast::relative_luminance(fill) > 0.40 {
                    RgbaColor::new(0x09, 0x0A, 0x10, 1.0)
                } else {
                    RgbaColor::new(
                        fill.r.saturating_add(92),
                        fill.g.saturating_add(88),
                        fill.b.saturating_add(118),
                        0.96,
                    )
                };
                unsafe {
                    brush.SetColor(&d2d_color(outer_rim));
                    ctx.DrawGeometry(&geom, brush, 3.0, None);
                }
            }
        }

        _ => {}
    }
}

/// Draws an 8-bit blocky pixel-art progress gauge (16 discrete square pixel blocks around the ring).
pub fn draw_pixel_progress_ring(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    cx: f32,
    cy: f32,
    radius: f32,
    stroke_width: f32,
    progress: f32,
    track_color: RgbaColor,
    fill_color: RgbaColor,
) {
    let ctx = &res.d2d_context;
    let segments = 16usize;
    let active = (progress.clamp(0.0, 1.0) * segments as f32).round() as usize;
    let block = stroke_width.clamp(3.0, 6.0);
    for i in 0..segments {
        let a =
            (i as f32 / segments as f32) * std::f32::consts::TAU - std::f32::consts::FRAC_PI_2;
        let bx = (cx + radius * a.cos() - block * 0.5).round();
        let by = (cy + radius * a.sin() - block * 0.5).round();
        let col = if i < active { fill_color } else { track_color };
        unsafe {
            brush.SetColor(&d2d_color(col));
            ctx.FillRectangle(
                &D2D_RECT_F {
                    left: bx,
                    top: by,
                    right: bx + block,
                    bottom: by + block,
                },
                brush,
            );
        }
    }
}

/// Draws an 8-bit pixel-art stepped dial & blocky hands for `AnalogClock` in Pixel mode.
#[allow(clippy::too_many_arguments)]
pub fn draw_pixel_analog_clock(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    cx: f32,
    cy: f32,
    radius: f32,
    hour_deg: f32,
    minute_deg: f32,
    second_deg: Option<f32>,
    dial_color: RgbaColor,
    hand_color: RgbaColor,
    accent_color: RgbaColor,
) {
    let ctx = &res.d2d_context;
    let is_mini = radius < 28.0;
    let px = if is_mini { 2.0 } else { 4.0 };
    let box_r = RectF::new(cx - radius, cy - radius, radius * 2.0, radius * 2.0);
    let pts = build_pixel_notched_points(box_r, px * 1.6);
    if let Some(geom) = build_polygon_geometry(res, &pts) {
        unsafe {
            brush.SetColor(&d2d_color(dial_color.with_alpha(0.10)));
            ctx.FillGeometry(&geom, brush, None);
            brush.SetColor(&d2d_color(accent_color.with_alpha(0.90)));
            ctx.DrawGeometry(&geom, brush, if is_mini { 2.0 } else { 3.0 }, None);
        }
    }
    for i in 0..12 {
        let is_cardinal = i % 3 == 0;
        let a = (i as f32) * std::f32::consts::TAU / 12.0 - std::f32::consts::FRAC_PI_2;
        let dist = radius * 0.78;
        let sz = if is_mini {
            if is_cardinal { 2.5 } else { 1.5 }
        } else if is_cardinal {
            5.0
        } else {
            3.0
        };
        let px_x = (cx + dist * a.cos() - sz * 0.5).round();
        let px_y = (cy + dist * a.sin() - sz * 0.5).round();
        unsafe {
            brush.SetColor(&d2d_color(if is_cardinal {
                accent_color
            } else {
                dial_color.with_alpha(0.65)
            }));
            ctx.FillRectangle(
                &D2D_RECT_F {
                    left: px_x,
                    top: px_y,
                    right: px_x + sz,
                    bottom: px_y + sz,
                },
                brush,
            );
        }
    }
    let draw_hand = |deg: f32, len_frac: f32, width: f32, col: RgbaColor| {
        let rad = (deg - 90.0).to_radians();
        unsafe {
            brush.SetColor(&d2d_color(col));
            ctx.DrawLine(
                D2D_POINT_2F { x: cx, y: cy },
                D2D_POINT_2F {
                    x: cx + radius * len_frac * rad.cos(),
                    y: cy + radius * len_frac * rad.sin(),
                },
                brush,
                width,
                None,
            );
        }
    };
    let scale = if is_mini { 0.65 } else { 1.0 };
    draw_hand(hour_deg, 0.48, 4.0 * scale, hand_color);
    draw_hand(minute_deg, 0.72, 3.0 * scale, hand_color);
    if let Some(sd) = second_deg {
        draw_hand(sd, 0.78, 2.0 * scale, accent_color);
    }
    let pin = if is_mini { 3.0 } else { 6.0 };
    unsafe {
        brush.SetColor(&d2d_color(accent_color));
        ctx.FillRectangle(
            &D2D_RECT_F {
                left: cx - pin * 0.5,
                top: cy - pin * 0.5,
                right: cx + pin * 0.5,
                bottom: cy + pin * 0.5,
            },
            brush,
        );
    }
}

/// Draws an 8x8 blocky pixel-art sprite for `WeatherIcon` in Pixel mode.
pub fn draw_pixel_weather_icon(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    rect: RectF,
    code: i32,
    cloud_color: RgbaColor,
    accent_color: RgbaColor,
) {
    let ctx = &res.d2d_context;
    let side = rect.w.min(rect.h);
    let cell = (side / 8.0).max(1.5);
    let ox = rect.x + (rect.w - cell * 8.0) * 0.5;
    let oy = rect.y + (rect.h - cell * 8.0) * 0.5;
    let sun_col = RgbaColor::new(0xFB, 0xBF, 0x24, 1.0);
    let rain_col = accent_color;

    let plot = |gx: usize, gy: usize, col: RgbaColor| unsafe {
        brush.SetColor(&d2d_color(col));
        ctx.FillRectangle(
            &D2D_RECT_F {
                left: ox + gx as f32 * cell,
                top: oy + gy as f32 * cell,
                right: ox + (gx + 1) as f32 * cell + 0.3,
                bottom: oy + (gy + 1) as f32 * cell + 0.3,
            },
            brush,
        );
    };

    let sprite: [&str; 8] = if code <= 1 {
        [
            "...S....",
            ".S.S..S.",
            "..SSSS..",
            "SSSSSSSS",
            "..SSSS..",
            ".S.S..S.",
            "...S....",
            "........",
        ]
    } else if code == 2 {
        [
            ".....S..",
            "...S.S.S",
            "....SSS.",
            "..CCSSS.",
            ".CCCCC..",
            "CCCCCCC.",
            ".CCCCC..",
            "........",
        ]
    } else if matches!(code, 51..=99) {
        [
            "........",
            "..CCC...",
            ".CCCCC..",
            "CCCCCCC.",
            ".CCCCC..",
            "..R.R.R.",
            ".R.R.R..",
            "........",
        ]
    } else {
        [
            "........",
            "........",
            "..CCC...",
            ".CCCCC..",
            "CCCCCCC.",
            "CCCCCCC.",
            ".CCCCC..",
            "........",
        ]
    };

    for (y, row) in sprite.iter().enumerate() {
        for (x, ch) in row.chars().enumerate() {
            match ch {
                'S' => plot(x, y, sun_col),
                'C' => plot(x, y, cloud_color),
                'R' => plot(x, y, rain_col),
                _ => {}
            }
        }
    }
}

/// Draws a 16x16 pixel-art Gili mascot sprite (island dome, dark visor, glowing pixel eyes, ocean wave).
#[allow(clippy::too_many_arguments)]
pub fn draw_pixel_gili_mascot(
    res: &D2DDeviceResources,
    brush: &ID2D1SolidColorBrush,
    rect: RectF,
    dome_color: RgbaColor,
    visor_color: RgbaColor,
    eye_color: RgbaColor,
    wave_color: RgbaColor,
    blink: bool,
    happy: bool,
    eye_dx: f32,
    wave_phase: f32,
) {
    let ctx = &res.d2d_context;
    let side = rect.w.min(rect.h);
    let cell = (side / 16.0).max(2.0);
    let ox = rect.x + (rect.w - cell * 16.0) * 0.5;
    let oy = rect.y + (rect.h - cell * 16.0) * 0.5;
    let eye_shift: isize = if eye_dx > 0.6 {
        1
    } else if eye_dx < -0.6 {
        -1
    } else {
        0
    };
    let wave_flip = (wave_phase * 1.5).sin() >= 0.0;

    let plot = |gx: usize, gy: usize, col: RgbaColor| unsafe {
        brush.SetColor(&d2d_color(col));
        ctx.FillRectangle(
            &D2D_RECT_F {
                left: ox + gx as f32 * cell,
                top: oy + gy as f32 * cell,
                right: ox + (gx + 1) as f32 * cell + 0.3,
                bottom: oy + (gy + 1) as f32 * cell + 0.3,
            },
            brush,
        );
    };

    // 16x16 island dome + dark visor base
    let body = [
        "................",
        "................",
        ".....VVVVVV.....",
        "...DDVVVVVVDD...",
        "..DDDVVVVVVDDD..",
        "..DDDVVVVVVDDD..",
        ".DDDDVVVVVVDDDD.",
        ".DDDDDVVVVDDDDD.",
        ".DDDDDDDDDDDDDD.",
        ".DDDDDDDDDDDDDD.",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
    ];
    for (y, row) in body.iter().enumerate() {
        for (x, ch) in row.chars().enumerate() {
            match ch {
                'D' => plot(x, y, dome_color),
                'V' => plot(x, y, visor_color),
                _ => {}
            }
        }
    }

    // Glowing pixel eyes inside visor (cols 5..10, rows 4..6)
    let left_eye_x = (6isize + eye_shift).clamp(5, 7) as usize;
    let right_eye_x = (9isize + eye_shift).clamp(8, 10) as usize;
    if blink {
        plot(left_eye_x, 5, eye_color);
        plot(right_eye_x, 5, eye_color);
    } else if happy {
        plot(left_eye_x, 4, eye_color);
        plot(right_eye_x, 4, eye_color);
        plot(left_eye_x.saturating_sub(1).max(5), 5, eye_color);
        plot((right_eye_x + 1).min(10), 5, eye_color);
    } else {
        plot(left_eye_x, 4, eye_color);
        plot(left_eye_x, 5, eye_color);
        plot(right_eye_x, 4, eye_color);
        plot(right_eye_x, 5, eye_color);
    }

    // Animated pixel ocean wave rows underneath the dome
    for x in 1..15 {
        let up = ((x + usize::from(wave_flip)) % 4) < 2;
        plot(x, if up { 11 } else { 12 }, wave_color);
        if (x + usize::from(!wave_flip)) % 3 == 0 {
            plot(x, 13, wave_color.with_alpha(0.55));
        }
    }
}
