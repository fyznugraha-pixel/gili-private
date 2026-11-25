use crate::flyouts::icons::{
    draw_chevron_right, draw_code2_icon, draw_file_doc_icon, draw_folder_outline, draw_image_icon,
    draw_power_icon, draw_user_icon,
};
use crate::flyouts::theme::{paint_flyout_chip, paint_flyout_shell, FlyoutPalette};
use crate::flyouts::{FlyoutAction, FlyoutHitMap};
use crate::icons::draw_search_icon;
use crate::model::DecodedAppBitmap;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct FlyoutAppEntry {
    pub id: String,
    pub name: String,
    pub target_path: String,
    pub icon_bitmap: Option<DecodedAppBitmap>,
}

#[derive(Debug, Clone)]
pub struct FlyoutRecentFile {
    pub id: String,
    pub name: String,
    pub folder: String,
    pub path: String,
    pub relative_time: String,
    pub kind: String,
    pub icon_bitmap: Option<DecodedAppBitmap>,
}

#[derive(Debug, Clone)]
pub struct StartMenuState {
    pub language: Language,
    pub username: String,
    pub pinned_apps: Vec<FlyoutAppEntry>,
    pub recent_files: Vec<FlyoutRecentFile>,
    pub show_power_menu: bool,
}

impl StartMenuState {
    pub fn parity_fixture() -> Self {
        Self {
            language: Language::En,
            username: "Faiz".into(),
            pinned_apps: [
                "File Explorer", "VS Code", "Terminal", "Chrome", "Spotify", "Settings",
                "Discord", "Notepad", "Calculator", "Figma", "Notion", "Slack",
            ]
            .iter()
            .enumerate()
            .map(|(i, n)| FlyoutAppEntry {
                id: format!("app-{i}"),
                name: (*n).into(),
                target_path: format!("C:\\Program Files\\{n}\\{n}.exe"),
                icon_bitmap: None,
            })
            .collect(),
            recent_files: vec![
                FlyoutRecentFile {
                    id: "f1".into(),
                    name: "gili-taskbar.rs".into(),
                    folder: "island".into(),
                    path: "D:\\kerjaan\\projek-ndiri\\island\\src-tauri\\crates\\gili-taskbar\\src\\lib.rs".into(),
                    relative_time: "5m ago".into(),
                    kind: "code".into(),
                    icon_bitmap: None,
                },
                FlyoutRecentFile {
                    id: "f2".into(),
                    name: "Architecture Plan.md".into(),
                    folder: "Documents".into(),
                    path: "C:\\Users\\faiz\\Documents\\Architecture Plan.md".into(),
                    relative_time: "1h ago".into(),
                    kind: "doc".into(),
                    icon_bitmap: None,
                },
                FlyoutRecentFile {
                    id: "f3".into(),
                    name: "Design Tokens".into(),
                    folder: "Desktop".into(),
                    path: "C:\\Users\\faiz\\Desktop\\Design Tokens".into(),
                    relative_time: "3h ago".into(),
                    kind: "folder".into(),
                    icon_bitmap: None,
                },
                FlyoutRecentFile {
                    id: "f4".into(),
                    name: "dock-preview.png".into(),
                    folder: "Pictures".into(),
                    path: "C:\\Users\\faiz\\Pictures\\dock-preview.png".into(),
                    relative_time: "Yesterday".into(),
                    kind: "image".into(),
                    icon_bitmap: None,
                },
            ],
            show_power_menu: false,
        }
    }
}

pub fn paint_start_menu(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &StartMenuState,
    pal: &FlyoutPalette,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let is_id = state.language == Language::Id;
    let pad = 15.0;
    let inner = bounds.inset(pad, pad);

    // 1. Top Search Pill Trigger (y=15..54, h=40px)
    let search_r = RectF::new(inner.x, inner.y, inner.w, 40.0);
    canvas.fill_rounded_rect(search_r, 20.0, pal.control_bg);
    canvas.stroke_rounded_rect(search_r.inset(0.5, 0.5), 19.5, pal.separator, 1.0);
    draw_search_icon(canvas, search_r.x + 14.0 + 8.0, search_r.center_y(), 16.0, pal.text_2);
    let placeholder = if is_id {
        "Cari aplikasi, file, atau pengaturan Windows..."
    } else {
        "Search apps, files, or Windows settings..."
    };
    canvas.draw_text_ellipsis(
        RectF::new(search_r.x + 40.0, search_r.y, search_r.w - 54.0, search_r.h),
        placeholder,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.0,
            weight: 400,
            color: pal.text_2,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push(search_r, FlyoutAction::SwitchTarget("search".into()));

    // Footer anchor (separator at y=574 on 640px flyout -> inner.bottom() - 51)
    let footer_h = 51.0;
    let footer_top = inner.bottom() - footer_h;

    // 2. Main Content Area (py-3 = 12px)
    let mut y = search_r.bottom() + 12.0;

    // Pinned Header (h=26px, mb-2.5=10px)
    let pinned_hdr_h = 26.0;
    canvas.draw_text(
        RectF::new(inner.x + 4.0, y, 160.0, pinned_hdr_h),
        if is_id { "Disematkan" } else { "Pinned" },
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
    let all_apps_lbl = if is_id { "Semua aplikasi" } else { "All apps" };
    let chip_st = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 500,
        color: pal.text_2,
        align: TextAlign::Left,
        valign: VAlign::Center,
        no_wrap: true,
        ..Default::default()
    };
    let all_w = canvas.measure_text(all_apps_lbl, chip_st, 120.0).width + 36.0;
    let all_r = RectF::new(inner.right() - 4.0 - all_w, y, all_w, 26.0);
    paint_flyout_chip(canvas, all_r, 6.0, false, pal);
    canvas.draw_text(RectF::new(all_r.x + 10.0, all_r.y, all_w - 22.0, all_r.h), all_apps_lbl, chip_st);
    draw_chevron_right(canvas, all_r.right() - 12.0, all_r.center_y(), 12.0, pal.text_2, 2.0);
    hits.push(all_r, FlyoutAction::SwitchTarget("search_apps".into()));

    y += pinned_hdr_h + 10.0;

    // Pinned 6-col Grid (gap-1.5 = 6px, p-2 + w-8 h-8 + mb-1.5 + text = 68px)
    let cols = 6usize;
    let gap = 6.0;
    let cell_w = (inner.w - gap * (cols as f32 - 1.0)) / cols as f32;
    let cell_h = 68.0;
    let visible_apps = state.pinned_apps.len().min(18);
    let rows = (visible_apps + cols - 1) / cols;
    for (idx, app) in state.pinned_apps.iter().take(18).enumerate() {
        let col = idx % cols;
        let row = idx / cols;
        let cr = RectF::new(
            inner.x + col as f32 * (cell_w + gap),
            y + row as f32 * (cell_h + gap),
            cell_w,
            cell_h,
        );
        let icon_r = RectF::new(cr.center_x() - 14.0, cr.y + 10.0, 28.0, 28.0);
        if let Some(ref bmp) = app.icon_bitmap {
            canvas.draw_bitmap_bgra(icon_r, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
        } else {
            canvas.fill_rounded_rect(icon_r, 8.0, pal.chip_bg);
            let mono: String = app.name.chars().take(2).collect::<String>().to_uppercase();
            canvas.draw_text(
                icon_r,
                &mono,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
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
            RectF::new(cr.x + 4.0, cr.y + 46.0, cr.w - 8.0, 14.0),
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
        hits.push(cr, FlyoutAction::LaunchApp(app.target_path.clone()));
    }

    y += rows as f32 * cell_h + rows.saturating_sub(1) as f32 * gap + 16.0;

    // 3. Recommended / Recent Files Section
    if y + 40.0 < footer_top {
        canvas.draw_text(
            RectF::new(inner.x + 4.0, y, 180.0, 18.0),
            if is_id { "Direkomendasikan" } else { "Recommended" },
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
        let more_lbl = if is_id { "Lainnya" } else { "More" };
        let more_w = canvas.measure_text(more_lbl, chip_st, 80.0).width + 16.0;
        let more_r = RectF::new(inner.right() - 4.0 - more_w, y, more_w, 18.0);
        canvas.draw_text(RectF::new(more_r.x, more_r.y, more_w - 14.0, more_r.h), more_lbl, chip_st);
        draw_chevron_right(canvas, more_r.right() - 6.0, more_r.center_y(), 12.0, pal.text_2, 2.0);
        hits.push(more_r, FlyoutAction::SwitchTarget("search".into()));
        y += 26.0;

        let f_col_w = (inner.w - 6.0) * 0.5;
        let f_row_h = 48.0;
        for (idx, file) in state.recent_files.iter().take(6).enumerate() {
            let col = idx % 2;
            let row = idx / 2;
            let fr = RectF::new(
                inner.x + col as f32 * (f_col_w + 6.0),
                y + row as f32 * (f_row_h + 6.0),
                f_col_w,
                f_row_h,
            );
            if fr.bottom() > footer_top - 4.0 {
                break;
            }
            let box_r = RectF::new(fr.x + 8.0, fr.center_y() - 16.0, 32.0, 32.0);
            canvas.fill_rounded_rect(box_r, 8.0, pal.chip_bg);
            if let Some(ref bmp) = file.icon_bitmap {
                canvas.draw_bitmap_bgra(box_r.inset(6.0, 6.0), bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
            } else {
                match file.kind.as_str() {
                    "folder" => draw_folder_outline(canvas, box_r.center_x(), box_r.center_y(), 16.0, pal.warning_text),
                    "code" => draw_code2_icon(canvas, box_r.center_x(), box_r.center_y(), 16.0, pal.link),
                    "image" => draw_image_icon(canvas, box_r.center_x(), box_r.center_y(), 16.0, pal.status_green),
                    _ => draw_file_doc_icon(canvas, box_r.center_x(), box_r.center_y(), 16.0, pal.link),
                }
            }
            let tx = box_r.right() + 10.0;
            let tw = (fr.right() - 8.0 - tx).max(20.0);
            canvas.draw_text_ellipsis(
                RectF::new(tx, fr.y + 8.0, tw, 16.0),
                &file.name,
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
            let sub = format!("{} · {}", file.relative_time, file.folder);
            canvas.draw_text_ellipsis(
                RectF::new(tx, fr.y + 24.0, tw, 14.0),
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
        }
    }

    // 4. Footer: border-t + User Profile + Power
    canvas.fill_rect(RectF::new(inner.x, footer_top, inner.w, 1.0), pal.separator);
    let fy = footer_top + 10.0;
    let user_r = RectF::new(inner.x, fy, 170.0, 36.0);
    let av_cx = user_r.x + 10.0 + 14.0;
    let av_cy = user_r.center_y();
    canvas.fill_circle(PointF::new(av_cx, av_cy), 14.0, pal.tile_active_bg);
    canvas.stroke_circle(PointF::new(av_cx, av_cy), 13.5, pal.tile_active_border, 1.0);
    draw_user_icon(canvas, av_cx, av_cy, 16.0, pal.link);

    let uname = if state.username.is_empty() {
        if is_id { "Pengguna" } else { "User" }
    } else {
        state.username.as_str()
    };
    let utx = av_cx + 14.0 + 10.0;
    canvas.draw_text_ellipsis(
        RectF::new(utx, user_r.y + 4.0, 120.0, 15.0),
        uname,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.0,
            weight: 500,
            color: pal.text,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    canvas.draw_text_ellipsis(
        RectF::new(utx, user_r.y + 19.0, 120.0, 13.0),
        if is_id { "Akun Windows" } else { "Windows Account" },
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
    hits.push(user_r, FlyoutAction::SystemTarget("ms-settings:yourinfo".into()));

    let pwr_r = RectF::new(inner.right() - 32.0, user_r.center_y() - 16.0, 32.0, 32.0);
    draw_power_icon(canvas, pwr_r.center_x(), pwr_r.center_y(), 16.0, pal.text);
    hits.push(pwr_r, FlyoutAction::TogglePowerMenu);

    if state.show_power_menu {
        let menu_r = RectF::new(inner.right() - 176.0, pwr_r.y - 144.0, 176.0, 136.0);
        canvas.fill_rounded_rect(menu_r, 12.0, pal.card_bg);
        canvas.stroke_rounded_rect(menu_r.inset(0.5, 0.5), 11.5, pal.separator, 1.0);
        let actions = [
            ("lock", if is_id { "Kunci" } else { "Lock" }, pal.text),
            ("sleep", if is_id { "Tidur" } else { "Sleep" }, pal.text),
            ("restart", if is_id { "Mulai ulang" } else { "Restart" }, pal.text),
            ("shutdown", if is_id { "Matikan" } else { "Shut down" }, pal.danger_text),
        ];
        for (i, (act, lbl, fg)) in actions.iter().enumerate() {
            let rr = RectF::new(menu_r.x + 4.0, menu_r.y + 4.0 + i as f32 * 32.0, menu_r.w - 8.0, 30.0);
            canvas.draw_text(
                RectF::new(rr.x + 12.0, rr.y, rr.w - 24.0, rr.h),
                lbl,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.5,
                    weight: 400,
                    color: *fg,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push(rr, FlyoutAction::PowerAction((*act).into()));
        }
    }
}
