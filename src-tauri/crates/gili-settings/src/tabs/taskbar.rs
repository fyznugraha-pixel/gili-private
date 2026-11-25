use crate::controls::{paint_pro_banner, paint_soft_shadow, text_style, SettingsPalette};
use crate::icons::{draw_ui_icon, UiIcon};
use crate::model::{HitAction, Language, SettingsHitMap, SettingsWindowState};
use crate::tabs::taskbar_cards::{
    paint_behavior_card, paint_icon_theme_card, paint_look_card, paint_modules_order_card,
    paint_position_card, paint_shape_card,
};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF, TextAlign};
use gili_native_gfx::GradientStop;
use gili_taskbar::model::{NavbarPosition, NavbarShape, TaskbarState};
use gili_taskbar::renderer::paint_taskbar_dock;

fn paint_top_action_bar(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
    is_id: bool,
) -> f32 {
    let active_mods = state.taskbar.navbar.modules.iter().filter(|m| m.enabled).count();
    let badge_lbl = if state.is_taskbar_pro_locked {
        if is_id { "Gili Pro · Mode Pratinjau" } else { "Gili Pro · Preview Only" }
    } else if state.taskbar.navbar.enabled {
        if is_id { "Taskbar Aktif" } else { "Taskbar Active" }
    } else {
        if is_id { "Taskbar Mati" } else { "Taskbar Off" }
    };

    let pill = RectF::new(x, y + 6.0, 148.0, 26.0);
    canvas.fill_rounded_rect(pill, 13.0, RgbaColor::new(56, 130, 246, 0.14));
    canvas.stroke_rounded_rect(pill, 13.0, RgbaColor::new(56, 130, 246, 0.30), 1.0);
    canvas.fill_circle(PointF::new(pill.x + 13.0, pill.center_y()), 3.0, RgbaColor::rgb(96, 165, 250));
    canvas.draw_text(
        RectF::new(pill.x + 21.0, pill.y, 120.0, 26.0),
        badge_lbl,
        text_style(11.0, 600, RgbaColor::rgb(147, 197, 253)),
    );

    let count_lbl = format!(
        "{active_mods} {}",
        if is_id { "modul aktif" } else { "active modules" }
    );
    canvas.draw_text(RectF::new(pill.right() + 10.0, y + 6.0, 120.0, 26.0), &count_lbl, text_style(11.5, 500, pal.text_secondary));

    let presets_w = 132.0;
    let presets_r = RectF::new(x + w - presets_w, y + 4.0, presets_w, 30.0);
    canvas.fill_rounded_rect(presets_r, 9.0, RgbaColor::new(56, 130, 246, 0.14));
    canvas.stroke_rounded_rect(presets_r, 9.0, RgbaColor::new(56, 130, 246, 0.35), 1.0);
    draw_ui_icon(canvas, UiIcon::LayoutDashboard, RectF::new(presets_r.x + 11.0, presets_r.center_y() - 6.5, 13.0, 13.0), RgbaColor::rgb(96, 165, 250), 2.0);
    canvas.draw_text(
        RectF::new(presets_r.x + 29.0, presets_r.y, presets_w - 35.0, 30.0),
        if is_id { "Preset Taskbar" } else { "Taskbar Presets" },
        text_style(11.5, 600, RgbaColor::rgb(147, 197, 253)),
    );
    hits.push(presets_r, HitAction::ContentAction("tb:presets"), true);

    let share_w = 104.0;
    let share_r = RectF::new(presets_r.x - 8.0 - share_w, y + 4.0, share_w, 30.0);
    canvas.fill_rounded_rect(share_r, 9.0, pal.control_bg);
    canvas.stroke_rounded_rect(share_r, 9.0, pal.border, 1.0);
    draw_ui_icon(canvas, UiIcon::Sliders, RectF::new(share_r.x + 11.0, share_r.center_y() - 6.5, 13.0, 13.0), pal.text_secondary, 2.0);
    canvas.draw_text(
        RectF::new(share_r.x + 29.0, share_r.y, share_w - 35.0, 30.0),
        if is_id { "Bagikan Gaya" } else { "Share Style" },
        text_style(11.5, 600, pal.text_primary),
    );
    hits.push(share_r, HitAction::ContentAction("tb:share"), true);

    48.0
}

fn paint_live_preview(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    is_id: bool,
) -> f32 {
    let h = 136.0;
    let rect = RectF::new(x, y, w, h);
    paint_soft_shadow(canvas, rect, 16.0, 4.0, 14.0, RgbaColor::new(0, 0, 0, 0.35));

    let clipped = canvas.push_clip_rounded_rect(rect, 16.0);
    canvas.fill_linear_gradient_rect(
        rect,
        PointF::new(rect.center_x(), rect.y),
        PointF::new(rect.center_x(), rect.bottom()),
        &[
            GradientStop { pos: 0.0, color: RgbaColor::rgb(23, 58, 122) },
            GradientStop { pos: 0.52, color: RgbaColor::rgb(14, 19, 32) },
            GradientStop { pos: 1.0, color: RgbaColor::rgb(11, 14, 23) },
        ],
    );

    let win_w = 300.0_f32.min(w - 40.0);
    let win_rect = RectF::new(rect.center_x() - win_w * 0.5, rect.y + 14.0, win_w, 64.0);
    canvas.fill_rounded_rect(win_rect, 10.0, RgbaColor::new(15, 23, 42, 0.55));
    canvas.stroke_rounded_rect(win_rect, 10.0, RgbaColor::new(255, 255, 255, 0.12), 1.0);
    for (i, dc) in [
        RgbaColor::rgb(255, 95, 86),
        RgbaColor::rgb(255, 189, 46),
        RgbaColor::rgb(39, 201, 63),
    ]
    .into_iter()
    .enumerate()
    {
        canvas.fill_circle(PointF::new(win_rect.x + 12.0 + i as f32 * 10.0, win_rect.y + 11.0), 3.0, dc);
    }

    let mut tb = TaskbarState::default();
    tb.config = state.taskbar.navbar.clone();
    tb.config.enabled = true;
    if tb.config.position.is_vertical() {
        tb.config.position = NavbarPosition::Bottom;
    }
    let scale = 0.62;
    let inv_w = w / scale;
    let inv_h = 110.0;
    let dock_oy = rect.bottom() - inv_h * scale;
    canvas.push_translate(rect.x, dock_oy);
    canvas.push_scale(scale, PointF::new(0.0, 0.0));
    let _ = paint_taskbar_dock(canvas, inv_w, inv_h, &tb, true);
    canvas.pop_transform();
    canvas.pop_transform();

    let mut badge_st = text_style(10.0, 700, RgbaColor::new(255, 255, 255, 0.85));
    badge_st.tracking_em = 0.06;
    canvas.draw_text(
        RectF::new(rect.x + 14.0, rect.y + 10.0, 160.0, 16.0),
        if is_id { "PRATINJAU · PRO" } else { "LIVE PREVIEW · PRO" },
        badge_st,
    );

    let nb = &state.taskbar.navbar;
    let shape_str = match nb.shape {
        NavbarShape::Anchored => "Anchored",
        NavbarShape::Floating => "Floating",
    };
    let pos_str = match nb.position {
        NavbarPosition::Bottom => "Bottom",
        NavbarPosition::Top => "Top",
        NavbarPosition::Left => "Left",
        NavbarPosition::Right => "Right",
    };
    let summary = format!("{shape_str} · {pos_str} · {}px", nb.corner_radius.round() as i32);
    let mut sum_st = text_style(10.5, 600, RgbaColor::new(255, 255, 255, 0.72));
    sum_st.align = TextAlign::Right;
    canvas.draw_text(RectF::new(rect.right() - 214.0, rect.y + 10.0, 200.0, 16.0), &summary, sum_st);

    if clipped {
        canvas.pop_layer();
    }
    canvas.stroke_rounded_rect(rect, 16.0, RgbaColor::new(255, 255, 255, 0.12), 1.0);
    h + 14.0
}

pub fn paint_taskbar_tab(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let start_y = y;
    let sticky_top = crate::topbar::TOPBAR_H;
    let mut cy = y;

    cy += paint_top_action_bar(canvas, x, cy, w, state, pal, hits, is_id);
    cy += paint_pro_banner(canvas, x, cy, w, "taskbar", state.is_taskbar_pro_locked, state.language, pal, hits);

    let preview_y_natural = cy;
    let preview_h = 136.0;
    cy += preview_h + 14.0;

    cy += paint_shape_card(canvas, x, cy, w, state, pal, hits);
    cy += paint_position_card(canvas, x, cy, w, state, pal, hits);
    cy += paint_modules_order_card(canvas, x, cy, w, state, pal, hits);
    cy += paint_look_card(canvas, x, cy, w, state, pal, hits);
    cy += paint_icon_theme_card(canvas, x, cy, w, state, pal, hits);
    cy += paint_behavior_card(canvas, x, cy, w, state, pal, hits);

    // Paint Live Preview either at its natural y or sticky-pinned to the viewport top
    let sticky_y = sticky_top + 16.0;
    let preview_y = if preview_y_natural < sticky_y {
        canvas.fill_rect(RectF::new(x - 4.0, sticky_top, w + 8.0, preview_h + 26.0), pal.window_bg);
        hits.push(RectF::new(x - 4.0, sticky_top, w + 8.0, preview_h + 26.0), HitAction::Blocker, false);
        sticky_y
    } else {
        hits.push(RectF::new(x, preview_y_natural, w, preview_h), HitAction::Blocker, false);
        preview_y_natural
    };
    let _ = paint_live_preview(canvas, x, preview_y, w, state, is_id);

    cy - start_y
}
