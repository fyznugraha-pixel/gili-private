use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(default)]
pub struct PomodoroWidgetState {
    pub mode: String,
    pub running: bool,
    pub remaining_sec: u32,
    pub focus_minutes: u32,
    pub short_break_minutes: u32,
    pub long_break_minutes: u32,
    pub sessions_per_cycle: u32,
    pub completed_sessions: u32,
    pub focus_minutes_today: u32,
    pub auto_start_next: bool,
    pub sound_on_complete: bool,
    pub last_tick_ms: u64,
    pub stats_date_key: String,
}

impl Default for PomodoroWidgetState {
    fn default() -> Self {
        Self {
            mode: "focus".to_string(),
            running: false,
            remaining_sec: 25 * 60,
            focus_minutes: 25,
            short_break_minutes: 5,
            long_break_minutes: 15,
            sessions_per_cycle: 4,
            completed_sessions: 0,
            focus_minutes_today: 0,
            auto_start_next: false,
            sound_on_complete: true,
            last_tick_ms: 0,
            stats_date_key: String::new(),
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq, Default)]
#[serde(default)]
pub struct TodoWidgetItem {
    pub id: String,
    pub text: String,
    pub completed: bool,
    pub created_at_ms: u64,
    pub due_at_ms: Option<u64>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(default)]
pub struct WaterWidgetState {
    pub consumed_ml: u32,
    pub daily_target_ml: u32,
    pub cup_ml: u32,
    pub unit: String,
    pub reminder_enabled: bool,
    pub reminder_interval_hours: f32,
    pub active_start_hour: u8,
    pub active_end_hour: u8,
    pub last_drink_ms: u64,
    pub last_reminded_ms: u64,
    pub date_key: String,
    pub streak_days: u32,
}

impl Default for WaterWidgetState {
    fn default() -> Self {
        Self {
            consumed_ml: 0,
            daily_target_ml: 3000,
            cup_ml: 250,
            unit: "ml".to_string(),
            reminder_enabled: false,
            reminder_interval_hours: 2.0,
            active_start_hour: 8,
            active_end_hour: 21,
            last_drink_ms: 0,
            last_reminded_ms: 0,
            date_key: String::new(),
            streak_days: 0,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(default)]
pub struct PrayerTimings {
    pub imsak: String,
    pub fajr: String,
    pub sunrise: String,
    pub dhuhr: String,
    pub asr: String,
    pub maghrib: String,
    pub isha: String,
}

impl Default for PrayerTimings {
    fn default() -> Self {
        Self {
            imsak: "04:30".to_string(),
            fajr: "04:40".to_string(),
            sunrise: "05:55".to_string(),
            dhuhr: "12:00".to_string(),
            asr: "15:15".to_string(),
            maghrib: "18:00".to_string(),
            isha: "19:10".to_string(),
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(default)]
pub struct PrayerWidgetState {
    pub date_key: String,
    pub location_name: String,
    pub latitude: f64,
    pub longitude: f64,
    pub hijri_date: String,
    pub calculation_method: u32,
    pub source: String,
    pub timings: PrayerTimings,
    pub completed_prayers: Vec<String>,
    pub reminder_enabled: bool,
    pub pre_reminder_minutes: u32,
    pub last_reminded_key: String,
    pub last_reminded_ms: u64,
}

impl Default for PrayerWidgetState {
    fn default() -> Self {
        Self {
            date_key: String::new(),
            location_name: "Jakarta".to_string(),
            latitude: -6.2088,
            longitude: 106.8456,
            hijri_date: String::new(),
            calculation_method: 20,
            source: "calculated".to_string(),
            timings: PrayerTimings::default(),
            completed_prayers: Vec::new(),
            reminder_enabled: true,
            pre_reminder_minutes: 10,
            last_reminded_key: String::new(),
            last_reminded_ms: 0,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq)]
#[serde(default)]
pub struct WeatherWidgetState {
    pub temp_c: f32,
    pub temp_display: String,
    pub weather_code: i32,
    pub location_name: String,
    pub source: String,
    pub updated_at_ms: u64,
}

impl Default for WeatherWidgetState {
    fn default() -> Self {
        Self {
            temp_c: 0.0,
            temp_display: "--°".to_string(),
            weather_code: 0,
            location_name: "Jakarta".to_string(),
            source: "ip".to_string(),
            updated_at_ms: 0,
        }
    }
}
