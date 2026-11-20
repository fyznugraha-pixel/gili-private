use std::time::{Duration, SystemTime, UNIX_EPOCH};

use serde_json::Value;

use crate::widget_state::get_widget_state_snapshot;
use crate::widget_state::more_types::PrayerTimings;
use crate::widget_state::service_updates::{update_prayer_schedule, update_weather_cache};

#[repr(C)]
#[derive(Default, Clone, Copy)]
struct SystemTimeWin {
    w_year: u16, w_month: u16, w_day_of_week: u16, w_day: u16,
    w_hour: u16, w_minute: u16, w_second: u16, w_milliseconds: u16,
}

#[link(name = "kernel32")]
extern "system" {
    fn GetLocalTime(lp_system_time: *mut SystemTimeWin);
    fn GetSystemTime(lp_system_time: *mut SystemTimeWin);
}

#[derive(Debug, Clone, Copy)]
pub struct LocalClock {
    pub year: i32,
    pub month: u32,
    pub day: u32,
    pub hour: u32,
    pub minute: u32,
    pub tz_offset_hours: f64,
}

impl LocalClock {
    pub fn date_key(self) -> String { format!("{:04}-{:02}-{:02}", self.year, self.month, self.day) }
    pub fn minutes_of_day(self) -> u32 { self.hour * 60 + self.minute }
}

fn days_from_civil(y: i32, m: u32, d: u32) -> i64 {
    let y = y as i64 - if m <= 2 { 1 } else { 0 };
    let (era, yoe) = (y.div_euclid(400), y.rem_euclid(400));
    let doy = (153 * (m as i64 + if m > 2 { -3 } else { 9 }) + 2) / 5 + d as i64 - 1;
    era * 146097 + (yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468
}

pub fn now_epoch_ms() -> u64 {
    SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis() as u64).unwrap_or(0)
}

pub fn current_local_clock() -> LocalClock {
    let (mut l, mut u) = (SystemTimeWin::default(), SystemTimeWin::default());
    unsafe { GetLocalTime(&mut l); GetSystemTime(&mut u); }
    let lm = days_from_civil(l.w_year as i32, l.w_month as u32, l.w_day as u32) * 1440 + l.w_hour as i64 * 60 + l.w_minute as i64;
    let um = days_from_civil(u.w_year as i32, u.w_month as u32, u.w_day as u32) * 1440 + u.w_hour as i64 * 60 + u.w_minute as i64;
    LocalClock {
        year: l.w_year as i32, month: l.w_month as u32, day: l.w_day as u32,
        hour: l.w_hour as u32, minute: l.w_minute as u32, tz_offset_hours: (lm - um) as f64 / 60.0,
    }
}

pub fn compute_offline_kemenag_timings(
    year: i32, month: u32, day: u32, lat: f64, lon: f64, tz_offset_hours: f64, method: u32,
) -> PrayerTimings {
    let doy = (days_from_civil(year, month, day) - days_from_civil(year, 1, 1) + 1) as f64;
    let g = (2.0 * std::f64::consts::PI / 365.0) * (doy - 0.5);
    let eq = 229.18 * (0.000075 + 0.001868 * g.cos() - 0.032077 * g.sin() - 0.014615 * (2.0 * g).cos() - 0.040849 * (2.0 * g).sin());
    let decl = 0.006918 - 0.399912 * g.cos() + 0.070257 * g.sin() - 0.006758 * (2.0 * g).cos() + 0.000907 * (2.0 * g).sin() - 0.002697 * (3.0 * g).cos() + 0.00148 * (3.0 * g).sin();
    let noon = 12.0 + tz_offset_hours - lon / 15.0 - eq / 60.0;
    let lat_r = lat.to_radians();
    let ha = |alt: f64| -> f64 {
        ((alt.to_radians().sin() - lat_r.sin() * decl.sin()) / (lat_r.cos() * decl.cos())).clamp(-1.0, 1.0).acos().to_degrees() / 15.0
    };
    let asr_alt = (1.0 / (1.0 + (lat_r - decl).abs().tan())).atan().to_degrees();
    let fajr_alt = if method == 3 { -18.0 } else if method == 4 { -18.5 } else { -20.0 };
    let isha_alt = if method == 3 { -17.0 } else { -18.0 };
    let iht = if method == 20 { 2.0 / 60.0 } else { 0.0 };
    let fmt = |h: f64| -> String {
        let m = (h.rem_euclid(24.0) * 60.0).round() as u32;
        format!("{:02}:{:02}", (m / 60) % 24, m % 60)
    };
    let fajr = noon - ha(fajr_alt) + iht;
    let maghrib = noon + ha(-0.833) + iht;
    let isha = if method == 4 { maghrib + 1.5 } else { noon + ha(isha_alt) + iht };
    PrayerTimings {
        imsak: fmt(fajr - 10.0 / 60.0), fajr: fmt(fajr), sunrise: fmt(noon - ha(-0.833)),
        dhuhr: fmt(noon + iht), asr: fmt(noon + ha(asr_alt) + iht), maghrib: fmt(maghrib), isha: fmt(isha),
    }
}

fn clean_hhmm(raw: Option<&str>, fb: &str) -> String {
    if let Some((h, m)) = raw.and_then(|s| s.split_whitespace().next()).and_then(|t| t.trim().split_once(':')) {
        if let (Ok(hv), Ok(mv)) = (h.parse::<u32>(), m.get(..2).unwrap_or(m).parse::<u32>()) {
            if hv < 24 && mv < 60 { return format!("{hv:02}:{mv:02}"); }
        }
    }
    fb.into()
}

pub(crate) fn parse_open_meteo_json(json_str: &str) -> Option<(f32, i32)> {
    let v: Value = serde_json::from_str(json_str).ok()?;
    let cur = v.get("current").or_else(|| v.get("current_weather"))?;
    let temp = cur.get("temperature_2m").or_else(|| cur.get("temperature"))?.as_f64()? as f32;
    let mut code = cur.get("weather_code").or_else(|| cur.get("weathercode")).and_then(|c| c.as_i64()).unwrap_or(0) as i32;
    if code == 51 && cur.get("precipitation").and_then(|p| p.as_f64()).unwrap_or(0.0) < 0.25 { code = 2; }
    Some((temp, code))
}

pub(crate) fn parse_aladhan_json(json_str: &str, fb: &PrayerTimings) -> Option<(PrayerTimings, String)> {
    let v: Value = serde_json::from_str(json_str).ok()?;
    let t = v.pointer("/data/timings")?;
    let g = |k: &str| t.get(k).and_then(|x| x.as_str());
    let timings = PrayerTimings {
        imsak: clean_hhmm(g("Imsak"), &fb.imsak), fajr: clean_hhmm(g("Fajr"), &fb.fajr),
        sunrise: clean_hhmm(g("Sunrise"), &fb.sunrise), dhuhr: clean_hhmm(g("Dhuhr"), &fb.dhuhr),
        asr: clean_hhmm(g("Asr"), &fb.asr), maghrib: clean_hhmm(g("Maghrib"), &fb.maghrib), isha: clean_hhmm(g("Isha"), &fb.isha),
    };
    let h = v.pointer("/data/date/hijri");
    let hijri = match (h.and_then(|x| x.get("day")?.as_str()), h.and_then(|x| x.pointer("/month/en")?.as_str()), h.and_then(|x| x.get("year")?.as_str())) {
        (Some(d), Some(m), Some(y)) => format!("{d} {m} {y} H"),
        _ => String::new(),
    };
    Some((timings, hijri))
}

pub fn refresh_weather_and_prayer(on_repaint: fn()) {
    let clock = current_local_clock();
    let pr = get_widget_state_snapshot().prayer;
    let (lat, lon, loc_name, method) = (pr.latitude, pr.longitude, pr.location_name, pr.calculation_method.max(1));
    let agent = ureq::AgentBuilder::new().timeout_connect(Duration::from_secs(5)).timeout_read(Duration::from_secs(8)).build();

    let meteo_url = format!("https://api.open-meteo.com/v1/forecast?latitude={lat}&longitude={lon}&current=temperature_2m,weather_code,precipitation&current_weather=true");
    if let Ok(body) = agent.get(&meteo_url).call().and_then(|r| Ok(r.into_string().unwrap_or_default())) {
        if let Some((temp, code)) = parse_open_meteo_json(&body) { update_weather_cache(temp, code, &loc_name, "open-meteo"); }
    }

    let offline = compute_offline_kemenag_timings(clock.year, clock.month, clock.day, lat, lon, clock.tz_offset_hours, method);
    let aladhan_url = format!("https://api.aladhan.com/v1/timings/{:02}-{:02}-{:04}?latitude={lat}&longitude={lon}&method={method}", clock.day, clock.month, clock.year);
    let (timings, hijri, source) = match agent.get(&aladhan_url).call().ok().and_then(|r| r.into_string().ok()).and_then(|b| parse_aladhan_json(&b, &offline)) {
        Some((t, h)) => (t, h, "aladhan"),
        None => (offline, String::new(), "calculated"),
    };
    update_prayer_schedule(&clock.date_key(), &loc_name, lat, lon, &hijri, method, source, timings);
    on_repaint();
}

pub fn spawn_weather_prayer_loop(on_repaint: fn()) {
    std::thread::Builder::new().name("gili-weather-prayer".into()).spawn(move || {
        let clock = current_local_clock();
        let pr = get_widget_state_snapshot().prayer;
        if pr.date_key != clock.date_key() {
            let offline = compute_offline_kemenag_timings(clock.year, clock.month, clock.day, pr.latitude, pr.longitude, clock.tz_offset_hours, pr.calculation_method);
            update_prayer_schedule(&clock.date_key(), &pr.location_name, pr.latitude, pr.longitude, &pr.hijri_date, pr.calculation_method, "calculated", offline);
            on_repaint();
        }
        loop {
            refresh_weather_and_prayer(on_repaint);
            std::thread::sleep(Duration::from_secs(30 * 60));
        }
    }).ok();
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn offline_kemenag_timings_chronological_and_json_parses() {
        let t = compute_offline_kemenag_timings(2026, 6, 15, -6.2088, 106.8456, 7.0, 20);
        assert!(t.imsak < t.fajr && t.fajr < t.sunrise && t.sunrise < t.dhuhr && t.dhuhr < t.asr && t.asr < t.maghrib && t.maghrib < t.isha);
        let (temp, code) = parse_open_meteo_json(r#"{"current":{"temperature_2m":29.6,"weather_code":51,"precipitation":0.1}}"#).unwrap();
        assert!((temp - 29.6).abs() < 0.01 && code == 2);
        let (pt, hijri) = parse_aladhan_json(r#"{"data":{"timings":{"Imsak":"04:28","Fajr":"04:38 (WIB)","Sunrise":"05:56","Dhuhr":"11:55","Asr":"15:14","Maghrib":"17:52","Isha":"19:03"},"date":{"hijri":{"day":"29","month":{"en":"Dhul Hijjah"},"year":"1447"}}}}"#, &t).unwrap();
        assert_eq!(pt.fajr, "04:38");
        assert_eq!(hijri, "29 Dhul Hijjah 1447 H");
    }
}
