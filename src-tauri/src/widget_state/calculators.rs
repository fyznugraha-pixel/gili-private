use super::more_types::{
    PomodoroWidgetState, PrayerTimings, TodoWidgetItem, WaterWidgetState,
};

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct NextPrayerInfo {
    pub current_prayer: Option<&'static str>,
    pub next_prayer: &'static str,
    pub next_time: String,
    pub minutes_until: u32,
    pub is_tomorrow: bool,
}

pub fn effective_pomodoro_remaining_sec(pomodoro: &PomodoroWidgetState, now_ms: u64) -> u32 {
    if !pomodoro.running || pomodoro.last_tick_ms == 0 || now_ms <= pomodoro.last_tick_ms {
        return pomodoro.remaining_sec;
    }
    let elapsed_sec = ((now_ms - pomodoro.last_tick_ms) / 1000) as u32;
    pomodoro.remaining_sec.saturating_sub(elapsed_sec)
}

pub fn format_mm_ss(total_sec: u32) -> String {
    let mins = total_sec / 60;
    let secs = total_sec % 60;
    format!("{mins:02}:{secs:02}")
}

pub fn count_pending_todos(todos: &[TodoWidgetItem]) -> usize {
    todos.iter().filter(|item| !item.completed).count()
}

pub fn format_water_progress(water: &WaterWidgetState) -> String {
    if water.unit == "oz" {
        let consumed_oz = (water.consumed_ml as f32 / 29.5735).round() as u32;
        let target_oz = (water.daily_target_ml as f32 / 29.5735).round() as u32;
        return format!("{consumed_oz} / {target_oz} oz");
    }
    format!("{} / {} ml", water.consumed_ml, water.daily_target_ml)
}

pub fn parse_hhmm_to_minutes(hhmm: &str) -> Option<u32> {
    let clean = hhmm.split_whitespace().next().unwrap_or("").trim();
    let (h_str, m_str) = clean.split_once(':')?;
    let h: u32 = h_str.parse().ok()?;
    let m: u32 = m_str.get(..2).unwrap_or(m_str).parse().ok()?;
    if h >= 24 || m >= 60 {
        return None;
    }
    Some(h * 60 + m)
}

pub fn compute_next_prayer(timings: &PrayerTimings, current_minutes: u32) -> NextPrayerInfo {
    let ordered = [
        ("Fajr", timings.fajr.as_str()),
        ("Dhuhr", timings.dhuhr.as_str()),
        ("Asr", timings.asr.as_str()),
        ("Maghrib", timings.maghrib.as_str()),
        ("Isha", timings.isha.as_str()),
    ];

    let mut current_prayer: Option<&'static str> = None;
    for (name, time_str) in ordered {
        let Some(p_mins) = parse_hhmm_to_minutes(time_str) else {
            continue;
        };
        if current_minutes >= p_mins {
            current_prayer = Some(name);
        } else {
            return NextPrayerInfo {
                current_prayer,
                next_prayer: name,
                next_time: time_str.to_string(),
                minutes_until: p_mins - current_minutes,
                is_tomorrow: false,
            };
        }
    }

    let fajr_mins = parse_hhmm_to_minutes(&timings.fajr).unwrap_or(4 * 60 + 40);
    let until = 1440u32.saturating_sub(current_minutes) + fajr_mins;
    NextPrayerInfo {
        current_prayer,
        next_prayer: "Fajr",
        next_time: timings.fajr.clone(),
        minutes_until: until,
        is_tomorrow: true,
    }
}

pub fn decode_weather_label(code: i32, lang: &str) -> &'static str {
    let is_en = lang.eq_ignore_ascii_case("en");
    match code {
        0 => if is_en { "Clear" } else { "Cerah" },
        1 | 2 => if is_en { "Partly Cloudy" } else { "Cerah Berawan" },
        3 => if is_en { "Overcast" } else { "Berawan" },
        45 | 48 => if is_en { "Foggy" } else { "Berkabut" },
        51..=57 => if is_en { "Drizzle" } else { "Gerimis" },
        61..=67 => if is_en { "Rain" } else { "Hujan" },
        71..=77 | 85 | 86 => if is_en { "Snow" } else { "Salju" },
        80..=82 => if is_en { "Rain Showers" } else { "Hujan Deras" },
        95..=99 => if is_en { "Thunderstorm" } else { "Badai Petir" },
        _ => if is_en { "Clear" } else { "Cerah" },
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_pomodoro_effective_remaining_and_format() {
        let p = PomodoroWidgetState {
            running: true,
            remaining_sec: 125,
            last_tick_ms: 10_000,
            ..Default::default()
        };
        assert_eq!(effective_pomodoro_remaining_sec(&p, 15_999), 120);
        assert_eq!(effective_pomodoro_remaining_sec(&p, 200_000), 0);
        assert_eq!(format_mm_ss(125), "02:05");
        assert_eq!(format_mm_ss(0), "00:00");
    }

    #[test]
    fn test_todos_and_water_progress() {
        let todos = vec![
            TodoWidgetItem { id: "1".into(), completed: false, ..Default::default() },
            TodoWidgetItem { id: "2".into(), completed: true, ..Default::default() },
            TodoWidgetItem { id: "3".into(), completed: false, ..Default::default() },
        ];
        assert_eq!(count_pending_todos(&todos), 2);

        let w = WaterWidgetState { consumed_ml: 750, daily_target_ml: 3000, ..Default::default() };
        assert_eq!(format_water_progress(&w), "750 / 3000 ml");
    }

    #[test]
    fn test_parse_hhmm_and_next_prayer() {
        assert_eq!(parse_hhmm_to_minutes("04:40"), Some(280));
        assert_eq!(parse_hhmm_to_minutes("18:05 (WIB)"), Some(1085));
        assert_eq!(parse_hhmm_to_minutes("25:00"), None);

        let timings = PrayerTimings::default();
        let noon = compute_next_prayer(&timings, 12 * 60 + 30);
        assert_eq!(noon.current_prayer, Some("Dhuhr"));
        assert_eq!(noon.next_prayer, "Asr");
        assert_eq!(noon.minutes_until, 165);
        assert!(!noon.is_tomorrow);

        let night = compute_next_prayer(&timings, 23 * 60);
        assert_eq!(night.current_prayer, Some("Isha"));
        assert_eq!(night.next_prayer, "Fajr");
        assert!(night.is_tomorrow);
        assert_eq!(night.minutes_until, 60 + 280);
    }

    #[test]
    fn test_decode_weather_label() {
        assert_eq!(decode_weather_label(0, "id"), "Cerah");
        assert_eq!(decode_weather_label(2, "en"), "Partly Cloudy");
        assert_eq!(decode_weather_label(81, "id"), "Hujan Deras");
        assert_eq!(decode_weather_label(95, "en"), "Thunderstorm");
    }
}
