use crate::flyouts::icons::{
    draw_accessibility_icon, draw_battery_glyph, draw_bluetooth_icon, draw_chevron_right,
    draw_leaf_icon, draw_pencil_icon, draw_plane_icon, draw_settings_gear, draw_sliders_horizontal,
};
use crate::flyouts::theme::{paint_flyout_card, paint_flyout_chip, paint_flyout_shell, FlyoutPalette};
use crate::flyouts::{FlyoutAction, FlyoutHitMap};
use crate::icons::{draw_volume_icon, draw_wifi_icon};
use crate::modules::primitives::{
    draw_moon_icon, draw_music_icon, draw_pause_bars, draw_play_tri, draw_skip_back, draw_skip_fwd,
    draw_sun_icon,
};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct QuickSettingsMedia {
    pub app: String,
    pub title: String,
    pub artist: String,
    pub is_playing: bool,
    pub progress_01: f32,
}

#[derive(Debug, Clone)]
pub struct QuickSettingsState {
    pub language: Language,
    pub wifi_enabled: bool,
    pub wifi_ssid: String,
    pub bluetooth_enabled: bool,
    pub bluetooth_device: String,
    pub airplane_mode: bool,
    pub accessibility_active_count: usize,
    pub battery_saver: bool,
    pub night_light: bool,
    pub brightness_pct: u8,
    pub volume_pct: u8,
    pub volume_muted: bool,
    pub battery_pct: u8,
    pub battery_charging: bool,
    pub tile_page: u8,
    pub media: Option<QuickSettingsMedia>,
}

impl QuickSettingsState {
    pub fn parity_fixture() -> Self {
        Self {
            language: Language::En,
            wifi_enabled: true,
            wifi_ssid: "Gili_5G".into(),
            bluetooth_enabled: false,
            bluetooth_device: String::new(),
            airplane_mode: false,
            accessibility_active_count: 0,
            battery_saver: false,
            night_light: false,
            brightness_pct: 64,
            volume_pct: 50,
            volume_muted: false,
            battery_pct: 100,
            battery_charging: false,
            tile_page: 0,
            media: None,
        }
    }
}

fn paint_toggle_tile(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    active: bool,
    has_chevron: bool,
    title: &str,
    sub: &str,
    pal: &FlyoutPalette,
    draw_icon: impl FnOnce(&mut GfxCanvas<'_>, f32, f32, RgbaColor),
) {
    let (bg, bd, fg, sub_fg, ic) = if active {
        (pal.tile_active_bg, pal.tile_active_border, pal.tile_active_text, pal.tile_active_subtext, pal.tile_active_subtext)
    } else {
        // Matches current WebView2 `border-[var(--taskbar-card-border)]` currentColor fallback
        (pal.control_bg, pal.text, pal.text, pal.text_muted, pal.text_2)
    };
    canvas.fill_rounded_rect(rect, 16.0, bg);
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 15.5, bd, 1.0);

    let icx = rect.x + 12.0 + 9.5;
    draw_icon(canvas, icx, rect.center_y(), ic);

    let right_reserve = if has_chevron { 40.0 } else { 12.0 };
    let tx = icx + 9.5 + 10.0;
    let tw = (rect.right() - right_reserve - tx).max(16.0);
    canvas.draw_text_ellipsis(
        RectF::new(tx, rect.center_y() - 16.0, tw, 17.0),
        title,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.5,
            weight: 600,
            color: fg,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    canvas.draw_text_ellipsis(
        RectF::new(tx, rect.center_y() + 1.0, tw, 15.0),
        sub,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 400,
            color: sub_fg,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );

    if has_chevron {
        let div_x = rect.right() - 12.0 - 24.0 - 6.0;
        canvas.fill_rect(RectF::new(div_x, rect.center_y() - 11.0, 1.0, 22.0), pal.separator);
        draw_chevron_right(canvas, rect.right() - 12.0 - 12.0, rect.center_y(), 16.0, ic, 2.2);
    }
}

pub fn paint_quick_settings(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &QuickSettingsState,
    pal: &FlyoutPalette,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let is_id = state.language == Language::Id;
    let pad = 15.0;
    let inner = bounds.inset(pad, pad);
    let mut y = inner.y;

    // 1. Optional Media Card
    if let Some(ref m) = state.media {
        let card_r = RectF::new(inner.x, y, inner.w, 166.0);
        paint_flyout_card(canvas, card_r, 16.0, pal);
        let ci = card_r.inset(10.0, 10.0);
        let badge_r = RectF::new(ci.x, ci.y, 20.0, 20.0);
        canvas.fill_circle(PointF::new(badge_r.center_x(), badge_r.center_y()), 10.0, pal.chip_bg);
        draw_music_icon(canvas, badge_r.center_x(), badge_r.center_y(), 11.0, pal.text_2);
        canvas.draw_text_ellipsis(
            RectF::new(badge_r.right() + 8.0, ci.y, ci.w - 30.0, 20.0),
            &m.app,
            TextStyle { family: FontFamilyKind::Sans, size: 11.5, weight: 500, color: pal.text_2, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
        );

        let art_r = RectF::new(ci.right() - 50.0, ci.y + 28.0, 50.0, 50.0);
        canvas.fill_rounded_rect(art_r, 12.0, pal.chip_bg);
        draw_music_icon(canvas, art_r.center_x(), art_r.center_y(), 20.0, pal.text_2);
        let tw = (art_r.x - 12.0 - ci.x).max(40.0);
        canvas.draw_text_ellipsis(
            RectF::new(ci.x, art_r.y + 6.0, tw, 20.0),
            &m.title,
            TextStyle { family: FontFamilyKind::Sans, size: 14.5, weight: 600, color: pal.text, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
        );
        canvas.draw_text_ellipsis(
            RectF::new(ci.x, art_r.y + 28.0, tw, 16.0),
            &m.artist,
            TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 400, color: pal.text_2, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
        );

        let prog_r = RectF::new(ci.x, art_r.bottom() + 8.0, ci.w, 4.0);
        canvas.fill_rounded_rect(prog_r, 2.0, pal.separator);
        canvas.fill_rounded_rect(RectF::new(prog_r.x, prog_r.y, (prog_r.w * m.progress_01.clamp(0.0, 1.0)).max(4.0), 4.0), 2.0, pal.accent);

        let ctrl_y = prog_r.bottom() + 8.0;
        let play_r = RectF::new(ci.center_x() - 22.0, ctrl_y, 44.0, 44.0);
        let prev_r = RectF::new(play_r.x - 10.0 - 40.0, ctrl_y + 2.0, 40.0, 40.0);
        let next_r = RectF::new(play_r.right() + 10.0, ctrl_y + 2.0, 40.0, 40.0);
        canvas.fill_rounded_rect(play_r, 15.0, pal.accent);
        draw_skip_back(canvas, prev_r.center_x(), prev_r.center_y(), 17.0, pal.text_2);
        if m.is_playing {
            draw_pause_bars(canvas, play_r.center_x(), play_r.center_y(), 17.0, pal.accent_text);
        } else {
            draw_play_tri(canvas, play_r.center_x() + 1.0, play_r.center_y(), 17.0, pal.accent_text);
        }
        draw_skip_fwd(canvas, next_r.center_x(), next_r.center_y(), 17.0, pal.text_2);
        hits.push(prev_r, FlyoutAction::MediaPrev);
        hits.push(play_r, FlyoutAction::MediaToggle);
        hits.push(next_r, FlyoutAction::MediaNext);
        y = card_r.bottom() + 10.0;
    }

    // 2. Quick Action Toggles (2 cols x 3 rows, gap-2 = 8px, h-[60px])
    let tile_w = (inner.w - 8.0) * 0.5;
    let tile_h = 60.0;
    let on_lbl = if is_id { "Aktif" } else { "On" };
    let off_lbl = if is_id { "Mati" } else { "Off" };

    let r0 = RectF::new(inner.x, y, tile_w, tile_h);
    let wifi_sub = if state.wifi_enabled {
        if state.wifi_ssid.is_empty() { on_lbl } else { state.wifi_ssid.as_str() }
    } else {
        off_lbl
    };
    paint_toggle_tile(canvas, r0, state.wifi_enabled, true, "Wi-Fi", wifi_sub, pal, |c, cx, cy, col| {
        draw_wifi_icon(c, cx, cy, 19.0, col);
    });
    hits.push(r0, FlyoutAction::ToggleWifi);

    let r1 = RectF::new(inner.x + tile_w + 8.0, y, tile_w, tile_h);
    let bt_sub = if state.bluetooth_enabled {
        if state.bluetooth_device.is_empty() { on_lbl } else { state.bluetooth_device.as_str() }
    } else {
        off_lbl
    };
    paint_toggle_tile(canvas, r1, state.bluetooth_enabled, true, "Bluetooth", bt_sub, pal, |c, cx, cy, col| {
        draw_bluetooth_icon(c, cx, cy, 19.0, col);
    });
    hits.push(r1, FlyoutAction::ToggleBluetooth);

    let r2 = RectF::new(inner.x, y + 68.0, tile_w, tile_h);
    paint_toggle_tile(
        canvas,
        r2,
        state.airplane_mode,
        false,
        if is_id { "Mode pesawat" } else { "Airplane mode" },
        if state.airplane_mode { on_lbl } else { off_lbl },
        pal,
        |c, cx, cy, col| draw_plane_icon(c, cx, cy, 19.0, col),
    );
    hits.push(r2, FlyoutAction::ToggleAirplane);

    let r3 = RectF::new(inner.x + tile_w + 8.0, y + 68.0, tile_w, tile_h);
    let a11y_sub = if state.accessibility_active_count > 0 {
        format!("{} active", state.accessibility_active_count)
    } else if is_id {
        "Atur".into()
    } else {
        "Configure".into()
    };
    paint_toggle_tile(
        canvas,
        r3,
        state.accessibility_active_count > 0,
        true,
        if is_id { "Aksesibilitas" } else { "Accessibility" },
        &a11y_sub,
        pal,
        |c, cx, cy, col| draw_accessibility_icon(c, cx, cy, 19.0, col),
    );
    hits.push(r3, FlyoutAction::OpenSubmenu("accessibility".into()));

    let r4 = RectF::new(inner.x, y + 136.0, tile_w, tile_h);
    paint_toggle_tile(
        canvas,
        r4,
        state.battery_saver,
        false,
        if is_id { "Penghemat daya" } else { "Energy saver" },
        if state.battery_saver { on_lbl } else { off_lbl },
        pal,
        |c, cx, cy, col| draw_leaf_icon(c, cx, cy, 19.0, col),
    );
    hits.push(r4, FlyoutAction::ToggleBatterySaver);

    let r5 = RectF::new(inner.x + tile_w + 8.0, y + 136.0, tile_w, tile_h);
    paint_toggle_tile(
        canvas,
        r5,
        state.night_light,
        false,
        if is_id { "Lampu malam" } else { "Night light" },
        if state.night_light { on_lbl } else { off_lbl },
        pal,
        |c, cx, cy, col| draw_moon_icon(c, cx, cy, 19.0, col),
    );
    hits.push(r5, FlyoutAction::ToggleNightLight);

    y += 196.0 + 10.0;

    // 3. Brightness & Volume Sliders (gap-2 = 8px, h-10 = 40px)
    let slider_w = inner.w - 10.0 - 34.0 - 10.0 - 40.0;
    let br_r = RectF::new(inner.x, y, slider_w, 40.0);
    paint_slider_bar(canvas, br_r, state.brightness_pct, pal, |c, cx, cy, col| {
        draw_sun_icon(c, cx, cy, 16.0, col);
    });
    canvas.draw_text(
        RectF::new(br_r.right() + 10.0, y, 34.0, 40.0),
        &format!("{}%", state.brightness_pct),
        TextStyle { family: FontFamilyKind::Mono, size: 12.0, weight: 400, color: pal.text_2, align: TextAlign::Right, valign: VAlign::Center, tabular_nums: true, no_wrap: true, ..Default::default() },
    );
    hits.push(br_r, FlyoutAction::BrightnessSlider);

    let vy = y + 48.0;
    let vol_pct = if state.volume_muted { 0 } else { state.volume_pct };
    let vol_r = RectF::new(inner.x, vy, slider_w, 40.0);
    paint_slider_bar(canvas, vol_r, vol_pct, pal, |c, cx, cy, col| {
        draw_volume_icon(c, cx, cy, 16.0, col);
    });
    canvas.draw_text(
        RectF::new(vol_r.right() + 10.0, vy, 34.0, 40.0),
        &format!("{vol_pct}%"),
        TextStyle { family: FontFamilyKind::Mono, size: 12.0, weight: 400, color: pal.text_2, align: TextAlign::Right, valign: VAlign::Center, tabular_nums: true, no_wrap: true, ..Default::default() },
    );
    let mix_r = RectF::new(inner.right() - 40.0, vy, 40.0, 40.0);
    paint_flyout_chip(canvas, mix_r, 12.0, false, pal);
    draw_sliders_horizontal(canvas, mix_r.center_x(), mix_r.center_y(), 16.0, pal.text_2);
    hits.push(vol_r, FlyoutAction::VolumeSlider);
    hits.push(mix_r, FlyoutAction::SwitchTarget("volume".into()));

    // 4. Footer (border-t mt-3 pt-1.5 h-11 -mx-3.5)
    let foot_y = vy + 40.0 + 12.0;
    canvas.fill_rect(RectF::new(bounds.x + 1.0, foot_y, bounds.w - 2.0, 1.0), pal.separator);
    let foot_cy = foot_y + 24.0;
    draw_battery_glyph(canvas, inner.x, foot_cy, state.battery_pct, pal.status_green);
    canvas.draw_text(
        RectF::new(inner.x + 30.0, foot_cy - 10.0, 44.0, 20.0),
        &format!("{}%", state.battery_pct),
        TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 500, color: pal.status_green, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
    );

    // Page dots centered between left battery block and right edit/settings buttons
    let dot_y = foot_cy - 4.0;
    let dots_x = inner.x + 179.0 - 15.0;
    let p0_w = if state.tile_page == 0 { 16.0 } else { 8.0 };
    let p1_w = if state.tile_page == 1 { 16.0 } else { 8.0 };
    canvas.fill_rounded_rect(RectF::new(dots_x, dot_y, p0_w, 8.0), 4.0, if state.tile_page == 0 { pal.accent } else { pal.switch_off });
    canvas.fill_rounded_rect(RectF::new(dots_x + p0_w + 6.0, dot_y, p1_w, 8.0), 4.0, if state.tile_page == 1 { pal.accent } else { pal.switch_off });

    let gear_r = RectF::new(inner.right() - 34.0, foot_cy - 17.0, 34.0, 34.0);
    let edit_r = RectF::new(gear_r.x - 6.0 - 34.0, foot_cy - 17.0, 34.0, 34.0);
    paint_flyout_chip(canvas, edit_r, 11.0, false, pal);
    draw_pencil_icon(canvas, edit_r.center_x(), edit_r.center_y(), 15.0, pal.text_2);
    paint_flyout_chip(canvas, gear_r, 11.0, false, pal);
    draw_settings_gear(canvas, gear_r.center_x(), gear_r.center_y(), 16.0, pal.text_2);
    hits.push(edit_r, FlyoutAction::PowerAction("quicksettings_edit".into()));
    hits.push(gear_r, FlyoutAction::PowerAction("settings".into()));
}

fn paint_slider_bar(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    pct: u8,
    pal: &FlyoutPalette,
    draw_icon: impl FnOnce(&mut GfxCanvas<'_>, f32, f32, RgbaColor),
) {
    canvas.fill_rounded_rect(rect, 13.0, pal.card_muted);
    let inner_r = rect.inset(1.0, 1.0);
    let fill_w = inner_r.w * (pct.min(100) as f32 / 100.0);
    if fill_w > 0.5 {
        let clipped = canvas.push_clip_rounded_rect(inner_r, 12.0);
        canvas.fill_rect(RectF::new(inner_r.x, inner_r.y, fill_w, inner_r.h), pal.slider_fill);
        if clipped {
            canvas.pop_layer();
        }
    }
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 12.5, pal.text, 1.0);
    let ic = if pct < 14 { pal.text } else { pal.accent_text };
    draw_icon(canvas, rect.x + 12.0 + 8.0, rect.center_y(), ic);
}
