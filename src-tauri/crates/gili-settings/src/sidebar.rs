use crate::assets::{draw_rounded_image, gili_logo_bitmap};
use crate::controls::{paint_soft_shadow, text_style, SettingsPalette};
use crate::icons::{draw_close_icon, draw_search_icon, draw_section_icon};
use crate::model::{
    HitAction, Language, SettingsHitMap, SettingsSectionId, SettingsWindowState, SidebarGroupId,
};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF, TextAlign};

pub const SIDEBAR_EXPANDED_W: f32 = 232.0;
pub const SIDEBAR_COLLAPSED_W: f32 = 60.0;

pub fn sidebar_width(collapsed: bool) -> f32 {
    if collapsed {
        SIDEBAR_COLLAPSED_W
    } else {
        SIDEBAR_EXPANDED_W
    }
}

pub fn paint_sidebar(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) {
    let is_id = state.language == Language::Id;
    canvas.fill_rect(bounds, pal.sidebar_bg);
    canvas.fill_rect(RectF::new(bounds.right() - 1.0, bounds.y, 1.0, bounds.h), pal.border);

    if state.is_sidebar_collapsed {
        paint_collapsed_sidebar(canvas, bounds, state, pal, is_id, hits);
    } else {
        paint_expanded_sidebar(canvas, bounds, state, pal, is_id, hits);
    }
}

fn paint_expanded_sidebar(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    is_id: bool,
    hits: &mut SettingsHitMap,
) {
    let pad_x = 10.0;
    let inner_w = bounds.w - pad_x * 2.0 - 1.0;
    let x = bounds.x + pad_x;
    let mut y = bounds.y + 8.0;

    // Search input bar (~33px in Chromium)
    let search_rect = RectF::new(x, y, inner_w, 33.0);
    canvas.fill_rounded_rect(search_rect, 10.0, pal.input_bg);
    canvas.stroke_rounded_rect(search_rect, 10.0, pal.input_border, 1.0);
    hits.push(search_rect, HitAction::FocusSearch, true);

    let search_icon = RectF::new(x + 12.0, y + (33.0 - 14.0) * 0.5, 14.0, 14.0);
    draw_search_icon(canvas, search_icon, pal.text_secondary);

    let has_query = !state.search_query.is_empty();
    let (text, text_color) = if !has_query {
        (
            if is_id { "Cari pengaturan..." } else { "Search settings..." },
            pal.text_muted,
        )
    } else {
        (state.search_query.as_str(), pal.text_primary)
    };
    let text_right_pad = if has_query { 62.0 } else { 42.0 };
    canvas.draw_text_ellipsis(
        RectF::new(x + 34.0, y, (inner_w - text_right_pad).max(20.0), 33.0),
        text,
        text_style(12.5, 400, text_color),
    );
    if has_query {
        let clear_r = RectF::new(search_rect.right() - 26.0, y + 6.5, 20.0, 20.0);
        if state.hovered_control == Some(HitAction::ClearSearch) {
            canvas.fill_rounded_rect(clear_r, 6.0, pal.item_hover);
        }
        draw_close_icon(canvas, clear_r.inset(4.5, 4.5), pal.text_secondary);
        hits.push(clear_r, HitAction::ClearSearch, true);
    }
    y += 33.0 + 12.0;

    // Footer reservation (bottom 10px + 54px card + 8px gap)
    let footer_h = 54.0;
    let footer_rect = RectF::new(x, bounds.bottom() - 10.0 - footer_h, inner_w, footer_h);
    let nav_bottom = footer_rect.y - 8.0;
    let nav_clip = RectF::new(bounds.x, y, bounds.w - 1.0, (nav_bottom - y).max(0.0));

    canvas.push_clip_rect(nav_clip);
    hits.push_clip(nav_clip);
    let mut ny = y - state.sidebar_scroll_y;
    for (g_idx, group) in SidebarGroupId::ALL.iter().enumerate() {
        if g_idx > 0 {
            ny += 12.0;
        }
        let mut g_style = text_style(10.0, 600, pal.text_muted);
        g_style.tracking_em = 0.06;
        canvas.draw_text_ellipsis(
            RectF::new(x + 10.0, ny, inner_w - 20.0, 15.0),
            &group.title(is_id).to_uppercase(),
            g_style,
        );
        ny += 15.0 + 4.0;

        let items: Vec<_> = SettingsSectionId::ALL
            .iter()
            .copied()
            .filter(|id| id.meta().group == *group)
            .collect();
        for (i_idx, id) in items.iter().enumerate() {
            if i_idx > 0 {
                ny += 2.0;
            }
            let row_h = 44.0;
            let row_rect = RectF::new(x, ny, inner_w - 2.0, row_h);
            let meta = id.meta();
            let is_active = state.active_section == *id && state.search_query.trim().is_empty();
            let is_hovered = state.hovered_control == Some(HitAction::SelectSection(*id));

            if is_active {
                paint_soft_shadow(canvas, row_rect, 11.0, 3.0, 8.0, pal.active_blue_glow);
                canvas.fill_rounded_rect(row_rect, 11.0, pal.active_blue);
            } else if is_hovered {
                canvas.fill_rounded_rect(row_rect, 11.0, pal.item_hover);
            }

            let box_rect = RectF::new(row_rect.x + 10.0, row_rect.y + 8.0, 28.0, 28.0);
            let box_bg = if is_active {
                RgbaColor::new(255, 255, 255, 0.20)
            } else {
                meta.accent
            };
            canvas.fill_rounded_rect(box_rect, 8.0, box_bg);
            draw_section_icon(canvas, *id, box_rect.inset(6.5, 6.5), RgbaColor::WHITE);

            let show_pro = id.is_pro() && state.is_taskbar_pro_locked;
            let show_update = *id == SettingsSectionId::System && state.has_update;
            let badge_w = if show_pro || show_update { 34.0 } else { 0.0 };

            let label_color = if is_active {
                RgbaColor::WHITE
            } else if pal.is_light {
                RgbaColor::rgb(38, 38, 38)
            } else {
                RgbaColor::rgb(228, 228, 231)
            };
            canvas.draw_text_ellipsis(
                RectF::new(
                    box_rect.right() + 10.0,
                    row_rect.y,
                    row_rect.w - 48.0 - badge_w,
                    row_h,
                ),
                meta.label(is_id),
                text_style(12.5, 600, label_color),
            );

            if show_pro {
                let badge = RectF::new(row_rect.right() - 40.0, row_rect.center_y() - 9.0, 30.0, 18.0);
                let (bg, fg) = if is_active {
                    (RgbaColor::new(255, 255, 255, 0.25), RgbaColor::WHITE)
                } else if pal.is_light {
                    (RgbaColor::rgb(239, 246, 255), RgbaColor::rgb(29, 78, 216))
                } else {
                    (RgbaColor::new(10, 132, 255, 0.18), RgbaColor::rgb(147, 197, 253))
                };
                canvas.fill_rounded_rect(badge, 6.0, bg);
                let mut st = text_style(9.5, 700, fg);
                st.align = TextAlign::Center;
                canvas.draw_text(badge, "PRO", st);
            } else if show_update {
                let dot = PointF::new(box_rect.right() - 1.0, box_rect.y + 1.0);
                canvas.fill_circle(dot, 6.5, pal.sidebar_bg);
                canvas.fill_circle(dot, 4.5, RgbaColor::rgb(255, 214, 10));
            }

            if row_rect.bottom() >= nav_clip.y && row_rect.y <= nav_clip.bottom() {
                hits.push(row_rect, HitAction::SelectSection(*id), true);
            }
            ny += row_h;
        }
    }
    hits.pop_clip();
    canvas.pop_clip();

    hits.max_sidebar_scroll_y = (ny - y + state.sidebar_scroll_y - nav_clip.h).max(0.0);

    // Footer card
    let card_bg = if pal.is_light {
        RgbaColor::new(255, 255, 255, 0.80)
    } else {
        RgbaColor::new(255, 255, 255, 0.03)
    };
    let card_border = RgbaColor::new(
        if pal.is_light { 0 } else { 255 },
        if pal.is_light { 0 } else { 255 },
        if pal.is_light { 0 } else { 255 },
        0.06,
    );
    canvas.fill_rounded_rect(footer_rect, 12.0, card_bg);
    canvas.stroke_rounded_rect(footer_rect, 12.0, card_border, 1.0);

    let logo_rect = RectF::new(footer_rect.x + 12.0, footer_rect.center_y() - 16.0, 32.0, 32.0);
    if let Some(logo) = gili_logo_bitmap() {
        draw_rounded_image(canvas, logo_rect, 9.0, logo, 1.0);
    }

    canvas.draw_text(
        RectF::new(logo_rect.right() + 10.0, footer_rect.y + 11.0, 90.0, 15.0),
        "Gili Island",
        text_style(12.0, 600, pal.text_primary),
    );
    let ver = format!("v{}", state.app_version);
    canvas.draw_text(
        RectF::new(logo_rect.right() + 10.0, footer_rect.y + 27.0, 90.0, 14.0),
        &ver,
        text_style(10.5, 400, pal.text_secondary),
    );

    let status_text = if is_id { "Aktif" } else { "Active" };
    let pill = RectF::new(footer_rect.right() - 12.0 - 46.0, footer_rect.center_y() - 9.5, 46.0, 19.0);
    let (pbg, pfg) = if pal.is_light {
        (RgbaColor::new(16, 185, 129, 0.10), RgbaColor::rgb(4, 120, 87))
    } else {
        (RgbaColor::new(16, 185, 129, 0.15), RgbaColor::rgb(52, 211, 153))
    };
    canvas.fill_rounded_rect(pill, pill.h * 0.5, pbg);
    let mut pst = text_style(10.0, 500, pfg);
    pst.align = TextAlign::Center;
    canvas.draw_text(pill, status_text, pst);
}

fn paint_collapsed_sidebar(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    _is_id: bool,
    hits: &mut SettingsHitMap,
) {
    let pad_x = 8.0;
    let inner_w = bounds.w - pad_x * 2.0 - 1.0;
    let x = bounds.x + pad_x;
    let mut y = bounds.y + 8.0;

    // Collapsed Search Icon button (w-full h-8 rounded-[9px])
    let search_rect = RectF::new(x, y, inner_w, 32.0);
    if !state.search_query.is_empty() {
        canvas.fill_rounded_rect(search_rect, 9.0, pal.active_blue);
    } else if state.hovered_control == Some(HitAction::FocusSearch) {
        canvas.fill_rounded_rect(search_rect, 9.0, pal.item_hover);
    }
    let sicon = RectF::new(search_rect.center_x() - 7.5, search_rect.center_y() - 7.5, 15.0, 15.0);
    draw_search_icon(
        canvas,
        sicon,
        if !state.search_query.is_empty() {
            RgbaColor::WHITE
        } else {
            pal.text_secondary
        },
    );
    hits.push(search_rect, HitAction::FocusSearch, true);
    y += 32.0 + 12.0;

    // Collapsed Footer Box (p-2 -> 28+16 = 44px height)
    let footer_h = 44.0;
    let footer_rect = RectF::new(x, bounds.bottom() - 10.0 - footer_h, inner_w, footer_h);
    let nav_bottom = footer_rect.y - 8.0;
    let nav_clip = RectF::new(bounds.x, y, bounds.w - 1.0, (nav_bottom - y).max(0.0));

    canvas.push_clip_rect(nav_clip);
    hits.push_clip(nav_clip);
    let mut ny = y - state.sidebar_scroll_y;
    for (idx, id) in SettingsSectionId::ALL.iter().enumerate() {
        if idx > 0 {
            ny += 4.0;
        }
        let row_h = 44.0;
        let row_rect = RectF::new(x, ny, inner_w - 2.0, row_h);
        let is_active = state.active_section == *id;
        let is_hovered = state.hovered_control == Some(HitAction::SelectSection(*id));

        if is_active {
            paint_soft_shadow(canvas, row_rect, 10.0, 3.0, 8.0, pal.active_blue_glow);
            canvas.fill_rounded_rect(row_rect, 10.0, pal.active_blue);
        } else if is_hovered {
            canvas.fill_rounded_rect(row_rect, 10.0, pal.item_hover);
        }

        let size = if is_active { 33.6 } else { 32.0 };
        let box_rect = RectF::new(row_rect.center_x() - size * 0.5, row_rect.center_y() - size * 0.5, size, size);
        let bg = if is_active {
            RgbaColor::new(255, 255, 255, 0.20)
        } else {
            id.meta().accent
        };
        canvas.fill_rounded_rect(box_rect, 9.0, bg);
        draw_section_icon(canvas, *id, box_rect.inset(8.5, 8.5), RgbaColor::WHITE);

        if *id == SettingsSectionId::System && state.has_update {
            let dot = PointF::new(box_rect.right() - 2.0, box_rect.y + 2.0);
            canvas.fill_circle(dot, 6.5, if is_active { pal.active_blue } else { pal.sidebar_bg });
            canvas.fill_circle(dot, 4.5, RgbaColor::rgb(255, 214, 10));
        }

        if row_rect.bottom() >= nav_clip.y && row_rect.y <= nav_clip.bottom() {
            hits.push(row_rect, HitAction::SelectSection(*id), true);
        }
        ny += row_h;
    }
    hits.pop_clip();
    canvas.pop_clip();
    hits.max_sidebar_scroll_y = (ny - y + state.sidebar_scroll_y - nav_clip.h).max(0.0);

    // Footer card
    let card_bg = if pal.is_light {
        RgbaColor::new(255, 255, 255, 0.80)
    } else {
        RgbaColor::new(255, 255, 255, 0.03)
    };
    let card_border = RgbaColor::new(
        if pal.is_light { 0 } else { 255 },
        if pal.is_light { 0 } else { 255 },
        if pal.is_light { 0 } else { 255 },
        0.06,
    );
    canvas.fill_rounded_rect(footer_rect, 12.0, card_bg);
    canvas.stroke_rounded_rect(footer_rect, 12.0, card_border, 1.0);

    let logo_rect = RectF::new(footer_rect.center_x() - 14.0, footer_rect.center_y() - 14.0, 28.0, 28.0);
    if let Some(logo) = gili_logo_bitmap() {
        draw_rounded_image(canvas, logo_rect, 8.0, logo, 1.0);
    }
    let dot = PointF::new(logo_rect.right() - 1.0, logo_rect.bottom() - 1.0);
    canvas.fill_circle(dot, 5.5, pal.sidebar_bg);
    canvas.fill_circle(dot, 4.0, RgbaColor::rgb(16, 185, 129));
}
