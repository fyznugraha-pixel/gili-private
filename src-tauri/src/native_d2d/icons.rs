use std::f32::consts::PI;

use windows::core::Interface;
use windows::Win32::Graphics::Direct2D::Common::{
    D2D1_FIGURE_BEGIN_FILLED, D2D1_FIGURE_BEGIN_HOLLOW, D2D1_FIGURE_END_CLOSED,
    D2D1_FIGURE_END_OPEN, D2D_POINT_2F, D2D_SIZE_F,
};
use windows::Win32::Graphics::Direct2D::{
    ID2D1Factory, ID2D1Geometry, ID2D1StrokeStyle, D2D1_ARC_SEGMENT, D2D1_ARC_SIZE_LARGE,
    D2D1_ARC_SIZE_SMALL, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
};

use super::icon_paths::{icon_primitives, IconPrim, LucideIcon};
use super::primitives::{RectF, Rgba};
use super::surface::D2dCompositionSurface;

impl D2dCompositionSurface {
    pub fn draw_lucide_icon(&self, icon: LucideIcon, rect: RectF, color: Rgba, stroke_width: f32) {
        let sx = rect.w / 24.0;
        let sy = rect.h / 24.0;
        let style = self.create_round_stroke_style().ok();

        for prim in icon_primitives(icon) {
            match *prim {
                IconPrim::Line(x1, y1, x2, y2) => self.draw_line(
                    rect.x + x1 * sx, rect.y + y1 * sy, rect.x + x2 * sx, rect.y + y2 * sy,
                    color, stroke_width, true,
                ),
                IconPrim::Rect(x, y, w, h, r) => self.draw_rounded_rect(
                    RectF::new(rect.x + x * sx, rect.y + y * sy, w * sx, h * sy),
                    r * sx.min(sy), None, Some((color, stroke_width)),
                ),
                IconPrim::Circle(cx, cy, r) => self.draw_ellipse(
                    rect.x + cx * sx, rect.y + cy * sy, r * sx, r * sy, None, Some((color, stroke_width)),
                ),
                IconPrim::Poly(pts, closed) => {
                    let scaled: Vec<(f32, f32)> = pts.iter().map(|&(px, py)| (rect.x + px * sx, rect.y + py * sy)).collect();
                    if let Some(geom) = self.build_polyline_geometry(&scaled, closed, false) {
                        self.stroke_geometry(&geom, color, stroke_width, style.as_ref());
                    }
                }
                IconPrim::Arc(cx, cy, r, start_deg, sweep_deg) => self.draw_arc(
                    rect.x + cx * sx, rect.y + cy * sy, (r * sx, r * sy), start_deg, sweep_deg,
                    color, stroke_width, style.as_ref(),
                ),
            }
        }
    }

    #[allow(clippy::too_many_arguments)]
    pub fn draw_progress_ring(
        &self, cx: f32, cy: f32, radius: f32, stroke_width: f32, track_color: Rgba, fill_color: Rgba, progress: f32,
    ) {
        self.draw_ellipse(cx, cy, radius, radius, None, Some((track_color, stroke_width)));
        let p = progress.clamp(0.0, 1.0);
        if p <= 0.001 { return; }
        if p >= 0.999 {
            self.draw_ellipse(cx, cy, radius, radius, None, Some((fill_color, stroke_width)));
            return;
        }
        let style = self.create_round_stroke_style().ok();
        self.draw_arc(cx, cy, (radius, radius), -90.0, p * 360.0, fill_color, stroke_width, style.as_ref());
    }

    pub fn draw_sparkline(&self, rect: RectF, values: &[f32], stroke_color: Rgba, fill_alpha: f32) {
        if values.len() < 2 || rect.w <= 1.0 || rect.h <= 1.0 { return; }
        let max_v = values.iter().copied().fold(1.0f32, f32::max).max(0.001);
        let step_x = rect.w / (values.len() - 1) as f32;
        let pts: Vec<(f32, f32)> = values
            .iter()
            .enumerate()
            .map(|(i, v)| (rect.x + i as f32 * step_x, rect.y + rect.h - (v / max_v).clamp(0.0, 1.0) * rect.h))
            .collect();

        if fill_alpha > 0.0 {
            let mut area_pts = Vec::with_capacity(pts.len() + 2);
            area_pts.push((pts[0].0, rect.y + rect.h));
            area_pts.extend_from_slice(&pts);
            area_pts.push((pts[pts.len() - 1].0, rect.y + rect.h));
            if let Some(geom) = self.build_polyline_geometry(&area_pts, true, true) {
                self.fill_linear_gradient_geometry(
                    &geom, (rect.x, rect.y), (rect.x, rect.y + rect.h),
                    &[(0.0, stroke_color.with_alpha(fill_alpha)), (1.0, stroke_color.with_alpha(0.0))],
                );
            }
        }
        let style = self.create_round_stroke_style().ok();
        if let Some(geom) = self.build_polyline_geometry(&pts, false, false) {
            self.stroke_geometry(&geom, stroke_color, 1.5, style.as_ref());
        }
    }

    pub fn draw_battery_capsule(&self, x: f32, y: f32, pct: u8, charging: bool, light_mode: bool) -> f32 {
        let border = if light_mode { Rgba::BLACK.with_alpha(0.65) } else { Rgba::WHITE.with_alpha(0.75) };
        let fill = if charging || pct >= 80 {
            Rgba::from_hex("#13FF00", 1.0).unwrap()
        } else if pct <= 20 {
            Rgba::from_hex("#ff453a", 1.0).unwrap()
        } else if light_mode {
            Rgba::from_rgb8(24, 24, 27, 0.9)
        } else {
            Rgba::WHITE.with_alpha(0.95)
        };
        self.draw_rounded_rect(RectF::new(x, y, 18.0, 9.5), 2.5, None, Some((border, 1.0)));
        let inner_w = (14.0 * (pct.min(100) as f32 / 100.0)).clamp(1.5, 14.0);
        self.draw_rounded_rect(RectF::new(x + 2.0, y + 2.0, inner_w, 5.5), 1.2, Some(fill), None);
        self.draw_rounded_rect(RectF::new(x + 19.0, y + 2.5, 1.5, 4.5), 0.75, Some(border), None);
        20.5
    }

    fn build_polyline_geometry(&self, pts: &[(f32, f32)], closed: bool, filled: bool) -> Option<ID2D1Geometry> {
        if pts.len() < 2 { return None; }
        let base: &ID2D1Factory = self.factory();
        let path = unsafe { base.CreatePathGeometry().ok()? };
        unsafe {
            let sink = path.Open().ok()?;
            let begin = if filled { D2D1_FIGURE_BEGIN_FILLED } else { D2D1_FIGURE_BEGIN_HOLLOW };
            sink.BeginFigure(D2D_POINT_2F { x: pts[0].0, y: pts[0].1 }, begin);
            for &(px, py) in &pts[1..] { sink.AddLine(D2D_POINT_2F { x: px, y: py }); }
            sink.EndFigure(if closed { D2D1_FIGURE_END_CLOSED } else { D2D1_FIGURE_END_OPEN });
            sink.Close().ok()?;
            path.cast::<ID2D1Geometry>().ok()
        }
    }

    #[allow(clippy::too_many_arguments)]
    fn draw_arc(
        &self, cx: f32, cy: f32, (rx, ry): (f32, f32), start_deg: f32, sweep_deg: f32,
        color: Rgba, stroke_width: f32, style: Option<&ID2D1StrokeStyle>,
    ) {
        let a0 = start_deg * PI / 180.0;
        let a1 = (start_deg + sweep_deg) * PI / 180.0;
        let start = D2D_POINT_2F { x: cx + rx * a0.cos(), y: cy + ry * a0.sin() };
        let end = D2D_POINT_2F { x: cx + rx * a1.cos(), y: cy + ry * a1.sin() };
        let arc_size = if sweep_deg.abs() > 180.0 { D2D1_ARC_SIZE_LARGE } else { D2D1_ARC_SIZE_SMALL };
        let sweep_dir = if sweep_deg < 0.0 { D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE } else { D2D1_SWEEP_DIRECTION_CLOCKWISE };
        let base: &ID2D1Factory = self.factory();
        if let Ok(path) = unsafe { base.CreatePathGeometry() } {
            unsafe {
                if let Ok(sink) = path.Open() {
                    sink.BeginFigure(start, D2D1_FIGURE_BEGIN_HOLLOW);
                    sink.AddArc(&D2D1_ARC_SEGMENT {
                        point: end, size: D2D_SIZE_F { width: rx, height: ry }, rotationAngle: 0.0, sweepDirection: sweep_dir, arcSize: arc_size,
                    });
                    sink.EndFigure(D2D1_FIGURE_END_OPEN);
                    if sink.Close().is_ok() {
                        if let Ok(geom) = path.cast::<ID2D1Geometry>() {
                            self.stroke_geometry(&geom, color, stroke_width, style);
                        }
                    }
                }
            }
        }
    }
}
