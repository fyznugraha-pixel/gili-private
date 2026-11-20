use std::collections::HashMap;
use std::sync::{mpsc, Mutex, OnceLock};

use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, WPARAM};
use windows::Win32::UI::WindowsAndMessaging::{
    DefWindowProcW, DestroyWindow, DispatchMessageW, PeekMessageW, PostQuitMessage,
    TranslateMessage, MSG, PM_REMOVE, WM_DESTROY,
};

use crate::native_d2d::{
    create_composited_overlay_window, init_sta_and_dispatcher_queue, move_resize_topmost,
    D2dCompositionSurface, MonitorRectInfo,
};
use crate::widget_state::AppearanceWidgetState;

use super::apps::DockAppItem;
use super::config::NavbarConfigData;
use super::layout::compute_dock_layout;
use super::renderer::render_dock;

struct SecSyncPayload {
    secondary: Vec<MonitorRectInfo>,
    cfg: NavbarConfigData,
    notch_app: AppearanceWidgetState,
    apps: Vec<DockAppItem>,
    volume_pct: u8,
    volume_muted: bool,
    battery: Option<(bool, u8)>,
    unread_notifs: usize,
    time_text: String,
    date_text: String,
}

enum SecCmd {
    Sync(Box<SecSyncPayload>),
    Shutdown,
}

static SEC_TX: OnceLock<Mutex<Option<mpsc::Sender<SecCmd>>>> = OnceLock::new();

pub fn resolve_secondary_monitors(monitors: &[MonitorRectInfo], multi_monitor: bool) -> Vec<MonitorRectInfo> {
    if !multi_monitor { return Vec::new(); }
    monitors.iter().filter(|m| !m.is_primary).cloned().collect()
}

fn ensure_sec_tx() -> mpsc::Sender<SecCmd> {
    let lock = SEC_TX.get_or_init(|| Mutex::new(None));
    let mut g = lock.lock().unwrap_or_else(|e| e.into_inner());
    if let Some(tx) = g.as_ref() { return tx.clone(); }
    let (tx, rx) = mpsc::channel::<SecCmd>();
    *g = Some(tx.clone());
    std::thread::Builder::new().name("gili-sec-navbar".into()).spawn(move || {
        let _dq = init_sta_and_dispatcher_queue();
        let mut windows: HashMap<String, (HWND, D2dCompositionSurface)> = HashMap::new();
        while let Ok(cmd) = rx.recv() {
            match cmd {
                SecCmd::Shutdown => break,
                SecCmd::Sync(mut data) => {
                    while let Ok(newer) = rx.try_recv() {
                        match newer {
                            SecCmd::Shutdown => { destroy_all(&mut windows); return; }
                            SecCmd::Sync(n) => data = n,
                        }
                    }
                    apply_sync(&mut windows, *data);
                }
            }
            let mut msg = MSG::default();
            unsafe {
                while PeekMessageW(&mut msg, HWND::default(), 0, 0, PM_REMOVE).as_bool() {
                    let _ = TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
            }
        }
        destroy_all(&mut windows);
    }).ok();
    tx
}

fn destroy_all(windows: &mut HashMap<String, (HWND, D2dCompositionSurface)>) {
    for (_, (hwnd, _)) in windows.drain() { unsafe { let _ = DestroyWindow(hwnd); } }
}

fn apply_sync(windows: &mut HashMap<String, (HWND, D2dCompositionSurface)>, data: SecSyncPayload) {
    let wanted: Vec<String> = data.secondary.iter().map(|m| m.id.clone()).collect();
    windows.retain(|id, (hwnd, _)| {
        if wanted.contains(id) { true } else { unsafe { let _ = DestroyWindow(*hwnd); } false }
    });
    for mon in &data.secondary {
        if !windows.contains_key(&mon.id) {
            if let Ok(hwnd) = create_composited_overlay_window("GiliSecNavbarHost", "Gili Sec Navbar", Some(sec_wnd_proc), mon.x, mon.y, 320, 56, true) {
                if let Ok(surface) = D2dCompositionSurface::new(hwnd, 320, 56, mon.dpi) {
                    windows.insert(mon.id.clone(), (hwnd, surface));
                } else {
                    unsafe { let _ = DestroyWindow(hwnd); }
                }
            }
        }
        if let Some((hwnd, surface)) = windows.get_mut(&mon.id) {
            let layout = compute_dock_layout(
                mon, &data.cfg, &data.apps, data.volume_pct, data.volume_muted, data.battery,
                data.unread_notifs, data.time_text.clone(), data.date_text.clone(), 66.0, 28.0,
            );
            move_resize_topmost(*hwnd, layout.win_x, layout.win_y, layout.win_w as i32, layout.win_h as i32, true);
            let _ = surface.resize(layout.win_w, layout.win_h, mon.dpi);
            render_dock(surface, &data.cfg, &data.notch_app, &layout, &data.apps, None);
        }
    }
}

#[allow(clippy::too_many_arguments)]
pub fn sync_secondary_monitors(
    monitors: &[MonitorRectInfo], cfg: &NavbarConfigData, notch_app: &AppearanceWidgetState,
    apps: &[DockAppItem], volume_pct: u8, volume_muted: bool, battery: Option<(bool, u8)>,
    unread_notifs: usize, time_text: &str, date_text: &str,
) {
    let secondary = resolve_secondary_monitors(monitors, cfg.enabled && cfg.multi_monitor);
    if secondary.is_empty() && SEC_TX.get().and_then(|l| l.lock().ok()).and_then(|g| g.clone()).is_none() {
        return;
    }
    let tx = ensure_sec_tx();
    let _ = tx.send(SecCmd::Sync(Box::new(SecSyncPayload {
        secondary, cfg: cfg.clone(), notch_app: notch_app.clone(), apps: apps.to_vec(),
        volume_pct, volume_muted, battery, unread_notifs,
        time_text: time_text.to_string(), date_text: date_text.to_string(),
    })));
}

pub fn shutdown_secondary_monitors() {
    if let Some(lock) = SEC_TX.get() {
        if let Some(tx) = lock.lock().unwrap_or_else(|e| e.into_inner()).take() {
            let _ = tx.send(SecCmd::Shutdown);
        }
    }
}

unsafe extern "system" fn sec_wnd_proc(hwnd: HWND, msg: u32, wp: WPARAM, lp: LPARAM) -> LRESULT {
    if msg == WM_DESTROY { PostQuitMessage(0); return LRESULT(0); }
    DefWindowProcW(hwnd, msg, wp, lp)
}

#[cfg(test)]
mod tests {
    use super::*;
    fn mon(id: &str, primary: bool) -> MonitorRectInfo {
        MonitorRectInfo { id: id.into(), name: id.into(), x: 0, y: 0, width: 1920, height: 1080, work_x: 0, work_y: 0, work_width: 1920, work_height: 1032, dpi: 96.0, scale_factor: 1.0, is_primary: primary }
    }
    #[test]
    fn filters_secondary_monitors_only_when_enabled() {
        let list = vec![mon("D1", true), mon("D2", false)];
        assert!(resolve_secondary_monitors(&list, false).is_empty());
        assert_eq!(resolve_secondary_monitors(&list, true).len(), 1);
    }
}
