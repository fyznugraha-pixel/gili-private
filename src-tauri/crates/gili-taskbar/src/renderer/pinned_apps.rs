use crate::icon_themes::{artwork_box_size, paint_themed_app_icon};
use crate::model::{NavbarAppItem, NavbarIconTheme, NavbarPosition, TaskbarState};
use crate::renderer::{TaskbarHitAction, TaskbarHitMap, TaskbarPalette};
use gili_core::color::RgbaColor;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, SizeF, TextAlign, TextStyle, VAlign};

fn app_slot_width(
    canvas: &GfxCanvas<'_>,
    app: &NavbarAppItem,
    slot_size: f32,
    icon_size: f32,
    theme: NavbarIconTheme,
    show_labels: bool,
    is_vertical: bool,
) -> f32 {
    if is_vertical || !show_labels || (!app.is_running && !app.is_active) {
        return slot_size;
    }
    let style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 500,
        no_wrap: true,
        ..Default::default()
    };
    let max_artwork = (slot_size - 6.0).max(16.0);
    let art_w = artwork_box_size(icon_size, max_artwork, theme);
    let text_w = canvas.measure_text(&app.name, style, 68.0).width.min(68.0);
    // pl-2(8) + artwork + gap-2(8) + label + pr-2.5(10)
    (8.0 + art_w + 8.0 + text_w + 10.0).max(slot_size)
}

pub fn measure_pinned_apps(
    canvas: &GfxCanvas<'_>,
    state: &TaskbarState,
    slot_size: f32,
    is_vertical: bool,
) -> SizeF {
    if state.apps.is_empty() {
        return SizeF::new(0.0, 0.0);
    }
    let gap = 4.0; // gap-1
    if is_vertical {
        let total_h = state.apps.len() as f32 * slot_size + (state.apps.len().saturating_sub(1)) as f32 * gap;
        SizeF::new(slot_size, total_h)
    } else {
        let mut total_w = 0.0_f32;
        for (i, app) in state.apps.iter().enumerate() {
            if i > 0 {
                total_w += gap;
            }
            total_w += app_slot_width(
                canvas,
                app,
                slot_size,
                state.config.icon_size,
                state.config.icon_theme,
                state.config.app_labels,
                false,
            );
        }
        SizeF::new(total_w, slot_size)
    }
}

pub fn paint_pinned_apps(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    slot_size: f32,
    pos: NavbarPosition,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_vertical = pos.is_vertical();
    let gap = 4.0;
    let max_artwork = (slot_size - 6.0).max(16.0);
    let theme = state.config.icon_theme;
    let art_w = artwork_box_size(state.config.icon_size, max_artwork, theme);
    let accent = RgbaColor::from_hex(&state.config.accent).unwrap_or(RgbaColor::rgb(56, 130, 246));

    let mut cursor = if is_vertical { rect.y } else { rect.x };

    for (idx, app) in state.apps.iter().enumerate() {
        let item_w = app_slot_width(
            canvas,
            app,
            slot_size,
            state.config.icon_size,
            theme,
            state.config.app_labels,
            is_vertical,
        );
        let btn = if is_vertical {
            RectF::new(rect.x, cursor, slot_size, slot_size)
        } else {
            RectF::new(cursor, rect.y, item_w, slot_size)
        };
        cursor += (if is_vertical { slot_size } else { item_w }) + gap;

        let is_hovered = state.hovered_app_index == Some(idx);
        let (mut scale, lift_x, mut lift_y) = if is_hovered {
            match pos {
                NavbarPosition::Top => (1.08_f32, 0.0_f32, 2.0_f32),
                NavbarPosition::Left => (1.08, 2.0, 0.0),
                NavbarPosition::Right => (1.08, -2.0, 0.0),
                NavbarPosition::Bottom => (1.08, 0.0, -2.5),
            }
        } else {
            (1.0, 0.0, 0.0)
        };

        if state.config.magnify && !is_vertical {
            if let Some(h_idx) = state.hovered_app_index {
                let dist = h_idx.abs_diff(idx);
                if dist == 0 {
                    scale = 1.22;
                    lift_y = if pos == NavbarPosition::Top { 3.5 } else { -4.5 };
                } else if dist == 1 {
                    scale = 1.10;
                    lift_y = if pos == NavbarPosition::Top { 1.5 } else { -2.0 };
                } else if dist == 2 {
                    scale = 1.03;
                    lift_y = if pos == NavbarPosition::Top { 0.5 } else { -0.8 };
                }
            }
        }

        // Hover / Active pill fill (`bg-white/[0.09]` dark, `rgba(0,0,0,0.06)` light)
        if is_hovered || app.is_active {
            canvas.fill_rounded_rect(btn, 12.0, pal.active_bg);
        }

        let transformed = (scale - 1.0).abs() > 0.001 || lift_x.abs() > 0.01 || lift_y.abs() > 0.01;
        if transformed {
            let origin = match pos {
                NavbarPosition::Top => PointF::new(btn.center_x(), btn.y),
                NavbarPosition::Left => PointF::new(btn.x, btn.center_y()),
                NavbarPosition::Right => PointF::new(btn.right(), btn.center_y()),
                NavbarPosition::Bottom => PointF::new(btn.center_x(), btn.bottom()),
            };
            canvas.push_translate(lift_x, lift_y);
            canvas.push_scale(scale, origin);
        }

        let show_label = !is_vertical && state.config.app_labels && (app.is_running || app.is_active);
        let icon_cx = if show_label {
            btn.x + 8.0 + art_w * 0.5
        } else {
            btn.center_x()
        };
        let icon_cy = btn.center_y();

        paint_themed_app_icon(
            canvas,
            app,
            theme,
            icon_cx,
            icon_cy,
            state.config.icon_size,
            max_artwork,
            accent,
            pal.is_light,
        );

        if show_label {
            let lx = btn.x + 8.0 + art_w + 8.0;
            let lw = (btn.right() - 10.0 - lx).max(12.0);
            canvas.draw_text_ellipsis(
                RectF::new(lx, btn.y, lw, btn.h),
                &app.name,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 500,
                    color: pal.fg_primary.with_alpha(0.90),
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
        }

        // Active indicator: 14x3px accent pill with soft glow
        if app.is_active {
            let ind = if is_vertical {
                let ix = if pos == NavbarPosition::Right { btn.right() - 5.0 } else { btn.x + 2.0 };
                RectF::new(ix, btn.center_y() - 7.0, 3.0, 14.0)
            } else {
                let iy = if pos == NavbarPosition::Top { btn.y + 2.0 } else { btn.bottom() - 5.0 };
                RectF::new(btn.center_x() - 7.0, iy, 14.0, 3.0)
            };
            canvas.fill_rounded_rect(
                RectF::new(ind.x - 2.0, ind.y - 2.0, ind.w + 4.0, ind.h + 4.0),
                4.0,
                accent.with_alpha(0.28),
            );
            canvas.fill_rounded_rect(ind, 1.5, accent);
        } else if app.is_running {
            // Running indicator: 4x4px dot with soft accent glow
            let dot = if is_vertical {
                let cx = if pos == NavbarPosition::Right { btn.right() - 5.0 } else { btn.x + 5.0 };
                PointF::new(cx, btn.center_y())
            } else {
                let cy = if pos == NavbarPosition::Top { btn.y + 5.0 } else { btn.bottom() - 5.0 };
                PointF::new(btn.center_x(), cy)
            };
            canvas.fill_circle(dot, 3.5, accent.with_alpha(0.22));
            canvas.fill_circle(dot, 2.0, accent.with_alpha(0.75));
        }

        if transformed {
            canvas.pop_transform();
            canvas.pop_transform();
        }

        hits.push(btn, TaskbarHitAction::AppClick(app.id.clone()));
    }
}
