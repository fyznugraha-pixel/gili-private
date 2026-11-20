use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};
use crate::widget_state::calculators::compute_next_prayer;

use super::super::{hovered, ts, ExpandedDrawContext, HitAction, HitRegion, Palette};

pub fn draw_water_tab(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    area: RectF,
    hits: &mut Vec<HitRegion>,
) {
    let w = &ctx.snap.water;
    let is_en = ctx.snap.language.eq_ignore_ascii_case("en");
    let (goal_ml, today_ml) = (w.daily_target_ml.max(250), w.consumed_ml);
    let cup = w.cup_ml.clamp(50, 2000) as i32;
    let pct = ((today_ml as f32 / goal_ml as f32) * 100.0).round().clamp(0.0, 100.0) as u32;
    let sky = Rgba::from_rgb8(56, 189, 248, 1.0);
    let is_goal = today_ml >= goal_ml;

    let cap_r = RectF::new(area.x, area.y + ((area.h - 150.0) * 0.5).max(0.0), 76.0, 150.0);
    surface.push_rounded_clip(cap_r.inset(2.0, 2.0), 36.0);
    let fill_h = 146.0 * (pct as f32 / 100.0);
    if fill_h > 0.5 {
        surface.draw_rounded_rect(RectF::new(cap_r.x + 2.0, cap_r.y + 148.0 - fill_h, 72.0, fill_h), 0.0, Some(sky), None);
    }
    surface.pop_clip();
    let cap_stroke = if is_goal { Rgba::from_rgb8(52, 211, 153, 0.7) } else { pal.track_bg };
    surface.draw_rounded_rect(cap_r, 38.0, None, Some((cap_stroke, 2.0)));
    let pct_col = if pct >= 50 { Rgba::from_rgb8(4, 32, 46, 1.0) } else { pal.fg };
    surface.draw_text(&format!("{pct}%"), RectF::new(cap_r.x, cap_r.y + 62.0, 76.0, 26.0), &ts(17.0, true, pct_col, TextAlign::Center, false));

    let mx = area.x + 92.0;
    let mw = (area.w - 92.0 - 188.0 - 16.0).max(120.0);
    surface.draw_text(if is_en { "DAILY INTAKE" } else { "ASUPAN HARIAN" }, RectF::new(mx, area.y + 4.0, 90.0, 19.0), &ts(10.0, true, pal.dim, TextAlign::Left, true));
    let orange = Rgba::from_rgb8(251, 146, 60, 1.0);
    let streak_r = RectF::new(mx + 92.0, area.y + 4.0, 44.0, 19.0);
    surface.draw_rounded_rect(streak_r, 9.5, Some(orange.with_alpha(0.14)), Some((orange.with_alpha(0.35), 1.0)));
    surface.draw_lucide_icon(LucideIcon::Flame, RectF::new(streak_r.x + 6.0, streak_r.y + 4.0, 11.0, 11.0), orange, 2.0);
    surface.draw_text(&format!("{}", w.streak_days), RectF::new(streak_r.x + 19.0, streak_r.y, 21.0, 19.0), &ts(10.5, true, orange, TextAlign::Left, false));

    let rem_r = RectF::new(mx, area.y + 26.0, 140.0, 21.0);
    let rem_fg = if w.reminder_enabled { sky } else { pal.sub };
    surface.draw_rounded_rect(rem_r, 10.5, Some(if w.reminder_enabled { sky.with_alpha(0.15) } else { pal.pill_bg }), Some((rem_fg.with_alpha(0.30), 1.0)));
    surface.draw_lucide_icon(if w.reminder_enabled { LucideIcon::Bell } else { LucideIcon::BellOff }, RectF::new(rem_r.x + 8.0, rem_r.y + 5.0, 11.0, 11.0), rem_fg, 2.0);
    let rem_lbl = match (w.reminder_enabled, is_en) { (true, true) => "Reminders Active", (true, false) => "Pengingat Aktif", (false, true) => "Reminders Off", _ => "Pengingat Mati" };
    surface.draw_text(rem_lbl, RectF::new(rem_r.x + 22.0, rem_r.y, 112.0, 21.0), &ts(10.5, true, rem_fg, TextAlign::Left, true));

    let cur_str = format!("{:.1}", today_ml as f32 / 1000.0);
    let num_style = ts(38.0, true, if is_goal { Rgba::from_rgb8(52, 211, 153, 1.0) } else { pal.fg }, TextAlign::Left, false);
    let cur_w = surface.measure_text_width(&cur_str, &num_style);
    surface.draw_text(&cur_str, RectF::new(mx, area.y + 52.0, cur_w + 8.0, 44.0), &num_style);
    surface.draw_text(&format!("/ {:.1} L", goal_ml as f32 / 1000.0), RectF::new(mx + cur_w + 6.0, area.y + 70.0, (mw - cur_w - 6.0).max(40.0), 22.0), &ts(15.0, false, pal.dim, TextAlign::Left, true));

    let bar_w = (mw - 42.0) / 8.0;
    let active_slot = ((ctx.now_mins / 60).saturating_sub(8) / 2).min(7) as usize;
    let ratio = (today_ml as f32 / goal_ml as f32).clamp(0.0, 1.0);
    for (i, hr) in ["08", "10", "12", "14", "16", "18", "20", "22"].iter().enumerate() {
        let bx = mx + i as f32 * (bar_w + 6.0);
        if today_ml > 0 && i <= active_slot {
            let bh = (24.0 * ratio * (0.55 + 0.45 * ((i % 3) as f32 / 2.0))).clamp(5.0, 24.0);
            surface.draw_rounded_rect(RectF::new(bx, area.y + 128.0 - bh, bar_w, bh), 4.0, Some(sky.with_alpha(0.75)), None);
        } else {
            surface.draw_rounded_rect(RectF::new(bx, area.y + 124.0, bar_w, 4.0), 2.0, Some(pal.track_bg), None);
        }
        surface.draw_text(hr, RectF::new(bx, area.y + 132.0, bar_w, 13.0), &ts(9.0, false, pal.dim, TextAlign::Center, false));
    }

    let rx = area.x + area.w - 188.0;
    let step_r = RectF::new(rx, area.y + 12.0, 188.0, 34.0);
    surface.draw_rounded_rect(step_r, 17.0, Some(pal.pill_bg), None);
    for (r, ico, delta) in [(RectF::new(rx + 3.0, step_r.y + 3.0, 28.0, 28.0), LucideIcon::Minus, -cup), (RectF::new(rx + 157.0, step_r.y + 3.0, 28.0, 28.0), LucideIcon::Plus, cup)] {
        if hovered(ctx, r) { surface.draw_rounded_rect(r, 14.0, Some(pal.pill_hover), None); }
        surface.draw_lucide_icon(ico, RectF::new(r.x + 7.0, r.y + 7.0, 14.0, 14.0), pal.fg, 2.2);
        hits.push(HitRegion { rect: r, action: HitAction::WaterDelta(delta), is_slider: false });
    }
    surface.draw_text(&format!("{cup} ml"), RectF::new(rx + 34.0, step_r.y, 120.0, 34.0), &ts(13.0, true, pal.fg, TextAlign::Center, false));

    let drink_r = RectF::new(rx, area.y + 54.0, 188.0, 38.0);
    surface.draw_rounded_rect(drink_r, 19.0, Some(if hovered(ctx, drink_r) { sky.with_alpha(0.9) } else { sky }), None);
    let ink = Rgba::from_rgb8(4, 32, 46, 1.0);
    surface.draw_lucide_icon(LucideIcon::Droplet, RectF::new(rx + 56.0, drink_r.y + 11.5, 15.0, 15.0), ink, 2.2);
    surface.draw_text(if is_en { "Drink" } else { "Minum" }, RectF::new(rx + 74.0, drink_r.y, 64.0, 38.0), &ts(14.0, true, ink, TextAlign::Left, false));
    hits.push(HitRegion { rect: drink_r, action: HitAction::WaterDelta(cup), is_slider: false });

    for (r, lbl, act) in [
        (RectF::new(rx, area.y + 100.0, 91.0, 30.0), if is_en { "History" } else { "Riwayat" }, HitAction::WaterDelta(-cup)),
        (RectF::new(rx + 97.0, area.y + 100.0, 91.0, 30.0), if is_en { "Settings" } else { "Atur" }, HitAction::PowerAction("gili_settings")),
    ] {
        surface.draw_rounded_rect(r, 15.0, Some(if hovered(ctx, r) { pal.pill_bg } else { Rgba::TRANSPARENT }), Some((pal.card_border, 1.0)));
        surface.draw_text(lbl, r, &ts(11.5, false, pal.fg, TextAlign::Center, true));
        hits.push(HitRegion { rect: r, action: act, is_slider: false });
    }
}

pub fn draw_prayer_tab(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    area: RectF,
    hits: &mut Vec<HitRegion>,
) {
    let pr = &ctx.snap.prayer;
    let is_en = ctx.snap.language.eq_ignore_ascii_case("en");
    let green = Rgba::from_rgb8(48, 209, 88, 1.0);
    let next = compute_next_prayer(&pr.timings, ctx.now_mins);

    let hy = area.y - 34.0;
    let cur_idx = ctx.available_tabs.iter().position(|t| t == ctx.active_tab).unwrap_or(0);
    let prev_tab = ctx.available_tabs.get(cur_idx.saturating_sub(1)).cloned().unwrap_or_else(|| ctx.active_tab.to_string());
    let next_tab = ctx.available_tabs.get((cur_idx + 1).min(ctx.available_tabs.len().saturating_sub(1))).cloned().unwrap_or_else(|| ctx.active_tab.to_string());
    for (r, ico, act) in [
        (RectF::new(area.x, hy, 32.0, 32.0), LucideIcon::ChevronLeft, HitAction::SwitchTab(prev_tab)),
        (RectF::new(area.x + 38.0, hy, 32.0, 32.0), LucideIcon::Bell, HitAction::SwitchTab("notif_center".into())),
        (RectF::new(area.x + area.w - 70.0, hy, 32.0, 32.0), LucideIcon::Settings, HitAction::PowerAction("gili_settings")),
        (RectF::new(area.x + area.w - 32.0, hy, 32.0, 32.0), LucideIcon::ChevronRight, HitAction::SwitchTab(next_tab)),
    ] {
        surface.draw_rounded_rect(r, 16.0, Some(if hovered(ctx, r) { pal.pill_hover } else { pal.pill_bg }), None);
        surface.draw_lucide_icon(ico, RectF::new(r.x + 8.5, r.y + 8.5, 15.0, 15.0), pal.fg, 1.9);
        hits.push(HitRegion { rect: r, action: act, is_slider: false });
    }
    let loc_r = RectF::new(area.x + 76.0, hy + 2.0, 128.0, 28.0);
    surface.draw_rounded_rect(loc_r, 14.0, Some(pal.pill_bg), Some((pal.card_border, 1.0)));
    surface.draw_lucide_icon(LucideIcon::Moon, RectF::new(loc_r.x + 9.0, loc_r.y + 8.5, 11.0, 11.0), green, 2.0);
    surface.draw_text(&pr.location_name, RectF::new(loc_r.x + 24.0, loc_r.y, 96.0, 28.0), &ts(11.5, true, pal.fg, TextAlign::Left, true));
    surface.draw_text(if is_en { "Prayer" } else { "Sholat" }, RectF::new(area.x + 208.0, hy, area.w - 284.0, 32.0), &ts(18.0, true, pal.fg, TextAlign::Center, true));

    let hero = RectF::new(area.x, area.y, 232.0, 146.0);
    surface.draw_rounded_rect(hero, 22.0, Some(Rgba::from_rgb8(11, 41, 30, 0.96)), Some((green.with_alpha(0.30), 1.0)));
    surface.draw_text(if is_en { "NEXT PRAYER" } else { "WAKTU BERIKUTNYA" }, RectF::new(hero.x + 14.0, hero.y + 12.0, 130.0, 14.0), &ts(9.5, true, Rgba::from_rgb8(127, 168, 150, 1.0), TextAlign::Left, true));
    surface.draw_text(prayer_label(next.next_prayer, is_en), RectF::new(hero.x + 14.0, hero.y + 28.0, 130.0, 26.0), &ts(17.0, true, Rgba::WHITE, TextAlign::Left, true));
    surface.draw_text(&next.next_time, RectF::new(hero.x + 14.0, hero.y + 56.0, 130.0, 34.0), &ts(28.0, false, Rgba::from_rgb8(233, 255, 241, 1.0), TextAlign::Left, false));

    let (cx, cy) = (hero.x + 183.0, hero.y + 49.0);
    let ring_prog = (1.0 - (next.minutes_until as f32 / 360.0)).clamp(0.08, 0.96);
    surface.draw_progress_ring(cx, cy, 28.0, 6.5, Rgba::WHITE.with_alpha(0.10), green, ring_prog);
    surface.draw_text(&format!("-{}h {}m", next.minutes_until / 60, next.minutes_until % 60), RectF::new(cx - 28.0, cy - 14.0, 56.0, 16.0), &ts(12.0, true, Rgba::WHITE, TextAlign::Center, false));
    surface.draw_text(if is_en { "left" } else { "lagi" }, RectF::new(cx - 24.0, cy + 3.0, 48.0, 12.0), &ts(9.5, false, Rgba::from_rgb8(142, 142, 147, 1.0), TextAlign::Center, false));

    surface.draw_line(hero.x + 14.0, hero.y + 98.0, hero.x + 218.0, hero.y + 98.0, Rgba::WHITE.with_alpha(0.10), 1.0, false);
    let sun_str = format!("Imsak {}   {} {}", pr.timings.imsak, if is_en { "Sunrise" } else { "Terbit" }, pr.timings.sunrise);
    surface.draw_text(&sun_str, RectF::new(hero.x + 14.0, hero.y + 103.0, 204.0, 16.0), &ts(10.5, false, Rgba::from_rgb8(214, 245, 227, 1.0), TextAlign::Left, true));
    surface.draw_lucide_icon(LucideIcon::Bell, RectF::new(hero.x + 14.0, hero.y + 123.5, 11.0, 11.0), Rgba::from_rgb8(159, 184, 171, 1.0), 2.0);
    let notif_txt = if pr.reminder_enabled { if is_en { "Notif at adzan" } else { "Notif saat adzan" } } else { if is_en { "Reminders off" } else { "Pengingat mati" } };
    surface.draw_text(notif_txt, RectF::new(hero.x + 29.0, hero.y + 121.0, 188.0, 16.0), &ts(10.5, false, Rgba::from_rgb8(159, 184, 171, 1.0), TextAlign::Left, true));

    let rx = area.x + 244.0;
    let rw = (area.w - 244.0).max(160.0);
    let list_bg = if pal.light { pal.card_bg } else { Rgba::WHITE.with_alpha(0.055) };
    surface.draw_rounded_rect(RectF::new(rx, area.y, rw, 146.0), 22.0, Some(list_bg), Some((pal.card_border, 1.0)));
    for (idx, (id, time)) in [("Fajr", &pr.timings.fajr), ("Dhuhr", &pr.timings.dhuhr), ("Asr", &pr.timings.asr), ("Maghrib", &pr.timings.maghrib), ("Isha", &pr.timings.isha)].iter().enumerate() {
        let row_r = RectF::new(rx + 6.0, area.y + 4.0 + idx as f32 * 28.0, rw - 12.0, 27.0);
        let is_next = next.next_prayer == *id && !next.is_tomorrow;
        let completed = pr.completed_prayers.iter().any(|p| p == id);
        if is_next { surface.draw_rounded_rect(row_r, 13.5, Some(green.with_alpha(0.14)), Some((green.with_alpha(0.40), 1.0))); }
        surface.draw_text(prayer_label(id, is_en), RectF::new(row_r.x + 10.0, row_r.y, 74.0, 27.0), &ts(13.0, true, pal.fg, TextAlign::Left, true));
        if is_next {
            let badge_r = RectF::new(row_r.x + 84.0, row_r.y + 6.0, 36.0, 15.0);
            surface.draw_rounded_rect(badge_r, 5.0, Some(green), None);
            surface.draw_text("NEXT", badge_r, &ts(8.5, true, Rgba::from_rgb8(4, 33, 15, 1.0), TextAlign::Center, false));
        }
        surface.draw_text(time, RectF::new(row_r.x + row_r.w - 80.0, row_r.y, 48.0, 27.0), &ts(13.0, true, if is_next { green } else { pal.fg }, TextAlign::Right, false));
        let chk_r = RectF::new(row_r.x + row_r.w - 25.0, row_r.y + 2.5, 22.0, 22.0);
        if completed {
            surface.draw_rounded_rect(chk_r, 11.0, Some(green), None);
            surface.draw_lucide_icon(LucideIcon::Check, RectF::new(chk_r.x + 5.0, chk_r.y + 5.0, 12.0, 12.0), Rgba::from_rgb8(4, 33, 15, 1.0), 2.4);
        } else {
            surface.draw_rounded_rect(chk_r, 11.0, None, Some((if hovered(ctx, chk_r) { green } else { pal.track_bg }, 1.5)));
        }
        hits.push(HitRegion { rect: chk_r, action: HitAction::PrayerToggle((*id).to_string()), is_slider: false });
    }
}

fn prayer_label(id: &str, is_en: bool) -> &'static str {
    match (id, is_en) {
        ("Fajr", true) => "Fajr", ("Fajr", false) => "Subuh",
        ("Dhuhr", true) => "Dhuhr", ("Dhuhr", false) => "Dzuhur",
        ("Asr", true) => "Asr", ("Asr", false) => "Ashar",
        ("Maghrib", _) => "Maghrib",
        ("Isha", true) => "Isha", ("Isha", false) => "Isya",
        _ => "Prayer",
    }
}
