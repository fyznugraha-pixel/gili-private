use crate::controls::{paint_card, paint_pill_button, text_style, SettingsPalette};
use crate::icons::{draw_search_icon, draw_section_icon, draw_ui_icon, UiIcon};
use crate::model::{
    HitAction, Language, SettingsHitMap, SettingsSectionId, SettingsWindowState,
};
use crate::sidebar::{paint_sidebar, sidebar_width};
use crate::tabs::paint_active_tab;
use crate::topbar::{paint_section_header, paint_topbar, TOPBAR_H};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{RectF, TextAlign};

fn section_keywords(id: SettingsSectionId) -> &'static str {
    match id {
        SettingsSectionId::About => "about news changelog version discord instagram author tentang berita",
        SettingsSectionId::Support => "support donate saweria sociabuzz qris dukungan donasi",
        SettingsSectionId::Tabs => "tabs navigation order reorder dock dots media ai todo notes shelf pomodoro water prayer monitor clipboard volume mixer urutan",
        SettingsSectionId::Appearance => "appearance style notch island ears theme dark light auto glass liquid blur opacity transparency size font animation tampilan tema bentuk",
        SettingsSectionId::Idle => "idle bar layout slot left center right battery clock date cpu ram netspeed ping weather todo prayer fps layar diam",
        SettingsSectionId::Standby => "standby desk clock screensaver eco night burn-in oled auto idle monitor jam meja hemat daya",
        SettingsSectionId::Navbar => "taskbar navbar dock floating anchored position icons modules accent magnify previews hide windows",
        SettingsSectionId::Widgets => "widgets desktop board direct2d gallery clock kanban countdown ical github theme shadow halo",
        SettingsSectionId::General => "general behavior language bahasa english indonesia autostart startup greeting auto compact delay weather location umum perilaku",
        SettingsSectionId::Notifications => "notifications sound banner duration volume clipboard ocr pomodoro monitor pop-up notifikasi suara",
        SettingsSectionId::Shortcuts => "shortcuts hotkey keyboard keybind pintasan",
        SettingsSectionId::System => "system advanced update backup restore export import reset logs sistem pembaruan cadangan",
    }
}

fn paint_search_results(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let q = state.search_query.trim().to_ascii_lowercase();
    let start_y = y;
    let mut cy = y;

    let matches: Vec<SettingsSectionId> = SettingsSectionId::ALL
        .iter()
        .copied()
        .filter(|id| {
            let meta = id.meta();
            meta.label_en.to_ascii_lowercase().contains(&q)
                || meta.label_id.to_ascii_lowercase().contains(&q)
                || meta.sub_en.to_ascii_lowercase().contains(&q)
                || meta.sub_id.to_ascii_lowercase().contains(&q)
                || section_keywords(*id).contains(&q)
        })
        .collect();

    let hdr_lbl = if is_id {
        format!("Hasil pencarian untuk \"{}\" ({})", state.search_query.trim(), matches.len())
    } else {
        format!("Search results for \"{}\" ({})", state.search_query.trim(), matches.len())
    };
    canvas.draw_text_ellipsis(
        RectF::new(x, cy, (w - 120.0).max(60.0), 28.0),
        &hdr_lbl,
        text_style(14.5, 700, pal.text_primary),
    );
    let clear_btn = paint_pill_button(
        canvas,
        x + w,
        cy + 14.0,
        if is_id { "Hapus" } else { "Clear" },
        pal.control_bg,
        pal.text_secondary,
        Some(pal.border),
    );
    hits.push(clear_btn, HitAction::ClearSearch, true);
    cy += 42.0;

    if matches.is_empty() {
        let card_h = 124.0;
        let rect = RectF::new(x, cy, w, card_h);
        paint_card(canvas, rect, pal);
        let ic = RectF::new(rect.center_x() - 14.0, cy + 22.0, 28.0, 28.0);
        draw_search_icon(canvas, ic, pal.text_muted);
        let mut msg_st = text_style(13.0, 600, pal.text_primary);
        msg_st.align = TextAlign::Center;
        canvas.draw_text(
            RectF::new(x + 20.0, cy + 58.0, w - 40.0, 20.0),
            if is_id { "Pengaturan tidak ditemukan" } else { "No matching settings found" },
            msg_st,
        );
        let mut sub_st = text_style(11.5, 400, pal.text_secondary);
        sub_st.align = TextAlign::Center;
        canvas.draw_text(
            RectF::new(x + 20.0, cy + 80.0, w - 40.0, 18.0),
            if is_id {
                "Coba kata kunci lain seperti tema, taskbar, jam, atau pintasan."
            } else {
                "Try another keyword such as theme, taskbar, standby, or shortcuts."
            },
            sub_st,
        );
        return (cy + card_h + 12.0) - start_y;
    }

    for id in matches {
        let meta = id.meta();
        let row_h = 62.0;
        let r = RectF::new(x, cy, w, row_h);
        paint_card(canvas, r, pal);
        if state.hovered_control == Some(HitAction::SelectSection(id)) {
            canvas.fill_rounded_rect(r, 16.0, pal.item_hover);
        }
        let tile = RectF::new(r.x + 14.0, r.center_y() - 17.0, 34.0, 34.0);
        canvas.fill_rounded_rect(tile, 10.0, meta.accent);
        draw_section_icon(canvas, id, tile.inset(8.0, 8.0), RgbaColor::WHITE);

        let tx = tile.right() + 12.0;
        let tw = (r.right() - 40.0 - tx).max(60.0);
        canvas.draw_text_ellipsis(
            RectF::new(tx, cy + 12.0, tw, 18.0),
            meta.label(is_id),
            text_style(13.0, 600, pal.text_primary),
        );
        canvas.draw_text_ellipsis(
            RectF::new(tx, cy + 32.0, tw, 16.0),
            meta.sub(is_id),
            text_style(11.5, 400, pal.text_secondary),
        );
        draw_ui_icon(
            canvas,
            UiIcon::ChevronRight,
            RectF::new(r.right() - 26.0, r.center_y() - 7.0, 14.0, 14.0),
            pal.text_muted,
            2.0,
        );
        hits.push(r, HitAction::SelectSection(id), true);
        cy += row_h + 10.0;
    }

    cy - start_y
}

pub fn paint_settings_window(
    canvas: &mut GfxCanvas<'_>,
    w: f32,
    h: f32,
    state: &SettingsWindowState,
) -> SettingsHitMap {
    let mut hits = SettingsHitMap::default();
    let pal = SettingsPalette::from_light(state.is_light_mode);

    canvas.clear(pal.window_bg);

    let topbar_bounds = RectF::new(0.0, 0.0, w, TOPBAR_H);
    paint_topbar(canvas, topbar_bounds, state, &pal, &mut hits);

    let sb_w = sidebar_width(state.is_sidebar_collapsed);
    let sidebar_bounds = RectF::new(0.0, TOPBAR_H, sb_w, (h - TOPBAR_H).max(0.0));
    paint_sidebar(canvas, sidebar_bounds, state, &pal, &mut hits);

    let main_bounds = RectF::new(sb_w, TOPBAR_H, (w - sb_w).max(0.0), (h - TOPBAR_H).max(0.0));
    canvas.push_clip_rect(main_bounds);
    hits.push_clip(main_bounds);

    let cx = main_bounds.x + 24.0;
    let cw = (main_bounds.w - 48.0).max(40.0);
    let mut cy = main_bounds.y + 20.0 - state.scroll_y;
    let content_start_y = cy;

    if !state.search_query.trim().is_empty() {
        cy += paint_search_results(canvas, cx, cy, cw, state, &pal, &mut hits);
    } else {
        cy += paint_section_header(canvas, cx, cy, cw, state, &pal);
        if !state.shell_only {
            cy += paint_active_tab(canvas, cx, cy, cw, state, &pal, &mut hits);
        }
    }

    let total_h = (cy - content_start_y) + 20.0;
    hits.max_scroll_y = (total_h - main_bounds.h).max(0.0);

    hits.pop_clip();
    canvas.pop_clip();
    hits
}
