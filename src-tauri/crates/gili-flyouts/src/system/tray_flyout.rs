use crate::icons::{draw_external_link_icon, draw_refresh_icon, draw_x_icon};
use crate::model::{FlyoutAction, FlyoutBitmap, FlyoutHitMap, FlyoutUiRuntime};
use crate::theme::{paint_flyout_card, paint_flyout_chip, paint_flyout_shell, FlyoutPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct TrayAppItem {
    pub pid: u32,
    pub tray_item_id: Option<String>,
    pub name: String,
    pub tooltip: Option<String>,
    pub process_name: String,
    pub exe_path: Option<String>,
    pub hwnd: Option<isize>,
    pub is_minimized: bool,
    pub is_system_tray: bool,
    pub is_background_tray: bool,
    pub can_close: bool,
    pub icon_bitmap: Option<FlyoutBitmap>,
}

#[derive(Debug, Clone)]
pub struct TrayFlyoutState {
    pub language: Language,
    pub apps: Vec<TrayAppItem>,
    pub loading: bool,
    pub error: Option<String>,
}

impl Default for TrayFlyoutState {
    fn default() -> Self {
        Self {
            language: Language::En,
            apps: Vec::new(),
            loading: false,
            error: None,
        }
    }
}

pub fn paint_tray_flyout(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &TrayFlyoutState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let is_id = state.language == Language::Id;
    let inner = bounds.inset(12.0, 12.0);

    // 1. Header + Refresh
    canvas.draw_text(
        RectF::new(inner.x + 2.0, inner.y, inner.w - 36.0, 26.0),
        if is_id { "Ikon Tersembunyi" } else { "Hidden Tray" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.5,
            weight: 600,
            color: pal.text,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    let ref_r = RectF::new(inner.right() - 26.0, inner.y, 26.0, 26.0);
    paint_flyout_chip(canvas, ref_r, 7.0, pal, ui.is_hovered("tray:refresh"));
    draw_refresh_icon(canvas, ref_r.center_x(), ref_r.center_y(), 12.0, pal.text_2);
    hits.push_hover(ref_r, FlyoutAction::RefreshTray, "tray:refresh");

    // Optional feedback banner
    let mut top_y = inner.y + 32.0;
    if let Some(ref msg) = ui.status_banner {
        let br = RectF::new(inner.x, top_y, inner.w, 24.0);
        canvas.fill_rounded_rect(br, 7.0, pal.danger_bg);
        canvas.draw_text_ellipsis(
            br.inset(8.0, 0.0),
            msg,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 10.0,
                weight: 500,
                color: pal.danger_text,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        top_y += 28.0;
    }

    let footer_h = 30.0;
    let footer_y = inner.bottom() - footer_h;
    let grid_r = RectF::new(inner.x, top_y, inner.w, (footer_y - top_y - 8.0).max(40.0));
    canvas.push_clip_rect(grid_r);
    hits.push_clip(grid_r);

    if state.loading {
        let cols = 4usize;
        let gap = 6.0;
        let sz = (grid_r.w - gap * (cols as f32 - 1.0)) / cols as f32;
        for idx in 0..8usize {
            let r = idx / cols;
            let c = idx % cols;
            let tr = RectF::new(grid_r.x + c as f32 * (sz + gap), grid_r.y + r as f32 * (sz + gap), sz, sz);
            canvas.fill_rounded_rect(tr, 10.0, pal.subtle_bg);
        }
    } else if let Some(ref err) = state.error {
        canvas.draw_text_ellipsis(
            RectF::new(grid_r.x + 8.0, grid_r.y + 24.0, grid_r.w - 16.0, 34.0),
            err,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.0,
                weight: 400,
                color: pal.danger_text,
                align: TextAlign::Center,
                valign: VAlign::Center,
                ..Default::default()
            },
        );
        let retry = RectF::new(grid_r.center_x() - 44.0, grid_r.y + 66.0, 88.0, 28.0);
        paint_flyout_chip(canvas, retry, 8.0, pal, ui.is_hovered("tray:retry"));
        canvas.draw_text(
            retry,
            if is_id { "Coba lagi" } else { "Retry" },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.0,
                weight: 600,
                color: pal.text,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        hits.push_hover(retry, FlyoutAction::RefreshTray, "tray:retry");
    } else if state.apps.is_empty() {
        canvas.draw_text(
            RectF::new(grid_r.x, grid_r.center_y() - 18.0, grid_r.w, 20.0),
            if is_id { "Belum ada ikon tray." } else { "No tray icons detected." },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.0,
                weight: 500,
                color: pal.text_muted,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
    } else {
        let cols = 4usize;
        let gap = 6.0;
        let sz = (grid_r.w - gap * (cols as f32 - 1.0)) / cols as f32;
        let y0 = grid_r.y - ui.scroll_y;
        let count = state.apps.len().min(48);
        for (idx, item) in state.apps.iter().take(count).enumerate() {
            let r = idx / cols;
            let c = idx % cols;
            let tr = RectF::new(grid_r.x + c as f32 * (sz + gap), y0 + r as f32 * (sz + gap), sz, sz);
            let hk = format!("tray:item:{idx}");
            let hovered = ui.is_hovered(&hk) || ui.is_hovered(&format!("tray:close:{idx}"));
            paint_flyout_card(canvas, tr, pal, Some(10.0));
            if hovered {
                canvas.fill_rounded_rect(tr, 10.0, pal.item_hover);
            }
            let ir = RectF::new(tr.center_x() - 12.0, tr.center_y() - 12.0, 24.0, 24.0);
            if let Some(ref bmp) = item.icon_bitmap {
                canvas.draw_bitmap_bgra(ir, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
            } else {
                let ch = item.name.chars().next().unwrap_or('T').to_ascii_uppercase().to_string();
                canvas.draw_text(
                    ir,
                    &ch,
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
            let click_act = FlyoutAction::TrayItemClick {
                pid: item.pid,
                tray_item_id: item.tray_item_id.clone(),
                hwnd: item.hwnd,
            };
            let right_act = FlyoutAction::TrayItemContextMenu {
                pid: item.pid,
                tray_item_id: item.tray_item_id.clone(),
                x: tr.center_x().round() as i32,
                y: tr.center_y().round() as i32,
            };
            hits.push_full(tr, click_act, Some(right_act), None, Some(hk));

            if item.can_close && hovered {
                let xr = RectF::new(tr.right() - 15.0, tr.y + 1.0, 14.0, 14.0);
                canvas.fill_rounded_rect(xr, 7.0, RgbaColor::rgb(220, 38, 38));
                draw_x_icon(canvas, xr.center_x(), xr.center_y(), 7.0, RgbaColor::WHITE);
                hits.push_hover(
                    xr,
                    FlyoutAction::TrayItemClose {
                        pid: item.pid,
                        process_name: item.process_name.clone(),
                    },
                    format!("tray:close:{idx}"),
                );
            }
        }
        let rows = count.div_ceil(cols);
        hits.max_scroll_y = ((grid_r.y + rows as f32 * (sz + gap)) - grid_r.bottom()).max(0.0);
    }

    hits.pop_clip();
    canvas.pop_clip();

    // Footer: Open native Windows Tray Overflow (^)
    let btn = RectF::new(inner.x, footer_y, inner.w, footer_h);
    paint_flyout_chip(canvas, btn, 8.0, pal, ui.is_hovered("tray:win"));
    draw_external_link_icon(canvas, btn.x + 14.0, btn.center_y(), 11.0, pal.link);
    canvas.draw_text(
        RectF::new(btn.x + 26.0, btn.y, btn.w - 30.0, btn.h),
        if is_id { "Buka Tray Windows (^)" } else { "Open Windows Tray (^)" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 600,
            color: pal.text_2,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push_hover(btn, FlyoutAction::OpenNativeTrayOverflow, "tray:win");
}
