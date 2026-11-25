use crate::hud::paint_standby_hud;
use crate::model::StandbyState;
use crate::views::clock_face::paint_clock_face_view;
use crate::views::media_view::paint_media_view;
use crate::views::weather_board::paint_weather_board_view;
use crate::views::widget_stack::paint_widget_stack_view;
use gili_core::config::standby::{StandbyLeftWidget, StandbyRightWidget, StandbyScreen};
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{GfxCanvas, PointF, RectF};

#[derive(Debug, Clone, PartialEq)]
pub enum StandbyHitAction {
    SelectScreen(StandbyScreen),
    ToggleNightMode,
    OpenSettings,
    Dismiss,
    StepLeftWidget(i32),
    StepRightWidget(i32),
    CycleClockStyle,
    TogglePomodoro,
    ResetPomodoro,
    ToggleTodo(String),
    LogWater(u32),
    TogglePrayer(String),
    MediaPrev,
    MediaToggle,
    MediaNext,
    MediaSeekRatio(f32),
}

#[derive(Debug, Clone, Default)]
pub struct StandbyHitMap {
    regions: Vec<(RectF, StandbyHitAction)>,
}

impl StandbyHitMap {
    pub fn new() -> Self {
        Self { regions: Vec::with_capacity(32) }
    }

    pub fn push(&mut self, rect: RectF, action: StandbyHitAction) {
        self.regions.push((rect, action));
    }

    /// Hit-tests in reverse paint order so floating HUD always wins over underlying stage controls.
    pub fn hit_test(&self, x: f32, y: f32) -> Option<StandbyHitAction> {
        for (rect, action) in self.regions.iter().rev() {
            if x >= rect.x && x <= rect.right() && y >= rect.y && y <= rect.bottom() {
                if let StandbyHitAction::MediaSeekRatio(_) = action {
                    let ratio = ((x - rect.x) / rect.w.max(1.0)).clamp(0.0, 1.0);
                    return Some(StandbyHitAction::MediaSeekRatio(ratio));
                }
                return Some(action.clone());
            }
        }
        None
    }
}

/// Paints the complete fullscreen StandBy experience (stage + burn-in shift + Deep Eco dim + HUD chrome)
/// and returns synchronized interactive hit zones for click dispatch.
pub fn paint_standby_overlay(
    canvas: &mut GfxCanvas<'_>,
    width: f32,
    height: f32,
    state: &StandbyState,
) -> StandbyHitMap {
    let palette = StandbyPalette::resolve(state.night, &state.config.clock_accent);
    let mut hits = StandbyHitMap::new();
    let full = RectF::new(0.0, 0.0, width, height);

    canvas.clear(gili_core::color::RgbaColor::TRANSPARENT);

    let stage_op = state.stage_opacity.clamp(0.0, 1.0);
    if stage_op < 0.005 {
        return hits;
    }

    // Paint an unshifted opaque base backdrop first so burn-in pixel shift never exposes
    // transparent screen edges and Deep Eco dim never makes the desktop bleed through.
    let base_bg = if state.config.active_screen == StandbyScreen::Media && !palette.night {
        gili_core::color::RgbaColor::rgb(0x07, 0x07, 0x09)
    } else {
        palette.bg
    };
    canvas.fill_rect(full, base_bg.with_alpha(stage_op));

    let screensaver_dim = state.deep_eco_active
        && state.config.screensaver_dim_enabled
        && (state.close_on_activity || state.hud_opacity <= 0.01);
    let dim_factor = if screensaver_dim { 0.66 } else { 1.0 };
    let use_stage_layer = stage_op < 0.995;

    if use_stage_layer {
        canvas.push_layer_opacity(full, stage_op);
    }

    let has_scale = (state.stage_scale - 1.0).abs() > 0.0005;
    if has_scale {
        canvas.push_scale(state.stage_scale, PointF::new(width * 0.5, height * 0.5));
    }

    let (sx, sy) = state.burn_in_offset;
    let has_shift = sx.abs() > 0.01 || sy.abs() > 0.01;
    if has_shift {
        canvas.push_translate(sx, sy);
    }

    match state.config.active_screen {
        StandbyScreen::Widgets => {
            paint_widget_stack_view(canvas, width, height, state);
            register_widget_stack_hits(&mut hits, width, height, state);
        }
        StandbyScreen::Clock => {
            paint_clock_face_view(canvas, width, height, state);
            hits.push(
                RectF::new(width * 0.15, height * 0.18, width * 0.70, height * 0.56),
                StandbyHitAction::CycleClockStyle,
            );
            if !state.media.title.trim().is_empty() {
                hits.push(
                    RectF::new(width * 0.25, height * 0.76, width * 0.50, height * 0.14),
                    StandbyHitAction::SelectScreen(StandbyScreen::Media),
                );
            }
        }
        StandbyScreen::Media => {
            paint_media_view(canvas, width, height, state);
            register_media_view_hits(&mut hits, width, height, state);
        }
        StandbyScreen::Weather => {
            paint_weather_board_view(canvas, width, height, state);
            register_weather_board_hits(&mut hits, width, height, state);
        }
    }

    if has_shift {
        canvas.pop_transform();
    }
    if has_scale {
        canvas.pop_transform();
    }
    if use_stage_layer {
        canvas.pop_layer();
    }

    if dim_factor < 0.995 {
        canvas.fill_rect(
            full,
            gili_core::color::RgbaColor::new(0, 0, 0, ((1.0 - dim_factor) * stage_op).clamp(0.0, 1.0)),
        );
    }

    paint_standby_hud(canvas, width, height, state, &palette, &mut hits);
    hits
}

fn register_widget_stack_hits(hits: &mut StandbyHitMap, width: f32, height: f32, state: &StandbyState) {
    let container_w = (width * 0.92).min(1560.0);
    let pad_x = if width >= 640.0 { 32.0 } else { 16.0 };
    let inner_w = container_w - pad_x * 2.0;
    let inner_x = (width - container_w) * 0.5 + pad_x;
    let col_gap = if width >= 1024.0 { 48.0 } else { 32.0 };
    let col_w = (inner_w - col_gap) * 0.5;
    let slot_h = (height * 0.60).clamp(320.0, 580.0);
    let slot_y = (height - slot_h) * 0.5;
    let cy = slot_y + slot_h * 0.5;
    let widget_w = (col_w - 40.0).max(120.0);

    if state.interactive_controls_visible && !state.close_on_activity {
        // Left cycler up/down buttons
        let left_up_y = cy - 66.0;
        let left_dn_y = cy + 38.0;
        hits.push(RectF::new(inner_x - 4.0, left_up_y - 4.0, 36.0, 36.0), StandbyHitAction::StepLeftWidget(-1));
        hits.push(RectF::new(inner_x - 4.0, left_dn_y - 4.0, 36.0, 36.0), StandbyHitAction::StepLeftWidget(1));

        // Right cycler up/down buttons
        let right_cx = inner_x + col_w + col_gap + widget_w + 12.0;
        let right_up_y = cy - 72.0;
        let right_dn_y = cy + 44.0;
        hits.push(RectF::new(right_cx - 4.0, right_up_y - 4.0, 36.0, 36.0), StandbyHitAction::StepRightWidget(-1));
        hits.push(RectF::new(right_cx - 4.0, right_dn_y - 4.0, 36.0, 36.0), StandbyHitAction::StepRightWidget(1));
    }

    // Left slot interactive actions
    let left_rect = RectF::new(inner_x + 40.0, slot_y, widget_w, slot_h);
    match state.config.left_widget {
        StandbyLeftWidget::Pomodoro => {
            let btn_y = left_rect.bottom() - 45.0;
            hits.push(RectF::new(left_rect.center_x() - 78.0, btn_y, 112.0, 38.0), StandbyHitAction::TogglePomodoro);
            hits.push(RectF::new(left_rect.center_x() + 42.0, btn_y, 38.0, 38.0), StandbyHitAction::ResetPomodoro);
        }
        StandbyLeftWidget::Todo => {
            let pending: Vec<&crate::model::StandbyTodoItem> =
                state.todos.iter().filter(|t| !t.completed).take(5).collect();
            let item_fs = (width * 0.014).min(height * 0.024).clamp(15.0, 19.0);
            let row_h = (item_fs * 1.5).max(20.0) + 21.0;
            let gap = 8.0;
            let total_h = if pending.is_empty() { 0.0 } else { (pending.len() as f32) * row_h + ((pending.len() - 1) as f32) * gap };
            let area_y = left_rect.y + 8.0 + 19.5 + 12.0;
            let area_h = (left_rect.bottom() - 8.0 - area_y).max(total_h);
            let mut ry = area_y + (area_h - total_h) * 0.5;
            for item in pending {
                hits.push(RectF::new(left_rect.x + 12.0, ry, left_rect.w - 24.0, row_h), StandbyHitAction::ToggleTodo(item.id.clone()));
                ry += row_h + gap;
            }
        }
        _ => {}
    }

    // Right slot interactive actions
    let right_rect = RectF::new(inner_x + col_w + col_gap, slot_y, widget_w, slot_h);
    let w_pad = if width >= 640.0 { 20.0 } else { 12.0 };
    let r_inner = right_rect.inset(w_pad, 8.0);
    match state.config.right_widget {
        StandbyRightWidget::Hydration => {
            hits.push(
                RectF::new(r_inner.right() - 104.0, r_inner.bottom() - 38.0, 104.0, 38.0),
                StandbyHitAction::LogWater(state.hydration.cup_ml),
            );
        }
        StandbyRightWidget::Media => {
            let transport_y = r_inner.bottom() - 48.0;
            let seek_y = transport_y - 12.0 - 17.25 - 4.0 - 16.0;
            hits.push(RectF::new(r_inner.x, seek_y, r_inner.w, 18.0), StandbyHitAction::MediaSeekRatio(0.0));
            let mcx = r_inner.center_x();
            hits.push(RectF::new(mcx - 92.0, transport_y + 4.0, 40.0, 40.0), StandbyHitAction::MediaPrev);
            hits.push(RectF::new(mcx - 24.0, transport_y, 48.0, 48.0), StandbyHitAction::MediaToggle);
            hits.push(RectF::new(mcx + 52.0, transport_y + 4.0, 40.0, 40.0), StandbyHitAction::MediaNext);
        }
        _ => {}
    }
}

fn register_media_view_hits(hits: &mut StandbyHitMap, width: f32, height: f32, state: &StandbyState) {
    let container_w = (width * 0.92).min(1540.0);
    let pad_x = if width >= 640.0 { 48.0 } else { 32.0 };
    let inner_x = (width - container_w) * 0.5 + pad_x;
    let cover_sz = (width * 0.25).min(height * 0.38).clamp(190.0, 380.0);
    let info_w = cover_sz.max(240.0);
    let left_block_h = cover_sz + 20.0 + 79.0 + 12.0 + 48.0 + 12.0 + 60.0;
    let left_y = (height - left_block_h) * 0.5;

    let seek_y = left_y + cover_sz + 20.0 + 79.0 + 12.0;
    if state.media.live_duration_sec > 0.0 {
        hits.push(RectF::new(inner_x, seek_y, info_w, 24.0), StandbyHitAction::MediaSeekRatio(0.0));
    }

    let btn_y = seek_y + 48.0 + 12.0 + 4.0;
    hits.push(RectF::new(inner_x, btn_y + 6.0, 44.0, 44.0), StandbyHitAction::MediaPrev);
    hits.push(RectF::new(inner_x + 72.0, btn_y, 56.0, 56.0), StandbyHitAction::MediaToggle);
    hits.push(RectF::new(inner_x + 156.0, btn_y + 6.0, 44.0, 44.0), StandbyHitAction::MediaNext);
}

fn register_weather_board_hits(hits: &mut StandbyHitMap, width: f32, height: f32, state: &StandbyState) {
    let container_w = (width * 0.90).min(1460.0);
    let pad_x = if width >= 640.0 { 40.0 } else { 24.0 };
    let inner_w = container_w - pad_x * 2.0;
    let inner_x = (width - container_w) * 0.5 + pad_x;
    let p_gap = 24.0;
    let p_col_w = (inner_w - p_gap * 4.0) / 5.0;
    let (grid_y, cell_h) = crate::views::weather_board::weather_board_prayer_row_bounds(width, height);
    for (idx, entry) in state.prayer.entries.iter().take(5).enumerate() {
        let px = inner_x + (idx as f32) * (p_col_w + p_gap);
        hits.push(
            RectF::new(px, grid_y, p_col_w, cell_h.max(64.0)),
            StandbyHitAction::TogglePrayer(entry.id.to_string()),
        );
    }
}
