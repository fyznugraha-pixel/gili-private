use std::path::{Path, PathBuf};
use serde_json::{Map, Value};
use super::types::{AppearanceWidgetState, WidgetStateSnapshot, DEFAULT_ENABLED_TABS};

const VALID_POSITIONS: &[&str] = &[
    "top", "top-left", "top-right", "left", "right", "bottom-left", "bottom", "bottom-right",
];

pub fn legacy_settings_path() -> Option<PathBuf> {
    let appdata = std::env::var("APPDATA").ok().filter(|s| !s.is_empty())?;
    Some(PathBuf::from(appdata).join("com.faiz.notch").join("settings.json"))
}

pub fn try_import_legacy_settings(snapshot: &mut WidgetStateSnapshot) -> bool {
    legacy_settings_path()
        .is_some_and(|path| import_legacy_settings_from_path(&path, snapshot))
}

pub fn resolve_theme_mode(opacity: f32, blur: f32) -> &'static str {
    if opacity >= 0.96 && blur <= 2.0 { "solid" } else if opacity >= 0.66 { "glass" } else { "clear" }
}

pub fn import_legacy_settings_from_path(path: &Path, snapshot: &mut WidgetStateSnapshot) -> bool {
    let Ok(raw) = std::fs::read_to_string(path) else { return false };
    let Ok(Value::Object(map)) = serde_json::from_str::<Value>(&raw) else { return false };

    if let Some(lang) = map.get("opt_language").and_then(Value::as_str).filter(|l| *l == "en" || *l == "id") {
        snapshot.language = lang.to_string();
    }

    let app = &mut snapshot.appearance;
    if let Some(theme) = map.get("opt_theme").and_then(Value::as_str).filter(|t| *t == "light" || *t == "dark") {
        app.is_light_mode = theme == "light";
    }
    if let Some(op) = map.get("opt_opacity").and_then(Value::as_f64) {
        app.opacity = (op as f32).clamp(0.15, 1.0);
    }
    if let Some(bl) = map.get("opt_blur").and_then(Value::as_f64) {
        app.blur = (bl as f32).clamp(0.0, 100.0);
    }
    app.theme_mode = resolve_theme_mode(app.opacity, app.blur).to_string();

    if let Some(accent) = map.get("opt_accent").and_then(Value::as_str)
        .filter(|a| a.starts_with('#') && (a.len() == 7 || a.len() == 4)) {
        app.accent = accent.to_string();
    }
    if let Some(shape) = map.get("notch_shape").and_then(Value::as_str).filter(|s| *s == "notch" || *s == "island") {
        app.shape = shape.to_string();
    }
    if let Some(pos) = map.get("opt_position").and_then(Value::as_str).filter(|p| VALID_POSITIONS.contains(p)) {
        app.position = pos.to_string();
    }
    if let Some(off) = map.get("island_top_offset").and_then(Value::as_f64) {
        app.top_offset = (off as f32).clamp(6.0, 16.0);
    }
    if let Some(ears) = map.get("opt_ears").and_then(Value::as_bool) { app.ears = ears; }
    if let Some(ac) = map.get("opt_auto_compact").and_then(Value::as_bool) { app.auto_compact = ac; }
    import_sizes_and_layout(&map, app);
    import_tabs(&map, snapshot);
    true
}

fn import_sizes_and_layout(map: &Map<String, Value>, app: &mut AppearanceWidgetState) {
    if let Some(sz) = map.get("opt_idle_size").and_then(Value::as_str)
        .filter(|s| matches!(*s, "compact" | "default" | "large")) {
        app.idle_size = sz.to_string();
    }
    if let Some(sz) = map.get("opt_tab_size").and_then(Value::as_str)
        .filter(|s| matches!(*s, "compact" | "default" | "large")) {
        app.tab_size = sz.to_string();
    }
    if let Some(sz) = map.get("opt_font_size").and_then(Value::as_str)
        .filter(|s| matches!(*s, "small" | "default" | "large")) {
        app.font_size = sz.to_string();
    }
    if let Some(Value::Object(layout)) = map.get("opt_idle_layout") {
        if let Some(l) = layout.get("left").and_then(Value::as_str) { app.idle_left = l.to_string(); }
        if let Some(c) = layout.get("center").and_then(Value::as_str) { app.idle_center = c.to_string(); }
        if let Some(r) = layout.get("right").and_then(Value::as_str) { app.idle_right = r.to_string(); }
    }
}

fn import_tabs(map: &Map<String, Value>, snapshot: &mut WidgetStateSnapshot) {
    let Some(Value::Object(prefs)) = map.get("opt_tabs_preferences") else { return };
    if let Some(dots) = prefs.get("showPageDots").and_then(Value::as_bool) {
        snapshot.tabs.show_page_dots = dots;
    }
    if let Some(Value::Array(items)) = prefs.get("items") {
        let enabled: Vec<String> = items
            .iter()
            .filter_map(|entry| {
                let id = entry.get("id").and_then(Value::as_str)?;
                let on = entry.get("enabled").and_then(Value::as_bool).unwrap_or(true);
                (on && DEFAULT_ENABLED_TABS.contains(&id)).then(|| id.to_string())
            })
            .collect();
        if !enabled.is_empty() {
            snapshot.tabs.enabled_tabs = enabled;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_import_legacy_settings_json() {
        let path = std::env::temp_dir().join(format!("gili_legacy_import_{}.json", std::process::id()));
        let sample = r#"{
            "opt_language": "en",
            "opt_theme": "light",
            "opt_opacity": 0.78,
            "opt_blur": 68,
            "notch_shape": "island",
            "opt_position": "top-right",
            "island_top_offset": 12,
            "opt_ears": false,
            "opt_tabs_preferences": {
                "showPageDots": false,
                "items": [{ "id": "todo", "enabled": true }, { "id": "pomodoro", "enabled": false }]
            }
        }"#;
        std::fs::write(&path, sample).unwrap();

        let mut snap = WidgetStateSnapshot::default();
        assert!(import_legacy_settings_from_path(&path, &mut snap));
        let _ = std::fs::remove_file(&path);

        assert_eq!(snap.language, "en");
        assert!(snap.appearance.is_light_mode);
        assert_eq!(snap.appearance.theme_mode, "glass");
        assert_eq!(snap.appearance.shape, "island");
        assert_eq!(snap.appearance.position, "top-right");
        assert_eq!(snap.appearance.top_offset, 12.0);
        assert!(!snap.appearance.ears);
        assert!(!snap.tabs.show_page_dots);
        assert_eq!(snap.tabs.enabled_tabs, vec!["todo".to_string()]);
    }
}
