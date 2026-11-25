use crate::model::{
    AnimSpeedMode, AutoCompactMode, DefaultTabBehavior, GreetingNameMode,
    IdleLayoutSettingsState, IdleSlotSide, Language, NotchAnchorPos, NotchShapeMode,
    SettingsWindowState, SizeTier, TabsPreferencesState, ThemePreference,
};
use gili_notch::model::{ExpandedTabId, IdleSlotItem};
use gili_taskbar::model::{
    NavbarBackground, NavbarConfig, NavbarIconSpacing, NavbarIconTheme, NavbarPosition,
    NavbarShape, NavbarStyle,
};

const SOUND_IDS: [&str; 6] = ["glass", "crystal", "ping", "chime", "pop", "mute"];
const ECO_MINUTES: [i32; 6] = [1, 3, 5, 10, 15, 30];
const LEFT_WIDGETS: [&str; 4] = ["clock_analog", "clock_digital", "pomodoro", "todo"];
const RIGHT_WIDGETS: [&str; 5] = ["weather_prayer", "media", "calendar", "hydration", "system"];
const CLOCK_STYLES: [&str; 4] = ["bold_duo", "editorial_serif", "minimal_mono", "analog_rail"];
const WIDGET_FONTS: [&str; 5] = ["Segoe UI Variable", "Segoe UI", "Inter", "Consolas", "Georgia"];
const WIDGET_WEIGHTS: [u16; 4] = [400, 500, 600, 700];
const WEATHER_CITIES: [Option<&str>; 5] = [None, Some("Jakarta"), Some("Bandung"), Some("Surabaya"), Some("Yogyakarta")];
const WIDGET_SWATCHES: [&str; 7] = [
    "#ffffff", "#f5f5f7", "#3882f6", "#34c3a0", "#ec4899", "#fbbf24", "#f87171",
];

fn cycle_str<'a>(current: &str, options: &'a [&'static str]) -> &'a str {
    let idx = options.iter().position(|o| *o == current).unwrap_or(0);
    options[(idx + 1) % options.len()]
}

pub fn apply_slider_value(id: &str, ratio: f32, state: &mut SettingsWindowState) -> bool {
    let r = ratio.clamp(0.0, 1.0);
    match id {
        "ap:island_offset" => {
            let next = (6.0 + r * 10.0).round() as i32;
            if state.appearance.island_top_offset != next {
                state.appearance.island_top_offset = next;
                return true;
            }
        }
        "ap:opacity" => {
            let next = ((1.0 - r * 0.85) * 100.0).round() / 100.0;
            if (state.appearance.opacity - next).abs() > 0.005 {
                state.appearance.opacity = next.clamp(0.15, 1.0);
                return true;
            }
        }
        "ap:blur" => {
            let next = (r * 100.0).round() as i32;
            if state.appearance.blur != next {
                state.appearance.blur = next;
                return true;
            }
        }
        "tb:radius" => {
            let next = (r * 24.0).round();
            if (state.taskbar.navbar.corner_radius - next).abs() > 0.1 {
                state.taskbar.navbar.corner_radius = next;
                return true;
            }
        }
        "tb:edge" => {
            let next = (r * 32.0).round();
            if (state.taskbar.navbar.distance_from_edge - next).abs() > 0.1 {
                state.taskbar.navbar.distance_from_edge = next;
                return true;
            }
        }
        "tb:height" => {
            let next = (36.0 + r * 28.0).round();
            if (state.taskbar.navbar.taskbar_height - next).abs() > 0.1 {
                state.taskbar.navbar.taskbar_height = next;
                return true;
            }
        }
        "tb:iconsize" => {
            let next = (24.0 + r * 32.0).round();
            if (state.taskbar.navbar.icon_size - next).abs() > 0.1 {
                state.taskbar.navbar.icon_size = next;
                return true;
            }
        }
        "tb:opacity" => {
            let next = (15.0 + r * 85.0).round();
            if (state.taskbar.navbar.opacity - next).abs() > 0.1 {
                state.taskbar.navbar.opacity = next;
                return true;
            }
        }
        "wg:scale_sl" => {
            let next = ((0.85 + r * 0.55) * 20.0).round() / 20.0;
            if (state.widgets.text_scale - next).abs() > 0.005 {
                state.widgets.text_scale = next.clamp(0.85, 1.40);
                return true;
            }
        }
        _ => {}
    }
    false
}

pub fn apply_content_action(id: &str, state: &mut SettingsWindowState) -> bool {
    match id {
        "lang:en" => state.language = Language::En,
        "lang:id" => state.language = Language::Id,
        "theme:dark" => {
            state.appearance.theme_mode = ThemePreference::Dark;
            state.is_light_mode = false;
        }
        "theme:light" => {
            state.appearance.theme_mode = ThemePreference::Light;
            state.is_light_mode = true;
        }
        "theme:auto" => {
            state.appearance.theme_mode = ThemePreference::Auto;
        }
        "ap:pos:top_left" => state.appearance.position = NotchAnchorPos::TopLeft,
        "ap:pos:top" => state.appearance.position = NotchAnchorPos::Top,
        "ap:pos:top_right" => state.appearance.position = NotchAnchorPos::TopRight,
        "ap:pos:left" => state.appearance.position = NotchAnchorPos::Left,
        "ap:pos:right" => state.appearance.position = NotchAnchorPos::Right,
        "ap:pos:bottom_left" => state.appearance.position = NotchAnchorPos::BottomLeft,
        "ap:pos:bottom" => state.appearance.position = NotchAnchorPos::Bottom,
        "ap:pos:bottom_right" => state.appearance.position = NotchAnchorPos::BottomRight,
        "shape:notch" => state.appearance.shape = NotchShapeMode::Notch,
        "shape:island" => state.appearance.shape = NotchShapeMode::Island,
        "toggle_ears" => state.appearance.ears_enabled = !state.appearance.ears_enabled,
        "ap:preset:solid" => {
            state.appearance.opacity = 1.0;
            state.appearance.blur = 0;
        }
        "ap:preset:liquid" => {
            state.appearance.opacity = 0.65;
            state.appearance.blur = 60;
        }
        "ap:preset:glass" => {
            state.appearance.opacity = 0.78;
            state.appearance.blur = 28;
        }
        "ap:idle_sz:0" => state.appearance.idle_size = SizeTier::SmallOrCompact,
        "ap:idle_sz:1" => state.appearance.idle_size = SizeTier::Default,
        "ap:idle_sz:2" => state.appearance.idle_size = SizeTier::Large,
        "ap:tab_sz:0" => state.appearance.tab_size = SizeTier::SmallOrCompact,
        "ap:tab_sz:1" => state.appearance.tab_size = SizeTier::Default,
        "ap:tab_sz:2" => state.appearance.tab_size = SizeTier::Large,
        "ap:font_sz:0" => state.appearance.font_size = SizeTier::SmallOrCompact,
        "ap:font_sz:1" => state.appearance.font_size = SizeTier::Default,
        "ap:font_sz:2" => state.appearance.font_size = SizeTier::Large,
        "ap:follow_text_scale" => {
            state.appearance.follow_system_text_scale = !state.appearance.follow_system_text_scale;
        }
        "ap:custom_idle_color" => {
            state.appearance.custom_idle_color_enabled = !state.appearance.custom_idle_color_enabled;
        }
        "ap:custom_idle_text_color" => {
            state.appearance.custom_idle_text_color_enabled =
                !state.appearance.custom_idle_text_color_enabled;
        }
        "ap:anim:snappy" => state.appearance.anim_speed = AnimSpeedMode::Snappy,
        "ap:anim:smooth" => state.appearance.anim_speed = AnimSpeedMode::Smooth,
        "ap:anim:bouncy" => state.appearance.anim_speed = AnimSpeedMode::Bouncy,
        "toggle_autostart" => state.general.is_autostart = !state.general.is_autostart,
        "toggle_greeting" => state.general.show_greeting = !state.general.show_greeting,
        "greeting:auto" => state.general.greeting_name_mode = GreetingNameMode::Auto,
        "greeting:custom" => state.general.greeting_name_mode = GreetingNameMode::Custom,
        "toggle_auto_compact" => state.general.auto_compact = !state.general.auto_compact,
        "autocompact:browser" => state.general.auto_compact_mode = AutoCompactMode::Browser,
        "autocompact:maximized" => state.general.auto_compact_mode = AutoCompactMode::Maximized,
        "delay:0" => state.general.close_delay_sec = 0,
        "delay:1" => state.general.close_delay_sec = 1,
        "delay:3" => state.general.close_delay_sec = 3,
        "delay:-1" => state.general.close_delay_sec = -1,
        "toggle_shortcuts_enabled" => state.shortcuts.enabled = !state.shortcuts.enabled,
        "toggle_hide_banners" => {
            state.notifications.hide_windows_banners = !state.notifications.hide_windows_banners;
        }
        "notif_sound" => {
            state.notifications.sound_id =
                cycle_str(&state.notifications.sound_id, &SOUND_IDS).into();
        }
        "toggle_vol_mon" => {
            state.notifications.volume_monitor = !state.notifications.volume_monitor;
        }
        "toggle_clip_mon" => {
            state.notifications.clipboard_monitor = !state.notifications.clipboard_monitor;
        }
        "toggle_ocr" => state.notifications.ocr_enabled = !state.notifications.ocr_enabled,
        "toggle_sound_fx" => state.notifications.sound_effects = !state.notifications.sound_effects,
        "toggle_pomodoro_idle" => {
            state.notifications.pomodoro_idle = !state.notifications.pomodoro_idle;
        }
        "notif_dur:3" => state.notifications.duration_sec = 3,
        "notif_dur:5" => state.notifications.duration_sec = 5,
        "notif_dur:7" => state.notifications.duration_sec = 7,
        "tabs:reset" => {
            state.tabs.items = TabsPreferencesState::default().items;
        }
        "tabs:open:control" => state.tabs.default_open_behavior = DefaultTabBehavior::QuickControl,
        "tabs:open:first" => state.tabs.default_open_behavior = DefaultTabBehavior::FirstTab,
        "tabs:open:last" => state.tabs.default_open_behavior = DefaultTabBehavior::RememberLast,
        "tabs:include_settings" => {
            state.tabs.include_settings_in_dock = !state.tabs.include_settings_in_dock;
        }
        "tabs:page_dots" => state.tabs.show_page_dots = !state.tabs.show_page_dots,
        "tabs:prevent_media" => {
            state.tabs.prevent_auto_open_media_while_playing =
                !state.tabs.prevent_auto_open_media_while_playing;
        }
        "idle:slot:left" => state.idle.active_slot = IdleSlotSide::Left,
        "idle:slot:center" => state.idle.active_slot = IdleSlotSide::Center,
        "idle:slot:right" => state.idle.active_slot = IdleSlotSide::Right,
        "idle:swap" => std::mem::swap(&mut state.idle.layout.left, &mut state.idle.layout.right),
        "idle:reset" => {
            state.idle.layout = IdleLayoutSettingsState::default().layout;
            state.idle.active_slot = IdleSlotSide::Right;
        }
        "tb:toggle" => {
            if state.is_taskbar_pro_locked {
                return false;
            }
            state.taskbar.navbar.enabled = !state.taskbar.navbar.enabled;
        }
        "tb:reset" => {
            let was_enabled = state.taskbar.navbar.enabled;
            state.taskbar.navbar = NavbarConfig::default();
            state.taskbar.navbar.enabled = !state.is_taskbar_pro_locked && was_enabled;
            state.taskbar.use_gili_start = false;
            state.taskbar.use_gili_search = false;
            state.taskbar.use_gili_quick_settings = false;
            state.taskbar.use_gili_volume_output = false;
            state.taskbar.use_gili_notifications_calendar = false;
            state.taskbar.use_gili_tray = false;
        }
        "tb:presets" => {
            if state.taskbar.navbar.shape == NavbarShape::Floating
                && state.taskbar.navbar.style == NavbarStyle::Solid
            {
                state.taskbar.navbar.style = NavbarStyle::Liquid;
                state.taskbar.navbar.opacity = 78.0;
                state.taskbar.navbar.blur = 68.0;
                state.taskbar.navbar.corner_radius = 16.0;
            } else if state.taskbar.navbar.shape == NavbarShape::Floating {
                state.taskbar.navbar.shape = NavbarShape::Anchored;
                state.taskbar.navbar.style = NavbarStyle::Solid;
                state.taskbar.navbar.distance_from_edge = 0.0;
                state.taskbar.navbar.corner_radius = 0.0;
                state.taskbar.navbar.opacity = 100.0;
            } else {
                state.taskbar.navbar.shape = NavbarShape::Floating;
                state.taskbar.navbar.style = NavbarStyle::Solid;
                state.taskbar.navbar.distance_from_edge = 14.0;
                state.taskbar.navbar.corner_radius = 15.0;
                state.taskbar.navbar.opacity = 100.0;
            }
        }
        "tb:sw:start" => {
            if state.is_taskbar_pro_locked {
                return false;
            }
            state.taskbar.use_gili_start = !state.taskbar.use_gili_start;
        }
        "tb:sw:search" => {
            if state.is_taskbar_pro_locked {
                return false;
            }
            state.taskbar.use_gili_search = !state.taskbar.use_gili_search;
        }
        "tb:sw:qs" => {
            if state.is_taskbar_pro_locked {
                return false;
            }
            state.taskbar.use_gili_quick_settings = !state.taskbar.use_gili_quick_settings;
        }
        "tb:sw:vol" => {
            if state.is_taskbar_pro_locked {
                return false;
            }
            state.taskbar.use_gili_volume_output = !state.taskbar.use_gili_volume_output;
        }
        "tb:sw:notif" => {
            if state.is_taskbar_pro_locked {
                return false;
            }
            state.taskbar.use_gili_notifications_calendar =
                !state.taskbar.use_gili_notifications_calendar;
        }
        "tb:sw:tray" => {
            if state.is_taskbar_pro_locked {
                return false;
            }
            state.taskbar.use_gili_tray = !state.taskbar.use_gili_tray;
        }
        "tb:shape:anchored" => state.taskbar.navbar.shape = NavbarShape::Anchored,
        "tb:shape:floating" => state.taskbar.navbar.shape = NavbarShape::Floating,
        "tb:sp:tight" => state.taskbar.navbar.icon_spacing = NavbarIconSpacing::Tight,
        "tb:sp:normal" => state.taskbar.navbar.icon_spacing = NavbarIconSpacing::Normal,
        "tb:sp:roomy" => state.taskbar.navbar.icon_spacing = NavbarIconSpacing::Roomy,
        "tb:pos:bottom" => state.taskbar.navbar.position = NavbarPosition::Bottom,
        "tb:pos:top" => state.taskbar.navbar.position = NavbarPosition::Top,
        "tb:pos:left" => state.taskbar.navbar.position = NavbarPosition::Left,
        "tb:pos:right" => state.taskbar.navbar.position = NavbarPosition::Right,
        "tb:st:liquid" => state.taskbar.navbar.style = NavbarStyle::Liquid,
        "tb:st:solid" => state.taskbar.navbar.style = NavbarStyle::Solid,
        "tb:st:follow" => state.taskbar.navbar.style = NavbarStyle::FollowNotch,
        "tb:bg:black" => state.taskbar.navbar.background = NavbarBackground::Black,
        "tb:bg:follow" => state.taskbar.navbar.background = NavbarBackground::FollowNotch,
        "tb:bg:custom" => state.taskbar.navbar.background = NavbarBackground::Custom,
        "tb:beh:hidewin" => {
            if state.is_taskbar_pro_locked {
                return false;
            }
            state.taskbar.navbar.hide_windows_taskbar = !state.taskbar.navbar.hide_windows_taskbar;
        }
        "tb:beh:clock24" => state.taskbar.navbar.clock_24h = !state.taskbar.navbar.clock_24h,
        "tb:beh:labels" => state.taskbar.navbar.app_labels = !state.taskbar.navbar.app_labels,
        "tb:beh:magnify" => state.taskbar.navbar.magnify = !state.taskbar.navbar.magnify,
        "tb:beh:previews" => {
            state.taskbar.navbar.window_previews = !state.taskbar.navbar.window_previews;
        }
        "sb:act:off" => state.standby.activation_mode = "off".into(),
        "sb:act:idle" => {
            if state.is_taskbar_pro_locked {
                return false;
            }
            state.standby.activation_mode = "auto_idle".into();
        }
        "sb:act:sec" => {
            if state.is_taskbar_pro_locked {
                return false;
            }
            state.standby.activation_mode = "secondary_permanent".into();
        }
        "sb:eco_toggle" => {
            state.standby.screensaver_eco_enabled = !state.standby.screensaver_eco_enabled;
        }
        "sb:eco_mins" => {
            let idx = ECO_MINUTES
                .iter()
                .position(|&m| m == state.standby.screensaver_eco_minutes)
                .unwrap_or(2);
            state.standby.screensaver_eco_minutes = ECO_MINUTES[(idx + 1) % ECO_MINUTES.len()];
        }
        "sb:eco_dim" => state.standby.screensaver_dim_enabled = !state.standby.screensaver_dim_enabled,
        "sb:scr:widgets" => state.standby.active_screen = "widgets".into(),
        "sb:scr:clock" => state.standby.active_screen = "clock".into(),
        "sb:scr:media" => state.standby.active_screen = "media".into(),
        "sb:scr:weather" => state.standby.active_screen = "weather".into(),
        "sb:left_w" => {
            state.standby.left_widget = cycle_str(&state.standby.left_widget, &LEFT_WIDGETS).into();
        }
        "sb:right_w" => {
            state.standby.right_widget =
                cycle_str(&state.standby.right_widget, &RIGHT_WIDGETS).into();
        }
        "sb:clk_style" => {
            state.standby.clock_style = cycle_str(&state.standby.clock_style, &CLOCK_STYLES).into();
        }
        "sb:24h" => state.standby.use_24h = !state.standby.use_24h,
        "sb:seconds" => state.standby.show_seconds = !state.standby.show_seconds,
        "sb:night:off" => state.standby.night_mode = "off".into(),
        "sb:night:auto" => state.standby.night_mode = "auto".into(),
        "sb:night:always" => state.standby.night_mode = "always".into(),
        "sb:monitor" => {
            let mut choices: Vec<Option<String>> = vec![None];
            for m in &state.appearance.monitors {
                if !m.is_primary {
                    choices.push(Some(m.id.clone()));
                }
            }
            let cur_idx = choices
                .iter()
                .position(|c| *c == state.standby.target_monitor_id)
                .unwrap_or(0);
            state.standby.target_monitor_id = choices[(cur_idx + 1) % choices.len()].clone();
        }
        "sb:burnin" => state.standby.burn_in_protection = !state.standby.burn_in_protection,
        "wg:enable" => {
            if state.is_taskbar_pro_locked {
                return false;
            }
            state.widgets.enabled = !state.widgets.enabled;
        }
        "wg:pv:dark" => state.widgets.preview_light = false,
        "wg:pv:light" => state.widgets.preview_light = true,
        "wg:font" => {
            state.widgets.font_family =
                cycle_str(&state.widgets.font_family, &WIDGET_FONTS).into();
        }
        "wg:weight" => {
            let idx = WIDGET_WEIGHTS
                .iter()
                .position(|&w| w == state.widgets.font_weight)
                .unwrap_or(1);
            state.widgets.font_weight = WIDGET_WEIGHTS[(idx + 1) % WIDGET_WEIGHTS.len()];
        }
        "weather_location" => {
            let cur = state.general.weather_custom_city.as_deref();
            let idx = WEATHER_CITIES.iter().position(|c| *c == cur).unwrap_or(0);
            state.general.weather_custom_city =
                WEATHER_CITIES[(idx + 1) % WEATHER_CITIES.len()].map(str::to_string);
        }
        "reset_all" => {
            if !state.system.confirm_reset {
                state.system.confirm_reset = true;
            } else {
                let version = state.app_version.clone();
                let locked = state.is_taskbar_pro_locked;
                let monitors = state.appearance.monitors.clone();
                let autostart = state.general.is_autostart;
                let sec = state.active_section;
                *state = SettingsWindowState::default();
                state.app_version = version;
                state.is_taskbar_pro_locked = locked;
                state.appearance.monitors = monitors;
                state.general.is_autostart = autostart;
                state.active_section = sec;
            }
        }
        "wg:mode:attached" => state.widgets.display_mode = "desktop_attached".into(),
        "wg:mode:board" => state.widgets.display_mode = "widget_board".into(),
        "wg:sc:0" => state.widgets.grid_scale = 0.85,
        "wg:sc:1" => state.widgets.grid_scale = 1.0,
        "wg:sc:2" => state.widgets.grid_scale = 1.2,
        "wg:lock" => state.widgets.positions_locked = !state.widgets.positions_locked,
        "wg:pause_fs" => state.widgets.auto_pause_fullscreen = !state.widgets.auto_pause_fullscreen,
        "wg:power" => state.widgets.auto_pause_power_saver = !state.widgets.auto_pause_power_saver,
        "wg:bg:none" => state.widgets.background_mode = "none".into(),
        "wg:bg:tint" => state.widgets.background_mode = "subtle_tint".into(),
        "wg:bg:glass" => state.widgets.background_mode = "glass".into(),
        "wg:bg:solid" => state.widgets.background_mode = "solid".into(),
        "wg:role:0" => state.widgets.active_role = "text_primary".into(),
        "wg:role:1" => state.widgets.active_role = "text_secondary".into(),
        "wg:role:2" => state.widgets.active_role = "accent".into(),
        "wg:role:3" => state.widgets.active_role = "card_color".into(),
        "wg:shadow" => state.widgets.shadow_enabled = !state.widgets.shadow_enabled,
        "wg:halo" => state.widgets.halo_enabled = !state.widgets.halo_enabled,
        "wg:grp:0" => state.widgets.provider_group = "all".into(),
        "wg:grp:1" => state.widgets.provider_group = "productive".into(),
        "wg:grp:2" => state.widgets.provider_group = "local".into(),
        "wg:grp:3" => state.widgets.provider_group = "online".into(),
        "support:copy:saweria" => state.support.copied_target = Some("saweria".into()),
        "support:copy:sociabuzz" => state.support.copied_target = Some("sociabuzz".into()),
        "support:qris_zoom" => state.support.qris_zoomed = !state.support.qris_zoomed,
        _ => return apply_prefixed_action(id, state),
    }
    true
}

fn parse_icon_theme(key: &str) -> Option<NavbarIconTheme> {
    Some(match key {
        "fluent" => NavbarIconTheme::Fluent,
        "windows" => NavbarIconTheme::Windows,
        "ios" => NavbarIconTheme::Ios,
        "glass" => NavbarIconTheme::Glass,
        "monochrome" => NavbarIconTheme::Monochrome,
        "tinted" => NavbarIconTheme::Tinted,
        "circle" => NavbarIconTheme::Circle,
        "retro" => NavbarIconTheme::Retro,
        "neon" => NavbarIconTheme::Neon,
        "clay" => NavbarIconTheme::Clay,
        "outline" => NavbarIconTheme::Outline,
        "pastel" => NavbarIconTheme::Pastel,
        "sticker" => NavbarIconTheme::Sticker,
        "contrast" => NavbarIconTheme::Contrast,
        _ => return None,
    })
}

fn parse_idle_slot_item(key: &str) -> Option<IdleSlotItem> {
    Some(match key {
        "battery" => IdleSlotItem::Battery,
        "clock" => IdleSlotItem::Clock,
        "date" => IdleSlotItem::Date,
        "cpu" => IdleSlotItem::Cpu,
        "ram" => IdleSlotItem::Ram,
        "netspeed" => IdleSlotItem::Netspeed,
        "smart" => IdleSlotItem::Smart,
        "ping" => IdleSlotItem::Ping,
        "weather" => IdleSlotItem::Weather,
        "todo" => IdleSlotItem::Todo,
        "prayer" => IdleSlotItem::Prayer,
        "fps" => IdleSlotItem::Fps,
        "notifications" => IdleSlotItem::Notifications,
        "shelf" => IdleSlotItem::Shelf,
        "none" => IdleSlotItem::None,
        _ => return None,
    })
}

fn parse_tab_slug(slug: &str) -> Option<ExpandedTabId> {
    Some(match slug {
        "media_expanded" => ExpandedTabId::MediaExpanded,
        "quick_control" => ExpandedTabId::QuickControl,
        "ai_chat" => ExpandedTabId::AiChat,
        "todo" => ExpandedTabId::Todo,
        "mini_note" => ExpandedTabId::MiniNote,
        "drop_shelf" => ExpandedTabId::DropShelf,
        "pomodoro" => ExpandedTabId::Pomodoro,
        "water_reminder" => ExpandedTabId::WaterReminder,
        "prayer_reminder" => ExpandedTabId::PrayerReminder,
        "sys_monitor" => ExpandedTabId::SysMonitor,
        "clipboard" => ExpandedTabId::Clipboard,
        "volume_mixer" => ExpandedTabId::VolumeMixer,
        "notif_center" => ExpandedTabId::NotifCenter,
        _ => return None,
    })
}

fn apply_prefixed_action(id: &str, state: &mut SettingsWindowState) -> bool {
    if let Some(slug) = id.strip_prefix("tabs:up:") {
        if let Some(tab_id) = parse_tab_slug(slug) {
            if let Some(idx) = state.tabs.items.iter().position(|t| t.id == tab_id) {
                if idx > 0 {
                    state.tabs.items.swap(idx, idx - 1);
                    return true;
                }
            }
        }
        return false;
    }
    if let Some(slug) = id.strip_prefix("tabs:dn:") {
        if let Some(tab_id) = parse_tab_slug(slug) {
            if let Some(idx) = state.tabs.items.iter().position(|t| t.id == tab_id) {
                if idx + 1 < state.tabs.items.len() {
                    state.tabs.items.swap(idx, idx + 1);
                    return true;
                }
            }
        }
        return false;
    }
    if let Some(slug) = id.strip_prefix("tabs:tog:") {
        if let Some(tab_id) = parse_tab_slug(slug) {
            if tab_id == ExpandedTabId::QuickControl {
                return false;
            }
            if let Some(item) = state.tabs.items.iter_mut().find(|t| t.id == tab_id) {
                item.enabled = !item.enabled;
                return true;
            }
        }
        return false;
    }
    if let Some(theme) = id.strip_prefix("tb:theme:").and_then(parse_icon_theme) {
        state.taskbar.navbar.icon_theme = theme;
        return true;
    }
    if let Some(idx_str) = id.strip_prefix("tb:acc:") {
        const TB_ACCENTS: [&str; 6] = [
            "#3882F6", "#14b8a6", "#a855f7", "#f43f5e", "#f59e0b", "#22c55e",
        ];
        if let Some(hex) = idx_str.parse::<usize>().ok().and_then(|i| TB_ACCENTS.get(i)) {
            state.taskbar.navbar.accent = (*hex).into();
            return true;
        }
        return false;
    }
    if let Some(mod_key) = id.strip_prefix("tb:mod:") {
        for m in &mut state.taskbar.navbar.modules {
            if m.id == mod_key {
                m.enabled = !m.enabled;
                return true;
            }
        }
        return false;
    }
    if let Some(idx_str) = id.strip_prefix("sb:acc:") {
        const ACCENTS: [&str; 6] = [
            "#f5f5f7", "#ff9f0a", "#ff453a", "#30d158", "#32ade6", "#5e5ce6",
        ];
        if let Some(hex) = idx_str.parse::<usize>().ok().and_then(|i| ACCENTS.get(i)) {
            state.standby.clock_accent = (*hex).into();
            return true;
        }
        return false;
    }
    if let Some(item) = id.strip_prefix("idle:item:").and_then(parse_idle_slot_item) {
        match state.idle.active_slot {
            IdleSlotSide::Left => state.idle.layout.left = item,
            IdleSlotSide::Center => state.idle.layout.center = item,
            IdleSlotSide::Right => state.idle.layout.right = item,
        }
        return true;
    }
    if let Some(idx_str) = id.strip_prefix("wg:swatch:") {
        if let Some(&hex) = idx_str.parse::<usize>().ok().and_then(|i| WIDGET_SWATCHES.get(i)) {
            match state.widgets.active_role.as_str() {
                "text_secondary" => state.widgets.text_secondary_color = hex.into(),
                "accent" => state.widgets.accent_color = hex.into(),
                "card_color" => state.widgets.card_color = hex.into(),
                _ => state.widgets.text_primary_color = hex.into(),
            }
            return true;
        }
        return false;
    }
    if let Some(idx_str) = id.strip_prefix("wg:slot_del:") {
        if let Ok(idx) = idx_str.parse::<usize>() {
            if idx < state.widgets.slots.len() {
                state.widgets.slots.remove(idx);
                return true;
            }
        }
        return false;
    }
    for (prefix, sz) in [
        ("wg:slot_sz_s:", "small"),
        ("wg:slot_sz_m:", "medium"),
        ("wg:slot_sz_l:", "large"),
    ] {
        if let Some(idx_str) = id.strip_prefix(prefix) {
            if let Ok(idx) = idx_str.parse::<usize>() {
                if let Some(slot) = state.widgets.slots.get_mut(idx) {
                    slot.size = sz.into();
                    return true;
                }
            }
            return false;
        }
    }
    if let Some(idx_str) = id.strip_prefix("sc:edit:") {
        if let Ok(idx) = idx_str.parse::<usize>() {
            if let Some(entry) = state.shortcuts.entries.get(idx) {
                let target_id = entry.id.clone();
                if state.shortcuts.recording_id.as_deref() == Some(target_id.as_str()) {
                    state.shortcuts.recording_id = None;
                } else {
                    state.shortcuts.recording_id = Some(target_id);
                }
                return true;
            }
        }
        return false;
    }
    if let Some(ver) = id.strip_prefix("about:ver:") {
        if let Some(pos) = state.about.expanded_versions.iter().position(|v| v == ver) {
            state.about.expanded_versions.remove(pos);
        } else {
            state.about.expanded_versions.push(ver.to_string());
        }
        return true;
    }
    false
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn appearance_position_switches_and_two_step_reset_work() {
        let mut st = SettingsWindowState::default();
        assert!(apply_content_action("ap:pos:bottom_right", &mut st));
        assert_eq!(st.appearance.position, NotchAnchorPos::BottomRight);

        // Hotkey switch requires Pro unlock
        st.is_taskbar_pro_locked = true;
        assert!(!apply_content_action("tb:sw:start", &mut st));
        assert!(!st.taskbar.use_gili_start);

        st.is_taskbar_pro_locked = false;
        assert!(apply_content_action("tb:sw:start", &mut st));
        assert!(st.taskbar.use_gili_start);

        // Two-step reset preserves pro entitlement flag while resetting user settings
        assert!(apply_content_action("reset_all", &mut st));
        assert!(st.system.confirm_reset);
        assert!(apply_content_action("reset_all", &mut st));
        assert!(!st.system.confirm_reset);
        assert_eq!(st.appearance.position, NotchAnchorPos::Top);
        assert!(!st.taskbar.use_gili_start);
        assert!(!st.is_taskbar_pro_locked);
    }
}
