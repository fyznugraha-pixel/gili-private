use crate::media_lyrics_store::{LyricsPayload, MediaPayload};
use crate::native_d2d::{D2dCompositionSurface, MonitorRectInfo};
use crate::system_monitor::SystemMetrics;
use crate::widget_state::WidgetStateSnapshot;

use super::geometry::{compute_surface_metrics, NotchAnchorPos, NotchShape, NotchSurfaceMetrics};
use super::slots::measure_idle_width;

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum NotchVariant {
    Compact,
    Idle,
    Media,
    LyricsIdle,
    Expanded(String),
}

pub fn resolve_notch_state(
    snap: &WidgetStateSnapshot,
    media: &MediaPayload,
    lyrics: Option<&LyricsPayload>,
    expanded: bool,
    active_tab: &str,
    compact_idle: bool,
) -> NotchVariant {
    if expanded {
        return NotchVariant::Expanded(active_tab.to_string());
    }
    let has_media = !media.title.trim().is_empty();
    if has_media {
        let has_synced = lyrics.is_some_and(|l| l.synced && !l.lines.is_empty() && media.is_playing);
        if has_synced {
            return NotchVariant::LyricsIdle;
        }
        return NotchVariant::Media;
    }
    if compact_idle || snap.appearance.auto_compact {
        return NotchVariant::Compact;
    }
    NotchVariant::Idle
}

pub fn idle_height_for(size: &str) -> f32 {
    match size {
        "compact" => 28.0,
        "large" => 36.0,
        _ => 32.0,
    }
}

pub fn media_idle_height_for(idle_size: &str, font_size: &str) -> f32 {
    if idle_size == "large" || font_size == "large" {
        54.0
    } else if idle_size == "compact" {
        44.0
    } else {
        48.0
    }
}

pub fn expanded_dims(tab: &str, tab_size: &str, is_bottom: bool) -> (f32, f32) {
    let w = match tab_size {
        "compact" => 652.0,
        "large" => 740.0,
        _ => 680.0,
    };
    let mult: f32 = if tab_size == "large" { 1.06 } else { 1.0 };
    let base_h: f32 = match tab {
        "ai_chat" => if is_bottom { 440.0 } else { 430.0 },
        "notif_center" => if is_bottom { 400.0 } else { 376.0 },
        _ => if is_bottom { 330.0 } else { 292.0 },
    };
    (w, (base_h * mult).round())
}

#[allow(clippy::too_many_arguments)]
pub fn compute_variant_metrics(
    surface: Option<&D2dCompositionSurface>,
    snap: &WidgetStateSnapshot,
    media: &MediaPayload,
    sys: &SystemMetrics,
    battery: Option<(bool, u8)>,
    cam: bool,
    mic: bool,
    variant: &NotchVariant,
) -> NotchSurfaceMetrics {
    let app = &snap.appearance;
    let pos = NotchAnchorPos::parse(&app.position);
    let shape = NotchShape::parse(&app.shape);
    let ears_on = app.ears && shape == NotchShape::Notch;
    let idle_h = idle_height_for(&app.idle_size);
    let idle_mult: f32 = match app.idle_size.as_str() { "compact" => 0.88, "large" => 1.15, _ => 1.0 };

    let (w, h, re, rb, rt) = match variant {
        NotchVariant::Compact => {
            let ch = (7.0 * (idle_h / 32.0)).round();
            let cw = (52.0 * idle_mult).round();
            let (w, h) = if pos.is_side_center() { (ch, cw) } else { (cw, ch) };
            (w, h, 0.0, 4.0, 4.0)
        }
        NotchVariant::Idle => {
            let w = if pos.is_side_center() {
                match app.idle_size.as_str() { "compact" => 64.0, "large" => 80.0, _ => 72.0 }
            } else if let Some(s) = surface {
                measure_idle_width(s, snap, sys, battery, cam, mic)
            } else {
                200.0
            };
            let h = if pos.is_side_center() { (86.0 * (idle_h / 32.0)).round() } else { idle_h };
            let rb = if h >= 36.0 { 14.0 } else { 12.0 };
            let isl_r = if pos.is_side_center() { (w.min(h) * 0.5).min(18.0) } else { h * 0.5 };
            (w, h, if ears_on { 14.0 } else { 0.0 }, if shape == NotchShape::Island { isl_r } else { rb }, isl_r)
        }
        NotchVariant::Media | NotchVariant::LyricsIdle => {
            let h = media_idle_height_for(&app.idle_size, &app.font_size);
            let title_len = media.title.chars().count() as f32;
            let base_w = if matches!(variant, NotchVariant::LyricsIdle) { 310.0 } else { 220.0 + (title_len * 6.2).min(90.0) };
            let w = (base_w * idle_mult).clamp(240.0, 380.0);
            let isl_r = h * 0.5;
            (w, h, if ears_on { 14.0 } else { 0.0 }, if shape == NotchShape::Island { isl_r } else { 16.0 }, isl_r)
        }
        NotchVariant::Expanded(tab) => {
            let (w, h) = expanded_dims(tab, &app.tab_size, pos.is_bottom());
            (w, h, if ears_on { 24.0 } else { 0.0 }, 32.0, 32.0)
        }
    };
    compute_surface_metrics(w, h, re, rb, rt, shape, pos)
}

pub fn compute_window_placement(
    mon: &MonitorRectInfo, m: &NotchSurfaceMetrics, top_offset: f32,
) -> (i32, i32, u32, u32) {
    let sf = if mon.scale_factor > 0.0 { mon.scale_factor } else { 1.0 };
    let phys_w = (m.total_w * sf).round().max(1.0) as i32;
    let phys_h = (m.total_h * sf).round().max(1.0) as i32;
    let margin = if m.is_island { (top_offset.clamp(4.0, 24.0) * sf).round() as i32 } else { 0 };
    let edge_x = (16.0 * sf).round() as i32;

    let x = if m.pos.is_left() {
        mon.x + if m.is_island && !m.pos.is_side_center() { edge_x } else { margin }
    } else if m.pos.is_right() {
        mon.x + mon.width - phys_w - if m.is_island && !m.pos.is_side_center() { edge_x } else { margin }
    } else {
        mon.x + (mon.width - phys_w) / 2
    };
    let y = if m.pos.is_side_center() {
        mon.y + (mon.height - phys_h) / 2
    } else if m.pos.is_bottom() {
        mon.y + mon.height - phys_h - margin
    } else {
        mon.y + margin
    };
    (x, y, phys_w as u32, phys_h as u32)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn expanded_dims_and_placement_match_spec() {
        assert_eq!(expanded_dims("quick_control", "default", false), (680.0, 292.0));
        assert_eq!(expanded_dims("notif_center", "default", false), (680.0, 376.0));
        assert_eq!(expanded_dims("ai_chat", "default", false), (680.0, 430.0));
        assert_eq!(expanded_dims("ai_chat", "default", true), (680.0, 440.0));
        let mon = MonitorRectInfo {
            id: "D1".into(), name: "D1".into(), x: 0, y: 0, width: 1920, height: 1080,
            work_x: 0, work_y: 0, work_width: 1920, work_height: 1032,
            dpi: 96.0, scale_factor: 1.0, is_primary: true,
        };
        let m = compute_surface_metrics(200.0, 32.0, 14.0, 12.0, 0.0, NotchShape::Notch, NotchAnchorPos::Top);
        assert_eq!(compute_window_placement(&mon, &m, 8.0), ((1920 - 228) / 2, 0, 228, 32));
        let isl = compute_surface_metrics(200.0, 32.0, 0.0, 16.0, 16.0, NotchShape::Island, NotchAnchorPos::Bottom);
        assert_eq!(compute_window_placement(&mon, &isl, 10.0), ((1920 - 200) / 2, 1080 - 32 - 10, 200, 32));
    }
}
