use std::collections::HashMap;

use crate::native_d2d::{RectF, Rgba};

pub const STUDIO_W: f32 = 780.0;
pub const STUDIO_H: f32 = 560.0;
pub const MAX_SELECTED_LINES: usize = 5;
pub const VISIBLE_PICKER_ROWS: usize = 6;

pub const FONT_COLOR_PRESETS: &[(&str, &str)] = &[
    ("White", "#ffffff"),
    ("Cream", "#fef3c7"),
    ("Rose", "#fbcfe8"),
    ("Sky", "#bae6fd"),
    ("Mint", "#bbf7d0"),
    ("Ink", "#141418"),
];

#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum CardStyle { #[default] Spotify, Apple }

#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum CardRatio { Square1x1, #[default] Portrait4x5, Story9x16 }

#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum BgBlurMode { None, #[default] Soft, Heavy }

#[derive(Clone, Debug)]
pub struct CardPalette { pub id: String, pub label: String, pub bg: Rgba, pub bg_secondary: Rgba }

pub fn pal(id: &str, label: &str, c1: [u8; 3], c2: [u8; 3]) -> CardPalette {
    CardPalette {
        id: id.into(),
        label: label.into(),
        bg: Rgba::from_rgb8(c1[0], c1[1], c1[2], 1.0),
        bg_secondary: Rgba::from_rgb8(c2[0], c2[1], c2[2], 1.0),
    }
}

pub fn fallback_palettes() -> Vec<CardPalette> {
    vec![
        pal("vibrant", "Vibrant", [59, 130, 246], [30, 58, 138]),
        pal("deep", "Deep", [30, 41, 59], [15, 23, 42]),
        pal("bright", "Vivid", [100, 116, 139], [51, 65, 85]),
        pal("noir", "Obsidian", [24, 24, 27], [9, 9, 11]),
    ]
}

#[derive(Clone, Debug)]
pub struct LyricsShareData {
    pub title: String,
    pub artist: String,
    pub album: Option<String>,
    pub artwork_b64: Option<String>,
    pub lines: Vec<String>,
    pub selected_indices: Vec<usize>,
    pub palettes: Vec<CardPalette>,
    pub blur_cache: HashMap<String, String>,
}

impl Default for LyricsShareData {
    fn default() -> Self {
        Self {
            title: String::new(), artist: String::new(), album: None, artwork_b64: None,
            lines: Vec::new(), selected_indices: Vec::new(), palettes: fallback_palettes(),
            blur_cache: HashMap::new(),
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub enum StudioHitAction {
    Close, ToggleLine(usize), ScrollLines(i32), SetStyle(CardStyle), SetRatio(CardRatio),
    SetPalette(usize), SetFontColor(usize), ToggleWatermark, SetBlur(BgBlurMode),
    SavePng, CopyImage, OpenSavedFolder,
}

#[derive(Clone, Debug)]
pub struct StudioHitRegion { pub rect: RectF, pub action: StudioHitAction }

#[derive(Clone, Debug)]
pub struct StudioUiState {
    pub style: CardStyle,
    pub ratio: CardRatio,
    pub palette_idx: usize,
    pub font_color_idx: usize,
    pub show_watermark: bool,
    pub bg_blur: BgBlurMode,
    pub scroll_offset: usize,
    pub hover_pos: Option<(f32, f32)>,
    pub status_msg: Option<(String, bool)>,
    pub saved_path: Option<String>,
    pub hit_regions: Vec<StudioHitRegion>,
}

impl Default for StudioUiState {
    fn default() -> Self {
        Self {
            style: CardStyle::Spotify, ratio: CardRatio::Portrait4x5, palette_idx: 0,
            font_color_idx: 0, show_watermark: true, bg_blur: BgBlurMode::Soft,
            scroll_offset: 0, hover_pos: None, status_msg: None, saved_path: None,
            hit_regions: Vec::new(),
        }
    }
}
