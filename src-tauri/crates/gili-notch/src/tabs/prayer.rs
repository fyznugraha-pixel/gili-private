use crate::icons::{
    draw_bell_icon, draw_chevron_left, draw_chevron_right, draw_settings_icon,
};
use crate::model::{NotchHitAction, NotchHitMap};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::{GfxCanvas, GradientStop};
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct PrayerRowItem {
    pub name: String,
    pub time: String,
    pub is_next: bool,
    pub is_completed: bool,
    pub is_past: bool,
    pub notif_on: bool,
    pub milestone_pct: f32,
}

#[derive(Debug, Clone)]
pub struct PrayerTabState {
    pub location_name: String,
    pub next_prayer_name: String,
    pub next_prayer_time: String,
    pub countdown_text: String,
    pub ring_fraction: f32,
    pub imsak_time: String,
    pub sunrise_time: String,
    pub notif_summary: String,
    pub day_progress_pct: f32,
    pub unread_notifications: u32,
    pub rows: Vec<PrayerRowItem>,
}

impl Default for PrayerTabState {
    fn default() -> Self {
        Self {
            location_name: "Jakarta".into(),
            next_prayer_name: "Dhuhr".into(),
            next_prayer_time: "11:48".into(),
            countdown_text: "2h 7m".into(),
            ring_fraction: 0.722,
            imsak_time: "04:01".into(),
            sunrise_time: "05:31".into(),
            notif_summary: "Notif -10m & at adzan".into(),
            day_progress_pct: 36.6,
            unread_notifications: 3,
            rows: vec![
                PrayerRowItem { name: "Fajr".into(), time: "04:11".into(), is_next: false, is_completed: true, is_past: true, notif_on: true, milestone_pct: 0.0 },
                PrayerRowItem { name: "Dhuhr".into(), time: "11:48".into(), is_next: true, is_completed: false, is_past: false, notif_on: true, milestone_pct: 50.7 },
                PrayerRowItem { name: "Asr".into(), time: "15:11".into(), is_next: false, is_completed: false, is_past: false, notif_on: true, milestone_pct: 73.3 },
                PrayerRowItem { name: "Maghrib".into(), time: "17:58".into(), is_next: false, is_completed: false, is_past: false, notif_on: true, milestone_pct: 91.8 },
                PrayerRowItem { name: "Isha".into(), time: "19:12".into(), is_next: false, is_completed: false, is_past: false, notif_on: true, milestone_pct: 100.0 },
            ],
        }
    }
}

/// Exact port of `PrayerReminderPanel.tsx` + `PrayerMainView.tsx` (custom title bar + hero card + 5-prayer list + celestial timeline).
pub fn paint_prayer_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &PrayerTabState,
    _is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    let accent = RgbaColor::rgb(48, 209, 88);
    let inner = RectF::new(
        content_rect.x + 24.0,
        content_rect.y,
        (content_rect.w - 48.0).max(0.0),
        (content_rect.h - 2.0).max(0.0),
    );

    // 1. Custom Header Row (`mt-1 mb-1 h-8 = 32px`) matching PanelNavHeader
    let hdr_r = RectF::new(inner.x, inner.y + 3.0, inner.w, 32.0);
    let btn_bg = RgbaColor::rgb(23, 23, 28);
    let btn_fg = RgbaColor::rgb(228, 228, 231);

    // Left: [Prev] [Bell] [Location Pill]
    let prev_r = RectF::new(hdr_r.x, hdr_r.y, 32.0, 32.0);
    canvas.fill_circle(PointF::new(prev_r.center_x(), prev_r.center_y()), 16.0, btn_bg);
    draw_chevron_left(canvas, prev_r.inset(8.0, 8.0), btn_fg, 1.6);
    hit_map.push(prev_r, NotchHitAction::NavPrev);

    let bell_r = RectF::new(prev_r.right() + 8.0, hdr_r.y, 32.0, 32.0);
    canvas.fill_circle(PointF::new(bell_r.center_x(), bell_r.center_y()), 16.0, btn_bg);
    draw_bell_icon(canvas, bell_r.inset(8.5, 8.5), btn_fg, 1.5);
    if state.unread_notifications > 0 {
        canvas.fill_circle(PointF::new(bell_r.right() - 8.0, bell_r.y + 8.0), 4.0, RgbaColor::rgb(59, 130, 246));
    }
    hit_map.push(bell_r, NotchHitAction::ToggleNotifications);

    // Location Pill (`h=28 rounded-[14px] bg-white/[0.07]`) with `GPS` badge
    let loc_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.5,
        weight: 600,
        color: RgbaColor::rgb(212, 212, 216),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let gps_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: 400,
        color: RgbaColor::rgb(113, 113, 122),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let lw = canvas.measure_text(&state.location_name, loc_s, 110.0).width;
    let gw = canvas.measure_text("GPS", gps_s, 40.0).width;
    let loc_w = (20.0 + 11.0 + 5.0 + lw + 5.0 + gw).min(175.0);
    let loc_r = RectF::new(bell_r.right() + 8.0, hdr_r.y + 2.0, loc_w, 28.0);
    canvas.fill_rounded_rect(loc_r, 14.0, RgbaColor::new(255, 255, 255, 0.07));
    canvas.stroke_rounded_rect(loc_r.inset(0.5, 0.5), 13.5, RgbaColor::new(255, 255, 255, 0.06), 1.0);
    canvas.stroke_circle(PointF::new(loc_r.x + 15.0, loc_r.center_y() - 1.5), 3.0, accent, 1.3);
    canvas.draw_text_ellipsis(RectF::new(loc_r.x + 25.0, loc_r.y, lw + 3.0, 28.0), &state.location_name, loc_s);
    canvas.draw_text(RectF::new(loc_r.x + 25.0 + lw + 5.0, loc_r.y, gw + 4.0, 28.0), "GPS", gps_s);

    // Centered Title ("Prayer")
    let title_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 18.0,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: -0.01,
        no_wrap: true,
    };
    canvas.draw_text(hdr_r, "Prayer", title_s);

    // Right: [Reminders Green Pill] [Settings] [Next]
    let next_r = RectF::new(hdr_r.right() - 32.0, hdr_r.y, 32.0, 32.0);
    let set_r = RectF::new(next_r.x - 8.0 - 32.0, hdr_r.y, 32.0, 32.0);
    let rem_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.5,
        weight: 700,
        color: RgbaColor::rgb(4, 33, 15),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let rem_tw = canvas.measure_text("Reminders", rem_s, 100.0).width;
    let rem_w = (9.0 + 12.5 + 5.0 + rem_tw + 12.0).ceil();
    let rem_r = RectF::new(set_r.x - 8.0 - rem_w, hdr_r.y + 2.0, rem_w, 28.0);
    let rem_clip = canvas.push_clip_rounded_rect(rem_r, 14.0);
    let rem_stops = [
        GradientStop { pos: 0.0, color: RgbaColor::rgb(59, 224, 122) },
        GradientStop { pos: 1.0, color: RgbaColor::rgb(34, 197, 94) },
    ];
    canvas.fill_linear_gradient_rect(
        rem_r,
        PointF::new(rem_r.x, rem_r.y),
        PointF::new(rem_r.x, rem_r.bottom()),
        &rem_stops,
    );
    if rem_clip {
        canvas.pop_layer();
    }
    draw_bell_icon(canvas, RectF::new(rem_r.x + 9.0, rem_r.center_y() - 6.25, 12.5, 12.5), RgbaColor::rgb(4, 33, 15), 1.5);
    canvas.draw_text(RectF::new(rem_r.x + 26.5, rem_r.y, rem_tw + 4.0, 28.0), "Reminders", rem_s);

    canvas.fill_circle(PointF::new(set_r.center_x(), set_r.center_y()), 16.0, btn_bg);
    draw_settings_icon(canvas, set_r.inset(8.5, 8.5), btn_fg, 1.5);
    hit_map.push(set_r, NotchHitAction::ToggleSettings);
    canvas.fill_circle(PointF::new(next_r.center_x(), next_r.center_y()), 16.0, btn_bg);
    draw_chevron_right(canvas, next_r.inset(8.0, 8.0), btn_fg, 1.6);
    hit_map.push(next_r, NotchHitAction::NavNext);

    // 2. 2-Column Main Section (`mt-[5px]`, `gap: 12`, `h: 146`)
    let main_y = hdr_r.bottom() + 9.0; // mb-1 (4) + marginTop 5
    let hero_r = RectF::new(inner.x, main_y, 232.0, 146.0);
    paint_hero_card(canvas, hero_r, state, accent);

    let list_r = RectF::new(hero_r.right() + 12.0, main_y, (inner.right() - (hero_r.right() + 12.0)).max(200.0), 146.0);
    paint_prayer_list_card(canvas, list_r, state, accent);

    // 3. Bottom Day Progress Timeline (`margin: 8px 8px 0`, `h: 24px`)
    let tl_r = RectF::new(inner.x + 8.0, hero_r.bottom() + 8.0, inner.w - 16.0, 24.0);
    paint_day_timeline(canvas, tl_r, state, accent);
}

fn paint_hero_card(canvas: &mut GfxCanvas<'_>, rect: RectF, state: &PrayerTabState, accent: RgbaColor) {
    let clipped = canvas.push_clip_rounded_rect(rect, 22.0);
    let stops = [
        GradientStop { pos: 0.0, color: RgbaColor::rgb(14, 59, 44) },
        GradientStop { pos: 0.52, color: RgbaColor::rgb(10, 33, 25) },
        GradientStop { pos: 1.0, color: RgbaColor::rgb(6, 11, 9) },
    ];
    canvas.fill_linear_gradient_rect(
        rect,
        PointF::new(rect.x + rect.w * 0.25, rect.y),
        PointF::new(rect.x + rect.w * 0.72, rect.bottom()),
        &stops,
    );
    let glow_stops = [
        GradientStop { pos: 0.0, color: RgbaColor::new(48, 209, 88, 0.32) },
        GradientStop { pos: 0.68, color: RgbaColor::new(48, 209, 88, 0.0) },
    ];
    canvas.fill_radial_gradient_rect(
        rect,
        PointF::new(rect.right() - 45.0, rect.y + 35.0),
        105.0,
        105.0,
        &glow_stops,
    );
    if clipped {
        canvas.pop_layer();
    }
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 21.5, RgbaColor::new(48, 209, 88, 0.28), 1.0);

    let px = rect.x + 14.0;
    let py = rect.y + 10.0;

    // Green dot + "NEXT PRAYER"
    canvas.fill_circle(PointF::new(px + 3.0, py + 6.0), 3.0, accent);
    let k_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 700,
        color: accent,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.14,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(px + 13.0, py, 130.0, 12.0), "NEXT PRAYER", k_s);

    let name_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 25.0,
        weight: 700,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: -0.03,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(px, py + 16.0, 130.0, 27.0), &state.next_prayer_name, name_s);

    let time_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 30.0,
        weight: 300,
        color: RgbaColor::rgb(233, 255, 241),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: -0.03,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(px, py + 44.0, 130.0, 31.0), &state.next_prayer_time, time_s);

    // Right 70x70 Progress Ring (`r=28, sw=6`)
    let rc = PointF::new(rect.right() - 14.0 - 35.0, py + 35.0);
    canvas.stroke_circle(rc, 28.0, RgbaColor::new(255, 255, 255, 0.10), 6.0);
    if state.ring_fraction > 0.005 {
        canvas.draw_arc(rc, 28.0, -90.0, 360.0 * state.ring_fraction.clamp(0.0, 1.0), accent, 6.0, true);
    }
    let cd_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 13.5,
        weight: 700,
        color: RgbaColor::WHITE,
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: -0.02,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(rc.x - 30.0, rc.y - 12.0, 60.0, 15.0), &state.countdown_text, cd_s);
    let left_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 400,
        color: RgbaColor::rgb(142, 142, 147),
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(rc.x - 24.0, rc.y + 3.0, 48.0, 12.0), "left", left_s);

    // Bottom Divider + Imsak/Sunrise + Notif summary
    let div_y = py + 82.0;
    canvas.draw_line(
        PointF::new(px, div_y),
        PointF::new(rect.right() - 14.0, div_y),
        RgbaColor::new(255, 255, 255, 0.10),
        1.0,
        false,
    );
    let meta_l = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 400,
        color: RgbaColor::rgb(159, 184, 171),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let mut meta_r = meta_l;
    meta_r.align = TextAlign::Right;
    canvas.draw_text(RectF::new(px, div_y + 5.0, 100.0, 14.0), &format!("Imsak {}", state.imsak_time), meta_l);
    canvas.draw_text(RectF::new(rect.right() - 14.0 - 108.0, div_y + 5.0, 108.0, 14.0), &format!("Sunrise {}", state.sunrise_time), meta_r);

    let sum_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 400,
        color: RgbaColor::rgb(127, 168, 150),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    draw_bell_icon(canvas, RectF::new(px, div_y + 24.0, 11.0, 11.0), sum_s.color, 1.2);
    canvas.draw_text_ellipsis(RectF::new(px + 17.0, div_y + 22.0, rect.w - 45.0, 15.0), &state.notif_summary, sum_s);
}

fn paint_prayer_list_card(canvas: &mut GfxCanvas<'_>, rect: RectF, state: &PrayerTabState, accent: RgbaColor) {
    canvas.fill_rounded_rect(rect, 22.0, RgbaColor::new(255, 255, 255, 0.055));
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 21.5, RgbaColor::new(255, 255, 255, 0.07), 1.0);

    let cin = RectF::new(rect.x + 6.0, rect.y + 4.0, rect.w - 12.0, rect.h - 8.0);
    let row_h = 27.0_f32;
    let total_rows = state.rows.len().min(5);
    let gap = if total_rows > 1 {
        ((cin.h - total_rows as f32 * row_h) / (total_rows - 1) as f32).max(0.0)
    } else {
        0.0
    };

    for (idx, row) in state.rows.iter().take(5).enumerate() {
        let ry = cin.y + idx as f32 * (row_h + gap);
        let rr = RectF::new(cin.x, ry, cin.w, row_h);
        let alpha = if row.is_next { 1.0 } else if row.is_past { if row.is_completed { 0.85 } else { 0.50 } } else { 1.0 };

        if row.is_next {
            canvas.fill_rounded_rect(rr, 13.5, RgbaColor::new(48, 209, 88, 0.13));
            canvas.stroke_rounded_rect(rr.inset(0.5, 0.5), 13.0, RgbaColor::new(48, 209, 88, 0.40), 1.0);
        } else if idx + 1 < total_rows {
            canvas.draw_line(
                PointF::new(rr.x + 6.0, rr.bottom() - 0.5),
                PointF::new(rr.right() - 6.0, rr.bottom() - 0.5),
                RgbaColor::new(255, 255, 255, 0.06),
                1.0,
                false,
            );
        }

        let rcy = rr.center_y();
        draw_prayer_row_icon(canvas, idx, PointF::new(rr.x + 20.0, rcy), alpha);

        let name_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.5,
            weight: 600,
            color: RgbaColor::new(245, 245, 247, alpha),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: -0.01,
            no_wrap: true,
        };
        let nw = canvas.measure_text(&row.name, name_s, 110.0).width;
        canvas.draw_text(RectF::new(rr.x + 39.0, rr.y, nw + 4.0, row_h), &row.name, name_s);

        if row.is_next {
            let badge = RectF::new(rr.x + 39.0 + nw + 8.0, rcy - 7.5, 36.0, 15.0);
            canvas.fill_rounded_rect(badge, 6.0, accent);
            let bs = TextStyle {
                family: FontFamilyKind::Sans,
                size: 9.0,
                weight: 700,
                color: RgbaColor::rgb(4, 33, 15),
                align: TextAlign::Center,
                valign: VAlign::Center,
                tabular_nums: false,
                tracking_em: 0.08,
                no_wrap: true,
            };
            canvas.draw_text(badge, "NEXT", bs);
        }

        // Right cluster: Time + Bell + Check circle (24x24)
        let chk_c = PointF::new(rr.right() - 14.0, rcy);
        if row.is_completed {
            canvas.fill_circle(chk_c, 12.0, accent.with_alpha(alpha));
            canvas.draw_polyline(
                &[
                    PointF::new(chk_c.x - 4.5, chk_c.y),
                    PointF::new(chk_c.x - 1.2, chk_c.y + 3.2),
                    PointF::new(chk_c.x + 4.8, chk_c.y - 3.2),
                ],
                RgbaColor::rgb(4, 33, 15),
                2.0,
                true,
                false,
            );
        } else {
            let ring_c = if row.is_next {
                RgbaColor::new(48, 209, 88, 0.90)
            } else {
                RgbaColor::new(255, 255, 255, 0.22 * alpha)
            };
            canvas.stroke_circle(chk_c, 11.2, ring_c, 1.6);
        }

        let bell_col = if row.notif_on {
            if row.is_next { RgbaColor::rgb(161, 240, 189) } else { RgbaColor::new(142, 142, 147, alpha) }
        } else {
            RgbaColor::new(99, 99, 102, alpha)
        };
        draw_bell_icon(canvas, RectF::new(chk_c.x - 36.0, rcy - 7.0, 14.0, 14.0), bell_col, 1.3);

        let tm_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 14.0,
            weight: 600,
            color: if row.is_next { accent } else { RgbaColor::new(245, 245, 247, alpha) },
            align: TextAlign::Right,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: -0.01,
            no_wrap: true,
        };
        canvas.draw_text(RectF::new(chk_c.x - 102.0, rr.y, 50.0, row_h), &row.time, tm_s);
    }
}

fn draw_prayer_row_icon(canvas: &mut GfxCanvas<'_>, idx: usize, c: PointF, alpha: f32) {
    match idx {
        0 => {
            // Fajr: sunrise over horizon
            let col = RgbaColor::new(245, 158, 11, alpha);
            canvas.draw_line(PointF::new(c.x - 6.5, c.y + 4.5), PointF::new(c.x + 6.5, c.y + 4.5), col, 1.3, true);
            canvas.draw_arc(PointF::new(c.x, c.y + 4.0), 3.6, 180.0, 180.0, col, 1.3, true);
            canvas.draw_line(PointF::new(c.x, c.y - 5.0), PointF::new(c.x, c.y - 2.0), col, 1.3, true);
            canvas.draw_line(PointF::new(c.x - 4.5, c.y - 1.5), PointF::new(c.x - 3.0, c.y), col, 1.2, true);
            canvas.draw_line(PointF::new(c.x + 4.5, c.y - 1.5), PointF::new(c.x + 3.0, c.y), col, 1.2, true);
        }
        1 => {
            // Dhuhr: sun with 8 rays
            let col = RgbaColor::new(250, 204, 21, alpha);
            canvas.stroke_circle(c, 3.0, col, 1.3);
            for k in 0..8 {
                let a = (k as f32) * std::f32::consts::FRAC_PI_4;
                canvas.draw_line(
                    PointF::new(c.x + a.cos() * 4.6, c.y + a.sin() * 4.6),
                    PointF::new(c.x + a.cos() * 6.5, c.y + a.sin() * 6.5),
                    col,
                    1.2,
                    true,
                );
            }
        }
        2 => {
            // Asr: warm afternoon sun + cloud
            let col = RgbaColor::new(251, 191, 36, alpha);
            canvas.stroke_circle(PointF::new(c.x - 1.5, c.y - 1.5), 2.8, col, 1.2);
            canvas.stroke_rounded_rect(RectF::new(c.x - 4.5, c.y + 1.0, 9.5, 4.5), 2.2, col, 1.2);
        }
        3 => {
            // Maghrib: sunset over horizon
            let col = RgbaColor::new(249, 115, 22, alpha);
            canvas.draw_line(PointF::new(c.x - 6.5, c.y + 4.5), PointF::new(c.x + 6.5, c.y + 4.5), col, 1.3, true);
            canvas.draw_arc(PointF::new(c.x, c.y + 4.0), 3.6, 180.0, 180.0, col, 1.3, true);
            canvas.draw_line(PointF::new(c.x, c.y - 5.5), PointF::new(c.x, c.y - 1.5), col, 1.2, true);
        }
        _ => {
            // Isha: crescent moon
            let col = RgbaColor::new(165, 180, 252, alpha);
            canvas.draw_arc(c, 5.2, 40.0, 255.0, col, 1.4, true);
            canvas.draw_arc(PointF::new(c.x + 2.2, c.y - 1.6), 3.6, 75.0, 180.0, col, 1.3, true);
        }
    }
}

fn paint_day_timeline(canvas: &mut GfxCanvas<'_>, rect: RectF, state: &PrayerTabState, accent: RgbaColor) {
    let track = RectF::new(rect.x, rect.y, rect.w, 6.0);
    canvas.fill_rounded_rect(track, 3.0, RgbaColor::new(255, 255, 255, 0.10));

    let cur_pct = state.day_progress_pct.clamp(0.0, 100.0) / 100.0;
    let fill_w = rect.w * cur_pct;
    if fill_w > 1.0 {
        let stops = [
            GradientStop { pos: 0.0, color: RgbaColor::rgb(28, 143, 70) },
            GradientStop { pos: 1.0, color: accent },
        ];
        let clipped = canvas.push_clip_rounded_rect(RectF::new(track.x, track.y, fill_w, 6.0), 3.0);
        canvas.fill_linear_gradient_rect(
            RectF::new(track.x, track.y, fill_w, 6.0),
            PointF::new(track.x, track.y),
            PointF::new(track.x + fill_w, track.y),
            &stops,
        );
        if clipped {
            canvas.pop_layer();
        }
    }

    let lbl_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 9.5,
        weight: 500,
        color: RgbaColor::rgb(142, 142, 147),
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.02,
        no_wrap: true,
    };

    for (idx, row) in state.rows.iter().enumerate() {
        let px = rect.x + rect.w * (row.milestone_pct.clamp(0.0, 100.0) / 100.0);
        if (row.milestone_pct - state.day_progress_pct).abs() >= 2.8 {
            if row.is_completed {
                canvas.fill_circle(PointF::new(px, rect.y + 3.0), 7.5, RgbaColor::BLACK);
                canvas.fill_circle(PointF::new(px, rect.y + 3.0), 5.0, accent);
            } else {
                canvas.fill_circle(PointF::new(px, rect.y + 3.0), 5.5, RgbaColor::BLACK);
                canvas.stroke_circle(PointF::new(px, rect.y + 3.0), 5.0, RgbaColor::new(255, 255, 255, 0.30), 2.0);
            }
        }
        let mut s = lbl_s;
        let lr = if idx == 0 {
            s.align = TextAlign::Left;
            RectF::new(rect.x - 4.0, rect.y + 10.0, 44.0, 12.0)
        } else if idx + 1 == state.rows.len() {
            s.align = TextAlign::Right;
            RectF::new(rect.right() - 40.0, rect.y + 10.0, 44.0, 12.0)
        } else {
            let offset = if idx == 3 { -34.0 } else { -20.0 };
            RectF::new(px + offset, rect.y + 10.0, 40.0, 12.0)
        };
        canvas.draw_text(lr, &row.name, s);
    }

    // Celestial Sun indicator at exact tip
    let tip_x = rect.x + fill_w;
    let tip_c = PointF::new(tip_x, rect.y + 3.0);
    let sun_col = RgbaColor::rgb(250, 204, 21);
    canvas.fill_circle(tip_c, 8.5, RgbaColor::BLACK);
    canvas.fill_circle(tip_c, 3.6, sun_col);
    for k in 0..8 {
        let a = (k as f32) * std::f32::consts::FRAC_PI_4;
        canvas.draw_line(
            PointF::new(tip_c.x + a.cos() * 5.2, tip_c.y + a.sin() * 5.2),
            PointF::new(tip_c.x + a.cos() * 7.2, tip_c.y + a.sin() * 7.2),
            sun_col,
            1.2,
            true,
        );
    }
}
