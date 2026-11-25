use crate::icons::draw_chevron_right;
use crate::model::{NotchHitAction, NotchHitMap};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum TodoFilter {
    #[default]
    Today,
    Upcoming,
    All,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum TodoDueStatus {
    #[default]
    Upcoming,
    Soon,
    Urgent,
    Overdue,
}

#[derive(Debug, Clone)]
pub struct TodoTaskRow {
    pub id: String,
    pub text: String,
    pub repeat_badge: Option<String>,
    pub due_badge: Option<String>,
    pub due_time: Option<String>,
    pub due_status: TodoDueStatus,
}

#[derive(Debug, Clone)]
pub struct TodoTabState {
    pub done_count: u32,
    pub total_count: u32,
    pub filter: TodoFilter,
    pub pending: Vec<TodoTaskRow>,
    pub completed_count: u32,
    pub accent: RgbaColor,
}

impl Default for TodoTabState {
    fn default() -> Self {
        Self {
            done_count: 1,
            total_count: 4,
            filter: TodoFilter::Today,
            pending: vec![
                TodoTaskRow {
                    id: "default_1".into(),
                    text: "Review Direct2D Notch parity screenshots".into(),
                    repeat_badge: None,
                    due_badge: Some("25 min".into()),
                    due_time: Some("10:06".into()),
                    due_status: TodoDueStatus::Soon,
                },
                TodoTaskRow {
                    id: "default_2".into(),
                    text: "Sync standup notes with design team".into(),
                    repeat_badge: Some("Daily".into()),
                    due_badge: None,
                    due_time: Some("14:00".into()),
                    due_status: TodoDueStatus::Upcoming,
                },
                TodoTaskRow {
                    id: "default_3".into(),
                    text: "Prepare v5.3 release checklist".into(),
                    repeat_badge: None,
                    due_badge: None,
                    due_time: Some("20:00".into()),
                    due_status: TodoDueStatus::Upcoming,
                },
            ],
            completed_count: 1,
            accent: RgbaColor::rgb(56, 130, 246),
        }
    }
}

/// Exact port of `TodoListPanel.tsx` inside expanded `PanelFrame`.
pub fn paint_todo_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &TodoTabState,
    _is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    // Outer `px-6 pb-1`
    let inner = RectF::new(
        content_rect.x + 24.0,
        content_rect.y,
        (content_rect.w - 48.0).max(0.0),
        (content_rect.h - 4.0).max(0.0),
    );

    // 1. Top Row: Progress Ring Summary + Filter Segmented Control (`mb-1.5 = 6px`, h = 22px)
    let top_h = 22.0;
    let top_cy = inner.y + top_h * 0.5;
    let ring_c = PointF::new(inner.x + 10.0, top_cy);
    let ring_r = 7.85; // 11 * (20/28)
    let ring_sw = 2.15;
    canvas.stroke_circle(ring_c, ring_r, RgbaColor::rgb(42, 42, 49), ring_sw);
    let ratio = if state.total_count > 0 {
        (state.done_count as f32 / state.total_count as f32).clamp(0.0, 1.0)
    } else {
        0.0
    };
    let ring_col = if state.total_count > 0 && state.done_count >= state.total_count {
        RgbaColor::rgb(52, 195, 160)
    } else {
        state.accent
    };
    if ratio > 0.005 {
        canvas.draw_arc(ring_c, ring_r, -90.0, 360.0 * ratio, ring_col, ring_sw, true);
    }

    let summary_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 500,
        color: RgbaColor::rgb(161, 161, 170),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let sum_txt = format!("{} of {} completed", state.done_count, state.total_count);
    canvas.draw_text(RectF::new(inner.x + 28.0, inner.y, 180.0, top_h), &sum_txt, summary_s);

    // Right segmented filter pills (`Today` | `Upcoming` | `All`)
    let tabs = [
        (TodoFilter::Today, "Today"),
        (TodoFilter::Upcoming, "Upcoming"),
        (TodoFilter::All, "All"),
    ];
    let tab_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: 500,
        color: RgbaColor::WHITE,
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let mut tab_ws = [0.0_f32; 3];
    let mut seg_inner_w = 0.0_f32;
    for (i, (_, lbl)) in tabs.iter().enumerate() {
        let w = (canvas.measure_text(lbl, tab_s, 100.0).width + 20.0).ceil();
        tab_ws[i] = w;
        seg_inner_w += w;
    }
    seg_inner_w += 4.0; // 2 gaps of 2px
    let seg_w = seg_inner_w + 6.0; // p-0.5 (2px) + 1px border each side
    let seg_r = RectF::new(inner.right() - seg_w, inner.y, seg_w, top_h);
    canvas.fill_rounded_rect(seg_r, 9.0, RgbaColor::rgb(18, 18, 22));
    canvas.stroke_rounded_rect(seg_r.inset(0.5, 0.5), 8.5, RgbaColor::new(255, 255, 255, 0.05), 1.0);

    let mut tx = seg_r.x + 3.0;
    for (i, (id, lbl)) in tabs.iter().enumerate() {
        let active = *id == state.filter;
        let tr = RectF::new(tx, seg_r.y + 3.0, tab_ws[i], top_h - 6.0);
        if active {
            canvas.fill_rounded_rect(tr, 7.0, RgbaColor::rgb(42, 42, 49));
        }
        let mut s = tab_s;
        s.color = if active { RgbaColor::WHITE } else { RgbaColor::rgb(161, 161, 170) };
        canvas.draw_text(tr, lbl, s);
        let fcmd = match id {
            TodoFilter::Today => "todo:filter:today",
            TodoFilter::Upcoming => "todo:filter:upcoming",
            TodoFilter::All => "todo:filter:all",
        };
        hit_map.push(tr, NotchHitAction::TabAction(fcmd.into()));
        tx += tab_ws[i] + 2.0;
    }

    // 2. Composer row (`h-8 = 32px`, `rounded-xl border-dashed border-[#34343c] px-2.5 mb-1.5`)
    let comp_r = RectF::new(inner.x, inner.y + top_h + 6.0, inner.w, 32.0);
    canvas.stroke_rounded_rect(comp_r.inset(0.5, 0.5), 11.5, RgbaColor::new(52, 52, 60, 0.65), 1.0);
    let cy = comp_r.center_y();
    let plus_col = RgbaColor::rgb(161, 161, 170);
    canvas.draw_line(PointF::new(comp_r.x + 14.0, cy), PointF::new(comp_r.x + 24.0, cy), plus_col, 1.5, true);
    canvas.draw_line(PointF::new(comp_r.x + 19.0, cy - 5.0), PointF::new(comp_r.x + 19.0, cy + 5.0), plus_col, 1.5, true);

    let ph_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 13.0,
        weight: 500,
        color: RgbaColor::rgb(113, 113, 122),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(comp_r.x + 37.0, comp_r.y, inner.w - 110.0, 32.0), "Add a new task...", ph_s);

    // Right Enter badge (`px-1.5 py-0.5 rounded-md border-[#34343c] bg-white/5`)
    let ent_r = RectF::new(comp_r.right() - 11.0 - 48.0, cy - 10.0, 48.0, 20.0);
    canvas.fill_rounded_rect(ent_r, 6.0, RgbaColor::new(255, 255, 255, 0.05));
    canvas.stroke_rounded_rect(ent_r.inset(0.5, 0.5), 5.5, RgbaColor::rgb(52, 52, 60), 1.0);
    let ent_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 500,
        color: RgbaColor::rgb(212, 212, 216),
        align: TextAlign::Right,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(ent_r.x + 12.0, ent_r.y, ent_r.w - 18.0, ent_r.h), "Enter", ent_s);
    // CornerDownLeft glyph
    canvas.draw_polyline(
        &[
            PointF::new(ent_r.x + 13.0, ent_r.y + 6.5),
            PointF::new(ent_r.x + 13.0, ent_r.y + 11.5),
            PointF::new(ent_r.x + 7.5, ent_r.y + 11.5),
        ],
        RgbaColor::rgb(161, 161, 170),
        1.1,
        true,
        false,
    );

    // 3. Task rows (`h-[34px] rounded-xl px-2.5 gap-1`) inside scrollable list container
    let list_top = comp_r.bottom() + 6.0;
    let list_rect = RectF::new(inner.x, list_top, inner.w, (inner.bottom() - list_top).max(0.0));
    canvas.push_clip_rect(list_rect);
    let mut y = list_top;
    for (idx, task) in state.pending.iter().enumerate() {
        if y >= inner.bottom() {
            break;
        }
        let row_r = RectF::new(inner.x, y, inner.w, 34.0);
        canvas.fill_rounded_rect(row_r, 12.0, RgbaColor::new(18, 18, 23, 0.90));
        canvas.stroke_rounded_rect(row_r.inset(0.5, 0.5), 11.5, RgbaColor::new(255, 255, 255, 0.04), 1.0);
        hit_map.push(row_r, NotchHitAction::TabAction(format!("todo:toggle:{idx}")));

        let rcy = row_r.center_y();
        canvas.stroke_circle(PointF::new(row_r.x + 20.0, rcy), 8.25, RgbaColor::rgb(113, 113, 122), 1.5);

        let mut right_edge = row_r.right() - 11.0;

        if let Some(tm) = &task.due_time {
            let tm_s = TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.5,
                weight: 400,
                color: RgbaColor::rgb(161, 161, 170),
                align: TextAlign::Right,
                valign: VAlign::Center,
                tabular_nums: true,
                tracking_em: 0.0,
                no_wrap: true,
            };
            canvas.draw_text(RectF::new(right_edge - 36.0, row_r.y, 36.0, 34.0), tm, tm_s);
            right_edge -= 42.0;
        }

        if let Some(badge) = &task.due_badge {
            let (bg, fg) = match task.due_status {
                TodoDueStatus::Overdue | TodoDueStatus::Urgent => {
                    (RgbaColor::new(255, 107, 90, 0.15), RgbaColor::rgb(255, 155, 143))
                }
                TodoDueStatus::Soon => {
                    (RgbaColor::new(251, 191, 36, 0.15), RgbaColor::rgb(252, 211, 77))
                }
                TodoDueStatus::Upcoming => {
                    (RgbaColor::new(255, 255, 255, 0.10), RgbaColor::rgb(212, 212, 216))
                }
            };
            let bs = TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.0,
                weight: 500,
                color: fg,
                align: TextAlign::Center,
                valign: VAlign::Center,
                tabular_nums: true,
                tracking_em: 0.0,
                no_wrap: true,
            };
            let bw = (canvas.measure_text(badge, bs, 100.0).width + 16.0).ceil();
            let br = RectF::new(right_edge - bw, rcy - 10.0, bw, 20.0);
            canvas.fill_rounded_rect(br, 8.0, bg);
            canvas.draw_text(br, badge, bs);
            right_edge -= bw + 8.0;
        }

        if let Some(rep) = &task.repeat_badge {
            let rs = TextStyle {
                family: FontFamilyKind::Sans,
                size: 10.5,
                weight: 500,
                color: RgbaColor::rgb(141, 184, 255),
                align: TextAlign::Left,
                valign: VAlign::Center,
                tabular_nums: false,
                tracking_em: 0.0,
                no_wrap: true,
            };
            let tw = canvas.measure_text(rep, rs, 80.0).width;
            let rw = (tw + 26.0).ceil();
            let rr = RectF::new(right_edge - rw, rcy - 10.0, rw, 20.0);
            canvas.fill_rounded_rect(rr, 8.0, RgbaColor::new(56, 130, 246, 0.15));
            let ic = RgbaColor::rgb(141, 184, 255);
            canvas.draw_line(PointF::new(rr.x + 8.0, rcy - 2.0), PointF::new(rr.x + 15.0, rcy - 2.0), ic, 1.1, true);
            canvas.draw_line(PointF::new(rr.x + 8.0, rcy + 2.0), PointF::new(rr.x + 15.0, rcy + 2.0), ic, 1.1, true);
            canvas.draw_text(RectF::new(rr.x + 19.0, rr.y, tw + 4.0, rr.h), rep, rs);
            right_edge -= rw + 8.0;
        }

        let title_x = row_r.x + 37.0;
        let title_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.0,
            weight: 500,
            color: RgbaColor::WHITE,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text_ellipsis(RectF::new(title_x, row_r.y, (right_edge - title_x).max(40.0), 34.0), &task.text, title_s);

        y += 38.0; // 34 + gap-1 (4)
    }

    // 4. Collapsible Completed Footer (renders below pending rows if space permits)
    if state.completed_count > 0 && y + 18.0 <= inner.bottom() {
        let comp_y = y + 4.0;
        draw_chevron_right(canvas, RectF::new(inner.x + 6.0, comp_y + 4.0, 12.0, 12.0), RgbaColor::rgb(161, 161, 170), 1.4);
        let cs = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 500,
            color: RgbaColor::rgb(161, 161, 170),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text(
            RectF::new(inner.x + 24.0, comp_y, 160.0, 20.0),
            &format!("Completed ({})", state.completed_count),
            cs,
        );
    }
    canvas.pop_clip();
}
