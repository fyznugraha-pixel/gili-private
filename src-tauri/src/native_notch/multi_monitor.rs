use std::collections::HashMap;
use std::sync::{mpsc, Mutex, OnceLock};
use std::time::{SystemTime, UNIX_EPOCH};

use windows::Win32::Foundation::{HWND, LPARAM, LRESULT, WPARAM};
use windows::Win32::UI::WindowsAndMessaging::{
    DefWindowProcW, DestroyWindow, DispatchMessageW, PostQuitMessage, TranslateMessage, MSG,
    WM_DESTROY,
};

use crate::media_lyrics_store::{LyricsPayload, MediaPayload};
use crate::native_d2d::{
    create_composited_overlay_window, init_sta_and_dispatcher_queue, move_resize_topmost,
    D2dCompositionSurface, MonitorRectInfo,
};
use crate::system_monitor::SystemMetrics;
use crate::widget_state::WidgetStateSnapshot;

use super::actions::get_cached_hardware_state;
use super::layout::{compute_variant_metrics, compute_window_placement, resolve_notch_state};
use super::renderer::{render_notch, NotchRenderInput};
use super::slots::local_clock_now;

struct SyncSnapshot {
    secondary: Vec<MonitorRectInfo>,
    snap: WidgetStateSnapshot,
    media: MediaPayload,
    lyrics: LyricsPayload,
    sys: SystemMetrics,
    battery: Option<(bool, u8)>,
    cam: bool,
    mic: bool,
}

enum WorkerCmd {
    Sync(Box<SyncSnapshot>),
    Shutdown,
}

static WORKER_TX: OnceLock<Mutex<Option<mpsc::Sender<WorkerCmd>>>> = OnceLock::new();

pub fn resolve_secondary_monitors(
    monitors: &[MonitorRectInfo],
    target_monitor: Option<&str>,
) -> Vec<MonitorRectInfo> {
    if !matches!(target_monitor, Some("all")) {
        return Vec::new();
    }
    monitors.iter().filter(|m| !m.is_primary).cloned().collect()
}

fn ensure_worker_tx() -> mpsc::Sender<WorkerCmd> {
    let lock = WORKER_TX.get_or_init(|| Mutex::new(None));
    let mut guard = lock.lock().unwrap_or_else(|e| e.into_inner());
    if let Some(tx) = guard.as_ref() {
        return tx.clone();
    }
    let (tx, rx) = mpsc::channel::<WorkerCmd>();
    *guard = Some(tx.clone());
    std::thread::Builder::new().name("gili-secondary-notch".into()).spawn(move || {
        let _dq = init_sta_and_dispatcher_queue();
        let mut windows: HashMap<String, (HWND, D2dCompositionSurface)> = HashMap::new();
        while let Ok(cmd) = rx.recv() {
            match cmd {
                WorkerCmd::Shutdown => break,
                WorkerCmd::Sync(mut data) => {
                    while let Ok(newer) = rx.try_recv() {
                        match newer {
                            WorkerCmd::Shutdown => {
                                destroy_all(&mut windows);
                                return;
                            }
                            WorkerCmd::Sync(n) => data = n,
                        }
                    }
                    apply_sync(&mut windows, *data);
                }
            }
            let mut msg = MSG::default();
            unsafe {
                while windows::Win32::UI::WindowsAndMessaging::PeekMessageW(
                    &mut msg, HWND::default(), 0, 0, windows::Win32::UI::WindowsAndMessaging::PM_REMOVE,
                ).as_bool() {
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
    for (_, (hwnd, _)) in windows.drain() {
        unsafe { let _ = DestroyWindow(hwnd); }
    }
}

fn apply_sync(windows: &mut HashMap<String, (HWND, D2dCompositionSurface)>, data: SyncSnapshot) {
    let wanted_ids: Vec<String> = data.secondary.iter().map(|m| m.id.clone()).collect();
    windows.retain(|id, (hwnd, _)| {
        if wanted_ids.contains(id) {
            true
        } else {
            unsafe { let _ = DestroyWindow(*hwnd); }
            false
        }
    });

    let variant = resolve_notch_state(&data.snap, &data.media, Some(&data.lyrics), false, "", false);
    let now_ms = SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis() as u64).unwrap_or(0);
    let now_mins = local_clock_now().mins_of_day;
    let hw = get_cached_hardware_state();

    for mon in &data.secondary {
        if !windows.contains_key(&mon.id) {
            if let Ok(hwnd) = create_composited_overlay_window("GiliSecondaryNotch", "Gili Secondary", Some(sec_wnd_proc), mon.x, mon.y, 180, 32, true) {
                if let Ok(surface) = D2dCompositionSurface::new(hwnd, 180, 32, mon.dpi) {
                    windows.insert(mon.id.clone(), (hwnd, surface));
                } else {
                    unsafe { let _ = DestroyWindow(hwnd); }
                }
            }
        }
        if let Some((hwnd, surface)) = windows.get_mut(&mon.id) {
            let metrics = compute_variant_metrics(Some(surface), &data.snap, &data.media, &data.sys, data.battery, data.cam, data.mic, &variant);
            let (px, py, pw, ph) = compute_window_placement(mon, &metrics, data.snap.appearance.top_offset);
            move_resize_topmost(*hwnd, px, py, pw as i32, ph as i32, true);
            let _ = surface.resize(pw, ph, mon.dpi);
            let input = NotchRenderInput {
                snap: &data.snap, media: &data.media, lyrics: &data.lyrics, sys: &data.sys,
                battery: data.battery, hw, audio_sessions: &[], variant: &variant, metrics: &metrics,
                hover_pos: None, now_ms, now_mins, focused_input: None, input_buffer: "",
                cursor_blink: false, selected_note_id: None, cam_active: data.cam, mic_active: data.mic,
            };
            let _ = render_notch(surface, &input);
        }
    }
}

#[allow(clippy::too_many_arguments)]
pub fn sync_secondary_monitors(
    monitors: &[MonitorRectInfo],
    target_monitor: Option<&str>,
    snap: &WidgetStateSnapshot,
    media: &MediaPayload,
    lyrics: &LyricsPayload,
    sys: &SystemMetrics,
    battery: Option<(bool, u8)>,
    cam: bool,
    mic: bool,
) {
    let secondary = resolve_secondary_monitors(monitors, target_monitor);
    if secondary.is_empty() && WORKER_TX.get().and_then(|l| l.lock().ok()).and_then(|g| g.clone()).is_none() {
        return;
    }
    let tx = ensure_worker_tx();
    let _ = tx.send(WorkerCmd::Sync(Box::new(SyncSnapshot {
        secondary, snap: snap.clone(), media: media.clone(), lyrics: lyrics.clone(),
        sys: sys.clone(), battery, cam, mic,
    })));
}

pub fn shutdown_secondary_monitors() {
    if let Some(lock) = WORKER_TX.get() {
        if let Some(tx) = lock.lock().unwrap_or_else(|e| e.into_inner()).take() {
            let _ = tx.send(WorkerCmd::Shutdown);
        }
    }
}

unsafe extern "system" fn sec_wnd_proc(hwnd: HWND, msg: u32, wp: WPARAM, lp: LPARAM) -> LRESULT {
    if msg == WM_DESTROY {
        PostQuitMessage(0);
        return LRESULT(0);
    }
    DefWindowProcW(hwnd, msg, wp, lp)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn mon(id: &str, primary: bool) -> MonitorRectInfo {
        MonitorRectInfo {
            id: id.into(), name: id.into(), x: 0, y: 0, width: 1920, height: 1080,
            work_x: 0, work_y: 0, work_width: 1920, work_height: 1032, dpi: 96.0, scale_factor: 1.0, is_primary: primary,
        }
    }

    #[test]
    fn resolve_secondary_monitors_filters_non_primary_only_when_all() {
        let list = vec![mon("D1", true), mon("D2", false), mon("D3", false)];
        assert!(resolve_secondary_monitors(&list, None).is_empty());
        assert!(resolve_secondary_monitors(&list, Some("primary")).is_empty());
        let sec = resolve_secondary_monitors(&list, Some("all"));
        assert_eq!(sec.len(), 2);
        assert_eq!(sec[0].id, "D2");
    }
}
