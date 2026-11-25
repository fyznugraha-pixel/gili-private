use crate::assets::{draw_rounded_image, gili_logo_bitmap};
use crate::controls::{paint_soft_shadow, text_style, SettingsPalette};
use crate::icons::{
    draw_close_icon, draw_maximize_icon, draw_minus_icon, draw_panel_left_icon, draw_section_icon,
};
use crate::model::{HitAction, Language, SettingsHitMap, SettingsWindowState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::RectF;

pub const TOPBAR_H: f32 = 44.0;

pub fn paint_topbar(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) {
    let is_id = state.language == Language::Id;
    canvas.fill_rect(bounds, pal.titlebar_bg);
    canvas.fill_rect(RectF::new(bounds.x, bounds.bottom() - 1.0, bounds.w, 1.0), pal.border);

    // Drag bar region covers center strip between collapse btn and min/max/close
    hits.push(
        RectF::new(bounds.x + 52.0, bounds.y, (bounds.w - 164.0).max(0.0), bounds.h),
        HitAction::DragTitlebar,
        false,
    );

    // Left: toggle collapse (w-7 h-7 rounded-[7px]) + 20x20 logo + title
    let toggle_rect = RectF::new(bounds.x + 16.0, bounds.center_y() - 14.0, 28.0, 28.0);
    if state.hovered_control == Some(HitAction::ToggleSidebar) {
        canvas.fill_rounded_rect(toggle_rect, 7.0, pal.item_hover);
    }
    draw_panel_left_icon(
        canvas,
        RectF::new(toggle_rect.center_x() - 8.0, toggle_rect.center_y() - 8.0, 16.0, 16.0),
        pal.chrome_icon,
        state.is_sidebar_collapsed,
    );
    hits.push(toggle_rect, HitAction::ToggleSidebar, true);

    let logo_rect = RectF::new(toggle_rect.right() + 8.0, bounds.center_y() - 10.0, 20.0, 20.0);
    if let Some(logo) = gili_logo_bitmap() {
        draw_rounded_image(canvas, logo_rect, 5.0, logo, 1.0);
    }

    let title = if is_id { "Pengaturan Gili" } else { "Gili Settings" };
    let title_color = if pal.is_light {
        RgbaColor::rgb(38, 38, 38)
    } else {
        RgbaColor::rgb(244, 244, 245)
    };
    let mut title_st = text_style(13.0, 600, title_color);
    title_st.tracking_em = -0.025;
    canvas.draw_text(
        RectF::new(logo_rect.right() + 8.0, bounds.y, 180.0, bounds.h),
        title,
        title_st,
    );

    // Right: Minimize, Maximize, Close (32x28, r=8, gap=4, pr=10)
    let btn_w = 32.0;
    let btn_h = 28.0;
    let y = bounds.center_y() - btn_h * 0.5;
    let close_x = bounds.right() - 10.0 - btn_w;
    let max_x = close_x - 4.0 - btn_w;
    let min_x = max_x - 4.0 - btn_w;

    let min_rect = RectF::new(min_x, y, btn_w, btn_h);
    if state.hovered_control == Some(HitAction::MinimizeWindow) {
        canvas.fill_rounded_rect(min_rect, 8.0, pal.item_hover);
    }
    draw_minus_icon(
        canvas,
        RectF::new(min_rect.center_x() - 7.5, min_rect.center_y() - 7.5, 15.0, 15.0),
        pal.chrome_icon,
    );
    hits.push(min_rect, HitAction::MinimizeWindow, true);

    let max_rect = RectF::new(max_x, y, btn_w, btn_h);
    if state.hovered_control == Some(HitAction::MaximizeWindow) {
        canvas.fill_rounded_rect(max_rect, 8.0, pal.item_hover);
    }
    draw_maximize_icon(
        canvas,
        RectF::new(max_rect.center_x() - 6.5, max_rect.center_y() - 6.5, 13.0, 13.0),
        pal.chrome_icon,
        state.is_maximized,
    );
    hits.push(max_rect, HitAction::MaximizeWindow, true);

    let close_rect = RectF::new(close_x, y, btn_w, btn_h);
    let close_hovered = state.hovered_control == Some(HitAction::CloseWindow);
    if close_hovered {
        canvas.fill_rounded_rect(close_rect, 8.0, RgbaColor::rgb(232, 17, 35));
    }
    draw_close_icon(
        canvas,
        RectF::new(close_rect.center_x() - 7.5, close_rect.center_y() - 7.5, 15.0, 15.0),
        if close_hovered {
            RgbaColor::WHITE
        } else {
            pal.chrome_icon
        },
    );
    hits.push(close_rect, HitAction::CloseWindow, true);
}

pub fn paint_section_header(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
) -> f32 {
    let is_id = state.language == Language::Id;
    let meta = state.active_section.meta();

    let badge = RectF::new(x, y, 40.0, 40.0);
    paint_soft_shadow(canvas, badge, 12.0, 3.0, 8.0, RgbaColor::new(0, 0, 0, 0.24));
    canvas.fill_rounded_rect(badge, 12.0, meta.accent);
    // Matches React's <Icon size={15} strokeWidth={2.2} /> inside w-10 h-10 badge
    draw_section_icon(
        canvas,
        state.active_section,
        RectF::new(badge.center_x() - 7.5, badge.center_y() - 7.5, 15.0, 15.0),
        RgbaColor::WHITE,
    );

    let tx = badge.right() + 14.0;
    let tw = (w - 54.0).max(40.0);
    let mut h1_style = text_style(19.0, 700, pal.text_primary);
    h1_style.tracking_em = -0.025;
    canvas.draw_text(
        RectF::new(tx, y - 1.5, tw, 24.0),
        meta.label(is_id),
        h1_style,
    );
    canvas.draw_text(
        RectF::new(tx, y + 23.0, tw, 17.0),
        meta.sub(is_id),
        text_style(12.0, 400, pal.text_secondary),
    );

    let header_h = 40.0 + 14.0; // h-10 + pb-3.5
    canvas.fill_rect(RectF::new(x, y + header_h, w, 1.0), pal.border);
    header_h + 1.0 + 19.0 // 54 + 1 + 19 = 74.0
}
