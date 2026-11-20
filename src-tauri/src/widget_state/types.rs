use serde::{Deserialize, Serialize};

use super::more_types::{
    PomodoroWidgetState, PrayerWidgetState, TodoWidgetItem, WaterWidgetState, WeatherWidgetState,
};

pub const DEFAULT_ENABLED_TABS: &[&str] = &[
    "quick_control",
    "media_expanded",
    "ai_chat",
    "todo",
    "pomodoro",
    "drop_shelf",
    "sys_monitor",
    "mini_note",
    "water_reminder",
    "prayer_reminder",
    "clipboard",
    "volume_mixer",
    "notif_center",
];

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(default)]
pub struct AppearanceWidgetState {
    pub theme_mode: String,
    pub is_light_mode: bool,
    pub shape: String,
    pub position: String,
    pub top_offset: f32,
    pub ears: bool,
    pub opacity: f32,
    pub blur: f32,
    pub accent: String,
    pub idle_size: String,
    pub tab_size: String,
    pub font_size: String,
    pub idle_left: String,
    pub idle_center: String,
    pub idle_right: String,
    pub auto_compact: bool,
}

impl Default for AppearanceWidgetState {
    fn default() -> Self {
        Self {
            theme_mode: "solid".to_string(),
            is_light_mode: false,
            shape: "notch".to_string(),
            position: "top".to_string(),
            top_offset: 8.0,
            ears: true,
            opacity: 1.0,
            blur: 0.0,
            accent: "#3882F6".to_string(),
            idle_size: "default".to_string(),
            tab_size: "default".to_string(),
            font_size: "default".to_string(),
            idle_left: "battery".to_string(),
            idle_center: "clock".to_string(),
            idle_right: "date".to_string(),
            auto_compact: false,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(default)]
pub struct TabsWidgetState {
    pub enabled_tabs: Vec<String>,
    pub show_page_dots: bool,
}

impl Default for TabsWidgetState {
    fn default() -> Self {
        Self {
            enabled_tabs: DEFAULT_ENABLED_TABS.iter().map(|s| (*s).to_string()).collect(),
            show_page_dots: true,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq, Default)]
#[serde(default)]
pub struct MiniNoteWidgetItem {
    pub id: String,
    pub title: String,
    pub content: String,
    pub color: String,
    pub pinned: bool,
    pub updated_at_ms: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq, Default)]
#[serde(default)]
pub struct ShelfFileWidgetItem {
    pub id: String,
    pub name: String,
    pub path: String,
    pub ext: String,
    pub size_bytes: u64,
    pub added_at_ms: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq, Default)]
#[serde(default)]
pub struct ClipboardWidgetItem {
    pub id: String,
    pub kind: String,
    pub text: String,
    pub image_path: Option<String>,
    pub width: Option<u32>,
    pub height: Option<u32>,
    pub pinned: bool,
    pub timestamp_ms: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq, Default)]
#[serde(default)]
pub struct NotificationWidgetItem {
    pub id: String,
    pub title: String,
    pub body: String,
    pub category: String,
    pub app_name: String,
    pub timestamp_ms: u64,
    pub read: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(default)]
pub struct WidgetStateSnapshot {
    pub version: u32,
    pub updated_at_ms: u64,
    pub language: String,
    pub pomodoro: PomodoroWidgetState,
    pub todos: Vec<TodoWidgetItem>,
    pub water: WaterWidgetState,
    pub prayer: PrayerWidgetState,
    pub weather: WeatherWidgetState,
    pub appearance: AppearanceWidgetState,
    pub tabs: TabsWidgetState,
    pub notes: Vec<MiniNoteWidgetItem>,
    pub shelf_files: Vec<ShelfFileWidgetItem>,
    pub clipboard: Vec<ClipboardWidgetItem>,
    pub notifications: Vec<NotificationWidgetItem>,
}

impl Default for WidgetStateSnapshot {
    fn default() -> Self {
        Self {
            version: 1,
            updated_at_ms: 0,
            language: "id".to_string(),
            pomodoro: PomodoroWidgetState::default(),
            todos: Vec::new(),
            water: WaterWidgetState::default(),
            prayer: PrayerWidgetState::default(),
            weather: WeatherWidgetState::default(),
            appearance: AppearanceWidgetState::default(),
            tabs: TabsWidgetState::default(),
            notes: Vec::new(),
            shelf_files: Vec::new(),
            clipboard: Vec::new(),
            notifications: Vec::new(),
        }
    }
}
