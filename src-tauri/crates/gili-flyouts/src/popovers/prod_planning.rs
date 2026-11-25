use crate::icons::{
    draw_check_icon, draw_chevron_left, draw_chevron_right, draw_external_link_icon,
    draw_flame_icon, draw_plus_icon, draw_refresh_icon, draw_trash_icon,
};
use crate::model::{FlyoutAction, FlyoutHitMap, FlyoutUiRuntime};
use crate::popovers::helpers::{paint_button, paint_empty_text, paint_input_box, paint_progress_bar};
use crate::popovers::{ModulePopoverData, ModulePopoverState};
use crate::theme::{paint_flyout_card, paint_flyout_chip, FlyoutPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

pub fn paint(
    canvas: &mut GfxCanvas<'_>,
    body: RectF,
    state: &ModulePopoverState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let id = state.module_id;
    let mut y = body.y - ui.scroll_y;

    match &state.data {
        ModulePopoverData::MiniCalendar {
            month_label,
            month_offset,
            cells,
            today_full,
        } => {
            let lbl_w = if *month_offset != 0 {
                (body.w - 112.0).max(80.0)
            } else {
                (body.w - 60.0).max(110.0)
            };
            canvas.draw_text_ellipsis(
                RectF::new(body.x, y, lbl_w, 24.0),
                month_label,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 12.0,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let next_r = RectF::new(body.right() - 24.0, y, 24.0, 24.0);
            paint_flyout_chip(canvas, next_r, 6.0, pal, ui.is_hovered("mcal:next"));
            draw_chevron_right(canvas, next_r.center_x(), next_r.center_y(), 11.0, pal.text_2);
            hits.push_hover(next_r, FlyoutAction::PopoverAction { module_id: id, action: "next_month".into() }, "mcal:next");

            let prev_r = RectF::new(next_r.x - 28.0, y, 24.0, 24.0);
            paint_flyout_chip(canvas, prev_r, 6.0, pal, ui.is_hovered("mcal:prev"));
            draw_chevron_left(canvas, prev_r.center_x(), prev_r.center_y(), 11.0, pal.text_2);
            hits.push_hover(prev_r, FlyoutAction::PopoverAction { module_id: id, action: "prev_month".into() }, "mcal:prev");

            if *month_offset != 0 {
                let td_r = RectF::new(prev_r.x - 52.0, y + 1.0, 48.0, 22.0);
                paint_flyout_chip(canvas, td_r, 6.0, pal, ui.is_hovered("mcal:today"));
                canvas.draw_text(
                    td_r,
                    if is_id { "Hari ini" } else { "Today" },
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 9.5,
                        weight: 600,
                        color: pal.link,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                hits.push_hover(td_r, FlyoutAction::PopoverAction { module_id: id, action: "today".into() }, "mcal:today");
            }
            y += 30.0;

            let headers = if is_id {
                ["Sn", "Sl", "Rb", "Km", "Jm", "Sb", "Mg"]
            } else {
                ["Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"]
            };
            let cw = body.w / 7.0;
            for (i, h) in headers.iter().enumerate() {
                canvas.draw_text(
                    RectF::new(body.x + i as f32 * cw, y, cw, 16.0),
                    h,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 9.5,
                        weight: 600,
                        color: if i == 6 { pal.status_red } else { pal.text_muted },
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
            }
            y += 18.0;
            for (idx, &(day, in_month, is_today)) in cells.iter().take(42).enumerate() {
                let r = idx / 7;
                let c = idx % 7;
                let cr = RectF::new(body.x + c as f32 * cw + 2.0, y + r as f32 * 25.0, cw - 4.0, 23.0);
                if is_today {
                    canvas.fill_rounded_rect(cr, 7.0, pal.accent);
                }
                let txt = if day == 0 { String::new() } else { day.to_string() };
                canvas.draw_text(
                    cr,
                    &txt,
                    TextStyle {
                        family: FontFamilyKind::Mono,
                        size: 10.5,
                        weight: if is_today { 700 } else { 500 },
                        color: if is_today {
                            pal.accent_text
                        } else if !in_month {
                            pal.text_muted.with_alpha(0.4)
                        } else if c == 6 {
                            pal.status_red
                        } else {
                            pal.text
                        },
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
            }
            let rows = cells.len().min(42).div_ceil(7).max(5);
            y += rows as f32 * 25.0 + 6.0;
            canvas.fill_rect(RectF::new(body.x, y, body.w, 1.0), pal.separator);
            canvas.draw_text_ellipsis(
                RectF::new(body.x, y + 6.0, body.w, 18.0),
                today_full,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 500,
                    color: pal.text_2,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y + 26.0
        }
        ModulePopoverData::ClassSchedule {
            items,
            next_idx,
            input_subject,
            input_room,
            input_time,
        } => {
            if items.is_empty() {
                paint_empty_text(
                    canvas,
                    RectF::new(body.x, y, body.w, 42.0),
                    if is_id { "Belum ada jadwal kelas tersimpan." } else { "No saved class schedules yet." },
                    pal,
                );
                y += 48.0;
            } else {
                for (i, cls) in items.iter().enumerate() {
                    let rr = RectF::new(body.x, y, body.w, 42.0);
                    let is_next = *next_idx == Some(i);
                    if is_next {
                        canvas.fill_rounded_rect(rr, 9.0, pal.tile_active_bg);
                        canvas.stroke_rounded_rect(rr.inset(0.5, 0.5), 8.5, pal.tile_active_border, 1.0);
                    } else {
                        paint_flyout_card(canvas, rr, pal, Some(9.0));
                    }
                    canvas.draw_text_ellipsis(
                        RectF::new(rr.x + 9.0, rr.y + 4.0, rr.w - 38.0, 17.0),
                        &cls.subject,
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
                    let sub = if is_next {
                        format!(
                            "{} · {}{}",
                            cls.time,
                            cls.room,
                            if is_id { " (Berikutnya)" } else { " (Next)" }
                        )
                    } else {
                        format!("{} · {}", cls.time, cls.room)
                    };
                    canvas.draw_text_ellipsis(
                        RectF::new(rr.x + 9.0, rr.y + 21.0, rr.w - 38.0, 15.0),
                        &sub,
                        TextStyle {
                            family: FontFamilyKind::Sans,
                            size: 10.0,
                            weight: 400,
                            color: if is_next { pal.link } else { pal.text_muted },
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    let del = RectF::new(rr.right() - 26.0, rr.center_y() - 10.0, 20.0, 20.0);
                    draw_trash_icon(canvas, del.center_x(), del.center_y(), 11.0, pal.text_muted);
                    hits.push_hover(
                        del,
                        FlyoutAction::PopoverAction {
                            module_id: id,
                            action: format!("del:{}", cls.id),
                        },
                        format!("cls:d:{}", cls.id),
                    );
                    y += 46.0;
                }
            }
            canvas.fill_rect(RectF::new(body.x, y + 2.0, body.w, 1.0), pal.separator);
            y += 10.0;
            let subj_r = RectF::new(body.x, y, body.w, 28.0);
            paint_input_box(
                canvas,
                subj_r,
                input_subject,
                if is_id { "Mata kuliah..." } else { "Course / subject..." },
                "cls:subj",
                pal,
                ui,
                hits,
                false,
            );
            y += 34.0;
            let room_r = RectF::new(body.x, y, body.w - 102.0, 28.0);
            paint_input_box(
                canvas,
                room_r,
                input_room,
                if is_id { "Ruang" } else { "Room" },
                "cls:room",
                pal,
                ui,
                hits,
                false,
            );
            let time_r = RectF::new(room_r.right() + 6.0, y, 62.0, 28.0);
            paint_input_box(canvas, time_r, input_time, "09:00", "cls:time", pal, ui, hits, true);
            let add_r = RectF::new(body.right() - 28.0, y, 28.0, 28.0);
            canvas.fill_rounded_rect(add_r, 8.0, pal.accent);
            draw_plus_icon(canvas, add_r.center_x(), add_r.center_y(), 13.0, pal.accent_text);
            hits.push_hover(add_r, FlyoutAction::PopoverAction { module_id: id, action: "add".into() }, "cls:add");
            y + 34.0
        }
        ModulePopoverData::Countdown {
            title,
            target_date,
            days_diff,
            formatted_target,
        } => {
            let hero = RectF::new(body.x, y, body.w, 56.0);
            paint_flyout_card(canvas, hero, pal, Some(11.0));
            let is_invalid = *days_diff == i32::MIN || formatted_target.trim().is_empty();
            let ring_col = if is_invalid {
                pal.text_muted
            } else if *days_diff == 0 {
                pal.status_green
            } else if *days_diff < 0 {
                pal.text_muted
            } else if *days_diff <= 3 {
                pal.status_red
            } else {
                pal.warning_text
            };
            let badge = RectF::new(hero.x + 10.0, hero.center_y() - 18.0, 42.0, 36.0);
            canvas.fill_rounded_rect(badge, 9.0, ring_col.with_alpha(0.20));
            let badge_txt = if is_invalid {
                "—".into()
            } else {
                format!("{}d", days_diff.abs())
            };
            canvas.draw_text_ellipsis(
                badge.inset(2.0, 0.0),
                &badge_txt,
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: if badge_txt.len() > 4 { 9.5 } else { 12.0 },
                    weight: 700,
                    color: ring_col,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let status_txt = if is_invalid {
                if is_id { "Format: YYYY-MM-DD".into() } else { "Format: YYYY-MM-DD".into() }
            } else if *days_diff == 0 {
                if is_id { "Hari ini!".into() } else { "Today!".into() }
            } else if *days_diff > 0 {
                if is_id { format!("{days_diff} hari lagi") } else { format!("{days_diff} days left") }
            } else {
                let a = days_diff.abs();
                if is_id { format!("Lewat {a} hari") } else { format!("{a} days ago") }
            };
            canvas.draw_text_ellipsis(
                RectF::new(badge.right() + 10.0, hero.y + 8.0, hero.w - 64.0, 20.0),
                &status_txt,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 13.5,
                    weight: 700,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text_ellipsis(
                RectF::new(badge.right() + 10.0, hero.y + 30.0, hero.w - 64.0, 16.0),
                formatted_target,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 400,
                    color: pal.text_muted,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y += 66.0;

            canvas.draw_text(
                RectF::new(body.x, y, body.w, 16.0),
                if is_id { "Nama acara / tenggat" } else { "Event / deadline name" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 500,
                    color: pal.text_muted,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y += 18.0;
            paint_input_box(
                canvas,
                RectF::new(body.x, y, body.w, 30.0),
                title,
                if is_id { "Contoh: Sidang Skripsi" } else { "e.g. Thesis Defense" },
                "cd:title",
                pal,
                ui,
                hits,
                false,
            );
            y += 38.0;

            canvas.draw_text(
                RectF::new(body.x, y, body.w, 16.0),
                if is_id { "Tanggal target (YYYY-MM-DD)" } else { "Target date (YYYY-MM-DD)" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 500,
                    color: pal.text_muted,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y += 18.0;
            let date_r = RectF::new(body.x, y, body.w - 64.0, 30.0);
            paint_input_box(canvas, date_r, target_date, "2026-12-31", "cd:date", pal, ui, hits, true);
            let save_r = RectF::new(body.right() - 58.0, y, 58.0, 30.0);
            paint_button(
                canvas,
                save_r,
                if is_id { "Simpan" } else { "Save" },
                pal.accent,
                pal.accent_text,
                None,
                8.0,
                10.5,
            );
            hits.push_hover(save_r, FlyoutAction::PopoverAction { module_id: id, action: "save".into() }, "cd:save");
            y += 38.0;

            let pw = (body.w - 12.0) / 3.0;
            for (i, d) in [7u32, 14, 30].iter().enumerate() {
                let pr = RectF::new(body.x + i as f32 * (pw + 6.0), y, pw, 26.0);
                let lbl = if is_id { format!("+{d} Hari") } else { format!("+{d} Days") };
                paint_button(canvas, pr, &lbl, pal.chip_bg, pal.text_2, None, 7.0, 10.5);
                hits.push_hover(pr, FlyoutAction::PopoverAction { module_id: id, action: format!("preset:{d}") }, format!("cd:p:{d}"));
            }
            y + 32.0
        }
        ModulePopoverData::DayProgress {
            day_pct,
            day_left_h,
            day_left_m,
            month_name,
            day_of_month,
            days_in_month,
            year,
            day_of_year,
            days_in_year,
        } => {
            let m_pct = (*day_of_month as f32 / (*days_in_month).max(1) as f32).clamp(0.0, 1.0);
            let y_pct = (*day_of_year as f32 / (*days_in_year).max(1) as f32).clamp(0.0, 1.0);
            let rows = [
                (
                    if is_id { "Hari Ini".to_string() } else { "Today".to_string() },
                    format!("{day_pct:.1}%"),
                    (day_pct / 100.0).clamp(0.0, 1.0),
                    if pal.is_light { RgbaColor::rgb(190, 24, 93) } else { RgbaColor::rgb(236, 72, 153) },
                    if is_id { format!("Sisa {day_left_h}j {day_left_m}m") } else { format!("{day_left_h}h {day_left_m}m left") },
                ),
                (
                    month_name.clone(),
                    format!("{day_of_month}/{days_in_month} {}", if is_id { "hr" } else { "d" }),
                    m_pct,
                    pal.link,
                    if is_id { format!("{}% bulan ini", (m_pct * 100.0).round() as u32) } else { format!("{}% of month", (m_pct * 100.0).round() as u32) },
                ),
                (
                    if is_id { format!("Tahun {year}") } else { format!("Year {year}") },
                    format!("{day_of_year}/{days_in_year} {}", if is_id { "hr" } else { "d" }),
                    y_pct,
                    if pal.is_light { RgbaColor::rgb(109, 40, 217) } else { RgbaColor::rgb(167, 139, 250) },
                    if is_id { format!("{}% tahun berjalan", (y_pct * 100.0).round() as u32) } else { format!("{}% of year elapsed", (y_pct * 100.0).round() as u32) },
                ),
            ];
            for (lbl, val, ratio, col, sub) in rows {
                canvas.draw_text(
                    RectF::new(body.x, y, body.w * 0.55, 18.0),
                    &lbl,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 11.0,
                        weight: 600,
                        color: pal.text,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                canvas.draw_text(
                    RectF::new(body.x + body.w * 0.55, y, body.w * 0.45, 18.0),
                    &val,
                    TextStyle {
                        family: FontFamilyKind::Mono,
                        size: 11.0,
                        weight: 600,
                        color: col,
                        align: TextAlign::Right,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                paint_progress_bar(canvas, RectF::new(body.x, y + 21.0, body.w, 6.0), ratio, col, pal);
                canvas.draw_text(
                    RectF::new(body.x, y + 30.0, body.w, 15.0),
                    &sub,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 9.5,
                        weight: 400,
                        color: pal.text_muted,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 54.0;
            }
            y
        }
        ModulePopoverData::HabitStreak {
            title,
            count,
            checked_today,
        } => {
            let hero = RectF::new(body.x, y, body.w, 54.0);
            paint_flyout_card(canvas, hero, pal, Some(11.0));
            let ic = RectF::new(hero.x + 10.0, hero.center_y() - 18.0, 36.0, 36.0);
            canvas.fill_rounded_rect(ic, 9.0, RgbaColor::new(245, 158, 11, 0.22));
            draw_flame_icon(canvas, ic.center_x(), ic.center_y(), 17.0, pal.warning_text);

            let cnt_lbl = if is_id {
                format!("{count} Hari")
            } else if *count == 1 {
                "1 Day".into()
            } else {
                format!("{count} Days")
            };
            canvas.draw_text(
                RectF::new(ic.right() + 10.0, hero.y + 8.0, hero.w - 94.0, 20.0),
                &cnt_lbl,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 15.0,
                    weight: 700,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text_ellipsis(
                RectF::new(ic.right() + 10.0, hero.y + 30.0, hero.w - 94.0, 15.0),
                if *checked_today {
                    if is_id { "Check-in hari ini tercatat" } else { "Checked in today" }
                } else if is_id {
                    "Belum check-in hari ini"
                } else {
                    "Not checked in today"
                },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 400,
                    color: if *checked_today { pal.status_green } else { pal.text_muted },
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let rst_r = RectF::new(hero.right() - 36.0, hero.center_y() - 14.0, 28.0, 28.0);
            paint_flyout_chip(canvas, rst_r, 7.0, pal, ui.is_hovered("str:rst"));
            draw_refresh_icon(canvas, rst_r.center_x(), rst_r.center_y(), 12.0, pal.text_2);
            hits.push_hover(rst_r, FlyoutAction::PopoverAction { module_id: id, action: "reset".into() }, "str:rst");
            y += 64.0;

            canvas.draw_text(
                RectF::new(body.x, y, body.w, 16.0),
                if is_id { "Nama kebiasaan" } else { "Habit name" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 500,
                    color: pal.text_muted,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y += 18.0;
            paint_input_box(
                canvas,
                RectF::new(body.x, y, body.w, 30.0),
                title,
                if is_id { "Contoh: Belajar 30 menit" } else { "e.g. Study 30 mins" },
                "str:title",
                pal,
                ui,
                hits,
                false,
            );
            y += 40.0;

            let cta = RectF::new(body.x, y, body.w, 34.0);
            if *checked_today {
                paint_button(
                    canvas,
                    cta,
                    if is_id { "Selesai Hari Ini · Batal" } else { "Done Today · Undo" },
                    RgbaColor::new(34, 197, 94, 0.20),
                    pal.status_green,
                    Some(RgbaColor::new(34, 197, 94, 0.42)),
                    9.0,
                    11.5,
                );
            } else {
                paint_button(
                    canvas,
                    cta,
                    if is_id { "Tandai Selesai Hari Ini" } else { "Mark Done Today" },
                    RgbaColor::rgb(245, 158, 11),
                    RgbaColor::rgb(9, 9, 11),
                    None,
                    9.0,
                    11.5,
                );
            }
            draw_check_icon(
                canvas,
                cta.x + 18.0,
                cta.center_y(),
                12.0,
                if *checked_today { pal.status_green } else { RgbaColor::rgb(9, 9, 11) },
            );
            hits.push_hover(cta, FlyoutAction::PopoverAction { module_id: id, action: "toggle".into() }, "str:tog");
            y + 40.0
        }
        ModulePopoverData::ScreenTime {
            date_key,
            active_seconds,
            offset_seconds,
        } => {
            let eff = active_seconds.saturating_sub(*offset_seconds);
            let h = eff / 3600;
            let m = (eff % 3600) / 60;
            let dur = if is_id { format!("{h}j {m}m") } else { format!("{h}h {m}m") };
            let hero = RectF::new(body.x, y, body.w, 54.0);
            paint_flyout_card(canvas, hero, pal, Some(11.0));
            canvas.draw_text(
                RectF::new(hero.x + 12.0, hero.y + 6.0, hero.w - 56.0, 24.0),
                &dur,
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 18.0,
                    weight: 700,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let sub = if is_id {
                format!("Aktif hari ini ({date_key})")
            } else {
                format!("Active today ({date_key})")
            };
            canvas.draw_text_ellipsis(
                RectF::new(hero.x + 12.0, hero.y + 31.0, hero.w - 56.0, 15.0),
                &sub,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 400,
                    color: pal.text_muted,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let rst = RectF::new(hero.right() - 36.0, hero.center_y() - 14.0, 28.0, 28.0);
            paint_flyout_chip(canvas, rst, 7.0, pal, ui.is_hovered("st:rst"));
            draw_refresh_icon(canvas, rst.center_x(), rst.center_y(), 12.0, pal.text_2);
            hits.push_hover(rst, FlyoutAction::PopoverAction { module_id: id, action: "reset_toggle".into() }, "st:rst");
            y += 64.0;

            let pct = ((eff as f32 / 14400.0) * 100.0).round().clamp(0.0, 100.0) as u32;
            canvas.draw_text(
                RectF::new(body.x, y, body.w - 44.0, 16.0),
                if is_id { "Pemakaian vs batas harian (4j)" } else { "Usage vs daily limit (4h)" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 500,
                    color: pal.text_2,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(body.right() - 40.0, y, 40.0, 16.0),
                &format!("{pct}%"),
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 10.5,
                    weight: 600,
                    color: if pct >= 90 { pal.warning_text } else { pal.link },
                    align: TextAlign::Right,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let bar_col = if pct >= 90 { RgbaColor::rgb(245, 158, 11) } else { RgbaColor::rgb(56, 189, 248) };
            paint_progress_bar(canvas, RectF::new(body.x, y + 20.0, body.w, 8.0), pct as f32 / 100.0, bar_col, pal);
            y += 34.0;

            canvas.draw_text(
                RectF::new(body.x, y, body.w, 28.0),
                if is_id {
                    "Disinkronkan dari waktu aktif Windows hari ini (tidak termasuk sleep)."
                } else {
                    "Synced with Windows active awake time today (excludes sleep)."
                },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 9.5,
                    weight: 400,
                    color: pal.text_muted,
                    align: TextAlign::Left,
                    valign: VAlign::Top,
                    ..Default::default()
                },
            );
            y += 34.0;

            let btn = RectF::new(body.x, y, body.w, 28.0);
            paint_flyout_chip(canvas, btn, 7.0, pal, ui.is_hovered("st:pwr"));
            draw_external_link_icon(canvas, btn.x + 14.0, btn.center_y(), 10.0, pal.link);
            canvas.draw_text_ellipsis(
                RectF::new(btn.x + 26.0, btn.y, btn.w - 32.0, btn.h),
                if is_id { "Pengaturan Daya & Layar Windows" } else { "Windows Power & Screen Settings" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 500,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(btn, FlyoutAction::SystemTarget("ms-settings:powersleep".into()), "st:pwr");
            y + 34.0
        }
        _ => y,
    }
}
