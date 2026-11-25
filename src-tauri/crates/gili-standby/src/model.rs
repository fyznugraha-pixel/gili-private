use gili_core::config::standby::{StandbyClockStyle, StandbyConfig};
use gili_core::i18n::Language;

#[derive(Debug, Clone)]
pub struct StandbyDateTime {
    pub year: i32,
    pub month: u8,
    pub day: u8,
    pub weekday: u8,
    pub hour: u8,
    pub minute: u8,
    pub second: u8,
}

impl StandbyDateTime {
    pub fn format_time_parts(&self, use_24h: bool) -> (String, String, String, &'static str) {
        let display_hour = if use_24h {
            self.hour
        } else {
            let h = self.hour % 12;
            if h == 0 { 12 } else { h }
        };
        let period = if use_24h {
            ""
        } else if self.hour >= 12 {
            "PM"
        } else {
            "AM"
        };
        (
            format!("{:02}", display_hour),
            format!("{:02}", self.minute),
            format!("{:02}", self.second),
            period,
        )
    }

    pub fn is_night_hour(&self) -> bool {
        self.hour >= 18 || self.hour < 6
    }

    pub fn days_in_month(&self) -> u8 {
        match self.month {
            1 | 3 | 5 | 7 | 8 | 10 | 12 => 31,
            4 | 6 | 9 | 11 => 30,
            2 => {
                let leap = (self.year % 4 == 0 && self.year % 100 != 0) || self.year % 400 == 0;
                if leap { 29 } else { 28 }
            }
            _ => 30,
        }
    }

    pub fn first_day_weekday(&self) -> u8 {
        let offset = (self.day.saturating_sub(1)) % 7;
        (self.weekday + 7 - offset) % 7
    }
}

#[derive(Debug, Clone)]
pub struct StandbyBatteryState {
    pub percent: u8,
    pub is_charging: bool,
}

#[derive(Debug, Clone)]
pub struct StandbyWeatherState {
    pub temp: String,
    pub code: i32,
    pub location_name: String,
}

#[derive(Debug, Clone)]
pub struct StandbyMediaState {
    pub title: String,
    pub artist: String,
    pub album: String,
    pub is_playing: bool,
    pub live_position_sec: f64,
    pub live_duration_sec: f64,
    pub tint_hex: String,
}

#[derive(Debug, Clone)]
pub struct StandbyLyricLine {
    pub time_sec: f64,
    pub text: String,
}

#[derive(Debug, Clone)]
pub struct StandbyLyricsState {
    pub synced: bool,
    pub lines: Vec<StandbyLyricLine>,
    pub active_index: isize,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum StandbyPomodoroMode {
    Focus,
    ShortBreak,
    LongBreak,
}

#[derive(Debug, Clone)]
pub struct StandbyPomodoroState {
    pub mode: StandbyPomodoroMode,
    pub remaining_sec: u32,
    pub total_sec: u32,
    pub running: bool,
}

#[derive(Debug, Clone)]
pub struct StandbyTodoItem {
    pub id: String,
    pub text: String,
    pub completed: bool,
}

#[derive(Debug, Clone)]
pub struct StandbyPrayerEntry {
    pub id: &'static str,
    pub name_en: &'static str,
    pub name_id: &'static str,
    pub time: String,
    pub completed: bool,
}

#[derive(Debug, Clone)]
pub struct StandbyPrayerState {
    pub location_name: String,
    pub hijri_date: String,
    pub entries: Vec<StandbyPrayerEntry>,
    pub next_index: usize,
    pub countdown_text: String,
}

#[derive(Debug, Clone)]
pub struct StandbyHydrationState {
    pub total_l: f32,
    pub target_l: f32,
    pub percent: u32,
    pub cup_ml: u32,
}

#[derive(Debug, Clone)]
pub struct StandbySystemMetricsState {
    pub cpu_usage: f32,
    pub cpu_speed_ghz: f32,
    pub mem_usage: f32,
    pub mem_used_gb: f32,
    pub mem_total_gb: f32,
}

#[derive(Debug, Clone)]
pub struct StandbyState {
    pub now: StandbyDateTime,
    pub config: StandbyConfig,
    pub night: bool,
    pub language: Language,
    pub battery: Option<StandbyBatteryState>,
    pub weather: Option<StandbyWeatherState>,
    pub media: StandbyMediaState,
    pub lyrics: StandbyLyricsState,
    pub pomodoro: StandbyPomodoroState,
    pub todos: Vec<StandbyTodoItem>,
    pub pending_todos: usize,
    pub prayer: StandbyPrayerState,
    pub hydration: StandbyHydrationState,
    pub system_metrics: Option<StandbySystemMetricsState>,
    pub interactive_controls_visible: bool,
    pub reduced_motion: bool,
    pub deep_eco_active: bool,
    pub hud_opacity: f32,
    pub close_on_activity: bool,
    pub trigger: String,
    pub burn_in_offset: (f32, f32),
    pub stage_opacity: f32,
    pub stage_scale: f32,
}

impl StandbyState {
    /// Deterministic reference fixture matching src/parity/StandbyParityHarness.tsx 1:1.
    pub fn parity_fixture(style: StandbyClockStyle, night: bool, language: Language) -> Self {
        let mut config = StandbyConfig::default();
        config.clock_style = style;
        config.use_24h = true;
        config.show_seconds = true;
        config.clock_accent = "#f5f5f7".to_string();

        let todos = vec![
            StandbyTodoItem { id: "1".into(), text: "Review native parity".into(), completed: false },
            StandbyTodoItem { id: "2".into(), text: "Tune typography".into(), completed: false },
            StandbyTodoItem { id: "3".into(), text: "Verify clock face".into(), completed: false },
            StandbyTodoItem { id: "4".into(), text: "Ship StandBy engine".into(), completed: true },
        ];

        Self {
            now: StandbyDateTime {
                year: 2026,
                month: 11,
                day: 23,
                weekday: 1, // Monday
                hour: 9,
                minute: 41,
                second: 30,
            },
            config,
            night,
            language,
            battery: Some(StandbyBatteryState {
                percent: 92,
                is_charging: true,
            }),
            weather: Some(StandbyWeatherState {
                temp: "24°".to_string(),
                code: 2,
                location_name: "Jakarta".to_string(),
            }),
            media: StandbyMediaState {
                title: "Morning Horizon".to_string(),
                artist: "Nova Pulse".to_string(),
                album: "Clear Skies".to_string(),
                is_playing: true,
                live_position_sec: 42.0,
                live_duration_sec: 198.0,
                tint_hex: "#121216".to_string(),
            },
            lyrics: StandbyLyricsState {
                synced: true,
                lines: vec![
                    StandbyLyricLine { time_sec: 36.0, text: "Sunlight breaks across the quiet glass".into() },
                    StandbyLyricLine { time_sec: 41.0, text: "Every window clears into the blue".into() },
                    StandbyLyricLine { time_sec: 46.0, text: "One clean rhythm carrying the day".into() },
                    StandbyLyricLine { time_sec: 51.0, text: "Nothing left to slow the morning down".into() },
                ],
                active_index: 1,
            },
            pomodoro: StandbyPomodoroState {
                mode: StandbyPomodoroMode::Focus,
                remaining_sec: 1060, // 17:40
                total_sec: 1500,     // 25:00
                running: true,
            },
            pending_todos: 3,
            todos,
            prayer: StandbyPrayerState {
                location_name: "Jakarta".to_string(),
                hijri_date: "13 Jumada II 1448".to_string(),
                entries: vec![
                    StandbyPrayerEntry { id: "Fajr", name_en: "Fajr", name_id: "Subuh", time: "04:10".into(), completed: true },
                    StandbyPrayerEntry { id: "Dhuhr", name_en: "Dhuhr", name_id: "Dzuhur", time: "11:45".into(), completed: false },
                    StandbyPrayerEntry { id: "Asr", name_en: "Asr", name_id: "Ashar", time: "15:08".into(), completed: false },
                    StandbyPrayerEntry { id: "Maghrib", name_en: "Maghrib", name_id: "Maghrib", time: "17:56".into(), completed: false },
                    StandbyPrayerEntry { id: "Isha", name_en: "Isha", name_id: "Isya", time: "19:10".into(), completed: false },
                ],
                next_index: 1, // Dhuhr 11:45 (at 09:41 -> 2h 4m)
                countdown_text: "2h 4m".to_string(),
            },
            hydration: StandbyHydrationState {
                total_l: 1.25,
                target_l: 2.0,
                percent: 63,
                cup_ml: 250,
            },
            system_metrics: Some(StandbySystemMetricsState {
                cpu_usage: 34.0,
                cpu_speed_ghz: 3.8,
                mem_usage: 61.0,
                mem_used_gb: 9.8,
                mem_total_gb: 16.0,
            }),
            interactive_controls_visible: true,
            reduced_motion: true, // Frozen deterministic state for 1:1 parity
            deep_eco_active: false,
            hud_opacity: 1.0,
            close_on_activity: false,
            trigger: "manual".to_string(),
            burn_in_offset: (0.0, 0.0),
            stage_opacity: 1.0,
            stage_scale: 1.0,
        }
    }
}
