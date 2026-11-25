use crate::device::GfxDevice;
use crate::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};
use gili_core::color::RgbaColor;
use windows::core::{Interface, HSTRING, PCWSTR};
use windows::Foundation::Numerics::Matrix3x2;
use windows::Win32::Graphics::Direct2D::Common::{
    D2D1_ALPHA_MODE_PREMULTIPLIED, D2D1_COLOR_F, D2D1_FIGURE_BEGIN_FILLED,
    D2D1_FIGURE_BEGIN_HOLLOW, D2D1_FIGURE_END_CLOSED, D2D1_FIGURE_END_OPEN, D2D1_GRADIENT_STOP,
    D2D1_PIXEL_FORMAT, D2D_POINT_2F, D2D_RECT_F, D2D_SIZE_F, D2D_SIZE_U,
};
use windows::Win32::Graphics::Direct2D::{
    ID2D1Brush, ID2D1Factory1, ID2D1Geometry, ID2D1StrokeStyle1, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
    D2D1_ARC_SEGMENT, D2D1_ARC_SIZE_LARGE, D2D1_ARC_SIZE_SMALL, D2D1_BITMAP_BRUSH_PROPERTIES1,
    D2D1_BITMAP_PROPERTIES1, D2D1_BUFFER_PRECISION_8BPC_UNORM, D2D1_CAP_STYLE_FLAT,
    D2D1_CAP_STYLE_ROUND, D2D1_COLOR_INTERPOLATION_MODE_STRAIGHT, D2D1_COLOR_SPACE_SRGB,
    D2D1_COMBINE_MODE_EXCLUDE, D2D1_DRAW_TEXT_OPTIONS_CLIP,
    D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT, D2D1_ELLIPSE, D2D1_EXTEND_MODE_CLAMP,
    D2D1_EXTEND_MODE_WRAP, D2D1_INTERPOLATION_MODE_LINEAR, D2D1_LAYER_OPTIONS1_NONE,
    D2D1_LAYER_PARAMETERS1, D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES, D2D1_LINE_JOIN_ROUND,
    D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES, D2D1_ROUNDED_RECT, D2D1_STROKE_STYLE_PROPERTIES1,
    D2D1_STROKE_TRANSFORM_TYPE_NORMAL, D2D1_SWEEP_DIRECTION_CLOCKWISE,
};
use windows::Win32::Graphics::Dxgi::Common::DXGI_FORMAT_B8G8R8A8_UNORM;
use windows::Win32::Graphics::DirectWrite::{
    IDWriteFontCollection, IDWriteTextLayout, IDWriteTextLayout1, DWRITE_FONT_FEATURE,
    DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL,
    DWRITE_FONT_WEIGHT, DWRITE_LINE_METRICS, DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
    DWRITE_PARAGRAPH_ALIGNMENT_FAR, DWRITE_PARAGRAPH_ALIGNMENT_NEAR, DWRITE_TEXT_ALIGNMENT_CENTER,
    DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_TEXT_METRICS,
    DWRITE_TEXT_RANGE, DWRITE_TRIMMING, DWRITE_TRIMMING_GRANULARITY_CHARACTER,
    DWRITE_WORD_WRAPPING_NO_WRAP, DWRITE_WORD_WRAPPING_WRAP,
};

#[derive(Debug, Clone, Copy)]
pub struct GradientStop {
    pub pos: f32,
    pub color: RgbaColor,
}

#[derive(Debug, Clone, Copy, Default)]
pub struct TextMetrics {
    pub width: f32,
    pub height: f32,
    pub baseline: f32,
}

fn to_d2d_color(c: RgbaColor) -> D2D1_COLOR_F {
    D2D1_COLOR_F {
        r: c.r as f32 / 255.0,
        g: c.g as f32 / 255.0,
        b: c.b as f32 / 255.0,
        a: c.a.clamp(0.0, 1.0),
    }
}

fn to_d2d_rect(r: RectF) -> D2D_RECT_F {
    D2D_RECT_F {
        left: r.x,
        top: r.y,
        right: r.x + r.w,
        bottom: r.y + r.h,
    }
}

fn to_d2d_pt(p: PointF) -> D2D_POINT_2F {
    D2D_POINT_2F { x: p.x, y: p.y }
}

pub struct GfxCanvas<'a> {
    dev: &'a GfxDevice,
    transform_stack: Vec<Matrix3x2>,
}

impl<'a> GfxCanvas<'a> {
    pub fn new(dev: &'a GfxDevice) -> Self {
        Self {
            dev,
            transform_stack: Vec::new(),
        }
    }

    pub fn d2d_factory(&self) -> &ID2D1Factory1 {
        &self.dev.d2d_factory
    }

    /// Clips subsequent drawing to an arbitrary Direct2D geometry. Pair with `pop_layer()`.
    pub fn push_clip_geometry(&mut self, bounds: RectF, geo: &ID2D1Geometry) {
        let params = D2D1_LAYER_PARAMETERS1 {
            contentBounds: to_d2d_rect(bounds),
            geometricMask: std::mem::ManuallyDrop::new(Some(geo.clone())),
            maskAntialiasMode: D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
            maskTransform: Matrix3x2::identity(),
            opacity: 1.0,
            opacityBrush: std::mem::ManuallyDrop::new(None),
            layerOptions: D2D1_LAYER_OPTIONS1_NONE,
        };
        unsafe {
            self.dev.d2d_ctx.PushLayer(&params, None);
            let mut drop_geo = params.geometricMask;
            std::mem::ManuallyDrop::drop(&mut drop_geo);
        }
    }

    pub fn fill_geometry(&mut self, geo: &ID2D1Geometry, color: RgbaColor) {
        unsafe {
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                self.dev.d2d_ctx.FillGeometry(geo, &brush, None);
            }
        }
    }

    pub fn fill_geometry_linear_gradient(
        &mut self,
        geo: &ID2D1Geometry,
        start: PointF,
        end: PointF,
        stops: &[GradientStop],
    ) {
        if let Some(brush) = self.create_linear_brush(start, end, stops) {
            unsafe {
                self.dev.d2d_ctx.FillGeometry(geo, &brush, None);
            }
        }
    }

    pub fn stroke_geometry(&mut self, geo: &ID2D1Geometry, color: RgbaColor, width: f32) {
        unsafe {
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                self.dev.d2d_ctx.DrawGeometry(geo, &brush, width, None);
            }
        }
    }

    pub fn stroke_geometry_linear_gradient(
        &mut self,
        geo: &ID2D1Geometry,
        start: PointF,
        end: PointF,
        stops: &[GradientStop],
        width: f32,
    ) {
        if let Some(brush) = self.create_linear_brush(start, end, stops) {
            unsafe {
                self.dev.d2d_ctx.DrawGeometry(geo, &brush, width, None);
            }
        }
    }

    pub fn stroke_linear_gradient_rounded_rect(
        &mut self,
        rect: RectF,
        radius: f32,
        start: PointF,
        end: PointF,
        stops: &[GradientStop],
        width: f32,
    ) {
        if let Some(brush) = self.create_linear_brush(start, end, stops) {
            unsafe {
                let rr = D2D1_ROUNDED_RECT {
                    rect: to_d2d_rect(rect),
                    radiusX: radius,
                    radiusY: radius,
                };
                self.dev.d2d_ctx.DrawRoundedRectangle(&rr, &brush, width, None);
            }
        }
    }

    /// Fills `outer` rounded rect with `inner` rounded rect punched out (exact CSS `box-shadow` outside-only semantics).
    pub fn fill_rounded_rect_excluding(
        &mut self,
        outer: RectF,
        outer_r: f32,
        inner: RectF,
        inner_r: f32,
        color: RgbaColor,
    ) {
        let rr_out = D2D1_ROUNDED_RECT {
            rect: to_d2d_rect(outer),
            radiusX: outer_r,
            radiusY: outer_r,
        };
        let rr_in = D2D1_ROUNDED_RECT {
            rect: to_d2d_rect(inner),
            radiusX: inner_r,
            radiusY: inner_r,
        };
        unsafe {
            let Ok(g_out) = self.dev.d2d_factory.CreateRoundedRectangleGeometry(&rr_out) else {
                return;
            };
            let Ok(g_in) = self.dev.d2d_factory.CreateRoundedRectangleGeometry(&rr_in) else {
                return;
            };
            let Ok(path) = self.dev.d2d_factory.CreatePathGeometry() else {
                return;
            };
            let Ok(sink) = path.Open() else {
                return;
            };
            if g_out
                .CombineWithGeometry(&g_in, D2D1_COMBINE_MODE_EXCLUDE, None, 0.25, &sink)
                .is_err()
            {
                return;
            }
            if sink.Close().is_err() {
                return;
            }
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                self.dev.d2d_ctx.FillGeometry(&path, &brush, None);
            }
        }
    }

    pub fn fill_tiled_bitmap_bgra(
        &mut self,
        dest: RectF,
        width: u32,
        height: u32,
        bgra_premul: &[u8],
        opacity: f32,
    ) {
        if width == 0 || height == 0 || bgra_premul.len() < (width * height * 4) as usize {
            return;
        }
        let props = D2D1_BITMAP_PROPERTIES1 {
            pixelFormat: D2D1_PIXEL_FORMAT {
                format: DXGI_FORMAT_B8G8R8A8_UNORM,
                alphaMode: D2D1_ALPHA_MODE_PREMULTIPLIED,
            },
            dpiX: 96.0,
            dpiY: 96.0,
            ..Default::default()
        };
        let brush_props = D2D1_BITMAP_BRUSH_PROPERTIES1 {
            extendModeX: D2D1_EXTEND_MODE_WRAP,
            extendModeY: D2D1_EXTEND_MODE_WRAP,
            interpolationMode: D2D1_INTERPOLATION_MODE_LINEAR,
        };
        unsafe {
            let Ok(bmp) = self.dev.d2d_ctx.CreateBitmap(
                D2D_SIZE_U { width, height },
                Some(bgra_premul.as_ptr() as *const std::ffi::c_void),
                width * 4,
                &props,
            ) else {
                return;
            };
            let Ok(brush) = self.dev.d2d_ctx.CreateBitmapBrush(&bmp, Some(&brush_props), None) else {
                return;
            };
            brush.SetOpacity(opacity.clamp(0.0, 1.0));
            self.dev.d2d_ctx.FillRectangle(&to_d2d_rect(dest), &brush);
        }
    }

    pub fn clear(&mut self, color: RgbaColor) {
        unsafe {
            self.dev.d2d_ctx.Clear(Some(&to_d2d_color(color)));
        }
    }

    pub fn push_rotate(&mut self, angle_deg: f32, center: PointF) {
        unsafe {
            let mut cur = Matrix3x2::identity();
            self.dev.d2d_ctx.GetTransform(&mut cur);
            self.transform_stack.push(cur);

            let rad = angle_deg.to_radians();
            let c = rad.cos();
            let s = rad.sin();
            let rot = Matrix3x2 {
                M11: c,
                M12: s,
                M21: -s,
                M22: c,
                M31: center.x - c * center.x + s * center.y,
                M32: center.y - s * center.x - c * center.y,
            };
            let combined = mul_mat(rot, cur);
            self.dev.d2d_ctx.SetTransform(&combined);
        }
    }

    pub fn push_translate(&mut self, dx: f32, dy: f32) {
        unsafe {
            let mut cur = Matrix3x2::identity();
            self.dev.d2d_ctx.GetTransform(&mut cur);
            self.transform_stack.push(cur);

            let trans = Matrix3x2 {
                M11: 1.0,
                M12: 0.0,
                M21: 0.0,
                M22: 1.0,
                M31: dx,
                M32: dy,
            };
            let combined = mul_mat(trans, cur);
            self.dev.d2d_ctx.SetTransform(&combined);
        }
    }

    pub fn push_scale(&mut self, scale: f32, center: PointF) {
        unsafe {
            let mut cur = Matrix3x2::identity();
            self.dev.d2d_ctx.GetTransform(&mut cur);
            self.transform_stack.push(cur);

            let mat = Matrix3x2 {
                M11: scale,
                M12: 0.0,
                M21: 0.0,
                M22: scale,
                M31: center.x * (1.0 - scale),
                M32: center.y * (1.0 - scale),
            };
            let combined = mul_mat(mat, cur);
            self.dev.d2d_ctx.SetTransform(&combined);
        }
    }

    pub fn pop_transform(&mut self) {
        if let Some(prev) = self.transform_stack.pop() {
            unsafe {
                self.dev.d2d_ctx.SetTransform(&prev);
            }
        }
    }

    pub fn push_layer_opacity(&mut self, bounds: RectF, opacity: f32) {
        let params = D2D1_LAYER_PARAMETERS1 {
            contentBounds: to_d2d_rect(bounds),
            geometricMask: std::mem::ManuallyDrop::new(None),
            maskAntialiasMode: D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
            maskTransform: Matrix3x2::identity(),
            opacity: opacity.clamp(0.0, 1.0),
            opacityBrush: std::mem::ManuallyDrop::new(None),
            layerOptions: D2D1_LAYER_OPTIONS1_NONE,
        };
        unsafe {
            self.dev.d2d_ctx.PushLayer(&params, None);
        }
    }

    pub fn pop_layer(&mut self) {
        unsafe {
            self.dev.d2d_ctx.PopLayer();
        }
    }

    /// Clips subsequent drawing to an antialiased rounded rectangle layer. Pair with `pop_layer()`.
    pub fn push_clip_rounded_rect(&mut self, rect: RectF, radius: f32) -> bool {
        let rr = D2D1_ROUNDED_RECT {
            rect: to_d2d_rect(rect),
            radiusX: radius,
            radiusY: radius,
        };
        unsafe {
            let Ok(geo) = self.dev.d2d_factory.CreateRoundedRectangleGeometry(&rr) else {
                return false;
            };
            let Ok(mask) = geo.cast::<ID2D1Geometry>() else {
                return false;
            };
            let params = D2D1_LAYER_PARAMETERS1 {
                contentBounds: to_d2d_rect(rect),
                geometricMask: std::mem::ManuallyDrop::new(Some(mask)),
                maskAntialiasMode: D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                maskTransform: Matrix3x2::identity(),
                opacity: 1.0,
                opacityBrush: std::mem::ManuallyDrop::new(None),
                layerOptions: D2D1_LAYER_OPTIONS1_NONE,
            };
            self.dev.d2d_ctx.PushLayer(&params, None);
            let mut drop_geo = params.geometricMask;
            std::mem::ManuallyDrop::drop(&mut drop_geo);
            true
        }
    }

    /// Applies a hardware linear-gradient opacity mask (CSS `mask-image: linear-gradient(...)`).
    /// Pair with `pop_layer()` when this returns `true`.
    pub fn push_opacity_mask_linear(
        &mut self,
        bounds: RectF,
        start: PointF,
        end: PointF,
        stops: &[GradientStop],
    ) -> bool {
        let Some(brush) = self.create_linear_brush(start, end, stops) else {
            return false;
        };
        unsafe {
            let params = D2D1_LAYER_PARAMETERS1 {
                contentBounds: to_d2d_rect(bounds),
                geometricMask: std::mem::ManuallyDrop::new(None),
                maskAntialiasMode: D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                maskTransform: Matrix3x2::identity(),
                opacity: 1.0,
                opacityBrush: std::mem::ManuallyDrop::new(Some(brush)),
                layerOptions: D2D1_LAYER_OPTIONS1_NONE,
            };
            self.dev.d2d_ctx.PushLayer(&params, None);
            let mut drop_brush = params.opacityBrush;
            std::mem::ManuallyDrop::drop(&mut drop_brush);
            true
        }
    }

    pub fn draw_polyline(
        &mut self,
        points: &[PointF],
        color: RgbaColor,
        width: f32,
        round_cap: bool,
        closed: bool,
    ) {
        if points.len() < 2 {
            return;
        }
        unsafe {
            let Ok(geo) = self.dev.d2d_factory.CreatePathGeometry() else {
                return;
            };
            let Ok(sink) = geo.Open() else {
                return;
            };
            sink.BeginFigure(to_d2d_pt(points[0]), D2D1_FIGURE_BEGIN_HOLLOW);
            for pt in &points[1..] {
                sink.AddLine(to_d2d_pt(*pt));
            }
            sink.EndFigure(if closed {
                D2D1_FIGURE_END_CLOSED
            } else {
                D2D1_FIGURE_END_OPEN
            });
            if sink.Close().is_err() {
                return;
            }
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                let style = self.stroke_style(round_cap);
                self.dev.d2d_ctx.DrawGeometry(
                    &geo,
                    &brush,
                    width,
                    style.as_ref().map(|s| s.cast().unwrap()).as_ref(),
                );
            }
        }
    }

    /// Uploads a premultiplied BGRA8 pixel buffer and draws it with cover-fit or direct stretch.
    pub fn draw_bitmap_bgra(
        &mut self,
        dest: RectF,
        width: u32,
        height: u32,
        bgra_premul: &[u8],
        opacity: f32,
    ) {
        if width == 0 || height == 0 || bgra_premul.len() < (width * height * 4) as usize {
            return;
        }
        let props = D2D1_BITMAP_PROPERTIES1 {
            pixelFormat: D2D1_PIXEL_FORMAT {
                format: DXGI_FORMAT_B8G8R8A8_UNORM,
                alphaMode: D2D1_ALPHA_MODE_PREMULTIPLIED,
            },
            dpiX: 96.0,
            dpiY: 96.0,
            ..Default::default()
        };
        unsafe {
            let Ok(bmp) = self.dev.d2d_ctx.CreateBitmap(
                D2D_SIZE_U { width, height },
                Some(bgra_premul.as_ptr() as *const std::ffi::c_void),
                width * 4,
                &props,
            ) else {
                return;
            };
            let dst = to_d2d_rect(dest);
            self.dev.d2d_ctx.DrawBitmap(
                &bmp,
                Some(&dst),
                opacity.clamp(0.0, 1.0),
                D2D1_INTERPOLATION_MODE_LINEAR,
                None,
                None,
            );
        }
    }

    pub fn push_clip_rect(&mut self, rect: RectF) {
        unsafe {
            self.dev
                .d2d_ctx
                .PushAxisAlignedClip(&to_d2d_rect(rect), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        }
    }

    pub fn pop_clip(&mut self) {
        unsafe {
            self.dev.d2d_ctx.PopAxisAlignedClip();
        }
    }

    pub fn fill_linear_gradient_rect(
        &mut self,
        rect: RectF,
        start: PointF,
        end: PointF,
        stops: &[GradientStop],
    ) {
        if let Some(brush) = self.create_linear_brush(start, end, stops) {
            unsafe {
                self.dev.d2d_ctx.FillRectangle(&to_d2d_rect(rect), &brush);
            }
        }
    }

    pub fn fill_radial_gradient_rect(
        &mut self,
        rect: RectF,
        grad_center: PointF,
        grad_rx: f32,
        grad_ry: f32,
        stops: &[GradientStop],
    ) {
        let d2d_stops: Vec<D2D1_GRADIENT_STOP> = stops
            .iter()
            .map(|s| D2D1_GRADIENT_STOP {
                position: s.pos,
                color: to_d2d_color(s.color),
            })
            .collect();
        unsafe {
            let Ok(coll) = self.dev.d2d_ctx.CreateGradientStopCollection(
                &d2d_stops,
                D2D1_COLOR_SPACE_SRGB,
                D2D1_COLOR_SPACE_SRGB,
                D2D1_BUFFER_PRECISION_8BPC_UNORM,
                D2D1_EXTEND_MODE_CLAMP,
                D2D1_COLOR_INTERPOLATION_MODE_STRAIGHT,
            ) else {
                return;
            };
            let props = D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES {
                center: to_d2d_pt(grad_center),
                gradientOriginOffset: D2D_POINT_2F { x: 0.0, y: 0.0 },
                radiusX: grad_rx,
                radiusY: grad_ry,
            };
            if let Ok(brush) = self
                .dev
                .d2d_ctx
                .CreateRadialGradientBrush(&props, None, &coll)
            {
                self.dev.d2d_ctx.FillRectangle(&to_d2d_rect(rect), &brush);
            }
        }
    }

    /// Draws a clockwise circular arc starting at `start_deg` (0 = 3 o'clock, -90 = 12 o'clock).
    pub fn draw_arc(
        &mut self,
        center: PointF,
        radius: f32,
        start_deg: f32,
        sweep_deg: f32,
        color: RgbaColor,
        width: f32,
        round_cap: bool,
    ) {
        let sweep = sweep_deg.clamp(0.0, 359.95);
        if sweep < 0.05 {
            return;
        }
        let start_rad = start_deg.to_radians();
        let end_rad = (start_deg + sweep).to_radians();
        let p0 = D2D_POINT_2F {
            x: center.x + radius * start_rad.cos(),
            y: center.y + radius * start_rad.sin(),
        };
        let p1 = D2D_POINT_2F {
            x: center.x + radius * end_rad.cos(),
            y: center.y + radius * end_rad.sin(),
        };
        unsafe {
            let Ok(geo) = self.dev.d2d_factory.CreatePathGeometry() else {
                return;
            };
            let Ok(sink) = geo.Open() else {
                return;
            };
            sink.BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
            sink.AddArc(&D2D1_ARC_SEGMENT {
                point: p1,
                size: D2D_SIZE_F {
                    width: radius,
                    height: radius,
                },
                rotationAngle: 0.0,
                sweepDirection: D2D1_SWEEP_DIRECTION_CLOCKWISE,
                arcSize: if sweep > 180.0 {
                    D2D1_ARC_SIZE_LARGE
                } else {
                    D2D1_ARC_SIZE_SMALL
                },
            });
            sink.EndFigure(D2D1_FIGURE_END_OPEN);
            if sink.Close().is_err() {
                return;
            }
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                let style = self.stroke_style(round_cap);
                self.dev.d2d_ctx.DrawGeometry(
                    &geo,
                    &brush,
                    width,
                    style.as_ref().map(|s| s.cast().unwrap()).as_ref(),
                );
            }
        }
    }

    pub fn fill_polygon(&mut self, points: &[PointF], color: RgbaColor) {
        if points.len() < 3 {
            return;
        }
        unsafe {
            let Ok(geo) = self.dev.d2d_factory.CreatePathGeometry() else {
                return;
            };
            let Ok(sink) = geo.Open() else {
                return;
            };
            sink.BeginFigure(to_d2d_pt(points[0]), D2D1_FIGURE_BEGIN_FILLED);
            for pt in &points[1..] {
                sink.AddLine(to_d2d_pt(*pt));
            }
            sink.EndFigure(D2D1_FIGURE_END_CLOSED);
            if sink.Close().is_err() {
                return;
            }
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                self.dev.d2d_ctx.FillGeometry(&geo, &brush, None);
            }
        }
    }

    pub fn draw_text_ellipsis(&mut self, rect: RectF, text: &str, style: TextStyle) {
        let Some(layout) = self.build_text_layout(text, style, rect.w, rect.h) else {
            return;
        };
        unsafe {
            if let Ok(sign) = self.dev.dwrite_factory.CreateEllipsisTrimmingSign(&layout) {
                let trim = DWRITE_TRIMMING {
                    granularity: DWRITE_TRIMMING_GRANULARITY_CHARACTER,
                    delimiter: 0,
                    delimiterCount: 0,
                };
                let _ = layout.SetTrimming(&trim, &sign);
            }
            if let Ok(brush) = self
                .dev
                .d2d_ctx
                .CreateSolidColorBrush(&to_d2d_color(style.color), None)
            {
                self.dev.d2d_ctx.DrawTextLayout(
                    D2D_POINT_2F { x: rect.x, y: rect.y },
                    &layout,
                    &brush,
                    D2D1_DRAW_TEXT_OPTIONS_CLIP | D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT,
                );
            }
        }
    }

    fn stroke_style(&self, round_cap: bool) -> Option<ID2D1StrokeStyle1> {
        let cap = if round_cap {
            D2D1_CAP_STYLE_ROUND
        } else {
            D2D1_CAP_STYLE_FLAT
        };
        let props = D2D1_STROKE_STYLE_PROPERTIES1 {
            startCap: cap,
            endCap: cap,
            dashCap: cap,
            lineJoin: D2D1_LINE_JOIN_ROUND,
            miterLimit: 10.0,
            transformType: D2D1_STROKE_TRANSFORM_TYPE_NORMAL,
            ..Default::default()
        };
        unsafe {
            self.dev
                .d2d_factory
                .CreateStrokeStyle(&props, None)
                .ok()
        }
    }

    pub fn fill_rect(&mut self, rect: RectF, color: RgbaColor) {
        unsafe {
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                self.dev.d2d_ctx.FillRectangle(&to_d2d_rect(rect), &brush);
            }
        }
    }

    pub fn fill_rounded_rect(&mut self, rect: RectF, radius: f32, color: RgbaColor) {
        unsafe {
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                let rr = D2D1_ROUNDED_RECT {
                    rect: to_d2d_rect(rect),
                    radiusX: radius,
                    radiusY: radius,
                };
                self.dev.d2d_ctx.FillRoundedRectangle(&rr, &brush);
            }
        }
    }

    pub fn stroke_rounded_rect(&mut self, rect: RectF, radius: f32, color: RgbaColor, width: f32) {
        unsafe {
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                let rr = D2D1_ROUNDED_RECT {
                    rect: to_d2d_rect(rect),
                    radiusX: radius,
                    radiusY: radius,
                };
                self.dev.d2d_ctx.DrawRoundedRectangle(&rr, &brush, width, None);
            }
        }
    }

    pub fn fill_linear_gradient_rounded_rect(
        &mut self,
        rect: RectF,
        radius: f32,
        start: PointF,
        end: PointF,
        stops: &[GradientStop],
    ) {
        if let Some(brush) = self.create_linear_brush(start, end, stops) {
            unsafe {
                let rr = D2D1_ROUNDED_RECT {
                    rect: to_d2d_rect(rect),
                    radiusX: radius,
                    radiusY: radius,
                };
                self.dev.d2d_ctx.FillRoundedRectangle(&rr, &brush);
            }
        }
    }

    pub fn fill_circle(&mut self, center: PointF, radius: f32, color: RgbaColor) {
        unsafe {
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                let el = D2D1_ELLIPSE {
                    point: to_d2d_pt(center),
                    radiusX: radius,
                    radiusY: radius,
                };
                self.dev.d2d_ctx.FillEllipse(&el, &brush);
            }
        }
    }

    pub fn stroke_circle(&mut self, center: PointF, radius: f32, color: RgbaColor, width: f32) {
        unsafe {
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                let el = D2D1_ELLIPSE {
                    point: to_d2d_pt(center),
                    radiusX: radius,
                    radiusY: radius,
                };
                self.dev.d2d_ctx.DrawEllipse(&el, &brush, width, None);
            }
        }
    }

    pub fn fill_radial_gradient_circle(
        &mut self,
        center: PointF,
        radius: f32,
        grad_center: PointF,
        grad_radius: f32,
        stops: &[GradientStop],
    ) {
        let d2d_stops: Vec<D2D1_GRADIENT_STOP> = stops
            .iter()
            .map(|s| D2D1_GRADIENT_STOP {
                position: s.pos,
                color: to_d2d_color(s.color),
            })
            .collect();
        unsafe {
            let Ok(coll) = self.dev.d2d_ctx.CreateGradientStopCollection(
                &d2d_stops,
                D2D1_COLOR_SPACE_SRGB,
                D2D1_COLOR_SPACE_SRGB,
                D2D1_BUFFER_PRECISION_8BPC_UNORM,
                D2D1_EXTEND_MODE_CLAMP,
                D2D1_COLOR_INTERPOLATION_MODE_STRAIGHT,
            ) else {
                return;
            };
            let props = D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES {
                center: to_d2d_pt(grad_center),
                gradientOriginOffset: D2D_POINT_2F { x: 0.0, y: 0.0 },
                radiusX: grad_radius,
                radiusY: grad_radius,
            };
            let Ok(brush) = self
                .dev
                .d2d_ctx
                .CreateRadialGradientBrush(&props, None, &coll)
            else {
                return;
            };
            let el = D2D1_ELLIPSE {
                point: to_d2d_pt(center),
                radiusX: radius,
                radiusY: radius,
            };
            self.dev.d2d_ctx.FillEllipse(&el, &brush);
        }
    }

    pub fn draw_line(
        &mut self,
        p0: PointF,
        p1: PointF,
        color: RgbaColor,
        width: f32,
        round_cap: bool,
    ) {
        unsafe {
            if let Ok(brush) = self.dev.d2d_ctx.CreateSolidColorBrush(&to_d2d_color(color), None) {
                let style = self.stroke_style(round_cap);
                self.dev.d2d_ctx.DrawLine(
                    to_d2d_pt(p0),
                    to_d2d_pt(p1),
                    &brush,
                    width,
                    style.as_ref().map(|s| s.cast().unwrap()).as_ref(),
                );
            }
        }
    }

    fn create_linear_brush(
        &self,
        start: PointF,
        end: PointF,
        stops: &[GradientStop],
    ) -> Option<ID2D1Brush> {
        let d2d_stops: Vec<D2D1_GRADIENT_STOP> = stops
            .iter()
            .map(|s| D2D1_GRADIENT_STOP {
                position: s.pos,
                color: to_d2d_color(s.color),
            })
            .collect();
        unsafe {
            let coll = self
                .dev
                .d2d_ctx
                .CreateGradientStopCollection(
                    &d2d_stops,
                    D2D1_COLOR_SPACE_SRGB,
                    D2D1_COLOR_SPACE_SRGB,
                    D2D1_BUFFER_PRECISION_8BPC_UNORM,
                    D2D1_EXTEND_MODE_CLAMP,
                    D2D1_COLOR_INTERPOLATION_MODE_STRAIGHT,
                )
                .ok()?;
            let props = D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES {
                startPoint: to_d2d_pt(start),
                endPoint: to_d2d_pt(end),
            };
            let brush = self
                .dev
                .d2d_ctx
                .CreateLinearGradientBrush(&props, None, &coll)
                .ok()?;
            brush.cast().ok()
        }
    }

    fn build_text_layout(
        &self,
        text: &str,
        style: TextStyle,
        max_w: f32,
        max_h: f32,
    ) -> Option<IDWriteTextLayout> {
        let (family_name, coll_ref): (&str, Option<&IDWriteFontCollection>) = match style.family {
            FontFamilyKind::Sans => {
                if self.dev.inter_collection.is_some() {
                    ("Inter", self.dev.inter_collection.as_ref())
                } else {
                    ("Segoe UI", None)
                }
            }
            FontFamilyKind::Serif => ("Georgia", None),
            FontFamilyKind::Mono => ("Consolas", None),
        };
        let fam_h = HSTRING::from(family_name);
        let locale_h = HSTRING::from("en-US");
        let wide: Vec<u16> = text.encode_utf16().collect();

        unsafe {
            let fmt = self
                .dev
                .dwrite_factory
                .CreateTextFormat(
                    PCWSTR(fam_h.as_ptr()),
                    coll_ref,
                    DWRITE_FONT_WEIGHT(style.weight as i32),
                    DWRITE_FONT_STYLE_NORMAL,
                    DWRITE_FONT_STRETCH_NORMAL,
                    style.size,
                    PCWSTR(locale_h.as_ptr()),
                )
                .ok()?;

            let h_align = match style.align {
                TextAlign::Left => DWRITE_TEXT_ALIGNMENT_LEADING,
                TextAlign::Center => DWRITE_TEXT_ALIGNMENT_CENTER,
                TextAlign::Right => DWRITE_TEXT_ALIGNMENT_TRAILING,
            };
            let v_align = match style.valign {
                VAlign::Top => DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
                VAlign::Center => DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
                VAlign::Bottom => DWRITE_PARAGRAPH_ALIGNMENT_FAR,
            };
            let _ = fmt.SetTextAlignment(h_align);
            let _ = fmt.SetParagraphAlignment(v_align);
            let _ = fmt.SetWordWrapping(if style.no_wrap {
                DWRITE_WORD_WRAPPING_NO_WRAP
            } else {
                DWRITE_WORD_WRAPPING_WRAP
            });

            let layout = self
                .dev
                .dwrite_factory
                .CreateTextLayout(&wide, &fmt, max_w.max(1.0), max_h.max(1.0))
                .ok()?;

            let range = DWRITE_TEXT_RANGE {
                startPosition: 0,
                length: wide.len() as u32,
            };

            if style.tabular_nums {
                if let Ok(typo) = self.dev.dwrite_factory.CreateTypography() {
                    let _ = typo.AddFontFeature(DWRITE_FONT_FEATURE {
                        nameTag: DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES,
                        parameter: 1,
                    });
                    let _ = layout.SetTypography(&typo, range);
                }
            }

            if style.tracking_em.abs() > 1e-4 {
                if let Ok(l1) = layout.cast::<IDWriteTextLayout1>() {
                    let spacing_px = style.tracking_em * style.size;
                    let _ = l1.SetCharacterSpacing(0.0, spacing_px, 0.0, range);
                }
            }

            Some(layout)
        }
    }

    pub fn measure_text(&self, text: &str, style: TextStyle, max_w: f32) -> TextMetrics {
        let Some(layout) = self.build_text_layout(text, style, max_w, 10000.0) else {
            return TextMetrics::default();
        };
        unsafe {
            let mut tm = DWRITE_TEXT_METRICS::default();
            if layout.GetMetrics(&mut tm).is_err() {
                return TextMetrics::default();
            }
            let mut line = [DWRITE_LINE_METRICS::default(); 1];
            let mut count = 0u32;
            let baseline = match layout.GetLineMetrics(Some(&mut line), &mut count) {
                Ok(()) if count > 0 => line[0].baseline,
                Err(_) if count > 1 => {
                    let mut lines = vec![DWRITE_LINE_METRICS::default(); count as usize];
                    if layout.GetLineMetrics(Some(&mut lines), &mut count).is_ok() && count > 0 {
                        lines[0].baseline
                    } else {
                        tm.height * 0.8
                    }
                }
                _ => tm.height * 0.8,
            };
            TextMetrics {
                width: tm.widthIncludingTrailingWhitespace,
                height: tm.height,
                baseline,
            }
        }
    }

    pub fn draw_text(&mut self, rect: RectF, text: &str, style: TextStyle) {
        let Some(layout) = self.build_text_layout(text, style, rect.w, rect.h) else {
            return;
        };
        unsafe {
            if let Ok(brush) = self
                .dev
                .d2d_ctx
                .CreateSolidColorBrush(&to_d2d_color(style.color), None)
            {
                self.dev.d2d_ctx.DrawTextLayout(
                    D2D_POINT_2F { x: rect.x, y: rect.y },
                    &layout,
                    &brush,
                    D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT,
                );
            }
        }
    }

    /// Draws text filled with a linear gradient brush (1:1 for CSS -webkit-background-clip: text).
    pub fn draw_text_gradient(
        &mut self,
        rect: RectF,
        text: &str,
        style: TextStyle,
        grad_start: PointF,
        grad_end: PointF,
        stops: &[GradientStop],
    ) {
        let Some(layout) = self.build_text_layout(text, style, rect.w, rect.h) else {
            return;
        };
        let Some(brush) = self.create_linear_brush(grad_start, grad_end, stops) else {
            return;
        };
        unsafe {
            self.dev.d2d_ctx.DrawTextLayout(
                D2D_POINT_2F { x: rect.x, y: rect.y },
                &layout,
                &brush,
                D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT,
            );
        }
    }

    /// Draws a single contiguous time layout (preserving exact inter-char tracking across ':')
    /// while overriding the colon character's brush opacity via IDWriteTextLayout::SetDrawingEffect.
    pub fn draw_time_text(
        &mut self,
        rect: RectF,
        text: &str,
        style: TextStyle,
        colon_index: u32,
        colon_opacity: f32,
        gradient: Option<(PointF, PointF, &[GradientStop], &[GradientStop])>,
    ) {
        let Some(layout) = self.build_text_layout(text, style, rect.w, rect.h) else {
            return;
        };
        unsafe {
            let (main_brush, colon_brush): (ID2D1Brush, Option<ID2D1Brush>) = match gradient {
                Some((gs, ge, stops, colon_stops)) => {
                    let Some(mb) = self.create_linear_brush(gs, ge, stops) else {
                        return;
                    };
                    let cb = self.create_linear_brush(gs, ge, colon_stops);
                    (mb, cb)
                }
                None => {
                    let Ok(mb) = self
                        .dev
                        .d2d_ctx
                        .CreateSolidColorBrush(&to_d2d_color(style.color), None)
                    else {
                        return;
                    };
                    let cb = self
                        .dev
                        .d2d_ctx
                        .CreateSolidColorBrush(
                            &to_d2d_color(style.color.with_alpha(style.color.a * colon_opacity)),
                            None,
                        )
                        .ok()
                        .and_then(|b| b.cast::<ID2D1Brush>().ok());
                    let Ok(mb_cast) = mb.cast::<ID2D1Brush>() else {
                        return;
                    };
                    (mb_cast, cb)
                }
            };

            if let Some(cb) = colon_brush {
                let range = DWRITE_TEXT_RANGE {
                    startPosition: colon_index,
                    length: 1,
                };
                let _ = layout.SetDrawingEffect(&cb, range);
            }

            self.dev.d2d_ctx.DrawTextLayout(
                D2D_POINT_2F { x: rect.x, y: rect.y },
                &layout,
                &main_brush,
                D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT,
            );
        }
    }
}

fn mul_mat(a: Matrix3x2, b: Matrix3x2) -> Matrix3x2 {
    Matrix3x2 {
        M11: a.M11 * b.M11 + a.M12 * b.M21,
        M12: a.M11 * b.M12 + a.M12 * b.M22,
        M21: a.M21 * b.M11 + a.M22 * b.M21,
        M22: a.M21 * b.M12 + a.M22 * b.M22,
        M31: a.M31 * b.M11 + a.M32 * b.M21 + b.M31,
        M32: a.M31 * b.M12 + a.M32 * b.M22 + b.M32,
    }
}
