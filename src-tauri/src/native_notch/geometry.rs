use windows::core::Interface;
use windows::Win32::Graphics::Direct2D::Common::{
    D2D1_FIGURE_BEGIN_FILLED, D2D1_FIGURE_END_CLOSED, D2D_POINT_2F, D2D_SIZE_F,
};
use windows::Win32::Graphics::Direct2D::{
    ID2D1Factory1, ID2D1Geometry, ID2D1GeometrySink, D2D1_ARC_SEGMENT, D2D1_ARC_SIZE_SMALL,
    D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
};

use crate::native_d2d::RectF;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum NotchAnchorPos {
    Top, TopLeft, TopRight, Left, Right, BottomLeft, Bottom, BottomRight,
}

impl NotchAnchorPos {
    pub fn parse(raw: &str) -> Self {
        match raw.trim().to_ascii_lowercase().as_str() {
            "top-left" | "top_left" => Self::TopLeft,
            "top-right" | "top_right" => Self::TopRight,
            "left" => Self::Left,
            "right" => Self::Right,
            "bottom-left" | "bottom_left" => Self::BottomLeft,
            "bottom" => Self::Bottom,
            "bottom-right" | "bottom_right" => Self::BottomRight,
            _ => Self::Top,
        }
    }

    pub fn is_bottom(self) -> bool { matches!(self, Self::Bottom | Self::BottomLeft | Self::BottomRight) }
    pub fn is_left(self) -> bool { matches!(self, Self::Left | Self::TopLeft | Self::BottomLeft) }
    pub fn is_right(self) -> bool { matches!(self, Self::Right | Self::TopRight | Self::BottomRight) }
    pub fn is_side_center(self) -> bool { matches!(self, Self::Left | Self::Right) }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum NotchShape { Notch, Island }

impl NotchShape {
    pub fn parse(raw: &str) -> Self {
        if raw.trim().eq_ignore_ascii_case("island") { Self::Island } else { Self::Notch }
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct NotchSurfaceMetrics {
    pub total_w: f32, pub total_h: f32,
    pub body_left: f32, pub body_top: f32, pub body_w: f32, pub body_h: f32,
    pub re: f32, pub rb: f32, pub rt: f32,
    pub is_island: bool, pub pos: NotchAnchorPos,
}

impl NotchSurfaceMetrics {
    pub fn body_rect(&self) -> RectF { RectF::new(self.body_left, self.body_top, self.body_w, self.body_h) }
}

pub fn compute_surface_metrics(
    width: f32, height: f32, ear_radius: f32, bottom_radius: f32, top_radius: f32,
    shape: NotchShape, pos: NotchAnchorPos,
) -> NotchSurfaceMetrics {
    let (w, h) = (width.max(1.0), height.max(1.0));
    let half_min = (w * 0.5).min(h * 0.5);
    let rb = bottom_radius.clamp(0.0, half_min);
    if shape == NotchShape::Island {
        return NotchSurfaceMetrics {
            total_w: w, total_h: h, body_left: 0.0, body_top: 0.0, body_w: w, body_h: h,
            re: 0.0, rb, rt: top_radius.clamp(0.0, half_min), is_island: true, pos,
        };
    }
    let max_along = if pos.is_side_center() { (w - rb).max(0.0) } else { (h - rb).max(0.0) };
    let re = ear_radius.clamp(0.0, max_along.min(48.0));
    let (total_w, total_h, body_left, body_top) = match pos {
        NotchAnchorPos::Left | NotchAnchorPos::Right => (w, h + 2.0 * re, 0.0, re),
        NotchAnchorPos::TopLeft | NotchAnchorPos::BottomLeft => (w + re, h, 0.0, 0.0),
        NotchAnchorPos::TopRight | NotchAnchorPos::BottomRight => (w + re, h, re, 0.0),
        NotchAnchorPos::Top | NotchAnchorPos::Bottom => (w + 2.0 * re, h, re, 0.0),
    };
    NotchSurfaceMetrics {
        total_w, total_h, body_left, body_top, body_w: w, body_h: h,
        re, rb, rt: 0.0, is_island: false, pos,
    }
}

#[inline]
fn pt(x: f32, y: f32) -> D2D_POINT_2F { D2D_POINT_2F { x, y } }

#[inline]
unsafe fn arc_to(sink: &ID2D1GeometrySink, x: f32, y: f32, r: f32, cw: bool) {
    if r <= 0.05 { sink.AddLine(pt(x, y)); return; }
    sink.AddArc(&D2D1_ARC_SEGMENT {
        point: pt(x, y), size: D2D_SIZE_F { width: r, height: r }, rotationAngle: 0.0,
        sweepDirection: if cw { D2D1_SWEEP_DIRECTION_CLOCKWISE } else { D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE },
        arcSize: D2D1_ARC_SIZE_SMALL,
    });
}

#[inline]
unsafe fn line_arc(sink: &ID2D1GeometrySink, lx: f32, ly: f32, ax: f32, ay: f32, r: f32, cw: bool) {
    sink.AddLine(pt(lx, ly));
    arc_to(sink, ax, ay, r, cw);
}

pub fn build_notch_path_geometry(factory: &ID2D1Factory1, m: &NotchSurfaceMetrics) -> Option<ID2D1Geometry> {
    let path = unsafe { factory.CreatePathGeometry().ok()? };
    unsafe {
        let sink = path.Open().ok()?;
        let (w, h, tw, th) = (m.body_w, m.body_h, m.total_w, m.total_h);
        let (bl, bt, br, bb) = (m.body_left, m.body_top, m.body_left + w, m.body_top + h);
        let (re, rb, rt) = (m.re, m.rb, m.rt);
        if m.is_island {
            sink.BeginFigure(pt(rt, 0.0), D2D1_FIGURE_BEGIN_FILLED);
            line_arc(&sink, w - rt, 0.0, w, rt, rt, true);
            line_arc(&sink, w, h - rb, w - rb, h, rb, true);
            line_arc(&sink, rb, h, 0.0, h - rb, rb, true);
            line_arc(&sink, 0.0, rt, rt, 0.0, rt, true);
        } else {
            match m.pos {
                NotchAnchorPos::Left => {
                    sink.BeginFigure(pt(0.0, 0.0), D2D1_FIGURE_BEGIN_FILLED);
                    arc_to(&sink, re, bt, re, false);
                    line_arc(&sink, w - rb, bt, w, bt + rb, rb, true);
                    line_arc(&sink, w, bb - rb, w - rb, bb, rb, true);
                    line_arc(&sink, re, bb, 0.0, th, re, false);
                }
                NotchAnchorPos::Right => {
                    sink.BeginFigure(pt(w, 0.0), D2D1_FIGURE_BEGIN_FILLED);
                    arc_to(&sink, w - re, bt, re, true);
                    line_arc(&sink, rb, bt, 0.0, bt + rb, rb, false);
                    line_arc(&sink, 0.0, bb - rb, rb, bb, rb, false);
                    line_arc(&sink, w - re, bb, w, th, re, true);
                }
                NotchAnchorPos::TopLeft => {
                    sink.BeginFigure(pt(0.0, 0.0), D2D1_FIGURE_BEGIN_FILLED);
                    line_arc(&sink, tw, 0.0, br, re, re, false);
                    line_arc(&sink, br, h - rb, br - rb, h, rb, true);
                    line_arc(&sink, rb, h, 0.0, h - rb, rb, true);
                }
                NotchAnchorPos::TopRight => {
                    sink.BeginFigure(pt(0.0, 0.0), D2D1_FIGURE_BEGIN_FILLED);
                    sink.AddLine(pt(tw, 0.0));
                    line_arc(&sink, tw, h - rb, tw - rb, h, rb, true);
                    line_arc(&sink, bl + rb, h, bl, h - rb, rb, true);
                    line_arc(&sink, bl, re, 0.0, 0.0, re, false);
                }
                NotchAnchorPos::BottomLeft => {
                    sink.BeginFigure(pt(0.0, h), D2D1_FIGURE_BEGIN_FILLED);
                    line_arc(&sink, tw, h, br, h - re, re, true);
                    line_arc(&sink, br, rb, br - rb, 0.0, rb, false);
                    line_arc(&sink, rb, 0.0, 0.0, rb, rb, false);
                }
                NotchAnchorPos::BottomRight => {
                    sink.BeginFigure(pt(0.0, h), D2D1_FIGURE_BEGIN_FILLED);
                    sink.AddLine(pt(tw, h));
                    line_arc(&sink, tw, rb, tw - rb, 0.0, rb, false);
                    line_arc(&sink, bl + rb, 0.0, bl, rb, rb, false);
                    line_arc(&sink, bl, h - re, 0.0, h, re, true);
                }
                NotchAnchorPos::Top => {
                    sink.BeginFigure(pt(0.0, 0.0), D2D1_FIGURE_BEGIN_FILLED);
                    line_arc(&sink, tw, 0.0, br, re, re, false);
                    line_arc(&sink, br, h - rb, br - rb, h, rb, true);
                    line_arc(&sink, bl + rb, h, bl, h - rb, rb, true);
                    line_arc(&sink, bl, re, 0.0, 0.0, re, false);
                }
                NotchAnchorPos::Bottom => {
                    sink.BeginFigure(pt(0.0, h), D2D1_FIGURE_BEGIN_FILLED);
                    line_arc(&sink, tw, h, br, h - re, re, true);
                    line_arc(&sink, br, rb, br - rb, 0.0, rb, false);
                    line_arc(&sink, bl + rb, 0.0, bl, rb, rb, false);
                    line_arc(&sink, bl, h - re, 0.0, h, re, true);
                }
            }
        }
        sink.EndFigure(D2D1_FIGURE_END_CLOSED);
        sink.Close().ok()?;
        path.cast::<ID2D1Geometry>().ok()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn surface_metrics_cover_notch_island_and_edges() {
        let top = compute_surface_metrics(200.0, 32.0, 14.0, 12.0, 0.0, NotchShape::Notch, NotchAnchorPos::Top);
        assert_eq!((top.total_w, top.total_h, top.body_left), (228.0, 32.0, 14.0));
        let left = compute_surface_metrics(72.0, 96.0, 14.0, 12.0, 0.0, NotchShape::Notch, NotchAnchorPos::Left);
        assert_eq!((left.total_w, left.total_h, left.body_top), (72.0, 124.0, 14.0));
        let isl = compute_surface_metrics(200.0, 32.0, 14.0, 16.0, 16.0, NotchShape::Island, NotchAnchorPos::TopRight);
        assert_eq!((isl.total_w, isl.total_h, isl.re, isl.rt), (200.0, 32.0, 0.0, 16.0));
        assert_eq!(NotchAnchorPos::parse("bottom_right"), NotchAnchorPos::BottomRight);
    }
}
