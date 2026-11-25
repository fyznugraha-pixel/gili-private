use crate::icons::{
    draw_doc_icon, draw_external_link_icon, draw_folder_icon, draw_search_icon, draw_settings_gear,
    draw_x_icon,
};
use crate::model::{FlyoutAction, FlyoutBitmap, FlyoutHitMap, FlyoutUiRuntime};
use crate::system::start_menu::{FlyoutAppEntry, FlyoutRecentFile};
use crate::theme::{paint_flyout_card, paint_flyout_shell, FlyoutPalette};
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

impl SearchTab {
    pub fn canonical_id(self) -> &'static str {
        match self {
            Self::All => "all",
            Self::Apps => "apps",
            Self::Docs => "docs",
            Self::Settings => "settings",
            Self::Web => "web",
        }
    }

    pub fn from_id(raw: &str) -> Self {
        match raw.trim().to_ascii_lowercase().as_str() {
            "apps" | "aplikasi" => Self::Apps,
            "docs" | "documents" | "dokumen" => Self::Docs,
            "settings" | "pengaturan" => Self::Settings,
            "web" => Self::Web,
            _ => Self::All,
        }
    }
}

#[derive(Debug, Clone)]
pub struct SearchResultItem {
    pub kind: &'static str,
    pub title: String,
    pub subtitle: String,
    pub action: FlyoutAction,
    pub icon: Option<FlyoutBitmap>,
}

#[derive(Debug, Clone)]
pub struct SearchFlyoutState {
    pub language: Language,
    pub query: String,
    pub active_tab: SearchTab,
    pub recent_queries: Vec<String>,
    pub recent_files: Vec<FlyoutRecentFile>,
    pub top_apps: Vec<FlyoutAppEntry>,
    pub all_apps: Vec<FlyoutAppEntry>,
    pub selected_idx: usize,
}

impl Default for SearchFlyoutState {
    fn default() -> Self {
        Self {
            language: Language::En,
            query: String::new(),
            active_tab: SearchTab::All,
            recent_queries: vec!["Settings".into(), "Terminal".into(), "Display".into()],
            recent_files: Vec::new(),
            top_apps: Vec::new(),
            all_apps: Vec::new(),
            selected_idx: 0,
        }
    }
}

const WINDOWS_SETTINGS_SHORTCUTS: [(&str, &str, &str); 18] = [
    ("Display Settings", "Pengaturan Layar", "ms-settings:display"),
    ("Sound Settings", "Pengaturan Suara", "ms-settings:sound"),
    ("Wi-Fi & Network", "Wi-Fi & Jaringan", "ms-settings:network-wifi"),
    ("Bluetooth & Devices", "Bluetooth & Perangkat", "ms-settings:bluetooth"),
    ("Notifications", "Notifikasi", "ms-settings:notifications"),
    ("Focus Assist / DND", "Mode Fokus", "ms-settings:quiethours"),
    ("Power & Battery", "Daya & Baterai", "ms-settings:powersleep"),
    ("Storage", "Penyimpanan", "ms-settings:storagesense"),
    ("Personalization", "Personalisasi", "ms-settings:personalization"),
    ("Installed Apps", "Aplikasi Terpasang", "ms-settings:appsfeatures"),
    ("Default Apps", "Aplikasi Default", "ms-settings:defaultapps"),
    ("Startup Apps", "Aplikasi Startup", "ms-settings:startupapps"),
    ("Date & Time", "Tanggal & Waktu", "ms-settings:dateandtime"),
    ("Privacy & Security", "Privasi & Keamanan", "ms-settings:privacy"),
    ("Windows Update", "Pembaruan Windows", "ms-settings:windowsupdate"),
    ("Accessibility", "Aksesibilitas", "ms-settings:easeofaccess-display"),
    ("VPN Settings", "Pengaturan VPN", "ms-settings:network-vpn"),
    ("Taskbar Settings", "Pengaturan Taskbar", "ms-settings:taskbar"),
];

pub fn build_filtered_results(state: &SearchFlyoutState) -> Vec<SearchResultItem> {
    let q = state.query.trim().to_ascii_lowercase();
    let is_id = state.language == Language::Id;
    let mut out = Vec::new();

    let include_apps = matches!(state.active_tab, SearchTab::All | SearchTab::Apps);
    let include_docs = matches!(state.active_tab, SearchTab::All | SearchTab::Docs);
    let include_settings = matches!(state.active_tab, SearchTab::All | SearchTab::Settings);
    let include_web = matches!(state.active_tab, SearchTab::All | SearchTab::Web);

    if include_apps {
        let source = if !state.all_apps.is_empty() {
            &state.all_apps
        } else {
            &state.top_apps
        };
        let mut matches: Vec<(u8, &FlyoutAppEntry)> = source
            .iter()
            .filter_map(|app| {
                if q.is_empty() {
                    return Some((2, app));
                }
                let low = app.name.to_ascii_lowercase();
                if low == q {
                    Some((0, app))
                } else if low.starts_with(&q) {
                    Some((1, app))
                } else if low.contains(&q) || app.target_path.to_ascii_lowercase().contains(&q) {
                    Some((2, app))
                } else {
                    None
                }
            })
            .collect();
        matches.sort_by(|a, b| a.0.cmp(&b.0).then_with(|| a.1.name.cmp(&b.1.name)));
        let cap = if state.active_tab == SearchTab::Apps { 60 } else { 8 };
        for (_, app) in matches.into_iter().take(cap) {
            out.push(SearchResultItem {
                kind: "app",
                title: app.name.clone(),
                subtitle: app.target_path.clone(),
                action: FlyoutAction::LaunchApp {
                    target_path: app.target_path.clone(),
                    lnk_path: app.lnk_path.clone(),
                    arguments: app.arguments.clone(),
                },
                icon: app.icon_bitmap.clone(),
            });
        }
    }

    if include_docs {
        for f in state
            .recent_files
            .iter()
            .filter(|f| {
                q.is_empty()
                    || f.name.to_ascii_lowercase().contains(&q)
                    || f.folder.to_ascii_lowercase().contains(&q)
            })
            .take(12)
        {
            out.push(SearchResultItem {
                kind: "doc",
                title: f.name.clone(),
                subtitle: f.path.clone(),
                action: FlyoutAction::OpenRecentFile(f.path.clone()),
                icon: f.icon_bitmap.clone(),
            });
        }
    }

    if include_settings {
        for (en, id, uri) in WINDOWS_SETTINGS_SHORTCUTS {
            let label = if is_id { id } else { en };
            if q.is_empty()
                || en.to_ascii_lowercase().contains(&q)
                || id.to_ascii_lowercase().contains(&q)
                || uri.contains(&q)
            {
                out.push(SearchResultItem {
                    kind: "settings",
                    title: label.to_string(),
                    subtitle: uri.to_string(),
                    action: FlyoutAction::SystemTarget(uri.to_string()),
                    icon: None,
                });
            }
        }
    }

    if include_web && !state.query.trim().is_empty() {
        let encoded = percent_encode_query_component(state.query.trim());
        let url = format!("https://www.google.com/search?q={encoded}");
        out.push(SearchResultItem {
            kind: "web",
            title: if is_id {
                format!("Cari di Google: \"{}\"", state.query.trim())
            } else {
                format!("Search Google for \"{}\"", state.query.trim())
            },
            subtitle: url.clone(),
            action: FlyoutAction::OpenUrl(url),
            icon: None,
        });
    }

    out
}

pub fn percent_encode_query_component(raw: &str) -> String {
    let mut out = String::with_capacity(raw.len() + 8);
    for b in raw.bytes() {
        match b {
            b'A'..=b'Z' | b'a'..=b'z' | b'0'..=b'9' | b'-' | b'_' | b'.' | b'~' => {
                out.push(b as char);
            }
            b' ' => out.push('+'),
            _ => {
                const HEX: &[u8; 16] = b"0123456789ABCDEF";
                out.push('%');
                out.push(HEX[(b >> 4) as usize] as char);
                out.push(HEX[(b & 0x0F) as usize] as char);
            }
        }
    }
    out
}

pub fn paint_search_flyout(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &SearchFlyoutState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let is_id = state.language == Language::Id;
    let inner = bounds.inset(15.0, 15.0);

    // 1. Live search input bar
    let input_r = RectF::new(inner.x, inner.y, inner.w, 41.0);
    let focused = ui.active_input_id.as_deref() == Some("search:query");
    canvas.fill_rounded_rect(input_r, 20.5, pal.control_bg);
    canvas.stroke_rounded_rect(
        input_r.inset(0.5, 0.5),
        20.0,
        if focused { pal.accent } else { pal.control_border },
        if focused { 1.4 } else { 1.0 },
    );
    draw_search_icon(canvas, input_r.x + 22.0, input_r.center_y(), 16.0, pal.link);

    let has_query = !state.query.is_empty();
    let placeholder = if is_id {
        "Ketik untuk mencari aplikasi, dokumen, atau pengaturan..."
    } else {
        "Type to search apps, documents, or settings..."
    };
    let display_text = if has_query && focused {
        format!("{}|", state.query)
    } else if has_query {
        state.query.clone()
    } else if focused {
        "|".into()
    } else {
        placeholder.into()
    };
    canvas.draw_text_ellipsis(
        RectF::new(input_r.x + 40.0, input_r.y, input_r.w - 76.0, input_r.h),
        &display_text,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.5,
            weight: 400,
            color: if has_query || focused { pal.text } else { pal.text_muted },
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push(input_r, FlyoutAction::FocusInput("search:query".into()));
    if has_query {
        let clr_r = RectF::new(input_r.right() - 32.0, input_r.center_y() - 11.0, 22.0, 22.0);
        if ui.is_hovered("search:clear") {
            canvas.fill_rounded_rect(clr_r, 11.0, pal.item_hover);
        }
        draw_x_icon(canvas, clr_r.center_x(), clr_r.center_y(), 13.0, pal.text_2);
        hits.push_hover(clr_r, FlyoutAction::ClearSearch, "search:clear");
    }

    // 2. Category tabs using canonical IDs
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
        let hk = format!("search:tab:{}", tab_id.canonical_id());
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
        } else if ui.is_hovered(&hk) {
            canvas.fill_rounded_rect(tr, 12.0, pal.item_hover);
        }
        canvas.draw_text(tr, lbl, st);
        hits.push_hover(tr, FlyoutAction::SelectSearchTab(tab_id.canonical_id().into()), hk);
        tx += tw + 6.0;
    }

    let sep_y = tab_y + 32.0;
    canvas.fill_rect(RectF::new(inner.x, sep_y, inner.w, 1.0), pal.separator);

    let body = RectF::new(inner.x, sep_y + 10.0, inner.w, (inner.bottom() - sep_y - 10.0).max(40.0));
    let show_overview = state.query.trim().is_empty() && state.active_tab == SearchTab::All;

    if show_overview {
        paint_overview(canvas, body, state, pal, ui, hits);
    } else {
        paint_split_results(canvas, body, state, pal, ui, hits);
    }
}

fn paint_overview(
    canvas: &mut GfxCanvas<'_>,
    body: RectF,
    state: &SearchFlyoutState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    let is_id = state.language == Language::Id;
    canvas.push_clip_rect(body);
    hits.push_clip(body);

    let left_w = (body.w * 0.44).round();
    let right_x = body.x + left_w + 14.0;
    let right_w = (body.right() - right_x).max(120.0);

    // Left: Recent searches + Recent files
    let mut ly = body.y - ui.scroll_y;
    canvas.draw_text(
        RectF::new(body.x, ly, left_w, 20.0),
        if is_id { "Pencarian terakhir" } else { "Recent searches" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 600,
            color: pal.text_2,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    ly += 24.0;
    for (idx, q) in state.recent_queries.iter().take(5).enumerate() {
        let rr = RectF::new(body.x, ly, left_w, 32.0);
        let hk = format!("search:rq:{idx}");
        if ui.is_hovered(&hk) {
            canvas.fill_rounded_rect(rr, 8.0, pal.item_hover);
        }
        draw_search_icon(canvas, rr.x + 14.0, rr.center_y(), 12.0, pal.text_muted);
        canvas.draw_text_ellipsis(
            RectF::new(rr.x + 28.0, rr.y, rr.w - 34.0, rr.h),
            q,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.5,
                weight: 500,
                color: pal.text,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        hits.push_hover(rr, FlyoutAction::SubmitInput(format!("search_fill:{q}")), hk);
        ly += 34.0;
    }

    ly += 10.0;
    canvas.draw_text(
        RectF::new(body.x, ly, left_w, 20.0),
        if is_id { "File terbaru" } else { "Recent files" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 600,
            color: pal.text_2,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    ly += 24.0;
    for (idx, f) in state.recent_files.iter().take(6).enumerate() {
        let fr = RectF::new(body.x, ly, left_w, 38.0);
        let hk = format!("search:rf:{idx}");
        if ui.is_hovered(&hk) {
            canvas.fill_rounded_rect(fr, 8.0, pal.item_hover);
        }
        let ic = RectF::new(fr.x + 6.0, fr.center_y() - 11.0, 22.0, 22.0);
        if let Some(ref bmp) = f.icon_bitmap {
            canvas.draw_bitmap_bgra(ic, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
        } else if f.kind == "folder" {
            draw_folder_icon(canvas, ic.center_x(), ic.center_y(), 13.0, pal.warning_text);
        } else {
            draw_doc_icon(canvas, ic.center_x(), ic.center_y(), 13.0, pal.link);
        }
        canvas.draw_text_ellipsis(
            RectF::new(ic.right() + 8.0, fr.y + 4.0, fr.w - 38.0, 16.0),
            &f.name,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.5,
                weight: 500,
                color: pal.text,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        canvas.draw_text_ellipsis(
            RectF::new(ic.right() + 8.0, fr.y + 20.0, fr.w - 38.0, 14.0),
            &f.folder,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 9.5,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        hits.push_hover(fr, FlyoutAction::OpenRecentFile(f.path.clone()), hk);
        ly += 40.0;
    }

    // Right: Top apps 3x3 card grid
    let mut ry = body.y - ui.scroll_y;
    canvas.draw_text(
        RectF::new(right_x, ry, right_w, 20.0),
        if is_id { "Aplikasi teratas" } else { "Top apps" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 600,
            color: pal.text_2,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    ry += 26.0;
    let gap = 8.0;
    let cw = (right_w - gap * 2.0) / 3.0;
    let ch = 82.0;
    for (idx, app) in state.top_apps.iter().take(9).enumerate() {
        let r = idx / 3;
        let c = idx % 3;
        let tr = RectF::new(right_x + c as f32 * (cw + gap), ry + r as f32 * (ch + gap), cw, ch);
        let hk = format!("search:top:{idx}");
        paint_flyout_card(canvas, tr, pal, Some(12.0));
        if ui.is_hovered(&hk) {
            canvas.fill_rounded_rect(tr, 12.0, pal.item_hover);
        }
        let ir = RectF::new(tr.center_x() - 15.0, tr.y + 12.0, 30.0, 30.0);
        if let Some(ref bmp) = app.icon_bitmap {
            canvas.draw_bitmap_bgra(ir, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
        } else {
            canvas.fill_rounded_rect(ir, 8.0, pal.tile_active_bg);
            let ch_s = app.name.chars().next().unwrap_or('A').to_ascii_uppercase().to_string();
            canvas.draw_text(
                ir,
                &ch_s,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 13.0,
                    weight: 700,
                    color: pal.link,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
        }
        canvas.draw_text_ellipsis(
            RectF::new(tr.x + 6.0, tr.y + 48.0, tr.w - 12.0, 22.0),
            &app.name,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 10.5,
                weight: 500,
                color: pal.text,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        hits.push_hover(
            tr,
            FlyoutAction::LaunchApp {
                target_path: app.target_path.clone(),
                lnk_path: app.lnk_path.clone(),
                arguments: app.arguments.clone(),
            },
            hk,
        );
    }

    let max_y = ly.max(ry + 3.0 * (ch + gap)) + ui.scroll_y;
    hits.max_scroll_y = (max_y - body.bottom()).max(0.0);
    hits.pop_clip();
    canvas.pop_clip();
}

fn paint_split_results(
    canvas: &mut GfxCanvas<'_>,
    body: RectF,
    state: &SearchFlyoutState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    let is_id = state.language == Language::Id;
    let results = build_filtered_results(state);
    if results.is_empty() {
        canvas.draw_text(
            body,
            if is_id { "Tidak ada hasil yang cocok." } else { "No matching results found." },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.5,
                weight: 500,
                color: pal.text_muted,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        return;
    }

    // 7-col results list + 5-col detail preview card
    let left_w = ((body.w - 12.0) * (7.0 / 12.0)).round();
    let list_rect = RectF::new(body.x, body.y, left_w, body.h);
    let detail_rect = RectF::new(list_rect.right() + 12.0, body.y, body.right() - list_rect.right() - 12.0, body.h);
    let sel = state.selected_idx.min(results.len() - 1);

    canvas.push_clip_rect(list_rect);
    hits.push_clip(list_rect);
    hits.viewport_h = list_rect.h;
    let mut y = list_rect.y - ui.scroll_y;
    let row_h = 44.0;
    for (idx, item) in results.iter().enumerate() {
        let rr = RectF::new(list_rect.x, y, list_rect.w, row_h);
        let hk = format!("search:res:{idx}");
        let is_sel = idx == sel;
        if is_sel {
            canvas.fill_rounded_rect(rr, 10.0, pal.item_selected);
            canvas.stroke_rounded_rect(rr.inset(0.5, 0.5), 9.5, pal.tile_active_border, 1.0);
        } else if ui.is_hovered(&hk) {
            canvas.fill_rounded_rect(rr, 10.0, pal.item_hover);
        }
        let ic = RectF::new(rr.x + 8.0, rr.center_y() - 12.0, 24.0, 24.0);
        if let Some(ref bmp) = item.icon {
            canvas.draw_bitmap_bgra(ic, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
        } else {
            canvas.fill_rounded_rect(ic, 6.0, pal.subtle_bg);
            match item.kind {
                "settings" => draw_settings_gear(canvas, ic.center_x(), ic.center_y(), 13.0, pal.link),
                "web" => draw_external_link_icon(canvas, ic.center_x(), ic.center_y(), 12.0, pal.link),
                "doc" => draw_doc_icon(canvas, ic.center_x(), ic.center_y(), 13.0, pal.link),
                _ => draw_search_icon(canvas, ic.center_x(), ic.center_y(), 12.0, pal.link),
            }
        }
        canvas.draw_text_ellipsis(
            RectF::new(ic.right() + 9.0, rr.y + 5.0, rr.w - 46.0, 17.0),
            &item.title,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.0,
                weight: 600,
                color: pal.text,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        canvas.draw_text_ellipsis(
            RectF::new(ic.right() + 9.0, rr.y + 22.0, rr.w - 46.0, 15.0),
            &item.subtitle,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 10.0,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        let click_action = if is_sel {
            item.action.clone()
        } else {
            FlyoutAction::SelectSearchResult(idx)
        };
        hits.push_hover(rr, click_action, hk);
        y += row_h + 4.0;
    }
    hits.max_scroll_y = ((y + ui.scroll_y) - list_rect.bottom()).max(0.0);
    hits.pop_clip();
    canvas.pop_clip();

    // Right: Detail preview panel
    let chosen = &results[sel];
    paint_flyout_card(canvas, detail_rect, pal, Some(14.0));
    let ic = RectF::new(detail_rect.center_x() - 24.0, detail_rect.y + 28.0, 48.0, 48.0);
    if let Some(ref bmp) = chosen.icon {
        canvas.draw_bitmap_bgra(ic, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
    } else {
        canvas.fill_rounded_rect(ic, 12.0, pal.tile_active_bg);
        match chosen.kind {
            "settings" => draw_settings_gear(canvas, ic.center_x(), ic.center_y(), 22.0, pal.link),
            "web" => draw_external_link_icon(canvas, ic.center_x(), ic.center_y(), 20.0, pal.link),
            "doc" => draw_doc_icon(canvas, ic.center_x(), ic.center_y(), 22.0, pal.link),
            _ => draw_search_icon(canvas, ic.center_x(), ic.center_y(), 20.0, pal.link),
        }
    }
    canvas.draw_text_ellipsis(
        RectF::new(detail_rect.x + 14.0, ic.bottom() + 14.0, detail_rect.w - 28.0, 22.0),
        &chosen.title,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.5,
            weight: 600,
            color: pal.text,
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    canvas.draw_text_ellipsis(
        RectF::new(detail_rect.x + 14.0, ic.bottom() + 38.0, detail_rect.w - 28.0, 34.0),
        &chosen.subtitle,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.5,
            weight: 400,
            color: pal.text_muted,
            align: TextAlign::Center,
            valign: VAlign::Top,
            ..Default::default()
        },
    );
    let open_btn = RectF::new(detail_rect.x + 16.0, ic.bottom() + 86.0, detail_rect.w - 32.0, 34.0);
    canvas.fill_rounded_rect(
        open_btn,
        10.0,
        if ui.is_hovered("search:open") { pal.accent_hover } else { pal.accent },
    );
    canvas.draw_text(
        open_btn,
        if is_id { "Buka" } else { "Open" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.0,
            weight: 600,
            color: pal.accent_text,
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push_hover(open_btn, chosen.action.clone(), "search:open");
}
