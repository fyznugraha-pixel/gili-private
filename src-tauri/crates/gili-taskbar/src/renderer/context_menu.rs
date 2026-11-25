use crate::model::{NavbarAppItem, NavbarPosition};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{
    paint_gaussian_drop_shadow, FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle,
    VAlign,
};

#[derive(Debug, Clone)]
pub struct AppContextMenuState {
    pub app: NavbarAppItem,
    pub window_count: usize,
    pub is_pinned: bool,
    pub position: NavbarPosition,
    pub is_light: bool,
    pub language: Language,
    pub hovered_row: Option<usize>,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ContextMenuHitAction {
    NewWindow,
    TogglePin,
    CloseAllWindows,
}

#[derive(Debug, Clone, Default)]
pub struct ContextMenuHitMap {
    pub menu_rect: RectF,
    pub entries: Vec<(RectF, ContextMenuHitAction)>,
}

impl ContextMenuHitMap {
    pub fn hit_test(&self, x: f32, y: f32) -> Option<ContextMenuHitAction> {
        for (r, a) in self.entries.iter().rev() {
            if x >= r.x && x <= r.right() && y >= r.y && y <= r.bottom() {
                return Some(*a);
            }
        }
        None
    }
}

/// Paints the 1:1 native `AppContextMenu` popup anchored to a dock app button.
pub fn paint_app_context_menu(
    canvas: &mut GfxCanvas<'_>,
    anchor_rect: RectF,
    viewport_w: f32,
    state: &AppContextMenuState,
) -> ContextMenuHitMap {
    let mut hits = ContextMenuHitMap::default();
    let is_id = state.language == Language::Id;

    let menu_w = 204.0_f32;
    let header_h = 28.0_f32;
    let row_h = 28.0_f32;
    let mut menu_h = 6.0 + header_h + 5.0 + row_h * 2.0 + 6.0;
    if state.app.is_running {
        menu_h += 9.0 + row_h;
    }

    let gap = 8.0;
    let (mut x, mut y) = match state.position {
        NavbarPosition::Bottom => (anchor_rect.center_x() - menu_w * 0.5, anchor_rect.y - gap - menu_h),
        NavbarPosition::Top => (anchor_rect.center_x() - menu_w * 0.5, anchor_rect.bottom() + gap),
        NavbarPosition::Left => (anchor_rect.right() + gap, anchor_rect.center_y() - menu_h * 0.5),
        NavbarPosition::Right => (anchor_rect.x - gap - menu_w, anchor_rect.center_y() - menu_h * 0.5),
    };
    x = x.clamp(8.0, (viewport_w - menu_w - 8.0).max(8.0)).round();
    y = y.max(8.0).round();

    let rect = RectF::new(x, y, menu_w, menu_h);
    hits.menu_rect = rect;

    if state.is_light {
        paint_gaussian_drop_shadow(canvas, rect, 14.0, 18.0, 40.0, 0.18);
    } else {
        paint_gaussian_drop_shadow(canvas, rect, 14.0, 18.0, 40.0, 0.75);
    }

    let bg = if state.is_light { RgbaColor::new(255, 255, 255, 0.96) } else { RgbaColor::rgb(20, 20, 25) };
    let border = if state.is_light { RgbaColor::new(0, 0, 0, 0.10) } else { RgbaColor::new(255, 255, 255, 0.10) };
    let divider = if state.is_light { RgbaColor::new(0, 0, 0, 0.08) } else { RgbaColor::new(255, 255, 255, 0.07) };

    canvas.fill_rounded_rect(rect, 14.0, bg);
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 13.5, border, 1.0);

    let mut cy = rect.y + 6.0;
    canvas.draw_text_ellipsis(
        RectF::new(rect.x + 16.0, cy, rect.w - 32.0, header_h),
        &state.app.name,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 600,
            color: if state.is_light { RgbaColor::rgb(24, 24, 27) } else { RgbaColor::WHITE.with_alpha(0.95) },
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    cy += header_h;
    canvas.fill_rect(RectF::new(rect.x + 6.0, cy, rect.w - 12.0, 1.0), divider);
    cy += 5.0;

    let new_win_lbl = if is_id { "Buka jendela baru" } else { "Open new window" };
    let pin_lbl = match (state.is_pinned, is_id) {
        (true, true) => "Lepas sematan dari taskbar",
        (true, false) => "Unpin from taskbar",
        (false, true) => "Sematkan ke taskbar",
        (false, false) => "Pin to taskbar",
    };

    let rows: Vec<(&str, ContextMenuHitAction, bool)> = vec![
        (new_win_lbl, ContextMenuHitAction::NewWindow, false),
        (pin_lbl, ContextMenuHitAction::TogglePin, false),
    ];

    for (idx, (label, action, _)) in rows.into_iter().enumerate() {
        let row_r = RectF::new(rect.x + 6.0, cy, rect.w - 12.0, row_h);
        paint_menu_row(canvas, row_r, label, idx, state.hovered_row == Some(idx), state.is_light, false);
        hits.entries.push((row_r, action));
        cy += row_h;
    }

    if state.app.is_running {
        cy += 4.0;
        canvas.fill_rect(RectF::new(rect.x + 6.0, cy, rect.w - 12.0, 1.0), divider);
        cy += 5.0;
        let close_lbl = if state.window_count > 1 {
            if is_id {
                format!("Tutup semua jendela ({})", state.window_count)
            } else {
                format!("Close all windows ({})", state.window_count)
            }
        } else if is_id {
            "Tutup jendela".to_string()
        } else {
            "Close window".to_string()
        };
        let row_r = RectF::new(rect.x + 6.0, cy, rect.w - 12.0, row_h);
        paint_menu_row(canvas, row_r, &close_lbl, 2, state.hovered_row == Some(2), state.is_light, true);
        hits.entries.push((row_r, ContextMenuHitAction::CloseAllWindows));
    }

    hits
}

fn paint_menu_row(
    canvas: &mut GfxCanvas<'_>,
    row: RectF,
    label: &str,
    icon_idx: usize,
    hovered: bool,
    is_light: bool,
    danger: bool,
) {
    if hovered {
        let hbg = if danger {
            if is_light { RgbaColor::new(239, 68, 68, 0.10) } else { RgbaColor::new(239, 68, 68, 0.15) }
        } else if is_light {
            RgbaColor::new(0, 0, 0, 0.06)
        } else {
            RgbaColor::new(255, 255, 255, 0.08)
        };
        canvas.fill_rounded_rect(row, 9.0, hbg);
    }

    let fg = if danger {
        if is_light { RgbaColor::rgb(220, 38, 38) } else { RgbaColor::rgb(248, 113, 113) }
    } else if is_light {
        RgbaColor::rgb(39, 39, 42)
    } else {
        RgbaColor::WHITE.with_alpha(0.85)
    };
    let icon_c = if danger {
        fg
    } else if is_light {
        RgbaColor::rgb(113, 113, 122)
    } else {
        RgbaColor::WHITE.with_alpha(0.60)
    };

    let icx = row.x + 17.0;
    let icy = row.center_y();
    match icon_idx {
        0 => {
            // ExternalLink glyph
            canvas.stroke_rounded_rect(RectF::new(icx - 5.0, icy - 3.5, 8.5, 8.5), 1.5, icon_c, 1.3);
            canvas.draw_line(PointF::new(icx - 1.0, icy + 1.0), PointF::new(icx + 5.0, icy - 5.0), icon_c, 1.3, true);
        }
        1 => {
            // Pin glyph
            canvas.stroke_circle(PointF::new(icx, icy - 2.0), 3.0, icon_c, 1.3);
            canvas.draw_line(PointF::new(icx, icy + 1.0), PointF::new(icx, icy + 5.5), icon_c, 1.3, true);
        }
        _ => {
            // X glyph
            canvas.draw_line(PointF::new(icx - 4.0, icy - 4.0), PointF::new(icx + 4.0, icy + 4.0), icon_c, 1.5, true);
            canvas.draw_line(PointF::new(icx + 4.0, icy - 4.0), PointF::new(icx - 4.0, icy + 4.0), icon_c, 1.5, true);
        }
    }

    canvas.draw_text_ellipsis(
        RectF::new(row.x + 32.0, row.y, row.w - 40.0, row.h),
        label,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 400,
            color: fg,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
}
