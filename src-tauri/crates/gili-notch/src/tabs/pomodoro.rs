use crate::icons::draw_play_triangle;
use crate::model::{NotchHitAction, NotchHitMap};
use crate::tabs::icons_media::{
    draw_chevron_down, draw_pause_bars, draw_refresh_icon, draw_skip_forward,
    draw_sliders_horizontal,
};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum PomodoroMode {
    #[default]
    Focus,
    ShortBreak,
    LongBreak,
}

#[derive(Debug, Clone)]
pub struct PomodoroTabState {
    pub mode: PomodoroMode,
    pub remaining_seconds: u32,
    pub total_seconds: u32,
    pub is_running: bool,
    pub current_session: u32,
    pub sessions_per_cycle: u32,
    pub completed_today: u32,
    pub focus_minutes_today: u32,
    pub focused_task_title: Option<String>,
}

impl Default for PomodoroTabState {
    fn default() -> Self {
        Self {
            mode: PomodoroMode::Focus,
            remaining_seconds: 18 * 60 + 45,
            total_seconds: 25 * 60,
            is_running: true,
            current_session: 2,
            sessions_per_cycle: 4,
            completed_today: 2,
            focus_minutes_today: 50,
            focused_task_title: Some("Review Direct2D Notch parity screenshots".into()),
        }
    }
}

/// Exact port of `PomodoroPanel.tsx` inside expanded `PanelFrame`.
pub fn paint_pomodoro_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &PomodoroTabState,
    _is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    // Outer `px-6 pb-1 flex items-center gap-5`
    let inner = RectF::new(
        content_rect.x + 24.0,
        content_rect.y,
        (content_rect.w - 48.0).max(0.0),
        (content_rect.h - 4.0).max(0.0),
    );

    let mode_color = match state.mode {
        PomodoroMode::Focus => RgbaColor::rgb(255, 138, 122),
        PomodoroMode::ShortBreak => RgbaColor::rgb(94, 234, 212),
        PomodoroMode::LongBreak => RgbaColor::rgb(56, 130, 246),
    };
    let mode_label = match state.mode {
        PomodoroMode::Focus => "Focus",
        PomodoroMode::ShortBreak => "Break",
        PomodoroMode::LongBreak => "Long break",
    };

    let progress = if state.total_seconds > 0 {
        (state.remaining_seconds as f32 / state.total_seconds as f32).clamp(0.0, 1.0)
    } else {
        1.0
    };
    let elapsed = 1.0 - progress;

    // 1. Left: 152x152 Circular Countdown Ring (`r=64, sw=9`)
    let ring_box = RectF::new(inner.x, inner.center_y() - 76.0, 152.0, 152.0);
    let rc = PointF::new(ring_box.center_x(), ring_box.center_y());
    canvas.stroke_circle(rc, 64.0, RgbaColor::rgb(29, 29, 37), 9.0);
    if progress > 0.005 {
        canvas.draw_arc(rc, 64.0, -90.0, 360.0 * progress, mode_color, 9.0, true);
    }

    let mins = state.remaining_seconds / 60;
    let secs = state.remaining_seconds % 60;
    let time_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 33.0,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: -0.025,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(ring_box.x, rc.y - 24.0, 152.0, 34.0), &format!("{mins:02}:{secs:02}"), time_s);

    let lbl_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 500,
        color: mode_color,
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: -0.01,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(ring_box.x, rc.y + 12.0, 152.0, 16.0), mode_label, lbl_s);

    // 2. Right Column (`gap-5 = 20px`, `flex-col justify-center gap-2 = 8px`)
    // Tailwind v3 collapses `h-6.5` -> 16.5px (`seg_r = 23px`, row = 28px) & `h-9.5` -> 34px.
    // Total stack: 28 + 8 + 34 + 8 + 22 + 8 + 40 = 148px
    let rx = ring_box.right() + 20.0;
    let rw = (inner.right() - rx).max(120.0);
    let mut y = inner.center_y() - 74.0;

    // 2a. Mode Switcher + Settings Button (`row = 28px`, `seg = 23px`)
    let set_btn = RectF::new(rx + rw - 28.0, y, 28.0, 28.0);
    canvas.fill_circle(PointF::new(set_btn.center_x(), set_btn.center_y()), 14.0, RgbaColor::rgb(23, 23, 28));
    draw_sliders_horizontal(canvas, set_btn.inset(7.5, 7.5), RgbaColor::rgb(228, 228, 231), 1.3);
    hit_map.push(set_btn, NotchHitAction::ToggleSettings);

    let seg_r = RectF::new(rx, y + 2.5, rw - 28.0 - 8.0, 23.0);
    canvas.fill_rounded_rect(seg_r, 11.5, RgbaColor::rgb(18, 18, 22));
    canvas.stroke_rounded_rect(seg_r.inset(0.5, 0.5), 11.0, RgbaColor::new(255, 255, 255, 0.05), 1.0);
    let seg_in = seg_r.inset(3.0, 3.0);
    let tw = (seg_in.w - 4.0) / 3.0;
    let modes = [
        (PomodoroMode::Focus, "Focus", "pomo:mode:focus"),
        (PomodoroMode::ShortBreak, "Break", "pomo:mode:short"),
        (PomodoroMode::LongBreak, "Long break", "pomo:mode:long"),
    ];
    for (i, (m, lbl, cmd)) in modes.iter().enumerate() {
        let active = *m == state.mode;
        let br = RectF::new(seg_in.x + i as f32 * (tw + 2.0), seg_in.y, tw, seg_in.h);
        if active {
            canvas.fill_rounded_rect(br, 9.0, RgbaColor::rgb(42, 42, 49));
        }
        let ms = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: if active { 600 } else { 500 },
            color: if active { RgbaColor::WHITE } else { RgbaColor::rgb(161, 161, 170) },
            align: TextAlign::Center,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text_ellipsis(br, lbl, ms);
        hit_map.push(br, NotchHitAction::TabAction((*cmd).into()));
    }
    y += 28.0 + 8.0;

    // 2b. Task Selector (`h = 34px rounded-xl bg-[#101015] border-[#1e1e25] px-2.5`)
    let task_r = RectF::new(rx, y, rw, 34.0);
    canvas.fill_rounded_rect(task_r, 12.0, RgbaColor::rgb(16, 16, 21));
    canvas.stroke_rounded_rect(task_r.inset(0.5, 0.5), 11.5, RgbaColor::rgb(30, 30, 37), 1.0);
    let ic = PointF::new(task_r.x + 23.0, task_r.center_y());
    canvas.fill_circle(ic, 12.0, RgbaColor::rgb(29, 29, 37));
    for ry in [-3.5_f32, 0.0, 3.5] {
        canvas.fill_circle(PointF::new(ic.x - 4.0, ic.y + ry), 1.0, RgbaColor::rgb(212, 212, 216));
        canvas.draw_line(
            PointF::new(ic.x - 1.5, ic.y + ry),
            PointF::new(ic.x + 5.0, ic.y + ry),
            RgbaColor::rgb(212, 212, 216),
            1.2,
            true,
        );
    }
    let foc_lbl_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 9.0,
        weight: 600,
        color: RgbaColor::rgb(161, 161, 170),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.05,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(task_r.x + 43.0, task_r.y + 3.5, rw - 72.0, 12.0), "FOCUS ON", foc_lbl_s);

    let foc_txt = state.focused_task_title.as_deref().unwrap_or("General Focus (Select task)");
    let foc_val_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.5,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text_ellipsis(RectF::new(task_r.x + 43.0, task_r.y + 15.0, rw - 72.0, 16.0), foc_txt, foc_val_s);
    draw_chevron_down(canvas, RectF::new(task_r.right() - 25.0, task_r.center_y() - 7.0, 14.0, 14.0), RgbaColor::rgb(161, 161, 170), 1.4);
    y += 34.0 + 8.0;

    // 2c. Cycle Session Progress Bars
    let count = state.sessions_per_cycle.max(1);
    let seg_gap = 6.0;
    let sw = (rw - (count - 1) as f32 * seg_gap) / count as f32;
    for i in 0..count {
        let snum = i + 1;
        let fill_frac = if snum < state.current_session {
            1.0
        } else if snum == state.current_session && state.mode == PomodoroMode::Focus {
            elapsed
        } else {
            0.0
        };
        let br = RectF::new(rx + i as f32 * (sw + seg_gap), y, sw, 6.0);
        canvas.fill_rounded_rect(br, 3.0, RgbaColor::rgb(42, 42, 49));
        if fill_frac > 0.005 {
            canvas.fill_rounded_rect(RectF::new(br.x, br.y, br.w * fill_frac, 6.0), 3.0, RgbaColor::rgb(255, 138, 122));
        }
    }
    let meta_s_l = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 400,
        color: RgbaColor::rgb(161, 161, 170),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let mut meta_s_r = meta_s_l;
    meta_s_r.align = TextAlign::Right;
    canvas.draw_text(
        RectF::new(rx, y + 9.0, rw * 0.5, 14.0),
        &format!("Session {} of {}", state.current_session, state.sessions_per_cycle),
        meta_s_l,
    );
    canvas.draw_text(
        RectF::new(rx + rw * 0.5, y + 9.0, rw * 0.5, 14.0),
        &format!("Today: {} sessions, {}m", state.completed_today, state.focus_minutes_today),
        meta_s_r,
    );
    y += 23.0 + 8.0;

    // 2d. Transport Controls: Reset (32) | Play/Pause (40) | Skip (32), `gap-3.5 = 14px`
    let ccx = rx + rw * 0.5;
    let ccy = y + 20.0;
    let reset_c = PointF::new(ccx - 20.0 - 14.0 - 16.0, ccy);
    let skip_c = PointF::new(ccx + 20.0 + 14.0 + 16.0, ccy);
    canvas.fill_circle(reset_c, 16.0, RgbaColor::rgb(23, 23, 28));
    draw_refresh_icon(canvas, RectF::new(reset_c.x - 7.0, reset_c.y - 7.0, 14.0, 14.0), RgbaColor::rgb(228, 228, 231), 1.4);
    hit_map.push(RectF::new(reset_c.x - 16.0, reset_c.y - 16.0, 32.0, 32.0), NotchHitAction::TabAction("pomo:reset".into()));

    canvas.fill_circle(PointF::new(ccx, ccy), 20.0, mode_color);
    let icon_r = RectF::new(ccx - 9.0, ccy - 9.0, 18.0, 18.0);
    if state.is_running {
        draw_pause_bars(canvas, icon_r, RgbaColor::rgb(11, 11, 13));
    } else {
        draw_play_triangle(canvas, icon_r, RgbaColor::rgb(11, 11, 13));
    }
    hit_map.push(RectF::new(ccx - 20.0, ccy - 20.0, 40.0, 40.0), NotchHitAction::TabAction("pomo:toggle".into()));

    canvas.fill_circle(skip_c, 16.0, RgbaColor::rgb(23, 23, 28));
    draw_skip_forward(canvas, RectF::new(skip_c.x - 7.0, skip_c.y - 7.0, 14.0, 14.0), RgbaColor::rgb(228, 228, 231));
    hit_map.push(RectF::new(skip_c.x - 16.0, skip_c.y - 16.0, 32.0, 32.0), NotchHitAction::TabAction("pomo:skip".into()));
}
