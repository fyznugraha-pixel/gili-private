use crate::controls::{
    paint_card, paint_ios_switch, paint_pill_button, paint_setting_row, paint_slider, text_style,
    SettingsPalette,
};
use crate::icons::{draw_check_icon, draw_ui_icon, UiIcon};
use crate::model::{HitAction, Language, SettingsHitMap, SettingsWindowState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF, TextAlign};
use gili_taskbar::model::{
    NavbarBackground, NavbarIconSpacing, NavbarIconTheme, NavbarPosition, NavbarShape, NavbarStyle,
};

fn paint_pro_tag(canvas: &mut GfxCanvas<'_>, x: f32, y: f32) {
    let r = RectF::new(x, y, 36.0, 18.0);
    canvas.fill_rounded_rect(r, 9.0, RgbaColor::new(56, 130, 246, 0.20));
    let mut st = text_style(9.5, 700, RgbaColor::rgb(96, 165, 250));
    st.align = TextAlign::Center;
    canvas.draw_text(r, "PRO", st);
}

fn core_module_label(id: &str, is_id: bool) -> (&'static str, &'static str, &'static str) {
    match id {
        "startSearch" => (
            if is_id { "Start & Pencarian" } else { "Start & Search" },
            if is_id { "Tombol Windows dan pencarian" } else { "Windows button and search" },
            "tb:mod:startSearch",
        ),
        "pinnedApps" => (
            if is_id { "Aplikasi Disematkan" } else { "Pinned Apps" },
            if is_id { "Aplikasi favorit di taskbar" } else { "Apps you keep on the bar" },
            "tb:mod:pinnedApps",
        ),
        "runningApps" => (
            if is_id { "Aplikasi Berjalan" } else { "Running Apps" },
            if is_id { "Jendela aplikasi yang terbuka" } else { "Open app windows on taskbar" },
            "tb:mod:runningApps",
        ),
        "hiddenTray" => (
            if is_id { "Tray Tersembunyi" } else { "Hidden Tray" },
            if is_id { "Ikon tray tersembunyi di popup" } else { "Collapsed background tray icons" },
            "tb:mod:hiddenTray",
        ),
        "systemIcons" => (
            if is_id { "Ikon Sistem" } else { "System Icons" },
            if is_id { "Wi-Fi, suara & daya" } else { "Wi-Fi, volume & power" },
            "tb:mod:systemIcons",
        ),
        "notifications" => (
            if is_id { "Notifikasi" } else { "Notifications" },
            if is_id { "Pusat notifikasi & kalender" } else { "Notification center & calendar" },
            "tb:mod:notifications",
        ),
        _ => (
            if is_id { "Jam & Tanggal" } else { "Clock & Date" },
            if is_id { "Jam & kalender ringkas" } else { "Compact clock & date" },
            "tb:mod:clockDate",
        ),
    }
}

fn paint_card_header(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    icon: UiIcon,
    icon_bg: RgbaColor,
    icon_fg: RgbaColor,
    title: &str,
    sub: &str,
    pal: &SettingsPalette,
) -> f32 {
    let badge = RectF::new(x, y, 32.0, 32.0);
    canvas.fill_rounded_rect(badge, 9.0, icon_bg);
    draw_ui_icon(canvas, icon, badge.inset(7.5, 7.5), icon_fg, 2.0);
    canvas.draw_text(RectF::new(badge.right() + 10.0, y, w - 50.0, 16.0), title, text_style(13.0, 700, pal.text_primary));
    canvas.draw_text_ellipsis(RectF::new(badge.right() + 10.0, y + 17.0, w - 50.0, 15.0), sub, text_style(11.0, 400, pal.text_secondary));
    36.0
}

pub fn paint_shape_card(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let nb = &state.taskbar.navbar;
    let start_y = y;
    let mut cy = y;

    // 1. Standalone Enable Gili Taskbar Card (76px tall)
    let en_h = 76.0;
    paint_card(canvas, RectF::new(x, cy, w, en_h), pal);
    let _ = paint_setting_row(
        canvas, x + 10.0, cy + 10.0, w - 20.0,
        UiIcon::Shield,
        RgbaColor::new(56, 130, 246, 0.14),
        RgbaColor::rgb(96, 165, 250),
        if is_id { "Aktifkan Gili Taskbar" } else { "Enable Gili Taskbar" },
        Some(if is_id { "Aktifkan lisensi Taskbar Pro dari Microsoft Store untuk menjalankan dock" } else { "Activate Taskbar Pro license from Microsoft Store to run the live dock" }),
        96.0, pal,
        |c, rx, mcy| {
            paint_pro_tag(c, rx - 88.0, mcy - 9.0);
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, !state.is_taskbar_pro_locked && nb.enabled, true, state.is_taskbar_pro_locked);
            let act = if state.is_taskbar_pro_locked { "pro:buy" } else { "tb:toggle" };
            hits.push(sw, HitAction::ContentAction(act), true);
        },
    );
    cy += en_h + 16.0;

    // 2. Dock Shape Card (~486px matching WebView2 2x2 sliders + spacing card)
    let card_h = 486.0;
    paint_card(canvas, RectF::new(x, cy, w, card_h), pal);

    let ix = x + 18.0;
    let inner_w = w - 36.0;
    canvas.draw_text(RectF::new(ix, cy + 16.0, inner_w, 18.0), if is_id { "Bentuk Dock" } else { "Dock Shape" }, text_style(13.0, 700, pal.text_primary));
    let mut iy = cy + 44.0;

    let gap = 10.0;
    let cw = (inner_w - gap) * 0.5;
    for (idx, (shape, title, act)) in [
        (NavbarShape::Anchored, "Anchored", "tb:shape:anchored"),
        (NavbarShape::Floating, "Floating", "tb:shape:floating"),
    ].into_iter().enumerate() {
        let bx = ix + idx as f32 * (cw + gap);
        let br = RectF::new(bx, iy, cw, 118.0);
        let selected = nb.shape == shape;
        canvas.fill_rounded_rect(br, 12.0, if selected { RgbaColor::new(56, 130, 246, 0.10) } else { pal.control_bg });
        canvas.stroke_rounded_rect(br, 12.0, if selected { RgbaColor::rgb(56, 130, 246) } else { pal.border }, if selected { 1.5 } else { 1.0 });

        let box_r = RectF::new(bx + 18.0, iy + 14.0, cw - 36.0, 62.0);
        canvas.fill_rounded_rect(box_r, 8.0, RgbaColor::rgb(11, 13, 19));
        let dock_bar = if shape == NavbarShape::Anchored {
            RectF::new(box_r.x + 2.0, box_r.bottom() - 12.0, box_r.w - 4.0, 10.0)
        } else {
            RectF::new(box_r.center_x() - 52.0, box_r.bottom() - 16.0, 104.0, 11.0)
        };
        canvas.fill_rounded_rect(dock_bar, if shape == NavbarShape::Anchored { 2.0 } else { 5.5 }, RgbaColor::new(255, 255, 255, 0.14));
        for d in 0..4 {
            let dot_x = dock_bar.center_x() - 12.0 + d as f32 * 8.0;
            canvas.fill_circle(PointF::new(dot_x, dock_bar.center_y()), 2.0, RgbaColor::WHITE);
        }

        let mut tst = text_style(12.0, 600, if selected { RgbaColor::rgb(96, 165, 250) } else { pal.text_primary });
        tst.align = TextAlign::Center;
        canvas.draw_text(RectF::new(bx, iy + 88.0, cw, 18.0), title, tst);
        hits.push(br, HitAction::ContentAction(act), true);
    }
    iy += 134.0;

    // 2x2 Slider boxes (Corner Radius | Distance from Edge, Taskbar Height | App Icon Size)
    let sl_box_w = (inner_w - 10.0) * 0.5;
    let sl_box_h = 80.0;
    let sliders = [
        (if is_id { "Lengkungan Sudut" } else { "Corner Radius" }, format!("{}px", nb.corner_radius as i32), nb.corner_radius / 24.0, "tb:radius"),
        (if is_id { "Jarak dari Tepi" } else { "Distance from Edge" }, format!("{}px", nb.distance_from_edge as i32), nb.distance_from_edge / 32.0, "tb:edge"),
        (if is_id { "Tinggi Taskbar" } else { "Taskbar Height" }, format!("{}px", nb.taskbar_height as i32), (nb.taskbar_height - 36.0) / 28.0, "tb:height"),
        (if is_id { "Ukuran Ikon" } else { "App Icon Size" }, format!("{}px", nb.icon_size as i32), (nb.icon_size - 24.0) / 32.0, "tb:iconsize"),
    ];
    for (idx, (lbl, val, ratio, act)) in sliders.into_iter().enumerate() {
        let col = (idx % 2) as f32;
        let row = (idx / 2) as f32;
        let bx = ix + col * (sl_box_w + 10.0);
        let by = iy + row * (sl_box_h + 12.0);
        let br = RectF::new(bx, by, sl_box_w, sl_box_h);
        canvas.fill_rounded_rect(br, 12.0, RgbaColor::new(255, 255, 255, 0.03));
        canvas.stroke_rounded_rect(br, 12.0, pal.border, 1.0);
        canvas.draw_text(RectF::new(bx + 12.0, by + 12.0, sl_box_w - 64.0, 16.0), lbl, text_style(11.5, 600, pal.text_primary));
        let mut vst = text_style(11.5, 600, RgbaColor::rgb(96, 165, 250));
        vst.align = TextAlign::Right;
        canvas.draw_text(RectF::new(bx + sl_box_w - 58.0, by + 12.0, 46.0, 16.0), &val, vst);
        let sr = RectF::new(bx + 12.0, by + 40.0, sl_box_w - 24.0, 14.0);
        paint_slider(canvas, sr, ratio, pal.control_bg, RgbaColor::rgb(10, 132, 255));
        hits.push(sr, HitAction::Slider(act), true);
    }
    iy += 188.0;

    // Full-width Icon Spacing card box
    let sp_outer = RectF::new(ix, iy, inner_w, 90.0);
    canvas.fill_rounded_rect(sp_outer, 12.0, RgbaColor::new(255, 255, 255, 0.025));
    canvas.stroke_rounded_rect(sp_outer, 12.0, pal.border, 1.0);
    canvas.draw_text(RectF::new(ix + 12.0, iy + 12.0, inner_w - 24.0, 15.0), if is_id { "Jarak Antar Ikon" } else { "Icon Spacing" }, text_style(11.5, 600, pal.text_secondary));
    let seg_bar = RectF::new(ix + 12.0, iy + 36.0, inner_w - 24.0, 32.0);
    canvas.fill_rounded_rect(seg_bar, 8.0, pal.control_bg);
    let sp_bw = (seg_bar.w - 4.0) / 3.0;
    for (idx, (sp, lbl, act)) in [
        (NavbarIconSpacing::Tight, if is_id { "Rapat" } else { "Tight" }, "tb:sp:tight"),
        (NavbarIconSpacing::Normal, "Normal", "tb:sp:normal"),
        (NavbarIconSpacing::Roomy, if is_id { "Lega" } else { "Roomy" }, "tb:sp:roomy"),
    ].into_iter().enumerate() {
        let br = RectF::new(seg_bar.x + 2.0 + idx as f32 * sp_bw, seg_bar.y + 2.0, sp_bw, 28.0);
        let active = nb.icon_spacing == sp;
        if active {
            canvas.fill_rounded_rect(br, 6.0, RgbaColor::rgb(10, 132, 255));
        }
        let mut st = text_style(11.5, 600, if active { RgbaColor::WHITE } else { pal.text_secondary });
        st.align = TextAlign::Center;
        canvas.draw_text(br, lbl, st);
        hits.push(br, HitAction::ContentAction(act), true);
    }

    cy += card_h + 16.0;
    cy - start_y
}

pub fn paint_position_card(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let card_h = 266.0;
    paint_card(canvas, RectF::new(x, y, w, card_h), pal);

    let ix = x + 18.0;
    let iw = w - 36.0;
    let mut iy = y + 18.0;
    iy += paint_card_header(
        canvas, ix, iy, iw,
        UiIcon::Monitor, RgbaColor::new(56, 130, 246, 0.14), RgbaColor::rgb(96, 165, 250),
        if is_id { "Posisi Layar Dock" } else { "Dock Screen Position" },
        if is_id { "Pilih sisi layar tempat taskbar berada" } else { "Choose which edge of the screen the taskbar sits on" },
        pal,
    ) + 14.0;

    canvas.draw_text(RectF::new(ix, iy, iw, 14.0), if is_id { "Tepi Layar" } else { "Screen Edge" }, text_style(11.0, 600, pal.text_secondary));
    iy += 20.0;

    let gap = 8.0;
    let bw = (iw - gap * 3.0) / 4.0;
    for (idx, (p, lbl, act)) in [
        (NavbarPosition::Bottom, if is_id { "↓ Bawah" } else { "↓ Bottom" }, "tb:pos:bottom"),
        (NavbarPosition::Top, if is_id { "↑ Atas" } else { "↑ Top" }, "tb:pos:top"),
        (NavbarPosition::Left, if is_id { "← Kiri" } else { "← Left" }, "tb:pos:left"),
        (NavbarPosition::Right, if is_id { "→ Kanan" } else { "→ Right" }, "tb:pos:right"),
    ].into_iter().enumerate() {
        let br = RectF::new(ix + idx as f32 * (bw + gap), iy, bw, 36.0);
        let active = state.taskbar.navbar.position == p;
        canvas.fill_rounded_rect(br, 9.0, if active { RgbaColor::rgb(10, 132, 255) } else { pal.control_bg });
        canvas.stroke_rounded_rect(br, 9.0, if active { RgbaColor::rgb(56, 152, 255) } else { pal.border }, 1.0);
        let mut st = text_style(11.5, 600, if active { RgbaColor::WHITE } else { pal.text_secondary });
        st.align = TextAlign::Center;
        canvas.draw_text(br, lbl, st);
        hits.push(br, HitAction::ContentAction(act), true);
    }
    iy += 50.0;

    // Embedded Display Monitor Box matching MonitorSelector
    let mon_box = RectF::new(ix, iy, iw, 114.0);
    canvas.fill_rounded_rect(mon_box, 12.0, RgbaColor::new(255, 255, 255, 0.025));
    canvas.stroke_rounded_rect(mon_box, 12.0, pal.border, 1.0);
    let _ = paint_card_header(
        canvas, ix + 12.0, iy + 14.0, iw - 140.0,
        UiIcon::Monitor, RgbaColor::new(56, 130, 246, 0.14), RgbaColor::rgb(96, 165, 250),
        if is_id { "Monitor Tampilan" } else { "Display Monitor" },
        if is_id { "Pilih monitor yang menampilkan taskbar" } else { "Select which display monitor hosts Gili Notch" },
        pal,
    );
    let rescan = paint_pill_button(
        canvas, ix + iw - 12.0, iy + 28.0,
        if is_id { "↻ Pindai Ulang" } else { "↻ Rescan Displays" },
        pal.control_bg, pal.text_secondary, Some(pal.border),
    );
    hits.push(rescan, HitAction::ContentAction("tb:monitor"), true);

    let mon_item = RectF::new(ix + 12.0, iy + 58.0, iw - 24.0, 44.0);
    canvas.fill_rounded_rect(mon_item, 9.0, RgbaColor::new(255, 255, 255, 0.03));
    canvas.stroke_rounded_rect(mon_item, 9.0, pal.border, 1.0);
    canvas.draw_text(RectF::new(mon_item.x + 12.0, mon_item.y + 6.0, mon_item.w - 90.0, 16.0), "• Display 1  (1920 × 1080)", text_style(11.5, 600, pal.text_primary));
    canvas.draw_text(RectF::new(mon_item.x + 12.0, mon_item.y + 23.0, mon_item.w - 90.0, 14.0), "1 display detected. Connect an external monitor to enable multi-screen switching.", text_style(10.0, 400, pal.text_secondary));
    canvas.draw_text(RectF::new(mon_item.right() - 62.0, mon_item.y + 6.0, 52.0, 16.0), if is_id { "✓ Aktif" } else { "✓ Active" }, text_style(11.0, 600, RgbaColor::rgb(52, 211, 153)));

    card_h + 16.0
}

pub fn paint_modules_order_card(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let mods = &state.taskbar.navbar.modules;
    let row_h = 76.0;
    let gap = 8.0;
    let card_h = 78.0 + mods.len() as f32 * (row_h + gap) + 60.0;
    paint_card(canvas, RectF::new(x, y, w, card_h), pal);

    let ix = x + 16.0;
    let iw = w - 32.0;
    let mut ry = y + 16.0;
    let _ = paint_card_header(
        canvas, ix, ry, iw - 120.0,
        UiIcon::Layers, RgbaColor::new(56, 130, 246, 0.14), RgbaColor::rgb(96, 165, 250),
        if is_id { "Modul & Urutan" } else { "Modules & Order" },
        if is_id { "Tarik untuk mengubah urutan modul taskbar" } else { "Drag & drop to reorder modules. Dock width adjusts automatically." },
        pal,
    );
    let top_add = paint_pill_button(
        canvas, ix + iw, ry + 16.0,
        if is_id { "+ Tambah modul" } else { "+ Add module" },
        RgbaColor::rgb(10, 132, 255), RgbaColor::WHITE, None,
    );
    hits.push(top_add, HitAction::ContentAction("tb:add_module"), true);
    ry += 50.0;

    for m in mods {
        let (title, desc, act) = core_module_label(&m.id, is_id);
        let r = RectF::new(ix, ry, iw, row_h);
        canvas.fill_rounded_rect(r, 12.0, if pal.is_light { RgbaColor::new(0, 0, 0, 0.025) } else { RgbaColor::rgb(24, 25, 32) });
        canvas.stroke_rounded_rect(r, 12.0, pal.border, 1.0);

        draw_ui_icon(canvas, UiIcon::GripVertical, RectF::new(r.x + 10.0, r.center_y() - 7.5, 15.0, 15.0), pal.text_muted, 1.8);
        let tile = RectF::new(r.x + 32.0, r.center_y() - 17.0, 34.0, 34.0);
        canvas.fill_rounded_rect(tile, 10.0, RgbaColor::new(56, 130, 246, 0.15));
        draw_ui_icon(canvas, UiIcon::LayoutDashboard, tile.inset(8.0, 8.0), RgbaColor::rgb(56, 130, 246), 1.9);

        let tx = tile.right() + 12.0;
        let tw = (r.right() - 134.0 - tx).max(60.0);
        canvas.draw_text_ellipsis(RectF::new(tx, ry + 11.0, tw, 17.0), title, text_style(13.0, 600, pal.text_primary));
        canvas.draw_text_ellipsis(RectF::new(tx, ry + 29.0, tw, 15.0), desc, text_style(11.0, 400, pal.text_secondary));

        let grp_r = RectF::new(r.right() - 120.0, r.center_y() - 13.0, 60.0, 26.0);
        canvas.fill_rounded_rect(grp_r, 8.0, RgbaColor::new(56, 130, 246, 0.14));
        canvas.stroke_rounded_rect(grp_r, 8.0, RgbaColor::new(56, 130, 246, 0.25), 1.0);
        let mut gst = text_style(11.0, 600, RgbaColor::rgb(141, 184, 255));
        gst.align = TextAlign::Center;
        canvas.draw_text(grp_r, &format!("Group {}", m.group), gst);

        let sw = RectF::new(r.right() - 50.0, r.center_y() - 12.0, 40.0, 24.0);
        paint_ios_switch(canvas, sw, m.enabled, true, false);
        hits.push(sw, HitAction::ContentAction(act), true);
        ry += row_h + gap;
    }

    let add_r = RectF::new(ix, ry + 2.0, iw, 40.0);
    canvas.stroke_rounded_rect(add_r, 11.0, pal.border, 1.0);
    let mut add_st = text_style(12.5, 600, pal.text_secondary);
    add_st.align = TextAlign::Center;
    canvas.draw_text(add_r, if is_id { "+ Tambah modul" } else { "+ Add module" }, add_st);
    hits.push(add_r, HitAction::ContentAction("tb:add_module"), true);

    card_h + 14.0
}

pub fn paint_look_card(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let nb = &state.taskbar.navbar;
    let card_h = 434.0;
    paint_card(canvas, RectF::new(x, y, w, card_h), pal);

    let ix = x + 16.0;
    let iw = w - 32.0;
    let mut iy = y + 16.0;
    iy += paint_card_header(
        canvas, ix, iy, iw,
        UiIcon::Palette, RgbaColor::new(168, 85, 247, 0.14), RgbaColor::rgb(192, 132, 252),
        if is_id { "Tampilan & Gaya" } else { "Appearance & Style" },
        if is_id { "Sesuaikan bahan permukaan, latar belakang, aksen & opasitas" } else { "Customize dock surface material, background color, accent & opacity" },
        pal,
    ) + 12.0;

    // 1. Surface Material Style (3-column option cards)
    canvas.draw_text(RectF::new(ix, iy, iw, 15.0), if is_id { "Gaya Material Permukaan" } else { "Surface Material Style" }, text_style(11.5, 600, pal.text_secondary));
    iy += 20.0;
    let gap = 8.0;
    let cw = (iw - gap * 2.0) / 3.0;
    for (idx, (st_kind, title, desc, act)) in [
        (NavbarStyle::Solid, "Solid", "Solid surface, power-efficient & crisp", "tb:st:solid"),
        (NavbarStyle::Liquid, "Liquid", "Real-time frosted acrylic glass with grain", "tb:st:liquid"),
        (NavbarStyle::FollowNotch, "Follow Notch", "Automatically matches Notch idle color", "tb:st:follow"),
    ].into_iter().enumerate() {
        let bx = ix + idx as f32 * (cw + gap);
        let br = RectF::new(bx, iy, cw, 64.0);
        let active = nb.style == st_kind;
        canvas.fill_rounded_rect(br, 10.0, if active { RgbaColor::new(56, 130, 246, 0.10) } else { pal.control_bg });
        canvas.stroke_rounded_rect(br, 10.0, if active { RgbaColor::rgb(56, 130, 246) } else { pal.border }, if active { 1.5 } else { 1.0 });
        canvas.draw_text(RectF::new(bx + 10.0, iy + 8.0, cw - 20.0, 16.0), title, text_style(12.0, 600, pal.text_primary));
        let mut dst = text_style(10.0, 400, pal.text_secondary);
        dst.no_wrap = false;
        dst.valign = gili_native_gfx::geometry::VAlign::Top;
        canvas.draw_text(RectF::new(bx + 10.0, iy + 27.0, cw - 20.0, 32.0), desc, dst);
        hits.push(br, HitAction::ContentAction(act), true);
    }
    iy += 76.0;

    // 2. Dock Background Color (3-column option cards)
    canvas.draw_text(RectF::new(ix, iy, iw, 15.0), if is_id { "Warna Latar Dock" } else { "Dock Background Color" }, text_style(11.5, 600, pal.text_secondary));
    iy += 20.0;
    for (idx, (bg_kind, title, desc, act)) in [
        (NavbarBackground::Black, "True Black", "Pure OLED black (#000000)", "tb:bg:black"),
        (NavbarBackground::FollowNotch, "Follow Notch", "Locked to Notch idle color", "tb:bg:follow"),
        (NavbarBackground::Custom, "Custom Color", "Choose custom background color", "tb:bg:custom"),
    ].into_iter().enumerate() {
        let bx = ix + idx as f32 * (cw + gap);
        let br = RectF::new(bx, iy, cw, 58.0);
        let active = nb.background == bg_kind;
        canvas.fill_rounded_rect(br, 10.0, if active { RgbaColor::new(56, 130, 246, 0.10) } else { pal.control_bg });
        canvas.stroke_rounded_rect(br, 10.0, if active { RgbaColor::rgb(56, 130, 246) } else { pal.border }, if active { 1.5 } else { 1.0 });
        canvas.draw_text(RectF::new(bx + 10.0, iy + 8.0, cw - 20.0, 16.0), title, text_style(12.0, 600, if active { RgbaColor::rgb(96, 165, 250) } else { pal.text_primary }));
        let mut dst = text_style(10.0, 400, pal.text_secondary);
        dst.no_wrap = false;
        dst.valign = gili_native_gfx::geometry::VAlign::Top;
        canvas.draw_text(RectF::new(bx + 10.0, iy + 26.0, cw - 20.0, 28.0), desc, dst);
        hits.push(br, HitAction::ContentAction(act), true);
    }
    iy += 72.0;

    // 3. Accent Color dots + Sapphire Blue badge + Active info strip
    canvas.draw_text(RectF::new(ix, iy, iw - 120.0, 16.0), "Accent Color (Active App Dots & Highlights)", text_style(11.5, 600, pal.text_secondary));
    let badge = RectF::new(ix + iw - 102.0, iy - 1.0, 102.0, 20.0);
    canvas.fill_rounded_rect(badge, 10.0, RgbaColor::new(56, 130, 246, 0.14));
    canvas.stroke_rounded_rect(badge, 10.0, RgbaColor::new(56, 130, 246, 0.25), 1.0);
    canvas.fill_circle(PointF::new(badge.x + 12.0, badge.center_y()), 3.5, RgbaColor::rgb(56, 130, 246));
    canvas.draw_text(RectF::new(badge.x + 20.0, badge.y, 78.0, 20.0), "Sapphire Blue", text_style(10.0, 600, RgbaColor::rgb(147, 197, 253)));

    iy += 24.0;
    let accents = [
        ("#3882F6", RgbaColor::rgb(56, 130, 246), "tb:acc:0"),
        ("#14b8a6", RgbaColor::rgb(20, 184, 166), "tb:acc:1"),
        ("#a855f7", RgbaColor::rgb(168, 85, 247), "tb:acc:2"),
        ("#f43f5e", RgbaColor::rgb(244, 63, 94), "tb:acc:3"),
        ("#f59e0b", RgbaColor::rgb(245, 158, 11), "tb:acc:4"),
        ("#22c55e", RgbaColor::rgb(34, 197, 94), "tb:acc:5"),
    ];
    let mut ax = ix;
    for (hex, col, act) in accents {
        let dot = RectF::new(ax, iy, 28.0, 28.0);
        let center = PointF::new(dot.center_x(), dot.center_y());
        canvas.fill_circle(center, 12.0, col);
        if nb.accent.eq_ignore_ascii_case(hex) {
            canvas.stroke_circle(center, 14.0, RgbaColor::WHITE, 1.5);
            draw_check_icon(canvas, dot.inset(7.5, 7.5), RgbaColor::WHITE);
        }
        hits.push(dot, HitAction::ContentAction(act), true);
        ax += 36.0;
    }

    iy += 38.0;
    let info_r = RectF::new(ix, iy, iw, 34.0);
    canvas.fill_rounded_rect(info_r, 9.0, RgbaColor::new(255, 255, 255, 0.03));
    canvas.stroke_rounded_rect(info_r, 9.0, pal.border, 1.0);
    canvas.fill_circle(PointF::new(info_r.x + 12.0, info_r.center_y()), 3.5, RgbaColor::rgb(56, 130, 246));
    canvas.draw_text_ellipsis(RectF::new(info_r.x + 22.0, info_r.y, iw - 86.0, 34.0), "Dock highlights, active app indicators, control center buttons & sliders", text_style(10.5, 500, pal.text_secondary));
    let act_p = RectF::new(info_r.right() - 56.0, info_r.center_y() - 10.0, 48.0, 20.0);
    canvas.fill_rounded_rect(act_p, 6.0, RgbaColor::new(56, 130, 246, 0.16));
    let mut ast = text_style(10.0, 600, RgbaColor::rgb(96, 165, 250));
    ast.align = TextAlign::Center;
    canvas.draw_text(act_p, "Active", ast);

    iy += 46.0;
    canvas.draw_text(RectF::new(ix, iy, 160.0, 16.0), if is_id { "Opasitas Permukaan" } else { "Surface Opacity" }, text_style(11.5, 600, pal.text_secondary));
    let mut ost = text_style(11.5, 600, RgbaColor::rgb(96, 165, 250));
    ost.align = TextAlign::Right;
    canvas.draw_text(RectF::new(ix + iw - 60.0, iy, 60.0, 16.0), &format!("{}%", nb.opacity as i32), ost);
    let sr = RectF::new(ix, iy + 20.0, iw, 14.0);
    paint_slider(canvas, sr, (nb.opacity - 15.0) / 85.0, pal.control_bg, RgbaColor::rgb(10, 132, 255));
    hits.push(sr, HitAction::Slider("tb:opacity"), true);

    card_h + 14.0
}

pub fn paint_icon_theme_card(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let themes = [
        (NavbarIconTheme::Fluent, "Modern Fluent", "Gili Default", "tb:theme:fluent"),
        (NavbarIconTheme::Windows, "Native Windows", "System Native", "tb:theme:windows"),
        (NavbarIconTheme::Ios, "macOS Sequoia Style", "macOS Sequoia", "tb:theme:ios"),
        (NavbarIconTheme::Glass, "Liquid Glass", "Frosted Border", "tb:theme:glass"),
        (NavbarIconTheme::Monochrome, "Monochrome", "Muted Silver", "tb:theme:monochrome"),
        (NavbarIconTheme::Tinted, "Accent Tinted", "Color Wash", "tb:theme:tinted"),
        (NavbarIconTheme::Circle, "Circular", "Round Badge", "tb:theme:circle"),
        (NavbarIconTheme::Retro, "Retro Classic", "Pixel Bevel", "tb:theme:retro"),
        (NavbarIconTheme::Neon, "Neon Edge", "Glow Rim", "tb:theme:neon"),
        (NavbarIconTheme::Clay, "Soft Clay", "Soft Tactile", "tb:theme:clay"),
        (NavbarIconTheme::Outline, "Wireframe", "Clean Line", "tb:theme:outline"),
        (NavbarIconTheme::Pastel, "Pastel Aurora", "Soft Gradient", "tb:theme:pastel"),
        (NavbarIconTheme::Sticker, "Sticker Card", "Bold Border", "tb:theme:sticker"),
        (NavbarIconTheme::Contrast, "High Contrast", "Accessibility", "tb:theme:contrast"),
    ];

    let gap = 8.0;
    let iw = w - 32.0;
    let cw = (iw - gap * 2.0) / 3.0;
    let ch = 66.0;
    let rows = (themes.len() + 2) / 3;
    let card_h = 68.0 + rows as f32 * ch + (rows.saturating_sub(1) as f32) * gap;
    paint_card(canvas, RectF::new(x, y, w, card_h), pal);

    let ix = x + 16.0;
    let _ = paint_card_header(
        canvas, ix, y + 16.0, iw,
        UiIcon::LayoutDashboard, RgbaColor::new(56, 130, 246, 0.14), RgbaColor::rgb(96, 165, 250),
        if is_id { "Tema Ikon Aplikasi" } else { "App Icon Themes" },
        if is_id { "Pilih gaya visual ikon dock untuk taskbar Anda" } else { "Choose visual icon style for dock apps to match your taskbar" },
        pal,
    );

    let gy = y + 58.0;
    for (idx, (theme, name, tag, act)) in themes.into_iter().enumerate() {
        let col = (idx % 3) as f32;
        let row = (idx / 3) as f32;
        let tx = ix + col * (cw + gap);
        let ty = gy + row * (ch + gap);
        let r = RectF::new(tx, ty, cw, ch);
        let selected = state.taskbar.navbar.icon_theme == theme;
        canvas.fill_rounded_rect(r, 11.0, if selected { RgbaColor::new(56, 130, 246, 0.14) } else { pal.control_bg });
        canvas.stroke_rounded_rect(r, 11.0, if selected { RgbaColor::rgb(56, 130, 246) } else { pal.border }, if selected { 1.5 } else { 1.0 });

        canvas.draw_text_ellipsis(RectF::new(tx + 12.0, ty + 10.0, cw - 36.0, 17.0), name, text_style(12.0, 600, pal.text_primary));
        let tag_r = RectF::new(tx + 12.0, ty + 34.0, 92.0, 18.0);
        canvas.fill_rounded_rect(tag_r, 6.0, RgbaColor::new(255, 255, 255, 0.06));
        canvas.draw_text_ellipsis(RectF::new(tag_r.x + 6.0, tag_r.y, 80.0, 18.0), tag, text_style(10.0, 500, pal.text_secondary));
        if selected {
            draw_check_icon(canvas, RectF::new(r.right() - 22.0, ty + 11.0, 13.0, 13.0), RgbaColor::rgb(56, 130, 246));
        }
        hits.push(r, HitAction::ContentAction(act), true);
    }

    card_h + 14.0
}

pub fn paint_behavior_card(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let nb = &state.taskbar.navbar;
    let tb = &state.taskbar;
    let card_h = 772.0;
    paint_card(canvas, RectF::new(x, y, w, card_h), pal);

    let ix = x + 12.0;
    let inner_w = w - 24.0;
    let mut iy = y + 12.0;

    for (icon, title, val, act, pro) in [
        (UiIcon::AppWindow, if is_id { "Pratinjau Jendela" } else { "Window Previews" }, nb.window_previews, "tb:beh:previews", false),
        (UiIcon::ZoomIn, if is_id { "Efek Perbesar Ikon (Magnify)" } else { "Dock Magnify" }, nb.magnify, "tb:beh:magnify", false),
        (UiIcon::Tag, if is_id { "Tampilkan Label Aplikasi" } else { "App Labels" }, nb.app_labels, "tb:beh:labels", false),
        (UiIcon::Clock, if is_id { "Jam 24-Jam" } else { "24-Hour Clock" }, nb.clock_24h, "tb:beh:clock24", false),
        (UiIcon::EyeOff, if is_id { "Sembunyikan Taskbar Bawaan Windows" } else { "Hide Native Windows Taskbar" }, nb.hide_windows_taskbar, "tb:beh:hidewin", true),
    ] {
        iy += paint_setting_row(
            canvas, ix, iy, inner_w,
            icon, RgbaColor::new(56, 130, 246, 0.14), RgbaColor::rgb(56, 130, 246),
            title, None, if pro { 92.0 } else { 48.0 }, pal,
            |c, rx, mcy| {
                if pro {
                    paint_pro_tag(c, rx - 88.0, mcy - 9.0);
                }
                let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
                let locked = pro && state.is_taskbar_pro_locked;
                paint_ios_switch(c, sw, !locked && val, true, locked);
                let click_act = if locked { "pro:buy" } else { act };
                hits.push(sw, HitAction::ContentAction(click_act), true);
            },
        ) + 2.0;
    }

    canvas.fill_rect(RectF::new(ix + 8.0, iy + 6.0, inner_w - 16.0, 1.0), pal.border);
    iy += 16.0;
    canvas.draw_text(
        RectF::new(ix + 10.0, iy, inner_w - 20.0, 16.0),
        if is_id { "Ganti Pintasan Windows dengan Flyout Gili" } else { "Replace Windows Hotkeys with Gili Flyouts" },
        text_style(11.5, 600, pal.text_secondary),
    );
    iy += 22.0;

    for (icon, title, val, act) in [
        (UiIcon::LayoutDashboard, if is_id { "Menu Start Gili (Tombol Win)" } else { "Gili Start Menu (Win Key)" }, tb.use_gili_start, "tb:sw:start"),
        (UiIcon::Search, if is_id { "Pencarian Gili (Win+S)" } else { "Gili Search (Win+S)" }, tb.use_gili_search, "tb:sw:search"),
        (UiIcon::Sliders, if is_id { "Pengaturan Cepat Gili (Win+A)" } else { "Gili Quick Settings (Win+A)" }, tb.use_gili_quick_settings, "tb:sw:qs"),
        (UiIcon::Volume2, if is_id { "Output Audio Gili (Win+Ctrl+V)" } else { "Gili Audio Output (Win+Ctrl+V)" }, tb.use_gili_volume_output, "tb:sw:vol"),
        (UiIcon::BellOff, if is_id { "Notifikasi & Kalender Gili (Win+N)" } else { "Gili Notifications & Calendar (Win+N)" }, tb.use_gili_notifications_calendar, "tb:sw:notif"),
        (UiIcon::Layers, if is_id { "Tray Tersembunyi Gili (Win+B)" } else { "Gili Hidden Tray (Win+B)" }, tb.use_gili_tray, "tb:sw:tray"),
    ] {
        iy += paint_setting_row(
            canvas, ix, iy, inner_w,
            icon, RgbaColor::new(56, 130, 246, 0.12), RgbaColor::rgb(96, 165, 250),
            title, None, 48.0, pal,
            |c, rx, mcy| {
                let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
                let locked = state.is_taskbar_pro_locked;
                paint_ios_switch(c, sw, !locked && val, true, locked);
                let click_act = if locked { "pro:buy" } else { act };
                hits.push(sw, HitAction::ContentAction(click_act), true);
            },
        ) + 2.0;
    }

    let warn_r = RectF::new(ix + 12.0, iy + 8.0, inner_w - 24.0, 54.0);
    canvas.fill_rounded_rect(warn_r, 12.0, RgbaColor::new(245, 158, 11, 0.10));
    canvas.stroke_rounded_rect(warn_r, 12.0, RgbaColor::new(245, 158, 11, 0.30), 1.0);
    draw_ui_icon(canvas, UiIcon::AlertTriangle, RectF::new(warn_r.x + 12.0, warn_r.center_y() - 9.0, 18.0, 18.0), RgbaColor::rgb(251, 191, 36), 2.0);
    canvas.draw_text(
        RectF::new(warn_r.x + 38.0, warn_r.y + 8.0, warn_r.w - 50.0, 17.0),
        if is_id { "Pintasan Darurat: Ctrl + Alt + Shift + Backspace" } else { "Emergency Kill-Switch: Ctrl + Alt + Shift + Backspace" },
        text_style(12.0, 600, RgbaColor::rgb(253, 224, 71)),
    );
    canvas.draw_text_ellipsis(
        RectF::new(warn_r.x + 38.0, warn_r.y + 27.0, warn_r.w - 50.0, 16.0),
        if is_id { "Mengembalikan taskbar Windows asli seketika bila diperlukan." } else { "Instantly restores native Windows taskbar anytime." },
        text_style(11.0, 400, pal.text_secondary),
    );

    let reset_b = paint_pill_button(
        canvas,
        ix + inner_w - 12.0,
        warn_r.bottom() + 24.0,
        if is_id { "Reset ke Bawaan" } else { "Reset to Defaults" },
        pal.control_bg,
        pal.text_secondary,
        Some(pal.border),
    );
    hits.push(reset_b, HitAction::ContentAction("tb:reset"), true);

    card_h + 14.0
}
