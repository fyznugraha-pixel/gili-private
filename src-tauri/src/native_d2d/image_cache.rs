use std::collections::HashMap;
use std::io::Cursor;

use base64::{engine::general_purpose::STANDARD, Engine as _};
use image::imageops::FilterType;
use windows::Foundation::Numerics::Matrix3x2;
use windows::Win32::Graphics::Direct2D::Common::{
    D2D1_ALPHA_MODE_PREMULTIPLIED, D2D1_PIXEL_FORMAT, D2D_SIZE_U,
};
use windows::Win32::Graphics::Direct2D::{
    ID2D1Bitmap1, D2D1_BITMAP_OPTIONS_NONE, D2D1_BITMAP_PROPERTIES1, D2D1_EXTEND_MODE_CLAMP,
    D2D1_IMAGE_BRUSH_PROPERTIES, D2D1_INTERPOLATION_MODE_LINEAR,
};
use windows::Win32::Graphics::Dxgi::Common::DXGI_FORMAT_B8G8R8A8_UNORM;

use super::accent::extract_dominant_accent_from_rgba;
use super::primitives::{RectF, Rgba};
use super::surface::D2dCompositionSurface;

struct CachedBitmap {
    bitmap: ID2D1Bitmap1,
    accent: Option<Rgba>,
    width: u32,
    height: u32,
    last_used: u64,
}

pub struct BitmapCache {
    entries: HashMap<String, CachedBitmap>,
    capacity: usize,
    seq: u64,
}

impl BitmapCache {
    pub fn new(capacity: usize) -> Self {
        Self { entries: HashMap::new(), capacity: capacity.max(1), seq: 0 }
    }

    pub fn clear(&mut self) {
        self.entries.clear();
        self.seq = 0;
    }

    fn get(&mut self, key: &str) -> Option<(ID2D1Bitmap1, Option<Rgba>, u32, u32)> {
        let entry = self.entries.get_mut(key)?;
        self.seq = self.seq.saturating_add(1);
        entry.last_used = self.seq;
        Some((entry.bitmap.clone(), entry.accent, entry.width, entry.height))
    }

    fn insert(&mut self, key: String, bitmap: ID2D1Bitmap1, accent: Option<Rgba>, width: u32, height: u32) {
        self.seq = self.seq.saturating_add(1);
        if self.entries.len() >= self.capacity && !self.entries.contains_key(&key) {
            if let Some(oldest) = self.entries.iter().min_by_key(|(_, e)| e.last_used).map(|(k, _)| k.clone()) {
                self.entries.remove(&oldest);
            }
        }
        self.entries.insert(key, CachedBitmap { bitmap, accent, width, height, last_used: self.seq });
    }
}

impl D2dCompositionSurface {
    /// Draws a base64 / data-URI image clipped to `radius` using an `ID2D1ImageBrush`.
    pub fn draw_cached_image_rounded(
        &mut self,
        cache_key: &str,
        data_uri_or_b64: &str,
        rect: RectF,
        radius: f32,
    ) -> Option<Rgba> {
        if cache_key.is_empty() || rect.w <= 0.0 || rect.h <= 0.0 {
            return None;
        }
        let (bitmap, accent, bmp_w, bmp_h) = match self.bitmap_cache.get(cache_key) {
            Some(found) => found,
            None => {
                let (w, h, rgba) = decode_image_rgba(data_uri_or_b64)?;
                let accent = extract_dominant_accent_from_rgba(&rgba);
                let bgra = rgba_to_premul_bgra(&rgba);
                let bitmap = self.upload_bgra_bitmap(w, h, &bgra)?;
                self.bitmap_cache.insert(cache_key.to_string(), bitmap.clone(), accent, w, h);
                (bitmap, accent, w, h)
            }
        };

        let bw = bmp_w.max(1) as f32;
        let bh = bmp_h.max(1) as f32;
        let scale = (rect.w / bw).max(rect.h / bh);
        let props = D2D1_IMAGE_BRUSH_PROPERTIES {
            sourceRectangle: RectF::new(0.0, 0.0, bw, bh).to_d2d_rect(),
            extendModeX: D2D1_EXTEND_MODE_CLAMP,
            extendModeY: D2D1_EXTEND_MODE_CLAMP,
            interpolationMode: D2D1_INTERPOLATION_MODE_LINEAR,
        };
        unsafe {
            if let Ok(brush) = self.d2d_ctx.CreateImageBrush(&bitmap, &props, None) {
                brush.SetTransform(&Matrix3x2 {
                    M11: scale,
                    M12: 0.0,
                    M21: 0.0,
                    M22: scale,
                    M31: rect.x + (rect.w - bw * scale) * 0.5,
                    M32: rect.y + (rect.h - bh * scale) * 0.5,
                });
                if radius > 0.0 {
                    self.d2d_ctx.FillRoundedRectangle(&rect.to_rounded_rect(radius), &brush);
                } else {
                    self.d2d_ctx.FillRectangle(&rect.to_d2d_rect(), &brush);
                }
            }
        }
        accent
    }

    fn upload_bgra_bitmap(&self, width: u32, height: u32, bgra: &[u8]) -> Option<ID2D1Bitmap1> {
        let props = D2D1_BITMAP_PROPERTIES1 {
            pixelFormat: D2D1_PIXEL_FORMAT {
                format: DXGI_FORMAT_B8G8R8A8_UNORM,
                alphaMode: D2D1_ALPHA_MODE_PREMULTIPLIED,
            },
            dpiX: self.dpi(),
            dpiY: self.dpi(),
            bitmapOptions: D2D1_BITMAP_OPTIONS_NONE,
            colorContext: std::mem::ManuallyDrop::new(None),
        };
        unsafe {
            self.d2d_ctx
                .CreateBitmap(D2D_SIZE_U { width, height }, Some(bgra.as_ptr() as *const _), width * 4, &props)
                .ok()
        }
    }
}

fn decode_image_rgba(data_uri_or_b64: &str) -> Option<(u32, u32, Vec<u8>)> {
    let trimmed = data_uri_or_b64.trim();
    if trimmed.is_empty() { return None; }
    let b64 = trimmed.find(";base64,").map_or(trimmed, |i| &trimmed[i + 8..]);
    let bytes = STANDARD.decode(b64).ok()?;
    let mut img = image::ImageReader::new(Cursor::new(&bytes)).with_guessed_format().ok()?.decode().ok()?;
    if img.width().max(img.height()) > 512 {
        img = img.resize(512, 512, FilterType::Triangle);
    }
    let rgba = img.to_rgba8();
    let (w, h) = rgba.dimensions();
    if w == 0 || h == 0 { None } else { Some((w, h, rgba.into_raw())) }
}

fn rgba_to_premul_bgra(rgba: &[u8]) -> Vec<u8> {
    let mut out = vec![0u8; rgba.len()];
    for (src, dst) in rgba.chunks_exact(4).zip(out.chunks_exact_mut(4)) {
        let a = src[3] as u16;
        dst[0] = ((src[2] as u16 * a + 127) / 255) as u8;
        dst[1] = ((src[1] as u16 * a + 127) / 255) as u8;
        dst[2] = ((src[0] as u16 * a + 127) / 255) as u8;
        dst[3] = src[3];
    }
    out
}
