use std::collections::HashMap;
use std::io::Cursor;

use windows::core::Interface;
use windows::Foundation::Numerics::Matrix3x2;
use windows::Win32::Graphics::Direct2D::Common::{
    D2D1_ALPHA_MODE_PREMULTIPLIED, D2D1_COLOR_F, D2D1_GRADIENT_STOP, D2D1_PIXEL_FORMAT,
    D2D_POINT_2F, D2D_SIZE_U,
};
use windows::Win32::Graphics::Direct2D::{
    D2D1CreateFactory, ID2D1Bitmap1, ID2D1DeviceContext, ID2D1Factory1, ID2D1Geometry,
    D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1_BITMAP_OPTIONS_NONE,
    D2D1_BITMAP_OPTIONS_TARGET, D2D1_BITMAP_PROPERTIES1, D2D1_BUFFER_PRECISION_8BPC_UNORM,
    D2D1_COLOR_INTERPOLATION_MODE_PREMULTIPLIED, D2D1_COLOR_SPACE_SRGB,
    D2D1_DEVICE_CONTEXT_OPTIONS_NONE, D2D1_DRAW_TEXT_OPTIONS_CLIP, D2D1_ELLIPSE,
    D2D1_EXTEND_MODE_CLAMP, D2D1_FACTORY_TYPE_SINGLE_THREADED, D2D1_IMAGE_BRUSH_PROPERTIES,
    D2D1_INTERPOLATION_MODE_LINEAR, D2D1_LAYER_OPTIONS1_NONE, D2D1_LAYER_PARAMETERS1,
    D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES, D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES,
};
use windows::Win32::Graphics::Direct3D11::{
    ID3D11Device, ID3D11DeviceContext, ID3D11Texture2D, D3D11_BIND_RENDER_TARGET,
    D3D11_CPU_ACCESS_READ, D3D11_MAPPED_SUBRESOURCE, D3D11_MAP_READ, D3D11_TEXTURE2D_DESC,
    D3D11_USAGE_DEFAULT, D3D11_USAGE_STAGING,
};
use windows::Win32::Graphics::DirectWrite::{DWriteCreateFactory, IDWriteFactory, DWRITE_FACTORY_TYPE_SHARED, DWRITE_TEXT_METRICS};
use windows::Win32::Graphics::Dxgi::Common::{DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_SAMPLE_DESC};
use windows::Win32::Graphics::Dxgi::{IDXGIDevice, IDXGISurface};

use crate::native_d2d::{RectF, Rgba, TextAlign, TextStyle};

use super::offscreen_ops::{build_dwrite_layout, create_d3d11, decode_b64_to_premul_bgra, CardCanvas};

pub struct OffscreenD2dTarget {
    d3d_device: ID3D11Device,
    d3d_ctx: ID3D11DeviceContext,
    rt_tex: ID3D11Texture2D,
    d2d_factory: ID2D1Factory1,
    d2d_ctx: ID2D1DeviceContext,
    dwrite: IDWriteFactory,
    bitmaps: HashMap<String, (ID2D1Bitmap1, Option<Rgba>, u32, u32)>,
    pub width: u32,
    pub height: u32,
}

impl OffscreenD2dTarget {
    pub fn new(width: u32, height: u32) -> Result<Self, String> {
        let (w, h) = (width.max(1), height.max(1));
        unsafe {
            let (d3d_device, d3d_ctx) = create_d3d11().map_err(|e| e.to_string())?;
            let dxgi_dev: IDXGIDevice = d3d_device.cast().map_err(|e| e.to_string())?;
            let d2d_factory: ID2D1Factory1 = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, None).map_err(|e| e.to_string())?;
            let d2d_dev = d2d_factory.CreateDevice(&dxgi_dev).map_err(|e| e.to_string())?;
            let d2d_ctx = d2d_dev.CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE).map_err(|e| e.to_string())?;
            let dwrite: IDWriteFactory = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED).map_err(|e| e.to_string())?;
            let desc = D3D11_TEXTURE2D_DESC {
                Width: w, Height: h, MipLevels: 1, ArraySize: 1, Format: DXGI_FORMAT_B8G8R8A8_UNORM,
                SampleDesc: DXGI_SAMPLE_DESC { Count: 1, Quality: 0 }, Usage: D3D11_USAGE_DEFAULT,
                BindFlags: D3D11_BIND_RENDER_TARGET.0 as u32, CPUAccessFlags: 0, MiscFlags: 0,
            };
            let mut rt_opt = None;
            d3d_device.CreateTexture2D(&desc, None, Some(&mut rt_opt)).map_err(|e| e.to_string())?;
            let rt_tex = rt_opt.ok_or("Missing render target texture")?;
            let surf: IDXGISurface = rt_tex.cast().map_err(|e| e.to_string())?;
            let bmp_props = D2D1_BITMAP_PROPERTIES1 {
                pixelFormat: D2D1_PIXEL_FORMAT { format: DXGI_FORMAT_B8G8R8A8_UNORM, alphaMode: D2D1_ALPHA_MODE_PREMULTIPLIED },
                dpiX: 96.0, dpiY: 96.0, bitmapOptions: D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                colorContext: std::mem::ManuallyDrop::new(None),
            };
            let target_bmp = d2d_ctx.CreateBitmapFromDxgiSurface(&surf, Some(&bmp_props)).map_err(|e| e.to_string())?;
            d2d_ctx.SetTarget(&target_bmp);
            d2d_ctx.SetDpi(96.0, 96.0);
            d2d_ctx.BeginDraw();
            d2d_ctx.SetTransform(&Matrix3x2::identity());
            d2d_ctx.Clear(Some(&D2D1_COLOR_F::default()));
            Ok(Self { d3d_device, d3d_ctx, rt_tex, d2d_factory, d2d_ctx, dwrite, bitmaps: HashMap::new(), width: w, height: h })
        }
    }

    pub fn finish_png_and_rgba(self) -> Result<(Vec<u8>, Vec<u8>, u32, u32), String> {
        unsafe {
            self.d2d_ctx.EndDraw(None, None).map_err(|e| e.to_string())?;
            let desc = D3D11_TEXTURE2D_DESC {
                Width: self.width, Height: self.height, MipLevels: 1, ArraySize: 1, Format: DXGI_FORMAT_B8G8R8A8_UNORM,
                SampleDesc: DXGI_SAMPLE_DESC { Count: 1, Quality: 0 }, Usage: D3D11_USAGE_STAGING,
                BindFlags: 0, CPUAccessFlags: D3D11_CPU_ACCESS_READ.0 as u32, MiscFlags: 0,
            };
            let mut stg_opt = None;
            self.d3d_device.CreateTexture2D(&desc, None, Some(&mut stg_opt)).map_err(|e| e.to_string())?;
            let staging = stg_opt.ok_or("Missing staging texture")?;
            self.d3d_ctx.CopyResource(&staging, &self.rt_tex);
            let mut mapped = D3D11_MAPPED_SUBRESOURCE::default();
            self.d3d_ctx.Map(&staging, 0, D3D11_MAP_READ, 0, Some(&mut mapped)).map_err(|e| e.to_string())?;
            let mut rgba = vec![0u8; (self.width * self.height * 4) as usize];
            for y in 0..self.height as usize {
                let src = std::slice::from_raw_parts((mapped.pData as *const u8).add(y * mapped.RowPitch as usize), self.width as usize * 4);
                let dst = &mut rgba[y * self.width as usize * 4..(y + 1) * self.width as usize * 4];
                for (s, d) in src.chunks_exact(4).zip(dst.chunks_exact_mut(4)) {
                    let a = s[3];
                    if a == 0 { d.copy_from_slice(&[0, 0, 0, 0]); }
                    else if a == 255 { d.copy_from_slice(&[s[2], s[1], s[0], 255]); }
                    else { d[0] = ((s[2] as u16 * 255) / a as u16).min(255) as u8; d[1] = ((s[1] as u16 * 255) / a as u16).min(255) as u8; d[2] = ((s[0] as u16 * 255) / a as u16).min(255) as u8; d[3] = a; }
                }
            }
            self.d3d_ctx.Unmap(&staging, 0);
            let img = image::RgbaImage::from_raw(self.width, self.height, rgba.clone()).ok_or("RGBA buffer error")?;
            let mut png = Vec::new();
            img.write_to(&mut Cursor::new(&mut png), image::ImageFormat::Png).map_err(|e| e.to_string())?;
            Ok((png, rgba, self.width, self.height))
        }
    }
}

impl CardCanvas for OffscreenD2dTarget {
    fn fill_rect(&self, rect: RectF, color: Rgba) { self.draw_rounded_rect(rect, 0.0, Some(color), None); }
    fn draw_rounded_rect(&self, rect: RectF, radius: f32, fill: Option<Rgba>, stroke: Option<(Rgba, f32)>) {
        let rr = rect.to_rounded_rect(radius);
        unsafe {
            if let Some(b) = fill.and_then(|c| self.d2d_ctx.CreateSolidColorBrush(&c.to_d2d(), None).ok()) { self.d2d_ctx.FillRoundedRectangle(&rr, &b); }
            if let Some((c, w)) = stroke.filter(|(_, w)| *w > 0.0) {
                if let Ok(b) = self.d2d_ctx.CreateSolidColorBrush(&c.to_d2d(), None) { self.d2d_ctx.DrawRoundedRectangle(&rr, &b, w, None); }
            }
        }
    }
    fn fill_linear_gradient(&self, rect: RectF, radius: f32, start: (f32, f32), end: (f32, f32), stops: &[(f32, Rgba)]) {
        let st: Vec<D2D1_GRADIENT_STOP> = stops.iter().map(|(p, c)| D2D1_GRADIENT_STOP { position: *p, color: c.to_d2d() }).collect();
        unsafe {
            if let Ok(coll) = self.d2d_ctx.CreateGradientStopCollection(&st, D2D1_COLOR_SPACE_SRGB, D2D1_COLOR_SPACE_SRGB, D2D1_BUFFER_PRECISION_8BPC_UNORM, D2D1_EXTEND_MODE_CLAMP, D2D1_COLOR_INTERPOLATION_MODE_PREMULTIPLIED) {
                let props = D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES { startPoint: D2D_POINT_2F { x: start.0, y: start.1 }, endPoint: D2D_POINT_2F { x: end.0, y: end.1 } };
                if let (Ok(b), Ok(g)) = (self.d2d_ctx.CreateLinearGradientBrush(&props, None, &coll), self.d2d_factory.CreateRoundedRectangleGeometry(&rect.to_rounded_rect(radius))) {
                    self.d2d_ctx.FillGeometry(&g, &b, None);
                }
            }
        }
    }
    fn fill_radial_glow(&self, cx: f32, cy: f32, rx: f32, ry: f32, inner: Rgba, outer: Rgba) {
        let st = [D2D1_GRADIENT_STOP { position: 0.0, color: inner.to_d2d() }, D2D1_GRADIENT_STOP { position: 1.0, color: outer.to_d2d() }];
        unsafe {
            if let Ok(coll) = self.d2d_ctx.CreateGradientStopCollection(&st, D2D1_COLOR_SPACE_SRGB, D2D1_COLOR_SPACE_SRGB, D2D1_BUFFER_PRECISION_8BPC_UNORM, D2D1_EXTEND_MODE_CLAMP, D2D1_COLOR_INTERPOLATION_MODE_PREMULTIPLIED) {
                let props = D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES { center: D2D_POINT_2F { x: cx, y: cy }, gradientOriginOffset: D2D_POINT_2F::default(), radiusX: rx, radiusY: ry };
                if let Ok(b) = self.d2d_ctx.CreateRadialGradientBrush(&props, None, &coll) {
                    self.d2d_ctx.FillEllipse(&D2D1_ELLIPSE { point: D2D_POINT_2F { x: cx, y: cy }, radiusX: rx, radiusY: ry }, &b);
                }
            }
        }
    }
    fn draw_image_rounded(&mut self, key: &str, data: &str, rect: RectF, radius: f32) -> Option<Rgba> {
        let (bmp, acc, w, h) = match self.bitmaps.get(key) {
            Some(v) => v.clone(),
            None => {
                let (iw, ih, bgra, acc) = decode_b64_to_premul_bgra(data)?;
                let props = D2D1_BITMAP_PROPERTIES1 { pixelFormat: D2D1_PIXEL_FORMAT { format: DXGI_FORMAT_B8G8R8A8_UNORM, alphaMode: D2D1_ALPHA_MODE_PREMULTIPLIED }, dpiX: 96.0, dpiY: 96.0, bitmapOptions: D2D1_BITMAP_OPTIONS_NONE, colorContext: std::mem::ManuallyDrop::new(None) };
                let bmp = unsafe { self.d2d_ctx.CreateBitmap(D2D_SIZE_U { width: iw, height: ih }, Some(bgra.as_ptr() as *const _), iw * 4, &props).ok()? };
                self.bitmaps.insert(key.into(), (bmp.clone(), acc, iw, ih));
                (bmp, acc, iw, ih)
            }
        };
        let scale = (rect.w / w.max(1) as f32).max(rect.h / h.max(1) as f32);
        let ip = D2D1_IMAGE_BRUSH_PROPERTIES { sourceRectangle: RectF::new(0.0, 0.0, w as f32, h as f32).to_d2d_rect(), extendModeX: D2D1_EXTEND_MODE_CLAMP, extendModeY: D2D1_EXTEND_MODE_CLAMP, interpolationMode: D2D1_INTERPOLATION_MODE_LINEAR };
        unsafe {
            if let Ok(br) = self.d2d_ctx.CreateImageBrush(&bmp, &ip, None) {
                br.SetTransform(&Matrix3x2 { M11: scale, M12: 0.0, M21: 0.0, M22: scale, M31: rect.x + (rect.w - w as f32 * scale) * 0.5, M32: rect.y + (rect.h - h as f32 * scale) * 0.5 });
                if radius > 0.0 { self.d2d_ctx.FillRoundedRectangle(&rect.to_rounded_rect(radius), &br); } else { self.d2d_ctx.FillRectangle(&rect.to_d2d_rect(), &br); }
            }
        }
        acc
    }
    fn draw_text(&self, text: &str, rect: RectF, style: &TextStyle<'_>) {
        if let Some(l) = build_dwrite_layout(&self.dwrite, text, rect.w, rect.h, style) {
            unsafe { if let Ok(b) = self.d2d_ctx.CreateSolidColorBrush(&style.color.to_d2d(), None) { self.d2d_ctx.DrawTextLayout(D2D_POINT_2F { x: rect.x, y: rect.y }, &l, &b, D2D1_DRAW_TEXT_OPTIONS_CLIP); } }
        }
    }
    fn measure_text_width(&self, text: &str, style: &TextStyle<'_>) -> f32 {
        let st = TextStyle { ellipsis: false, align: TextAlign::Left, ..*style };
        let Some(l) = build_dwrite_layout(&self.dwrite, text, 4096.0, 256.0, &st) else { return 0.0; };
        let mut m = DWRITE_TEXT_METRICS::default();
        unsafe { if l.GetMetrics(&mut m).is_ok() { m.widthIncludingTrailingWhitespace } else { 0.0 } }
    }
    fn push_rounded_clip(&self, rect: RectF, radius: f32) {
        unsafe {
            if let Ok(g) = self.d2d_factory.CreateRoundedRectangleGeometry(&rect.to_rounded_rect(radius)) {
                if let Ok(mask) = g.cast::<ID2D1Geometry>() {
                    self.d2d_ctx.PushLayer(&D2D1_LAYER_PARAMETERS1 { contentBounds: rect.to_d2d_rect(), geometricMask: std::mem::ManuallyDrop::new(Some(mask)), maskAntialiasMode: D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, maskTransform: Matrix3x2::identity(), opacity: 1.0, opacityBrush: std::mem::ManuallyDrop::new(None), layerOptions: D2D1_LAYER_OPTIONS1_NONE }, None);
                }
            }
        }
    }
    fn pop_clip(&self) { unsafe { self.d2d_ctx.PopLayer(); } }
}
