use crate::icons::{
    draw_accessibility_icon, draw_battery_icon, draw_bluetooth_icon, draw_chevron_left,
    draw_chevron_right, draw_crop_icon, draw_leaf_icon, draw_lock_icon, draw_monitor_icon,
    draw_moon_icon, draw_music_icon, draw_pause_icon, draw_plane_icon, draw_play_icon,
    draw_radio_icon, draw_refresh_icon, draw_settings_gear, draw_skip_back, draw_skip_fwd,
    draw_sun_icon, draw_volume_icon, draw_wifi_icon,
};
use crate::model::{
    FlyoutAction, FlyoutBitmap, FlyoutHitMap, FlyoutUiRuntime, SliderTarget,
};
use crate::theme::{
    paint_flyout_card, paint_flyout_chip, paint_flyout_shell, paint_slider_bar,
    paint_toggle_switch, FlyoutPalette,
};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum QuickSubmenu {
    #[default]
    None,
    Wifi,
    Bluetooth,
    Accessibility,
}

#[derive(Debug, Clone)]
pub struct WifiNetworkItem {
    pub ssid: String,
    pub signal_pct: u8,
    pub secured: bool,
    pub is_saved: bool,
    pub connected: bool,
}

#[derive(Debug, Clone)]
pub struct BluetoothDeviceItem {
    pub name: String,
    pub connected: bool,
    pub battery_pct: Option<u8>,
}

#[derive(Debug, Clone, Default)]
pub struct AccessibilityToggles {
    pub magnifier: bool,
    pub color_filters: bool,
    pub narrator: bool,
    pub mono_audio: bool,
    pub live_captions: bool,
}

impl AccessibilityToggles {
    pub fn active_count(&self) -> usize {
        [self.magnifier, self.color_filters, self.narrator, self.mono_audio, self.live_captions]
            .into_iter()
            .filter(|v| *v)
            .count()
    }
}

#[derive(Debug, Clone)]
pub struct QuickSettingsMedia {
    pub app: String,
    pub title: String,
    pub artist: String,
    pub is_playing: bool,
    pub progress_01: f32,
    pub artwork: Option<FlyoutBitmap>,
}

#[derive(Debug, Clone)]
pub struct QuickSettingsState {
    pub language: Language,
    pub wifi_enabled: bool,
    pub wifi_ssid: String,
    pub wifi_networks: Vec<WifiNetworkItem>,
    pub wifi_password_ssid: Option<String>,
    pub wifi_password_input: String,
    pub bluetooth_enabled: bool,
    pub bluetooth_device: String,
    pub bt_devices: Vec<BluetoothDeviceItem>,
    pub airplane_mode: bool,
    pub battery_saver: bool,
    pub night_light: bool,
    pub hotspot_enabled: bool,
    pub dnd_enabled: bool,
    pub accessibility: AccessibilityToggles,
    pub brightness_pct: u8,
    pub volume_pct: u8,
    pub volume_muted: bool,
    pub battery_pct: u8,
    pub battery_charging: bool,
    pub tile_page: u8,
    pub submenu: QuickSubmenu,
    pub media: Option<QuickSettingsMedia>,
}

impl Default for QuickSettingsState {
    fn default() -> Self {
        Self {
            language: Language::En,
            wifi_enabled: true,
            wifi_ssid: String::new(),
            wifi_networks: Vec::new(),
            wifi_password_ssid: None,
            wifi_password_input: String::new(),
            bluetooth_enabled: false,
            bluetooth_device: String::new(),
            bt_devices: Vec::new(),
            airplane_mode: false,
            battery_saver: false,
            night_light: false,
            hotspot_enabled: false,
            dnd_enabled: false,
            accessibility: AccessibilityToggles::default(),
            brightness_pct: 70,
            volume_pct: 50,
            volume_muted: false,
            battery_pct: 100,
            battery_charging: false,
            tile_page: 0,
            submenu: QuickSubmenu::None,
            media: None,
        }
    }
}

fn paint_tile(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    active: bool,
    hovered: bool,
    has_chevron: bool,
    title: &str,
    sub: &str,
    pal: &FlyoutPalette,
    draw_icon: impl FnOnce(&mut GfxCanvas<'_>, f32, f32, RgbaColor),
) {
    let (bg, bd, fg, sub_fg, ic) = if active {
        (
            pal.tile_active_bg,
            pal.tile_active_border,
            pal.tile_active_text,
            pal.tile_active_subtext,
            pal.tile_active_subtext,
        )
    } else {
        (
            if hovered { pal.item_hover } else { pal.card_bg },
            pal.card_border,
            pal.text,
            pal.text_muted,
            pal.text_2,
        )
    };
    canvas.fill_rounded_rect(rect, 14.0, bg);
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 13.5, bd, 1.0);

    let icx = rect.x + 20.0;
    draw_icon(canvas, icx, rect.center_y(), ic);

    let right_reserve = if has_chevron { 34.0 } else { 10.0 };
    let tx = icx + 15.0;
    let tw = (rect.right() - right_reserve - tx).max(16.0);
    canvas.draw_text_ellipsis(
        RectF::new(tx, rect.center_y() - 15.0, tw, 16.0),
        title,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.0,
            weight: 600,
            color: fg,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    canvas.draw_text_ellipsis(
        RectF::new(tx, rect.center_y() + 1.0, tw, 14.0),
        sub,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.5,
            weight: 400,
            color: sub_fg,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );

    if has_chevron {
        let div_x = rect.right() - 30.0;
        canvas.fill_rect(RectF::new(div_x, rect.y + 10.0, 1.0, rect.h - 20.0), pal.separator);
        draw_chevron_right(canvas, rect.right() - 15.0, rect.center_y(), 12.0, sub_fg);
    }
}

pub fn paint_quick_settings(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &QuickSettingsState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let inner = bounds.inset(14.0, 14.0);

    match state.submenu {
        QuickSubmenu::None => paint_main_page(canvas, inner, state, pal, ui, hits),
        QuickSubmenu::Wifi => paint_wifi_submenu(canvas, inner, state, pal, ui, hits),
        QuickSubmenu::Bluetooth => paint_bluetooth_submenu(canvas, inner, state, pal, ui, hits),
        QuickSubmenu::Accessibility => paint_accessibility_submenu(canvas, inner, state, pal, ui, hits),
    }

    if let Some(ref banner) = ui.status_banner {
        if !banner.trim().is_empty() {
            let br = RectF::new(inner.x, inner.bottom() - 62.0, inner.w, 24.0);
            canvas.fill_rounded_rect(br, 7.0, pal.surface_bg);
            canvas.fill_rounded_rect(br, 7.0, RgbaColor::new(239, 68, 68, 0.18));
            canvas.stroke_rounded_rect(br.inset(0.5, 0.5), 6.5, pal.status_red.with_alpha(0.45), 1.0);
            canvas.draw_text_ellipsis(
                br.inset(8.0, 0.0),
                banner,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 500,
                    color: pal.status_red,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
        }
    }
}

fn paint_main_page(
    canvas: &mut GfxCanvas<'_>,
    inner: RectF,
    state: &QuickSettingsState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    let is_id = state.language == Language::Id;
    let mut y = inner.y;

    // 1. Optional Now Playing Media Card with real album artwork
    if let Some(ref m) = state.media {
        let card = RectF::new(inner.x, y, inner.w, 126.0);
        paint_flyout_card(canvas, card, pal, Some(16.0));
        let art = RectF::new(card.x + 12.0, card.y + 12.0, 52.0, 52.0);
        if let Some(ref bmp) = m.artwork {
            canvas.draw_bitmap_bgra(art, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
        } else {
            canvas.fill_rounded_rect(art, 10.0, pal.tile_active_bg);
            draw_music_icon(canvas, art.center_x(), art.center_y(), 20.0, pal.link);
        }
        canvas.draw_text_ellipsis(
            RectF::new(art.right() + 10.0, card.y + 14.0, card.w - 86.0, 18.0),
            &m.title,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.5,
                weight: 600,
                color: pal.text,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        canvas.draw_text_ellipsis(
            RectF::new(art.right() + 10.0, card.y + 33.0, card.w - 86.0, 16.0),
            &m.artist,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.0,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        canvas.draw_text_ellipsis(
            RectF::new(art.right() + 10.0, card.y + 50.0, card.w - 86.0, 14.0),
            &m.app,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 10.0,
                weight: 500,
                color: pal.link,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );

        let bar = RectF::new(card.x + 12.0, card.y + 74.0, card.w - 24.0, 4.0);
        canvas.fill_rounded_rect(bar, 2.0, pal.slider_track);
        let fw = (bar.w * m.progress_01.clamp(0.0, 1.0)).max(2.0);
        canvas.fill_rounded_rect(RectF::new(bar.x, bar.y, fw, bar.h), 2.0, pal.accent);

        let cy = card.y + 102.0;
        let prev_r = RectF::new(card.center_x() - 62.0, cy - 15.0, 30.0, 30.0);
        let play_r = RectF::new(card.center_x() - 17.0, cy - 17.0, 34.0, 34.0);
        let next_r = RectF::new(card.center_x() + 32.0, cy - 15.0, 30.0, 30.0);
        paint_flyout_chip(canvas, prev_r, 15.0, pal, ui.is_hovered("qs:prev"));
        draw_skip_back(canvas, prev_r.center_x(), prev_r.center_y(), 13.0, pal.text);
        hits.push_hover(prev_r, FlyoutAction::MediaPrev, "qs:prev");

        canvas.fill_rounded_rect(
            play_r,
            17.0,
            if ui.is_hovered("qs:play") { pal.accent_hover } else { pal.accent },
        );
        if m.is_playing {
            draw_pause_icon(canvas, play_r.center_x(), play_r.center_y(), 14.0, pal.accent_text);
        } else {
            draw_play_icon(canvas, play_r.center_x() + 1.0, play_r.center_y(), 13.0, pal.accent_text);
        }
        hits.push_hover(play_r, FlyoutAction::MediaToggle, "qs:play");

        paint_flyout_chip(canvas, next_r, 15.0, pal, ui.is_hovered("qs:next"));
        draw_skip_fwd(canvas, next_r.center_x(), next_r.center_y(), 13.0, pal.text);
        hits.push_hover(next_r, FlyoutAction::MediaNext, "qs:next");

        y += 136.0;
    }

    // 2. 2x3 Quick Tiles Grid (Page 0 or Page 1!)
    let gap = 8.0;
    let tw = (inner.w - gap) * 0.5;
    let th = 56.0;
    let a11y_count = state.accessibility.active_count();
    let a11y_sub = if a11y_count > 0 {
        if is_id {
            format!("{a11y_count} aktif")
        } else {
            format!("{a11y_count} active")
        }
    } else if is_id {
        "Buka menu".into()
    } else {
        "Open menu".into()
    };

    if state.tile_page == 0 {
        let on_lbl = if is_id { "Aktif" } else { "On" };
        let off_lbl = if is_id { "Mati" } else { "Off" };

        // Tile 0: Wi-Fi (split chevron hitbox -> submenu)
        let r0 = RectF::new(inner.x, y, tw, th);
        let wifi_sub = if state.wifi_enabled && !state.wifi_ssid.is_empty() {
            state.wifi_ssid.as_str()
        } else if state.wifi_enabled {
            on_lbl
        } else {
            off_lbl
        };
        paint_tile(canvas, r0, state.wifi_enabled, ui.is_hovered("qs:wifi"), true, "Wi-Fi", wifi_sub, pal, |c, x, cy, col| {
            draw_wifi_icon(c, x, cy, 16.0, col);
        });
        hits.push_hover(RectF::new(r0.x, r0.y, r0.w - 30.0, r0.h), FlyoutAction::ToggleWifi, "qs:wifi");
        hits.push_hover(RectF::new(r0.right() - 30.0, r0.y, 30.0, r0.h), FlyoutAction::OpenSubmenu("wifi".into()), "qs:wifi_sub");

        // Tile 1: Bluetooth (split chevron hitbox -> submenu)
        let r1 = RectF::new(inner.x + tw + gap, y, tw, th);
        let bt_sub = if state.bluetooth_enabled && !state.bluetooth_device.is_empty() {
            state.bluetooth_device.as_str()
        } else if state.bluetooth_enabled {
            on_lbl
        } else {
            off_lbl
        };
        paint_tile(canvas, r1, state.bluetooth_enabled, ui.is_hovered("qs:bt"), true, "Bluetooth", bt_sub, pal, |c, x, cy, col| {
            draw_bluetooth_icon(c, x, cy, 16.0, col);
        });
        hits.push_hover(RectF::new(r1.x, r1.y, r1.w - 30.0, r1.h), FlyoutAction::ToggleBluetooth, "qs:bt");
        hits.push_hover(RectF::new(r1.right() - 30.0, r1.y, 30.0, r1.h), FlyoutAction::OpenSubmenu("bluetooth".into()), "qs:bt_sub");

        // Tile 2: Airplane
        let r2 = RectF::new(inner.x, y + th + gap, tw, th);
        paint_tile(
            canvas,
            r2,
            state.airplane_mode,
            ui.is_hovered("qs:plane"),
            false,
            if is_id { "Mode Pesawat" } else { "Airplane" },
            if state.airplane_mode { on_lbl } else { off_lbl },
            pal,
            |c, x, cy, col| draw_plane_icon(c, x, cy, 15.0, col),
        );
        hits.push_hover(r2, FlyoutAction::ToggleAirplane, "qs:plane");

        // Tile 3: Battery Saver
        let r3 = RectF::new(inner.x + tw + gap, y + th + gap, tw, th);
        paint_tile(
            canvas,
            r3,
            state.battery_saver,
            ui.is_hovered("qs:saver"),
            false,
            if is_id { "Hemat Daya" } else { "Energy Saver" },
            if state.battery_saver { on_lbl } else { off_lbl },
            pal,
            |c, x, cy, col| draw_leaf_icon(c, x, cy, 15.0, col),
        );
        hits.push_hover(r3, FlyoutAction::ToggleBatterySaver, "qs:saver");

        // Tile 4: Night Light
        let r4 = RectF::new(inner.x, y + 2.0 * (th + gap), tw, th);
        paint_tile(
            canvas,
            r4,
            state.night_light,
            ui.is_hovered("qs:night"),
            false,
            if is_id { "Cahaya Malam" } else { "Night Light" },
            if state.night_light { on_lbl } else { off_lbl },
            pal,
            |c, x, cy, col| draw_moon_icon(c, x, cy, 15.0, col),
        );
        hits.push_hover(r4, FlyoutAction::ToggleNightLight, "qs:night");

        // Tile 5: Accessibility (opens accessibility subview)
        let r5 = RectF::new(inner.x + tw + gap, y + 2.0 * (th + gap), tw, th);
        paint_tile(
            canvas,
            r5,
            a11y_count > 0,
            ui.is_hovered("qs:a11y"),
            true,
            if is_id { "Aksesibilitas" } else { "Accessibility" },
            &a11y_sub,
            pal,
            |c, x, cy, col| draw_accessibility_icon(c, x, cy, 15.0, col),
        );
        hits.push_hover(r5, FlyoutAction::OpenSubmenu("accessibility".into()), "qs:a11y");
    } else {
        let on_lbl = if is_id { "Aktif" } else { "On" };
        let off_lbl = if is_id { "Mati" } else { "Off" };

        let r0 = RectF::new(inner.x, y, tw, th);
        paint_tile(canvas, r0, state.hotspot_enabled, ui.is_hovered("qs:hs"), false, "Hotspot", if state.hotspot_enabled { on_lbl } else { off_lbl }, pal, |c, x, cy, col| {
            draw_radio_icon(c, x, cy, 15.0, col);
        });
        hits.push_hover(r0, FlyoutAction::ToggleHotspot, "qs:hs");

        let r1 = RectF::new(inner.x + tw + gap, y, tw, th);
        paint_tile(canvas, r1, state.dnd_enabled, ui.is_hovered("qs:dnd"), false, if is_id { "Jangan Ganggu" } else { "Do Not Disturb" }, if state.dnd_enabled { on_lbl } else { off_lbl }, pal, |c, x, cy, col| {
            draw_moon_icon(c, x, cy, 15.0, col);
        });
        hits.push_hover(r1, FlyoutAction::ToggleDnd, "qs:dnd");

        let r2 = RectF::new(inner.x, y + th + gap, tw, th);
        paint_tile(canvas, r2, false, ui.is_hovered("qs:proj"), false, if is_id { "Proyeksi" } else { "Project" }, "Win+P", pal, |c, x, cy, col| {
            draw_monitor_icon(c, x, cy, 15.0, col);
        });
        hits.push_hover(r2, FlyoutAction::PowerAction("project".into()), "qs:proj");

        let r3 = RectF::new(inner.x + tw + gap, y + th + gap, tw, th);
        paint_tile(canvas, r3, false, ui.is_hovered("qs:snip"), false, if is_id { "Tangkapan" } else { "Screenshot" }, "Snip", pal, |c, x, cy, col| {
            draw_crop_icon(c, x, cy, 15.0, col);
        });
        hits.push_hover(r3, FlyoutAction::TriggerSnippingTool, "qs:snip");

        let r4 = RectF::new(inner.x, y + 2.0 * (th + gap), tw, th);
        paint_tile(canvas, r4, false, ui.is_hovered("qs:disp"), false, if is_id { "Layar" } else { "Display" }, if is_id { "Pengaturan" } else { "Settings" }, pal, |c, x, cy, col| {
            draw_sun_icon(c, x, cy, 15.0, col);
        });
        hits.push_hover(r4, FlyoutAction::SystemTarget("ms-settings:display".into()), "qs:disp");

        let r5 = RectF::new(inner.x + tw + gap, y + 2.0 * (th + gap), tw, th);
        paint_tile(canvas, r5, false, ui.is_hovered("qs:tm"), false, "Task Manager", if is_id { "Buka" } else { "Open" }, pal, |c, x, cy, col| {
            draw_settings_gear(c, x, cy, 15.0, col);
        });
        hits.push_hover(r5, FlyoutAction::TriggerTaskManager, "qs:tm");
    }

    y += 3.0 * (th + gap) + 6.0;

    // 3. Draggable Brightness & Volume Sliders + Mute toggle + Sound Mixer button
    let br_row = RectF::new(inner.x, y, inner.w, 34.0);
    draw_sun_icon(canvas, br_row.x + 14.0, br_row.center_y(), 15.0, pal.text_2);
    let br_track = RectF::new(br_row.x + 34.0, br_row.y, br_row.w - 74.0, br_row.h);
    paint_slider_bar(canvas, br_track, state.brightness_pct, pal.slider_fill, pal);
    hits.push_slider(br_track, FlyoutAction::BrightnessSet(state.brightness_pct), SliderTarget::Brightness);
    canvas.draw_text(
        RectF::new(br_row.right() - 36.0, br_row.y, 36.0, br_row.h),
        &format!("{}%", state.brightness_pct),
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 600,
            color: pal.text_muted,
            align: TextAlign::Right,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );

    y += 38.0;
    let vol_row = RectF::new(inner.x, y, inner.w, 34.0);
    let mute_r = RectF::new(vol_row.x, vol_row.y + 3.0, 28.0, 28.0);
    if ui.is_hovered("qs:mute") {
        canvas.fill_rounded_rect(mute_r, 8.0, pal.item_hover);
    }
    draw_volume_icon(
        canvas,
        mute_r.center_x(),
        mute_r.center_y(),
        15.0,
        state.volume_muted || state.volume_pct == 0,
        if state.volume_muted { pal.status_red } else { pal.text_2 },
    );
    hits.push_hover(mute_r, FlyoutAction::ToggleMasterMute, "qs:mute");

    let vol_track = RectF::new(vol_row.x + 34.0, vol_row.y, vol_row.w - 102.0, vol_row.h);
    paint_slider_bar(canvas, vol_track, if state.volume_muted { 0 } else { state.volume_pct }, pal.slider_fill, pal);
    hits.push_slider(vol_track, FlyoutAction::VolumeSet(state.volume_pct), SliderTarget::MasterVolume);

    let mixer_r = RectF::new(vol_row.right() - 28.0, vol_row.y + 3.0, 28.0, 28.0);
    paint_flyout_chip(canvas, mixer_r, 8.0, pal, ui.is_hovered("qs:mixer"));
    draw_chevron_right(canvas, mixer_r.center_x(), mixer_r.center_y(), 12.0, pal.text_2);
    hits.push_hover(mixer_r, FlyoutAction::SwitchTarget("volume".into()), "qs:mixer");

    canvas.draw_text(
        RectF::new(mixer_r.x - 36.0, vol_row.y, 32.0, vol_row.h),
        &format!("{}%", if state.volume_muted { 0 } else { state.volume_pct }),
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 600,
            color: pal.text_muted,
            align: TextAlign::Right,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );

    // 4. Footer: Battery with charging indicator + clickable Page Dots + Settings gear
    let footer_y = inner.bottom() - 34.0;
    canvas.fill_rect(RectF::new(inner.x, footer_y - 6.0, inner.w, 1.0), pal.separator);

    let bat_r = RectF::new(inner.x, footer_y, 92.0, 32.0);
    draw_battery_icon(canvas, bat_r.x + 14.0, bat_r.center_y(), state.battery_pct, state.battery_charging, pal.text_2);
    canvas.draw_text(
        RectF::new(bat_r.x + 28.0, bat_r.y, 58.0, bat_r.h),
        &format!("{}%", state.battery_pct),
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 600,
            color: pal.text_2,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push_hover(bat_r, FlyoutAction::SystemTarget("ms-settings:powersleep".into()), "qs:bat");

    // Page dots
    for p in 0..2u8 {
        let dot_r = RectF::new(inner.center_x() - 18.0 + p as f32 * 20.0, footer_y + 6.0, 16.0, 20.0);
        let active = state.tile_page == p;
        let col = if active { pal.accent } else { pal.switch_off };
        canvas.fill_circle(PointF::new(dot_r.center_x(), dot_r.center_y()), if active { 4.2 } else { 3.2 }, col);
        hits.push_hover(dot_r, FlyoutAction::SelectQuickTilePage(p), format!("qs:page:{p}"));
    }

    let gear_r = RectF::new(inner.right() - 32.0, footer_y + 1.0, 32.0, 30.0);
    paint_flyout_chip(canvas, gear_r, 8.0, pal, ui.is_hovered("qs:settings"));
    draw_settings_gear(canvas, gear_r.center_x(), gear_r.center_y(), 14.0, pal.text_2);
    hits.push_hover(gear_r, FlyoutAction::SystemTarget("ms-settings:".into()), "qs:settings");
}

fn paint_submenu_header(
    canvas: &mut GfxCanvas<'_>,
    inner: RectF,
    title: &str,
    toggle_val: Option<(bool, FlyoutAction)>,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) -> f32 {
    let back_r = RectF::new(inner.x, inner.y, 28.0, 28.0);
    paint_flyout_chip(canvas, back_r, 8.0, pal, ui.is_hovered("qs:back"));
    draw_chevron_left(canvas, back_r.center_x(), back_r.center_y(), 13.0, pal.text);
    hits.push_hover(back_r, FlyoutAction::CloseSubmenu, "qs:back");

    canvas.draw_text(
        RectF::new(back_r.right() + 10.0, inner.y, inner.w - 92.0, 28.0),
        title,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.5,
            weight: 600,
            color: pal.text,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );

    if let Some((on, act)) = toggle_val {
        let sw = RectF::new(inner.right() - 40.0, inner.y + 4.0, 40.0, 20.0);
        paint_toggle_switch(canvas, sw, on, pal);
        hits.push_hover(sw, act, "qs:sub_toggle");
    }

    let sep_y = inner.y + 36.0;
    canvas.fill_rect(RectF::new(inner.x, sep_y, inner.w, 1.0), pal.separator);
    sep_y + 10.0
}

fn paint_wifi_submenu(
    canvas: &mut GfxCanvas<'_>,
    inner: RectF,
    state: &QuickSettingsState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    let is_id = state.language == Language::Id;
    let y0 = paint_submenu_header(canvas, inner, "Wi-Fi", Some((state.wifi_enabled, FlyoutAction::ToggleWifi)), pal, ui, hits);

    // Rescan button
    let rescan_r = RectF::new(inner.right() - 84.0, y0, 84.0, 24.0);
    paint_flyout_chip(canvas, rescan_r, 7.0, pal, ui.is_hovered("qs:rescan"));
    draw_refresh_icon(canvas, rescan_r.x + 14.0, rescan_r.center_y(), 11.0, pal.text_2);
    canvas.draw_text(
        RectF::new(rescan_r.x + 24.0, rescan_r.y, rescan_r.w - 28.0, rescan_r.h),
        if is_id { "Pindai" } else { "Rescan" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.5,
            weight: 500,
            color: pal.text_2,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push_hover(rescan_r, FlyoutAction::RescanWifi, "qs:rescan");

    let footer_y = inner.bottom() - 32.0;
    let list_r = RectF::new(inner.x, y0 + 30.0, inner.w, (footer_y - y0 - 38.0).max(40.0));
    canvas.push_clip_rect(list_r);
    hits.push_clip(list_r);

    let mut y = list_r.y - ui.scroll_y;
    if !state.wifi_enabled {
        canvas.draw_text(
            list_r,
            if is_id { "Wi-Fi dimatikan." } else { "Wi-Fi is turned off." },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.0,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
    } else if state.wifi_networks.is_empty() {
        canvas.draw_text(
            list_r,
            if is_id { "Mencari jaringan Wi-Fi..." } else { "Scanning for Wi-Fi networks..." },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.0,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
    } else {
        for (i, net) in state.wifi_networks.iter().enumerate() {
            let rr = RectF::new(list_r.x, y, list_r.w, 40.0);
            let hk = format!("qs:net:{i}");
            if net.connected {
                canvas.fill_rounded_rect(rr, 10.0, pal.tile_active_bg);
            } else if ui.is_hovered(&hk) {
                canvas.fill_rounded_rect(rr, 10.0, pal.item_hover);
            }
            draw_wifi_icon(canvas, rr.x + 16.0, rr.center_y(), 14.0, if net.connected { pal.link } else { pal.text_2 });
            canvas.draw_text_ellipsis(
                RectF::new(rr.x + 34.0, rr.y + 4.0, rr.w - 80.0, 17.0),
                &net.ssid,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 12.0,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let sub = if net.connected {
                if is_id { "Terhubung" } else { "Connected" }.into()
            } else {
                format!("{}%", net.signal_pct)
            };
            canvas.draw_text(
                RectF::new(rr.x + 34.0, rr.y + 21.0, rr.w - 80.0, 14.0),
                &sub,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 400,
                    color: if net.connected { pal.status_green } else { pal.text_muted },
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            if net.secured {
                draw_lock_icon(canvas, rr.right() - 18.0, rr.center_y(), 11.0, pal.text_muted);
            }
            hits.push_hover(rr, FlyoutAction::ConnectWifi(net.ssid.clone()), hk);
            y += 44.0;

            if state.wifi_password_ssid.as_deref() == Some(net.ssid.as_str()) {
                let pw_card = RectF::new(list_r.x, y, list_r.w, 66.0);
                paint_flyout_card(canvas, pw_card, pal, Some(10.0));
                let inp_r = RectF::new(pw_card.x + 8.0, pw_card.y + 8.0, pw_card.w - 16.0, 24.0);
                let focused = ui.active_input_id.as_deref() == Some("qs:wifi_pw");
                canvas.fill_rounded_rect(inp_r, 6.0, pal.control_bg);
                canvas.stroke_rounded_rect(
                    inp_r.inset(0.5, 0.5),
                    5.5,
                    if focused { pal.accent } else { pal.control_border },
                    1.0,
                );
                let masked: String = if state.wifi_password_input.is_empty() {
                    if is_id { "Masukkan kata sandi Wi-Fi..." } else { "Enter Wi-Fi password..." }.into()
                } else {
                    "•".repeat(state.wifi_password_input.chars().count())
                };
                canvas.draw_text_ellipsis(
                    inp_r.inset(8.0, 0.0),
                    &masked,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 11.0,
                        weight: 400,
                        color: if state.wifi_password_input.is_empty() {
                            pal.text_muted
                        } else {
                            pal.text
                        },
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                hits.push(inp_r, FlyoutAction::FocusInput("qs:wifi_pw".into()));

                let btn_y = pw_card.y + 38.0;
                let conn_r = RectF::new(pw_card.x + 8.0, btn_y, 92.0, 22.0);
                canvas.fill_rounded_rect(conn_r, 6.0, pal.accent);
                canvas.draw_text(
                    conn_r,
                    if is_id { "Sambungkan" } else { "Connect" },
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.5,
                        weight: 600,
                        color: RgbaColor::WHITE,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                hits.push_hover(conn_r, FlyoutAction::SubmitInput("qs:wifi_connect".into()), "qs:pw:ok");

                let cancel_r = RectF::new(conn_r.right() + 6.0, btn_y, 66.0, 22.0);
                paint_flyout_chip(canvas, cancel_r, 6.0, pal, ui.is_hovered("qs:pw:cancel"));
                canvas.draw_text(
                    cancel_r,
                    if is_id { "Batal" } else { "Cancel" },
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.5,
                        weight: 500,
                        color: pal.text_2,
                        align: TextAlign::Center,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                hits.push_hover(cancel_r, FlyoutAction::SubmitInput("qs:wifi_cancel".into()), "qs:pw:cancel");
                y += 72.0;
            }
        }
    }
    hits.max_scroll_y = ((y + ui.scroll_y) - list_r.bottom()).max(0.0);
    hits.pop_clip();
    canvas.pop_clip();

    let more_r = RectF::new(inner.x, footer_y, inner.w, 30.0);
    paint_flyout_chip(canvas, more_r, 8.0, pal, ui.is_hovered("qs:wifi_more"));
    canvas.draw_text(
        more_r,
        if is_id { "Pengaturan Wi-Fi lainnya" } else { "More Wi-Fi settings" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 500,
            color: pal.link,
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push_hover(more_r, FlyoutAction::SystemTarget("ms-settings:network-wifi".into()), "qs:wifi_more");
}

fn paint_bluetooth_submenu(
    canvas: &mut GfxCanvas<'_>,
    inner: RectF,
    state: &QuickSettingsState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    let is_id = state.language == Language::Id;
    let y0 = paint_submenu_header(canvas, inner, "Bluetooth", Some((state.bluetooth_enabled, FlyoutAction::ToggleBluetooth)), pal, ui, hits);

    let footer_y = inner.bottom() - 32.0;
    let list_r = RectF::new(inner.x, y0, inner.w, (footer_y - y0 - 8.0).max(40.0));
    canvas.push_clip_rect(list_r);
    hits.push_clip(list_r);
    let mut y = list_r.y - ui.scroll_y;
    if !state.bluetooth_enabled {
        canvas.draw_text(
            list_r,
            if is_id { "Bluetooth dimatikan." } else { "Bluetooth is turned off." },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.0,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
    } else if state.bt_devices.is_empty() {
        canvas.draw_text(
            list_r,
            if is_id { "Tidak ada perangkat Bluetooth." } else { "No Bluetooth devices found." },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.0,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
    } else {
        for (i, d) in state.bt_devices.iter().enumerate() {
            let rr = RectF::new(list_r.x, y, list_r.w, 40.0);
            paint_flyout_card(canvas, rr, pal, Some(10.0));
            draw_bluetooth_icon(canvas, rr.x + 16.0, rr.center_y(), 14.0, if d.connected { pal.link } else { pal.text_muted });
            canvas.draw_text_ellipsis(
                RectF::new(rr.x + 34.0, rr.y + 4.0, rr.w - 86.0, 17.0),
                &d.name,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 12.0,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let st_txt = if d.connected {
                if is_id { "Terhubung" } else { "Connected" }
            } else if is_id {
                "Dipasangkan"
            } else {
                "Paired"
            };
            canvas.draw_text(
                RectF::new(rr.x + 34.0, rr.y + 21.0, rr.w - 86.0, 14.0),
                st_txt,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.0,
                    weight: 400,
                    color: if d.connected { pal.status_green } else { pal.text_muted },
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            if let Some(b) = d.battery_pct {
                canvas.draw_text(
                    RectF::new(rr.right() - 48.0, rr.y, 40.0, rr.h),
                    &format!("{b}%"),
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 11.0,
                        weight: 600,
                        color: pal.status_green,
                        align: TextAlign::Right,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
            }
            let _ = i;
            y += 46.0;
        }
    }
    hits.max_scroll_y = ((y + ui.scroll_y) - list_r.bottom()).max(0.0);
    hits.pop_clip();
    canvas.pop_clip();

    let more_r = RectF::new(inner.x, footer_y, inner.w, 30.0);
    paint_flyout_chip(canvas, more_r, 8.0, pal, ui.is_hovered("qs:bt_more"));
    canvas.draw_text(
        more_r,
        if is_id { "Pengaturan Bluetooth lainnya" } else { "More Bluetooth settings" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 500,
            color: pal.link,
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push_hover(more_r, FlyoutAction::SystemTarget("ms-settings:bluetooth".into()), "qs:bt_more");
}

fn paint_accessibility_submenu(
    canvas: &mut GfxCanvas<'_>,
    inner: RectF,
    state: &QuickSettingsState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    let is_id = state.language == Language::Id;
    let y0 = paint_submenu_header(
        canvas,
        inner,
        if is_id { "Aksesibilitas" } else { "Accessibility" },
        None,
        pal,
        ui,
        hits,
    );

    let items = [
        ("magnifier", if is_id { "Kaca Pembesar" } else { "Magnifier" }, state.accessibility.magnifier),
        ("colorfilter", if is_id { "Filter Warna" } else { "Color Filters" }, state.accessibility.color_filters),
        ("narrator", if is_id { "Narator" } else { "Narrator" }, state.accessibility.narrator),
        ("audio", if is_id { "Audio Mono" } else { "Mono Audio" }, state.accessibility.mono_audio),
        ("captions", if is_id { "Teks Langsung" } else { "Live Captions" }, state.accessibility.live_captions),
    ];

    let mut y = y0;
    for (id, label, on) in items {
        let rr = RectF::new(inner.x, y, inner.w, 42.0);
        let hk = format!("qs:a11y:{id}");
        paint_flyout_card(canvas, rr, pal, Some(11.0));
        if ui.is_hovered(&hk) {
            canvas.fill_rounded_rect(rr, 11.0, pal.item_hover);
        }
        canvas.draw_text(
            RectF::new(rr.x + 12.0, rr.y, rr.w - 66.0, rr.h),
            label,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.0,
                weight: 500,
                color: pal.text,
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        let sw = RectF::new(rr.right() - 50.0, rr.center_y() - 10.0, 38.0, 20.0);
        paint_toggle_switch(canvas, sw, on, pal);
        hits.push_hover(rr, FlyoutAction::ToggleAccessibility(id.into()), hk);
        y += 48.0;
    }

    let more_r = RectF::new(inner.x, inner.bottom() - 32.0, inner.w, 30.0);
    paint_flyout_chip(canvas, more_r, 8.0, pal, ui.is_hovered("qs:a11y_more"));
    canvas.draw_text(
        more_r,
        if is_id { "Pengaturan Aksesibilitas lainnya" } else { "More Accessibility settings" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 500,
            color: pal.link,
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    hits.push_hover(more_r, FlyoutAction::SystemTarget("ms-settings:easeofaccess-display".into()), "qs:a11y_more");
}
