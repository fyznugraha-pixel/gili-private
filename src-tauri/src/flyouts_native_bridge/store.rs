use gili_core::i18n::Language;
use gili_flyouts::popovers::{
    ClassEntry, EventEntry, PrayerTimeEntry, QuickNoteEntry, TextSnippetEntry, TodoEntry,
};
use gili_flyouts::{decode_icon_base64, FlyoutBitmap, FlyoutPlacement};
use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::fs;
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::Duration;
use windows::Win32::Foundation::POINT;
use windows::Win32::Graphics::Gdi::{
    GetMonitorInfoW, MonitorFromPoint, MONITORINFO, MONITOR_DEFAULTTONEAREST,
    MONITOR_DEFAULTTOPRIMARY,
};
use windows::Win32::System::SystemInformation::GetLocalTime;
use windows::Win32::UI::HiDpi::{GetDpiForMonitor, MDT_EFFECTIVE_DPI};

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SavedEvent {
    pub id: String,
    pub title: String,
    pub time: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SavedTodo {
    pub id: String,
    pub text: String,
    pub completed: bool,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SavedNote {
    pub id: String,
    pub text: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SavedClass {
    pub id: String,
    pub subject: String,
    pub room: String,
    pub time: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct SavedSnippet {
    pub id: String,
    pub code: String,
    pub text: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct PersistedPopoversState {
    pub events: Vec<SavedEvent>,
    pub todos: Vec<SavedTodo>,
    pub notes: Vec<SavedNote>,
    pub clipboard: Vec<String>,
    pub drop_files: Vec<String>,
    pub classes: Vec<SavedClass>,
    pub countdown_title: String,
    pub countdown_target: String,
    pub habit_title: String,
    pub habit_count: u32,
    pub habit_checked_date: String,
    pub screen_time_offset_secs: u64,
    pub screen_time_offset_date: String,
    pub launcher_history: Vec<String>,
    pub snippets: Vec<SavedSnippet>,
    pub ambient_preset: usize,
    pub ambient_playing: bool,
    pub ambient_volume_pct: u8,
    pub weather_city: String,
    pub world_clock_pair: usize,
    pub prayer_location: String,
    pub prayer_lat: Option<f64>,
    pub prayer_lon: Option<f64>,
    pub prayer_tz: Option<f64>,
    pub water_intake_ml: u32,
    pub water_target_ml: u32,
    pub water_date: String,
    pub eye_rest_completed: u32,
    pub eye_rest_date: String,
    pub daily_quote_idx: usize,
    pub aqi_city: String,
    pub mood_selected: Option<u8>,
    pub mood_date: String,
    pub module_views: HashMap<String, String>,
}

impl Default for PersistedPopoversState {
    fn default() -> Self {
        Self {
            events: vec![
                SavedEvent {
                    id: "ev1".into(),
                    title: "Team sync".into(),
                    time: "14:00".into(),
                },
                SavedEvent {
                    id: "ev2".into(),
                    title: "Design review".into(),
                    time: "16:30".into(),
                },
            ],
            todos: vec![
                SavedTodo {
                    id: "td1".into(),
                    text: "Review native UI migration".into(),
                    completed: false,
                },
                SavedTodo {
                    id: "td2".into(),
                    text: "Verify multi-DPI scaling".into(),
                    completed: true,
                },
            ],
            notes: vec![SavedNote {
                id: "nt1".into(),
                text: "Quick scratchpad note...".into(),
            }],
            clipboard: Vec::new(),
            drop_files: Vec::new(),
            classes: vec![
                SavedClass {
                    id: "cl1".into(),
                    subject: "Algorithms".into(),
                    room: "R.304".into(),
                    time: "09:30".into(),
                },
                SavedClass {
                    id: "cl2".into(),
                    subject: "Operating Systems".into(),
                    room: "Lab 2".into(),
                    time: "13:00".into(),
                },
            ],
            countdown_title: "Product Launch".into(),
            countdown_target: "2026-12-31".into(),
            habit_title: "Daily Focus".into(),
            habit_count: 0,
            habit_checked_date: String::new(),
            screen_time_offset_secs: 0,
            screen_time_offset_date: String::new(),
            launcher_history: vec!["notepad".into(), "calc".into(), "wt".into()],
            snippets: vec![
                SavedSnippet {
                    id: "sn1".into(),
                    code: "/mail".into(),
                    text: "hello@gili.app".into(),
                },
                SavedSnippet {
                    id: "sn2".into(),
                    code: "/sig".into(),
                    text: "Best regards, Faiz".into(),
                },
            ],
            ambient_preset: 0,
            ambient_playing: false,
            ambient_volume_pct: 55,
            weather_city: "Jakarta".into(),
            world_clock_pair: 0,
            prayer_location: "Jakarta".into(),
            prayer_lat: None,
            prayer_lon: None,
            prayer_tz: None,
            water_intake_ml: 750,
            water_target_ml: 2000,
            water_date: String::new(),
            eye_rest_completed: 0,
            eye_rest_date: String::new(),
            daily_quote_idx: 0,
            aqi_city: "Jakarta".into(),
            mood_selected: None,
            mood_date: String::new(),
            module_views: HashMap::new(),
        }
    }
}

static STORE: OnceLock<Mutex<PersistedPopoversState>> = OnceLock::new();
static DISK_WRITE_LOCK: OnceLock<Mutex<()>> = OnceLock::new();
static ICON_CACHE: OnceLock<Mutex<HashMap<u64, Option<FlyoutBitmap>>>> = OnceLock::new();
static ASYNC_FLUSH_DIRTY: AtomicBool = AtomicBool::new(false);
static ASYNC_FLUSH_ACTIVE: AtomicBool = AtomicBool::new(false);

fn state_file_path() -> PathBuf {
    let base = std::env::var("APPDATA").unwrap_or_else(|_| ".".to_string());
    PathBuf::from(base)
        .join("com.faiz.gili")
        .join("native_popovers_state.json")
}

fn load_from_disk() -> PersistedPopoversState {
    let Ok(raw) = fs::read_to_string(state_file_path()) else {
        return PersistedPopoversState::default();
    };
    serde_json::from_str(&raw).unwrap_or_default()
}

fn save_to_disk(st: &PersistedPopoversState) {
    let disk_lock = DISK_WRITE_LOCK.get_or_init(|| Mutex::new(()));
    let _disk_guard = disk_lock.lock().unwrap_or_else(|e| e.into_inner());
    let path = state_file_path();
    if let Some(parent) = path.parent() {
        let _ = fs::create_dir_all(parent);
    }
    if let Ok(json) = serde_json::to_string_pretty(st) {
        let tmp_path = path.with_extension("json.tmp");
        if fs::write(&tmp_path, &json).is_ok() {
            if fs::rename(&tmp_path, &path).is_err() {
                let _ = fs::write(&path, &json);
                let _ = fs::remove_file(&tmp_path);
            }
        } else {
            let _ = fs::write(&path, &json);
        }
    }
}

pub fn with_store<R>(f: impl FnOnce(&PersistedPopoversState) -> R) -> R {
    let lock = STORE.get_or_init(|| Mutex::new(load_from_disk()));
    let guard = lock.lock().unwrap_or_else(|e| e.into_inner());
    f(&guard)
}

pub fn update_store(f: impl FnOnce(&mut PersistedPopoversState)) {
    let snap = {
        let lock = STORE.get_or_init(|| Mutex::new(load_from_disk()));
        let mut guard = lock.lock().unwrap_or_else(|e| e.into_inner());
        f(&mut guard);
        guard.clone()
    };
    save_to_disk(&snap);
}

pub fn update_store_async(f: impl FnOnce(&mut PersistedPopoversState)) {
    let lock = STORE.get_or_init(|| Mutex::new(load_from_disk()));
    {
        let mut guard = lock.lock().unwrap_or_else(|e| e.into_inner());
        f(&mut guard);
    }
    ASYNC_FLUSH_DIRTY.store(true, Ordering::SeqCst);
    if ASYNC_FLUSH_ACTIVE.swap(true, Ordering::SeqCst) {
        return;
    }
    std::thread::Builder::new()
        .name("gili-popover-store-flush".into())
        .spawn(|| loop {
            std::thread::sleep(Duration::from_millis(160));
            if ASYNC_FLUSH_DIRTY.swap(false, Ordering::SeqCst) {
                let snap = with_store(|st| st.clone());
                save_to_disk(&snap);
            } else {
                ASYNC_FLUSH_ACTIVE.store(false, Ordering::SeqCst);
                if ASYNC_FLUSH_DIRTY.load(Ordering::SeqCst)
                    && !ASYNC_FLUSH_ACTIVE.swap(true, Ordering::SeqCst)
                {
                    continue;
                }
                break;
            }
        })
        .ok();
}

pub fn today_date_key() -> String {
    let st = unsafe { GetLocalTime() };
    format!("{:04}-{:02}-{:02}", st.wYear, st.wMonth, st.wDay)
}

pub fn to_event_entries(saved: &[SavedEvent]) -> Vec<EventEntry> {
    saved
        .iter()
        .map(|e| EventEntry {
            id: e.id.clone(),
            title: e.title.clone(),
            time: e.time.clone(),
        })
        .collect()
}

pub fn to_todo_entries(saved: &[SavedTodo]) -> Vec<TodoEntry> {
    saved
        .iter()
        .map(|t| TodoEntry {
            id: t.id.clone(),
            text: t.text.clone(),
            completed: t.completed,
        })
        .collect()
}

pub fn to_note_entries(saved: &[SavedNote]) -> Vec<QuickNoteEntry> {
    saved
        .iter()
        .map(|n| QuickNoteEntry {
            id: n.id.clone(),
            text: n.text.clone(),
        })
        .collect()
}

pub fn to_class_entries(saved: &[SavedClass]) -> Vec<ClassEntry> {
    saved
        .iter()
        .map(|c| ClassEntry {
            id: c.id.clone(),
            subject: c.subject.clone(),
            room: c.room.clone(),
            time: c.time.clone(),
        })
        .collect()
}

pub fn to_snippet_entries(saved: &[SavedSnippet]) -> Vec<TextSnippetEntry> {
    saved
        .iter()
        .map(|s| TextSnippetEntry {
            id: s.id.clone(),
            code: s.code.clone(),
            text: s.text.clone(),
        })
        .collect()
}

pub fn default_prayer_entries() -> Vec<PrayerTimeEntry> {
    vec![
        PrayerTimeEntry { name_en: "Fajr", name_id: "Subuh", time: "04:36".into() },
        PrayerTimeEntry { name_en: "Dhuhr", name_id: "Dzuhur", time: "11:55".into() },
        PrayerTimeEntry { name_en: "Asr", name_id: "Ashar", time: "15:15".into() },
        PrayerTimeEntry { name_en: "Maghrib", name_id: "Maghrib", time: "17:54".into() },
        PrayerTimeEntry { name_en: "Isha", name_id: "Isya", time: "19:06".into() },
    ]
}

fn fnv1a_64(bytes: &[u8]) -> u64 {
    let mut h: u64 = 0xcbf29ce484222325;
    for &b in bytes {
        h ^= b as u64;
        h = h.wrapping_mul(0x100000001b3);
    }
    h ^ (bytes.len() as u64)
}

pub fn decode_icon_cached(raw: &str) -> Option<FlyoutBitmap> {
    let key = fnv1a_64(raw.as_bytes());
    let cache = ICON_CACHE.get_or_init(|| Mutex::new(HashMap::new()));
    if let Ok(guard) = cache.lock() {
        if let Some(hit) = guard.get(&key) {
            return hit.clone();
        }
    }
    let decoded = decode_icon_base64(raw);
    if let Ok(mut guard) = cache.lock() {
        if guard.len() >= 192 {
            guard.clear();
        }
        guard.insert(key, decoded.clone());
    }
    decoded
}

pub fn days_in_month(year: i32, month: u32) -> u8 {
    match month {
        1 | 3 | 5 | 7 | 8 | 10 | 12 => 31,
        4 | 6 | 9 | 11 => 30,
        2 => {
            let leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
            if leap { 29 } else { 28 }
        }
        _ => 30,
    }
}

fn weekday_sun0(year: i32, month: u32, day: u32) -> usize {
    const T: [i32; 12] = [0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4];
    let y = if month < 3 { year - 1 } else { year };
    ((y + y / 4 - y / 100 + y / 400 + T[(month - 1) as usize] + day as i32) % 7) as usize
}

pub fn build_live_calendar(
    offset_months: i32,
    lang: Language,
) -> (String, String, Vec<(u8, bool, bool)>) {
    build_live_calendar_inner(offset_months, lang, false)
}

pub fn build_live_calendar_mon0(
    offset_months: i32,
    lang: Language,
) -> (String, String, Vec<(u8, bool, bool)>) {
    build_live_calendar_inner(offset_months, lang, true)
}

pub(crate) fn build_calendar_cells_for_month(
    view_y: i32,
    view_m: u32,
    today: Option<(i32, u32, u8)>,
    monday_first: bool,
) -> Vec<(u8, bool, bool)> {
    let sun0 = weekday_sun0(view_y, view_m, 1);
    let first_wd = if monday_first { (sun0 + 6) % 7 } else { sun0 };
    let dim = days_in_month(view_y, view_m);
    let total_m = view_y * 12 + (view_m as i32 - 1);
    let prev_total = total_m - 1;
    let prev_dim = days_in_month(
        prev_total.div_euclid(12),
        (prev_total.rem_euclid(12) + 1) as u32,
    );

    let mut cells = Vec::with_capacity(42);
    for i in 0..first_wd {
        let day = prev_dim.saturating_sub((first_wd - 1 - i) as u8);
        cells.push((day, false, false));
    }
    for d in 1..=dim {
        let is_today = today.is_some_and(|(ty, tm, td)| view_y == ty && view_m == tm && d == td);
        cells.push((d, true, is_today));
    }
    let target_len = if cells.len() <= 35 { 35 } else { 42 };
    let mut next_d = 1u8;
    while cells.len() < target_len {
        cells.push((next_d, false, false));
        next_d += 1;
    }
    cells
}

fn build_live_calendar_inner(
    offset_months: i32,
    lang: Language,
    monday_first: bool,
) -> (String, String, Vec<(u8, bool, bool)>) {
    let months = if lang == Language::Id {
        [
            "Januari", "Februari", "Maret", "April", "Mei", "Juni",
            "Juli", "Agustus", "September", "Oktober", "November", "Desember",
        ]
    } else {
        [
            "January", "February", "March", "April", "May", "June",
            "July", "August", "September", "October", "November", "December",
        ]
    };
    let days = if lang == Language::Id {
        ["Minggu", "Senin", "Selasa", "Rabu", "Kamis", "Jumat", "Sabtu"]
    } else {
        ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"]
    };

    let st = unsafe { GetLocalTime() };
    let today_y = st.wYear as i32;
    let today_m = (st.wMonth as u32).clamp(1, 12);
    let today_d = st.wDay as u8;
    let today_wd = (st.wDayOfWeek as usize).min(6);
    let today_header = format!("{}, {} {}", days[today_wd], months[(today_m - 1) as usize], today_d);

    let total_m = today_y * 12 + (today_m as i32 - 1) + offset_months;
    let view_y = total_m.div_euclid(12);
    let view_m = (total_m.rem_euclid(12) + 1) as u32;
    let month_label = format!("{} {}", months[(view_m - 1) as usize], view_y);
    let cells = build_calendar_cells_for_month(
        view_y,
        view_m,
        Some((today_y, today_m, today_d)),
        monday_first,
    );
    (today_header, month_label, cells)
}

pub fn compute_day_progress_snapshot(lang: Language) -> (f32, u32, u32, String, u32, u32, i32, u32, u32) {
    let months = if lang == Language::Id {
        ["Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des"]
    } else {
        ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"]
    };
    let st = unsafe { GetLocalTime() };
    let mins_passed = st.wHour as u32 * 60 + st.wMinute as u32;
    let day_pct = ((mins_passed as f32 / 1440.0) * 100.0).clamp(0.0, 100.0);
    let left = 1440u32.saturating_sub(mins_passed);
    let left_h = left / 60;
    let left_m = left % 60;
    let y = st.wYear as i32;
    let m = (st.wMonth as u32).clamp(1, 12);
    let d = st.wDay as u32;
    let dim = days_in_month(y, m) as u32;
    let leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    let diy = if leap { 366 } else { 365 };
    let mut doy = d;
    for prev_m in 1..m {
        doy += days_in_month(y, prev_m) as u32;
    }
    (
        day_pct,
        left_h,
        left_m,
        months[(m - 1) as usize].to_string(),
        d,
        dim,
        y,
        doy,
        diy,
    )
}

fn nth_sunday_day(year: i32, month: u32, nth: u32) -> u32 {
    let wd1 = weekday_sun0(year, month, 1) as u32;
    let first_sun = if wd1 == 0 { 1 } else { 8 - wd1 };
    first_sun + (nth.saturating_sub(1)) * 7
}

fn last_sunday_day(year: i32, month: u32) -> u32 {
    let dim = days_in_month(year, month) as u32;
    let wd_last = weekday_sun0(year, month, dim) as u32;
    dim - wd_last
}

fn days_to_civil(z: i32) -> (i32, u32, u32) {
    let era = if z >= 0 { z } else { z - 146_096 } / 146_097;
    let doe = z - era * 146_097;
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146_096) / 365;
    let y = yoe + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let m = mp + if mp < 10 { 3 } else { -9 };
    let y = y + if m <= 2 { 1 } else { 0 };
    (y, m as u32, d as u32)
}

pub(crate) fn world_clock_offsets_for_unix(unix_secs: i64) -> [i64; 5] {
    let utc_days = unix_secs.div_euclid(86400) as i32;
    let utc_hour = (unix_secs.rem_euclid(86400) / 3600) as i32;
    let civil_z = utc_days + 719_468;
    let (y, _, _) = days_to_civil(civil_z);
    let utc_h = civil_z * 24 + utc_hour;

    let lon_start = civil_to_days(y, 3, last_sunday_day(y, 3) as i32) * 24 + 1;
    let lon_end = civil_to_days(y, 10, last_sunday_day(y, 10) as i32) * 24 + 1;
    let lon_off = if utc_h >= lon_start && utc_h < lon_end { 1 } else { 0 };

    let ny_start = civil_to_days(y, 3, nth_sunday_day(y, 3, 2) as i32) * 24 + 7;
    let ny_end = civil_to_days(y, 11, nth_sunday_day(y, 11, 1) as i32) * 24 + 6;
    let ny_off = if utc_h >= ny_start && utc_h < ny_end { -4 } else { -5 };

    let syd_end = civil_to_days(y, 4, nth_sunday_day(y, 4, 1) as i32) * 24 - 8;
    let syd_start = civil_to_days(y, 10, nth_sunday_day(y, 10, 1) as i32) * 24 - 8;
    let syd_off = if utc_h < syd_end || utc_h >= syd_start { 11 } else { 10 };

    [7, 9, lon_off, ny_off, syd_off]
}

pub fn compute_world_clock_times(clock_24h: bool) -> [String; 5] {
    let unix_secs = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .map(|d| d.as_secs() as i64)
        .unwrap_or(0);
    let offsets_hours = world_clock_offsets_for_unix(unix_secs);
    let mut out: [String; 5] = Default::default();
    for (i, off) in offsets_hours.iter().enumerate() {
        let local_s = (unix_secs + off * 3600).rem_euclid(86400);
        let h = (local_s / 3600) as u32;
        let m = ((local_s % 3600) / 60) as u32;
        out[i] = if clock_24h {
            format!("{h:02}:{m:02}")
        } else {
            let h12 = match h % 12 {
                0 => 12,
                v => v,
            };
            let suf = if h >= 12 { "PM" } else { "AM" };
            format!("{h12}:{m:02} {suf}")
        };
    }
    out
}

pub fn parse_yyyy_mm_dd(s: &str) -> Option<(i32, u32, u32)> {
    let mut parts = s.trim().split('-');
    let y = parts.next()?.parse::<i32>().ok()?;
    let m = parts.next()?.parse::<u32>().ok()?;
    let d = parts.next()?.parse::<u32>().ok()?;
    if parts.next().is_some() {
        return None;
    }
    if !(1900..=9999).contains(&y) || !(1..=12).contains(&m) {
        return None;
    }
    let max_d = days_in_month(y, m) as u32;
    if d < 1 || d > max_d {
        return None;
    }
    Some((y, m, d))
}

pub fn days_between_date_keys(from: &str, to: &str) -> Option<i32> {
    let (fy, fm, fd) = parse_yyyy_mm_dd(from)?;
    let (ty, tm, td) = parse_yyyy_mm_dd(to)?;
    Some(civil_to_days(ty, tm as i32, td as i32) - civil_to_days(fy, fm as i32, fd as i32))
}

pub fn compute_countdown_days(target_yyyy_mm_dd: &str) -> (i32, String) {
    let Some((ty, tm, td)) = parse_yyyy_mm_dd(target_yyyy_mm_dd) else {
        return (i32::MIN, String::new());
    };
    let st = unsafe { GetLocalTime() };
    let today_days = civil_to_days(st.wYear as i32, st.wMonth as i32, st.wDay as i32);
    let target_days = civil_to_days(ty, tm as i32, td as i32);
    let diff = target_days.saturating_sub(today_days);
    (diff, format!("{td:02}/{tm:02}/{ty:04}"))
}

fn civil_to_days(y: i32, m: i32, d: i32) -> i32 {
    let y = y - if m <= 2 { 1 } else { 0 };
    let era = if y >= 0 { y } else { y - 399 } / 400;
    let yoe = y - era * 400;
    let doy = (153 * (m + if m > 2 { -3 } else { 9 }) + 2) / 5 + d - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    era * 146_097 + doe
}

pub fn add_days_from_today(delta_days: i32) -> String {
    let st = unsafe { GetLocalTime() };
    let z = civil_to_days(st.wYear as i32, st.wMonth as i32, st.wDay as i32) + delta_days;
    let (y, m, d) = days_to_civil(z);
    format!("{y:04}-{m:02}-{d:02}")
}

fn parse_hhmm_mins(s: &str) -> Option<i32> {
    let mut parts = s.trim().split(':');
    let h = parts.next()?.parse::<i32>().ok()?;
    let m = parts.next()?.parse::<i32>().ok()?;
    if (0..=23).contains(&h) && (0..=59).contains(&m) {
        Some(h * 60 + m)
    } else {
        None
    }
}

pub(crate) fn compute_next_time_index_at(times: &[&str], now_mins: i32) -> Option<usize> {
    if times.is_empty() {
        return None;
    }
    let mut best_upcoming: Option<(i32, usize)> = None;
    let mut earliest: Option<(i32, usize)> = None;
    for (idx, t) in times.iter().enumerate() {
        let Some(m) = parse_hhmm_mins(t) else {
            continue;
        };
        if earliest.is_none_or(|(em, _)| m < em) {
            earliest = Some((m, idx));
        }
        if m > now_mins && best_upcoming.is_none_or(|(bm, _)| m < bm) {
            best_upcoming = Some((m, idx));
        }
    }
    best_upcoming.or(earliest).map(|(_, idx)| idx).or(Some(0))
}

pub fn compute_next_time_index(times: &[&str]) -> Option<usize> {
    let st = unsafe { GetLocalTime() };
    let now_mins = st.wHour as i32 * 60 + st.wMinute as i32;
    compute_next_time_index_at(times, now_mins)
}

pub fn lookup_known_city(city: &str) -> Option<(String, f64, f64, f64)> {
    let now_unix = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .map(|d| d.as_secs() as i64)
        .unwrap_or(0);
    let [_, _, lon_off, ny_off, syd_off] = world_clock_offsets_for_unix(now_unix);
    let cities: &[(&str, &str, f64, f64, f64)] = &[
        ("jakarta", "Jakarta", -6.2088, 106.8456, 7.0),
        ("bandung", "Bandung", -6.9175, 107.6191, 7.0),
        ("surabaya", "Surabaya", -7.2575, 112.7521, 7.0),
        ("yogyakarta", "Yogyakarta", -7.7956, 110.3695, 7.0),
        ("jogja", "Yogyakarta", -7.7956, 110.3695, 7.0),
        ("semarang", "Semarang", -6.9667, 110.4167, 7.0),
        ("medan", "Medan", 3.5952, 98.6722, 7.0),
        ("makassar", "Makassar", -5.1477, 119.4327, 8.0),
        ("denpasar", "Denpasar", -8.6705, 115.2126, 8.0),
        ("bali", "Denpasar", -8.6705, 115.2126, 8.0),
        ("palembang", "Palembang", -2.9761, 104.7754, 7.0),
        ("balikpapan", "Balikpapan", -1.2379, 116.8529, 8.0),
        ("malang", "Malang", -7.9666, 112.6326, 7.0),
        ("solo", "Surakarta", -7.5755, 110.8243, 7.0),
        ("surakarta", "Surakarta", -7.5755, 110.8243, 7.0),
        ("bogor", "Bogor", -6.5971, 106.8060, 7.0),
        ("depok", "Depok", -6.4025, 106.7942, 7.0),
        ("tangerang", "Tangerang", -6.1783, 106.6319, 7.0),
        ("bekasi", "Bekasi", -6.2383, 106.9756, 7.0),
        ("pontianak", "Pontianak", -0.0263, 109.3425, 7.0),
        ("banjarmasin", "Banjarmasin", -3.3194, 114.5908, 8.0),
        ("manado", "Manado", 1.4748, 124.8421, 8.0),
        ("padang", "Padang", -0.9471, 100.4172, 7.0),
        ("aceh", "Banda Aceh", 5.5483, 95.3238, 7.0),
        ("banda aceh", "Banda Aceh", 5.5483, 95.3238, 7.0),
        ("jayapura", "Jayapura", -2.5337, 140.7181, 9.0),
        ("singapore", "Singapore", 1.3521, 103.8198, 8.0),
        ("singapura", "Singapore", 1.3521, 103.8198, 8.0),
        ("kuala lumpur", "Kuala Lumpur", 3.1390, 101.6869, 8.0),
        ("tokyo", "Tokyo", 35.6762, 139.6503, 9.0),
        ("seoul", "Seoul", 37.5665, 126.9780, 9.0),
        ("london", "London", 51.5072, -0.1276, lon_off as f64),
        ("new york", "New York", 40.7128, -74.0060, ny_off as f64),
        ("sydney", "Sydney", -33.8688, 151.2093, syd_off as f64),
        ("mecca", "Mecca", 21.4225, 39.8262, 3.0),
        ("makkah", "Makkah", 21.4225, 39.8262, 3.0),
        ("madinah", "Madinah", 24.5247, 39.5692, 3.0),
    ];
    let q = city.trim().to_ascii_lowercase();
    cities
        .iter()
        .find(|(k, _, _, _, _)| *k == q)
        .map(|(_, name, lat, lon, tz)| ((*name).to_string(), *lat, *lon, *tz))
}

fn encode_url_component(s: &str) -> String {
    let mut out = String::with_capacity(s.len());
    for b in s.bytes() {
        if b.is_ascii_alphanumeric() || matches!(b, b'-' | b'_' | b'.' | b'~') {
            out.push(b as char);
        } else if b == b' ' {
            out.push_str("%20");
        } else {
            out.push_str(&format!("%{b:02X}"));
        }
    }
    out
}

fn fetch_open_meteo_utc_offset_hours(agent: &ureq::Agent, lat: f64, lon: f64) -> Option<f64> {
    let url = format!(
        "https://api.open-meteo.com/v1/forecast?latitude={lat:.4}&longitude={lon:.4}&current=is_day&timezone=auto"
    );
    let resp = agent.get(&url).call().ok()?;
    let raw = resp.into_string().ok()?;
    let v: serde_json::Value = serde_json::from_str(&raw).ok()?;
    let secs = v["utc_offset_seconds"].as_f64()?;
    if secs.is_finite() {
        Some((secs / 3600.0).clamp(-12.0, 14.0))
    } else {
        None
    }
}

pub fn geocode_city_coords_only(city: &str) -> Option<(String, f64, f64)> {
    let trimmed = city.trim();
    if trimmed.is_empty() {
        return None;
    }
    if let Some((name, lat, lon, _)) = lookup_known_city(trimmed) {
        return Some((name, lat, lon));
    }
    let url = format!(
        "https://geocoding-api.open-meteo.com/v1/search?name={}&count=1&format=json",
        encode_url_component(trimmed)
    );
    let agent = ureq::AgentBuilder::new()
        .timeout(Duration::from_secs(6))
        .build();
    let resp = agent.get(&url).call().ok()?;
    let raw = resp.into_string().ok()?;
    let v: serde_json::Value = serde_json::from_str(&raw).ok()?;
    let first = v["results"].as_array()?.first()?;
    let name = first["name"].as_str().unwrap_or(trimmed).to_string();
    let lat = first["latitude"].as_f64()?;
    let lon = first["longitude"].as_f64()?;
    Some((name, lat, lon))
}

pub fn geocode_city_blocking(city: &str) -> Option<(String, f64, f64, f64)> {
    let trimmed = city.trim();
    if trimmed.is_empty() {
        return None;
    }
    if let Some(hit) = lookup_known_city(trimmed) {
        return Some(hit);
    }
    let (name, lat, lon) = geocode_city_coords_only(trimmed)?;
    let agent = ureq::AgentBuilder::new()
        .timeout(Duration::from_secs(6))
        .build();
    let tz = fetch_open_meteo_utc_offset_hours(&agent, lat, lon)
        .unwrap_or_else(|| (lon / 15.0).round().clamp(-12.0, 14.0));
    Some((name, lat, lon, tz))
}

pub(crate) fn compute_target_city_datetime(
    unix_secs: i64,
    tz_offset_hours: f64,
) -> (i32, u32, u32, u32, u32) {
    let local_secs = unix_secs + (tz_offset_hours * 3600.0).round() as i64;
    let days = local_secs.div_euclid(86_400) as i32;
    let sec_of_day = local_secs.rem_euclid(86_400);
    let (y, m, d) = days_to_civil(days + 719_468);
    let h = (sec_of_day / 3600) as u32;
    let min = ((sec_of_day % 3600) / 60) as u32;
    (y, m, d, h, min)
}

pub fn compute_prayer_entries_for_coords(
    city: &str,
    lat: f64,
    lon: f64,
    tz_offset_hours: f64,
) -> (Vec<PrayerTimeEntry>, usize) {
    let now_unix = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .map(|d| d.as_secs() as i64)
        .unwrap_or(0);
    let (year, month, day, hour, minute) = compute_target_city_datetime(now_unix, tz_offset_hours);
    let snap = gili_widgets::providers::prayer_calc::build_prayer_snapshot(
        city,
        lat,
        lon,
        tz_offset_hours,
        year,
        month as i32,
        day as i32,
        hour as i32,
        minute as i32,
        false,
    );
    let entries = vec![
        PrayerTimeEntry { name_en: "Fajr", name_id: "Subuh", time: snap.times.subuh },
        PrayerTimeEntry { name_en: "Dhuhr", name_id: "Dzuhur", time: snap.times.dzuhur },
        PrayerTimeEntry { name_en: "Asr", name_id: "Ashar", time: snap.times.ashar },
        PrayerTimeEntry { name_en: "Maghrib", name_id: "Maghrib", time: snap.times.maghrib },
        PrayerTimeEntry { name_en: "Isha", name_id: "Isya", time: snap.times.isya },
    ];
    let next_idx = match snap.next_name.as_str() {
        "Subuh" => 0,
        "Dzuhur" => 1,
        "Ashar" => 2,
        "Maghrib" => 3,
        "Isya" => 4,
        _ => 0,
    };
    (entries, next_idx)
}

pub fn compute_prayer_entries_sync(city: &str) -> Option<(String, Vec<PrayerTimeEntry>, usize)> {
    let (name, lat, lon, tz) = lookup_known_city(city)?;
    let (entries, next_idx) = compute_prayer_entries_for_coords(&name, lat, lon, tz);
    Some((name, entries, next_idx))
}

pub fn compute_prayer_entries_cached(
    st: &PersistedPopoversState,
) -> Option<(String, Vec<PrayerTimeEntry>, usize)> {
    if let Some(hit) = compute_prayer_entries_sync(&st.prayer_location) {
        return Some(hit);
    }
    let (lat, lon, tz) = (st.prayer_lat?, st.prayer_lon?, st.prayer_tz?);
    if !(lat.is_finite() && lon.is_finite() && tz.is_finite()) {
        return None;
    }
    let (entries, next_idx) = compute_prayer_entries_for_coords(&st.prayer_location, lat, lon, tz);
    Some((st.prayer_location.clone(), entries, next_idx))
}

pub struct LiveWeatherReading {
    pub city: String,
    pub temp_c: i32,
    pub humidity: u8,
    pub condition: String,
    pub is_rain: bool,
}

fn wmo_code_condition(code: i32, lang: Language) -> (&'static str, bool) {
    let is_id = lang == Language::Id;
    match code {
        0 => (if is_id { "Cerah" } else { "Clear Sky" }, false),
        1..=2 => (if is_id { "Cerah Berawan" } else { "Partly Cloudy" }, false),
        3 => (if is_id { "Berawan" } else { "Overcast" }, false),
        45 | 48 => (if is_id { "Berkabut" } else { "Foggy" }, false),
        51..=57 => (if is_id { "Gerimis" } else { "Drizzle" }, true),
        61..=67 | 80..=82 => (if is_id { "Hujan" } else { "Rain" }, true),
        71..=77 | 85..=86 => (if is_id { "Salju" } else { "Snow" }, true),
        95..=99 => (if is_id { "Badai Petir" } else { "Thunderstorm" }, true),
        _ => (if is_id { "Berawan" } else { "Cloudy" }, false),
    }
}

pub fn fetch_live_weather_for_city(city: &str, lang: Language) -> Result<LiveWeatherReading, String> {
    let (name, lat, lon) = geocode_city_coords_only(city).ok_or_else(|| {
        if lang == Language::Id {
            format!("Kota \"{city}\" tidak ditemukan")
        } else {
            format!("City \"{city}\" not found")
        }
    })?;
    let url = format!(
        "https://api.open-meteo.com/v1/forecast?latitude={lat:.4}&longitude={lon:.4}&current=temperature_2m,relative_humidity_2m,weather_code&timezone=auto"
    );
    let agent = ureq::AgentBuilder::new()
        .timeout(Duration::from_secs(6))
        .build();
    let resp = agent.get(&url).call().map_err(|_| {
        if lang == Language::Id {
            "Offline atau layanan cuaca tidak terjangkau".to_string()
        } else {
            "Offline or weather service unreachable".to_string()
        }
    })?;
    let raw = resp.into_string().map_err(|_| "Invalid weather response".to_string())?;
    let v: serde_json::Value = serde_json::from_str(&raw).map_err(|_| "Invalid weather JSON".to_string())?;
    let temp_c = v["current"]["temperature_2m"].as_f64().unwrap_or(28.0).round() as i32;
    let humidity = v["current"]["relative_humidity_2m"]
        .as_f64()
        .unwrap_or(65.0)
        .round()
        .clamp(0.0, 100.0) as u8;
    let code = v["current"]["weather_code"].as_i64().unwrap_or(1) as i32;
    let (cond, is_rain) = wmo_code_condition(code, lang);
    Ok(LiveWeatherReading {
        city: name,
        temp_c,
        humidity,
        condition: cond.to_string(),
        is_rain,
    })
}

pub fn fetch_live_aqi_for_city(city: &str, lang: Language) -> Result<(String, u32, f32, f32), String> {
    let (name, lat, lon) = geocode_city_coords_only(city).ok_or_else(|| {
        if lang == Language::Id {
            format!("Kota \"{city}\" tidak ditemukan")
        } else {
            format!("City \"{city}\" not found")
        }
    })?;
    let snap = gili_widgets::providers::network_providers::fetch_open_meteo_air_quality(&name, lat, lon);
    if !snap.available {
        return Err(snap.error.unwrap_or_else(|| "AQI unavailable".into()));
    }
    Ok((name, snap.us_aqi.min(500), snap.pm2_5, snap.pm10))
}

pub fn compute_flyout_placement(
    logical_w: f64,
    logical_h: f64,
    anchor: Option<(i32, i32, i32, i32)>,
    dock_pos: &str,
) -> FlyoutPlacement {
    let anchor_pt = anchor.map(|(ax, ay, aw, ah)| POINT {
        x: ax + aw / 2,
        y: ay + ah / 2,
    });
    let (mx, my, mw, mh, scale) = monitor_work_area_and_scale(anchor_pt);
    let pad = (12.0 * scale).round() as i32;
    let dock_gap = (74.0 * scale).round() as i32;
    let w = ((logical_w * scale as f64).round() as i32).min((mw - pad * 2).max(200));
    let h = ((logical_h * scale as f64).round() as i32).min((mh - pad * 2).max(150));

    let min_x = mx + pad;
    let max_x = (mx + mw - w - pad).max(min_x);
    let min_y = my + pad;
    let max_y = (my + mh - h - pad).max(min_y);

    let (x, y) = if let Some((ax, ay, aw, ah)) = anchor {
        match dock_pos {
            "top" => (
                (ax + aw / 2 - w / 2).clamp(min_x, max_x),
                (ay + ah + pad).clamp(min_y, max_y),
            ),
            "left" => (
                (ax + aw + pad).clamp(min_x, max_x),
                (ay + ah / 2 - h / 2).clamp(min_y, max_y),
            ),
            "right" => (
                (ax - w - pad).clamp(min_x, max_x),
                (ay + ah / 2 - h / 2).clamp(min_y, max_y),
            ),
            _ => (
                (ax + aw / 2 - w / 2).clamp(min_x, max_x),
                (ay - h - pad).clamp(min_y, max_y),
            ),
        }
    } else {
        match dock_pos {
            "top" => (
                (mx + (mw - w) / 2).clamp(min_x, max_x),
                (my + dock_gap).clamp(min_y, max_y),
            ),
            "left" => (
                (mx + dock_gap).clamp(min_x, max_x),
                (my + (mh - h) / 2).clamp(min_y, max_y),
            ),
            "right" => (
                (mx + mw - w - dock_gap).clamp(min_x, max_x),
                (my + (mh - h) / 2).clamp(min_y, max_y),
            ),
            _ => (
                (mx + (mw - w) / 2).clamp(min_x, max_x),
                (my + mh - h - dock_gap).clamp(min_y, max_y),
            ),
        }
    };

    FlyoutPlacement {
        x,
        y,
        width: w,
        height: h,
    }
}

fn monitor_work_area_and_scale(pt: Option<POINT>) -> (i32, i32, i32, i32, f32) {
    unsafe {
        let mon = match pt {
            Some(p) => MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST),
            None => MonitorFromPoint(POINT { x: 0, y: 0 }, MONITOR_DEFAULTTOPRIMARY),
        };
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        if GetMonitorInfoW(mon, &mut mi).as_bool() {
            let mut dpi_x: u32 = 96;
            let mut dpi_y: u32 = 96;
            let scale = if GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &mut dpi_x, &mut dpi_y).is_ok()
                && dpi_x >= 96
            {
                (dpi_x as f32 / 96.0).max(1.0)
            } else {
                1.0
            };
            let r = mi.rcWork;
            return (r.left, r.top, r.right - r.left, r.bottom - r.top, scale);
        }
    }
    (0, 0, 1920, 1040, 1.0)
}
