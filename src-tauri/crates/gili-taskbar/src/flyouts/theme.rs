use gili_core::color::RgbaColor;
use gili_native_gfx::{GfxCanvas, GradientStop, PointF, RectF};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum FlyoutThemeMode {
    Solid,
    Liquid,
}

/// Exact Rust port of `src/styles/taskbarTheme.css` (Boards 87 to 98).
#[derive(Debug, Clone, Copy)]
pub struct FlyoutPalette {
    pub is_light: bool,
    pub is_liquid: bool,
    pub surface_bg: RgbaColor,
    pub surface_border: RgbaColor,
    pub surface_radius: f32,
    pub card_bg: RgbaColor,
    pub card_muted: RgbaColor,
    pub card_border: RgbaColor,
    pub card_radius: f32,
    pub chip_bg: RgbaColor,
    pub chip_hover: RgbaColor,
    pub chip_border: RgbaColor,
    pub subtle_bg: RgbaColor,
    pub border: RgbaColor,
    pub control_bg: RgbaColor,
    pub control_border: RgbaColor,
    pub separator: RgbaColor,
    pub text: RgbaColor,
    pub text_2: RgbaColor,
    pub text_muted: RgbaColor,
    pub accent: RgbaColor,
    pub accent_hover: RgbaColor,
    pub accent_text: RgbaColor,
    pub link: RgbaColor,
    pub tile_active_bg: RgbaColor,
    pub tile_active_border: RgbaColor,
    pub tile_active_text: RgbaColor,
    pub tile_active_subtext: RgbaColor,
    pub switch_off: RgbaColor,
    pub switch_thumb: RgbaColor,
    pub status_green: RgbaColor,
    pub status_red: RgbaColor,
    pub danger_bg: RgbaColor,
    pub danger_text: RgbaColor,
    pub warning_text: RgbaColor,
    pub slider_track: RgbaColor,
    pub slider_fill: RgbaColor,
    pub item_hover: RgbaColor,
    pub item_selected: RgbaColor,
}

impl FlyoutPalette {
    pub fn resolve(mode: FlyoutThemeMode, is_light: bool) -> Self {
        match (mode, is_light) {
            (FlyoutThemeMode::Solid, false) => Self {
                is_light: false,
                is_liquid: false,
                surface_bg: RgbaColor::rgb(0x11, 0x11, 0x14),
                surface_border: RgbaColor::WHITE.with_alpha(0.10),
                surface_radius: 24.0,
                card_bg: RgbaColor::rgb(0x16, 0x17, 0x1d),
                card_muted: RgbaColor::rgb(0x1a, 0x1b, 0x22),
                card_border: RgbaColor::rgb(0x23, 0x24, 0x2e),
                card_radius: 16.0,
                chip_bg: RgbaColor::WHITE.with_alpha(0.07),
                chip_hover: RgbaColor::WHITE.with_alpha(0.13),
                chip_border: RgbaColor::WHITE.with_alpha(0.10),
                subtle_bg: RgbaColor::WHITE.with_alpha(0.06),
                border: RgbaColor::WHITE.with_alpha(0.12),
                control_bg: RgbaColor::rgb(0x0c, 0x0d, 0x11),
                control_border: RgbaColor::rgb(0x26, 0x27, 0x32),
                separator: RgbaColor::rgb(0x23, 0x24, 0x2e),
                text: RgbaColor::rgb(0xf4, 0xf4, 0xf5),
                text_2: RgbaColor::new(0xf4, 0xf4, 0xf5, 0.76),
                text_muted: RgbaColor::rgb(0xa1, 0xa1, 0xaa),
                accent: RgbaColor::rgb(0x25, 0x63, 0xeb),
                accent_hover: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
                accent_text: RgbaColor::WHITE,
                link: RgbaColor::rgb(0x60, 0xa5, 0xfa),
                tile_active_bg: RgbaColor::new(59, 130, 246, 0.22),
                tile_active_border: RgbaColor::new(96, 165, 250, 0.45),
                tile_active_text: RgbaColor::rgb(0xf8, 0xfa, 0xfc),
                tile_active_subtext: RgbaColor::rgb(0x93, 0xc5, 0xfd),
                switch_off: RgbaColor::WHITE.with_alpha(0.22),
                switch_thumb: RgbaColor::WHITE,
                status_green: RgbaColor::rgb(0x34, 0xd3, 0x99),
                status_red: RgbaColor::rgb(0xf8, 0x71, 0x71),
                danger_bg: RgbaColor::new(239, 68, 68, 0.16),
                danger_text: RgbaColor::rgb(0xfc, 0xa5, 0xa5),
                warning_text: RgbaColor::rgb(0xfb, 0xbf, 0x24),
                slider_track: RgbaColor::rgb(0x26, 0x27, 0x30),
                slider_fill: RgbaColor::rgb(0x25, 0x63, 0xeb),
                item_hover: RgbaColor::WHITE.with_alpha(0.08),
                item_selected: RgbaColor::new(56, 130, 246, 0.18),
            },
            (FlyoutThemeMode::Liquid, false) => Self {
                is_light: false,
                is_liquid: true,
                surface_bg: RgbaColor::new(18, 19, 34, 0.88),
                surface_border: RgbaColor::WHITE.with_alpha(0.20),
                surface_radius: 24.0,
                card_bg: RgbaColor::WHITE.with_alpha(0.13),
                card_muted: RgbaColor::WHITE.with_alpha(0.10),
                card_border: RgbaColor::WHITE.with_alpha(0.18),
                card_radius: 18.0,
                chip_bg: RgbaColor::WHITE.with_alpha(0.18),
                chip_hover: RgbaColor::WHITE.with_alpha(0.26),
                chip_border: RgbaColor::WHITE.with_alpha(0.22),
                subtle_bg: RgbaColor::WHITE.with_alpha(0.09),
                border: RgbaColor::WHITE.with_alpha(0.20),
                control_bg: RgbaColor::new(15, 23, 42, 0.36),
                control_border: RgbaColor::WHITE.with_alpha(0.22),
                separator: RgbaColor::WHITE.with_alpha(0.18),
                text: RgbaColor::WHITE,
                text_2: RgbaColor::WHITE.with_alpha(0.84),
                text_muted: RgbaColor::WHITE.with_alpha(0.70),
                accent: RgbaColor::rgb(0x25, 0x63, 0xeb),
                accent_hover: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
                accent_text: RgbaColor::WHITE,
                link: RgbaColor::rgb(0x93, 0xc5, 0xfd),
                tile_active_bg: RgbaColor::new(37, 99, 235, 0.56),
                tile_active_border: RgbaColor::new(147, 197, 253, 0.55),
                tile_active_text: RgbaColor::WHITE,
                tile_active_subtext: RgbaColor::rgb(0xdb, 0xea, 0xfe),
                switch_off: RgbaColor::WHITE.with_alpha(0.26),
                switch_thumb: RgbaColor::WHITE,
                status_green: RgbaColor::rgb(0x6e, 0xe7, 0xb7),
                status_red: RgbaColor::rgb(0xfc, 0xa5, 0xa5),
                danger_bg: RgbaColor::new(239, 68, 68, 0.24),
                danger_text: RgbaColor::rgb(0xfe, 0xca, 0xca),
                warning_text: RgbaColor::rgb(0xfd, 0xe0, 0x47),
                slider_track: RgbaColor::WHITE.with_alpha(0.24),
                slider_fill: RgbaColor::rgb(0x25, 0x63, 0xeb),
                item_hover: RgbaColor::WHITE.with_alpha(0.22),
                item_selected: RgbaColor::new(56, 130, 246, 0.45),
            },
            (FlyoutThemeMode::Solid, true) => Self {
                is_light: true,
                is_liquid: false,
                surface_bg: RgbaColor::rgb(0xf4, 0xf5, 0xf7),
                surface_border: RgbaColor::new(15, 23, 42, 0.12),
                surface_radius: 24.0,
                card_bg: RgbaColor::WHITE,
                card_muted: RgbaColor::rgb(0xeb, 0xed, 0xf0),
                card_border: RgbaColor::new(15, 23, 42, 0.09),
                card_radius: 16.0,
                chip_bg: RgbaColor::new(15, 23, 42, 0.06),
                chip_hover: RgbaColor::new(15, 23, 42, 0.11),
                chip_border: RgbaColor::new(15, 23, 42, 0.11),
                subtle_bg: RgbaColor::new(15, 23, 42, 0.05),
                border: RgbaColor::new(15, 23, 42, 0.13),
                control_bg: RgbaColor::WHITE,
                control_border: RgbaColor::new(15, 23, 42, 0.16),
                separator: RgbaColor::new(15, 23, 42, 0.10),
                text: RgbaColor::rgb(0x11, 0x18, 0x27),
                text_2: RgbaColor::rgb(0x37, 0x41, 0x51),
                text_muted: RgbaColor::rgb(0x52, 0x52, 0x5b),
                accent: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
                accent_hover: RgbaColor::rgb(0x1e, 0x40, 0xaf),
                accent_text: RgbaColor::WHITE,
                link: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
                tile_active_bg: RgbaColor::new(37, 99, 235, 0.14),
                tile_active_border: RgbaColor::new(37, 99, 235, 0.36),
                tile_active_text: RgbaColor::rgb(0x1e, 0x3a, 0x8a),
                tile_active_subtext: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
                switch_off: RgbaColor::rgb(0x94, 0xa3, 0xb8),
                switch_thumb: RgbaColor::WHITE,
                status_green: RgbaColor::rgb(0x15, 0x80, 0x3d),
                status_red: RgbaColor::rgb(0xb9, 0x1c, 0x1c),
                danger_bg: RgbaColor::new(220, 38, 38, 0.12),
                danger_text: RgbaColor::rgb(0xb9, 0x1c, 0x1c),
                warning_text: RgbaColor::rgb(0xb4, 0x53, 0x09),
                slider_track: RgbaColor::rgb(0xd1, 0xd5, 0xdb),
                slider_fill: RgbaColor::rgb(0x25, 0x63, 0xeb),
                item_hover: RgbaColor::new(15, 23, 42, 0.06),
                item_selected: RgbaColor::new(37, 99, 235, 0.12),
            },
            (FlyoutThemeMode::Liquid, true) => Self {
                is_light: true,
                is_liquid: true,
                surface_bg: RgbaColor::new(241, 245, 249, 0.88),
                surface_border: RgbaColor::new(15, 23, 42, 0.15),
                surface_radius: 24.0,
                card_bg: RgbaColor::WHITE.with_alpha(0.82),
                card_muted: RgbaColor::new(241, 245, 249, 0.78),
                card_border: RgbaColor::new(15, 23, 42, 0.10),
                card_radius: 18.0,
                chip_bg: RgbaColor::WHITE.with_alpha(0.72),
                chip_hover: RgbaColor::WHITE.with_alpha(0.92),
                chip_border: RgbaColor::new(15, 23, 42, 0.12),
                subtle_bg: RgbaColor::new(15, 23, 42, 0.06),
                border: RgbaColor::new(15, 23, 42, 0.14),
                control_bg: RgbaColor::WHITE.with_alpha(0.88),
                control_border: RgbaColor::new(15, 23, 42, 0.16),
                separator: RgbaColor::new(15, 23, 42, 0.12),
                text: RgbaColor::rgb(0x11, 0x18, 0x27),
                text_2: RgbaColor::rgb(0x37, 0x41, 0x51),
                text_muted: RgbaColor::rgb(0x4b, 0x55, 0x63),
                accent: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
                accent_hover: RgbaColor::rgb(0x1e, 0x40, 0xaf),
                accent_text: RgbaColor::WHITE,
                link: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
                tile_active_bg: RgbaColor::new(37, 99, 235, 0.16),
                tile_active_border: RgbaColor::new(37, 99, 235, 0.40),
                tile_active_text: RgbaColor::rgb(0x1e, 0x3a, 0x8a),
                tile_active_subtext: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
                switch_off: RgbaColor::rgb(0x94, 0xa3, 0xb8),
                switch_thumb: RgbaColor::WHITE,
                status_green: RgbaColor::rgb(0x15, 0x80, 0x3d),
                status_red: RgbaColor::rgb(0xb9, 0x1c, 0x1c),
                danger_bg: RgbaColor::new(220, 38, 38, 0.14),
                danger_text: RgbaColor::rgb(0xb9, 0x1c, 0x1c),
                warning_text: RgbaColor::rgb(0xb4, 0x53, 0x09),
                slider_track: RgbaColor::new(15, 23, 42, 0.16),
                slider_fill: RgbaColor::rgb(0x25, 0x63, 0xeb),
                item_hover: RgbaColor::new(15, 23, 42, 0.08),
                item_selected: RgbaColor::new(37, 99, 235, 0.14),
            },
        }
    }
}

/// Paints `.gili-flyout-container` background, liquid glass gradient, inset highlights, and border.
pub fn paint_flyout_shell(canvas: &mut GfxCanvas<'_>, rect: RectF, pal: &FlyoutPalette) {
    let r = pal.surface_radius;
    canvas.fill_rounded_rect(rect, r, pal.surface_bg);

    if pal.is_liquid {
        let clipped = canvas.push_clip_rounded_rect(rect, r);
        let stops = if pal.is_light {
            [
                GradientStop { pos: 0.0, color: RgbaColor::WHITE.with_alpha(0.90) },
                GradientStop { pos: 0.55, color: RgbaColor::new(248, 250, 252, 0.84) },
                GradientStop { pos: 1.0, color: RgbaColor::new(241, 245, 249, 0.88) },
            ]
        } else {
            [
                GradientStop { pos: 0.0, color: RgbaColor::WHITE.with_alpha(0.14) },
                GradientStop { pos: 0.48, color: RgbaColor::WHITE.with_alpha(0.04) },
                GradientStop { pos: 1.0, color: RgbaColor::WHITE.with_alpha(0.08) },
            ]
        };
        canvas.fill_linear_gradient_rect(
            rect,
            PointF::new(rect.x, rect.y),
            PointF::new(rect.x, rect.bottom()),
            &stops,
        );
        if clipped {
            canvas.pop_layer();
        }
        let inset_col = if pal.is_light {
            RgbaColor::WHITE.with_alpha(0.55)
        } else {
            RgbaColor::WHITE.with_alpha(0.16)
        };
        canvas.stroke_rounded_rect(rect.inset(1.5, 1.5), (r - 1.5).max(1.0), inset_col, 1.0);
    } else {
        let inset_col = if pal.is_light {
            RgbaColor::WHITE.with_alpha(0.50)
        } else {
            RgbaColor::WHITE.with_alpha(0.04)
        };
        canvas.stroke_rounded_rect(rect.inset(1.5, 1.5), (r - 1.5).max(1.0), inset_col, 1.0);
    }

    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), (r - 0.5).max(1.0), pal.surface_border, 1.0);
}

pub fn paint_flyout_card(canvas: &mut GfxCanvas<'_>, rect: RectF, radius: f32, pal: &FlyoutPalette) {
    canvas.fill_rounded_rect(rect, radius, pal.card_bg);
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), (radius - 0.5).max(1.0), pal.card_border, 1.0);
}

pub fn paint_flyout_chip(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    radius: f32,
    hovered: bool,
    pal: &FlyoutPalette,
) {
    let bg = if hovered { pal.chip_hover } else { pal.chip_bg };
    canvas.fill_rounded_rect(rect, radius, bg);
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), (radius - 0.5).max(1.0), pal.chip_border, 1.0);
}
