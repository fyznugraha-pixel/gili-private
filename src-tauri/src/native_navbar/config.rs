use std::path::{Path, PathBuf};

use serde::{Deserialize, Serialize};
use serde_json::Value;

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
#[serde(default)]
pub struct NavbarConfigData {
    pub enabled: bool,
    pub position: String,
    pub shape: String,
    pub style: String,
    pub opacity: f32,
    pub blur: f32,
    pub accent: String,
    pub custom_color: Option<String>,
    pub taskbar_height: f32,
    pub auto_hide: bool,
    pub hide_windows_taskbar: bool,
    pub clock_24h: bool,
    pub show_seconds: bool,
    pub show_day_of_week: bool,
    pub show_search: bool,
    pub show_task_view: bool,
    pub show_hidden_tray: bool,
    pub show_system_icons: bool,
    pub show_notifications: bool,
    pub show_clock_date: bool,
    pub multi_monitor: bool,
    pub use_gili_start: bool,
    pub use_gili_search: bool,
    pub use_gili_quick_settings: bool,
    pub use_gili_volume_output: bool,
    pub use_gili_notifications_calendar: bool,
    pub use_gili_tray: bool,
}

impl Default for NavbarConfigData {
    fn default() -> Self {
        Self {
            enabled: false, position: "bottom".into(), shape: "floating".into(), style: "dark".into(),
            opacity: 1.0, blur: 24.0, accent: "#3882F6".into(), custom_color: None, taskbar_height: 48.0,
            auto_hide: false, hide_windows_taskbar: false, clock_24h: true, show_seconds: false,
            show_day_of_week: true, show_search: true, show_task_view: true, show_hidden_tray: true,
            show_system_icons: true, show_notifications: true, show_clock_date: true, multi_monitor: false,
            use_gili_start: false, use_gili_search: false, use_gili_quick_settings: false,
            use_gili_volume_output: false, use_gili_notifications_calendar: false, use_gili_tray: false,
        }
    }
}

fn is_valid_hex(s: &str) -> bool {
    let t = s.trim();
    t.starts_with('#') && (t.len() == 4 || t.len() == 7) && t[1..].bytes().all(|b| b.is_ascii_hexdigit())
}

impl NavbarConfigData {
    pub fn normalize(&mut self) {
        if !matches!(self.position.as_str(), "bottom" | "top" | "left" | "right") { self.position = "bottom".into(); }
        if !matches!(self.shape.as_str(), "floating" | "anchored") { self.shape = "floating".into(); }
        if !matches!(self.style.as_str(), "dark" | "light" | "liquid" | "followNotch") { self.style = "dark".into(); }
        if self.opacity > 1.5 { self.opacity /= 100.0; }
        self.opacity = if self.opacity.is_finite() { self.opacity.clamp(0.15, 1.0) } else { 1.0 };
        self.blur = if self.blur.is_finite() { self.blur.clamp(0.0, 100.0) } else { 24.0 };
        self.taskbar_height = if self.taskbar_height.is_finite() { self.taskbar_height.clamp(36.0, 64.0) } else { 48.0 };
        if !is_valid_hex(&self.accent) { self.accent = "#3882F6".into(); }
        self.custom_color = self.custom_color.as_deref().map(str::trim).filter(|s| is_valid_hex(s)).map(str::to_string);
    }

    pub fn apply_json(&mut self, val: &Value) {
        let Some(obj) = val.as_object() else { return };
        let b = |k1: &str, k2: &str| obj.get(k1).or_else(|| obj.get(k2)).and_then(Value::as_bool);
        let s = |k1: &str, k2: &str| obj.get(k1).or_else(|| obj.get(k2)).and_then(Value::as_str);
        let f = |k1: &str, k2: &str| obj.get(k1).or_else(|| obj.get(k2)).and_then(Value::as_f64).map(|v| v as f32);

        if let Some(v) = b("enabled", "enabled") { self.enabled = v; }
        if let Some(v) = s("position", "position") { self.position = v.into(); }
        if let Some(v) = s("shape", "shape") { self.shape = v.into(); }
        if let Some(v) = s("style", "style") { self.style = v.into(); }
        if let Some(v) = f("opacity", "opacity") { self.opacity = v; }
        if let Some(v) = f("blur", "blur") { self.blur = v; }
        if let Some(v) = s("accent", "accent") { self.accent = v.into(); }
        if let Some(v) = obj.get("custom_color").or_else(|| obj.get("customColor")) { self.custom_color = v.as_str().map(str::to_string); }
        if let Some(v) = f("taskbar_height", "taskbarHeight") { self.taskbar_height = v; }
        if let Some(v) = b("auto_hide", "autoHide") { self.auto_hide = v; }
        if let Some(v) = b("hide_windows_taskbar", "hideWindowsTaskbar") { self.hide_windows_taskbar = v; }
        if let Some(v) = b("clock_24h", "clock24h") { self.clock_24h = v; }
        if let Some(v) = b("show_seconds", "showSeconds") { self.show_seconds = v; }
        if let Some(v) = b("show_day_of_week", "showDayOfWeek") { self.show_day_of_week = v; }
        if let Some(v) = b("show_search", "showSearch") { self.show_search = v; }
        if let Some(v) = b("show_task_view", "showTaskView") { self.show_task_view = v; }
        if let Some(v) = b("show_hidden_tray", "showHiddenTray") { self.show_hidden_tray = v; }
        if let Some(v) = b("show_system_icons", "showSystemIcons") { self.show_system_icons = v; }
        if let Some(v) = b("show_notifications", "showNotifications") { self.show_notifications = v; }
        if let Some(v) = b("show_clock_date", "showClockDate") { self.show_clock_date = v; }
        if let Some(v) = b("multi_monitor", "multiMonitor") { self.multi_monitor = v; }
        if let Some(m) = s("monitor_id", "monitorId") { self.multi_monitor = m.eq_ignore_ascii_case("all"); }
        if let Some(v) = b("use_gili_start", "useGiliStart") { self.use_gili_start = v; }
        if let Some(v) = b("use_gili_search", "useGiliSearch") { self.use_gili_search = v; }
        if let Some(v) = b("use_gili_quick_settings", "useGiliQuickSettings") { self.use_gili_quick_settings = v; }
        if let Some(v) = b("use_gili_volume_output", "useGiliVolumeOutput") { self.use_gili_volume_output = v; }
        if let Some(v) = b("use_gili_notifications_calendar", "useGiliNotificationsCalendar") { self.use_gili_notifications_calendar = v; }
        if let Some(v) = b("use_gili_tray", "useGiliTray") { self.use_gili_tray = v; }
        self.normalize();
    }
}

pub fn config_file_path() -> Option<PathBuf> {
    std::env::var("APPDATA").ok().filter(|s| !s.is_empty()).map(|a| PathBuf::from(a).join("com.faiz.gili").join("navbar_config.json"))
}

pub fn legacy_settings_path() -> Option<PathBuf> {
    std::env::var("APPDATA").ok().filter(|s| !s.is_empty()).map(|a| PathBuf::from(a).join("com.faiz.notch").join("settings.json"))
}

pub fn save_config_to_path(path: &Path, cfg: &NavbarConfigData) -> Result<(), String> {
    if let Some(parent) = path.parent() { std::fs::create_dir_all(parent).map_err(|e| e.to_string())?; }
    let json = serde_json::to_string_pretty(cfg).map_err(|e| e.to_string())?;
    let tmp = path.with_extension("json.tmp");
    std::fs::write(&tmp, json).map_err(|e| e.to_string())?;
    if path.exists() { let _ = std::fs::remove_file(path); }
    std::fs::rename(&tmp, path).map_err(|e| e.to_string())
}

pub fn import_legacy_navbar_from_path(path: &Path, cfg: &mut NavbarConfigData) -> bool {
    let Ok(raw) = std::fs::read_to_string(path) else { return false };
    let Ok(Value::Object(root)) = serde_json::from_str::<Value>(&raw) else { return false };
    let Some(nav) = root.get("opt_navbar_config") else { return false };
    cfg.apply_json(nav);
    if !root.get("opt_navbar_default_off_v5").and_then(Value::as_bool).unwrap_or(false) {
        cfg.enabled = false;
        cfg.hide_windows_taskbar = false;
    }
    true
}

pub fn load_or_init_config() -> NavbarConfigData {
    if cfg!(test) { return NavbarConfigData::default(); }
    if let Some(path) = config_file_path() {
        if let Ok(raw) = std::fs::read_to_string(&path) {
            if let Ok(mut parsed) = serde_json::from_str::<NavbarConfigData>(&raw) { parsed.normalize(); return parsed; }
        }
        let mut fresh = NavbarConfigData::default();
        if let Some(legacy) = legacy_settings_path() { import_legacy_navbar_from_path(&legacy, &mut fresh); }
        let _ = save_config_to_path(&path, &fresh);
        return fresh;
    }
    NavbarConfigData::default()
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn round_trip_clamping_and_legacy_import() {
        let mut cfg = NavbarConfigData::default();
        cfg.apply_json(&serde_json::json!({
            "enabled": true, "position": "diagonal", "shape": "anchored", "style": "liquid",
            "opacity": 80.0, "blur": 250.0, "taskbarHeight": 99.0, "accent": "bad",
            "customColor": "#112233", "monitorId": "all", "useGiliStart": true
        }));
        assert_eq!((cfg.position.as_str(), cfg.shape.as_str(), cfg.style.as_str()), ("bottom", "anchored", "liquid"));
        assert!((cfg.opacity - 0.80).abs() < 1e-4 && cfg.blur == 100.0 && cfg.taskbar_height == 64.0);
        assert_eq!(cfg.accent, "#3882F6");
        assert_eq!(cfg.custom_color.as_deref(), Some("#112233"));
        assert!(cfg.multi_monitor && cfg.use_gili_start);
        let decoded: NavbarConfigData = serde_json::from_str(&serde_json::to_string(&cfg).unwrap()).unwrap();
        assert_eq!(cfg, decoded);

        let p = std::env::temp_dir().join(format!("gili_nav_leg_{}.json", std::process::id()));
        std::fs::write(&p, r#"{"opt_navbar_default_off_v5":true,"opt_navbar_config":{"enabled":true,"position":"top","useGiliTray":true}}"#).unwrap();
        let mut imp = NavbarConfigData::default();
        assert!(import_legacy_navbar_from_path(&p, &mut imp));
        let _ = std::fs::remove_file(&p);
        assert!(imp.enabled && imp.position == "top" && imp.use_gili_tray);
    }
}
