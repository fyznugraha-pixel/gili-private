use crate::controls::{
    measure_segmented_width, paint_card, paint_ios_switch, paint_pill_button, paint_section_label,
    paint_segmented_control, paint_setting_row, row_height_for_text, text_style, SettingsPalette,
};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{HitAction, Language, SettingsHitMap, SettingsWindowState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::RectF;

fn sound_label(id: &str) -> &str {
    match id {
        "glass" => "Glass (Default)",
        "crystal" => "Crystal",
        "ping" => "Ping",
        "chime" => "Chime",
        "pop" => "Pop",
        "mute" => "Mute",
        _ => "Glass (Default)",
    }
}

pub fn paint_notifications_tab(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let n = &state.notifications;
    let start_y = y;
    let mut cy = y;
    let inner_w = w - 24.0;

    // 1. Notification Banner & Sound
    cy += paint_section_label(
        canvas,
        x,
        cy,
        w,
        if is_id { "Notifikasi & Suara" } else { "Notification Banner & Sound" },
        pal,
    );

    let dur_opts = if is_id { ["3 dtk", "5 dtk", "7 dtk"] } else { ["3s", "5s", "7s"] };
    let dur_w = measure_segmented_width(canvas, &dur_opts);
    let test_lbl = if is_id { "Uji pop-up" } else { "Test Pop-up" };
    let test_w = canvas.measure_text(test_lbl, text_style(12.0, 500, RgbaColor::WHITE), 180.0).width.ceil() + 28.0;

    let r1_h = row_height_for_text(canvas, inner_w, Some(if is_id { "Lama pop-up bertahan di layar" } else { "How long pop-up stays on screen" }), dur_w);
    let r2_h = row_height_for_text(canvas, inner_w, Some(if is_id { "Suara saat ada notifikasi masuk" } else { "Tone played when notifications arrive" }), 100.0);
    let r3_sub = if is_id {
        "Sembunyikan banner pop-up Windows di semua aplikasi. Tetap muncul di Gili, bukan di-mute"
    } else {
        "Hides Windows pop-up banners for all apps. They still appear in Gili, not muted"
    };
    let r3_h = row_height_for_text(canvas, inner_w, Some(r3_sub), 48.0);
    let r4_h = row_height_for_text(canvas, inner_w, Some(if is_id { "Tutup notch lalu tampilkan pop-up uji" } else { "Close notch and show test pop-up" }), test_w);

    let card1_h = 24.0 + r1_h + 2.0 + r2_h + 2.0 + r3_h + 2.0 + r4_h;
    paint_card(canvas, RectF::new(x, cy, w, card1_h), pal);

    let ix = x + 12.0;
    let mut iy = cy + 12.0;

    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Clock,
        if pal.is_light { RgbaColor::new(255, 55, 95, 0.12) } else { RgbaColor::rgb(46, 22, 28) },
        RgbaColor::rgb(255, 55, 95),
        if is_id { "Durasi notifikasi" } else { "Notification duration" },
        Some(if is_id { "Lama pop-up bertahan di layar" } else { "How long pop-up stays on screen" }),
        dur_w,
        pal,
        |c, rx, mcy| {
            let idx = match n.duration_sec { 3 => 0, 7 => 2, _ => 1 };
            paint_segmented_control(c, rx, mcy, &dur_opts, idx, Some(&["notif_dur:3", "notif_dur:5", "notif_dur:7"]), hits);
        },
    ) + 2.0;

    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Volume2,
        if pal.is_light { RgbaColor::new(175, 82, 222, 0.12) } else { RgbaColor::rgb(38, 24, 46) },
        RgbaColor::rgb(175, 82, 222),
        if is_id { "Suara Notifikasi" } else { "Notification Sound" },
        Some(if is_id { "Suara saat ada notifikasi masuk" } else { "Tone played when notifications arrive" }),
        100.0,
        pal,
        |c, rx, mcy| {
            let lbl = sound_label(&n.sound_id);
            let tw = c.measure_text(lbl, text_style(11.5, 500, pal.text_primary), 130.0).width.ceil();
            let bw = tw + 46.0;
            let btn = RectF::new(rx - bw, mcy - 13.0, bw, 26.0);
            c.fill_rounded_rect(btn, 10.0, pal.control_bg);
            c.stroke_rounded_rect(btn, 10.0, pal.border, 1.0);
            draw_ui_icon(c, UiIcon::Volume2, RectF::new(btn.x + 10.0, btn.center_y() - 6.5, 13.0, 13.0), RgbaColor::rgb(175, 82, 222), 2.0);
            c.draw_text(RectF::new(btn.x + 29.0, btn.y, tw + 2.0, btn.h), lbl, text_style(11.5, 500, pal.text_primary));
            draw_ui_icon(c, UiIcon::ChevronDown, RectF::new(btn.right() - 20.0, btn.center_y() - 6.0, 12.0, 12.0), pal.text_secondary, 2.0);
            hits.push(btn, HitAction::ContentAction("notif_sound"), true);
        },
    ) + 2.0;

    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::BellOff,
        if pal.is_light { RgbaColor::new(255, 69, 58, 0.12) } else { RgbaColor::rgb(46, 22, 22) },
        RgbaColor::rgb(255, 69, 58),
        if is_id { "Pindahkan notifikasi Windows ke Gili" } else { "Move Windows notifications to Gili" },
        Some(r3_sub),
        48.0,
        pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 48.0, mcy - 14.0, 48.0, 28.0);
            paint_ios_switch(c, sw, n.hide_windows_banners, true, false);
            hits.push(sw, HitAction::ContentAction("toggle_hide_banners"), true);
        },
    ) + 2.0;

    paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Send,
        if pal.is_light { RgbaColor::new(191, 90, 242, 0.12) } else { RgbaColor::rgb(36, 28, 48) },
        RgbaColor::rgb(191, 90, 242),
        if is_id { "Uji notifikasi idle" } else { "Test Idle Notification" },
        Some(if is_id { "Tutup notch lalu tampilkan pop-up uji" } else { "Close notch and show test pop-up" }),
        test_w,
        pal,
        |c, rx, mcy| {
            let btn = paint_pill_button(c, rx, mcy, test_lbl, pal.control_bg, pal.text_primary, None);
            hits.push(btn, HitAction::ContentAction("test_notif"), true);
        },
    );

    cy += card1_h + 20.0;

    // 2. Smart Modules & Monitors
    cy += paint_section_label(
        canvas,
        x,
        cy,
        w,
        if is_id { "Modul & Sensor Pintar" } else { "Smart Modules & Monitors" },
        pal,
    );

    let m_rows: [(UiIcon, RgbaColor, RgbaColor, &str, &str, bool, bool, &'static str); 5] = [
        (
            UiIcon::Volume2,
            if pal.is_light { RgbaColor::new(10, 132, 255, 0.12) } else { RgbaColor::rgb(20, 35, 51) },
            RgbaColor::rgb(10, 132, 255),
            if is_id { "Monitor volume" } else { "Volume Monitor" },
            if is_id { "Tampilkan indikator saat volume berubah" } else { "Show indicator when volume changes" },
            n.volume_monitor, false, "toggle_vol_mon",
        ),
        (
            UiIcon::ClipboardList,
            if pal.is_light { RgbaColor::new(52, 199, 89, 0.12) } else { RgbaColor::rgb(19, 44, 30) },
            if pal.is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(52, 199, 89) },
            if is_id { "Monitor clipboard" } else { "Clipboard Monitor" },
            if is_id { "Riwayat salinan terakhir di notch" } else { "Recent copy history in notch" },
            n.clipboard_monitor, false, "toggle_clip_mon",
        ),
        (
            UiIcon::ScanText,
            if pal.is_light { RgbaColor::new(48, 209, 88, 0.12) } else { RgbaColor::rgb(26, 43, 31) },
            if pal.is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(48, 209, 88) },
            if is_id { "Teks Screenshot (OCR)" } else { "Screenshot Text (OCR)" },
            if is_id { "Baca teks dari screenshot secara otomatis" } else { "Extract text from screenshots automatically" },
            n.ocr_enabled && n.clipboard_monitor, !n.clipboard_monitor, "toggle_ocr",
        ),
        (
            UiIcon::Volume2,
            if pal.is_light { RgbaColor::new(191, 90, 242, 0.12) } else { RgbaColor::rgb(36, 28, 48) },
            RgbaColor::rgb(191, 90, 242),
            if is_id { "Efek suara" } else { "Sound Effects" },
            if is_id { "Suara halus untuk volume, pengisian daya, dan peringatan" } else { "Subtle sounds for volume, charging, and alerts" },
            n.sound_effects, false, "toggle_sound_fx",
        ),
        (
            UiIcon::Timer,
            if pal.is_light { RgbaColor::new(255, 159, 10, 0.15) } else { RgbaColor::rgb(47, 32, 20) },
            RgbaColor::rgb(255, 159, 10),
            "Pomodoro",
            if is_id { "Timer fokus di notch idle" } else { "Focus timer in notch idle" },
            n.pomodoro_idle, false, "toggle_pomodoro_idle",
        ),
    ];

    let heights: Vec<f32> = m_rows
        .iter()
        .map(|(_, _, _, t, sub, _, _, _)| row_height_for_text(canvas, inner_w, Some(sub), 48.0).max(52.0 + if t.is_empty() { 0.0 } else { 0.0 }))
        .collect();
    let card2_h = 24.0 + heights.iter().sum::<f32>() + 2.0 * 4.0;
    paint_card(canvas, RectF::new(x, cy, w, card2_h), pal);

    iy = cy + 12.0;
    for (icon, bg, fg, title, sub, checked, disabled, act) in m_rows {
        let rh = paint_setting_row(
            canvas, ix, iy, inner_w, icon, bg, fg, title, Some(sub), 48.0, pal,
            |c, rx, mcy| {
                let sw = RectF::new(rx - 48.0, mcy - 14.0, 48.0, 28.0);
                paint_ios_switch(c, sw, checked, true, disabled);
                if !disabled {
                    hits.push(sw, HitAction::ContentAction(act), true);
                }
            },
        );
        iy += rh + 2.0;
    }

    cy += card2_h;
    cy - start_y
}
