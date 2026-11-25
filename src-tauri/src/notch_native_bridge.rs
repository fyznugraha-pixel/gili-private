use gili_notch::model::{
    BatteryInfo, DecodedBitmap, FocusMode, IdleSize, NotchFontSize, NotchShape, NotchThemeMode,
    NotifHudKind, WeatherInfo,
};
use gili_notch::tabs::{
    BrightnessMode, NotifCenterCard, PomodoroMode, PrayerRowItem, ShelfFileCard, ShelfFileKind,
    TodoDueStatus, TodoFilter, TodoTaskRow,
};
use gili_notch::{
    ExpandedTabId, LyricLine, NativeNotchAction, NativeNotchHost, NotchPlacement, NotchPosition,
    NotchState, NotchVariant,
};
use gili_core::color::RgbaColor;
use std::path::Path;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Mutex, OnceLock};
use tauri::{AppHandle, Emitter, Manager};
use tauri_plugin_opener::OpenerExt;

#[derive(Default)]
struct CachedNotchArtwork {
    source_key: Option<String>,
    bitmap: Option<DecodedBitmap>,
}

static HOST: OnceLock<NativeNotchHost> = OnceLock::new();
static ARTWORK_CACHE: OnceLock<Mutex<CachedNotchArtwork>> = OnceLock::new();
static SHELF_CARDS: OnceLock<Mutex<Vec<ShelfFileCard>>> = OnceLock::new();
static CURRENT_POSITION: OnceLock<Mutex<NotchPosition>> = OnceLock::new();
static SYNC_LOOP_STARTED: AtomicBool = AtomicBool::new(false);

fn host() -> &'static NativeNotchHost {
    HOST.get_or_init(|| NativeNotchHost::new(default_live_notch_state()))
}

fn artwork_cache() -> &'static Mutex<CachedNotchArtwork> {
    ARTWORK_CACHE.get_or_init(|| Mutex::new(CachedNotchArtwork::default()))
}

fn shelf_cards_store() -> &'static Mutex<Vec<ShelfFileCard>> {
    SHELF_CARDS.get_or_init(|| Mutex::new(Vec::new()))
}

fn current_position_store() -> &'static Mutex<NotchPosition> {
    CURRENT_POSITION.get_or_init(|| Mutex::new(NotchPosition::Top))
}

fn decode_artwork_cached(thumb: &Option<String>) -> Option<DecodedBitmap> {
    let mut cache = artwork_cache().lock().unwrap_or_else(|e| e.into_inner());
    if cache.source_key == *thumb {
        return cache.bitmap.clone();
    }
    cache.source_key = thumb.clone();
    cache.bitmap = thumb.as_deref().and_then(|raw| {
        let decoded = gili_miniplayer::artwork::decode_artwork_from_thumbnail(raw)?;
        Some(DecodedBitmap {
            width: decoded.cover.width,
            height: decoded.cover.height,
            bgra_premul: decoded.cover.bgra_premul.as_ref().clone(),
        })
    });
    cache.bitmap.clone()
}

fn compute_active_lyric_index(lines: &[LyricLine], pos: f32, offset: f32) -> Option<usize> {
    if lines.is_empty() {
        return None;
    }
    let eff = pos + offset + 0.12;
    let mut active = None;
    for (idx, ln) in lines.iter().enumerate() {
        if eff >= ln.time_sec {
            active = Some(idx);
        } else {
            break;
        }
    }
    active
}

fn default_live_notch_state() -> NotchState {
    let mut state = NotchState::default();
    state.frame.tabs = vec![
        ExpandedTabId::MediaExpanded,
        ExpandedTabId::QuickControl,
        ExpandedTabId::Todo,
        ExpandedTabId::Pomodoro,
        ExpandedTabId::DropShelf,
        ExpandedTabId::WaterReminder,
        ExpandedTabId::PrayerReminder,
        ExpandedTabId::SysMonitor,
        ExpandedTabId::Clipboard,
        ExpandedTabId::VolumeMixer,
        ExpandedTabId::MiniNote,
    ];
    state.frame.has_next = true;
    state.tabs.media.title.clear();
    state.tabs.media.artist.clear();
    state.tabs.media.source_app.clear();
    state.tabs.media.is_playing = false;
    state.tabs.media.position_sec = 0.0;
    state.tabs.media.duration_sec = 0.0;
    state.tabs.media.active_lyric_index = None;
    state.tabs.shelf.files = shelf_cards_store()
        .lock()
        .map(|g| g.clone())
        .unwrap_or_default();
    state.idle.stashed_files = state.tabs.shelf.files.len() as u32;
    state.tabs.todo.pending.clear();
    state.tabs.todo.done_count = 0;
    state.tabs.todo.total_count = 0;
    state.tabs.todo.completed_count = 0;
    state.tabs.notif_center.items.clear();
    state.tabs.notif_center.per_app.clear();
    state.tabs.notif_center.total_count = 0;
    state.tabs.notif_center.unread_count = 0;
    state.tabs.clipboard.items.clear();
    populate_live_telemetry(&mut state);
    state
}

fn compute_placement_for_position(pos: NotchPosition) -> NotchPlacement {
    #[cfg(windows)]
    {
        use windows::Win32::Foundation::POINT;
        use windows::Win32::Graphics::Gdi::{
            GetMonitorInfoW, MonitorFromPoint, MONITORINFO, MONITOR_DEFAULTTOPRIMARY,
        };
        use windows::Win32::UI::HiDpi::{GetDpiForMonitor, MDT_EFFECTIVE_DPI};

        let mon = unsafe { MonitorFromPoint(POINT { x: 0, y: 0 }, MONITOR_DEFAULTTOPRIMARY) };
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        if unsafe { GetMonitorInfoW(mon, &mut mi).as_bool() } {
            let mut dpi_x: u32 = 96;
            let mut dpi_y: u32 = 96;
            let sf = if unsafe {
                GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &mut dpi_x, &mut dpi_y).is_ok()
            } && dpi_x >= 96
            {
                (dpi_x as f32 / 96.0).max(1.0)
            } else {
                1.0
            };
            let rc = mi.rcMonitor;
            let mon_w = rc.right - rc.left;
            let mon_h = rc.bottom - rc.top;
            let phys_w = ((740.0 * sf).round() as i32).min(mon_w).max(1);
            let phys_h = ((470.0 * sf).round() as i32).min(mon_h).max(1);
            let x = match pos {
                NotchPosition::Left | NotchPosition::TopLeft | NotchPosition::BottomLeft => rc.left,
                NotchPosition::Right | NotchPosition::TopRight | NotchPosition::BottomRight => {
                    rc.right - phys_w
                }
                _ => rc.left + (mon_w - phys_w) / 2,
            };
            let y = match pos {
                NotchPosition::Left | NotchPosition::Right => rc.top + (mon_h - phys_h) / 2,
                NotchPosition::Bottom | NotchPosition::BottomLeft | NotchPosition::BottomRight => {
                    rc.bottom - phys_h
                }
                _ => rc.top,
            };
            return NotchPlacement {
                x,
                y,
                width: phys_w,
                height: phys_h,
            };
        }
    }
    NotchPlacement { x: 590, y: 0, width: 740, height: 470 }
}

fn read_local_clock_and_date() -> (String, String, u32) {
    #[cfg(windows)]
    {
        use windows::Win32::System::SystemInformation::GetLocalTime;
        const DAYS: [&str; 7] = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
        const MONTHS: [&str; 12] = [
            "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
        ];
        let st = unsafe { GetLocalTime() };
        let clock = format!("{:02}:{:02}", st.wHour, st.wMinute);
        let wd = DAYS[(st.wDayOfWeek as usize).min(6)];
        let mo = MONTHS[(st.wMonth.saturating_sub(1) as usize).min(11)];
        let date = format!("{wd}, {} {mo}", st.wDay);
        let mins = st.wHour as u32 * 60 + st.wMinute as u32;
        return (clock, date, mins);
    }
    #[cfg(not(windows))]
    {
        ("09:41".into(), "Mon, 1 Jan".into(), 581)
    }
}

fn read_battery_info() -> Option<BatteryInfo> {
    #[cfg(windows)]
    {
        use windows::Win32::System::Power::{GetSystemPowerStatus, SYSTEM_POWER_STATUS};
        let mut sps = SYSTEM_POWER_STATUS::default();
        if unsafe { GetSystemPowerStatus(&mut sps).is_ok() } && sps.BatteryLifePercent <= 100 {
            return Some(BatteryInfo {
                percent: sps.BatteryLifePercent,
                is_charging: sps.ACLineStatus == 1,
            });
        }
    }
    None
}

fn populate_live_telemetry(state: &mut NotchState) {
    let (clock, date, mins_today) = read_local_clock_and_date();
    let battery = read_battery_info();
    let (cpu, ram, _, _, _) = crate::system_monitor::sample_quick_cpu_mem();
    let dnd = crate::windows_dnd::get_windows_dnd();
    let todos = crate::flyouts_native_bridge::snapshot_shared_todos();
    let (pomo_run, pomo_break, pomo_rem, pomo_tot) =
        crate::flyouts_native_bridge::snapshot_shared_pomodoro();
    let (_, _, water_ml, water_target) =
        crate::flyouts_native_bridge::snapshot_shared_hydration();
    let prayer = crate::flyouts_native_bridge::compute_shared_prayer_times();
    let notifs = crate::flyouts_native_bridge::snapshot_shared_notifications();
    let widget_weather = crate::desktop_widgets_bridge::engine()
        .with_hub_read(|hub| {
            if hub.weather.available {
                Some((
                    hub.weather.location_name.clone(),
                    hub.weather.current_temp_c,
                    hub.weather.current_code,
                ))
            } else {
                None
            }
        })
        .flatten();

    state.idle.clock_text = clock.clone();
    state.idle.date_text = date.clone();
    state.idle.battery = battery;
    state.idle.cpu_usage = cpu;
    state.idle.ram_usage = ram;
    state.idle.focus_mode = if dnd { FocusMode::Dnd } else { FocusMode::Normal };
    state.idle.stashed_files = state.tabs.shelf.files.len() as u32;

    state.frame.time_label = clock;
    state.frame.date_label = date;
    state.frame.battery = battery;

    if let Some((city, temp_c, code)) = widget_weather {
        let info = WeatherInfo {
            temp: format!("{}°C", temp_c.round() as i32),
            code,
            location_name: Some(city),
        };
        state.idle.weather = Some(info.clone());
        state.frame.weather = Some(info);
    }

    // System Monitor tab
    state.tabs.sys_monitor.cpu_usage = cpu;
    state.tabs.sys_monitor.mem_usage = ram;
    state.tabs.sys_monitor.cpu_history.push(cpu.clamp(0.0, 100.0));
    if state.tabs.sys_monitor.cpu_history.len() > 20 {
        let excess = state.tabs.sys_monitor.cpu_history.len() - 20;
        state.tabs.sys_monitor.cpu_history.drain(0..excess);
    }
    state.tabs.sys_monitor.mem_history.push(ram.clamp(0.0, 100.0));
    if state.tabs.sys_monitor.mem_history.len() > 20 {
        let excess = state.tabs.sys_monitor.mem_history.len() - 20;
        state.tabs.sys_monitor.mem_history.drain(0..excess);
    }

    // Control Center tab
    state.tabs.control_center.focus_mode = state.idle.focus_mode;
    state.tabs.control_center.focus_label = if dnd { "DND".into() } else { "Normal".into() };
    state.tabs.control_center.stashed_files_count = state.tabs.shelf.files.len() as u32;

    // Todo tab
    let done_count = todos.iter().filter(|(_, _, d)| *d).count() as u32;
    let total_count = todos.len() as u32;
    let pending_rows: Vec<TodoTaskRow> = todos
        .into_iter()
        .filter(|(_, _, done)| !done)
        .map(|(id, text, _)| TodoTaskRow {
            id,
            text,
            repeat_badge: None,
            due_badge: None,
            due_time: None,
            due_status: TodoDueStatus::Upcoming,
        })
        .collect();
    state.idle.pending_todos = pending_rows.len() as u32;
    state.tabs.todo.done_count = done_count;
    state.tabs.todo.total_count = total_count;
    state.tabs.todo.completed_count = done_count;
    state.tabs.todo.pending = pending_rows;

    // Pomodoro tab
    state.tabs.pomodoro.is_running = pomo_run;
    state.tabs.pomodoro.mode = if pomo_break {
        PomodoroMode::ShortBreak
    } else {
        PomodoroMode::Focus
    };
    state.tabs.pomodoro.remaining_seconds = pomo_rem;
    state.tabs.pomodoro.total_seconds = pomo_tot.max(60);

    // Water tab
    state.tabs.water.current_ml = water_ml;
    state.tabs.water.target_ml = water_target.max(500);

    // Prayer tab
    if let Some((city, times)) = prayer {
        const NAMES: [&str; 5] = ["Fajr", "Dhuhr", "Asr", "Maghrib", "Isha"];
        const MILESTONES: [f32; 5] = [0.0, 50.0, 72.0, 90.0, 100.0];
        let parse_mins = |t: &str| -> u32 {
            let mut sp = t.split(':');
            let h = sp.next().and_then(|v| v.parse::<u32>().ok()).unwrap_or(0);
            let m = sp.next().and_then(|v| v.parse::<u32>().ok()).unwrap_or(0);
            h * 60 + m
        };
        let mut next_idx = 0usize;
        let mut diff_mins = 24 * 60 - mins_today + parse_mins(&times[0]);
        for (i, t) in times.iter().enumerate() {
            let pm = parse_mins(t);
            if pm > mins_today {
                next_idx = i;
                diff_mins = pm - mins_today;
                break;
            }
        }
        let dh = diff_mins / 60;
        let dm = diff_mins % 60;
        let countdown = if dh > 0 { format!("{dh}h {dm}m") } else { format!("{dm}m") };
        state.idle.prayer_label = format!("{} {}", NAMES[next_idx], times[next_idx]);
        state.tabs.prayer.location_name = city;
        state.tabs.prayer.next_prayer_name = NAMES[next_idx].into();
        state.tabs.prayer.next_prayer_time = times[next_idx].clone();
        state.tabs.prayer.countdown_text = countdown;
        state.tabs.prayer.day_progress_pct = ((mins_today as f32 / 1440.0) * 100.0).clamp(0.0, 100.0);
        state.tabs.prayer.rows = times
            .iter()
            .enumerate()
            .map(|(i, t)| {
                let pm = parse_mins(t);
                PrayerRowItem {
                    name: NAMES[i].into(),
                    time: t.clone(),
                    is_next: i == next_idx,
                    is_completed: pm < mins_today,
                    is_past: pm < mins_today,
                    notif_on: true,
                    milestone_pct: MILESTONES[i],
                }
            })
            .collect();
    }

    // Notifications tab
    let unread = notifs.len() as u32;
    state.idle.unread_notifs = unread;
    state.frame.unread_notifications = unread;
    state.tabs.prayer.unread_notifications = unread;
    state.tabs.notif_center.total_count = unread;
    state.tabs.notif_center.unread_count = unread;
    state.tabs.notif_center.dnd_active = dnd;
    state.tabs.notif_center.items = notifs
        .into_iter()
        .take(12)
        .map(|(_id, app_name, title, body, time_label)| NotifCenterCard {
            app_name,
            title,
            body,
            time_label,
            read: false,
            badge_bg: RgbaColor::new(56, 130, 246, 0.22),
            badge_fg: RgbaColor::rgb(147, 197, 253),
            logo: None,
        })
        .collect();
}

fn ensure_sync_loop() {
    if SYNC_LOOP_STARTED.swap(true, Ordering::SeqCst) {
        return;
    }
    std::thread::Builder::new()
        .name("gili-native-notch-sync".into())
        .spawn(|| loop {
            std::thread::sleep(std::time::Duration::from_secs(2));
            if is_native_visible() {
                if let Some(h) = HOST.get() {
                    h.update_state(populate_live_telemetry);
                }
            }
        })
        .ok();
}

fn populate_live_media(state: &mut NotchState) {
    let m = crate::media_lyrics_store::get_current_media();
    let art = decode_artwork_cached(&m.thumbnail);

    state.media.title = m.title.clone();
    state.media.artist = m.artist.clone();
    state.media.is_playing = m.is_playing;
    state.media.artwork = art.clone();

    state.tabs.media.title = m.title;
    state.tabs.media.artist = m.artist;
    if let Some(app_id) = m.app_id {
        state.tabs.media.source_app = app_id;
    }
    state.tabs.media.is_playing = m.is_playing;
    state.tabs.media.position_sec = m.position as f32;
    state.tabs.media.duration_sec = m.duration as f32;
    state.tabs.media.artwork = art;

    if let Some(l) = crate::media_lyrics_store::get_current_lyrics() {
        state.tabs.media.lyrics_offset_sec = l.offset as f32;
        if !l.provider_name.is_empty() {
            state.tabs.media.lyrics_provider_badge = l.provider_name;
        }
        state.tabs.media.lyrics_lines = l
            .lines
            .into_iter()
            .map(|ln| LyricLine {
                time_sec: ln.time as f32,
                text: ln.text,
            })
            .collect();
        state.tabs.media.active_lyric_index = compute_active_lyric_index(
            &state.tabs.media.lyrics_lines,
            state.tabs.media.position_sec,
            state.tabs.media.lyrics_offset_sec,
        );
    } else {
        state.tabs.media.lyrics_lines.clear();
        state.tabs.media.active_lyric_index = None;
    }

    // Auto-transition collapsed pill between Idle and Media when playback starts or stops.
    let has_active_media = state.media.is_playing && !state.media.title.is_empty();
    if state.variant == NotchVariant::Idle && has_active_media {
        state.variant = NotchVariant::Media;
    } else if state.variant == NotchVariant::Media && !has_active_media {
        state.variant = NotchVariant::Idle;
    }
}

fn build_shelf_card(path_str: &str) -> ShelfFileCard {
    let p = Path::new(path_str);
    let name = p
        .file_name()
        .map(|n| n.to_string_lossy().to_string())
        .filter(|n| !n.is_empty())
        .unwrap_or_else(|| path_str.to_string());
    let ext = p
        .extension()
        .map(|e| e.to_string_lossy().to_ascii_uppercase())
        .unwrap_or_else(|| "FILE".to_string());
    let kind = match ext.as_str() {
        "PNG" | "JPG" | "JPEG" | "WEBP" | "GIF" | "BMP" | "SVG" => ShelfFileKind::Image,
        "ZIP" | "RAR" | "7Z" | "TAR" | "GZ" => ShelfFileKind::Archive,
        "RS" | "TS" | "TSX" | "JS" | "JSX" | "PY" | "JSON" | "TOML" | "HTML" | "CSS" => {
            ShelfFileKind::Code
        }
        "PDF" | "DOC" | "DOCX" | "TXT" | "MD" | "XLSX" | "PPTX" => ShelfFileKind::Document,
        _ => ShelfFileKind::Generic,
    };
    let size_label = std::fs::metadata(p)
        .map(|m| {
            let b = m.len();
            if b >= 1_048_576 {
                format!("{:.1} MB", b as f64 / 1_048_576.0)
            } else if b >= 1024 {
                format!("{} KB", b / 1024)
            } else {
                format!("{b} B")
            }
        })
        .unwrap_or_else(|_| "—".to_string());

    ShelfFileCard {
        path: path_str.to_string(),
        name,
        ext_badge: ext,
        size_label,
        kind,
        thumbnail: None,
    }
}

fn handle_tab_action(app: &AppHandle, cmd: &str) {
    match cmd {
        "cc:wifi" => {
            let mut next = true;
            host().update_state(|st| {
                st.tabs.control_center.wifi_connected = !st.tabs.control_center.wifi_connected;
                next = st.tabs.control_center.wifi_connected;
            });
            tauri::async_runtime::spawn(async move {
                if let Ok(actual) = crate::connectivity::toggle_wifi(next).await {
                    host().update_state(|st| {
                        st.tabs.control_center.wifi_connected = actual;
                    });
                }
            });
        }
        "cc:bt" => {
            let mut next = true;
            host().update_state(|st| {
                st.tabs.control_center.bt_connected = !st.tabs.control_center.bt_connected;
                next = st.tabs.control_center.bt_connected;
            });
            tauri::async_runtime::spawn(async move {
                if let Ok(actual) = crate::connectivity::toggle_bluetooth(next).await {
                    host().update_state(|st| {
                        st.tabs.control_center.bt_connected = actual;
                    });
                }
            });
        }
        "cc:mode" => {
            let next_dnd = !crate::windows_dnd::get_windows_dnd();
            let _ = crate::windows_dnd::set_windows_dnd(next_dnd);
            host().update_state(populate_live_telemetry);
        }
        "cc:hotspot" => {
            let _ = app.opener().open_url("ms-settings:network-mobilehotspot", None::<&str>);
        }
        "cc:lock" => crate::system_power_action("lock"),
        "cc:sleep" => crate::system_power_action("sleep"),
        "cc:power" => {
            let _ = app.opener().open_url("ms-settings:powersleep", None::<&str>);
        }
        "cc:snip" => {
            let _ = app.opener().open_url("ms-screenclip:", None::<&str>);
        }
        "cc:tab:clipboard" => {
            let _ = native_notch_set_tab(ExpandedTabId::Clipboard);
        }
        "cc:tab:todo" => {
            let _ = native_notch_set_tab(ExpandedTabId::Todo);
        }
        "cc:tab:shelf" => {
            let _ = native_notch_set_tab(ExpandedTabId::DropShelf);
        }
        "cc:tab:mixer" => {
            let _ = native_notch_set_tab(ExpandedTabId::VolumeMixer);
        }
        "cc:bright_step" => {
            let mut next_pct = 50u8;
            host().update_state(|st| {
                let cur = st.tabs.control_center.brightness_percent;
                next_pct = if cur >= 95 { 20 } else { (cur + 15).min(100) };
                st.tabs.control_center.brightness_percent = next_pct;
            });
            crate::set_brightness(next_pct);
        }
        "cc:bright_mode" => {
            host().update_state(|st| {
                st.tabs.control_center.brightness_mode = match st.tabs.control_center.brightness_mode {
                    BrightnessMode::Manual => BrightnessMode::Auto,
                    BrightnessMode::Auto => BrightnessMode::Reading,
                    BrightnessMode::Reading => BrightnessMode::Manual,
                };
            });
        }
        "cc:vol_step" | "mixer:master_step" => {
            let mut next_pct = 50u8;
            host().update_state(|st| {
                let cur = st.tabs.control_center.volume_percent;
                next_pct = if cur >= 95 { 10 } else { (cur + 15).min(100) };
                st.tabs.control_center.volume_percent = next_pct;
                st.tabs.volume_mixer.master_volume = next_pct;
            });
            crate::set_master_volume(next_pct as f32 / 100.0);
        }
        "mixer:open_sound" => {
            crate::audio_endpoints::open_sound_settings_page(None);
        }
        "todo:filter:today" => {
            host().update_state(|st| st.tabs.todo.filter = TodoFilter::Today);
        }
        "todo:filter:upcoming" => {
            host().update_state(|st| st.tabs.todo.filter = TodoFilter::Upcoming);
        }
        "todo:filter:all" => {
            host().update_state(|st| st.tabs.todo.filter = TodoFilter::All);
        }
        "pomo:toggle" => {
            crate::flyouts_native_bridge::toggle_pomodoro_from_dock();
            host().update_state(populate_live_telemetry);
        }
        "pomo:reset" => {
            crate::flyouts_native_bridge::reset_pomodoro_from_dock();
            host().update_state(populate_live_telemetry);
        }
        "pomo:mode:focus" => {
            host().update_state(|st| {
                st.tabs.pomodoro.mode = PomodoroMode::Focus;
                st.tabs.pomodoro.remaining_seconds = 25 * 60;
                st.tabs.pomodoro.total_seconds = 25 * 60;
            });
        }
        "pomo:mode:short" => {
            host().update_state(|st| {
                st.tabs.pomodoro.mode = PomodoroMode::ShortBreak;
                st.tabs.pomodoro.remaining_seconds = 5 * 60;
                st.tabs.pomodoro.total_seconds = 5 * 60;
            });
        }
        "pomo:mode:long" => {
            host().update_state(|st| {
                st.tabs.pomodoro.mode = PomodoroMode::LongBreak;
                st.tabs.pomodoro.remaining_seconds = 15 * 60;
                st.tabs.pomodoro.total_seconds = 15 * 60;
            });
        }
        "pomo:skip" => {
            crate::flyouts_native_bridge::reset_pomodoro_from_dock();
            host().update_state(populate_live_telemetry);
        }
        "water:cup_dec" => {
            host().update_state(|st| {
                st.tabs.water.default_cup_ml = st.tabs.water.default_cup_ml.saturating_sub(50).max(50);
            });
        }
        "water:cup_inc" => {
            host().update_state(|st| {
                st.tabs.water.default_cup_ml = (st.tabs.water.default_cup_ml + 50).min(1000);
            });
        }
        "water:drink" => {
            let mut cup = 250u32;
            host().update_state(|st| {
                cup = st.tabs.water.default_cup_ml.max(50);
            });
            crate::flyouts_native_bridge::log_shared_water_ml(cup);
            host().update_state(populate_live_telemetry);
        }
        "shelf:clear" => {
            clear_shelf_files(app);
        }
        "clip:clear" => {
            host().update_state(|st| st.tabs.clipboard.items.clear());
        }
        "notif:clear" => {
            crate::flyouts_native_bridge::clear_shared_notifications();
            host().update_state(populate_live_telemetry);
        }
        "notif:mark_read" => {
            host().update_state(|st| {
                for item in &mut st.tabs.notif_center.items {
                    item.read = true;
                }
                st.tabs.notif_center.unread_count = 0;
                st.idle.unread_notifs = 0;
                st.frame.unread_notifications = 0;
            });
        }
        "note:new" => {
            let _ = app.emit("gili:quick-note-requested", ());
            host().update_state(|st| {
                let (clock, _, _) = read_local_clock_and_date();
                st.tabs.mini_note.notes.insert(
                    0,
                    gili_notch::tabs::MiniNoteCardItem {
                        title: "Quick Note".into(),
                        preview: "Created from Native Notch".into(),
                        timestamp: clock,
                        dot_color: RgbaColor::rgb(56, 130, 246),
                        pinned: false,
                    },
                );
                st.tabs.mini_note.total_count = st.tabs.mini_note.notes.len();
            });
        }
        other => {
            if let Some(idx_s) = other.strip_prefix("todo:toggle:") {
                if let Ok(idx) = idx_s.parse::<usize>() {
                    let mut target_id = None;
                    host().update_state(|st| {
                        target_id = st.tabs.todo.pending.get(idx).map(|t| t.id.clone());
                    });
                    if let Some(id) = target_id {
                        crate::flyouts_native_bridge::toggle_shared_todo_by_id(&id);
                        host().update_state(populate_live_telemetry);
                    }
                }
            } else if let Some(idx_s) = other.strip_prefix("shelf:open:") {
                if let Ok(idx) = idx_s.parse::<usize>() {
                    let target_path = shelf_cards_store()
                        .lock()
                        .ok()
                        .and_then(|g| g.get(idx).map(|c| c.path.clone()))
                        .unwrap_or_default();
                    if !target_path.is_empty() {
                        let _ = app.opener().open_path(target_path, None::<&str>);
                    }
                }
            } else if let Some(idx_s) = other.strip_prefix("shelf:remove:") {
                if let Ok(idx) = idx_s.parse::<usize>() {
                    let removed = shelf_cards_store().lock().ok().and_then(|mut g| {
                        if idx < g.len() {
                            Some(g.remove(idx))
                        } else {
                            None
                        }
                    });
                    if let Some(card) = removed {
                        host().update_state(|st| {
                            if idx < st.tabs.shelf.files.len() {
                                st.tabs.shelf.files.remove(idx);
                            }
                            st.idle.stashed_files = st.tabs.shelf.files.len() as u32;
                        });
                        if !card.path.is_empty() {
                            let _ = app.emit("gili:dropzone-remove-file", card.path);
                        }
                    }
                }
            } else if let Some(idx_s) = other.strip_prefix("clip:pin:") {
                if let Ok(idx) = idx_s.parse::<usize>() {
                    host().update_state(|st| {
                        if let Some(item) = st.tabs.clipboard.items.get_mut(idx) {
                            item.pinned = !item.pinned;
                        }
                    });
                }
            } else if let Some(idx_s) = other.strip_prefix("clip:copy:") {
                if let Ok(idx) = idx_s.parse::<usize>() {
                    let mut text = None;
                    host().update_state(|st| {
                        text = st.tabs.clipboard.items.get(idx).map(|i| i.text.clone());
                    });
                    if let Some(t) = text {
                        let _ = gili_widgets::providers::local_stores::copy_text_to_clipboard_silently(&t);
                    }
                }
            } else if let Some(idx_s) = other.strip_prefix("clip:del:") {
                if let Ok(idx) = idx_s.parse::<usize>() {
                    host().update_state(|st| {
                        if idx < st.tabs.clipboard.items.len() {
                            st.tabs.clipboard.items.remove(idx);
                        }
                    });
                }
            } else if let Some(idx_s) = other.strip_prefix("mixer:app_step:") {
                if let Ok(idx) = idx_s.parse::<usize>() {
                    host().update_state(|st| {
                        if let Some(s) = st.tabs.volume_mixer.sessions.get_mut(idx) {
                            s.volume_percent = if s.volume_percent >= 95 {
                                10
                            } else {
                                (s.volume_percent + 15).min(100)
                            };
                            s.muted = false;
                        }
                    });
                }
            }
        }
    }
}

fn handle_native_action(app: &AppHandle, action: NativeNotchAction) {
    match action {
        NativeNotchAction::VariantChanged(v) => {
            let _ = app.emit("native-notch:variant-changed", v);
        }
        NativeNotchAction::TabChanged(tab) => {
            host().update_state(populate_live_telemetry);
            let _ = app.emit("native-notch:tab-changed", tab);
        }
        NativeNotchAction::MediaCommand(cmd) => {
            let smtc_cmd = match cmd.as_str() {
                "toggle" | "play_pause" => Some("play_pause"),
                "prev" | "previous" => Some("prev"),
                "next" => Some("next"),
                _ => None,
            };
            if let Some(mapped) = smtc_cmd {
                let mapped_owned = mapped.to_string();
                tauri::async_runtime::spawn(async move {
                    let _ = crate::smtc_action(mapped_owned).await;
                });
            }
            let _ = app.emit("native-notch:media-command", cmd);
        }
        NativeNotchAction::LyricsToggled(open) => {
            let _ = app.emit("native-notch:lyrics-toggled", open);
        }
        NativeNotchAction::OpenSettingsRequested => {
            crate::show_or_create_settings_window(app, None);
            let _ = app.emit("native-notch:open-settings", ());
        }
        NativeNotchAction::OpenMiniPlayerRequested => {
            let _ = crate::miniplayer_window::show_or_create_miniplayer(app);
            let _ = app.emit("native-notch:open-miniplayer", ());
        }
        NativeNotchAction::NotifOpened => {
            let _ = native_notch_set_tab(ExpandedTabId::NotifCenter);
            let _ = app.emit("native-notch:notif-opened", ());
        }
        NativeNotchAction::FilesDropped(paths) => {
            let cards: Vec<ShelfFileCard> = paths.iter().map(|p| build_shelf_card(p)).collect();
            if !cards.is_empty() {
                if let Ok(mut store) = shelf_cards_store().lock() {
                    store.extend(cards.clone());
                    if store.len() > 24 {
                        let excess = store.len() - 24;
                        store.drain(0..excess);
                    }
                }
                host().update_state(|st| {
                    st.tabs.shelf.files.extend(cards);
                    if st.tabs.shelf.files.len() > 24 {
                        let excess = st.tabs.shelf.files.len() - 24;
                        st.tabs.shelf.files.drain(0..excess);
                    }
                    st.idle.stashed_files = st.tabs.shelf.files.len() as u32;
                });
            }
            let _ = app.emit("native-notch:files-dropped", paths);
        }
        NativeNotchAction::TabAction(cmd) => {
            handle_tab_action(app, &cmd);
        }
        NativeNotchAction::WindowDestroyed => {
            let _ = app.emit("native-notch:destroyed", ());
        }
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

pub fn reposition_on_display_change() {
    let Some(h) = HOST.get() else {
        return;
    };
    if !h.is_running() {
        return;
    }
    let pos = current_position_store()
        .lock()
        .map(|g| *g)
        .unwrap_or(NotchPosition::Top);
    h.reposition(compute_placement_for_position(pos));
}

pub fn apply_settings_state(settings: &gili_settings::SettingsWindowState) {
    let pos = match settings.appearance.position {
        gili_settings::NotchAnchorPos::TopLeft => NotchPosition::TopLeft,
        gili_settings::NotchAnchorPos::Top => NotchPosition::Top,
        gili_settings::NotchAnchorPos::TopRight => NotchPosition::TopRight,
        gili_settings::NotchAnchorPos::Left => NotchPosition::Left,
        gili_settings::NotchAnchorPos::Right => NotchPosition::Right,
        gili_settings::NotchAnchorPos::BottomLeft => NotchPosition::BottomLeft,
        gili_settings::NotchAnchorPos::Bottom => NotchPosition::Bottom,
        gili_settings::NotchAnchorPos::BottomRight => NotchPosition::BottomRight,
    };
    let prev_pos = current_position_store()
        .lock()
        .map(|g| *g)
        .unwrap_or(NotchPosition::Top);
    if let Ok(mut g) = current_position_store().lock() {
        *g = pos;
    }

    let enabled_tabs: Vec<ExpandedTabId> = settings
        .tabs
        .items
        .iter()
        .filter(|t| t.enabled)
        .map(|t| t.id)
        .collect();
    let is_id = settings.language == gili_settings::Language::Id;

    host().update_state(|st| {
        st.surface.shape = match settings.appearance.shape {
            gili_settings::NotchShapeMode::Notch => NotchShape::Notch,
            gili_settings::NotchShapeMode::Island => NotchShape::Island,
        };
        st.surface.position = pos;
        st.surface.with_ears = settings.appearance.ears_enabled;
        st.surface.is_light = settings.is_light_mode;
        st.surface.opacity = settings.appearance.opacity.clamp(0.15, 1.0);
        st.surface.blur = settings.appearance.blur.clamp(0, 100) as f32;
        st.surface.island_top_offset = settings.appearance.island_top_offset.clamp(4, 24) as f32;
        st.surface.theme_mode = if st.surface.opacity >= 0.98 && st.surface.blur <= 1.0 {
            NotchThemeMode::Solid
        } else if st.surface.blur >= 45.0 {
            NotchThemeMode::Clear
        } else {
            NotchThemeMode::Glass
        };
        st.surface.custom_color = if settings.appearance.custom_idle_color_enabled {
            RgbaColor::from_hex(&settings.appearance.custom_idle_color)
        } else {
            None
        };
        st.idle.custom_text_color = if settings.appearance.custom_idle_text_color_enabled {
            RgbaColor::from_hex(&settings.appearance.custom_idle_text_color)
        } else {
            None
        };
        st.idle.layout = settings.idle.layout;
        st.idle.size = match settings.appearance.idle_size {
            gili_settings::SizeTier::SmallOrCompact => IdleSize::Compact,
            gili_settings::SizeTier::Default => IdleSize::Default,
            gili_settings::SizeTier::Large => IdleSize::Large,
        };
        st.idle.font_size = match settings.appearance.font_size {
            gili_settings::SizeTier::SmallOrCompact => NotchFontSize::Small,
            gili_settings::SizeTier::Default => NotchFontSize::Default,
            gili_settings::SizeTier::Large => NotchFontSize::Large,
        };
        if !enabled_tabs.is_empty() {
            st.frame.tabs = enabled_tabs.clone();
            if let Some(idx) = st.frame.tabs.iter().position(|t| *t == st.frame.active_tab) {
                st.frame.current_page_index = idx;
            } else {
                st.frame.current_page_index = 0;
                st.frame.active_tab = st.frame.tabs[0];
            }
            st.frame.title = st.frame.active_tab.default_title(is_id).to_string();
            st.frame.has_prev = st.frame.current_page_index > 0;
            st.frame.has_next = st.frame.current_page_index + 1 < st.frame.tabs.len();
        }
        st.frame.show_page_dots = settings.tabs.show_page_dots;
    });

    if prev_pos != pos && is_native_visible() {
        host().reposition(compute_placement_for_position(pos));
    }
}

pub fn show_test_notification(lang: gili_settings::Language) {
    if !is_native_visible() {
        return;
    }
    let is_id = lang == gili_settings::Language::Id;
    let (clock, _, _) = read_local_clock_and_date();
    host().update_state(|st| {
        st.notif.kind = NotifHudKind::Bell;
        st.notif.app_name = "Gili".into();
        st.notif.title = if is_id { "Uji Notifikasi" } else { "Test Notification" }.into();
        st.notif.body = if is_id {
            "Notifikasi Native Notch aktif dan berjalan lancar."
        } else {
            "Native Notch notifications are active and working."
        }
        .into();
        st.notif.time_label = clock;
        st.variant = NotchVariant::NotifCard;
    });
    std::thread::spawn(|| {
        std::thread::sleep(std::time::Duration::from_secs(4));
        if let Some(h) = HOST.get() {
            h.update_state(|st| {
                if st.variant == NotchVariant::NotifCard {
                    st.variant = if st.media.is_playing && !st.media.title.is_empty() {
                        NotchVariant::Media
                    } else {
                        NotchVariant::Idle
                    };
                }
            });
        }
    });
}

pub fn init_native_notch_on_startup(app: &AppHandle) {
    if !crate::native_flags::is_native_notch_enabled() {
        return;
    }
    if let Some(w) = app.get_webview_window("main") {
        let _ = w.hide();
    }
    let _ = native_notch_show(app.clone());
}

pub fn notify_media_changed() {
    let Some(h) = HOST.get() else {
        return;
    };
    if !h.is_running() {
        return;
    }
    h.update_state(populate_live_media);
}

pub fn notify_progress(position: f64, duration: f64) {
    let Some(h) = HOST.get() else {
        return;
    };
    if !h.is_visible() {
        return;
    }
    h.update_state(|st| {
        st.tabs.media.position_sec = position as f32;
        if duration > 0.0 {
            st.tabs.media.duration_sec = duration as f32;
        }
        st.tabs.media.active_lyric_index = compute_active_lyric_index(
            &st.tabs.media.lyrics_lines,
            st.tabs.media.position_sec,
            st.tabs.media.lyrics_offset_sec,
        );
    });
}

#[tauri::command]
pub fn native_notch_show(app: AppHandle) -> Result<bool, String> {
    if !crate::native_flags::is_native_notch_enabled() {
        return Ok(false);
    }
    let pos = current_position_store()
        .lock()
        .map(|g| *g)
        .unwrap_or(NotchPosition::Top);
    let placement = compute_placement_for_position(pos);
    let app_cb = app.clone();
    if host().is_running() {
        // Preserve live shelf files, settings, and tab state across hide/show toggles.
        host().update_state(|st| {
            populate_live_media(st);
            populate_live_telemetry(st);
        });
        host().show(placement, None, move |act| {
            handle_native_action(&app_cb, act);
        });
    } else {
        let mut state = default_live_notch_state();
        state.surface.position = pos;
        populate_live_media(&mut state);
        host().show(placement, Some(state), move |act| {
            handle_native_action(&app_cb, act);
        });
    }
    ensure_sync_loop();
    Ok(true)
}

#[tauri::command]
pub fn native_notch_hide() -> bool {
    if let Some(h) = HOST.get() {
        h.hide();
        return true;
    }
    false
}

#[tauri::command]
pub fn native_notch_toggle_expanded() -> bool {
    if !crate::native_flags::is_native_notch_enabled() {
        return false;
    }
    let Some(h) = HOST.get() else {
        return false;
    };
    h.update_state(|st| {
        st.variant = if st.variant == NotchVariant::Expanded {
            if st.media.is_playing && !st.media.title.is_empty() {
                NotchVariant::Media
            } else {
                NotchVariant::Idle
            }
        } else {
            populate_live_telemetry(st);
            NotchVariant::Expanded
        };
    });
    true
}

#[tauri::command]
pub fn native_notch_set_tab(tab: ExpandedTabId) -> bool {
    if !crate::native_flags::is_native_notch_enabled() {
        return false;
    }
    let Some(h) = HOST.get() else {
        return false;
    };
    let is_id = crate::settings_native_bridge::current_language() == gili_core::i18n::Language::Id;
    h.update_state(|st| {
        populate_live_telemetry(st);
        st.variant = NotchVariant::Expanded;
        st.frame.active_tab = tab;
        st.frame.title = tab.default_title(is_id).to_string();
        st.frame.hide_title_bar = matches!(tab, ExpandedTabId::PrayerReminder | ExpandedTabId::AiChat);
        st.frame.is_notifications_active = tab == ExpandedTabId::NotifCenter;
        st.frame.is_music_page = tab == ExpandedTabId::MediaExpanded;
        st.frame.is_settings_active = tab == ExpandedTabId::Settings;
        if let Some(idx) = st.frame.tabs.iter().position(|t| *t == tab) {
            st.frame.current_page_index = idx;
            st.frame.has_prev = idx > 0;
            st.frame.has_next = idx + 1 < st.frame.tabs.len();
        }
    });
    true
}

pub fn add_shelf_files(app: &AppHandle, paths: Vec<String>) {
    if paths.is_empty() {
        return;
    }
    let cards: Vec<ShelfFileCard> = paths.iter().map(|p| build_shelf_card(p)).collect();
    if let Ok(mut store) = shelf_cards_store().lock() {
        store.extend(cards.clone());
        if store.len() > 24 {
            let excess = store.len() - 24;
            store.drain(0..excess);
        }
    }
    if let Some(h) = HOST.get() {
        h.update_state(|st| {
            st.tabs.shelf.files.extend(cards);
            if st.tabs.shelf.files.len() > 24 {
                let excess = st.tabs.shelf.files.len() - 24;
                st.tabs.shelf.files.drain(0..excess);
            }
            st.idle.stashed_files = st.tabs.shelf.files.len() as u32;
        });
    }
    let _ = app.emit("native-notch:files-dropped", &paths);
    let _ = app.emit("gili:dropzone-add-files", paths);
}

pub fn remove_shelf_file_by_path(app: &AppHandle, path: &str) {
    let target_name = std::path::Path::new(path)
        .file_name()
        .map(|n| n.to_string_lossy().to_string())
        .unwrap_or_else(|| path.to_string());
    if let Ok(mut store) = shelf_cards_store().lock() {
        if let Some(pos) = store
            .iter()
            .position(|c| (!c.path.is_empty() && c.path.eq_ignore_ascii_case(path)) || c.name.eq_ignore_ascii_case(&target_name))
        {
            store.remove(pos);
        }
    }
    if let Some(h) = HOST.get() {
        h.update_state(|st| {
            if let Some(pos) = st.tabs.shelf.files.iter().position(|c| {
                (!c.path.is_empty() && c.path.eq_ignore_ascii_case(path))
                    || c.name.eq_ignore_ascii_case(&target_name)
            }) {
                st.tabs.shelf.files.remove(pos);
                st.idle.stashed_files = st.tabs.shelf.files.len() as u32;
            }
        });
    }
    let _ = app.emit("gili:dropzone-remove-file", path);
}

pub fn clear_shelf_files(app: &AppHandle) {
    if let Ok(mut store) = shelf_cards_store().lock() {
        store.clear();
    }
    if let Some(h) = HOST.get() {
        h.update_state(|st| {
            st.tabs.shelf.files.clear();
            st.idle.stashed_files = 0;
        });
    }
    let _ = app.emit("gili:dropzone-clear", ());
}

pub fn open_tab_by_id(app: &AppHandle, tab_id: &str) -> bool {
    if !crate::native_flags::is_native_notch_enabled() {
        return false;
    }
    if !is_native_visible() {
        let _ = native_notch_show(app.clone());
    }
    let tab = match tab_id.trim().to_ascii_lowercase().as_str() {
        "media_expanded" | "media" => ExpandedTabId::MediaExpanded,
        "quick_control" | "control" => ExpandedTabId::QuickControl,
        "ai_chat" | "ai" => ExpandedTabId::AiChat,
        "todo" => ExpandedTabId::Todo,
        "mini_note" | "note" => ExpandedTabId::MiniNote,
        "drop_shelf" | "shelf" => ExpandedTabId::DropShelf,
        "pomodoro" => ExpandedTabId::Pomodoro,
        "water_reminder" | "water" => ExpandedTabId::WaterReminder,
        "prayer_reminder" | "prayer" => ExpandedTabId::PrayerReminder,
        "sys_monitor" | "system" => ExpandedTabId::SysMonitor,
        "clipboard" => ExpandedTabId::Clipboard,
        "volume_mixer" | "mixer" => ExpandedTabId::VolumeMixer,
        "notif_center" | "notifications" => ExpandedTabId::NotifCenter,
        "settings" => ExpandedTabId::Settings,
        _ => ExpandedTabId::QuickControl,
    };
    native_notch_set_tab(tab)
}
