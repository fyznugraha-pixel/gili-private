use crate::icons::{
    draw_check_icon, draw_copy_icon, draw_refresh_icon, draw_sun_icon,
};
use crate::model::{FlyoutAction, FlyoutHitMap, FlyoutUiRuntime};
use crate::popovers::helpers::{paint_button, paint_input_box, paint_progress_bar};
use crate::popovers::{ModulePopoverData, ModulePopoverState};
use crate::theme::{paint_flyout_card, paint_flyout_chip, FlyoutPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

pub const DAILY_QUOTES_EN: [&str; 7] = [
    "Small steady steps beat bursts of perfection.",
    "Focus on one meaningful thing before checking the rest.",
    "Clarity comes from action, not endless planning.",
    "Protect your quiet hours — that is where real craft lives.",
    "Progress compounds fastest when you keep showing up.",
    "Rest is part of the work, not the opposite of it.",
    "Finish the tiny task you keep postponing first.",
];

pub const DAILY_QUOTES_ID: [&str; 7] = [
    "Langkah kecil yang konsisten mengalahkan semangat sesaat.",
    "Fokus pada satu hal bermakna sebelum mengecek sisanya.",
    "Kejelasan lahir dari aksi, bukan rencana tanpa henti.",
    "Jaga jam tenangmu — di sanalah karya terbaik lahir.",
    "Kemajuan berlipat ganda saat kamu terus hadir setiap hari.",
    "Istirahat adalah bagian dari kerja, bukan lawannya.",
    "Selesaikan dulu tugas kecil yang paling sering kamu tunda.",
];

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
        ModulePopoverData::Weather {
            city,
            temp_c,
            condition,
            humidity,
            is_rain,
            input_city,
            error,
        } => {
            let hero = RectF::new(body.x, y, body.w, 68.0);
            paint_flyout_card(canvas, hero, pal, Some(11.0));
            canvas.draw_text(
                RectF::new(hero.x + 12.0, hero.y + 6.0, hero.w - 58.0, 24.0),
                &format!("{temp_c}°C"),
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 20.0,
                    weight: 700,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text_ellipsis(
                RectF::new(hero.x + 12.0, hero.y + 31.0, hero.w - 58.0, 16.0),
                &format!("{city} · {condition}"),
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
            let hum = if is_id { format!("Kelembapan {humidity}%") } else { format!("Humidity {humidity}%") };
            canvas.draw_text(
                RectF::new(hero.x + 12.0, hero.y + 47.0, hero.w - 58.0, 15.0),
                &hum,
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
            if *is_rain {
                let cx = hero.right() - 26.0;
                let cy = hero.center_y() - 3.0;
                let col = RgbaColor::rgb(56, 189, 248);
                canvas.fill_rounded_rect(RectF::new(cx - 11.0, cy - 3.0, 22.0, 9.0), 4.5, col.with_alpha(0.32));
                canvas.stroke_rounded_rect(RectF::new(cx - 11.0, cy - 3.0, 22.0, 9.0), 4.5, col, 1.4);
                canvas.draw_line(PointF::new(cx - 5.0, cy + 8.0), PointF::new(cx - 7.0, cy + 13.0), col, 1.5, true);
                canvas.draw_line(PointF::new(cx, cy + 8.0), PointF::new(cx - 2.0, cy + 13.0), col, 1.5, true);
                canvas.draw_line(PointF::new(cx + 5.0, cy + 8.0), PointF::new(cx + 3.0, cy + 13.0), col, 1.5, true);
            } else {
                draw_sun_icon(canvas, hero.right() - 26.0, hero.center_y(), 22.0, pal.warning_text);
            }
            y += 76.0;

            let inp = RectF::new(body.x, y, body.w - 64.0, 28.0);
            paint_input_box(
                canvas,
                inp,
                input_city,
                if is_id { "Ganti kota..." } else { "Change city..." },
                "wx:city",
                pal,
                ui,
                hits,
                false,
            );
            let save_r = RectF::new(body.right() - 58.0, y, 58.0, 28.0);
            paint_button(canvas, save_r, if is_id { "Simpan" } else { "Save" }, pal.accent, pal.accent_text, None, 8.0, 10.5);
            hits.push_hover(save_r, FlyoutAction::PopoverAction { module_id: id, action: "save_city".into() }, "wx:save");
            y += 34.0;
            if let Some(err) = error {
                canvas.draw_text_ellipsis(
                    RectF::new(body.x, y, body.w, 16.0),
                    err,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 500,
                        color: pal.status_red,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 20.0;
            }
            y
        }
        ModulePopoverData::WorldClock { pair_idx, times, .. } => {
            const ZONES: [(&str, &str); 5] = [
                ("JKT", "Jakarta"),
                ("TYO", "Tokyo"),
                ("LON", "London"),
                ("NYC", "New York"),
                ("SYD", "Sydney"),
            ];
            let second = (*pair_idx + 1) % 5;
            for (i, (code, name)) in ZONES.iter().enumerate() {
                let rr = RectF::new(body.x, y, body.w, 34.0);
                let active = i == *pair_idx || i == second;
                let hk = format!("wc:{i}");
                if active {
                    canvas.fill_rounded_rect(rr, 9.0, pal.tile_active_bg);
                    canvas.stroke_rounded_rect(rr.inset(0.5, 0.5), 8.5, pal.tile_active_border, 1.0);
                } else {
                    paint_flyout_card(canvas, rr, pal, Some(9.0));
                    if ui.is_hovered(&hk) {
                        canvas.fill_rounded_rect(rr, 9.0, pal.item_hover);
                    }
                }
                canvas.draw_text(
                    RectF::new(rr.x + 10.0, rr.y, 34.0, rr.h),
                    code,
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
                canvas.draw_text(
                    RectF::new(rr.x + 46.0, rr.y, rr.w - 110.0, rr.h),
                    name,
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
                canvas.draw_text(
                    RectF::new(rr.right() - 62.0, rr.y, 52.0, rr.h),
                    &times[i],
                    TextStyle {
                        family: FontFamilyKind::Mono,
                        size: 11.5,
                        weight: 600,
                        color: pal.text,
                        align: TextAlign::Right,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                hits.push_hover(rr, FlyoutAction::PopoverAction { module_id: id, action: format!("pair:{i}") }, hk);
                y += 38.0;
            }
            y
        }
        ModulePopoverData::PrayerTimes {
            location,
            entries,
            next_idx,
            input_city,
            error,
        } => {
            if !location.trim().is_empty() {
                canvas.draw_text_ellipsis(
                    RectF::new(body.x, y, body.w, 16.0),
                    location,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 600,
                        color: pal.text_muted,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 18.0;
            }
            for (i, p) in entries.iter().enumerate() {
                let rr = RectF::new(body.x, y, body.w, 32.0);
                let is_next = i == *next_idx;
                if is_next {
                    canvas.fill_rounded_rect(rr, 8.0, RgbaColor::new(245, 158, 11, 0.22));
                    canvas.stroke_rounded_rect(rr.inset(0.5, 0.5), 7.5, RgbaColor::new(245, 158, 11, 0.45), 1.0);
                } else {
                    paint_flyout_card(canvas, rr, pal, Some(8.0));
                }
                canvas.draw_text(
                    RectF::new(rr.x + 10.0, rr.y, rr.w - 76.0, rr.h),
                    if is_id { p.name_id } else { p.name_en },
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 11.5,
                        weight: if is_next { 700 } else { 500 },
                        color: if is_next { pal.warning_text } else { pal.text },
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                canvas.draw_text(
                    RectF::new(rr.right() - 64.0, rr.y, 54.0, rr.h),
                    &p.time,
                    TextStyle {
                        family: FontFamilyKind::Mono,
                        size: 11.5,
                        weight: 600,
                        color: if is_next { pal.warning_text } else { pal.text_2 },
                        align: TextAlign::Right,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 36.0;
            }
            canvas.fill_rect(RectF::new(body.x, y + 2.0, body.w, 1.0), pal.separator);
            y += 10.0;
            let inp = RectF::new(body.x, y, body.w - 34.0, 28.0);
            paint_input_box(canvas, inp, input_city, if is_id { "Kota..." } else { "City..." }, "pr:city", pal, ui, hits, false);
            let go = RectF::new(body.right() - 28.0, y, 28.0, 28.0);
            canvas.fill_rounded_rect(go, 8.0, RgbaColor::rgb(245, 158, 11));
            draw_refresh_icon(canvas, go.center_x(), go.center_y(), 12.0, RgbaColor::rgb(9, 9, 11));
            hits.push_hover(go, FlyoutAction::PopoverAction { module_id: id, action: "refresh_city".into() }, "pr:go");
            y += 34.0;
            if let Some(err) = error {
                canvas.draw_text_ellipsis(
                    RectF::new(body.x, y, body.w, 16.0),
                    err,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 500,
                        color: pal.status_red,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 18.0;
            }
            y
        }
        ModulePopoverData::WaterTracker { intake_ml, target_ml } => {
            let safe_target = (*target_ml).max(250);
            let rem = safe_target.saturating_sub(*intake_ml);
            canvas.draw_text(
                RectF::new(body.x, y, body.w - 34.0, 24.0),
                &format!("{intake_ml} / {safe_target} ml"),
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 17.0,
                    weight: 700,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let sub = if rem == 0 {
                if is_id { "Hidrasi harian terpenuhi!".into() } else { "Daily hydration met!".into() }
            } else if is_id {
                format!("Kurang {rem} ml lagi hari ini")
            } else {
                format!("{rem} ml remaining today")
            };
            canvas.draw_text_ellipsis(
                RectF::new(body.x, y + 24.0, body.w - 34.0, 16.0),
                &sub,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 500,
                    color: pal.link,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let rst = RectF::new(body.right() - 28.0, y + 4.0, 28.0, 28.0);
            paint_flyout_chip(canvas, rst, 7.0, pal, ui.is_hovered("wt:rst"));
            draw_refresh_icon(canvas, rst.center_x(), rst.center_y(), 12.0, pal.text_2);
            hits.push_hover(rst, FlyoutAction::PopoverAction { module_id: id, action: "reset".into() }, "wt:rst");
            y += 46.0;

            paint_progress_bar(
                canvas,
                RectF::new(body.x, y, body.w, 8.0),
                *intake_ml as f32 / safe_target as f32,
                RgbaColor::rgb(56, 189, 248),
                pal,
            );
            y += 18.0;

            let bw = (body.w - 12.0) / 3.0;
            for (i, ml) in [150u32, 250, 500].iter().enumerate() {
                let br = RectF::new(body.x + i as f32 * (bw + 6.0), y, bw, 30.0);
                paint_button(
                    canvas,
                    br,
                    &format!("+{ml}ml"),
                    RgbaColor::new(56, 189, 248, 0.18),
                    pal.link,
                    Some(RgbaColor::new(56, 189, 248, 0.35)),
                    8.0,
                    11.0,
                );
                hits.push_hover(br, FlyoutAction::PopoverAction { module_id: id, action: format!("add:{ml}") }, format!("wt:{ml}"));
            }
            y + 36.0
        }
        ModulePopoverData::EyeRest {
            in_break,
            running,
            remaining_sec,
            completed_today,
        } => {
            let mm = remaining_sec / 60;
            let ss = remaining_sec % 60;
            canvas.draw_text(
                RectF::new(body.x, y, body.w, 36.0),
                &format!("{mm:02}:{ss:02}"),
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 26.0,
                    weight: 700,
                    color: if *in_break { pal.status_green } else { pal.text },
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y += 38.0;
            let tip = if *in_break {
                if is_id { "Lihat objek berjarak 6m selama 20 detik." } else { "Look 20ft away for 20 seconds." }
            } else if is_id {
                "Aturan 20-20-20 menjaga mata tetap segar."
            } else {
                "The 20-20-20 rule keeps your eyes refreshed."
            };
            canvas.draw_text_ellipsis(
                RectF::new(body.x, y, body.w, 22.0),
                tip,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 400,
                    color: pal.text_muted,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y += 28.0;

            let rst_w = 32.0;
            let rest20_w = 82.0;
            let pp_w = (body.w - rst_w - rest20_w - 12.0).max(60.0);
            let pp_r = RectF::new(body.x, y, pp_w, 32.0);
            let pp_col = if *in_break { RgbaColor::rgb(5, 150, 105) } else { RgbaColor::rgb(2, 132, 199) };
            paint_button(
                canvas,
                pp_r,
                if *running {
                    if is_id { "Jeda" } else { "Pause" }
                } else if is_id {
                    "Lanjut"
                } else {
                    "Resume"
                },
                pp_col,
                RgbaColor::WHITE,
                None,
                8.0,
                11.0,
            );
            hits.push_hover(pp_r, FlyoutAction::PopoverAction { module_id: id, action: "toggle".into() }, "eye:pp");

            let r20 = RectF::new(pp_r.right() + 6.0, y, rest20_w, 32.0);
            paint_button(canvas, r20, if is_id { "Istirahat 20d" } else { "Rest 20s" }, pal.chip_bg, pal.text, None, 8.0, 10.5);
            hits.push_hover(r20, FlyoutAction::PopoverAction { module_id: id, action: "rest20".into() }, "eye:20");

            let rst = RectF::new(body.right() - rst_w, y, rst_w, 32.0);
            paint_flyout_chip(canvas, rst, 8.0, pal, ui.is_hovered("eye:rst"));
            draw_refresh_icon(canvas, rst.center_x(), rst.center_y(), 12.0, pal.text_2);
            hits.push_hover(rst, FlyoutAction::PopoverAction { module_id: id, action: "reset".into() }, "eye:rst");
            y += 42.0;

            canvas.fill_rect(RectF::new(body.x, y, body.w, 1.0), pal.separator);
            let done_txt = if is_id {
                format!("Istirahat selesai hari ini: {completed_today}x")
            } else {
                format!("Breaks completed today: {completed_today}x")
            };
            canvas.draw_text(
                RectF::new(body.x, y + 6.0, body.w, 18.0),
                &done_txt,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 500,
                    color: pal.text_muted,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y + 28.0
        }
        ModulePopoverData::DailyQuote { quote_idx } => {
            let quotes = if is_id { &DAILY_QUOTES_ID } else { &DAILY_QUOTES_EN };
            let q = quotes[quote_idx % quotes.len()];
            let card = RectF::new(body.x, y, body.w, 72.0);
            paint_flyout_card(canvas, card, pal, Some(10.0));
            canvas.draw_text(
                card.inset(10.0, 10.0),
                &format!("\"{q}\""),
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.5,
                    weight: 500,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    ..Default::default()
                },
            );
            y += 80.0;

            let next_r = RectF::new(body.x, y, body.w - 78.0, 30.0);
            paint_button(
                canvas,
                next_r,
                if is_id { "Kutipan Lain" } else { "Another Quote" },
                RgbaColor::new(236, 72, 153, 0.20),
                pal.text,
                None,
                8.0,
                11.0,
            );
            hits.push_hover(next_r, FlyoutAction::PopoverAction { module_id: id, action: "next".into() }, "qt:next");

            let cp_r = RectF::new(next_r.right() + 6.0, y, 72.0, 30.0);
            let copied = ui.copied_key.as_deref() == Some(q);
            paint_flyout_chip(canvas, cp_r, 8.0, pal, ui.is_hovered("qt:copy"));
            if copied {
                draw_check_icon(canvas, cp_r.x + 13.0, cp_r.center_y(), 11.0, pal.status_green);
            } else {
                draw_copy_icon(canvas, cp_r.x + 13.0, cp_r.center_y(), 11.0, pal.text_2);
            }
            canvas.draw_text(
                RectF::new(cp_r.x + 22.0, cp_r.y, cp_r.w - 26.0, cp_r.h),
                if copied {
                    if is_id { "Disalin" } else { "Copied" }
                } else if is_id {
                    "Salin"
                } else {
                    "Copy"
                },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 600,
                    color: if copied { pal.status_green } else { pal.text },
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(cp_r, FlyoutAction::CopyText(q.to_string()), "qt:copy");
            y + 36.0
        }
        ModulePopoverData::AirQuality {
            city,
            aqi,
            pm25,
            pm10,
            input_city,
            error,
        } => {
            let card = RectF::new(body.x, y, body.w, 56.0);
            paint_flyout_card(canvas, card, pal, Some(10.0));
            let (st_lbl, st_col) = if *aqi <= 50 {
                (if is_id { "Baik" } else { "Good" }, pal.status_green)
            } else if *aqi <= 100 {
                (if is_id { "Sedang" } else { "Moderate" }, pal.warning_text)
            } else {
                (if is_id { "Tidak Sehat" } else { "Unhealthy" }, pal.status_red)
            };
            canvas.draw_text(
                RectF::new(card.x + 10.0, card.y + 6.0, 120.0, 24.0),
                &format!("AQI {aqi}"),
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 17.0,
                    weight: 700,
                    color: st_col,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text_ellipsis(
                RectF::new(card.right() - 118.0, card.y + 6.0, 108.0, 24.0),
                &format!("{city} · {st_lbl}"),
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 600,
                    color: st_col,
                    align: TextAlign::Right,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(card.x + 10.0, card.y + 32.0, card.w - 20.0, 16.0),
                &format!("PM2.5 {pm25:.1} µg/m³ · PM10 {pm10:.1} µg/m³"),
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
            y += 64.0;

            let presets = ["Bandung", "Jakarta", "Yogyakarta"];
            let pw = (body.w - 12.0) / 3.0;
            for (i, c_name) in presets.iter().enumerate() {
                let pr = RectF::new(body.x + i as f32 * (pw + 6.0), y, pw, 26.0);
                let active = city.eq_ignore_ascii_case(c_name);
                paint_button(
                    canvas,
                    pr,
                    c_name,
                    if active { RgbaColor::new(16, 185, 129, 0.22) } else { pal.chip_bg },
                    if active { pal.status_green } else { pal.text_2 },
                    None,
                    7.0,
                    10.0,
                );
                hits.push_hover(pr, FlyoutAction::PopoverAction { module_id: id, action: format!("city:{c_name}") }, format!("aqi:p:{i}"));
            }
            y += 34.0;

            let inp = RectF::new(body.x, y, body.w - 34.0, 28.0);
            paint_input_box(
                canvas,
                inp,
                input_city,
                if is_id { "Cari kota lain..." } else { "Search another city..." },
                "aqi:city",
                pal,
                ui,
                hits,
                false,
            );
            let go = RectF::new(body.right() - 28.0, y, 28.0, 28.0);
            canvas.fill_rounded_rect(go, 8.0, pal.accent);
            draw_refresh_icon(canvas, go.center_x(), go.center_y(), 12.0, pal.accent_text);
            hits.push_hover(go, FlyoutAction::PopoverAction { module_id: id, action: "search_city".into() }, "aqi:go");
            y += 34.0;
            if let Some(err) = error {
                canvas.draw_text_ellipsis(
                    RectF::new(body.x, y, body.w, 16.0),
                    err,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 500,
                        color: pal.status_red,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 20.0;
            }
            y
        }
        ModulePopoverData::MoodCheckin { selected_mood } => {
            canvas.draw_text(
                RectF::new(body.x, y, body.w, 20.0),
                if is_id { "Bagaimana perasaanmu hari ini?" } else { "How are you feeling today?" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 500,
                    color: pal.text_2,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y += 28.0;

            let moods: [(u8, &str, &str, RgbaColor); 5] = [
                (0, "Heavy", "Berat", RgbaColor::rgb(239, 68, 68)),
                (1, "Low", "Kurang", RgbaColor::rgb(249, 115, 22)),
                (2, "Okay", "Biasa", RgbaColor::rgb(234, 179, 8)),
                (3, "Good", "Baik", RgbaColor::rgb(34, 197, 94)),
                (4, "Great", "Hebat", RgbaColor::rgb(56, 130, 246)),
            ];
            let gap = 5.0;
            let mw = (body.w - gap * 4.0) / 5.0;
            for (idx, en, id_lbl, col) in moods {
                let mr = RectF::new(body.x + idx as f32 * (mw + gap), y, mw, 54.0);
                let active = *selected_mood == Some(idx);
                if active {
                    canvas.fill_rounded_rect(mr, 10.0, col.with_alpha(0.24));
                    canvas.stroke_rounded_rect(mr.inset(0.5, 0.5), 9.5, col, 1.2);
                } else {
                    paint_flyout_card(canvas, mr, pal, Some(10.0));
                }
                canvas.fill_circle(PointF::new(mr.center_x(), mr.y + 18.0), 7.0, col);
                canvas.draw_text(
                    RectF::new(mr.x + 2.0, mr.y + 32.0, mr.w - 4.0, 16.0),
                    if is_id { id_lbl } else { en },
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 9.5,
                        weight: if active { 700 } else { 500 },
                        color: if active { pal.text } else { pal.text_2 },
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                hits.push_hover(
                    mr,
                    FlyoutAction::PopoverAction { module_id: id, action: format!("mood:{idx}") },
                    format!("mood:{idx}"),
                );
            }
            y + 62.0
        }
        _ => y,
    }
}
