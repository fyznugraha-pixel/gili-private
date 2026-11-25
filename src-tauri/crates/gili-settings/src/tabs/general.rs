use crate::controls::{
    measure_segmented_width, paint_card, paint_ios_switch, paint_section_label,
    paint_segmented_control, paint_setting_row, row_height_for_text, text_style, SettingsPalette,
};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{
    AutoCompactMode, GreetingNameMode, HitAction, Language, SettingsHitMap, SettingsWindowState,
};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{RectF, TextAlign};

pub fn paint_general_tab(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let gen = &state.general;
    let start_y = y;
    let mut cy = y;

    // 1. Language, Startup & Greeting
    cy += paint_section_label(
        canvas,
        x,
        cy,
        w,
        if is_id { "Bahasa, Startup & Sapaan" } else { "Language, Startup & Greeting" },
        pal,
    );

    let lang_opts = ["English", "Indonesia"];
    let lang_w = measure_segmented_width(canvas, &lang_opts);
    let inner_w = w - 24.0;

    let r1_h = row_height_for_text(
        canvas,
        inner_w,
        Some(if is_id { "Bahasa antarmuka" } else { "Interface language" }),
        lang_w,
    );
    let r2_h = row_height_for_text(
        canvas,
        inner_w,
        Some(if is_id { "Gili jalan otomatis saat kamu masuk" } else { "Gili launches automatically when you log in" }),
        48.0,
    );
    let r3_h = row_height_for_text(
        canvas,
        inner_w,
        Some(if is_id { "Sapaan singkat saat Gili pertama tampil" } else { "Brief greeting when Gili first opens" }),
        48.0,
    );
    let greeting_sub_h = if gen.show_greeting {
        if gen.greeting_name_mode == GreetingNameMode::Custom {
            100.0
        } else {
            54.0
        }
    } else {
        0.0
    };

    let card1_h = 24.0 + r1_h + 4.0 + r2_h + 4.0 + r3_h + greeting_sub_h;
    paint_card(canvas, RectF::new(x, cy, w, card1_h), pal);

    let ix = x + 12.0;
    let mut iy = cy + 12.0;

    iy += paint_setting_row(
        canvas,
        ix,
        iy,
        inner_w,
        UiIcon::Globe,
        if pal.is_light { RgbaColor::new(52, 199, 89, 0.12) } else { RgbaColor::rgb(19, 44, 30) },
        if pal.is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(52, 199, 89) },
        if is_id { "Bahasa" } else { "Language" },
        Some(if is_id { "Bahasa antarmuka" } else { "Interface language" }),
        lang_w,
        pal,
        |c, rx, mcy| {
            let idx = if state.language == Language::Id { 1 } else { 0 };
            paint_segmented_control(
                c,
                rx,
                mcy,
                &lang_opts,
                idx,
                Some(&["lang:en", "lang:id"]),
                hits,
            );
        },
    ) + 4.0;

    iy += paint_setting_row(
        canvas,
        ix,
        iy,
        inner_w,
        UiIcon::Zap,
        if pal.is_light { RgbaColor::new(255, 159, 10, 0.15) } else { RgbaColor::rgb(44, 36, 16) },
        RgbaColor::rgb(255, 159, 10),
        if is_id { "Mulai bersama Windows" } else { "Start with Windows" },
        Some(if is_id { "Gili jalan otomatis saat kamu masuk" } else { "Gili launches automatically when you log in" }),
        48.0,
        pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 48.0, mcy - 14.0, 48.0, 28.0);
            paint_ios_switch(c, sw, gen.is_autostart, true, false);
            hits.push(sw, HitAction::ContentAction("toggle_autostart"), true);
        },
    ) + 4.0;

    iy += paint_setting_row(
        canvas,
        ix,
        iy,
        inner_w,
        UiIcon::Smile,
        if pal.is_light { RgbaColor::new(175, 82, 222, 0.12) } else { RgbaColor::rgb(38, 24, 46) },
        RgbaColor::rgb(175, 82, 222),
        if is_id { "Sapaan saat menyala" } else { "Startup Greeting" },
        Some(if is_id { "Sapaan singkat saat Gili pertama tampil" } else { "Brief greeting when Gili first opens" }),
        48.0,
        pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 48.0, mcy - 14.0, 48.0, 28.0);
            paint_ios_switch(c, sw, gen.show_greeting, true, false);
            hits.push(sw, HitAction::ContentAction("toggle_greeting"), true);
        },
    );

    if gen.show_greeting {
        let sub_box = RectF::new(ix + 6.0, iy + 4.0, inner_w - 12.0, greeting_sub_h - 8.0);
        let sub_bg = if pal.is_light { RgbaColor::rgb(250, 250, 250) } else { RgbaColor::new(255, 255, 255, 0.04) };
        let sub_border = if pal.is_light { RgbaColor::new(0, 0, 0, 0.07) } else { RgbaColor::new(255, 255, 255, 0.08) };
        canvas.fill_rounded_rect(sub_box, 14.0, sub_bg);
        canvas.stroke_rounded_rect(sub_box, 14.0, sub_border, 1.0);

        let top_row = RectF::new(sub_box.x + 12.0, sub_box.y + 12.0, sub_box.w - 24.0, 32.0);
        draw_ui_icon(
            canvas,
            UiIcon::User,
            RectF::new(top_row.x, top_row.center_y() - 7.5, 15.0, 15.0),
            RgbaColor::rgb(175, 82, 222),
            2.0,
        );
        let name_opts = if is_id { ["Otomatis", "Kustom"] } else { ["Auto", "Custom"] };
        let nw = measure_segmented_width(canvas, &name_opts);
        let tx = top_row.x + 23.0;
        let tw = (top_row.w - 23.0 - nw - 12.0).max(60.0);
        canvas.draw_text_ellipsis(
            RectF::new(tx, top_row.y, tw, 15.0),
            if is_id { "Nama Sapaan" } else { "Greeting Name" },
            text_style(12.0, 600, pal.text_primary),
        );
        canvas.draw_text_ellipsis(
            RectF::new(tx, top_row.y + 17.0, tw, 14.0),
            if is_id { "Nama akun sistem atau nama kustom" } else { "System username or custom display name" },
            text_style(10.5, 400, pal.text_secondary),
        );
        let mode_idx = if gen.greeting_name_mode == GreetingNameMode::Custom { 1 } else { 0 };
        paint_segmented_control(
            canvas,
            top_row.right(),
            top_row.center_y(),
            &name_opts,
            mode_idx,
            Some(&["greeting:auto", "greeting:custom"]),
            hits,
        );

        if gen.greeting_name_mode == GreetingNameMode::Custom {
            let input_r = RectF::new(
                sub_box.x + 12.0,
                top_row.bottom() + 10.0,
                sub_box.w - 24.0,
                32.0,
            );
            let input_bg = if pal.is_light {
                RgbaColor::WHITE
            } else {
                RgbaColor::new(0, 0, 0, 0.28)
            };
            let input_bd = if state.greeting_input_focused {
                RgbaColor::rgb(56, 130, 246)
            } else {
                pal.border
            };
            canvas.fill_rounded_rect(input_r, 9.0, input_bg);
            canvas.stroke_rounded_rect(
                input_r,
                9.0,
                input_bd,
                if state.greeting_input_focused { 1.5 } else { 1.0 },
            );
            let display_text = if gen.custom_greeting_name.is_empty() {
                if state.greeting_input_focused {
                    "|".to_string()
                } else if is_id {
                    "Ketik nama sapaan kustom...".to_string()
                } else {
                    "Type custom greeting name...".to_string()
                }
            } else if state.greeting_input_focused {
                format!("{}|", gen.custom_greeting_name)
            } else {
                gen.custom_greeting_name.clone()
            };
            let text_col = if gen.custom_greeting_name.is_empty() && !state.greeting_input_focused {
                pal.text_muted
            } else {
                pal.text_primary
            };
            canvas.draw_text_ellipsis(
                input_r.inset(10.0, 0.0),
                &display_text,
                text_style(12.0, 500, text_col),
            );
            hits.push(input_r, HitAction::FocusGreetingInput, true);
        }
    }

    cy += card1_h + 20.0; // gap-5

    // 2. Behavior & Location
    cy += paint_section_label(
        canvas,
        x,
        cy,
        w,
        if is_id { "Perilaku & Lokasi" } else { "Behavior & Location" },
        pal,
    );

    let ac_sub = if gen.auto_compact {
        match gen.auto_compact_mode {
            AutoCompactMode::Maximized => {
                if is_id { "Mengecil saat aplikasi apapun berukuran maksimal" } else { "Shrink when any app is maximized" }
            }
            AutoCompactMode::Browser => {
                if is_id { "Mengecil saat peramban sedang aktif" } else { "Shrink when browser is active" }
            }
        }
    } else if is_id {
        "Mengecil otomatis sesuai kondisi aplikasi"
    } else {
        "Shrink when app condition is met"
    };

    let delay_opts = if is_id {
        ["Instan", "1 dtk", "3 dtk", "Manual"]
    } else {
        ["Instant", "1s", "3s", "Manual"]
    };
    let delay_w = measure_segmented_width(canvas, &delay_opts);

    let br1_h = row_height_for_text(canvas, inner_w, Some(ac_sub), 48.0);
    let ac_target_h = if gen.auto_compact { 48.0 } else { 0.0 };
    let br2_h = row_height_for_text(
        canvas,
        inner_w,
        Some(if is_id { "Tutup otomatis saat kursor keluar" } else { "Auto-close when cursor leaves" }),
        delay_w,
    );
    let br3_h = 54.0;
    let card2_h = 24.0 + br1_h + 4.0 + ac_target_h + br2_h + 4.0 + br3_h;
    paint_card(canvas, RectF::new(x, cy, w, card2_h), pal);

    iy = cy + 12.0;
    iy += paint_setting_row(
        canvas,
        ix,
        iy,
        inner_w,
        UiIcon::AppWindow,
        if pal.is_light { RgbaColor::new(10, 132, 255, 0.12) } else { RgbaColor::rgb(20, 35, 51) },
        RgbaColor::rgb(10, 132, 255),
        if is_id { "Mode ringkas otomatis" } else { "Auto-compact mode" },
        Some(ac_sub),
        48.0,
        pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 48.0, mcy - 14.0, 48.0, 28.0);
            paint_ios_switch(c, sw, gen.auto_compact, true, false);
            hits.push(sw, HitAction::ContentAction("toggle_auto_compact"), true);
        },
    ) + 4.0;

    if gen.auto_compact {
        let trg = RectF::new(ix + 6.0, iy, inner_w - 12.0, 42.0);
        let tbg = if pal.is_light { RgbaColor::rgb(250, 250, 250) } else { RgbaColor::new(255, 255, 255, 0.03) };
        let tbd = if pal.is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::new(255, 255, 255, 0.06) };
        canvas.fill_rounded_rect(trg, 12.0, tbg);
        canvas.stroke_rounded_rect(trg, 12.0, tbd, 1.0);
        canvas.draw_text(
            RectF::new(trg.x + 12.0, trg.y, 120.0, trg.h),
            if is_id { "Pemicu" } else { "Trigger" },
            text_style(12.0, 500, if pal.is_light { RgbaColor::rgb(64, 64, 64) } else { RgbaColor::rgb(212, 212, 216) }),
        );
        let trg_opts = if is_id { ["Browser", "Semua App Max"] } else { ["Browser", "All Max Apps"] };
        let idx = if gen.auto_compact_mode == AutoCompactMode::Maximized { 1 } else { 0 };
        paint_segmented_control(
            canvas,
            trg.right() - 12.0,
            trg.center_y(),
            &trg_opts,
            idx,
            Some(&["autocompact:browser", "autocompact:maximized"]),
            hits,
        );
        iy += 48.0;
    }

    iy += paint_setting_row(
        canvas,
        ix,
        iy,
        inner_w,
        UiIcon::Timer,
        if pal.is_light { RgbaColor::new(124, 124, 255, 0.12) } else { RgbaColor::rgb(30, 28, 51) },
        RgbaColor::rgb(124, 124, 255),
        if is_id { "Delay Tutup Panel" } else { "Panel Close Delay" },
        Some(if is_id { "Tutup otomatis saat kursor keluar" } else { "Auto-close when cursor leaves" }),
        delay_w,
        pal,
        |c, rx, mcy| {
            let idx = match gen.close_delay_sec {
                0 => 0,
                1 => 1,
                3 => 2,
                _ => 3,
            };
            paint_segmented_control(
                c,
                rx,
                mcy,
                &delay_opts,
                idx,
                Some(&["delay:0", "delay:1", "delay:3", "delay:-1"]),
                hits,
            );
        },
    ) + 4.0;

    let city_sub = gen.weather_custom_city.as_deref().unwrap_or(if is_id {
        "Otomatis (GPS/IP)"
    } else {
        "Auto (GPS/IP)"
    });
    paint_setting_row(
        canvas,
        ix,
        iy,
        inner_w,
        UiIcon::MapPin,
        if pal.is_light { RgbaColor::new(50, 173, 230, 0.15) } else { RgbaColor::rgb(19, 38, 45) },
        if pal.is_light { RgbaColor::rgb(2, 132, 199) } else { RgbaColor::rgb(50, 173, 230) },
        if is_id { "Lokasi Cuaca" } else { "Weather Location" },
        Some(city_sub),
        80.0,
        pal,
        |c, rx, mcy| {
            let is_custom = gen.weather_custom_city.is_some();
            let badge_lbl = if is_custom {
                if is_id { "Manual" } else { "Custom" }
            } else {
                "Auto"
            };
            let badge = RectF::new(rx - 62.0, mcy - 9.5, 42.0, 19.0);
            let (bg, fg, bd) = if is_custom {
                (RgbaColor::new(14, 165, 233, 0.20), RgbaColor::rgb(56, 189, 248), RgbaColor::new(14, 165, 233, 0.30))
            } else {
                (RgbaColor::new(16, 185, 129, 0.20), RgbaColor::rgb(52, 211, 153), RgbaColor::new(16, 185, 129, 0.30))
            };
            c.fill_rounded_rect(badge, 9.5, bg);
            c.stroke_rounded_rect(badge, 9.5, bd, 1.0);
            let mut st = text_style(10.0, 600, fg);
            st.align = TextAlign::Center;
            c.draw_text(badge, badge_lbl, st);
            draw_ui_icon(
                c,
                UiIcon::ChevronRight,
                RectF::new(rx - 14.0, mcy - 7.0, 14.0, 14.0),
                if pal.is_light { RgbaColor::rgb(163, 163, 163) } else { RgbaColor::new(255, 255, 255, 0.40) },
                2.0,
            );
            hits.push(RectF::new(ix, iy, inner_w, 52.0), HitAction::ContentAction("weather_location"), true);
        },
    );

    cy += card2_h;
    cy - start_y
}
