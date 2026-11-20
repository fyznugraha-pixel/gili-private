use std::collections::BTreeMap;

use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};

use super::{hovered, ts, ExpandedDrawContext, HitAction, HitRegion, Palette};

pub(super) fn draw_volume_mixer_tab(surface: &mut D2dCompositionSurface, ctx: &ExpandedDrawContext<'_>, pal: &Palette, area: RectF, hits: &mut Vec<HitRegion>) {
    let is_en = ctx.snap.language.eq_ignore_ascii_case("en");
    let vol_ratio = if ctx.hw.muted { 0.0 } else { ctx.hw.volume.clamp(0.0, 1.0) };
    let sound_pct = (vol_ratio * 100.0).round() as u32;

    let cap = RectF::new(area.x, area.y, 46.0, area.h);
    let cap_bg = if pal.light { pal.track_bg } else { Rgba::from_rgb8(44, 44, 46, 1.0) };
    let fill_col = if pal.light { pal.fg } else { Rgba::WHITE };
    surface.draw_rounded_rect(cap, 16.0, Some(cap_bg), None);
    surface.push_rounded_clip(cap, 16.0);
    let fill_h = area.h * vol_ratio;
    if fill_h > 0.5 {
        surface.draw_rounded_rect(RectF::new(cap.x, cap.y + cap.h - fill_h, cap.w, fill_h), 0.0, Some(fill_col), None);
    }
    surface.pop_clip();

    let dark_ink = if pal.light { Rgba::WHITE } else { Rgba::from_rgb8(28, 28, 30, 1.0) };
    let light_ink = if pal.light { pal.fg } else { Rgba::WHITE };
    let pct_col = if sound_pct >= 82 { dark_ink } else { light_ink };
    let icon_col = if sound_pct >= 20 { dark_ink } else { light_ink };
    surface.draw_text(&format!("{sound_pct}%"), RectF::new(cap.x, cap.y + 10.0, cap.w, 16.0), &ts(12.0, true, pct_col, TextAlign::Center, false));
    let spk = if ctx.hw.muted || sound_pct == 0 { LucideIcon::VolumeX } else { LucideIcon::Volume2 };
    surface.draw_lucide_icon(spk, RectF::new(cap.x + 14.0, cap.y + cap.h - 28.0, 18.0, 18.0), icon_col, 2.2);
    hits.push(HitRegion { rect: cap, action: HitAction::SetVolume(vol_ratio), is_slider: true });

    let rx = area.x + 60.0;
    let rw = (area.w - 60.0).max(160.0);
    surface.draw_text("OUTPUT", RectF::new(rx + 4.0, area.y, rw, 14.0), &ts(10.0, true, Rgba::from_rgb8(142, 142, 147, 1.0), TextAlign::Left, false));

    let out_card = RectF::new(rx, area.y + 18.0, rw, 38.0);
    let card_bg = if pal.light { pal.card_bg } else { Rgba::from_rgb8(28, 28, 30, 0.94) };
    let card_bdr = if pal.light { pal.card_border } else { Rgba::WHITE.with_alpha(0.10) };
    surface.draw_rounded_rect(out_card, 12.0, Some(if hovered(ctx, out_card) { pal.pill_hover } else { card_bg }), Some((card_bdr, 1.0)));
    surface.draw_rounded_rect(RectF::new(rx + 8.0, out_card.y + 6.0, 26.0, 26.0), 7.0, Some(Rgba::from_rgb8(10, 132, 255, 1.0)), None);
    surface.draw_lucide_icon(LucideIcon::Volume2, RectF::new(rx + 14.0, out_card.y + 12.0, 14.0, 14.0), Rgba::WHITE, 2.1);
    surface.draw_text("Default Audio Output", RectF::new(rx + 42.0, out_card.y + 9.0, rw - 68.0, 20.0), &ts(12.5, true, pal.fg, TextAlign::Left, true));
    surface.draw_lucide_icon(LucideIcon::ChevronRight, RectF::new(rx + rw - 24.0, out_card.y + 11.5, 15.0, 15.0), Rgba::from_rgb8(142, 142, 147, 1.0), 2.0);
    hits.push(HitRegion { rect: out_card, action: HitAction::PowerAction("win_settings"), is_slider: false });

    let app_hdr_y = area.y + 62.0;
    surface.draw_text(if is_en { "APPLICATIONS" } else { "APLIKASI" }, RectF::new(rx + 4.0, app_hdr_y, rw - 32.0, 14.0), &ts(10.0, true, Rgba::from_rgb8(142, 142, 147, 1.0), TextAlign::Left, false));
    surface.draw_text(&format!("{}", ctx.audio_sessions.len()), RectF::new(rx + rw - 28.0, app_hdr_y, 24.0, 14.0), &ts(10.0, false, pal.dim, TextAlign::Right, false));

    let list_y = app_hdr_y + 18.0;
    if ctx.audio_sessions.is_empty() {
        let empty_r = RectF::new(rx, list_y, rw, (area.y + area.h - list_y).max(40.0));
        surface.draw_rounded_rect(empty_r, 11.0, Some(card_bg), Some((Rgba::WHITE.with_alpha(0.08), 1.0)));
        surface.draw_text(if is_en { "No active audio apps" } else { "Tidak ada aplikasi aktif" }, empty_r, &ts(11.5, false, pal.dim, TextAlign::Center, true));
        return;
    }

    for (i, s) in ctx.audio_sessions.iter().enumerate() {
        let ry = list_y + i as f32 * 39.0;
        if ry + 34.0 > area.y + area.h + 1.0 { break; }
        let row = RectF::new(rx, ry, rw, 34.0);
        surface.draw_rounded_rect(row, 11.0, Some(card_bg), Some((Rgba::WHITE.with_alpha(0.08), 1.0)));

        let mute_r = RectF::new(rx + 6.0, ry + 5.0, 24.0, 24.0);
        let muted = s.muted || s.volume <= 0.005;
        let m_bg = if muted { Rgba::from_rgb8(255, 69, 58, 0.16) } else { pal.pill_bg };
        surface.draw_rounded_rect(mute_r, 7.0, Some(m_bg), None);
        let m_ico = if muted { LucideIcon::VolumeX } else { LucideIcon::Volume2 };
        let m_col = if muted { Rgba::from_rgb8(255, 69, 58, 1.0) } else { pal.fg };
        surface.draw_lucide_icon(m_ico, mute_r.inset(5.0, 5.0), m_col, 2.0);
        hits.push(HitRegion { rect: mute_r, action: HitAction::AppMute { pid: s.pid, name: s.name.clone() }, is_slider: false });

        let name = s.name.strip_suffix(".exe").or_else(|| s.name.strip_suffix(".EXE")).unwrap_or(&s.name);
        surface.draw_text(name, RectF::new(rx + 36.0, ry + 8.0, 96.0, 18.0), &ts(11.5, true, pal.fg, TextAlign::Left, true));

        let sl_r = RectF::new(rx + 138.0, ry + 11.0, (rw - 188.0).max(56.0), 12.0);
        let trk = RectF::new(sl_r.x, ry + 15.0, sl_r.w, 4.0);
        surface.draw_rounded_rect(trk, 2.0, Some(Rgba::from_rgb8(58, 58, 60, 1.0)), None);
        let ratio = if muted { 0.0 } else { s.volume.clamp(0.0, 1.0) };
        if ratio > 0.01 {
            surface.draw_rounded_rect(RectF::new(trk.x, trk.y, (trk.w * ratio).max(4.0), 4.0), 2.0, Some(Rgba::from_rgb8(10, 132, 255, 1.0)), None);
        }
        surface.draw_ellipse(trk.x + trk.w * ratio, ry + 17.0, 5.0, 5.0, Some(Rgba::WHITE), None);
        hits.push(HitRegion { rect: sl_r, action: HitAction::AppVolume { pid: s.pid, name: s.name.clone(), volume: ratio }, is_slider: true });

        let pct_txt = if muted { if is_en { "Mute".into() } else { "Bisu".into() } } else { format!("{}%", (ratio * 100.0).round() as u32) };
        surface.draw_text(&pct_txt, RectF::new(rx + rw - 44.0, ry + 8.0, 36.0, 18.0), &ts(10.5, muted, if muted { Rgba::from_rgb8(255, 69, 58, 1.0) } else { pal.sub }, TextAlign::Right, false));
    }
}

pub(super) fn draw_notif_center_tab(surface: &mut D2dCompositionSurface, ctx: &ExpandedDrawContext<'_>, pal: &Palette, area: RectF, hits: &mut Vec<HitRegion>) {
    let is_en = ctx.snap.language.eq_ignore_ascii_case("en");
    let notifs = &ctx.snap.notifications;
    let unread = notifs.iter().filter(|n| !n.read).count();

    let pills = [
        (format!("{} {}", if is_en { "All" } else { "Semua" }, notifs.len()), true),
        (if unread > 0 { format!("{} {}", if is_en { "Unread" } else { "Belum dibaca" }, unread) } else if is_en { "Unread".into() } else { "Belum dibaca".into() }, false),
        (if is_en { "Reminders".into() } else { "Pengingat".into() }, false),
        (if is_en { "System".into() } else { "Sistem".into() }, false),
    ];
    let mut px = area.x;
    for (lbl, active) in &pills {
        let w = surface.measure_text_width(lbl, &ts(11.0, true, pal.fg, TextAlign::Left, false)) + 22.0;
        let pr = RectF::new(px, area.y, w, 26.0);
        let bg = if *active { Rgba::from_rgb8(37, 99, 235, 1.0) } else { Rgba::WHITE.with_alpha(0.06) };
        let bdr = if *active { None } else { Some((Rgba::WHITE.with_alpha(0.10), 1.0)) };
        surface.draw_rounded_rect(pr, 13.0, Some(bg), bdr);
        surface.draw_text(lbl, pr, &ts(11.0, *active, if *active { Rgba::WHITE } else { pal.sub }, TextAlign::Center, false));
        px += w + 6.0;
    }

    let clr_r = RectF::new(area.x + area.w - 26.0, area.y + 1.0, 24.0, 24.0);
    surface.draw_rounded_rect(clr_r, 12.0, Some(Rgba::WHITE.with_alpha(0.06)), Some((Rgba::WHITE.with_alpha(0.10), 1.0)));
    surface.draw_lucide_icon(LucideIcon::Trash2, clr_r.inset(6.5, 6.5), pal.sub, 1.9);
    hits.push(HitRegion { rect: clr_r, action: HitAction::NotifClearAll, is_slider: false });

    let mark_lbl = if is_en { "Mark read" } else { "Tandai dibaca" };
    let mw = surface.measure_text_width(mark_lbl, &ts(10.0, false, pal.sub, TextAlign::Left, false)) + 28.0;
    let mark_r = RectF::new(clr_r.x - 6.0 - mw, area.y + 1.0, mw, 24.0);
    surface.draw_rounded_rect(mark_r, 12.0, Some(Rgba::WHITE.with_alpha(0.06)), Some((Rgba::WHITE.with_alpha(0.10), 1.0)));
    surface.draw_lucide_icon(LucideIcon::CheckCheck, RectF::new(mark_r.x + 7.0, mark_r.y + 6.5, 11.0, 11.0), Rgba::from_rgb8(96, 165, 250, 1.0), 2.0);
    surface.draw_text(mark_lbl, RectF::new(mark_r.x + 21.0, mark_r.y, mw - 26.0, 24.0), &ts(10.0, false, pal.sub, TextAlign::Left, true));
    hits.push(HitRegion { rect: mark_r, action: HitAction::NotifMarkAllRead, is_slider: false });

    let body_y = area.y + 34.0;
    let body_h = (area.h - 36.0).max(80.0);
    let lw = (area.w - 195.0 - 12.0).max(160.0);
    if notifs.is_empty() {
        let er = RectF::new(area.x, body_y, lw, body_h);
        surface.draw_lucide_icon(LucideIcon::Bell, RectF::new(er.x + lw * 0.5 - 10.0, er.y + body_h * 0.5 - 22.0, 20.0, 20.0), pal.dim, 1.6);
        surface.draw_text(if is_en { "No notifications" } else { "Tidak ada notifikasi" }, RectF::new(er.x, er.y + body_h * 0.5 + 2.0, lw, 18.0), &ts(12.0, true, pal.sub, TextAlign::Center, true));
    } else {
        for (i, n) in notifs.iter().enumerate() {
            let cy = body_y + i as f32 * 60.0;
            if cy + 54.0 > area.y + area.h + 1.0 { break; }
            let cr = RectF::new(area.x, cy, lw, 54.0);
            surface.draw_rounded_rect(cr, 15.0, Some(Rgba::WHITE.with_alpha(0.06)), Some((Rgba::WHITE.with_alpha(0.12), 1.0)));
            surface.draw_rounded_rect(RectF::new(cr.x + 10.0, cr.y + 11.0, 32.0, 32.0), 11.0, Some(Rgba::from_rgb8(56, 130, 246, 0.16)), None);
            surface.draw_lucide_icon(LucideIcon::Bell, RectF::new(cr.x + 18.0, cr.y + 19.0, 16.0, 16.0), Rgba::from_rgb8(96, 165, 250, 1.0), 2.0);
            surface.draw_text(&n.title, RectF::new(cr.x + 50.0, cr.y + 8.0, lw - 104.0, 18.0), &ts(12.0, true, pal.fg, TextAlign::Left, true));
            if !n.read {
                surface.draw_ellipse(cr.x + lw - 48.0, cr.y + 17.0, 3.0, 3.0, Some(Rgba::from_rgb8(59, 130, 246, 1.0)), None);
            }
            surface.draw_text(&format_hhmm(n.timestamp_ms), RectF::new(cr.x + lw - 42.0, cr.y + 8.0, 32.0, 18.0), &ts(10.0, false, pal.dim, TextAlign::Right, false));
            surface.draw_text(&n.body, RectF::new(cr.x + 50.0, cr.y + 27.0, lw - 62.0, 20.0), &ts(11.0, false, pal.sub, TextAlign::Left, true));
        }
    }

    let rx = area.x + area.w - 195.0;
    let dnd = crate::windows_dnd::get_windows_dnd();
    let dnd_card = RectF::new(rx, body_y, 195.0, 54.0);
    surface.draw_rounded_rect(dnd_card, 16.0, Some(Rgba::WHITE.with_alpha(0.05)), Some((Rgba::WHITE.with_alpha(0.10), 1.0)));
    surface.draw_ellipse(rx + 26.0, body_y + 27.0, 16.0, 16.0, Some(Rgba::from_rgb8(168, 85, 247, 0.20)), None);
    surface.draw_lucide_icon(LucideIcon::Moon, RectF::new(rx + 18.5, body_y + 19.5, 15.0, 15.0), Rgba::from_rgb8(192, 132, 252, 1.0), 2.1);
    surface.draw_text(if is_en { "Do Not Disturb" } else { "Jangan ganggu" }, RectF::new(rx + 48.0, body_y + 11.0, 96.0, 16.0), &ts(11.5, true, pal.fg, TextAlign::Left, true));
    surface.draw_text(if dnd { if is_en { "Active" } else { "Aktif" } } else { "22:00 - 06:00" }, RectF::new(rx + 48.0, body_y + 28.0, 96.0, 14.0), &ts(9.5, false, pal.dim, TextAlign::Left, true));
    let sw = RectF::new(rx + 149.0, body_y + 17.0, 36.0, 20.0);
    surface.draw_rounded_rect(sw, 10.0, Some(if dnd { Rgba::from_rgb8(147, 51, 234, 1.0) } else { Rgba::WHITE.with_alpha(0.20) }), None);
    surface.draw_ellipse(if dnd { sw.x + 26.0 } else { sw.x + 10.0 }, sw.y + 10.0, 8.0, 8.0, Some(Rgba::WHITE), None);
    hits.push(HitRegion { rect: dnd_card, action: HitAction::PowerAction("focus"), is_slider: false });

    let app_card = RectF::new(rx, body_y + 62.0, 195.0, (body_h - 62.0).max(56.0));
    surface.draw_rounded_rect(app_card, 16.0, Some(Rgba::WHITE.with_alpha(0.05)), Some((Rgba::WHITE.with_alpha(0.10), 1.0)));
    surface.draw_text("PER APP", RectF::new(rx + 12.0, app_card.y + 10.0, 171.0, 14.0), &ts(10.0, true, Rgba::WHITE.with_alpha(0.40), TextAlign::Left, false));
    let mut counts: BTreeMap<&str, usize> = BTreeMap::new();
    for n in notifs {
        let key = if n.app_name.trim().is_empty() { "Gili" } else { n.app_name.as_str() };
        *counts.entry(key).or_insert(0) += 1;
    }
    for (idx, (app, cnt)) in counts.iter().enumerate() {
        let ay = app_card.y + 30.0 + idx as f32 * 24.0;
        if ay + 20.0 > app_card.y + app_card.h - 4.0 { break; }
        surface.draw_lucide_icon(LucideIcon::Bell, RectF::new(rx + 12.0, ay + 4.0, 12.0, 12.0), pal.sub, 1.9);
        surface.draw_text(app, RectF::new(rx + 30.0, ay, 124.0, 20.0), &ts(11.0, false, pal.fg, TextAlign::Left, true));
        surface.draw_text(&format!("{cnt}"), RectF::new(rx + 156.0, ay, 26.0, 20.0), &ts(10.5, false, pal.dim, TextAlign::Right, false));
    }
}

fn format_hhmm(ts_ms: u64) -> String {
    let mins = ((ts_ms / 60_000) % 1440) as u32;
    format!("{:02}:{:02}", mins / 60, mins % 60)
}
