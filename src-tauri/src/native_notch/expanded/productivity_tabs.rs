#[path = "wellness_tabs.rs"]
mod wellness_tabs;

pub(super) use wellness_tabs::{draw_prayer_tab, draw_water_tab};

use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};
use crate::widget_state::calculators::{effective_pomodoro_remaining_sec, format_mm_ss};

use super::{hovered, ts, ExpandedDrawContext, HitAction, HitRegion, Palette, TextInputTarget};

pub(super) fn draw_pomodoro_tab(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    area: RectF,
    hits: &mut Vec<HitRegion>,
) {
    let p = &ctx.snap.pomodoro;
    let is_en = ctx.snap.language.eq_ignore_ascii_case("en");
    let rem = effective_pomodoro_remaining_sec(p, ctx.now_ms);
    let total_sec = match p.mode.as_str() {
        "short_break" => p.short_break_minutes.max(1) * 60,
        "long_break" => p.long_break_minutes.max(1) * 60,
        _ => p.focus_minutes.max(1) * 60,
    };
    let elapsed_ratio = (total_sec.saturating_sub(rem) as f32 / total_sec as f32).clamp(0.0, 1.0);
    let progress_ratio = (rem as f32 / total_sec as f32).clamp(0.0, 1.0);
    let (mode_color, mode_label) = match p.mode.as_str() {
        "short_break" => (Rgba::from_rgb8(94, 234, 212, 1.0), if is_en { "Short Break" } else { "Istirahat Pendek" }),
        "long_break" => (Rgba::from_rgb8(56, 130, 246, 1.0), if is_en { "Long Break" } else { "Istirahat Panjang" }),
        _ => (Rgba::from_rgb8(255, 138, 122, 1.0), if is_en { "Focus" } else { "Fokus" }),
    };

    let ring_y = area.y + ((area.h - 152.0) * 0.5).max(0.0);
    let (cx, cy) = (area.x + 76.0, ring_y + 76.0);
    let ring_track = if pal.light { pal.track_bg } else { Rgba::from_rgb8(29, 29, 37, 1.0) };
    surface.draw_progress_ring(cx, cy, 64.0, 9.0, ring_track, mode_color, progress_ratio);
    surface.draw_text(&format_mm_ss(rem), RectF::new(area.x + 12.0, cy - 26.0, 128.0, 36.0), &ts(32.0, true, pal.fg, TextAlign::Center, false));
    surface.draw_text(mode_label, RectF::new(area.x + 16.0, cy + 12.0, 120.0, 18.0), &ts(11.0, true, mode_color, TextAlign::Center, true));

    let rx = area.x + 172.0;
    let rw = (area.w - 172.0).max(120.0);
    let bar_r = RectF::new(rx, area.y + 4.0, rw - 34.0, 28.0);
    let bar_bg = if pal.light { pal.card_bg } else { Rgba::from_rgb8(18, 18, 22, 1.0) };
    surface.draw_rounded_rect(bar_r, 11.0, Some(bar_bg), Some((Rgba::WHITE.with_alpha(0.05), 1.0)));

    let modes = [
        ("focus", if is_en { "Focus" } else { "Fokus" }, "mode:focus"),
        ("short_break", if is_en { "Short Break" } else { "Istirahat Pendek" }, "mode:short_break"),
        ("long_break", if is_en { "Long Break" } else { "Istirahat Panjang" }, "mode:long_break"),
    ];
    let tab_w = (bar_r.w - 4.0) / 3.0;
    for (i, (id, lbl, act)) in modes.iter().enumerate() {
        let tr = RectF::new(bar_r.x + 2.0 + i as f32 * tab_w, bar_r.y + 2.0, tab_w, 24.0);
        let active = p.mode == *id;
        let fill = if active { Some(pal.pill_active) } else if hovered(ctx, tr) { Some(pal.pill_hover) } else { None };
        if fill.is_some() { surface.draw_rounded_rect(tr, 9.0, fill, None); }
        surface.draw_text(lbl, tr.inset(4.0, 0.0), &ts(10.5, active, if active { pal.fg } else { pal.sub }, TextAlign::Center, true));
        hits.push(HitRegion { rect: tr, action: HitAction::PomoAction(act), is_slider: false });
    }

    let set_r = RectF::new(rx + rw - 28.0, area.y + 4.0, 28.0, 28.0);
    surface.draw_rounded_rect(set_r, 14.0, Some(if hovered(ctx, set_r) { pal.pill_hover } else { pal.pill_bg }), None);
    surface.draw_lucide_icon(LucideIcon::Sliders, RectF::new(set_r.x + 7.5, set_r.y + 7.5, 13.0, 13.0), pal.fg, 1.8);
    hits.push(HitRegion { rect: set_r, action: HitAction::PowerAction("gili_settings"), is_slider: false });

    let task_r = RectF::new(rx, area.y + 38.0, rw, 32.0);
    surface.draw_rounded_rect(task_r, 12.0, Some(if hovered(ctx, task_r) { pal.pill_bg } else { pal.card_bg }), Some((pal.card_border, 1.0)));
    surface.draw_lucide_icon(LucideIcon::ListTodo, RectF::new(rx + 10.0, task_r.y + 9.25, 13.5, 13.5), pal.sub, 1.8);
    let focused_todo = ctx.snap.todos.iter().find(|t| !t.completed).map(|t| t.text.as_str());
    let task_lbl = focused_todo.unwrap_or(if is_en { "Select a task to focus..." } else { "Pilih tugas untuk fokus..." });
    surface.draw_text(task_lbl, RectF::new(rx + 30.0, task_r.y, rw - 54.0, 32.0), &ts(11.5, focused_todo.is_some(), if focused_todo.is_some() { pal.fg } else { pal.sub }, TextAlign::Left, true));
    surface.draw_lucide_icon(LucideIcon::ChevronDown, RectF::new(rx + rw - 22.0, task_r.y + 9.5, 13.0, 13.0), pal.sub, 1.8);
    hits.push(HitRegion { rect: task_r, action: HitAction::SwitchTab("todo".into()), is_slider: false });

    let cycle = p.sessions_per_cycle.max(1);
    let current_session = (p.completed_sessions % cycle) + 1;
    let gap = 6.0;
    let seg_w = (rw - gap * (cycle - 1) as f32) / cycle as f32;
    let coral = Rgba::from_rgb8(255, 138, 122, 1.0);
    for idx in 0..cycle {
        let seg_r = RectF::new(rx + idx as f32 * (seg_w + gap), area.y + 78.0, seg_w, 6.0);
        surface.draw_rounded_rect(seg_r, 3.0, Some(pal.track_bg), None);
        let fill_ratio = if idx + 1 < current_session { 1.0 } else if idx + 1 == current_session && p.mode == "focus" { elapsed_ratio } else { 0.0 };
        if fill_ratio > 0.01 {
            surface.draw_rounded_rect(RectF::new(seg_r.x, seg_r.y, (seg_w * fill_ratio).max(4.0), 6.0), 3.0, Some(coral), None);
        }
    }
    let cap_left = if is_en { format!("Session {current_session} of {cycle}") } else { format!("Sesi {current_session} dari {cycle}") };
    let cap_right = if is_en { format!("Today: {} sessions", p.completed_sessions) } else { format!("Hari ini: {} sesi", p.completed_sessions) };
    surface.draw_text(&cap_left, RectF::new(rx, area.y + 88.0, rw * 0.55, 16.0), &ts(10.0, false, pal.sub, TextAlign::Left, true));
    surface.draw_text(&cap_right, RectF::new(rx + rw * 0.45, area.y + 88.0, rw * 0.55, 16.0), &ts(10.0, false, pal.sub, TextAlign::Right, true));

    let mid_x = rx + rw * 0.5;
    let reset_r = RectF::new(mid_x - 66.0, area.y + 118.0, 32.0, 32.0);
    let play_r = RectF::new(mid_x - 20.0, area.y + 114.0, 40.0, 40.0);
    let skip_r = RectF::new(mid_x + 34.0, area.y + 118.0, 32.0, 32.0);
    for (r, icon, act) in [(reset_r, LucideIcon::RotateCcw, "reset"), (skip_r, LucideIcon::SkipForward, "skip")] {
        surface.draw_rounded_rect(r, 16.0, Some(if hovered(ctx, r) { pal.pill_hover } else { pal.pill_bg }), None);
        surface.draw_lucide_icon(icon, RectF::new(r.x + 9.0, r.y + 9.0, 14.0, 14.0), pal.fg, 1.9);
        hits.push(HitRegion { rect: r, action: HitAction::PomoAction(act), is_slider: false });
    }
    let play_col = if hovered(ctx, play_r) { mode_color.with_alpha(0.9) } else { mode_color };
    surface.draw_rounded_rect(play_r, 20.0, Some(play_col), None);
    let play_ico = if p.running { LucideIcon::Pause } else { LucideIcon::Play };
    surface.draw_lucide_icon(play_ico, RectF::new(play_r.x + 11.0, play_r.y + 11.0, 18.0, 18.0), Rgba::from_rgb8(11, 11, 13, 1.0), 2.0);
    hits.push(HitRegion { rect: play_r, action: HitAction::PomoAction("toggle"), is_slider: false });
}

pub(super) fn draw_todo_tab(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    area: RectF,
    hits: &mut Vec<HitRegion>,
) {
    let is_en = ctx.snap.language.eq_ignore_ascii_case("en");
    let total = ctx.snap.todos.len();
    let done = ctx.snap.todos.iter().filter(|t| t.completed).count();
    let done_ratio = if total > 0 { done as f32 / total as f32 } else { 0.0 };
    let ring_col = if total > 0 && done == total { Rgba::from_rgb8(52, 195, 160, 1.0) } else { pal.accent };
    surface.draw_progress_ring(area.x + 10.0, area.y + 12.0, 8.5, 2.6, pal.track_bg, ring_col, done_ratio);
    let summary = if is_en { format!("{done}/{total} completed") } else { format!("{done}/{total} selesai") };
    surface.draw_text(&summary, RectF::new(area.x + 26.0, area.y, 180.0, 24.0), &ts(11.0, true, pal.sub, TextAlign::Left, true));

    let seg_r = RectF::new(area.x + area.w - 198.0, area.y, 198.0, 24.0);
    let seg_bg = if pal.light { pal.card_bg } else { Rgba::from_rgb8(18, 18, 22, 1.0) };
    surface.draw_rounded_rect(seg_r, 9.0, Some(seg_bg), Some((pal.card_border, 1.0)));
    let filters = if is_en { ["Today", "Upcoming", "All"] } else { ["Hari ini", "Mendatang", "Semua"] };
    let fw = (seg_r.w - 4.0) / 3.0;
    for (i, lbl) in filters.iter().enumerate() {
        let fr = RectF::new(seg_r.x + 2.0 + i as f32 * fw, seg_r.y + 2.0, fw, 20.0);
        if i == 0 { surface.draw_rounded_rect(fr, 7.0, Some(pal.pill_active), None); }
        surface.draw_text(lbl, fr, &ts(10.5, i == 0, if i == 0 { pal.fg } else { pal.sub }, TextAlign::Center, true));
    }

    let comp_r = RectF::new(area.x, area.y + 30.0, area.w, 32.0);
    let focused = ctx.focused_input == Some(TextInputTarget::TodoAdd);
    let comp_border = if focused { pal.accent } else { Rgba::from_rgb8(52, 52, 60, 1.0) };
    surface.draw_rounded_rect(comp_r, 12.0, Some(pal.card_bg), Some((comp_border, if focused { 1.5 } else { 1.0 })));
    surface.draw_lucide_icon(LucideIcon::Plus, RectF::new(area.x + 10.0, comp_r.y + 8.5, 15.0, 15.0), if focused { pal.accent } else { pal.sub }, 2.0);
    let ph = if is_en { "Add a new task..." } else { "Tambah tugas baru..." };
    let (input_str, input_col) = if focused {
        let cur = if ctx.cursor_blink { "|" } else { "" };
        if ctx.input_buffer.is_empty() { (format!("{cur}{ph}"), pal.dim) } else { (format!("{}{cur}", ctx.input_buffer), pal.fg) }
    } else {
        (ph.to_string(), pal.dim)
    };
    surface.draw_text(&input_str, RectF::new(area.x + 32.0, comp_r.y, area.w - 92.0, 32.0), &ts(12.5, false, input_col, TextAlign::Left, true));
    let enter_r = RectF::new(area.x + area.w - 54.0, comp_r.y + 6.0, 46.0, 20.0);
    surface.draw_rounded_rect(enter_r, 6.0, Some(pal.pill_bg), Some((pal.card_border, 1.0)));
    surface.draw_text("Enter", enter_r, &ts(10.0, true, pal.sub, TextAlign::Center, false));
    hits.push(HitRegion { rect: comp_r, action: HitAction::FocusInput(TextInputTarget::TodoAdd), is_slider: false });

    let list_y = area.y + 68.0;
    let max_rows = ((area.h - 68.0) / 35.0).floor().max(1.0) as usize;
    if ctx.snap.todos.is_empty() {
        surface.draw_text(if is_en { "No tasks yet" } else { "Belum ada tugas" }, RectF::new(area.x, list_y + 18.0, area.w, 24.0), &ts(12.5, false, pal.sub, TextAlign::Center, false));
        return;
    }
    let ordered = ctx.snap.todos.iter().filter(|t| !t.completed).chain(ctx.snap.todos.iter().filter(|t| t.completed));
    for (idx, item) in ordered.take(max_rows).enumerate() {
        let row_r = RectF::new(area.x, list_y + idx as f32 * 35.0, area.w, 30.0);
        surface.draw_rounded_rect(row_r, 11.0, Some(pal.card_bg), Some((pal.card_border, 1.0)));
        let chk_r = RectF::new(row_r.x + 9.0, row_r.y + 6.5, 17.0, 17.0);
        if item.completed {
            surface.draw_rounded_rect(chk_r, 8.5, Some(pal.accent), None);
            surface.draw_lucide_icon(LucideIcon::Check, RectF::new(chk_r.x + 3.0, chk_r.y + 3.0, 11.0, 11.0), Rgba::WHITE, 2.4);
        } else {
            let stroke = if hovered(ctx, chk_r) { pal.accent } else { Rgba::from_rgb8(52, 52, 60, 1.0) };
            surface.draw_rounded_rect(chk_r, 8.5, None, Some((stroke, 1.5)));
        }
        hits.push(HitRegion { rect: RectF::new(row_r.x + 4.0, row_r.y + 2.0, 26.0, 26.0), action: HitAction::ToggleTodo(item.id.clone()), is_slider: false });
        surface.draw_text(&item.text, RectF::new(row_r.x + 34.0, row_r.y, row_r.w - 68.0, 30.0), &ts(13.0, !item.completed, if item.completed { pal.dim } else { pal.fg }, TextAlign::Left, true));
        let del_r = RectF::new(row_r.x + row_r.w - 30.0, row_r.y + 3.0, 24.0, 24.0);
        let del_bg = if hovered(ctx, del_r) { Rgba::from_rgb8(255, 107, 90, 0.20) } else { pal.pill_hover };
        surface.draw_rounded_rect(del_r, 7.0, Some(del_bg), None);
        surface.draw_lucide_icon(LucideIcon::Trash2, RectF::new(del_r.x + 6.0, del_r.y + 6.0, 12.0, 12.0), Rgba::from_rgb8(255, 155, 143, 1.0), 1.9);
        hits.push(HitRegion { rect: del_r, action: HitAction::DeleteTodo(item.id.clone()), is_slider: false });
    }
}
