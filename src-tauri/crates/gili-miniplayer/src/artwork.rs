use crate::model::DecodedBitmap;
use base64::Engine;
use image::imageops::FilterType;
use image::{DynamicImage, GenericImageView, RgbaImage};
use std::sync::Arc;

pub struct DecodedArtwork {
    pub cover: DecodedBitmap,
    pub blurred_backdrop: DecodedBitmap,
    pub dominant_hex: String,
}

/// Decodes a data-URL or raw base64 thumbnail string into a sharp cover bitmap,
/// a saturated blurred ambient backdrop, and the dominant accent hex color.
pub fn decode_artwork_from_thumbnail(raw: &str) -> Option<DecodedArtwork> {
    let trimmed = raw.trim();
    if trimmed.is_empty() {
        return None;
    }

    let bytes = if let Some(comma) = trimmed.find("base64,") {
        let payload = &trimmed[comma + 7..];
        base64::engine::general_purpose::STANDARD.decode(payload).ok()?
    } else if !trimmed.starts_with("http://") && !trimmed.starts_with("https://") {
        base64::engine::general_purpose::STANDARD.decode(trimmed).ok()?
    } else {
        return None;
    };

    let img = image::load_from_memory(&bytes).ok()?;
    let dominant_hex = extract_dominant_hex(&img);

    // Cover thumbnail: crop center square and resize to 120x120 (crisp up to 2x DPI)
    let cover_rgba = crop_square_rgba(&img, 120);
    let cover = rgba_to_bgra_premul(&cover_rgba);

    // Ambient backdrop: downsample -> boost saturation (~185%) -> Gaussian blur
    let small = img.resize_to_fill(96, 96, FilterType::Triangle).to_rgba8();
    let saturated = saturate_rgba(&small, 1.85);
    let blurred = image::imageops::blur(&saturated, 8.5);
    let blurred_backdrop = rgba_to_bgra_premul(&blurred);

    Some(DecodedArtwork {
        cover,
        blurred_backdrop,
        dominant_hex,
    })
}

fn crop_square_rgba(img: &DynamicImage, size: u32) -> RgbaImage {
    let (w, h) = img.dimensions();
    let side = w.min(h).max(1);
    let x = (w.saturating_sub(side)) / 2;
    let y = (h.saturating_sub(side)) / 2;
    img.crop_imm(x, y, side, side)
        .resize_exact(size, size, FilterType::Triangle)
        .to_rgba8()
}

fn saturate_rgba(src: &RgbaImage, factor: f32) -> RgbaImage {
    let mut out = src.clone();
    for px in out.pixels_mut() {
        let r = px[0] as f32;
        let g = px[1] as f32;
        let b = px[2] as f32;
        let lum = 0.2126 * r + 0.7152 * g + 0.0722 * b;
        px[0] = (lum + (r - lum) * factor).clamp(0.0, 255.0) as u8;
        px[1] = (lum + (g - lum) * factor).clamp(0.0, 255.0) as u8;
        px[2] = (lum + (b - lum) * factor).clamp(0.0, 255.0) as u8;
    }
    out
}

fn rgba_to_bgra_premul(img: &RgbaImage) -> DecodedBitmap {
    let (w, h) = img.dimensions();
    let mut out = Vec::with_capacity((w * h * 4) as usize);
    for px in img.pixels() {
        let a = px[3] as f32 / 255.0;
        out.push((px[2] as f32 * a).round() as u8);
        out.push((px[1] as f32 * a).round() as u8);
        out.push((px[0] as f32 * a).round() as u8);
        out.push(px[3]);
    }
    DecodedBitmap {
        width: w,
        height: h,
        bgra_premul: Arc::new(out),
    }
}

fn extract_dominant_hex(img: &DynamicImage) -> String {
    let tiny = img.resize_exact(24, 24, FilterType::Triangle).to_rgba8();
    let mut sum_r = 0.0_f64;
    let mut sum_g = 0.0_f64;
    let mut sum_b = 0.0_f64;
    let mut total_w = 0.0_f64;

    for px in tiny.pixels() {
        if px[3] < 128 {
            continue;
        }
        let r = px[0] as f64;
        let g = px[1] as f64;
        let b = px[2] as f64;
        let max_c = r.max(g).max(b);
        let min_c = r.min(g).min(b);
        let sat = if max_c > 0.0 { (max_c - min_c) / max_c } else { 0.0 };
        let lum = (r + g + b) / 3.0;
        if lum < 24.0 || lum > 235.0 {
            continue;
        }
        let weight = 0.25 + sat * 2.5;
        sum_r += r * weight;
        sum_g += g * weight;
        sum_b += b * weight;
        total_w += weight;
    }

    if total_w <= 0.01 {
        return "#121216".to_string();
    }

    let r = (sum_r / total_w).clamp(0.0, 255.0) as u8;
    let g = (sum_g / total_w).clamp(0.0, 255.0) as u8;
    let b = (sum_b / total_w).clamp(0.0, 255.0) as u8;
    format!("#{r:02X}{g:02X}{b:02X}")
}
