use windows::core::{Interface, Result};
use windows::Foundation::Numerics::Matrix3x2;
use windows::Win32::Graphics::Direct2D::Common::{
    D2D1_FIGURE_BEGIN_FILLED, D2D1_FIGURE_END_CLOSED, D2D1_GRADIENT_STOP, D2D_POINT_2F, D2D_SIZE_F,
};
use windows::Win32::Graphics::Direct2D::{
    ID2D1Factory, ID2D1Geometry, ID2D1GradientStopCollection1, ID2D1PathGeometry,
    ID2D1SolidColorBrush, ID2D1StrokeStyle, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1_ARC_SEGMENT,
    D2D1_ARC_SIZE_SMALL, D2D1_BUFFER_PRECISION_8BPC_UNORM, D2D1_CAP_STYLE_ROUND,
    D2D1_COLOR_INTERPOLATION_MODE_PREMULTIPLIED, D2D1_COLOR_SPACE_SRGB, D2D1_DASH_STYLE_SOLID,
    D2D1_ELLIPSE, D2D1_EXTEND_MODE_CLAMP, D2D1_LAYER_OPTIONS1_NONE, D2D1_LAYER_PARAMETERS1,
    D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES, D2D1_LINE_JOIN_ROUND,
    D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES, D2D1_STROKE_STYLE_PROPERTIES,
    D2D1_SWEEP_DIRECTION_CLOCKWISE,
};

use super::primitives::{RectF, Rgba};
use super::surface::D2dCompositionSurface;

impl D2dCompositionSurface {
    pub fn draw_rounded_rect(
        &self,
        rect: RectF,
        radius: f32,
        fill: Option<Rgba>,
        stroke: Option<(Rgba, f32)>,
    ) {
        let rr = rect.to_rounded_rect(radius);
        unsafe {
            if let Some(b) = fill.and_then(|c| self.solid_brush(c)) {
                self.d2d_ctx.FillRoundedRectangle(&rr, &b);
            }
            if let Some((c, w)) = stroke.filter(|(_, w)| *w > 0.0) {
                if let Some(b) = self.solid_brush(c) {
                    self.d2d_ctx.DrawRoundedRectangle(&rr, &b, w, None);
                }
            }
        }
    }

    #[allow(clippy::too_many_arguments)]
    pub fn draw_line(
        &self,
        x1: f32,
        y1: f32,
        x2: f32,
        y2: f32,
        color: Rgba,
        width: f32,
        round_cap: bool,
    ) {
        let style = if round_cap {
            self.create_round_stroke_style().ok()
        } else {
            None
        };
        if let Some(b) = self.solid_brush(color) {
            unsafe {
                self.d2d_ctx.DrawLine(
                    D2D_POINT_2F { x: x1, y: y1 },
                    D2D_POINT_2F { x: x2, y: y2 },
                    &b,
                    width,
                    style.as_ref(),
                );
            }
        }
    }

    pub fn draw_ellipse(
        &self,
        cx: f32,
        cy: f32,
        rx: f32,
        ry: f32,
        fill: Option<Rgba>,
        stroke: Option<(Rgba, f32)>,
    ) {
        let ellipse = D2D1_ELLIPSE {
            point: D2D_POINT_2F { x: cx, y: cy },
            radiusX: rx,
            radiusY: ry,
        };
        unsafe {
            if let Some(b) = fill.and_then(|c| self.solid_brush(c)) {
                self.d2d_ctx.FillEllipse(&ellipse, &b);
            }
            if let Some((c, w)) = stroke.filter(|(_, w)| *w > 0.0) {
                if let Some(b) = self.solid_brush(c) {
                    self.d2d_ctx.DrawEllipse(&ellipse, &b, w, None);
                }
            }
        }
    }

    pub fn build_rounded_path(
        &self,
        rect: RectF,
        tl: f32,
        tr: f32,
        br: f32,
        bl: f32,
    ) -> Result<ID2D1PathGeometry> {
        let max_r = (rect.w.min(rect.h) * 0.5).max(0.0);
        let (tl, tr, br, bl) = (
            tl.clamp(0.0, max_r),
            tr.clamp(0.0, max_r),
            br.clamp(0.0, max_r),
            bl.clamp(0.0, max_r),
        );
        let (l, t, r, b) = (rect.x, rect.y, rect.x + rect.w, rect.y + rect.h);
        let base: &ID2D1Factory = self.factory();
        unsafe {
            let path = base.CreatePathGeometry()?;
            let sink = path.Open()?;
            sink.BeginFigure(D2D_POINT_2F { x: l + tl, y: t }, D2D1_FIGURE_BEGIN_FILLED);
            sink.AddLine(D2D_POINT_2F { x: r - tr, y: t });
            if tr > 0.0 {
                sink.AddArc(&arc_cw(r, t + tr, tr));
            }
            sink.AddLine(D2D_POINT_2F { x: r, y: b - br });
            if br > 0.0 {
                sink.AddArc(&arc_cw(r - br, b, br));
            }
            sink.AddLine(D2D_POINT_2F { x: l + bl, y: b });
            if bl > 0.0 {
                sink.AddArc(&arc_cw(l, b - bl, bl));
            }
            sink.AddLine(D2D_POINT_2F { x: l, y: t + tl });
            if tl > 0.0 {
                sink.AddArc(&arc_cw(l + tl, t, tl));
            }
            sink.EndFigure(D2D1_FIGURE_END_CLOSED);
            sink.Close()?;
            Ok(path)
        }
    }

    pub fn fill_geometry(&self, geom: &ID2D1Geometry, color: Rgba) {
        if let Some(b) = self.solid_brush(color) {
            unsafe {
                self.d2d_ctx.FillGeometry(geom, &b, None);
            }
        }
    }

    pub fn stroke_geometry(
        &self,
        geom: &ID2D1Geometry,
        color: Rgba,
        width: f32,
        stroke_style: Option<&ID2D1StrokeStyle>,
    ) {
        if let Some(b) = self.solid_brush(color) {
            unsafe {
                self.d2d_ctx.DrawGeometry(geom, &b, width, stroke_style);
            }
        }
    }

    pub fn fill_linear_gradient_geometry(
        &self,
        geom: &ID2D1Geometry,
        start: (f32, f32),
        end: (f32, f32),
        stops: &[(f32, Rgba)],
    ) {
        let Some(coll) = self.create_stop_collection(stops) else {
            return;
        };
        let props = D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES {
            startPoint: D2D_POINT_2F {
                x: start.0,
                y: start.1,
            },
            endPoint: D2D_POINT_2F { x: end.0, y: end.1 },
        };
        unsafe {
            if let Ok(b) = self.d2d_ctx.CreateLinearGradientBrush(&props, None, &coll) {
                self.d2d_ctx.FillGeometry(geom, &b, None);
            }
        }
    }

    pub fn fill_radial_glow(&self, cx: f32, cy: f32, rx: f32, ry: f32, inner: Rgba, outer: Rgba) {
        let Some(coll) = self.create_stop_collection(&[(0.0, inner), (1.0, outer)]) else {
            return;
        };
        let props = D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES {
            center: D2D_POINT_2F { x: cx, y: cy },
            gradientOriginOffset: D2D_POINT_2F { x: 0.0, y: 0.0 },
            radiusX: rx,
            radiusY: ry,
        };
        let ellipse = D2D1_ELLIPSE {
            point: D2D_POINT_2F { x: cx, y: cy },
            radiusX: rx,
            radiusY: ry,
        };
        unsafe {
            if let Ok(b) = self.d2d_ctx.CreateRadialGradientBrush(&props, None, &coll) {
                self.d2d_ctx.FillEllipse(&ellipse, &b);
            }
        }
    }

    pub fn create_round_stroke_style(&self) -> Result<ID2D1StrokeStyle> {
        let props = D2D1_STROKE_STYLE_PROPERTIES {
            startCap: D2D1_CAP_STYLE_ROUND,
            endCap: D2D1_CAP_STYLE_ROUND,
            dashCap: D2D1_CAP_STYLE_ROUND,
            lineJoin: D2D1_LINE_JOIN_ROUND,
            miterLimit: 2.0,
            dashStyle: D2D1_DASH_STYLE_SOLID,
            dashOffset: 0.0,
        };
        let base: &ID2D1Factory = self.factory();
        unsafe { base.CreateStrokeStyle(&props, None) }
    }

    pub fn push_rounded_clip(&self, rect: RectF, radius: f32) {
        let base: &ID2D1Factory = self.factory();
        unsafe {
            let Ok(geom) = base.CreateRoundedRectangleGeometry(&rect.to_rounded_rect(radius))
            else {
                return;
            };
            let Ok(mask) = geom.cast::<ID2D1Geometry>() else {
                return;
            };
            let params = D2D1_LAYER_PARAMETERS1 {
                contentBounds: rect.to_d2d_rect(),
                geometricMask: std::mem::ManuallyDrop::new(Some(mask)),
                maskAntialiasMode: D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                maskTransform: Matrix3x2::identity(),
                opacity: 1.0,
                opacityBrush: std::mem::ManuallyDrop::new(None),
                layerOptions: D2D1_LAYER_OPTIONS1_NONE,
            };
            self.d2d_ctx.PushLayer(&params, None);
        }
    }

    pub fn pop_clip(&self) {
        unsafe {
            self.d2d_ctx.PopLayer();
        }
    }

    fn solid_brush(&self, color: Rgba) -> Option<ID2D1SolidColorBrush> {
        unsafe {
            self.d2d_ctx
                .CreateSolidColorBrush(&color.to_d2d(), None)
                .ok()
        }
    }

    fn create_stop_collection(
        &self,
        stops: &[(f32, Rgba)],
    ) -> Option<ID2D1GradientStopCollection1> {
        if stops.is_empty() {
            return None;
        }
        let d2d_stops: Vec<D2D1_GRADIENT_STOP> = stops
            .iter()
            .map(|(p, c)| D2D1_GRADIENT_STOP {
                position: *p,
                color: c.to_d2d(),
            })
            .collect();
        unsafe {
            self.d2d_ctx
                .CreateGradientStopCollection(
                    &d2d_stops,
                    D2D1_COLOR_SPACE_SRGB,
                    D2D1_COLOR_SPACE_SRGB,
                    D2D1_BUFFER_PRECISION_8BPC_UNORM,
                    D2D1_EXTEND_MODE_CLAMP,
                    D2D1_COLOR_INTERPOLATION_MODE_PREMULTIPLIED,
                )
                .ok()
        }
    }
}

fn arc_cw(x: f32, y: f32, r: f32) -> D2D1_ARC_SEGMENT {
    D2D1_ARC_SEGMENT {
        point: D2D_POINT_2F { x, y },
        size: D2D_SIZE_F {
            width: r,
            height: r,
        },
        rotationAngle: 0.0,
        sweepDirection: D2D1_SWEEP_DIRECTION_CLOCKWISE,
        arcSize: D2D1_ARC_SIZE_SMALL,
    }
}
