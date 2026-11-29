use crate::config::{RgbaColor, WidgetVisualStyle};
use crate::layout::RectF;

#[cfg(windows)]
mod d2d_artistic;
#[cfg(windows)]
mod d2d_classic;
#[cfg(windows)]
mod d2d_core;
#[cfg(windows)]
mod d2d_digital;

#[cfg(windows)]
pub mod d2d {
    pub use super::d2d_classic::{
        draw_pixel_analog_clock, draw_pixel_gili_mascot, draw_pixel_progress_ring,
        draw_pixel_weather_icon,
    };
    pub use super::d2d_core::{
        build_themed_image_clip_geometry, draw_themed_card_chrome, draw_themed_photo_backdrop,
        draw_themed_photo_frame,
    };
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct InnerRectStyle {
    pub radius: f32,
    pub smoothing: f32,
    pub stroke: Option<(RgbaColor, f32)>,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct ProgressBarThemeStyle {
    pub radius: f32,
    pub border: Option<(RgbaColor, f32)>,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct ChartTileThemeStyle {
    pub radius: f32,
    pub border: Option<(RgbaColor, f32)>,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct AnalogClockThemeStyle {
    pub ring_width_scale: f32,
    pub hand_width_scale: f32,
    pub ring_override: Option<RgbaColor>,
}

pub(crate) const INK_DARK: RgbaColor = RgbaColor::new(0x14, 0x14, 0x18, 1.0);
pub(crate) const INK_COMIC: RgbaColor = RgbaColor::new(0x10, 0x10, 0x14, 1.0);
pub(crate) const INK_SKETCH: RgbaColor = RgbaColor::new(0x1E, 0x22, 0x2C, 0.90);

/// Adapts nested `SceneNode::RoundedRect` chips/sub-cards to match the active widget visual theme.
pub fn resolve_inner_rect_style(
    visual_style: WidgetVisualStyle,
    rect: RectF,
    radius: f32,
    smoothing: f32,
    has_fill: bool,
    stroke: Option<(RgbaColor, f32)>,
    accent: RgbaColor,
    is_light_surface: bool,
) -> InnerRectStyle {
    let is_micro_dot = rect.w <= 7.0 && rect.h <= 7.0;
    if is_micro_dot {
        return InnerRectStyle {
            radius,
            smoothing,
            stroke,
        };
    }

    let chip = has_fill && rect.h >= 12.0;
    match visual_style {
        WidgetVisualStyle::Modern => InnerRectStyle {
            radius,
            smoothing,
            stroke,
        },
        WidgetVisualStyle::Cartoon => InnerRectStyle {
            radius: radius.min(16.0),
            smoothing: 0.45,
            stroke: stroke.or_else(|| {
                chip.then_some((
                    if is_light_surface {
                        INK_DARK
                    } else {
                        RgbaColor::new(0xF4, 0xF4, 0xF8, 0.78)
                    },
                    1.6,
                ))
            }),
        },
        WidgetVisualStyle::Comic => InnerRectStyle {
            radius: radius.min(4.0),
            smoothing: 0.0,
            stroke: stroke.or_else(|| {
                chip.then_some((
                    if is_light_surface {
                        INK_COMIC
                    } else {
                        RgbaColor::new(0xF6, 0xF2, 0xE6, 0.76)
                    },
                    1.5,
                ))
            }),
        },
        WidgetVisualStyle::Tech => InnerRectStyle {
            radius: radius.min(3.0),
            smoothing: 0.0,
            stroke: stroke.or_else(|| chip.then_some((accent.with_alpha(0.38), 1.0))),
        },
        WidgetVisualStyle::Retro => InnerRectStyle {
            radius: 0.0,
            smoothing: 0.0,
            stroke: stroke.or_else(|| {
                chip.then_some((
                    if is_light_surface {
                        RgbaColor::new(0x52, 0x52, 0x52, 0.85)
                    } else {
                        RgbaColor::new(0xC0, 0xC0, 0xC0, 0.55)
                    },
                    1.0,
                ))
            }),
        },
        WidgetVisualStyle::Paper => InnerRectStyle {
            radius: radius.min(8.0),
            smoothing: 0.25,
            stroke: stroke.or_else(|| {
                chip.then_some((
                    if is_light_surface {
                        RgbaColor::new(0x4A, 0x42, 0x38, 0.24)
                    } else {
                        RgbaColor::new(0xF5, 0xF0, 0xE4, 0.24)
                    },
                    1.0,
                ))
            }),
        },
        WidgetVisualStyle::Pixel => InnerRectStyle {
            radius: 0.0,
            smoothing: 0.0,
            stroke: stroke.or_else(|| chip.then_some((RgbaColor::new(0x09, 0x0A, 0x10, 1.0), 2.0))),
        },
        WidgetVisualStyle::Sketch => InnerRectStyle {
            radius: radius.min(6.0),
            smoothing: 0.15,
            stroke: stroke.or_else(|| {
                chip.then_some((
                    if is_light_surface {
                        INK_SKETCH
                    } else {
                        RgbaColor::new(0xE8, 0xEC, 0xF4, 0.65)
                    },
                    1.25,
                ))
            }),
        },
        WidgetVisualStyle::Crt => InnerRectStyle {
            radius: 2.0,
            smoothing: 0.0,
            stroke: stroke.or_else(|| chip.then_some((accent.with_alpha(0.45), 1.0))),
        },
        WidgetVisualStyle::Blueprint => InnerRectStyle {
            radius: 0.0,
            smoothing: 0.0,
            stroke: stroke.or_else(|| {
                chip.then_some((
                    if is_light_surface {
                        RgbaColor::new(0x0D, 0x3B, 0x66, 0.55)
                    } else {
                        RgbaColor::new(0xE2, 0xF0, 0xFF, 0.44)
                    },
                    1.0,
                ))
            }),
        },
        WidgetVisualStyle::Chalkboard => InnerRectStyle {
            radius: radius.min(7.0),
            smoothing: 0.2,
            stroke: stroke.or_else(|| {
                chip.then_some((
                    if is_light_surface {
                        RgbaColor::new(0x1D, 0x35, 0x2B, 0.48)
                    } else {
                        RgbaColor::new(0xF4, 0xF6, 0xEE, 0.34)
                    },
                    1.15,
                ))
            }),
        },
        WidgetVisualStyle::Newspaper => InnerRectStyle {
            radius: 0.0,
            smoothing: 0.0,
            stroke: stroke.or_else(|| {
                chip.then_some((
                    if is_light_surface {
                        RgbaColor::new(0x14, 0x14, 0x14, 0.68)
                    } else {
                        RgbaColor::new(0xEE, 0xEA, 0xE0, 0.45)
                    },
                    1.0,
                ))
            }),
        },
        WidgetVisualStyle::Clay => InnerRectStyle {
            radius: radius.min(14.0),
            smoothing: 0.55,
            stroke: stroke.or_else(|| {
                chip.then_some((
                    if is_light_surface {
                        RgbaColor::new(0x94, 0xA3, 0xB8, 0.28)
                    } else {
                        RgbaColor::new(0xFF, 0xFF, 0xFF, 0.14)
                    },
                    1.0,
                ))
            }),
        },
        WidgetVisualStyle::Synthwave => InnerRectStyle {
            radius: radius.min(5.0),
            smoothing: 0.0,
            stroke: stroke.or_else(|| chip.then_some((accent.with_alpha(0.55), 1.1))),
        },
        WidgetVisualStyle::Origami => InnerRectStyle {
            radius: 2.0,
            smoothing: 0.0,
            stroke: stroke.or_else(|| {
                chip.then_some((
                    if is_light_surface {
                        RgbaColor::new(0x94, 0xA3, 0xB8, 0.38)
                    } else {
                        RgbaColor::new(0xE2, 0xE8, 0xF0, 0.24)
                    },
                    1.0,
                ))
            }),
        },
        WidgetVisualStyle::StainedGlass => InnerRectStyle {
            radius: 2.0,
            smoothing: 0.0,
            stroke: stroke.or_else(|| chip.then_some((RgbaColor::new(0x0B, 0x0E, 0x16, 0.90), 1.6))),
        },
        WidgetVisualStyle::Woodcraft => InnerRectStyle {
            radius: radius.min(6.0),
            smoothing: 0.15,
            stroke: stroke.or_else(|| chip.then_some((accent.with_alpha(0.32), 1.0))),
        },
        WidgetVisualStyle::Cassette => InnerRectStyle {
            radius: 2.0,
            smoothing: 0.0,
            stroke: stroke.or_else(|| {
                chip.then_some((
                    if is_light_surface {
                        RgbaColor::new(0x28, 0x28, 0x30, 0.50)
                    } else {
                        RgbaColor::new(0x88, 0x86, 0x92, 0.36)
                    },
                    1.0,
                ))
            }),
        },
    }
}

/// Adapts `SceneNode::ProgressBar` geometry & outline to the active widget visual theme.
pub fn resolve_progress_bar_style(
    visual_style: WidgetVisualStyle,
    rect_h: f32,
    accent: RgbaColor,
    is_light_surface: bool,
) -> ProgressBarThemeStyle {
    match visual_style {
        WidgetVisualStyle::Modern => ProgressBarThemeStyle {
            radius: rect_h * 0.5,
            border: None,
        },
        WidgetVisualStyle::Cartoon => ProgressBarThemeStyle {
            radius: rect_h * 0.5,
            border: Some((
                if is_light_surface {
                    INK_DARK
                } else {
                    RgbaColor::new(0xF4, 0xF4, 0xF8, 0.78)
                },
                1.5,
            )),
        },
        WidgetVisualStyle::Comic => ProgressBarThemeStyle {
            radius: 2.0,
            border: Some((
                if is_light_surface {
                    INK_COMIC
                } else {
                    RgbaColor::new(0xF6, 0xF2, 0xE6, 0.76)
                },
                1.5,
            )),
        },
        WidgetVisualStyle::Tech => ProgressBarThemeStyle {
            radius: 1.5,
            border: Some((accent.with_alpha(0.50), 1.0)),
        },
        WidgetVisualStyle::Retro => ProgressBarThemeStyle {
            radius: 0.0,
            border: Some((
                if is_light_surface {
                    RgbaColor::new(0x40, 0x40, 0x40, 0.90)
                } else {
                    RgbaColor::new(0xC0, 0xC0, 0xC0, 0.62)
                },
                1.0,
            )),
        },
        WidgetVisualStyle::Paper => ProgressBarThemeStyle {
            radius: (rect_h * 0.45).min(3.5),
            border: Some((
                if is_light_surface {
                    RgbaColor::new(0x4A, 0x42, 0x38, 0.28)
                } else {
                    RgbaColor::new(0xF5, 0xF0, 0xE4, 0.30)
                },
                0.9,
            )),
        },
        WidgetVisualStyle::Pixel => ProgressBarThemeStyle {
            radius: 0.0,
            border: Some((RgbaColor::new(0x09, 0x0A, 0x10, 1.0), 2.0)),
        },
        WidgetVisualStyle::Sketch => ProgressBarThemeStyle {
            radius: 3.0,
            border: Some((
                if is_light_surface {
                    INK_SKETCH
                } else {
                    RgbaColor::new(0xE8, 0xEC, 0xF4, 0.72)
                },
                1.4,
            )),
        },
        WidgetVisualStyle::Crt => ProgressBarThemeStyle {
            radius: 1.0,
            border: Some((accent.with_alpha(0.60), 1.0)),
        },
        WidgetVisualStyle::Blueprint => ProgressBarThemeStyle {
            radius: 0.0,
            border: Some((
                if is_light_surface {
                    RgbaColor::new(0x0D, 0x3B, 0x66, 0.72)
                } else {
                    RgbaColor::new(0xE2, 0xF0, 0xFF, 0.65)
                },
                1.0,
            )),
        },
        WidgetVisualStyle::Chalkboard => ProgressBarThemeStyle {
            radius: rect_h * 0.45,
            border: Some((
                if is_light_surface {
                    RgbaColor::new(0x1D, 0x35, 0x2B, 0.60)
                } else {
                    RgbaColor::new(0xF4, 0xF6, 0xEE, 0.50)
                },
                1.2,
            )),
        },
        WidgetVisualStyle::Newspaper => ProgressBarThemeStyle {
            radius: 0.0,
            border: Some((
                if is_light_surface {
                    RgbaColor::new(0x14, 0x14, 0x14, 0.85)
                } else {
                    RgbaColor::new(0xEC, 0xE7, 0xDD, 0.75)
                },
                1.2,
            )),
        },
        WidgetVisualStyle::Clay => ProgressBarThemeStyle {
            radius: rect_h * 0.5,
            border: Some((
                if is_light_surface {
                    RgbaColor::new(0x94, 0xA3, 0xB8, 0.35)
                } else {
                    RgbaColor::new(0xFF, 0xFF, 0xFF, 0.20)
                },
                1.0,
            )),
        },
        WidgetVisualStyle::Synthwave => ProgressBarThemeStyle {
            radius: 2.0,
            border: Some((accent.with_alpha(0.75), 1.15)),
        },
        WidgetVisualStyle::Origami => ProgressBarThemeStyle {
            radius: 1.0,
            border: Some((
                if is_light_surface {
                    RgbaColor::new(0x64, 0x74, 0x8B, 0.35)
                } else {
                    RgbaColor::new(0xE2, 0xE8, 0xF0, 0.30)
                },
                1.0,
            )),
        },
        WidgetVisualStyle::StainedGlass => ProgressBarThemeStyle {
            radius: 1.5,
            border: Some((RgbaColor::new(0x0B, 0x0E, 0x16, 0.95), 1.7)),
        },
        WidgetVisualStyle::Woodcraft => ProgressBarThemeStyle {
            radius: 3.0,
            border: Some((accent.with_alpha(0.42), 1.0)),
        },
        WidgetVisualStyle::Cassette => ProgressBarThemeStyle {
            radius: 1.0,
            border: Some((accent.with_alpha(0.55), 1.1)),
        },
    }
}

/// Adapts `BarChart`, `HeatmapGrid`, and `Treemap` cell geometry to match the active theme.
pub fn resolve_chart_tile_style(
    visual_style: WidgetVisualStyle,
    default_radius: f32,
    accent: RgbaColor,
    active_cell: bool,
    is_light_surface: bool,
) -> ChartTileThemeStyle {
    let opt = |col: RgbaColor, w: f32| active_cell.then_some((col, w));
    match visual_style {
        WidgetVisualStyle::Modern => ChartTileThemeStyle {
            radius: default_radius,
            border: None,
        },
        WidgetVisualStyle::Cartoon => ChartTileThemeStyle {
            radius: default_radius.min(6.0),
            border: opt(
                if is_light_surface {
                    INK_DARK
                } else {
                    RgbaColor::new(0xF4, 0xF4, 0xF8, 0.72)
                },
                1.25,
            ),
        },
        WidgetVisualStyle::Comic => ChartTileThemeStyle {
            radius: default_radius.min(1.5),
            border: opt(
                if is_light_surface {
                    INK_COMIC
                } else {
                    RgbaColor::new(0xF6, 0xF2, 0xE6, 0.70)
                },
                1.25,
            ),
        },
        WidgetVisualStyle::Tech => ChartTileThemeStyle {
            radius: default_radius.min(1.0),
            border: opt(accent.with_alpha(0.42), 0.85),
        },
        WidgetVisualStyle::Retro => ChartTileThemeStyle {
            radius: 0.0,
            border: opt(
                if is_light_surface {
                    RgbaColor::new(0x38, 0x38, 0x38, 0.85)
                } else {
                    RgbaColor::new(0xC0, 0xC0, 0xC0, 0.55)
                },
                0.9,
            ),
        },
        WidgetVisualStyle::Paper => ChartTileThemeStyle {
            radius: default_radius.min(2.5),
            border: opt(
                if is_light_surface {
                    RgbaColor::new(0x4A, 0x42, 0x38, 0.26)
                } else {
                    RgbaColor::new(0xF5, 0xF0, 0xE4, 0.28)
                },
                0.85,
            ),
        },
        WidgetVisualStyle::Pixel => ChartTileThemeStyle {
            radius: 0.0,
            border: opt(RgbaColor::new(0x09, 0x0A, 0x10, 1.0), 1.6),
        },
        WidgetVisualStyle::Sketch => ChartTileThemeStyle {
            radius: default_radius.min(2.5),
            border: opt(
                if is_light_surface {
                    INK_SKETCH
                } else {
                    RgbaColor::new(0xE8, 0xEC, 0xF4, 0.68)
                },
                1.15,
            ),
        },
        WidgetVisualStyle::Crt => ChartTileThemeStyle {
            radius: 0.5,
            border: opt(accent.with_alpha(0.50), 0.85),
        },
        WidgetVisualStyle::Blueprint => ChartTileThemeStyle {
            radius: 0.0,
            border: opt(
                if is_light_surface {
                    RgbaColor::new(0x0D, 0x3B, 0x66, 0.68)
                } else {
                    RgbaColor::new(0xE2, 0xF0, 0xFF, 0.65)
                },
                0.9,
            ),
        },
        WidgetVisualStyle::Chalkboard => ChartTileThemeStyle {
            radius: default_radius.min(3.0),
            border: opt(
                if is_light_surface {
                    RgbaColor::new(0x1D, 0x35, 0x2B, 0.55)
                } else {
                    RgbaColor::new(0xF4, 0xF6, 0xEE, 0.45)
                },
                1.0,
            ),
        },
        WidgetVisualStyle::Newspaper => ChartTileThemeStyle {
            radius: 0.0,
            border: opt(
                if is_light_surface {
                    RgbaColor::new(0x14, 0x14, 0x14, 0.78)
                } else {
                    RgbaColor::new(0xEC, 0xE7, 0xDD, 0.70)
                },
                1.0,
            ),
        },
        WidgetVisualStyle::Clay => ChartTileThemeStyle {
            radius: default_radius.min(5.0),
            border: opt(
                if is_light_surface {
                    RgbaColor::new(0x94, 0xA3, 0xB8, 0.38)
                } else {
                    RgbaColor::new(0xFF, 0xFF, 0xFF, 0.35)
                },
                0.9,
            ),
        },
        WidgetVisualStyle::Synthwave => ChartTileThemeStyle {
            radius: 1.0,
            border: opt(RgbaColor::new(0x00, 0xF0, 0xFF, 0.55), 0.9),
        },
        WidgetVisualStyle::Origami => ChartTileThemeStyle {
            radius: 1.0,
            border: opt(
                if is_light_surface {
                    RgbaColor::new(0x64, 0x74, 0x8B, 0.30)
                } else {
                    RgbaColor::new(0xE2, 0xE8, 0xF0, 0.28)
                },
                0.85,
            ),
        },
        WidgetVisualStyle::StainedGlass => ChartTileThemeStyle {
            radius: 0.5,
            border: opt(RgbaColor::new(0x0B, 0x0E, 0x16, 0.95), 1.5),
        },
        WidgetVisualStyle::Woodcraft => ChartTileThemeStyle {
            radius: default_radius.min(2.0),
            border: opt(RgbaColor::new(0x18, 0x0F, 0x09, 0.72), 1.0),
        },
        WidgetVisualStyle::Cassette => ChartTileThemeStyle {
            radius: 0.5,
            border: opt(RgbaColor::new(0x10, 0x10, 0x14, 0.85), 1.0),
        },
    }
}

/// Adapts `AnalogClock` ring and hand weights to match the active theme.
pub fn resolve_analog_clock_style(
    visual_style: WidgetVisualStyle,
    accent: RgbaColor,
    is_light_surface: bool,
) -> AnalogClockThemeStyle {
    match visual_style {
        WidgetVisualStyle::Modern => AnalogClockThemeStyle {
            ring_width_scale: 1.0,
            hand_width_scale: 1.0,
            ring_override: None,
        },
        WidgetVisualStyle::Cartoon => AnalogClockThemeStyle {
            ring_width_scale: 1.85,
            hand_width_scale: 1.25,
            ring_override: Some(if is_light_surface {
                INK_DARK
            } else {
                RgbaColor::new(0xF4, 0xF4, 0xF8, 0.85)
            }),
        },
        WidgetVisualStyle::Comic => AnalogClockThemeStyle {
            ring_width_scale: 1.75,
            hand_width_scale: 1.20,
            ring_override: Some(if is_light_surface {
                INK_COMIC
            } else {
                RgbaColor::new(0xF6, 0xF2, 0xE6, 0.85)
            }),
        },
        WidgetVisualStyle::Tech | WidgetVisualStyle::Crt | WidgetVisualStyle::Synthwave => {
            AnalogClockThemeStyle {
                ring_width_scale: 1.15,
                hand_width_scale: 0.96,
                ring_override: Some(accent.with_alpha(0.85)),
            }
        }
        WidgetVisualStyle::Retro | WidgetVisualStyle::Newspaper | WidgetVisualStyle::Cassette => {
            AnalogClockThemeStyle {
                ring_width_scale: 1.25,
                hand_width_scale: 1.05,
                ring_override: None,
            }
        }
        WidgetVisualStyle::Paper | WidgetVisualStyle::Origami | WidgetVisualStyle::Clay => {
            AnalogClockThemeStyle {
                ring_width_scale: 0.95,
                hand_width_scale: 0.94,
                ring_override: None,
            }
        }
        WidgetVisualStyle::Pixel => AnalogClockThemeStyle {
            ring_width_scale: 1.65,
            hand_width_scale: 1.15,
            ring_override: Some(accent.with_alpha(0.88)),
        },
        WidgetVisualStyle::Sketch => AnalogClockThemeStyle {
            ring_width_scale: 1.45,
            hand_width_scale: 1.12,
            ring_override: Some(if is_light_surface {
                INK_SKETCH
            } else {
                RgbaColor::new(0xE8, 0xEC, 0xF4, 0.82)
            }),
        },
        WidgetVisualStyle::Blueprint => AnalogClockThemeStyle {
            ring_width_scale: 1.15,
            hand_width_scale: 1.0,
            ring_override: Some(if is_light_surface {
                RgbaColor::new(0x0D, 0x3B, 0x66, 0.85)
            } else {
                RgbaColor::new(0xE2, 0xF0, 0xFF, 0.85)
            }),
        },
        WidgetVisualStyle::Chalkboard => AnalogClockThemeStyle {
            ring_width_scale: 1.45,
            hand_width_scale: 1.10,
            ring_override: Some(if is_light_surface {
                RgbaColor::new(0x1D, 0x35, 0x2B, 0.82)
            } else {
                RgbaColor::new(0xF4, 0xF6, 0xEE, 0.78)
            }),
        },
        WidgetVisualStyle::StainedGlass => AnalogClockThemeStyle {
            ring_width_scale: 1.80,
            hand_width_scale: 1.12,
            ring_override: Some(RgbaColor::new(0x0B, 0x0E, 0x16, 0.95)),
        },
        WidgetVisualStyle::Woodcraft => AnalogClockThemeStyle {
            ring_width_scale: 1.35,
            hand_width_scale: 1.05,
            ring_override: Some(accent.with_alpha(0.75)),
        },
    }
}

/// Optional crisp offset pop/glow shadow for large display text (`>= 22dp`).
pub fn resolve_display_text_pop_shadow(
    visual_style: WidgetVisualStyle,
    font_size: f32,
    text_color: RgbaColor,
    accent: RgbaColor,
    is_light_surface: bool,
) -> Option<((f32, f32), RgbaColor)> {
    let min_size = if matches!(
        visual_style,
        WidgetVisualStyle::Pixel | WidgetVisualStyle::Synthwave | WidgetVisualStyle::Crt
    ) {
        22.0
    } else {
        26.0
    };
    if font_size < min_size {
        return None;
    }
    let text_is_dark = crate::contrast::relative_luminance(text_color) <= 0.40;
    match visual_style {
        WidgetVisualStyle::Cartoon => Some((
            (2.2, 2.2),
            if text_is_dark {
                RgbaColor::new(255, 255, 255, 0.72)
            } else {
                INK_DARK
            },
        )),
        WidgetVisualStyle::Comic => Some((
            (2.4, 2.4),
            if text_is_dark {
                accent.with_alpha(0.32)
            } else {
                INK_COMIC
            },
        )),
        WidgetVisualStyle::Pixel => Some((
            (2.5, 2.5),
            if text_is_dark {
                RgbaColor::new(255, 255, 255, 0.65)
            } else {
                RgbaColor::new(0x09, 0x0A, 0x10, 0.96)
            },
        )),
        WidgetVisualStyle::Synthwave => Some((
            (2.2, 1.8),
            if is_light_surface {
                accent.with_alpha(0.30)
            } else {
                accent.with_alpha(0.55)
            },
        )),
        WidgetVisualStyle::Crt => Some(((1.2, 0.0), accent.with_alpha(0.32))),
        WidgetVisualStyle::Sketch => Some((
            (1.6, 1.6),
            if text_is_dark {
                accent.with_alpha(0.22)
            } else {
                RgbaColor::new(0x0A, 0x0C, 0x12, 0.55)
            },
        )),
        _ => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cartoon_and_comic_add_ink_strokes_to_inner_chips() {
        let rect = RectF::new(10.0, 10.0, 100.0, 28.0);
        let accent = RgbaColor::new(0x22, 0xD3, 0xEE, 1.0);

        let cartoon = resolve_inner_rect_style(
            WidgetVisualStyle::Cartoon,
            rect,
            12.0,
            0.5,
            true,
            None,
            accent,
            true,
        );
        assert!(cartoon.stroke.is_some());
        assert!(cartoon.stroke.unwrap().1 >= 1.5);

        let comic = resolve_inner_rect_style(
            WidgetVisualStyle::Comic,
            rect,
            12.0,
            0.5,
            true,
            None,
            accent,
            true,
        );
        assert!(comic.radius <= 4.0);
        assert!(comic.stroke.is_some());

        let tech = resolve_inner_rect_style(
            WidgetVisualStyle::Tech,
            rect,
            12.0,
            0.5,
            true,
            None,
            accent,
            false,
        );
        assert!(tech.radius <= 3.0);
        assert!(tech.stroke.is_some());
    }

    #[test]
    fn all_new_themes_provide_distinct_inner_and_bar_styles() {
        let rect = RectF::new(10.0, 10.0, 100.0, 28.0);
        let accent = RgbaColor::new(0xFA, 0xCC, 0x15, 1.0);
        for style in [
            WidgetVisualStyle::Sketch,
            WidgetVisualStyle::Crt,
            WidgetVisualStyle::Blueprint,
            WidgetVisualStyle::Chalkboard,
            WidgetVisualStyle::Newspaper,
            WidgetVisualStyle::Clay,
            WidgetVisualStyle::Synthwave,
            WidgetVisualStyle::Origami,
            WidgetVisualStyle::StainedGlass,
            WidgetVisualStyle::Woodcraft,
            WidgetVisualStyle::Cassette,
        ] {
            let inner = resolve_inner_rect_style(style, rect, 12.0, 0.5, true, None, accent, false);
            assert!(inner.stroke.is_some(), "{style:?} should style inner chips");
            let bar = resolve_progress_bar_style(style, 8.0, accent, false);
            assert!(bar.border.is_some(), "{style:?} should style progress bars");
        }
    }

    #[test]
    fn custom_surface_polarity_adapts_inner_strokes_clocks_and_pop_shadows() {
        let rect = RectF::new(10.0, 10.0, 100.0, 28.0);
        let accent = RgbaColor::new(0x25, 0x63, 0xEB, 1.0);

        // Dark custom card with Cartoon/Comic gets light inner border & light analog clock ring
        let dark_cartoon = resolve_inner_rect_style(
            WidgetVisualStyle::Cartoon,
            rect,
            12.0,
            0.5,
            true,
            None,
            accent,
            false,
        );
        assert!(crate::contrast::relative_luminance(dark_cartoon.stroke.unwrap().0) > 0.7);
        let dark_comic_clock = resolve_analog_clock_style(WidgetVisualStyle::Comic, accent, false);
        assert!(crate::contrast::relative_luminance(dark_comic_clock.ring_override.unwrap()) > 0.7);

        // Light custom card with Blueprint/Chalkboard gets dark inner border & dark progress border
        let light_bp = resolve_progress_bar_style(WidgetVisualStyle::Blueprint, 8.0, accent, true);
        assert!(crate::contrast::relative_luminance(light_bp.border.unwrap().0) < 0.2);
        let light_chalk = resolve_analog_clock_style(WidgetVisualStyle::Chalkboard, accent, true);
        assert!(crate::contrast::relative_luminance(light_chalk.ring_override.unwrap()) < 0.2);

        // Dark text on mid-tone surface (is_light_surface=false) must NOT get solid black pop-shadow
        let dark_ink = RgbaColor::new(0x14, 0x14, 0x18, 1.0);
        let (_, shadow) = resolve_display_text_pop_shadow(
            WidgetVisualStyle::Cartoon,
            32.0,
            dark_ink,
            accent,
            false,
        )
        .unwrap();
        assert!(crate::contrast::relative_luminance(shadow) > 0.8);
    }

    #[test]
    fn micro_dots_preserve_clean_shape_across_themes() {
        let dot = RectF::new(4.0, 4.0, 3.0, 3.0);
        let accent = RgbaColor::new(0x22, 0xD3, 0xEE, 1.0);
        let res = resolve_inner_rect_style(
            WidgetVisualStyle::Comic,
            dot,
            1.5,
            0.0,
            true,
            None,
            accent,
            true,
        );
        assert_eq!(res.radius, 1.5);
        assert!(res.stroke.is_none());
    }
}
