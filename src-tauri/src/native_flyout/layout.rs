use crate::native_d2d::{resolve_monitor_by_id, MonitorRectInfo};

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct FlyoutPlacement {
    pub phys_x: i32,
    pub phys_y: i32,
    pub phys_w: u32,
    pub phys_h: u32,
    pub logical_w: f32,
    pub logical_h: f32,
    pub dpi: f32,
    pub scale: f32,
}

pub fn normalize_flyout_target(raw: &str) -> &'static str {
    match raw.trim().to_ascii_lowercase().as_str() {
        "start" => "start",
        "search" => "search",
        "quicksettings" | "quick_settings" | "quick-settings" => "quicksettings",
        "volume" | "volume_mixer" | "sound" | "mixer" => "volume",
        "notificationscalendar" | "notifications_calendar" | "notifications" | "calendar" => {
            "notificationscalendar"
        }
        "tray" | "tray_overflow" => "tray",
        _ => "start",
    }
}

pub fn flyout_dimensions(target: &str) -> (f32, f32) {
    match normalize_flyout_target(target) {
        "start" => (540.0, 540.0),
        "search" => (540.0, 480.0),
        "quicksettings" => (380.0, 440.0),
        "volume" => (360.0, 480.0),
        "notificationscalendar" => (380.0, 540.0),
        "tray" => (320.0, 280.0),
        _ => (380.0, 440.0),
    }
}

pub fn resolve_monitor_for_trigger<'a>(
    monitors: &'a [MonitorRectInfo],
    trigger_xywh: Option<(f64, f64, f64, f64)>,
) -> Option<&'a MonitorRectInfo> {
    if let Some((tx, ty, tw, th)) = trigger_xywh {
        let cx = (tx + tw * 0.5).round() as i32;
        let cy = (ty + th * 0.5).round() as i32;
        if let Some(found) = monitors
            .iter()
            .find(|m| cx >= m.x && cx < m.x + m.width && cy >= m.y && cy < m.y + m.height)
        {
            return Some(found);
        }
    }
    resolve_monitor_by_id(monitors, None)
}

pub fn compute_flyout_placement(
    monitors: &[MonitorRectInfo],
    trigger_xywh: Option<(f64, f64, f64, f64)>,
    position: &str,
    desired_w: f32,
    desired_h: f32,
) -> FlyoutPlacement {
    let fallback = MonitorRectInfo {
        id: "default".into(),
        name: "default".into(),
        x: 0,
        y: 0,
        width: 1920,
        height: 1080,
        work_x: 0,
        work_y: 0,
        work_width: 1920,
        work_height: 1032,
        dpi: 96.0,
        scale_factor: 1.0,
        is_primary: true,
    };
    let mon = resolve_monitor_for_trigger(monitors, trigger_xywh).unwrap_or(&fallback);
    let scale = if mon.dpi > 0.0 { (mon.dpi / 96.0).max(1.0) } else { 1.0 };

    let wl = mon.work_x as f32 / scale;
    let wt = mon.work_y as f32 / scale;
    let wr = (mon.work_x + mon.work_width) as f32 / scale;
    let wb = (mon.work_y + mon.work_height) as f32 / scale;

    let margin = 12.0f32;
    let max_w = (wr - wl - margin * 2.0).max(200.0);
    let max_h = (wb - wt - margin * 2.0).max(160.0);
    let w = desired_w.min(max_w).round();
    let h = desired_h.min(max_h).round();

    let trig = trigger_xywh.map(|(x, y, tw, th)| {
        (x as f32 / scale, y as f32 / scale, (tw as f32 / scale).max(1.0), (th as f32 / scale).max(1.0))
    });

    let (raw_x, raw_y) = match position.trim().to_ascii_lowercase().as_str() {
        "top" => match trig {
            Some((tx, ty, tw, th)) => (tx + (tw - w) * 0.5, ty + th + margin),
            None => ((wl + wr - w) * 0.5, wt + margin),
        },
        "left" => match trig {
            Some((tx, ty, tw, th)) => (tx + tw + margin, ty + (th - h) * 0.5),
            None => (wl + margin, (wt + wb - h) * 0.5),
        },
        "right" => match trig {
            Some((tx, ty, _tw, th)) => (tx - w - margin, ty + (th - h) * 0.5),
            None => (wr - w - margin, (wt + wb - h) * 0.5),
        },
        _ => match trig {
            Some((tx, ty, tw, _th)) => (tx + (tw - w) * 0.5, ty - h - margin),
            None => ((wl + wr - w) * 0.5, wb - h - margin),
        },
    };

    let min_x = wl + margin;
    let min_y = wt + margin;
    let clamp_max_x = (wr - w - margin).max(min_x);
    let clamp_max_y = (wb - h - margin).max(min_y);
    let lx = raw_x.clamp(min_x, clamp_max_x).round();
    let ly = raw_y.clamp(min_y, clamp_max_y).round();

    FlyoutPlacement {
        phys_x: (lx * scale).round() as i32,
        phys_y: (ly * scale).round() as i32,
        phys_w: (w * scale).round().max(1.0) as u32,
        phys_h: (h * scale).round().max(1.0) as u32,
        logical_w: w,
        logical_h: h,
        dpi: if mon.dpi > 0.0 { mon.dpi } else { 96.0 },
        scale,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn test_mon(id: &str, x: i32, primary: bool, dpi: f32) -> MonitorRectInfo {
        MonitorRectInfo {
            id: id.into(),
            name: id.into(),
            x,
            y: 0,
            width: 1920,
            height: 1080,
            work_x: x,
            work_y: 0,
            work_width: 1920,
            work_height: 1032,
            dpi,
            scale_factor: dpi / 96.0,
            is_primary: primary,
        }
    }

    #[test]
    fn target_normalization_and_dimensions_match_spec() {
        assert_eq!(normalize_flyout_target("quickSettings"), "quicksettings");
        assert_eq!(normalize_flyout_target("notificationsCalendar"), "notificationscalendar");
        assert_eq!(normalize_flyout_target("volume_mixer"), "volume");
        assert_eq!(flyout_dimensions("start"), (540.0, 540.0));
        assert_eq!(flyout_dimensions("search"), (540.0, 480.0));
        assert_eq!(flyout_dimensions("quicksettings"), (380.0, 440.0));
        assert_eq!(flyout_dimensions("volume"), (360.0, 480.0));
        assert_eq!(flyout_dimensions("notificationscalendar"), (380.0, 540.0));
        assert_eq!(flyout_dimensions("tray"), (320.0, 280.0));
    }

    #[test]
    fn multi_monitor_edge_anchor_and_clamping() {
        let mons = vec![test_mon("D1", 0, true, 96.0), test_mon("D2", 1920, false, 96.0)];
        // Secondary monitor bottom dock trigger near right edge -> clamps inside D2 work area
        let p_bot = compute_flyout_placement(&mons, Some((3760.0, 1020.0, 48.0, 44.0)), "bottom", 380.0, 540.0);
        assert_eq!(p_bot.phys_x, 1920 + 1920 - 380 - 12);
        assert_eq!(p_bot.phys_y, 1020 - 540 - 12);

        // Top dock trigger
        let p_top = compute_flyout_placement(&mons, Some((2500.0, 8.0, 40.0, 40.0)), "top", 540.0, 540.0);
        assert_eq!(p_top.phys_x, 2500 + 20 - 270);
        assert_eq!(p_top.phys_y, 8 + 40 + 12);

        // Left & right edges
        let p_left = compute_flyout_placement(&mons, Some((10.0, 400.0, 44.0, 44.0)), "left", 320.0, 280.0);
        assert_eq!(p_left.phys_x, 10 + 44 + 12);
        let p_right = compute_flyout_placement(&mons, Some((1860.0, 400.0, 44.0, 44.0)), "right", 320.0, 280.0);
        assert_eq!(p_right.phys_x, 1860 - 320 - 12);
    }
}
