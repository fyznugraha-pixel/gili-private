use crate::controls::{
    measure_segmented_width, paint_card, paint_ios_switch, paint_pill_button,
    paint_section_label, paint_segmented_control, paint_setting_row, text_style, SettingsPalette,
};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{
    DefaultTabBehavior, HitAction, Language, SettingsHitMap, SettingsWindowState,
};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF, TextAlign};
use gili_notch::icons::draw_tab_nav_icon;
use gili_notch::model::ExpandedTabId;

struct TabVisualMeta {
    title_id: &'static str,
    title_en: &'static str,
    desc_id: &'static str,
    desc_en: &'static str,
    accent: RgbaColor,
    is_core: bool,
    act_up: &'static str,
    act_dn: &'static str,
    act_tog: &'static str,
}

fn tab_meta(id: ExpandedTabId) -> TabVisualMeta {
    match id {
        ExpandedTabId::MediaExpanded => TabVisualMeta {
            title_id: "Sedang Diputar (Media)",
            title_en: "Now Playing (Media)",
            desc_id: "Kontrol media aktif, lirik real-time, sampul album & lacak...",
            desc_en: "Active media controls, real-time lyrics, album artwork, and tr...",
            accent: RgbaColor::rgb(255, 55, 95),
            is_core: false,
            act_up: "tabs:up:media_expanded",
            act_dn: "tabs:dn:media_expanded",
            act_tog: "tabs:tog:media_expanded",
        },
        ExpandedTabId::QuickControl => TabVisualMeta {
            title_id: "Pusat Kontrol",
            title_en: "Control Center",
            desc_id: "Wi-Fi, Bluetooth, Hotspot, kecerahan, volume, mode daya &...",
            desc_en: "Wi-Fi, Bluetooth, Hotspot, brightness, volume, power plan & ...",
            accent: RgbaColor::rgb(10, 132, 255),
            is_core: true,
            act_up: "tabs:up:quick_control",
            act_dn: "tabs:dn:quick_control",
            act_tog: "tabs:tog:quick_control",
        },
        ExpandedTabId::AiChat => TabVisualMeta {
            title_id: "AI Chat",
            title_en: "AI Chat",
            desc_id: "Tanya AI langsung dari notch memakai Claude, OpenAI atau...",
            desc_en: "Ask AI directly from the notch using your Claude, OpenAI, or ...",
            accent: RgbaColor::rgb(56, 130, 246),
            is_core: false,
            act_up: "tabs:up:ai_chat",
            act_dn: "tabs:dn:ai_chat",
            act_tog: "tabs:tog:ai_chat",
        },
        ExpandedTabId::Todo => TabVisualMeta {
            title_id: "Daftar Tugas",
            title_en: "To-Do List",
            desc_id: "Tugas harian dengan tenggat bahasa alami & pengingat...",
            desc_en: "Daily tasks with smart natural-language deadlines and remin...",
            accent: RgbaColor::rgb(255, 159, 10),
            is_core: false,
            act_up: "tabs:up:todo",
            act_dn: "tabs:dn:todo",
            act_tog: "tabs:tog:todo",
        },
        ExpandedTabId::MiniNote => TabVisualMeta {
            title_id: "Catatan Mini",
            title_en: "Mini Note",
            desc_id: "Catatan cepat dengan label warna dan sematan",
            desc_en: "Instant scratchpad notes with color tags and pinning",
            accent: RgbaColor::rgb(234, 179, 8),
            is_core: false,
            act_up: "tabs:up:mini_note",
            act_dn: "tabs:dn:mini_note",
            act_tog: "tabs:tog:mini_note",
        },
        ExpandedTabId::DropShelf => TabVisualMeta {
            title_id: "Drop Shelf",
            title_en: "Drop Shelf",
            desc_id: "Rak tarik-lepas sementara untuk menyimpan file lintas aplikasi",
            desc_en: "Temporary drag-and-drop file holding shelf across apps",
            accent: RgbaColor::rgb(50, 173, 230),
            is_core: false,
            act_up: "tabs:up:drop_shelf",
            act_dn: "tabs:dn:drop_shelf",
            act_tog: "tabs:tog:drop_shelf",
        },
        ExpandedTabId::Pomodoro => TabVisualMeta {
            title_id: "Timer Pomodoro",
            title_en: "Pomodoro Timer",
            desc_id: "Timer fokus & istirahat terintegrasi dengan tugas Anda",
            desc_en: "Focus & break interval timer integrated with your tasks",
            accent: RgbaColor::rgb(255, 69, 58),
            is_core: false,
            act_up: "tabs:up:pomodoro",
            act_dn: "tabs:dn:pomodoro",
            act_tog: "tabs:tog:pomodoro",
        },
        ExpandedTabId::WaterReminder => TabVisualMeta {
            title_id: "Pengingat Air",
            title_en: "Water Reminder",
            desc_id: "Target hidrasi harian, catat cepat & pantau streak",
            desc_en: "Daily hydration goal, quick drink logging, and streak tracking",
            accent: RgbaColor::rgb(14, 165, 233),
            is_core: false,
            act_up: "tabs:up:water_reminder",
            act_dn: "tabs:dn:water_reminder",
            act_tog: "tabs:tog:water_reminder",
        },
        ExpandedTabId::PrayerReminder => TabVisualMeta {
            title_id: "Jadwal Sholat & Pengingat",
            title_en: "Prayer Schedule & Reminder",
            desc_id: "5 waktu sholat harian (Kemenag RI) dengan pra-adzan otomatis...",
            desc_en: "5 daily prayer times (Kemenag RI) with automatic pre-adzan ...",
            accent: RgbaColor::rgb(16, 185, 129),
            is_core: false,
            act_up: "tabs:up:prayer_reminder",
            act_dn: "tabs:dn:prayer_reminder",
            act_tog: "tabs:tog:prayer_reminder",
        },
        ExpandedTabId::SysMonitor => TabVisualMeta {
            title_id: "Monitor Sistem",
            title_en: "System Monitor",
            desc_id: "CPU, RAM, throughput jaringan & latensi ping real-time...",
            desc_en: "Real-time CPU, RAM, network throughput, and ping latency ...",
            accent: RgbaColor::rgb(48, 209, 88),
            is_core: false,
            act_up: "tabs:up:sys_monitor",
            act_dn: "tabs:dn:sys_monitor",
            act_tog: "tabs:tog:sys_monitor",
        },
        ExpandedTabId::Clipboard => TabVisualMeta {
            title_id: "Riwayat Clipboard",
            title_en: "Clipboard History",
            desc_id: "Sematkan riwayat clipboard langsung ke bar navigasi notch",
            desc_en: "Pin clipboard history directly to the main notch navigation bar",
            accent: RgbaColor::rgb(175, 82, 222),
            is_core: false,
            act_up: "tabs:up:clipboard",
            act_dn: "tabs:dn:clipboard",
            act_tog: "tabs:tog:clipboard",
        },
        ExpandedTabId::VolumeMixer => TabVisualMeta {
            title_id: "Mixer Volume Aplikasi",
            title_en: "App Volume Mixer",
            desc_id: "Atur level audio per aplikasi dan ganti perangkat output...",
            desc_en: "Control per-app audio levels and switch output devices direc...",
            accent: RgbaColor::rgb(94, 92, 230),
            is_core: false,
            act_up: "tabs:up:volume_mixer",
            act_dn: "tabs:dn:volume_mixer",
            act_tog: "tabs:tog:volume_mixer",
        },
        _ => TabVisualMeta {
            title_id: "Pusat Notifikasi",
            title_en: "Notification Center",
            desc_id: "Sematkan riwayat notifikasi masuk langsung di navigasi bawah...",
            desc_en: "Pin incoming notification history directly in the bottom navig...",
            accent: RgbaColor::rgb(2, 132, 199),
            is_core: false,
            act_up: "tabs:up:notif_center",
            act_dn: "tabs:dn:notif_center",
            act_tog: "tabs:tog:notif_center",
        },
    }
}

fn paint_dock_preview_card(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    is_id: bool,
) -> f32 {
    let prefs = &state.tabs;
    let active_tabs: Vec<ExpandedTabId> = prefs.items.iter().filter(|t| t.enabled).map(|t| t.id).collect();
    let dock_count = active_tabs.len() + usize::from(prefs.include_settings_in_dock);
    let preview_h = if prefs.show_page_dots { 192.0 } else { 174.0 };
    paint_card(canvas, RectF::new(x, y, w, preview_h), pal);

    let mut hdr_st = text_style(10.5, 700, pal.text_secondary);
    hdr_st.tracking_em = 0.06;
    let hdr_txt = if is_id {
        "PRATINJAU DOCK LANGSUNG  · Klik atau usap untuk uji"
    } else {
        "LIVE NOTCH DOCK PREVIEW  · Click or swipe to test"
    };
    canvas.draw_text(RectF::new(x + 18.0, y + 18.0, w - 135.0, 16.0), hdr_txt, hdr_st);

    let badge_lbl = format!(
        "{dock_count} {}",
        if is_id { "Tab Aktif" } else { "Active Tabs" }
    );
    let badge_rect = RectF::new(x + w - 18.0 - 94.0, y + 15.0, 94.0, 22.0);
    canvas.fill_rounded_rect(badge_rect, 11.0, RgbaColor::new(10, 132, 255, 0.14));
    let mut bst = text_style(10.5, 600, pal.active_blue);
    bst.align = TextAlign::Center;
    canvas.draw_text(badge_rect, &badge_lbl, bst);

    let well_r = RectF::new(x + 18.0, y + 48.0, w - 36.0, preview_h - 66.0);
    canvas.fill_rounded_rect(well_r, 14.0, if pal.is_light { RgbaColor::new(0, 0, 0, 0.05) } else { RgbaColor::rgb(11, 12, 16) });
    canvas.stroke_rounded_rect(well_r, 14.0, pal.border, 1.0);

    let dock_w = (well_r.w - 48.0).clamp(320.0, 392.0);
    let dock_rect = RectF::new(well_r.center_x() - dock_w * 0.5, well_r.y + 28.0, dock_w, 40.0);
    canvas.fill_rounded_rect(dock_rect, 20.0, RgbaColor::BLACK);
    canvas.stroke_rounded_rect(dock_rect, 20.0, RgbaColor::new(255, 255, 255, 0.12), 1.0);

    let mut cur_x = dock_rect.x + 8.0;
    if let Some(&first_id) = active_tabs.first() {
        let meta = tab_meta(first_id);
        let pill_lbl = if is_id { "Diputar" } else { "Now Playing" };
        let pill_w = 104.0;
        let pill = RectF::new(cur_x, dock_rect.center_y() - 14.0, pill_w, 28.0);
        canvas.fill_rounded_rect(pill, 14.0, RgbaColor::rgb(10, 132, 255));
        draw_tab_nav_icon(
            canvas,
            RectF::new(pill.x + 10.0, pill.center_y() - 6.5, 13.0, 13.0),
            first_id,
            RgbaColor::WHITE,
        );
        let _ = meta;
        canvas.draw_text(
            RectF::new(pill.x + 28.0, pill.y, pill_w - 34.0, 28.0),
            pill_lbl,
            text_style(11.0, 700, RgbaColor::WHITE),
        );
        cur_x = pill.right() + 10.0;
    }

    let rem_count = active_tabs.len().saturating_sub(1) + usize::from(prefs.include_settings_in_dock);
    if rem_count > 0 {
        let avail = (dock_rect.right() - 10.0 - cur_x).max(40.0);
        let step = (avail / rem_count as f32).min(24.0);
        for &tab_id in active_tabs.iter().skip(1) {
            let ir = RectF::new(cur_x, dock_rect.center_y() - 6.5, 13.0, 13.0);
            draw_tab_nav_icon(canvas, ir, tab_id, RgbaColor::rgb(161, 161, 170));
            cur_x += step;
        }
        if prefs.include_settings_in_dock {
            let ir = RectF::new(cur_x, dock_rect.center_y() - 6.5, 13.0, 13.0);
            draw_tab_nav_icon(canvas, ir, ExpandedTabId::Settings, RgbaColor::rgb(161, 161, 170));
        }
    }

    if prefs.show_page_dots {
        let dots_n = dock_count.min(12).max(1);
        let total_dw = 14.0 + (dots_n.saturating_sub(1) as f32) * 8.5;
        let mut dx = well_r.center_x() - total_dw * 0.5;
        let dy = dock_rect.bottom() + 20.0;
        for i in 0..dots_n {
            if i == 0 {
                canvas.fill_rounded_rect(RectF::new(dx, dy - 2.0, 12.0, 4.0), 2.0, pal.active_blue);
                dx += 16.5;
            } else {
                canvas.fill_circle(PointF::new(dx + 2.0, dy), 2.0, pal.text_muted.with_alpha(0.45));
                dx += 8.5;
            }
        }
    }
    preview_h
}

pub fn paint_tabs_nav_tab(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let prefs = &state.tabs;
    let start_y = y;
    let sticky_top = crate::topbar::TOPBAR_H;
    let preview_nat_y = y + 12.0;
    let preview_h = if prefs.show_page_dots { 192.0 } else { 174.0 };
    let mut cy = preview_nat_y + preview_h + 26.0;

    // Header row: Tab Order & Visibility (wrapped 2-line subtitle) + Reset Order button
    canvas.draw_text(
        RectF::new(x, cy, w - 135.0, 18.0),
        if is_id { "Urutan & Visibilitas Tab" } else { "Tab Order & Visibility" },
        text_style(13.5, 700, pal.text_primary),
    );
    let mut sub_st = text_style(11.0, 400, pal.text_secondary);
    sub_st.no_wrap = false;
    sub_st.valign = gili_native_gfx::geometry::VAlign::Top;
    canvas.draw_text(
        RectF::new(x, cy + 20.0, w - 135.0, 32.0),
        if is_id {
            "Tarik baris/handle (::) atau gunakan panah untuk mengatur ulang tab. Nonaktifkan switch untuk menyembunyikan."
        } else {
            "Drag the row/handle (::) or use arrows to reorder tabs in the notch. Toggle switches off to hide tabs."
        },
        sub_st,
    );
    let reset_btn = paint_pill_button(
        canvas,
        x + w,
        cy + 22.0,
        if is_id { "Reset Urutan" } else { "Reset Order" },
        pal.control_bg,
        pal.text_secondary,
        Some(pal.border),
    );
    hits.push(reset_btn, HitAction::ContentAction("tabs:reset"), true);
    cy += 62.0;

    // 13 standalone tab cards
    let row_h = 62.0;
    let row_gap = 8.0;
    let total_rows = prefs.items.len();
    for (idx, item) in prefs.items.iter().enumerate() {
        let meta = tab_meta(item.id);
        let r = RectF::new(x, cy, w, row_h);
        if !item.enabled {
            canvas.push_layer_opacity(r, 0.56);
        }
        canvas.fill_rounded_rect(r, 14.0, pal.card_bg);
        canvas.stroke_rounded_rect(r, 14.0, pal.border, 1.0);

        draw_ui_icon(
            canvas,
            UiIcon::GripVertical,
            RectF::new(r.x + 12.0, r.center_y() - 7.5, 15.0, 15.0),
            pal.text_muted,
            1.8,
        );

        // Solid saturated tile with crisp WHITE icon
        let tile = RectF::new(r.x + 36.0, r.center_y() - 18.0, 36.0, 36.0);
        canvas.fill_rounded_rect(tile, 10.0, meta.accent);
        draw_tab_nav_icon(canvas, tile.inset(9.0, 9.0), item.id, RgbaColor::WHITE);

        let tx = tile.right() + 12.0;
        let tw = (r.right() - 134.0 - tx).max(80.0);
        let title = if is_id { meta.title_id } else { meta.title_en };
        let desc = if is_id { meta.desc_id } else { meta.desc_en };
        canvas.draw_text_ellipsis(RectF::new(tx, cy + 12.0, tw, 17.0), title, text_style(13.0, 600, pal.text_primary));
        if meta.is_core || !item.enabled {
            let tm = canvas.measure_text(title, text_style(13.0, 600, pal.text_primary), tw);
            let badge_x = (tx + tm.width + 8.0).min(r.right() - 140.0);
            if meta.is_core {
                let core_r = RectF::new(badge_x, cy + 13.0, 36.0, 15.0);
                canvas.fill_rounded_rect(core_r, 7.5, RgbaColor::new(10, 132, 255, 0.16));
                let mut cst = text_style(9.5, 700, pal.active_blue);
                cst.align = TextAlign::Center;
                canvas.draw_text(core_r, if is_id { "Inti" } else { "Core" }, cst);
            } else {
                let hid_r = RectF::new(badge_x, cy + 13.0, 44.0, 15.0);
                canvas.fill_rounded_rect(hid_r, 7.5, pal.control_bg);
                let mut hst = text_style(9.5, 600, pal.text_secondary);
                hst.align = TextAlign::Center;
                canvas.draw_text(hid_r, if is_id { "Sembunyi" } else { "Hidden" }, hst);
            }
        }
        canvas.draw_text_ellipsis(RectF::new(tx, cy + 31.0, tw, 15.0), desc, text_style(11.0, 400, pal.text_secondary));

        let up_r = RectF::new(r.right() - 108.0, r.center_y() - 12.0, 22.0, 24.0);
        let dn_r = RectF::new(up_r.right() + 4.0, r.center_y() - 12.0, 22.0, 24.0);
        draw_ui_icon(
            canvas,
            UiIcon::ArrowUp,
            up_r.inset(4.0, 5.0),
            if idx == 0 { pal.text_muted.with_alpha(0.35) } else { pal.text_secondary },
            1.8,
        );
        draw_ui_icon(
            canvas,
            UiIcon::ArrowDown,
            dn_r.inset(4.0, 5.0),
            if idx + 1 >= total_rows { pal.text_muted.with_alpha(0.35) } else { pal.text_secondary },
            1.8,
        );
        if idx > 0 {
            hits.push(up_r, HitAction::ContentAction(meta.act_up), true);
        }
        if idx + 1 < total_rows {
            hits.push(dn_r, HitAction::ContentAction(meta.act_dn), true);
        }

        let sw = RectF::new(r.right() - 56.0, r.center_y() - 12.0, 42.0, 24.0);
        paint_ios_switch(canvas, sw, item.enabled, true, meta.is_core);
        if !meta.is_core {
            hits.push(sw, HitAction::ContentAction(meta.act_tog), true);
        }

        if !item.enabled {
            canvas.pop_layer();
        }
        cy += row_h + row_gap;
    }
    cy += 10.0;

    // Dock & Opening Preferences card
    cy += paint_section_label(
        canvas,
        x,
        cy,
        w,
        if is_id { "Preferensi Pembukaan & Dock" } else { "Dock & Opening Preferences" },
        pal,
    );
    let open_opts = if is_id {
        ["Terakhir", "Tab Awal", "Kontrol"]
    } else {
        ["Last Used", "First Tab", "Control"]
    };
    let seg_w = measure_segmented_width(canvas, &open_opts);
    let pref_card_h = 24.0 + 62.0 + 4.0 + 56.0 + 4.0 + 56.0 + 4.0 + 56.0;
    paint_card(canvas, RectF::new(x, cy, w, pref_card_h), pal);

    let ix = x + 12.0;
    let inner_w = w - 24.0;
    let mut py = cy + 12.0;

    py += paint_setting_row(
        canvas, ix, py, inner_w,
        UiIcon::Layout, RgbaColor::new(10, 132, 255, 0.16), pal.active_blue,
        if is_id { "Tab Bawaan Saat Membuka Notch" } else { "Default Tab When Opening Notch" },
        Some(if is_id { "Tab yang langsung terbuka saat notch diperluas" } else { "Which page opens first when notch expands" }),
        seg_w, pal,
        |c, rx, mcy| {
            let idx = match prefs.default_open_behavior {
                DefaultTabBehavior::RememberLast => 0,
                DefaultTabBehavior::FirstTab => 1,
                DefaultTabBehavior::QuickControl => 2,
            };
            paint_segmented_control(c, rx, mcy, &open_opts, idx, Some(&["tabs:open:last", "tabs:open:first", "tabs:open:control"]), hits);
        },
    ) + 4.0;

    py += paint_setting_row(
        canvas, ix, py, inner_w,
        UiIcon::Music, RgbaColor::new(255, 55, 95, 0.16), RgbaColor::rgb(255, 55, 95),
        if is_id { "Jangan buka tab Media otomatis" } else { "Don't open the Media page automatically" },
        Some(if is_id { "Tetap buka tab pilihan meski musik sedang diputar" } else { "Use preferred tab even while music is playing" }),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, prefs.prevent_auto_open_media_while_playing, true, false);
            hits.push(sw, HitAction::ContentAction("tabs:prevent_media"), true);
        },
    ) + 4.0;

    py += paint_setting_row(
        canvas, ix, py, inner_w,
        UiIcon::Layers, RgbaColor::new(94, 92, 230, 0.16), RgbaColor::rgb(94, 92, 230),
        if is_id { "Titik Halaman & Dock Bawah" } else { "Bottom Page Dots & Hover Dock" },
        Some(if is_id { "Indikator navigasi tab di bagian bawah notch" } else { "Navigation indicator dots at bottom of notch" }),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, prefs.show_page_dots, true, false);
            hits.push(sw, HitAction::ContentAction("tabs:page_dots"), true);
        },
    ) + 4.0;

    let _ = paint_setting_row(
        canvas, ix, py, inner_w,
        UiIcon::SlidersHorizontal, RgbaColor::new(113, 113, 122, 0.16), pal.text_secondary,
        if is_id { "Sertakan Ikon Pengaturan di Dock" } else { "Include Settings Icon in Bottom Dock" },
        Some(if is_id { "Pintasan langsung membuka jendela pengaturan" } else { "Quick shortcut button to open Settings window" }),
        48.0, pal,
        |c, rx, mcy| {
            let sw = RectF::new(rx - 44.0, mcy - 13.0, 44.0, 26.0);
            paint_ios_switch(c, sw, prefs.include_settings_in_dock, true, false);
            hits.push(sw, HitAction::ContentAction("tabs:include_settings"), true);
        },
    );
    cy += pref_card_h + 12.0;

    // Sticky Live Preview Card (sticks cleanly inside <main> py-5 padding)
    let sticky_y = sticky_top + 20.0;
    let preview_y = if preview_nat_y < sticky_y {
        canvas.fill_rect(RectF::new(x - 4.0, sticky_top, w + 8.0, preview_h + 26.0), pal.window_bg);
        hits.push(RectF::new(x - 4.0, sticky_top, w + 8.0, preview_h + 26.0), HitAction::Blocker, false);
        sticky_y
    } else {
        hits.push(RectF::new(x, preview_nat_y, w, preview_h), HitAction::Blocker, false);
        preview_nat_y
    };
    let _ = paint_dock_preview_card(canvas, x, preview_y, w, state, pal, is_id);

    cy - start_y
}
