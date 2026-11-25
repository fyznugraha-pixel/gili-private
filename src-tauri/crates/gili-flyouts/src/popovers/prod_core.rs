use crate::icons::{
    draw_check_icon, draw_copy_icon, draw_external_link_icon, draw_pause_icon, draw_play_icon,
    draw_plus_icon, draw_refresh_icon, draw_trash_icon,
};
use crate::model::{FlyoutAction, FlyoutHitMap, FlyoutUiRuntime, ModulePopoverId};
use crate::popovers::helpers::{paint_button, paint_empty_text, paint_input_box};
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
        ModulePopoverData::Events {
            items,
            input_time,
            input_title,
        } => {
            if items.is_empty() {
                paint_empty_text(
                    canvas,
                    RectF::new(body.x, y, body.w, 42.0),
                    if is_id { "Belum ada jadwal acara hari ini." } else { "No events scheduled for today." },
                    pal,
                );
                y += 48.0;
            } else {
                for (i, ev) in items.iter().enumerate() {
                    let rr = RectF::new(body.x, y, body.w, 34.0);
                    let is_next = i == 0;
                    if is_next {
                        canvas.fill_rounded_rect(rr, 9.0, pal.tile_active_bg);
                        canvas.stroke_rounded_rect(rr.inset(0.5, 0.5), 8.5, pal.tile_active_border, 1.0);
                    } else {
                        paint_flyout_card(canvas, rr, pal, Some(9.0));
                    }
                    canvas.draw_text_ellipsis(
                        RectF::new(rr.x + 8.0, rr.y, 44.0, rr.h),
                        &ev.time,
                        TextStyle {
                            family: FontFamilyKind::Mono,
                            size: 11.0,
                            weight: 700,
                            color: pal.link,
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    canvas.draw_text_ellipsis(
                        RectF::new(rr.x + 54.0, rr.y, rr.w - 86.0, rr.h),
                        &ev.title,
                        TextStyle {
                            family: FontFamilyKind::Sans,
                            size: 11.5,
                            weight: 500,
                            color: pal.text,
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    let chk = RectF::new(rr.right() - 26.0, rr.center_y() - 11.0, 22.0, 22.0);
                    let hk = format!("ev:del:{}", ev.id);
                    if ui.is_hovered(&hk) {
                        canvas.fill_rounded_rect(chk, 6.0, pal.item_hover);
                    }
                    draw_check_icon(canvas, chk.center_x(), chk.center_y(), 12.0, pal.status_green);
                    hits.push_hover(
                        chk,
                        FlyoutAction::PopoverAction {
                            module_id: id,
                            action: format!("del:{}", ev.id),
                        },
                        hk,
                    );
                    y += 39.0;
                }
            }
            canvas.fill_rect(RectF::new(body.x, y + 2.0, body.w, 1.0), pal.separator);
            y += 10.0;
            let time_r = RectF::new(body.x, y, 62.0, 28.0);
            paint_input_box(canvas, time_r, input_time, "15:00", "ev:time", pal, ui, hits, true);
            let title_r = RectF::new(time_r.right() + 6.0, y, body.w - 102.0, 28.0);
            paint_input_box(
                canvas,
                title_r,
                input_title,
                if is_id { "Tambah acara..." } else { "Add event..." },
                "ev:title",
                pal,
                ui,
                hits,
                false,
            );
            let add_r = RectF::new(body.right() - 28.0, y, 28.0, 28.0);
            canvas.fill_rounded_rect(add_r, 8.0, pal.accent);
            draw_plus_icon(canvas, add_r.center_x(), add_r.center_y(), 13.0, pal.accent_text);
            hits.push_hover(
                add_r,
                FlyoutAction::PopoverAction { module_id: id, action: "add".into() },
                "ev:add",
            );
            y + 34.0
        }
        ModulePopoverData::Todo { items, input_text } => {
            let inp_r = RectF::new(body.x, y, body.w - 34.0, 28.0);
            paint_input_box(
                canvas,
                inp_r,
                input_text,
                if is_id { "Tulis tugas baru..." } else { "Write a new task..." },
                "todo:input",
                pal,
                ui,
                hits,
                false,
            );
            let add_r = RectF::new(body.right() - 28.0, y, 28.0, 28.0);
            canvas.fill_rounded_rect(add_r, 8.0, pal.accent);
            draw_plus_icon(canvas, add_r.center_x(), add_r.center_y(), 13.0, pal.accent_text);
            hits.push_hover(
                add_r,
                FlyoutAction::PopoverAction { module_id: id, action: "add".into() },
                "todo:add",
            );
            y += 36.0;

            if items.is_empty() {
                paint_empty_text(
                    canvas,
                    RectF::new(body.x, y, body.w, 42.0),
                    if is_id { "Belum ada daftar tugas." } else { "No tasks yet." },
                    pal,
                );
                y += 48.0;
            } else {
                for item in items {
                    let rr = RectF::new(body.x, y, body.w, 32.0);
                    paint_flyout_card(canvas, rr, pal, Some(8.0));
                    let circ = RectF::new(rr.x + 8.0, rr.center_y() - 8.0, 16.0, 16.0);
                    if item.completed {
                        canvas.fill_rounded_rect(circ, 8.0, pal.status_green);
                        draw_check_icon(canvas, circ.center_x(), circ.center_y(), 9.0, RgbaColor::WHITE);
                    } else {
                        canvas.stroke_rounded_rect(circ, 8.0, pal.text_muted, 1.3);
                    }
                    canvas.draw_text_ellipsis(
                        RectF::new(circ.right() + 8.0, rr.y, rr.w - 60.0, rr.h),
                        &item.text,
                        TextStyle {
                            family: FontFamilyKind::Sans,
                            size: 11.5,
                            weight: 500,
                            color: if item.completed { pal.text_muted } else { pal.text },
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    hits.push_hover(
                        RectF::new(rr.x, rr.y, rr.w - 28.0, rr.h),
                        FlyoutAction::PopoverAction {
                            module_id: id,
                            action: format!("toggle:{}", item.id),
                        },
                        format!("todo:t:{}", item.id),
                    );
                    let del = RectF::new(rr.right() - 24.0, rr.center_y() - 10.0, 20.0, 20.0);
                    draw_trash_icon(canvas, del.center_x(), del.center_y(), 11.0, pal.text_muted);
                    hits.push_hover(
                        del,
                        FlyoutAction::PopoverAction {
                            module_id: id,
                            action: format!("del:{}", item.id),
                        },
                        format!("todo:d:{}", item.id),
                    );
                    y += 36.0;
                }
            }
            y + 4.0
        }
        ModulePopoverData::Pomodoro {
            is_break,
            running,
            remaining_sec,
            focus_mins,
            break_mins,
        } => {
            let mm = remaining_sec / 60;
            let ss = remaining_sec % 60;
            canvas.draw_text(
                RectF::new(body.x, y + 2.0, body.w, 40.0),
                &format!("{mm:02}:{ss:02}"),
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 28.0,
                    weight: 700,
                    color: if *is_break { pal.status_green } else { pal.text },
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y += 48.0;

            let half = (body.w - 6.0) * 0.5;
            let foc_r = RectF::new(body.x, y, half, 28.0);
            let brk_r = RectF::new(foc_r.right() + 6.0, y, half, 28.0);
            let foc_lbl = if is_id { format!("Fokus ({focus_mins}m)") } else { format!("Focus ({focus_mins}m)") };
            let brk_lbl = if is_id { format!("Rehat ({break_mins}m)") } else { format!("Break ({break_mins}m)") };
            paint_button(
                canvas,
                foc_r,
                &foc_lbl,
                if !is_break { RgbaColor::new(239, 68, 68, 0.22) } else { pal.chip_bg },
                if !is_break { pal.status_red } else { pal.text_2 },
                if !is_break { Some(RgbaColor::new(239, 68, 68, 0.45)) } else { None },
                8.0,
                11.0,
            );
            hits.push_hover(foc_r, FlyoutAction::PopoverAction { module_id: id, action: "mode:focus".into() }, "pomo:foc");

            paint_button(
                canvas,
                brk_r,
                &brk_lbl,
                if *is_break { RgbaColor::new(34, 197, 94, 0.22) } else { pal.chip_bg },
                if *is_break { pal.status_green } else { pal.text_2 },
                if *is_break { Some(RgbaColor::new(34, 197, 94, 0.45)) } else { None },
                8.0,
                11.0,
            );
            hits.push_hover(brk_r, FlyoutAction::PopoverAction { module_id: id, action: "mode:break".into() }, "pomo:brk");
            y += 38.0;

            let main_r = RectF::new(body.x, y, body.w - 40.0, 32.0);
            let btn_col = if *is_break { RgbaColor::rgb(22, 163, 74) } else { RgbaColor::rgb(239, 68, 68) };
            canvas.fill_rounded_rect(main_r, 9.0, btn_col);
            if *running {
                draw_pause_icon(canvas, main_r.center_x() - 24.0, main_r.center_y(), 12.0, RgbaColor::WHITE);
            } else {
                draw_play_icon(canvas, main_r.center_x() - 24.0, main_r.center_y(), 12.0, RgbaColor::WHITE);
            }
            canvas.draw_text(
                RectF::new(main_r.x + 14.0, main_r.y, main_r.w - 14.0, main_r.h),
                if *running {
                    if is_id { "Jeda" } else { "Pause" }
                } else if is_id {
                    "Mulai"
                } else {
                    "Start"
                },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 12.0,
                    weight: 600,
                    color: RgbaColor::WHITE,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(main_r, FlyoutAction::PopoverAction { module_id: id, action: "toggle".into() }, "pomo:go");

            let rst_r = RectF::new(body.right() - 32.0, y, 32.0, 32.0);
            paint_flyout_chip(canvas, rst_r, 9.0, pal, ui.is_hovered("pomo:rst"));
            draw_refresh_icon(canvas, rst_r.center_x(), rst_r.center_y(), 13.0, pal.text_2);
            hits.push_hover(rst_r, FlyoutAction::PopoverAction { module_id: id, action: "reset".into() }, "pomo:rst");
            y + 38.0
        }
        ModulePopoverData::QuickNote { items, input_text } => {
            let inp_r = RectF::new(body.x, y, body.w - 38.0, 32.0);
            paint_input_box(
                canvas,
                inp_r,
                input_text,
                if is_id { "Ketik ide kilat lalu Enter..." } else { "Type a quick idea and press Enter..." },
                "note:input",
                pal,
                ui,
                hits,
                false,
            );
            let add_r = RectF::new(body.right() - 32.0, y, 32.0, 32.0);
            canvas.fill_rounded_rect(add_r, 8.0, pal.accent);
            draw_plus_icon(canvas, add_r.center_x(), add_r.center_y(), 14.0, pal.accent_text);
            hits.push_hover(add_r, FlyoutAction::PopoverAction { module_id: id, action: "add".into() }, "note:add");
            y += 40.0;

            if items.is_empty() {
                paint_empty_text(
                    canvas,
                    RectF::new(body.x, y, body.w, 42.0),
                    if is_id { "Belum ada catatan kilat." } else { "No quick notes yet." },
                    pal,
                );
                y += 48.0;
            } else {
                for n in items {
                    let rr = RectF::new(body.x, y, body.w, 34.0);
                    paint_flyout_card(canvas, rr, pal, Some(8.0));
                    canvas.draw_text_ellipsis(
                        RectF::new(rr.x + 9.0, rr.y, rr.w - 60.0, rr.h),
                        &n.text,
                        TextStyle {
                            family: FontFamilyKind::Sans,
                            size: 11.5,
                            weight: 400,
                            color: pal.text,
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    let cp_r = RectF::new(rr.right() - 48.0, rr.center_y() - 10.0, 20.0, 20.0);
                    let copied = ui.copied_key.as_deref() == Some(n.text.as_str());
                    if copied {
                        draw_check_icon(canvas, cp_r.center_x(), cp_r.center_y(), 11.0, pal.status_green);
                    } else {
                        draw_copy_icon(canvas, cp_r.center_x(), cp_r.center_y(), 11.0, pal.text_muted);
                    }
                    hits.push_hover(cp_r, FlyoutAction::CopyText(n.text.clone()), format!("note:c:{}", n.id));

                    let dl_r = RectF::new(rr.right() - 24.0, rr.center_y() - 10.0, 20.0, 20.0);
                    draw_trash_icon(canvas, dl_r.center_x(), dl_r.center_y(), 11.0, pal.text_muted);
                    hits.push_hover(
                        dl_r,
                        FlyoutAction::PopoverAction {
                            module_id: id,
                            action: format!("del:{}", n.id),
                        },
                        format!("note:d:{}", n.id),
                    );
                    y += 39.0;
                }
            }
            y + 4.0
        }
        ModulePopoverData::Clipboard { items } => {
            canvas.draw_text(
                RectF::new(body.x, y, body.w - 50.0, 20.0),
                if is_id { "Klik item untuk menyalin" } else { "Click item to copy immediately" },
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
            let ref_r = RectF::new(body.right() - 44.0, y, 20.0, 20.0);
            draw_refresh_icon(canvas, ref_r.center_x(), ref_r.center_y(), 11.0, pal.text_2);
            hits.push_hover(ref_r, FlyoutAction::PopoverAction { module_id: id, action: "refresh".into() }, "clip:ref");

            if !items.is_empty() {
                let clr_r = RectF::new(body.right() - 20.0, y, 20.0, 20.0);
                draw_trash_icon(canvas, clr_r.center_x(), clr_r.center_y(), 11.0, pal.text_muted);
                hits.push_hover(clr_r, FlyoutAction::PopoverAction { module_id: id, action: "clear".into() }, "clip:clr");
            }
            y += 26.0;

            if items.is_empty() {
                paint_empty_text(
                    canvas,
                    RectF::new(body.x, y, body.w, 42.0),
                    if is_id { "Belum ada riwayat salinan teks." } else { "No copied text history yet." },
                    pal,
                );
                y += 48.0;
            } else {
                for (idx, txt) in items.iter().take(15).enumerate() {
                    let rr = RectF::new(body.x, y, body.w, 34.0);
                    let hk = format!("clip:{idx}");
                    paint_flyout_card(canvas, rr, pal, Some(8.0));
                    if ui.is_hovered(&hk) {
                        canvas.fill_rounded_rect(rr, 8.0, pal.item_hover);
                    }
                    canvas.draw_text_ellipsis(
                        RectF::new(rr.x + 9.0, rr.y, rr.w - 58.0, rr.h),
                        txt,
                        TextStyle {
                            family: FontFamilyKind::Mono,
                            size: 11.0,
                            weight: 400,
                            color: pal.text,
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    let copied = ui.copied_key.as_deref() == Some(txt.as_str());
                    canvas.draw_text(
                        RectF::new(rr.right() - 48.0, rr.y, 42.0, rr.h),
                        if copied {
                            if is_id { "Disalin" } else { "Copied" }
                        } else if is_id {
                            "Salin"
                        } else {
                            "Copy"
                        },
                        TextStyle {
                            family: FontFamilyKind::Sans,
                            size: 10.0,
                            weight: 600,
                            color: if copied { pal.status_green } else { pal.link },
                            align: TextAlign::Right,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    hits.push_hover(rr, FlyoutAction::CopyText(txt.clone()), hk);
                    y += 38.0;
                }
            }
            y + 4.0
        }
        ModulePopoverData::DropZone { files } => {
            let msg = if files.is_empty() {
                if is_id {
                    "Belum ada file di Drop Zone.".to_string()
                } else {
                    "No files in Drop Zone yet.".to_string()
                }
            } else if is_id {
                format!("{} file siap dibagikan di Shelf Island.", files.len())
            } else {
                format!("{} files ready in Island Shelf.", files.len())
            };
            let clear_reserve = if files.is_empty() { 0.0 } else { 54.0 };
            canvas.draw_text_ellipsis(
                RectF::new(body.x, y, body.w - clear_reserve, 24.0),
                &msg,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 400,
                    color: pal.text_2,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            if !files.is_empty() {
                let clr = RectF::new(body.right() - 48.0, y + 2.0, 48.0, 20.0);
                paint_flyout_chip(canvas, clr, 6.0, pal, ui.is_hovered("dz:clr"));
                canvas.draw_text(
                    clr,
                    if is_id { "Hapus" } else { "Clear" },
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 9.5,
                        weight: 600,
                        color: pal.status_red,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                hits.push_hover(
                    clr,
                    FlyoutAction::PopoverAction { module_id: ModulePopoverId::DropZoneMini, action: "clear".into() },
                    "dz:clr",
                );
            }
            y += 28.0;

            for (idx, f) in files.iter().enumerate() {
                let fr = RectF::new(body.x, y, body.w, 24.0);
                canvas.fill_rounded_rect(fr, 6.0, pal.subtle_bg);
                let display_name = f.rsplit(['\\', '/']).next().unwrap_or(f);
                canvas.draw_text_ellipsis(
                    RectF::new(fr.x + 8.0, fr.y, fr.w - 30.0, fr.h),
                    display_name,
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
                let del_r = RectF::new(fr.right() - 22.0, fr.center_y() - 9.0, 18.0, 18.0);
                let del_hk = format!("dz:d:{idx}");
                if ui.is_hovered(&del_hk) {
                    canvas.fill_rounded_rect(del_r, 5.0, pal.item_hover);
                }
                draw_trash_icon(canvas, del_r.center_x(), del_r.center_y(), 10.0, pal.text_muted);
                hits.push_hover(
                    del_r,
                    FlyoutAction::PopoverAction {
                        module_id: ModulePopoverId::DropZoneMini,
                        action: format!("del:{idx}"),
                    },
                    del_hk,
                );
                y += 28.0;
            }

            let choose_r = RectF::new(body.x, y + 4.0, body.w - 94.0, 30.0);
            paint_button(
                canvas,
                choose_r,
                if is_id { "+ Pilih File" } else { "+ Choose Files" },
                pal.accent,
                pal.accent_text,
                None,
                8.0,
                11.0,
            );
            hits.push_hover(
                choose_r,
                FlyoutAction::PopoverAction { module_id: ModulePopoverId::DropZoneMini, action: "pick".into() },
                "dz:pick",
            );

            let shelf_r = RectF::new(choose_r.right() + 6.0, y + 4.0, 88.0, 30.0);
            paint_flyout_chip(canvas, shelf_r, 8.0, pal, ui.is_hovered("dz:open"));
            draw_external_link_icon(canvas, shelf_r.x + 12.0, shelf_r.center_y(), 10.0, pal.text_2);
            canvas.draw_text(
                RectF::new(shelf_r.x + 20.0, shelf_r.y, shelf_r.w - 24.0, shelf_r.h),
                if is_id { "Buka Shelf" } else { "Open Shelf" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(shelf_r, FlyoutAction::OpenNotchTab("drop_shelf".into()), "dz:open");
            y + 40.0
        }
        _ => y,
    }
}
