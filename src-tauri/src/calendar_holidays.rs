use serde::{Deserialize, Serialize};
use serde_json::Value;
use std::collections::{HashMap, HashSet};
use std::io::Read;
use std::sync::{Mutex, OnceLock};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

const MAX_ICS_BYTES: u64 = 4 * 1024 * 1024;
const ICS_CACHE_TTL_SECS: u64 = 600;
const DISK_HOLIDAY_TTL_SECS: u64 = 30 * 24 * 3600;

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct CalendarEntryDto {
    pub year: i32,
    pub month: u32,
    pub day: u32,
    pub date: String,
    pub title: String,
    pub kind: String, // "national" | "international" | "google"
    pub time: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct MiniCalendarPayload {
    pub year: i32,
    pub month: u32,
    pub country_code: String,
    pub country_name: String,
    pub google_connected: bool,
    pub entries: Vec<CalendarEntryDto>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
struct CachedHolidayRecord {
    date: String,
    local_name: String,
    name: String,
}

#[derive(Debug, Clone)]
struct CachedIcsText {
    url: String,
    text: String,
    fetched_at: Instant,
}

static HOLIDAY_MEM_CACHE: OnceLock<Mutex<HashMap<(String, i32), Vec<CachedHolidayRecord>>>> =
    OnceLock::new();
static ICS_TEXT_CACHE: OnceLock<Mutex<Option<CachedIcsText>>> = OnceLock::new();

pub fn invalidate_ical_cache() {
    if let Some(slot) = ICS_TEXT_CACHE.get() {
        *slot.lock().unwrap_or_else(|e| e.into_inner()) = None;
    }
}

fn parse_iso_ymd(s: &str) -> Option<(i32, u32, u32)> {
    let mut parts = s.trim().split('-');
    let y: i32 = parts.next()?.parse().ok()?;
    let m: u32 = parts.next()?.parse().ok()?;
    let d: u32 = parts.next()?.get(..2).unwrap_or("").parse().ok()?;
    if !(1..=12).contains(&m) || !(1..=31).contains(&d) {
        return None;
    }
    Some((y, m, d))
}

fn holiday_disk_cache_path(cc: &str, year: i32) -> std::path::PathBuf {
    gili_widgets::config::gili_data_dir().join(format!(
        "holidays_{}_{}.json",
        cc.to_ascii_uppercase(),
        year
    ))
}

fn load_disk_holidays(cc: &str, year: i32) -> Option<Vec<CachedHolidayRecord>> {
    let path = holiday_disk_cache_path(cc, year);
    let meta = std::fs::metadata(&path).ok()?;
    let modified = meta.modified().ok()?;
    let age = SystemTime::now()
        .duration_since(modified)
        .unwrap_or(Duration::from_secs(0));
    if age.as_secs() > DISK_HOLIDAY_TTL_SECS {
        return None;
    }
    let raw = std::fs::read_to_string(&path).ok()?;
    serde_json::from_str::<Vec<CachedHolidayRecord>>(&raw).ok()
}

fn save_disk_holidays(cc: &str, year: i32, records: &[CachedHolidayRecord]) {
    let path = holiday_disk_cache_path(cc, year);
    if let Some(parent) = path.parent() {
        let _ = std::fs::create_dir_all(parent);
    }
    if let Ok(json) = serde_json::to_string(records) {
        let _ = std::fs::write(&path, json);
    }
}

fn fetch_nager_holidays(cc: &str, year: i32) -> Option<Vec<CachedHolidayRecord>> {
    let url = format!(
        "https://date.nager.at/api/v3/PublicHolidays/{}/{}",
        year,
        cc.to_ascii_uppercase()
    );
    let resp = ureq::get(&url)
        .set("User-Agent", "GiliNotch/5.4")
        .timeout(Duration::from_secs(4))
        .call()
        .ok()?;
    if resp.status() != 200 {
        return None;
    }
    let raw = resp.into_string().ok()?;
    let arr = serde_json::from_str::<Vec<Value>>(&raw).ok()?;
    let mut out = Vec::with_capacity(arr.len());
    for item in arr {
        let Some(date) = item.get("date").and_then(|v| v.as_str()) else {
            continue;
        };
        let local_name = item
            .get("localName")
            .and_then(|v| v.as_str())
            .unwrap_or("")
            .trim()
            .to_string();
        let name = item
            .get("name")
            .and_then(|v| v.as_str())
            .unwrap_or(&local_name)
            .trim()
            .to_string();
        if !name.is_empty() || !local_name.is_empty() {
            out.push(CachedHolidayRecord {
                date: date.to_string(),
                local_name: if local_name.is_empty() {
                    name.clone()
                } else {
                    local_name.clone()
                },
                name: if name.is_empty() { local_name } else { name },
            });
        }
    }
    Some(out)
}

fn load_skb3_id_holidays(year: i32) -> Vec<CachedHolidayRecord> {
    let path = gili_widgets::config::gili_data_dir().join("skb3menteri_holidays.json");
    let Ok(raw) = std::fs::read_to_string(&path) else {
        return Vec::new();
    };
    let Ok(val) = serde_json::from_str::<Value>(&raw) else {
        return Vec::new();
    };
    let Some(entries) = val.get("entries").and_then(|v| v.as_array()) else {
        return Vec::new();
    };
    let prefix = format!("{:04}-", year);
    let mut out = Vec::new();
    for e in entries {
        let date = e.get("date").and_then(|v| v.as_str()).unwrap_or("");
        if !date.starts_with(&prefix) {
            continue;
        }
        let name = e
            .get("name")
            .or_else(|| e.get("title"))
            .and_then(|v| v.as_str())
            .unwrap_or("")
            .trim();
        if !name.is_empty() {
            out.push(CachedHolidayRecord {
                date: date.to_string(),
                local_name: name.to_string(),
                name: name.to_string(),
            });
        }
    }
    out
}

fn fallback_national_holidays(cc: &str, year: i32, is_id: bool) -> Vec<CachedHolidayRecord> {
    let fixed: Vec<(u32, u32, &str, &str)> = match cc {
        "ID" => vec![
            (1, 1, "Tahun Baru Masehi", "New Year's Day"),
            (5, 1, "Hari Buruh Internasional", "International Workers' Day"),
            (6, 1, "Hari Lahir Pancasila", "Pancasila Day"),
            (8, 17, "Hari Kemerdekaan RI", "Independence Day"),
            (12, 25, "Hari Raya Natal", "Christmas Day"),
        ],
        "US" => vec![
            (1, 1, "New Year's Day", "New Year's Day"),
            (6, 19, "Juneteenth", "Juneteenth"),
            (7, 4, "Independence Day", "Independence Day"),
            (11, 11, "Veterans Day", "Veterans Day"),
            (12, 25, "Christmas Day", "Christmas Day"),
        ],
        "MY" => vec![
            (1, 1, "New Year's Day", "New Year's Day"),
            (5, 1, "Labour Day", "Labour Day"),
            (8, 31, "Hari Kebangsaan", "National Day"),
            (9, 16, "Hari Malaysia", "Malaysia Day"),
            (12, 25, "Christmas Day", "Christmas Day"),
        ],
        "SG" => vec![
            (1, 1, "New Year's Day", "New Year's Day"),
            (5, 1, "Labour Day", "Labour Day"),
            (8, 9, "National Day", "National Day"),
            (12, 25, "Christmas Day", "Christmas Day"),
        ],
        "JP" => vec![
            (1, 1, "New Year's Day", "New Year's Day"),
            (2, 11, "National Foundation Day", "National Foundation Day"),
            (2, 23, "Emperor's Birthday", "Emperor's Birthday"),
            (4, 29, "Showa Day", "Showa Day"),
            (5, 3, "Constitution Day", "Constitution Day"),
            (5, 5, "Children's Day", "Children's Day"),
            (11, 3, "Culture Day", "Culture Day"),
            (11, 23, "Labour Thanksgiving", "Labour Thanksgiving"),
        ],
        "GB" => vec![
            (1, 1, "New Year's Day", "New Year's Day"),
            (12, 25, "Christmas Day", "Christmas Day"),
            (12, 26, "Boxing Day", "Boxing Day"),
        ],
        _ => vec![
            (1, 1, if is_id { "Tahun Baru" } else { "New Year's Day" }, "New Year's Day"),
            (5, 1, if is_id { "Hari Buruh" } else { "Labour Day" }, "Labour Day"),
            (12, 25, if is_id { "Hari Natal" } else { "Christmas Day" }, "Christmas Day"),
        ],
    };
    fixed
        .into_iter()
        .map(|(m, d, local, en)| CachedHolidayRecord {
            date: format!("{:04}-{:02}-{:02}", year, m, d),
            local_name: local.to_string(),
            name: en.to_string(),
        })
        .collect()
}

fn international_observances(year: i32, month: u32, is_id: bool) -> Vec<CalendarEntryDto> {
    const ITEMS: &[(u32, u32, &str, &str)] = &[
        (1, 1, "Tahun Baru Masehi", "New Year's Day"),
        (2, 14, "Hari Kasih Sayang", "Valentine's Day"),
        (3, 8, "Hari Perempuan Internasional", "International Women's Day"),
        (3, 22, "Hari Air Sedunia", "World Water Day"),
        (4, 7, "Hari Kesehatan Sedunia", "World Health Day"),
        (4, 22, "Hari Bumi", "Earth Day"),
        (5, 1, "Hari Buruh Internasional", "International Workers' Day"),
        (6, 5, "Hari Lingkungan Hidup Sedunia", "World Environment Day"),
        (8, 12, "Hari Pemuda Internasional", "International Youth Day"),
        (9, 21, "Hari Perdamaian Internasional", "International Day of Peace"),
        (10, 10, "Hari Kesehatan Mental Sedunia", "World Mental Health Day"),
        (10, 24, "Hari Perserikatan Bangsa-Bangsa", "United Nations Day"),
        (11, 20, "Hari Anak Sedunia", "World Children's Day"),
        (12, 10, "Hari Hak Asasi Manusia", "Human Rights Day"),
        (12, 25, "Hari Natal", "Christmas Day"),
    ];
    ITEMS
        .iter()
        .filter(|(m, _, _, _)| *m == month)
        .map(|(m, d, id_title, en_title)| CalendarEntryDto {
            year,
            month: *m,
            day: *d,
            date: format!("{:04}-{:02}-{:02}", year, m, d),
            title: if is_id { *id_title } else { *en_title }.to_string(),
            kind: "international".to_string(),
            time: String::new(),
        })
        .collect()
}

fn get_national_holidays_for_year(cc: &str, year: i32, is_id: bool, allow_network: bool) -> Vec<CachedHolidayRecord> {
    let cc_upper = cc.trim().to_ascii_uppercase();
    let cc_clean = if cc_upper.len() == 2 { cc_upper } else { "ID".to_string() };
    let cache = HOLIDAY_MEM_CACHE.get_or_init(|| Mutex::new(HashMap::new()));
    if let Some(hit) = cache
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .get(&(cc_clean.clone(), year))
        .cloned()
    {
        return hit;
    }

    let mut records = load_disk_holidays(&cc_clean, year).unwrap_or_default();
    if records.is_empty() && allow_network {
        if let Some(fetched) = fetch_nager_holidays(&cc_clean, year) {
            if !fetched.is_empty() {
                save_disk_holidays(&cc_clean, year, &fetched);
                records = fetched;
            }
        }
    }

    if cc_clean == "ID" {
        let skb = load_skb3_id_holidays(year);
        let mut seen_dates: HashSet<String> = records.iter().map(|r| r.date.clone()).collect();
        for item in skb {
            if seen_dates.insert(item.date.clone()) {
                records.push(item);
            }
        }
    }

    if records.is_empty() {
        records = fallback_national_holidays(&cc_clean, year, is_id);
    }

    if allow_network || !records.is_empty() {
        cache
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .insert((cc_clean, year), records.clone());
    }
    records
}

fn load_google_ical_events_for_month(
    year: i32,
    month: u32,
    allow_network: bool,
) -> (bool, Vec<CalendarEntryDto>) {
    let Some(raw_url) = crate::desktop_widgets_bridge::read_generic_credential(
        gili_widgets::providers::ical_provider::ICAL_CRED_TARGET,
    ) else {
        return (false, Vec::new());
    };
    let Ok(url) = gili_widgets::providers::ical_provider::validate_ical_url(&raw_url) else {
        return (true, Vec::new());
    };

    let slot = ICS_TEXT_CACHE.get_or_init(|| Mutex::new(None));
    let cached_text = {
        let guard = slot.lock().unwrap_or_else(|e| e.into_inner());
        guard
            .as_ref()
            .filter(|c| c.url == url && c.fetched_at.elapsed().as_secs() < ICS_CACHE_TTL_SECS)
            .map(|c| c.text.clone())
    };

    let ics_text = match cached_text {
        Some(t) => Some(t),
        None if allow_network => {
            let fetched = ureq::get(&url)
                .set("User-Agent", "GiliNotch/5.4")
                .timeout(Duration::from_secs(6))
                .call()
                .ok()
                .and_then(|resp| {
                    let mut buf = String::new();
                    resp.into_reader()
                        .take(MAX_ICS_BYTES)
                        .read_to_string(&mut buf)
                        .ok()?;
                    Some(buf)
                });
            if let Some(ref text) = fetched {
                *slot.lock().unwrap_or_else(|e| e.into_inner()) = Some(CachedIcsText {
                    url: url.clone(),
                    text: text.clone(),
                    fetched_at: Instant::now(),
                });
            }
            fetched
        }
        None => None,
    };

    let Some(text) = ics_text else {
        return (true, Vec::new());
    };

    let tz_mins = crate::desktop_widgets_bridge::local_tz_offset_minutes();
    let month_start = gili_widgets::providers::ical_provider::days_from_civil(year, month, 1);
    let dim = gili_widgets::widgets::group_a::days_in_month(year, month);
    let month_end = gili_widgets::providers::ical_provider::days_from_civil(year, month, dim);
    let agenda = gili_widgets::providers::ical_provider::parse_ics_events_in_window(
        &text,
        month_start,
        month_end,
        tz_mins,
        256,
    );
    let mut out = Vec::new();
    for ev in agenda {
        let Some(ref dk) = ev.date_key else { continue };
        let Some((ey, em, ed)) = parse_iso_ymd(dk) else {
            continue;
        };
        if ey == year && em == month {
            out.push(CalendarEntryDto {
                year: ey,
                month: em,
                day: ed,
                date: dk.clone(),
                title: ev.title,
                kind: "google".to_string(),
                time: ev.time,
            });
        }
    }
    (true, out)
}

fn load_local_gili_events_for_month(year: i32, month: u32) -> Vec<CalendarEntryDto> {
    let stores = crate::native_stores::get_stores_snapshot();
    let tz_offset_secs = (gili_widgets::widgets::local_utc_offset_hours() * 3600.0).round() as i64;
    let mut out = Vec::new();
    let Some(items) = stores
        .todos
        .as_array()
        .or_else(|| stores.todos.get("items").and_then(|v| v.as_array()))
    else {
        return out;
    };
    for item in items {
        if item.get("completed").and_then(|v| v.as_bool()).unwrap_or(false) {
            continue;
        }
        let title = item
            .get("text")
            .or_else(|| item.get("title"))
            .and_then(|v| v.as_str())
            .unwrap_or("")
            .trim();
        if title.is_empty() {
            continue;
        }
        let mut ymd_time: Option<(i32, u32, u32, String)> = None;
        if let Some(due_ms) = item
            .get("dueAtMs")
            .or_else(|| item.get("due_at_ms"))
            .and_then(|v| v.as_i64())
            .filter(|&ms| ms > 0)
        {
            let local_secs = (due_ms / 1000) + tz_offset_secs;
            let day_serial = local_secs.div_euclid(86400);
            let rem_secs = local_secs.rem_euclid(86400);
            let (ey, em, ed) = gili_widgets::providers::ical_provider::civil_from_days(day_serial);
            let hh = rem_secs / 3600;
            let mm = (rem_secs % 3600) / 60;
            let time_s = if hh == 0 && mm == 0 {
                "all_day".to_string()
            } else {
                format!("{hh:02}:{mm:02}")
            };
            ymd_time = Some((ey, em, ed, time_s));
        } else if let Some(due_str) = item
            .get("dueDate")
            .or_else(|| item.get("due_date"))
            .or_else(|| item.get("deadline"))
            .and_then(|v| v.as_str())
        {
            if let Some((ey, em, ed)) = parse_iso_ymd(due_str) {
                let time_s = item
                    .get("dueTime")
                    .or_else(|| item.get("due_time"))
                    .and_then(|v| v.as_str())
                    .unwrap_or("all_day")
                    .to_string();
                ymd_time = Some((ey, em, ed, time_s));
            }
        }
        if let Some((ey, em, ed, time)) = ymd_time {
            if ey == year && em == month {
                out.push(CalendarEntryDto {
                    year: ey,
                    month: em,
                    day: ed,
                    date: format!("{ey:04}-{em:02}-{ed:02}"),
                    title: title.to_string(),
                    kind: "local".to_string(),
                    time,
                });
            }
        }
    }
    out
}

pub fn build_mini_calendar_payload(year: i32, month: u32) -> MiniCalendarPayload {
    let safe_month = month.clamp(1, 12);
    let is_id = crate::native_settings_sync::is_language_id();
    let (country_code, country_name) = crate::native_background_services::resolve_geo_country_now();

    let national_raw = get_national_holidays_for_year(&country_code, year, is_id, true);
    let mut entries: Vec<CalendarEntryDto> = Vec::new();
    let mut national_dates: HashSet<String> = HashSet::new();

    for rec in national_raw {
        let Some((ry, rm, rd)) = parse_iso_ymd(&rec.date) else {
            continue;
        };
        if ry != year || rm != safe_month {
            continue;
        }
        let title = if is_id && country_code == "ID" {
            rec.local_name.clone()
        } else if !rec.name.is_empty() {
            rec.name.clone()
        } else {
            rec.local_name.clone()
        };
        national_dates.insert(rec.date.clone());
        entries.push(CalendarEntryDto {
            year: ry,
            month: rm,
            day: rd,
            date: rec.date,
            title,
            kind: "national".to_string(),
            time: String::new(),
        });
    }

    for obs in international_observances(year, safe_month, is_id) {
        if !national_dates.contains(&obs.date) {
            entries.push(obs);
        }
    }

    let (google_connected, g_events) = load_google_ical_events_for_month(year, safe_month, true);
    entries.extend(g_events);
    entries.extend(load_local_gili_events_for_month(year, safe_month));

    entries.sort_by(|a, b| {
        let kind_rank = |k: &str| match k {
            "google" => 0u8,
            "local" => 1u8,
            "national" => 2u8,
            _ => 3u8,
        };
        a.day
            .cmp(&b.day)
            .then_with(|| kind_rank(&a.kind).cmp(&kind_rank(&b.kind)))
            .then_with(|| a.time.cmp(&b.time))
            .then_with(|| a.title.cmp(&b.title))
    });

    MiniCalendarPayload {
        year,
        month: safe_month,
        country_code,
        country_name,
        google_connected,
        entries,
    }
}

pub fn build_mini_calendar_payload_current() -> MiniCalendarPayload {
    let (year, month, _, _, _, _, _) = gili_widgets::widgets::local_datetime_parts();
    build_mini_calendar_payload(year, month)
}

/// Fast non-blocking lookup for the Taskbar `kalender_mini` pill secondary line
/// (checks cached Google Calendar events first, then cached country-specific national holidays).
pub fn next_cached_calendar_pill_label(is_id: bool) -> String {
    let (year, month, day, _, _, _, _) = gili_widgets::widgets::local_datetime_parts();
    let today_serial = gili_widgets::providers::ical_provider::days_from_civil(year, month, day);

    // 1. Check cached Google Calendar events within 14 days (including across month boundary)
    let (next_year, next_month) = if month >= 12 { (year + 1, 1) } else { (year, month + 1) };
    let (_, mut g_events) = load_google_ical_events_for_month(year, month, false);
    let (_, next_g_events) = load_google_ical_events_for_month(next_year, next_month, false);
    g_events.extend(next_g_events);
    let mut best_g: Option<(i64, String, String)> = None;
    for ev in g_events {
        let s = gili_widgets::providers::ical_provider::days_from_civil(ev.year, ev.month, ev.day);
        let diff = s - today_serial;
        if (0..=14).contains(&diff) {
            let better = match &best_g {
                None => true,
                Some((bd, bt, _)) => diff < *bd || (diff == *bd && ev.time < *bt),
            };
            if better {
                best_g = Some((diff, ev.time, ev.title));
            }
        }
    }
    if let Some((diff, time, title)) = best_g {
        let short: String = title.chars().take(16).collect();
        return if diff == 0 {
            if !time.is_empty() && time != "all_day" {
                format!("{} {}", time, short)
            } else if is_id {
                format!("Hari ini · {}", short)
            } else {
                format!("Today · {}", short)
            }
        } else if diff == 1 {
            if is_id {
                format!("Besok · {}", short)
            } else {
                format!("Tomorrow · {}", short)
            }
        } else if is_id {
            format!("{}h · {}", diff, short)
        } else {
            format!("{}d · {}", diff, short)
        };
    }

    // 2. Check cached country-specific national holidays (current year + next year)
    let (cc, _) = crate::native_background_services::get_cached_geo_country();
    let mut best_h: Option<(i64, String)> = None;
    for yr in [year, year + 1] {
        for rec in get_national_holidays_for_year(&cc, yr, is_id, false) {
            let Some((ry, rm, rd)) = parse_iso_ymd(&rec.date) else {
                continue;
            };
            let s = gili_widgets::providers::ical_provider::days_from_civil(ry, rm, rd);
            let diff = s - today_serial;
            if (0..=90).contains(&diff) {
                if best_h.as_ref().map(|(bd, _)| diff < *bd).unwrap_or(true) {
                    let title = if is_id && cc == "ID" {
                        rec.local_name
                    } else if !rec.name.is_empty() {
                        rec.name
                    } else {
                        rec.local_name
                    };
                    best_h = Some((diff, title));
                }
            }
        }
    }
    if let Some((diff, title)) = best_h {
        let short: String = title.chars().take(15).collect();
        return if diff == 0 {
            short
        } else if diff == 1 {
            if is_id {
                format!("Besok · {}", short)
            } else {
                format!("Tomorrow · {}", short)
            }
        } else if is_id {
            format!("{}h ke {}", diff, short)
        } else {
            format!("{}d to {}", diff, short)
        };
    }

    let _ = UNIX_EPOCH;
    String::new()
}
