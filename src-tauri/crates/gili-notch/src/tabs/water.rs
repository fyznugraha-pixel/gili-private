use crate::icons::draw_bell_icon;
use crate::model::{NotchHitAction, NotchHitMap};
use crate::tabs::icons_media::draw_sliders_horizontal;
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::{GfxCanvas, GradientStop};
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct WaterHourSlot {
    pub label: String,
    pub height_px: f32,
    pub opacity: f32,
    pub has_intake: bool,
}

#[derive(Debug, Clone)]
pub struct WaterTabState {
    pub current_ml: u32,
    pub target_ml: u32,
    pub default_cup_ml: u32,
    pub streak_days: u32,
    pub reminder_enabled: bool,
    pub next_reminder: String,
    pub slots: Vec<WaterHourSlot>,
}

impl Default for WaterTabState {
    fn default() -> Self {
        Self {
            current_ml: 1500,
            target_ml: 2500,
            default_cup_ml: 250,
            streak_days: 5,
            reminder_enabled: true,
            next_reminder: "14:15".into(),
            slots: vec![
                WaterHourSlot { label: "08".into(), height_px: 19.0, opacity: 0.55, has_intake: true },
                WaterHourSlot { label: "10".into(), height_px: 26.0, opacity: 1.0, has_intake: true },
                WaterHourSlot { label: "12".into(), height_px: 26.0, opacity: 1.0, has_intake: true },
                WaterHourSlot { label: "14".into(), height_px: 0.0, opacity: 0.0, has_intake: false },
                WaterHourSlot { label: "16".into(), height_px: 0.0, opacity: 0.0, has_intake: false },
                WaterHourSlot { label: "18".into(), height_px: 0.0, opacity: 0.0, has_intake: false },
                WaterHourSlot { label: "20".into(), height_px: 0.0, opacity: 0.0, has_intake: false },
            ],
        }
    }
}

fn draw_droplet_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let s = rect.w.min(rect.h);
    let cx = rect.center_x();
    let y = rect.y + (rect.h - s) * 0.5;
    let pts = [
        PointF::new(cx, y + s * 0.12),
        PointF::new(cx + s * 0.28, y + s * 0.52),
        PointF::new(cx + s * 0.24, y + s * 0.76),
        PointF::new(cx, y + s * 0.88),
        PointF::new(cx - s * 0.24, y + s * 0.76),
        PointF::new(cx - s * 0.28, y + s * 0.52),
    ];
    canvas.draw_polyline(&pts, color, sw, true, true);
}

/// Exact port of `WaterReminderPanel.tsx` + `WaterCapsuleView.tsx` inside expanded `PanelFrame`.
pub fn paint_water_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &WaterTabState,
    _is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    // Outer `padding: 0 28px`, vertically centered `h = 136px`, `gap-4 = 16px`
    let inner = RectF::new(
        content_rect.x + 28.0,
        content_rect.center_y() - 67.5,
        (content_rect.w - 56.0).max(0.0),
        136.0,
    );

    let accent = RgbaColor::rgb(56, 189, 248);
    let accent_deep = RgbaColor::rgb(2, 132, 199);
    let pct = if state.target_ml > 0 {
        ((state.current_ml as f32 / state.target_ml as f32) * 100.0).round().clamp(0.0, 100.0) as u32
    } else {
        0
    };

    // 1. Left Water Capsule (`68x136`, viewBox `76x150`)
    let cap_r = RectF::new(inner.x, inner.y, 68.0, 136.0);
    let cap_in = cap_r.inset(2.0, 2.0);
    let clipped = canvas.push_clip_rounded_rect(cap_in, 32.0);
    let fill_h = (pct as f32 / 100.0) * (cap_in.h - 4.0);
    let wave_y = cap_in.bottom() - fill_h;
    if pct > 0 {
        // Back subtle wave layer
        canvas.fill_rect(
            RectF::new(cap_in.x, (wave_y - 3.0).max(cap_in.y), cap_in.w, cap_in.bottom() - (wave_y - 3.0)),
            accent.with_alpha(0.35),
        );
        let stops = [
            GradientStop { pos: 0.0, color: accent },
            GradientStop { pos: 1.0, color: accent_deep },
        ];
        canvas.fill_linear_gradient_rect(
            RectF::new(cap_in.x, wave_y, cap_in.w, cap_in.bottom() - wave_y),
            PointF::new(cap_in.x, wave_y),
            PointF::new(cap_in.x, cap_in.bottom()),
            &stops,
        );
    }
    let ink_col = if pct >= 50 { RgbaColor::rgb(4, 32, 46) } else { RgbaColor::WHITE };
    let pct_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 15.5,
        weight: 700,
        color: ink_col,
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: -0.02,
        no_wrap: true,
    };
    canvas.draw_text(cap_r, &format!("{pct}%"), pct_s);
    if clipped {
        canvas.pop_layer();
    }
    canvas.stroke_rounded_rect(cap_r.inset(1.0, 1.0), 33.0, RgbaColor::rgb(42, 42, 49), 1.8);
    // Subtle left glass curvature highlight
    canvas.draw_line(
        PointF::new(cap_r.x + 8.5, cap_r.y + 24.0),
        PointF::new(cap_r.x + 8.5, cap_r.bottom() - 24.0),
        RgbaColor::new(255, 255, 255, 0.22),
        2.0,
        true,
    );

    // 2. Right Quick Intake Controls (`w-[188px]`)
    let right_x = inner.right() - 188.0;
    let right_w = 188.0;
    let controls_top = inner.center_y() - 57.0; // (34 + 6 + 38 + 6 + 30) / 2 = 57px

    // Stepper: `- 250 ml +` (`h = 34px rounded-full bg-[#17171c]`)
    let step_r = RectF::new(right_x, controls_top, right_w, 34.0);
    canvas.fill_rounded_rect(step_r, 17.0, RgbaColor::rgb(23, 23, 28));
    let scy = step_r.center_y();
    let fg_btn = RgbaColor::rgb(228, 228, 231);
    canvas.draw_line(PointF::new(step_r.x + 14.0, scy), PointF::new(step_r.x + 22.0, scy), fg_btn, 1.8, true);
    canvas.draw_line(PointF::new(step_r.right() - 22.0, scy), PointF::new(step_r.right() - 14.0, scy), fg_btn, 1.8, true);
    canvas.draw_line(PointF::new(step_r.right() - 18.0, scy - 4.0), PointF::new(step_r.right() - 18.0, scy + 4.0), fg_btn, 1.8, true);

    let cup_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 13.0,
        weight: 700,
        color: RgbaColor::WHITE,
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(step_r, &format!("{} ml", state.default_cup_ml), cup_s);
    hit_map.push(
        RectF::new(step_r.x, step_r.y, 44.0, step_r.h),
        NotchHitAction::TabAction("water:cup_dec".into()),
    );
    hit_map.push(
        RectF::new(step_r.right() - 44.0, step_r.y, 44.0, step_r.h),
        NotchHitAction::TabAction("water:cup_inc".into()),
    );

    // Big Drink Button (`h = 38px rounded-full bg-[#38BDF8] text-[#04202e]`)
    let drink_r = RectF::new(right_x, step_r.bottom() + 6.0, right_w, 38.0);
    canvas.fill_rounded_rect(drink_r, 19.0, accent);
    hit_map.push(drink_r, NotchHitAction::TabAction("water:drink".into()));
    let drink_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 14.0,
        weight: 700,
        color: RgbaColor::rgb(4, 32, 46),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let dtw = canvas.measure_text("Drink", drink_s, 80.0).width;
    let dsx = drink_r.center_x() - (15.0 + 8.0 + dtw) * 0.5;
    draw_droplet_icon(canvas, RectF::new(dsx, drink_r.center_y() - 7.5, 15.0, 15.0), RgbaColor::rgb(4, 32, 46), 1.8);
    canvas.draw_text(RectF::new(dsx + 23.0, drink_r.y, dtw + 4.0, 38.0), "Drink", drink_s);

    // Dual Outline Buttons: History | Settings (`h = 30px`)
    let sub_y = drink_r.bottom() + 6.0;
    let half_w = (right_w - 6.0) * 0.5;
    let hist_r = RectF::new(right_x, sub_y, half_w, 30.0);
    let set_r = RectF::new(right_x + half_w + 6.0, sub_y, half_w, 30.0);
    let sub_btn_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.5,
        weight: 500,
        color: RgbaColor::rgb(228, 228, 231),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    for (r, lbl, is_hist) in [(hist_r, "History", true), (set_r, "Settings", false)] {
        canvas.stroke_rounded_rect(r.inset(0.5, 0.5), 14.5, RgbaColor::rgb(42, 42, 49), 1.0);
        let tw = canvas.measure_text(lbl, sub_btn_s, 70.0).width;
        let sx = r.center_x() - (12.0 + 6.0 + tw) * 0.5;
        let ir = RectF::new(sx, r.center_y() - 6.0, 12.0, 12.0);
        if is_hist {
            canvas.stroke_circle(PointF::new(ir.center_x(), ir.center_y()), 4.8, fg_btn, 1.2);
            canvas.draw_polyline(
                &[
                    PointF::new(ir.center_x(), ir.center_y() - 2.8),
                    PointF::new(ir.center_x(), ir.center_y()),
                    PointF::new(ir.center_x() + 2.2, ir.center_y() + 1.4),
                ],
                fg_btn,
                1.2,
                true,
                false,
            );
        } else {
            draw_sliders_horizontal(canvas, ir, fg_btn, 1.2);
        }
        canvas.draw_text(RectF::new(sx + 18.0, r.y, tw + 4.0, 30.0), lbl, sub_btn_s);
        if !is_hist {
            hit_map.push(r, NotchHitAction::ToggleSettings);
        }
    }

    // 3. Center Stats & 2-Hour Bar Chart
    let cx = cap_r.right() + 16.0;
    let cw = (right_x - 16.0 - cx).max(120.0);

    // Top row: droplet + "Water today" + Streak Pill
    draw_droplet_icon(canvas, RectF::new(cx, inner.y + 3.0, 12.0, 12.0), accent, 1.5);
    let wt_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.5,
        weight: 400,
        color: RgbaColor::rgb(161, 161, 170),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let wtw = canvas.measure_text("Water today", wt_s, 110.0).width;
    canvas.draw_text(RectF::new(cx + 18.0, inner.y, wtw + 4.0, 19.0), "Water today", wt_s);

    let streak_r = RectF::new(cx + 18.0 + wtw + 6.0, inner.y, 38.0, 19.0);
    canvas.fill_rounded_rect(streak_r, 9.5, RgbaColor::new(251, 146, 60, 0.16));
    let orange = RgbaColor::rgb(251, 146, 60);
    canvas.fill_circle(PointF::new(streak_r.x + 12.0, streak_r.center_y() + 1.0), 3.6, orange);
    let strk_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 700,
        color: orange,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(streak_r.x + 20.0, streak_r.y, 18.0, 19.0), &state.streak_days.to_string(), strk_s);

    // Middle Row: Reminder Toggle Pill (`h-[21px]`)
    let rem_y = inner.y + 23.0;
    let rem_txt = if state.reminder_enabled {
        format!("On · {}", state.next_reminder)
    } else {
        "Off".into()
    };
    let rem_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: 700,
        color: if state.reminder_enabled { RgbaColor::rgb(125, 211, 252) } else { RgbaColor::rgb(163, 163, 163) },
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let rtw = canvas.measure_text(&rem_txt, rem_s, 120.0).width;
    let rem_w = (8.0 + 10.5 + 6.0 + rtw + 8.0 + 18.0 + 8.0).ceil();
    let rem_r = RectF::new(cx, rem_y, rem_w, 21.0);
    let (rbg, rbd) = if state.reminder_enabled {
        (RgbaColor::new(14, 165, 233, 0.15), RgbaColor::new(56, 189, 248, 0.30))
    } else {
        (RgbaColor::new(255, 255, 255, 0.06), RgbaColor::new(255, 255, 255, 0.10))
    };
    canvas.fill_rounded_rect(rem_r, 10.5, rbg);
    canvas.stroke_rounded_rect(rem_r.inset(0.5, 0.5), 10.0, rbd, 1.0);
    draw_bell_icon(canvas, RectF::new(rem_r.x + 8.0, rem_r.center_y() - 5.25, 10.5, 10.5), rem_s.color, 1.2);
    canvas.draw_text(RectF::new(rem_r.x + 24.5, rem_r.y, rtw + 4.0, 21.0), &rem_txt, rem_s);

    // Mini iOS switch track inside reminder pill
    let sw_r = RectF::new(rem_r.right() - 8.0 - 18.0, rem_r.center_y() - 5.5, 18.0, 11.0);
    canvas.fill_rounded_rect(
        sw_r,
        5.5,
        if state.reminder_enabled { accent } else { RgbaColor::rgb(82, 82, 82) },
    );
    let knob_x = if state.reminder_enabled { sw_r.right() - 5.5 } else { sw_r.x + 5.5 };
    canvas.fill_circle(PointF::new(knob_x, sw_r.center_y()), 3.5, RgbaColor::WHITE);

    // Giant Numbers: `1.5 / 2.5 L`
    let num_y = rem_r.bottom() + 4.0;
    let cur_str = format!("{:.1}", state.current_ml as f32 / 1000.0);
    let tgt_str = format!("/ {:.1} L", state.target_ml as f32 / 1000.0);
    let big_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 44.0,
        weight: 700,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Bottom,
        tabular_nums: true,
        tracking_em: -0.045,
        no_wrap: true,
    };
    let bw = canvas.measure_text(&cur_str, big_s, 140.0).width;
    canvas.draw_text(RectF::new(cx, num_y, bw + 6.0, 44.0), &cur_str, big_s);

    let sub_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 15.0,
        weight: 500,
        color: RgbaColor::rgb(113, 113, 122),
        align: TextAlign::Left,
        valign: VAlign::Bottom,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(cx + bw + 6.0, num_y + 17.0, 100.0, 24.0), &tgt_str, sub_s);

    // Bottom 2-hour distribution bars
    let n = state.slots.len().max(1);
    let bgap = 6.0;
    let col_w = (cw - (n - 1) as f32 * bgap) / n as f32;
    let chart_bot = inner.bottom() - 12.0;
    let lbl_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 9.5,
        weight: 500,
        color: RgbaColor::rgb(113, 113, 122),
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    for (i, slot) in state.slots.iter().enumerate() {
        let sx = cx + i as f32 * (col_w + bgap);
        if slot.has_intake {
            let h = slot.height_px.clamp(4.0, 26.0);
            canvas.fill_rounded_rect(
                RectF::new(sx, chart_bot - h, col_w, h),
                4.0,
                accent.with_alpha(slot.opacity.clamp(0.3, 1.0)),
            );
        } else {
            canvas.stroke_rounded_rect(
                RectF::new(sx + 0.5, chart_bot - 3.5, (col_w - 1.0).max(2.0), 3.0),
                1.5,
                RgbaColor::rgb(52, 52, 60),
                1.0,
            );
        }
        canvas.draw_text(RectF::new(sx, chart_bot + 2.0, col_w, 10.0), &slot.label, lbl_s);
    }
}
