use gili_settings::model::{MonitorItemState, ThemePreference, WidgetSlotSummary};
use gili_settings::{
    NativeSettingsAction, NativeSettingsHost, SettingsSectionId, SettingsWindowState,
};
use gili_widgets::config::{
    BackgroundMode, ColorRoleSource, DisplayMode, RgbaColor as WidgetRgba, WidgetInstance,
    WidgetSize, WidgetStackSlot,
};
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, AtomicU8, Ordering};
use std::sync::OnceLock;
use tauri::{AppHandle, Emitter, Manager};
use tauri_plugin_autostart::ManagerExt;
use tauri_plugin_opener::OpenerExt;

static HOST: OnceLock<NativeSettingsHost> = OnceLock::new();
static INITIALIZED: AtomicBool = AtomicBool::new(false);
static WIDGETS_EDIT_MODE: AtomicBool = AtomicBool::new(false);
// 0 = unset, 1 = En, 2 = Id
static LIVE_LANG: AtomicU8 = AtomicU8::new(0);

fn host() -> &'static NativeSettingsHost {
    HOST.get_or_init(|| NativeSettingsHost::new(SettingsWindowState::default()))
}

fn state_file_path(app: &AppHandle) -> Option<PathBuf> {
    app.path()
        .app_data_dir()
        .ok()
        .map(|d| d.join("native_settings_state.json"))
}

fn load_persisted_state(app: &AppHandle) -> SettingsWindowState {
    let Some(path) = state_file_path(app) else {
        return SettingsWindowState::default();
    };
    std::fs::read_to_string(&path)
        .ok()
        .and_then(|raw| serde_json::from_str::<SettingsWindowState>(&raw).ok())
        .unwrap_or_default()
}

fn save_persisted_state(app: &AppHandle, state: &SettingsWindowState) {
    let Some(path) = state_file_path(app) else {
        return;
    };
    if let Some(parent) = path.parent() {
        let _ = std::fs::create_dir_all(parent);
    }
    if let Ok(json) = serde_json::to_string_pretty(state) {
        let _ = std::fs::write(&path, json);
    }
}

fn to_core_lang(lang: gili_settings::Language) -> gili_core::i18n::Language {
    match lang {
        gili_settings::Language::Id => gili_core::i18n::Language::Id,
        gili_settings::Language::En => gili_core::i18n::Language::En,
    }
}

fn set_live_lang_cache(lang: gili_settings::Language) {
    let code = match lang {
        gili_settings::Language::Id => 2,
        gili_settings::Language::En => 1,
    };
    LIVE_LANG.store(code, Ordering::Release);
}

fn enumerate_monitors_for_settings() -> Vec<MonitorItemState> {
    let mut out = Vec::new();
    #[cfg(windows)]
    {
        use windows::Win32::Foundation::{BOOL, LPARAM, RECT};
        use windows::Win32::Graphics::Gdi::{
            EnumDisplayMonitors, GetMonitorInfoW, HDC, HMONITOR, MONITORINFOEXW,
        };
        const MONITORINFOF_PRIMARY: u32 = 1;

        unsafe extern "system" fn cb(
            hmon: HMONITOR,
            _: HDC,
            _: *mut RECT,
            data: LPARAM,
        ) -> BOOL {
            let list = &mut *(data.0 as *mut Vec<MonitorItemState>);
            let mut info = MONITORINFOEXW::default();
            info.monitorInfo.cbSize = std::mem::size_of::<MONITORINFOEXW>() as u32;
            if GetMonitorInfoW(hmon, &mut info.monitorInfo as *mut _ as *mut _).as_bool() {
                let rc = info.monitorInfo.rcMonitor;
                let w = (rc.right - rc.left).max(1) as u32;
                let h = (rc.bottom - rc.top).max(1) as u32;
                let is_primary = (info.monitorInfo.dwFlags & MONITORINFOF_PRIMARY) != 0;
                let idx = list.len() + 1;
                let nul = info
                    .szDevice
                    .iter()
                    .position(|&c| c == 0)
                    .unwrap_or(info.szDevice.len());
                let raw_dev = String::from_utf16_lossy(&info.szDevice[..nul]);
                let id = if is_primary {
                    "primary".to_string()
                } else {
                    raw_dev.trim_start_matches("\\\\.\\").to_string()
                };
                list.push(MonitorItemState {
                    id,
                    name: format!("Display {idx} ({w}x{h})"),
                    width: w,
                    height: h,
                    is_primary,
                });
            }
            BOOL(1)
        }

        unsafe {
            let _ = EnumDisplayMonitors(
                HDC::default(),
                None,
                Some(cb),
                LPARAM(&mut out as *mut Vec<MonitorItemState> as isize),
            );
        }
    }
    if out.is_empty() {
        out.push(MonitorItemState {
            id: "primary".into(),
            name: "Display 1".into(),
            width: 1920,
            height: 1080,
            is_primary: true,
        });
    }
    out
}

fn hydrate_standby_from_live(state: &mut SettingsWindowState) {
    let live = crate::standby_window::get_config_snapshot();
    state.standby.activation_mode = live.activation_mode;
    state.standby.target_monitor_id = live.target_monitor_id;
    state.standby.idle_minutes = live.idle_minutes as i32;
    state.standby.exit_on_mouse_move = live.exit_on_mouse_move;
    state.standby.pause_during_fullscreen = live.pause_during_fullscreen;
    state.standby.pause_during_media_video = live.pause_during_media_video;
    state.standby.always_on_top = live.always_on_top;
    state.standby.active_screen = live.active_screen;
    state.standby.left_widget = live.left_widget;
    state.standby.right_widget = live.right_widget;
    state.standby.clock_style = live.clock_style;
    state.standby.clock_accent = live.clock_accent;
    state.standby.use_24h = live.use_24h;
    state.standby.show_seconds = live.show_seconds;
    state.standby.night_mode = live.night_mode;
    state.standby.burn_in_protection = live.burn_in_protection;
    state.standby.screensaver_eco_enabled = live.screensaver_eco_enabled;
    state.standby.screensaver_eco_minutes = live.screensaver_eco_minutes as i32;
    state.standby.screensaver_dim_enabled = live.screensaver_dim_enabled;
    state.standby.active_open = crate::standby_window::is_standby_open();
}

fn hydrate_widgets_from_live(state: &mut SettingsWindowState) {
    let cfg = crate::desktop_widgets_bridge::get_desktop_widgets_config();
    let catalog = crate::desktop_widgets_bridge::get_desktop_widgets_catalog();
    state.widgets.enabled = cfg.enabled;
    state.widgets.display_mode = match cfg.display_mode {
        DisplayMode::DesktopAttached => "desktop_attached".into(),
        DisplayMode::WidgetBoard => "widget_board".into(),
    };
    state.widgets.grid_scale = cfg.grid_scale;
    state.widgets.positions_locked = cfg.positions_locked;
    state.widgets.auto_pause_fullscreen = cfg.auto_pause_fullscreen;
    state.widgets.auto_pause_power_saver = cfg.auto_pause_power_saver;
    state.widgets.background_mode = match cfg.global_theme.background_mode {
        BackgroundMode::None => "none".into(),
        BackgroundMode::SubtleTint => "subtle_tint".into(),
        BackgroundMode::Glass => "glass".into(),
        BackgroundMode::Solid => "solid".into(),
    };
    state.widgets.tint_opacity = cfg.global_theme.tint_opacity;
    state.widgets.font_family = cfg.global_theme.font_family;
    state.widgets.font_weight = cfg.global_theme.font_weight;
    state.widgets.text_scale = cfg.global_theme.text_scale;
    state.widgets.shadow_enabled = cfg.global_theme.shadow_enabled;
    state.widgets.halo_enabled = cfg.global_theme.halo_enabled;
    state.widgets.slots = cfg
        .slots
        .iter()
        .map(|slot| {
            let active = slot.active_widget();
            let wtype = active
                .map(|w| w.widget_type.clone())
                .unwrap_or_else(|| "styled_clock".into());
            let cat = catalog.iter().find(|c| c.widget_type == wtype);
            WidgetSlotSummary {
                slot_id: slot.slot_id.clone(),
                widget_type: wtype.clone(),
                name_id: cat.map(|c| c.name.clone()).unwrap_or_else(|| wtype.clone()),
                name_en: cat.map(|c| c.name.clone()).unwrap_or(wtype),
                size: match slot.size {
                    WidgetSize::Small => "small".into(),
                    WidgetSize::Medium => "medium".into(),
                    WidgetSize::Large => "large".into(),
                },
                grid_col: slot.grid_col,
                grid_row: slot.grid_row,
                style_override: active.and_then(|w| w.style_override.as_ref()).is_some(),
            }
        })
        .collect();
}

fn populate_live_state(app: &AppHandle, state: &mut SettingsWindowState) {
    state.app_version = app.package_info().version.to_string();
    state.is_taskbar_pro_locked = !crate::store_license::can_use_pro_bundle();
    if let Ok(enabled) = app.autolaunch().is_enabled() {
        state.general.is_autostart = enabled;
    }
    if state.appearance.theme_mode == ThemePreference::Auto {
        state.is_light_mode = !gili_widgets::providers::system_data::read_windows_dark_mode();
    }
    state.appearance.monitors = enumerate_monitors_for_settings();
    hydrate_standby_from_live(state);
    hydrate_widgets_from_live(state);
    state.notifications.hide_windows_banners = crate::toast_banners::get_windows_banners_hidden();

    let switches = crate::taskbar_safety::get_taskbar_window_switches();
    state.taskbar.use_gili_start = switches.use_gili_start;
    state.taskbar.use_gili_search = switches.use_gili_search;
    state.taskbar.use_gili_quick_settings = switches.use_gili_quick_settings;
    state.taskbar.use_gili_volume_output = switches.use_gili_volume_output;
    state.taskbar.use_gili_notifications_calendar = switches.use_gili_notif_cal;
    state.taskbar.use_gili_tray = switches.use_gili_tray;
    state.taskbar.navbar.hide_windows_taskbar =
        crate::taskbar_safety::get_desired_hide_windows_taskbar();
    set_live_lang_cache(state.language);
}

fn open_external_url(app: &AppHandle, url: &str) {
    let _ = app.opener().open_url(url, None::<&str>);
}

fn build_taskbar_config_value(state: &SettingsWindowState) -> serde_json::Value {
    let mut val = serde_json::to_value(&state.taskbar.navbar)
        .unwrap_or_else(|_| serde_json::json!({}));
    if let Some(obj) = val.as_object_mut() {
        obj.insert("useGiliStart".into(), serde_json::json!(state.taskbar.use_gili_start));
        obj.insert("useGiliSearch".into(), serde_json::json!(state.taskbar.use_gili_search));
        obj.insert(
            "useGiliQuickSettings".into(),
            serde_json::json!(state.taskbar.use_gili_quick_settings),
        );
        obj.insert(
            "useGiliVolumeOutput".into(),
            serde_json::json!(state.taskbar.use_gili_volume_output),
        );
        obj.insert(
            "useGiliNotificationsCalendar".into(),
            serde_json::json!(state.taskbar.use_gili_notifications_calendar),
        );
        obj.insert("useGiliTray".into(), serde_json::json!(state.taskbar.use_gili_tray));
        obj.insert(
            "windowAnimation".into(),
            serde_json::json!(state.taskbar.window_animation),
        );
    }
    val
}

fn sync_standby_settings_live(app: &AppHandle, action_id: Option<&str>, state: &SettingsWindowState) {
    if state.is_taskbar_pro_locked && action_id != Some("sb:act:off") {
        return;
    }
    // Start from the current live snapshot so unexposed fields are never overwritten with defaults.
    let mut next = crate::standby_window::get_config_snapshot();
    let s = &state.standby;
    next.activation_mode = s.activation_mode.clone();
    next.target_monitor_id = s.target_monitor_id.clone();
    next.active_screen = s.active_screen.clone();
    next.left_widget = s.left_widget.clone();
    next.right_widget = s.right_widget.clone();
    next.clock_style = s.clock_style.clone();
    next.clock_accent = s.clock_accent.clone();
    next.use_24h = s.use_24h;
    next.show_seconds = s.show_seconds;
    next.night_mode = s.night_mode.clone();
    next.burn_in_protection = s.burn_in_protection;
    next.screensaver_eco_enabled = s.screensaver_eco_enabled;
    next.screensaver_eco_minutes = s.screensaver_eco_minutes.clamp(1, 120) as u32;
    next.screensaver_dim_enabled = s.screensaver_dim_enabled;
    let _ = crate::standby_window::save_standby_config(app.clone(), next);
}

fn sync_taskbar_settings_live(app: &AppHandle, action_id: Option<&str>, state: &SettingsWindowState) {
    let val = build_taskbar_config_value(state);
    crate::taskbar_native_bridge::apply_config_json(&val);
    crate::taskbar_safety::sync_switches_from_navbar_config_value(&val);
    if action_id == Some("tb:toggle") {
        crate::navbar_window::toggle_navbar(app.clone(), state.taskbar.navbar.enabled);
    }
}

fn sync_widgets_settings_live(action_id: Option<&str>, state: &SettingsWindowState) {
    if state.is_taskbar_pro_locked {
        return;
    }
    let mut cfg = crate::desktop_widgets_bridge::get_desktop_widgets_config();
    let w = &state.widgets;
    cfg.enabled = w.enabled;
    cfg.display_mode = if w.display_mode == "widget_board" {
        DisplayMode::WidgetBoard
    } else {
        DisplayMode::DesktopAttached
    };
    cfg.grid_scale = w.grid_scale.clamp(0.8, 1.35);
    cfg.positions_locked = w.positions_locked;
    cfg.auto_pause_fullscreen = w.auto_pause_fullscreen;
    cfg.auto_pause_power_saver = w.auto_pause_power_saver;
    cfg.global_theme.background_mode = match w.background_mode.as_str() {
        "none" => BackgroundMode::None,
        "subtle_tint" => BackgroundMode::SubtleTint,
        "solid" => BackgroundMode::Solid,
        _ => BackgroundMode::Glass,
    };
    cfg.global_theme.tint_opacity = w.tint_opacity;
    cfg.global_theme.font_family = w.font_family.clone();
    cfg.global_theme.font_weight = w.font_weight;
    cfg.global_theme.text_scale = w.text_scale.clamp(0.85, 1.40);
    cfg.global_theme.shadow_enabled = w.shadow_enabled;
    cfg.global_theme.halo_enabled = w.halo_enabled;

    if let Some(act) = action_id {
        if act.starts_with("wg:swatch:") {
            let apply_color = |hex: &str| {
                WidgetRgba::from_hex(hex, 1.0)
                    .map(|color| ColorRoleSource::Custom { color })
                    .unwrap_or(ColorRoleSource::AutoContrast)
            };
            match w.active_role.as_str() {
                "text_secondary" => {
                    cfg.global_theme.text_secondary = apply_color(&w.text_secondary_color);
                }
                "accent" => cfg.global_theme.accent = apply_color(&w.accent_color),
                "card_color" => cfg.global_theme.card_color = apply_color(&w.card_color),
                _ => cfg.global_theme.text_primary = apply_color(&w.text_primary_color),
            }
        } else if let Some(idx_s) = act.strip_prefix("wg:slot_del:") {
            if let Ok(idx) = idx_s.parse::<usize>() {
                if idx < cfg.slots.len() {
                    cfg.slots.remove(idx);
                }
            }
        } else if act.starts_with("wg:slot_sz_") {
            for (idx, sum) in w.slots.iter().enumerate() {
                if let Some(slot) = cfg.slots.get_mut(idx) {
                    slot.size = match sum.size.as_str() {
                        "small" => WidgetSize::Small,
                        "large" => WidgetSize::Large,
                        _ => WidgetSize::Medium,
                    };
                }
            }
        }
    }

    let _ = crate::desktop_widgets_bridge::save_desktop_widgets_config(cfg);
}

fn broadcast_language_change(state: &SettingsWindowState) {
    set_live_lang_cache(state.language);
    let core_lang = to_core_lang(state.language);
    crate::taskbar_native_bridge::set_language(core_lang);
    crate::notch_native_bridge::apply_settings_state(state);
    crate::miniplayer_native_bridge::notify_media_or_lyrics_changed();
    crate::standby_window::native_bridge::notify_media_changed();
}

fn apply_state_and_persist(app: &AppHandle, action_id: Option<&str>, state: &SettingsWindowState) {
    save_persisted_state(app, state);
    let _ = app.emit("native-settings:state-changed", state);

    match action_id {
        Some("lang:en") | Some("lang:id") => {
            broadcast_language_change(state);
        }
        Some("toggle_autostart") => {
            if state.general.is_autostart {
                let _ = app.autolaunch().enable();
            } else {
                let _ = app.autolaunch().disable();
            }
        }
        Some("theme:auto") => {
            let light = !gili_widgets::providers::system_data::read_windows_dark_mode();
            host().update_state(|st| {
                st.is_light_mode = light;
            });
            let updated = host().snapshot_state();
            save_persisted_state(app, &updated);
            crate::notch_native_bridge::apply_settings_state(&updated);
        }
        Some("toggle_hide_banners") => {
            let _ = crate::toast_banners::set_windows_banners_hidden(
                state.notifications.hide_windows_banners,
            );
        }
        Some("test_notif") => {
            crate::notch_native_bridge::show_test_notification(state.language);
        }
        Some("support:copy:saweria") => {
            let _ = gili_widgets::providers::local_stores::copy_text_to_clipboard_silently(
                "https://saweria.co/payes",
            );
        }
        Some("support:copy:sociabuzz") => {
            let _ = gili_widgets::providers::local_stores::copy_text_to_clipboard_silently(
                "https://sociabuzz.com/itsgili/tribe",
            );
        }
        Some("tb:share") => {
            if let Ok(json) = serde_json::to_string_pretty(&state.taskbar.navbar) {
                let _ = gili_widgets::providers::local_stores::copy_text_to_clipboard_silently(&json);
            }
        }
        Some("clear_temp") => {
            host().update_state(|st| {
                st.system.clear_temp_status = "running".into();
            });
            tauri::async_runtime::spawn(async move {
                match crate::system_monitor::clear_temp_files().await {
                    Ok(res) => {
                        host().update_state(|st| {
                            st.system.clear_temp_status = "done".into();
                            st.system.cleared_summary = Some(format!(
                                "{} files ({})",
                                res.deleted_count, res.freed_formatted
                            ));
                        });
                    }
                    Err(_) => {
                        host().update_state(|st| {
                            st.system.clear_temp_status = "idle".into();
                        });
                    }
                }
            });
        }
        Some("check_update") => {
            host().update_state(|st| {
                st.system.update_status = "idle".into();
            });
            open_external_url(app, "https://github.com/faiznugraha/gili/releases");
        }
        Some("reset_all") if !state.system.confirm_reset => {
            broadcast_language_change(state);
            sync_taskbar_settings_live(app, Some("tb:reset"), state);
            sync_standby_settings_live(app, Some("sb:act:off"), state);
            sync_widgets_settings_live(None, state);
            let _ = crate::toast_banners::set_windows_banners_hidden(false);
        }
        Some("wg:board") => {
            let _ = crate::desktop_widgets_bridge::toggle_desktop_widget_board(None);
        }
        Some("wg:edit") => {
            let next = !WIDGETS_EDIT_MODE.load(Ordering::Acquire);
            WIDGETS_EDIT_MODE.store(next, Ordering::Release);
            crate::desktop_widgets_bridge::set_desktop_widget_edit_mode(next);
        }
        Some("wg:gallery") => {
            if !state.is_taskbar_pro_locked {
                let mut cfg = crate::desktop_widgets_bridge::get_desktop_widgets_config();
                let catalog = crate::desktop_widgets_bridge::get_desktop_widgets_catalog();
                if let Some(entry) = catalog.iter().find(|c| {
                    !cfg.slots
                        .iter()
                        .any(|s| s.active_widget().is_some_and(|w| w.widget_type == c.widget_type))
                }) {
                    let next_row = cfg.slots.len() as i32;
                    cfg.slots.push(WidgetStackSlot {
                        slot_id: format!("slot_{}_{}", entry.widget_type, next_row + 1),
                        monitor_id: "primary".into(),
                        grid_col: (next_row % 3) * 2,
                        grid_row: next_row / 3,
                        pos_x: None,
                        pos_y: None,
                        size: entry.default_size,
                        active_index: 0,
                        auto_rotate_minutes: 0,
                        widgets: vec![WidgetInstance {
                            instance_id: format!("inst_{}_{}", entry.widget_type, next_row + 1),
                            widget_type: entry.widget_type.clone(),
                            style_override: None,
                            settings: serde_json::json!({}),
                        }],
                    });
                    cfg.enabled = true;
                    let _ = crate::desktop_widgets_bridge::save_desktop_widgets_config(cfg);
                    host().update_state(hydrate_widgets_from_live);
                }
            }
        }
        Some(id) if id.starts_with("tb:") => {
            sync_taskbar_settings_live(app, Some(id), state);
        }
        Some(id) if id.starts_with("sb:") && id != "sb:toggle_window" => {
            sync_standby_settings_live(app, Some(id), state);
        }
        Some(id) if id.starts_with("wg:") => {
            sync_widgets_settings_live(Some(id), state);
        }
        Some(id)
            if id.starts_with("theme:")
                || id.starts_with("shape:")
                || id == "toggle_ears"
                || id.starts_with("ap:")
                || id.starts_with("tabs:")
                || id.starts_with("idle:")
                || id.starts_with("greeting:")
                || id.starts_with("delay:")
                || id == "toggle_auto_compact"
                || id.starts_with("autocompact:") =>
        {
            crate::notch_native_bridge::apply_settings_state(state);
        }
        None => {
            // Sliders and text fields emit StateChanged without an action id; scope propagation to active tab!
            match state.active_section {
                SettingsSectionId::Navbar => sync_taskbar_settings_live(app, None, state),
                SettingsSectionId::Appearance | SettingsSectionId::Idle | SettingsSectionId::Tabs => {
                    crate::notch_native_bridge::apply_settings_state(state);
                }
                SettingsSectionId::Widgets => sync_widgets_settings_live(None, state),
                _ => {}
            }
        }
        _ => {}
    }
}

fn handle_native_action(app: &AppHandle, action: NativeSettingsAction) {
    match action {
        NativeSettingsAction::SectionSelected(sec) => {
            let _ = app.emit("native-settings:section-changed", sec);
        }
        NativeSettingsAction::StateChanged(st) => {
            apply_state_and_persist(app, None, &st);
        }
        NativeSettingsAction::ContentAction(id) => {
            match id.as_str() {
                "about:discord" | "pro:discord" => {
                    open_external_url(app, "https://discord.gg/tCtQSa5H");
                }
                "about:instagram" | "pro:instagram" => {
                    open_external_url(app, "https://instagram.com/faizngraha");
                }
                "pro:redeem" => open_external_url(app, "https://redeem.microsoft.com"),
                "pro:buy" => {
                    let app_c = app.clone();
                    tauri::async_runtime::spawn(async move {
                        let outcome = crate::store_license::purchase_taskbar_pro(app_c).await;
                        let locked = !outcome.license_status.has_pro;
                        host().update_state(|st| {
                            st.is_taskbar_pro_locked = locked;
                        });
                    });
                }
                "pro:restore" => {
                    let app_c = app.clone();
                    tauri::async_runtime::spawn(async move {
                        let status = crate::store_license::refresh_taskbar_pro_license(app_c).await;
                        let locked = !status.has_pro;
                        host().update_state(|st| {
                            st.is_taskbar_pro_locked = locked;
                        });
                    });
                }
                "support:open:saweria" => open_external_url(app, "https://saweria.co/payes"),
                "support:open:sociabuzz" => {
                    open_external_url(app, "https://sociabuzz.com/itsgili/tribe");
                }
                "sb:toggle_window" => {
                    crate::standby_window::toggle_standby_window(app.clone());
                    host().update_state(|st| {
                        st.standby.active_open = crate::standby_window::is_standby_open();
                    });
                }
                _ => {}
            }
            let snap = host().snapshot_state();
            apply_state_and_persist(app, Some(&id), &snap);
            let _ = app.emit("native-settings:action", id);
        }
        NativeSettingsAction::WindowClosed => {
            let snap = host().snapshot_state();
            save_persisted_state(app, &snap);
            let _ = app.emit("native-settings:closed", ());
        }
    }
}

fn read_persisted_language_from_disk() -> gili_core::i18n::Language {
    let Some(base) = std::env::var_os("APPDATA") else {
        return gili_core::i18n::Language::En;
    };
    let candidates = [
        PathBuf::from(&base)
            .join("com.faiz.notch")
            .join("native_settings_state.json"),
        PathBuf::from(&base)
            .join("com.faiz.gili")
            .join("native_settings_state.json"),
    ];
    for path in candidates {
        if let Ok(raw) = std::fs::read_to_string(&path) {
            if let Ok(state) = serde_json::from_str::<SettingsWindowState>(&raw) {
                return to_core_lang(state.language);
            }
        }
    }
    gili_core::i18n::Language::En
}

pub fn current_language() -> gili_core::i18n::Language {
    match LIVE_LANG.load(Ordering::Acquire) {
        1 => return gili_core::i18n::Language::En,
        2 => return gili_core::i18n::Language::Id,
        _ => {}
    }
    if let Some(h) = HOST.get() {
        let lang = to_core_lang(h.snapshot_state().language);
        LIVE_LANG.store(
            if lang == gili_core::i18n::Language::Id { 2 } else { 1 },
            Ordering::Release,
        );
        return lang;
    }
    let lang = read_persisted_language_from_disk();
    LIVE_LANG.store(
        if lang == gili_core::i18n::Language::Id { 2 } else { 1 },
        Ordering::Release,
    );
    lang
}

pub fn hydrate_persisted_settings_on_startup(app: &AppHandle) {
    let mut state = load_persisted_state(app);
    if state.appearance.theme_mode == ThemePreference::Auto {
        state.is_light_mode = !gili_widgets::providers::system_data::read_windows_dark_mode();
    }
    set_live_lang_cache(state.language);

    // Hydrate Taskbar config (preferring native_settings_state.json, with fallback to legacy settings.json).
    let mut navbar_val = build_taskbar_config_value(&state);
    if !state.taskbar.navbar.enabled {
        if let Some(appdata) = std::env::var_os("APPDATA") {
            let legacy = PathBuf::from(appdata).join("com.faiz.notch").join("settings.json");
            if let Ok(raw) = std::fs::read_to_string(&legacy) {
                if let Some(parsed) =
                    crate::taskbar_safety::parse_navbar_config_from_settings_json(&raw)
                {
                    navbar_val = parsed;
                }
            }
        }
    }
    crate::taskbar_native_bridge::hydrate_startup_config(&navbar_val);
    crate::taskbar_safety::sync_switches_from_navbar_config_value(&navbar_val);

    // Hydrate Notch appearance/tabs/idle preferences.
    crate::notch_native_bridge::apply_settings_state(&state);

    // Hydrate Windows toast banner suppression preference.
    if state.notifications.hide_windows_banners {
        let _ = crate::toast_banners::set_windows_banners_hidden(true);
    }

    // Auto-start Native Taskbar dock if enabled and entitled.
    let navbar_enabled = navbar_val
        .get("enabled")
        .and_then(|v| v.as_bool())
        .unwrap_or(false);
    if navbar_enabled
        && crate::store_license::can_use_taskbar()
        && crate::native_flags::is_native_taskbar_enabled()
    {
        crate::navbar_window::toggle_navbar(app.clone(), true);
    }
}

pub fn is_native_visible() -> bool {
    HOST.get().map(|h| h.is_visible()).unwrap_or(false)
}

pub fn destroy_native() {
    if let Some(h) = HOST.get() {
        h.destroy();
    }
}

pub fn show_native_settings(app: &AppHandle, section: Option<String>) {
    let sec = section.as_deref().map(SettingsSectionId::from_str_id);
    let app_cb = app.clone();
    if !INITIALIZED.swap(true, Ordering::SeqCst) {
        let mut state = load_persisted_state(app);
        populate_live_state(app, &mut state);
        host().show(sec, Some(state), move |act| {
            handle_native_action(&app_cb, act);
        });
    } else {
        let app_live = app.clone();
        host().update_state(|st| {
            populate_live_state(&app_live, st);
        });
        host().show(sec, None, move |act| {
            handle_native_action(&app_cb, act);
        });
    }
}

#[tauri::command]
pub fn native_settings_show(app: AppHandle, section: Option<String>) -> Result<bool, String> {
    if !crate::native_flags::is_native_settings_enabled() {
        return Ok(false);
    }
    show_native_settings(&app, section);
    Ok(true)
}

#[tauri::command]
pub fn native_settings_hide() -> bool {
    if let Some(h) = HOST.get() {
        h.hide();
        return true;
    }
    false
}
