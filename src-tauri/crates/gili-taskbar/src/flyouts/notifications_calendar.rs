use crate::flyouts::icons::{
    draw_chevron_down, draw_chevron_left, draw_chevron_right, draw_minus_icon, draw_plus_icon,
    draw_trash_icon, draw_x_icon,
};
use crate::flyouts::theme::{paint_flyout_card, paint_flyout_shell, FlyoutPalette};
use crate::flyouts::{FlyoutAction, FlyoutHitMap};
use crate::icons::draw_bell_icon;
use crate::modules::primitives::{draw_moon_icon, draw_play_tri};
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct FlyoutNotificationItem {
    pub id: String,
    pub app_name: String,
    pub time_label: String,
    pub title: String,
    pub body: String,
}

#[derive(Debug, Clone)]
pub struct NotificationsCalendarState {
    pub language: Language,
    pub notifications: Vec<FlyoutNotificationItem>,
    pub dnd_active: bool,
    pub today_header: String,
    pub month_label: String,
    pub calendar_cells: Vec<(u8, bool, bool)>, // (day, is_current_month, is_today)
    pub calendar_collapsed: bool,
    pub focus_minutes: u32,
    pub focus_running: bool,
}

impl NotificationsCalendarState {
    pub fn parity_fixture() -> Self {
        // November 2026: Nov 1 is Sunday (firstDayIndex = 0), 30 days, Nov 23 is Monday
        let mut cells = Vec::with_capacity(35);
        for d in 1..=30u8 {
            cells.push((d, true, d == 23));
        }
        for d in 1..=5u8 {
            cells.push((d, false, false));
        }
        Self {
            language: Language::En,
            notifications: vec![
                FlyoutNotificationItem {
                    id: "n1".into(),
                    app_name: "Gili".into(),
                    time_label: "09:40 AM".into(),
                    title: "Native Direct2D Taskbar Ready".into(),
                    body: "All 40 taskbar modules verified at 1:1 parity against WebView2.".into(),
                },
                FlyoutNotificationItem {
                    id: "n2".into(),
                    app_name: "Calendar".into(),
                    time_label: "09:15 AM".into(),
                    title: "Team sync starts in 25 minutes".into(),
                    body: "Weekly architecture review in Meeting Room A.".into(),
                },
            ],
            dnd_active: false,
            today_header: "Monday, November 23".into(),
            month_label: "November 2026".into(),
            calendar_cells: cells,
            calendar_collapsed: false,
            focus_minutes: 30,
            focus_running: false,
        }
    }
}

pub fn paint_notifications_calendar(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &NotificationsCalendarState,
    pal: &FlyoutPalette,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let is_id = state.language == Language::Id;
    let inner = bounds.inset(15.0, 15.0);
    let mut y = inner.y;

    // 1. Notifications Header (h-8 = 32px)
    let title = if is_id { "Notifikasi" } else { "Notifications" };
    let t_st = TextStyle { family: FontFamilyKind::Sans, size: 14.5, weight: 600, color: pal.text, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() };
    let tw = canvas.measure_text(title, t_st, 160.0).width;
    canvas.draw_text(RectF::new(inner.x, y, tw + 4.0, 32.0), title, t_st);

    if !state.notifications.is_empty() {
        let cnt = state.notifications.len().to_string();
        let c_st = TextStyle { family: FontFamilyKind::Sans, size: 11.0, weight: 500, color: pal.text_2, align: TextAlign::Center, valign: VAlign::Center, no_wrap: true, ..Default::default() };
        let cw = canvas.measure_text(&cnt, c_st, 40.0).width.ceil() + 16.0;
        let cr = RectF::new(inner.x + tw + 8.0, y + 7.0, cw, 18.0);
        canvas.fill_rounded_rect(cr, 9.0, pal.chip_bg);
        canvas.draw_text(cr, &cnt, c_st);
    }

    let mut rx = inner.right();
    if !state.notifications.is_empty() {
        let clr_lbl = if is_id { "Hapus semua" } else { "Clear all" };
        let cl_st = TextStyle { family: FontFamilyKind::Sans, size: 11.5, weight: 500, color: pal.text_2, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() };
        let clw = canvas.measure_text(clr_lbl, cl_st, 110.0).width.ceil() + 36.0;
        let clr_r = RectF::new(rx - clw, y + 2.0, clw, 28.0);
        canvas.fill_rounded_rect(clr_r, 8.0, pal.chip_bg);
        draw_trash_icon(canvas, clr_r.x + 15.0, clr_r.center_y(), 12.0, pal.text_2);
        canvas.draw_text(RectF::new(clr_r.x + 25.0, clr_r.y, clw - 30.0, clr_r.h), clr_lbl, cl_st);
        hits.push(clr_r, FlyoutAction::ClearAllNotifications);
        rx = clr_r.x - 6.0;
    }

    let dnd_r = RectF::new(rx - 28.0, y + 2.0, 28.0, 28.0);
    canvas.fill_rounded_rect(dnd_r, 8.0, if state.dnd_active { pal.accent } else { pal.chip_bg });
    draw_moon_icon(canvas, dnd_r.center_x(), dnd_r.center_y(), 14.0, if state.dnd_active { pal.accent_text } else { pal.text_2 });
    hits.push(dnd_r, FlyoutAction::ToggleDnd);

    y += 40.0;

    // Notifications list (max-h-[210px] gap-2)
    let list_bottom = (y + 210.0).min(inner.bottom() - 280.0);
    if state.notifications.is_empty() {
        let ey = y + 36.0;
        draw_bell_icon(canvas, inner.center_x(), ey, 20.0, pal.text_muted.with_alpha(0.5));
        canvas.draw_text(
            RectF::new(inner.x, ey + 16.0, inner.w, 16.0),
            if is_id { "Tidak ada notifikasi baru" } else { "No new notifications" },
            TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 500, color: pal.text_muted, align: TextAlign::Center, valign: VAlign::Center, no_wrap: true, ..Default::default() },
        );
        y += 120.0;
    } else {
        let mut cy = y;
        for item in state.notifications.iter().take(3) {
            let card_h = 79.0;
            if cy + card_h > list_bottom + 4.0 {
                break;
            }
            let cr = RectF::new(inner.x, cy, inner.w - 2.0, card_h);
            paint_flyout_card(canvas, cr, pal.card_radius, pal);
            let ci = cr.inset(10.0, 10.0);

            draw_bell_icon(canvas, ci.x + 6.0, ci.y + 7.0, 12.0, pal.accent);
            canvas.draw_text_ellipsis(
                RectF::new(ci.x + 18.0, ci.y, ci.w - 86.0, 14.0),
                &item.app_name,
                TextStyle { family: FontFamilyKind::Sans, size: 10.5, weight: 500, color: pal.text_muted, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
            );
            canvas.draw_text(
                RectF::new(ci.right() - 62.0, ci.y, 44.0, 14.0),
                &item.time_label,
                TextStyle { family: FontFamilyKind::Sans, size: 10.0, weight: 400, color: pal.text_muted, align: TextAlign::Right, valign: VAlign::Center, tabular_nums: true, no_wrap: true, ..Default::default() },
            );
            let dis_r = RectF::new(ci.right() - 14.0, ci.y - 1.0, 14.0, 14.0);
            draw_x_icon(canvas, dis_r.center_x(), dis_r.center_y(), 12.0, pal.text_muted.with_alpha(0.65));
            hits.push(dis_r, FlyoutAction::DismissNotification(item.id.clone()));

            canvas.draw_text_ellipsis(
                RectF::new(ci.x, ci.y + 20.0, ci.w, 16.0),
                &item.title,
                TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 600, color: pal.text, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
            );
            canvas.draw_text(
                RectF::new(ci.x, ci.y + 40.0, ci.w, 26.0),
                &item.body,
                TextStyle { family: FontFamilyKind::Sans, size: 11.0, weight: 400, color: pal.text_2, align: TextAlign::Left, valign: VAlign::Top, no_wrap: false, ..Default::default() },
            );
            cy += card_h + 8.0;
        }
        y = (cy - 8.0).max(y + 120.0);
    }

    // 2. Separator + Calendar Section (sep at y=231)
    y += 10.0;
    canvas.fill_rect(RectF::new(inner.x, y, inner.w, 1.0), pal.separator);
    y += 11.0;

    // Today header + collapse chevron
    canvas.draw_text_ellipsis(
        RectF::new(inner.x, y, inner.w - 32.0, 28.0),
        &state.today_header,
        TextStyle { family: FontFamilyKind::Sans, size: 13.0, weight: 600, color: pal.text, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
    );
    let col_r = RectF::new(inner.right() - 24.0, y + 2.0, 24.0, 24.0);
    canvas.fill_rounded_rect(col_r, 6.0, pal.chip_bg);
    if state.calendar_collapsed {
        draw_chevron_right(canvas, col_r.center_x(), col_r.center_y(), 14.0, pal.text_2, 2.0);
    } else {
        draw_chevron_down(canvas, col_r.center_x(), col_r.center_y(), 14.0, pal.text_2, 2.0);
    }
    hits.push(col_r, FlyoutAction::ToggleCalendarCollapse);
    y += 36.0;

    if !state.calendar_collapsed {
        // Month selector
        canvas.draw_text_ellipsis(
            RectF::new(inner.x, y, inner.w - 64.0, 28.0),
            &state.month_label,
            TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 600, color: pal.text, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
        );
        let next_m = RectF::new(inner.right() - 24.0, y + 2.0, 24.0, 24.0);
        let prev_m = RectF::new(next_m.x - 28.0, y + 2.0, 24.0, 24.0);
        draw_chevron_left(canvas, prev_m.center_x(), prev_m.center_y(), 14.0, pal.text_2, 2.0);
        draw_chevron_right(canvas, next_m.center_x(), next_m.center_y(), 14.0, pal.text_2, 2.0);
        hits.push(prev_m, FlyoutAction::PrevMonth);
        hits.push(next_m, FlyoutAction::NextMonth);
        y += 36.0;

        // Day headers
        let col_w = inner.w / 7.0;
        let headers = if is_id {
            ["Mg", "Sn", "Sl", "Rb", "Km", "Jm", "Sb"]
        } else {
            ["Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"]
        };
        for (i, dh) in headers.iter().enumerate() {
            canvas.draw_text(
                RectF::new(inner.x + i as f32 * col_w, y, col_w, 18.0),
                dh,
                TextStyle { family: FontFamilyKind::Sans, size: 10.5, weight: 600, color: pal.text_muted, align: TextAlign::Center, valign: VAlign::Center, no_wrap: true, ..Default::default() },
            );
        }
        y += 26.0;

        // Calendar cells (h-6 = 24px, gap-y-0.5 = 2px)
        let cal_rows = (state.calendar_cells.len() + 6) / 7;
        for (idx, &(day, in_month, is_today)) in state.calendar_cells.iter().enumerate() {
            let col = idx % 7;
            let row = idx / 7;
            let cx = inner.x + col as f32 * col_w + col_w * 0.5;
            let cy = y + row as f32 * 26.0 + 12.0;
            if is_today {
                canvas.fill_circle(PointF::new(cx, cy), 12.0, pal.accent);
            }
            let fg = if is_today {
                pal.accent_text
            } else if in_month {
                pal.text
            } else {
                pal.text_muted.with_alpha(0.45)
            };
            canvas.draw_text(
                RectF::new(cx - 12.0, cy - 12.0, 24.0, 24.0),
                &day.to_string(),
                TextStyle { family: FontFamilyKind::Sans, size: 11.5, weight: if is_today { 700 } else { 400 }, color: fg, align: TextAlign::Center, valign: VAlign::Center, no_wrap: true, ..Default::default() },
            );
        }
        y += cal_rows as f32 * 26.0 - 2.0;
    }

    // 3. Focus Session Bar (flows directly below calendar, sep at y=482)
    let bar_top = (y + 14.0).min(inner.bottom() - 37.0);
    canvas.fill_rect(RectF::new(inner.x, bar_top, inner.w, 1.0), pal.separator);
    let by = bar_top + 9.0;
    let minus_r = RectF::new(inner.x, by, 28.0, 28.0);
    canvas.fill_rounded_rect(minus_r, 8.0, pal.chip_bg);
    draw_minus_icon(canvas, minus_r.center_x(), minus_r.center_y(), 12.0, pal.text);
    hits.push(minus_r, FlyoutAction::AdjustFocusMinutes(-15));

    let mins_txt = if is_id {
        format!("{} mnt", state.focus_minutes)
    } else {
        format!("{} min", state.focus_minutes)
    };
    canvas.draw_text(
        RectF::new(minus_r.right() + 6.0, by, 56.0, 28.0),
        &mins_txt,
        TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 600, color: pal.text, align: TextAlign::Center, valign: VAlign::Center, tabular_nums: true, no_wrap: true, ..Default::default() },
    );

    let plus_r = RectF::new(minus_r.right() + 6.0 + 56.0 + 6.0, by, 28.0, 28.0);
    canvas.fill_rounded_rect(plus_r, 8.0, pal.chip_bg);
    draw_plus_icon(canvas, plus_r.center_x(), plus_r.center_y(), 12.0, pal.text);
    hits.push(plus_r, FlyoutAction::AdjustFocusMinutes(15));

    let f_lbl = if state.focus_running {
        if is_id { "Berhenti" } else { "Stop" }
    } else if is_id {
        "Fokus"
    } else {
        "Focus"
    };
    let f_st = TextStyle { family: FontFamilyKind::Sans, size: 11.5, weight: 600, color: if state.focus_running { pal.accent_text } else { pal.text }, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() };
    let fw = canvas.measure_text(f_lbl, f_st, 80.0).width.ceil() + 40.0;
    let f_r = RectF::new(inner.right() - fw, by, fw, 28.0);
    canvas.fill_rounded_rect(f_r, 8.0, if state.focus_running { gili_core::color::RgbaColor::rgb(0xdc, 0x26, 0x26) } else { pal.chip_bg });
    draw_play_tri(canvas, f_r.x + 17.0, f_r.center_y(), 11.0, f_st.color);
    canvas.draw_text(RectF::new(f_r.x + 28.0, f_r.y, fw - 34.0, f_r.h), f_lbl, f_st);
    hits.push(f_r, FlyoutAction::ToggleFocusSession);
}
