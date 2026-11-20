use crate::native_d2d::{tab_lucide_icon, D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};

use super::super::slots::{format_header_datetime, local_clock_now, weather_icon_for_code};
use super::{hovered, ts, ExpandedDrawContext, HitAction, HitRegion, Palette};

pub fn section_title(tab_id: &str, lang: &str) -> &'static str {
    let en = lang.eq_ignore_ascii_case("en");
    match tab_id {
        "media_expanded" => if en { "Now Playing" } else { "Sedang Diputar" },
        "quick_control" => if en { "Control Center" } else { "Pusat Kontrol" },
        "ai_chat" => "AI Chat",
        "todo" => if en { "To-Do List" } else { "Daftar Tugas" },
        "drop_shelf" => if en { "File Shelf" } else { "Rak Berkas" },
        "clipboard" => if en { "Clipboard" } else { "Papan Klip" },
        "volume_mixer" => if en { "Volume Mixer" } else { "Mixer Volume" },
        "pomodoro" => "Pomodoro",
        "sys_monitor" => if en { "System Monitor" } else { "Monitor Sistem" },
        "mini_note" => if en { "Mini Note" } else { "Catatan Mini" },
        "water_reminder" => if en { "Water" } else { "Air" },
        "prayer_reminder" => if en { "Prayer" } else { "Sholat" },
        "notif_center" => if en { "Notifications" } else { "Notifikasi" },
        _ => if en { "Settings" } else { "Pengaturan" },
    }
}

pub(super) fn draw_header_and_dots(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    hits: &mut Vec<HitRegion>,
) {
    let bx = ctx.box_rect.x;
    let by = ctx.box_rect.y;
    let bw = ctx.box_rect.w;
    let bh = ctx.box_rect.h;
    let clock = local_clock_now();
    let sub_col = if pal.light { pal.sub } else { Rgba::from_rgb8(161, 161, 170, 1.0) };

    // Row 1: Top Status Bar (Battery | Date & Time | Weather + Privacy)
    match ctx.battery {
        Some((chg, pct)) if pct <= 100 => {
            surface.draw_battery_capsule(bx + 24.0, by + 16.0, pct, chg, pal.light);
            let txt_col = if chg || pct >= 80 {
                if pal.light { Rgba::from_rgb8(21, 128, 61, 1.0) } else { Rgba::from_rgb8(19, 255, 0, 1.0) }
            } else if pct <= 20 {
                if pal.light { Rgba::from_rgb8(225, 29, 72, 1.0) } else { Rgba::from_rgb8(255, 69, 58, 1.0) }
            } else if pal.light {
                pal.fg
            } else {
                Rgba::WHITE.with_alpha(0.85)
            };
            surface.draw_text(&format!("{pct}%"), RectF::new(bx + 49.0, by + 10.0, 46.0, 22.0), &ts(11.0, chg || pct >= 80, txt_col, TextAlign::Left, false));
        }
        _ => {
            let z_col = if pal.light { Rgba::from_rgb8(21, 128, 61, 1.0) } else { Rgba::from_rgb8(19, 255, 0, 1.0) };
            surface.draw_lucide_icon(LucideIcon::Zap, RectF::new(bx + 24.0, by + 15.5, 11.0, 11.0), z_col, 2.0);
            surface.draw_text("100%", RectF::new(bx + 39.0, by + 10.0, 44.0, 22.0), &ts(11.0, pal.light, z_col, TextAlign::Left, false));
        }
    }

    let dt_str = format_header_datetime(clock, &ctx.snap.language);
    surface.draw_text(&dt_str, RectF::new(bx + 110.0, by + 10.0, bw - 220.0, 22.0), &ts(11.0, false, sub_col, TextAlign::Center, false));

    let (cam, mic) = super::super::cached_privacy_status();
    let priv_w = if cam && mic { 16.0 } else if cam || mic { 8.0 } else { 0.0 };
    let temp_str = if ctx.snap.weather.temp_display.is_empty() { "28°C".to_string() } else { format!("{}C", ctx.snap.weather.temp_display) };
    let (w_icon, w_col) = weather_icon_for_code(ctx.snap.weather.weather_code, ctx.now_mins);
    let right_x = bx + bw - 24.0 - priv_w;
    surface.draw_text(&temp_str, RectF::new(right_x - 36.0, by + 10.0, 36.0, 22.0), &ts(11.0, false, sub_col, TextAlign::Right, false));
    surface.draw_lucide_icon(w_icon, RectF::new(right_x - 50.0, by + 15.0, 12.0, 12.0), w_col, 2.0);
    if cam {
        surface.draw_ellipse(bx + bw - 27.0 - if mic { 10.0 } else { 0.0 }, by + 21.0, 3.0, 3.0, Some(Rgba::from_rgb8(52, 199, 89, 1.0)), None);
    }
    if mic {
        surface.draw_ellipse(bx + bw - 27.0, by + 21.0, 3.0, 3.0, Some(Rgba::from_rgb8(255, 159, 10, 1.0)), None);
    }

    // Row 2: Title Bar (hidden on prayer_reminder & ai_chat where custom headers draw at y = by + 38)
    if ctx.active_tab != "prayer_reminder" && ctx.active_tab != "ai_chat" {
        let tabs = ctx.available_tabs;
        let cur_idx = tabs.iter().position(|t| t == ctx.active_tab);
        let is_music = ctx.active_tab == "media_expanded";
        let btn_bg = if is_music { Rgba::rgba(1.0, 1.0, 1.0, 0.12) } else { pal.pill_bg };
        let btn_hov = if is_music { Rgba::rgba(1.0, 1.0, 1.0, 0.22) } else { pal.pill_hover };
        let btn_border = if is_music { Some((Rgba::rgba(1.0, 1.0, 1.0, 0.20), 1.0)) } else { None };
        let icon_fg = if pal.light && !is_music { pal.fg } else { Rgba::from_rgb8(228, 228, 231, 1.0) };

        let prev_r = RectF::new(bx + 24.0, by + 38.0, 32.0, 32.0);
        let has_prev = cur_idx.is_some_and(|i| i > 0);
        let p_bg = if !has_prev { btn_bg.with_alpha(0.45) } else if hovered(ctx, prev_r) { btn_hov } else { btn_bg };
        surface.draw_rounded_rect(prev_r, 16.0, Some(p_bg), btn_border);
        surface.draw_lucide_icon(LucideIcon::ChevronLeft, prev_r.inset(8.0, 8.0), if has_prev { icon_fg } else { icon_fg.with_alpha(0.25) }, 2.0);
        if let Some(i) = cur_idx.filter(|&i| i > 0) {
            hits.push(HitRegion { rect: prev_r, action: HitAction::SwitchTab(tabs[i - 1].clone()), is_slider: false });
        }

        let bell_r = RectF::new(bx + 64.0, by + 38.0, 32.0, 32.0);
        let is_notif = ctx.active_tab == "notif_center";
        let b_bg = if is_notif { Rgba::from_rgb8(37, 99, 235, 1.0) } else if hovered(ctx, bell_r) { btn_hov } else { btn_bg };
        surface.draw_rounded_rect(bell_r, 16.0, Some(b_bg), if is_notif { None } else { btn_border });
        surface.draw_lucide_icon(LucideIcon::Bell, bell_r.inset(8.5, 8.5), if is_notif { Rgba::WHITE } else { icon_fg }, 2.0);
        let unread = ctx.snap.notifications.iter().filter(|n| !n.read).count();
        if unread > 0 && !is_notif {
            surface.draw_ellipse(bell_r.x + 25.0, bell_r.y + 7.0, 4.0, 4.0, Some(Rgba::from_rgb8(59, 130, 246, 1.0)), None);
        }
        let bell_target = if is_notif { tabs.first().cloned().unwrap_or_else(|| "quick_control".into()) } else { "notif_center".into() };
        hits.push(HitRegion { rect: bell_r, action: HitAction::SwitchTab(bell_target), is_slider: false });

        let title = section_title(ctx.active_tab, &ctx.snap.language);
        surface.draw_text(title, RectF::new(bx + 104.0, by + 38.0, bw - 208.0, 32.0), &ts(18.0, true, pal.fg, TextAlign::Center, true));

        let gear_r = RectF::new(bx + bw - 96.0, by + 38.0, 32.0, 32.0);
        surface.draw_rounded_rect(gear_r, 16.0, Some(if hovered(ctx, gear_r) { btn_hov } else { btn_bg }), btn_border);
        surface.draw_lucide_icon(LucideIcon::Settings, gear_r.inset(8.5, 8.5), icon_fg, 2.0);
        hits.push(HitRegion { rect: gear_r, action: HitAction::PowerAction("gili_settings"), is_slider: false });

        let next_r = RectF::new(bx + bw - 56.0, by + 38.0, 32.0, 32.0);
        let has_next = cur_idx.is_some_and(|i| i + 1 < tabs.len());
        let n_bg = if !has_next { btn_bg.with_alpha(0.45) } else if hovered(ctx, next_r) { btn_hov } else { btn_bg };
        surface.draw_rounded_rect(next_r, 16.0, Some(n_bg), btn_border);
        surface.draw_lucide_icon(LucideIcon::ChevronRight, next_r.inset(8.0, 8.0), if has_next { icon_fg } else { icon_fg.with_alpha(0.25) }, 2.0);
        if let Some(i) = cur_idx.filter(|&i| i + 1 < tabs.len()) {
            hits.push(HitRegion { rect: next_r, action: HitAction::SwitchTab(tabs[i + 1].clone()), is_slider: false });
        }
    }

    // Bottom Interactive PanelPageDots
    if ctx.snap.tabs.show_page_dots && ctx.available_tabs.len() > 1 {
        draw_page_dots(surface, ctx, pal, bx, by + bh - 34.0, bw, hits);
    }
}

fn draw_page_dots(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    bx: f32,
    dock_y: f32,
    bw: f32,
    hits: &mut Vec<HitRegion>,
) {
    let n = ctx.available_tabs.len();
    let pill_w = (n as f32 * 32.0 + 12.0).min(bw - 24.0);
    let hover_zone = RectF::new(bx + (bw - pill_w) * 0.5, dock_y - 4.0, pill_w, 38.0);
    let is_dock_hovered = hovered(ctx, hover_zone);
    let active_blue = Rgba::from_rgb8(56, 130, 246, 1.0);

    if is_dock_hovered {
        let pill_r = RectF::new(bx + (bw - pill_w) * 0.5, dock_y - 2.0, pill_w, 34.0);
        let bg = if pal.light { Rgba::rgba(0.0, 0.0, 0.0, 0.08) } else { Rgba::rgba(1.0, 1.0, 1.0, 0.12) };
        let brd = if pal.light { Rgba::rgba(0.0, 0.0, 0.0, 0.12) } else { Rgba::rgba(1.0, 1.0, 1.0, 0.20) };
        surface.draw_rounded_rect(pill_r, 17.0, Some(bg), Some((brd, 1.0)));

        let step = ((pill_w - 12.0) / n as f32).min(32.0);
        let mut x = pill_r.x + (pill_w - (step * n as f32 - 4.0)) * 0.5;
        for tab in ctx.available_tabs {
            let btn_r = RectF::new(x, pill_r.y + 3.0, 28.0, 28.0);
            let is_cur = tab == ctx.active_tab;
            let btn_bg = if is_cur { Some(active_blue) } else if hovered(ctx, btn_r) { Some(Rgba::rgba(1.0, 1.0, 1.0, 0.16)) } else { None };
            if let Some(fill) = btn_bg {
                surface.draw_rounded_rect(btn_r, 14.0, Some(fill), None);
            }
            let ic_col = if is_cur { Rgba::WHITE } else if pal.light { pal.sub } else { Rgba::WHITE.with_alpha(0.75) };
            surface.draw_lucide_icon(tab_lucide_icon(tab), btn_r.inset(7.5, 7.5), ic_col, 2.0);
            hits.push(HitRegion { rect: btn_r, action: HitAction::SwitchTab(tab.clone()), is_slider: false });
            x += step;
        }
    } else {
        let total_w = (n.saturating_sub(1) as f32 * 11.0) + 16.0;
        let mut x = bx + (bw - total_w) * 0.5;
        let cy = dock_y + 13.0;
        for tab in ctx.available_tabs {
            let is_cur = tab == ctx.active_tab;
            let w = if is_cur { 16.0 } else { 5.0 };
            let col = if is_cur { active_blue } else if pal.light { Rgba::rgba(0.0, 0.0, 0.0, 0.25) } else { Rgba::rgba(1.0, 1.0, 1.0, 0.50) };
            surface.draw_rounded_rect(RectF::new(x, cy - 2.5, w, 5.0), 2.5, Some(col), None);
            hits.push(HitRegion { rect: RectF::new(x - 3.0, dock_y, w + 6.0, 24.0), action: HitAction::SwitchTab(tab.clone()), is_slider: false });
            x += w + 6.0;
        }
    }
}
