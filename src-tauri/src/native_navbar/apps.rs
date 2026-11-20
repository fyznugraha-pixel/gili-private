use std::collections::{HashMap, HashSet};
use std::path::Path;
use std::sync::{Mutex, OnceLock};

use windows::Win32::Foundation::HWND;
use windows::Win32::System::Threading::{AttachThreadInput, GetCurrentThreadId};
use windows::Win32::UI::WindowsAndMessaging::{
    GetForegroundWindow, GetWindowThreadProcessId, IsIconic, IsWindow, SetForegroundWindow,
    ShowWindowAsync, SW_MINIMIZE, SW_RESTORE,
};

use crate::navbar_window::{enumerate_running_windows, RunningAppInfo};
use crate::native_d2d::Rgba;
use crate::windows_pinned_apps::{get_taskbar_pinned_apps, launch_pinned_app, WindowsPinnedApp};

#[derive(Clone, Debug, PartialEq)]
pub struct DockAppItem {
    pub id: String,
    pub name: String,
    pub active_title: String,
    pub icon_base64: Option<String>,
    pub icon_key: String,
    pub target_path: String,
    pub arguments: String,
    pub lnk_path: String,
    pub is_running: bool,
    pub is_active: bool,
    pub hwnd: Option<isize>,
    pub monogram_color: Rgba,
}

static APPS_CACHE: OnceLock<Mutex<Vec<DockAppItem>>> = OnceLock::new();
static HWND_ICONS: OnceLock<Mutex<HashMap<isize, String>>> = OnceLock::new();
static UNPINNED_ORDER: OnceLock<Mutex<Vec<String>>> = OnceLock::new();

pub fn get_cached_dock_apps() -> Vec<DockAppItem> {
    APPS_CACHE.get_or_init(|| Mutex::new(Vec::new())).lock().unwrap_or_else(|e| e.into_inner()).clone()
}

fn monogram_palette(seed: &str) -> Rgba {
    const PALETTE: [(u8, u8, u8); 6] = [
        (56, 130, 246), (16, 185, 129), (245, 158, 11),
        (139, 92, 246), (236, 72, 153), (14, 165, 233),
    ];
    let h = seed.bytes().fold(0usize, |acc, b| acc.wrapping_mul(31).wrapping_add(b as usize));
    let (r, g, b) = PALETTE[h % PALETTE.len()];
    Rgba::from_rgb8(r, g, b, 1.0)
}

fn exe_stem(path: &str) -> String {
    Path::new(path.trim().trim_matches('"'))
        .file_stem()
        .and_then(|s| s.to_str())
        .unwrap_or("")
        .to_ascii_lowercase()
}

fn matches_pinned(pinned: &WindowsPinnedApp, win: &RunningAppInfo) -> bool {
    let proc_stem = exe_stem(&win.process_name);
    let target_stem = exe_stem(&pinned.target_path);
    let lnk_stem = exe_stem(&pinned.lnk_path);
    let id_low = pinned.id.to_ascii_lowercase();
    if !target_stem.is_empty() && !matches!(target_stem.as_str(), "applicationframehost" | "update" | "launcher") && target_stem == proc_stem {
        return true;
    }
    if !lnk_stem.is_empty() && lnk_stem == proc_stem { return true; }
    if id_low == proc_stem || (id_low == "vscode" && proc_stem == "code") || (id_low == "terminal" && matches!(proc_stem.as_str(), "windowsterminal" | "cmd" | "powershell" | "pwsh")) {
        return true;
    }
    let name_low = pinned.name.to_ascii_lowercase();
    !name_low.is_empty() && name_low.len() >= 3 && (proc_stem.contains(&name_low) || win.title.to_ascii_lowercase().contains(&name_low))
}

pub fn refresh_dock_apps_cache() -> bool {
    let pinned = get_taskbar_pinned_apps();
    let known: Vec<isize> = HWND_ICONS.get_or_init(|| Mutex::new(HashMap::new())).lock().unwrap_or_else(|e| e.into_inner()).keys().copied().collect();
    let mut running = enumerate_running_windows(true, Some(&known));
    {
        let mut icons = HWND_ICONS.get_or_init(|| Mutex::new(HashMap::new())).lock().unwrap_or_else(|e| e.into_inner());
        let live: HashSet<isize> = running.iter().map(|w| w.hwnd).collect();
        icons.retain(|h, _| live.contains(h));
        for w in &mut running {
            if let Some(ref b64) = w.icon_base64 { icons.insert(w.hwnd, b64.clone()); }
            else if let Some(cached) = icons.get(&w.hwnd) { w.icon_base64 = Some(cached.clone()); }
        }
    }

    let mut items = Vec::new();
    let mut matched = HashSet::new();
    for p in &pinned {
        let m: Vec<&RunningAppInfo> = running.iter().filter(|w| matches_pinned(p, w)).collect();
        for w in &m { matched.insert(w.hwnd); }
        let active = m.iter().copied().find(|w| w.is_active);
        let chosen = active.or_else(|| m.iter().copied().find(|w| !w.is_minimized)).or_else(|| m.first().copied());
        let icon_base64 = p.icon_base64.clone().or_else(|| m.iter().find_map(|w| w.icon_base64.clone()));
        items.push(DockAppItem {
            id: p.id.clone(), name: p.name.clone(),
            active_title: chosen.map(|w| w.title.clone()).unwrap_or_else(|| p.name.clone()),
            icon_key: format!("dock_app:{}", p.id), icon_base64,
            target_path: p.target_path.clone(), arguments: p.arguments.clone(), lnk_path: p.lnk_path.clone(),
            is_running: !m.is_empty(), is_active: active.is_some(),
            hwnd: chosen.map(|w| w.hwnd), monogram_color: monogram_palette(&p.id),
        });
    }

    let mut groups: HashMap<String, Vec<&RunningAppInfo>> = HashMap::new();
    for w in &running {
        if !matched.contains(&w.hwnd) {
            groups.entry(w.process_name.to_ascii_lowercase()).or_default().push(w);
        }
    }
    let mut order = UNPINNED_ORDER.get_or_init(|| Mutex::new(Vec::new())).lock().unwrap_or_else(|e| e.into_inner());
    order.retain(|k| groups.contains_key(k));
    for k in groups.keys() {
        if !order.contains(k) { order.push(k.clone()); }
    }
    for key in order.iter() {
        let Some(wins) = groups.get(key) else { continue };
        let active = wins.iter().copied().find(|w| w.is_active);
        let chosen = active.or_else(|| wins.iter().copied().find(|w| !w.is_minimized)).or_else(|| wins.first().copied());
        let stem = exe_stem(key);
        let name = if stem.is_empty() { key.clone() } else {
            let mut c = stem.chars();
            c.next().map(|f| f.to_uppercase().collect::<String>() + c.as_str()).unwrap_or(stem)
        };
        items.push(DockAppItem {
            id: format!("run:{key}"), name: name.clone(),
            active_title: chosen.map(|w| w.title.clone()).unwrap_or(name),
            icon_key: format!("dock_run:{key}"),
            icon_base64: wins.iter().find_map(|w| w.icon_base64.clone()),
            target_path: chosen.map(|w| w.exe_path.clone()).unwrap_or_default(),
            arguments: String::new(), lnk_path: String::new(),
            is_running: true, is_active: active.is_some(),
            hwnd: chosen.map(|w| w.hwnd), monogram_color: monogram_palette(key),
        });
    }

    let mut cache = APPS_CACHE.get_or_init(|| Mutex::new(Vec::new())).lock().unwrap_or_else(|e| e.into_inner());
    if *cache == items { return false; }
    *cache = items;
    true
}

pub fn activate_or_launch_app(app: &DockAppItem) {
    let app = app.clone();
    std::thread::spawn(move || {
        if let Some(hwnd_raw) = app.hwnd {
            let target = HWND(hwnd_raw as *mut _);
            if unsafe { IsWindow(target).as_bool() } {
                unsafe {
                    let fg = GetForegroundWindow();
                    let min = IsIconic(target).as_bool();
                    if !min && fg == target {
                        let _ = ShowWindowAsync(target, SW_MINIMIZE);
                    } else {
                        let fg_tid = GetWindowThreadProcessId(fg, None);
                        let cur_tid = GetCurrentThreadId();
                        let att = fg_tid != 0 && fg_tid != cur_tid && AttachThreadInput(cur_tid, fg_tid, true).as_bool();
                        if min { let _ = ShowWindowAsync(target, SW_RESTORE); }
                        let _ = SetForegroundWindow(target);
                        if att { let _ = AttachThreadInput(cur_tid, fg_tid, false); }
                    }
                }
                std::thread::sleep(std::time::Duration::from_millis(120));
                if refresh_dock_apps_cache() { super::notify_navbar_state_changed(); }
                return;
            }
        }
        if app.id.eq_ignore_ascii_case("gili") {
            crate::native_settings::open_native_settings(None);
            return;
        }
        if !app.lnk_path.is_empty() || !app.target_path.is_empty() {
            tauri::async_runtime::spawn(async move {
                let _ = launch_pinned_app(app.lnk_path, app.target_path, app.arguments).await;
            });
        }
    });
}
