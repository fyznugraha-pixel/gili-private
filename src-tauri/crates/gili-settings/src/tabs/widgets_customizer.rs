use crate::controls::{
    measure_segmented_width, paint_card, paint_ios_switch, paint_pill_button, paint_section_label,
    paint_segmented_control, paint_setting_row, paint_slider, text_style, SettingsPalette,
};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{HitAction, Language, SettingsHitMap, SettingsWindowState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF};
use gili_native_gfx::GradientStop;

pub fn paint_global_theme_card(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let wg = &state.widgets;
    let start_y = y;
    let mut cy = y + paint_section_label(
        canvas, x, y, w,
        if is_id { "Tema Global & Keterbacaan" } else { "Global Theme & Legibility" },
        pal,
    );

    let card_h = 626.0;
    paint_card(canvas, RectF::new(x, cy, w, card_h), pal);

    let ix = x + 16.0;
    let iw = w - 32.0;
    let mut iy = cy + 16.0;

    // Header
    let badge = RectF::new(ix, iy, 32.0, 32.0);
    canvas.fill_rounded_rect(badge, 9.0, RgbaColor::new(94, 92, 230, 0.20));
    draw_ui_icon(canvas, UiIcon::Palette, badge.inset(8.0, 8.0), RgbaColor::rgb(94, 92, 230), 2.0);
    canvas.draw_text(
        RectF::new(badge.right() + 10.0, iy, iw - 50.0, 16.0),
        if is_id { "Tema Global Semua Widget" } else { "Global Theme for All Widgets" },
        text_style(13.5, 600, pal.text_primary),
    );
    canvas.draw_text(
        RectF::new(badge.right() + 10.0, iy + 18.0, iw - 160.0, 14.0),
        if is_id { "Pratinjau langsung dengan auto-kontras wallpaper" } else { "Live preview with wallpaper auto-contrast" },
        text_style(11.0, 400, pal.text_secondary),
    );
    let pv_opts = [if is_id { "Gelap" } else { "Dark" }, if is_id { "Terang" } else { "Light" }];
    let pv_idx = if wg.preview_light { 1 } else { 0 };
    paint_segmented_control(canvas, ix + iw, iy + 16.0, &pv_opts, pv_idx, Some(&["wg:pv:dark", "wg:pv:light"]), hits);
    iy += 46.0;

    // Live Preview wallpaper box + Frosted Widget card
    let stage_r = RectF::new(ix, iy, iw, 148.0);
    let clipped = canvas.push_clip_rounded_rect(stage_r, 14.0);
    let stops = if wg.preview_light {
        [
            GradientStop { pos: 0.0, color: RgbaColor::rgb(219, 234, 254) },
            GradientStop { pos: 0.55, color: RgbaColor::rgb(241, 245, 249) },
            GradientStop { pos: 1.0, color: RgbaColor::rgb(226, 232, 240) },
        ]
    } else {
        [
            GradientStop { pos: 0.0, color: RgbaColor::rgb(11, 17, 32) },
            GradientStop { pos: 0.55, color: RgbaColor::rgb(30, 41, 59) },
            GradientStop { pos: 1.0, color: RgbaColor::rgb(9, 9, 11) },
        ]
    };
    canvas.fill_linear_gradient_rect(
        stage_r,
        PointF::new(stage_r.x, stage_r.y),
        PointF::new(stage_r.right(), stage_r.bottom()),
        &stops,
    );
    let w_card = RectF::new(stage_r.center_x() - 138.0, stage_r.center_y() - 56.0, 276.0, 112.0);
    canvas.fill_rounded_rect(w_card, 26.0, RgbaColor::new(22, 24, 32, 0.56));
    canvas.stroke_rounded_rect(w_card, 26.0, RgbaColor::new(255, 255, 255, 0.24), 1.0);
    canvas.draw_text(
        RectF::new(w_card.x + 16.0, w_card.y + 14.0, 240.0, 14.0),
        if is_id { "JUMAT, 20 NOVEMBER" } else { "FRIDAY, 20 NOVEMBER" },
        text_style(10.0, 700, RgbaColor::new(255, 255, 255, 0.78)),
    );
    canvas.draw_text(
        RectF::new(w_card.x + 16.0, w_card.y + 30.0, 140.0, 38.0),
        "22:15",
        text_style(36.0, 600, RgbaColor::WHITE),
    );
    canvas.draw_text(
        RectF::new(w_card.x + 16.0, w_card.y + 72.0, 240.0, 15.0),
        if is_id { "29° Cerah Berawan . Jakarta" } else { "29° Partly Cloudy . Jakarta" },
        text_style(11.5, 400, RgbaColor::new(255, 255, 255, 0.78)),
    );
    let bar = RectF::new(w_card.x + 16.0, w_card.y + 93.0, 244.0, 4.0);
    canvas.fill_rounded_rect(bar, 2.0, RgbaColor::new(255, 255, 255, 0.15));
    canvas.fill_rounded_rect(RectF::new(bar.x, bar.y, 162.0, 4.0), 2.0, RgbaColor::WHITE);
    if clipped {
        canvas.pop_layer();
    }
    canvas.stroke_rounded_rect(stage_r, 14.0, pal.border, 1.0);
    iy += 162.0;

    // Background mode row
    let bg_opts = [if is_id { "Bening" } else { "Clear" }, "Tint", if is_id { "Kaca" } else { "Glass" }, "Solid"];
    let bg_w = measure_segmented_width(canvas, &bg_opts);
    iy += paint_setting_row(
        canvas, ix - 4.0, iy, iw + 8.0,
        UiIcon::Layers, RgbaColor::new(10, 132, 255, 0.15), RgbaColor::rgb(10, 132, 255),
        if is_id { "Mode Latar Widget" } else { "Widget Background Mode" },
        Some(if is_id { "Kaca frosted adalah default agar widget tampil rapi" } else { "Frosted glass is the default so widgets stay legible and crisp" }),
        bg_w, pal,
        |c, rx, mcy| {
            let idx = match wg.background_mode.as_str() { "none" => 0, "subtle_tint" => 1, "solid" => 3, _ => 2 };
            paint_segmented_control(c, rx, mcy, &bg_opts, idx, Some(&["wg:bg:none", "wg:bg:tint", "wg:bg:glass", "wg:bg:solid"]), hits);
        },
    ) + 8.0;

    // Color Role row + Swatches
    canvas.fill_rect(RectF::new(ix, iy, iw, 1.0), pal.border);
    iy += 12.0;
    let role_opts = if is_id { ["Utama", "Sekunder", "Aksen", "Kartu"] } else { ["Primary", "Secondary", "Accent", "Card"] };
    let mut r_lbl = text_style(11.0, 600, pal.text_secondary);
    r_lbl.tracking_em = 0.06;
    canvas.draw_text(RectF::new(ix, iy + 6.0, 120.0, 18.0), if is_id { "PERAN WARNA" } else { "COLOR ROLE" }, r_lbl);
    let r_idx = match wg.active_role.as_str() { "text_secondary" => 1, "accent" => 2, "card_color" => 3, _ => 0 };
    paint_segmented_control(canvas, ix + iw, iy + 15.0, &role_opts, r_idx, Some(&["wg:role:0", "wg:role:1", "wg:role:2", "wg:role:3"]), hits);
    iy += 38.0;

    let swatches = [
        RgbaColor::WHITE,
        RgbaColor::rgb(245, 245, 247),
        RgbaColor::rgb(56, 130, 246),
        RgbaColor::rgb(52, 195, 160),
        RgbaColor::rgb(236, 72, 153),
        RgbaColor::rgb(251, 191, 36),
        RgbaColor::rgb(248, 113, 113),
    ];
    let mut sx = ix;
    for (idx, col) in swatches.into_iter().enumerate() {
        canvas.fill_circle(PointF::new(sx + 11.0, iy + 11.0), 11.0, col);
        canvas.stroke_circle(PointF::new(sx + 11.0, iy + 11.0), 11.5, pal.border, 1.0);
        hits.push(RectF::new(sx, iy, 24.0, 24.0), HitAction::IndexedAction("wg:swatch", idx), true);
        sx += 30.0;
    }
    iy += 36.0;

    // Typography & Legibility rows
    canvas.fill_rect(RectF::new(ix, iy, iw, 1.0), pal.border);
    iy += 8.0;
    iy += paint_setting_row(
        canvas, ix - 4.0, iy, iw + 8.0,
        UiIcon::Type, RgbaColor::new(255, 159, 10, 0.15), RgbaColor::rgb(255, 159, 10),
        if is_id { "Font Sistem" } else { "System Font" },
        Some(if is_id { "Font terpasang yang dipakai renderer DirectWrite" } else { "Installed font used by the DirectWrite renderer" }),
        150.0, pal,
        |c, rx, mcy| {
            let b = paint_pill_button(c, rx, mcy, &wg.font_family, pal.control_bg, pal.text_primary, Some(pal.border));
            hits.push(b, HitAction::ContentAction("wg:font"), true);
        },
    ) + 2.0;

    iy += paint_setting_row(
        canvas, ix - 4.0, iy, iw + 8.0,
        UiIcon::Type, pal.control_bg, pal.text_secondary,
        if is_id { "Ketebalan Font" } else { "Font Weight" },
        Some(&if is_id { format!("Skala teks saat ini {}%", (wg.text_scale * 100.0).round() as i32) } else { format!("Current text scale {}%", (wg.text_scale * 100.0).round() as i32) }),
        130.0, pal,
        |c, rx, mcy| {
            let b = paint_pill_button(c, rx, mcy, &format!("Medium ({})", wg.font_weight), pal.control_bg, pal.text_primary, Some(pal.border));
            hits.push(b, HitAction::ContentAction("wg:weight"), true);
        },
    ) + 4.0;

    canvas.draw_text(
        RectF::new(ix, iy + 6.0, 220.0, 16.0),
        if is_id { "Skala Ukuran Teks (85% - 140%)" } else { "Text Size Scale (85% - 140%)" },
        text_style(12.0, 400, pal.text_secondary),
    );
    let sl_r = RectF::new(ix + iw - 176.0, iy + 8.0, 176.0, 14.0);
    paint_slider(canvas, sl_r, (wg.text_scale - 0.85) / 0.55, pal.control_bg, RgbaColor::rgb(10, 132, 255));
    hits.push(sl_r, HitAction::Slider("wg:scale_sl"), true);
    iy += 34.0;

    iy += paint_setting_row(
        canvas, ix - 4.0, iy, iw + 8.0,
        UiIcon::Eye, RgbaColor::new(48, 209, 88, 0.15), RgbaColor::rgb(48, 209, 88),
        if is_id { "Bayangan Teks Lembut" } else { "Soft Text Shadow" },
        Some(if is_id { "Di-cache ke bitmap offscreen agar hemat GPU" } else { "Cached into offscreen bitmaps for low GPU usage" }),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, wg.shadow_enabled, false, false);
            hits.push(sw, HitAction::ContentAction("wg:shadow"), true);
        },
    ) + 2.0;

    let _ = paint_setting_row(
        canvas, ix - 4.0, iy, iw + 8.0,
        UiIcon::Blend, RgbaColor::new(100, 210, 255, 0.15), RgbaColor::rgb(100, 210, 255),
        if is_id { "Halo Tipis di Sekitar Teks" } else { "Subtle Text Halo" },
        Some(if is_id { "Membantu keterbacaan di wallpaper terang atau ramai" } else { "Improves legibility on bright or busy wallpapers" }),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, wg.halo_enabled, false, false);
            hits.push(sw, HitAction::ContentAction("wg:halo"), true);
        },
    );

    cy += card_h + 18.0;
    cy - start_y
}

pub fn paint_providers_card(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let start_y = y;
    let mut cy = y + paint_section_label(
        canvas, x, y, w,
        if is_id { "Penyedia Data & Privasi Lokal" } else { "Data Providers & Local Privacy" },
        pal,
    );

    let rows = [
        ("mini_kanban", if is_id { "Kanban Mini (3 Kolom)" } else { "Mini Kanban (3 Columns)" }, if is_id { "Tambah, pindah kolom & hapus kartu tugas" } else { "Add, move across columns (To Do, Doing, Done), and delete task cards" }, RgbaColor::rgb(52, 199, 89)),
        ("countdown", if is_id { "Hitung Mundur Momen" } else { "Moment Countdown" }, if is_id { "Tambah target tanggal ujian, deadline, gajian, atau liburan" } else { "Add target dates for exams, deadlines, payday, or vacations" }, RgbaColor::rgb(10, 132, 255)),
        ("ical", if is_id { "Kalender & Agenda iCal" } else { "iCal Calendar & Agenda" }, if is_id { "Sinkronisasi kalender read-only (Google/Outlook/iCloud)" } else { "Read-only calendar sync (Google/Outlook/iCloud ICS URL)" }, RgbaColor::rgb(255, 69, 58)),
        ("uptime", if is_id { "Status Situs (Ping Uptime)" } else { "Site Status (Uptime Ping)" }, if is_id { "Pantau status HTTPS hingga 6 situs milik Anda" } else { "Monitor HTTPS status for up to 6 websites (min 60s interval)" }, RgbaColor::rgb(48, 209, 88)),
        ("github", if is_id { "Status GitHub" } else { "GitHub Status" }, if is_id { "Pantau PR, issue, dan hasil GitHub Actions dengan ETag" } else { "Track PRs, issues, and GitHub Actions runs using ETag caching" }, RgbaColor::rgb(161, 161, 170)),
    ];
    let card_h = 70.0 + rows.len() as f32 * 56.0;
    paint_card(canvas, RectF::new(x, cy, w, card_h), pal);

    let ix = x + 16.0;
    let iw = w - 32.0;
    let mut py = cy + 16.0;
    canvas.draw_text(RectF::new(ix, py, 200.0, 17.0), if is_id { "Data & Sumber Widget" } else { "Widget Data & Sources" }, text_style(13.5, 600, pal.text_primary));
    canvas.draw_text(RectF::new(ix, py + 18.0, 260.0, 14.0), if is_id { "Klik widget di bawah untuk mengatur datanya" } else { "Click a widget below to populate or configure its data" }, text_style(11.0, 400, pal.text_secondary));
    let grp_opts = if is_id { ["Semua", "Produktif", "Lokal", "Online"] } else { ["All", "Productivity", "Local", "Online"] };
    let grp_idx = match state.widgets.provider_group.as_str() { "productive" => 1, "local" => 2, "online" => 3, _ => 0 };
    paint_segmented_control(canvas, ix + iw, py + 16.0, &grp_opts, grp_idx, Some(&["wg:grp:0", "wg:grp:1", "wg:grp:2", "wg:grp:3"]), hits);
    py += 46.0;

    for (id, title, sub, acc) in rows {
        let rr = RectF::new(ix, py, iw, 48.0);
        canvas.stroke_rounded_rect(rr, 12.0, pal.border, 1.0);
        let tile = RectF::new(ix + 10.0, py + 9.0, 30.0, 30.0);
        canvas.fill_rounded_rect(tile, 8.0, acc.with_alpha(0.16));
        draw_ui_icon(canvas, UiIcon::Activity, tile.inset(7.5, 7.5), acc, 2.0);
        canvas.draw_text_ellipsis(RectF::new(tile.right() + 10.0, py + 8.0, iw - 84.0, 15.0), title, text_style(12.5, 600, pal.text_primary));
        canvas.draw_text_ellipsis(RectF::new(tile.right() + 10.0, py + 24.0, iw - 84.0, 14.0), sub, text_style(10.5, 400, pal.text_secondary));
        draw_ui_icon(canvas, UiIcon::ChevronDown, RectF::new(rr.right() - 26.0, rr.center_y() - 7.0, 14.0, 14.0), pal.text_muted, 2.0);
        let _ = id;
        hits.push(rr, HitAction::ContentAction("wg:prov"), true);
        py += 54.0;
    }

    cy += card_h + 12.0;
    cy - start_y
}
