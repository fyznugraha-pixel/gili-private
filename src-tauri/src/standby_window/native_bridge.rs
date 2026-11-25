use super::{
    context_store, get_config_snapshot, StandbyConfig, LAST_DISMISS_INPUT_TIME,
    LAST_DISMISS_MONOTONIC_MS, OPENED_INPUT_TIME, OPENED_MONOTONIC_MS, STANDBY_CLOSING,
    STANDBY_OPEN,
};
use crate::standby_window::window_ops::{
    current_last_input_time, now_monotonic_ms, ResolvedMonitorRect,
};
use gili_core::config::standby::StandbyConfig as CoreStandbyConfig;
use gili_core::i18n::Language;
use gili_standby::host::{
    current_local_datetime, NativeStandbyAction, NativeStandbyHost, StandbyMonitorPlacement,
};
use gili_standby::model::{
    StandbyBatteryState, StandbyHydrationState, StandbyLyricLine, StandbyLyricsState,
    StandbyMediaState, StandbyPomodoroMode, StandbyPomodoroState, StandbyPrayerEntry,
    StandbyPrayerState, StandbyState, StandbySystemMetricsState, StandbyTodoItem,
    StandbyWeatherState,
};
use serde::{Deserialize, Serialize};
use std::path::PathBuf;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::{Duration, Instant};
use tauri::{AppHandle, Emitter};

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
#[serde(default)]
pub struct NativeStandbyLiveSnapshot {
    pub language: Option<String>,
    pub weather_temp: Option<String>,
    pub weather_code: Option<i32>,
    pub weather_location: Option<String>,
    pub prayer_location: Option<String>,
    pub prayer_hijri: Option<String>,
    pub prayer_times: Option<[String; 5]>,
    pub prayer_completed: Option<Vec<String>>,
    pub water_total_l: Option<f32>,
    pub water_target_l: Option<f32>,
    pub water_percent: Option<u32>,
    pub water_cup_ml: Option<u32>,
    pub todos: Option<Vec<(String, String, bool)>>,
    pub pomo_mode: Option<String>,
    pub pomo_remaining_sec: Option<u32>,
    pub pomo_total_sec: Option<u32>,
    pub pomo_running: Option<bool>,
    pub cpu_usage: Option<f32>,
    pub cpu_speed_ghz: Option<f32>,
    pub mem_usage: Option<f32>,
    pub mem_used_gb: Option<f32>,
    pub mem_total_gb: Option<f32>,
}

#[derive(Debug, Clone, Default, Serialize, Deserialize)]
struct PersistedStandbyPrayerChecks {
    date: String,
    completed: Vec<String>,
}

#[derive(Debug, Clone)]
struct StandbyWeatherCache {
    city: String,
    temp_c: i32,
    code: i32,
    fetched_at: Instant,
}

static HOST: OnceLock<NativeStandbyHost> = OnceLock::new();
static LIVE_SNAPSHOT: OnceLock<Mutex<NativeStandbyLiveSnapshot>> = OnceLock::new();
static PRAYER_CHECKS: OnceLock<Mutex<PersistedStandbyPrayerChecks>> = OnceLock::new();
static WEATHER_CACHE: OnceLock<Mutex<Option<StandbyWeatherCache>>> = OnceLock::new();
static FEEDER_GEN: AtomicU64 = AtomicU64::new(0);

fn today_key_from_dt(now: &gili_standby::model::StandbyDateTime) -> String {
    format!("{:04}-{:02}-{:02}", now.year, now.month, now.day)
}

fn prayer_checks_path() -> PathBuf {
    let base = std::env::var("APPDATA").unwrap_or_else(|_| ".".to_string());
    PathBuf::from(base)
        .join("com.faiz.gili")
        .join("standby_prayer_completed.json")
}

fn load_prayer_checks() -> PersistedStandbyPrayerChecks {
    std::fs::read_to_string(prayer_checks_path())
        .ok()
        .and_then(|raw| serde_json::from_str::<PersistedStandbyPrayerChecks>(&raw).ok())
        .unwrap_or_default()
}

fn save_prayer_checks(data: &PersistedStandbyPrayerChecks) {
    let path = prayer_checks_path();
    if let Some(parent) = path.parent() {
        let _ = std::fs::create_dir_all(parent);
    }
    if let Ok(json) = serde_json::to_string_pretty(data) {
        let _ = std::fs::write(path, json);
    }
}

fn prayer_checks_store() -> &'static Mutex<PersistedStandbyPrayerChecks> {
    PRAYER_CHECKS.get_or_init(|| Mutex::new(load_prayer_checks()))
}

fn weather_cache_store() -> &'static Mutex<Option<StandbyWeatherCache>> {
    WEATHER_CACHE.get_or_init(|| Mutex::new(None))
}

fn read_today_prayer_completed(today: &str) -> Vec<String> {
    prayer_checks_store()
        .lock()
        .ok()
        .map(|g| if g.date == today { g.completed.clone() } else { Vec::new() })
        .unwrap_or_default()
}

fn toggle_today_prayer_completed(today: &str, id: &str) -> Vec<String> {
    if let Ok(mut g) = prayer_checks_store().lock() {
        if g.date != today {
            g.date = today.to_string();
            g.completed.clear();
        }
        if let Some(pos) = g.completed.iter().position(|c| c == id) {
            g.completed.remove(pos);
        } else {
            g.completed.push(id.to_string());
        }
        save_prayer_checks(&g);
        return g.completed.clone();
    }
    Vec::new()
}

fn spawn_standby_weather_refresh() {
    let (_, city) = crate::flyouts_native_bridge::snapshot_shared_prayer_and_weather_cities();
    let needs_fetch = weather_cache_store()
        .lock()
        .ok()
        .map(|g| match g.as_ref() {
            Some(c) => !c.city.eq_ignore_ascii_case(&city) || c.fetched_at.elapsed() >= Duration::from_secs(900),
            None => true,
        })
        .unwrap_or(true);
    if !needs_fetch {
        return;
    }
    std::thread::Builder::new()
        .name("gili-standby-weather".into())
        .spawn(move || {
            if let Some((resolved_city, temp_c, code)) =
                crate::flyouts_native_bridge::fetch_live_weather_summary(&city)
            {
                if let Ok(mut g) = weather_cache_store().lock() {
                    *g = Some(StandbyWeatherCache {
                        city: resolved_city,
                        temp_c,
                        code,
                        fetched_at: Instant::now(),
                    });
                }
                push_snapshot_update_to_host();
            }
        })
        .ok();
}

pub fn notify_media_changed() {
    if !is_native_open() {
        return;
    }
    host().update_state(|st| {
        let (media, lyrics) = read_live_media_and_lyrics();
        st.media = media;
        st.lyrics = lyrics;
    });
}

fn empty_live_standby_state() -> StandbyState {
    StandbyState {
        now: current_local_datetime(),
        config: CoreStandbyConfig::default(),
        night: false,
        language: Language::En,
        battery: read_battery_state(),
        weather: None,
        media: StandbyMediaState {
            title: String::new(),
            artist: String::new(),
            album: String::new(),
            is_playing: false,
            live_position_sec: 0.0,
            live_duration_sec: 0.0,
            tint_hex: "#121216".to_string(),
        },
        lyrics: StandbyLyricsState {
            synced: false,
            lines: Vec::new(),
            active_index: -1,
        },
        pomodoro: StandbyPomodoroState {
            mode: StandbyPomodoroMode::Focus,
            remaining_sec: 1500,
            total_sec: 1500,
            running: false,
        },
        todos: Vec::new(),
        pending_todos: 0,
        prayer: StandbyPrayerState {
            location_name: String::new(),
            hijri_date: String::new(),
            entries: Vec::new(),
            next_index: 0,
            countdown_text: String::new(),
        },
        hydration: StandbyHydrationState {
            total_l: 0.0,
            target_l: 2.0,
            percent: 0,
            cup_ml: 250,
        },
        system_metrics: None,
        interactive_controls_visible: true,
        reduced_motion: false,
        deep_eco_active: false,
        hud_opacity: 1.0,
        close_on_activity: false,
        trigger: "manual".to_string(),
        burn_in_offset: (0.0, 0.0),
        stage_opacity: 1.0,
        stage_scale: 1.0,
    }
}

fn host() -> &'static NativeStandbyHost {
    HOST.get_or_init(|| NativeStandbyHost::new(empty_live_standby_state()))
}

fn live_snapshot_store() -> &'static Mutex<NativeStandbyLiveSnapshot> {
    LIVE_SNAPSHOT.get_or_init(|| Mutex::new(NativeStandbyLiveSnapshot::default()))
}

pub fn to_core_config(cfg: &StandbyConfig) -> CoreStandbyConfig {
    serde_json::to_value(cfg)
        .ok()
        .and_then(|v| serde_json::from_value::<CoreStandbyConfig>(v).ok())
        .unwrap_or_default()
}

pub fn from_core_config(cfg: &CoreStandbyConfig) -> StandbyConfig {
    serde_json::to_value(cfg)
        .ok()
        .and_then(|v| serde_json::from_value::<StandbyConfig>(v).ok())
        .map(super::normalize_config)
        .unwrap_or_default()
}

pub fn is_native_open() -> bool {
    HOST.get().map(|h| h.is_open()).unwrap_or(false)
}

pub fn is_native_foreground() -> bool {
    HOST.get().map(|h| h.is_foreground()).unwrap_or(false)
}

fn read_battery_state() -> Option<StandbyBatteryState> {
    #[cfg(windows)]
    {
        use windows::Win32::System::Power::{GetSystemPowerStatus, SYSTEM_POWER_STATUS};
        let mut sps = SYSTEM_POWER_STATUS::default();
        if unsafe { GetSystemPowerStatus(&mut sps).is_ok() } && sps.BatteryLifePercent <= 100 {
            return Some(StandbyBatteryState {
                percent: sps.BatteryLifePercent,
                is_charging: sps.ACLineStatus == 1,
            });
        }
    }
    None
}

fn read_live_media_and_lyrics() -> (StandbyMediaState, StandbyLyricsState) {
    let m = crate::media_lyrics_store::get_current_media();
    let media = StandbyMediaState {
        title: m.title,
        artist: m.artist,
        album: m.album.unwrap_or_default(),
        is_playing: m.is_playing,
        live_position_sec: m.position,
        live_duration_sec: m.duration,
        tint_hex: "#121216".to_string(),
    };

    let lyrics = if let Some(l) = crate::media_lyrics_store::get_current_lyrics() {
        let lines: Vec<StandbyLyricLine> = l
            .lines
            .iter()
            .map(|ln| StandbyLyricLine {
                time_sec: ln.time,
                text: ln.text.clone(),
            })
            .collect();
        let eff = media.live_position_sec + l.offset + 0.12;
        let mut active_idx: isize = -1;
        for (idx, ln) in lines.iter().enumerate() {
            if eff >= ln.time_sec {
                active_idx = idx as isize;
            } else {
                break;
            }
        }
        StandbyLyricsState {
            synced: l.synced && !lines.is_empty(),
            lines,
            active_index: active_idx,
        }
    } else {
        StandbyLyricsState {
            synced: false,
            lines: Vec::new(),
            active_index: -1,
        }
    };
    (media, lyrics)
}

fn compute_next_prayer_index(times: &[String; 5], now_hour: u8, now_min: u8, lang: Language) -> (usize, String) {
    let cur = (now_hour as i32) * 60 + (now_min as i32);
    for (idx, hhmm) in times.iter().enumerate() {
        let mut parts = hhmm.split(':');
        let h: i32 = parts.next().and_then(|s| s.parse().ok()).unwrap_or(0);
        let m: i32 = parts.next().and_then(|s| s.parse().ok()).unwrap_or(0);
        let p = h * 60 + m;
        if p > cur {
            let diff = p - cur;
            return (idx, format_countdown(diff, lang));
        }
    }
    let mut parts = times[0].split(':');
    let h: i32 = parts.next().and_then(|s| s.parse().ok()).unwrap_or(4);
    let m: i32 = parts.next().and_then(|s| s.parse().ok()).unwrap_or(30);
    let diff = 24 * 60 - cur + (h * 60 + m);
    (0, format_countdown(diff, lang))
}

fn format_countdown(mins_total: i32, lang: Language) -> String {
    let h = mins_total / 60;
    let m = mins_total % 60;
    if h > 0 {
        if lang.is_id() { format!("{h}j {m}m") } else { format!("{h}h {m}m") }
    } else if lang.is_id() {
        format!("{m} mnt")
    } else {
        format!("{m}m")
    }
}

fn apply_live_data(st: &mut StandbyState) {
    st.now = current_local_datetime();
    let today = today_key_from_dt(&st.now);
    st.battery = read_battery_state();
    let (media, lyrics) = read_live_media_and_lyrics();
    st.media = media;
    st.lyrics = lyrics;

    let snap_opt = live_snapshot_store().lock().ok().map(|g| g.clone());
    let snap = snap_opt.unwrap_or_default();

    st.language = match snap.language.as_deref() {
        Some("id") => Language::Id,
        Some("en") => Language::En,
        _ => crate::settings_native_bridge::current_language(),
    };

    // Weather: explicit snapshot -> StandBy live cache -> Desktop Widgets hub
    if let (Some(temp), Some(code)) = (snap.weather_temp.as_ref(), snap.weather_code) {
        st.weather = Some(StandbyWeatherState {
            temp: temp.clone(),
            code,
            location_name: snap
                .weather_location
                .clone()
                .unwrap_or_else(|| "Jakarta".to_string()),
        });
    } else if let Some(cached) = weather_cache_store().lock().ok().and_then(|g| g.clone()) {
        st.weather = Some(StandbyWeatherState {
            temp: format!("{}°", cached.temp_c),
            code: cached.code,
            location_name: cached.city,
        });
    } else if let Some(w_hub) = crate::desktop_widgets_bridge::engine()
        .with_hub_read(|h| {
            if h.weather.available {
                Some((
                    format!("{}°", h.weather.current_temp_c.round() as i32),
                    h.weather.current_code,
                    h.weather.location_name.clone(),
                ))
            } else {
                None
            }
        })
        .flatten()
    {
        st.weather = Some(StandbyWeatherState {
            temp: w_hub.0,
            code: w_hub.1,
            location_name: w_hub.2,
        });
    }

    // Prayer: explicit snapshot -> shared flyouts/prayer calculator + persisted daily checks + Hijri
    let completed = snap
        .prayer_completed
        .clone()
        .unwrap_or_else(|| read_today_prayer_completed(&today));
    let prayer_source: Option<(String, [String; 5])> = if let Some(times) = snap.prayer_times {
        Some((
            snap.prayer_location
                .clone()
                .unwrap_or_else(|| st.prayer.location_name.clone()),
            times,
        ))
    } else {
        crate::flyouts_native_bridge::compute_shared_prayer_times()
    };
    if let Some((loc_name, times)) = prayer_source {
        let (next_index, countdown_text) =
            compute_next_prayer_index(&times, st.now.hour, st.now.minute, st.language);
        let meta = [
            ("Fajr", "Fajr", "Subuh"),
            ("Dhuhr", "Dhuhr", "Dzuhur"),
            ("Asr", "Asr", "Ashar"),
            ("Maghrib", "Maghrib", "Maghrib"),
            ("Isha", "Isha", "Isya"),
        ];
        let entries = meta
            .iter()
            .enumerate()
            .map(|(i, &(id, name_en, name_id))| StandbyPrayerEntry {
                id,
                name_en,
                name_id,
                time: times[i].clone(),
                completed: completed.iter().any(|c| c == id),
            })
            .collect();
        let hijri_date = snap.prayer_hijri.clone().unwrap_or_else(|| {
            let holidays_path = gili_widgets::config::gili_data_dir().join("skb3menteri_holidays.json");
            let hj = gili_widgets::providers::prayer_calc::build_hijri_holiday_snapshot(
                st.now.year,
                st.now.month as i32,
                st.now.day as i32,
                0,
                &holidays_path,
            );
            hj.hijri_formatted
        });
        st.prayer = StandbyPrayerState {
            location_name: loc_name,
            hijri_date,
            entries,
            next_index,
            countdown_text,
        };
    }

    // Hydration: explicit snapshot -> shared persistent water store
    if let (Some(total_l), Some(target_l), Some(pct)) =
        (snap.water_total_l, snap.water_target_l, snap.water_percent)
    {
        st.hydration = StandbyHydrationState {
            total_l,
            target_l,
            percent: pct,
            cup_ml: snap.water_cup_ml.unwrap_or(250),
        };
    } else {
        let (total_l, target_l, percent, cup_ml) =
            crate::flyouts_native_bridge::snapshot_shared_hydration();
        st.hydration = StandbyHydrationState {
            total_l,
            target_l,
            percent,
            cup_ml,
        };
    }

    // Todos: explicit snapshot -> shared persistent todo store
    let raw_todos = snap
        .todos
        .unwrap_or_else(crate::flyouts_native_bridge::snapshot_shared_todos);
    st.todos = raw_todos
        .into_iter()
        .map(|(id, text, completed)| StandbyTodoItem {
            id,
            text,
            completed,
        })
        .collect();
    st.pending_todos = st.todos.iter().filter(|t| !t.completed).count();

    // Pomodoro: explicit snapshot -> shared live Pomodoro ticker
    if let (Some(rem), Some(tot)) = (snap.pomo_remaining_sec, snap.pomo_total_sec) {
        let mode = match snap.pomo_mode.as_deref() {
            Some("short_break") => StandbyPomodoroMode::ShortBreak,
            Some("long_break") => StandbyPomodoroMode::LongBreak,
            _ => StandbyPomodoroMode::Focus,
        };
        st.pomodoro = StandbyPomodoroState {
            mode,
            remaining_sec: rem,
            total_sec: tot,
            running: snap.pomo_running.unwrap_or(false),
        };
    } else {
        let (is_break, running, remaining_sec, total_sec) =
            crate::flyouts_native_bridge::snapshot_shared_pomodoro();
        st.pomodoro = StandbyPomodoroState {
            mode: if is_break {
                StandbyPomodoroMode::ShortBreak
            } else {
                StandbyPomodoroMode::Focus
            },
            remaining_sec,
            total_sec,
            running,
        };
    }

    // System Telemetry: explicit snapshot -> live quick CPU/RAM sampler
    if let (Some(cpu), Some(mem)) = (snap.cpu_usage, snap.mem_usage) {
        st.system_metrics = Some(StandbySystemMetricsState {
            cpu_usage: cpu,
            cpu_speed_ghz: snap.cpu_speed_ghz.unwrap_or(0.0),
            mem_usage: mem,
            mem_used_gb: snap.mem_used_gb.unwrap_or(0.0),
            mem_total_gb: snap.mem_total_gb.unwrap_or(16.0),
        });
    } else {
        let (cpu_usage, cpu_speed_ghz, mem_usage, mem_used_gb, mem_total_gb) =
            crate::system_monitor::sample_quick_cpu_mem();
        st.system_metrics = Some(StandbySystemMetricsState {
            cpu_usage,
            cpu_speed_ghz,
            mem_usage,
            mem_used_gb,
            mem_total_gb,
        });
    }
}

pub fn open_native(
    app: &AppHandle,
    target: &ResolvedMonitorRect,
    cfg: &StandbyConfig,
    trigger: &str,
    close_on_activity: bool,
    top_most: bool,
    focus: bool,
) {
    let mut state = empty_live_standby_state();
    state.config = to_core_config(cfg);
    state.reduced_motion = false;
    state.deep_eco_active = super::deep_eco::is_deep_eco_active();
    state.close_on_activity = close_on_activity;
    state.trigger = trigger.to_string();
    state.hud_opacity = 1.0;
    apply_live_data(&mut state);

    let placement = StandbyMonitorPlacement {
        left: target.left,
        top: target.top,
        width: target.width,
        height: target.height,
        top_most,
        focus,
    };

    STANDBY_CLOSING.store(false, Ordering::SeqCst);
    STANDBY_OPEN.store(true, Ordering::SeqCst);
    OPENED_INPUT_TIME.store(current_last_input_time(), Ordering::SeqCst);
    OPENED_MONOTONIC_MS.store(now_monotonic_ms(), Ordering::SeqCst);
    let _ = app.emit("standby:visibility-changed", true);

    let app_cb = app.clone();
    host().open(placement, state, move |action| {
        handle_native_action(&app_cb, action);
    });

    spawn_standby_weather_refresh();
    start_live_feeder();
}

fn sleep_interruptible(total_ms: u64, gen: u64) -> bool {
    let mut elapsed = 0u64;
    while elapsed < total_ms {
        let step = (total_ms - elapsed).min(250);
        std::thread::sleep(Duration::from_millis(step));
        elapsed += step;
        if FEEDER_GEN.load(Ordering::SeqCst) != gen || !is_native_open() {
            return false;
        }
    }
    true
}

fn start_live_feeder() {
    let gen = FEEDER_GEN.fetch_add(1, Ordering::SeqCst) + 1;
    std::thread::Builder::new()
        .name("gili-standby-live-feeder".to_string())
        .spawn(move || {
            let mut last_minute = current_local_datetime().minute;
            let mut last_battery = read_battery_state().map(|b| (b.percent, b.is_charging));
            while FEEDER_GEN.load(Ordering::SeqCst) == gen && is_native_open() {
                let deep_eco = super::deep_eco::is_deep_eco_active();
                let cfg = get_config_snapshot();
                let (_, shared_pomo_running, _, _) =
                    crate::flyouts_native_bridge::snapshot_shared_pomodoro();
                let snap_pomo_running = live_snapshot_store()
                    .lock()
                    .ok()
                    .and_then(|s| s.pomo_running)
                    .unwrap_or(false);
                let pomo_running = shared_pomo_running || snap_pomo_running;
                let showing_system =
                    cfg.active_screen == "widgets" && cfg.right_widget == "system" && !deep_eco;

                let needs_fast_tick =
                    (!deep_eco && cfg.show_seconds) || pomo_running || showing_system;
                let sleep_ms = if needs_fast_tick {
                    1000
                } else if deep_eco {
                    10_000
                } else {
                    5_000
                };
                if !sleep_interruptible(sleep_ms, gen) {
                    break;
                }

                let now_min = current_local_datetime().minute;
                let cur_battery = read_battery_state().map(|b| (b.percent, b.is_charging));
                if !needs_fast_tick && now_min == last_minute && cur_battery == last_battery {
                    continue;
                }
                last_minute = now_min;
                last_battery = cur_battery;

                host().update_state(|st| {
                    apply_live_data(st);
                });
            }
        })
        .ok();
}

fn push_snapshot_update_to_host() {
    if is_native_open() {
        host().update_state(|st| {
            apply_live_data(st);
        });
    }
}

fn handle_native_action(app: &AppHandle, action: NativeStandbyAction) {
    match action {
        NativeStandbyAction::CloseRequested => {
            super::close_standby_window(app.clone());
        }
        NativeStandbyAction::OpenSettings => {
            crate::show_or_create_settings_window(app, Some("standby".to_string()));
            let is_sec = context_store()
                .lock()
                .map(|g| g.is_secondary_monitor)
                .unwrap_or(false);
            if !is_sec {
                super::close_standby_window(app.clone());
            }
        }
        NativeStandbyAction::ConfigChanged(core_cfg) => {
            let next = from_core_config(&core_cfg);
            let _ = super::save_standby_config(app.clone(), next);
        }
        NativeStandbyAction::MediaAction(act) => {
            let act_owned = act.to_string();
            tauri::async_runtime::spawn(async move {
                let _ = crate::smtc_action(act_owned).await;
            });
        }
        NativeStandbyAction::MediaSeek(pos) => {
            tauri::async_runtime::spawn(async move {
                let _ = crate::smtc_seek(pos).await;
            });
        }
        NativeStandbyAction::ToggleTodo(id) => {
            crate::flyouts_native_bridge::toggle_shared_todo_by_id(&id);
            if let Ok(mut snap) = live_snapshot_store().lock() {
                if let Some(todos) = snap.todos.as_mut() {
                    if let Some(item) = todos.iter_mut().find(|(tid, _, _)| tid == &id) {
                        item.2 = !item.2;
                    }
                }
            }
            push_snapshot_update_to_host();
            let _ = app.emit(
                "standby:native-action",
                serde_json::json!({ "kind": "toggle_todo", "id": id }),
            );
        }
        NativeStandbyAction::TogglePrayer(id) => {
            let today = today_key_from_dt(&current_local_datetime());
            let updated = toggle_today_prayer_completed(&today, &id);
            if let Ok(mut snap) = live_snapshot_store().lock() {
                if snap.prayer_completed.is_some() {
                    snap.prayer_completed = Some(updated);
                }
            }
            push_snapshot_update_to_host();
            let _ = app.emit(
                "standby:native-action",
                serde_json::json!({ "kind": "toggle_prayer", "id": id }),
            );
        }
        NativeStandbyAction::LogWater(ml) => {
            crate::flyouts_native_bridge::log_shared_water_ml(ml);
            if let Ok(mut snap) = live_snapshot_store().lock() {
                if snap.water_total_l.is_some() {
                    let target_l = snap.water_target_l.unwrap_or(2.0).max(0.25);
                    let next_l = (snap.water_total_l.unwrap_or(0.0) + (ml as f32 / 1000.0)).max(0.0);
                    let pct = ((next_l / target_l) * 100.0).round().clamp(0.0, 999.0) as u32;
                    snap.water_total_l = Some(next_l);
                    snap.water_target_l = Some(target_l);
                    snap.water_percent = Some(pct);
                }
            }
            push_snapshot_update_to_host();
            let _ = app.emit(
                "standby:native-action",
                serde_json::json!({ "kind": "log_water", "ml": ml }),
            );
        }
        NativeStandbyAction::TogglePomodoro => {
            crate::flyouts_native_bridge::toggle_pomodoro_from_dock();
            if let Ok(mut snap) = live_snapshot_store().lock() {
                snap.pomo_remaining_sec = None;
                snap.pomo_total_sec = None;
                snap.pomo_running = None;
            }
            push_snapshot_update_to_host();
            let _ = app.emit(
                "standby:native-action",
                serde_json::json!({ "kind": "toggle_pomodoro" }),
            );
        }
        NativeStandbyAction::ResetPomodoro => {
            crate::flyouts_native_bridge::reset_pomodoro_from_dock();
            if let Ok(mut snap) = live_snapshot_store().lock() {
                snap.pomo_remaining_sec = None;
                snap.pomo_total_sec = None;
                snap.pomo_running = None;
            }
            push_snapshot_update_to_host();
            let _ = app.emit(
                "standby:native-action",
                serde_json::json!({ "kind": "reset_pomodoro" }),
            );
        }
        NativeStandbyAction::WindowDestroyed => {
            FEEDER_GEN.fetch_add(1, Ordering::SeqCst);
            super::deep_eco::exit_deep_eco(app);
            STANDBY_OPEN.store(false, Ordering::SeqCst);
            STANDBY_CLOSING.store(false, Ordering::SeqCst);
            LAST_DISMISS_MONOTONIC_MS.store(now_monotonic_ms(), Ordering::SeqCst);
            LAST_DISMISS_INPUT_TIME.store(current_last_input_time(), Ordering::SeqCst);
            let _ = app.emit("standby:visibility-changed", false);
            crate::memory_optimizer::schedule_working_set_trim(900);
        }
    }
}

pub fn reposition_native(target: &ResolvedMonitorRect, top_most: bool, focus: bool) {
    if !is_native_open() {
        return;
    }
    host().reposition(StandbyMonitorPlacement {
        left: target.left,
        top: target.top,
        width: target.width,
        height: target.height,
        top_most,
        focus,
    });
}

pub fn request_smooth_close_native() {
    if let Some(h) = HOST.get() {
        h.request_smooth_close();
    }
}

pub fn destroy_native() {
    FEEDER_GEN.fetch_add(1, Ordering::SeqCst);
    if let Some(h) = HOST.get() {
        h.destroy();
    }
}

pub fn push_launch_context_to_native(trigger: &str, close_on_activity: bool) {
    if !is_native_open() {
        return;
    }
    let trigger_owned = trigger.to_string();
    host().update_state(|st| {
        st.trigger = trigger_owned;
        st.close_on_activity = close_on_activity;
    });
}

pub fn push_config_to_native(cfg: &StandbyConfig) {
    if !is_native_open() {
        return;
    }
    let core_cfg = to_core_config(cfg);
    host().update_state(|st| {
        st.config = core_cfg;
    });
}

pub fn push_deep_eco_to_native(active: bool) {
    if !is_native_open() {
        return;
    }
    host().update_state(|st| {
        st.deep_eco_active = active;
    });
}

#[tauri::command]
pub fn sync_native_standby_snapshot(snapshot: NativeStandbyLiveSnapshot) {
    if let Ok(mut guard) = live_snapshot_store().lock() {
        *guard = snapshot;
    }
    if is_native_open() {
        let cfg = get_config_snapshot();
        host().update_state(|st| {
            st.config = to_core_config(&cfg);
            apply_live_data(st);
        });
    }
}
