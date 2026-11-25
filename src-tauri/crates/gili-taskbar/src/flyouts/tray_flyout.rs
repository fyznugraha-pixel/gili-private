use crate::flyouts::icons::{draw_chevron_up, draw_external_link_icon, draw_refresh_icon, draw_settings_gear};
use crate::flyouts::theme::{paint_flyout_shell, FlyoutPalette};
use crate::flyouts::{FlyoutAction, FlyoutHitMap};
use crate::model::DecodedAppBitmap;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct TrayAppItem {
    pub pid: u32,
    pub name: String,
    pub process_name: String,
    pub exe_path: Option<String>,
    pub hwnd: Option<isize>,
    pub is_system_tray: bool,
    pub is_background_tray: bool,
    pub can_close: bool,
    pub icon_bitmap: Option<DecodedAppBitmap>,
}

#[derive(Debug, Clone)]
pub struct TrayFlyoutState {
    pub language: Language,
    pub apps: Vec<TrayAppItem>,
}

impl TrayFlyoutState {
    pub fn parity_fixture() -> Self {
        let items = [
            ("NVIDIA", true, false),
            ("Discord", true, true),
            ("Spotify", false, true),
            ("Steam", true, true),
            ("Bluetooth", true, false),
            ("OneDrive", true, false),
            ("Gili", true, false),
            ("Docker", false, true),
        ];
        Self {
            language: Language::En,
            apps: items
                .iter()
                .enumerate()
                .map(|(i, (name, is_sys, can_close))| TrayAppItem {
                    pid: 1000 + i as u32,
                    name: (*name).into(),
                    process_name: format!("{}.exe", name.to_lowercase()),
                    exe_path: None,
                    hwnd: None,
                    is_system_tray: *is_sys,
                    is_background_tray: !*is_sys,
                    can_close: *can_close,
                    icon_bitmap: None,
                })
                .collect(),
        }
    }
}

pub fn paint_tray_flyout(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &TrayFlyoutState,
    pal: &FlyoutPalette,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let is_id = state.language == Language::Id;
    let inner = bounds.inset(15.0, 15.0);

    // 1. Header (h-7 = 28px, pb-1.5 border-b)
    let hdr_h = 28.0;
    canvas.draw_text(
        RectF::new(inner.x + 4.0, inner.y, 110.0, hdr_h - 6.0),
        if is_id { "Tray Sistem" } else { "System Tray" },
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

    let set_r = RectF::new(inner.right() - 24.0, inner.y, 24.0, 22.0);
    draw_settings_gear(canvas, set_r.center_x(), set_r.center_y(), 14.0, pal.text_2);
    hits.push(set_r, FlyoutAction::SystemTarget("ms-settings:taskbar".into()));

    let ref_r = RectF::new(set_r.x - 4.0 - 24.0, inner.y, 24.0, 22.0);
    draw_refresh_icon(canvas, ref_r.center_x(), ref_r.center_y(), 14.0, pal.text_2);
    hits.push(ref_r, FlyoutAction::RefreshTray);

    let win_st = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: 500,
        color: pal.text_2,
        align: TextAlign::Left,
        valign: VAlign::Center,
        no_wrap: true,
        ..Default::default()
    };
    let win_w = canvas.measure_text("Windows", win_st, 64.0).width + 26.0;
    let win_r = RectF::new(ref_r.x - 4.0 - win_w, inner.y, win_w, 22.0);
    draw_chevron_up(canvas, win_r.x + 10.0, win_r.center_y(), 12.0, pal.text_2);
    canvas.draw_text(RectF::new(win_r.x + 18.0, win_r.y, win_w - 20.0, win_r.h), "Windows", win_st);
    hits.push(win_r, FlyoutAction::OpenNativeTrayOverflow);

    canvas.fill_rect(RectF::new(inner.x, inner.y + hdr_h, inner.w, 1.0), pal.separator);

    // 2. 4-col Grid of Tray Icons (py-2 px-1.5 gap-2, tiles w-10 h-10 rounded-xl)
    let footer_h = 26.0;
    let footer_top = inner.bottom() - footer_h;
    let grid_x = inner.x + 6.0;
    let grid_w = inner.w - 12.0;
    let col_w = (grid_w - 3.0 * 8.0) / 4.0;
    let tile_sz = 40.0;
    let start_y = inner.y + hdr_h + 9.0;

    for (idx, app) in state.apps.iter().take(16).enumerate() {
        let col = idx % 4;
        let row = idx / 4;
        let cx = grid_x + col as f32 * (col_w + 8.0) + col_w * 0.5;
        let tr = RectF::new(cx - tile_sz * 0.5, start_y + row as f32 * (tile_sz + 8.0), tile_sz, tile_sz);
        if tr.bottom() > footer_top - 4.0 {
            break;
        }
        canvas.fill_rounded_rect(tr, 12.0, pal.chip_bg);
        if let Some(ref bmp) = app.icon_bitmap {
            canvas.draw_bitmap_bgra(tr.inset(10.0, 10.0), bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
        } else {
            let letter: String = app.name.chars().take(1).collect::<String>().to_uppercase();
            canvas.draw_text(
                tr,
                &letter,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 700,
                    color: pal.link,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
        }
        if app.is_system_tray || app.is_background_tray {
            let dot_c = if app.is_system_tray { pal.accent } else { pal.text_muted };
            canvas.fill_circle(PointF::new(tr.right() - 7.0, tr.bottom() - 7.0), 3.0, dot_c);
        }
        hits.push(tr, FlyoutAction::TrayItemClick(app.pid));
    }

    // 3. Footer (border-t pt-2 centered link)
    canvas.fill_rect(RectF::new(inner.x, footer_top, inner.w, 1.0), pal.separator);
    let foot_lbl = if is_id {
        "Pengaturan taskbar Windows"
    } else {
        "Windows taskbar settings"
    };
    let f_st = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 400,
        color: pal.text_2,
        align: TextAlign::Left,
        valign: VAlign::Center,
        no_wrap: true,
        ..Default::default()
    };
    let fw = canvas.measure_text(foot_lbl, f_st, inner.w - 24.0).width;
    let total_w = fw + 4.0 + 12.0;
    let sx = inner.center_x() - total_w * 0.5;
    let fr = RectF::new(sx, footer_top + 8.0, total_w, 18.0);
    canvas.draw_text(RectF::new(fr.x, fr.y, fw, fr.h), foot_lbl, f_st);
    draw_external_link_icon(canvas, fr.x + fw + 10.0, fr.center_y(), 12.0, pal.text_2);
    hits.push(fr, FlyoutAction::SystemTarget("ms-settings:taskbar".into()));
}
