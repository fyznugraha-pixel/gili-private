use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex, OnceLock};
use std::time::{SystemTime, UNIX_EPOCH};

pub mod calculators;
pub mod legacy_import;
pub mod more_types;
pub mod mutations;
pub mod os_ingest;
pub mod service_updates;
pub mod types;

pub use more_types::*;
pub use types::*;

type StateListener = Arc<dyn Fn() + Send + Sync>;

static WIDGET_STATE: OnceLock<Mutex<WidgetStateSnapshot>> = OnceLock::new();
static STATE_LISTENERS: OnceLock<Mutex<Vec<StateListener>>> = OnceLock::new();
static ID_COUNTER: AtomicU64 = AtomicU64::new(1);

#[cfg(test)]
pub(super) static TEST_GUARD: Mutex<()> = Mutex::new(());

fn state_lock() -> &'static Mutex<WidgetStateSnapshot> {
    WIDGET_STATE.get_or_init(|| Mutex::new(load_or_init_snapshot()))
}

fn listeners_lock() -> &'static Mutex<Vec<StateListener>> {
    STATE_LISTENERS.get_or_init(|| Mutex::new(Vec::new()))
}

pub(crate) fn now_ms() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_millis() as u64)
        .unwrap_or(0)
}

pub(crate) fn next_item_id(prefix: &str, ts_ms: u64) -> String {
    let seq = ID_COUNTER.fetch_add(1, Ordering::Relaxed);
    format!("{prefix}_{ts_ms}_{seq}")
}

pub fn state_file_path() -> Option<PathBuf> {
    let appdata = std::env::var("APPDATA").ok().filter(|s| !s.is_empty())?;
    Some(PathBuf::from(appdata).join("com.faiz.gili").join("widget_state.json"))
}

pub fn load_state_from_path(path: &Path) -> Option<WidgetStateSnapshot> {
    let raw = std::fs::read_to_string(path).ok()?;
    serde_json::from_str::<WidgetStateSnapshot>(&raw).ok()
}

pub fn save_state_to_path(path: &Path, snapshot: &WidgetStateSnapshot) -> Result<(), String> {
    if let Some(parent) = path.parent() {
        std::fs::create_dir_all(parent).map_err(|e| e.to_string())?;
    }
    let json = serde_json::to_string_pretty(snapshot).map_err(|e| e.to_string())?;
    let tmp = path.with_extension("json.tmp");
    std::fs::write(&tmp, json).map_err(|e| e.to_string())?;
    if path.exists() {
        let _ = std::fs::remove_file(path);
    }
    std::fs::rename(&tmp, path).map_err(|e| e.to_string())
}

fn load_or_init_snapshot() -> WidgetStateSnapshot {
    if cfg!(test) {
        return WidgetStateSnapshot::default();
    }
    if let Some(path) = state_file_path() {
        if let Some(existing) = load_state_from_path(&path) {
            return existing;
        }
        let mut fresh = WidgetStateSnapshot {
            updated_at_ms: now_ms(),
            ..Default::default()
        };
        legacy_import::try_import_legacy_settings(&mut fresh);
        let _ = save_state_to_path(&path, &fresh);
        return fresh;
    }
    WidgetStateSnapshot::default()
}

pub fn init_widget_state() -> WidgetStateSnapshot {
    state_lock()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
}

pub fn get_widget_state_snapshot() -> WidgetStateSnapshot {
    state_lock()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
}

pub fn subscribe_state_changed(cb: impl Fn() + Send + Sync + 'static) {
    let mut list = listeners_lock().lock().unwrap_or_else(|e| e.into_inner());
    list.push(Arc::new(cb));
}

fn notify_listeners() {
    let list = listeners_lock()
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone();
    for cb in list {
        cb();
    }
}

pub(super) fn persist_snapshot(snapshot: &WidgetStateSnapshot) {
    if cfg!(test) {
        return;
    }
    if let Some(path) = state_file_path() {
        let _ = save_state_to_path(&path, snapshot);
    }
}

pub(super) fn mutate_state<R>(
    persist: bool,
    notify: bool,
    f: impl FnOnce(&mut WidgetStateSnapshot, u64) -> R,
) -> R {
    let ts = now_ms();
    let (result, snapshot_opt) = {
        let mut guard = state_lock().lock().unwrap_or_else(|e| e.into_inner());
        let out = f(&mut guard, ts);
        guard.updated_at_ms = ts;
        let snap = if persist { Some(guard.clone()) } else { None };
        (out, snap)
    };
    if let Some(snap) = snapshot_opt {
        persist_snapshot(&snap);
    }
    if notify {
        notify_listeners();
    }
    result
}

#[cfg(test)]
pub(super) fn reset_state_for_test() {
    let mut guard = state_lock().lock().unwrap_or_else(|e| e.into_inner());
    *guard = WidgetStateSnapshot::default();
}

#[tauri::command]
pub fn get_native_widget_state() -> WidgetStateSnapshot {
    get_widget_state_snapshot()
}

#[tauri::command]
pub fn sync_native_widget_state(snapshot: WidgetStateSnapshot) -> Result<WidgetStateSnapshot, String> {
    let saved = mutate_state(true, true, |state, ts| {
        *state = snapshot;
        state.updated_at_ms = ts;
        state.clone()
    });
    Ok(saved)
}
