use std::io::Cursor;

use base64::{engine::general_purpose::STANDARD, Engine as _};
use image::imageops::FilterType;
use windows::core::HSTRING;
use windows::Win32::Foundation::HMODULE;
use windows::Win32::Graphics::Direct3D::{D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP};
use windows::Win32::Graphics::Direct3D11::{
    D3D11CreateDevice, ID3D11Device, ID3D11DeviceContext, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
    D3D11_SDK_VERSION,
};
use windows::Win32::Graphics::DirectWrite::{
    IDWriteFactory, IDWriteTextLayout, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL,
    DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
    DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_TEXT_ALIGNMENT_TRAILING,
    DWRITE_TRIMMING, DWRITE_TRIMMING_GRANULARITY_CHARACTER, DWRITE_WORD_WRAPPING_NO_WRAP,
};

use crate::native_d2d::{extract_dominant_accent_from_rgba, D2dCompositionSurface, RectF, Rgba, TextAlign, TextStyle};

pub trait CardCanvas {
    fn fill_rect(&self, rect: RectF, color: Rgba);
    fn draw_rounded_rect(&self, rect: RectF, radius: f32, fill: Option<Rgba>, stroke: Option<(Rgba, f32)>);
    fn fill_linear_gradient(&self, rect: RectF, radius: f32, start: (f32, f32), end: (f32, f32), stops: &[(f32, Rgba)]);
    fn fill_radial_glow(&self, cx: f32, cy: f32, rx: f32, ry: f32, inner: Rgba, outer: Rgba);
    fn draw_image_rounded(&mut self, key: &str, data: &str, rect: RectF, radius: f32) -> Option<Rgba>;
    fn draw_text(&self, text: &str, rect: RectF, style: &TextStyle<'_>);
    fn measure_text_width(&self, text: &str, style: &TextStyle<'_>) -> f32;
    fn push_rounded_clip(&self, rect: RectF, radius: f32);
    fn pop_clip(&self);
}

impl CardCanvas for D2dCompositionSurface {
    fn fill_rect(&self, rect: RectF, color: Rgba) { self.draw_rounded_rect(rect, 0.0, Some(color), None); }
    fn draw_rounded_rect(&self, rect: RectF, radius: f32, fill: Option<Rgba>, stroke: Option<(Rgba, f32)>) {
        D2dCompositionSurface::draw_rounded_rect(self, rect, radius, fill, stroke);
    }
    fn fill_linear_gradient(&self, rect: RectF, radius: f32, start: (f32, f32), end: (f32, f32), stops: &[(f32, Rgba)]) {
        if let Ok(path) = self.build_rounded_path(rect, radius, radius, radius, radius) {
            if let Ok(geom) = windows::core::Interface::cast(&path) {
                self.fill_linear_gradient_geometry(&geom, start, end, stops);
            }
        }
    }
    fn fill_radial_glow(&self, cx: f32, cy: f32, rx: f32, ry: f32, inner: Rgba, outer: Rgba) {
        D2dCompositionSurface::fill_radial_glow(self, cx, cy, rx, ry, inner, outer);
    }
    fn draw_image_rounded(&mut self, key: &str, data: &str, rect: RectF, radius: f32) -> Option<Rgba> {
        self.draw_cached_image_rounded(key, data, rect, radius)
    }
    fn draw_text(&self, text: &str, rect: RectF, style: &TextStyle<'_>) {
        D2dCompositionSurface::draw_text(self, text, rect, style);
    }
    fn measure_text_width(&self, text: &str, style: &TextStyle<'_>) -> f32 {
        D2dCompositionSurface::measure_text_width(self, text, style)
    }
    fn push_rounded_clip(&self, rect: RectF, radius: f32) {
        D2dCompositionSurface::push_rounded_clip(self, rect, radius);
    }
    fn pop_clip(&self) { D2dCompositionSurface::pop_clip(self); }
}

pub(super) fn create_d3d11() -> windows::core::Result<(ID3D11Device, ID3D11DeviceContext)> {
    for drv in [D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP] {
        let (mut dev, mut ctx) = (None, None);
        if unsafe { D3D11CreateDevice(None, drv, HMODULE::default(), D3D11_CREATE_DEVICE_BGRA_SUPPORT, None, D3D11_SDK_VERSION, Some(&mut dev), None, Some(&mut ctx)) }.is_ok() {
            if let (Some(d), Some(c)) = (dev, ctx) { return Ok((d, c)); }
        }
    }
    Err(windows::core::Error::from_win32())
}

pub(super) fn build_dwrite_layout(dw: &IDWriteFactory, text: &str, max_w: f32, max_h: f32, style: &TextStyle<'_>) -> Option<IDWriteTextLayout> {
    let fam = HSTRING::from(style.font_family);
    let loc = HSTRING::from("en-us");
    let wt = if style.bold { DWRITE_FONT_WEIGHT_BOLD } else { DWRITE_FONT_WEIGHT_NORMAL };
    unsafe {
        let fmt = dw.CreateTextFormat(&fam, None, wt, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, style.font_size.max(1.0), &loc).ok()?;
        let al = match style.align { TextAlign::Left => DWRITE_TEXT_ALIGNMENT_LEADING, TextAlign::Center => DWRITE_TEXT_ALIGNMENT_CENTER, TextAlign::Right => DWRITE_TEXT_ALIGNMENT_TRAILING };
        let _ = fmt.SetTextAlignment(al);
        let _ = fmt.SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        if style.ellipsis {
            let _ = fmt.SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            if let Ok(s) = dw.CreateEllipsisTrimmingSign(&fmt) {
                let _ = fmt.SetTrimming(&DWRITE_TRIMMING { granularity: DWRITE_TRIMMING_GRANULARITY_CHARACTER, delimiter: 0, delimiterCount: 0 }, &s);
            }
        }
        let wide: Vec<u16> = text.encode_utf16().collect();
        dw.CreateTextLayout(&wide, &fmt, max_w.max(1.0), max_h.max(1.0)).ok()
    }
}

pub(super) fn decode_b64_to_premul_bgra(data: &str) -> Option<(u32, u32, Vec<u8>, Option<Rgba>)> {
    let t = data.trim();
    let b64 = t.find(";base64,").map_or(t, |i| &t[i + 8..]);
    let raw = STANDARD.decode(b64).ok()?;
    let mut img = image::ImageReader::new(Cursor::new(&raw)).with_guessed_format().ok()?.decode().ok()?;
    if img.width().max(img.height()) > 768 { img = img.resize(768, 768, FilterType::Triangle); }
    let rgba = img.to_rgba8();
    let (iw, ih) = rgba.dimensions();
    let acc = extract_dominant_accent_from_rgba(&rgba);
    let mut bgra = vec![0u8; (iw * ih * 4) as usize];
    for (s, d) in rgba.as_raw().chunks_exact(4).zip(bgra.chunks_exact_mut(4)) {
        let a = s[3] as u16;
        d[0] = ((s[2] as u16 * a + 127) / 255) as u8;
        d[1] = ((s[1] as u16 * a + 127) / 255) as u8;
        d[2] = ((s[0] as u16 * a + 127) / 255) as u8;
        d[3] = s[3];
    }
    Some((iw, ih, bgra, acc))
}
