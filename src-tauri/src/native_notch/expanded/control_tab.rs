use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};

use super::{hovered, ts, ExpandedDrawContext, HitAction, HitRegion, Palette};

pub(super) fn draw_control_tab(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    area: RectF,
    hits: &mut Vec<HitRegion>,
) {
    let is_en = ctx.snap.language == "en";
    let dnd = crate::windows_dnd::get_windows_dnd();
    let right_w = 208.0_f32.min(area.w * 0.36);
    let left_w = (area.w - right_w - 10.0).max(160.0);
    let tile_w = (left_w - 6.0) * 0.5;

    let blue = Rgba::from_rgb8(56, 130, 246, 1.0);
    let blue_bg = Rgba::from_rgb8(56, 130, 246, 0.16);
    let blue_bd = Rgba::from_rgb8(56, 130, 246, 0.40);
    let card_bg = if pal.light { pal.card_bg } else { Rgba::from_rgb8(16, 16, 21, 1.0) };
    let card_bd = if pal.light { pal.card_border } else { Rgba::from_rgb8(30, 30, 37, 1.0) };
    let well = if pal.light { pal.pill_bg } else { Rgba::from_rgb8(29, 29, 37, 1.0) };

    let wifi_sub = if ctx.sys.wifi_down_mbps >= 0.05 {
        format!("{:.1} Mbps", ctx.sys.wifi_down_mbps)
    } else if is_en { "Connected".into() } else { "Terhubung".into() };
    draw_tile(surface, ctx, RectF::new(area.x, area.y, tile_w, 50.0), blue_bg, blue_bd, blue, LucideIcon::Wifi, Rgba::WHITE,
        "Wi-Fi", &wifi_sub, Rgba::from_rgb8(180, 180, 189, 1.0), Some(LucideIcon::ChevronRight), HitAction::PowerAction("wifi"), hits);

    let (m_bg, m_bd, m_circle, m_ic, m_ic_fg, m_sub_fg) = if dnd {
        (Rgba::from_rgb8(99, 102, 241, 0.16), Rgba::from_rgb8(99, 102, 241, 0.40),
         Rgba::from_rgb8(99, 102, 241, 1.0), LucideIcon::BellOff, Rgba::WHITE, Rgba::from_rgb8(165, 180, 252, 1.0))
    } else {
        (card_bg, card_bd, well, LucideIcon::Bell, Rgba::from_rgb8(251, 191, 36, 1.0), Rgba::from_rgb8(161, 161, 170, 1.0))
    };
    let mode_sub = if dnd { if is_en { "Do Not Disturb" } else { "Jangan Ganggu" } } else { "Normal" };
    draw_tile(surface, ctx, RectF::new(area.x + tile_w + 6.0, area.y, tile_w, 50.0), m_bg, m_bd, m_circle, m_ic, m_ic_fg,
        "Mode", mode_sub, m_sub_fg, Some(LucideIcon::ChevronDown), HitAction::PowerAction("focus"), hits);

    draw_tile(surface, ctx, RectF::new(area.x, area.y + 56.0, tile_w, 50.0), blue_bg, blue_bd, blue, LucideIcon::Bluetooth, Rgba::WHITE,
        "Bluetooth", "On", Rgba::from_rgb8(161, 161, 170, 1.0), Some(LucideIcon::ChevronRight), HitAction::PowerAction("bluetooth"), hits);
    draw_tile(surface, ctx, RectF::new(area.x + tile_w + 6.0, area.y + 56.0, tile_w, 50.0), card_bg, card_bd, well, LucideIcon::Radio,
        Rgba::from_rgb8(196, 196, 204, 1.0), "Hotspot", if is_en { "Off" } else { "Nonaktif" }, Rgba::from_rgb8(161, 161, 170, 1.0),
        None, HitAction::PowerAction("hotspot"), hits);

    let rx = area.x + left_w + 10.0;
    let btn_bg = if pal.light { pal.pill_bg } else { well };
    let btn_hov = if pal.light { pal.pill_hover } else { Rgba::from_rgb8(39, 39, 50, 1.0) };
    let icon_fg = if pal.light { pal.fg } else { Rgba::from_rgb8(228, 228, 231, 1.0) };

    surface.draw_rounded_rect(RectF::new(rx, area.y, right_w, 50.0), 15.0, Some(card_bg), Some((card_bd, 1.0)));
    draw_icon_btn(surface, ctx, RectF::new(rx + 6.0, area.y + 7.0, 36.0, 36.0), btn_bg, btn_hov, LucideIcon::Lock, icon_fg, HitAction::PowerAction("lock"), hits);
    draw_icon_btn(surface, ctx, RectF::new(rx + 48.0, area.y + 7.0, 36.0, 36.0), btn_bg, btn_hov, LucideIcon::Moon, icon_fg, HitAction::PowerAction("sleep"), hits);

    let pwr_r = RectF::new(rx + 90.0, area.y + 7.0, (right_w - 96.0).max(52.0), 36.0);
    let pwr_bg = Rgba::from_rgb8(255, 107, 90, if hovered(ctx, pwr_r) { 0.22 } else { 0.14 });
    let pwr_fg = Rgba::from_rgb8(255, 155, 143, 1.0);
    surface.draw_rounded_rect(pwr_r, 10.0, Some(pwr_bg), None);
    let pwr_cx = pwr_r.x + pwr_r.w * 0.5;
    surface.draw_lucide_icon(LucideIcon::Power, RectF::new(pwr_cx - 32.0, pwr_r.y + 11.25, 13.5, 13.5), pwr_fg, 2.0);
    surface.draw_text("Power", RectF::new(pwr_cx - 15.0, pwr_r.y, 40.0, 36.0), &ts(12.0, true, pwr_fg, TextAlign::Left, false));
    surface.draw_lucide_icon(LucideIcon::ChevronDown, RectF::new(pwr_cx + 22.0, pwr_r.y + 12.0, 12.0, 12.0), pwr_fg, 2.2);
    hits.push(HitRegion { rect: pwr_r, action: HitAction::PowerAction("win_settings"), is_slider: false });

    let qy = area.y + 56.0;
    surface.draw_rounded_rect(RectF::new(rx, qy, right_w, 50.0), 15.0, Some(card_bg), Some((card_bd, 1.0)));
    let qw = (right_w - 30.0) / 4.0;
    let quick = [
        (LucideIcon::Scissors, HitAction::PowerAction("screenshot")),
        (LucideIcon::ClipboardList, HitAction::SwitchTab("clipboard".into())),
        (LucideIcon::ListTodo, HitAction::SwitchTab("todo".into())),
        (LucideIcon::Folder, HitAction::SwitchTab("drop_shelf".into())),
    ];
    for (i, (icon, act)) in quick.into_iter().enumerate() {
        let br = RectF::new(rx + 6.0 + i as f32 * (qw + 6.0), qy + 7.0, qw, 36.0);
        draw_icon_btn(surface, ctx, br, btn_bg, btn_hov, icon, icon_fg, act, hits);
        if i == 3 && !ctx.snap.shelf_files.is_empty() {
            let (bcx, bcy) = (br.x + br.w - 3.0, br.y + 3.0);
            surface.draw_ellipse(bcx, bcy, 7.0, 7.0, Some(blue), None);
            let cnt = ctx.snap.shelf_files.len().to_string();
            surface.draw_text(&cnt, RectF::new(bcx - 7.0, bcy - 7.0, 14.0, 14.0), &ts(9.0, true, Rgba::WHITE, TextAlign::Center, false));
        }
    }

    let gap_y = ((area.h - 166.0) * 0.45).clamp(4.0, 8.0);
    let sy1 = area.y + 106.0 + gap_y;
    let br_pct = ctx.hw.brightness.min(100);
    draw_pill_slider(surface, ctx, area.x, sy1, area.w, br_pct as f32 / 100.0, br_pct, LucideIcon::Sun, HitAction::SetBrightness(0.0), None, "A", None, hits);

    let vol_pct = if ctx.hw.muted { 0 } else { (ctx.hw.volume.clamp(0.0, 1.0) * 100.0).round() as u8 };
    let vol_ic = if ctx.hw.muted || vol_pct == 0 { LucideIcon::VolumeX } else { LucideIcon::Volume2 };
    draw_pill_slider(surface, ctx, area.x, sy1 + 36.0, area.w, ctx.hw.volume.clamp(0.0, 1.0), vol_pct, vol_ic, HitAction::SetVolume(0.0), Some(LucideIcon::Sliders), "", Some(HitAction::SwitchTab("volume_mixer".into())), hits);
}

#[allow(clippy::too_many_arguments)]
fn draw_tile(
    surface: &mut D2dCompositionSurface, ctx: &ExpandedDrawContext<'_>, rect: RectF,
    bg: Rgba, border: Rgba, circle_bg: Rgba, icon: LucideIcon, icon_fg: Rgba,
    title: &str, sub: &str, sub_fg: Rgba, chevron: Option<LucideIcon>,
    action: HitAction, hits: &mut Vec<HitRegion>,
) {
    let bd = if hovered(ctx, rect) { border.with_alpha((border.a + 0.18).min(1.0)) } else { border };
    surface.draw_rounded_rect(rect, 15.0, Some(bg), Some((bd, 1.0)));
    surface.draw_ellipse(rect.x + 26.0, rect.y + 25.0, 16.0, 16.0, Some(circle_bg), None);
    surface.draw_lucide_icon(icon, RectF::new(rect.x + 18.0, rect.y + 17.0, 16.0, 16.0), icon_fg, 1.9);
    let text_w = (rect.w - if chevron.is_some() { 74.0 } else { 58.0 }).max(24.0);
    surface.draw_text(title, RectF::new(rect.x + 49.0, rect.y + 8.0, text_w, 17.0), &ts(12.5, true, Rgba::WHITE, TextAlign::Left, true));
    surface.draw_text(sub, RectF::new(rect.x + 49.0, rect.y + 26.0, text_w, 15.0), &ts(10.5, false, sub_fg, TextAlign::Left, true));
    if let Some(chev) = chevron {
        surface.draw_lucide_icon(chev, RectF::new(rect.x + rect.w - 23.0, rect.y + 17.5, 15.0, 15.0), Rgba::from_rgb8(161, 161, 170, 1.0), 1.9);
    }
    hits.push(HitRegion { rect, action, is_slider: false });
}

#[allow(clippy::too_many_arguments)]
fn draw_icon_btn(
    surface: &mut D2dCompositionSurface, ctx: &ExpandedDrawContext<'_>, rect: RectF,
    bg: Rgba, hover_bg: Rgba, icon: LucideIcon, icon_fg: Rgba,
    action: HitAction, hits: &mut Vec<HitRegion>,
) {
    let fill = if hovered(ctx, rect) { hover_bg } else { bg };
    surface.draw_rounded_rect(rect, 10.0, Some(fill), None);
    surface.draw_lucide_icon(icon, RectF::new(rect.x + (rect.w - 15.0) * 0.5, rect.y + (rect.h - 15.0) * 0.5, 15.0, 15.0), icon_fg, 1.9);
    hits.push(HitRegion { rect, action, is_slider: false });
}

#[allow(clippy::too_many_arguments)]
fn draw_pill_slider(
    surface: &mut D2dCompositionSurface, ctx: &ExpandedDrawContext<'_>, x: f32, y: f32, w: f32,
    ratio: f32, pct: u8, icon: LucideIcon, slider_action: HitAction,
    right_icon: Option<LucideIcon>, right_label: &str, right_action: Option<HitAction>,
    hits: &mut Vec<HitRegion>,
) {
    let track = RectF::new(x, y, (w - 86.0).max(80.0), 30.0);
    let fill_col = Rgba::from_rgb8(228, 228, 231, 1.0);
    surface.draw_rounded_rect(track, 15.0, Some(Rgba::from_rgb8(21, 21, 27, 1.0)), None);
    let fill_w = (track.w * ratio.clamp(0.0, 1.0)).max(0.0);
    if fill_w > 0.5 {
        surface.push_rounded_clip(track, 15.0);
        surface.draw_rounded_rect(RectF::new(track.x, track.y, fill_w, track.h), 0.0, Some(fill_col), None);
        surface.pop_clip();
    }
    let icon_fg = if pct > 10 { Rgba::from_rgb8(11, 11, 13, 1.0) } else { fill_col };
    surface.draw_lucide_icon(icon, RectF::new(track.x + 12.0, track.y + 7.75, 14.5, 14.5), icon_fg, 1.9);
    hits.push(HitRegion { rect: track, action: slider_action, is_slider: true });

    surface.draw_text(&format!("{pct}%"), RectF::new(track.x + track.w + 8.0, y, 38.0, 30.0), &ts(12.0, true, Rgba::WHITE, TextAlign::Right, false));

    let btn = RectF::new(x + w - 30.0, y, 30.0, 30.0);
    let c_bg = if hovered(ctx, btn) { Rgba::from_rgb8(34, 34, 41, 1.0) } else { Rgba::from_rgb8(23, 23, 28, 1.0) };
    surface.draw_ellipse(btn.x + 15.0, btn.y + 15.0, 15.0, 15.0, Some(c_bg), None);
    if let Some(ri) = right_icon {
        surface.draw_lucide_icon(ri, RectF::new(btn.x + 7.75, btn.y + 7.75, 14.5, 14.5), fill_col, 1.9);
    } else {
        surface.draw_text(right_label, btn, &ts(12.5, true, fill_col, TextAlign::Center, false));
    }
    if let Some(act) = right_action {
        hits.push(HitRegion { rect: btn, action: act, is_slider: false });
    }
}
