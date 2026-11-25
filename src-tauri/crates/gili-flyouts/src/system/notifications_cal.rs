use crate::icons::{
    draw_bell_icon, draw_chevron_down, draw_chevron_left, draw_chevron_right, draw_minus_icon,
    draw_moon_icon, draw_play_icon, draw_plus_icon, draw_stop_square, draw_trash_icon, draw_x_icon,
};
use crate::model::{FlyoutAction, FlyoutBitmap, FlyoutHitMap, FlyoutUiRuntime};
use crate::theme::{paint_flyout_card, paint_flyout_chip, paint_flyout_shell, FlyoutPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct FlyoutNotificationItem {
    pub id: String,
    pub app_name: String,
    pub aumid: Option<String>,
    pub time_label: String,
    pub title: String,
    pub body: String,
    pub icon_bitmap: Option<FlyoutBitmap>,
}

#[derive(Debug, Clone)]
pub struct NotificationsCalendarState {
    pub language: Language,
    pub notifications: Vec<FlyoutNotificationItem>,
    pub dnd_active: bool,
    pub today_header: String,
    pub month_label: String,
    pub month_offset: i32,
    pub calendar_cells: Vec<(u8, bool, bool)>,
    pub calendar_collapsed: bool,
    pub focus_minutes: u32,
    pub focus_seconds_left: u32,
    pub focus_running: bool,
}

impl Default for NotificationsCalendarState {
    fn default() -> Self {
        Self {
            language: Language::En,
            notifications: Vec::new(),
            dnd_active: false,
            today_header: String::new(),
            month_label: String::new(),
            month_offset: 0,
            calendar_cells: Vec::new(),
            calendar_collapsed: false,
            focus_minutes: 30,
            focus_seconds_left: 30 * 60,
            focus_running: false,
        }
    }
}

pub fn paint_notifications_calendar(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &NotificationsCalendarState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let is_id = state.language == Language::Id;
    let inner = bounds.inset(15.0, 15.0);
    let mut y = inner.y;

    // 1. Notifications header + count badge + 2-step Clear All + DND toggle
    let title = if is_id { "Notifikasi" } else { "Notifications" };
    let t_st = TextStyle {
        family: FontFamilyKind::Sans,
        size: 14.0,
        weight: 600,
        color: pal.text,
        align: TextAlign::Left,
        valign: VAlign::Center,
        no_wrap: true,
        ..Default::default()
    };
    let tw = canvas.measure_text(title, t_st, 150.0).width;
    canvas.draw_text(RectF::new(inner.x, y, tw + 4.0, 30.0), title, t_st);

    if !state.notifications.is_empty() {
        let cnt = state.notifications.len().to_string();
        let cr = RectF::new(inner.x + tw + 8.0, y + 6.0, 24.0, 18.0);
        canvas.fill_rounded_rect(cr, 9.0, pal.chip_bg);
        canvas.draw_text(
            cr,
            &cnt,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 10.5,
                weight: 600,
                color: pal.text_2,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
    }

    let mut rx = inner.right();
    let dnd_r = RectF::new(rx - 28.0, y + 1.0, 28.0, 28.0);
    canvas.fill_rounded_rect(dnd_r, 8.0, if state.dnd_active { pal.accent } else { pal.chip_bg });
    draw_moon_icon(
        canvas,
        dnd_r.center_x(),
        dnd_r.center_y(),
        13.0,
        if state.dnd_active { pal.accent_text } else { pal.text_2 },
    );
    hits.push_hover(dnd_r, FlyoutAction::ToggleDnd, "nc:dnd");
    rx = dnd_r.x - 6.0;

    if !state.notifications.is_empty() {
        let confirming = ui.confirm_clear_notifs;
        let lbl = if confirming {
            if is_id { "Yakin hapus?" } else { "Confirm clear?" }
        } else if is_id {
            "Hapus semua"
        } else {
            "Clear all"
        };
        let cw = if confirming { 104.0 } else { 96.0 };
        let clr_r = RectF::new(rx - cw, y + 1.0, cw, 28.0);
        if confirming {
            canvas.fill_rounded_rect(clr_r, 8.0, pal.danger_bg);
            canvas.stroke_rounded_rect(clr_r.inset(0.5, 0.5), 7.5, pal.status_red.with_alpha(0.5), 1.0);
        } else {
            paint_flyout_chip(canvas, clr_r, 8.0, pal, ui.is_hovered("nc:clear"));
        }
        draw_trash_icon(canvas, clr_r.x + 13.0, clr_r.center_y(), 11.0, if confirming { pal.danger_text } else { pal.text_2 });
        canvas.draw_text(
            RectF::new(clr_r.x + 23.0, clr_r.y, clr_r.w - 26.0, clr_r.h),
            lbl,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.0,
                weight: 500,
                color: if confirming { pal.danger_text } else { pal.text_2 },
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        hits.push_hover(clr_r, FlyoutAction::ClearAllNotifications, "nc:clear");
    }

    y += 38.0;

    // 2. Calendar block sits at the bottom; notifications expand cleanly when calendar collapses!
    let focus_h = 44.0;
    let cal_h = if state.calendar_collapsed { 44.0 } else { 244.0 };
    let cal_top = inner.bottom() - focus_h - cal_h - 10.0;
    let notif_rect = RectF::new(inner.x, y, inner.w, (cal_top - y - 10.0).max(52.0));

    canvas.push_clip_rect(notif_rect);
    hits.push_clip(notif_rect);
    if state.notifications.is_empty() {
        let mid = notif_rect.center_y();
        draw_bell_icon(canvas, notif_rect.center_x(), mid - 18.0, 22.0, pal.text_muted);
        canvas.draw_text(
            RectF::new(notif_rect.x, mid + 2.0, notif_rect.w, 18.0),
            if is_id { "Tidak ada notifikasi baru" } else { "No new notifications" },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.0,
                weight: 600,
                color: pal.text_2,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        canvas.draw_text(
            RectF::new(notif_rect.x, mid + 20.0, notif_rect.w, 16.0),
            if is_id { "Semua sudah terbaca" } else { "You are all caught up" },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 10.5,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
    } else {
        let mut ny = notif_rect.y - ui.scroll_y;
        for n in state.notifications.iter().take(12) {
            let nr = RectF::new(notif_rect.x, ny, notif_rect.w, 64.0);
            let hk = format!("nc:item:{}", n.id);
            paint_flyout_card(canvas, nr, pal, Some(12.0));
            if ui.is_hovered(&hk) {
                canvas.fill_rounded_rect(nr, 12.0, pal.item_hover);
            }
            let ic = RectF::new(nr.x + 10.0, nr.y + 10.0, 20.0, 20.0);
            if let Some(ref bmp) = n.icon_bitmap {
                canvas.draw_bitmap_bgra(ic, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
            } else {
                draw_bell_icon(canvas, ic.center_x(), ic.center_y(), 12.0, pal.link);
            }
            canvas.draw_text_ellipsis(
                RectF::new(ic.right() + 6.0, nr.y + 8.0, nr.w - 110.0, 16.0),
                &n.app_name,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 600,
                    color: pal.text_muted,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(nr.right() - 80.0, nr.y + 8.0, 50.0, 16.0),
                &n.time_label,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 9.5,
                    weight: 400,
                    color: pal.text_muted,
                    align: TextAlign::Right,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text_ellipsis(
                RectF::new(nr.x + 12.0, nr.y + 27.0, nr.w - 38.0, 16.0),
                &n.title,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.5,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text_ellipsis(
                RectF::new(nr.x + 12.0, nr.y + 43.0, nr.w - 24.0, 15.0),
                &n.body,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 400,
                    color: pal.text_2,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            // Card activation hit rect (pushed before dismiss X so X wins on top)
            hits.push_hover(
                nr,
                FlyoutAction::ActivateNotification {
                    app_name: n.app_name.clone(),
                    aumid: n.aumid.clone(),
                    body: n.body.clone(),
                },
                hk,
            );
            let dis_r = RectF::new(nr.right() - 26.0, nr.y + 6.0, 20.0, 20.0);
            draw_x_icon(canvas, dis_r.center_x(), dis_r.center_y(), 10.0, pal.text_muted);
            hits.push_hover(dis_r, FlyoutAction::DismissNotification(n.id.clone()), format!("nc:x:{}", n.id));
            ny += 70.0;
        }
        hits.max_scroll_y = ((ny + ui.scroll_y) - notif_rect.bottom()).max(0.0);
    }
    hits.pop_clip();
    canvas.pop_clip();

    // 3. Calendar card
    let cal_card = RectF::new(inner.x, cal_top, inner.w, cal_h);
    paint_flyout_card(canvas, cal_card, pal, Some(14.0));

    canvas.draw_text_ellipsis(
        RectF::new(cal_card.x + 12.0, cal_card.y + 10.0, cal_card.w - 60.0, 24.0),
        &state.today_header,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.5,
            weight: 600,
            color: pal.text,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    let col_r = RectF::new(cal_card.right() - 34.0, cal_card.y + 10.0, 24.0, 24.0);
    paint_flyout_chip(canvas, col_r, 6.0, pal, ui.is_hovered("nc:collapse"));
    draw_chevron_down(canvas, col_r.center_x(), col_r.center_y(), 11.0, pal.text_2);
    hits.push_hover(col_r, FlyoutAction::ToggleCalendarCollapse, "nc:collapse");

    if !state.calendar_collapsed {
        let nav_y = cal_card.y + 42.0;
        canvas.draw_text_ellipsis(
            RectF::new(cal_card.x + 12.0, nav_y, 145.0, 24.0),
            &state.month_label,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.0,
                weight: 600,
                color: pal.text_2,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        let mut nrx = cal_card.right() - 10.0;
        let next_r = RectF::new(nrx - 24.0, nav_y, 24.0, 24.0);
        paint_flyout_chip(canvas, next_r, 6.0, pal, ui.is_hovered("nc:nextm"));
        draw_chevron_right(canvas, next_r.center_x(), next_r.center_y(), 11.0, pal.text_2);
        hits.push_hover(next_r, FlyoutAction::NextMonth, "nc:nextm");
        nrx = next_r.x - 4.0;

        let prev_r = RectF::new(nrx - 24.0, nav_y, 24.0, 24.0);
        paint_flyout_chip(canvas, prev_r, 6.0, pal, ui.is_hovered("nc:prevm"));
        draw_chevron_left(canvas, prev_r.center_x(), prev_r.center_y(), 11.0, pal.text_2);
        hits.push_hover(prev_r, FlyoutAction::PrevMonth, "nc:prevm");
        nrx = prev_r.x - 6.0;

        if state.month_offset != 0 {
            let td_r = RectF::new(nrx - 56.0, nav_y + 1.0, 56.0, 22.0);
            paint_flyout_chip(canvas, td_r, 6.0, pal, ui.is_hovered("nc:today"));
            canvas.draw_text(
                td_r,
                if is_id { "Hari ini" } else { "Today" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 600,
                    color: pal.link,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(td_r, FlyoutAction::JumpToday, "nc:today");
        }

        let headers = if is_id {
            ["Mg", "Sn", "Sl", "Rb", "Km", "Jm", "Sb"]
        } else {
            ["Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"]
        };
        let gx = cal_card.x + 10.0;
        let cell_w = (cal_card.w - 20.0) / 7.0;
        let hy = nav_y + 28.0;
        for (i, h) in headers.iter().enumerate() {
            canvas.draw_text(
                RectF::new(gx + i as f32 * cell_w, hy, cell_w, 18.0),
                h,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 600,
                    color: if i == 0 { pal.status_red } else { pal.text_muted },
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
        }
        let gy = hy + 20.0;
        let cell_h = 24.0;
        for (idx, &(day, in_month, is_today)) in state.calendar_cells.iter().take(42).enumerate() {
            let r = idx / 7;
            let c = idx % 7;
            let cr = RectF::new(gx + c as f32 * cell_w + 3.0, gy + r as f32 * cell_h + 1.0, cell_w - 6.0, cell_h - 2.0);
            if is_today {
                canvas.fill_rounded_rect(cr, 11.0, pal.accent);
            }
            let col = if is_today {
                pal.accent_text
            } else if !in_month {
                pal.text_muted.with_alpha(0.42)
            } else if c == 0 {
                pal.status_red
            } else {
                pal.text
            };
            canvas.draw_text(
                cr,
                &day.to_string(),
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: if is_today { 700 } else { 500 },
                    color: col,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
        }
    }

    // 4. Focus session footer (live MM:SS countdown, disabled +/- when running, Stop square vs Play)
    let foc_r = RectF::new(inner.x, inner.bottom() - focus_h, inner.w, focus_h);
    paint_flyout_card(canvas, foc_r, pal, Some(12.0));

    let minus_r = RectF::new(foc_r.x + 8.0, foc_r.center_y() - 12.0, 24.0, 24.0);
    let plus_r = RectF::new(foc_r.x + 114.0, foc_r.center_y() - 12.0, 24.0, 24.0);
    let ctrl_alpha = if state.focus_running { 0.35 } else { 1.0 };
    canvas.fill_rounded_rect(minus_r, 6.0, pal.chip_bg.with_alpha(ctrl_alpha * 0.14));
    draw_minus_icon(canvas, minus_r.center_x(), minus_r.center_y(), 11.0, pal.text_2.with_alpha(ctrl_alpha));
    canvas.fill_rounded_rect(plus_r, 6.0, pal.chip_bg.with_alpha(ctrl_alpha * 0.14));
    draw_plus_icon(canvas, plus_r.center_x(), plus_r.center_y(), 11.0, pal.text_2.with_alpha(ctrl_alpha));
    if !state.focus_running {
        hits.push_hover(minus_r, FlyoutAction::AdjustFocusMinutes(-5), "nc:fmin");
        hits.push_hover(plus_r, FlyoutAction::AdjustFocusMinutes(5), "nc:fplus");
    }

    let time_str = if state.focus_running {
        let m = state.focus_seconds_left / 60;
        let s = state.focus_seconds_left % 60;
        format!("{m:02}:{s:02}")
    } else if is_id {
        format!("{} mnt", state.focus_minutes)
    } else {
        format!("{} min", state.focus_minutes)
    };
    canvas.draw_text(
        RectF::new(minus_r.right() + 4.0, foc_r.y, plus_r.x - minus_r.right() - 8.0, foc_r.h),
        &time_str,
        TextStyle {
            family: FontFamilyKind::Mono,
            size: 12.0,
            weight: 600,
            color: if state.focus_running { pal.link } else { pal.text },
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );

    let act_r = RectF::new(foc_r.right() - 96.0, foc_r.center_y() - 14.0, 88.0, 28.0);
    canvas.fill_rounded_rect(
        act_r,
        8.0,
        if state.focus_running {
            RgbaColor::rgb(220, 38, 38)
        } else if ui.is_hovered("nc:fgo") {
            pal.accent_hover
        } else {
            pal.accent
        },
    );
    if state.focus_running {
        draw_stop_square(canvas, act_r.x + 16.0, act_r.center_y(), 10.0, RgbaColor::WHITE);
    } else {
        draw_play_icon(canvas, act_r.x + 16.0, act_r.center_y(), 10.0, RgbaColor::WHITE);
    }
    canvas.draw_text(
        RectF::new(act_r.x + 26.0, act_r.y, act_r.w - 30.0, act_r.h),
        if state.focus_running {
            if is_id { "Hentikan" } else { "End" }
        } else if is_id {
            "Fokus"
        } else {
            "Focus"
        },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 600,
            color: RgbaColor::WHITE,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push_hover(act_r, FlyoutAction::ToggleFocusSession, "nc:fgo");
}
