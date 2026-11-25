use crate::model::{NavbarModuleView, TaskbarState};
use crate::modules::primitives::{
    draw_check_icon, draw_droplet_icon, draw_moon_icon, draw_pause_bars, draw_play_outline,
    measure_two_line_width, paint_circular_ring, paint_corner_badge, paint_module_shell,
    paint_two_line_text,
};
use crate::renderer::{TaskbarHitAction, TaskbarHitMap, TaskbarPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{GfxCanvas, PointF, RectF, SizeF};

// ---------- 1. Pomodoro ----------

fn pomo_labels(state: &TaskbarState) -> (String, String) {
    let p = &state.modules_data.pomodoro;
    let is_id = state.language == Language::Id;
    let mm = p.remaining_sec / 60;
    let ss = p.remaining_sec % 60;
    let time = format!("{mm:02}:{ss:02}");
    let sub = if p.is_focus {
        if is_id {
            format!("Fokus {}/{}", p.cycle_session, p.sessions_per_cycle)
        } else {
            format!("Focus {}/{}", p.cycle_session, p.sessions_per_cycle)
        }
    } else if is_id {
        "Istirahat".into()
    } else {
        "Break".into()
    };
    (time, sub)
}

pub fn measure_pomodoro(
    canvas: &GfxCanvas<'_>,
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    if view == NavbarModuleView::Compact || is_vertical {
        return SizeF::new(slot_size, slot_size);
    }
    let (top, bot) = pomo_labels(state);
    let tw = measure_two_line_width(canvas, &top, 12.0, 700, &bot, 10.0, 100.0);
    let ring_sz = (slot_size - 6.0).min(22.0);
    // px-3(24) + ring(22) + gap(8) + tw + gap(8) + ml-0.5(2) + btn(20) + border(2)
    SizeF::new((24.0 + ring_sz + 8.0 + tw + 10.0 + 20.0 + 2.0).round(), slot_size)
}

pub fn paint_pomodoro(
    canvas: &mut GfxCanvas<'_>,
    view: NavbarModuleView,
    rect: RectF,
    slot_size: f32,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let p = &state.modules_data.pomodoro;
    paint_module_shell(canvas, rect, is_compact, is_hovered, false, pal, None);

    let ring_sz = (slot_size - 6.0).min(22.0);
    let ring_color = if p.is_focus { RgbaColor::rgb(239, 68, 68) } else { RgbaColor::rgb(34, 197, 94) };
    let progress = if p.total_sec > 0 { p.remaining_sec as f32 / p.total_sec as f32 } else { 1.0 };

    if is_compact {
        paint_circular_ring(canvas, rect.center_x(), rect.center_y(), ring_sz, 2.5, progress, ring_color, pal);
        hits.push(rect, TaskbarHitAction::ModuleClick("pomodoro".into()));
        return;
    }

    let rcx = rect.x + 13.0 + ring_sz * 0.5;
    paint_circular_ring(canvas, rcx, rect.center_y(), ring_sz, 2.5, progress, ring_color, pal);

    let (top, bot) = pomo_labels(state);
    let tx = rcx + ring_sz * 0.5 + 8.0;
    let btn_r = RectF::new(rect.right() - 13.0 - 20.0, rect.center_y() - 10.0, 20.0, 20.0);
    let tw = (btn_r.x - 6.0 - tx).clamp(24.0, 100.0);
    paint_two_line_text(
        canvas,
        tx,
        rect.center_y(),
        tw,
        &top,
        12.0,
        700,
        pal.fg_primary,
        &bot,
        10.0,
        if pal.is_light { pal.fg_muted } else { RgbaColor::rgb(161, 161, 170) },
    );

    hits.push(rect, TaskbarHitAction::ModuleClick("pomodoro".into()));

    let btn_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::WHITE.with_alpha(0.08) };
    let btn_fg = if pal.is_light { pal.fg_primary } else { RgbaColor::rgb(228, 228, 231) };
    canvas.fill_circle(PointF::new(btn_r.center_x(), btn_r.center_y()), 10.0, btn_bg);
    if p.is_running {
        draw_pause_bars(canvas, btn_r.center_x(), btn_r.center_y(), 9.0, btn_fg);
    } else {
        draw_play_outline(canvas, btn_r.center_x() + 0.5, btn_r.center_y(), 9.0, btn_fg);
    }
    hits.push(
        btn_r,
        TaskbarHitAction::ModuleSubAction {
            module_id: "pomodoro".into(),
            action: "toggle".into(),
        },
    );
}

// ---------- 2. Prayer Times (waktu_sholat) ----------

pub fn measure_prayer(
    canvas: &GfxCanvas<'_>,
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    if view == NavbarModuleView::Compact || is_vertical {
        return SizeF::new(slot_size, slot_size);
    }
    let pr = &state.modules_data.prayer;
    let top = format!("{} {}", pr.next_name, pr.next_time);
    let tw = measure_two_line_width(canvas, &top, 11.5, 700, &pr.diff_text, 10.0, 130.0);
    SizeF::new((24.0 + 15.0 + 8.0 + tw + 2.0).round(), slot_size)
}

pub fn paint_prayer(
    canvas: &mut GfxCanvas<'_>,
    view: NavbarModuleView,
    rect: RectF,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let pr = &state.modules_data.prayer;
    paint_module_shell(canvas, rect, is_compact, is_hovered, false, pal, None);
    let moon_c = if pal.is_light { RgbaColor::rgb(217, 119, 6) } else { RgbaColor::rgb(251, 191, 36) };

    if is_compact {
        draw_moon_icon(canvas, rect.center_x(), rect.center_y(), 15.0, moon_c);
    } else {
        let icx = rect.x + 13.0 + 7.5;
        draw_moon_icon(canvas, icx, rect.center_y(), 15.0, moon_c);
        let top = format!("{} {}", pr.next_name, pr.next_time);
        let tx = icx + 7.5 + 8.0;
        let tw = (rect.right() - 12.0 - tx).clamp(24.0, 130.0);
        let sub_c = if pal.is_light { RgbaColor::rgb(180, 83, 9) } else { RgbaColor::rgb(251, 191, 36) };
        paint_two_line_text(canvas, tx, rect.center_y(), tw, &top, 11.5, 700, pal.fg_primary, &pr.diff_text, 10.0, sub_c);
    }
    hits.push(rect, TaskbarHitAction::ModuleClick("waktu_sholat".into()));
}

// ---------- 3. Water Tracker (water_tracker) ----------

fn water_labels(state: &TaskbarState) -> (String, String, f32) {
    let w = &state.modules_data.water;
    let is_id = state.language == Language::Id;
    let target = w.target_ml.max(1);
    let progress = (w.total_ml as f32 / target as f32).clamp(0.0, 1.0);
    let l_val = format!("{:.1}", w.total_ml as f32 / 1000.0);
    let t_raw = format!("{:.1}", target as f32 / 1000.0);
    let t_val = t_raw.trim_end_matches(".0");
    let fmt = |s: &str| if is_id { s.replace('.', ",") } else { s.to_string() };
    let top = format!("{} / {} L", fmt(&l_val), fmt(t_val));
    let sub = if w.total_ml >= target {
        if is_id { "Target tercapai!".into() } else { "Goal reached!".into() }
    } else {
        let pct = (progress * 100.0).round() as u32;
        if is_id { format!("{pct}% harian") } else { format!("{pct}% daily") }
    };
    (top, sub, progress)
}

pub fn measure_water(
    canvas: &GfxCanvas<'_>,
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    if view == NavbarModuleView::Compact || is_vertical {
        return SizeF::new(slot_size, slot_size);
    }
    let (top, bot, _) = water_labels(state);
    let tw = measure_two_line_width(canvas, &top, 11.5, 700, &bot, 10.0, 100.0);
    let ring_sz = (slot_size - 6.0).min(24.0);
    SizeF::new((24.0 + ring_sz + 10.0 + tw + 2.0).round(), slot_size)
}

pub fn paint_water(
    canvas: &mut GfxCanvas<'_>,
    view: NavbarModuleView,
    rect: RectF,
    slot_size: f32,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let (top, bot, progress) = water_labels(state);
    paint_module_shell(canvas, rect, is_compact, is_hovered, false, pal, None);

    let ring_sz = (slot_size - 6.0).min(24.0);
    let sky = RgbaColor::rgb(56, 189, 248);
    let drop_c = if pal.is_light { RgbaColor::rgb(2, 132, 199) } else { sky };

    if is_compact {
        paint_circular_ring(canvas, rect.center_x(), rect.center_y(), ring_sz, 2.4, progress, sky, pal);
        draw_droplet_icon(canvas, rect.center_x(), rect.center_y(), 10.0, drop_c);
    } else {
        let rcx = rect.x + 13.0 + ring_sz * 0.5;
        paint_circular_ring(canvas, rcx, rect.center_y(), ring_sz, 2.4, progress, sky, pal);
        draw_droplet_icon(canvas, rcx, rect.center_y(), 10.0, drop_c);
        let tx = rcx + ring_sz * 0.5 + 10.0;
        let tw = (rect.right() - 12.0 - tx).clamp(24.0, 100.0);
        paint_two_line_text(
            canvas,
            tx,
            rect.center_y(),
            tw,
            &top,
            11.5,
            700,
            pal.fg_primary,
            &bot,
            10.0,
            if pal.is_light { pal.fg_muted } else { RgbaColor::rgb(161, 161, 170) },
        );
    }
    hits.push(rect, TaskbarHitAction::ModuleClick("water_tracker".into()));
}

// ---------- 4. Focus Mode (mode_fokus) ----------

fn focus_labels(state: &TaskbarState) -> (&'static str, &'static str) {
    let dnd = state.modules_data.focus_dnd;
    let is_id = state.language == Language::Id;
    let title = if is_id { "Fokus" } else { "Focus" };
    let sub = match (dnd, is_id) {
        (true, true) => "Aktif · bisu",
        (true, false) => "On · muted",
        (false, true) => "Nonaktif",
        (false, false) => "Off",
    };
    (title, sub)
}

pub fn measure_focus(
    canvas: &GfxCanvas<'_>,
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    if view == NavbarModuleView::Compact || is_vertical {
        return SizeF::new(slot_size, slot_size);
    }
    let (top, bot) = focus_labels(state);
    let tw = measure_two_line_width(canvas, top, 11.5, 600, bot, 10.0, 95.0);
    // px-3(24) + moon(15) + gap-2.5(10) + tw + gap-2.5(10) + switch(26) + border(2)
    SizeF::new((24.0 + 15.0 + 10.0 + tw + 10.0 + 26.0 + 2.0).round(), slot_size)
}

pub fn paint_focus(
    canvas: &mut GfxCanvas<'_>,
    view: NavbarModuleView,
    rect: RectF,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let dnd = state.modules_data.focus_dnd;
    let tint = if dnd {
        Some((RgbaColor::new(168, 85, 247, 0.20), RgbaColor::new(168, 85, 247, 0.40)))
    } else {
        None
    };
    paint_module_shell(canvas, rect, is_compact, is_hovered, false, pal, tint);

    let moon_c = if dnd {
        if pal.is_light { RgbaColor::rgb(126, 34, 206) } else { RgbaColor::rgb(192, 132, 252) }
    } else if pal.is_light {
        pal.fg_primary
    } else {
        RgbaColor::rgb(212, 212, 216)
    };

    if is_compact {
        draw_moon_icon(canvas, rect.center_x(), rect.center_y(), 15.0, moon_c);
        hits.push(rect, TaskbarHitAction::ModuleClick("mode_fokus".into()));
        return;
    }

    let icx = rect.x + 13.0 + 7.5;
    draw_moon_icon(canvas, icx, rect.center_y(), 15.0, moon_c);

    let (top, bot) = focus_labels(state);
    let sw_r = RectF::new(rect.right() - 13.0 - 26.0, rect.center_y() - 7.5, 26.0, 15.0);
    let tx = icx + 7.5 + 10.0;
    let tw = (sw_r.x - 10.0 - tx).clamp(24.0, 95.0);
    let top_c = if dnd {
        if pal.is_light { RgbaColor::rgb(126, 34, 206) } else { RgbaColor::rgb(233, 213, 255) }
    } else {
        pal.fg_primary
    };
    let bot_c = if dnd {
        moon_c
    } else if pal.is_light {
        pal.fg_muted
    } else {
        RgbaColor::rgb(161, 161, 170)
    };
    paint_two_line_text(canvas, tx, rect.center_y(), tw, top, 11.5, 600, top_c, bot, 10.0, bot_c);

    hits.push(rect, TaskbarHitAction::ModuleClick("mode_fokus".into()));

    let sw_bg = if dnd {
        RgbaColor::rgb(168, 85, 247)
    } else if pal.is_light {
        RgbaColor::rgb(212, 212, 216)
    } else {
        RgbaColor::rgb(63, 63, 70)
    };
    canvas.fill_rounded_rect(sw_r, 7.5, sw_bg);
    let knob_cx = if dnd { sw_r.right() - 7.5 } else { sw_r.x + 7.5 };
    canvas.fill_circle(PointF::new(knob_cx, sw_r.center_y()), 5.5, RgbaColor::WHITE);
    hits.push(
        sw_r,
        TaskbarHitAction::ModuleSubAction {
            module_id: "mode_fokus".into(),
            action: "toggle".into(),
        },
    );
}

// ---------- 5. Focus To-Do (to_do_fokus) ----------

fn todo_labels(state: &TaskbarState) -> (String, String, bool) {
    let td = &state.modules_data.todo;
    let is_id = state.language == Language::Id;
    let has_pending = td.pending_count > 0 && !td.top_task.is_empty();
    let title = if has_pending {
        td.top_task.clone()
    } else if is_id {
        "Semua tugas beres!".into()
    } else {
        "All tasks done!".into()
    };
    let sub = if td.pending_count > 0 {
        if is_id {
            format!("{} tugas tersisa", td.pending_count)
        } else if td.pending_count == 1 {
            "1 task left".into()
        } else {
            format!("{} tasks left", td.pending_count)
        }
    } else if is_id {
        "Klik untuk tambah".into()
    } else {
        "Click to add".into()
    };
    (title, sub, has_pending)
}

pub fn measure_todo(
    canvas: &GfxCanvas<'_>,
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    if view == NavbarModuleView::Compact || is_vertical {
        return SizeF::new(slot_size, slot_size);
    }
    let (top, bot, _) = todo_labels(state);
    let tw = measure_two_line_width(canvas, &top, 11.5, 600, &bot, 10.0, 125.0);
    // px-3(24) + check_circle(15) + gap-2.5(10) + tw + border(2)
    SizeF::new((24.0 + 15.0 + 10.0 + tw + 2.0).round(), slot_size)
}

pub fn paint_todo(
    canvas: &mut GfxCanvas<'_>,
    view: NavbarModuleView,
    rect: RectF,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let td = &state.modules_data.todo;
    paint_module_shell(canvas, rect, is_compact, is_hovered, false, pal, None);

    if is_compact {
        let fg = if pal.is_light { pal.fg_primary } else { RgbaColor::rgb(244, 244, 245) };
        draw_check_icon(canvas, rect.center_x(), rect.center_y(), 16.0, fg, 2.2);
        if td.pending_count > 0 {
            let cnt = td.pending_count.to_string();
            paint_corner_badge(canvas, rect, &cnt, RgbaColor::rgb(239, 68, 68), RgbaColor::WHITE, 9.0);
        }
        hits.push(rect, TaskbarHitAction::ModuleClick("to_do_fokus".into()));
        return;
    }

    let (top, bot, has_pending) = todo_labels(state);
    let ccx = rect.x + 13.0 + 7.5;
    let ccy = rect.center_y();
    if has_pending {
        let ring = if pal.is_light { RgbaColor::rgb(82, 82, 91) } else { RgbaColor::rgb(212, 212, 216) };
        canvas.stroke_circle(PointF::new(ccx, ccy), 6.5, ring, 2.0);
    } else {
        canvas.fill_circle(PointF::new(ccx, ccy), 7.5, RgbaColor::new(16, 185, 129, 0.20));
        canvas.stroke_circle(PointF::new(ccx, ccy), 6.5, RgbaColor::rgb(52, 211, 153), 2.0);
        draw_check_icon(canvas, ccx, ccy, 9.0, RgbaColor::rgb(110, 231, 183), 3.0);
    }

    let tx = ccx + 7.5 + 10.0;
    let tw = (rect.right() - 12.0 - tx).clamp(24.0, 125.0);
    let sub_c = if pal.is_light { RgbaColor::rgb(225, 29, 72) } else { RgbaColor::rgb(248, 113, 113) };
    paint_two_line_text(canvas, tx, rect.center_y(), tw, &top, 11.5, 600, pal.fg_primary, &bot, 10.0, sub_c);

    hits.push(rect, TaskbarHitAction::ModuleClick("to_do_fokus".into()));
    hits.push(
        RectF::new(ccx - 9.0, ccy - 9.0, 18.0, 18.0),
        TaskbarHitAction::ModuleSubAction {
            module_id: "to_do_fokus".into(),
            action: "toggle_top".into(),
        },
    );
}
