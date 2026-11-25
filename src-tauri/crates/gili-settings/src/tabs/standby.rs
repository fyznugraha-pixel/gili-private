use crate::controls::{
    measure_segmented_width, paint_card, paint_ios_switch, paint_pill_button, paint_pro_banner,
    paint_section_label, paint_segmented_control, paint_setting_row, row_height_for_text,
    text_style, SettingsPalette,
};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{HitAction, Language, SettingsHitMap, SettingsWindowState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF, TextAlign, VAlign};

fn paint_hero_banner(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
    is_id: bool,
) -> f32 {
    let sb = &state.standby;
    let h = 76.0;
    paint_card(canvas, RectF::new(x, y, w, h), pal);

    let px = x + 16.0;
    let py = y + 16.0;
    let icon_r = RectF::new(px, y + (h - 40.0) * 0.5, 40.0, 40.0);
    let (ib_bg, ib_fg) = if !state.is_taskbar_pro_locked && sb.active_open {
        (RgbaColor::new(48, 209, 88, 0.20), RgbaColor::rgb(48, 209, 88))
    } else if state.is_taskbar_pro_locked {
        (RgbaColor::new(10, 132, 255, 0.15), RgbaColor::rgb(147, 197, 253))
    } else {
        (RgbaColor::rgb(44, 34, 16), RgbaColor::rgb(255, 159, 10))
    };
    canvas.fill_rounded_rect(icon_r, 12.0, ib_bg);
    draw_ui_icon(canvas, UiIcon::Clock, icon_r.inset(10.0, 10.0), ib_fg, 2.0);

    let tx = icon_r.right() + 12.0;
    let title = if !state.is_taskbar_pro_locked && sb.active_open {
        if is_id { "StandBy Sedang Aktif" } else { "StandBy Is Active" }
    } else if state.is_taskbar_pro_locked {
        "StandBy Pro"
    } else if is_id {
        "WebView2 On-Demand Siaga"
    } else {
        "On-Demand WebView2 Ready"
    };
    canvas.draw_text(RectF::new(tx, py - 2.0, 160.0, 18.0), title, text_style(14.0, 600, pal.text_primary));
    if state.is_taskbar_pro_locked {
        let tm = canvas.measure_text(title, text_style(14.0, 600, pal.text_primary), 180.0);
        let pill = RectF::new(tx + tm.width + 8.0, py - 1.0, 144.0, 17.0);
        canvas.fill_rounded_rect(pill, 8.5, RgbaColor::new(10, 132, 255, 0.15));
        let mut pst = text_style(10.0, 600, RgbaColor::rgb(147, 197, 253));
        pst.align = TextAlign::Center;
        canvas.draw_text(
            pill,
            if is_id { "StandBy Pro · Mode Preview" } else { "StandBy Pro · Preview Only" },
            pst,
        );
    }

    let desc = if is_id {
        "Jendela StandBy dibuat saat dibutuhkan dan langsung dihancurkan penuh saat Anda kembali bekerja."
    } else {
        "StandBy window spawns only when active and destroys cleanly with memory trim upon exit."
    };
    let mut dst = text_style(11.5, 400, pal.text_secondary);
    dst.no_wrap = false;
    dst.valign = VAlign::Top;
    canvas.draw_text(RectF::new(tx, py + 20.0, (w - 238.0).max(120.0), 32.0), desc, dst);

    let cta_w = 144.0;
    let cta_bg = if sb.active_open && !state.is_taskbar_pro_locked {
        RgbaColor::rgb(255, 69, 58)
    } else {
        RgbaColor::rgb(10, 132, 255)
    };
    let cta_r = RectF::new(x + w - 16.0 - cta_w, y + (h - 34.0) * 0.5, cta_w, 34.0);
    canvas.fill_rounded_rect(cta_r, 11.0, cta_bg);
    let cta_icon = if state.is_taskbar_pro_locked {
        UiIcon::Lock
    } else if sb.active_open {
        UiIcon::Square
    } else {
        UiIcon::Play
    };
    let cta_lbl = if state.is_taskbar_pro_locked {
        if is_id { "Buka dengan Pro" } else { "Unlock with Pro" }
    } else if sb.active_open {
        if is_id { "Tutup StandBy" } else { "Close StandBy" }
    } else if is_id {
        "Buka StandBy"
    } else {
        "Open StandBy"
    };
    draw_ui_icon(canvas, cta_icon, RectF::new(cta_r.x + 14.0, cta_r.center_y() - 6.5, 13.0, 13.0), RgbaColor::WHITE, 2.2);
    canvas.draw_text(RectF::new(cta_r.x + 33.0, cta_r.y, cta_w - 40.0, 34.0), cta_lbl, text_style(12.0, 600, RgbaColor::WHITE));
    let cta_act = if state.is_taskbar_pro_locked { "pro:buy" } else { "sb:toggle_window" };
    hits.push(cta_r, HitAction::ContentAction(cta_act), true);

    h + 18.0
}

pub fn paint_standby_tab(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let sb = &state.standby;
    let start_y = y;
    let mut cy = y;
    let inner_w = w - 24.0;
    let ix = x + 12.0;

    cy += paint_pro_banner(canvas, x, cy, w, "standby", state.is_taskbar_pro_locked, state.language, pal, hits);
    cy += paint_hero_banner(canvas, x, cy, w, state, pal, hits, is_id);

    // 1. Trigger & Target Display
    cy += paint_section_label(canvas, x, cy, w, if is_id { "Pemicu & Layar Target" } else { "Trigger & Target Display" }, pal);
    let act_opts = [if is_id { "Manual" } else { "Manual" }, "Auto Idle", if is_id { "Monitor Ke-2" } else { "2nd Display" }];
    let act_w = measure_segmented_width(canvas, &act_opts);
    let mode_sub = if sb.activation_mode == "auto_idle" && !state.is_taskbar_pro_locked {
        if is_id { "Otomatis muncul saat PC idle, hancur seketika saat mouse bergerak" } else { "Opens when PC is idle and destroys as soon as input resumes" }
    } else if is_id {
        "Hanya buka lewat pintasan (Ctrl+Alt+S) atau menu tray"
    } else {
        "Manual trigger only via hotkey (Ctrl+Alt+S) or tray menu"
    };
    let s1_r1 = row_height_for_text(canvas, inner_w, Some(mode_sub), act_w);
    let s1_r2 = row_height_for_text(
        canvas, inner_w,
        Some(if is_id { "Monitor yang menampilkan jendela StandBy layar penuh" } else { "Monitor where fullscreen StandBy opens" }),
        175.0,
    );
    let card1_h = 24.0 + s1_r1 + 4.0 + s1_r2;
    paint_card(canvas, RectF::new(x, cy, w, card1_h), pal);

    let mut iy = cy + 12.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Timer, RgbaColor::new(10, 132, 255, 0.14), RgbaColor::rgb(10, 132, 255),
        if is_id { "Mode Aktivasi" } else { "Activation Mode" },
        Some(mode_sub), act_w, pal,
        |c, rx, mcy| {
            let idx = if state.is_taskbar_pro_locked || sb.activation_mode == "off" { 0 } else if sb.activation_mode == "auto_idle" { 1 } else { 2 };
            paint_segmented_control(c, rx, mcy, &act_opts, idx, Some(&["sb:act:off", "sb:act:idle", "sb:act:sec"]), hits);
        },
    ) + 4.0;

    let _ = paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Monitor, RgbaColor::new(50, 173, 230, 0.15), RgbaColor::rgb(50, 173, 230),
        if is_id { "Monitor Target" } else { "Target Display" },
        Some(if is_id { "Monitor yang menampilkan jendela StandBy layar penuh" } else { "Monitor where fullscreen StandBy opens" }),
        175.0, pal,
        |c, rx, mcy| {
            let lbl = match sb.target_monitor_id.as_deref() {
                None => {
                    if is_id {
                        "Otomatis (Monitor Utama)".to_string()
                    } else {
                        "Auto (Primary Display)".to_string()
                    }
                }
                Some(id) => state
                    .appearance
                    .monitors
                    .iter()
                    .find(|m| m.id == id)
                    .map(|m| m.name.clone())
                    .unwrap_or_else(|| id.to_string()),
            };
            let b = paint_pill_button(c, rx, mcy, &lbl, pal.control_bg, pal.text_primary, Some(pal.border));
            hits.push(b, HitAction::ContentAction("sb:monitor"), true);
        },
    );
    cy += card1_h + 18.0;

    // 1b. Screensaver & Power Saving
    cy += paint_section_label(canvas, x, cy, w, if is_id { "Mode Screensaver & Hemat Daya" } else { "Screensaver & Power Saving" }, pal);
    let eco_sub = if is_id {
        "Jeda Desktop Widgets, Notch, & sensor latar belakang Gili saat StandBy aktif lama (modul di StandBy tetap berjalan)"
    } else {
        "Pause Desktop Widgets, Notch, and background Gili pollers while StandBy stays active (StandBy widgets keep running)"
    };
    let e_r1 = row_height_for_text(canvas, inner_w, Some(eco_sub), 48.0);
    let e_r2 = row_height_for_text(
        canvas, inner_w,
        Some(if is_id { "Durasi StandBy aktif sebelum modul latar belakang Gili dijeda" } else { "Duration StandBy stays open before pausing background Gili modules" }),
        130.0,
    );
    let e_r3 = row_height_for_text(
        canvas, inner_w,
        Some(if is_id { "Turunkan kecerahan tampilan StandBy secara halus" } else { "Gently dim the StandBy stage and turn off ambient glow" }),
        48.0,
    );
    let card_eco_h = 24.0 + e_r1 + if sb.screensaver_eco_enabled { 4.0 + e_r2 + 4.0 + e_r3 } else { 0.0 };
    paint_card(canvas, RectF::new(x, cy, w, card_eco_h), pal);

    iy = cy + 12.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Leaf, RgbaColor::new(48, 209, 88, 0.14), RgbaColor::rgb(48, 209, 88),
        if is_id { "Mode Screensaver Hemat Daya" } else { "Screensaver Eco Mode" },
        Some(eco_sub), 48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, sb.screensaver_eco_enabled, false, false);
            hits.push(sw, HitAction::ContentAction("sb:eco_toggle"), true);
        },
    ) + 4.0;
    if sb.screensaver_eco_enabled {
        iy += paint_setting_row(
            canvas, ix, iy, inner_w,
            UiIcon::Clock, RgbaColor::new(255, 159, 10, 0.15), RgbaColor::rgb(255, 159, 10),
            if is_id { "Aktif Setelah StandBy Berjalan" } else { "Activate After StandBy Runs" },
            Some(if is_id { "Durasi StandBy aktif sebelum modul latar belakang Gili dijeda" } else { "Duration StandBy stays open before pausing background Gili modules" }),
            130.0, pal,
            |c, rx, mcy| {
                let lbl = format!("{} {}", sb.screensaver_eco_minutes, if is_id { "menit" } else if sb.screensaver_eco_minutes == 1 { "minute" } else { "minutes" });
                let b = paint_pill_button(c, rx, mcy, &lbl, pal.control_bg, pal.text_primary, Some(pal.border));
                hits.push(b, HitAction::ContentAction("sb:eco_mins"), true);
            },
        ) + 4.0;
        let _ = paint_setting_row(
            canvas, ix, iy, inner_w,
            UiIcon::Sparkles, RgbaColor::new(94, 92, 230, 0.15), RgbaColor::rgb(94, 92, 230),
            if is_id { "Redupkan Layar Saat Screensaver" } else { "Dim Stage During Screensaver" },
            Some(if is_id { "Turunkan kecerahan tampilan StandBy secara halus" } else { "Gently dim the StandBy stage and turn off ambient glow" }),
            48.0, pal,
            |c, rx, mcy| {
                let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
                paint_ios_switch(c, sw, sb.screensaver_dim_enabled, true, false);
                hits.push(sw, HitAction::ContentAction("sb:eco_dim"), true);
            },
        );
    }
    cy += card_eco_h + 18.0;

    // 2. Screens & Live Widgets
    cy += paint_section_label(canvas, x, cy, w, if is_id { "Layar & Widget StandBy" } else { "Screens & Live Widgets" }, pal);
    let scr_opts = if is_id { ["Widget", "Jam", "Media", "Cuaca"] } else { ["Widgets", "Clock", "Media", "Weather"] };
    let scr_w = measure_segmented_width(canvas, &scr_opts);
    let s2_r1 = row_height_for_text(canvas, inner_w, Some(if is_id { "Anda tetap bisa berpindah antar 4 layar langsung dari dalam StandBy" } else { "You can also switch across all 4 screens inside StandBy anytime" }), scr_w);
    let s2_r2 = row_height_for_text(canvas, inner_w, Some(if is_id { "Ditampilkan pada mode Widget Ganda" } else { "Shown on Dual Widgets screen" }), 140.0);
    let s2_r3 = row_height_for_text(canvas, inner_w, Some(if is_id { "Data real-time dari modul Gili Anda" } else { "Live data from your Gili modules" }), 150.0);
    let card2_h = 24.0 + s2_r1 + 4.0 + s2_r2 + 4.0 + s2_r3;
    paint_card(canvas, RectF::new(x, cy, w, card2_h), pal);

    iy = cy + 12.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::LayoutDashboard, RgbaColor::new(10, 132, 255, 0.14), RgbaColor::rgb(10, 132, 255),
        if is_id { "Layar Bawaan" } else { "Default Screen" },
        Some(if is_id { "Anda tetap bisa berpindah antar 4 layar langsung dari dalam StandBy" } else { "You can also switch across all 4 screens inside StandBy anytime" }),
        scr_w, pal,
        |c, rx, mcy| {
            let idx = match sb.active_screen.as_str() { "clock" => 1, "media" => 2, "weather" => 3, _ => 0 };
            paint_segmented_control(c, rx, mcy, &scr_opts, idx, Some(&["sb:scr:widgets", "sb:scr:clock", "sb:scr:media", "sb:scr:weather"]), hits);
        },
    ) + 4.0;
    let left_lbl = match sb.left_widget.as_str() {
        "clock_digital" => if is_id { "Jam Digital" } else { "Digital Clock" },
        "pomodoro" => "Pomodoro",
        "todo" => if is_id { "Daftar Tugas" } else { "To-Do List" },
        _ => if is_id { "Jam Analog" } else { "Analog Clock" },
    };
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Clock, RgbaColor::new(255, 159, 10, 0.15), RgbaColor::rgb(255, 159, 10),
        if is_id { "Widget Sisi Kiri" } else { "Left Widget Slot" },
        Some(if is_id { "Ditampilkan pada mode Widget Ganda" } else { "Shown on Dual Widgets screen" }),
        140.0, pal,
        |c, rx, mcy| {
            let b = paint_pill_button(c, rx, mcy, left_lbl, pal.control_bg, pal.text_primary, Some(pal.border));
            hits.push(b, HitAction::ContentAction("sb:left_w"), true);
        },
    ) + 4.0;
    let right_lbl = match sb.right_widget.as_str() {
        "media" => "Media",
        "calendar" => if is_id { "Kalender" } else { "Calendar" },
        "hydration" => if is_id { "Hidrasi" } else { "Hydration" },
        "system" => if is_id { "Sistem" } else { "System" },
        _ => if is_id { "Cuaca & Jadwal Sholat" } else { "Weather & Prayer" },
    };
    let _ = paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::LayoutDashboard, RgbaColor::new(48, 209, 88, 0.14), RgbaColor::rgb(48, 209, 88),
        if is_id { "Widget Sisi Kanan" } else { "Right Widget Slot" },
        Some(if is_id { "Data real-time dari modul Gili Anda" } else { "Live data from your Gili modules" }),
        150.0, pal,
        |c, rx, mcy| {
            let b = paint_pill_button(c, rx, mcy, right_lbl, pal.control_bg, pal.text_primary, Some(pal.border));
            hits.push(b, HitAction::ContentAction("sb:right_w"), true);
        },
    );
    cy += card2_h + 18.0;

    // 3. Clock Face & Night Shift
    cy += paint_section_label(canvas, x, cy, w, if is_id { "Gaya Jam & Mode Malam" } else { "Clock Face & Night Shift" }, pal);
    let night_opts = [if is_id { "Mati" } else { "Off" }, "Auto", if is_id { "Selalu" } else { "Always" }];
    let night_w = measure_segmented_width(canvas, &night_opts);
    let s3_r1 = row_height_for_text(canvas, inner_w, Some(if is_id { "Untuk layar penuh Jam Meja" } else { "Used on fullscreen Clock screen" }), 130.0);
    let s3_r2 = row_height_for_text(canvas, inner_w, Some(if is_id { "Otomatis beralih ke merah saat Mode Malam aktif" } else { "Shifts to red automatically when Night Mode activates" }), 186.0);
    let s3_r3 = row_height_for_text(canvas, inner_w, Some(if is_id { "Nonaktifkan untuk format AM/PM" } else { "Disable for 12-hour AM/PM" }), 48.0);
    let s3_r4 = row_height_for_text(canvas, inner_w, Some(if is_id { "Tampilkan jarum atau digit detik waktu nyata" } else { "Display live sweeping hand or seconds" }), 48.0);
    let s3_r5 = row_height_for_text(canvas, inner_w, Some(if is_id { "Tampilan merah rendah silau agar nyaman di ruangan gelap (Auto: 21:00 - 06:00)" } else { "Warm low-glare crimson tint for dark rooms (Auto: 21:00 - 06:00)" }), night_w);
    let s3_r6 = row_height_for_text(canvas, inner_w, Some(if is_id { "Menggeser posisi elemen 2px secara halus setiap 60 detik" } else { "Subtle 2px pixel shift every 60 seconds when visible long-term" }), 48.0);
    let card3_h = 24.0 + s3_r1 + 4.0 + s3_r2 + 4.0 + s3_r3 + 4.0 + s3_r4 + 4.0 + s3_r5 + 4.0 + s3_r6;
    paint_card(canvas, RectF::new(x, cy, w, card3_h), pal);

    let clk_lbl = match sb.clock_style.as_str() {
        "editorial_serif" => "Editorial Serif",
        "minimal_mono" => "Minimal Mono",
        "analog_rail" => "Analog Rail",
        _ => "Bold Duo",
    };
    iy = cy + 12.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Palette, RgbaColor::new(175, 82, 222, 0.15), RgbaColor::rgb(175, 82, 222),
        if is_id { "Gaya Tampilan Jam" } else { "Clock Typography" },
        Some(if is_id { "Untuk layar penuh Jam Meja" } else { "Used on fullscreen Clock screen" }),
        130.0, pal,
        |c, rx, mcy| {
            let b = paint_pill_button(c, rx, mcy, clk_lbl, pal.control_bg, pal.text_primary, Some(pal.border));
            hits.push(b, HitAction::ContentAction("sb:clk_style"), true);
        },
    ) + 4.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Palette, RgbaColor::new(255, 159, 10, 0.15), RgbaColor::rgb(255, 159, 10),
        if is_id { "Aksen Warna" } else { "Clock Accent" },
        Some(if is_id { "Otomatis beralih ke merah saat Mode Malam aktif" } else { "Shifts to red automatically when Night Mode activates" }),
        186.0, pal,
        |c, rx, mcy| {
            let dots = [
                ("#f5f5f7", RgbaColor::rgb(245, 245, 247), "sb:acc:0"),
                ("#ff9f0a", RgbaColor::rgb(255, 159, 10), "sb:acc:1"),
                ("#ff453a", RgbaColor::rgb(255, 69, 58), "sb:acc:2"),
                ("#30d158", RgbaColor::rgb(48, 209, 88), "sb:acc:3"),
                ("#32ade6", RgbaColor::rgb(50, 173, 230), "sb:acc:4"),
                ("#5e5ce6", RgbaColor::rgb(94, 92, 230), "sb:acc:5"),
            ];
            let mut ax = rx - 6.0 * 30.0 + 6.0;
            for (hex, col, act) in dots {
                let pt = PointF::new(ax + 12.0, mcy);
                c.fill_circle(pt, 11.0, col);
                if sb.clock_accent.eq_ignore_ascii_case(hex) {
                    c.stroke_circle(pt, 14.0, RgbaColor::rgb(10, 132, 255), 2.0);
                }
                hits.push(RectF::new(ax, mcy - 12.0, 24.0, 24.0), HitAction::ContentAction(act), true);
                ax += 30.0;
            }
        },
    ) + 4.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Clock, pal.control_bg, pal.text_primary,
        if is_id { "Format 24 Jam" } else { "24-Hour Clock" },
        Some(if is_id { "Nonaktifkan untuk format AM/PM" } else { "Disable for 12-hour AM/PM" }),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, sb.use_24h, true, false);
            hits.push(sw, HitAction::ContentAction("sb:24h"), true);
        },
    ) + 4.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Timer, pal.control_bg, pal.text_primary,
        if is_id { "Tampilkan Detik" } else { "Show Seconds" },
        Some(if is_id { "Tampilkan jarum atau digit detik waktu nyata" } else { "Display live sweeping hand or seconds" }),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, sb.show_seconds, true, false);
            hits.push(sw, HitAction::ContentAction("sb:seconds"), true);
        },
    ) + 4.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Moon, RgbaColor::new(255, 69, 58, 0.14), RgbaColor::rgb(255, 69, 58),
        if is_id { "Mode Malam Red-Shift" } else { "Night Mode Red-Shift" },
        Some(if is_id { "Tampilan merah rendah silau agar nyaman di ruangan gelap (Auto: 21:00 - 06:00)" } else { "Warm low-glare crimson tint for dark rooms (Auto: 21:00 - 06:00)" }),
        night_w, pal,
        |c, rx, mcy| {
            let idx = match sb.night_mode.as_str() { "off" => 0, "always" => 2, _ => 1 };
            paint_segmented_control(c, rx, mcy, &night_opts, idx, Some(&["sb:night:off", "sb:night:auto", "sb:night:always"]), hits);
        },
    ) + 4.0;
    let _ = paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Shield, RgbaColor::new(48, 209, 88, 0.14), RgbaColor::rgb(48, 209, 88),
        if is_id { "Proteksi Burn-In OLED" } else { "OLED Burn-In Shift" },
        Some(if is_id { "Menggeser posisi elemen 2px secara halus setiap 60 detik" } else { "Subtle 2px pixel shift every 60 seconds when visible long-term" }),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, sb.burn_in_protection, true, false);
            hits.push(sw, HitAction::ContentAction("sb:burnin"), true);
        },
    );
    cy += card3_h + 18.0;

    cy - start_y
}
