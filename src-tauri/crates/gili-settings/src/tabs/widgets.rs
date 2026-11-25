use crate::controls::{
    measure_segmented_width, paint_card, paint_ios_switch, paint_pill_button, paint_pro_banner,
    paint_section_label, paint_segmented_control, paint_setting_row, text_style, SettingsPalette,
};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{HitAction, Language, SettingsHitMap, SettingsWindowState};
use crate::tabs::widgets_customizer::{paint_global_theme_card, paint_providers_card};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF, TextAlign, VAlign};

fn paint_widgets_hero(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
    is_id: bool,
) -> f32 {
    let wg = &state.widgets;
    let h = 152.0;
    paint_card(canvas, RectF::new(x, y, w, h), pal);

    let px = x + 16.0;
    let pw = w - 32.0;
    let py = y + 16.0;
    let dot_col = if !state.is_taskbar_pro_locked && wg.enabled {
        RgbaColor::rgb(52, 199, 89)
    } else if state.is_taskbar_pro_locked {
        RgbaColor::rgb(96, 165, 250)
    } else {
        RgbaColor::rgb(113, 113, 122)
    };
    canvas.fill_circle(PointF::new(px + 4.0, py + 9.0), 4.0, dot_col);

    let title = if is_id { "Widget Desktop Native Direct2D" } else { "Native Direct2D Desktop Widgets" };
    canvas.draw_text(RectF::new(px + 16.0, py, 240.0, 18.0), title, text_style(14.0, 600, pal.text_primary));
    if state.is_taskbar_pro_locked {
        let tm = canvas.measure_text(title, text_style(14.0, 600, pal.text_primary), 240.0);
        let pill = RectF::new(px + 16.0 + tm.width + 8.0, py + 1.0, 146.0, 18.0);
        canvas.fill_rounded_rect(pill, 9.0, RgbaColor::new(10, 132, 255, 0.15));
        let mut pst = text_style(10.0, 600, RgbaColor::rgb(147, 197, 253));
        pst.align = TextAlign::Center;
        canvas.draw_text(pill, if is_id { "Widget Pro · Mode Preview" } else { "Widgets Pro · Preview Only" }, pst);
    }

    canvas.draw_text(
        RectF::new(px, py + 23.0, pw, 15.0),
        "NVIDIA Direct2D . 1 monitor . 60 fps . 14.2 MB",
        text_style(12.0, 400, pal.text_secondary),
    );
    let hint = if is_id {
        "Cara pakai: aktifkan sakelar di bawah, lalu langsung klik dan geser widget di desktop untuk memindahkan posisi. Klik kanan pada widget untuk ubah ukuran, warna, atau hapus."
    } else {
        "How to use: enable the toggle below, then click and drag widgets directly on the desktop to reposition them. Right-click a widget to resize, restyle, or remove it."
    };
    let mut hst = text_style(11.5, 400, pal.text_secondary);
    hst.no_wrap = false;
    hst.valign = VAlign::Top;
    canvas.draw_text(RectF::new(px, py + 43.0, pw, 36.0), hint, hst);

    // 3 action pill buttons on bottom row
    let by = y + 98.0;
    let gal_w = 108.0;
    let gal_r = RectF::new(px, by, gal_w, 36.0);
    canvas.fill_rounded_rect(gal_r, 18.0, RgbaColor::rgb(10, 132, 255));
    draw_ui_icon(canvas, UiIcon::Plus, RectF::new(gal_r.x + 12.0, gal_r.center_y() - 6.5, 13.0, 13.0), RgbaColor::WHITE, 2.2);
    canvas.draw_text(RectF::new(gal_r.x + 30.0, gal_r.y, gal_w - 36.0, 36.0), if is_id { "Galeri (34)" } else { "Gallery (34)" }, text_style(12.5, 600, RgbaColor::WHITE));
    hits.push(gal_r, HitAction::ContentAction("wg:gallery"), true);

    let board_w = 122.0;
    let board_r = RectF::new(gal_r.right() + 8.0, by, board_w, 36.0);
    canvas.fill_rounded_rect(board_r, 18.0, pal.control_bg);
    canvas.stroke_rounded_rect(board_r, 18.0, pal.border, 1.0);
    draw_ui_icon(
        canvas,
        if state.is_taskbar_pro_locked { UiIcon::Lock } else { UiIcon::AppWindow },
        RectF::new(board_r.x + 12.0, board_r.center_y() - 6.0, 12.0, 12.0),
        pal.text_primary,
        2.0,
    );
    canvas.draw_text(RectF::new(board_r.x + 30.0, board_r.y, board_w - 38.0, 36.0), if is_id { "Papan Widget" } else { "Widget Board" }, text_style(12.0, 500, pal.text_primary));
    hits.push(board_r, HitAction::ContentAction("wg:board"), true);

    let edit_w = 68.0;
    let edit_r = RectF::new(board_r.right() + 8.0, by, edit_w, 36.0);
    canvas.fill_rounded_rect(edit_r, 18.0, pal.control_bg);
    canvas.stroke_rounded_rect(edit_r, 18.0, pal.border, 1.0);
    canvas.draw_text(RectF::new(edit_r.x + 16.0, edit_r.y, edit_w - 24.0, 36.0), "Edit", text_style(12.0, 500, pal.text_primary));
    hits.push(edit_r, HitAction::ContentAction("wg:edit"), true);

    h + 18.0
}

pub fn paint_widgets_tab(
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
    let mut cy = y;
    let inner_w = w - 24.0;
    let ix = x + 12.0;

    cy += paint_pro_banner(canvas, x, cy, w, "widgets", state.is_taskbar_pro_locked, state.language, pal, hits);
    cy += paint_widgets_hero(canvas, x, cy, w, state, pal, hits, is_id);

    // 1. Host Activation & Behavior
    cy += paint_section_label(canvas, x, cy, w, if is_id { "Aktivasi & Perilaku Host" } else { "Host Activation & Behavior" }, pal);
    let mode_opts = if is_id { ["Tempel Desktop", "Papan Overlay"] } else { ["Desktop Attached", "Overlay Board"] };
    let mode_w = measure_segmented_width(canvas, &mode_opts);
    let scale_opts = ["0.85x", "1x", "1.2x"];
    let scale_w = measure_segmented_width(canvas, &scale_opts);
    let sub1 = if is_id { "Menjalankan jendela DirectComposition transparan per monitor tanpa WebView" } else { "Runs lightweight transparent DirectComposition windows per display without WebView" };
    let sub2 = if is_id { format!("Hotkey Papan Widget: {} (tutup dengan Esc)", wg.board_hotkey) } else { format!("Widget Board shortcut: {} (press Esc or click outside to close)", wg.board_hotkey) };
    let sub3 = if is_id { "Mengubah proporsi ukuran S (160), M (336x160), dan L (336x336) secara serentak" } else { "Scales S (160), M (336x160), and L (336x336) widget sizes proportionally" };
    let sub4 = if is_id { "Mencegah widget tergeser tidak sengaja saat mode edit" } else { "Prevents accidental dragging while in edit mode" };
    let sub5 = if is_id { "Menghentikan render ke 0 fps saat aplikasi fullscreen aktif atau layar mati" } else { "Drops rendering to 0 fps whenever a fullscreen app runs or display is off" };
    let sub6 = if is_id { "Batasi animasi 30 fps dan alihkan Kaca ke Solid saat Hemat Daya" } else { "Caps motion at 30 fps and switches Glass surfaces to Solid on Windows Battery Saver" };
    let card1_h = 24.0
        + crate::controls::row_height_for_text(canvas, inner_w, Some(sub1), 48.0) + 4.0
        + crate::controls::row_height_for_text(canvas, inner_w, Some(&sub2), mode_w) + 4.0
        + crate::controls::row_height_for_text(canvas, inner_w, Some(sub3), scale_w) + 4.0
        + crate::controls::row_height_for_text(canvas, inner_w, Some(sub4), 48.0) + 4.0
        + crate::controls::row_height_for_text(canvas, inner_w, Some(sub5), 48.0) + 4.0
        + crate::controls::row_height_for_text(canvas, inner_w, Some(sub6), 48.0);
    paint_card(canvas, RectF::new(x, cy, w, card1_h), pal);

    let mut iy = cy + 12.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Power, RgbaColor::new(52, 199, 89, 0.15), RgbaColor::rgb(52, 199, 89),
        if is_id { "Aktifkan Widget Desktop" } else { "Enable Desktop Widgets" },
        Some(sub1),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, !state.is_taskbar_pro_locked && wg.enabled, false, state.is_taskbar_pro_locked);
            let act = if state.is_taskbar_pro_locked { "pro:buy" } else { "wg:enable" };
            hits.push(sw, HitAction::ContentAction(act), true);
        },
    ) + 4.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Monitor, RgbaColor::new(10, 132, 255, 0.15), RgbaColor::rgb(10, 132, 255),
        if is_id { "Mode Tampil" } else { "Display Mode" },
        Some(&sub2),
        mode_w, pal,
        |c, rx, mcy| {
            let idx = if wg.display_mode == "widget_board" { 1 } else { 0 };
            paint_segmented_control(c, rx, mcy, &mode_opts, idx, Some(&["wg:mode:attached", "wg:mode:board"]), hits);
        },
    ) + 4.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Grid2x2, RgbaColor::new(94, 92, 230, 0.15), RgbaColor::rgb(94, 92, 230),
        if is_id { "Skala Grid Widget" } else { "Widget Grid Scale" },
        Some(sub3),
        scale_w, pal,
        |c, rx, mcy| {
            let idx = if wg.grid_scale < 0.92 { 0 } else if wg.grid_scale > 1.10 { 2 } else { 1 };
            paint_segmented_control(c, rx, mcy, &scale_opts, idx, Some(&["wg:sc:0", "wg:sc:1", "wg:sc:2"]), hits);
        },
    ) + 4.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Lock, RgbaColor::new(255, 159, 10, 0.15), RgbaColor::rgb(255, 159, 10),
        if is_id { "Kunci Posisi Widget" } else { "Lock Widget Positions" },
        Some(sub4),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, wg.positions_locked, true, false);
            hits.push(sw, HitAction::ContentAction("wg:lock"), true);
        },
    ) + 4.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Gamepad2, RgbaColor::new(255, 55, 95, 0.15), RgbaColor::rgb(255, 55, 95),
        if is_id { "Jeda Total Saat Layar Penuh / Game" } else { "Auto-Pause in Fullscreen / Games" },
        Some(sub5),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, wg.auto_pause_fullscreen, false, false);
            hits.push(sw, HitAction::ContentAction("wg:pause_fs"), true);
        },
    ) + 4.0;
    let _ = paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::BatteryCharging, RgbaColor::new(48, 209, 88, 0.15), RgbaColor::rgb(48, 209, 88),
        if is_id { "Hemat Daya Otomatis" } else { "Automatic Power Saver" },
        Some(sub6),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, wg.auto_pause_power_saver, false, false);
            hits.push(sw, HitAction::ContentAction("wg:power"), true);
        },
    );
    cy += card1_h + 18.0;

    // 2. Active Desktop Widgets
    let hdr_lbl = format!(
        "{} ({})",
        if is_id { "WIDGET AKTIF DI DESKTOP" } else { "ACTIVE DESKTOP WIDGETS" },
        wg.slots.len()
    );
    let _ = paint_section_label(canvas, x, cy, w - 120.0, &hdr_lbl, pal);
    let mut add_st = text_style(11.5, 600, pal.active_blue);
    add_st.align = TextAlign::Right;
    let add_r = RectF::new(x + w - 120.0, cy, 116.0, 17.0);
    canvas.draw_text(add_r, if is_id { "+ Tambah Widget" } else { "+ Add Widget" }, add_st);
    hits.push(add_r, HitAction::ContentAction("wg:gallery"), true);
    cy += 24.5;

    let slot_row_h = 62.0;
    let card2_h = 24.0 + (wg.slots.len().max(1) as f32 * slot_row_h);
    paint_card(canvas, RectF::new(x, cy, w, card2_h), pal);

    let mut sy = cy + 12.0;
    let sz_opts = ["S", "M", "L"];
    for (slot_idx, slot) in wg.slots.iter().enumerate() {
        let thumb = RectF::new(ix + 10.0, sy + 7.0, 88.0, 48.0);
        canvas.fill_rounded_rect(thumb, 10.0, RgbaColor::rgb(18, 22, 34));
        canvas.stroke_rounded_rect(thumb, 10.0, pal.border, 1.0);
        match slot.widget_type.as_str() {
            "styled_clock" => {
                canvas.draw_text(RectF::new(thumb.x + 8.0, thumb.y + 8.0, 72.0, 18.0), "22:15", text_style(14.0, 700, RgbaColor::WHITE));
                canvas.fill_rounded_rect(RectF::new(thumb.x + 8.0, thumb.y + 32.0, 38.0, 4.0), 2.0, RgbaColor::new(255, 255, 255, 0.25));
            }
            "system_performance" => {
                for (i, fill) in [0.45_f32, 0.72, 0.30, 0.58].iter().enumerate() {
                    let bx = thumb.x + 12.0 + i as f32 * 16.0;
                    let bh = 22.0 * fill;
                    canvas.fill_rounded_rect(RectF::new(bx, thumb.bottom() - 10.0 - bh, 8.0, bh), 3.0, RgbaColor::rgb(52, 195, 160));
                }
            }
            _ => {
                canvas.fill_rounded_rect(RectF::new(thumb.x + 8.0, thumb.y + 10.0, 22.0, 22.0), 5.0, RgbaColor::rgb(236, 72, 153));
                canvas.fill_rounded_rect(RectF::new(thumb.x + 36.0, thumb.y + 12.0, 40.0, 4.0), 2.0, RgbaColor::WHITE);
                canvas.fill_rounded_rect(RectF::new(thumb.x + 36.0, thumb.y + 20.0, 28.0, 4.0), 2.0, RgbaColor::new(255, 255, 255, 0.45));
            }
        }

        let del_r = RectF::new(ix + inner_w - 34.0, sy + 15.0, 30.0, 32.0);
        draw_ui_icon(canvas, UiIcon::Trash2, del_r.inset(8.0, 9.0), RgbaColor::rgb(248, 113, 113), 2.0);
        hits.push(del_r, HitAction::IndexedAction("wg:slot_del", slot_idx), true);
        let style_b = paint_pill_button(canvas, del_r.x - 6.0, sy + 31.0, if is_id { "Gaya" } else { "Style" }, pal.control_bg, pal.text_primary, Some(pal.border));
        hits.push(style_b, HitAction::IndexedAction("wg:slot_style", slot_idx), true);
        let s_idx = match slot.size.as_str() { "small" => 0, "large" => 2, _ => 1 };
        let seg_r = paint_segmented_control(canvas, style_b.x - 6.0, sy + 31.0, &sz_opts, s_idx, None, hits);
        let seg_w = seg_r.w / 3.0;
        hits.push(RectF::new(seg_r.x, seg_r.y, seg_w, seg_r.h), HitAction::IndexedAction("wg:slot_sz_s", slot_idx), true);
        hits.push(RectF::new(seg_r.x + seg_w, seg_r.y, seg_w, seg_r.h), HitAction::IndexedAction("wg:slot_sz_m", slot_idx), true);
        hits.push(RectF::new(seg_r.x + seg_w * 2.0, seg_r.y, seg_w, seg_r.h), HitAction::IndexedAction("wg:slot_sz_l", slot_idx), true);

        let mut name_right = seg_r.x - 10.0;
        if slot.widget_type == "styled_clock" {
            let clk_b = paint_pill_button(canvas, seg_r.x - 6.0, sy + 31.0, "Minimal Di...", pal.control_bg, pal.text_primary, Some(pal.border));
            name_right = clk_b.x - 8.0;
        }

        let nw = (name_right - (thumb.right() + 12.0)).max(60.0);
        let name = if is_id { &slot.name_id } else { &slot.name_en };
        canvas.draw_text_ellipsis(RectF::new(thumb.right() + 12.0, sy + 11.0, nw, 17.0), name, text_style(13.0, 600, pal.text_primary));
        let sub = format!(
            "{} {}, {} {} . {}",
            if is_id { "Kolom" } else { "Col" },
            slot.grid_col + 1,
            if is_id { "Baris" } else { "Row" },
            slot.grid_row + 1,
            if is_id { "Ikut Tema Global" } else { "Follows Global Theme" }
        );
        canvas.draw_text_ellipsis(RectF::new(thumb.right() + 12.0, sy + 31.0, nw, 15.0), &sub, text_style(11.0, 400, pal.text_secondary));

        sy += slot_row_h;
    }
    cy += card2_h + 18.0;

    // 3. Global Theme & Legibility
    cy += paint_global_theme_card(canvas, x, cy, w, state, pal, hits);

    // 4. Data Providers
    cy += paint_providers_card(canvas, x, cy, w, state, pal, hits);

    cy - start_y
}
