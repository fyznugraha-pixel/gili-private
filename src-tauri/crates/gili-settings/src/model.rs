use gili_core::color::RgbaColor;
use gili_native_gfx::geometry::RectF;
use gili_notch::model::{ExpandedTabId, IdleLayoutConfig, IdleSlotItem};
use gili_taskbar::model::NavbarConfig;
use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum SettingsSectionId {
    About,
    Support,
    Tabs,
    Appearance,
    Idle,
    Standby,
    Navbar,
    Widgets,
    General,
    Notifications,
    Shortcuts,
    System,
}

impl SettingsSectionId {
    pub const ALL: [SettingsSectionId; 12] = [
        Self::About,
        Self::Support,
        Self::Tabs,
        Self::Appearance,
        Self::Idle,
        Self::Standby,
        Self::Navbar,
        Self::Widgets,
        Self::General,
        Self::Notifications,
        Self::Shortcuts,
        Self::System,
    ];

    pub fn from_str_id(raw: &str) -> Self {
        match raw.trim().to_ascii_lowercase().as_str() {
            "about" => Self::About,
            "support" => Self::Support,
            "tabs" => Self::Tabs,
            "appearance" => Self::Appearance,
            "idle" => Self::Idle,
            "standby" => Self::Standby,
            "navbar" | "taskbar" => Self::Navbar,
            "widgets" => Self::Widgets,
            "general" => Self::General,
            "notifications" | "modules" => Self::Notifications,
            "shortcuts" => Self::Shortcuts,
            "system" | "advanced" => Self::System,
            _ => Self::General,
        }
    }

    pub fn as_str(self) -> &'static str {
        match self {
            Self::About => "about",
            Self::Support => "support",
            Self::Tabs => "tabs",
            Self::Appearance => "appearance",
            Self::Idle => "idle",
            Self::Standby => "standby",
            Self::Navbar => "navbar",
            Self::Widgets => "widgets",
            Self::General => "general",
            Self::Notifications => "notifications",
            Self::Shortcuts => "shortcuts",
            Self::System => "system",
        }
    }

    pub fn is_pro(self) -> bool {
        matches!(self, Self::Navbar | Self::Standby | Self::Widgets)
    }

    pub fn meta(self) -> SectionMeta {
        match self {
            Self::About => SectionMeta {
                id: self,
                group: SidebarGroupId::Info,
                label_id: "Tentang & Berita",
                label_en: "About & News",
                sub_id: "Info app, pembuat & berita",
                sub_en: "App info, author & news",
                accent: RgbaColor::rgb(90, 200, 250),
            },
            Self::Support => SectionMeta {
                id: self,
                group: SidebarGroupId::Info,
                label_id: "Dukungan (Support)",
                label_en: "Support & Donate",
                sub_id: "Saweria, SociaBuzz & QRIS",
                sub_en: "Saweria, SociaBuzz & QRIS",
                accent: RgbaColor::rgb(255, 45, 85),
            },
            Self::Tabs => SectionMeta {
                id: self,
                group: SidebarGroupId::Island,
                label_id: "Tab & Navigasi",
                label_en: "Tabs & Navigation",
                sub_id: "Urutan & visibilitas tab",
                sub_en: "Reorder & toggle tabs",
                accent: RgbaColor::rgb(10, 132, 255),
            },
            Self::Appearance => SectionMeta {
                id: self,
                group: SidebarGroupId::Island,
                label_id: "Tampilan & Gaya",
                label_en: "Appearance & Style",
                sub_id: "Bentuk, tema & ukuran",
                sub_en: "Shape, theme & sizing",
                accent: RgbaColor::rgb(94, 92, 230),
            },
            Self::Idle => SectionMeta {
                id: self,
                group: SidebarGroupId::Island,
                label_id: "Layar Diam (Idle)",
                label_en: "Idle Bar Layout",
                sub_id: "Widget kiri, tengah, kanan",
                sub_en: "Left, center & right slots",
                accent: RgbaColor::rgb(255, 159, 10),
            },
            Self::Standby => SectionMeta {
                id: self,
                group: SidebarGroupId::Island,
                label_id: "StandBy",
                label_en: "StandBy",
                sub_id: "Jam meja & layar idle penuh",
                sub_en: "Desk display & idle screensaver",
                accent: RgbaColor::rgb(255, 69, 58),
            },
            Self::Navbar => SectionMeta {
                id: self,
                group: SidebarGroupId::Taskbar,
                label_id: "Taskbar",
                label_en: "Taskbar",
                sub_id: "Bentuk dock, modul & perilaku",
                sub_en: "Dock shape, modules & behavior",
                accent: RgbaColor::rgb(10, 132, 255),
            },
            Self::Widgets => SectionMeta {
                id: self,
                group: SidebarGroupId::Taskbar,
                label_id: "Widget Desktop",
                label_en: "Desktop Widgets",
                sub_id: "34 widget native Direct2D & tema",
                sub_en: "34 native Direct2D widgets & themes",
                accent: RgbaColor::rgb(52, 195, 160),
            },
            Self::General => SectionMeta {
                id: self,
                group: SidebarGroupId::Preferences,
                label_id: "Umum & Perilaku",
                label_en: "General & Behavior",
                sub_id: "Bahasa, startup & respon",
                sub_en: "Language, startup & delay",
                accent: RgbaColor::rgb(99, 99, 102),
            },
            Self::Notifications => SectionMeta {
                id: self,
                group: SidebarGroupId::Preferences,
                label_id: "Notifikasi & Modul",
                label_en: "Notifications & Modules",
                sub_id: "Suara, durasi & listener",
                sub_en: "Sounds, duration & modules",
                accent: RgbaColor::rgb(255, 55, 95),
            },
            Self::Shortcuts => SectionMeta {
                id: self,
                group: SidebarGroupId::Preferences,
                label_id: "Pintasan Keyboard",
                label_en: "Keyboard Shortcuts",
                sub_id: "Hotkey global cepat",
                sub_en: "Global quick hotkeys",
                accent: RgbaColor::rgb(48, 209, 88),
            },
            Self::System => SectionMeta {
                id: self,
                group: SidebarGroupId::Preferences,
                label_id: "Sistem",
                label_en: "System",
                sub_id: "Update, cache & reset",
                sub_en: "Updates, cache & reset",
                accent: RgbaColor::rgb(50, 173, 230),
            },
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SidebarGroupId {
    Info,
    Island,
    Taskbar,
    Preferences,
}

impl SidebarGroupId {
    pub const ALL: [SidebarGroupId; 4] = [Self::Info, Self::Island, Self::Taskbar, Self::Preferences];

    pub fn title(self, is_id: bool) -> &'static str {
        match (self, is_id) {
            (Self::Info, true) => "Informasi",
            (Self::Info, false) => "Information",
            (Self::Island, true) => "Notch & Island",
            (Self::Island, false) => "Notch & Island",
            (Self::Taskbar, true) => "Taskbar & Dock",
            (Self::Taskbar, false) => "Taskbar & Dock",
            (Self::Preferences, true) => "Sistem & Preferensi",
            (Self::Preferences, false) => "System & Preferences",
        }
    }
}

#[derive(Debug, Clone, Copy)]
pub struct SectionMeta {
    pub id: SettingsSectionId,
    pub group: SidebarGroupId,
    pub label_id: &'static str,
    pub label_en: &'static str,
    pub sub_id: &'static str,
    pub sub_en: &'static str,
    pub accent: RgbaColor,
}

impl SectionMeta {
    pub fn label(self, is_id: bool) -> &'static str {
        if is_id {
            self.label_id
        } else {
            self.label_en
        }
    }

    pub fn sub(self, is_id: bool) -> &'static str {
        if is_id {
            self.sub_id
        } else {
            self.sub_en
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum Language {
    #[default]
    En,
    Id,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum GreetingNameMode {
    #[default]
    Auto,
    Custom,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum AutoCompactMode {
    #[default]
    Browser,
    Maximized,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct GeneralSettingsState {
    pub is_autostart: bool,
    pub show_greeting: bool,
    pub greeting_name_mode: GreetingNameMode,
    pub custom_greeting_name: String,
    pub auto_compact: bool,
    pub auto_compact_mode: AutoCompactMode,
    pub close_delay_sec: i32,
    pub weather_custom_city: Option<String>,
}

impl Default for GeneralSettingsState {
    fn default() -> Self {
        Self {
            is_autostart: false,
            show_greeting: true,
            greeting_name_mode: GreetingNameMode::Auto,
            custom_greeting_name: String::new(),
            auto_compact: true,
            auto_compact_mode: AutoCompactMode::Browser,
            close_delay_sec: 1,
            weather_custom_city: None,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum NotchShapeMode {
    #[default]
    Notch,
    Island,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum ThemePreference {
    #[default]
    Dark,
    Light,
    Auto,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum SizeTier {
    SmallOrCompact,
    #[default]
    Default,
    Large,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum AnimSpeedMode {
    #[default]
    Snappy,
    Smooth,
    Bouncy,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "kebab-case")]
pub enum NotchAnchorPos {
    TopLeft,
    #[default]
    Top,
    TopRight,
    Left,
    Right,
    BottomLeft,
    Bottom,
    BottomRight,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct MonitorItemState {
    pub id: String,
    pub name: String,
    pub width: u32,
    pub height: u32,
    pub is_primary: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct AppearanceSettingsState {
    pub shape: NotchShapeMode,
    pub island_top_offset: i32,
    pub target_monitor: String,
    pub monitors: Vec<MonitorItemState>,
    pub position: NotchAnchorPos,
    pub ears_enabled: bool,
    pub theme_mode: ThemePreference,
    pub opacity: f32,
    pub blur: i32,
    pub idle_size: SizeTier,
    pub tab_size: SizeTier,
    pub font_size: SizeTier,
    pub follow_system_text_scale: bool,
    pub custom_idle_color_enabled: bool,
    pub custom_idle_color: String,
    pub custom_idle_text_color_enabled: bool,
    pub custom_idle_text_color: String,
    pub anim_speed: AnimSpeedMode,
}

impl Default for AppearanceSettingsState {
    fn default() -> Self {
        Self {
            shape: NotchShapeMode::Notch,
            island_top_offset: 10,
            target_monitor: "primary".into(),
            monitors: vec![MonitorItemState {
                id: "primary".into(),
                name: "Display 1".into(),
                width: 1920,
                height: 1080,
                is_primary: true,
            }],
            position: NotchAnchorPos::Top,
            ears_enabled: true,
            theme_mode: ThemePreference::Dark,
            opacity: 1.0,
            blur: 0,
            idle_size: SizeTier::Default,
            tab_size: SizeTier::Default,
            font_size: SizeTier::Default,
            follow_system_text_scale: true,
            custom_idle_color_enabled: false,
            custom_idle_color: "#0f172a".into(),
            custom_idle_text_color_enabled: false,
            custom_idle_text_color: "#ffffff".into(),
            anim_speed: AnimSpeedMode::Snappy,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct NotificationSettingsState {
    pub duration_sec: i32,
    pub sound_id: String,
    pub hide_windows_banners: bool,
    pub volume_monitor: bool,
    pub clipboard_monitor: bool,
    pub ocr_enabled: bool,
    pub sound_effects: bool,
    pub pomodoro_idle: bool,
}

impl Default for NotificationSettingsState {
    fn default() -> Self {
        Self {
            duration_sec: 5,
            sound_id: "glass".into(),
            hide_windows_banners: false,
            volume_monitor: true,
            clipboard_monitor: true,
            ocr_enabled: true,
            sound_effects: true,
            pomodoro_idle: true,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct ShortcutEntryState {
    pub id: String,
    pub accelerator: Option<String>,
    pub default_accelerator: Option<String>,
    pub conflict: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct ShortcutSettingsState {
    pub enabled: bool,
    pub recording_id: Option<String>,
    pub entries: Vec<ShortcutEntryState>,
}

impl Default for ShortcutSettingsState {
    fn default() -> Self {
        let defs = [
            ("toggle_notch", Some("Control+Alt+G")),
            ("quick_task", Some("Control+Alt+T")),
            ("quick_note", Some("Control+Shift+N")),
            ("open_media", None),
            ("toggle_media_playback", None),
            ("toggle_focus_mode", None),
            ("toggle_hide", Some("Control+Shift+D")),
            ("switch_monitor", Some("Control+Shift+M")),
            ("toggle_miniplayer", Some("Control+Alt+M")),
            ("open_ai_chat", Some("Control+Alt+A")),
            ("toggle_standby", Some("Control+Alt+S")),
            ("toggle_widget_board", Some("Control+Alt+W")),
        ];
        Self {
            enabled: true,
            recording_id: None,
            entries: defs
                .into_iter()
                .map(|(id, def)| ShortcutEntryState {
                    id: id.into(),
                    accelerator: def.map(str::to_string),
                    default_accelerator: def.map(str::to_string),
                    conflict: false,
                })
                .collect(),
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct SystemSettingsState {
    pub update_status: String,
    pub clear_temp_status: String,
    pub cleared_summary: Option<String>,
    pub confirm_reset: bool,
}

impl Default for SystemSettingsState {
    fn default() -> Self {
        Self {
            update_status: "idle".into(),
            clear_temp_status: "idle".into(),
            cleared_summary: None,
            confirm_reset: false,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum DefaultTabBehavior {
    #[default]
    RememberLast,
    FirstTab,
    QuickControl,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
pub struct ManagedTabItemState {
    pub id: ExpandedTabId,
    pub enabled: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct TabsPreferencesState {
    pub items: Vec<ManagedTabItemState>,
    pub include_settings_in_dock: bool,
    pub show_page_dots: bool,
    pub default_open_behavior: DefaultTabBehavior,
    pub prevent_auto_open_media_while_playing: bool,
}

impl Default for TabsPreferencesState {
    fn default() -> Self {
        Self {
            items: vec![
                ManagedTabItemState { id: ExpandedTabId::MediaExpanded, enabled: true },
                ManagedTabItemState { id: ExpandedTabId::QuickControl, enabled: true },
                ManagedTabItemState { id: ExpandedTabId::AiChat, enabled: true },
                ManagedTabItemState { id: ExpandedTabId::Todo, enabled: true },
                ManagedTabItemState { id: ExpandedTabId::MiniNote, enabled: true },
                ManagedTabItemState { id: ExpandedTabId::DropShelf, enabled: true },
                ManagedTabItemState { id: ExpandedTabId::Pomodoro, enabled: true },
                ManagedTabItemState { id: ExpandedTabId::WaterReminder, enabled: true },
                ManagedTabItemState { id: ExpandedTabId::PrayerReminder, enabled: true },
                ManagedTabItemState { id: ExpandedTabId::SysMonitor, enabled: true },
                ManagedTabItemState { id: ExpandedTabId::Clipboard, enabled: false },
                ManagedTabItemState { id: ExpandedTabId::VolumeMixer, enabled: false },
                ManagedTabItemState { id: ExpandedTabId::NotifCenter, enabled: false },
            ],
            include_settings_in_dock: true,
            show_page_dots: true,
            default_open_behavior: DefaultTabBehavior::RememberLast,
            prevent_auto_open_media_while_playing: true,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum IdleSlotSide {
    Left,
    Center,
    #[default]
    Right,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct IdleLayoutSettingsState {
    pub layout: IdleLayoutConfig,
    pub active_slot: IdleSlotSide,
    pub battery_percent: u8,
    pub battery_charging: bool,
    pub clock_text: String,
    pub date_text: String,
    pub weather_temp: String,
    pub ping_ms: u32,
    pub todo_count: u32,
    pub shelf_count: u32,
    pub unread_notif_count: u32,
    pub fps: u32,
    pub cpu_pct: u32,
    pub ram_pct: u32,
    pub net_down_mbps: f32,
    pub prayer_label: String,
}

impl Default for IdleLayoutSettingsState {
    fn default() -> Self {
        Self {
            layout: IdleLayoutConfig {
                left: IdleSlotItem::Battery,
                center: IdleSlotItem::Clock,
                right: IdleSlotItem::Date,
            },
            active_slot: IdleSlotSide::Right,
            battery_percent: 85,
            battery_charging: false,
            clock_text: "09:41".into(),
            date_text: "Wed, Mar 25".into(),
            weather_temp: "28°C".into(),
            ping_ms: 18,
            todo_count: 2,
            shelf_count: 2,
            unread_notif_count: 3,
            fps: 60,
            cpu_pct: 14,
            ram_pct: 48,
            net_down_mbps: 12.4,
            prayer_label: "Asr 15:18".into(),
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct TaskbarSettingsState {
    pub navbar: NavbarConfig,
    pub monitor_id: String,
    pub auto_hide_mode: String,
    pub window_animation: String,
    pub use_gili_start: bool,
    pub use_gili_search: bool,
    pub use_gili_quick_settings: bool,
    pub use_gili_volume_output: bool,
    pub use_gili_notifications_calendar: bool,
    pub use_gili_tray: bool,
    pub undo_preset_name: Option<String>,
}

impl Default for TaskbarSettingsState {
    fn default() -> Self {
        Self {
            navbar: NavbarConfig::default(),
            monitor_id: "all".into(),
            auto_hide_mode: "normal".into(),
            window_animation: "genie".into(),
            use_gili_start: false,
            use_gili_search: false,
            use_gili_quick_settings: false,
            use_gili_volume_output: false,
            use_gili_notifications_calendar: false,
            use_gili_tray: false,
            undo_preset_name: None,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct StandbySettingsState {
    pub activation_mode: String,
    pub target_monitor_id: Option<String>,
    pub idle_minutes: i32,
    pub exit_on_mouse_move: bool,
    pub pause_during_fullscreen: bool,
    pub pause_during_media_video: bool,
    pub always_on_top: bool,
    pub active_screen: String,
    pub left_widget: String,
    pub right_widget: String,
    pub clock_style: String,
    pub clock_accent: String,
    pub use_24h: bool,
    pub show_seconds: bool,
    pub night_mode: String,
    pub burn_in_protection: bool,
    pub screensaver_eco_enabled: bool,
    pub screensaver_eco_minutes: i32,
    pub screensaver_dim_enabled: bool,
    pub active_open: bool,
}

impl Default for StandbySettingsState {
    fn default() -> Self {
        Self {
            activation_mode: "off".into(),
            target_monitor_id: None,
            idle_minutes: 5,
            exit_on_mouse_move: true,
            pause_during_fullscreen: true,
            pause_during_media_video: true,
            always_on_top: true,
            active_screen: "widgets".into(),
            left_widget: "clock_analog".into(),
            right_widget: "weather_prayer".into(),
            clock_style: "bold_duo".into(),
            clock_accent: "#f5f5f7".into(),
            use_24h: true,
            show_seconds: true,
            night_mode: "auto".into(),
            burn_in_protection: true,
            screensaver_eco_enabled: true,
            screensaver_eco_minutes: 5,
            screensaver_dim_enabled: true,
            active_open: false,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct WidgetSlotSummary {
    pub slot_id: String,
    pub widget_type: String,
    pub name_id: String,
    pub name_en: String,
    pub size: String,
    pub grid_col: i32,
    pub grid_row: i32,
    pub style_override: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct WidgetsSettingsState {
    pub enabled: bool,
    pub display_mode: String,
    pub board_hotkey: String,
    pub grid_scale: f32,
    pub positions_locked: bool,
    pub auto_pause_fullscreen: bool,
    pub auto_pause_power_saver: bool,
    pub background_mode: String,
    pub tint_opacity: f32,
    pub active_role: String,
    pub preview_light: bool,
    pub text_primary_color: String,
    pub text_secondary_color: String,
    pub accent_color: String,
    pub card_color: String,
    pub font_family: String,
    pub font_weight: u16,
    pub text_scale: f32,
    pub shadow_enabled: bool,
    pub halo_enabled: bool,
    pub provider_group: String,
    pub slots: Vec<WidgetSlotSummary>,
}

impl Default for WidgetsSettingsState {
    fn default() -> Self {
        Self {
            enabled: false,
            display_mode: "desktop_attached".into(),
            board_hotkey: "Control+Alt+W".into(),
            grid_scale: 1.0,
            positions_locked: false,
            auto_pause_fullscreen: true,
            auto_pause_power_saver: true,
            background_mode: "glass".into(),
            tint_opacity: 0.20,
            active_role: "text_primary".into(),
            preview_light: false,
            text_primary_color: "#ffffff".into(),
            text_secondary_color: "#f5f5f7".into(),
            accent_color: "#3882f6".into(),
            card_color: "#161820".into(),
            font_family: "Segoe UI Variable".into(),
            font_weight: 500,
            text_scale: 1.0,
            shadow_enabled: true,
            halo_enabled: false,
            provider_group: "all".into(),
            slots: vec![
                WidgetSlotSummary {
                    slot_id: "slot_clock".into(),
                    widget_type: "styled_clock".into(),
                    name_id: "Jam Bergaya".into(),
                    name_en: "Styled Clock".into(),
                    size: "medium".into(),
                    grid_col: 0,
                    grid_row: 0,
                    style_override: false,
                },
                WidgetSlotSummary {
                    slot_id: "slot_sys".into(),
                    widget_type: "system_performance".into(),
                    name_id: "Performa Sistem".into(),
                    name_en: "System Performance".into(),
                    size: "medium".into(),
                    grid_col: 2,
                    grid_row: 0,
                    style_override: false,
                },
                WidgetSlotSummary {
                    slot_id: "slot_media".into(),
                    widget_type: "now_playing".into(),
                    name_id: "Now Playing & Lirik".into(),
                    name_en: "Now Playing & Lyrics".into(),
                    size: "medium".into(),
                    grid_col: 0,
                    grid_row: 2,
                    style_override: false,
                },
            ],
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct AboutSettingsState {
    pub expanded_versions: Vec<String>,
}

impl Default for AboutSettingsState {
    fn default() -> Self {
        Self {
            expanded_versions: vec!["5.2.1".into()],
        }
    }
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
#[serde(default)]
pub struct SupportSettingsState {
    pub copied_target: Option<String>,
    pub qris_zoomed: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct SettingsWindowState {
    pub active_section: SettingsSectionId,
    pub language: Language,
    pub is_light_mode: bool,
    pub is_sidebar_collapsed: bool,
    pub is_maximized: bool,
    pub search_query: String,
    pub app_version: String,
    pub has_update: bool,
    pub update_version: Option<String>,
    pub is_taskbar_pro_locked: bool,
    pub shell_only: bool,
    pub scroll_y: f32,
    pub sidebar_scroll_y: f32,
    pub general: GeneralSettingsState,
    pub appearance: AppearanceSettingsState,
    pub notifications: NotificationSettingsState,
    pub shortcuts: ShortcutSettingsState,
    pub system: SystemSettingsState,
    pub tabs: TabsPreferencesState,
    pub idle: IdleLayoutSettingsState,
    pub taskbar: TaskbarSettingsState,
    pub standby: StandbySettingsState,
    pub widgets: WidgetsSettingsState,
    pub about: AboutSettingsState,
    pub support: SupportSettingsState,
    #[serde(skip)]
    pub hovered_control: Option<HitAction>,
    #[serde(skip)]
    pub greeting_input_focused: bool,
}

impl Default for SettingsWindowState {
    fn default() -> Self {
        Self {
            active_section: SettingsSectionId::General,
            language: Language::En,
            is_light_mode: false,
            is_sidebar_collapsed: false,
            is_maximized: false,
            search_query: String::new(),
            app_version: "5.2.1".into(),
            has_update: false,
            update_version: None,
            is_taskbar_pro_locked: true,
            shell_only: false,
            scroll_y: 0.0,
            sidebar_scroll_y: 0.0,
            general: GeneralSettingsState::default(),
            appearance: AppearanceSettingsState::default(),
            notifications: NotificationSettingsState::default(),
            shortcuts: ShortcutSettingsState::default(),
            system: SystemSettingsState::default(),
            tabs: TabsPreferencesState::default(),
            idle: IdleLayoutSettingsState::default(),
            taskbar: TaskbarSettingsState::default(),
            standby: StandbySettingsState::default(),
            widgets: WidgetsSettingsState::default(),
            about: AboutSettingsState::default(),
            support: SupportSettingsState::default(),
            hovered_control: None,
            greeting_input_focused: false,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum HitAction {
    Blocker,
    DragTitlebar,
    ToggleSidebar,
    MinimizeWindow,
    MaximizeWindow,
    CloseWindow,
    SelectSection(SettingsSectionId),
    FocusSearch,
    ClearSearch,
    FocusGreetingInput,
    Slider(&'static str),
    ContentAction(&'static str),
    IndexedAction(&'static str, usize),
}

#[derive(Debug, Clone)]
pub struct HitRegion {
    pub rect: RectF,
    pub action: HitAction,
    pub cursor_hand: bool,
}

#[derive(Debug, Clone, Default)]
pub struct SettingsHitMap {
    pub regions: Vec<HitRegion>,
    pub max_scroll_y: f32,
    pub max_sidebar_scroll_y: f32,
    clip_stack: Vec<RectF>,
}

fn intersect_rect(a: RectF, b: RectF) -> Option<RectF> {
    let x1 = a.x.max(b.x);
    let y1 = a.y.max(b.y);
    let x2 = a.right().min(b.right());
    let y2 = a.bottom().min(b.bottom());
    if x2 > x1 && y2 > y1 {
        Some(RectF::new(x1, y1, x2 - x1, y2 - y1))
    } else {
        None
    }
}

impl SettingsHitMap {
    pub fn push_clip(&mut self, rect: RectF) {
        let next = match self.clip_stack.last().copied() {
            Some(prev) => intersect_rect(prev, rect).unwrap_or(RectF::new(0.0, 0.0, 0.0, 0.0)),
            None => rect,
        };
        self.clip_stack.push(next);
    }

    pub fn pop_clip(&mut self) {
        self.clip_stack.pop();
    }

    pub fn push(&mut self, rect: RectF, action: HitAction, cursor_hand: bool) {
        let clipped = match self.clip_stack.last().copied() {
            Some(clip) => match intersect_rect(rect, clip) {
                Some(r) => r,
                None => return,
            },
            None => rect,
        };
        self.regions.push(HitRegion {
            rect: clipped,
            action,
            cursor_hand,
        });
    }

    pub fn hit_test(&self, x: f32, y: f32) -> Option<&HitRegion> {
        self.regions.iter().rev().find(|r| {
            x >= r.rect.x
                && x <= r.rect.right()
                && y >= r.rect.y
                && y <= r.rect.bottom()
        })
    }
}
