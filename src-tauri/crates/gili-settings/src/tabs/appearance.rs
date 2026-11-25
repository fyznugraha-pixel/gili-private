use crate::controls::{
    measure_segmented_width, paint_card, paint_ios_switch, paint_section_label,
    paint_segmented_control, paint_setting_row, paint_slider, row_height_for_text, text_style,
    SettingsPalette,
};
use crate::icons::{draw_check_icon, draw_ui_icon, UiIcon};
use crate::model::{
    AnimSpeedMode, HitAction, Language, NotchShapeMode, SettingsHitMap, SettingsWindowState,
    SizeTier, ThemePreference,
};
use crate::tabs::appearance_preview::{paint_position_selector, paint_shape_cards};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF, TextAlign};

fn tier_idx(t: SizeTier) -> usize {
    match t {
        SizeTier::SmallOrCompact => 0,
        SizeTier::Default => 1,
        SizeTier::Large => 2,
    }
}

pub fn paint_appearance_tab(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let ap = &state.appearance;
    let is_island = ap.shape == NotchShapeMode::Island;
    let inner_w = w - 24.0;
    let ix = x + 12.0;
    let start_y = y;
    let mut cy = y;

    // 1. Shape & Screen Position
    cy += paint_section_label(
        canvas, x, cy, w,
        if is_id { "Bentuk & Posisi Layar" } else { "Shape & Screen Position" },
        pal,
    );

    let shape_h = 42.0 + 10.0 + 80.0 + 20.0;
    let offset_h = if is_island {
        row_height_for_text(
            canvas, inner_w,
            Some(if is_id { "Jarak celah antara tepi atas layar dan island" } else { "Gap between screen edge and island" }),
            156.0,
        ) + 6.0
    } else {
        0.0
    };
    let monitor_h = 140.0;
    let pos_hdr_h = 46.0;
    let pos_widget_h = 196.0 + 10.0 + (30.0 * 3.0 + 12.0) + 20.0;
    let ears_sub = if is_island {
        if is_id { "Tidak tersedia di mode Island" } else { "Not available in Island mode" }
    } else if is_id {
        "Lengkung cekung di sudut atas notch"
    } else {
        "Concave curve at top corners of notch"
    };
    let ears_h = row_height_for_text(canvas, inner_w, Some(ears_sub), 48.0);

    let card1_h = 24.0 + shape_h + offset_h + 6.0 + monitor_h + 6.0 + pos_hdr_h + pos_widget_h + 6.0 + ears_h;
    paint_card(canvas, RectF::new(x, cy, w, card1_h), pal);

    let mut iy = cy + 12.0;
    // Shape block
    canvas.draw_text(
        RectF::new(ix + 14.0, iy + 10.0, inner_w - 28.0, 16.0),
        if is_id { "Bentuk" } else { "Shape" },
        text_style(13.0, 600, pal.text_primary),
    );
    canvas.draw_text(
        RectF::new(ix + 14.0, iy + 28.0, inner_w - 28.0, 15.0),
        if is_id { "Pilih menempel di layar atau melayang" } else { "Choose between anchored notch or floating island" },
        text_style(11.0, 400, pal.text_secondary),
    );
    let cards_w = inner_w - 28.0;
    paint_shape_cards(canvas, ix + 14.0, iy + 54.0, cards_w, is_island, is_id, pal, hits);
    iy += shape_h + 6.0;

    if is_island {
        iy += paint_setting_row(
            canvas, ix, iy, inner_w,
            UiIcon::Scaling,
            if pal.is_light { RgbaColor::new(56, 130, 246, 0.12) } else { RgbaColor::rgb(20, 35, 51) },
            RgbaColor::rgb(56, 130, 246),
            if is_id { "Jarak dari atas" } else { "Distance from Top" },
            Some(if is_id { "Jarak celah antara tepi atas layar dan island" } else { "Gap between screen edge and island" }),
            156.0, pal,
            |c, rx, mcy| {
                let txt = format!("{}px", ap.island_top_offset);
                let mut vst = text_style(12.0, 500, pal.text_secondary);
                vst.family = gili_native_gfx::geometry::FontFamilyKind::Mono;
                vst.align = TextAlign::Right;
                c.draw_text(RectF::new(rx - 34.0, mcy - 10.0, 34.0, 20.0), &txt, vst);
                let ratio = (ap.island_top_offset - 6) as f32 / 10.0;
                let sr = RectF::new(rx - 156.0, mcy - 8.0, 110.0, 16.0);
                paint_slider(c, sr, ratio, pal.control_bg, RgbaColor::rgb(56, 130, 246));
                hits.push(sr, HitAction::Slider("ap:island_offset"), true);
            },
        ) + 6.0;
    }

    // Monitor Selector
    iy += paint_monitor_selector(canvas, ix, iy, inner_w, state, pal) + 6.0;

    // Position row + preview selector
    let mb = RectF::new(ix + 14.0, iy + 10.0, 32.0, 32.0);
    canvas.fill_rounded_rect(mb, 9.0, if pal.is_light { RgbaColor::new(50, 173, 230, 0.12) } else { RgbaColor::rgb(20, 35, 51) });
    draw_ui_icon(canvas, UiIcon::MoveVertical, mb.inset(7.0, 7.0), RgbaColor::rgb(50, 173, 230), 2.0);
    canvas.draw_text(
        RectF::new(mb.right() + 12.0, iy + 10.0, inner_w - 72.0, 16.0),
        if is_id { "Posisi Layar" } else { "Screen Position" },
        text_style(13.0, 600, pal.text_primary),
    );
    canvas.draw_text(
        RectF::new(mb.right() + 12.0, iy + 28.0, inner_w - 72.0, 15.0),
        if is_id { "Pilih 8 titik penempatan di tepi atau sudut layar" } else { "Choose from 8 screen edge or corner anchor points" },
        text_style(11.0, 400, pal.text_secondary),
    );
    iy += pos_hdr_h + 6.0;

    let pv_h = paint_position_selector(canvas, ix + 14.0, iy, inner_w - 28.0, ap.position, is_island, state.language, pal, hits);
    iy += pv_h + 16.0;

    // Gili Ears
    if is_island {
        canvas.push_layer_opacity(RectF::new(ix, iy, inner_w, ears_h), 0.40);
    }
    paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Smile,
        if pal.is_light { RgbaColor::new(175, 82, 222, 0.12) } else { RgbaColor::rgb(38, 24, 46) },
        RgbaColor::rgb(175, 82, 222),
        if is_id { "Telinga Gili" } else { "Gili Ears" },
        Some(ears_sub),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 48.0, mcy - 14.0, 48.0, 28.0);
            paint_ios_switch(c, sw, !is_island && ap.ears_enabled, true, is_island);
            if !is_island {
                hits.push(sw, HitAction::ContentAction("toggle_ears"), true);
            }
        },
    );
    if is_island {
        canvas.pop_layer();
    }

    cy += card1_h + 20.0;

    // 2. Theme & Surface Material
    cy += paint_section_label(
        canvas, x, cy, w,
        if is_id { "Tema & Material Permukaan" } else { "Theme & Surface Material" },
        pal,
    );
    let theme_opts = if is_id { ["Gelap", "Terang", "Sistem"] } else { ["Dark", "Light", "Auto"] };
    let theme_w = measure_segmented_width(canvas, &theme_opts);
    let preset_opts = ["Solid", "Liquid Glass", "Glass"];
    let preset_w = measure_segmented_width(canvas, &preset_opts);
    let r_mode_h = 54.0;
    let tbox_h = 174.0;
    let card2_h = 24.0 + r_mode_h + 6.0 + 48.0 + 4.0 + tbox_h;
    paint_card(canvas, RectF::new(x, cy, w, card2_h), pal);

    iy = cy + 12.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w,
        UiIcon::Moon,
        if pal.is_light { RgbaColor::new(94, 92, 230, 0.12) } else { RgbaColor::rgb(22, 28, 51) },
        RgbaColor::rgb(94, 92, 230),
        if is_id { "Mode Tema" } else { "Theme Mode" },
        None,
        theme_w, pal,
        |c, rx, mcy| {
            let idx = match ap.theme_mode {
                ThemePreference::Dark => 0,
                ThemePreference::Light => 1,
                ThemePreference::Auto => 2,
            };
            paint_segmented_control(c, rx, mcy, &theme_opts, idx, Some(&["theme:dark", "theme:light", "theme:auto"]), hits);
        },
    ) + 6.0;

    let _ = paint_transparency_section(canvas, ix, iy, inner_w, state, pal, &preset_opts, preset_w, hits);
    cy += card2_h + 20.0;

    // 3. Sizing & Typography
    cy += paint_section_label(
        canvas, x, cy, w,
        if is_id { "Ukuran & Teks" } else { "Sizing & Typography" },
        pal,
    );
    let idle_opts = if is_id { ["Kecil", "Normal", "Besar"] } else { ["Compact", "Normal", "Large"] };
    let tab_opts = if is_id { ["Ringkas", "Normal", "Lebar"] } else { ["Compact", "Normal", "Wide"] };
    let font_opts = if is_id { ["Kecil", "Normal", "Besar"] } else { ["Small", "Normal", "Large"] };
    let follow_sub = if is_id {
        "Sesuaikan ukuran jendela dan tata letak mini player otomatis mengikuti skala teks Windows"
    } else {
        "Automatically adapt mini player window and layout to Windows Accessibility text scale"
    };
    let follow_h = row_height_for_text(canvas, inner_w, Some(follow_sub), 48.0);
    let card3_h = 24.0 + 52.0 * 3.0 + 6.0 * 3.0 + follow_h;
    paint_card(canvas, RectF::new(x, cy, w, card3_h), pal);

    iy = cy + 12.0;
    let iw_idle = measure_segmented_width(canvas, &idle_opts);
    iy += paint_setting_row(
        canvas, ix, iy, inner_w, UiIcon::Scaling,
        if pal.is_light { RgbaColor::new(48, 209, 88, 0.12) } else { RgbaColor::rgb(20, 38, 29) },
        RgbaColor::rgb(48, 209, 88),
        if is_id { "Ukuran Idle" } else { "Idle Size" }, None, iw_idle, pal,
        |c, rx, mcy| { paint_segmented_control(c, rx, mcy, &idle_opts, tier_idx(ap.idle_size), Some(&["ap:idle_sz:0", "ap:idle_sz:1", "ap:idle_sz:2"]), hits); },
    ) + 6.0;

    let iw_tab = measure_segmented_width(canvas, &tab_opts);
    iy += paint_setting_row(
        canvas, ix, iy, inner_w, UiIcon::Layout,
        if pal.is_light { RgbaColor::new(100, 210, 255, 0.15) } else { RgbaColor::rgb(19, 38, 45) },
        if pal.is_light { RgbaColor::rgb(2, 132, 199) } else { RgbaColor::rgb(100, 210, 255) },
        if is_id { "Ukuran panel tab" } else { "Tab Panel Size" }, None, iw_tab, pal,
        |c, rx, mcy| { paint_segmented_control(c, rx, mcy, &tab_opts, tier_idx(ap.tab_size), Some(&["ap:tab_sz:0", "ap:tab_sz:1", "ap:tab_sz:2"]), hits); },
    ) + 6.0;

    let iw_font = measure_segmented_width(canvas, &font_opts);
    iy += paint_setting_row(
        canvas, ix, iy, inner_w, UiIcon::Type,
        if pal.is_light { RgbaColor::new(191, 90, 242, 0.12) } else { RgbaColor::rgb(44, 22, 38) },
        RgbaColor::rgb(191, 90, 242),
        if is_id { "Ukuran font" } else { "Font Size" }, None, iw_font, pal,
        |c, rx, mcy| { paint_segmented_control(c, rx, mcy, &font_opts, tier_idx(ap.font_size), Some(&["ap:font_sz:0", "ap:font_sz:1", "ap:font_sz:2"]), hits); },
    ) + 6.0;

    paint_setting_row(
        canvas, ix, iy, inner_w, UiIcon::Scaling,
        if pal.is_light { RgbaColor::new(139, 92, 246, 0.12) } else { RgbaColor::rgb(36, 28, 48) },
        if pal.is_light { RgbaColor::rgb(124, 58, 237) } else { RgbaColor::rgb(208, 188, 255) },
        if is_id { "Ikuti ukuran teks Windows" } else { "Follow Windows Text Size" },
        Some(follow_sub), 48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 48.0, mcy - 14.0, 48.0, 28.0);
            paint_ios_switch(c, sw, ap.follow_system_text_scale, false, false);
            hits.push(sw, HitAction::ContentAction("ap:follow_text_scale"), true);
        },
    );

    cy += card3_h + 20.0;

    // 4. Custom Colors & Motion
    cy += paint_section_label(
        canvas, x, cy, w,
        if is_id { "Warna Kustom & Animasi" } else { "Custom Colors & Motion" },
        pal,
    );
    let c1_sub = if is_id { "Kustomisasi warna permukaan notch dengan palet & template elegan" } else { "Personalize the notch surface color with custom tints & templates" };
    let c2_sub = if is_id { "Kustomisasi warna teks jam, tanggal, dan angka statistik idle" } else { "Personalize the color of clock, date, and stats text" };
    let anim_opts = ["Snappy", "Normal", "Bouncy"];
    let anim_w = measure_segmented_width(canvas, &anim_opts);
    let cr1_h = row_height_for_text(canvas, inner_w, Some(c1_sub), 48.0);
    let cr2_h = row_height_for_text(canvas, inner_w, Some(c2_sub), 48.0);
    let card4_h = 24.0 + cr1_h + 6.0 + cr2_h + 6.0 + 52.0;
    paint_card(canvas, RectF::new(x, cy, w, card4_h), pal);

    iy = cy + 12.0;
    iy += paint_setting_row(
        canvas, ix, iy, inner_w, UiIcon::Palette,
        if pal.is_light { RgbaColor::new(192, 132, 252, 0.15) } else { RgbaColor::rgb(36, 21, 56) },
        if pal.is_light { RgbaColor::rgb(147, 51, 234) } else { RgbaColor::rgb(192, 132, 252) },
        if is_id { "Warna Idle Kustom" } else { "Custom Idle Color" },
        Some(c1_sub), 48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 48.0, mcy - 14.0, 48.0, 28.0);
            paint_ios_switch(c, sw, ap.custom_idle_color_enabled, true, false);
            hits.push(sw, HitAction::ContentAction("ap:custom_idle_color"), true);
        },
    ) + 6.0;

    iy += paint_setting_row(
        canvas, ix, iy, inner_w, UiIcon::Type,
        if pal.is_light { RgbaColor::new(56, 189, 248, 0.15) } else { RgbaColor::rgb(18, 40, 58) },
        if pal.is_light { RgbaColor::rgb(2, 132, 199) } else { RgbaColor::rgb(56, 189, 248) },
        if is_id { "Warna Teks & Angka Idle" } else { "Custom Idle Text & Numbers Color" },
        Some(c2_sub), 48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 48.0, mcy - 14.0, 48.0, 28.0);
            paint_ios_switch(c, sw, ap.custom_idle_text_color_enabled, true, false);
            hits.push(sw, HitAction::ContentAction("ap:custom_idle_text_color"), true);
        },
    ) + 6.0;

    paint_setting_row(
        canvas, ix, iy, inner_w, UiIcon::Activity,
        if pal.is_light { RgbaColor::new(255, 159, 10, 0.15) } else { RgbaColor::rgb(44, 32, 16) },
        RgbaColor::rgb(255, 159, 10),
        if is_id { "Animasi" } else { "Animations" },
        None, anim_w, pal,
        |c, rx, mcy| {
            let idx = match ap.anim_speed {
                AnimSpeedMode::Snappy => 0,
                AnimSpeedMode::Smooth => 1,
                AnimSpeedMode::Bouncy => 2,
            };
            paint_segmented_control(c, rx, mcy, &anim_opts, idx, Some(&["ap:anim:snappy", "ap:anim:smooth", "ap:anim:bouncy"]), hits);
        },
    );

    cy += card4_h;
    cy - start_y
}

fn paint_monitor_selector(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
) -> f32 {
    let is_id = state.language == Language::Id;
    let badge = RectF::new(x + 14.0, y + 10.0, 32.0, 32.0);
    canvas.fill_rounded_rect(badge, 9.0, if pal.is_light { RgbaColor::new(56, 130, 246, 0.12) } else { RgbaColor::rgb(20, 35, 51) });
    draw_ui_icon(canvas, UiIcon::Monitor, badge.inset(7.0, 7.0), RgbaColor::rgb(56, 130, 246), 2.0);

    canvas.draw_text(
        RectF::new(badge.right() + 12.0, y + 10.0, 240.0, 16.0),
        if is_id { "Pilih Monitor" } else { "Display Monitor" },
        text_style(13.0, 600, pal.text_primary),
    );
    canvas.draw_text(
        RectF::new(badge.right() + 12.0, y + 28.0, 280.0, 14.0),
        if is_id { "Pilih monitor tempat Gili Notch ditampilkan" } else { "Select which display monitor hosts Gili Notch" },
        text_style(10.5, 400, pal.text_muted),
    );

    let rescan_lbl = if is_id { "Pindai Ulang Monitor" } else { "Rescan Displays" };
    let rw = canvas.measure_text(rescan_lbl, text_style(11.0, 500, pal.text_secondary), 150.0).width.ceil() + 34.0;
    let rbtn = RectF::new(x + w - 14.0 - rw, y + 14.0, rw, 24.0);
    canvas.fill_rounded_rect(rbtn, 6.0, pal.control_bg);
    draw_ui_icon(canvas, UiIcon::RefreshCw, RectF::new(rbtn.x + 8.0, rbtn.center_y() - 5.5, 11.0, 11.0), pal.text_secondary, 2.0);
    canvas.draw_text(RectF::new(rbtn.x + 25.0, rbtn.y, rw - 32.0, rbtn.h), rescan_lbl, text_style(11.0, 500, pal.text_secondary));

    let box_r = RectF::new(x + 14.0, y + 52.0, w - 28.0, 72.0);
    let bbg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.02) } else { RgbaColor::new(255, 255, 255, 0.03) };
    let bbd = if pal.is_light { RgbaColor::new(0, 0, 0, 0.10) } else { RgbaColor::new(255, 255, 255, 0.05) };
    canvas.fill_rounded_rect(box_r, 10.0, bbg);
    canvas.stroke_rounded_rect(box_r, 10.0, bbd, 1.0);

    let mon = state.appearance.monitors.first();
    let name = mon.map(|m| m.name.as_str()).unwrap_or("Display 1");
    let res = mon.map(|m| format!("({} × {})", m.width, m.height)).unwrap_or_else(|| "(1920 × 1080)".into());

    canvas.fill_circle(PointF::new(box_r.x + 16.0, box_r.y + 20.0), 4.0, RgbaColor::rgb(16, 185, 129));
    canvas.draw_text(RectF::new(box_r.x + 28.0, box_r.y + 12.0, 100.0, 16.0), name, text_style(12.0, 500, pal.text_primary));
    let nw = canvas.measure_text(name, text_style(12.0, 500, pal.text_primary), 120.0).width.ceil();
    canvas.draw_text(RectF::new(box_r.x + 34.0 + nw, box_r.y + 12.0, 120.0, 16.0), &res, text_style(10.5, 400, pal.text_secondary));

    let act = RectF::new(box_r.right() - 64.0, box_r.y + 11.0, 52.0, 18.0);
    canvas.fill_rounded_rect(act, 4.0, RgbaColor::new(16, 185, 129, 0.10));
    draw_check_icon(canvas, RectF::new(act.x + 6.0, act.center_y() - 5.5, 11.0, 11.0), RgbaColor::rgb(16, 185, 129));
    canvas.draw_text(RectF::new(act.x + 20.0, act.y, 30.0, act.h), "Aktif", text_style(10.0, 600, RgbaColor::rgb(16, 185, 129)));

    let note = if is_id {
        "1 monitor terdeteksi. Hubungkan monitor tambahan untuk memindahkan posisi notch antar layar."
    } else {
        "1 display detected. Connect an external monitor to enable multi-screen switching."
    };
    let mut nst = text_style(10.5, 400, pal.text_muted);
    nst.no_wrap = false;
    nst.valign = gili_native_gfx::geometry::VAlign::Top;
    canvas.draw_text(RectF::new(box_r.x + 12.0, box_r.y + 34.0, box_r.w - 24.0, 32.0), note, nst);

    140.0
}

#[allow(clippy::too_many_arguments)]
fn paint_transparency_section(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    preset_opts: &[&str],
    _preset_w: f32,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let ap = &state.appearance;

    let badge = RectF::new(x + 14.0, y + 8.0, 32.0, 32.0);
    canvas.fill_rounded_rect(badge, 9.0, if pal.is_light { RgbaColor::new(10, 132, 255, 0.12) } else { RgbaColor::rgb(20, 35, 51) });
    draw_ui_icon(canvas, UiIcon::Layers, badge.inset(7.0, 7.0), RgbaColor::rgb(56, 130, 246), 2.0);

    canvas.draw_text(
        RectF::new(badge.right() + 12.0, y + 8.0, 180.0, 16.0),
        if is_id { "Transparansi" } else { "Transparency" },
        text_style(13.0, 600, pal.text_primary),
    );
    canvas.draw_text_ellipsis(
        RectF::new(badge.right() + 12.0, y + 26.0, w - 260.0, 14.0),
        if is_id { "Pilih preset atau atur transparansi & keburaman" } else { "Choose a preset or customize transparency & blur" },
        text_style(10.5, 400, pal.text_muted),
    );

    let preset_idx = if ap.opacity >= 0.96 && ap.blur <= 2 { 0 } else if ap.blur >= 40 { 1 } else { 2 };
    paint_segmented_control(canvas, x + w - 14.0, y + 24.0, preset_opts, preset_idx, Some(&["ap:preset:solid", "ap:preset:liquid", "ap:preset:glass"]), hits);

    // Bottom custom slider card
    let bx = x + 14.0;
    let bw = w - 28.0;
    let by = y + 50.0;
    let bh = 172.0;
    let box_r = RectF::new(bx, by, bw, bh);
    let box_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.03) } else { RgbaColor::new(12, 12, 16, 0.80) };
    let box_bd = if pal.is_light { RgbaColor::new(0, 0, 0, 0.07) } else { RgbaColor::new(255, 255, 255, 0.06) };
    canvas.fill_rounded_rect(box_r, 12.0, box_bg);
    canvas.stroke_rounded_rect(box_r, 12.0, box_bd, 1.0);

    let px = bx + 10.0;
    let pw = bw - 20.0;
    let pct = ((1.0 - ap.opacity).clamp(0.0, 0.85) * 100.0).round() as i32;

    // Slider 1: Transparency Level
    draw_ui_icon(canvas, UiIcon::Droplets, RectF::new(px, by + 11.0, 12.5, 12.5), RgbaColor::rgb(48, 209, 88), 2.0);
    canvas.draw_text(
        RectF::new(px + 18.0, by + 9.0, 160.0, 16.0),
        if is_id { "Tingkat Transparansi" } else { "Transparency Level" },
        text_style(11.5, 500, pal.text_primary),
    );
    let mut vst = text_style(11.0, 600, pal.text_primary);
    vst.family = gili_native_gfx::geometry::FontFamilyKind::Mono;
    vst.align = TextAlign::Right;
    canvas.draw_text(RectF::new(px + pw - 50.0, by + 9.0, 50.0, 16.0), &format!("{pct}%"), vst);

    canvas.draw_text(RectF::new(px, by + 29.0, 36.0, 14.0), if is_id { "Pekat" } else { "Solid" }, text_style(9.5, 400, pal.text_muted));
    let mut cst = text_style(9.5, 400, pal.text_muted);
    cst.align = TextAlign::Right;
    canvas.draw_text(RectF::new(px + pw - 40.0, by + 29.0, 40.0, 14.0), if is_id { "Bening" } else { "Clear" }, cst);
    let track_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.10) } else { RgbaColor::rgb(30, 30, 37) };
    let op_sr = RectF::new(px + 46.0, by + 28.0, pw - 96.0, 16.0);
    paint_slider(canvas, op_sr, pct as f32 / 85.0, track_bg, RgbaColor::rgb(48, 209, 88));
    hits.push(op_sr, HitAction::Slider("ap:opacity"), true);

    // Divider + Slider 2: Blur Level
    let s2y = by + 56.0;
    canvas.fill_rect(RectF::new(px, s2y, pw, 1.0), pal.border);
    draw_ui_icon(canvas, UiIcon::Blend, RectF::new(px, s2y + 10.0, 12.5, 12.5), RgbaColor::rgb(56, 130, 246), 2.0);
    canvas.draw_text(
        RectF::new(px + 18.0, s2y + 8.0, 160.0, 16.0),
        if is_id { "Tingkat Blur" } else { "Blur Level" },
        text_style(11.5, 500, pal.text_primary),
    );
    canvas.draw_text(RectF::new(px + pw - 50.0, s2y + 8.0, 50.0, 16.0), &format!("{}%", ap.blur), vst);
    canvas.draw_text(RectF::new(px, s2y + 28.0, 36.0, 14.0), "0", text_style(9.5, 400, pal.text_muted));
    canvas.draw_text(RectF::new(px + pw - 40.0, s2y + 28.0, 40.0, 14.0), "100%", cst);
    let blur_sr = RectF::new(px + 46.0, s2y + 27.0, pw - 96.0, 16.0);
    paint_slider(canvas, blur_sr, ap.blur as f32 / 100.0, track_bg, RgbaColor::rgb(56, 130, 246));
    hits.push(blur_sr, HitAction::Slider("ap:blur"), true);

    // Divider + Row 3: Preview Tab on Notch
    let r3y = s2y + 56.0;
    canvas.fill_rect(RectF::new(px, r3y, pw, 1.0), pal.border);
    draw_ui_icon(canvas, UiIcon::Eye, RectF::new(px, r3y + 17.5, 12.5, 12.5), RgbaColor::rgb(56, 130, 246), 2.0);
    canvas.draw_text(
        RectF::new(px + 18.0, r3y + 14.0, 160.0, 20.0),
        if is_id { "Pratinjau Tab di Notch" } else { "Preview Tab on Notch" },
        text_style(11.0, 500, pal.text_primary),
    );

    let mut brx = px + pw;
    let btns = [
        (if is_id { "Musik" } else { "Music" }, UiIcon::Music, RgbaColor::rgb(252, 60, 68)),
        (if is_id { "Monitor" } else { "Monitor" }, UiIcon::Activity, RgbaColor::rgb(255, 159, 10)),
        (if is_id { "Buka Tab (Control Center)" } else { "Open Tab (Control Center)" }, UiIcon::SlidersHorizontal, RgbaColor::rgb(56, 130, 246)),
    ];
    for (lbl, icon, ic) in btns {
        let tw = canvas.measure_text(lbl, text_style(11.0, 500, pal.text_primary), 200.0).width.ceil();
        let btn_w = tw + 36.0;
        let brect = RectF::new(brx - btn_w, r3y + 12.0, btn_w, 24.0);
        let bbg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.05) } else { RgbaColor::new(255, 255, 255, 0.07) };
        let bbd = if pal.is_light { RgbaColor::new(0, 0, 0, 0.10) } else { RgbaColor::new(255, 255, 255, 0.10) };
        canvas.fill_rounded_rect(brect, 7.0, bbg);
        canvas.stroke_rounded_rect(brect, 7.0, bbd, 1.0);
        draw_ui_icon(canvas, icon, RectF::new(brect.x + 8.0, brect.center_y() - 5.5, 11.0, 11.0), ic, 2.0);
        canvas.draw_text(RectF::new(brect.x + 24.0, brect.y, tw + 4.0, brect.h), lbl, text_style(11.0, 500, pal.text_primary));
        brx -= btn_w + 6.0;
    }

    48.0 + bh + 12.0
}
