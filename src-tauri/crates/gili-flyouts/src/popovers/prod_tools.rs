use crate::icons::{
    draw_check_icon, draw_copy_icon, draw_crop_icon, draw_folder_icon, draw_monitor_icon,
    draw_plus_icon, draw_swap_icon, draw_trash_icon,
};
use crate::model::{FlyoutAction, FlyoutHitMap, FlyoutUiRuntime};
use crate::popovers::helpers::{
    convert_unit_value, evaluate_calc_expression, format_calc_number, normalize_number_input,
    paint_button, paint_empty_text, paint_input_box,
};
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
        ModulePopoverData::Calculator {
            tab_conv,
            expr,
            conv_cat,
            conv_amount,
            conv_from,
            conv_to,
        } => {
            let tab_bar = RectF::new(body.x, y, body.w, 28.0);
            canvas.fill_rounded_rect(tab_bar, 9.0, pal.subtle_bg);
            let hw = (tab_bar.w - 4.0) * 0.5;
            let t1 = RectF::new(tab_bar.x + 2.0, tab_bar.y + 2.0, hw, 24.0);
            let t2 = RectF::new(t1.right(), tab_bar.y + 2.0, hw, 24.0);
            paint_button(
                canvas,
                t1,
                if is_id { "Kalkulator" } else { "Calculator" },
                if !tab_conv { pal.accent } else { RgbaColor::TRANSPARENT },
                if !tab_conv { pal.accent_text } else { pal.text_2 },
                None,
                7.0,
                11.0,
            );
            hits.push_hover(t1, FlyoutAction::PopoverAction { module_id: id, action: "tab:calc".into() }, "calc:t1");

            paint_button(
                canvas,
                t2,
                if is_id { "Konverter" } else { "Converter" },
                if *tab_conv { pal.accent } else { RgbaColor::TRANSPARENT },
                if *tab_conv { pal.accent_text } else { pal.text_2 },
                None,
                7.0,
                11.0,
            );
            hits.push_hover(t2, FlyoutAction::PopoverAction { module_id: id, action: "tab:conv".into() }, "calc:t2");
            y += 36.0;

            if !tab_conv {
                let disp = RectF::new(body.x, y, body.w, 64.0);
                canvas.fill_rounded_rect(disp, 11.0, pal.control_bg);
                canvas.stroke_rounded_rect(disp.inset(0.5, 0.5), 10.5, pal.control_border, 1.0);
                paint_input_box(
                    canvas,
                    RectF::new(disp.x + 6.0, disp.y + 4.0, disp.w - 12.0, 24.0),
                    expr,
                    if is_id { "cth: 24*15, 15% dari 240" } else { "e.g. 24*15, 15% of 240" },
                    "calc:expr",
                    pal,
                    ui,
                    hits,
                    true,
                );
                let evaluated = evaluate_calc_expression(expr).map(format_calc_number);
                let result_str = evaluated.clone().unwrap_or_else(|| "—".into());
                let cp_r = RectF::new(disp.x + 8.0, disp.y + 34.0, 24.0, 24.0);
                if let Some(ref valid_res) = evaluated {
                    if ui.copied_key.as_deref() == Some(valid_res.as_str()) {
                        draw_check_icon(canvas, cp_r.center_x(), cp_r.center_y(), 11.0, pal.status_green);
                    } else {
                        draw_copy_icon(canvas, cp_r.center_x(), cp_r.center_y(), 11.0, pal.text_muted);
                    }
                    hits.push_hover(cp_r, FlyoutAction::CopyText(valid_res.clone()), "calc:copy");
                } else {
                    draw_copy_icon(canvas, cp_r.center_x(), cp_r.center_y(), 11.0, pal.text_muted.with_alpha(0.35));
                }
                canvas.draw_text_ellipsis(
                    RectF::new(cp_r.right() + 6.0, disp.y + 32.0, disp.w - 46.0, 28.0),
                    &format!("= {result_str}"),
                    TextStyle {
                        family: FontFamilyKind::Mono,
                        size: 16.5,
                        weight: 700,
                        color: pal.link,
                        align: TextAlign::Right,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 72.0;

                const KEYS: [&str; 20] = [
                    "C", "⌫", "%", "÷",
                    "7", "8", "9", "×",
                    "4", "5", "6", "-",
                    "1", "2", "3", "+",
                    "0", ".", "()", "=",
                ];
                let gap = 5.0;
                let kw = (body.w - gap * 3.0) / 4.0;
                let kh = 30.0;
                for (i, k) in KEYS.iter().enumerate() {
                    let r = i / 4;
                    let c = i % 4;
                    let kr = RectF::new(body.x + c as f32 * (kw + gap), y + r as f32 * (kh + gap), kw, kh);
                    if *k == "()" {
                        let hw = (kw - 3.0) * 0.5;
                        let left_p = RectF::new(kr.x, kr.y, hw, kh);
                        let right_p = RectF::new(kr.x + hw + 3.0, kr.y, hw, kh);
                        let lbg = if ui.is_hovered("calc:k:lp") { pal.item_hover } else { pal.chip_bg };
                        paint_button(canvas, left_p, "(", lbg, pal.text, None, 7.0, 12.0);
                        hits.push_hover(
                            left_p,
                            FlyoutAction::PopoverAction { module_id: id, action: "key:(".into() },
                            "calc:k:lp",
                        );
                        let rbg = if ui.is_hovered("calc:k:rp") { pal.item_hover } else { pal.chip_bg };
                        paint_button(canvas, right_p, ")", rbg, pal.text, None, 7.0, 12.0);
                        hits.push_hover(
                            right_p,
                            FlyoutAction::PopoverAction { module_id: id, action: "key:)".into() },
                            "calc:k:rp",
                        );
                        continue;
                    }
                    let is_eq = *k == "=";
                    let is_op = matches!(*k, "C" | "⌫" | "%" | "÷" | "×" | "-" | "+");
                    let hk = format!("calc:k:{i}");
                    let bg = if is_eq {
                        pal.accent
                    } else if ui.is_hovered(&hk) {
                        pal.item_hover
                    } else if is_op {
                        pal.tile_active_bg
                    } else {
                        pal.chip_bg
                    };
                    let fg = if is_eq {
                        pal.accent_text
                    } else if is_op {
                        pal.link
                    } else {
                        pal.text
                    };
                    paint_button(canvas, kr, k, bg, fg, None, 7.0, 12.0);
                    hits.push_hover(
                        kr,
                        FlyoutAction::PopoverAction { module_id: id, action: format!("key:{k}") },
                        hk,
                    );
                }
                y + 5.0 * (kh + gap) + 4.0
            } else {
                // Converter 4 categories
                let cats = [
                    ("currency", if is_id { "Kurs" } else { "Currency" }),
                    ("length", if is_id { "Panjang" } else { "Length" }),
                    ("weight", if is_id { "Berat" } else { "Weight" }),
                    ("temp", if is_id { "Suhu" } else { "Temp" }),
                ];
                let cw = (body.w - 12.0) / 4.0;
                for (i, (cid, lbl)) in cats.iter().enumerate() {
                    let cr = RectF::new(body.x + i as f32 * (cw + 4.0), y, cw, 24.0);
                    let active = conv_cat == cid;
                    paint_button(
                        canvas,
                        cr,
                        lbl,
                        if active { pal.accent } else { pal.chip_bg },
                        if active { pal.accent_text } else { pal.text_2 },
                        None,
                        7.0,
                        10.0,
                    );
                    hits.push_hover(
                        cr,
                        FlyoutAction::PopoverAction { module_id: id, action: format!("cat:{cid}") },
                        format!("conv:c:{cid}"),
                    );
                }
                y += 32.0;

                canvas.draw_text(
                    RectF::new(body.x, y, 64.0, 28.0),
                    if is_id { "Jumlah:" } else { "Amount:" },
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 11.0,
                        weight: 500,
                        color: pal.text_2,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                paint_input_box(
                    canvas,
                    RectF::new(body.x + 64.0, y, body.w - 64.0, 28.0),
                    conv_amount,
                    "100",
                    "conv:amount",
                    pal,
                    ui,
                    hits,
                    true,
                );
                y += 36.0;

                let unit_w = (body.w - 40.0) * 0.5;
                let from_r = RectF::new(body.x, y, unit_w, 30.0);
                paint_button(canvas, from_r, conv_from, pal.card_bg, pal.text, Some(pal.card_border), 8.0, 11.5);
                hits.push_hover(from_r, FlyoutAction::PopoverAction { module_id: id, action: "cycle_from".into() }, "conv:from");

                let sw_r = RectF::new(from_r.right() + 6.0, y + 1.0, 28.0, 28.0);
                paint_flyout_chip(canvas, sw_r, 8.0, pal, ui.is_hovered("conv:swap"));
                draw_swap_icon(canvas, sw_r.center_x(), sw_r.center_y(), 13.0, pal.link);
                hits.push_hover(sw_r, FlyoutAction::PopoverAction { module_id: id, action: "swap".into() }, "conv:swap");

                let to_r = RectF::new(sw_r.right() + 6.0, y, unit_w, 30.0);
                paint_button(canvas, to_r, conv_to, pal.card_bg, pal.text, Some(pal.card_border), 8.0, 11.5);
                hits.push_hover(to_r, FlyoutAction::PopoverAction { module_id: id, action: "cycle_to".into() }, "conv:to");
                y += 40.0;

                let parsed_amt = normalize_number_input(conv_amount.trim())
                    .parse::<f64>()
                    .ok()
                    .filter(|v| v.is_finite());
                let valid_out = parsed_amt
                    .map(|amt| convert_unit_value(conv_cat, amt, conv_from, conv_to))
                    .filter(|v| v.is_finite());
                let res_txt = valid_out
                    .map(|v| format!("{} {conv_to}", format_calc_number(v)))
                    .unwrap_or_else(|| "—".into());
                let res_r = RectF::new(body.x, y, body.w, 42.0);
                canvas.fill_rounded_rect(res_r, 10.0, pal.control_bg);
                canvas.stroke_rounded_rect(res_r.inset(0.5, 0.5), 9.5, pal.control_border, 1.0);
                canvas.draw_text_ellipsis(
                    RectF::new(res_r.x + 12.0, res_r.y, res_r.w - 44.0, res_r.h),
                    &res_txt,
                    TextStyle {
                        family: FontFamilyKind::Mono,
                        size: 14.0,
                        weight: 700,
                        color: pal.link,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                let cp = RectF::new(res_r.right() - 32.0, res_r.center_y() - 12.0, 24.0, 24.0);
                if valid_out.is_some() {
                    if ui.copied_key.as_deref() == Some(res_txt.as_str()) {
                        draw_check_icon(canvas, cp.center_x(), cp.center_y(), 12.0, pal.status_green);
                    } else {
                        draw_copy_icon(canvas, cp.center_x(), cp.center_y(), 12.0, pal.text_2);
                    }
                    hits.push_hover(cp, FlyoutAction::CopyText(res_txt), "conv:copy");
                } else {
                    draw_copy_icon(canvas, cp.center_x(), cp.center_y(), 12.0, pal.text_muted.with_alpha(0.35));
                }
                y + 52.0
            }
        }
        ModulePopoverData::Screenshot { error } => {
            let cw = (body.w - 8.0) * 0.5;
            let c1 = RectF::new(body.x, y, cw, 78.0);
            paint_flyout_card(canvas, c1, pal, Some(10.0));
            if ui.is_hovered("ss:snip") {
                canvas.fill_rounded_rect(c1, 10.0, pal.item_hover);
            }
            draw_crop_icon(canvas, c1.center_x(), c1.y + 22.0, 18.0, RgbaColor::rgb(56, 189, 248));
            canvas.draw_text(
                RectF::new(c1.x + 6.0, c1.y + 38.0, c1.w - 12.0, 17.0),
                if is_id { "Pilih Area" } else { "Select Area" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.5,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(c1.x + 6.0, c1.y + 55.0, c1.w - 12.0, 15.0),
                "Snipping Tool",
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 9.5,
                    weight: 400,
                    color: pal.text_muted,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(c1, FlyoutAction::TriggerSnippingTool, "ss:snip");

            let c2 = RectF::new(c1.right() + 8.0, y, cw, 78.0);
            paint_flyout_card(canvas, c2, pal, Some(10.0));
            if ui.is_hovered("ss:full") {
                canvas.fill_rounded_rect(c2, 10.0, pal.item_hover);
            }
            draw_monitor_icon(canvas, c2.center_x(), c2.y + 22.0, 18.0, pal.status_green);
            canvas.draw_text(
                RectF::new(c2.x + 6.0, c2.y + 38.0, c2.w - 12.0, 17.0),
                if is_id { "Layar Penuh" } else { "Fullscreen" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.5,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(c2.x + 6.0, c2.y + 55.0, c2.w - 12.0, 15.0),
                if is_id { "PrtScn + Simpan" } else { "PrtScn + Save" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 9.5,
                    weight: 400,
                    color: pal.text_muted,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(c2, FlyoutAction::TriggerFullscreenScreenshot, "ss:full");
            y += 84.0;
            if let Some(err) = error {
                canvas.draw_text_ellipsis(
                    RectF::new(body.x, y, body.w, 18.0),
                    err,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 500,
                        color: pal.status_red,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 22.0;
            }
            y
        }
        ModulePopoverData::QuickLauncher { input, history } => {
            let inp = RectF::new(body.x, y, body.w - 58.0, 32.0);
            paint_input_box(
                canvas,
                inp,
                input,
                if is_id { "notepad, cmd, atau url..." } else { "notepad, cmd, or url..." },
                "ql:input",
                pal,
                ui,
                hits,
                false,
            );
            let go = RectF::new(body.right() - 52.0, y, 52.0, 32.0);
            paint_button(
                canvas,
                go,
                if is_id { "Buka" } else { "Open" },
                RgbaColor::rgb(234, 179, 8),
                RgbaColor::rgb(9, 9, 11),
                None,
                8.0,
                11.0,
            );
            hits.push_hover(go, FlyoutAction::PopoverAction { module_id: id, action: "launch_input".into() }, "ql:go");
            y += 40.0;

            let cw = (body.w - 6.0) * 0.5;
            let presets: [(&str, FlyoutAction); 4] = [
                ("Notepad", FlyoutAction::SystemTarget("notepad".into())),
                (if is_id { "Kalkulator" } else { "Calculator" }, FlyoutAction::SystemTarget("calc".into())),
                ("Explorer", FlyoutAction::TriggerFileExplorer),
                ("Task Mgr", FlyoutAction::TriggerTaskManager),
            ];
            for (i, (lbl, act)) in presets.into_iter().enumerate() {
                let r = i / 2;
                let c = i % 2;
                let pr = RectF::new(body.x + c as f32 * (cw + 6.0), y + r as f32 * 36.0, cw, 30.0);
                let hk = format!("ql:p:{i}");
                paint_flyout_chip(canvas, pr, 8.0, pal, ui.is_hovered(&hk));
                if i == 2 {
                    draw_folder_icon(canvas, pr.x + 14.0, pr.center_y(), 12.0, pal.warning_text);
                }
                canvas.draw_text(
                    pr,
                    lbl,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 11.0,
                        weight: 600,
                        color: pal.text,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                hits.push_hover(pr, act, hk);
            }
            y += 76.0;

            if !history.is_empty() {
                canvas.fill_rect(RectF::new(body.x, y, body.w, 1.0), pal.separator);
                y += 8.0;
                canvas.draw_text(
                    RectF::new(body.x, y, body.w - 64.0, 18.0),
                    if is_id { "Riwayat terakhir" } else { "Recent history" },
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
                let clr = RectF::new(body.right() - 56.0, y, 56.0, 18.0);
                canvas.draw_text(
                    clr,
                    if is_id { "Bersihkan" } else { "Clear" },
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 600,
                        color: pal.link,
                        align: TextAlign::Right,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                hits.push_hover(clr, FlyoutAction::PopoverAction { module_id: id, action: "clear_history".into() }, "ql:clr");
                y += 22.0;

                for (i, h) in history.iter().take(5).enumerate() {
                    let hr = RectF::new(body.x, y, body.w, 24.0);
                    paint_flyout_chip(canvas, hr, 6.0, pal, ui.is_hovered(&format!("ql:h:{i}")));
                    canvas.draw_text_ellipsis(
                        hr.inset(8.0, 0.0),
                        h,
                        TextStyle {
                            family: FontFamilyKind::Mono,
                            size: 10.5,
                            weight: 500,
                            color: pal.text_2,
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    hits.push_hover(hr, FlyoutAction::SystemTarget(h.clone()), format!("ql:h:{i}"));
                    y += 28.0;
                }
            }
            y
        }
        ModulePopoverData::TextSnippet {
            items,
            input_code,
            input_text,
        } => {
            if items.is_empty() {
                paint_empty_text(
                    canvas,
                    RectF::new(body.x, y, body.w, 42.0),
                    if is_id { "Belum ada snippet tersimpan." } else { "No saved snippets yet." },
                    pal,
                );
                y += 48.0;
            } else {
                for sn in items {
                    let rr = RectF::new(body.x, y, body.w, 42.0);
                    paint_flyout_card(canvas, rr, pal, Some(9.0));
                    canvas.draw_text_ellipsis(
                        RectF::new(rr.x + 9.0, rr.y + 4.0, rr.w - 64.0, 16.0),
                        &sn.code,
                        TextStyle {
                            family: FontFamilyKind::Mono,
                            size: 10.5,
                            weight: 700,
                            color: pal.link,
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    canvas.draw_text_ellipsis(
                        RectF::new(rr.x + 9.0, rr.y + 21.0, rr.w - 64.0, 16.0),
                        &sn.text,
                        TextStyle {
                            family: FontFamilyKind::Sans,
                            size: 11.0,
                            weight: 400,
                            color: pal.text,
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    let cp = RectF::new(rr.right() - 48.0, rr.center_y() - 10.0, 20.0, 20.0);
                    if ui.copied_key.as_deref() == Some(sn.text.as_str()) {
                        draw_check_icon(canvas, cp.center_x(), cp.center_y(), 11.0, pal.status_green);
                    } else {
                        draw_copy_icon(canvas, cp.center_x(), cp.center_y(), 11.0, pal.text_2);
                    }
                    hits.push_hover(cp, FlyoutAction::CopyText(sn.text.clone()), format!("sn:c:{}", sn.id));

                    let dl = RectF::new(rr.right() - 24.0, rr.center_y() - 10.0, 20.0, 20.0);
                    draw_trash_icon(canvas, dl.center_x(), dl.center_y(), 11.0, pal.text_muted);
                    hits.push_hover(
                        dl,
                        FlyoutAction::PopoverAction { module_id: id, action: format!("del:{}", sn.id) },
                        format!("sn:d:{}", sn.id),
                    );
                    y += 46.0;
                }
            }
            canvas.fill_rect(RectF::new(body.x, y + 2.0, body.w, 1.0), pal.separator);
            y += 10.0;
            let code_r = RectF::new(body.x, y, 64.0, 28.0);
            paint_input_box(canvas, code_r, input_code, if is_id { ";kode" } else { ";code" }, "sn:code", pal, ui, hits, true);
            let txt_r = RectF::new(code_r.right() + 6.0, y, body.w - 104.0, 28.0);
            paint_input_box(
                canvas,
                txt_r,
                input_text,
                if is_id { "Kalimat template..." } else { "Template phrase..." },
                "sn:text",
                pal,
                ui,
                hits,
                false,
            );
            let add_r = RectF::new(body.right() - 28.0, y, 28.0, 28.0);
            canvas.fill_rounded_rect(add_r, 8.0, pal.accent);
            draw_plus_icon(canvas, add_r.center_x(), add_r.center_y(), 13.0, pal.accent_text);
            hits.push_hover(add_r, FlyoutAction::PopoverAction { module_id: id, action: "add".into() }, "sn:add");
            y + 34.0
        }
        _ => y,
    }
}
