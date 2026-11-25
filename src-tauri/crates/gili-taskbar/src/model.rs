use crate::modules::TaskbarModulesData;
use gili_core::i18n::Language;
use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum NavbarShape {
    Anchored,
    #[default]
    Floating,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum NavbarPosition {
    #[default]
    Bottom,
    Top,
    Left,
    Right,
}

impl NavbarPosition {
    pub fn is_vertical(self) -> bool {
        matches!(self, Self::Left | Self::Right)
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum NavbarStyle {
    #[default]
    Solid,
    Liquid,
    FollowNotch,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum NavbarBackground {
    FollowNotch,
    #[default]
    Black,
    Custom,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum NavbarIconSpacing {
    #[default]
    Tight,
    Normal,
    Roomy,
}

impl NavbarIconSpacing {
    pub fn gap_px(self) -> f32 {
        match self {
            Self::Tight => 2.0,
            Self::Normal => 4.0,
            Self::Roomy => 8.0,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum NavbarIconTheme {
    #[default]
    Fluent,
    Windows,
    Ios,
    Glass,
    Monochrome,
    Tinted,
    Circle,
    Retro,
    Neon,
    Clay,
    Outline,
    Pastel,
    Sticker,
    Contrast,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum NavbarModuleView {
    #[default]
    Compact,
    Full,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct NavbarModuleConfig {
    pub id: String,
    pub group: u8,
    pub enabled: bool,
    pub view: NavbarModuleView,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct NavbarConfig {
    pub enabled: bool,
    pub shape: NavbarShape,
    pub position: NavbarPosition,
    pub corner_radius: f32,
    pub distance_from_edge: f32,
    pub taskbar_height: f32,
    pub icon_size: f32,
    pub icon_spacing: NavbarIconSpacing,
    pub icon_theme: NavbarIconTheme,
    pub style: NavbarStyle,
    pub background: NavbarBackground,
    pub custom_color: Option<String>,
    pub accent: String,
    pub opacity: f32,
    pub blur: f32,
    pub auto_hide: bool,
    pub window_previews: bool,
    pub magnify: bool,
    pub app_labels: bool,
    pub clock_24h: bool,
    pub hide_windows_taskbar: bool,
    pub modules: Vec<NavbarModuleConfig>,
}

impl Default for NavbarConfig {
    fn default() -> Self {
        Self {
            enabled: false,
            shape: NavbarShape::Floating,
            position: NavbarPosition::Bottom,
            corner_radius: 15.0,
            distance_from_edge: 14.0,
            taskbar_height: 48.0,
            icon_size: 40.0,
            icon_spacing: NavbarIconSpacing::Tight,
            icon_theme: NavbarIconTheme::Fluent,
            style: NavbarStyle::Solid,
            background: NavbarBackground::Black,
            custom_color: None,
            accent: "#3882F6".to_string(),
            opacity: 100.0,
            blur: 68.0,
            auto_hide: false,
            window_previews: true,
            magnify: true,
            app_labels: false,
            clock_24h: true,
            hide_windows_taskbar: false,
            modules: default_builtin_modules(),
        }
    }
}

pub fn default_builtin_modules() -> Vec<NavbarModuleConfig> {
    vec![
        NavbarModuleConfig { id: "startSearch".into(), group: 1, enabled: true, view: NavbarModuleView::Compact },
        NavbarModuleConfig { id: "pinnedApps".into(), group: 2, enabled: true, view: NavbarModuleView::Compact },
        NavbarModuleConfig { id: "runningApps".into(), group: 2, enabled: true, view: NavbarModuleView::Compact },
        NavbarModuleConfig { id: "hiddenTray".into(), group: 3, enabled: true, view: NavbarModuleView::Compact },
        NavbarModuleConfig { id: "systemIcons".into(), group: 3, enabled: true, view: NavbarModuleView::Compact },
        NavbarModuleConfig { id: "notifications".into(), group: 3, enabled: true, view: NavbarModuleView::Compact },
        NavbarModuleConfig { id: "clockDate".into(), group: 3, enabled: true, view: NavbarModuleView::Compact },
    ]
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum AppIconKind {
    #[default]
    Generic,
    Folder,
    Code,
    Terminal,
    Settings,
    Calculator,
    Browser,
    Spotify,
    Discord,
    Whatsapp,
    Brave,
}

#[derive(Debug, Clone, Default)]
pub struct DecodedAppBitmap {
    pub width: u32,
    pub height: u32,
    pub bgra_premul: Vec<u8>,
}

#[derive(Debug, Clone)]
pub struct NavbarAppItem {
    pub id: String,
    pub name: String,
    pub icon_kind: AppIconKind,
    pub bitmap: Option<DecodedAppBitmap>,
    pub is_running: bool,
    pub is_active: bool,
    pub hwnd: Option<u64>,
}

#[derive(Debug, Clone, Copy)]
pub struct BatteryStatus {
    pub percent: u8,
    pub is_charging: bool,
}

#[derive(Debug, Clone)]
pub struct TaskbarSystemState {
    pub time_text: String,
    pub date_text: String,
    pub battery: Option<BatteryStatus>,
    pub battery_loaded: bool,
    pub unread_notifications: u32,
}

impl Default for TaskbarSystemState {
    fn default() -> Self {
        Self {
            time_text: "09:41".to_string(),
            date_text: "Mon, 23 Nov".to_string(),
            battery: Some(BatteryStatus { percent: 84, is_charging: true }),
            battery_loaded: true,
            unread_notifications: 0,
        }
    }
}

#[derive(Debug, Clone)]
pub struct TaskbarState {
    pub config: NavbarConfig,
    pub language: Language,
    pub apps: Vec<NavbarAppItem>,
    pub system: TaskbarSystemState,
    pub modules_data: TaskbarModulesData,
    pub hovered_start: bool,
    pub hovered_search: bool,
    pub hovered_app_index: Option<usize>,
    pub hovered_tray_id: Option<String>,
    pub hovered_module_id: Option<String>,
    pub notch_is_light: bool,
    pub notch_opacity: f32,
    pub notch_blur: f32,
    pub notch_is_translucent: bool,
}

impl Default for TaskbarState {
    fn default() -> Self {
        Self {
            config: NavbarConfig::default(),
            language: Language::En,
            apps: parity_apps(),
            system: TaskbarSystemState::default(),
            modules_data: TaskbarModulesData::default(),
            hovered_start: false,
            hovered_search: false,
            hovered_app_index: None,
            hovered_tray_id: None,
            hovered_module_id: None,
            notch_is_light: false,
            notch_opacity: 0.78,
            notch_blur: 68.0,
            notch_is_translucent: true,
        }
    }
}

pub fn parity_apps() -> Vec<NavbarAppItem> {
    vec![
        NavbarAppItem {
            id: "explorer".into(),
            name: "File Explorer".into(),
            icon_kind: AppIconKind::Folder,
            bitmap: None,
            is_running: true,
            is_active: true,
            hwnd: Some(1001),
        },
        NavbarAppItem {
            id: "vscode".into(),
            name: "VS Code".into(),
            icon_kind: AppIconKind::Code,
            bitmap: None,
            is_running: true,
            is_active: false,
            hwnd: Some(1002),
        },
        NavbarAppItem {
            id: "terminal".into(),
            name: "Terminal".into(),
            icon_kind: AppIconKind::Terminal,
            bitmap: None,
            is_running: false,
            is_active: false,
            hwnd: None,
        },
        NavbarAppItem {
            id: "settings".into(),
            name: "Settings".into(),
            icon_kind: AppIconKind::Settings,
            bitmap: None,
            is_running: false,
            is_active: false,
            hwnd: None,
        },
    ]
}

impl TaskbarState {
    pub fn parity_floating_solid() -> Self {
        Self::default()
    }

    pub fn parity_floating_liquid() -> Self {
        let mut st = Self::default();
        st.config.style = NavbarStyle::Liquid;
        st.config.opacity = 78.0;
        st.config.blur = 68.0;
        st
    }

    pub fn parity_anchored_solid() -> Self {
        let mut st = Self::default();
        st.config.shape = NavbarShape::Anchored;
        st.config.distance_from_edge = 0.0;
        st
    }

    pub fn parity_floating_light() -> Self {
        let mut st = Self::default();
        st.config.style = NavbarStyle::Solid;
        st.config.background = NavbarBackground::Custom;
        st.config.custom_color = Some("#f4f4f8".to_string());
        st.config.opacity = 100.0;
        st
    }

    pub fn parity_vertical_left() -> Self {
        let mut st = Self::default();
        st.config.position = NavbarPosition::Left;
        st
    }

    pub fn parity_theme_glass() -> Self {
        let mut st = Self::parity_floating_liquid();
        st.config.icon_theme = NavbarIconTheme::Glass;
        st
    }

    pub fn parity_theme_neon_labels() -> Self {
        let mut st = Self::default();
        st.config.icon_theme = NavbarIconTheme::Neon;
        st.config.app_labels = true;
        st
    }

    pub fn parity_theme_ios() -> Self {
        let mut st = Self::default();
        st.config.icon_theme = NavbarIconTheme::Ios;
        st
    }

    pub fn parity_mods_b1_compact() -> Self {
        let mut st = Self::default();
        st.modules_data = TaskbarModulesData::parity_batch1();
        let ids = [
            "sedang_diputar",
            "kontrol_media",
            "cuaca",
            "pantau_sistem",
            "jaringan",
            "pomodoro",
            "waktu_sholat",
            "water_tracker",
            "mode_fokus",
            "to_do_fokus",
        ];
        st.config.modules = vec![
            NavbarModuleConfig { id: "startSearch".into(), group: 1, enabled: true, view: NavbarModuleView::Compact },
        ];
        for id in ids {
            st.config.modules.push(NavbarModuleConfig {
                id: id.into(),
                group: 2,
                enabled: true,
                view: NavbarModuleView::Compact,
            });
        }
        st.config.modules.push(NavbarModuleConfig {
            id: "clockDate".into(),
            group: 3,
            enabled: true,
            view: NavbarModuleView::Compact,
        });
        st
    }

    pub fn parity_mods_b1_pills_a() -> Self {
        let mut st = Self::default();
        st.modules_data = TaskbarModulesData::parity_batch1();
        st.config.modules = vec![
            NavbarModuleConfig { id: "sedang_diputar".into(), group: 2, enabled: true, view: NavbarModuleView::Full },
            NavbarModuleConfig { id: "kontrol_media".into(), group: 2, enabled: true, view: NavbarModuleView::Full },
            NavbarModuleConfig { id: "cuaca".into(), group: 2, enabled: true, view: NavbarModuleView::Full },
            NavbarModuleConfig { id: "pantau_sistem".into(), group: 2, enabled: true, view: NavbarModuleView::Full },
            NavbarModuleConfig { id: "jaringan".into(), group: 2, enabled: true, view: NavbarModuleView::Full },
        ];
        st
    }

    pub fn parity_mods_b1_pills_b() -> Self {
        let mut st = Self::default();
        st.modules_data = TaskbarModulesData::parity_batch1();
        st.config.modules = vec![
            NavbarModuleConfig { id: "pomodoro".into(), group: 2, enabled: true, view: NavbarModuleView::Full },
            NavbarModuleConfig { id: "water_tracker".into(), group: 2, enabled: true, view: NavbarModuleView::Full },
            NavbarModuleConfig { id: "mode_fokus".into(), group: 2, enabled: true, view: NavbarModuleView::Full },
            NavbarModuleConfig { id: "to_do_fokus".into(), group: 2, enabled: true, view: NavbarModuleView::Full },
            NavbarModuleConfig { id: "waktu_sholat".into(), group: 2, enabled: true, view: NavbarModuleView::Compact },
        ];
        st
    }

    pub fn parity_mods_b2_sys() -> Self {
        let mut st = Self::default();
        st.config.modules = [
            "gpu_suhu",
            "penyimpanan",
            "desktop_virtual",
            "output_audio",
            "mixer_suara",
            "privasi_kamera_mic",
            "hotspot_vpn",
        ]
        .into_iter()
        .map(|id| NavbarModuleConfig { id: id.into(), group: 2, enabled: true, view: NavbarModuleView::Full })
        .collect();
        st
    }

    pub fn parity_mods_b2_life() -> Self {
        let mut st = Self::default();
        st.config.modules = [
            "visualizer",
            "suara_ambient",
            "kualitas_udara",
            "check_in_mood",
            "kalkulator_konverter",
            "peluncur_cepat",
            "tangkap_layar",
        ]
        .into_iter()
        .map(|id| NavbarModuleConfig { id: id.into(), group: 2, enabled: true, view: NavbarModuleView::Full })
        .collect();
        st
    }

    pub fn parity_mods_b2_compact() -> Self {
        let mut st = Self::default();
        st.config.modules = [
            "baterai_daya",
            "baterai_perangkat",
            "drop_zone_mini",
            "catat_cepat",
            "clipboard",
            "streak_kebiasaan",
            "waktu_layar",
            "jadwal_kelas",
            "text_snippet",
            "kutipan_harian",
            "jam_dunia",
            "visualizer",
            "check_in_mood",
            "gpu_suhu",
            "penyimpanan",
        ]
        .into_iter()
        .map(|id| NavbarModuleConfig { id: id.into(), group: 2, enabled: true, view: NavbarModuleView::Compact })
        .collect();
        st
    }
}
