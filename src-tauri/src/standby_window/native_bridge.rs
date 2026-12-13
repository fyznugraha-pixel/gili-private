use super::window_ops::{current_last_input_time, now_monotonic_ms, ResolvedMonitorRect};
use super::{
    context_store, get_config_snapshot, StandbyConfig, StandbyLaunchContext,
    LAST_DISMISS_INPUT_TIME, LAST_DISMISS_MONOTONIC_MS, OPENED_INPUT_TIME,
    OPENED_MONOTONIC_MS, SECONDARY_USER_DISMISSED, STANDBY_CLOSING, STANDBY_OPEN,
};
use serde_json::{json, Value};
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU64, AtomicU8, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::Duration;
use tauri::{AppHandle, Emitter};
use windows::Win32::System::Power::{GetSystemPowerStatus, SYSTEM_POWER_STATUS};

static CPP_STANDBY_MODE: AtomicBool = AtomicBool::new(false);
static STANDBY_NATIVE_HWND: AtomicIsize = AtomicIsize::new(0);
static FEEDER_RUNNING: AtomicBool = AtomicBool::new(false);
static PRAYER_COMPLETED_MASK: AtomicU8 = AtomicU8::new(0);
static PRAYER_MASK_DATE: OnceLock<Mutex<String>> = OnceLock::new();
static CLOSE_GEN: AtomicU64 = AtomicU64::new(0);
const PRAYER_MASK_KEY: &str = "gili_prayer_completed_state_v1";

fn local_date_key() -> String {
    let st = unsafe { windows::Win32::System::SystemInformation::GetLocalTime() };
    format!("{:04}-{:02}-{:02}", st.wYear, st.wMonth, st.wDay)
}

fn current_prayer_mask() -> u8 {
    let today = local_date_key();
    let stores = crate::native_stores::get_stores_snapshot();
    if let Some(arr) = stores.prayer.get("completed").and_then(|v| v.as_array()) {
        let store_date = stores
            .prayer
            .get("completedDate")
            .and_then(|v| v.as_str())
            .unwrap_or("");
        let fallback_date = if store_date.is_empty() {
            crate::native_settings_sync::get_setting(PRAYER_MASK_KEY)
                .and_then(|v| v.get("date").and_then(|d| d.as_str()).map(|s| s.to_string()))
                .unwrap_or_default()
        } else {
            store_date.to_string()
        };
        let is_stale = !fallback_date.is_empty() && fallback_date != today;
        let mask = if is_stale {
            0u8
        } else {
            let mut m = 0u8;
            for (i, v) in arr.iter().take(5).enumerate() {
                if v.as_bool().unwrap_or(false) {
                    m |= 1u8 << i;
                }
            }
            m
        };
        PRAYER_COMPLETED_MASK.store(mask, Ordering::Relaxed);
        return mask;
    }
    let mut cached_date = PRAYER_MASK_DATE
        .get_or_init(|| Mutex::new(String::new()))
        .lock()
        .unwrap_or_else(|e| e.into_inner());
    if *cached_date != today {
        let mut mask = 0u8;
        if let Some(val) = crate::native_settings_sync::get_setting(PRAYER_MASK_KEY) {
            let stored_date = val.get("date").and_then(|v| v.as_str()).unwrap_or("");
            if stored_date == today {
                mask = val.get("mask").and_then(|v| v.as_u64()).unwrap_or(0) as u8;
            }
        }
        PRAYER_COMPLETED_MASK.store(mask, Ordering::Relaxed);
        *cached_date = today;
        return mask;
    }
    PRAYER_COMPLETED_MASK.load(Ordering::Relaxed)
}

pub fn on_sidecar_disconnected(app: Option<&AppHandle>) {
    STANDBY_NATIVE_HWND.store(0, Ordering::Release);
    let was_open = STANDBY_OPEN.swap(false, Ordering::SeqCst);
    STANDBY_CLOSING.store(false, Ordering::SeqCst);
    if let Some(app_h) = app {
        super::deep_eco::exit_deep_eco(app_h);
        if was_open {
            let _ = app_h.emit("standby:visibility-changed", false);
        }
    }
}

pub fn init_standby_renderer_mode_from_env() {
    if let Ok(raw) = std::env::var("GILI_STANDBY_RENDERER") {
        let v = raw.trim().to_ascii_lowercase();
        if v == "webview" || v == "legacy" {
            CPP_STANDBY_MODE.store(false, Ordering::SeqCst);
            return;
        }
    }
    let has_native = crate::inproc_ui_host::resolve_ui_dll_path().is_some()
        || crate::taskbar_sidecar::resolve_sidecar_binary_path().is_some();
    CPP_STANDBY_MODE.store(has_native, Ordering::SeqCst);
}

pub fn is_cpp_standby_mode() -> bool {
    CPP_STANDBY_MODE.load(Ordering::SeqCst)
}

pub fn is_native_standby_foreground() -> bool {
    #[cfg(windows)]
    {
        use windows::Win32::Foundation::HWND;
        use windows::Win32::UI::WindowsAndMessaging::{GetClassNameW, GetForegroundWindow};
        let fg = unsafe { GetForegroundWindow() };
        if fg.0.is_null() {
            return false;
        }
        let cached = STANDBY_NATIVE_HWND.load(Ordering::Acquire);
        if cached != 0 && fg == HWND(cached as *mut _) {
            return true;
        }
        let mut cls = [0u16; 64];
        let len = unsafe { GetClassNameW(fg, &mut cls) };
        if len > 0 {
            let name = String::from_utf16_lossy(&cls[..len as usize]);
            if name == "GiliStandbyWindowClass" {
                return true;
            }
        }
    }
    false
}

fn read_battery_json() -> Value {
    let mut sps = SYSTEM_POWER_STATUS::default();
    let ok = unsafe { GetSystemPowerStatus(&mut sps).is_ok() };
    if !ok || (sps.BatteryFlag & 128) != 0 || sps.BatteryLifePercent == 255 {
        return json!({ "present": false, "percent": 100, "charging": false });
    }
    let charging = sps.ACLineStatus == 1 || (sps.BatteryFlag & 8) != 0;
    json!({
        "present": true,
        "percent": sps.BatteryLifePercent.min(100),
        "charging": charging,
    })
}

pub fn build_standby_data_snapshot() -> Value {
    let stores = crate::native_stores::get_stores_snapshot();
    let is_id = crate::native_settings_sync::is_language_id();
    let lang = if is_id { "id" } else { "en" };

    // Pomodoro
    let pomo = &stores.pomodoro;
    let pomo_mode_str = match pomo.mode {
        crate::native_stores::PomodoroMode::Focus => "focus",
        crate::native_stores::PomodoroMode::ShortBreak => "short_break",
        crate::native_stores::PomodoroMode::LongBreak => "long_break",
    };
    let pomo_total = match pomo.mode {
        crate::native_stores::PomodoroMode::Focus => pomo.focus_sec,
        crate::native_stores::PomodoroMode::ShortBreak => pomo.short_break_sec,
        crate::native_stores::PomodoroMode::LongBreak => pomo.long_break_sec,
    }
    .max(1);

    // Todos
    let todos_arr = stores
        .todos
        .as_array()
        .cloned()
        .or_else(|| stores.todos.get("items").and_then(|v| v.as_array()).cloned())
        .unwrap_or_default();
    let total_todos = todos_arr.len();
    let mut done_todos = 0usize;
    let mut pending_todos = Vec::new();
    for item in &todos_arr {
        let completed = item.get("completed").and_then(|v| v.as_bool()).unwrap_or(false);
        if completed {
            done_todos += 1;
        } else if pending_todos.len() < 8 {
            let id = item
                .get("id")
                .map(|v| match v {
                    Value::String(s) => s.clone(),
                    other => other.to_string(),
                })
                .unwrap_or_default();
            let text = item
                .get("text")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .to_string();
            if !text.is_empty() {
                pending_todos.push(json!({ "id": id, "text": text, "completed": false }));
            }
        }
    }

    // Water
    let water_ml = stores
        .water
        .get("todayMl")
        .or_else(|| stores.water.get("todayIntakeMl"))
        .or_else(|| stores.water.get("intakeMl"))
        .and_then(|v| v.as_u64())
        .unwrap_or(0);
    let water_goal = stores
        .water
        .get("dailyTargetMl")
        .or_else(|| stores.water.get("dailyGoalMl"))
        .or_else(|| stores.water.get("goalMl"))
        .and_then(|v| v.as_u64())
        .unwrap_or(2000);
    let water_cup = stores
        .water
        .get("defaultCupMl")
        .or_else(|| stores.water.get("cupMl"))
        .and_then(|v| v.as_u64())
        .unwrap_or(250);

    // System Monitor
    let m = crate::system_monitor::get_system_metrics_internal();

    // Weather + Prayer (reuse live native_background_services cache + offline Kemenag calc)
    let wx = crate::native_background_services::get_cached_weather_for_standby();
    let pr = crate::native_background_services::get_prayer_snapshot_for_standby(
        current_prayer_mask(),
    );

    json!({
        "language": lang,
        "weather": wx,
        "prayer": pr,
        "pomodoro": {
            "mode": pomo_mode_str,
            "remainingSec": pomo.remaining_sec,
            "totalSec": pomo_total,
            "isRunning": pomo.is_running,
            "cycleSession": pomo.cycle_session,
            "sessionsPerCycle": pomo.sessions_per_cycle,
        },
        "todos": {
            "doneCount": done_todos,
            "totalCount": total_todos,
            "pending": pending_todos,
        },
        "water": {
            "intakeMl": water_ml,
            "goalMl": water_goal,
            "cupMl": water_cup,
        },
        "sysmon": {
            "cpuUsage": m.cpu_usage,
            "cpuGhz": m.cpu_speed_ghz,
            "memUsage": m.mem_usage,
            "memUsedGb": m.mem_used_gb,
            "memTotalGb": m.mem_total_gb,
        },
        "battery": read_battery_json(),
    })
}

pub fn push_native_standby_data_now() {
    if !is_cpp_standby_mode() || !STANDBY_OPEN.load(Ordering::Acquire) {
        return;
    }
    let msg = json!({
        "type": "standby_data_sync",
        "data": build_standby_data_snapshot(),
    });
    let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&format!("{}\n", msg));
}

fn ensure_standby_data_feeder_started() {
    if FEEDER_RUNNING
        .compare_exchange(false, true, Ordering::SeqCst, Ordering::SeqCst)
        .is_err()
    {
        return;
    }
    std::thread::Builder::new()
        .name("gili-standby-native-feeder".into())
        .spawn(|| {
            while STANDBY_OPEN.load(Ordering::Acquire) && is_cpp_standby_mode() {
                let sleep_ms = if super::deep_eco::is_deep_eco_active() {
                    let cfg = get_config_snapshot();
                    if super::deep_eco::standby_uses_system_metrics(&cfg) {
                        2500
                    } else {
                        10000
                    }
                } else {
                    1500
                };
                std::thread::sleep(Duration::from_millis(sleep_ms));
                if !STANDBY_OPEN.load(Ordering::Acquire) {
                    break;
                }
                push_native_standby_data_now();
            }
            FEEDER_RUNNING.store(false, Ordering::SeqCst);
        })
        .ok();
}

pub fn open_native_standby(
    app: &AppHandle,
    target: &ResolvedMonitorRect,
    cfg: &StandbyConfig,
    ctx: &StandbyLaunchContext,
    top_most: bool,
    should_focus: bool,
    animate: bool,
) -> bool {
    if !crate::taskbar_sidecar::is_sidecar_connected() {
        let _ = crate::taskbar_sidecar::start_taskbar_sidecar(app);
        for _ in 0..24 {
            if crate::taskbar_sidecar::is_sidecar_connected() {
                break;
            }
            std::thread::sleep(Duration::from_millis(25));
        }
    }
    if !crate::taskbar_sidecar::is_sidecar_connected() {
        return false;
    }

    CLOSE_GEN.fetch_add(1, Ordering::SeqCst);
    STANDBY_CLOSING.store(false, Ordering::SeqCst);
    OPENED_INPUT_TIME.store(current_last_input_time(), Ordering::SeqCst);
    OPENED_MONOTONIC_MS.store(now_monotonic_ms(), Ordering::SeqCst);
    STANDBY_OPEN.store(true, Ordering::SeqCst);

    let payload = json!({
        "type": "standby_open",
        "monitor": {
            "id": target.id,
            "isPrimary": target.is_primary,
            "left": target.left,
            "top": target.top,
            "width": target.width,
            "height": target.height,
        },
        "topMost": top_most,
        "shouldFocus": should_focus,
        "animate": animate,
        "config": cfg,
        "context": ctx,
        "data": build_standby_data_snapshot(),
    });
    let ok = crate::taskbar_sidecar::send_ndjson_to_sidecar(&format!("{}\n", payload));
    if ok {
        let _ = app.emit("standby:visibility-changed", true);
        ensure_standby_data_feeder_started();
    } else {
        STANDBY_OPEN.store(false, Ordering::SeqCst);
    }
    ok
}

pub fn close_native_standby(app: &AppHandle, smooth: bool) {
    let msg = json!({
        "type": "standby_close",
        "smooth": smooth,
    });
    let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&format!("{}\n", msg));

    if !smooth {
        finalize_native_standby_closed(app);
        return;
    }

    // Safety fallback in case C++ closed confirmation does not arrive within 450ms
    let my_gen = CLOSE_GEN.fetch_add(1, Ordering::SeqCst) + 1;
    let app_clone = app.clone();
    std::thread::spawn(move || {
        std::thread::sleep(Duration::from_millis(450));
        if CLOSE_GEN.load(Ordering::Acquire) == my_gen && STANDBY_CLOSING.load(Ordering::Acquire) {
            finalize_native_standby_closed(&app_clone);
        }
    });
}

fn finalize_native_standby_closed(app: &AppHandle) {
    super::deep_eco::exit_deep_eco(app);
    STANDBY_NATIVE_HWND.store(0, Ordering::Release);
    let was_open = STANDBY_OPEN.swap(false, Ordering::SeqCst);
    CLOSE_GEN.fetch_add(1, Ordering::SeqCst);
    STANDBY_CLOSING.store(false, Ordering::SeqCst);
    if was_open {
        LAST_DISMISS_MONOTONIC_MS.store(now_monotonic_ms(), Ordering::SeqCst);
        LAST_DISMISS_INPUT_TIME.store(current_last_input_time(), Ordering::SeqCst);
        let _ = app.emit("standby:visibility-changed", false);
        crate::memory_optimizer::schedule_working_set_trim(900);
    }
}

pub fn push_native_standby_config(cfg: &StandbyConfig, ctx: Option<&StandbyLaunchContext>) {
    if !is_cpp_standby_mode() || !STANDBY_OPEN.load(Ordering::Acquire) {
        return;
    }
    let msg = if let Some(c) = ctx {
        json!({ "type": "standby_config_sync", "config": cfg, "context": c })
    } else {
        json!({ "type": "standby_config_sync", "config": cfg })
    };
    let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&format!("{}\n", msg));
}

pub fn push_native_standby_deep_eco(active: bool, dim_enabled: bool) {
    if !is_cpp_standby_mode() || !STANDBY_OPEN.load(Ordering::Acquire) {
        return;
    }
    let msg = json!({
        "type": "standby_deep_eco",
        "active": active,
        "dimEnabled": dim_enabled,
    });
    let _ = crate::taskbar_sidecar::send_ndjson_to_sidecar(&format!("{}\n", msg));
}

pub fn handle_native_standby_opened(val: &Value) {
    if let Some(hwnd) = val.get("hwnd").and_then(|v| v.as_i64()) {
        STANDBY_NATIVE_HWND.store(hwnd as isize, Ordering::Release);
    }
}

pub fn handle_native_standby_closed(app: &AppHandle, val: &Value) {
    let reason = val.get("reason").and_then(|v| v.as_str()).unwrap_or("");
    if matches!(reason, "user_esc" | "user_close_btn" | "user_click" | "wm_close") {
        if context_store()
            .lock()
            .map(|g| g.trigger == "secondary_permanent")
            .unwrap_or(false)
        {
            SECONDARY_USER_DISMISSED.store(true, Ordering::SeqCst);
        }
        super::note_manual_dismiss_cooldown();
    }
    finalize_native_standby_closed(app);
}

pub fn handle_native_standby_action(app: &AppHandle, val: &Value) {
    let action = val.get("action").and_then(|v| v.as_str()).unwrap_or("");
    let id = val.get("id").and_then(|v| v.as_str()).unwrap_or("");
    let value = val.get("value").and_then(|v| v.as_f64()).unwrap_or(0.0);

    match action {
        "close" => {
            super::close_standby_window(app.clone());
        }
        "open_settings" => {
            crate::show_or_create_settings_window(app, Some("standby".to_string()));
        }
        "save_config" => {
            if let Some(payload) = val.get("payload") {
                if let Ok(cfg) = serde_json::from_value::<StandbyConfig>(payload.clone()) {
                    let _ = super::save_standby_config(app.clone(), cfg);
                }
            }
        }
        "pomo_cmd" => {
            if let Ok(pomo) = crate::native_stores::apply_pomodoro_command(id) {
                if pomo.mute_notifs_on_focus {
                    let focus_dnd = pomo.is_running
                        && pomo.mode == crate::native_stores::PomodoroMode::Focus;
                    let _ = crate::windows_dnd::set_windows_dnd(focus_dnd);
                }
                crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                    "pomodoro": pomo,
                }));
            }
            push_native_standby_data_now();
            crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
        }
        "todo_toggle" => {
            if !id.is_empty() {
                let stores = crate::native_stores::get_stores_snapshot();
                let mut arr = stores
                    .todos
                    .as_array()
                    .cloned()
                    .or_else(|| stores.todos.get("items").and_then(|v| v.as_array()).cloned())
                    .unwrap_or_default();
                for item in &mut arr {
                    let item_id = item
                        .get("id")
                        .map(|v| match v {
                            Value::String(s) => s.clone(),
                            other => other.to_string(),
                        })
                        .unwrap_or_default();
                    if item_id == id {
                        if let Some(obj) = item.as_object_mut() {
                            let cur = obj.get("completed").and_then(|v| v.as_bool()).unwrap_or(false);
                            obj.insert("completed".to_string(), Value::Bool(!cur));
                        }
                        break;
                    }
                }
                let next_todos = if let Some(mut obj) = stores.todos.as_object().cloned() {
                    obj.insert("items".to_string(), Value::Array(arr));
                    Value::Object(obj)
                } else {
                    Value::Array(arr)
                };
                let _ = crate::native_stores::update_store_section("todos", next_todos.clone());
                crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                    "todos": next_todos,
                }));
                push_native_standby_data_now();
                crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
            }
        }
        "water_add" => {
            let add_ml = (value.round() as u64).max(50);
            let today = local_date_key();
            let stores = crate::native_stores::get_stores_snapshot();
            let mut obj = stores.water.as_object().cloned().unwrap_or_default();
            let prev_date = obj
                .get("lastResetDate")
                .or_else(|| obj.get("date"))
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .to_string();
            let rolled_over = !prev_date.is_empty() && prev_date != today;
            let cur = if rolled_over {
                0
            } else {
                obj.get("todayMl")
                    .or_else(|| obj.get("todayIntakeMl"))
                    .or_else(|| obj.get("intakeMl"))
                    .and_then(|v| v.as_u64())
                    .unwrap_or(0)
            };
            let goal = obj
                .get("dailyGoalMl")
                .or_else(|| obj.get("dailyTargetMl"))
                .or_else(|| obj.get("goalMl"))
                .and_then(|v| v.as_u64())
                .unwrap_or(2000)
                .max(250);
            let next = cur.saturating_add(add_ml);
            obj.insert("lastResetDate".to_string(), json!(today));
            obj.insert("todayMl".to_string(), json!(next));
            obj.insert("todayIntakeMl".to_string(), json!(next));
            obj.insert("intakeMl".to_string(), json!(next));
            let (_, _, _, hh, mm, _, _) = gili_widgets::widgets::local_datetime_parts();
            let mut recs = if rolled_over {
                Vec::new()
            } else {
                obj.get("todayRecords")
                    .and_then(|v| v.as_array())
                    .cloned()
                    .unwrap_or_default()
            };
            let next_rec_id = recs
                .iter()
                .filter_map(|r| r.get("id").and_then(|v| v.as_i64()))
                .max()
                .unwrap_or(0)
                + 1;
            recs.push(json!({
                "id": next_rec_id,
                "amountMl": add_ml,
                "hour": hh,
                "minute": mm,
                "timeLabel": format!("{:02}:{:02}", hh, mm),
            }));
            obj.insert("todayRecords".to_string(), Value::Array(recs));
            let mut week = obj
                .get("weekMl")
                .and_then(|v| v.as_array())
                .cloned()
                .unwrap_or_else(|| vec![json!(0); 7]);
            while week.len() < 7 {
                week.push(json!(0));
            }
            if rolled_over {
                week.remove(0);
                week.push(json!(next));
            } else {
                week[6] = json!(next);
            }
            obj.insert("weekMl".to_string(), Value::Array(week));
            let thresh_pct = obj
                .get("streakThresholdPct")
                .and_then(|v| v.as_u64())
                .unwrap_or(80)
                .clamp(50, 100);
            let thresh_ml = (goal * thresh_pct) / 100;
            let last_streak_date = obj
                .get("lastStreakDate")
                .and_then(|v| v.as_str())
                .unwrap_or("");
            if cur < thresh_ml && next >= thresh_ml && last_streak_date != today {
                let cur_streak = obj.get("currentStreak").and_then(|v| v.as_i64()).unwrap_or(0) + 1;
                let best_streak = obj.get("bestStreak").and_then(|v| v.as_i64()).unwrap_or(0).max(cur_streak);
                obj.insert("currentStreak".to_string(), json!(cur_streak));
                obj.insert("bestStreak".to_string(), json!(best_streak));
                obj.insert("lastStreakDate".to_string(), json!(today));
            }
            let val = Value::Object(obj);
            let _ = crate::native_stores::update_store_section("water", val.clone());
            crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                "water": val,
            }));
            push_native_standby_data_now();
            crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
        }
        "prayer_toggle" => {
            let idx = (value.round() as i32).clamp(0, 4) as usize;
            let cur = current_prayer_mask();
            let next = cur ^ (1u8 << idx);
            PRAYER_COMPLETED_MASK.store(next, Ordering::Relaxed);
            let today = local_date_key();
            if let Some(m) = PRAYER_MASK_DATE.get() {
                *m.lock().unwrap_or_else(|e| e.into_inner()) = today.clone();
            }
            let completed_arr: Vec<bool> = (0..5).map(|i| (next & (1u8 << i)) != 0).collect();
            let stores = crate::native_stores::get_stores_snapshot();
            let mut pr = stores.prayer.as_object().cloned().unwrap_or_default();
            pr.insert("completed".to_string(), json!(completed_arr));
            pr.insert("completedDate".to_string(), json!(today));
            let _ = crate::native_stores::update_store_section("prayer", Value::Object(pr));
            crate::native_settings_sync::set_setting_in_cache(
                PRAYER_MASK_KEY,
                json!({ "date": today, "mask": next }),
                true,
            );
            crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                "prayer": { "completed": completed_arr },
            }));
            push_native_standby_data_now();
            crate::native_background_services::trigger_prayer_refresh_now();
        }
        "smtc_action" => {
            let cmd = id.to_string();
            tauri::async_runtime::spawn(async move {
                let _ = crate::run_smtc_action(cmd).await;
            });
        }
        "smtc_seek" => {
            let sec = value.max(0.0);
            tauri::async_runtime::spawn(async move {
                let _ = crate::run_smtc_seek(sec).await;
            });
        }
        _ => {}
    }
}
