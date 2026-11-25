use gili_core::i18n::Language;
use serde::{Deserialize, Serialize};
use std::sync::Arc;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum MiniPlayerMode {
    #[default]
    Bar,
    Card,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum MiniPlayerTheme {
    #[default]
    Solid,
    Liquid,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum LyricsState {
    #[default]
    Idle,
    Loading,
    Synced,
    Plain,
    Instrumental,
    NotFound,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum LyricsProvider {
    #[default]
    Auto,
    BetterLyrics,
    KuGou,
    NetEase,
    Lrclib,
    QqMusic,
}

impl LyricsProvider {
    pub const ALL: [LyricsProvider; 6] = [
        Self::Auto,
        Self::BetterLyrics,
        Self::KuGou,
        Self::NetEase,
        Self::Lrclib,
        Self::QqMusic,
    ];

    pub fn id(self) -> &'static str {
        match self {
            Self::Auto => "auto",
            Self::BetterLyrics => "betterlyrics",
            Self::KuGou => "kugou",
            Self::NetEase => "netease",
            Self::Lrclib => "lrclib",
            Self::QqMusic => "qqmusic",
        }
    }

    pub fn label(self) -> &'static str {
        match self {
            Self::Auto => "Auto",
            Self::BetterLyrics => "Better",
            Self::KuGou => "KuGou",
            Self::NetEase => "NetEase",
            Self::Lrclib => "LRCLIB",
            Self::QqMusic => "QQ",
        }
    }

    pub fn from_id(id: &str) -> Self {
        match id.trim().to_ascii_lowercase().as_str() {
            "betterlyrics" => Self::BetterLyrics,
            "kugou" => Self::KuGou,
            "netease" => Self::NetEase,
            "lrclib" => Self::Lrclib,
            "qqmusic" => Self::QqMusic,
            _ => Self::Auto,
        }
    }

    pub fn next(self) -> Self {
        let idx = Self::ALL.iter().position(|p| *p == self).unwrap_or(0);
        Self::ALL[(idx + 1) % Self::ALL.len()]
    }
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
pub struct LyricLine {
    pub time: f64,
    pub text: String,
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
pub struct MiniPlayerMedia {
    pub title: String,
    pub artist: String,
    pub album: String,
    pub thumbnail: Option<String>,
    pub is_playing: bool,
    pub position_sec: f64,
    pub duration_sec: f64,
    pub playback_type: i32,
    pub app_id: String,
    pub can_seek: bool,
}

impl MiniPlayerMedia {
    pub fn has_track(&self) -> bool {
        !self.title.trim().is_empty() || !self.artist.trim().is_empty()
    }
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
pub struct MiniPlayerLyrics {
    pub state: LyricsState,
    pub synced: bool,
    pub lines: Vec<LyricLine>,
    pub plain_lyrics: Option<String>,
    pub offset_sec: f64,
}

impl MiniPlayerLyrics {
    pub fn has_shareable_lines(&self) -> bool {
        if self.state == LyricsState::Instrumental {
            return false;
        }
        if self.synced && self.lines.iter().any(|l| !l.text.trim().is_empty()) {
            return true;
        }
        self.plain_lyrics
            .as_deref()
            .map(|p| p.lines().any(|l| !l.trim().is_empty()))
            .unwrap_or(false)
    }
}

#[derive(Debug, Clone, Default)]
pub struct DecodedBitmap {
    pub width: u32,
    pub height: u32,
    pub bgra_premul: Arc<Vec<u8>>,
}

#[derive(Debug, Clone)]
pub struct MiniPlayerState {
    pub mode: MiniPlayerMode,
    pub theme: MiniPlayerTheme,
    pub language: Language,
    pub media: MiniPlayerMedia,
    pub lyrics: MiniPlayerLyrics,
    pub provider: LyricsProvider,
    pub is_pinned: bool,
    pub show_toolbar: bool,
    pub is_refreshing: bool,
    pub is_faded: bool,
    pub fade_opacity: f32,
    pub is_anchored_right: bool,
    pub reduced_motion: bool,
    pub tint_hex: String,
    pub eq_phase_sec: f32,
    pub progress_hover: bool,
    pub scrub_position_sec: Option<f64>,
    pub manual_scroll_y: Option<f32>,
    pub shell_w_override: Option<f32>,
    pub shell_h_override: Option<f32>,
    pub shell_radius_override: Option<f32>,
    pub root_opacity: f32,
    pub root_scale: f32,
    pub root_offset_y: f32,
    pub cover_bitmap: Option<DecodedBitmap>,
    pub blurred_backdrop: Option<DecodedBitmap>,
}

impl Default for MiniPlayerState {
    fn default() -> Self {
        Self {
            mode: MiniPlayerMode::Bar,
            theme: MiniPlayerTheme::Solid,
            language: Language::En,
            media: MiniPlayerMedia {
                can_seek: true,
                playback_type: 1,
                ..Default::default()
            },
            lyrics: MiniPlayerLyrics::default(),
            provider: LyricsProvider::Auto,
            is_pinned: true,
            show_toolbar: false,
            is_refreshing: false,
            is_faded: false,
            fade_opacity: 0.3,
            is_anchored_right: true,
            reduced_motion: false,
            tint_hex: "#121216".to_string(),
            eq_phase_sec: 0.0,
            progress_hover: false,
            scrub_position_sec: None,
            manual_scroll_y: None,
            shell_w_override: None,
            shell_h_override: None,
            shell_radius_override: None,
            root_opacity: 1.0,
            root_scale: 1.0,
            root_offset_y: 0.0,
            cover_bitmap: None,
            blurred_backdrop: None,
        }
    }
}

impl MiniPlayerState {
    pub fn target_shell_size(&self) -> (f32, f32, f32) {
        match self.mode {
            MiniPlayerMode::Bar => (440.0, if self.show_toolbar { 130.0 } else { 88.0 }, 24.0),
            MiniPlayerMode::Card => (380.0, if self.show_toolbar { 340.0 } else { 298.0 }, 20.0),
        }
    }

    pub fn effective_shell_size(&self) -> (f32, f32, f32) {
        let (tw, th, tr) = self.target_shell_size();
        (
            self.shell_w_override.unwrap_or(tw),
            self.shell_h_override.unwrap_or(th),
            self.shell_radius_override.unwrap_or(tr),
        )
    }

    /// Deterministic frozen fixture shared 1:1 with `src/parity/MiniPlayerParityHarness.tsx`.
    pub fn parity_fixture(mode: MiniPlayerMode, show_toolbar: bool) -> Self {
        Self {
            mode,
            theme: MiniPlayerTheme::Solid,
            language: Language::En,
            media: MiniPlayerMedia {
                title: "Morning Horizon".to_string(),
                artist: "Nova Pulse".to_string(),
                album: "Clear Skies".to_string(),
                thumbnail: None,
                is_playing: false,
                position_sec: 42.0,
                duration_sec: 198.0,
                playback_type: 1,
                app_id: "GiliAudio".to_string(),
                can_seek: true,
            },
            lyrics: MiniPlayerLyrics {
                state: LyricsState::Synced,
                synced: true,
                lines: vec![
                    LyricLine { time: 30.0, text: "Soft lights drift along the harbor".to_string() },
                    LyricLine { time: 36.0, text: "Sunlight breaks across the quiet glass".to_string() },
                    LyricLine { time: 41.0, text: "Every window clears into the blue".to_string() },
                    LyricLine { time: 46.0, text: "One clean rhythm carrying the day".to_string() },
                    LyricLine { time: 51.0, text: "Nothing left to slow the morning down".to_string() },
                    LyricLine { time: 57.0, text: "Open skies ahead until the evening".to_string() },
                ],
                plain_lyrics: None,
                offset_sec: 0.0,
            },
            provider: LyricsProvider::Auto,
            is_pinned: true,
            show_toolbar,
            is_refreshing: false,
            is_faded: false,
            fade_opacity: 0.3,
            is_anchored_right: true,
            reduced_motion: false,
            tint_hex: "#2563EB".to_string(),
            eq_phase_sec: 0.0,
            progress_hover: false,
            scrub_position_sec: None,
            manual_scroll_y: None,
            shell_w_override: None,
            shell_h_override: None,
            shell_radius_override: None,
            root_opacity: 1.0,
            root_scale: 1.0,
            root_offset_y: 0.0,
            cover_bitmap: None,
            blurred_backdrop: None,
        }
    }
}
