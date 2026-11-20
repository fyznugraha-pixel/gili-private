use crate::native_d2d::{
    BackdropStyle, D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign, TextStyle,
};
use crate::widget_state::AppearanceWidgetState;

use super::apps::DockAppItem;
use super::config::NavbarConfigData;
use super::layout::DockLayout;

fn hex_is_light(hex: &str) -> bool {
    Rgba::from_hex(hex, 1.0).is_some_and(|c| c.perceived_luminance() > 0.65)
}

fn ts(size: f32, bold: bool, color: Rgba, align: TextAlign) -> TextStyle<'static> {
    TextStyle { font_family: "Segoe UI", font_size: size, bold, color, align, ellipsis: true }
}

pub fn render_dock(
    surface: &mut D2dCompositionSurface,
    cfg: &NavbarConfigData,
    notch_app: &AppearanceWidgetState,
    layout: &DockLayout,
    apps: &[DockAppItem],
    hover_pos: Option<(f32, f32)>,
) {
    let custom_hex = cfg.custom_color.as_deref().filter(|s| !s.is_empty());
    let is_light = match cfg.style.as_str() {
        "light" => true,
        "followNotch" => notch_app.is_light_mode,
        _ => custom_hex.is_some_and(hex_is_light),
    };
    let is_translucent = match cfg.style.as_str() {
        "liquid" => true,
        "followNotch" => notch_app.theme_mode != "solid" || notch_app.opacity < 0.98,
        _ => cfg.opacity < 0.98 || cfg.blur > 1.0,
    };
    let alpha = if cfg.style == "followNotch" { notch_app.opacity } else { cfg.opacity }.clamp(0.15, 1.0);
    let backdrop = if !is_translucent {
        BackdropStyle::Solid
    } else if alpha < 0.66 {
        BackdropStyle::Clear
    } else {
        BackdropStyle::Glass
    };
    surface.set_backdrop_style(backdrop, layout.corner_radius, true);
    surface.begin_draw();

    let dr = layout.dock_rect;
    let accent = Rgba::from_hex(&cfg.accent, 1.0).unwrap_or_else(|| Rgba::from_rgb8(56, 130, 246, 1.0));
    let fg = if is_light { Rgba::from_rgb8(24, 24, 27, 1.0) } else { Rgba::WHITE };
    let border = if is_light { Rgba::BLACK.with_alpha(0.12) } else { Rgba::WHITE.with_alpha(if is_translucent { 0.20 } else { 0.10 }) };
    let fill = if let Some(c) = custom_hex.and_then(|h| Rgba::from_hex(h, if is_translucent { alpha * 0.72 } else { 1.0 })) {
        c
    } else if is_light {
        Rgba::from_rgb8(245, 245, 248, if is_translucent { (alpha * 0.65).max(0.32) } else { 0.98 })
    } else {
        Rgba::from_rgb8(10, 10, 14, if is_translucent { (alpha * 0.68).max(0.28) } else { 0.96 })
    };
    surface.draw_rounded_rect(dr, layout.corner_radius, Some(fill), Some((border, 1.0)));

    let hovered = |r: RectF| hover_pos.is_some_and(|(x, y)| r.contains(x, y));
    let hover_bg = fg.with_alpha(0.10);

    // Left/Top Start, Search, Task View
    if hovered(layout.start_rect) { surface.draw_rounded_rect(layout.start_rect, 12.0, Some(hover_bg), None); }
    draw_windows_start_glyph(surface, layout.start_rect);

    if let Some(sr) = layout.search_rect {
        if hovered(sr) { surface.draw_rounded_rect(sr, 12.0, Some(hover_bg), None); }
        let ic = RectF::new(sr.x + (sr.w - 17.0) * 0.5, sr.y + (sr.h - 17.0) * 0.5, 17.0, 17.0);
        surface.draw_lucide_icon(LucideIcon::Search, ic, fg.with_alpha(if hovered(sr) { 1.0 } else { 0.75 }), 1.8);
    }
    if let Some(tr) = layout.task_view_rect {
        if hovered(tr) { surface.draw_rounded_rect(tr, 12.0, Some(hover_bg), None); }
        draw_task_view_glyph(surface, tr, fg.with_alpha(if hovered(tr) { 1.0 } else { 0.75 }));
    }

    let div_col = fg.with_alpha(0.14);
    for d in [layout.divider1, layout.divider2].into_iter().flatten() {
        surface.draw_rounded_rect(d, 0.5, Some(div_col), None);
    }

    // Center Pinned & Running Apps
    for &(r, idx) in &layout.app_rects {
        let Some(app) = apps.get(idx) else { continue };
        if app.is_active || hovered(r) {
            surface.draw_rounded_rect(r, 12.0, Some(fg.with_alpha(if app.is_active { 0.11 } else { 0.08 })), None);
        }
        let icon_r = r.inset(8.0, 8.0);
        let drawn = app.icon_base64.as_deref().filter(|s| !s.is_empty())
            .is_some_and(|b64| surface.draw_cached_image_rounded(&app.icon_key, b64, icon_r, 6.0).is_some());
        if !drawn {
            surface.draw_rounded_rect(icon_r, 7.0, Some(app.monogram_color), None);
            let ch = app.name.chars().next().unwrap_or('A').to_ascii_uppercase().to_string();
            surface.draw_text(&ch, icon_r, &ts(12.0, true, Rgba::WHITE, TextAlign::Center));
        }
        if app.is_active || app.is_running {
            let (pw, ph) = if app.is_active { (12.0, 2.5) } else { (5.0, 2.5) };
            let col = if app.is_active { accent } else { fg.with_alpha(0.65) };
            let pill = match layout.position.as_str() {
                "top" => RectF::new(r.x + (r.w - pw) * 0.5, r.y + 1.5, pw, ph),
                "left" => RectF::new(r.x + 1.5, r.y + (r.h - pw) * 0.5, ph, pw),
                "right" => RectF::new(r.x + r.w - ph - 1.5, r.y + (r.h - pw) * 0.5, ph, pw),
                _ => RectF::new(r.x + (r.w - pw) * 0.5, r.y + r.h - ph - 1.5, pw, ph),
            };
            surface.draw_rounded_rect(pill, 1.25, Some(col), None);
        }
    }

    // Right/Bottom System Tray Group
    if let Some(tr) = layout.tray_rect {
        if hovered(tr) { surface.draw_rounded_rect(tr, 10.0, Some(hover_bg), None); }
        let icon = match layout.position.as_str() {
            "top" => LucideIcon::ChevronDown,
            "left" => LucideIcon::ChevronRight,
            "right" => LucideIcon::ChevronLeft,
            _ => LucideIcon::ChevronUp,
        };
        let ir = RectF::new(tr.x + (tr.w - 14.0) * 0.5, tr.y + (tr.h - 14.0) * 0.5, 14.0, 14.0);
        surface.draw_lucide_icon(icon, ir, fg.with_alpha(if hovered(tr) { 1.0 } else { 0.72 }), 2.0);
    }
    if let Some(sr) = layout.sys_icons_rect {
        if hovered(sr) { surface.draw_rounded_rect(sr, 10.0, Some(hover_bg), None); }
        let col = fg.with_alpha(if hovered(sr) { 1.0 } else { 0.78 });
        if layout.is_vertical {
            surface.draw_lucide_icon(LucideIcon::Wifi, RectF::new(sr.x + (sr.w - 14.0) * 0.5, sr.y + 3.0, 14.0, 14.0), col, 1.8);
            surface.draw_lucide_icon(LucideIcon::Sliders, RectF::new(sr.x + (sr.w - 14.0) * 0.5, sr.y + sr.h - 17.0, 14.0, 14.0), col, 1.8);
        } else {
            let cy = sr.y + (sr.h - 14.0) * 0.5;
            surface.draw_lucide_icon(LucideIcon::Wifi, RectF::new(sr.x + 7.0, cy, 14.0, 14.0), col, 1.8);
            surface.draw_lucide_icon(LucideIcon::Sliders, RectF::new(sr.x + sr.w - 21.0, cy, 14.0, 14.0), col, 1.8);
        }
    }
    if let Some(vr) = layout.volume_rect {
        if hovered(vr) { surface.draw_rounded_rect(vr, 10.0, Some(hover_bg), None); }
        let col = fg.with_alpha(if hovered(vr) { 1.0 } else { 0.80 });
        let v_icon = if layout.volume_muted || layout.volume_pct == 0 { LucideIcon::VolumeX } else { LucideIcon::Volume2 };
        let pct_txt = format!("{}%", layout.volume_pct);
        if layout.is_vertical {
            surface.draw_lucide_icon(v_icon, RectF::new(vr.x + (vr.w - 14.0) * 0.5, vr.y + 3.0, 14.0, 14.0), col, 1.8);
            surface.draw_text(&pct_txt, RectF::new(vr.x, vr.y + 18.0, vr.w, 14.0), &ts(9.5, true, col, TextAlign::Center));
        } else {
            surface.draw_lucide_icon(v_icon, RectF::new(vr.x + 6.0, vr.y + (vr.h - 14.0) * 0.5, 14.0, 14.0), col, 1.8);
            surface.draw_text(&pct_txt, RectF::new(vr.x + 22.0, vr.y, (vr.w - 26.0).max(16.0), vr.h), &ts(11.0, true, col, TextAlign::Left));
        }
    }
    if let Some(cr) = layout.clock_rect {
        if hovered(cr) { surface.draw_rounded_rect(cr, 10.0, Some(hover_bg), None); }
        if layout.is_vertical {
            surface.draw_text(&layout.time_text, RectF::new(cr.x + 1.0, cr.y + 4.0, cr.w - 2.0, 14.0), &ts(10.5, true, fg, TextAlign::Center));
            if let Some((chg, pct)) = layout.battery {
                surface.draw_battery_capsule(cr.x + (cr.w - 20.5) * 0.5, cr.y + 22.0, pct, chg, is_light);
            }
        } else {
            let bat_w = if layout.battery.is_some() { 24.0 } else { 0.0 };
            surface.draw_text(&layout.time_text, RectF::new(cr.x + 4.0, cr.y + 3.0, (cr.w - 10.0 - bat_w).max(24.0), 16.0), &ts(11.5, true, fg, TextAlign::Right));
            if let Some((chg, pct)) = layout.battery {
                surface.draw_battery_capsule(cr.x + cr.w - 26.5, cr.y + 6.5, pct, chg, is_light);
            }
            surface.draw_text(&layout.date_text, RectF::new(cr.x + 4.0, cr.y + 19.0, cr.w - 10.0, 14.0), &ts(9.5, false, fg.with_alpha(0.72), TextAlign::Right));
        }
        if layout.unread_notifs > 0 {
            surface.draw_rounded_rect(RectF::new(cr.x + cr.w - 7.0, cr.y + 3.0, 5.0, 5.0), 2.5, Some(Rgba::from_rgb8(56, 130, 246, 1.0)), None);
        }
    }
    let _ = surface.end_draw();
}

fn draw_windows_start_glyph(surface: &D2dCompositionSurface, rect: RectF) {
    let win_blue = Rgba::from_rgb8(76, 194, 255, 1.0);
    let (ox, oy) = (rect.x + (rect.w - 16.0) * 0.5, rect.y + (rect.h - 16.0) * 0.5);
    for (cx, cy) in [(0.0, 0.0), (9.0, 0.0), (0.0, 9.0), (9.0, 9.0)] {
        surface.draw_rounded_rect(RectF::new(ox + cx, oy + cy, 7.0, 7.0), 1.5, Some(win_blue), None);
    }
}

fn draw_task_view_glyph(surface: &D2dCompositionSurface, rect: RectF, color: Rgba) {
    let (ox, oy) = (rect.x + (rect.w - 16.0) * 0.5, rect.y + (rect.h - 14.0) * 0.5);
    surface.draw_rounded_rect(RectF::new(ox + 5.0, oy, 11.0, 9.0), 2.0, None, Some((color.with_alpha(color.a * 0.65), 1.4)));
    surface.draw_rounded_rect(RectF::new(ox, oy + 4.0, 11.0, 9.0), 2.0, None, Some((color, 1.6)));
}
