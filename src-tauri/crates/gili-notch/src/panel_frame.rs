use crate::icons::{
    draw_bell_icon, draw_chevron_left, draw_chevron_right, draw_house_icon, draw_settings_icon,
    draw_tab_nav_icon, draw_weather_icon, draw_zap_icon,
};
use crate::model::{NotchHitAction, NotchHitMap, NotchThemeMode, PanelFrameState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

/// Renders `PanelFrame` (Top Status Bar + Title Bar + Bottom Page Dots / Hover Navbar)
/// matching `src/components/ui/PanelNavHeader.tsx` 1:1, and returns the inner content `RectF`.
pub fn paint_panel_frame(
    canvas: &mut GfxCanvas<'_>,
    body_rect: RectF,
    frame: &PanelFrameState,
    theme_mode: NotchThemeMode,
    is_light: bool,
    hit_map: &mut NotchHitMap,
) -> RectF {
    let pad_x = 24.0; // px-6
    let header_top = body_rect.y + 10.0; // pt-2.5

    let status_rect = RectF::new(body_rect.x + pad_x, header_top, body_rect.w - pad_x * 2.0, 22.0);
    paint_top_status_bar(canvas, status_rect, frame, is_light);

    let mut header_bottom = status_rect.bottom();
    if !frame.hide_title_bar {
        let title_rect = RectF::new(status_rect.x, status_rect.bottom() + 8.0, status_rect.w, 32.0);
        paint_title_bar(canvas, title_rect, frame, is_light, hit_map);
        header_bottom = title_rect.bottom();
    }
    header_bottom += 4.0; // pb-1

    let show_dots = frame.show_page_dots && frame.tabs.len() > 1;
    let footer_h = if !show_dots {
        0.0
    } else if frame.nav_hovered {
        40.0
    } else {
        28.0
    };

    if show_dots {
        let footer_rect = RectF::new(body_rect.x, body_rect.bottom() - footer_h, body_rect.w, footer_h);
        paint_page_dots(canvas, footer_rect, frame, theme_mode, is_light, hit_map);
    }

    RectF::new(
        body_rect.x,
        header_bottom,
        body_rect.w,
        (body_rect.bottom() - footer_h - header_bottom).max(0.0),
    )
}

fn paint_top_status_bar(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    frame: &PanelFrameState,
    is_light: bool,
) {
    let cy = rect.center_y();
    let muted = RgbaColor::rgb(161, 161, 170);

    if let Some(bat) = frame.battery {
        if bat.percent <= 100 {
            let green = if is_light { RgbaColor::rgb(21, 128, 61) } else { RgbaColor::rgb(19, 255, 0) };
            let red = if is_light { RgbaColor::rgb(225, 29, 72) } else { RgbaColor::rgb(255, 69, 58) };
            let (border_c, fill_c, text_c) = if bat.is_charging || bat.percent >= 80 {
                (green, green, green)
            } else if bat.percent <= 20 {
                (red, red, red)
            } else if is_light {
                (RgbaColor::rgb(64, 64, 64), RgbaColor::rgb(38, 38, 38), RgbaColor::rgb(29, 29, 31))
            } else {
                (RgbaColor::new(255, 255, 255, 0.70), RgbaColor::WHITE, RgbaColor::new(255, 255, 255, 0.85))
            };

            let cap = RectF::new(rect.x, cy - 4.75, 18.0, 9.5);
            canvas.stroke_rounded_rect(cap.inset(0.5, 0.5), 2.2, border_c, 1.0);

            let inner = cap.inset(2.5, 2.5);
            let frac = (bat.percent as f32).clamp(10.0, 100.0) / 100.0;
            canvas.fill_rounded_rect(RectF::new(inner.x, inner.y, inner.w * frac, inner.h), 1.0, fill_c);

            canvas.fill_rounded_rect(
                RectF::new(cap.right() + 1.0, cap.y + 2.0, 1.5, cap.h - 4.0),
                0.75,
                border_c,
            );

            let bat_style = TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.0,
                weight: if is_light && (bat.is_charging || bat.percent >= 80 || bat.percent <= 20) { 600 } else { 500 },
                color: text_c,
                align: TextAlign::Left,
                valign: VAlign::Center,
                tabular_nums: true,
                tracking_em: 0.0,
                no_wrap: true,
            };
            canvas.draw_text(RectF::new(cap.right() + 6.0, cy - 7.0, 44.0, 14.0), &format!("{}%", bat.percent), bat_style);
        }
    } else {
        let green = if is_light { RgbaColor::rgb(21, 128, 61) } else { RgbaColor::rgb(19, 255, 0) };
        draw_zap_icon(canvas, RectF::new(rect.x, cy - 5.5, 11.0, 11.0), green, 1.3);
        let style = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 500,
            color: green,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text(RectF::new(rect.x + 15.0, cy - 7.0, 40.0, 14.0), "100%", style);
    }

    let center_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 400,
        color: muted,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let date_w = canvas.measure_text(&frame.date_label, center_style, 200.0).width;
    let time_w = canvas.measure_text(&frame.time_label, center_style, 100.0).width;
    let total_center_w = date_w + 8.0 + time_w;
    let start_x = rect.center_x() - total_center_w * 0.5;
    canvas.draw_text(RectF::new(start_x, cy - 7.0, date_w + 4.0, 14.0), &frame.date_label, center_style);
    canvas.draw_text(RectF::new(start_x + date_w + 8.0, cy - 7.0, time_w + 4.0, 14.0), &frame.time_label, center_style);

    let mut right_x = rect.right();
    if frame.cam_active || frame.mic_active {
        if frame.mic_active {
            right_x -= 6.0;
            canvas.fill_circle(PointF::new(right_x + 3.0, cy), 3.0, RgbaColor::rgb(255, 159, 10));
            if frame.cam_active {
                right_x -= 4.0;
            }
        }
        if frame.cam_active {
            right_x -= 6.0;
            canvas.fill_circle(PointF::new(right_x + 3.0, cy), 3.0, RgbaColor::rgb(52, 199, 89));
        }
        right_x -= 8.0;
    }

    if let Some(w) = &frame.weather {
        let tw = canvas.measure_text(&w.temp, center_style, 80.0).width;
        right_x -= tw;
        canvas.draw_text(RectF::new(right_x, cy - 7.0, tw + 4.0, 14.0), &w.temp, center_style);
        right_x -= 14.0;
        draw_weather_icon(canvas, RectF::new(right_x, cy - 5.0, 10.0, 10.0), w.code);
    }
}

fn paint_nav_circle_btn(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    enabled: bool,
    active_blue: bool,
    is_music: bool,
) -> RgbaColor {
    let (bg, border, fg) = if active_blue {
        (RgbaColor::rgb(37, 99, 235), None, RgbaColor::WHITE)
    } else if is_music {
        if enabled {
            (
                RgbaColor::new(255, 255, 255, 0.12),
                Some(RgbaColor::new(255, 255, 255, 0.20)),
                RgbaColor::new(255, 255, 255, 0.90),
            )
        } else {
            (
                RgbaColor::new(255, 255, 255, 0.04),
                Some(RgbaColor::new(255, 255, 255, 0.08)),
                RgbaColor::new(255, 255, 255, 0.20),
            )
        }
    } else if enabled {
        (RgbaColor::rgb(23, 23, 28), None, RgbaColor::rgb(228, 228, 231))
    } else {
        (RgbaColor::new(23, 23, 28, 0.50), None, RgbaColor::new(255, 255, 255, 0.25))
    };

    let c = PointF::new(rect.center_x(), rect.center_y());
    canvas.fill_circle(c, rect.w * 0.5, bg);
    if let Some(b) = border {
        canvas.stroke_circle(c, rect.w * 0.5 - 0.5, b, 1.0);
    }
    fg
}

fn paint_title_bar(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    frame: &PanelFrameState,
    is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    let btn_sz = 32.0;
    let gap = 8.0;

    let prev_rect = RectF::new(rect.x, rect.y, btn_sz, btn_sz);
    let prev_fg = paint_nav_circle_btn(canvas, prev_rect, frame.has_prev, false, frame.is_music_page);
    draw_chevron_left(canvas, prev_rect.inset(8.0, 8.0), prev_fg, 1.6);
    if frame.has_prev {
        hit_map.push(prev_rect, NotchHitAction::NavPrev);
    }

    let bell_rect = RectF::new(prev_rect.right() + gap, rect.y, btn_sz, btn_sz);
    let bell_fg = paint_nav_circle_btn(canvas, bell_rect, true, frame.is_notifications_active, frame.is_music_page);
    draw_bell_icon(canvas, bell_rect.inset(8.5, 8.5), bell_fg, 1.5);
    if frame.unread_notifications > 0 && !frame.is_notifications_active {
        canvas.fill_circle(PointF::new(bell_rect.right() - 8.0, bell_rect.y + 8.0), 4.0, RgbaColor::rgb(59, 130, 246));
    }
    hit_map.push(bell_rect, NotchHitAction::ToggleNotifications);

    let title_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 18.0,
        weight: 600,
        color: if is_light { RgbaColor::rgb(16, 24, 40) } else { RgbaColor::WHITE },
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: -0.01,
        no_wrap: true,
    };
    canvas.draw_text_ellipsis(
        RectF::new(rect.x + 80.0, rect.y, (rect.w - 160.0).max(40.0), rect.h),
        &frame.title,
        title_style,
    );

    let next_rect = RectF::new(rect.right() - btn_sz, rect.y, btn_sz, btn_sz);
    let settings_in_next = frame.is_settings_active && !frame.has_next;

    if settings_in_next {
        let fg = paint_nav_circle_btn(canvas, next_rect, true, false, frame.is_music_page);
        draw_house_icon(canvas, next_rect.inset(8.5, 8.5), fg, 1.5);
        hit_map.push(next_rect, NotchHitAction::ToggleSettings);
    } else {
        let set_rect = RectF::new(next_rect.x - gap - btn_sz, rect.y, btn_sz, btn_sz);
        let set_fg = paint_nav_circle_btn(canvas, set_rect, true, false, frame.is_music_page);
        if frame.is_settings_active {
            draw_house_icon(canvas, set_rect.inset(8.5, 8.5), set_fg, 1.5);
        } else {
            draw_settings_icon(canvas, set_rect.inset(8.5, 8.5), set_fg, 1.5);
        }
        hit_map.push(set_rect, NotchHitAction::ToggleSettings);

        let next_fg = paint_nav_circle_btn(canvas, next_rect, frame.has_next, false, frame.is_music_page);
        draw_chevron_right(canvas, next_rect.inset(8.0, 8.0), next_fg, 1.6);
        if frame.has_next {
            hit_map.push(next_rect, NotchHitAction::NavNext);
        }
    }
}

fn paint_page_dots(
    canvas: &mut GfxCanvas<'_>,
    footer_rect: RectF,
    frame: &PanelFrameState,
    theme_mode: NotchThemeMode,
    is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    let count = frame.tabs.len();
    if count <= 1 {
        return;
    }
    let is_glass = matches!(theme_mode, NotchThemeMode::Glass | NotchThemeMode::Clear);
    let use_dark_nav = is_light && !is_glass;
    let cy = footer_rect.y + 2.0 + (footer_rect.h - 6.0) * 0.5;

    if !frame.nav_hovered {
        let gap = 6.0;
        let active_w = 16.0;
        let dot_w = 5.0;
        let total_w = (count - 1) as f32 * (dot_w + gap) + active_w;
        let mut x = footer_rect.center_x() - total_w * 0.5;

        for idx in 0..count {
            let is_cur = idx == frame.current_page_index;
            let w = if is_cur { active_w } else { dot_w };
            let r = RectF::new(x, cy - 2.5, w, 5.0);
            let col = if is_cur {
                RgbaColor::rgb(56, 130, 246)
            } else if use_dark_nav {
                RgbaColor::new(0, 0, 0, 0.25)
            } else {
                RgbaColor::new(255, 255, 255, 0.50)
            };
            canvas.fill_rounded_rect(r, 2.5, col);
            hit_map.push(RectF::new(x - 2.0, cy - 10.0, w + 4.0, 20.0), NotchHitAction::SelectTab(idx));
            x += w + gap;
        }
    } else {
        let btn_sz = 28.0;
        let gap = 4.0;
        let pad_x = 8.0;
        let pill_w = count as f32 * btn_sz + (count - 1) as f32 * gap + pad_x * 2.0;
        let pill_h = 34.0;
        let pill = RectF::new(footer_rect.center_x() - pill_w * 0.5, cy - pill_h * 0.5, pill_w, pill_h);

        let (bg, border) = if use_dark_nav {
            (RgbaColor::new(0, 0, 0, 0.08), RgbaColor::new(0, 0, 0, 0.12))
        } else if theme_mode == NotchThemeMode::Clear {
            (RgbaColor::new(255, 255, 255, 0.08), RgbaColor::new(255, 255, 255, 0.15))
        } else {
            (RgbaColor::new(255, 255, 255, 0.12), RgbaColor::new(255, 255, 255, 0.20))
        };
        canvas.fill_rounded_rect(pill, pill_h * 0.5, bg);
        canvas.stroke_rounded_rect(pill.inset(0.5, 0.5), pill_h * 0.5 - 0.5, border, 1.0);

        let mut x = pill.x + pad_x;
        for (idx, &tab) in frame.tabs.iter().enumerate() {
            let is_cur = idx == frame.current_page_index;
            let btn = RectF::new(x, cy - btn_sz * 0.5, btn_sz, btn_sz);
            if is_cur {
                canvas.fill_circle(PointF::new(btn.center_x(), btn.center_y()), btn_sz * 0.5, RgbaColor::rgb(56, 130, 246));
            }
            let icon_col = if is_cur || (is_glass && is_light) {
                RgbaColor::WHITE
            } else if use_dark_nav {
                RgbaColor::rgb(115, 115, 115)
            } else {
                RgbaColor::new(255, 255, 255, 0.75)
            };
            draw_tab_nav_icon(canvas, RectF::new(btn.center_x() - 6.5, btn.center_y() - 6.5, 13.0, 13.0), tab, icon_col);
            hit_map.push(btn, NotchHitAction::SelectTab(idx));
            x += btn_sz + gap;
        }
    }
}
