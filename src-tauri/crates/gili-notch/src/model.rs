use gili_core::color::RgbaColor;
use gili_native_gfx::geometry::{PointF, RectF};
use gili_native_gfx::notch_geometry::NotchPosition;
use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum NotchShape {
    #[default]
    Notch,
    Island,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum NotchThemeMode {
    #[default]
    Solid,
    Glass,
    Clear,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum IdleSize {
    Compact,
    #[default]
    Default,
    Large,
}

impl IdleSize {
    pub fn height(self) -> f32 {
        match self {
            Self::Compact => 28.0,
            Self::Default => 32.0,
            Self::Large => 36.0,
        }
    }

    pub fn slot_gap(self) -> f32 {
        match self {
            Self::Compact => 8.0,
            Self::Default => 10.0,
            Self::Large => 12.0,
        }
    }

    pub fn side_padding(self) -> f32 {
        match self {
            Self::Compact => 14.0,
            Self::Default => 16.0,
            Self::Large => 20.0,
        }
    }

    pub fn min_width(self) -> f32 {
        match self {
            Self::Compact => 96.0,
            Self::Default => 112.0,
            Self::Large => 130.0,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum NotchFontSize {
    Small,
    #[default]
    Default,
    Large,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum IdleSlotItem {
    Battery,
    Clock,
    Date,
    Cpu,
    Ram,
    Netspeed,
    Smart,
    Ping,
    Weather,
    Todo,
    Prayer,
    Fps,
    Notifications,
    Shelf,
    #[default]
    None,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
pub struct IdleLayoutConfig {
    pub left: IdleSlotItem,
    pub center: IdleSlotItem,
    pub right: IdleSlotItem,
}

impl Default for IdleLayoutConfig {
    fn default() -> Self {
        Self {
            left: IdleSlotItem::Battery,
            center: IdleSlotItem::Clock,
            right: IdleSlotItem::Date,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum FocusMode {
    #[default]
    Normal,
    Dnd,
    Gaming,
    Sleep,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum ExpandedTabId {
    MediaExpanded,
    QuickControl,
    AiChat,
    Todo,
    MiniNote,
    DropShelf,
    Pomodoro,
    WaterReminder,
    PrayerReminder,
    SysMonitor,
    Clipboard,
    VolumeMixer,
    NotifCenter,
    Settings,
}

impl ExpandedTabId {
    pub fn default_title(self, is_id: bool) -> &'static str {
        match self {
            Self::MediaExpanded => if is_id { "Sedang Diputar" } else { "Now Playing" },
            Self::QuickControl => if is_id { "Pusat Kontrol" } else { "Control Center" },
            Self::AiChat => "AI Chat",
            Self::Todo => if is_id { "Daftar Tugas" } else { "To-Do List" },
            Self::MiniNote => if is_id { "Catatan Mini" } else { "Mini Note" },
            Self::DropShelf => if is_id { "Rak File" } else { "File Shelf" },
            Self::Pomodoro => "Pomodoro",
            Self::WaterReminder => if is_id { "Pengingat Air" } else { "Water Reminder" },
            Self::PrayerReminder => if is_id { "Jadwal Sholat" } else { "Prayer Times" },
            Self::SysMonitor => if is_id { "Monitor Sistem" } else { "System Monitor" },
            Self::Clipboard => "Clipboard",
            Self::VolumeMixer => if is_id { "Mixer Volume" } else { "Volume Mixer" },
            Self::NotifCenter => if is_id { "Notifikasi" } else { "Notifications" },
            Self::Settings => if is_id { "Pengaturan" } else { "Settings" },
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum NotchVariant {
    Hidden,
    Compact,
    #[default]
    Idle,
    Media,
    PomoIdle,
    NotifHud,
    NotifCard,
    NotifCompact,
    Expanded,
}

#[derive(Debug, Clone, Copy, Default, Serialize, Deserialize)]
pub struct BatteryInfo {
    pub percent: u8,
    pub is_charging: bool,
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
pub struct WeatherInfo {
    pub temp: String,
    pub code: i32,
    pub location_name: Option<String>,
}

#[derive(Debug, Clone)]
pub struct DecodedBitmap {
    pub width: u32,
    pub height: u32,
    pub bgra_premul: Vec<u8>,
}

#[derive(Debug, Clone)]
pub struct NotchSurfaceConfig {
    pub shape: NotchShape,
    pub position: NotchPosition,
    pub theme_mode: NotchThemeMode,
    pub is_light: bool,
    pub with_ears: bool,
    pub opacity: f32,
    pub blur: f32,
    pub island_top_offset: f32,
    pub custom_color: Option<RgbaColor>,
    pub drag_over: bool,
}

impl Default for NotchSurfaceConfig {
    fn default() -> Self {
        Self {
            shape: NotchShape::Notch,
            position: NotchPosition::Top,
            theme_mode: NotchThemeMode::Solid,
            is_light: false,
            with_ears: true,
            opacity: 1.0,
            blur: 0.0,
            island_top_offset: 12.0,
            custom_color: None,
            drag_over: false,
        }
    }
}

#[derive(Debug, Clone, Default)]
pub struct IdleRuntimeState {
    pub layout: IdleLayoutConfig,
    pub size: IdleSize,
    pub font_size: NotchFontSize,
    pub battery: Option<BatteryInfo>,
    pub clock_text: String,
    pub date_text: String,
    pub weather: Option<WeatherInfo>,
    pub cpu_usage: f32,
    pub ram_usage: f32,
    pub net_down_text: String,
    pub ping_ms: Option<u32>,
    pub pending_todos: u32,
    pub stashed_files: u32,
    pub unread_notifs: u32,
    pub fps: u32,
    pub prayer_label: String,
    pub focus_mode: FocusMode,
    pub cam_active: bool,
    pub mic_active: bool,
    pub custom_text_color: Option<RgbaColor>,
}

#[derive(Debug, Clone, Default)]
pub struct MediaIdleState {
    pub title: String,
    pub artist: String,
    pub is_playing: bool,
    pub is_video: bool,
    pub artwork: Option<DecodedBitmap>,
    pub eq_levels: [f32; 4],
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum NotifHudKind {
    #[default]
    Volume,
    Brightness,
    Battery,
    Bluetooth,
    Headphones,
    Usb,
    Wifi,
    CapsLock,
    Clipboard,
    Message,
    Bell,
}

#[derive(Debug, Clone, Default)]
pub struct NotifHudState {
    pub kind: NotifHudKind,
    pub app_name: String,
    pub title: String,
    pub body: String,
    pub subtitle: String,
    pub headline: String,
    pub secondary_text: String,
    pub time_label: String,
    pub percent: Option<u8>,
    pub progress_ratio: f32,
    pub is_url: bool,
}

#[derive(Debug, Clone)]
pub struct PanelFrameState {
    pub active_tab: ExpandedTabId,
    pub title: String,
    pub tabs: Vec<ExpandedTabId>,
    pub current_page_index: usize,
    pub has_prev: bool,
    pub has_next: bool,
    pub is_settings_active: bool,
    pub is_notifications_active: bool,
    pub unread_notifications: u32,
    pub is_music_page: bool,
    pub hide_title_bar: bool,
    pub show_page_dots: bool,
    pub nav_hovered: bool,
    pub date_label: String,
    pub time_label: String,
    pub battery: Option<BatteryInfo>,
    pub weather: Option<WeatherInfo>,
    pub cam_active: bool,
    pub mic_active: bool,
}

impl Default for PanelFrameState {
    fn default() -> Self {
        Self {
            active_tab: ExpandedTabId::QuickControl,
            title: "Control Center".into(),
            tabs: vec![
                ExpandedTabId::MediaExpanded,
                ExpandedTabId::QuickControl,
                ExpandedTabId::Todo,
                ExpandedTabId::Pomodoro,
                ExpandedTabId::DropShelf,
                ExpandedTabId::SysMonitor,
                ExpandedTabId::Clipboard,
                ExpandedTabId::MiniNote,
            ],
            current_page_index: 1,
            has_prev: true,
            has_next: true,
            is_settings_active: false,
            is_notifications_active: false,
            unread_notifications: 0,
            is_music_page: false,
            hide_title_bar: false,
            show_page_dots: true,
            nav_hovered: false,
            date_label: "Tue, 24 Nov".into(),
            time_label: "09:41".into(),
            battery: Some(BatteryInfo { percent: 88, is_charging: true }),
            weather: Some(WeatherInfo { temp: "28°C".into(), code: 0, location_name: None }),
            cam_active: false,
            mic_active: false,
        }
    }
}

#[derive(Debug, Clone, Default)]
pub struct NotchState {
    pub surface: NotchSurfaceConfig,
    pub variant: NotchVariant,
    pub idle: IdleRuntimeState,
    pub media: MediaIdleState,
    pub notif: NotifHudState,
    pub frame: PanelFrameState,
    pub tabs: crate::tabs::ExpandedTabsState,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum NotchHitAction {
    ExpandNotch,
    ToggleMediaPlay,
    MediaPrev,
    MediaNext,
    MediaToggleLyrics,
    OpenMiniPlayer,
    NavPrev,
    NavNext,
    ToggleSettings,
    ToggleNotifications,
    SelectTab(usize),
    NotifClick,
    NotifDismiss,
    IdleSlotClick(IdleSlotItem),
    TabAction(String),
}

#[derive(Debug, Clone)]
pub struct NotchHitEntry {
    pub rect: RectF,
    pub action: NotchHitAction,
}

#[derive(Debug, Clone, Default)]
pub struct NotchHitMap {
    pub entries: Vec<NotchHitEntry>,
}

impl NotchHitMap {
    pub fn push(&mut self, rect: RectF, action: NotchHitAction) {
        self.entries.push(NotchHitEntry { rect, action });
    }

    pub fn hit_test(&self, pt: PointF) -> Option<&NotchHitAction> {
        self.entries
            .iter()
            .rev()
            .find(|e| pt.x >= e.rect.x && pt.x <= e.rect.right() && pt.y >= e.rect.y && pt.y <= e.rect.bottom())
            .map(|e| &e.action)
    }
}

#[derive(Debug, Clone, Default)]
pub struct NotchRenderOutput {
    pub body_rect: RectF,
    pub content_rect: Option<RectF>,
    pub hit_map: NotchHitMap,
}
