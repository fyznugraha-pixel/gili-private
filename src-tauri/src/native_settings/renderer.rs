use crate::native_d2d::{tab_lucide_icon, BackdropStyle, D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};
use crate::native_navbar::{get_navbar_config, NavbarConfigData};
use crate::widget_state::WidgetStateSnapshot;

use super::sections::{HitRegion, SettingsAction, SettingsSection, SettingsUiState, SliderKind, ALL_NOTCH_TABS, ANCHOR_GRID, SHELL_SURFACES, SIDEBAR_W, TITLEBAR_H, WIN_H, WIN_RADIUS, WIN_W};
use super::{draw_card, draw_seg, draw_slider, draw_toggle, hit, hov, ts, SettingsPalette};

pub fn render_settings(surface: &mut D2dCompositionSurface, ui: &mut SettingsUiState, snap: &WidgetStateSnapshot, blink: bool) {
    let (pal, en, nav) = (SettingsPalette::from_light(snap.appearance.is_light_mode), snap.language.eq_ignore_ascii_case("en"), get_navbar_config());
    let mut hits = Vec::new();
    surface.set_backdrop_style(BackdropStyle::Solid, WIN_RADIUS, true);
    surface.begin_draw();
    surface.push_rounded_clip(RectF::new(0.0, 0.0, WIN_W, WIN_H), WIN_RADIUS);
    surface.draw_rounded_rect(RectF::new(0.0, 0.0, WIN_W, WIN_H), WIN_RADIUS, Some(pal.win_bg), None);
    draw_chrome(surface, ui, &pal, en, &mut hits);
    let area = RectF::new(SIDEBAR_W + 18.0, TITLEBAR_H + 14.0, WIN_W - SIDEBAR_W - 36.0, WIN_H - TITLEBAR_H - 28.0);
    match ui.section {
        SettingsSection::Appearance => draw_appearance(surface, ui, snap, &pal, en, area, &mut hits),
        SettingsSection::Tabs => draw_tabs(surface, ui, snap, &pal, en, area, &mut hits),
        SettingsSection::Ai => draw_ai(surface, ui, &pal, en, area, blink, &mut hits),
        SettingsSection::Taskbar => draw_taskbar(surface, ui, &nav, &pal, en, area, &mut hits),
        SettingsSection::General => draw_general(surface, ui, snap, &pal, en, area, &mut hits),
    }
    surface.pop_clip();
    surface.draw_rounded_rect(RectF::new(0.5, 0.5, WIN_W - 1.0, WIN_H - 1.0), WIN_RADIUS, None, Some((pal.card_border, 1.0)));
    let _ = surface.end_draw();
    ui.hit_regions = hits;
}

fn draw_chrome(s: &D2dCompositionSurface, ui: &SettingsUiState, pal: &SettingsPalette, en: bool, hits: &mut Vec<HitRegion>) {
    s.draw_rounded_rect(RectF::new(0.0, 0.0, SIDEBAR_W, WIN_H), 0.0, Some(pal.sidebar_bg), None);
    s.draw_line(SIDEBAR_W, 0.0, SIDEBAR_W, WIN_H, pal.card_border, 1.0, false);
    s.draw_text("Gili Settings", RectF::new(16.0, 12.0, SIDEBAR_W - 32.0, 22.0), &ts(14.0, true, pal.fg, TextAlign::Left));
    for (i, sec) in SettingsSection::ALL.iter().enumerate() {
        let (m, active, row) = (sec.meta(), ui.section == *sec, RectF::new(10.0, 48.0 + i as f32 * 46.0, SIDEBAR_W - 20.0, 40.0));
        s.draw_rounded_rect(row, 10.0, if active { Some(pal.accent) } else if hov(ui, row) { Some(pal.pill_hover) } else { None }, None);
        let badge = RectF::new(row.x + 6.0, row.y + 6.0, 28.0, 28.0);
        s.draw_rounded_rect(badge, 8.0, Some(if active { Rgba::WHITE.with_alpha(0.22) } else { Rgba::from_hex(m.badge_hex, 1.0).unwrap() }), None);
        s.draw_lucide_icon(m.icon, RectF::new(badge.x + 6.75, badge.y + 6.75, 14.5, 14.5), Rgba::WHITE, 2.0);
        s.draw_text(if en { m.title_en } else { m.title_id }, RectF::new(badge.x + 36.0, row.y + 4.0, row.w - 46.0, 17.0), &ts(12.5, true, if active { Rgba::WHITE } else { pal.fg }, TextAlign::Left));
        s.draw_text(if en { m.sub_en } else { m.sub_id }, RectF::new(badge.x + 36.0, row.y + 21.0, row.w - 46.0, 14.0), &ts(10.0, false, if active { Rgba::WHITE.with_alpha(0.82) } else { pal.sub }, TextAlign::Left));
        hit(hits, row, SettingsAction::SelectSection(*sec));
    }
    let (card, green) = (RectF::new(10.0, WIN_H - 68.0, SIDEBAR_W - 20.0, 56.0), Rgba::from_rgb8(48, 209, 88, 1.0));
    s.draw_rounded_rect(card, 12.0, Some(pal.card_bg), Some((pal.card_border, 1.0)));
    s.draw_text("Gili Island v5.1.2", RectF::new(card.x + 12.0, card.y + 9.0, card.w - 66.0, 18.0), &ts(12.0, true, pal.fg, TextAlign::Left));
    s.draw_text("Pure Rust Direct2D", RectF::new(card.x + 12.0, card.y + 29.0, card.w - 24.0, 16.0), &ts(10.0, false, pal.sub, TextAlign::Left));
    s.draw_ellipse(card.x + card.w - 50.0, card.y + 18.0, 3.5, 3.5, Some(green), None);
    s.draw_text(if en { "Active" } else { "Aktif" }, RectF::new(card.x + card.w - 43.0, card.y + 9.0, 36.0, 18.0), &ts(10.0, true, green, TextAlign::Left));

    s.draw_rounded_rect(RectF::new(SIDEBAR_W, 0.0, WIN_W - SIDEBAR_W, TITLEBAR_H), 0.0, Some(pal.titlebar_bg), None);
    s.draw_line(SIDEBAR_W, TITLEBAR_H, WIN_W, TITLEBAR_H, pal.card_border, 1.0, false);
    let m = ui.section.meta();
    s.draw_text(if en { m.title_en } else { m.title_id }, RectF::new(SIDEBAR_W + 18.0, 10.0, WIN_W - SIDEBAR_W - 72.0, 24.0), &ts(14.5, true, pal.fg, TextAlign::Left));
    hit(hits, RectF::new(SIDEBAR_W, 0.0, WIN_W - SIDEBAR_W - 46.0, TITLEBAR_H), SettingsAction::DragWindow);
    let close = RectF::new(WIN_W - 38.0, 8.0, 28.0, 28.0);
    s.draw_rounded_rect(close, 14.0, Some(if hov(ui, close) { Rgba::from_hex("#e81123", 1.0).unwrap() } else { pal.pill_bg }), None);
    s.draw_lucide_icon(LucideIcon::X, RectF::new(close.x + 7.5, close.y + 7.5, 13.0, 13.0), if hov(ui, close) { Rgba::WHITE } else { pal.fg }, 2.0);
    hit(hits, close, SettingsAction::Close);
}

fn draw_appearance(s: &D2dCompositionSurface, ui: &SettingsUiState, snap: &WidgetStateSnapshot, pal: &SettingsPalette, en: bool, a: RectF, hits: &mut Vec<HitRegion>) {
    let (app, c1) = (&snap.appearance, RectF::new(a.x, a.y, a.w, 210.0));
    draw_card(s, c1, pal, if en { "THEME & SIZING" } else { "TEMA & UKURAN" });
    let (ix, iw) = (c1.x + 14.0, c1.w - 28.0);
    draw_seg(s, ui, pal, hits, ix, c1.y + 34.0, iw, if en { "Theme" } else { "Tema" }, &[("Dark", !app.is_light_mode, SettingsAction::SetLight(false)), ("Light", app.is_light_mode, SettingsAction::SetLight(true))]);
    draw_seg(s, ui, pal, hits, ix, c1.y + 68.0, iw, if en { "Shape" } else { "Bentuk" }, &[("Notch", app.shape != "island", SettingsAction::SetShape("notch")), ("Island", app.shape == "island", SettingsAction::SetShape("island"))]);
    draw_seg(s, ui, pal, hits, ix, c1.y + 102.0, iw, if en { "Concave Ears" } else { "Telinga Cekung" }, &[(if en { "On" } else { "Aktif" }, app.ears, SettingsAction::SetEars(true)), (if en { "Off" } else { "Mati" }, !app.ears, SettingsAction::SetEars(false))]);
    draw_seg(s, ui, pal, hits, ix, c1.y + 136.0, iw, if en { "Idle Size" } else { "Ukuran Diam" }, &[("Compact", app.idle_size == "compact", SettingsAction::SetIdleSize("compact")), ("Default", app.idle_size == "default", SettingsAction::SetIdleSize("default")), ("Large", app.idle_size == "large", SettingsAction::SetIdleSize("large"))]);
    draw_seg(s, ui, pal, hits, ix, c1.y + 170.0, iw, if en { "Font Size" } else { "Ukuran Font" }, &[("Small", app.font_size == "small", SettingsAction::SetFontSize("small")), ("Default", app.font_size == "default", SettingsAction::SetFontSize("default")), ("Large", app.font_size == "large", SettingsAction::SetFontSize("large"))]);

    let c2 = RectF::new(a.x, c1.y + 222.0, a.w, a.h - 222.0);
    draw_card(s, c2, pal, if en { "POSITION & EFFECTS" } else { "POSISI & EFEK" });
    s.draw_text(if en { "Screen Anchor" } else { "Posisi Layar" }, RectF::new(c2.x + 14.0, c2.y + 38.0, 146.0, 18.0), &ts(11.5, false, pal.sub, TextAlign::Center));
    for (idx, pos_opt) in ANCHOR_GRID.iter().enumerate() {
        let cell = RectF::new(c2.x + 22.0 + (idx % 3) as f32 * 44.0, c2.y + 62.0 + (idx / 3) as f32 * 44.0, 38.0, 38.0);
        if let Some(pos) = pos_opt {
            let on = app.position == *pos;
            s.draw_rounded_rect(cell, 9.0, Some(if on { pal.accent } else if hov(ui, cell) { pal.pill_hover } else { pal.pill_bg }), None);
            s.draw_ellipse(cell.x + 19.0, cell.y + 19.0, 4.5, 4.5, Some(if on { Rgba::WHITE } else { pal.sub }), None);
            hit(hits, cell, SettingsAction::SetPos(pos));
        } else { s.draw_lucide_icon(LucideIcon::Monitor, cell.inset(10.0, 10.0), pal.sub.with_alpha(0.5), 1.8); }
    }
    let sliders = [
        (if en { "Opacity" } else { "Opasitas" }, format!("{}%", (app.opacity * 100.0).round() as i32), (app.opacity - 0.15) / 0.85, SliderKind::Opacity),
        ("Acrylic Blur", format!("{}px", app.blur.round() as i32), app.blur / 100.0, SliderKind::Blur),
        (if en { "Edge Offset" } else { "Jarak Tepi" }, format!("{}px", app.top_offset.round() as i32), (app.top_offset - 6.0) / 10.0, SliderKind::Offset),
    ];
    for (i, (lbl, val, ratio, kind)) in sliders.iter().enumerate() {
        draw_slider(s, pal, hits, c2.x + 184.0, c2.y + 42.0 + i as f32 * 56.0, c2.w - 200.0, lbl, val, *ratio, *kind);
    }
}

fn draw_tabs(s: &D2dCompositionSurface, ui: &SettingsUiState, snap: &WidgetStateSnapshot, pal: &SettingsPalette, en: bool, a: RectF, hits: &mut Vec<HitRegion>) {
    let c1 = RectF::new(a.x, a.y, a.w, 134.0);
    draw_card(s, c1, pal, if en { "IDLE PILL SLOTS (CLICK TO CYCLE)" } else { "SLOT LAYAR DIAM (KLIK UNTUK GANTI)" });
    let sw = (c1.w - 44.0) / 3.0;
    for (i, (lbl, val)) in [(if en { "Left" } else { "Kiri" }, &snap.appearance.idle_left), (if en { "Center" } else { "Tengah" }, &snap.appearance.idle_center), (if en { "Right" } else { "Kanan" }, &snap.appearance.idle_right)].iter().enumerate() {
        let r = RectF::new(c1.x + 14.0 + i as f32 * (sw + 8.0), c1.y + 34.0, sw, 52.0);
        s.draw_rounded_rect(r, 10.0, Some(if hov(ui, r) { pal.pill_hover } else { pal.pill_bg }), Some((pal.card_border, 1.0)));
        s.draw_text(lbl, RectF::new(r.x + 10.0, r.y + 6.0, r.w - 20.0, 15.0), &ts(10.5, false, pal.sub, TextAlign::Left));
        s.draw_text(val, RectF::new(r.x + 10.0, r.y + 24.0, r.w - 20.0, 20.0), &ts(13.0, true, pal.accent, TextAlign::Left));
        hit(hits, r, SettingsAction::CycleIdleSlot(i as u8));
    }
    draw_toggle(s, ui, pal, hits, c1.x + 14.0, c1.y + 98.0, c1.w - 28.0, if en { "Show Page Dots" } else { "Tampilkan Titik Halaman" }, snap.tabs.show_page_dots, SettingsAction::TogglePageDots);
    let c2 = RectF::new(a.x, c1.y + 146.0, a.w, a.h - 146.0);
    draw_card(s, c2, pal, if en { "NOTCH TABS (13 MODULES)" } else { "TAB NOTCH (13 MODUL)" });
    let tw = (c2.w - 44.0) / 3.0;
    for (i, (id, lbl_id, lbl_en)) in ALL_NOTCH_TABS.iter().enumerate() {
        let (r, on) = (RectF::new(c2.x + 14.0 + (i % 3) as f32 * (tw + 8.0), c2.y + 34.0 + (i / 3) as f32 * 56.0, tw, 48.0), snap.tabs.enabled_tabs.iter().any(|t| t == id));
        s.draw_rounded_rect(r, 10.0, Some(if on { pal.accent.with_alpha(if pal.light { 0.12 } else { 0.18 }) } else if hov(ui, r) { pal.pill_hover } else { pal.pill_bg }), Some((if on { pal.accent.with_alpha(0.5) } else { pal.card_border }, 1.0)));
        s.draw_lucide_icon(tab_lucide_icon(id), RectF::new(r.x + 10.0, r.y + 16.0, 16.0, 16.0), if on { pal.accent } else { pal.sub }, 2.0);
        s.draw_text(if en { lbl_en } else { lbl_id }, RectF::new(r.x + 32.0, r.y + 13.0, r.w - 60.0, 22.0), &ts(11.5, on, pal.fg, TextAlign::Left));
        if on { s.draw_lucide_icon(LucideIcon::Check, RectF::new(r.x + r.w - 24.0, r.y + 17.0, 14.0, 14.0), pal.accent, 2.2); }
        hit(hits, r, SettingsAction::ToggleTab(id));
    }
}

fn draw_ai(s: &D2dCompositionSurface, ui: &SettingsUiState, pal: &SettingsPalette, en: bool, a: RectF, blink: bool, hits: &mut Vec<HitRegion>) {
    let c1 = RectF::new(a.x, a.y, a.w, 126.0);
    draw_card(s, c1, pal, if en { "AI PROVIDER & CREDENTIAL STATUS" } else { "PROVIDER AI & STATUS KUNCI" });
    draw_seg(s, ui, pal, hits, c1.x + 14.0, c1.y + 36.0, c1.w - 28.0, "Provider", &[("Gemini", ui.ai_provider == "gemini", SettingsAction::AiProvider("gemini")), ("OpenAI", ui.ai_provider == "openai", SettingsAction::AiProvider("openai")), ("DeepSeek", ui.ai_provider == "deepseek", SettingsAction::AiProvider("deepseek"))]);
    let st_col = if ui.ai_has_saved { Rgba::from_rgb8(48, 209, 88, 1.0) } else { Rgba::from_rgb8(255, 159, 10, 1.0) };
    let st_txt = if ui.ai_has_saved { format!("{}: {}", if en { "Saved" } else { "Tersimpan" }, ui.ai_masked_saved) } else if en { "No key saved in Windows Credential Manager".into() } else { "Belum ada kunci di Windows Credential Manager".into() };
    s.draw_rounded_rect(RectF::new(c1.x + 14.0, c1.y + 78.0, c1.w - 28.0, 32.0), 9.0, Some(st_col.with_alpha(0.14)), Some((st_col.with_alpha(0.45), 1.0)));
    s.draw_text(&st_txt, RectF::new(c1.x + 26.0, c1.y + 82.0, c1.w - 52.0, 24.0), &ts(12.0, true, st_col, TextAlign::Left));
    let (c2, inp) = (RectF::new(a.x, c1.y + 138.0, a.w, 178.0), RectF::new(a.x + 14.0, c1.y + 180.0, a.w - 28.0, 40.0));
    draw_card(s, c2, pal, if en { "API KEY INPUT (CTRL+V PASTE SUPPORTED)" } else { "INPUT API KEY (MENDUKUNG CTRL+V)" });
    s.draw_rounded_rect(inp, 10.0, Some(pal.pill_bg), Some((if ui.ai_input_focused { pal.accent } else { pal.card_border }, if ui.ai_input_focused { 1.5 } else { 1.0 })));
    let masked = if ui.ai_key_input.is_empty() {
        if ui.ai_input_focused { if blink { "|".into() } else { String::new() } } else if en { "Click here, type or press Ctrl+V to paste key...".into() } else { "Klik di sini, ketik atau tekan Ctrl+V...".into() }
    } else { format!("{}{}", "•".repeat(ui.ai_key_input.chars().count().min(36)), if ui.ai_input_focused && blink { "|" } else { "" }) };
    s.draw_text(&masked, inp.inset(12.0, 4.0), &ts(12.5, false, if ui.ai_key_input.is_empty() && !ui.ai_input_focused { pal.sub } else { pal.fg }, TextAlign::Left));
    hit(hits, inp, SettingsAction::FocusAiInput);
    let save = RectF::new(c2.x + 14.0, c2.y + 96.0, 128.0, 34.0);
    s.draw_rounded_rect(save, 9.0, Some(if hov(ui, save) { pal.accent.with_alpha(0.85) } else { pal.accent }), None);
    s.draw_text(if en { "Save Key" } else { "Simpan Kunci" }, save, &ts(12.5, true, Rgba::WHITE, TextAlign::Center));
    hit(hits, save, SettingsAction::AiSaveKey);
    if ui.ai_has_saved {
        let del = RectF::new(c2.x + 152.0, c2.y + 96.0, 96.0, 34.0);
        s.draw_rounded_rect(del, 9.0, Some(if hov(ui, del) { pal.pill_hover } else { pal.pill_bg }), Some((pal.card_border, 1.0)));
        s.draw_text(if en { "Delete" } else { "Hapus" }, del, &ts(12.0, false, Rgba::from_rgb8(255, 69, 58, 1.0), TextAlign::Center));
        hit(hits, del, SettingsAction::AiDeleteKey);
    }
    if let Some(msg) = &ui.ai_status { s.draw_text(msg, RectF::new(c2.x + 14.0, c2.y + 142.0, c2.w - 28.0, 20.0), &ts(11.5, false, pal.sub, TextAlign::Left)); }
}

fn draw_taskbar(s: &D2dCompositionSurface, ui: &SettingsUiState, nav: &NavbarConfigData, pal: &SettingsPalette, en: bool, a: RectF, hits: &mut Vec<HitRegion>) {
    let c1 = RectF::new(a.x, a.y, a.w, 246.0);
    draw_card(s, c1, pal, if en { "DOCK & TASKBAR BEHAVIOR" } else { "PERILAKU DOCK & TASKBAR" });
    let (ix, iw) = (c1.x + 14.0, c1.w - 28.0);
    draw_toggle(s, ui, pal, hits, ix, c1.y + 34.0, iw, if en { "Dock Enabled" } else { "Aktifkan Dock" }, nav.enabled, SettingsAction::ToggleDock);
    draw_toggle(s, ui, pal, hits, ix, c1.y + 68.0, iw, if en { "Hide Windows Taskbar" } else { "Sembunyikan Taskbar Windows" }, nav.hide_windows_taskbar, SettingsAction::ToggleHideWinBar);
    draw_seg(s, ui, pal, hits, ix, c1.y + 102.0, iw, if en { "Shape" } else { "Bentuk" }, &[("Floating", nav.shape == "floating", SettingsAction::DockShape("floating")), ("Anchored", nav.shape == "anchored", SettingsAction::DockShape("anchored"))]);
    draw_seg(s, ui, pal, hits, ix, c1.y + 136.0, iw, if en { "Screen Edge" } else { "Tepi Layar" }, &[("Bottom", nav.position == "bottom", SettingsAction::DockPos("bottom")), ("Top", nav.position == "top", SettingsAction::DockPos("top")), ("Left", nav.position == "left", SettingsAction::DockPos("left")), ("Right", nav.position == "right", SettingsAction::DockPos("right"))]);
    draw_toggle(s, ui, pal, hits, ix, c1.y + 172.0, iw, if en { "Auto-Hide Dock" } else { "Sembunyikan Otomatis" }, nav.auto_hide, SettingsAction::ToggleDockBool("auto_hide"));
    draw_toggle(s, ui, pal, hits, ix, c1.y + 206.0, iw, if en { "24-Hour Clock" } else { "Jam 24-Jam" }, nav.clock_24h, SettingsAction::ToggleDockBool("clock_24h"));
    let (c2, flags) = (RectF::new(a.x, c1.y + 258.0, a.w, a.h - 258.0), [nav.use_gili_start, nav.use_gili_search, nav.use_gili_quick_settings, nav.use_gili_volume_output, nav.use_gili_notifications_calendar, nav.use_gili_tray]);
    draw_card(s, c2, pal, if en { "GILI SHELL SURFACES (FLYOUT OVERRIDES)" } else { "ANTARMUKA SHELL GILI" });
    let tw = (c2.w - 44.0) / 3.0;
    for (i, ((key, lbl), on)) in SHELL_SURFACES.iter().zip(flags).enumerate() {
        let r = RectF::new(c2.x + 14.0 + (i % 3) as f32 * (tw + 8.0), c2.y + 40.0 + (i / 3) as f32 * 64.0, tw, 52.0);
        s.draw_rounded_rect(r, 10.0, Some(if on { pal.accent.with_alpha(0.16) } else if hov(ui, r) { pal.pill_hover } else { pal.pill_bg }), Some((if on { pal.accent.with_alpha(0.5) } else { pal.card_border }, 1.0)));
        s.draw_text(lbl, RectF::new(r.x + 12.0, r.y + 14.0, r.w - 38.0, 24.0), &ts(12.0, on, pal.fg, TextAlign::Left));
        if on { s.draw_lucide_icon(LucideIcon::Check, RectF::new(r.x + r.w - 24.0, r.y + 19.0, 14.0, 14.0), pal.accent, 2.2); }
        hit(hits, r, SettingsAction::ToggleDockBool(key));
    }
}

fn draw_general(s: &D2dCompositionSurface, ui: &SettingsUiState, snap: &WidgetStateSnapshot, pal: &SettingsPalette, en: bool, a: RectF, hits: &mut Vec<HitRegion>) {
    let (c1, c2) = (RectF::new(a.x, a.y, a.w, 118.0), RectF::new(a.x, a.y + 130.0, a.w, 160.0));
    draw_card(s, c1, pal, if en { "PREFERENCES" } else { "PREFERENSI" });
    draw_seg(s, ui, pal, hits, c1.x + 14.0, c1.y + 36.0, c1.w - 28.0, if en { "Language" } else { "Bahasa" }, &[("Indonesia (ID)", !en, SettingsAction::SetLang("id")), ("English (EN)", en, SettingsAction::SetLang("en"))]);
    draw_toggle(s, ui, pal, hits, c1.x + 14.0, c1.y + 76.0, c1.w - 28.0, if en { "Water Reminder" } else { "Pengingat Minum Air" }, snap.water.reminder_enabled, SettingsAction::ToggleWaterReminder);
    draw_card(s, c2, pal, if en { "ABOUT GILI" } else { "TENTANG GILI" });
    s.draw_text("Gili Island v5.1.2", RectF::new(c2.x + 14.0, c2.y + 38.0, c2.w - 28.0, 24.0), &ts(16.0, true, pal.fg, TextAlign::Left));
    s.draw_text(if en { "Pure Rust Direct2D Dynamic Notch & Taskbar Dock for Windows 11" } else { "Dynamic Notch & Taskbar Dock Pure Rust Direct2D untuk Windows 11" }, RectF::new(c2.x + 14.0, c2.y + 68.0, c2.w - 28.0, 20.0), &ts(12.5, false, pal.sub, TextAlign::Left));
    s.draw_text("By Faiz • Pure Rust Direct2D + Windows.UI.Composition", RectF::new(c2.x + 14.0, c2.y + 96.0, c2.w - 28.0, 20.0), &ts(11.5, false, pal.accent, TextAlign::Left));
}
