use crate::ai_credentials::{delete_secure_ai_key, get_secure_ai_key, save_secure_ai_key};
use crate::native_d2d::{LucideIcon, RectF};
use crate::native_navbar::{hide_native_navbar, show_native_navbar, update_navbar_config};
use crate::widget_state::get_widget_state_snapshot;
use crate::widget_state::service_updates::{set_language, set_water_reminder_enabled, update_appearance, update_tabs};

pub const WIN_W: f32 = 820.0;
pub const WIN_H: f32 = 560.0;
pub const SIDEBAR_W: f32 = 232.0;
pub const TITLEBAR_H: f32 = 44.0;
pub const WIN_RADIUS: f32 = 16.0;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SettingsSection { Appearance, Tabs, Ai, Taskbar, General }

pub struct SectionMeta {
    pub title_id: &'static str, pub title_en: &'static str, pub sub_id: &'static str, pub sub_en: &'static str, pub badge_hex: &'static str, pub icon: LucideIcon,
}

impl SettingsSection {
    pub const ALL: [Self; 5] = [Self::Appearance, Self::Tabs, Self::Ai, Self::Taskbar, Self::General];
    pub fn from_str(raw: &str) -> Self {
        match raw.trim().to_ascii_lowercase().as_str() {
            "tabs" | "idle" => Self::Tabs,
            "ai" | "ai_chat" | "keys" => Self::Ai,
            "taskbar" | "navbar" | "dock" => Self::Taskbar,
            "general" | "about" | "system" => Self::General,
            _ => Self::Appearance,
        }
    }
    pub fn meta(self) -> SectionMeta {
        match self {
            Self::Appearance => SectionMeta { title_id: "Tampilan & Gaya", title_en: "Appearance & Style", sub_id: "Tema, bentuk & posisi", sub_en: "Theme, shape & position", badge_hex: "#5e5ce6", icon: LucideIcon::Sparkles },
            Self::Tabs => SectionMeta { title_id: "Tab & Layar Diam", title_en: "Tabs & Idle Layout", sub_id: "Widget diam & tab notch", sub_en: "Idle widgets & notch tabs", badge_hex: "#0a84ff", icon: LucideIcon::Sliders },
            Self::Ai => SectionMeta { title_id: "AI Chat & Kunci API", title_en: "AI Chat & API Keys", sub_id: "Provider & Credential", sub_en: "Providers & Credentials", badge_hex: "#af52de", icon: LucideIcon::MessageCircle },
            Self::Taskbar => SectionMeta { title_id: "Taskbar & Dock", title_en: "Taskbar & Dock", sub_id: "Posisi, bentuk & flyout", sub_en: "Position, shape & flyouts", badge_hex: "#32ade6", icon: LucideIcon::Monitor },
            Self::General => SectionMeta { title_id: "Umum & Tentang", title_en: "General & About", sub_id: "Bahasa, pengingat & info", sub_en: "Language, reminders & info", badge_hex: "#30d158", icon: LucideIcon::Settings },
        }
    }
}

pub const IDLE_SLOTS: &[&str] = &["battery", "clock", "date", "weather", "cpu", "ram", "netspeed", "todo", "prayer", "notifications", "shelf", "smart", "none"];
pub const ANCHOR_GRID: &[Option<&str>; 9] = &[Some("top-left"), Some("top"), Some("top-right"), Some("left"), None, Some("right"), Some("bottom-left"), Some("bottom"), Some("bottom-right")];
pub const SHELL_SURFACES: &[(&str, &str)] = &[("start", "Start"), ("search", "Search"), ("quick", "Quick Settings"), ("volume", "Volume"), ("notif", "Notif / Calendar"), ("tray", "Tray")];
pub const ALL_NOTCH_TABS: &[(&str, &str, &str)] = &[
    ("quick_control", "Pusat Kontrol", "Control Center"), ("media_expanded", "Musik & Lirik", "Now Playing"), ("ai_chat", "AI Chat", "AI Chat"),
    ("todo", "Daftar Tugas", "To-Do List"), ("pomodoro", "Pomodoro", "Pomodoro"), ("drop_shelf", "Rak Berkas", "File Shelf"),
    ("sys_monitor", "Monitor Sistem", "System Monitor"), ("mini_note", "Catatan Mini", "Mini Note"), ("water_reminder", "Minum Air", "Water"),
    ("prayer_reminder", "Jadwal Sholat", "Prayer Times"), ("clipboard", "Papan Klip", "Clipboard"), ("volume_mixer", "Mixer Volume", "Volume Mixer"),
    ("notif_center", "Notifikasi", "Notifications"),
];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SliderKind { Opacity, Blur, Offset }

#[derive(Clone, Debug, PartialEq)]
pub enum SettingsAction {
    Close, DragWindow, SelectSection(SettingsSection), SetLight(bool), SetShape(&'static str), SetEars(bool), SetPos(&'static str),
    SetIdleSize(&'static str), SetFontSize(&'static str), Slider(SliderKind, f32), CycleIdleSlot(u8), TogglePageDots, ToggleTab(&'static str),
    AiProvider(&'static str), FocusAiInput, AiSaveKey, AiDeleteKey, ToggleDock, ToggleHideWinBar, DockShape(&'static str), DockPos(&'static str),
    ToggleDockBool(&'static str), SetLang(&'static str), ToggleWaterReminder,
}

#[derive(Clone, Debug)]
pub struct HitRegion { pub rect: RectF, pub action: SettingsAction, pub is_slider: bool }

pub struct SettingsUiState {
    pub section: SettingsSection, pub hover_pos: Option<(f32, f32)>, pub tracking_leave: bool, pub active_slider: Option<(RectF, SliderKind)>,
    pub hit_regions: Vec<HitRegion>, pub ai_provider: String, pub ai_key_input: String, pub ai_input_focused: bool,
    pub ai_has_saved: bool, pub ai_masked_saved: String, pub ai_status: Option<String>,
}

impl Default for SettingsUiState {
    fn default() -> Self {
        let mut s = Self { section: SettingsSection::Appearance, hover_pos: None, tracking_leave: false, active_slider: None, hit_regions: Vec::new(), ai_provider: "gemini".into(), ai_key_input: String::new(), ai_input_focused: false, ai_has_saved: false, ai_masked_saved: String::new(), ai_status: None };
        s.refresh_ai_key_status();
        s
    }
}

impl SettingsUiState {
    pub fn refresh_ai_key_status(&mut self) {
        let key = get_secure_ai_key(self.ai_provider.clone()).unwrap_or_default();
        self.ai_has_saved = !key.trim().is_empty();
        self.ai_masked_saved = mask_key(key.trim());
    }
}

pub fn cycle_idle_slot(cur: &str) -> &'static str {
    IDLE_SLOTS[IDLE_SLOTS.iter().position(|&s| s == cur).map_or(0, |i| (i + 1) % IDLE_SLOTS.len())]
}

pub fn mask_key(raw: &str) -> String {
    let n = raw.chars().count();
    if n == 0 { return String::new(); }
    if n <= 6 { return "•".repeat(n); }
    format!("{}••••••{}", raw.chars().take(3).collect::<String>(), raw.chars().skip(n - 4).collect::<String>())
}

pub fn apply_action(ui: &mut SettingsUiState, act: &SettingsAction) {
    if !matches!(act, SettingsAction::FocusAiInput) { ui.ai_input_focused = false; }
    let mut app = get_widget_state_snapshot().appearance;
    match act {
        SettingsAction::Close => super::close_native_settings(),
        SettingsAction::SelectSection(sec) => { ui.section = *sec; if *sec == SettingsSection::Ai { ui.refresh_ai_key_status(); } }
        SettingsAction::SetLight(v) => { app.is_light_mode = *v; update_appearance(app); }
        SettingsAction::SetShape(s) => { app.shape = (*s).into(); update_appearance(app); }
        SettingsAction::SetEars(v) => { app.ears = *v; update_appearance(app); }
        SettingsAction::SetPos(p) => { app.position = (*p).into(); update_appearance(app); }
        SettingsAction::SetIdleSize(s) => { app.idle_size = (*s).into(); update_appearance(app); }
        SettingsAction::SetFontSize(s) => { app.font_size = (*s).into(); update_appearance(app); }
        SettingsAction::Slider(k, r) => {
            let t = r.clamp(0.0, 1.0);
            match k { SliderKind::Opacity => app.opacity = 0.15 + t * 0.85, SliderKind::Blur => app.blur = (t * 100.0).round(), SliderKind::Offset => app.top_offset = (6.0 + t * 10.0).round() }
            update_appearance(app);
        }
        SettingsAction::CycleIdleSlot(idx) => {
            match idx { 0 => app.idle_left = cycle_idle_slot(&app.idle_left).into(), 1 => app.idle_center = cycle_idle_slot(&app.idle_center).into(), _ => app.idle_right = cycle_idle_slot(&app.idle_right).into() }
            update_appearance(app);
        }
        SettingsAction::TogglePageDots => { let mut t = get_widget_state_snapshot().tabs; t.show_page_dots = !t.show_page_dots; update_tabs(t); }
        SettingsAction::ToggleTab(id) => {
            let mut t = get_widget_state_snapshot().tabs;
            if let Some(pos) = t.enabled_tabs.iter().position(|x| x == id) { if t.enabled_tabs.len() > 1 { t.enabled_tabs.remove(pos); } }
            else { t.enabled_tabs.push((*id).into()); t.enabled_tabs.sort_by_key(|k| ALL_NOTCH_TABS.iter().position(|(tid, _, _)| tid == k).unwrap_or(99)); }
            update_tabs(t);
        }
        SettingsAction::AiProvider(p) => { ui.ai_provider = (*p).into(); ui.ai_status = None; ui.refresh_ai_key_status(); }
        SettingsAction::FocusAiInput => { ui.ai_input_focused = true; ui.ai_status = None; }
        SettingsAction::AiSaveKey => {
            if ui.ai_key_input.trim().is_empty() { ui.ai_status = Some("Enter an API key first".into()); return; }
            let res = save_secure_ai_key(ui.ai_provider.clone(), ui.ai_key_input.clone());
            crate::native_ai::refresh_key_status();
            ui.ai_status = Some(match res { Ok(()) => { ui.ai_key_input.clear(); ui.refresh_ai_key_status(); "Saved to Credential Manager".into() } Err(e) => e });
        }
        SettingsAction::AiDeleteKey => { let _ = delete_secure_ai_key(ui.ai_provider.clone()); crate::native_ai::refresh_key_status(); ui.refresh_ai_key_status(); ui.ai_status = Some("Key removed".into()); }
        SettingsAction::ToggleDock => { let c = update_navbar_config(|c| c.enabled = !c.enabled); if c.enabled { show_native_navbar(super::get_app_handle().as_ref()); } else { hide_native_navbar(); } }
        SettingsAction::ToggleHideWinBar => { let c = update_navbar_config(|c| c.hide_windows_taskbar = !c.hide_windows_taskbar); crate::taskbar_manager::set_windows_taskbar_hidden(c.hide_windows_taskbar); }
        SettingsAction::DockShape(s) => { update_navbar_config(|c| c.shape = (*s).into()); }
        SettingsAction::DockPos(p) => { update_navbar_config(|c| c.position = (*p).into()); }
        SettingsAction::ToggleDockBool(k) => {
            update_navbar_config(|c| match *k {
                "auto_hide" => c.auto_hide = !c.auto_hide, "clock_24h" => c.clock_24h = !c.clock_24h,
                "start" => c.use_gili_start = !c.use_gili_start, "search" => c.use_gili_search = !c.use_gili_search,
                "quick" => c.use_gili_quick_settings = !c.use_gili_quick_settings, "volume" => c.use_gili_volume_output = !c.use_gili_volume_output,
                "notif" => c.use_gili_notifications_calendar = !c.use_gili_notifications_calendar, "tray" => c.use_gili_tray = !c.use_gili_tray, _ => {}
            });
        }
        SettingsAction::SetLang(l) => { set_language(l); }
        SettingsAction::ToggleWaterReminder => { let cur = get_widget_state_snapshot().water.reminder_enabled; set_water_reminder_enabled(!cur); }
        SettingsAction::DragWindow => {}
    }
}

#[cfg(test)]
mod tests {
    use super::super::SettingsPalette;
    use super::*;
    use crate::native_d2d::Rgba;
    use crate::widget_state::DEFAULT_ENABLED_TABS;

    #[test]
    fn test_sections_and_palette() {
        assert_eq!(SettingsSection::from_str("navbar"), SettingsSection::Taskbar);
        assert_eq!(SettingsSection::from_str("idle"), SettingsSection::Tabs);
        assert_eq!(SettingsSection::from_str("ai_chat"), SettingsSection::Ai);
        assert_eq!(SettingsSection::ALL.len(), 5);
        assert_eq!(SettingsSection::Appearance.meta().badge_hex, "#5e5ce6");
        let dark = SettingsPalette::from_light(false);
        assert_eq!(dark.win_bg, Rgba::from_hex("#0c0c10", 1.0).unwrap());
        assert_eq!(dark.card_bg, Rgba::from_hex("#17171c", 1.0).unwrap());
        assert_eq!(dark.accent, Rgba::from_hex("#0a84ff", 1.0).unwrap());
    }

    #[test]
    fn test_idle_slots_tabs_and_mask() {
        assert_eq!(cycle_idle_slot("battery"), "clock");
        assert_eq!(cycle_idle_slot("none"), "battery");
        assert_eq!(cycle_idle_slot("unknown"), "battery");
        assert_eq!(ALL_NOTCH_TABS.len(), 13);
        for id in DEFAULT_ENABLED_TABS { assert!(ALL_NOTCH_TABS.iter().any(|(tid, _, _)| tid == id)); }
        assert_eq!(mask_key(""), "");
        assert_eq!(mask_key("abcd"), "••••");
        assert_eq!(mask_key("sk-1234567890"), "sk-••••••7890");
    }
}
