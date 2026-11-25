use crate::flyouts::icons::{draw_clock_icon, draw_file_doc_icon, draw_x_icon};
use crate::flyouts::start_menu::{FlyoutAppEntry, FlyoutRecentFile};
use crate::flyouts::theme::{paint_flyout_card, paint_flyout_shell, FlyoutPalette};
use crate::flyouts::{FlyoutAction, FlyoutHitMap};
use crate::icons::draw_search_icon;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SearchTab {
    All,
    Apps,
    Docs,
    Settings,
    Web,
}

#[derive(Debug, Clone)]
pub struct SearchFlyoutState {
    pub language: Language,
    pub query: String,
    pub active_tab: SearchTab,
    pub recent_queries: Vec<String>,
    pub recent_files: Vec<FlyoutRecentFile>,
    pub top_apps: Vec<FlyoutAppEntry>,
    pub selected_idx: usize,
}

impl SearchFlyoutState {
    pub fn parity_fixture() -> Self {
        let sm = crate::flyouts::start_menu::StartMenuState::parity_fixture();
        Self {
            language: Language::En,
            query: String::new(),
            active_tab: SearchTab::All,
            recent_queries: vec!["Settings".into(), "Terminal".into(), "Display".into()],
            recent_files: sm.recent_files,
            top_apps: sm.pinned_apps.into_iter().take(9).collect(),
            selected_idx: 0,
        }
    }
}

pub fn paint_search_flyout(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &SearchFlyoutState,
    pal: &FlyoutPalette,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let is_id = state.language == Language::Id;
    let inner = bounds.inset(15.0, 15.0);

    // 1. Top Search Input (y=15..55, h=41px)
    let input_r = RectF::new(inner.x, inner.y, inner.w, 41.0);
    canvas.fill_rounded_rect(input_r, 20.5, pal.control_bg);
    canvas.stroke_rounded_rect(input_r.inset(0.5, 0.5), 20.0, pal.separator, 1.0);
    draw_search_icon(canvas, input_r.x + 14.0 + 8.0, input_r.center_y(), 16.0, pal.link);

    let has_query = !state.query.trim().is_empty();
    let placeholder = if is_id {
        "Ketik untuk mencari aplikasi, dokumen, atau pengaturan..."
    } else {
        "Type to search apps, documents, or settings..."
    };
    canvas.draw_text_ellipsis(
        RectF::new(input_r.x + 40.0, input_r.y, input_r.w - 76.0, input_r.h),
        if has_query { state.query.as_str() } else { placeholder },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.5,
            weight: 400,
            color: if has_query { pal.text } else { pal.text_2 },
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    if has_query {
        let clr_r = RectF::new(input_r.right() - 32.0, input_r.center_y() - 11.0, 22.0, 22.0);
        draw_x_icon(canvas, clr_r.center_x(), clr_r.center_y(), 14.0, pal.text_2);
        hits.push(clr_r, FlyoutAction::ClearSearch);
    }

    // 2. Category Filter Tabs (mt-3 mb-2 pb-2 border-b gap-1.5 -> sep at y=100)
    let tab_y = input_r.bottom() + 12.0;
    let tabs = [
        (SearchTab::All, if is_id { "Semua" } else { "All" }),
        (SearchTab::Apps, if is_id { "Aplikasi" } else { "Apps" }),
        (SearchTab::Docs, if is_id { "Dokumen" } else { "Documents" }),
        (SearchTab::Settings, if is_id { "Pengaturan" } else { "Settings" }),
        (SearchTab::Web, "Web"),
    ];
    let mut tx = inner.x;
    for (tab_id, lbl) in tabs {
        let active = state.active_tab == tab_id;
        let st = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 500,
            color: if active { pal.accent_text } else { pal.text_2 },
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        };
        let tw = canvas.measure_text(lbl, st, 110.0).width.ceil() + 24.0;
        let tr = RectF::new(tx, tab_y, tw, 24.0);
        if active {
            canvas.fill_rounded_rect(tr, 12.0, pal.accent);
        }
        canvas.draw_text(tr, lbl, st);
        hits.push(tr, FlyoutAction::SelectSearchTab(lbl.to_string()));
        tx += tw + 6.0;
    }

    let sep_y = tab_y + 24.0 + 8.0;
    canvas.fill_rect(RectF::new(inner.x, sep_y, inner.w, 1.0), pal.separator);

    // 3. Default Overview Grid (12-col: 5 left / 7 right, gap-3.5 = 14px)
    let body_top = sep_y + 15.0;
    let body_h = (inner.bottom() - body_top).max(40.0);
    let col_unit = (inner.w - 14.0) / 12.0;
    let left_w = col_unit * 5.0;
    let right_x = inner.x + left_w + 14.0;
    let right_w = inner.right() - right_x;

    // Left column: Search History + Recent Files
    let mut ly = body_top;
    let hdr_st = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 600,
        color: pal.text_2,
        align: TextAlign::Left,
        valign: VAlign::Center,
        no_wrap: true,
        ..Default::default()
    };

    if !state.recent_queries.is_empty() {
        canvas.draw_text(
            RectF::new(inner.x + 4.0, ly, left_w - 8.0, 17.0),
            if is_id { "RIWAYAT PENCARIAN" } else { "SEARCH HISTORY" },
            hdr_st,
        );
        ly += 25.0;
        for q in state.recent_queries.iter().take(6) {
            let qr = RectF::new(inner.x, ly, left_w - 4.0, 29.0);
            draw_clock_icon(canvas, qr.x + 17.0, qr.center_y(), 14.0, pal.text_2);
            canvas.draw_text_ellipsis(
                RectF::new(qr.x + 34.0, qr.y, qr.w - 40.0, qr.h),
                q,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.5,
                    weight: 400,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push(qr, FlyoutAction::SetSearchQuery(q.clone()));
            ly += 31.0;
        }
        ly += 15.0;
    }

    canvas.draw_text(
        RectF::new(inner.x + 4.0, ly, left_w - 8.0, 17.0),
        if is_id { "BERKAS TERBARU" } else { "RECENT FILES" },
        hdr_st,
    );
    ly += 25.0;
    for file in state.recent_files.iter().take(6) {
        if ly + 48.0 > inner.bottom() {
            break;
        }
        let fr = RectF::new(inner.x, ly, left_w - 4.0, 48.0);
        draw_file_doc_icon(canvas, fr.x + 18.0, fr.center_y(), 16.0, pal.link);
        canvas.draw_text_ellipsis(
            RectF::new(fr.x + 36.0, fr.y + 8.0, fr.w - 42.0, 17.0),
            &file.name,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.5,
                weight: 400,
                color: pal.text,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        let sub = format!("{} · {}", file.relative_time, file.folder);
        canvas.draw_text_ellipsis(
            RectF::new(fr.x + 36.0, fr.y + 25.0, fr.w - 42.0, 15.0),
            &sub,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 10.0,
                weight: 400,
                color: pal.text_2,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        hits.push(fr, FlyoutAction::OpenRecentFile(file.path.clone()));
        ly += 52.0;
    }

    // Vertical divider & Right column: Top Apps (3x3 cards, h=77px)
    canvas.fill_rect(RectF::new(right_x, body_top, 1.0, body_h), pal.separator);
    let rx = right_x + 15.0;
    let rw = (right_w - 15.0).max(40.0);
    canvas.draw_text(
        RectF::new(rx, body_top, rw, 17.0),
        if is_id { "APLIKASI POPULER" } else { "TOP APPS" },
        hdr_st,
    );

    let grid_y = body_top + 25.0;
    let gap = 8.0;
    let tile_w = (rw - gap * 2.0) / 3.0;
    let tile_h = 77.0;
    for (idx, app) in state.top_apps.iter().take(9).enumerate() {
        let col = idx % 3;
        let row = idx / 3;
        let tr = RectF::new(
            rx + col as f32 * (tile_w + gap),
            grid_y + row as f32 * (tile_h + gap),
            tile_w,
            tile_h,
        );
        paint_flyout_card(canvas, tr, pal.card_radius, pal);
        let ir = RectF::new(tr.center_x() - 14.0, tr.y + 12.0, 28.0, 28.0);
        if let Some(ref bmp) = app.icon_bitmap {
            canvas.draw_bitmap_bgra(ir, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
        } else {
            canvas.fill_rounded_rect(ir, 8.0, pal.chip_bg);
            let mono: String = app.name.chars().take(2).collect::<String>().to_uppercase();
            canvas.draw_text(
                ir,
                &mono,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 700,
                    color: pal.text,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
        }
        canvas.draw_text_ellipsis(
            RectF::new(tr.x + 8.0, ir.bottom() + 6.0, tr.w - 16.0, 15.0),
            &app.name,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.0,
                weight: 500,
                color: pal.text,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        hits.push(tr, FlyoutAction::LaunchApp(app.target_path.clone()));
    }
}
