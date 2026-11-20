use super::{
    mutate_state, AppearanceWidgetState, PrayerTimings, TabsWidgetState, WidgetStateSnapshot,
};

pub fn tick_pomodoro(now_ms: u64) -> Option<String> {
    let mut completed_mode: Option<String> = None;
    let mut should_persist = false;
    let mut should_notify = false;

    mutate_state(false, false, |state, _| {
        let p = &mut state.pomodoro;
        if !p.running {
            return;
        }
        if p.last_tick_ms == 0 {
            p.last_tick_ms = now_ms;
            return;
        }
        if now_ms <= p.last_tick_ms {
            return;
        }
        let elapsed = (now_ms - p.last_tick_ms) / 1000;
        if elapsed == 0 {
            return;
        }
        p.last_tick_ms += elapsed * 1000;
        p.remaining_sec = p.remaining_sec.saturating_sub(elapsed as u32);
        should_notify = true;

        if p.remaining_sec == 0 {
            let finished = p.mode.clone();
            completed_mode = Some(finished.clone());
            if finished == "focus" {
                p.completed_sessions += 1;
                p.focus_minutes_today += p.focus_minutes;
            }
            let next_mode = if finished == "focus" {
                let cycle = p.sessions_per_cycle.max(1);
                if p.completed_sessions % cycle == 0 {
                    "long_break"
                } else {
                    "short_break"
                }
            } else {
                "focus"
            };
            p.mode = next_mode.to_string();
            p.remaining_sec = match next_mode {
                "short_break" => p.short_break_minutes.max(1) * 60,
                "long_break" => p.long_break_minutes.max(1) * 60,
                _ => p.focus_minutes.max(1) * 60,
            };
            p.running = p.auto_start_next;
            p.last_tick_ms = if p.auto_start_next { now_ms } else { 0 };
            should_persist = true;
        }
    });

    if should_persist {
        super::persist_snapshot(&super::get_widget_state_snapshot());
    }
    if should_notify {
        super::notify_listeners();
    }
    completed_mode
}

pub fn update_weather_cache(
    temp_c: f32,
    weather_code: i32,
    location_name: &str,
    source: &str,
) -> WidgetStateSnapshot {
    mutate_state(true, true, |state, ts| {
        state.weather.temp_c = temp_c;
        state.weather.temp_display = format!("{}°", temp_c.round() as i32);
        state.weather.weather_code = weather_code;
        state.weather.location_name = location_name.to_string();
        state.weather.source = source.to_string();
        state.weather.updated_at_ms = ts;
        state.clone()
    })
}

pub fn update_prayer_schedule(
    date_key: &str,
    location_name: &str,
    latitude: f64,
    longitude: f64,
    hijri_date: &str,
    calculation_method: u32,
    source: &str,
    timings: PrayerTimings,
) -> WidgetStateSnapshot {
    mutate_state(true, true, |state, _| {
        if state.prayer.date_key != date_key {
            state.prayer.completed_prayers.clear();
        }
        state.prayer.date_key = date_key.to_string();
        state.prayer.location_name = location_name.to_string();
        state.prayer.latitude = latitude;
        state.prayer.longitude = longitude;
        state.prayer.hijri_date = hijri_date.to_string();
        state.prayer.calculation_method = calculation_method;
        state.prayer.source = source.to_string();
        state.prayer.timings = timings;
        state.clone()
    })
}

pub fn update_appearance(appearance: AppearanceWidgetState) -> WidgetStateSnapshot {
    mutate_state(true, true, |state, _| {
        state.appearance = appearance;
        state.clone()
    })
}

pub fn update_tabs(tabs: TabsWidgetState) -> WidgetStateSnapshot {
    mutate_state(true, true, |state, _| {
        state.tabs = tabs;
        state.clone()
    })
}

pub fn set_language(lang: &str) -> WidgetStateSnapshot {
    let normalized = if lang.eq_ignore_ascii_case("en") { "en" } else { "id" };
    mutate_state(true, true, |state, _| {
        state.language = normalized.to_string();
        state.clone()
    })
}

pub fn set_water_reminder_enabled(enabled: bool) -> WidgetStateSnapshot {
    mutate_state(true, true, |state, _| {
        state.water.reminder_enabled = enabled;
        state.clone()
    })
}

pub fn mark_water_reminded(now_ms: u64) -> WidgetStateSnapshot {
    mutate_state(true, true, |state, _| {
        state.water.last_reminded_ms = now_ms;
        state.clone()
    })
}

pub fn mark_prayer_reminded(reminded_key: &str, now_ms: u64) -> WidgetStateSnapshot {
    mutate_state(true, true, |state, _| {
        state.prayer.last_reminded_key = reminded_key.to_string();
        state.prayer.last_reminded_ms = now_ms;
        state.clone()
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_tick_pomodoro_completion_and_services() {
        let _g = super::super::TEST_GUARD.lock().unwrap();
        super::super::reset_state_for_test();

        super::super::mutate_state(false, false, |s, _| {
            s.pomodoro.running = true;
            s.pomodoro.remaining_sec = 2;
            s.pomodoro.last_tick_ms = 1_000;
        });
        assert_eq!(tick_pomodoro(2_000), None);
        assert_eq!(super::super::get_widget_state_snapshot().pomodoro.remaining_sec, 1);

        assert_eq!(tick_pomodoro(3_000), Some("focus".to_string()));
        let after = super::super::get_widget_state_snapshot();
        assert_eq!(after.pomodoro.mode, "short_break");
        assert_eq!(after.pomodoro.completed_sessions, 1);
        assert!(!after.pomodoro.running);

        let w = update_weather_cache(29.6, 2, "Bandung", "gps");
        assert_eq!(w.weather.temp_display, "30°");
        assert_eq!(w.weather.location_name, "Bandung");

        let r = mark_prayer_reminded("2026-11-20:Fajr:adzan", 99_000);
        assert_eq!(r.prayer.last_reminded_key, "2026-11-20:Fajr:adzan");
        assert_eq!(mark_water_reminded(88_000).water.last_reminded_ms, 88_000);
    }
}
