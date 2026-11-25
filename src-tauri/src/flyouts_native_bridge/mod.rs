mod actions;
mod hydrate;
mod store;

use crate::flyouts_native_bridge::actions::handle_flyout_action;
use crate::flyouts_native_bridge::hydrate::{
    build_initial_view, resolve_language, spawn_async_hydration,
};
use crate::flyouts_native_bridge::store::compute_flyout_placement;
use gili_flyouts::popovers::ModulePopoverData;
use gili_flyouts::system::notifications_cal::FlyoutNotificationItem;
use gili_flyouts::{
    FlyoutThemeMode, FlyoutViewState, ModulePopoverId, NativeFlyoutEvent, NativeFlyoutHost,
};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::Instant;
use tauri::{AppHandle, Emitter};
use windows::Win32::Foundation::{HWND, POINT, RECT};
use windows::Win32::System::SystemInformation::GetLocalTime;
use windows::Win32::UI::WindowsAndMessaging::{GetCursorPos, GetWindowRect};

static HOST: OnceLock<NativeFlyoutHost> = OnceLock::new();
static APP_HANDLE: OnceLock<AppHandle> = OnceLock::new();
static HANDLER_SET: AtomicBool = AtomicBool::new(false);
static TICKER_STARTED: AtomicBool = AtomicBool::new(false);
static AMBIENT_PLAYING: AtomicBool = AtomicBool::new(false);
static OPEN_GEN: AtomicU64 = AtomicU64::new(0);
static USER_MUTATION_GEN: AtomicU64 = AtomicU64::new(0);
static NOTIF_SEQ: AtomicU64 = AtomicU64::new(1);
static ACTIVE_TARGET: OnceLock<Mutex<Option<String>>> = OnceLock::new();
static LAST_DISMISSED: OnceLock<Mutex<Option<(String, Instant, POINT)>>> = OnceLock::new();
static LAST_ANCHOR: OnceLock<Mutex<Option<(i32, i32, i32, i32)>>> = OnceLock::new();
static LAST_DOCK_POS: OnceLock<Mutex<String>> = OnceLock::new();
static LIVE_NOTIFICATIONS: OnceLock<Mutex<Vec<FlyoutNotificationItem>>> = OnceLock::new();
static FOCUS_SESSION: OnceLock<Mutex<FocusSessionRuntime>> = OnceLock::new();
static POMODORO_RT: OnceLock<Mutex<PomodoroRuntime>> = OnceLock::new();
static EYE_REST_RT: OnceLock<Mutex<EyeRestRuntime>> = OnceLock::new();

#[derive(Debug, Clone, Copy)]
pub(crate) struct FocusSessionRuntime {
    pub minutes: u32,
    pub seconds_left: u32,
    pub running: bool,
}

impl Default for FocusSessionRuntime {
    fn default() -> Self {
        Self {
            minutes: 30,
            seconds_left: 30 * 60,
            running: false,
        }
    }
}

#[derive(Debug, Clone, Copy)]
pub(crate) struct PomodoroRuntime {
    pub is_break: bool,
    pub running: bool,
    pub remaining_sec: u32,
    pub focus_mins: u32,
    pub break_mins: u32,
}

impl Default for PomodoroRuntime {
    fn default() -> Self {
        Self {
            is_break: false,
            running: false,
            remaining_sec: 25 * 60,
            focus_mins: 25,
            break_mins: 5,
        }
    }
}

#[derive(Debug, Clone, Copy)]
pub(crate) struct EyeRestRuntime {
    pub in_break: bool,
    pub running: bool,
    pub remaining_sec: u32,
}

impl Default for EyeRestRuntime {
    fn default() -> Self {
        Self {
            in_break: false,
            running: false,
            remaining_sec: 20 * 60,
        }
    }
}

pub(crate) fn host() -> &'static NativeFlyoutHost {
    HOST.get_or_init(NativeFlyoutHost::new)
}

pub(crate) fn current_open_gen() -> u64 {
    OPEN_GEN.load(Ordering::Acquire)
}

pub(crate) fn is_ambient_playing() -> bool {
    AMBIENT_PLAYING.load(Ordering::Acquire)
}

pub(crate) fn set_ambient_playing(playing: bool) {
    AMBIENT_PLAYING.store(playing, Ordering::SeqCst);
}

pub(crate) fn bump_user_mutation_gen() -> u64 {
    USER_MUTATION_GEN.fetch_add(1, Ordering::SeqCst) + 1
}

pub(crate) fn current_user_mutation_gen() -> u64 {
    USER_MUTATION_GEN.load(Ordering::Acquire)
}

pub(crate) fn update_view_if_gen<F>(gen: u64, mutate: F)
where
    F: FnOnce(&mut FlyoutViewState),
{
    if current_open_gen() != gen || !is_native_flyout_open() {
        return;
    }
    host().update_view(mutate);
}

pub(crate) fn update_view_if_gen_unmutated<F>(gen: u64, mut_gen: u64, mutate: F)
where
    F: FnOnce(&mut FlyoutViewState),
{
    if current_open_gen() != gen
        || current_user_mutation_gen() != mut_gen
        || !is_native_flyout_open()
    {
        return;
    }
    host().update_view(mutate);
}

pub(crate) fn set_status_banner_if_gen(gen: u64, banner: Option<String>) {
    if current_open_gen() != gen || !is_native_flyout_open() {
        return;
    }
    host().set_status_banner(banner);
}

fn live_notifications_store() -> &'static Mutex<Vec<FlyoutNotificationItem>> {
    LIVE_NOTIFICATIONS.get_or_init(|| Mutex::new(Vec::new()))
}

fn focus_session_store() -> &'static Mutex<FocusSessionRuntime> {
    FOCUS_SESSION.get_or_init(|| Mutex::new(FocusSessionRuntime::default()))
}

fn pomodoro_store() -> &'static Mutex<PomodoroRuntime> {
    POMODORO_RT.get_or_init(|| Mutex::new(PomodoroRuntime::default()))
}

fn eye_rest_store() -> &'static Mutex<EyeRestRuntime> {
    EYE_REST_RT.get_or_init(|| Mutex::new(EyeRestRuntime::default()))
}

pub(crate) fn snapshot_pomodoro() -> PomodoroRuntime {
    pomodoro_store().lock().map(|g| *g).unwrap_or_default()
}

pub(crate) fn apply_pomodoro_action(action: &str) -> PomodoroRuntime {
    if let Ok(mut g) = pomodoro_store().lock() {
        match action {
            "mode:focus" => {
                g.is_break = false;
                g.running = false;
                g.remaining_sec = g.focus_mins * 60;
            }
            "mode:break" => {
                g.is_break = true;
                g.running = false;
                g.remaining_sec = g.break_mins * 60;
            }
            "toggle" => g.running = !g.running,
            "reset" => {
                g.running = false;
                g.remaining_sec = if g.is_break { g.break_mins } else { g.focus_mins } * 60;
            }
            _ => {}
        }
        return *g;
    }
    PomodoroRuntime::default()
}

pub(crate) fn snapshot_eye_rest() -> EyeRestRuntime {
    eye_rest_store().lock().map(|g| *g).unwrap_or_default()
}

pub(crate) fn apply_eye_rest_action(action: &str) -> EyeRestRuntime {
    if let Ok(mut g) = eye_rest_store().lock() {
        match action {
            "toggle" => g.running = !g.running,
            "rest20" => {
                g.in_break = true;
                g.running = true;
                g.remaining_sec = 20;
            }
            "reset" => {
                g.in_break = false;
                g.running = true;
                g.remaining_sec = 20 * 60;
            }
            _ => {}
        }
        return *g;
    }
    EyeRestRuntime::default()
}

pub fn record_live_notification(
    app_name: String,
    aumid: Option<String>,
    title: String,
    body: String,
) {
    if app_name.trim().is_empty() && title.trim().is_empty() && body.trim().is_empty() {
        return;
    }
    let st = unsafe { GetLocalTime() };
    let item = FlyoutNotificationItem {
        id: format!("notif_{}", NOTIF_SEQ.fetch_add(1, Ordering::Relaxed)),
        app_name: if app_name.trim().is_empty() {
            "Windows".to_string()
        } else {
            app_name
        },
        aumid,
        time_label: format!("{:02}:{:02}", st.wHour, st.wMinute),
        title,
        body,
        icon_bitmap: None,
    };
    if let Ok(mut list) = live_notifications_store().lock() {
        list.insert(0, item.clone());
        list.truncate(30);
    }
    if is_native_flyout_open() {
        host().update_view(|view| {
            if let FlyoutViewState::NotificationsCalendar(nc) = view {
                nc.notifications.insert(0, item);
                nc.notifications.truncate(30);
            }
        });
    }
}

pub(crate) fn snapshot_live_notifications() -> Vec<FlyoutNotificationItem> {
    live_notifications_store()
        .lock()
        .map(|g| g.clone())
        .unwrap_or_default()
}

pub fn unread_notification_count() -> u32 {
    live_notifications_store()
        .lock()
        .map(|g| g.len() as u32)
        .unwrap_or(0)
}

pub fn snapshot_shared_notifications() -> Vec<(String, String, String, String, String)> {
    live_notifications_store()
        .lock()
        .map(|g| {
            g.iter()
                .map(|n| {
                    (
                        n.id.clone(),
                        n.app_name.clone(),
                        n.title.clone(),
                        n.body.clone(),
                        n.time_label.clone(),
                    )
                })
                .collect()
        })
        .unwrap_or_default()
}

pub fn clear_shared_notifications() {
    if let Ok(mut g) = live_notifications_store().lock() {
        g.clear();
    }
    if is_native_flyout_open() {
        host().update_view(|view| {
            if let FlyoutViewState::NotificationsCalendar(nc) = view {
                nc.notifications.clear();
            }
        });
    }
}

pub fn dismiss_shared_notification_at(idx: usize) {
    if let Ok(mut g) = live_notifications_store().lock() {
        if idx < g.len() {
            let id = g[idx].id.clone();
            g.remove(idx);
            drop(g);
            if is_native_flyout_open() {
                host().update_view(|view| {
                    if let FlyoutViewState::NotificationsCalendar(nc) = view {
                        nc.notifications.retain(|n| n.id != id);
                    }
                });
            }
        }
    }
}

pub(crate) fn dismiss_live_notification(id: &str) {
    if let Ok(mut list) = live_notifications_store().lock() {
        list.retain(|n| n.id != id);
    }
}

pub(crate) fn clear_live_notifications() {
    if let Ok(mut list) = live_notifications_store().lock() {
        list.clear();
    }
}

pub(crate) fn snapshot_focus_session() -> FocusSessionRuntime {
    focus_session_store()
        .lock()
        .map(|g| *g)
        .unwrap_or_default()
}

pub(crate) fn adjust_focus_minutes(delta: i32) -> FocusSessionRuntime {
    if let Ok(mut g) = focus_session_store().lock() {
        if !g.running {
            let next = (g.minutes as i32 + delta).clamp(15, 240) as u32;
            g.minutes = next;
            g.seconds_left = next * 60;
        }
        return *g;
    }
    FocusSessionRuntime::default()
}

pub(crate) fn toggle_focus_session() -> FocusSessionRuntime {
    let next = if let Ok(mut g) = focus_session_store().lock() {
        g.running = !g.running;
        if g.running {
            g.seconds_left = g.minutes * 60;
        }
        *g
    } else {
        FocusSessionRuntime::default()
    };
    let _ = crate::windows_dnd::set_windows_dnd(next.running);
    next
}

pub fn clear_last_anchor() {
    if let Ok(mut g) = last_anchor_store().lock() {
        *g = None;
    }
}

fn active_target_store() -> &'static Mutex<Option<String>> {
    ACTIVE_TARGET.get_or_init(|| Mutex::new(None))
}

fn last_dismissed_store() -> &'static Mutex<Option<(String, Instant, POINT)>> {
    LAST_DISMISSED.get_or_init(|| Mutex::new(None))
}

pub(crate) fn canonical_target_key(target: &str) -> String {
    if let Some(mod_id) = ModulePopoverId::from_id(target) {
        return format!("module:{}", mod_id.canonical_id());
    }
    let low = target.trim().to_ascii_lowercase();
    if low == "search" || low == "search_apps" || low.starts_with("search:") {
        return "search".to_string();
    }
    low
}

fn should_suppress_same_spot_reopen(
    prev_canon: &str,
    next_canon: &str,
    elapsed_ms: u128,
    dismiss_pt: POINT,
    now_pt: POINT,
) -> bool {
    let same_spot =
        (now_pt.x - dismiss_pt.x).abs() <= 40 && (now_pt.y - dismiss_pt.y).abs() <= 40;
    prev_canon == next_canon && elapsed_ms < 450 && same_spot
}

fn record_dismissed(target: Option<String>) {
    let Some(t) = target else {
        return;
    };
    let mut pt = POINT::default();
    unsafe {
        let _ = GetCursorPos(&mut pt);
    }
    if let Ok(mut g) = last_dismissed_store().lock() {
        *g = Some((canonical_target_key(&t), Instant::now(), pt));
    }
    if let Some(app) = APP_HANDLE.get() {
        let _ = app.emit(
            "taskbar-flyout-state-changed",
            serde_json::json!({ "isOpen": false, "target": t }),
        );
    }
}

fn last_anchor_store() -> &'static Mutex<Option<(i32, i32, i32, i32)>> {
    LAST_ANCHOR.get_or_init(|| Mutex::new(None))
}

fn last_dock_pos_store() -> &'static Mutex<String> {
    LAST_DOCK_POS.get_or_init(|| Mutex::new("bottom".to_string()))
}

fn ensure_event_handler(app: &AppHandle) {
    let _ = APP_HANDLE.set(app.clone());
    if !HANDLER_SET.swap(true, Ordering::SeqCst) {
        let app_c = app.clone();
        host().set_event_handler(move |event| match event {
            NativeFlyoutEvent::Action(act) => handle_flyout_action(&app_c, act),
            NativeFlyoutEvent::Closed => {
                // Record dismissal FIRST so a rapid same-spot dock click sees LAST_DISMISSED
                // immediately without racing behind disk I/O.
                let snap = host().snapshot_view();
                let prev = active_target_store()
                    .lock()
                    .ok()
                    .and_then(|mut g| g.take());
                record_dismissed(prev);
                actions::persist_view_snapshot_async(snap);
            }
        });
    }
    ensure_countdown_ticker();
}

fn ensure_countdown_ticker() {
    if TICKER_STARTED.swap(true, Ordering::SeqCst) {
        return;
    }
    std::thread::Builder::new()
        .name("gili-flyouts-ticker".into())
        .spawn(|| loop {
            std::thread::sleep(std::time::Duration::from_secs(1));

            // Keep Windows Focus Session running in background even when flyout is closed.
            let focus_tick = if let Ok(mut fg) = focus_session_store().lock() {
                if fg.running {
                    if fg.seconds_left > 1 {
                        fg.seconds_left -= 1;
                        Some((*fg, false))
                    } else {
                        fg.running = false;
                        fg.seconds_left = fg.minutes * 60;
                        Some((*fg, true))
                    }
                } else {
                    None
                }
            } else {
                None
            };
            if let Some((focus_snap, finished)) = focus_tick {
                if finished {
                    let _ = crate::windows_dnd::set_windows_dnd(false);
                }
                if is_native_flyout_open() {
                    host().update_view(|view| {
                        if let FlyoutViewState::NotificationsCalendar(nc) = view {
                            nc.focus_minutes = focus_snap.minutes;
                            nc.focus_seconds_left = focus_snap.seconds_left;
                            nc.focus_running = focus_snap.running;
                            if finished {
                                nc.dnd_active = false;
                            }
                        }
                    });
                }
            }

            // Keep Pomodoro & EyeRest timers ticking in background even when popover is closed.
            let pomo_tick = if let Ok(mut pg) = pomodoro_store().lock() {
                if pg.running {
                    if pg.remaining_sec > 1 {
                        pg.remaining_sec -= 1;
                    } else {
                        pg.is_break = !pg.is_break;
                        pg.running = false;
                        pg.remaining_sec =
                            if pg.is_break { pg.break_mins } else { pg.focus_mins } * 60;
                    }
                    Some(*pg)
                } else {
                    None
                }
            } else {
                None
            };

            let eye_tick = if let Ok(mut eg) = eye_rest_store().lock() {
                if eg.running {
                    let mut completed_break = false;
                    if eg.remaining_sec > 1 {
                        eg.remaining_sec -= 1;
                    } else if !eg.in_break {
                        eg.in_break = true;
                        eg.remaining_sec = 20;
                    } else {
                        eg.in_break = false;
                        eg.running = false;
                        eg.remaining_sec = 20 * 60;
                        completed_break = true;
                    }
                    Some((*eg, completed_break))
                } else {
                    None
                }
            } else {
                None
            };

            let mut eye_completed_count: Option<u32> = None;
            if let Some((_, true)) = eye_tick {
                let today = store::today_date_key();
                store::update_store(|st| {
                    if st.eye_rest_date != today {
                        st.eye_rest_completed = 0;
                        st.eye_rest_date = today;
                    }
                    st.eye_rest_completed = st.eye_rest_completed.saturating_add(1);
                    eye_completed_count = Some(st.eye_rest_completed);
                });
            }

            if !is_native_flyout_open() {
                continue;
            }
            if pomo_tick.is_none() && eye_tick.is_none() {
                continue;
            }
            host().update_view(|view| {
                if let FlyoutViewState::ModulePopover(p) = view {
                    match &mut p.data {
                        ModulePopoverData::Pomodoro {
                            ref mut is_break,
                            ref mut running,
                            ref mut remaining_sec,
                            ..
                        } => {
                            if let Some(pg) = pomo_tick {
                                *is_break = pg.is_break;
                                *running = pg.running;
                                *remaining_sec = pg.remaining_sec;
                            }
                        }
                        ModulePopoverData::EyeRest {
                            ref mut in_break,
                            ref mut running,
                            ref mut remaining_sec,
                            ref mut completed_today,
                        } => {
                            if let Some((eg, _)) = eye_tick {
                                *in_break = eg.in_break;
                                *running = eg.running;
                                *remaining_sec = eg.remaining_sec;
                                if let Some(done) = eye_completed_count {
                                    *completed_today = done;
                                }
                            }
                        }
                        _ => {}
                    }
                }
            });
        })
        .ok();
}

pub fn toggle_pomodoro_from_dock() {
    ensure_countdown_ticker();
    let rt = apply_pomodoro_action("toggle");
    if is_native_flyout_open() {
        host().update_view(|view| {
            if let FlyoutViewState::ModulePopover(p) = view {
                if let ModulePopoverData::Pomodoro {
                    ref mut is_break,
                    ref mut running,
                    ref mut remaining_sec,
                    ..
                } = p.data
                {
                    *is_break = rt.is_break;
                    *running = rt.running;
                    *remaining_sec = rt.remaining_sec;
                }
            }
        });
    }
}

pub fn toggle_top_todo_from_dock() {
    store::update_store(|st| {
        if let Some(item) = st.todos.iter_mut().find(|t| !t.completed) {
            item.completed = true;
        } else if let Some(first) = st.todos.first_mut() {
            first.completed = false;
        }
    });
    if is_native_flyout_open() {
        let latest = store::with_store(|st| {
            st.todos
                .iter()
                .map(|t| gili_flyouts::popovers::TodoEntry {
                    id: t.id.clone(),
                    text: t.text.clone(),
                    completed: t.completed,
                })
                .collect::<Vec<_>>()
        });
        host().update_view(|view| {
            if let FlyoutViewState::ModulePopover(p) = view {
                if let ModulePopoverData::Todo { ref mut items, .. } = p.data {
                    *items = latest;
                }
            }
        });
    }
}

pub fn snapshot_shared_todos() -> Vec<(String, String, bool)> {
    store::with_store(|st| {
        st.todos
            .iter()
            .map(|t| (t.id.clone(), t.text.clone(), t.completed))
            .collect()
    })
}

pub fn toggle_shared_todo_by_id(id: &str) {
    let target = id.to_string();
    store::update_store(|st| {
        if let Some(item) = st.todos.iter_mut().find(|t| t.id == target) {
            item.completed = !item.completed;
        }
    });
    if is_native_flyout_open() {
        let latest = store::with_store(|st| {
            st.todos
                .iter()
                .map(|t| gili_flyouts::popovers::TodoEntry {
                    id: t.id.clone(),
                    text: t.text.clone(),
                    completed: t.completed,
                })
                .collect::<Vec<_>>()
        });
        host().update_view(|view| {
            if let FlyoutViewState::ModulePopover(p) = view {
                if let ModulePopoverData::Todo { ref mut items, .. } = p.data {
                    *items = latest;
                }
            }
        });
    }
}

pub fn snapshot_shared_hydration() -> (f32, f32, u32, u32) {
    let today = store::today_date_key();
    store::with_store(|st| {
        let intake_ml = if st.water_date == today { st.water_intake_ml } else { 0 };
        let target_ml = st.water_target_ml.max(500);
        let total_l = intake_ml as f32 / 1000.0;
        let target_l = target_ml as f32 / 1000.0;
        let pct = ((intake_ml as f32 / target_ml as f32) * 100.0)
            .round()
            .clamp(0.0, 999.0) as u32;
        (total_l, target_l, pct, 250)
    })
}

pub fn log_shared_water_ml(ml: u32) {
    let today = store::today_date_key();
    store::update_store(|st| {
        if st.water_date != today {
            st.water_intake_ml = 0;
            st.water_date = today.clone();
        }
        st.water_intake_ml = st.water_intake_ml.saturating_add(ml).min(20_000);
    });
    if is_native_flyout_open() {
        let (intake, target) = store::with_store(|st| (st.water_intake_ml, st.water_target_ml.max(500)));
        host().update_view(|view| {
            if let FlyoutViewState::ModulePopover(p) = view {
                if let ModulePopoverData::WaterTracker {
                    ref mut intake_ml,
                    ref mut target_ml,
                } = p.data
                {
                    *intake_ml = intake;
                    *target_ml = target;
                }
            }
        });
    }
}

pub fn snapshot_shared_pomodoro() -> (bool, bool, u32, u32) {
    let rt = snapshot_pomodoro();
    let total = if rt.is_break { rt.break_mins } else { rt.focus_mins } * 60;
    (rt.is_break, rt.running, rt.remaining_sec, total.max(60))
}

pub fn reset_pomodoro_from_dock() {
    ensure_countdown_ticker();
    let rt = apply_pomodoro_action("reset");
    if is_native_flyout_open() {
        host().update_view(|view| {
            if let FlyoutViewState::ModulePopover(p) = view {
                if let ModulePopoverData::Pomodoro {
                    ref mut is_break,
                    ref mut running,
                    ref mut remaining_sec,
                    ..
                } = p.data
                {
                    *is_break = rt.is_break;
                    *running = rt.running;
                    *remaining_sec = rt.remaining_sec;
                }
            }
        });
    }
}

pub fn snapshot_shared_prayer_and_weather_cities() -> (String, String) {
    store::with_store(|st| (st.prayer_location.clone(), st.weather_city.clone()))
}

pub fn compute_shared_prayer_times() -> Option<(String, [String; 5])> {
    store::with_store(|st| {
        let (loc, entries, _) = store::compute_prayer_entries_cached(st)?;
        if entries.len() < 5 {
            return None;
        }
        Some((
            loc,
            [
                entries[0].time.clone(),
                entries[1].time.clone(),
                entries[2].time.clone(),
                entries[3].time.clone(),
                entries[4].time.clone(),
            ],
        ))
    })
}

pub fn fetch_live_weather_summary(city: &str) -> Option<(String, i32, i32)> {
    let (_, lat, lon) = store::geocode_city_coords_only(city)?;
    let url = format!(
        "https://api.open-meteo.com/v1/forecast?latitude={lat:.4}&longitude={lon:.4}&current=temperature_2m,weather_code&timezone=auto"
    );
    let agent = ureq::AgentBuilder::new()
        .timeout(std::time::Duration::from_secs(6))
        .build();
    let resp = agent.get(&url).call().ok()?;
    let raw = resp.into_string().ok()?;
    let v: serde_json::Value = serde_json::from_str(&raw).ok()?;
    let temp = v["current"]["temperature_2m"].as_f64()?.round() as i32;
    let code = v["current"]["weather_code"].as_i64().unwrap_or(0) as i32;
    Some((city.to_string(), temp, code))
}

pub fn resolve_city_tz_hours(city: &str, lon: f64) -> Option<f64> {
    if let Some((_, _, _, tz)) = store::lookup_known_city(city) {
        return Some(tz);
    }
    let cached = store::with_store(|st| {
        if st.prayer_location.eq_ignore_ascii_case(city.trim()) {
            st.prayer_tz
        } else {
            None
        }
    });
    if cached.is_some() {
        return cached;
    }
    if lon.is_finite() {
        return Some((lon / 15.0).round().clamp(-12.0, 14.0));
    }
    None
}

pub fn compute_datetime_for_tz_hours(tz_hours: f64) -> (i32, u32, u32, u32, u32) {
    let unix_secs = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .map(|d| d.as_secs() as i64)
        .unwrap_or(0);
    store::compute_target_city_datetime(unix_secs, tz_hours)
}

pub fn stop_ambient_sound(app: Option<&AppHandle>) {
    let was_playing = AMBIENT_PLAYING.swap(false, Ordering::SeqCst);
    if !was_playing {
        return;
    }
    if let Some(a) = app.or_else(|| APP_HANDLE.get()) {
        let _ = a.emit(
            "gili:ambient-control",
            serde_json::json!({
                "preset": "rain",
                "playing": false,
                "volume": 0.0,
            }),
        );
    }
}

pub fn is_native_flyout_open() -> bool {
    HOST.get().map(|h| h.is_open()).unwrap_or(false)
}

pub fn close_native_flyout() {
    if is_native_flyout_open() {
        let snap = host().snapshot_view();
        actions::persist_view_snapshot_async(snap);
    }
    OPEN_GEN.fetch_add(1, Ordering::SeqCst);
    let prev = active_target_store()
        .lock()
        .ok()
        .and_then(|mut g| g.take());
    if prev.is_some() {
        record_dismissed(prev);
    }
    if let Some(h) = HOST.get() {
        h.close();
    }
}

pub fn destroy_native() {
    stop_ambient_sound(None);
    OPEN_GEN.fetch_add(1, Ordering::SeqCst);
    if let Ok(mut g) = active_target_store().lock() {
        *g = None;
    }
    if let Some(h) = HOST.get() {
        h.destroy();
    }
}

fn resolve_dimensions(target: &str) -> (f64, f64) {
    if let Some(mod_id) = ModulePopoverId::from_id(target) {
        let (w, h) = mod_id.dimensions();
        return (w as f64, h as f64);
    }
    let low = target.trim().to_ascii_lowercase();
    if low == "search_apps" || low.starts_with("search:") {
        return (740.0, 700.0);
    }
    crate::taskbar_flyout::get_flyout_dimensions_for_target(target)
}

fn resolve_theme(theme_opt: Option<&str>) -> (FlyoutThemeMode, bool) {
    let (hint_glass, hint_light) = crate::window_backdrop::get_shared_theme_hint();
    let mode = match theme_opt {
        Some(t) if t.eq_ignore_ascii_case("liquid") => FlyoutThemeMode::Liquid,
        Some(t) if t.eq_ignore_ascii_case("solid") => FlyoutThemeMode::Solid,
        _ => {
            if hint_glass {
                FlyoutThemeMode::Liquid
            } else {
                FlyoutThemeMode::Solid
            }
        }
    };
    (mode, hint_light)
}

pub fn toggle_native_flyout_for_app(
    app: &AppHandle,
    target: &str,
    anchor: Option<(i32, i32, i32, i32)>,
    dock_pos: Option<&str>,
    theme_opt: Option<&str>,
) {
    ensure_event_handler(app);
    let next_canon = canonical_target_key(target);
    if is_native_flyout_open() {
        let same = active_target_store()
            .lock()
            .ok()
            .and_then(|g| g.clone())
            .is_some_and(|cur| canonical_target_key(&cur) == next_canon);
        if same {
            close_native_flyout();
            return;
        }
    } else if let Some((prev_canon, dismissed_at, dismiss_pt)) = last_dismissed_store()
        .lock()
        .ok()
        .and_then(|mut g| g.take())
    {
        let mut now_pt = POINT::default();
        unsafe {
            let _ = GetCursorPos(&mut now_pt);
        }
        if should_suppress_same_spot_reopen(
            &prev_canon,
            &next_canon,
            dismissed_at.elapsed().as_millis(),
            dismiss_pt,
            now_pt,
        ) {
            return;
        }
    }
    open_native_flyout_for_app(app, target, anchor, dock_pos, theme_opt);
}

pub fn open_native_flyout_for_app(
    app: &AppHandle,
    target: &str,
    anchor: Option<(i32, i32, i32, i32)>,
    dock_pos: Option<&str>,
    theme_opt: Option<&str>,
) {
    open_native_flyout_internal(app, target, anchor, dock_pos, theme_opt, false);
}

pub(crate) fn switch_native_flyout_for_app(app: &AppHandle, target: &str) {
    open_native_flyout_internal(app, target, None, None, None, true);
}

fn open_native_flyout_internal(
    app: &AppHandle,
    target: &str,
    anchor: Option<(i32, i32, i32, i32)>,
    dock_pos: Option<&str>,
    theme_opt: Option<&str>,
    preserve_anchor: bool,
) {
    ensure_event_handler(app);
    if is_native_flyout_open() {
        actions::persist_view_snapshot_async(host().snapshot_view());
    }
    if let Ok(mut g) = last_dismissed_store().lock() {
        *g = None;
    }
    let resolved_anchor = if anchor.is_some() {
        if let Ok(mut g) = last_anchor_store().lock() {
            *g = anchor;
        }
        anchor
    } else if preserve_anchor {
        last_anchor_store().lock().ok().and_then(|g| *g)
    } else {
        if let Ok(mut g) = last_anchor_store().lock() {
            *g = None;
        }
        None
    };

    let (dock_live_pos, dock_live_style) =
        crate::taskbar_native_bridge::current_dock_position_and_style();
    let resolved_pos = if let Some(p) = dock_pos {
        if let Ok(mut g) = last_dock_pos_store().lock() {
            *g = p.to_string();
        }
        p.to_string()
    } else if crate::native_flags::is_native_taskbar_enabled() {
        dock_live_pos.to_string()
    } else {
        last_dock_pos_store()
            .lock()
            .map(|g| g.clone())
            .unwrap_or_else(|_| "bottom".to_string())
    };
    let effective_theme = theme_opt.or_else(|| {
        crate::native_flags::is_native_taskbar_enabled().then_some(dock_live_style)
    });

    let (fw, fh) = resolve_dimensions(target);
    let placement = compute_flyout_placement(fw, fh, resolved_anchor, &resolved_pos);
    let (theme, is_light) = resolve_theme(effective_theme);
    let lang = resolve_language();
    let (view, auto_focus) = build_initial_view(target, lang, app);

    let gen = OPEN_GEN.fetch_add(1, Ordering::SeqCst) + 1;
    if let Ok(mut g) = active_target_store().lock() {
        *g = Some(target.to_string());
    }
    let _ = app.emit(
        "taskbar-flyout-state-changed",
        serde_json::json!({ "isOpen": true, "target": target }),
    );
    host().open(placement, view, theme, is_light, auto_focus);
    spawn_async_hydration(host(), gen, target.to_string(), app.clone());
}

#[tauri::command]
pub fn toggle_native_module_popover(
    app: AppHandle,
    module_id: String,
    trigger_rect: Option<crate::taskbar_flyout::FlyoutTriggerRect>,
    dock_position: Option<String>,
    theme: Option<String>,
) -> bool {
    if ModulePopoverId::from_id(&module_id).is_none() {
        return false;
    }
    let anchor = trigger_rect.and_then(|r| {
        let navbar_win = crate::navbar_window::get_active_navbar_window(&app)?;
        let scale = crate::effective_webview_scale(navbar_win.scale_factor().unwrap_or(1.0));
        let raw_hwnd = navbar_win.hwnd().ok()?;
        let mut wr = RECT::default();
        if unsafe { GetWindowRect(HWND(raw_hwnd.0), &mut wr).is_err() }
            || wr.left <= -5000
            || wr.top <= -5000
        {
            return None;
        }
        Some((
            wr.left + (r.x * scale).round() as i32,
            wr.top + (r.y * scale).round() as i32,
            (r.width * scale).round() as i32,
            (r.height * scale).round() as i32,
        ))
    });
    toggle_native_flyout_for_app(
        &app,
        &module_id,
        anchor,
        dock_position.as_deref(),
        theme.as_deref(),
    );
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn canonical_target_unifies_search_and_module_aliases() {
        assert_eq!(canonical_target_key("search"), "search");
        assert_eq!(canonical_target_key("search_apps"), "search");
        assert_eq!(canonical_target_key("search:calc"), "search");
        assert_eq!(
            canonical_target_key("privasi_kamera_mik"),
            canonical_target_key("module:privasi_kamera_mic")
        );
        assert_eq!(
            canonical_target_key("quickSettings"),
            canonical_target_key("quicksettings")
        );
    }

    #[test]
    fn same_spot_reopen_guard_blocks_only_fast_same_target_clicks() {
        let p0 = POINT { x: 500, y: 1040 };
        assert!(should_suppress_same_spot_reopen(
            "search",
            "search",
            120,
            p0,
            POINT { x: 515, y: 1030 }
        ));
        assert!(!should_suppress_same_spot_reopen(
            "search",
            "start",
            120,
            p0,
            p0
        ));
        assert!(!should_suppress_same_spot_reopen(
            "search",
            "search",
            500,
            p0,
            p0
        ));
        assert!(!should_suppress_same_spot_reopen(
            "search",
            "search",
            100,
            p0,
            POINT { x: 580, y: 1040 }
        ));
    }

    #[test]
    fn search_apps_uses_full_search_dimensions_and_live_notif_store_works() {
        assert_eq!(resolve_dimensions("search_apps"), (740.0, 700.0));
        assert_eq!(resolve_dimensions("search:rust"), (740.0, 700.0));

        clear_live_notifications();
        record_live_notification(
            "Mail".into(),
            Some("Microsoft.Mail".into()),
            "Invoice".into(),
            "Ready".into(),
        );
        let list = snapshot_live_notifications();
        assert_eq!(list.len(), 1);
        assert_eq!(list[0].app_name, "Mail");
        dismiss_live_notification(&list[0].id);
        assert!(snapshot_live_notifications().is_empty());

        let adj = adjust_focus_minutes(-500);
        assert_eq!(adj.minutes, 15);
        let adj2 = adjust_focus_minutes(500);
        assert_eq!(adj2.minutes, 240);
    }

    #[test]
    fn batch3_calendar_countdown_world_clock_and_timer_runtime_guards() {
        // F18: March 2026 starts on Sunday -> Monday-first puts day 1 at col 6, Sunday-first at col 0
        let mon0 = store::build_calendar_cells_for_month(2026, 3, None, true);
        let sun0 = store::build_calendar_cells_for_month(2026, 3, None, false);
        assert_eq!(mon0[6], (1, true, false));
        assert!(!mon0[5].1);
        assert_eq!(sun0[0], (1, true, false));

        // F21: Strict date parsing rejects invalid calendar dates and huge years without overflow
        assert_eq!(store::compute_countdown_days("2026-02-31"), (i32::MIN, String::new()));
        assert_eq!(
            store::compute_countdown_days("999999999-01-01"),
            (i32::MIN, String::new())
        );
        assert_eq!(store::parse_yyyy_mm_dd("2024-02-29"), Some((2024, 2, 29)));
        assert_eq!(store::parse_yyyy_mm_dd("2025-02-29"), None);
        assert_eq!(store::days_between_date_keys("2026-11-23", "2026-11-25"), Some(2));

        // F23: Dynamic next_idx for schedules/prayer times + DST-aware world clock offsets
        let sched = ["04:30", "11:55", "15:15", "17:54", "19:06"];
        assert_eq!(store::compute_next_time_index_at(&sched, 12 * 60), Some(2));
        assert_eq!(store::compute_next_time_index_at(&sched, 23 * 60), Some(0));

        // 2026-07-15 12:00 UTC -> London BST (+1), New York EDT (-4), Sydney AEST (+10)
        let july_2026 = 1_784_116_800;
        assert_eq!(store::world_clock_offsets_for_unix(july_2026), [7, 9, 1, -4, 10]);
        // 2026-01-15 12:00 UTC -> London GMT (0), New York EST (-5), Sydney AEDT (+11)
        let jan_2026 = 1_768_478_400;
        assert_eq!(store::world_clock_offsets_for_unix(jan_2026), [7, 9, 0, -5, 11]);

        // F20: Background Pomodoro & EyeRest state transitions
        let p = apply_pomodoro_action("toggle");
        assert!(p.running);
        let p2 = apply_pomodoro_action("reset");
        assert!(!p2.running);
        assert_eq!(p2.remaining_sec, 25 * 60);

        let e = apply_eye_rest_action("rest20");
        assert!(e.in_break && e.running && e.remaining_sec == 20);
        let e2 = apply_eye_rest_action("toggle");
        assert!(!e2.running);

        // R07: Target-city local datetime for PrayerTimes across UTC offsets & date rollovers
        // 2026-07-15 12:00 UTC -> Jakarta (+7) = 19:00, Mecca (+3) = 15:00, Mumbai (+5.5) = 17:30
        assert_eq!(store::compute_target_city_datetime(1_784_116_800, 7.0), (2026, 7, 15, 19, 0));
        assert_eq!(store::compute_target_city_datetime(1_784_116_800, 3.0), (2026, 7, 15, 15, 0));
        assert_eq!(store::compute_target_city_datetime(1_784_116_800, 5.5), (2026, 7, 15, 17, 30));
        // 2026-07-15 22:00 UTC -> Jakarta (+7) rolls to 2026-07-16 05:00, London (+1) stays 2026-07-15 23:00
        assert_eq!(store::compute_target_city_datetime(1_784_152_800, 7.0), (2026, 7, 16, 5, 0));
        assert_eq!(store::compute_target_city_datetime(1_784_152_800, 1.0), (2026, 7, 15, 23, 0));

        // R05: Runtime ambient playing state (never loaded as true from disk)
        set_ambient_playing(true);
        assert!(is_ambient_playing());
        set_ambient_playing(false);
        assert!(!is_ambient_playing());
    }
}
