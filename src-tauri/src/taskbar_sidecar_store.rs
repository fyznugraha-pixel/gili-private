use serde_json::{json, Value};
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::Mutex;

static STORE_CACHE: Mutex<Option<Value>> = Mutex::new(None);

fn default_store_path() -> PathBuf {
    if let Ok(appdata) = std::env::var("APPDATA") {
        if !appdata.trim().is_empty() {
            return PathBuf::from(appdata)
                .join("com.faiz.notch")
                .join("sidecar_modules_store.json");
        }
    }
    std::env::temp_dir().join("gili_sidecar_modules_store.json")
}

pub fn load_store_from_path(path: &Path) -> Value {
    match fs::read_to_string(path) {
        Ok(raw) => serde_json::from_str::<Value>(&raw).unwrap_or_else(|_| json!({})),
        Err(_) => json!({}),
    }
}

pub fn save_store_to_path(path: &Path, store: &Value) -> Result<(), String> {
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent).map_err(|e| format!("create_dir_all failed: {}", e))?;
    }
    let serialized = serde_json::to_string_pretty(store)
        .map_err(|e| format!("serialize sidecar store failed: {}", e))?;
    let tmp = path.with_extension("json.tmp");
    fs::write(&tmp, serialized.as_bytes()).map_err(|e| format!("write tmp failed: {}", e))?;
    if path.exists() {
        let _ = fs::remove_file(path);
    }
    fs::rename(&tmp, path).map_err(|e| format!("rename tmp failed: {}", e))?;
    Ok(())
}

pub fn load_store() -> Value {
    let mut guard = STORE_CACHE.lock().unwrap_or_else(|e| e.into_inner());
    if let Some(ref cached) = *guard {
        return cached.clone();
    }
    let loaded = load_store_from_path(&default_store_path());
    *guard = Some(loaded.clone());
    loaded
}

pub fn save_store(store: Value) -> Result<(), String> {
    if !store.is_object() {
        return Err("store payload must be a JSON object".into());
    }
    {
        let mut guard = STORE_CACHE.lock().unwrap_or_else(|e| e.into_inner());
        *guard = Some(store.clone());
    }
    save_store_to_path(&default_store_path(), &store)
}

pub fn push_store_to_sidecar() {
    let store = load_store();
    if store.as_object().map(|m| !m.is_empty()).unwrap_or(false) {
        crate::taskbar_sidecar::send_popover_store_sync(&store);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_atomic_disk_store_roundtrip() {
        let p = std::env::temp_dir().join(format!(
            "gili_sidecar_store_test_{}.json",
            std::process::id()
        ));
        let sample = json!({
            "waterMl": 1750,
            "waterGoalMl": 2200,
            "pomoSessions": 4,
            "moodIndex": 0,
            "quickNote": "Halo Gili Native",
            "todos": [
                { "id": "t1", "text": "Uji C++ popover", "done": true }
            ]
        });
        save_store_to_path(&p, &sample).expect("save should succeed");
        let loaded = load_store_from_path(&p);
        assert_eq!(loaded["waterMl"], 1750);
        assert_eq!(loaded["pomoSessions"], 4);
        assert_eq!(loaded["quickNote"], "Halo Gili Native");
        assert_eq!(loaded["todos"][0]["done"], true);
        let _ = fs::remove_file(&p);
    }
}
