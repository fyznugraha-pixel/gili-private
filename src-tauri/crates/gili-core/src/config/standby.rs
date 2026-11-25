use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum StandbyActivationMode {
    #[default]
    Off,
    AutoIdle,
    SecondaryPermanent,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum StandbyScreen {
    #[default]
    Widgets,
    Clock,
    Media,
    Weather,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum StandbyLeftWidget {
    #[default]
    ClockAnalog,
    ClockDigital,
    Pomodoro,
    Todo,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum StandbyRightWidget {
    #[default]
    WeatherPrayer,
    Media,
    Calendar,
    Hydration,
    System,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum StandbyClockStyle {
    #[default]
    BoldDuo,
    EditorialSerif,
    MinimalMono,
    AnalogRail,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum StandbyNightMode {
    Off,
    #[default]
    Auto,
    Always,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct StandbyConfig {
    pub activation_mode: StandbyActivationMode,
    pub target_monitor_id: Option<String>,
    pub idle_minutes: u32,
    pub exit_on_mouse_move: bool,
    pub pause_during_fullscreen: bool,
    pub pause_during_media_video: bool,
    pub always_on_top: bool,
    pub active_screen: StandbyScreen,
    pub left_widget: StandbyLeftWidget,
    pub right_widget: StandbyRightWidget,
    pub clock_style: StandbyClockStyle,
    pub clock_accent: String,
    pub use_24h: bool,
    pub show_seconds: bool,
    pub night_mode: StandbyNightMode,
    pub burn_in_protection: bool,
    pub screensaver_eco_enabled: bool,
    pub screensaver_eco_minutes: u32,
    pub screensaver_dim_enabled: bool,
}

impl Default for StandbyConfig {
    fn default() -> Self {
        Self {
            activation_mode: StandbyActivationMode::Off,
            target_monitor_id: None,
            idle_minutes: 5,
            exit_on_mouse_move: true,
            pause_during_fullscreen: true,
            pause_during_media_video: true,
            always_on_top: true,
            active_screen: StandbyScreen::Widgets,
            left_widget: StandbyLeftWidget::ClockAnalog,
            right_widget: StandbyRightWidget::WeatherPrayer,
            clock_style: StandbyClockStyle::BoldDuo,
            clock_accent: "#f5f5f7".to_string(),
            use_24h: true,
            show_seconds: true,
            night_mode: StandbyNightMode::Auto,
            burn_in_protection: true,
            screensaver_eco_enabled: true,
            screensaver_eco_minutes: 5,
            screensaver_dim_enabled: true,
        }
    }
}
