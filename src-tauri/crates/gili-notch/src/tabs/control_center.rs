use crate::icons::{
    draw_bell_icon, draw_chevron_right, draw_clipboard_icon, draw_volume_icon,
};
use crate::model::{FocusMode, NotchHitAction, NotchHitMap};
use crate::tabs::icons_media::{
    draw_bluetooth_icon, draw_chevron_down, draw_folder_icon, draw_lock_icon, draw_moon_icon,
    draw_power_icon, draw_radio_icon, draw_scissors_icon, draw_sliders_horizontal, draw_wifi_icon,
};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum BrightnessMode {
    #[default]
    Manual,
    Auto,
    Reading,
}

#[derive(Debug, Clone)]
pub struct ControlCenterTabState {
    pub wifi_connected: bool,
    pub wifi_name: String,
    pub network_ping: Option<u32>,
    pub bt_connected: bool,
    pub bt_name: String,
    pub bt_battery: Option<String>,
    pub hotspot_on: bool,
    pub focus_mode: FocusMode,
    pub focus_label: String,
    pub stashed_files_count: u32,
    pub brightness_percent: u8,
    pub brightness_mode: BrightnessMode,
    pub volume_percent: u8,
}

impl Default for ControlCenterTabState {
    fn default() -> Self {
        Self {
            wifi_connected: true,
            wifi_name: "HomeFiber 5G".into(),
            network_ping: Some(18),
            bt_connected: true,
            bt_name: "AirPods Pro".into(),
            bt_battery: Some("85%".into()),
            hotspot_on: false,
            focus_mode: FocusMode::Normal,
            focus_label: "Normal".into(),
            stashed_files_count: 2,
            brightness_percent: 78,
            brightness_mode: BrightnessMode::Manual,
            volume_percent: 64,
        }
    }
}

/// Exact port of `ControlCenterPanel.tsx` inside expanded `PanelFrame`.
pub fn paint_control_center_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &ControlCenterTabState,
    _is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    // Outer `px-6 pt-1 pb-1 gap-2`
    let inner = RectF::new(
        content_rect.x + 24.0,
        content_rect.y + 4.0,
        (content_rect.w - 48.0).max(0.0),
        (content_rect.h - 8.0).max(0.0),
    );

    let right_col_w = 208.0_f32;
    let top_gap = 10.0_f32; // gap-2.5
    let left_w = (inner.w - right_col_w - top_gap).max(160.0);
    let grid_gap = 6.0_f32; // gap-1.5
    let tile_w = (left_w - grid_gap) * 0.5;
    let tile_h = 50.0_f32;

    // 1. Left 2x2 Connectivity & Focus Grid
    let wifi_rect = RectF::new(inner.x, inner.y, tile_w, tile_h);
    let mode_rect = RectF::new(inner.x + tile_w + grid_gap, inner.y, tile_w, tile_h);
    let bt_rect = RectF::new(inner.x, inner.y + tile_h + grid_gap, tile_w, tile_h);
    let hs_rect = RectF::new(inner.x + tile_w + grid_gap, inner.y + tile_h + grid_gap, tile_w, tile_h);

    let wifi_sub = if state.wifi_connected {
        match state.network_ping {
            Some(p) => format!("{} · {} ms", state.wifi_name, p),
            None => state.wifi_name.clone(),
        }
    } else {
        "Not Connected".into()
    };
    paint_conn_tile(canvas, wifi_rect, state.wifi_connected, "Wi-Fi", &wifi_sub, true, false, |c, ir, col| {
        draw_wifi_icon(c, ir, col, 1.6);
    });
    hit_map.push(wifi_rect, NotchHitAction::TabAction("cc:wifi".into()));

    // Mode tile
    paint_mode_tile(canvas, mode_rect, state);
    hit_map.push(mode_rect, NotchHitAction::TabAction("cc:mode".into()));

    let bt_sub = if state.bt_connected {
        match &state.bt_battery {
            Some(b) => format!("{} · {}", state.bt_name, b),
            None => state.bt_name.clone(),
        }
    } else {
        "Not Connected".into()
    };
    paint_conn_tile(canvas, bt_rect, state.bt_connected, "Bluetooth", &bt_sub, true, false, |c, ir, col| {
        draw_bluetooth_icon(c, ir, col, 1.5);
    });
    hit_map.push(bt_rect, NotchHitAction::TabAction("cc:bt".into()));

    paint_conn_tile(
        canvas,
        hs_rect,
        state.hotspot_on,
        "Hotspot",
        if state.hotspot_on { "Active" } else { "Inactive" },
        false,
        false,
        |c, ir, col| {
            draw_radio_icon(c, ir, col, 1.5);
        },
    );
    hit_map.push(hs_rect, NotchHitAction::TabAction("cc:hotspot".into()));

    // 2. Right Column: Session Bar + 4 Quick Action Icons
    let rx = inner.x + left_w + top_gap;
    let sess_rect = RectF::new(rx, inner.y, right_col_w, tile_h);
    paint_session_card(canvas, sess_rect, hit_map);

    let qa_rect = RectF::new(rx, inner.y + tile_h + grid_gap, right_col_w, tile_h);
    paint_quick_actions_card(canvas, qa_rect, state.stashed_files_count, hit_map);

    // 3. Bottom Section: Brightness & Volume Pill Sliders (`mt` via `gap-2` = 8px below top section)
    let sliders_y = inner.y + tile_h * 2.0 + grid_gap + 8.0;
    let bright_rect = RectF::new(inner.x, sliders_y, inner.w, 30.0);
    paint_pill_slider_row(canvas, bright_rect, state.brightness_percent, true, state.brightness_mode, hit_map);

    let vol_rect = RectF::new(inner.x, sliders_y + 30.0 + 6.0, inner.w, 30.0);
    paint_pill_slider_row(canvas, vol_rect, state.volume_percent, false, state.brightness_mode, hit_map);
}

fn paint_conn_tile<F>(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    active: bool,
    title: &str,
    sub: &str,
    has_chevron: bool,
    chevron_down: bool,
    draw_icon: F,
) where
    F: FnOnce(&mut GfxCanvas<'_>, RectF, RgbaColor),
{
    let (bg, border) = if active {
        (RgbaColor::new(56, 130, 246, 0.16), RgbaColor::new(56, 130, 246, 0.40))
    } else {
        (RgbaColor::rgb(16, 16, 21), RgbaColor::rgb(30, 30, 37))
    };
    canvas.fill_rounded_rect(rect, 15.0, bg);
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 14.5, border, 1.0);

    let cy = rect.center_y();
    let circle_x = rect.x + 11.0; // pl-2.5 (10px) + 1px border
    let circle_c = PointF::new(circle_x + 16.0, cy);
    let (c_bg, c_fg) = if active {
        (RgbaColor::rgb(56, 130, 246), RgbaColor::WHITE)
    } else {
        (RgbaColor::rgb(29, 29, 37), RgbaColor::rgb(196, 196, 204))
    };
    canvas.fill_circle(circle_c, 16.0, c_bg);
    draw_icon(canvas, RectF::new(circle_c.x - 8.0, circle_c.y - 8.0, 16.0, 16.0), c_fg);

    let right_pad = if has_chevron { 31.0 } else { 11.0 };
    let text_x = circle_x + 32.0 + 8.0; // gap-2
    let text_w = (rect.right() - right_pad - text_x).max(20.0);

    let title_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.5,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let sub_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: 400,
        color: if active { RgbaColor::rgb(180, 180, 189) } else { RgbaColor::rgb(161, 161, 170) },
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text_ellipsis(RectF::new(text_x, cy - 15.0, text_w, 16.0), title, title_s);
    canvas.draw_text_ellipsis(RectF::new(text_x, cy + 1.0, text_w, 14.0), sub, sub_s);

    if has_chevron {
        let chev_r = RectF::new(rect.right() - 7.0 - 20.0, cy - 7.5, 15.0, 15.0);
        if chevron_down {
            draw_chevron_down(canvas, chev_r, RgbaColor::rgb(161, 161, 170), 1.5);
        } else {
            draw_chevron_right(canvas, chev_r, RgbaColor::rgb(180, 180, 189), 1.5);
        }
    }
}

fn paint_mode_tile(canvas: &mut GfxCanvas<'_>, rect: RectF, state: &ControlCenterTabState) {
    let (bg, border, icon_bg, icon_fg, sub_fg) = match state.focus_mode {
        FocusMode::Dnd => (
            RgbaColor::new(99, 102, 241, 0.16),
            RgbaColor::new(99, 102, 241, 0.40),
            RgbaColor::rgb(99, 102, 241),
            RgbaColor::WHITE,
            RgbaColor::rgb(165, 180, 252),
        ),
        FocusMode::Gaming => (
            RgbaColor::new(244, 63, 94, 0.16),
            RgbaColor::new(244, 63, 94, 0.40),
            RgbaColor::rgb(244, 63, 94),
            RgbaColor::WHITE,
            RgbaColor::rgb(253, 164, 175),
        ),
        FocusMode::Sleep => (
            RgbaColor::new(20, 184, 166, 0.16),
            RgbaColor::new(20, 184, 166, 0.40),
            RgbaColor::rgb(20, 184, 166),
            RgbaColor::WHITE,
            RgbaColor::rgb(94, 234, 212),
        ),
        FocusMode::Normal => (
            RgbaColor::rgb(16, 16, 21),
            RgbaColor::rgb(30, 30, 37),
            RgbaColor::rgb(29, 29, 37),
            RgbaColor::rgb(251, 191, 36),
            RgbaColor::rgb(161, 161, 170),
        ),
    };
    canvas.fill_rounded_rect(rect, 15.0, bg);
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 14.5, border, 1.0);

    let cy = rect.center_y();
    let circle_x = rect.x + 11.0;
    let circle_c = PointF::new(circle_x + 16.0, cy);
    canvas.fill_circle(circle_c, 16.0, icon_bg);
    draw_bell_icon(canvas, RectF::new(circle_c.x - 8.0, circle_c.y - 8.0, 16.0, 16.0), icon_fg, 1.5);

    let text_x = circle_x + 40.0;
    let text_w = (rect.right() - 31.0 - text_x).max(20.0);
    let title_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.5,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let sub_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: if state.focus_mode == FocusMode::Normal { 400 } else { 500 },
        color: sub_fg,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text_ellipsis(RectF::new(text_x, cy - 15.0, text_w, 16.0), "Mode", title_s);
    canvas.draw_text_ellipsis(RectF::new(text_x, cy + 1.0, text_w, 14.0), &state.focus_label, sub_s);

    draw_chevron_down(
        canvas,
        RectF::new(rect.right() - 7.0 - 20.0, cy - 7.5, 15.0, 15.0),
        RgbaColor::rgb(161, 161, 170),
        1.5,
    );
}

fn paint_session_card(canvas: &mut GfxCanvas<'_>, rect: RectF, hit_map: &mut NotchHitMap) {
    canvas.fill_rounded_rect(rect, 15.0, RgbaColor::rgb(16, 16, 21));
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 14.5, RgbaColor::rgb(30, 30, 37), 1.0);

    // `p-1.5` (6px) + 1px border = 7px inset
    let in_r = rect.inset(7.0, 7.0);
    let lock_r = RectF::new(in_r.x, in_r.y, 36.0, 36.0);
    let sleep_r = RectF::new(lock_r.right() + 6.0, in_r.y, 36.0, 36.0);
    let pwr_r = RectF::new(sleep_r.right() + 6.0, in_r.y, (in_r.right() - (sleep_r.right() + 6.0)).max(40.0), 36.0);

    canvas.fill_rounded_rect(lock_r, 10.0, RgbaColor::rgb(29, 29, 37));
    draw_lock_icon(canvas, lock_r.inset(10.5, 10.5), RgbaColor::rgb(228, 228, 231), 1.5);
    hit_map.push(lock_r, NotchHitAction::TabAction("cc:lock".into()));

    canvas.fill_rounded_rect(sleep_r, 10.0, RgbaColor::rgb(29, 29, 37));
    draw_moon_icon(canvas, sleep_r.inset(10.5, 10.5), RgbaColor::rgb(228, 228, 231), 1.5);
    hit_map.push(sleep_r, NotchHitAction::TabAction("cc:sleep".into()));

    canvas.fill_rounded_rect(pwr_r, 10.0, RgbaColor::new(255, 107, 90, 0.14));
    let pwr_fg = RgbaColor::rgb(255, 155, 143);
    let label_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.0,
        weight: 600,
        color: pwr_fg,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let lw = canvas.measure_text("Power", label_s, 60.0).width;
    let total_w = 13.5 + 4.0 + lw + 4.0 + 12.0;
    let sx = pwr_r.center_x() - total_w * 0.5;
    let cy = pwr_r.center_y();
    draw_power_icon(canvas, RectF::new(sx, cy - 6.75, 13.5, 13.5), pwr_fg, 1.5);
    canvas.draw_text(RectF::new(sx + 17.5, pwr_r.y, lw + 4.0, pwr_r.h), "Power", label_s);
    draw_chevron_down(canvas, RectF::new(sx + 17.5 + lw + 4.0, cy - 6.0, 12.0, 12.0), pwr_fg, 1.6);
    hit_map.push(pwr_r, NotchHitAction::TabAction("cc:power".into()));
}

fn paint_quick_actions_card(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    stashed_files: u32,
    hit_map: &mut NotchHitMap,
) {
    canvas.fill_rounded_rect(rect, 15.0, RgbaColor::rgb(16, 16, 21));
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 14.5, RgbaColor::rgb(30, 30, 37), 1.0);

    let in_r = rect.inset(7.0, 7.0);
    let gap = 6.0;
    let bw = (in_r.w - gap * 3.0) / 4.0;
    let fg = RgbaColor::rgb(228, 228, 231);

    let qa_cmds = ["cc:snip", "cc:tab:clipboard", "cc:tab:todo", "cc:tab:shelf"];
    for i in 0..4 {
        let br = RectF::new(in_r.x + i as f32 * (bw + gap), in_r.y, bw, 36.0);
        canvas.fill_rounded_rect(br, 10.0, RgbaColor::rgb(29, 29, 37));
        hit_map.push(br, NotchHitAction::TabAction(qa_cmds[i].into()));
        let ir = RectF::new(br.center_x() - 7.5, br.center_y() - 7.5, 15.0, 15.0);
        match i {
            0 => draw_scissors_icon(canvas, ir, fg, 1.5),
            1 => draw_clipboard_icon(canvas, ir, fg, 1.5),
            2 => {
                // ListTodo icon
                for ry in [0.26, 0.50, 0.74] {
                    canvas.fill_circle(PointF::new(ir.x + ir.w * 0.20, ir.y + ir.h * ry), 1.3, fg);
                    canvas.draw_line(
                        PointF::new(ir.x + ir.w * 0.36, ir.y + ir.h * ry),
                        PointF::new(ir.x + ir.w * 0.86, ir.y + ir.h * ry),
                        fg,
                        1.5,
                        true,
                    );
                }
            }
            _ => {
                draw_folder_icon(canvas, ir, fg, 1.5);
                if stashed_files > 0 {
                    let badge = RectF::new(br.right() - 10.0, br.y - 4.0, 14.0, 14.0);
                    canvas.fill_rounded_rect(badge, 7.0, RgbaColor::rgb(56, 130, 246));
                    let bs = TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 9.0,
                        weight: 700,
                        color: RgbaColor::WHITE,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        tabular_nums: true,
                        tracking_em: 0.0,
                        no_wrap: true,
                    };
                    canvas.draw_text(badge, &stashed_files.to_string(), bs);
                }
            }
        }
    }
}

fn paint_pill_slider_row(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    percent: u8,
    is_brightness: bool,
    bmode: BrightnessMode,
    hit_map: &mut NotchHitMap,
) {
    let pct = percent.min(100);
    let right_btn = RectF::new(rect.right() - 30.0, rect.y, 30.0, 30.0);
    let pct_rect = RectF::new(right_btn.x - 10.0 - 38.0, rect.y, 38.0, 30.0);
    let track = RectF::new(rect.x, rect.y, (pct_rect.x - 10.0 - rect.x).max(60.0), 30.0);
    hit_map.push(
        track,
        NotchHitAction::TabAction(if is_brightness { "cc:bright_step" } else { "cc:vol_step" }.into()),
    );
    hit_map.push(
        right_btn,
        NotchHitAction::TabAction(if is_brightness { "cc:bright_mode" } else { "cc:tab:mixer" }.into()),
    );

    let clipped = canvas.push_clip_rounded_rect(track, 15.0);
    canvas.fill_rect(track, RgbaColor::rgb(21, 21, 27));
    let fw = track.w * (pct as f32 / 100.0);
    if fw > 0.5 {
        canvas.fill_rect(RectF::new(track.x, track.y, fw, track.h), RgbaColor::rgb(228, 228, 231));
    }
    if clipped {
        canvas.pop_layer();
    }

    let icon_col = if pct > 10 { RgbaColor::rgb(11, 11, 13) } else { RgbaColor::rgb(228, 228, 231) };
    let icon_r = RectF::new(track.x + 12.0, track.center_y() - 7.25, 14.5, 14.5);
    if is_brightness {
        // Monochrome Sun icon inside slider
        let c = PointF::new(icon_r.center_x(), icon_r.center_y());
        canvas.stroke_circle(c, 3.0, icon_col, 1.4);
        for i in 0..8 {
            let a = i as f32 * std::f32::consts::FRAC_PI_4;
            canvas.draw_line(
                PointF::new(c.x + a.cos() * 4.8, c.y + a.sin() * 4.8),
                PointF::new(c.x + a.cos() * 6.4, c.y + a.sin() * 6.4),
                icon_col,
                1.4,
                true,
            );
        }
    } else {
        draw_volume_icon(canvas, icon_r, icon_col, 1.4);
    }

    let pct_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.0,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Right,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(pct_rect, &format!("{pct}%"), pct_s);

    let bc = PointF::new(right_btn.center_x(), right_btn.center_y());
    if is_brightness {
        let is_auto = bmode == BrightnessMode::Auto;
        canvas.fill_circle(
            bc,
            15.0,
            if is_auto { RgbaColor::new(56, 130, 246, 0.20) } else { RgbaColor::rgb(23, 23, 28) },
        );
        if is_auto {
            canvas.stroke_circle(bc, 14.5, RgbaColor::new(56, 130, 246, 0.40), 1.0);
        }
        if bmode == BrightnessMode::Reading {
            draw_moon_icon(canvas, right_btn.inset(7.75, 7.75), RgbaColor::rgb(129, 140, 248), 1.5);
        } else {
            let a_s = TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.5,
                weight: 600,
                color: if is_auto { RgbaColor::rgb(56, 130, 246) } else { RgbaColor::rgb(228, 228, 231) },
                align: TextAlign::Center,
                valign: VAlign::Center,
                tabular_nums: false,
                tracking_em: 0.0,
                no_wrap: true,
            };
            canvas.draw_text(right_btn, "A", a_s);
        }
    } else {
        canvas.fill_circle(bc, 15.0, RgbaColor::rgb(23, 23, 28));
        draw_sliders_horizontal(canvas, right_btn.inset(7.75, 7.75), RgbaColor::rgb(228, 228, 231), 1.4);
    }
}
