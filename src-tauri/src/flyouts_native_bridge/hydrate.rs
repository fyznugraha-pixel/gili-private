use crate::flyouts_native_bridge::store::{
    build_live_calendar, build_live_calendar_mon0, compute_countdown_days,
    compute_day_progress_snapshot, compute_next_time_index, compute_prayer_entries_for_coords,
    compute_prayer_entries_sync, compute_world_clock_times, days_between_date_keys,
    decode_icon_cached, default_prayer_entries, fetch_live_aqi_for_city,
    fetch_live_weather_for_city, geocode_city_blocking, to_class_entries,
    to_event_entries, to_note_entries, to_snippet_entries, to_todo_entries, today_date_key,
    update_store_async, with_store,
};
use crate::flyouts_native_bridge::{
    current_user_mutation_gen, is_ambient_playing, snapshot_eye_rest, snapshot_focus_session,
    snapshot_live_notifications, snapshot_pomodoro, update_view_if_gen,
    update_view_if_gen_unmutated,
};
use std::sync::atomic::{AtomicU64, Ordering};

static WEATHER_REQ_SEQ: AtomicU64 = AtomicU64::new(0);
static AQI_REQ_SEQ: AtomicU64 = AtomicU64::new(0);
static PRAYER_REQ_SEQ: AtomicU64 = AtomicU64::new(0);
use gili_core::i18n::Language;
use gili_flyouts::popovers::{
    BtDeviceBatteryEntry, ModulePopoverData, ModulePopoverState, StorageDriveEntry,
};
use gili_flyouts::system::notifications_cal::NotificationsCalendarState;
use gili_flyouts::system::quick_settings::{
    AccessibilityToggles, BluetoothDeviceItem, QuickSettingsMedia, QuickSettingsState,
    WifiNetworkItem,
};
use gili_flyouts::system::search::{SearchFlyoutState, SearchTab};
use gili_flyouts::system::sound_mixer::{AudioEndpointEntry, AudioSessionEntry, SoundMixerState};
use gili_flyouts::system::start_menu::{FlyoutAppEntry, FlyoutRecentFile, StartMenuState};
use gili_flyouts::system::tray_flyout::{TrayAppItem, TrayFlyoutState};
use gili_flyouts::{FlyoutViewState, ModulePopoverId, ModuleViewMode, NativeFlyoutHost};
use tauri::AppHandle;
use windows::Win32::System::Power::{GetSystemPowerStatus, SYSTEM_POWER_STATUS};

pub fn resolve_language() -> Language {
    crate::settings_native_bridge::current_language()
}

pub fn build_initial_view(
    target: &str,
    lang: Language,
    app: &AppHandle,
) -> (FlyoutViewState, Option<String>) {
    if let Some(mod_id) = ModulePopoverId::from_id(target) {
        let view = build_module_popover_initial(mod_id, lang);
        return (FlyoutViewState::ModulePopover(view), None);
    }

    let trimmed = target.trim();
    if let Some(prefill) = trimmed.strip_prefix("search:") {
        let mut s = build_search_initial(lang, SearchTab::All);
        s.query = prefill.to_string();
        return (FlyoutViewState::Search(s), Some("search:query".into()));
    }

    match trimmed.to_ascii_lowercase().as_str() {
        "start" => (FlyoutViewState::Start(build_start_initial(lang)), None),
        "search" => (
            FlyoutViewState::Search(build_search_initial(lang, SearchTab::All)),
            Some("search:query".into()),
        ),
        "search_apps" => (
            FlyoutViewState::Search(build_search_initial(lang, SearchTab::Apps)),
            Some("search:query".into()),
        ),
        "quicksettings" => (
            FlyoutViewState::QuickSettings(build_quick_settings_initial(lang, app)),
            None,
        ),
        "volume" => (FlyoutViewState::SoundMixer(build_sound_mixer_initial(lang)), None),
        "notificationscalendar" => (
            FlyoutViewState::NotificationsCalendar(build_notifications_initial(lang)),
            None,
        ),
        _ => (FlyoutViewState::Tray(build_tray_initial(lang)), None),
    }
}

fn read_battery_sync() -> (bool, u8, bool, bool, Option<u32>) {
    let mut sps = SYSTEM_POWER_STATUS::default();
    if unsafe { GetSystemPowerStatus(&mut sps).is_ok() }
        && (sps.BatteryFlag & 128 == 0)
        && sps.BatteryLifePercent <= 100
    {
        let rem = if sps.BatteryLifeTime != 0xFFFF_FFFF {
            Some(sps.BatteryLifeTime)
        } else {
            None
        };
        return (
            true,
            sps.BatteryLifePercent,
            sps.ACLineStatus == 1,
            sps.SystemStatusFlag == 1,
            rem,
        );
    }
    (false, 100, true, false, None)
}

fn pinned_to_entries(limit: usize) -> Vec<FlyoutAppEntry> {
    crate::windows_pinned_apps::get_taskbar_pinned_apps()
        .into_iter()
        .take(limit)
        .map(|p| {
            let target_path = if p.target_path.is_empty() {
                p.lnk_path.clone()
            } else {
                p.target_path
            };
            FlyoutAppEntry {
                id: p.id,
                name: p.name,
                target_path,
                lnk_path: (!p.lnk_path.is_empty()).then_some(p.lnk_path),
                arguments: None,
                icon_bitmap: p.icon_base64.as_deref().and_then(decode_icon_cached),
            }
        })
        .collect()
}

fn build_start_initial(lang: Language) -> StartMenuState {
    let pinned_apps = pinned_to_entries(24);
    StartMenuState {
        language: lang,
        username: std::env::var("USERNAME").unwrap_or_else(|_| "User".into()),
        loading: pinned_apps.is_empty(),
        pinned_apps,
        recent_files: Vec::new(),
        show_power_menu: false,
    }
}

fn build_search_initial(lang: Language, active_tab: SearchTab) -> SearchFlyoutState {
    let top_apps = pinned_to_entries(12);
    SearchFlyoutState {
        language: lang,
        query: String::new(),
        active_tab,
        recent_queries: vec!["Settings".into(), "Display".into(), "Terminal".into()],
        recent_files: Vec::new(),
        top_apps: top_apps.clone(),
        all_apps: top_apps,
        selected_idx: 0,
    }
}

fn build_quick_settings_initial(lang: Language, app: &AppHandle) -> QuickSettingsState {
    let (_, bat_pct, bat_chg, bat_saver, _) = read_battery_sync();
    let brightness = crate::get_brightness(app.clone());
    let media = build_qs_media_snapshot();
    QuickSettingsState {
        language: lang,
        wifi_enabled: true,
        wifi_ssid: String::new(),
        wifi_networks: Vec::new(),
        wifi_password_ssid: None,
        wifi_password_input: String::new(),
        bluetooth_enabled: false,
        bluetooth_device: String::new(),
        bt_devices: Vec::new(),
        airplane_mode: false,
        battery_saver: bat_saver,
        night_light: false,
        hotspot_enabled: false,
        dnd_enabled: crate::windows_dnd::get_windows_dnd(),
        accessibility: AccessibilityToggles::default(),
        brightness_pct: brightness,
        volume_pct: 60,
        volume_muted: false,
        battery_pct: bat_pct,
        battery_charging: bat_chg,
        tile_page: 0,
        submenu: gili_flyouts::system::quick_settings::QuickSubmenu::None,
        media,
    }
}

pub(crate) fn build_qs_media_snapshot() -> Option<QuickSettingsMedia> {
    let m = crate::media_lyrics_store::get_current_media();
    if m.title.trim().is_empty() {
        return None;
    }
    let progress = if m.duration > 0.0 {
        (m.position / m.duration).clamp(0.0, 1.0) as f32
    } else {
        0.0
    };
    let app_lbl = m
        .web_source
        .or(m.app_id)
        .unwrap_or_else(|| "Media".into());
    Some(QuickSettingsMedia {
        app: app_lbl,
        title: m.title,
        artist: m.artist,
        is_playing: m.is_playing,
        progress_01: progress,
        artwork: m.thumbnail.as_deref().and_then(decode_icon_cached),
    })
}

fn build_sound_mixer_initial(lang: Language) -> SoundMixerState {
    let endpoints = crate::audio_endpoints::list_audio_endpoints()
        .into_iter()
        .map(|e| AudioEndpointEntry {
            id: e.id,
            name: e.name,
            desc: e.desc,
            is_default: e.is_default,
            device_type: e.device_type,
        })
        .collect();
    let spatial = crate::audio_endpoints::get_spatial_audio_info();
    SoundMixerState {
        language: lang,
        endpoints,
        spatial_enabled: spatial.is_enabled,
        spatial_name: if spatial.format_name.is_empty() {
            "Windows Sonic".into()
        } else {
            spatial.format_name
        },
        master_volume_pct: 60,
        master_muted: false,
        sessions: Vec::new(),
    }
}

fn build_notifications_initial(lang: Language) -> NotificationsCalendarState {
    let (today_header, month_label, cells) = build_live_calendar(0, lang);
    let focus = snapshot_focus_session();
    NotificationsCalendarState {
        language: lang,
        notifications: snapshot_live_notifications(),
        dnd_active: crate::windows_dnd::get_windows_dnd(),
        today_header,
        month_label,
        month_offset: 0,
        calendar_cells: cells,
        calendar_collapsed: false,
        focus_minutes: focus.minutes,
        focus_seconds_left: focus.seconds_left,
        focus_running: focus.running,
    }
}

fn build_tray_initial(lang: Language) -> TrayFlyoutState {
    TrayFlyoutState {
        language: lang,
        apps: Vec::new(),
        loading: true,
        error: None,
    }
}

fn build_module_popover_initial(mod_id: ModulePopoverId, lang: Language) -> ModulePopoverState {
    let today = today_date_key();
    let view_mode = if let Some(is_full) =
        crate::taskbar_native_bridge::current_module_view_is_full(mod_id.canonical_id())
    {
        if is_full {
            ModuleViewMode::Full
        } else {
            ModuleViewMode::Compact
        }
    } else {
        with_store(|st| {
            match st.module_views.get(mod_id.canonical_id()).map(|s| s.as_str()) {
                Some("full") => ModuleViewMode::Full,
                _ => ModuleViewMode::Compact,
            }
        })
    };

    let mut state = ModulePopoverState::default_for(mod_id, view_mode, lang);

    state.data = match mod_id {
        ModulePopoverId::AcaraBerikutnya => with_store(|st| ModulePopoverData::Events {
            items: to_event_entries(&st.events),
            input_time: String::new(),
            input_title: String::new(),
        }),
        ModulePopoverId::ToDoFokus => with_store(|st| ModulePopoverData::Todo {
            items: to_todo_entries(&st.todos),
            input_text: String::new(),
        }),
        ModulePopoverId::CatatCepat => with_store(|st| ModulePopoverData::QuickNote {
            items: to_note_entries(&st.notes),
            input_text: String::new(),
        }),
        ModulePopoverId::Clipboard => with_store(|st| ModulePopoverData::Clipboard {
            items: st.clipboard.clone(),
        }),
        ModulePopoverId::DropZoneMini => with_store(|st| ModulePopoverData::DropZone {
            files: st.drop_files.clone(),
        }),
        ModulePopoverId::Pomodoro => {
            let rt = snapshot_pomodoro();
            ModulePopoverData::Pomodoro {
                is_break: rt.is_break,
                running: rt.running,
                remaining_sec: rt.remaining_sec,
                focus_mins: rt.focus_mins,
                break_mins: rt.break_mins,
            }
        }
        ModulePopoverId::KalenderMini => {
            let (today_full, month_label, cells) = build_live_calendar_mon0(0, lang);
            ModulePopoverData::MiniCalendar {
                month_label,
                month_offset: 0,
                cells,
                today_full,
            }
        }
        ModulePopoverId::JadwalKelas => with_store(|st| {
            let items = to_class_entries(&st.classes);
            let time_refs: Vec<&str> = items.iter().map(|c| c.time.as_str()).collect();
            let next_idx = compute_next_time_index(&time_refs);
            ModulePopoverData::ClassSchedule {
                items,
                next_idx,
                input_subject: String::new(),
                input_room: String::new(),
                input_time: String::new(),
            }
        }),
        ModulePopoverId::HitungMundur => with_store(|st| {
            let (days_diff, formatted_target) = compute_countdown_days(&st.countdown_target);
            ModulePopoverData::Countdown {
                title: st.countdown_title.clone(),
                target_date: st.countdown_target.clone(),
                days_diff,
                formatted_target,
            }
        }),
        ModulePopoverId::ProgresHari => {
            let (day_pct, day_left_h, day_left_m, month_name, day_of_month, days_in_month, year, day_of_year, days_in_year) =
                compute_day_progress_snapshot(lang);
            ModulePopoverData::DayProgress {
                day_pct,
                day_left_h,
                day_left_m,
                month_name,
                day_of_month,
                days_in_month,
                year,
                day_of_year,
                days_in_year,
            }
        }
        ModulePopoverId::StreakKebiasaan => with_store(|st| {
            let broken = !st.habit_checked_date.is_empty()
                && days_between_date_keys(&st.habit_checked_date, &today).is_some_and(|d| d > 1);
            ModulePopoverData::HabitStreak {
                title: st.habit_title.clone(),
                count: if broken { 0 } else { st.habit_count },
                checked_today: st.habit_checked_date == today,
            }
        }),
        ModulePopoverId::WaktuLayar => {
            let info = crate::compute_windows_screen_time();
            let offset = with_store(|st| {
                if st.screen_time_offset_date == info.date_key {
                    st.screen_time_offset_secs
                } else {
                    0
                }
            });
            ModulePopoverData::ScreenTime {
                date_key: info.date_key,
                active_seconds: info.active_seconds,
                offset_seconds: offset,
            }
        }
        ModulePopoverId::PeluncurCepat => with_store(|st| ModulePopoverData::QuickLauncher {
            input: String::new(),
            history: st.launcher_history.clone(),
        }),
        ModulePopoverId::TextSnippet => with_store(|st| ModulePopoverData::TextSnippet {
            items: to_snippet_entries(&st.snippets),
            input_code: String::new(),
            input_text: String::new(),
        }),
        ModulePopoverId::PantauSistem => {
            let m = crate::system_monitor::get_system_metrics_internal();
            ModulePopoverData::SystemMonitor {
                cpu_pct: m.cpu_usage,
                cpu_ghz: m.cpu_speed_ghz,
                ram_pct: m.mem_usage,
                ram_used_gb: m.mem_used_gb,
                ram_total_gb: m.mem_total_gb,
                top_process: (!m.top_process.is_empty()).then_some(m.top_process),
                clean_status: None,
            }
        }
        ModulePopoverId::Jaringan => {
            let m = crate::system_monitor::get_system_metrics_internal();
            let label = if crate::connectivity::is_ethernet_connected() {
                "Ethernet".into()
            } else {
                "Wi-Fi".into()
            };
            ModulePopoverData::Network {
                label,
                down_mbps: m.wifi_down_mbps,
                up_mbps: m.wifi_up_mbps,
                ping_ms: None,
                testing: false,
            }
        }
        ModulePopoverId::BateraiDaya => {
            let (has_battery, percent, charging, saver, seconds_remaining) = read_battery_sync();
            ModulePopoverData::BatteryPower {
                has_battery,
                percent,
                charging,
                saver,
                seconds_remaining,
            }
        }
        ModulePopoverId::Penyimpanan => {
            let drives = crate::system_hardware::get_storage_drives()
                .into_iter()
                .map(|d| StorageDriveEntry {
                    letter: d.letter,
                    free_gb: d.free_gb,
                    total_gb: d.total_gb,
                    used_pct: d.used_pct,
                })
                .collect();
            ModulePopoverData::Storage { drives }
        }
        ModulePopoverId::DesktopVirtual => {
            let vd = crate::system_hardware::get_virtual_desktop_state();
            ModulePopoverData::VirtualDesktop {
                current: vd.current,
                names: vd.names,
            }
        }
        ModulePopoverId::HotspotVpn => {
            let vpn = crate::system_hardware::get_vpn_status();
            ModulePopoverData::HotspotVpn {
                hotspot_on: false,
                vpn_connected: vpn.connected,
                vpn_name: vpn.name,
                error: None,
            }
        }
        ModulePopoverId::ModeFokus => ModulePopoverData::FocusMode {
            dnd_enabled: crate::windows_dnd::get_windows_dnd(),
        },
        ModulePopoverId::OutputAudio => {
            let endpoints = crate::audio_endpoints::list_audio_endpoints()
                .into_iter()
                .map(|e| AudioEndpointEntry {
                    id: e.id,
                    name: e.name,
                    desc: e.desc,
                    is_default: e.is_default,
                    device_type: e.device_type,
                })
                .collect();
            ModulePopoverData::AudioOutput {
                volume_pct: 60,
                endpoints,
                error: None,
            }
        }
        ModulePopoverId::SedangDiputar => {
            let m = crate::media_lyrics_store::get_current_media();
            ModulePopoverData::MediaNowPlaying {
                title: m.title,
                artist: m.artist,
                source: m.web_source.or(m.app_id).unwrap_or_default(),
                is_playing: m.is_playing,
                position_sec: m.position,
                duration_sec: m.duration,
                artwork: m.thumbnail.as_deref().and_then(decode_icon_cached),
            }
        }
        ModulePopoverId::KontrolMedia => {
            let m = crate::media_lyrics_store::get_current_media();
            ModulePopoverData::MediaControls {
                title: m.title,
                artist: m.artist,
                is_playing: m.is_playing,
                artwork: m.thumbnail.as_deref().and_then(decode_icon_cached),
            }
        }
        ModulePopoverId::Visualizer => {
            let m = crate::media_lyrics_store::get_current_media();
            ModulePopoverData::Visualizer {
                is_playing: m.is_playing,
            }
        }
        ModulePopoverId::SuaraAmbient => with_store(|st| ModulePopoverData::AmbientSound {
            active_preset: st.ambient_preset,
            playing: is_ambient_playing(),
            volume_pct: st.ambient_volume_pct,
        }),
        ModulePopoverId::Cuaca => with_store(|st| ModulePopoverData::Weather {
            city: st.weather_city.clone(),
            temp_c: 29,
            condition: if lang == Language::Id { "Cerah Berawan".into() } else { "Partly Cloudy".into() },
            humidity: 68,
            is_rain: false,
            input_city: String::new(),
            error: None,
        }),
        ModulePopoverId::JamDunia => with_store(|st| ModulePopoverData::WorldClock {
            pair_idx: st.world_clock_pair,
            clock_24h: true,
            times: compute_world_clock_times(true),
        }),
        ModulePopoverId::WaktuSholat => with_store(|st| {
            let (location, entries, next_idx) =
                if let Some((name, entries, next_idx)) =
                    crate::flyouts_native_bridge::store::compute_prayer_entries_cached(st)
                {
                    (name, entries, next_idx)
                } else {
                    let entries = default_prayer_entries();
                    let t_refs: Vec<&str> = entries.iter().map(|e| e.time.as_str()).collect();
                    let next_idx = compute_next_time_index(&t_refs).unwrap_or(0);
                    (st.prayer_location.clone(), entries, next_idx)
                };
            ModulePopoverData::PrayerTimes {
                location,
                entries,
                next_idx,
                input_city: String::new(),
                error: None,
            }
        }),
        ModulePopoverId::WaterTracker => with_store(|st| ModulePopoverData::WaterTracker {
            intake_ml: if st.water_date == today { st.water_intake_ml } else { 0 },
            target_ml: st.water_target_ml.max(500),
        }),
        ModulePopoverId::IstirahatMata => with_store(|st| {
            let rt = snapshot_eye_rest();
            ModulePopoverData::EyeRest {
                in_break: rt.in_break,
                running: rt.running,
                remaining_sec: rt.remaining_sec,
                completed_today: if st.eye_rest_date == today { st.eye_rest_completed } else { 0 },
            }
        }),
        ModulePopoverId::KutipanHarian => with_store(|st| ModulePopoverData::DailyQuote {
            quote_idx: st.daily_quote_idx,
        }),
        ModulePopoverId::KualitasUdara => with_store(|st| ModulePopoverData::AirQuality {
            city: st.aqi_city.clone(),
            aqi: 48,
            pm25: 12.4,
            pm10: 24.8,
            input_city: String::new(),
            error: None,
        }),
        ModulePopoverId::CheckInMood => with_store(|st| ModulePopoverData::MoodCheckin {
            selected_mood: if st.mood_date == today { st.mood_selected } else { None },
        }),
        _ => state.data,
    };

    state
}

/// Asynchronous live hydration so opening any flyout/popover stays instant (<5ms)
/// while slow WinRT/WMI/COM/UIA queries stream into the active view smoothly.
pub fn spawn_async_hydration(
    _host: &'static NativeFlyoutHost,
    gen: u64,
    target: String,
    app: AppHandle,
) {
    if let Some(mod_id) = ModulePopoverId::from_id(&target) {
        spawn_popover_hydration(gen, mod_id, app);
        return;
    }

    let low = target.trim().to_ascii_lowercase();
    if low == "start" || low == "search" || low == "search_apps" || low.starts_with("search:") {
        tauri::async_runtime::spawn(async move {
            let recent = crate::windows_start_search::get_recent_files(Some(10)).await;
            let recent_entries: Vec<FlyoutRecentFile> = recent
                .into_iter()
                .map(|r| FlyoutRecentFile {
                    id: r.id,
                    name: r.name,
                    folder: r.folder,
                    path: r.path,
                    relative_time: format_relative_ts(r.modified_ts),
                    kind: r.kind,
                    icon_bitmap: r.icon_base64.as_deref().and_then(decode_icon_cached),
                })
                .collect();

            let all_apps_raw = crate::windows_start_search::get_start_menu_apps().await;
            let all_apps: Vec<FlyoutAppEntry> = all_apps_raw
                .into_iter()
                .take(120)
                .map(|a| {
                    let target_path = if a.target_path.is_empty() {
                        a.lnk_path.clone()
                    } else {
                        a.target_path
                    };
                    FlyoutAppEntry {
                        id: a.id,
                        name: a.name,
                        target_path,
                        lnk_path: (!a.lnk_path.is_empty()).then_some(a.lnk_path),
                        arguments: None,
                        icon_bitmap: a.icon_base64.as_deref().and_then(decode_icon_cached),
                    }
                })
                .collect();

            update_view_if_gen(gen, |view| match view {
                FlyoutViewState::Start(s) => {
                    s.loading = false;
                    s.recent_files = recent_entries;
                }
                FlyoutViewState::Search(s) => {
                    s.recent_files = recent_entries;
                    if !all_apps.is_empty() {
                        s.all_apps = all_apps;
                    }
                }
                _ => {}
            });
        });
        return;
    }

    match low.as_str() {
        "quicksettings" => {
            let mut_gen = current_user_mutation_gen();
            tauri::async_runtime::spawn(async move {
                let vol = (crate::get_master_volume().await * 100.0).round().clamp(0.0, 100.0) as u8;
                let muted = crate::get_master_mute().await;
                let toggles = crate::system_quick_state::get_quick_toggles_state().await;
                update_view_if_gen_unmutated(gen, mut_gen, |view| {
                    if let FlyoutViewState::QuickSettings(q) = view {
                        q.volume_pct = vol;
                        q.volume_muted = muted;
                        q.airplane_mode = toggles.airplane_mode;
                        q.battery_saver = toggles.battery_saver;
                        q.night_light = toggles.night_light;
                        q.hotspot_enabled = toggles.hotspot_enabled;
                        q.dnd_enabled = toggles.dnd_enabled;
                    }
                });

                if let Ok(wifi) = crate::connectivity::get_wifi_status().await {
                    let nets: Vec<WifiNetworkItem> = wifi
                        .networks
                        .into_iter()
                        .map(|n| WifiNetworkItem {
                            ssid: n.ssid,
                            signal_pct: n.signal.min(100) as u8,
                            secured: n.is_secure,
                            is_saved: n.is_saved,
                            connected: n.is_connected,
                        })
                        .collect();
                    update_view_if_gen_unmutated(gen, mut_gen, |view| {
                        if let FlyoutViewState::QuickSettings(q) = view {
                            q.wifi_enabled = wifi.enabled;
                            q.wifi_ssid = wifi.connected_ssid;
                            q.wifi_networks = nets;
                        }
                    });
                }

                if let Ok(bt) = crate::connectivity::get_bluetooth_status().await {
                    let devs: Vec<BluetoothDeviceItem> = bt
                        .devices
                        .into_iter()
                        .map(|d| BluetoothDeviceItem {
                            name: d.name,
                            connected: d.is_connected,
                            battery_pct: d.battery,
                        })
                        .collect();
                    update_view_if_gen_unmutated(gen, mut_gen, |view| {
                        if let FlyoutViewState::QuickSettings(q) = view {
                            q.bluetooth_enabled = bt.enabled;
                            q.bluetooth_device = bt.connected_name;
                            q.bt_devices = devs;
                        }
                    });
                }

                if let Ok(a11y) = crate::accessibility_toggles::get_accessibility_state().await {
                    update_view_if_gen_unmutated(gen, mut_gen, |view| {
                        if let FlyoutViewState::QuickSettings(q) = view {
                            q.accessibility = AccessibilityToggles {
                                magnifier: a11y.magnifier,
                                color_filters: a11y.color_filter,
                                narrator: a11y.narrator,
                                mono_audio: a11y.mono_audio,
                                live_captions: a11y.live_captions,
                            };
                        }
                    });
                }
            });
        }
        "volume" => {
            let mut_gen = current_user_mutation_gen();
            tauri::async_runtime::spawn(async move {
                let vol = (crate::get_master_volume().await * 100.0).round().clamp(0.0, 100.0) as u8;
                let muted = crate::get_master_mute().await;
                let sessions: Vec<AudioSessionEntry> = crate::get_audio_sessions()
                    .await
                    .into_iter()
                    .map(|s| AudioSessionEntry {
                        pid: s.pid,
                        name: s.name,
                        volume_pct: (s.volume * 100.0).round().clamp(0.0, 100.0) as u8,
                        muted: s.muted,
                        icon_bitmap: s.icon.as_deref().and_then(decode_icon_cached),
                    })
                    .collect();
                update_view_if_gen_unmutated(gen, mut_gen, |view| {
                    if let FlyoutViewState::SoundMixer(m) = view {
                        m.master_volume_pct = vol;
                        m.master_muted = muted;
                        m.sessions = sessions;
                    }
                });
            });
        }
        "tray" => {
            hydrate_tray_async(gen);
        }
        _ => {}
    }
}

pub fn hydrate_tray_async(gen: u64) {
    tauri::async_runtime::spawn(async move {
        let items: Vec<TrayAppItem> = crate::tray_apps::get_tray_background_apps()
            .await
            .into_iter()
            .take(48)
            .map(|a| TrayAppItem {
                pid: a.pid,
                tray_item_id: a.tray_item_id,
                name: a.name,
                tooltip: a.tooltip,
                process_name: a.process_name,
                exe_path: (!a.exe_path.is_empty()).then_some(a.exe_path),
                hwnd: a.hwnd,
                is_minimized: a.is_minimized,
                is_system_tray: a.is_system_tray,
                is_background_tray: a.is_background_tray,
                can_close: a.can_close,
                icon_bitmap: a.icon_base64.as_deref().and_then(decode_icon_cached),
            })
            .collect();
        update_view_if_gen(gen, |view| {
            if let FlyoutViewState::Tray(t) = view {
                t.loading = false;
                t.error = None;
                t.apps = items;
            }
        });
    });
}

fn spawn_popover_hydration(gen: u64, mod_id: ModulePopoverId, app: AppHandle) {
    match mod_id {
        ModulePopoverId::Clipboard => {
            if let Ok(txt) = crate::read_clipboard_text(app) {
                let trimmed = txt.trim().to_string();
                if !trimmed.is_empty() {
                    crate::flyouts_native_bridge::store::update_store(|st| {
                        st.clipboard.retain(|x| x != &trimmed);
                        st.clipboard.insert(0, trimmed.clone());
                        st.clipboard.truncate(20);
                    });
                    let items = with_store(|st| st.clipboard.clone());
                    update_view_if_gen(gen, |view| {
                        if let FlyoutViewState::ModulePopover(p) = view {
                            if let ModulePopoverData::Clipboard { items: ref mut list } = p.data {
                                *list = items;
                            }
                        }
                    });
                }
            }
        }
        ModulePopoverId::GpuSuhu => {
            tauri::async_runtime::spawn(async move {
                let gpu = crate::gpu_telemetry::get_gpu_telemetry().await;
                update_view_if_gen(gen, |view| {
                    if let FlyoutViewState::ModulePopover(p) = view {
                        if let ModulePopoverData::GpuTemp {
                            ref mut name,
                            ref mut usage_pct,
                            ref mut temp_c,
                            ref mut fan_pct,
                            ref mut vram_used_gb,
                            ref mut vram_total_gb,
                        } = p.data
                        {
                            *name = gpu.name;
                            *usage_pct = gpu.usage_pct.map(|v| v.min(100) as u8);
                            *temp_c = gpu.temp_c.map(|v| v.min(120) as u8);
                            *fan_pct = gpu.fan_pct.map(|v| v.min(100) as u8);
                            *vram_used_gb = gpu.vram_used_gb;
                            *vram_total_gb = gpu.vram_total_gb;
                        }
                    }
                });
            });
        }
        ModulePopoverId::BateraiPerangkat => {
            tauri::async_runtime::spawn(async move {
                if let Ok(bt) = crate::connectivity::get_bluetooth_status().await {
                    let devices: Vec<BtDeviceBatteryEntry> = bt
                        .devices
                        .into_iter()
                        .filter(|d| d.is_connected || d.battery.is_some())
                        .map(|d| BtDeviceBatteryEntry {
                            name: d.name,
                            battery_pct: d.battery,
                        })
                        .collect();
                    update_view_if_gen(gen, |view| {
                        if let FlyoutViewState::ModulePopover(p) = view {
                            if let ModulePopoverData::DeviceBattery {
                                ref mut bt_enabled,
                                devices: ref mut list,
                            } = p.data
                            {
                                *bt_enabled = bt.enabled;
                                *list = devices;
                            }
                        }
                    });
                }
            });
        }
        ModulePopoverId::HotspotVpn => {
            tauri::async_runtime::spawn(async move {
                if let Ok(hs) = crate::connectivity::get_hotspot_status().await {
                    update_view_if_gen(gen, |view| {
                        if let FlyoutViewState::ModulePopover(p) = view {
                            if let ModulePopoverData::HotspotVpn {
                                ref mut hotspot_on, ..
                            } = p.data
                            {
                                *hotspot_on = hs;
                            }
                        }
                    });
                }
            });
        }
        ModulePopoverId::PrivasiKameraMic => {
            tauri::async_runtime::spawn(async move {
                let (cam, mic) = crate::get_privacy_status().await;
                update_view_if_gen(gen, |view| {
                    if let FlyoutViewState::ModulePopover(p) = view {
                        if let ModulePopoverData::PrivacyCamMic {
                            ref mut cam_in_use,
                            ref mut mic_in_use,
                        } = p.data
                        {
                            *cam_in_use = cam;
                            *mic_in_use = mic;
                        }
                    }
                });
            });
        }
        ModulePopoverId::OutputAudio => {
            tauri::async_runtime::spawn(async move {
                let vol = (crate::get_master_volume().await * 100.0).round().clamp(0.0, 100.0) as u8;
                update_view_if_gen(gen, |view| {
                    if let FlyoutViewState::ModulePopover(p) = view {
                        if let ModulePopoverData::AudioOutput {
                            ref mut volume_pct, ..
                        } = p.data
                        {
                            *volume_pct = vol;
                        }
                    }
                });
            });
        }
        ModulePopoverId::MixerSuara => {
            tauri::async_runtime::spawn(async move {
                let vol = (crate::get_master_volume().await * 100.0).round().clamp(0.0, 100.0) as u8;
                let sessions: Vec<AudioSessionEntry> = crate::get_audio_sessions()
                    .await
                    .into_iter()
                    .map(|s| AudioSessionEntry {
                        pid: s.pid,
                        name: s.name,
                        volume_pct: (s.volume * 100.0).round().clamp(0.0, 100.0) as u8,
                        muted: s.muted,
                        icon_bitmap: s.icon.as_deref().and_then(decode_icon_cached),
                    })
                    .collect();
                update_view_if_gen(gen, |view| {
                    if let FlyoutViewState::ModulePopover(p) = view {
                        if let ModulePopoverData::AppMixer {
                            ref mut master_pct,
                            sessions: ref mut list,
                        } = p.data
                        {
                            *master_pct = vol;
                            *list = sessions;
                        }
                    }
                });
            });
        }
        ModulePopoverId::Cuaca => {
            let city = with_store(|st| st.weather_city.clone());
            spawn_weather_refresh(gen, city, resolve_language());
        }
        ModulePopoverId::KualitasUdara => {
            let city = with_store(|st| st.aqi_city.clone());
            spawn_aqi_refresh(gen, city, resolve_language());
        }
        ModulePopoverId::WaktuSholat => {
            let (city, has_cached) = with_store(|st| {
                (
                    st.prayer_location.clone(),
                    crate::flyouts_native_bridge::store::compute_prayer_entries_cached(st).is_some(),
                )
            });
            if !has_cached {
                spawn_prayer_refresh(gen, city, resolve_language());
            }
        }
        _ => {}
    }
}

pub(crate) fn spawn_weather_refresh(gen: u64, city: String, lang: Language) {
    let req_seq = WEATHER_REQ_SEQ.fetch_add(1, Ordering::SeqCst) + 1;
    std::thread::Builder::new()
        .name("gili-flyout-weather".into())
        .spawn(move || {
            let res = fetch_live_weather_for_city(&city, lang);
            if WEATHER_REQ_SEQ.load(Ordering::Acquire) != req_seq {
                return;
            }
            if let Ok(ref r) = res {
                let validated = r.city.clone();
                update_store_async(move |st| st.weather_city = validated);
            }
            let fallback_city = with_store(|st| st.weather_city.clone());
            update_view_if_gen(gen, |view| {
                if let FlyoutViewState::ModulePopover(p) = view {
                    if let ModulePopoverData::Weather {
                        city: ref mut dst_city,
                        ref mut temp_c,
                        ref mut condition,
                        ref mut humidity,
                        ref mut is_rain,
                        ref mut error,
                        ..
                    } = p.data
                    {
                        match res {
                            Ok(r) => {
                                *dst_city = r.city;
                                *temp_c = r.temp_c;
                                *condition = r.condition;
                                *humidity = r.humidity;
                                *is_rain = r.is_rain;
                                *error = None;
                            }
                            Err(e) => {
                                *dst_city = fallback_city;
                                *error = Some(e);
                            }
                        }
                    }
                }
            });
        })
        .ok();
}

pub(crate) fn spawn_aqi_refresh(gen: u64, city: String, lang: Language) {
    let req_seq = AQI_REQ_SEQ.fetch_add(1, Ordering::SeqCst) + 1;
    std::thread::Builder::new()
        .name("gili-flyout-aqi".into())
        .spawn(move || {
            let res = fetch_live_aqi_for_city(&city, lang);
            if AQI_REQ_SEQ.load(Ordering::Acquire) != req_seq {
                return;
            }
            if let Ok((ref name, _, _, _)) = res {
                let validated = name.clone();
                update_store_async(move |st| st.aqi_city = validated);
            }
            let fallback_city = with_store(|st| st.aqi_city.clone());
            update_view_if_gen(gen, |view| {
                if let FlyoutViewState::ModulePopover(p) = view {
                    if let ModulePopoverData::AirQuality {
                        city: ref mut dst_city,
                        ref mut aqi,
                        ref mut pm25,
                        ref mut pm10,
                        ref mut error,
                        ..
                    } = p.data
                    {
                        match res {
                            Ok((name, us_aqi, p25, p10)) => {
                                *dst_city = name;
                                *aqi = us_aqi;
                                *pm25 = p25;
                                *pm10 = p10;
                                *error = None;
                            }
                            Err(e) => {
                                *dst_city = fallback_city;
                                *error = Some(e);
                            }
                        }
                    }
                }
            });
        })
        .ok();
}

pub(crate) fn spawn_prayer_refresh(gen: u64, city: String, lang: Language) {
    let req_seq = PRAYER_REQ_SEQ.fetch_add(1, Ordering::SeqCst) + 1;
    if let Some((name, entries, next_idx)) = compute_prayer_entries_sync(&city) {
        let validated = name.clone();
        update_store_async(move |st| {
            st.prayer_location = validated;
            st.prayer_lat = None;
            st.prayer_lon = None;
            st.prayer_tz = None;
        });
        update_view_if_gen(gen, |view| {
            if let FlyoutViewState::ModulePopover(p) = view {
                if let ModulePopoverData::PrayerTimes {
                    ref mut location,
                    entries: ref mut dst_entries,
                    next_idx: ref mut dst_next,
                    ref mut error,
                    ..
                } = p.data
                {
                    *location = name;
                    *dst_entries = entries;
                    *dst_next = next_idx;
                    *error = None;
                }
            }
        });
        return;
    }
    std::thread::Builder::new()
        .name("gili-flyout-prayer".into())
        .spawn(move || {
            let geo = geocode_city_blocking(&city);
            if PRAYER_REQ_SEQ.load(Ordering::Acquire) != req_seq {
                return;
            }
            if let Some((name, lat, lon, tz)) = geo {
                let validated = name.clone();
                update_store_async(move |st| {
                    st.prayer_location = validated;
                    st.prayer_lat = Some(lat);
                    st.prayer_lon = Some(lon);
                    st.prayer_tz = Some(tz);
                });
                let (entries, next_idx) = compute_prayer_entries_for_coords(&name, lat, lon, tz);
                update_view_if_gen(gen, |view| {
                    if let FlyoutViewState::ModulePopover(p) = view {
                        if let ModulePopoverData::PrayerTimes {
                            ref mut location,
                            entries: ref mut dst_entries,
                            next_idx: ref mut dst_next,
                            ref mut error,
                            ..
                        } = p.data
                        {
                            *location = name;
                            *dst_entries = entries;
                            *dst_next = next_idx;
                            *error = None;
                        }
                    }
                });
            } else {
                let fallback_loc = with_store(|st| st.prayer_location.clone());
                let err_msg = if lang == Language::Id {
                    format!("Kota \"{city}\" tidak ditemukan")
                } else {
                    format!("City \"{city}\" not found")
                };
                update_view_if_gen(gen, |view| {
                    if let FlyoutViewState::ModulePopover(p) = view {
                        if let ModulePopoverData::PrayerTimes {
                            ref mut location,
                            ref mut error,
                            ..
                        } = p.data
                        {
                            *location = fallback_loc;
                            *error = Some(err_msg);
                        }
                    }
                });
            }
        })
        .ok();
}

fn format_relative_ts(modified_ts: u64) -> String {
    let now = std::time::SystemTime::now()
        .duration_since(std::time::UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0);
    let diff = now.saturating_sub(modified_ts);
    if diff < 60 {
        "Just now".into()
    } else if diff < 3600 {
        format!("{}m ago", diff / 60)
    } else if diff < 86400 {
        format!("{}h ago", diff / 3600)
    } else {
        format!("{}d ago", diff / 86400)
    }
}
