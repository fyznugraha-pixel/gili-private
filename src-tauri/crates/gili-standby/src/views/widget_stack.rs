use crate::icons::draw_chevron_icon;
use crate::model::StandbyState;
use crate::widgets::analog_clock::paint_analog_clock;
use crate::widgets::calendar::paint_calendar_widget;
use crate::widgets::digital_clock::paint_digital_clock_widget;
use crate::widgets::focus_todo::{paint_pomodoro_widget, paint_todo_widget};
use crate::widgets::hydration_metrics::{paint_hydration_widget, paint_system_metrics_widget};
use crate::widgets::media_widget::paint_media_widget;
use crate::widgets::weather_prayer::paint_weather_prayer_widget;
use gili_core::config::standby::{StandbyLeftWidget, StandbyRightWidget};
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{GfxCanvas, PointF, RectF};

/// 1:1 Direct2D port of src/components/standby/views/StandbyWidgetStack.tsx
pub fn paint_widget_stack_view(canvas: &mut GfxCanvas<'_>, width: f32, height: f32, state: &StandbyState) {
    let palette = StandbyPalette::resolve(state.night, &state.config.clock_accent);
    canvas.fill_rect(RectF::new(0.0, 0.0, width, height), palette.bg);

    let container_w = (width * 0.92).min(1560.0);
    let pad_x = if width >= 640.0 { 32.0 } else { 16.0 };
    let inner_w = container_w - pad_x * 2.0;
    let inner_x = (width - container_w) * 0.5 + pad_x;

    let col_gap = if width >= 1024.0 { 48.0 } else { 32.0 };
    let col_w = (inner_w - col_gap) * 0.5;
    let slot_h = (height * 0.60).clamp(320.0, 580.0);
    let slot_y = (height - slot_h) * 0.5;

    let cycler_w = 28.0;
    let cycler_gap = 12.0;
    let widget_w = (col_w - cycler_w - cycler_gap).max(120.0);

    // Left Column: [Cycler] [gap 12] [Left Widget]
    let left_cycler_x = inner_x;
    let left_rect = RectF::new(inner_x + cycler_w + cycler_gap, slot_y, widget_w, slot_h);
    let left_idx = match state.config.left_widget {
        StandbyLeftWidget::ClockAnalog => 0,
        StandbyLeftWidget::ClockDigital => 1,
        StandbyLeftWidget::Pomodoro => 2,
        StandbyLeftWidget::Todo => 3,
    };
    if state.interactive_controls_visible {
        paint_cycler(canvas, left_cycler_x, slot_y + slot_h * 0.5, 4, left_idx, &palette);
    }

    match state.config.left_widget {
        StandbyLeftWidget::ClockAnalog => {
            let dial = left_rect.w.min(height * 0.58).min(560.0).min(left_rect.h);
            let r = RectF::new(
                left_rect.center_x() - dial * 0.5,
                left_rect.center_y() - dial * 0.5,
                dial,
                dial,
            );
            paint_analog_clock(canvas, r, &state.now, &palette, state.config.show_seconds, state.language);
        }
        StandbyLeftWidget::ClockDigital => {
            paint_digital_clock_widget(
                canvas,
                left_rect,
                width,
                height,
                &state.now,
                &palette,
                state.config.use_24h,
                state.config.show_seconds,
                state.language,
                state.battery.as_ref(),
            );
        }
        StandbyLeftWidget::Pomodoro => {
            paint_pomodoro_widget(canvas, left_rect, width, height, &palette, state.language, &state.pomodoro);
        }
        StandbyLeftWidget::Todo => {
            paint_todo_widget(canvas, left_rect, width, height, &palette, state.language, &state.todos);
        }
    }

    // Right Column: [Right Widget] [gap 12] [Cycler]
    let right_col_x = inner_x + col_w + col_gap;
    let right_rect = RectF::new(right_col_x, slot_y, widget_w, slot_h);
    let right_cycler_x = right_col_x + widget_w + cycler_gap;
    let right_idx = match state.config.right_widget {
        StandbyRightWidget::WeatherPrayer => 0,
        StandbyRightWidget::Media => 1,
        StandbyRightWidget::Calendar => 2,
        StandbyRightWidget::Hydration => 3,
        StandbyRightWidget::System => 4,
    };
    if state.interactive_controls_visible {
        paint_cycler(canvas, right_cycler_x, slot_y + slot_h * 0.5, 5, right_idx, &palette);
    }

    match state.config.right_widget {
        StandbyRightWidget::WeatherPrayer => {
            paint_weather_prayer_widget(
                canvas,
                right_rect,
                width,
                height,
                &palette,
                state.language,
                state.weather.as_ref(),
                &state.prayer,
            );
        }
        StandbyRightWidget::Media => {
            paint_media_widget(
                canvas,
                right_rect,
                width,
                height,
                &palette,
                state.language,
                &state.media,
                &state.lyrics,
            );
        }
        StandbyRightWidget::Calendar => {
            paint_calendar_widget(
                canvas,
                right_rect,
                width,
                height,
                &state.now,
                &palette,
                state.language,
                state.pending_todos,
            );
        }
        StandbyRightWidget::Hydration => {
            paint_hydration_widget(canvas, right_rect, width, height, &palette, state.language, &state.hydration);
        }
        StandbyRightWidget::System => {
            paint_system_metrics_widget(
                canvas,
                right_rect,
                width,
                height,
                &palette,
                state.language,
                state.system_metrics.as_ref(),
            );
        }
    }
}

fn paint_cycler(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    center_y: f32,
    count: usize,
    active_idx: usize,
    palette: &StandbyPalette,
) {
    let btn_d = 28.0;
    let gap = 6.0;
    let dots_h: f32 = (0..count)
        .map(|i| if i == active_idx { 14.0 } else { 6.0 })
        .sum::<f32>()
        + (count.saturating_sub(1) as f32) * gap
        + 8.0; // py-1
    let total_h = btn_d + gap + dots_h + gap + btn_d;
    let mut y = center_y - total_h * 0.5;
    let cx = x + btn_d * 0.5;

    // Up button
    canvas.fill_circle(PointF::new(cx, y + 14.0), 14.0, palette.control_bg);
    draw_chevron_icon(canvas, cx - 7.5, y + 6.5, 15.0, palette.text_primary, true);
    y += btn_d + gap + 4.0;

    // Dots
    for idx in 0..count {
        let is_active = idx == active_idx;
        let dh = if is_active { 14.0 } else { 6.0 };
        let col = if is_active {
            palette.text_primary.with_alpha(0.95)
        } else {
            palette.text_secondary.with_alpha(0.32)
        };
        canvas.fill_rounded_rect(RectF::new(cx - 3.0, y, 6.0, dh), 3.0, col);
        y += dh + gap;
    }
    y += 4.0;

    // Down button
    canvas.fill_circle(PointF::new(cx, y + 14.0), 14.0, palette.control_bg);
    draw_chevron_icon(canvas, cx - 7.5, y + 6.5, 15.0, palette.text_primary, false);
}
