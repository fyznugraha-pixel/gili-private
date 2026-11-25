use gili_core::i18n::Language;
use gili_taskbar::flyouts::notifications_calendar::NotificationsCalendarState;
use gili_taskbar::flyouts::quick_settings::{QuickSettingsMedia, QuickSettingsState};
use gili_taskbar::flyouts::search::{SearchFlyoutState, SearchTab};
use gili_taskbar::flyouts::sound_mixer::{AudioEndpointEntry, SoundMixerState};
use gili_taskbar::flyouts::start_menu::{FlyoutAppEntry, StartMenuState};
use gili_taskbar::flyouts::theme::FlyoutThemeMode;
use gili_taskbar::flyouts::tray_flyout::{TrayAppItem, TrayFlyoutState};
use gili_taskbar::flyouts::{FlyoutAction, FlyoutViewState};
use gili_taskbar::host::{DockPlacement, FlyoutPlacement, NativeTaskbarAction, NativeTaskbarHost};
use gili_taskbar::icon_themes::decode_icon_base64;
use gili_taskbar::model::{
    AppIconKind, BatteryStatus, DecodedAppBitmap, NavbarAppItem, NavbarBackground, NavbarConfig,
    NavbarIconSpacing, NavbarIconTheme, NavbarModuleConfig, NavbarModuleView, NavbarPosition,
    NavbarShape, NavbarStyle, TaskbarState,
};
use std::collections::{HashMap, HashSet};
use std::sync::atomic::{AtomicBool, AtomicI32, Ordering};
use std::sync::{Mutex, OnceLock};
use tauri::AppHandle;
use windows::Win32::Foundation::POINT;
use windows::Win32::Graphics::Gdi::{
    GetMonitorInfoW, MonitorFromPoint, MONITORINFO, MONITOR_DEFAULTTONEAREST,
    MONITOR_DEFAULTTOPRIMARY,
};
use windows::Win32::System::Power::{GetSystemPowerStatus, SYSTEM_POWER_STATUS};
use windows::Win32::System::SystemInformation::GetLocalTime;
use windows::Win32::UI::HiDpi::{GetDpiForMonitor, MDT_EFFECTIVE_DPI};

static HOST: OnceLock<NativeTaskbarHost> = OnceLock::new();
static APP_HANDLE: OnceLock<AppHandle> = OnceLock::new();
static ACTION_HANDLER_SET: AtomicBool = AtomicBool::new(false);
static ACTIVE_FLYOUT_TARGET: OnceLock<Mutex<Option<String>>> = OnceLock::new();
static SYNC_LOOP_STARTED: AtomicBool = AtomicBool::new(false);
static LAST_CONFIG: OnceLock<Mutex<NavbarConfig>> = OnceLock::new();
static ICON_CACHE: OnceLock<Mutex<HashMap<u64, Option<DecodedAppBitmap>>>> = OnceLock::new();
static PINNED_LAUNCH_PATHS: OnceLock<Mutex<HashMap<String, String>>> = OnceLock::new();
static CALENDAR_MONTH_OFFSET: AtomicI32 = AtomicI32::new(0);

fn host() -> &'static NativeTaskbarHost {
    HOST.get_or_init(|| NativeTaskbarHost::new(TaskbarState::default()))
}

fn active_flyout_store() -> &'static Mutex<Option<String>> {
    ACTIVE_FLYOUT_TARGET.get_or_init(|| Mutex::new(None))
}

fn config_store() -> &'static Mutex<NavbarConfig> {
    LAST_CONFIG.get_or_init(|| Mutex::new(NavbarConfig::default()))
}

fn icon_cache() -> &'static Mutex<HashMap<u64, Option<DecodedAppBitmap>>> {
    ICON_CACHE.get_or_init(|| Mutex::new(HashMap::new()))
}

fn pinned_paths_store() -> &'static Mutex<HashMap<String, String>> {
    PINNED_LAUNCH_PATHS.get_or_init(|| Mutex::new(HashMap::new()))
}

fn ensure_action_handler(app: &AppHandle) {
    let _ = APP_HANDLE.set(app.clone());
    if !ACTION_HANDLER_SET.swap(true, Ordering::SeqCst) {
        let app_c = app.clone();
        host().set_action_handler(move |act| {
            handle_host_action(&app_c, act);
        });
    }
}

fn fnv1a_64(bytes: &[u8]) -> u64 {
    let mut h: u64 = 0xcbf29ce484222325;
    for &b in bytes {
        h ^= b as u64;
        h = h.wrapping_mul(0x100000001b3);
    }
    h ^ (bytes.len() as u64)
}

fn decode_icon_cached(raw: &str) -> Option<DecodedAppBitmap> {
    let key = fnv1a_64(raw.as_bytes());
    if let Ok(cache) = icon_cache().lock() {
        if let Some(hit) = cache.get(&key) {
            return hit.clone();
        }
    }
    let decoded = decode_icon_base64(raw);
    if let Ok(mut cache) = icon_cache().lock() {
        if cache.len() >= 160 {
            cache.clear();
        }
        cache.insert(key, decoded.clone());
    }
    decoded
}

fn infer_app_icon_kind(name: &str, path: &str) -> AppIconKind {
    let n = name.to_ascii_lowercase();
    let p = path.to_ascii_lowercase();
    if n.contains("brave") || p.contains("brave") {
        AppIconKind::Brave
    } else if n.contains("chrome")
        || n.contains("edge")
        || n.contains("firefox")
        || n.contains("opera")
        || n.contains("arc")
        || n.contains("browser")
        || p.contains("chrome.exe")
        || p.contains("msedge.exe")
        || p.contains("firefox.exe")
    {
        AppIconKind::Browser
    } else if n.contains("visual studio code")
        || n.contains("vscode")
        || n == "code"
        || p.ends_with("\\code.exe")
        || p.contains("cursor.exe")
        || p.contains("windsurf")
        || p.contains("antigravity")
    {
        AppIconKind::Code
    } else if n.contains("terminal")
        || n.contains("powershell")
        || n.contains("command prompt")
        || p.ends_with("\\wt.exe")
        || p.ends_with("\\cmd.exe")
        || p.ends_with("\\pwsh.exe")
        || p.contains("windowsterminal")
    {
        AppIconKind::Terminal
    } else if n.contains("spotify") || p.contains("spotify") {
        AppIconKind::Spotify
    } else if n.contains("discord") || p.contains("discord") {
        AppIconKind::Discord
    } else if n.contains("whatsapp") || p.contains("whatsapp") {
        AppIconKind::Whatsapp
    } else if n.contains("calc") || n.contains("kalkulator") || p.contains("calculator") {
        AppIconKind::Calculator
    } else if n.contains("setting") || n.contains("pengaturan") || p.contains("controlpanel") {
        AppIconKind::Settings
    } else if n.contains("file explorer")
        || n == "explorer"
        || n.contains("finder")
        || p.ends_with("\\explorer.exe")
    {
        AppIconKind::Folder
    } else {
        AppIconKind::Generic
    }
}

fn normalize_exe_stem(raw: &str) -> String {
    let trimmed = raw.trim().trim_matches('"');
    let file = trimmed
        .rsplit(['\\', '/'])
        .next()
        .unwrap_or(trimmed)
        .to_ascii_lowercase();
    file.strip_suffix(".exe").unwrap_or(&file).to_string()
}

pub fn is_native_dock_visible() -> bool {
    HOST.get().map(|h| h.is_dock_visible()).unwrap_or(false)
}

pub fn is_native_flyout_open() -> bool {
    crate::flyouts_native_bridge::is_native_flyout_open()
        || HOST.get().map(|h| h.is_flyout_open()).unwrap_or(false)
}

pub fn current_dock_position_and_style() -> (&'static str, &'static str) {
    let cfg = config_store().lock().map(|g| g.clone()).unwrap_or_default();
    let pos = match cfg.position {
        NavbarPosition::Top => "top",
        NavbarPosition::Left => "left",
        NavbarPosition::Right => "right",
        NavbarPosition::Bottom => "bottom",
    };
    let style = if cfg.style == NavbarStyle::Liquid {
        "liquid"
    } else {
        "solid"
    };
    (pos, style)
}

pub fn destroy_native() {
    if let Ok(mut g) = active_flyout_store().lock() {
        *g = None;
    }
    if let Some(h) = HOST.get() {
        h.destroy_all();
    }
}

pub fn current_module_view_is_full(module_id: &str) -> Option<bool> {
    let target = gili_taskbar::modules::canonical_module_id(module_id);
    let cfg = config_store().lock().ok()?;
    cfg.modules
        .iter()
        .find(|m| gili_taskbar::modules::canonical_module_id(&m.id) == target)
        .map(|m| m.view == NavbarModuleView::Full)
}

pub fn set_module_view_mode(module_id: &str, is_full: bool) {
    let target = gili_taskbar::modules::canonical_module_id(module_id);
    let next_view = if is_full {
        NavbarModuleView::Full
    } else {
        NavbarModuleView::Compact
    };
    if let Ok(mut cfg) = config_store().lock() {
        if let Some(m) = cfg
            .modules
            .iter_mut()
            .find(|m| gili_taskbar::modules::canonical_module_id(&m.id) == target)
        {
            m.view = next_view;
        }
    }
    if is_native_dock_visible() {
        host().update_dock_state(|st| {
            if let Some(m) = st
                .config
                .modules
                .iter_mut()
                .find(|m| gili_taskbar::modules::canonical_module_id(&m.id) == target)
            {
                m.view = next_view;
            }
        });
    }
}

pub fn on_display_topology_changed() {
    crate::flyouts_native_bridge::close_native_flyout();
    crate::flyouts_native_bridge::clear_last_anchor();
    if !is_native_dock_visible() {
        return;
    }
    let cfg = config_store().lock().map(|g| g.clone()).unwrap_or_default();
    let placement = compute_dock_placement(&cfg);
    host().resize_dock(placement);
}

fn monitor_rect_and_scale(pt: Option<POINT>) -> (i32, i32, i32, i32, f32) {
    unsafe {
        let mon = match pt {
            Some(p) => MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST),
            None => MonitorFromPoint(POINT { x: 0, y: 0 }, MONITOR_DEFAULTTOPRIMARY),
        };
        let mut mi = MONITORINFO {
            cbSize: std::mem::size_of::<MONITORINFO>() as u32,
            ..Default::default()
        };
        if GetMonitorInfoW(mon, &mut mi).as_bool() {
            let mut dpi_x: u32 = 96;
            let mut dpi_y: u32 = 96;
            let scale = if GetDpiForMonitor(mon, MDT_EFFECTIVE_DPI, &mut dpi_x, &mut dpi_y).is_ok()
                && dpi_x >= 96
            {
                (dpi_x as f32 / 96.0).max(1.0)
            } else {
                1.0
            };
            let r = mi.rcMonitor;
            return (r.left, r.top, r.right - r.left, r.bottom - r.top, scale);
        }
    }
    (0, 0, 1920, 1080, 1.0)
}

fn compute_dock_placement(cfg: &NavbarConfig) -> DockPlacement {
    let (mx, my, mw, mh, scale) = monitor_rect_and_scale(None);
    let thickness_dip = (cfg.taskbar_height.round() as i32 + 48).clamp(88, 136);
    let thickness = (thickness_dip as f32 * scale).round() as i32;
    match cfg.position {
        NavbarPosition::Top => DockPlacement {
            x: mx,
            y: my,
            width: mw,
            height: thickness,
        },
        NavbarPosition::Left => DockPlacement {
            x: mx,
            y: my,
            width: thickness,
            height: mh,
        },
        NavbarPosition::Right => DockPlacement {
            x: mx + mw - thickness,
            y: my,
            width: thickness,
            height: mh,
        },
        NavbarPosition::Bottom => DockPlacement {
            x: mx,
            y: my + mh - thickness,
            width: mw,
            height: thickness,
        },
    }
}

fn read_local_clock_strings(clock_24h: bool) -> (String, String) {
    let st = unsafe { GetLocalTime() };
    let time = if clock_24h {
        format!("{:02}:{:02}", st.wHour, st.wMinute)
    } else {
        let h12 = match st.wHour % 12 {
            0 => 12,
            h => h,
        };
        let suf = if st.wHour >= 12 { "PM" } else { "AM" };
        format!("{h12}:{:02} {suf}", st.wMinute)
    };
    let date = format!("{:02}/{:02}/{}", st.wDay, st.wMonth, st.wYear);
    (time, date)
}

fn read_battery_snapshot() -> Option<BatteryStatus> {
    let mut sps = SYSTEM_POWER_STATUS::default();
    if unsafe { GetSystemPowerStatus(&mut sps).is_ok() } && sps.BatteryLifePercent <= 100 {
        return Some(BatteryStatus {
            percent: sps.BatteryLifePercent,
            is_charging: sps.ACLineStatus == 1,
        });
    }
    None
}

fn days_in_month(year: i32, month: u32) -> u8 {
    match month {
        1 | 3 | 5 | 7 | 8 | 10 | 12 => 31,
        4 | 6 | 9 | 11 => 30,
        2 => {
            let leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
            if leap { 29 } else { 28 }
        }
        _ => 30,
    }
}

fn weekday_sun0(year: i32, month: u32, day: u32) -> usize {
    // Sakamoto's algorithm (0 = Sunday .. 6 = Saturday)
    const T: [i32; 12] = [0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4];
    let y = if month < 3 { year - 1 } else { year };
    ((y + y / 4 - y / 100 + y / 400 + T[(month - 1) as usize] + day as i32) % 7) as usize
}

fn build_live_calendar_parts(offset_months: i32) -> (String, String, Vec<(u8, bool, bool)>) {
    const MONTHS: [&str; 12] = [
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December",
    ];
    const DAYS: [&str; 7] = [
        "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday",
    ];
    let st = unsafe { GetLocalTime() };
    let today_y = st.wYear as i32;
    let today_m = (st.wMonth as u32).clamp(1, 12);
    let today_d = st.wDay as u8;
    let today_wd = (st.wDayOfWeek as usize).min(6);
    let today_header = format!("{}, {} {}", DAYS[today_wd], MONTHS[(today_m - 1) as usize], today_d);

    let total_m = today_y * 12 + (today_m as i32 - 1) + offset_months;
    let view_y = total_m.div_euclid(12);
    let view_m = (total_m.rem_euclid(12) + 1) as u32;
    let month_label = format!("{} {}", MONTHS[(view_m - 1) as usize], view_y);

    let first_wd = weekday_sun0(view_y, view_m, 1);
    let dim = days_in_month(view_y, view_m);
    let prev_total = total_m - 1;
    let prev_dim = days_in_month(prev_total.div_euclid(12), (prev_total.rem_euclid(12) + 1) as u32);

    let mut cells = Vec::with_capacity(42);
    for i in 0..first_wd {
        let day = prev_dim.saturating_sub((first_wd - 1 - i) as u8);
        cells.push((day, false, false));
    }
    for d in 1..=dim {
        let is_today = view_y == today_y && view_m == today_m && d == today_d;
        cells.push((d, true, is_today));
    }
    let target_len = if cells.len() <= 35 { 35 } else { 42 };
    let mut next_d = 1u8;
    while cells.len() < target_len {
        cells.push((next_d, false, false));
        next_d += 1;
    }
    (today_header, month_label, cells)
}

pub fn set_language(lang: Language) {
    if is_native_dock_visible() {
        host().update_dock_state(|st| {
            st.language = lang;
        });
    }
}

pub fn hydrate_startup_config(val: &serde_json::Value) {
    let mut next = config_store().lock().map(|g| g.clone()).unwrap_or_default();
    parse_config_json_into(val, &mut next);
    if let Ok(mut g) = config_store().lock() {
        *g = next;
    }
}

fn sync_live_dock_snapshot() {
    let cfg = config_store().lock().map(|g| g.clone()).unwrap_or_default();
    let lang = crate::settings_native_bridge::current_language();
    let (time_text, date_text) = read_local_clock_strings(cfg.clock_24h);
    let battery = read_battery_snapshot();
    let media = crate::media_lyrics_store::get_current_media();
    let (cpu_pct, ram_pct, _, _, _) = crate::system_monitor::sample_quick_cpu_mem();
    let todos = crate::flyouts_native_bridge::snapshot_shared_todos();
    let (pomo_run, pomo_break, pomo_rem, pomo_tot) =
        crate::flyouts_native_bridge::snapshot_shared_pomodoro();
    let (_, _, water_ml, water_target) =
        crate::flyouts_native_bridge::snapshot_shared_hydration();
    let prayer = crate::flyouts_native_bridge::compute_shared_prayer_times();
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

    let show_pinned = cfg
        .modules
        .iter()
        .find(|m| m.id == "pinnedApps")
        .map(|m| m.enabled)
        .unwrap_or(true);
    let show_running = cfg
        .modules
        .iter()
        .find(|m| m.id == "runningApps")
        .map(|m| m.enabled)
        .unwrap_or(true);

    let pinned = if show_pinned {
        crate::windows_pinned_apps::get_taskbar_pinned_apps()
    } else {
        Vec::new()
    };
    let running = if show_pinned || show_running {
        crate::navbar_window::enumerate_running_windows(true, None)
    } else {
        Vec::new()
    };

    let mut apps = Vec::new();
    let mut matched_hwnds: HashSet<isize> = HashSet::new();
    let mut launch_map: HashMap<String, String> = HashMap::new();

    for p in pinned.into_iter().take(18) {
        let launch_path = if !p.target_path.is_empty() {
            p.target_path.clone()
        } else {
            p.lnk_path.clone()
        };
        if !launch_path.is_empty() {
            launch_map.insert(p.id.clone(), launch_path.clone());
        }
        let p_stem = normalize_exe_stem(&launch_path);
        let p_name_low = p.name.trim().to_ascii_lowercase();

        let mut best_match: Option<&crate::navbar_window::RunningAppInfo> = None;
        for r in &running {
            let r_stem = normalize_exe_stem(&r.process_name);
            let r_exe = normalize_exe_stem(&r.exe_path);
            let exact_match = (!p_stem.is_empty() && (r_stem == p_stem || r_exe == p_stem))
                || (!r_stem.is_empty() && p_name_low == r_stem);
            if exact_match {
                matched_hwnds.insert(r.hwnd);
                if best_match.is_none() || r.is_active {
                    best_match = Some(r);
                }
            }
        }

        let (is_running, is_active, hwnd, run_icon) = if let Some(rw) = best_match {
            (true, rw.is_active, Some(rw.hwnd as u64), rw.icon_base64.as_deref())
        } else {
            (false, false, None, None)
        };

        let bitmap = p
            .icon_base64
            .as_deref()
            .and_then(decode_icon_cached)
            .or_else(|| run_icon.and_then(decode_icon_cached));
        let icon_kind = infer_app_icon_kind(&p.name, &launch_path);

        apps.push(NavbarAppItem {
            id: p.id,
            name: p.name,
            icon_kind,
            bitmap,
            is_running,
            is_active,
            hwnd,
        });
    }

    if show_running {
        let mut unpinned_by_stem: HashMap<String, usize> = HashMap::new();
        for rw in running {
            if matched_hwnds.contains(&rw.hwnd) {
                continue;
            }
            let stem = normalize_exe_stem(&rw.process_name);
            let key = if !stem.is_empty() {
                stem.clone()
            } else {
                format!("hwnd:{}", rw.hwnd)
            };
            if let Some(&existing_idx) = unpinned_by_stem.get(&key) {
                if rw.is_active {
                    if let Some(existing) = apps.get_mut(existing_idx) {
                        existing.is_active = true;
                        existing.hwnd = Some(rw.hwnd as u64);
                    }
                }
                continue;
            }
            if apps.len() >= 22 {
                break;
            }
            let display_name = if !rw.title.trim().is_empty() {
                rw.title.clone()
            } else if !stem.is_empty() {
                stem
            } else {
                "App".to_string()
            };
            let bitmap = rw.icon_base64.as_deref().and_then(decode_icon_cached);
            let icon_kind = infer_app_icon_kind(&display_name, &rw.exe_path);
            unpinned_by_stem.insert(key, apps.len());
            apps.push(NavbarAppItem {
                id: format!("run:{}", rw.hwnd),
                name: display_name,
                icon_kind,
                bitmap,
                is_running: true,
                is_active: rw.is_active,
                hwnd: Some(rw.hwnd as u64),
            });
        }
    }

    if let Ok(mut map) = pinned_paths_store().lock() {
        *map = launch_map;
    }

    let pending_todos: Vec<_> = todos.iter().filter(|(_, _, done)| !done).collect();
    let top_todo = pending_todos
        .first()
        .map(|(_, text, _)| text.clone())
        .unwrap_or_default();
    let pending_count = pending_todos.len();

    let st_local = unsafe { GetLocalTime() };
    let mins_today = st_local.wHour as u32 * 60 + st_local.wMinute as u32;
    let day_progress_pct = ((mins_today * 100) / 1440).min(100) as u8;
    let unread_notifs = crate::flyouts_native_bridge::unread_notification_count();

    let next_prayer_info = prayer.map(|(_city, times)| {
        const NAMES: [&str; 5] = ["Fajr", "Dhuhr", "Asr", "Maghrib", "Isha"];
        let parse_mins = |t: &str| -> u32 {
            let mut sp = t.split(':');
            let h = sp.next().and_then(|v| v.parse::<u32>().ok()).unwrap_or(0);
            let m = sp.next().and_then(|v| v.parse::<u32>().ok()).unwrap_or(0);
            h * 60 + m
        };
        let mut chosen = (NAMES[0], times[0].clone(), 24 * 60 - mins_today + parse_mins(&times[0]));
        for (idx, t) in times.iter().enumerate() {
            let pm = parse_mins(t);
            if pm > mins_today {
                chosen = (NAMES[idx], t.clone(), pm - mins_today);
                break;
            }
        }
        let dh = chosen.2 / 60;
        let dm = chosen.2 % 60;
        let diff = if dh > 0 {
            format!("in {dh}h {dm}m")
        } else {
            format!("in {dm}m")
        };
        (chosen.0.to_string(), chosen.1, diff)
    });

    host().update_dock_state(|st| {
        // Never clobber st.config here; apply_config_json owns config mutations.
        st.language = lang;
        st.system.time_text = time_text;
        st.system.date_text = date_text;
        st.system.battery = battery;
        st.system.battery_loaded = true;
        st.system.unread_notifications = unread_notifs;
        st.apps = apps;
        st.modules_data.media.title = media.title;
        st.modules_data.media.artist = media.artist;
        st.modules_data.media.is_playing = media.is_playing;
        st.modules_data.media.position_sec = media.position as f32;
        st.modules_data.media.duration_sec = media.duration as f32;
        st.modules_data.system_monitor.cpu_pct = Some(cpu_pct.round().clamp(0.0, 100.0) as u8);
        st.modules_data.system_monitor.ram_pct = Some(ram_pct.round().clamp(0.0, 100.0) as u8);
        st.modules_data.system_monitor.cpu_history.rotate_left(1);
        st.modules_data.system_monitor.cpu_history[5] = cpu_pct.clamp(0.0, 100.0);
        if let Some((city, temp_c, code)) = widget_weather {
            st.modules_data.weather.city = city;
            st.modules_data.weather.temp_c = temp_c.round() as i32;
            st.modules_data.weather.condition = match code {
                0 => "Clear".into(),
                1..=3 => "Partly Cloudy".into(),
                45 | 48 => "Fog".into(),
                51..=67 | 80..=82 => "Rain".into(),
                71..=77 => "Snow".into(),
                95..=99 => "Thunderstorm".into(),
                _ => "Cloudy".into(),
            };
            st.modules_data.weather.is_rain = code >= 51;
        }
        if let Some((pname, ptime, pdiff)) = next_prayer_info {
            st.modules_data.prayer.next_name = pname;
            st.modules_data.prayer.next_time = ptime;
            st.modules_data.prayer.diff_text = pdiff;
        }
        st.modules_data.todo.top_task = top_todo;
        st.modules_data.todo.pending_count = pending_count;
        st.modules_data.pomodoro.remaining_sec = pomo_rem;
        st.modules_data.pomodoro.total_sec = pomo_tot;
        st.modules_data.pomodoro.is_focus = !pomo_break;
        st.modules_data.pomodoro.is_running = pomo_run;
        st.modules_data.water.total_ml = water_ml;
        st.modules_data.water.target_ml = water_target;
        st.modules_data.extra.battery_pct = battery.map(|b| b.percent);
        st.modules_data.extra.battery_charging = battery.map(|b| b.is_charging).unwrap_or(false);
        st.modules_data.extra.day_progress_pct = day_progress_pct;
    });
}

fn ensure_sync_loop() {
    if SYNC_LOOP_STARTED.swap(true, Ordering::SeqCst) {
        return;
    }
    std::thread::Builder::new()
        .name("gili-native-taskbar-sync".into())
        .spawn(|| loop {
            std::thread::sleep(std::time::Duration::from_secs(2));
            if is_native_dock_visible() {
                sync_live_dock_snapshot();
            }
        })
        .ok();
}

fn snapshot_live_tray_items() -> Vec<TrayAppItem> {
    crate::windows_tray_overflow::snapshot_live_tray_uia_items()
        .into_iter()
        .take(24)
        .enumerate()
        .map(|(idx, a)| TrayAppItem {
            pid: idx as u32 + 1,
            name: a.name.clone(),
            process_name: a.name,
            exe_path: None,
            hwnd: None,
            is_system_tray: true,
            is_background_tray: false,
            can_close: false,
            icon_bitmap: None,
        })
        .collect()
}

fn build_live_flyout_view(target: &str) -> FlyoutViewState {
    match target.to_lowercase().as_str() {
        "start" => {
            let mut s = StartMenuState::parity_fixture();
            s.username = std::env::var("USERNAME").unwrap_or_else(|_| "User".into());
            let pinned = crate::windows_pinned_apps::get_taskbar_pinned_apps();
            if !pinned.is_empty() {
                s.pinned_apps = pinned
                    .into_iter()
                    .take(18)
                    .map(|p| FlyoutAppEntry {
                        id: p.id,
                        name: p.name,
                        target_path: if p.target_path.is_empty() {
                            p.lnk_path
                        } else {
                            p.target_path
                        },
                        icon_bitmap: p.icon_base64.as_deref().and_then(decode_icon_cached),
                    })
                    .collect();
            }
            FlyoutViewState::Start(s)
        }
        "search" | "search_apps" => {
            let mut s = SearchFlyoutState::parity_fixture();
            if target.eq_ignore_ascii_case("search_apps") {
                s.active_tab = SearchTab::Apps;
            }
            let pinned = crate::windows_pinned_apps::get_taskbar_pinned_apps();
            if !pinned.is_empty() {
                s.top_apps = pinned
                    .into_iter()
                    .take(12)
                    .map(|p| FlyoutAppEntry {
                        id: p.id,
                        name: p.name,
                        target_path: if p.target_path.is_empty() {
                            p.lnk_path
                        } else {
                            p.target_path
                        },
                        icon_bitmap: p.icon_base64.as_deref().and_then(decode_icon_cached),
                    })
                    .collect();
            }
            FlyoutViewState::Search(s)
        }
        "quicksettings" => {
            let mut q = QuickSettingsState::parity_fixture();
            if let Some(b) = read_battery_snapshot() {
                q.battery_pct = b.percent;
                q.battery_charging = b.is_charging;
            }
            let m = crate::media_lyrics_store::get_current_media();
            if !m.title.trim().is_empty() {
                let progress = if m.duration > 0.0 {
                    (m.position / m.duration).clamp(0.0, 1.0) as f32
                } else {
                    0.0
                };
                q.media = Some(QuickSettingsMedia {
                    app: m.app_id.unwrap_or_else(|| "Media".into()),
                    title: m.title,
                    artist: m.artist,
                    is_playing: m.is_playing,
                    progress_01: progress,
                });
            }
            FlyoutViewState::QuickSettings(q)
        }
        "volume" => {
            let mut m = SoundMixerState::parity_fixture();
            let eps = crate::audio_endpoints::list_audio_endpoints();
            if !eps.is_empty() {
                m.endpoints = eps
                    .into_iter()
                    .map(|e| AudioEndpointEntry {
                        id: e.id,
                        name: e.name,
                        desc: e.desc,
                        is_default: e.is_default,
                        device_type: e.device_type,
                    })
                    .collect();
            }
            FlyoutViewState::SoundMixer(m)
        }
        "notificationscalendar" => {
            CALENDAR_MONTH_OFFSET.store(0, Ordering::Release);
            let mut nc = NotificationsCalendarState::parity_fixture();
            let (today_header, month_label, cells) = build_live_calendar_parts(0);
            nc.today_header = today_header;
            nc.month_label = month_label;
            nc.calendar_cells = cells;
            nc.dnd_active = crate::windows_dnd::get_windows_dnd();
            FlyoutViewState::NotificationsCalendar(nc)
        }
        _ => {
            let mut t = TrayFlyoutState::parity_fixture();
            let live = snapshot_live_tray_items();
            if !live.is_empty() {
                t.apps = live;
            }
            FlyoutViewState::Tray(t)
        }
    }
}

pub fn toggle_native_flyout_for_app(
    app: &AppHandle,
    target: &str,
    anchor: Option<(i32, i32, i32, i32)>,
) {
    ensure_action_handler(app);
    toggle_native_flyout(target, anchor);
}

pub fn open_native_flyout_for_app(
    app: &AppHandle,
    target: &str,
    anchor: Option<(i32, i32, i32, i32)>,
) {
    ensure_action_handler(app);
    open_native_flyout(target, anchor);
}

pub fn toggle_native_flyout(target: &str, anchor: Option<(i32, i32, i32, i32)>) {
    if let Some(app) = APP_HANDLE.get() {
        ensure_action_handler(app);
    }
    if is_native_flyout_open() {
        let same = active_flyout_store()
            .lock()
            .ok()
            .and_then(|g| g.clone())
            .map(|cur| cur.eq_ignore_ascii_case(target))
            .unwrap_or(false);
        if same {
            close_native_flyout();
            return;
        }
    }
    open_native_flyout(target, anchor);
}

pub fn open_native_flyout(target: &str, anchor: Option<(i32, i32, i32, i32)>) {
    if let Some(app) = APP_HANDLE.get() {
        ensure_action_handler(app);
    }
    let (fw, fh) = crate::taskbar_flyout::get_flyout_dimensions_for_target(target);
    let anchor_pt = anchor.map(|(ax, ay, aw, ah)| POINT {
        x: ax + aw / 2,
        y: ay + ah / 2,
    });
    let (mx, my, mw, mh, scale) = monitor_rect_and_scale(anchor_pt);
    let pad = (12.0 * scale).round() as i32;
    let dock_gap = (76.0 * scale).round() as i32;
    let w = ((fw * scale as f64).round() as i32).min((mw - pad * 2).max(200));
    let h = ((fh * scale as f64).round() as i32).min((mh - pad * 2).max(160));

    let min_x = mx + pad;
    let max_x = (mx + mw - w - pad).max(min_x);
    let min_y = my + pad;
    let max_y = (my + mh - h - pad).max(min_y);
    let (x, y) = if let Some((ax, ay, aw, _ah)) = anchor {
        let px = (ax + aw / 2 - w / 2).clamp(min_x, max_x);
        let py = (ay - h - pad).clamp(min_y, max_y);
        (px, py)
    } else {
        (
            (mx + (mw - w) / 2).clamp(min_x, max_x),
            (my + mh - h - dock_gap).clamp(min_y, max_y),
        )
    };

    let cfg = config_store().lock().map(|g| g.clone()).unwrap_or_default();
    let theme = if cfg.style == NavbarStyle::Liquid {
        FlyoutThemeMode::Liquid
    } else {
        FlyoutThemeMode::Solid
    };
    let view = build_live_flyout_view(target);

    if let Ok(mut g) = active_flyout_store().lock() {
        *g = Some(target.to_string());
    }
    host().open_flyout(
        FlyoutPlacement {
            x,
            y,
            width: w,
            height: h,
        },
        view,
        theme,
        false,
    );
}

pub fn close_native_flyout() {
    if let Ok(mut g) = active_flyout_store().lock() {
        *g = None;
    }
    host().close_flyout();
}

fn spawn_smtc_action(action: &'static str) {
    tauri::async_runtime::spawn(async move {
        let _ = crate::smtc_action(action.to_string()).await;
    });
}

fn handle_host_action(app: &AppHandle, action: NativeTaskbarAction) {
    match action {
        NativeTaskbarAction::ToggleFlyout {
            target,
            anchor_x,
            anchor_y,
            anchor_w,
            anchor_h,
        } => {
            let (pos, style) = current_dock_position_and_style();
            crate::flyouts_native_bridge::toggle_native_flyout_for_app(
                app,
                &target,
                Some((anchor_x, anchor_y, anchor_w, anchor_h)),
                Some(pos),
                Some(style),
            );
        }
        NativeTaskbarAction::ActivateApp { app_id, hwnd } => {
            if let Some(h) = hwnd {
                let app_c = app.clone();
                tauri::async_runtime::spawn(async move {
                    let _ = crate::navbar_window::activate_or_toggle_window(app_c, h, None).await;
                });
            } else if let Some(path) = pinned_paths_store()
                .lock()
                .ok()
                .and_then(|m| m.get(&app_id).cloned())
            {
                let app_c = app.clone();
                tauri::async_runtime::spawn(async move {
                    let _ = crate::navbar_window::launch_target(app_c, path, None).await;
                });
            }
        }
        NativeTaskbarAction::ModuleClick {
            module_id,
            anchor_x,
            anchor_y,
            anchor_w,
            anchor_h,
        } => {
            let (pos, style) = current_dock_position_and_style();
            crate::flyouts_native_bridge::toggle_native_flyout_for_app(
                app,
                &module_id,
                Some((anchor_x, anchor_y, anchor_w, anchor_h)),
                Some(pos),
                Some(style),
            );
        }
        NativeTaskbarAction::ModuleSubAction { module_id, action } => {
            let canon = gili_flyouts::ModulePopoverId::from_id(&module_id)
                .map(|m| m.canonical_id())
                .unwrap_or(module_id.as_str());
            match (canon, action.as_str()) {
                ("pomodoro", "toggle") => {
                    crate::flyouts_native_bridge::toggle_pomodoro_from_dock();
                }
                ("mode_fokus", "toggle") => {
                    let cur = crate::windows_dnd::get_windows_dnd();
                    let _ = crate::windows_dnd::set_windows_dnd(!cur);
                }
                ("to_do_fokus", "toggle_top") => {
                    crate::flyouts_native_bridge::toggle_top_todo_from_dock();
                }
                (_, "prev" | "previous") => spawn_smtc_action("prev"),
                (_, "toggle" | "play_pause") => spawn_smtc_action("play_pause"),
                (_, "next") => spawn_smtc_action("next"),
                _ => {}
            }
        }
        NativeTaskbarAction::FlyoutTriggered(act) => match act {
            FlyoutAction::SwitchTarget(next) => open_native_flyout_for_app(app, &next, None),
            FlyoutAction::LaunchApp(path) | FlyoutAction::OpenRecentFile(path) => {
                close_native_flyout();
                let app_c = app.clone();
                tauri::async_runtime::spawn(async move {
                    let _ = crate::navbar_window::launch_target(app_c, path, None).await;
                });
            }
            FlyoutAction::SystemTarget(uri) => {
                close_native_flyout();
                let app_c = app.clone();
                tauri::async_runtime::spawn(async move {
                    let _ = crate::navbar_window::launch_target(app_c, uri, None).await;
                });
            }
            FlyoutAction::TogglePowerMenu => {
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::Start(s) = view {
                        s.show_power_menu = !s.show_power_menu;
                    }
                });
            }
            FlyoutAction::PowerAction(act_id) => {
                close_native_flyout();
                crate::system_power_action(&act_id);
            }
            FlyoutAction::ClearSearch => {
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::Search(s) = view {
                        s.query.clear();
                    }
                });
            }
            FlyoutAction::SelectSearchTab(lbl) => {
                let low = lbl.to_ascii_lowercase();
                let next_tab = if low.contains("app") || low.contains("aplikasi") {
                    SearchTab::Apps
                } else if low.contains("doc") || low.contains("dokumen") {
                    SearchTab::Docs
                } else if low.contains("set") || low.contains("pengaturan") {
                    SearchTab::Settings
                } else if low.contains("web") {
                    SearchTab::Web
                } else {
                    SearchTab::All
                };
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::Search(s) = view {
                        s.active_tab = next_tab;
                    }
                });
            }
            FlyoutAction::SetSearchQuery(q) => {
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::Search(s) = view {
                        s.query = q;
                    }
                });
            }
            FlyoutAction::MediaPrev => spawn_smtc_action("prev"),
            FlyoutAction::MediaToggle => {
                spawn_smtc_action("play_pause");
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::QuickSettings(q) = view {
                        if let Some(ref mut m) = q.media {
                            m.is_playing = !m.is_playing;
                        }
                    }
                });
            }
            FlyoutAction::MediaNext => spawn_smtc_action("next"),
            FlyoutAction::ToggleWifi => {
                let mut next = false;
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::QuickSettings(q) = view {
                        q.wifi_enabled = !q.wifi_enabled;
                        next = q.wifi_enabled;
                    }
                });
                tauri::async_runtime::spawn(async move {
                    if let Ok(actual) = crate::connectivity::toggle_wifi(next).await {
                        host().update_flyout_view(|view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.wifi_enabled = actual;
                            }
                        });
                    }
                });
            }
            FlyoutAction::ToggleBluetooth => {
                let mut next = false;
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::QuickSettings(q) = view {
                        q.bluetooth_enabled = !q.bluetooth_enabled;
                        next = q.bluetooth_enabled;
                    }
                });
                tauri::async_runtime::spawn(async move {
                    if let Ok(actual) = crate::connectivity::toggle_bluetooth(next).await {
                        host().update_flyout_view(|view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.bluetooth_enabled = actual;
                            }
                        });
                    }
                });
            }
            FlyoutAction::ToggleAirplane => {
                let mut next = false;
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::QuickSettings(q) = view {
                        q.airplane_mode = !q.airplane_mode;
                        next = q.airplane_mode;
                    }
                });
                tauri::async_runtime::spawn(async move {
                    if let Ok(actual) = crate::system_quick_state::toggle_airplane_mode(Some(next)).await {
                        host().update_flyout_view(|view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.airplane_mode = actual;
                            }
                        });
                    }
                });
            }
            FlyoutAction::ToggleBatterySaver => {
                close_native_flyout();
                crate::system_power_action("batterysaver");
            }
            FlyoutAction::ToggleNightLight => {
                let mut next = false;
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::QuickSettings(q) = view {
                        q.night_light = !q.night_light;
                        next = q.night_light;
                    }
                });
                tauri::async_runtime::spawn(async move {
                    if let Ok(actual) = crate::system_quick_state::toggle_night_light(Some(next)).await {
                        host().update_flyout_view(|view| {
                            if let FlyoutViewState::QuickSettings(q) = view {
                                q.night_light = actual;
                            }
                        });
                    }
                });
            }
            FlyoutAction::OpenSubmenu(sub) => {
                close_native_flyout();
                crate::system_power_action(&sub);
            }
            FlyoutAction::BrightnessSlider => {
                let mut next_pct = 50u8;
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::QuickSettings(q) = view {
                        next_pct = if q.brightness_pct >= 95 { 20 } else { (q.brightness_pct + 15).min(100) };
                        q.brightness_pct = next_pct;
                    }
                });
                crate::set_brightness(next_pct);
            }
            FlyoutAction::VolumeSlider => {
                let mut next_pct = 50u8;
                host().update_flyout_view(|view| match view {
                    FlyoutViewState::QuickSettings(q) => {
                        next_pct = if q.volume_pct >= 95 { 10 } else { (q.volume_pct + 15).min(100) };
                        q.volume_pct = next_pct;
                        q.volume_muted = false;
                    }
                    FlyoutViewState::SoundMixer(m) => {
                        next_pct = if m.master_volume_pct >= 95 { 10 } else { (m.master_volume_pct + 15).min(100) };
                        m.master_volume_pct = next_pct;
                        m.master_muted = false;
                    }
                    _ => {}
                });
                crate::set_master_volume(next_pct as f32 / 100.0);
            }
            FlyoutAction::SelectAudioEndpoint(id) => {
                let id_clone = id.clone();
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::SoundMixer(m) = view {
                        for ep in &mut m.endpoints {
                            ep.is_default = ep.id == id_clone;
                        }
                    }
                });
                std::thread::spawn(move || {
                    let _ = crate::audio_endpoints::set_default_endpoint(&id);
                });
            }
            FlyoutAction::OpenSoundSettings => {
                close_native_flyout();
                crate::audio_endpoints::open_sound_settings_page(None);
            }
            FlyoutAction::AppVolumeSlider(pid) => {
                let mut next_pct = 50u8;
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::SoundMixer(m) = view {
                        if let Some(s) = m.sessions.iter_mut().find(|s| s.pid == pid) {
                            next_pct = if s.volume_pct >= 95 { 10 } else { (s.volume_pct + 15).min(100) };
                            s.volume_pct = next_pct;
                            s.muted = false;
                        }
                    }
                });
                crate::set_app_volume(pid, next_pct as f32 / 100.0, None);
            }
            FlyoutAction::ClearAllNotifications => {
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::NotificationsCalendar(nc) = view {
                        nc.notifications.clear();
                    }
                });
            }
            FlyoutAction::DismissNotification(id) => {
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::NotificationsCalendar(nc) = view {
                        nc.notifications.retain(|n| n.id != id);
                    }
                });
            }
            FlyoutAction::ToggleDnd => {
                let next = !crate::windows_dnd::get_windows_dnd();
                let _ = crate::windows_dnd::set_windows_dnd(next);
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::NotificationsCalendar(nc) = view {
                        nc.dnd_active = next;
                    }
                });
            }
            FlyoutAction::ToggleCalendarCollapse => {
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::NotificationsCalendar(nc) = view {
                        nc.calendar_collapsed = !nc.calendar_collapsed;
                    }
                });
            }
            FlyoutAction::PrevMonth => {
                let next_off = CALENDAR_MONTH_OFFSET.fetch_sub(1, Ordering::AcqRel) - 1;
                let (_, month_label, cells) = build_live_calendar_parts(next_off);
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::NotificationsCalendar(nc) = view {
                        nc.month_label = month_label;
                        nc.calendar_cells = cells;
                    }
                });
            }
            FlyoutAction::NextMonth => {
                let next_off = CALENDAR_MONTH_OFFSET.fetch_add(1, Ordering::AcqRel) + 1;
                let (_, month_label, cells) = build_live_calendar_parts(next_off);
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::NotificationsCalendar(nc) = view {
                        nc.month_label = month_label;
                        nc.calendar_cells = cells;
                    }
                });
            }
            FlyoutAction::AdjustFocusMinutes(delta) => {
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::NotificationsCalendar(nc) = view {
                        let next = (nc.focus_minutes as i32 + delta).clamp(15, 240) as u32;
                        nc.focus_minutes = next;
                    }
                });
            }
            FlyoutAction::ToggleFocusSession => {
                host().update_flyout_view(|view| {
                    if let FlyoutViewState::NotificationsCalendar(nc) = view {
                        nc.focus_running = !nc.focus_running;
                    }
                });
            }
            FlyoutAction::RefreshTray => {
                let live = snapshot_live_tray_items();
                if !live.is_empty() {
                    host().update_flyout_view(|view| {
                        if let FlyoutViewState::Tray(t) = view {
                            t.apps = live;
                        }
                    });
                }
            }
            FlyoutAction::OpenNativeTrayOverflow | FlyoutAction::TrayItemClick(_) => {
                close_native_flyout();
                let app_c = app.clone();
                std::thread::spawn(move || {
                    crate::windows_tray_overflow::open_windows_tray_overflow_from_flyout(app_c);
                });
            }
        },
        NativeTaskbarAction::ContextMenu {
            app_id,
            hwnd,
            screen_x,
            screen_y,
        } => {
            let app_c = app.clone();
            std::thread::spawn(move || {
                show_dock_context_menu(&app_c, app_id, hwnd, screen_x, screen_y);
            });
        }
        NativeTaskbarAction::FlyoutClosed => {
            if let Ok(mut g) = active_flyout_store().lock() {
                *g = None;
            }
        }
    }
}

fn show_dock_context_menu(
    app: &AppHandle,
    app_id: Option<String>,
    app_hwnd: Option<isize>,
    screen_x: i32,
    screen_y: i32,
) {
    use windows::core::{w, HSTRING};
    use windows::Win32::Foundation::{HWND, LPARAM, WPARAM};
    use windows::Win32::UI::WindowsAndMessaging::{
        AppendMenuW, CreatePopupMenu, CreateWindowExW, DestroyMenu, DestroyWindow,
        PostMessageW, SetForegroundWindow, TrackPopupMenuEx, HWND_MESSAGE, MF_SEPARATOR,
        MF_STRING, TPM_LEFTALIGN, TPM_RETURNCMD, TPM_RIGHTBUTTON, WM_CLOSE,
        WINDOW_EX_STYLE, WINDOW_STYLE,
    };

    let is_id = crate::settings_native_bridge::current_language() == Language::Id;
    const CMD_FOCUS_OR_OPEN: u32 = 101;
    const CMD_CLOSE_WINDOW: u32 = 102;
    const CMD_TASKBAR_SETTINGS: u32 = 201;
    const CMD_REFRESH_DOCK: u32 = 202;

    let cmd = unsafe {
        let Ok(owner) = CreateWindowExW(
            WINDOW_EX_STYLE(0),
            w!("STATIC"),
            w!(""),
            WINDOW_STYLE(0),
            0,
            0,
            0,
            0,
            HWND_MESSAGE,
            None,
            None,
            None,
        ) else {
            return;
        };
        let Ok(menu) = CreatePopupMenu() else {
            let _ = DestroyWindow(owner);
            return;
        };

        if app_id.is_some() {
            let open_lbl = if app_hwnd.is_some() {
                if is_id { "Fokuskan / Buka Jendela" } else { "Focus / Restore Window" }
            } else if is_id {
                "Buka Aplikasi"
            } else {
                "Open Application"
            };
            let _ = AppendMenuW(menu, MF_STRING, CMD_FOCUS_OR_OPEN as usize, &HSTRING::from(open_lbl));
            if app_hwnd.is_some() {
                let close_lbl = if is_id { "Tutup Jendela" } else { "Close Window" };
                let _ = AppendMenuW(menu, MF_STRING, CMD_CLOSE_WINDOW as usize, &HSTRING::from(close_lbl));
            }
            let _ = AppendMenuW(menu, MF_SEPARATOR, 0, None);
        }
        let settings_lbl = if is_id { "Pengaturan Taskbar" } else { "Taskbar Settings" };
        let refresh_lbl = if is_id { "Segarkan Dock" } else { "Refresh Dock" };
        let _ = AppendMenuW(menu, MF_STRING, CMD_TASKBAR_SETTINGS as usize, &HSTRING::from(settings_lbl));
        let _ = AppendMenuW(menu, MF_STRING, CMD_REFRESH_DOCK as usize, &HSTRING::from(refresh_lbl));

        let _ = SetForegroundWindow(owner);
        let selected = TrackPopupMenuEx(
            menu,
            (TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD).0,
            screen_x,
            screen_y,
            owner,
            None,
        );
        let _ = DestroyMenu(menu);
        let _ = DestroyWindow(owner);
        selected.0 as u32
    };

    match cmd {
        CMD_FOCUS_OR_OPEN => {
            if let Some(h) = app_hwnd {
                let app_c = app.clone();
                tauri::async_runtime::spawn(async move {
                    let _ = crate::navbar_window::activate_or_toggle_window(app_c, h, None).await;
                });
            } else if let Some(id) = app_id {
                if let Some(path) = pinned_paths_store()
                    .lock()
                    .ok()
                    .and_then(|m| m.get(&id).cloned())
                {
                    let app_c = app.clone();
                    tauri::async_runtime::spawn(async move {
                        let _ = crate::navbar_window::launch_target(app_c, path, None).await;
                    });
                }
            }
        }
        CMD_CLOSE_WINDOW => {
            if let Some(h) = app_hwnd {
                unsafe {
                    let _ = PostMessageW(HWND(h as *mut core::ffi::c_void), WM_CLOSE, WPARAM(0), LPARAM(0));
                }
                std::thread::sleep(std::time::Duration::from_millis(120));
                sync_live_dock_snapshot();
            }
        }
        CMD_TASKBAR_SETTINGS => {
            crate::show_or_create_settings_window(app, Some("navbar".to_string()));
        }
        CMD_REFRESH_DOCK => {
            sync_live_dock_snapshot();
        }
        _ => {}
    }
}

pub fn show_native_dock(app: &AppHandle) {
    let _ = APP_HANDLE.set(app.clone());
    ACTION_HANDLER_SET.store(true, Ordering::SeqCst);
    let cfg = config_store().lock().map(|g| g.clone()).unwrap_or_default();
    let placement = compute_dock_placement(&cfg);
    let mut initial = TaskbarState::default();
    initial.config = cfg;
    initial.language = crate::settings_native_bridge::current_language();
    let app_c = app.clone();
    host().show_dock(placement, Some(initial), move |act| {
        handle_host_action(&app_c, act);
    });
    std::thread::Builder::new()
        .name("gili-native-taskbar-init-sync".into())
        .spawn(sync_live_dock_snapshot)
        .ok();
    ensure_sync_loop();
}

pub fn hide_native_dock() {
    crate::flyouts_native_bridge::close_native_flyout();
    crate::flyouts_native_bridge::clear_last_anchor();
    close_native_flyout();
    host().hide_dock();
}

fn parse_config_json_into(val: &serde_json::Value, next: &mut NavbarConfig) {
    if let Some(v) = val.get("enabled").and_then(|v| v.as_bool()) {
        next.enabled = v;
    }
    if let Some(s) = val.get("shape").and_then(|v| v.as_str()) {
        next.shape = if s == "anchored" {
            NavbarShape::Anchored
        } else {
            NavbarShape::Floating
        };
    }
    if let Some(s) = val.get("position").and_then(|v| v.as_str()) {
        next.position = match s {
            "top" => NavbarPosition::Top,
            "left" => NavbarPosition::Left,
            "right" => NavbarPosition::Right,
            _ => NavbarPosition::Bottom,
        };
    }
    if let Some(s) = val.get("style").and_then(|v| v.as_str()) {
        next.style = match s {
            "liquid" => NavbarStyle::Liquid,
            "followNotch" => NavbarStyle::FollowNotch,
            _ => NavbarStyle::Solid,
        };
    }
    if let Some(s) = val.get("background").and_then(|v| v.as_str()) {
        next.background = match s {
            "followNotch" | "adaptive" => NavbarBackground::FollowNotch,
            "custom" => NavbarBackground::Custom,
            _ => NavbarBackground::Black,
        };
    }
    if let Some(v) = val.get("customColor").and_then(|v| v.as_str()) {
        next.custom_color = Some(v.to_string());
    }
    if let Some(v) = val.get("accent").and_then(|v| v.as_str()) {
        next.accent = v.to_string();
    }
    if let Some(v) = val.get("cornerRadius").and_then(|v| v.as_f64()) {
        next.corner_radius = v as f32;
    }
    if let Some(v) = val.get("distanceFromEdge").and_then(|v| v.as_f64()) {
        next.distance_from_edge = v as f32;
    }
    if let Some(v) = val.get("taskbarHeight").and_then(|v| v.as_f64()) {
        next.taskbar_height = v as f32;
    }
    if let Some(v) = val.get("iconSize").and_then(|v| v.as_f64()) {
        next.icon_size = v as f32;
    }
    if let Some(s) = val.get("iconSpacing").and_then(|v| v.as_str()) {
        next.icon_spacing = match s {
            "roomy" | "spacious" => NavbarIconSpacing::Roomy,
            "normal" | "balanced" => NavbarIconSpacing::Normal,
            _ => NavbarIconSpacing::Tight,
        };
    }
    if let Some(s) = val.get("iconTheme").and_then(|v| v.as_str()) {
        next.icon_theme = match s {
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
            _ => NavbarIconTheme::Fluent,
        };
    }
    if let Some(v) = val.get("opacity").and_then(|v| v.as_f64()) {
        next.opacity = v as f32;
    }
    if let Some(v) = val.get("blur").and_then(|v| v.as_f64()) {
        next.blur = v as f32;
    }
    if let Some(v) = val.get("autoHide").and_then(|v| v.as_bool()) {
        next.auto_hide = v;
    }
    if let Some(v) = val.get("windowPreviews").and_then(|v| v.as_bool()) {
        next.window_previews = v;
    }
    if let Some(v) = val.get("magnify").and_then(|v| v.as_bool()) {
        next.magnify = v;
    }
    if let Some(v) = val.get("appLabels").and_then(|v| v.as_bool()) {
        next.app_labels = v;
    }
    if let Some(v) = val.get("clock24h").and_then(|v| v.as_bool()) {
        next.clock_24h = v;
    }
    if let Some(v) = val.get("hideWindowsTaskbar").and_then(|v| v.as_bool()) {
        next.hide_windows_taskbar = v;
    }
    if let Some(arr) = val.get("modules").and_then(|v| v.as_array()) {
        let parsed: Vec<NavbarModuleConfig> = arr
            .iter()
            .filter_map(|item| {
                let id = item.get("id")?.as_str()?.to_string();
                let group = item.get("group").and_then(|g| g.as_u64()).unwrap_or(2) as u8;
                let enabled = item
                    .get("enabled")
                    .and_then(|e| e.as_bool())
                    .unwrap_or(true);
                let view = match item.get("view").and_then(|v| v.as_str()) {
                    Some("full") => NavbarModuleView::Full,
                    _ => NavbarModuleView::Compact,
                };
                Some(NavbarModuleConfig {
                    id,
                    group,
                    enabled,
                    view,
                })
            })
            .collect();
        if !parsed.is_empty() {
            next.modules = parsed;
        }
    }
}

pub fn apply_config_json(val: &serde_json::Value) {
    let mut next = config_store().lock().map(|g| g.clone()).unwrap_or_default();
    parse_config_json_into(val, &mut next);

    let placement = compute_dock_placement(&next);
    if let Ok(mut g) = config_store().lock() {
        *g = next.clone();
    }
    crate::flyouts_native_bridge::close_native_flyout();
    crate::flyouts_native_bridge::clear_last_anchor();
    if is_native_dock_visible() {
        host().resize_dock(placement);
        host().update_dock_state(|st| st.config = next);
    }
}
