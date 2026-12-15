use crate::native_stores::{self, NativeUnifiedStores, PomodoroMode};
use serde_json::{json, Value};
use std::collections::HashSet;
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, Ordering};
use tauri::Manager;

static MIGRATOR_IN_FLIGHT: AtomicBool = AtomicBool::new(false);

fn migration_sentinel_path() -> PathBuf {
    if let Ok(appdata) = std::env::var("APPDATA") {
        if !appdata.trim().is_empty() {
            return PathBuf::from(appdata)
                .join("com.faiz.notch")
                .join("stores")
                .join(".legacy_ls_migrated_v2");
        }
    }
    std::env::temp_dir().join("gili_legacy_ls_migrated_v2")
}

fn legacy_webview_localstorage_exists() -> bool {
    let Ok(local_app_data) = std::env::var("LOCALAPPDATA") else {
        return false;
    };
    if local_app_data.trim().is_empty() {
        return false;
    }
    let leveldb = PathBuf::from(local_app_data)
        .join("com.faiz.notch")
        .join("EBWebView")
        .join("Default")
        .join("Local Storage")
        .join("leveldb");
    leveldb.exists()
}

fn mark_migration_done() {
    let path = migration_sentinel_path();
    if let Some(parent) = path.parent() {
        let _ = std::fs::create_dir_all(parent);
    }
    let _ = std::fs::write(&path, b"migrated_v2");
}

pub fn is_migration_done() -> bool {
    migration_sentinel_path().exists()
}

fn is_empty_json(v: &Value) -> bool {
    match v {
        Value::Null => true,
        Value::Array(a) => a.is_empty(),
        Value::Object(m) => m.is_empty(),
        Value::String(s) => s.trim().is_empty(),
        _ => false,
    }
}

/// Non-destructively merges migrated legacy WebView2 `localStorage` data into `NativeUnifiedStores`.
/// Never overwrites items the user already saved in v5.4.0.
pub fn merge_legacy_payload_into_stores(
    stores: &mut NativeUnifiedStores,
    payload: &Value,
) -> Vec<&'static str> {
    let mut changed: Vec<&'static str> = Vec::new();
    let Some(obj) = payload.as_object() else {
        return changed;
    };

    // 1. Todos (merge non-destructively by normalized text)
    if let Some(legacy_todos) = obj.get("todos").and_then(|v| v.as_array()) {
        if !legacy_todos.is_empty() {
            let existing = stores.todos.as_array().cloned().unwrap_or_default();
            if existing.is_empty() {
                stores.todos = Value::Array(legacy_todos.clone());
                changed.push("todos");
            } else {
                let mut seen: HashSet<String> = existing
                    .iter()
                    .filter_map(|t| t.get("text").and_then(|v| v.as_str()))
                    .map(|s| s.trim().to_ascii_lowercase())
                    .collect();
                let mut merged = existing;
                let mut added = false;
                for item in legacy_todos {
                    let key = item
                        .get("text")
                        .and_then(|v| v.as_str())
                        .unwrap_or("")
                        .trim()
                        .to_ascii_lowercase();
                    if !key.is_empty() && seen.insert(key) {
                        merged.push(item.clone());
                        added = true;
                    }
                }
                if added {
                    stores.todos = Value::Array(merged);
                    changed.push("todos");
                }
            }
        }
    }

    // 2. Mini Notes (merge non-destructively by title + content)
    if let Some(legacy_notes) = obj.get("notes").and_then(|v| v.as_array()) {
        if !legacy_notes.is_empty() {
            let existing = stores.notes.as_array().cloned().unwrap_or_default();
            if existing.is_empty() {
                stores.notes = Value::Array(legacy_notes.clone());
                changed.push("notes");
            } else {
                let note_sig = |n: &Value| {
                    let title = n.get("title").and_then(|v| v.as_str()).unwrap_or("").trim();
                    let content = n.get("content").and_then(|v| v.as_str()).unwrap_or("").trim();
                    format!("{}::{}", title.to_ascii_lowercase(), content.to_ascii_lowercase())
                };
                let mut seen: HashSet<String> = existing.iter().map(note_sig).collect();
                let mut merged = existing;
                let mut added = false;
                for item in legacy_notes {
                    let sig = note_sig(item);
                    if sig != "::" && seen.insert(sig) {
                        merged.push(item.clone());
                        added = true;
                    }
                }
                if added {
                    stores.notes = Value::Array(merged);
                    changed.push("notes");
                }
            }
        }
    }

    // 3. Clipboard (only fill if native clipboard is empty)
    if let Some(legacy_clip) = obj.get("clipboard").and_then(|v| v.as_array()) {
        if !legacy_clip.is_empty() && is_empty_json(&stores.clipboard) {
            stores.clipboard = Value::Array(legacy_clip.clone());
            changed.push("clipboard");
        }
    }

    // 4. Water, Habit, Prayer, Shelf (only fill if currently empty)
    for (key, target) in [
        ("water", &mut stores.water),
        ("habit", &mut stores.habit),
        ("prayer", &mut stores.prayer),
        ("shelf", &mut stores.shelf),
    ] {
        if let Some(val) = obj.get(key) {
            if !is_empty_json(val) && is_empty_json(target) {
                *target = val.clone();
                changed.push(key);
            }
        }
    }

    // 5. Pomodoro custom settings (adopt only if native pomodoro is still untouched default)
    if let Some(p) = obj.get("pomodoro").and_then(|v| v.as_object()) {
        let is_default_pomo = stores.pomodoro.focus_sec == 1500
            && stores.pomodoro.short_break_sec == 300
            && stores.pomodoro.long_break_sec == 900
            && stores.pomodoro.completed_sessions_today == 0
            && !stores.pomodoro.is_running;
        if is_default_pomo {
            let mut pomo_changed = false;
            if let Some(v) = p.get("focusSec").and_then(|v| v.as_u64()) {
                stores.pomodoro.focus_sec = (v as u32).clamp(60, 5400);
                if stores.pomodoro.mode == PomodoroMode::Focus {
                    stores.pomodoro.remaining_sec = stores.pomodoro.focus_sec;
                }
                pomo_changed = true;
            }
            if let Some(v) = p.get("shortBreakSec").and_then(|v| v.as_u64()) {
                stores.pomodoro.short_break_sec = (v as u32).clamp(60, 1800);
                pomo_changed = true;
            }
            if let Some(v) = p.get("longBreakSec").and_then(|v| v.as_u64()) {
                stores.pomodoro.long_break_sec = (v as u32).clamp(300, 3600);
                pomo_changed = true;
            }
            if let Some(v) = p.get("sessionsPerCycle").and_then(|v| v.as_u64()) {
                stores.pomodoro.sessions_per_cycle = (v as u32).clamp(2, 8);
                pomo_changed = true;
            }
            if let Some(v) = p.get("autoStartNext").and_then(|v| v.as_bool()) {
                stores.pomodoro.auto_start_next = v;
                pomo_changed = true;
            }
            if let Some(v) = p.get("soundOnComplete").and_then(|v| v.as_bool()) {
                stores.pomodoro.sound_on_complete = v;
                pomo_changed = true;
            }
            if let Some(v) = p.get("showIdleTimer").and_then(|v| v.as_bool()) {
                stores.pomodoro.show_idle_timer = v;
                pomo_changed = true;
            }
            if let Some(v) = p.get("muteNotifsOnFocus").and_then(|v| v.as_bool()) {
                stores.pomodoro.mute_notifs_on_focus = v;
                pomo_changed = true;
            }
            if pomo_changed {
                changed.push("pomodoro");
            }
        }
    }

    changed
}

/// Spawns a short-lived invisible WebView2 window ONCE on upgrade from v5.3.x so existing
/// `localStorage` data (To-Do, Mini Notes, Clipboard, Water, Habit, Prayer, Shelf, Pomodoro)
/// is seamlessly copied into `gili_unified_stores.json` and immediately pushed to all native surfaces.
pub fn maybe_spawn_legacy_migrator(app: &tauri::AppHandle) {
    if is_migration_done() {
        return;
    }
    // Clean installs have no legacy EBWebView Local Storage directory -> mark done with zero overhead.
    if !legacy_webview_localstorage_exists() {
        mark_migration_done();
        return;
    }
    if MIGRATOR_IN_FLIGHT.swap(true, Ordering::SeqCst) {
        return;
    }

    let app_handle = app.clone();
    std::thread::spawn(move || {
        // Let native Notch/Taskbar finish first-frame reveal before touching WebView2
        std::thread::sleep(std::time::Duration::from_millis(600));
        if is_migration_done() {
            MIGRATOR_IN_FLIGHT.store(false, Ordering::SeqCst);
            return;
        }

        let build_res = tauri::WebviewWindowBuilder::new(
            &app_handle,
            "legacy_migrator",
            tauri::WebviewUrl::App("index.html?window=legacy_migrator".into()),
        )
        .title("Gili Migration")
        .inner_size(1.0, 1.0)
        .position(-32000.0, -32000.0)
        .decorations(false)
        .transparent(false)
        .shadow(false)
        .visible(false)
        .focused(false)
        .skip_taskbar(true)
        .initialization_script("window.__IS_LEGACY_MIGRATOR__ = true;")
        .build();

        if build_res.is_err() {
            MIGRATOR_IN_FLIGHT.store(false, Ordering::SeqCst);
            return;
        }

        // Safety watchdog: ensure the temporary migrator WebView2 never stays alive >12s
        let app_watch = app_handle.clone();
        std::thread::spawn(move || {
            std::thread::sleep(std::time::Duration::from_secs(12));
            if let Some(w) = app_watch.get_webview_window("legacy_migrator") {
                let _ = w.destroy();
                crate::memory_optimizer::schedule_working_set_trim(800);
            }
            MIGRATOR_IN_FLIGHT.store(false, Ordering::SeqCst);
        });
    });
}

#[tauri::command]
pub fn has_completed_legacy_migration() -> bool {
    is_migration_done()
}

#[tauri::command]
pub fn import_legacy_localstorage_stores(
    app: tauri::AppHandle,
    payload: Value,
) -> Result<bool, String> {
    let mut changed_sections: Vec<&'static str> = Vec::new();
    let updated_snapshot = native_stores::mutate_stores_and_save(|stores| {
        changed_sections = merge_legacy_payload_into_stores(stores, &payload);
        !changed_sections.is_empty()
    })?;

    // Also migrate notch tab preferences if missing in native settings.json
    if let Some(tabs_pref) = payload.get("tabsPreferences") {
        if !is_empty_json(tabs_pref)
            && crate::native_settings_sync::get_setting("opt_tabs_preferences").is_none()
        {
            crate::native_settings_sync::set_setting_in_cache(
                "opt_tabs_preferences",
                tabs_pref.clone(),
                true,
            );
            crate::native_settings_sync::push_current_notch_config_to_sidecar();
        }
    }

    // Also migrate legacy muted notification apps if missing in native settings.json
    if let Some(muted) = payload.get("mutedNotifApps") {
        if !is_empty_json(muted)
            && crate::native_settings_sync::get_setting("gili_muted_notif_apps_v1").is_none()
        {
            crate::native_settings_sync::set_setting_in_cache(
                "gili_muted_notif_apps_v1",
                muted.clone(),
                true,
            );
            crate::taskbar_sidecar_flyouts::sync_notifications_to_all_surfaces();
        }
    }

    mark_migration_done();

    if !changed_sections.is_empty() {
        let mut notch_stores = serde_json::Map::new();
        for sec in &changed_sections {
            match *sec {
                "todos" => {
                    notch_stores.insert("todos".into(), updated_snapshot.todos.clone());
                }
                "notes" => {
                    notch_stores.insert("notes".into(), updated_snapshot.notes.clone());
                }
                "clipboard" => {
                    notch_stores.insert("clipboard".into(), updated_snapshot.clipboard.clone());
                }
                "water" => {
                    notch_stores.insert("water".into(), updated_snapshot.water.clone());
                }
                "habit" => {
                    notch_stores.insert("habit".into(), updated_snapshot.habit.clone());
                }
                "prayer" => {
                    notch_stores.insert("prayer".into(), updated_snapshot.prayer.clone());
                }
                "shelf" => {
                    notch_stores.insert("shelf".into(), updated_snapshot.shelf.clone());
                }
                "pomodoro" => {
                    if let Ok(pv) = serde_json::to_value(&updated_snapshot.pomodoro) {
                        notch_stores.insert("pomodoro".into(), pv);
                    }
                }
                _ => {}
            }
        }
        if !notch_stores.is_empty() {
            crate::taskbar_sidecar_notch::push_notch_sidecar_data(json!({
                "stores": Value::Object(notch_stores)
            }));
        }
        crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
        crate::desktop_widgets_bridge::sync_native_stores_to_widgets();
        crate::standby_window::native_bridge::push_native_standby_data_now();
    }

    if let Some(w) = app.get_webview_window("legacy_migrator") {
        let _ = w.destroy();
        crate::memory_optimizer::schedule_working_set_trim(800);
    }
    MIGRATOR_IN_FLIGHT.store(false, Ordering::SeqCst);

    Ok(!changed_sections.is_empty())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn merge_legacy_payload_imports_and_deduplicates_non_destructively() {
        let mut stores = NativeUnifiedStores {
            schema_version: 1,
            todos: json!([{ "id": 1, "text": "Existing v5.4 task", "completed": false }]),
            notes: json!([{ "id": 1, "title": "Keep", "content": "New note", "colorIdx": 0 }]),
            ..Default::default()
        };

        let legacy = json!({
            "todos": [
                { "id": 10, "text": "Existing v5.4 task", "completed": false },
                { "id": 11, "text": "Old v5.3 task", "completed": false }
            ],
            "notes": [
                { "id": 20, "title": "Keep", "content": "New note", "colorIdx": 0 },
                { "id": 21, "title": "Old Note", "content": "Remember this", "colorIdx": 2 }
            ],
            "clipboard": [
                { "id": 1, "text": "Copied snippet", "pinned": true }
            ],
            "water": { "dailyTargetMl": 2500, "todayMl": 750 }
        });

        let changed = merge_legacy_payload_into_stores(&mut stores, &legacy);
        assert!(changed.contains(&"todos"));
        assert!(changed.contains(&"notes"));
        assert!(changed.contains(&"clipboard"));
        assert!(changed.contains(&"water"));

        assert_eq!(stores.todos.as_array().unwrap().len(), 2);
        assert_eq!(stores.todos[1]["text"], "Old v5.3 task");
        assert_eq!(stores.notes.as_array().unwrap().len(), 2);
        assert_eq!(stores.notes[1]["title"], "Old Note");
        assert_eq!(stores.clipboard.as_array().unwrap().len(), 1);
        assert_eq!(stores.water["todayMl"], 750);
    }
}
