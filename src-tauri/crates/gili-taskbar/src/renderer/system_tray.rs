use crate::icons::{
    draw_battery_icon, draw_bell_icon, draw_tray_chevron, draw_volume_icon, draw_wifi_icon,
};
use crate::model::{NavbarPosition, TaskbarState};
use crate::renderer::{TaskbarHitAction, TaskbarHitMap, TaskbarPalette};
use gili_core::color::RgbaColor;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, SizeF, TextAlign, TextStyle, VAlign};

fn battery_text(state: &TaskbarState) -> String {
    if let Some(bat) = state.system.battery {
        format!("{}%", bat.percent.min(100))
    } else if state.system.battery_loaded {
        "AC".to_string()
    } else {
        "--%".to_string()
    }
}

pub fn measure_tray_module(
    canvas: &GfxCanvas<'_>,
    id: &str,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    match id {
        "hiddenTray" => {
            if is_vertical {
                SizeF::new(slot_size, 28.0)
            } else {
                SizeF::new(28.0, slot_size)
            }
        }
        "systemIcons" => {
            if is_vertical {
                // py-1.5 (12px) + wifi(23) + gap(4) + vol(23) + gap(4) + bat(31) = 97px
                SizeF::new(slot_size, 97.0)
            } else {
                let bat_str = battery_text(state);
                let is_charging = state.system.battery.map(|b| b.is_charging).unwrap_or(false);
                let bat_style = TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 11.0,
                    weight: if is_charging { 700 } else { 600 },
                    tabular_nums: true,
                    no_wrap: true,
                    ..Default::default()
                };
                let pct_w = canvas.measure_text(&bat_str, bat_style, 60.0).width;
                // px-1.5(12) + wifi(23) + gap(2) + vol(23) + gap(2) + bat(4+20+6+pct_w+4)
                let bat_btn_w = 4.0 + 20.0 + 6.0 + pct_w + 4.0;
                let total_w = 12.0 + 23.0 + 2.0 + 23.0 + 2.0 + bat_btn_w;
                SizeF::new(total_w, slot_size)
            }
        }
        "notifications" => {
            if is_vertical {
                SizeF::new(slot_size, 36.0)
            } else {
                SizeF::new(36.0, slot_size)
            }
        }
        "clockDate" => {
            if is_vertical {
                SizeF::new(slot_size, 21.8)
            } else {
                let time_style = TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 12.5,
                    weight: 600,
                    tabular_nums: true,
                    tracking_em: -0.025,
                    no_wrap: true,
                    ..Default::default()
                };
                let date_style = TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 400,
                    no_wrap: true,
                    ..Default::default()
                };
                let tw = canvas.measure_text(&state.system.time_text, time_style, 120.0).width;
                let dw = canvas.measure_text(&state.system.date_text, date_style, 140.0).width;
                SizeF::new(tw.max(dw) + 15.5, 34.0_f32.min(slot_size))
            }
        }
        _ => SizeF::new(0.0, 0.0),
    }
}

pub fn paint_tray_module(
    canvas: &mut GfxCanvas<'_>,
    id: &str,
    rect: RectF,
    pos: NavbarPosition,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_vertical = pos.is_vertical();
    let is_hovered = state.hovered_tray_id.as_deref() == Some(id);

    match id {
        "hiddenTray" => {
            if is_hovered {
                canvas.fill_rounded_rect(rect, 10.0, pal.hover_bg);
            }
            draw_tray_chevron(
                canvas,
                rect.center_x(),
                rect.center_y(),
                15.0,
                pos,
                if is_hovered { pal.fg_primary } else { pal.fg_icon },
            );
            hits.push(rect, TaskbarHitAction::HiddenTray);
        }
        "systemIcons" => {
            paint_system_icons_pill(canvas, rect, is_vertical, state, pal, hits);
        }
        "notifications" => {
            if is_hovered {
                canvas.fill_rounded_rect(rect, 12.0, pal.hover_bg);
            }
            draw_bell_icon(
                canvas,
                rect.center_x(),
                rect.center_y(),
                17.0,
                if is_hovered { pal.fg_primary } else { pal.fg_icon },
            );
            if state.system.unread_notifications > 0 {
                let accent = RgbaColor::from_hex(&state.config.accent)
                    .unwrap_or(RgbaColor::rgb(56, 130, 246));
                let dot = PointF::new(rect.right() - 11.0, rect.y + 13.0);
                canvas.fill_circle(dot, 4.5, accent.with_alpha(0.30));
                canvas.fill_circle(dot, 3.0, accent);
            }
            hits.push(rect, TaskbarHitAction::Notifications);
        }
        "clockDate" => {
            if is_hovered {
                canvas.fill_rounded_rect(rect, 12.0, pal.hover_bg);
            }
            if is_vertical {
                canvas.draw_text(
                    rect,
                    &state.system.time_text,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 11.0,
                        weight: 600,
                        color: pal.fg_primary,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        tabular_nums: true,
                        tracking_em: -0.025,
                        no_wrap: true,
                    },
                );
            } else {
                let inner_w = (rect.w - 16.0).max(10.0);
                let time_h = 16.0_f32;
                let date_h = 12.0_f32;
                let start_y = rect.center_y() - (time_h + 2.0 + date_h) * 0.5;
                canvas.draw_text(
                    RectF::new(rect.x + 8.0, start_y, inner_w, time_h),
                    &state.system.time_text,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 12.5,
                        weight: 600,
                        color: pal.fg_primary,
                        align: TextAlign::Right,
                        valign: VAlign::Center,
                        tabular_nums: true,
                        tracking_em: -0.025,
                        no_wrap: true,
                    },
                );
                canvas.draw_text(
                    RectF::new(rect.x + 8.0, start_y + time_h + 2.0, inner_w, date_h),
                    &state.system.date_text,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 400,
                        color: pal.fg_muted,
                        align: TextAlign::Right,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
            }
            hits.push(rect, TaskbarHitAction::ClockCalendar);
        }
        _ => {}
    }
}

fn paint_system_icons_pill(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    is_vertical: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_charging = state.system.battery.map(|b| b.is_charging).unwrap_or(false);
    let bat_pct = state.system.battery.map(|b| b.percent).unwrap_or(100);
    let bat_str = battery_text(state);
    let bat_text_color = if is_charging {
        if pal.is_light {
            RgbaColor::rgb(5, 150, 105) // emerald-600 on light
        } else {
            RgbaColor::rgb(52, 211, 153) // emerald-400
        }
    } else {
        pal.fg_strong
    };

    let bat_style = TextStyle {
        family: FontFamilyKind::Mono,
        size: 11.0,
        weight: if is_charging { 700 } else { 600 },
        color: bat_text_color,
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: true,
        no_wrap: true,
        ..Default::default()
    };

    if is_vertical {
        let mut y = rect.y + 6.0;
        let wifi_r = RectF::new(rect.center_x() - 11.5, y, 23.0, 23.0);
        draw_wifi_icon(canvas, wifi_r.center_x(), wifi_r.center_y(), 15.0, pal.fg_tray);
        hits.push(wifi_r, TaskbarHitAction::ControlCenter);
        y += 27.0;

        let vol_r = RectF::new(rect.center_x() - 11.5, y, 23.0, 23.0);
        draw_volume_icon(canvas, vol_r.center_x(), vol_r.center_y(), 15.0, pal.fg_tray);
        hits.push(vol_r, TaskbarHitAction::Volume);
        y += 27.0;

        let bat_r = RectF::new(rect.x + 2.0, y, rect.w - 4.0, 31.0);
        draw_battery_icon(canvas, bat_r.center_x() - 10.0, bat_r.y + 4.0, bat_pct, is_charging, pal.fg_strong);
        canvas.draw_text(RectF::new(bat_r.x, bat_r.y + 16.0, bat_r.w, 12.0), &bat_str, bat_style);
        hits.push(bat_r, TaskbarHitAction::ControlCenter);
        return;
    }

    let cy = rect.center_y();
    let mut x = rect.x + 6.0;

    let wifi_r = RectF::new(x, cy - 11.5, 23.0, 23.0);
    draw_wifi_icon(canvas, wifi_r.center_x(), wifi_r.center_y(), 15.0, pal.fg_tray);
    hits.push(wifi_r, TaskbarHitAction::ControlCenter);
    x = wifi_r.right() + 2.0;

    let vol_r = RectF::new(x, cy - 11.5, 23.0, 23.0);
    draw_volume_icon(canvas, vol_r.center_x(), vol_r.center_y(), 15.0, pal.fg_tray);
    hits.push(vol_r, TaskbarHitAction::Volume);
    x = vol_r.right() + 2.0;

    let pct_w = canvas.measure_text(&bat_str, bat_style, 60.0).width;
    let bat_w = 4.0 + 20.0 + 6.0 + pct_w + 4.0;
    let bat_r = RectF::new(x, cy - 11.5, bat_w, 23.0);
    draw_battery_icon(canvas, bat_r.x + 4.0, cy - 5.0, bat_pct, is_charging, pal.fg_strong);
    canvas.draw_text(
        RectF::new(bat_r.x + 4.0 + 20.0 + 6.0, bat_r.y, pct_w + 2.0, bat_r.h),
        &bat_str,
        TextStyle {
            align: TextAlign::Left,
            ..bat_style
        },
    );
    hits.push(bat_r, TaskbarHitAction::ControlCenter);
}
