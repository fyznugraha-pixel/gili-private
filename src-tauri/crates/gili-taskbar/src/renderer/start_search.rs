use crate::icons::{draw_search_icon, draw_start_logo};
use crate::model::{NavbarPosition, TaskbarState};
use crate::renderer::{TaskbarHitAction, TaskbarHitMap, TaskbarPalette};
use gili_native_gfx::{GfxCanvas, RectF, SizeF};

pub fn measure_start_search(slot_size: f32, is_vertical: bool) -> SizeF {
    let gap = 2.0; // gap-0.5
    if is_vertical {
        SizeF::new(slot_size, slot_size * 2.0 + gap)
    } else {
        SizeF::new(slot_size * 2.0 + gap, slot_size)
    }
}

pub fn paint_start_search(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    slot_size: f32,
    pos: NavbarPosition,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_vertical = pos.is_vertical();
    let gap = 2.0;

    let start_rect = RectF::new(rect.x, rect.y, slot_size, slot_size);
    let search_rect = if is_vertical {
        RectF::new(rect.x, rect.y + slot_size + gap, slot_size, slot_size)
    } else {
        RectF::new(rect.x + slot_size + gap, rect.y, slot_size, slot_size)
    };

    if state.hovered_start {
        canvas.fill_rounded_rect(start_rect, 12.0, pal.hover_bg);
    }
    draw_start_logo(
        canvas,
        start_rect.center_x(),
        start_rect.center_y(),
        18.0,
        pal.start_blue,
    );
    hits.push(start_rect, TaskbarHitAction::Start);

    if state.hovered_search {
        canvas.fill_rounded_rect(search_rect, 12.0, pal.hover_bg);
    }
    let search_col = if state.hovered_search {
        pal.fg_primary
    } else {
        pal.fg_icon
    };
    draw_search_icon(
        canvas,
        search_rect.center_x(),
        search_rect.center_y(),
        17.0,
        search_col,
    );
    hits.push(search_rect, TaskbarHitAction::Search);
}
