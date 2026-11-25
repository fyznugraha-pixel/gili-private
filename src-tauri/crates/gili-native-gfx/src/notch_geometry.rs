use windows::core::Interface;
use windows::Win32::Graphics::Direct2D::Common::{
    D2D1_FIGURE_BEGIN_FILLED, D2D1_FIGURE_BEGIN_HOLLOW, D2D1_FIGURE_END_CLOSED,
    D2D1_FIGURE_END_OPEN, D2D_POINT_2F, D2D_SIZE_F,
};
use windows::Win32::Graphics::Direct2D::{
    ID2D1Factory1, ID2D1Geometry, ID2D1GeometrySink, D2D1_ARC_SEGMENT, D2D1_ARC_SIZE_SMALL,
    D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum NotchPosition {
    #[default]
    Bottom,
    Top,
    Left,
    Right,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
}

#[derive(Debug, Clone, Copy)]
pub struct NotchPathParams {
    pub width: f32,
    pub height: f32,
    pub ear_radius: f32,
    pub bottom_radius: f32,
    pub is_island: bool,
    pub position: NotchPosition,
    pub dpr: f32,
}

#[derive(Debug, Clone, Copy)]
pub struct NotchSurfaceMetrics {
    pub total_w: f32,
    pub total_h: f32,
    pub offset_left: f32,
    pub offset_top: f32,
    pub body_left: f32,
    pub body_top: f32,
    pub re: f32,
    pub rb: f32,
}

pub fn snap_to_physical_pixel(value: f32, dpr: f32) -> f32 {
    let scale = if dpr > 0.0 { dpr } else { 1.0 };
    let snapped = (value * scale).round() / scale;
    if snapped == 0.0 { 0.0 } else { snapped }
}

/// Exact Rust port of `src/utils/notchGeometry.ts::getNotchSurfaceMetrics`.
pub fn get_notch_surface_metrics(params: NotchPathParams) -> NotchSurfaceMetrics {
    let dpr = if params.dpr > 0.0 { params.dpr } else { 1.0 };
    let w = snap_to_physical_pixel(params.width.max(0.0), dpr);
    let h = snap_to_physical_pixel(params.height.max(0.0), dpr);
    let rb = snap_to_physical_pixel(params.bottom_radius.max(0.0).min(h * 0.5).min(w * 0.5), dpr);

    let is_side = matches!(params.position, NotchPosition::Left | NotchPosition::Right);
    let max_re_along_wall = if is_side { (w - rb).max(0.0) } else { (h - rb).max(0.0) };
    let max_re = if (is_side && h > 0.0) || (!is_side && w > 0.0) { 48.0 } else { 0.0 };
    let re = if params.is_island {
        0.0
    } else {
        snap_to_physical_pixel(params.ear_radius.max(0.0).min(max_re_along_wall).min(max_re), dpr)
    };

    match params.position {
        NotchPosition::Left | NotchPosition::Right => NotchSurfaceMetrics {
            total_w: w,
            total_h: snap_to_physical_pixel(h + 2.0 * re, dpr),
            offset_left: 0.0,
            offset_top: snap_to_physical_pixel(-re, dpr),
            body_left: 0.0,
            body_top: re,
            re,
            rb,
        },
        NotchPosition::TopLeft | NotchPosition::BottomLeft => NotchSurfaceMetrics {
            total_w: snap_to_physical_pixel(w + re, dpr),
            total_h: h,
            offset_left: 0.0,
            offset_top: 0.0,
            body_left: 0.0,
            body_top: 0.0,
            re,
            rb,
        },
        NotchPosition::TopRight | NotchPosition::BottomRight => NotchSurfaceMetrics {
            total_w: snap_to_physical_pixel(w + re, dpr),
            total_h: h,
            offset_left: snap_to_physical_pixel(-re, dpr),
            offset_top: 0.0,
            body_left: re,
            body_top: 0.0,
            re,
            rb,
        },
        NotchPosition::Top | NotchPosition::Bottom => NotchSurfaceMetrics {
            total_w: snap_to_physical_pixel(w + 2.0 * re, dpr),
            total_h: h,
            offset_left: snap_to_physical_pixel(-re, dpr),
            offset_top: 0.0,
            body_left: re,
            body_top: 0.0,
            re,
            rb,
        },
    }
}

fn pt(ox: f32, oy: f32, x: f32, y: f32) -> D2D_POINT_2F {
    D2D_POINT_2F { x: ox + x, y: oy + y }
}

unsafe fn add_arc(sink: &ID2D1GeometrySink, ox: f32, oy: f32, x: f32, y: f32, r: f32, cw: bool) {
    if r <= 0.0 {
        sink.AddLine(pt(ox, oy, x, y));
        return;
    }
    sink.AddArc(&D2D1_ARC_SEGMENT {
        point: pt(ox, oy, x, y),
        size: D2D_SIZE_F { width: r, height: r },
        rotationAngle: 0.0,
        sweepDirection: if cw {
            D2D1_SWEEP_DIRECTION_CLOCKWISE
        } else {
            D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE
        },
        arcSize: D2D1_ARC_SIZE_SMALL,
    });
}

/// Builds a closed Direct2D path geometry for the unified notch/dock surface (body + concave ears),
/// translated by `(origin_x, origin_y)` where `(origin_x, origin_y)` is the top-left of the surface metrics box.
pub fn build_notch_fill_geometry(
    factory: &ID2D1Factory1,
    origin_x: f32,
    origin_y: f32,
    params: NotchPathParams,
) -> Option<ID2D1Geometry> {
    build_notch_geometry_internal(factory, origin_x, origin_y, params, true)
}

/// Builds an open Direct2D path geometry outlining only the exposed (non-bezel) perimeter of the anchored notch/dock.
pub fn build_notch_outline_geometry(
    factory: &ID2D1Factory1,
    origin_x: f32,
    origin_y: f32,
    params: NotchPathParams,
) -> Option<ID2D1Geometry> {
    build_notch_geometry_internal(factory, origin_x, origin_y, params, false)
}

fn build_notch_geometry_internal(
    factory: &ID2D1Factory1,
    ox: f32,
    oy: f32,
    params: NotchPathParams,
    closed_fill: bool,
) -> Option<ID2D1Geometry> {
    if params.width <= 0.0 || params.height <= 0.0 {
        return None;
    }
    let dpr = if params.dpr > 0.0 { params.dpr } else { 1.0 };
    let w = snap_to_physical_pixel(params.width, dpr);
    let h = snap_to_physical_pixel(params.height, dpr);
    let m = get_notch_surface_metrics(params);
    let body_right = snap_to_physical_pixel(m.body_left + w, dpr);
    let body_bottom = snap_to_physical_pixel(m.body_top + h, dpr);
    let re = m.re;
    let rb = m.rb;

    unsafe {
        let geo = factory.CreatePathGeometry().ok()?;
        let sink = geo.Open().ok()?;
        let begin = if closed_fill {
            D2D1_FIGURE_BEGIN_FILLED
        } else {
            D2D1_FIGURE_BEGIN_HOLLOW
        };

        match params.position {
            NotchPosition::Bottom => {
                if closed_fill {
                    sink.BeginFigure(pt(ox, oy, 0.0, h), begin);
                    sink.AddLine(pt(ox, oy, m.total_w, h));
                } else {
                    sink.BeginFigure(pt(ox, oy, m.total_w, h), begin);
                }
                if re > 0.0 {
                    add_arc(&sink, ox, oy, body_right, h - re, re, true);
                }
                sink.AddLine(pt(ox, oy, body_right, rb));
                add_arc(&sink, ox, oy, body_right - rb, 0.0, rb, false);
                sink.AddLine(pt(ox, oy, m.body_left + rb, 0.0));
                add_arc(&sink, ox, oy, m.body_left, rb, rb, false);
                sink.AddLine(pt(ox, oy, m.body_left, h - re));
                if re > 0.0 {
                    add_arc(&sink, ox, oy, 0.0, h, re, true);
                } else {
                    sink.AddLine(pt(ox, oy, 0.0, h));
                }
            }
            NotchPosition::Top => {
                if closed_fill {
                    sink.BeginFigure(pt(ox, oy, 0.0, 0.0), begin);
                    sink.AddLine(pt(ox, oy, m.total_w, 0.0));
                } else {
                    sink.BeginFigure(pt(ox, oy, m.total_w, 0.0), begin);
                }
                if re > 0.0 {
                    add_arc(&sink, ox, oy, body_right, re, re, false);
                }
                sink.AddLine(pt(ox, oy, body_right, h - rb));
                add_arc(&sink, ox, oy, body_right - rb, h, rb, true);
                sink.AddLine(pt(ox, oy, m.body_left + rb, h));
                add_arc(&sink, ox, oy, m.body_left, h - rb, rb, true);
                sink.AddLine(pt(ox, oy, m.body_left, re));
                if re > 0.0 {
                    add_arc(&sink, ox, oy, 0.0, 0.0, re, false);
                } else {
                    sink.AddLine(pt(ox, oy, 0.0, 0.0));
                }
            }
            NotchPosition::Left => {
                sink.BeginFigure(pt(ox, oy, 0.0, 0.0), begin);
                if re > 0.0 {
                    add_arc(&sink, ox, oy, re, m.body_top, re, false);
                }
                sink.AddLine(pt(ox, oy, w - rb, m.body_top));
                add_arc(&sink, ox, oy, w, m.body_top + rb, rb, true);
                sink.AddLine(pt(ox, oy, w, body_bottom - rb));
                add_arc(&sink, ox, oy, w - rb, body_bottom, rb, true);
                sink.AddLine(pt(ox, oy, re, body_bottom));
                if re > 0.0 {
                    add_arc(&sink, ox, oy, 0.0, m.total_h, re, false);
                } else {
                    sink.AddLine(pt(ox, oy, 0.0, h));
                }
            }
            NotchPosition::Right => {
                sink.BeginFigure(pt(ox, oy, w, 0.0), begin);
                if re > 0.0 {
                    add_arc(&sink, ox, oy, w - re, m.body_top, re, true);
                }
                sink.AddLine(pt(ox, oy, rb, m.body_top));
                add_arc(&sink, ox, oy, 0.0, m.body_top + rb, rb, false);
                sink.AddLine(pt(ox, oy, 0.0, body_bottom - rb));
                add_arc(&sink, ox, oy, rb, body_bottom, rb, false);
                sink.AddLine(pt(ox, oy, w - re, body_bottom));
                if re > 0.0 {
                    add_arc(&sink, ox, oy, w, m.total_h, re, true);
                } else {
                    sink.AddLine(pt(ox, oy, w, h));
                }
            }
            _ => {
                // Fallback rounded rect for corner positions aligned to body_left..body_right
                sink.BeginFigure(pt(ox, oy, m.body_left + rb, 0.0), begin);
                sink.AddLine(pt(ox, oy, body_right - rb, 0.0));
                add_arc(&sink, ox, oy, body_right, rb, rb, true);
                sink.AddLine(pt(ox, oy, body_right, h - rb));
                add_arc(&sink, ox, oy, body_right - rb, h, rb, true);
                sink.AddLine(pt(ox, oy, m.body_left + rb, h));
                add_arc(&sink, ox, oy, m.body_left, h - rb, rb, true);
                sink.AddLine(pt(ox, oy, m.body_left, rb));
                add_arc(&sink, ox, oy, m.body_left + rb, 0.0, rb, true);
            }
        }

        sink.EndFigure(if closed_fill {
            D2D1_FIGURE_END_CLOSED
        } else {
            D2D1_FIGURE_END_OPEN
        });
        sink.Close().ok()?;
        geo.cast().ok()
    }
}
