use super::primitives::Rgba;

const HUE_BINS: usize = 36;

/// Extracts a vibrant dominant accent color from straight RGBA8 pixels for ambient glow.
pub fn extract_dominant_accent_from_rgba(rgba: &[u8]) -> Option<Rgba> {
    if rgba.len() < 4 {
        return None;
    }

    let pixel_count = rgba.len() / 4;
    let step = (pixel_count / 2048).max(1);
    let mut bins = [(0.0f32, 0.0f32, 0.0f32, 0.0f32); HUE_BINS];
    let mut fallback = (0.0f32, 0.0f32, 0.0f32, 0.0f32);

    for idx in (0..pixel_count).step_by(step) {
        let base = idx * 4;
        let a = rgba[base + 3];
        if a < 48 {
            continue;
        }
        let r = rgba[base] as f32 / 255.0;
        let g = rgba[base + 1] as f32 / 255.0;
        let b = rgba[base + 2] as f32 / 255.0;

        let max = r.max(g).max(b);
        let min = r.min(g).min(b);
        let delta = max - min;
        let lum = (max + min) * 0.5;

        if lum > 0.08 && lum < 0.94 {
            fallback.0 += r;
            fallback.1 += g;
            fallback.2 += b;
            fallback.3 += 1.0;
        }

        if delta < 0.08 || lum < 0.10 || lum > 0.90 {
            continue;
        }

        let sat = delta / (1.0 - (2.0 * lum - 1.0).abs()).max(0.001);
        if sat < 0.20 {
            continue;
        }

        let hue = if (max - r).abs() < 1e-6 {
            ((g - b) / delta).rem_euclid(6.0)
        } else if (max - g).abs() < 1e-6 {
            (b - r) / delta + 2.0
        } else {
            (r - g) / delta + 4.0
        } / 6.0;

        let bin = ((hue * HUE_BINS as f32) as usize).min(HUE_BINS - 1);
        let lum_weight = 1.0 - ((lum - 0.52).abs() * 1.4).min(0.75);
        let weight = sat * sat * lum_weight;
        bins[bin].0 += r * weight;
        bins[bin].1 += g * weight;
        bins[bin].2 += b * weight;
        bins[bin].3 += weight;
    }

    if let Some(&(wr, wg, wb, w)) = bins
        .iter()
        .filter(|b| b.3 > 0.0)
        .max_by(|a, b| a.3.total_cmp(&b.3))
    {
        return Some(boost_glow_vibrancy(wr / w, wg / w, wb / w));
    }

    if fallback.3 > 0.0 {
        let count = fallback.3;
        return Some(Rgba::rgba(
            (fallback.0 / count).clamp(0.18, 0.92),
            (fallback.1 / count).clamp(0.18, 0.92),
            (fallback.2 / count).clamp(0.18, 0.92),
            1.0,
        ));
    }

    None
}

fn boost_glow_vibrancy(r: f32, g: f32, b: f32) -> Rgba {
    let max = r.max(g).max(b);
    let min = r.min(g).min(b);
    let mid = (max + min) * 0.5;
    let boost = 1.18;
    let scale_down = if max > 0.0 && max < 0.55 {
        0.55 / max
    } else {
        1.0
    };
    let nr = ((mid + (r - mid) * boost) * scale_down).clamp(0.0, 1.0);
    let ng = ((mid + (g - mid) * boost) * scale_down).clamp(0.0, 1.0);
    let nb = ((mid + (b - mid) * boost) * scale_down).clamp(0.0, 1.0);
    Rgba::rgba(nr, ng, nb, 1.0)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn prefers_vibrant_hue_over_dark_background() {
        let mut pixels = Vec::new();
        for _ in 0..80 {
            pixels.extend_from_slice(&[18, 18, 22, 255]);
        }
        for _ in 0..20 {
            pixels.extend_from_slice(&[34, 197, 94, 255]);
        }

        let accent = extract_dominant_accent_from_rgba(&pixels).expect("accent extracted");
        assert!(accent.g > accent.r && accent.g > accent.b);
    }

    #[test]
    fn empty_or_transparent_returns_none() {
        assert!(extract_dominant_accent_from_rgba(&[]).is_none());
        assert!(extract_dominant_accent_from_rgba(&[255, 0, 0, 0]).is_none());
    }
}
