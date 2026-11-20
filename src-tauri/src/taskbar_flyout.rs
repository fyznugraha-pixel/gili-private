use serde::{Deserialize, Serialize};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::{Instant, SystemTime, UNIX_EPOCH};
use tauri::{AppHandle, Emitter};
use windows::Win32::Foundation::{HWND, POINT, RECT};
use windows::Win32::UI::WindowsAndMessaging::{GetCursorPos, GetWindowRect};

static FLYOUT_OPEN: AtomicBool = AtomicBool::new(false);
static FLYOUT_READY: AtomicBool = AtomicBool::new(false);
static FLYOUT_CREATING: AtomicBool = AtomicBool::new(false);
static FLYOUT_IDLE_GEN: AtomicU64 = AtomicU64::new(0);
static FLYOUT_OPENED_AT_MS: AtomicU64 = AtomicU64::new(0);
static ACTIVE_TARGET: Mutex<String> = Mutex::new(String::new());
static APP_HANDLE: OnceLock<AppHandle> = OnceLock::new();
static LAST_DISMISSED: Mutex<Option<(String, Instant, POINT)>> = Mutex::new(None);
static LAST_OPEN_CONTEXT: Mutex<Option<(Option<FlyoutTriggerRect>, String, Option<String>)>> =
    Mutex::new(None);

fn now_epoch_ms() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_millis() as u64)
        .unwrap_or(0)
}

pub fn is_flyout_open() -> bool {
    crate::native_flyout::is_native_flyout_open()
}

fn cancel_flyout_idle_destroy() {
    FLYOUT_IDLE_GEN.fetch_add(1, Ordering::SeqCst);
}

#[allow(dead_code)]
fn should_abort_idle_destroy(gen: u64) -> bool {
    FLYOUT_IDLE_GEN.load(Ordering::SeqCst) != gen
        || FLYOUT_OPEN.load(Ordering::SeqCst)
        || FLYOUT_CREATING.load(Ordering::SeqCst)
}

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct FlyoutTriggerRect {
    pub x: f64,
    pub y: f64,
    pub width: f64,
    pub height: f64,
}

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct FlyoutOpenPayload {
    pub target: String,
    pub trigger_rect: Option<FlyoutTriggerRect>,
    pub position: Option<String>,
    pub theme: Option<String>,
}

pub fn init_flyout_manager(app: &AppHandle) {
    let _ = APP_HANDLE.set(app.clone());
    crate::native_flyout::set_app_handle(app);
    crate::shell_surface_toggle::ensure_watcher();
}

#[allow(dead_code)]
fn resolve_theme_str(theme_opt: Option<&str>) -> &'static str {
    let (hint_glass, _) = crate::window_backdrop::get_shared_theme_hint();
    let is_liquid = match theme_opt {
        Some(t) => t == "liquid",
        None => hint_glass,
    };
    if is_liquid { "liquid" } else { "solid" }
}

pub fn get_flyout_dimensions_for_target(target: &str) -> (f64, f64) {
    match target.to_lowercase().as_str() {
        "start" => (600.0, 640.0),                 // Board 87/91
        "search" => (740.0, 700.0),                // Board 88/92
        "tray" => (260.0, 300.0),                  // Board 89/93
        "quicksettings" => {
            let has_media = !crate::media_lyrics_store::get_current_media()
                .title
                .trim()
                .is_empty();
            (400.0, if has_media { 548.0 } else { 374.0 })
        }
        "volume" => (400.0, 540.0),                // Board 95/97
        "notificationscalendar" => (392.0, 616.0), // Board 96/98
        _ => (400.0, 500.0),
    }
}

fn resolve_navbar_anchor_for_target(
    app: &AppHandle,
    target: &str,
) -> (Option<FlyoutTriggerRect>, Option<String>) {
    let Some(navbar_win) = crate::navbar_window::get_active_navbar_window(app) else {
        return (None, None);
    };
    let n_scale = navbar_win.scale_factor().unwrap_or(1.0);
    let Ok(raw_hwnd) = navbar_win.hwnd() else {
        return (None, None);
    };
    let mut r = RECT::default();
    if unsafe { GetWindowRect(HWND(raw_hwnd.0), &mut r).is_err() } {
        return (None, None);
    }
    if r.right <= r.left || r.bottom <= r.top || r.left <= -5000 || r.top <= -5000 {
        return (None, None);
    }

    let nav_w = (r.right - r.left) as f64 / n_scale;
    let nav_h = (r.bottom - r.top) as f64 / n_scale;

    let geom = crate::navbar_window::get_navbar_dock_geometry();
    let pos_str = if geom.position.is_empty() {
        "bottom".to_string()
    } else {
        geom.position.clone()
    };
    let is_horizontal = pos_str != "left" && pos_str != "right";
    let dock_w = geom.dock_width.clamp(80.0, nav_w);
    let dock_h = geom.dock_height.clamp(36.0, nav_h);
    let edge_dist = if geom.is_anchored {
        0.0
    } else {
        geom.distance_from_edge.max(0.0)
    };

    let (pill_x, pill_y) = match pos_str.as_str() {
        "top" => (((nav_w - dock_w) / 2.0).max(0.0), edge_dist),
        "left" => (edge_dist, ((nav_h - dock_h) / 2.0).max(0.0)),
        "right" => (
            (nav_w - edge_dist - dock_w).max(0.0),
            ((nav_h - dock_h) / 2.0).max(0.0),
        ),
        _ => (
            ((nav_w - dock_w) / 2.0).max(0.0),
            (nav_h - edge_dist - dock_h).max(0.0),
        ),
    };

    let trigger_rect = if is_horizontal {
        match target {
            "start" => Some(FlyoutTriggerRect {
                x: pill_x + 14.0,
                y: pill_y,
                width: 36.0,
                height: dock_h,
            }),
            "search" => Some(FlyoutTriggerRect {
                x: pill_x + 52.0,
                y: pill_y,
                width: 36.0,
                height: dock_h,
            }),
            "quickSettings" | "quicksettings" | "volume" => Some(FlyoutTriggerRect {
                x: pill_x + (dock_w - 130.0).max(0.0),
                y: pill_y,
                width: 70.0,
                height: dock_h,
            }),
            "tray" => Some(FlyoutTriggerRect {
                x: pill_x + (dock_w - 164.0).max(0.0),
                y: pill_y,
                width: 32.0,
                height: dock_h,
            }),
            "notificationsCalendar" => Some(FlyoutTriggerRect {
                x: pill_x + (dock_w - 56.0).max(0.0),
                y: pill_y,
                width: 48.0,
                height: dock_h,
            }),
            _ => None,
        }
    } else {
        match target {
            "start" => Some(FlyoutTriggerRect {
                x: pill_x,
                y: pill_y + 14.0,
                width: dock_w,
                height: 36.0,
            }),
            "search" => Some(FlyoutTriggerRect {
                x: pill_x,
                y: pill_y + 52.0,
                width: dock_w,
                height: 36.0,
            }),
            "quickSettings" | "quicksettings" | "volume" => Some(FlyoutTriggerRect {
                x: pill_x,
                y: pill_y + (dock_h - 130.0).max(0.0),
                width: dock_w,
                height: 70.0,
            }),
            "tray" => Some(FlyoutTriggerRect {
                x: pill_x,
                y: pill_y + (dock_h - 164.0).max(0.0),
                width: dock_w,
                height: 32.0,
            }),
            "notificationsCalendar" => Some(FlyoutTriggerRect {
                x: pill_x,
                y: pill_y + (dock_h - 56.0).max(0.0),
                width: dock_w,
                height: 48.0,
            }),
            _ => None,
        }
    };

    (trigger_rect, Some(pos_str))
}

pub fn resolve_navbar_tray_anchor(
    app: &AppHandle,
) -> Option<(crate::window_dock_anim::DockAnchorRect, String)> {
    let (trig_opt, pos_opt) = resolve_navbar_anchor_for_target(app, "tray");
    let pos = pos_opt.unwrap_or_else(|| "bottom".to_string());
    let trig = trig_opt?;
    Some((
        crate::window_dock_anim::DockAnchorRect {
            x: trig.x,
            y: trig.y,
            width: trig.width,
            height: trig.height,
            position: Some(pos.clone()),
        },
        pos,
    ))
}

pub fn open_taskbar_flyout_by_target(target: &str) {
    let nav_cfg = crate::native_navbar::get_navbar_config();
    let theme = if nav_cfg.style == "liquid" { "liquid" } else { "solid" };
    if let Some(app) = APP_HANDLE.get() {
        crate::native_flyout::set_app_handle(app);
    }
    *LAST_DISMISSED.lock().unwrap_or_else(|e| e.into_inner()) = None;
    cancel_flyout_idle_destroy();
    FLYOUT_OPENED_AT_MS.store(now_epoch_ms(), Ordering::SeqCst);
    FLYOUT_OPEN.store(true, Ordering::SeqCst);
    *ACTIVE_TARGET.lock().unwrap_or_else(|e| e.into_inner()) = target.to_string();
    *LAST_OPEN_CONTEXT.lock().unwrap_or_else(|e| e.into_inner()) =
        Some((None, nav_cfg.position.clone(), Some(theme.to_string())));
    crate::native_flyout::open_native_flyout(target, None, Some(&nav_cfg.position), Some(theme));
}

pub fn toggle_taskbar_flyout_by_target(target: &str) {
    let norm = crate::native_flyout::layout::normalize_flyout_target(target);
    if crate::native_flyout::is_native_flyout_open()
        && crate::native_flyout::current_flyout_target() == norm
    {
        hide_taskbar_flyout();
        return;
    }
    open_taskbar_flyout_by_target(target);
}

pub fn open_taskbar_flyout_internal(
    app: &AppHandle,
    target: &str,
    trigger_rect: Option<FlyoutTriggerRect>,
    dock_position: Option<String>,
    theme_opt: Option<String>,
) {
    let norm = crate::native_flyout::layout::normalize_flyout_target(target);
    if crate::native_flyout::is_native_flyout_open()
        && crate::native_flyout::current_flyout_target() == norm
    {
        hide_taskbar_flyout();
        return;
    }
    *LAST_DISMISSED.lock().unwrap_or_else(|e| e.into_inner()) = None;
    cancel_flyout_idle_destroy();

    let pos_str = dock_position.unwrap_or_else(|| crate::native_navbar::get_navbar_config().position);
    *LAST_OPEN_CONTEXT.lock().unwrap_or_else(|e| e.into_inner()) =
        Some((trigger_rect.clone(), pos_str.clone(), theme_opt.clone()));

    FLYOUT_OPENED_AT_MS.store(now_epoch_ms(), Ordering::SeqCst);
    FLYOUT_OPEN.store(true, Ordering::SeqCst);
    *ACTIVE_TARGET.lock().unwrap_or_else(|e| e.into_inner()) = target.to_string();

    crate::native_flyout::set_app_handle(app);
    let trig_xywh = trigger_rect.map(|t| (t.x, t.y, t.width, t.height));
    crate::native_flyout::open_native_flyout(
        target,
        trig_xywh,
        Some(&pos_str),
        theme_opt.as_deref(),
    );
    let _ = app.emit(
        "taskbar-flyout-state-changed",
        serde_json::json!({
            "isOpen": true,
            "target": target,
            "theme": resolve_theme_str(theme_opt.as_deref()),
        }),
    );
}

#[tauri::command]
pub fn get_taskbar_flyout_state() -> serde_json::Value {
    let was_ready = FLYOUT_READY.swap(true, Ordering::SeqCst);
    let is_open = FLYOUT_OPEN.load(Ordering::SeqCst);
    if !was_ready && is_open {
        FLYOUT_OPENED_AT_MS.store(now_epoch_ms(), Ordering::SeqCst);
    }
    let current_target = ACTIVE_TARGET.lock().unwrap_or_else(|e| e.into_inner()).clone();
    let theme_opt = LAST_OPEN_CONTEXT
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .as_ref()
        .and_then(|(_, _, t)| t.clone());
    let theme_str = resolve_theme_str(theme_opt.as_deref());
    serde_json::json!({
        "isOpen": is_open,
        "target": if current_target.is_empty() { "volume".to_string() } else { current_target },
        "theme": theme_str,
    })
}

#[derive(Clone, Copy, Debug, PartialEq)]
struct LogicalRect {
    x: f64,
    y: f64,
    width: f64,
    height: f64,
}

#[derive(Clone, Copy, Debug, PartialEq)]
struct WorkAreaBounds {
    left: f64,
    top: f64,
    right: f64,
    bottom: f64,
}

#[allow(dead_code)]
#[derive(Clone, Copy, Debug, PartialEq)]
struct FlyoutPlacement {
    phys_x: i32,
    phys_y: i32,
    phys_w: u32,
    phys_h: u32,
    logical_x: f64,
    logical_y: f64,
    logical_w: f64,
    logical_h: f64,
    origin_x: f64,
    origin_y: f64,
    nav_scale: f64,
}

#[allow(dead_code)]
fn compute_flyout_placement_in_phys_work(
    pos: &str,
    desired_w: f64,
    desired_h: f64,
    work_rect_px: RECT,
    nav_x_px: f64,
    nav_y_px: f64,
    nav_scale: f64,
    trigger: Option<&FlyoutTriggerRect>,
) -> FlyoutPlacement {
    let safe_scale = nav_scale.max(1.0);
    let bounds = WorkAreaBounds {
        left: work_rect_px.left as f64 / safe_scale,
        top: work_rect_px.top as f64 / safe_scale,
        right: work_rect_px.right as f64 / safe_scale,
        bottom: work_rect_px.bottom as f64 / safe_scale,
    };

    let avail_w = (bounds.right - bounds.left - 24.0).max(200.0);
    let avail_h = (bounds.bottom - bounds.top - 24.0).max(160.0);
    let clamped_w = desired_w.min(avail_w).round();
    let clamped_h = desired_h.min(avail_h).round();

    let nav_x_log = nav_x_px / safe_scale;
    let nav_y_log = nav_y_px / safe_scale;
    let trig_logical = if let Some(t) = trigger {
        LogicalRect {
            x: nav_x_log + t.x,
            y: nav_y_log + t.y,
            width: t.width,
            height: t.height,
        }
    } else {
        LogicalRect {
            x: nav_x_log,
            y: nav_y_log,
            width: 40.0,
            height: 40.0,
        }
    };

    let (target_x_log, target_y_log) = calculate_anchored_position_in_bounds(
        pos,
        clamped_w,
        clamped_h,
        trigger.map(|_| trig_logical),
        bounds,
    );
    let (origin_x, origin_y) = compute_anchor_origin_from_logical(
        pos,
        target_x_log,
        target_y_log,
        clamped_w,
        clamped_h,
        trig_logical,
    );

    FlyoutPlacement {
        phys_x: (target_x_log * safe_scale).round() as i32,
        phys_y: (target_y_log * safe_scale).round() as i32,
        phys_w: (clamped_w * safe_scale).round().max(1.0) as u32,
        phys_h: (clamped_h * safe_scale).round().max(1.0) as u32,
        logical_x: target_x_log,
        logical_y: target_y_log,
        logical_w: clamped_w,
        logical_h: clamped_h,
        origin_x,
        origin_y,
        nav_scale: safe_scale,
    }
}

#[allow(dead_code)]
fn compute_anchor_origin_from_logical(
    pos: &str,
    target_x: f64,
    target_y: f64,
    width: f64,
    height: f64,
    trig: LogicalRect,
) -> (f64, f64) {
    let cx = trig.x + trig.width / 2.0 - target_x;
    let cy = trig.y + trig.height / 2.0 - target_y;
    let clamped_x = cx.clamp(24.0, (width - 24.0).max(24.0));
    let clamped_y = cy.clamp(24.0, (height - 24.0).max(24.0));
    match pos {
        "top" => (clamped_x, 0.0),
        "left" => (0.0, clamped_y),
        "right" => (width, clamped_y),
        _ => (clamped_x, height),
    }
}

#[allow(dead_code)]
fn calculate_anchored_position_in_bounds(
    pos: &str,
    width: f64,
    height: f64,
    trigger_rect: Option<LogicalRect>,
    bounds: WorkAreaBounds,
) -> (f64, f64) {
    let margin = 12.0;

    let (x, y) = match pos {
        "top" => {
            if let Some(trig) = trigger_rect {
                (trig.x + (trig.width - width) / 2.0, trig.y + trig.height + margin)
            } else {
                ((bounds.left + bounds.right - width) / 2.0, bounds.top + margin)
            }
        }
        "left" => {
            if let Some(trig) = trigger_rect {
                (trig.x + trig.width + margin, trig.y + (trig.height - height) / 2.0)
            } else {
                (bounds.left + margin, (bounds.top + bounds.bottom - height) / 2.0)
            }
        }
        "right" => {
            if let Some(trig) = trigger_rect {
                (trig.x - width - margin, trig.y + (trig.height - height) / 2.0)
            } else {
                (bounds.right - width - margin, (bounds.top + bounds.bottom - height) / 2.0)
            }
        }
        _ => {
            if let Some(trig) = trigger_rect {
                (trig.x + (trig.width - width) / 2.0, trig.y - height - margin)
            } else {
                ((bounds.left + bounds.right - width) / 2.0, bounds.bottom - height - margin)
            }
        }
    };

    let max_x = (bounds.right - width - margin).max(bounds.left + margin);
    let max_y = (bounds.bottom - height - margin).max(bounds.top + margin);
    let clamped_x = x.clamp(bounds.left + margin, max_x);
    let clamped_y = y.clamp(bounds.top + margin, max_y);

    (clamped_x.round(), clamped_y.round())
}

pub fn hide_taskbar_flyout() {
    let was_open = FLYOUT_OPEN.swap(false, Ordering::SeqCst)
        || crate::native_flyout::is_native_flyout_open();
    if !was_open {
        return;
    }

    let target = {
        let mut lock = ACTIVE_TARGET.lock().unwrap_or_else(|e| e.into_inner());
        let prev = lock.clone();
        lock.clear();
        prev
    };

    let mut dismiss_pt = POINT { x: 0, y: 0 };
    unsafe {
        let _ = GetCursorPos(&mut dismiss_pt);
    }
    if !target.is_empty() {
        *LAST_DISMISSED.lock().unwrap_or_else(|e| e.into_inner()) =
            Some((target.clone(), Instant::now(), dismiss_pt));
    }

    crate::native_flyout::close_native_flyout();
    if let Some(app) = APP_HANDLE.get() {
        let _ = app.emit(
            "taskbar-flyout-state-changed",
            serde_json::json!({ "isOpen": false, "target": target }),
        );
    }

    std::thread::spawn(move || {
        crate::taskbar_logger::log_taskbar_event(&target, "close_flyout", "ok", None);
    });
}

/// Immediately hides the Gili flyout without restoring previous foreground focus,
/// preventing focus theft right before summoning a native Windows tray overflow or menu.
pub fn dismiss_flyout_for_native_handoff() {
    FLYOUT_OPEN.store(false, Ordering::SeqCst);
    let target = {
        let mut lock = ACTIVE_TARGET.lock().unwrap_or_else(|e| e.into_inner());
        let prev = lock.clone();
        lock.clear();
        prev
    };
    crate::native_flyout::close_native_flyout();
    if let Some(app) = APP_HANDLE.get() {
        let _ = app.emit(
            "taskbar-flyout-state-changed",
            serde_json::json!({ "isOpen": false, "target": target }),
        );
    }
}

#[tauri::command]
pub fn toggle_taskbar_flyout(app: AppHandle, payload: FlyoutOpenPayload) {
    let norm = crate::native_flyout::layout::normalize_flyout_target(&payload.target);
    if crate::native_flyout::is_native_flyout_open()
        && crate::native_flyout::current_flyout_target() == norm
    {
        hide_taskbar_flyout();
        return;
    } else {
        let mut ld = LAST_DISMISSED.lock().unwrap_or_else(|e| e.into_inner());
        if let Some((prev_target, dismissed_at, dismiss_pt)) = ld.take() {
            let mut now_pt = POINT { x: 0, y: 0 };
            unsafe {
                let _ = GetCursorPos(&mut now_pt);
            }
            let same_spot =
                (now_pt.x - dismiss_pt.x).abs() <= 40 && (now_pt.y - dismiss_pt.y).abs() <= 40;
            if prev_target == payload.target && dismissed_at.elapsed().as_millis() < 250 && same_spot
            {
                return;
            }
        }
    }

    open_taskbar_flyout_internal(
        &app,
        &payload.target,
        payload.trigger_rect,
        payload.position,
        payload.theme,
    );
}

#[tauri::command]
pub fn switch_taskbar_flyout_target(app: AppHandle, target: String) {
    cancel_flyout_idle_destroy();
    FLYOUT_OPENED_AT_MS.store(now_epoch_ms(), Ordering::SeqCst);
    let (trigger_rect, pos_str, theme_opt) = LAST_OPEN_CONTEXT
        .lock()
        .unwrap_or_else(|e| e.into_inner())
        .clone()
        .unwrap_or((None, "bottom".to_string(), None));

    FLYOUT_OPEN.store(true, Ordering::SeqCst);
    *ACTIVE_TARGET.lock().unwrap_or_else(|e| e.into_inner()) = target.clone();
    crate::native_flyout::set_app_handle(&app);
    let trig_xywh = trigger_rect.map(|t| (t.x, t.y, t.width, t.height));
    crate::native_flyout::open_native_flyout(
        &target,
        trig_xywh,
        Some(&pos_str),
        theme_opt.as_deref(),
    );
}

#[allow(dead_code)]
fn clamp_flyout_resize_height(height: f64, default_h: f64) -> f64 {
    if height.is_finite() {
        height.clamp(160.0, 760.0).round()
    } else {
        default_h
    }
}

#[tauri::command]
pub fn resize_taskbar_flyout(app: AppHandle, _height: f64) {
    crate::native_flyout::set_app_handle(&app);
    crate::native_flyout::notify_flyout_state_changed();
}

#[tauri::command]
pub fn close_taskbar_flyout() {
    hide_taskbar_flyout();
}

#[tauri::command]
pub fn is_taskbar_flyout_open() -> bool {
    crate::native_flyout::is_native_flyout_open()
}

#[cfg(test)]
mod tests {
    use super::*;

    static TEST_LOCK: Mutex<()> = Mutex::new(());

    struct FlyoutStateGuard {
        ready: bool,
        open: bool,
        opened_at_ms: u64,
        target: String,
        open_context: Option<(Option<FlyoutTriggerRect>, String, Option<String>)>,
    }

    impl Drop for FlyoutStateGuard {
        fn drop(&mut self) {
            FLYOUT_READY.store(self.ready, Ordering::SeqCst);
            FLYOUT_OPEN.store(self.open, Ordering::SeqCst);
            FLYOUT_OPENED_AT_MS.store(self.opened_at_ms, Ordering::SeqCst);
            *ACTIVE_TARGET.lock().unwrap_or_else(|e| e.into_inner()) = self.target.clone();
            *LAST_OPEN_CONTEXT.lock().unwrap_or_else(|e| e.into_inner()) =
                self.open_context.clone();
        }
    }

    #[test]
    fn test_get_flyout_dimensions_for_target() {
        assert_eq!(get_flyout_dimensions_for_target("start"), (600.0, 640.0));
        assert_eq!(get_flyout_dimensions_for_target("search"), (740.0, 700.0));
        assert_eq!(get_flyout_dimensions_for_target("tray"), (260.0, 300.0));
        let expected_qs_height = if crate::media_lyrics_store::get_current_media()
            .title
            .trim()
            .is_empty()
        {
            374.0
        } else {
            548.0
        };
        assert_eq!(
            get_flyout_dimensions_for_target("quickSettings"),
            (400.0, expected_qs_height)
        );
        assert_eq!(
            get_flyout_dimensions_for_target("quicksettings"),
            (400.0, expected_qs_height)
        );
        assert_eq!(get_flyout_dimensions_for_target("volume"), (400.0, 540.0));
        assert_eq!(
            get_flyout_dimensions_for_target("notificationsCalendar"),
            (392.0, 616.0)
        );
        assert_eq!(get_flyout_dimensions_for_target("unknown"), (400.0, 500.0));
    }

    #[test]
    fn test_get_taskbar_flyout_state_sets_ready_and_returns_fields() {
        let _lock = TEST_LOCK.lock().unwrap_or_else(|e| e.into_inner());
        let _restore = FlyoutStateGuard {
            ready: FLYOUT_READY.load(Ordering::SeqCst),
            open: FLYOUT_OPEN.load(Ordering::SeqCst),
            opened_at_ms: FLYOUT_OPENED_AT_MS.load(Ordering::SeqCst),
            target: ACTIVE_TARGET
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .clone(),
            open_context: LAST_OPEN_CONTEXT
                .lock()
                .unwrap_or_else(|e| e.into_inner())
                .clone(),
        };

        FLYOUT_READY.store(false, Ordering::SeqCst);
        FLYOUT_OPEN.store(false, Ordering::SeqCst);
        ACTIVE_TARGET
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .clear();
        *LAST_OPEN_CONTEXT.lock().unwrap_or_else(|e| e.into_inner()) = None;

        let default_state = get_taskbar_flyout_state();
        assert!(FLYOUT_READY.load(Ordering::SeqCst));
        assert_eq!(default_state.get("isOpen"), Some(&serde_json::json!(false)));
        assert_eq!(
            default_state.get("target"),
            Some(&serde_json::json!("volume"))
        );
        let (hint_glass, _) = crate::window_backdrop::get_shared_theme_hint();
        let expected_default_theme = if hint_glass { "liquid" } else { "solid" };
        assert_eq!(
            default_state.get("theme"),
            Some(&serde_json::json!(expected_default_theme))
        );

        FLYOUT_READY.store(false, Ordering::SeqCst);
        FLYOUT_OPEN.store(true, Ordering::SeqCst);
        *ACTIVE_TARGET.lock().unwrap_or_else(|e| e.into_inner()) = "quickSettings".to_string();
        *LAST_OPEN_CONTEXT.lock().unwrap_or_else(|e| e.into_inner()) =
            Some((None, "bottom".to_string(), Some("liquid".to_string())));

        let active_state = get_taskbar_flyout_state();
        assert!(FLYOUT_READY.load(Ordering::SeqCst));
        assert_eq!(active_state.get("isOpen"), Some(&serde_json::json!(true)));
        assert_eq!(
            active_state.get("target"),
            Some(&serde_json::json!("quickSettings"))
        );
        assert_eq!(
            active_state.get("theme"),
            Some(&serde_json::json!("liquid"))
        );
    }

    #[test]
    fn test_calculate_anchored_position_in_bounds_all_edges_and_clamping() {
        let bounds = WorkAreaBounds {
            left: 0.0,
            top: 0.0,
            right: 1920.0,
            bottom: 1040.0,
        };

        assert_eq!(
            calculate_anchored_position_in_bounds(
                "bottom",
                400.0,
                500.0,
                Some(LogicalRect {
                    x: 940.0,
                    y: 980.0,
                    width: 40.0,
                    height: 48.0,
                }),
                bounds,
            ),
            (760.0, 468.0)
        );
        assert_eq!(
            calculate_anchored_position_in_bounds(
                "top",
                400.0,
                500.0,
                Some(LogicalRect {
                    x: 940.0,
                    y: 8.0,
                    width: 40.0,
                    height: 48.0,
                }),
                bounds,
            ),
            (760.0, 68.0)
        );
        assert_eq!(
            calculate_anchored_position_in_bounds(
                "left",
                400.0,
                500.0,
                Some(LogicalRect {
                    x: 8.0,
                    y: 500.0,
                    width: 48.0,
                    height: 40.0,
                }),
                bounds,
            ),
            (68.0, 270.0)
        );
        assert_eq!(
            calculate_anchored_position_in_bounds(
                "right",
                400.0,
                500.0,
                Some(LogicalRect {
                    x: 1860.0,
                    y: 500.0,
                    width: 48.0,
                    height: 40.0,
                }),
                bounds,
            ),
            (1448.0, 270.0)
        );

        // Fallback positioning without a trigger rect
        assert_eq!(
            calculate_anchored_position_in_bounds("bottom", 400.0, 500.0, None, bounds),
            (760.0, 528.0)
        );
        assert_eq!(
            calculate_anchored_position_in_bounds("top", 400.0, 500.0, None, bounds),
            (760.0, 12.0)
        );
        assert_eq!(
            calculate_anchored_position_in_bounds("left", 400.0, 500.0, None, bounds),
            (12.0, 270.0)
        );
        assert_eq!(
            calculate_anchored_position_in_bounds("right", 400.0, 500.0, None, bounds),
            (1508.0, 270.0)
        );

        // Clamping on secondary monitor with negative X coordinates
        let left_mon = WorkAreaBounds {
            left: -1920.0,
            top: 0.0,
            right: 0.0,
            bottom: 1080.0,
        };
        assert_eq!(
            calculate_anchored_position_in_bounds(
                "bottom",
                400.0,
                500.0,
                Some(LogicalRect {
                    x: -1918.0,
                    y: 1020.0,
                    width: 36.0,
                    height: 48.0,
                }),
                left_mon,
            ),
            (-1908.0, 508.0)
        );
        assert_eq!(
            calculate_anchored_position_in_bounds(
                "bottom",
                400.0,
                500.0,
                Some(LogicalRect {
                    x: -20.0,
                    y: 1020.0,
                    width: 20.0,
                    height: 48.0,
                }),
                left_mon,
            ),
            (-412.0, 508.0)
        );
        assert_eq!(
            calculate_anchored_position_in_bounds(
                "top",
                400.0,
                500.0,
                Some(LogicalRect {
                    x: -1000.0,
                    y: 900.0,
                    width: 40.0,
                    height: 48.0,
                }),
                left_mon,
            ),
            (-1180.0, 568.0)
        );
        assert_eq!(
            calculate_anchored_position_in_bounds(
                "bottom",
                400.0,
                500.0,
                Some(LogicalRect {
                    x: -1000.0,
                    y: 100.0,
                    width: 40.0,
                    height: 48.0,
                }),
                left_mon,
            ),
            (-1180.0, 12.0)
        );

        // Narrow/short monitor narrower than flyout + 2*margin keeps left/top margin pinned
        let tiny_mon = WorkAreaBounds {
            left: 0.0,
            top: 0.0,
            right: 360.0,
            bottom: 420.0,
        };
        assert_eq!(
            calculate_anchored_position_in_bounds("bottom", 400.0, 500.0, None, tiny_mon),
            (12.0, 12.0)
        );
        assert_eq!(
            get_flyout_dimensions_for_target("notificationscalendar"),
            get_flyout_dimensions_for_target("notificationsCalendar")
        );
    }

    #[test]
    fn test_compute_anchor_origin_from_logical_clamping_and_edges() {
        let centered_trig = LogicalRect {
            x: 940.0,
            y: 980.0,
            width: 40.0,
            height: 40.0,
        };
        assert_eq!(
            compute_anchor_origin_from_logical("bottom", 760.0, 468.0, 400.0, 500.0, centered_trig),
            (200.0, 500.0)
        );
        assert_eq!(
            compute_anchor_origin_from_logical("top", 760.0, 60.0, 400.0, 500.0, centered_trig),
            (200.0, 0.0)
        );
        assert_eq!(
            compute_anchor_origin_from_logical("left", 60.0, 750.0, 400.0, 500.0, centered_trig),
            (0.0, 250.0)
        );
        assert_eq!(
            compute_anchor_origin_from_logical("right", 500.0, 750.0, 400.0, 500.0, centered_trig),
            (400.0, 250.0)
        );

        // Extreme triggers clamp within [24.0, dim - 24.0]
        assert_eq!(
            compute_anchor_origin_from_logical(
                "bottom",
                100.0,
                100.0,
                400.0,
                500.0,
                LogicalRect {
                    x: 90.0,
                    y: 90.0,
                    width: 10.0,
                    height: 10.0,
                },
            ),
            (24.0, 500.0)
        );
        assert_eq!(
            compute_anchor_origin_from_logical(
                "left",
                100.0,
                100.0,
                400.0,
                500.0,
                LogicalRect {
                    x: 90.0,
                    y: 800.0,
                    width: 10.0,
                    height: 10.0,
                },
            ),
            (0.0, 476.0)
        );
    }

    #[test]
    fn test_resolve_theme_str_and_clamp_resize_height() {
        assert_eq!(resolve_theme_str(Some("liquid")), "liquid");
        assert_eq!(resolve_theme_str(Some("solid")), "solid");
        assert_eq!(resolve_theme_str(Some("anything")), "solid");
        let (hint_glass, _) = crate::window_backdrop::get_shared_theme_hint();
        assert_eq!(
            resolve_theme_str(None),
            if hint_glass { "liquid" } else { "solid" }
        );

        assert_eq!(clamp_flyout_resize_height(100.0, 540.0), 160.0);
        assert_eq!(clamp_flyout_resize_height(900.0, 540.0), 760.0);
        assert_eq!(clamp_flyout_resize_height(412.6, 540.0), 413.0);
        assert_eq!(clamp_flyout_resize_height(f64::NAN, 540.0), 540.0);
        assert_eq!(clamp_flyout_resize_height(f64::INFINITY, 374.0), 374.0);
    }

    #[test]
    fn test_cancel_flyout_idle_destroy_invalidates_generation() {
        FLYOUT_OPEN.store(false, Ordering::SeqCst);
        FLYOUT_CREATING.store(false, Ordering::SeqCst);
        let gen = FLYOUT_IDLE_GEN.fetch_add(1, Ordering::SeqCst) + 1;
        assert!(!should_abort_idle_destroy(gen));

        cancel_flyout_idle_destroy();
        assert!(should_abort_idle_destroy(gen));
    }

    #[test]
    fn test_compute_flyout_placement_175_dpi_clamps_to_work_area() {
        // 1920x1080 laptop @ 175% DPI => ~1097x617 logical work area; 740x700 must clamp safely
        let work_rect = RECT {
            left: 0,
            top: 0,
            right: 1920,
            bottom: 1080,
        };
        let trigger = FlyoutTriggerRect {
            x: 100.0,
            y: 8.0,
            width: 36.0,
            height: 36.0,
        };
        let placed = compute_flyout_placement_in_phys_work(
            "bottom",
            740.0,
            700.0,
            work_rect,
            0.0,
            1000.0,
            1.75,
            Some(&trigger),
        );
        assert!(placed.phys_w <= 1920, "phys_w {} exceeded 1920", placed.phys_w);
        assert!(placed.phys_h <= 1080, "phys_h {} exceeded 1080", placed.phys_h);
        assert!(placed.phys_x >= 0, "phys_x {} went negative", placed.phys_x);
        assert!(placed.phys_y >= 0, "phys_y {} went negative", placed.phys_y);
        assert_eq!(placed.nav_scale, 1.75);
    }
}
