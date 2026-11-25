use gili_core::color::RgbaColor;
use gili_native_gfx::{GfxCanvas, GradientStop, PointF, RectF};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum FlyoutThemeMode {
    Solid,
    Liquid,
}

#[derive(Debug, Clone, Copy)]
pub struct FlyoutPalette {
    pub is_light: bool,
    pub is_liquid: bool,
    pub surface_bg: RgbaColor,
    pub surface_border: RgbaColor,
    pub surface_radius: f32,
    pub popover_bg: RgbaColor,
    pub popover_border: RgbaColor,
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
                popover_bg: RgbaColor::new(0x11, 0x13, 0x1a, 0.96),
                popover_border: RgbaColor::WHITE.with_alpha(0.15),
                card_bg: RgbaColor::rgb(0x16, 0x17, 0x1d),
                card_muted: RgbaColor::rgb(0x1a, 0x1b, 0x22),
                card_border: RgbaColor::rgb(0x23, 0x24, 0x2e),
                card_radius: 16.0,
                chip_bg: RgbaColor::WHITE.with_alpha(0.07),
                chip_hover: RgbaColor::WHITE.with_alpha(0.14),
                chip_border: RgbaColor::WHITE.with_alpha(0.10),
                subtle_bg: RgbaColor::WHITE.with_alpha(0.05),
                border: RgbaColor::WHITE.with_alpha(0.12),
                control_bg: RgbaColor::rgb(0x0c, 0x0d, 0x11),
                control_border: RgbaColor::rgb(0x26, 0x27, 0x32),
                separator: RgbaColor::rgb(0x23, 0x24, 0x2e),
                text: RgbaColor::rgb(0xf4, 0xf4, 0xf5),
                text_2: RgbaColor::new(0xf4, 0xf4, 0xf5, 0.78),
                text_muted: RgbaColor::rgb(0xa1, 0xa1, 0xaa),
                accent: RgbaColor::rgb(0x38, 0x82, 0xf6),
                accent_hover: RgbaColor::rgb(0x25, 0x63, 0xeb),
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
                danger_bg: RgbaColor::new(239, 68, 68, 0.18),
                danger_text: RgbaColor::rgb(0xfc, 0xa5, 0xa5),
                warning_text: RgbaColor::rgb(0xfb, 0xbf, 0x24),
                slider_track: RgbaColor::rgb(0x26, 0x27, 0x30),
                slider_fill: RgbaColor::rgb(0x38, 0x82, 0xf6),
                item_hover: RgbaColor::WHITE.with_alpha(0.09),
                item_selected: RgbaColor::new(56, 130, 246, 0.20),
            },
            (FlyoutThemeMode::Liquid, false) => Self {
                is_light: false,
                is_liquid: true,
                surface_bg: RgbaColor::new(18, 19, 34, 0.88),
                surface_border: RgbaColor::WHITE.with_alpha(0.20),
                surface_radius: 24.0,
                popover_bg: RgbaColor::new(17, 19, 28, 0.90),
                popover_border: RgbaColor::WHITE.with_alpha(0.20),
                card_bg: RgbaColor::WHITE.with_alpha(0.11),
                card_muted: RgbaColor::WHITE.with_alpha(0.08),
                card_border: RgbaColor::WHITE.with_alpha(0.16),
                card_radius: 18.0,
                chip_bg: RgbaColor::WHITE.with_alpha(0.16),
                chip_hover: RgbaColor::WHITE.with_alpha(0.24),
                chip_border: RgbaColor::WHITE.with_alpha(0.20),
                subtle_bg: RgbaColor::WHITE.with_alpha(0.08),
                border: RgbaColor::WHITE.with_alpha(0.18),
                control_bg: RgbaColor::new(15, 23, 42, 0.42),
                control_border: RgbaColor::WHITE.with_alpha(0.22),
                separator: RgbaColor::WHITE.with_alpha(0.16),
                text: RgbaColor::WHITE,
                text_2: RgbaColor::WHITE.with_alpha(0.86),
                text_muted: RgbaColor::WHITE.with_alpha(0.70),
                accent: RgbaColor::rgb(0x38, 0x82, 0xf6),
                accent_hover: RgbaColor::rgb(0x25, 0x63, 0xeb),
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
                slider_fill: RgbaColor::rgb(0x38, 0x82, 0xf6),
                item_hover: RgbaColor::WHITE.with_alpha(0.20),
                item_selected: RgbaColor::new(56, 130, 246, 0.42),
            },
            (FlyoutThemeMode::Solid, true) => Self {
                is_light: true,
                is_liquid: false,
                surface_bg: RgbaColor::rgb(0xf4, 0xf5, 0xf7),
                surface_border: RgbaColor::new(15, 23, 42, 0.12),
                surface_radius: 24.0,
                popover_bg: RgbaColor::new(0xf8, 0xfa, 0xfc, 0.96),
                popover_border: RgbaColor::new(15, 23, 42, 0.14),
                card_bg: RgbaColor::WHITE,
                card_muted: RgbaColor::rgb(0xeb, 0xed, 0xf0),
                card_border: RgbaColor::new(15, 23, 42, 0.09),
                card_radius: 16.0,
                chip_bg: RgbaColor::new(15, 23, 42, 0.06),
                chip_hover: RgbaColor::new(15, 23, 42, 0.12),
                chip_border: RgbaColor::new(15, 23, 42, 0.11),
                subtle_bg: RgbaColor::new(15, 23, 42, 0.05),
                border: RgbaColor::new(15, 23, 42, 0.13),
                control_bg: RgbaColor::WHITE,
                control_border: RgbaColor::new(15, 23, 42, 0.16),
                separator: RgbaColor::new(15, 23, 42, 0.10),
                text: RgbaColor::rgb(0x11, 0x18, 0x27),
                text_2: RgbaColor::rgb(0x37, 0x41, 0x51),
                text_muted: RgbaColor::rgb(0x52, 0x52, 0x5b),
                accent: RgbaColor::rgb(0x25, 0x63, 0xeb),
                accent_hover: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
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
                surface_bg: RgbaColor::new(241, 245, 249, 0.90),
                surface_border: RgbaColor::new(15, 23, 42, 0.15),
                surface_radius: 24.0,
                popover_bg: RgbaColor::new(248, 250, 252, 0.92),
                popover_border: RgbaColor::new(15, 23, 42, 0.15),
                card_bg: RgbaColor::WHITE.with_alpha(0.84),
                card_muted: RgbaColor::new(241, 245, 249, 0.78),
                card_border: RgbaColor::new(15, 23, 42, 0.10),
                card_radius: 18.0,
                chip_bg: RgbaColor::WHITE.with_alpha(0.74),
                chip_hover: RgbaColor::WHITE.with_alpha(0.92),
                chip_border: RgbaColor::new(15, 23, 42, 0.12),
                subtle_bg: RgbaColor::new(15, 23, 42, 0.06),
                border: RgbaColor::new(15, 23, 42, 0.14),
                control_bg: RgbaColor::WHITE.with_alpha(0.90),
                control_border: RgbaColor::new(15, 23, 42, 0.16),
                separator: RgbaColor::new(15, 23, 42, 0.12),
                text: RgbaColor::rgb(0x11, 0x18, 0x27),
                text_2: RgbaColor::rgb(0x37, 0x41, 0x51),
                text_muted: RgbaColor::rgb(0x4b, 0x55, 0x63),
                accent: RgbaColor::rgb(0x25, 0x63, 0xeb),
                accent_hover: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
                accent_text: RgbaColor::WHITE,
                link: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
                tile_active_bg: RgbaColor::new(37, 99, 235, 0.16),
                tile_active_border: RgbaColor::new(37, 99, 235, 0.36),
                tile_active_text: RgbaColor::rgb(0x1e, 0x3a, 0x8a),
                tile_active_subtext: RgbaColor::rgb(0x1d, 0x4e, 0xd8),
                switch_off: RgbaColor::rgb(0x94, 0xa3, 0xb8),
                switch_thumb: RgbaColor::WHITE,
                status_green: RgbaColor::rgb(0x15, 0x80, 0x3d),
                status_red: RgbaColor::rgb(0xb9, 0x1c, 0x1c),
                danger_bg: RgbaColor::new(220, 38, 38, 0.13),
                danger_text: RgbaColor::rgb(0xb9, 0x1c, 0x1c),
                warning_text: RgbaColor::rgb(0xb4, 0x53, 0x09),
                slider_track: RgbaColor::rgb(0xd1, 0xd5, 0xdb),
                slider_fill: RgbaColor::rgb(0x25, 0x63, 0xeb),
                item_hover: RgbaColor::new(15, 23, 42, 0.08),
                item_selected: RgbaColor::new(37, 99, 235, 0.14),
            },
        }
    }
}

pub fn paint_flyout_shell(canvas: &mut GfxCanvas<'_>, bounds: RectF, pal: &FlyoutPalette) {
    let r = pal.surface_radius;
    canvas.fill_rounded_rect(bounds, r, pal.surface_bg);

    if pal.is_liquid {
        let stops = if pal.is_light {
            [
                GradientStop { pos: 0.0, color: RgbaColor::WHITE.with_alpha(0.36) },
                GradientStop { pos: 0.45, color: RgbaColor::WHITE.with_alpha(0.06) },
                GradientStop { pos: 1.0, color: RgbaColor::new(15, 23, 42, 0.04) },
            ]
        } else {
            [
                GradientStop { pos: 0.0, color: RgbaColor::WHITE.with_alpha(0.14) },
                GradientStop { pos: 0.45, color: RgbaColor::WHITE.with_alpha(0.02) },
                GradientStop { pos: 1.0, color: RgbaColor::BLACK.with_alpha(0.10) },
            ]
        };
        canvas.fill_linear_gradient_rounded_rect(
            bounds,
            r,
            PointF::new(bounds.x, bounds.y),
            PointF::new(bounds.x, bounds.bottom()),
            &stops,
        );
    }

    canvas.stroke_rounded_rect(bounds.inset(0.5, 0.5), (r - 0.5).max(0.0), pal.surface_border, 1.0);
}

pub fn paint_popover_surface(canvas: &mut GfxCanvas<'_>, bounds: RectF, pal: &FlyoutPalette) {
    let r = 16.0;
    canvas.fill_rounded_rect(bounds, r, pal.popover_bg);
    if pal.is_liquid {
        let stops = if pal.is_light {
            [
                GradientStop { pos: 0.0, color: RgbaColor::WHITE.with_alpha(0.28) },
                GradientStop { pos: 1.0, color: RgbaColor::WHITE.with_alpha(0.02) },
            ]
        } else {
            [
                GradientStop { pos: 0.0, color: RgbaColor::WHITE.with_alpha(0.10) },
                GradientStop { pos: 1.0, color: RgbaColor::BLACK.with_alpha(0.08) },
            ]
        };
        canvas.fill_linear_gradient_rounded_rect(
            bounds,
            r,
            PointF::new(bounds.x, bounds.y),
            PointF::new(bounds.x, bounds.bottom()),
            &stops,
        );
    }
    canvas.stroke_rounded_rect(bounds.inset(0.5, 0.5), r - 0.5, pal.popover_border, 1.0);
}

pub fn paint_flyout_card(canvas: &mut GfxCanvas<'_>, rect: RectF, pal: &FlyoutPalette, radius: Option<f32>) {
    let r = radius.unwrap_or(pal.card_radius);
    canvas.fill_rounded_rect(rect, r, pal.card_bg);
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), (r - 0.5).max(0.0), pal.card_border, 1.0);
}

pub fn paint_flyout_chip(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    radius: f32,
    pal: &FlyoutPalette,
    hovered: bool,
) {
    let bg = if hovered { pal.chip_hover } else { pal.chip_bg };
    canvas.fill_rounded_rect(rect, radius, bg);
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), (radius - 0.5).max(0.0), pal.chip_border, 1.0);
}

pub fn paint_toggle_switch(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    on: bool,
    pal: &FlyoutPalette,
) {
    let r = rect.h * 0.5;
    let bg = if on { pal.accent } else { pal.switch_off };
    canvas.fill_rounded_rect(rect, r, bg);
    let knob_r = (rect.h - 4.0) * 0.5;
    let kx = if on {
        rect.right() - 2.0 - knob_r
    } else {
        rect.x + 2.0 + knob_r
    };
    canvas.fill_circle(PointF::new(kx, rect.center_y()), knob_r, pal.switch_thumb);
}

pub fn paint_slider_bar(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    pct: u8,
    fill_color: RgbaColor,
    pal: &FlyoutPalette,
) {
    let track_h = 6.0;
    let ty = rect.center_y() - track_h * 0.5;
    let track = RectF::new(rect.x, ty, rect.w, track_h);
    canvas.fill_rounded_rect(track, 3.0, pal.slider_track);
    let ratio = (pct as f32 / 100.0).clamp(0.0, 1.0);
    let fw = (track.w * ratio).max(if pct > 0 { 6.0 } else { 0.0 });
    if fw > 0.5 {
        canvas.fill_rounded_rect(RectF::new(track.x, track.y, fw, track_h), 3.0, fill_color);
    }
    let min_x = track.x + 6.0;
    let max_x = (track.right() - 6.0).max(min_x);
    let thumb_x = (track.x + track.w * ratio).clamp(min_x, max_x);
    canvas.fill_circle(PointF::new(thumb_x, rect.center_y()), 6.5, RgbaColor::WHITE);
    canvas.stroke_circle(PointF::new(thumb_x, rect.center_y()), 6.5, pal.border, 1.0);
}
