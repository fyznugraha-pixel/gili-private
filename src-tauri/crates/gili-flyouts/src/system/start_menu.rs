use crate::icons::{
    draw_chevron_right, draw_doc_icon, draw_folder_icon, draw_lock_icon, draw_moon_icon,
    draw_power_icon, draw_refresh_icon, draw_search_icon, draw_user_icon,
};
use crate::model::{FlyoutAction, FlyoutBitmap, FlyoutHitMap, FlyoutUiRuntime};
use crate::theme::{paint_flyout_card, paint_flyout_chip, paint_flyout_shell, FlyoutPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct FlyoutAppEntry {
    pub id: String,
    pub name: String,
    pub target_path: String,
    pub lnk_path: Option<String>,
    pub arguments: Option<String>,
    pub icon_bitmap: Option<FlyoutBitmap>,
}

#[derive(Debug, Clone)]
pub struct FlyoutRecentFile {
    pub id: String,
    pub name: String,
    pub folder: String,
    pub path: String,
    pub relative_time: String,
    pub kind: String,
    pub icon_bitmap: Option<FlyoutBitmap>,
}

#[derive(Debug, Clone)]
pub struct StartMenuState {
    pub language: Language,
    pub username: String,
    pub pinned_apps: Vec<FlyoutAppEntry>,
    pub recent_files: Vec<FlyoutRecentFile>,
    pub show_power_menu: bool,
    pub loading: bool,
}

impl Default for StartMenuState {
    fn default() -> Self {
        Self {
            language: Language::En,
            username: std::env::var("USERNAME").unwrap_or_else(|_| "User".into()),
            pinned_apps: Vec::new(),
            recent_files: Vec::new(),
            show_power_menu: false,
            loading: false,
        }
    }
}

pub fn paint_start_menu(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &StartMenuState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let is_id = state.language == Language::Id;
    let inner = bounds.inset(16.0, 16.0);

    // 1. Search bar trigger (switches to Search flyout)
    let search_r = RectF::new(inner.x, inner.y, inner.w, 40.0);
    let search_hov = ui.is_hovered("start:search");
    canvas.fill_rounded_rect(search_r, 20.0, if search_hov { pal.item_hover } else { pal.control_bg });
    canvas.stroke_rounded_rect(search_r.inset(0.5, 0.5), 19.5, pal.control_border, 1.0);
    draw_search_icon(canvas, search_r.x + 20.0, search_r.center_y(), 15.0, pal.link);
    let ph = if is_id {
        "Ketik untuk mencari aplikasi, file, atau pengaturan..."
    } else {
        "Type to search apps, files, or settings..."
    };
    canvas.draw_text_ellipsis(
        RectF::new(search_r.x + 38.0, search_r.y, search_r.w - 48.0, search_r.h),
        ph,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.5,
            weight: 400,
            color: pal.text_muted,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push_hover(search_r, FlyoutAction::SwitchTarget("search".into()), "start:search");

    // 2. Scrollable content area (between search bar and footer)
    let footer_h = 52.0;
    let footer_y = inner.bottom() - footer_h;
    let body_rect = RectF::new(inner.x, search_r.bottom() + 14.0, inner.w, (footer_y - search_r.bottom() - 20.0).max(40.0));
    canvas.push_clip_rect(body_rect);
    hits.push_clip(body_rect);

    let mut y = body_rect.y - ui.scroll_y;

    // Pinned section header
    let pinned_title = if is_id { "Disematkan" } else { "Pinned" };
    canvas.draw_text(
        RectF::new(inner.x + 4.0, y, 160.0, 22.0),
        pinned_title,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.0,
            weight: 600,
            color: pal.text,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );

    let all_lbl = if is_id { "Semua aplikasi" } else { "All apps" };
    let all_w = 108.0;
    let all_r = RectF::new(inner.right() - all_w, y - 1.0, all_w, 24.0);
    paint_flyout_chip(canvas, all_r, 8.0, pal, ui.is_hovered("start:all_apps"));
    canvas.draw_text(
        RectF::new(all_r.x + 8.0, all_r.y, all_r.w - 22.0, all_r.h),
        all_lbl,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 500,
            color: pal.text_2,
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    draw_chevron_right(canvas, all_r.right() - 12.0, all_r.center_y(), 11.0, pal.text_muted);
    hits.push_hover(all_r, FlyoutAction::SwitchTarget("search_apps".into()), "start:all_apps");

    y += 30.0;

    // Pinned 6-col grid (with loading skeleton & empty fallback)
    let cols = 6usize;
    let gap = 6.0;
    let tile_w = (inner.w - gap * (cols as f32 - 1.0)) / cols as f32;
    let tile_h = 74.0;

    if state.loading {
        for idx in 0..12usize {
            let r = idx / cols;
            let c = idx % cols;
            let tr = RectF::new(inner.x + c as f32 * (tile_w + gap), y + r as f32 * (tile_h + gap), tile_w, tile_h);
            canvas.fill_rounded_rect(tr, 12.0, pal.subtle_bg);
            canvas.fill_rounded_rect(RectF::new(tr.center_x() - 16.0, tr.y + 12.0, 32.0, 32.0), 8.0, pal.chip_bg);
            canvas.fill_rounded_rect(RectF::new(tr.x + 14.0, tr.y + 52.0, tr.w - 28.0, 8.0), 4.0, pal.chip_bg);
        }
        y += 2.0 * (tile_h + gap) + 10.0;
    } else if state.pinned_apps.is_empty() {
        let empty_r = RectF::new(inner.x, y, inner.w, 60.0);
        paint_flyout_card(canvas, empty_r, pal, Some(12.0));
        canvas.draw_text(
            empty_r,
            if is_id { "Belum ada aplikasi disematkan." } else { "No pinned apps found." },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.5,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        y += 72.0;
    } else {
        let rows = state.pinned_apps.len().div_ceil(cols);
        for (idx, app) in state.pinned_apps.iter().enumerate() {
            let r = idx / cols;
            let c = idx % cols;
            let tr = RectF::new(inner.x + c as f32 * (tile_w + gap), y + r as f32 * (tile_h + gap), tile_w, tile_h);
            let hk = format!("start:app:{idx}");
            if ui.is_hovered(&hk) {
                canvas.fill_rounded_rect(tr, 12.0, pal.item_hover);
            }
            let icon_r = RectF::new(tr.center_x() - 16.0, tr.y + 10.0, 32.0, 32.0);
            if let Some(ref bmp) = app.icon_bitmap {
                canvas.draw_bitmap_bgra(icon_r, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
            } else {
                canvas.fill_rounded_rect(icon_r, 8.0, pal.tile_active_bg);
                let initial = app.name.chars().next().unwrap_or('A').to_ascii_uppercase().to_string();
                canvas.draw_text(
                    icon_r,
                    &initial,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 14.0,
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
                RectF::new(tr.x + 3.0, tr.y + 47.0, tr.w - 6.0, 22.0),
                &app.name,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 500,
                    color: pal.text_2,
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
        y += rows as f32 * (tile_h + gap) + 12.0;
    }

    // Recent files section
    let rec_title = if is_id { "Direkomendasikan" } else { "Recommended" };
    canvas.draw_text(
        RectF::new(inner.x + 4.0, y, 200.0, 22.0),
        rec_title,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.0,
            weight: 600,
            color: pal.text,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    y += 28.0;

    if state.recent_files.is_empty() {
        let empty_r = RectF::new(inner.x, y, inner.w, 48.0);
        paint_flyout_card(canvas, empty_r, pal, Some(12.0));
        canvas.draw_text(
            empty_r,
            if is_id { "Belum ada file terbaru." } else { "No recent files yet." },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.5,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        y += 56.0;
    } else {
        let col_w = (inner.w - 8.0) * 0.5;
        let row_h = 46.0;
        for (idx, file) in state.recent_files.iter().enumerate() {
            let r = idx / 2;
            let c = idx % 2;
            let fr = RectF::new(inner.x + c as f32 * (col_w + 8.0), y + r as f32 * (row_h + 6.0), col_w, row_h);
            let hk = format!("start:rec:{idx}");
            if ui.is_hovered(&hk) {
                canvas.fill_rounded_rect(fr, 10.0, pal.item_hover);
            }
            let ic = RectF::new(fr.x + 8.0, fr.center_y() - 13.0, 26.0, 26.0);
            if let Some(ref bmp) = file.icon_bitmap {
                canvas.draw_bitmap_bgra(ic, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
            } else {
                canvas.fill_rounded_rect(ic, 7.0, pal.subtle_bg);
                if file.kind == "folder" {
                    draw_folder_icon(canvas, ic.center_x(), ic.center_y(), 14.0, pal.warning_text);
                } else {
                    draw_doc_icon(canvas, ic.center_x(), ic.center_y(), 14.0, pal.link);
                }
            }
            canvas.draw_text_ellipsis(
                RectF::new(ic.right() + 8.0, fr.y + 6.0, fr.w - 46.0, 17.0),
                &file.name,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.5,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let sub = format!("{} · {}", file.folder, file.relative_time);
            canvas.draw_text_ellipsis(
                RectF::new(ic.right() + 8.0, fr.y + 23.0, fr.w - 46.0, 15.0),
                &sub,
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
            hits.push_hover(fr, FlyoutAction::OpenRecentFile(file.path.clone()), hk);
        }
        let rec_rows = state.recent_files.len().div_ceil(2);
        y += rec_rows as f32 * (row_h + 6.0) + 8.0;
    }

    let content_end = y + ui.scroll_y;
    hits.max_scroll_y = (content_end - body_rect.bottom()).max(0.0);
    hits.pop_clip();
    canvas.pop_clip();

    // 3. Footer bar (user profile + power menu trigger)
    canvas.fill_rect(RectF::new(inner.x, footer_y, inner.w, 1.0), pal.separator);
    let user_r = RectF::new(inner.x + 2.0, footer_y + 10.0, 200.0, 36.0);
    if ui.is_hovered("start:user") {
        canvas.fill_rounded_rect(user_r, 10.0, pal.item_hover);
    }
    let av = RectF::new(user_r.x + 6.0, user_r.center_y() - 13.0, 26.0, 26.0);
    canvas.fill_rounded_rect(av, 13.0, pal.tile_active_bg);
    draw_user_icon(canvas, av.center_x(), av.center_y(), 13.0, pal.link);
    canvas.draw_text_ellipsis(
        RectF::new(av.right() + 9.0, user_r.y, user_r.w - 42.0, user_r.h),
        &state.username,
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
    hits.push_hover(user_r, FlyoutAction::SystemTarget("ms-settings:yourinfo".into()), "start:user");

    let pwr_r = RectF::new(inner.right() - 38.0, footer_y + 10.0, 36.0, 36.0);
    paint_flyout_chip(canvas, pwr_r, 10.0, pal, ui.is_hovered("start:power") || state.show_power_menu);
    draw_power_icon(canvas, pwr_r.center_x(), pwr_r.center_y(), 15.0, pal.text);
    hits.push_hover(pwr_r, FlyoutAction::TogglePowerMenu, "start:power");

    // 4. Power menu overlay with icons + 2-step confirmation for Restart / Shut down
    if state.show_power_menu {
        let menu_w = 188.0;
        let menu_h = 152.0;
        let menu_r = RectF::new(inner.right() - menu_w, footer_y - menu_h - 6.0, menu_w, menu_h);
        paint_flyout_card(canvas, menu_r, pal, Some(14.0));
        hits.push(menu_r, FlyoutAction::Consume);
        let actions: [(&str, &str, &str, bool); 4] = [
            ("lock", if is_id { "Kunci" } else { "Lock" }, "lock", false),
            ("sleep", if is_id { "Tidur" } else { "Sleep" }, "sleep", false),
            ("restart", if is_id { "Mulai ulang" } else { "Restart" }, "restart", true),
            ("shutdown", if is_id { "Matikan" } else { "Shut down" }, "shutdown", true),
        ];
        for (i, (act_id, label, icon_kind, needs_confirm)) in actions.iter().enumerate() {
            let rr = RectF::new(menu_r.x + 6.0, menu_r.y + 6.0 + i as f32 * 35.0, menu_w - 12.0, 32.0);
            let confirming = *needs_confirm && ui.confirm_power_action.as_deref() == Some(*act_id);
            let hk = format!("start:pwr:{act_id}");
            if confirming {
                canvas.fill_rounded_rect(rr, 8.0, pal.danger_bg);
            } else if ui.is_hovered(&hk) {
                canvas.fill_rounded_rect(rr, 8.0, pal.item_hover);
            }
            let ic_col = if confirming { pal.danger_text } else { pal.text_2 };
            match *icon_kind {
                "lock" => draw_lock_icon(canvas, rr.x + 15.0, rr.center_y(), 13.0, ic_col),
                "sleep" => draw_moon_icon(canvas, rr.x + 15.0, rr.center_y(), 13.0, ic_col),
                "restart" => draw_refresh_icon(canvas, rr.x + 15.0, rr.center_y(), 13.0, ic_col),
                _ => draw_power_icon(canvas, rr.x + 15.0, rr.center_y(), 13.0, ic_col),
            }
            canvas.draw_text_ellipsis(
                RectF::new(rr.x + 30.0, rr.y, if confirming { rr.w - 94.0 } else { rr.w - 36.0 }, rr.h),
                label,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.5,
                    weight: if confirming { 600 } else { 500 },
                    color: if confirming { pal.danger_text } else { pal.text },
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            if confirming {
                let badge = RectF::new(rr.right() - 62.0, rr.y + 6.0, 58.0, 20.0);
                canvas.fill_rounded_rect(badge, 6.0, RgbaColor::rgb(220, 38, 38));
                canvas.draw_text(
                    badge,
                    if is_id { "Klik lagi" } else { "Confirm" },
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 9.5,
                        weight: 600,
                        color: RgbaColor::WHITE,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
            }
            hits.push_hover(rr, FlyoutAction::PowerAction((*act_id).into()), hk);
        }
    }
}
