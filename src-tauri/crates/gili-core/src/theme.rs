use crate::color::RgbaColor;

/// 1:1 mirror of src/components/standby/standbyTheme.ts
#[derive(Debug, Clone, Copy)]
pub struct StandbyPalette {
    pub night: bool,
    pub bg: RgbaColor,
    pub card_bg_top: RgbaColor,
    pub card_bg_bottom: RgbaColor,
    pub card_border: RgbaColor,
    pub hud_bg: RgbaColor,
    pub text_primary: RgbaColor,
    pub text_secondary: RgbaColor,
    pub accent: RgbaColor,
    pub accent_hex_is_mist: bool,
    pub muted_chip_bg: RgbaColor,
    pub control_bg: RgbaColor,
}

const NIGHT_RED: RgbaColor = RgbaColor::rgb(0xff, 0x45, 0x3a);
const NIGHT_SOFT_RED: RgbaColor = RgbaColor::rgb(0xff, 0x69, 0x61);

impl StandbyPalette {
    pub fn resolve(night: bool, accent_hex: &str) -> Self {
        if night {
            return Self {
                night: true,
                bg: RgbaColor::BLACK,
                card_bg_top: RgbaColor::rgb(0x12, 0x06, 0x07),
                card_bg_bottom: RgbaColor::rgb(0x12, 0x06, 0x07),
                card_border: RgbaColor::new(255, 69, 58, 0.26),
                hud_bg: RgbaColor::new(18, 6, 7, 0.88),
                text_primary: NIGHT_RED,
                text_secondary: NIGHT_SOFT_RED,
                accent: NIGHT_RED,
                accent_hex_is_mist: false,
                muted_chip_bg: RgbaColor::new(255, 69, 58, 0.14),
                control_bg: RgbaColor::new(255, 69, 58, 0.18),
            };
        }

        let trimmed = accent_hex.trim();
        let default_mist = RgbaColor::rgb(0xf5, 0xf5, 0xf7);
        let accent = if trimmed.is_empty() {
            default_mist
        } else {
            RgbaColor::from_hex_or(trimmed, default_mist)
        };
        let is_mist = trimmed.is_empty() || trimmed.eq_ignore_ascii_case("#f5f5f7");

        Self {
            night: false,
            bg: RgbaColor::BLACK,
            card_bg_top: RgbaColor::new(28, 28, 34, 0.84),
            card_bg_bottom: RgbaColor::new(14, 14, 18, 0.92),
            card_border: RgbaColor::new(255, 255, 255, 0.12),
            hud_bg: RgbaColor::new(18, 18, 22, 0.72),
            text_primary: default_mist,
            text_secondary: RgbaColor::rgb(0xa8, 0xa8, 0xb3),
            accent,
            accent_hex_is_mist: is_mist,
            muted_chip_bg: RgbaColor::new(255, 255, 255, 0.08),
            control_bg: RgbaColor::new(255, 255, 255, 0.12),
        }
    }
}
