use windows::Win32::Graphics::Direct2D::Common::{D2D1_COLOR_F, D2D_RECT_F};
use windows::Win32::Graphics::Direct2D::D2D1_ROUNDED_RECT;

#[derive(Clone, Copy, Debug, PartialEq, Default)]
pub struct RectF {
    pub x: f32,
    pub y: f32,
    pub w: f32,
    pub h: f32,
}

impl RectF {
    pub const fn new(x: f32, y: f32, w: f32, h: f32) -> Self {
        Self { x, y, w, h }
    }

    pub fn contains(&self, px: f32, py: f32) -> bool {
        px >= self.x && px <= self.x + self.w && py >= self.y && py <= self.y + self.h
    }

    pub fn inset(&self, dx: f32, dy: f32) -> Self {
        Self {
            x: self.x + dx,
            y: self.y + dy,
            w: (self.w - dx * 2.0).max(0.0),
            h: (self.h - dy * 2.0).max(0.0),
        }
    }

    pub fn to_d2d_rect(&self) -> D2D_RECT_F {
        D2D_RECT_F {
            left: self.x,
            top: self.y,
            right: self.x + self.w,
            bottom: self.y + self.h,
        }
    }

    pub fn to_rounded_rect(&self, radius: f32) -> D2D1_ROUNDED_RECT {
        let max_r = (self.w.min(self.h) * 0.5).max(0.0);
        let r = radius.clamp(0.0, max_r);
        D2D1_ROUNDED_RECT {
            rect: self.to_d2d_rect(),
            radiusX: r,
            radiusY: r,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Default)]
pub struct Rgba {
    pub r: f32,
    pub g: f32,
    pub b: f32,
    pub a: f32,
}

impl Rgba {
    pub const WHITE: Self = Self::rgba(1.0, 1.0, 1.0, 1.0);
    pub const BLACK: Self = Self::rgba(0.0, 0.0, 0.0, 1.0);
    pub const TRANSPARENT: Self = Self::rgba(0.0, 0.0, 0.0, 0.0);

    pub const fn rgba(r: f32, g: f32, b: f32, a: f32) -> Self {
        Self { r, g, b, a }
    }

    pub fn from_rgb8(r: u8, g: u8, b: u8, a: f32) -> Self {
        Self {
            r: r as f32 / 255.0,
            g: g as f32 / 255.0,
            b: b as f32 / 255.0,
            a: a.clamp(0.0, 1.0),
        }
    }

    pub fn from_hex(hex: &str, alpha: f32) -> Option<Self> {
        let raw = hex.trim().trim_start_matches('#');
        let a = alpha.clamp(0.0, 1.0);
        match raw.len() {
            3 => {
                let r = u8::from_str_radix(&raw[0..1], 16).ok()? * 17;
                let g = u8::from_str_radix(&raw[1..2], 16).ok()? * 17;
                let b = u8::from_str_radix(&raw[2..3], 16).ok()? * 17;
                Some(Self::from_rgb8(r, g, b, a))
            }
            6 => {
                let r = u8::from_str_radix(&raw[0..2], 16).ok()?;
                let g = u8::from_str_radix(&raw[2..4], 16).ok()?;
                let b = u8::from_str_radix(&raw[4..6], 16).ok()?;
                Some(Self::from_rgb8(r, g, b, a))
            }
            8 => {
                let r = u8::from_str_radix(&raw[0..2], 16).ok()?;
                let g = u8::from_str_radix(&raw[2..4], 16).ok()?;
                let b = u8::from_str_radix(&raw[4..6], 16).ok()?;
                let hex_a = u8::from_str_radix(&raw[6..8], 16).ok()? as f32 / 255.0;
                Some(Self::from_rgb8(r, g, b, (hex_a * a).clamp(0.0, 1.0)))
            }
            _ => None,
        }
    }

    pub const fn with_alpha(&self, a: f32) -> Self {
        Self {
            r: self.r,
            g: self.g,
            b: self.b,
            a,
        }
    }

    pub fn perceived_luminance(&self) -> f32 {
        0.2126 * self.r + 0.7152 * self.g + 0.0722 * self.b
    }

    pub const fn to_d2d(&self) -> D2D1_COLOR_F {
        D2D1_COLOR_F {
            r: self.r,
            g: self.g,
            b: self.b,
            a: self.a,
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn rect_contains_and_inset() {
        let r = RectF::new(10.0, 20.0, 100.0, 40.0);
        assert!(r.contains(10.0, 20.0));
        assert!(r.contains(110.0, 60.0));
        assert!(!r.contains(9.9, 25.0));

        let inner = r.inset(5.0, 8.0);
        assert_eq!(inner, RectF::new(15.0, 28.0, 90.0, 24.0));
        assert_eq!(r.inset(60.0, 30.0).w, 0.0);

        let rr = r.to_rounded_rect(50.0);
        assert_eq!(rr.radiusX, 20.0);
        assert_eq!(rr.rect.right, 110.0);
    }

    #[test]
    fn rgba_hex_and_luminance() {
        let blue = Rgba::from_hex("#3882F6", 0.8).expect("valid hex");
        assert!((blue.r - 56.0 / 255.0).abs() < 1e-4);
        assert!((blue.a - 0.8).abs() < 1e-4);
        assert_eq!(blue.with_alpha(0.3).a, 0.3);

        let short = Rgba::from_hex("f0a", 1.0).expect("3-char hex");
        assert_eq!(short, Rgba::from_rgb8(255, 0, 170, 1.0));
        assert!(Rgba::from_hex("invalid", 1.0).is_none());
        assert!(Rgba::WHITE.perceived_luminance() > 0.99);
        assert!(Rgba::BLACK.perceived_luminance() < 0.01);
    }
}
