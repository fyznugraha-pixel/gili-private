use crate::icons::{
    draw_camera_icon, draw_check_icon, draw_chevron_left, draw_chevron_right,
    draw_external_link_icon, draw_grid_icon, draw_mic_icon, draw_moon_icon, draw_radio_icon,
    draw_shield_icon, draw_volume_icon,
};
use crate::model::{FlyoutAction, FlyoutHitMap, FlyoutUiRuntime, SliderTarget};
use crate::popovers::helpers::{paint_button, paint_empty_text};
use crate::popovers::{ModulePopoverData, ModulePopoverState};
use crate::theme::{paint_flyout_card, paint_flyout_chip, paint_slider_bar, FlyoutPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

pub fn paint(
    canvas: &mut GfxCanvas<'_>,
    body: RectF,
    state: &ModulePopoverState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) -> f32 {
    let is_id = state.language == Language::Id;
    let id = state.module_id;
    let mut y = body.y - ui.scroll_y;

    match &state.data {
        ModulePopoverData::VirtualDesktop { current, names } => {
            for (i, name) in names.iter().enumerate() {
                let idx = i + 1;
                let active = idx == *current;
                let rr = RectF::new(body.x, y, body.w, 30.0);
                let hk = format!("vd:{idx}");
                if active {
                    canvas.fill_rounded_rect(rr, 8.0, pal.tile_active_bg);
                    canvas.stroke_rounded_rect(rr.inset(0.5, 0.5), 7.5, pal.tile_active_border, 1.0);
                } else {
                    paint_flyout_card(canvas, rr, pal, Some(8.0));
                    if ui.is_hovered(&hk) {
                        canvas.fill_rounded_rect(rr, 8.0, pal.item_hover);
                    }
                }
                canvas.draw_text_ellipsis(
                    RectF::new(rr.x + 10.0, rr.y, rr.w - 64.0, rr.h),
                    name,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 11.0,
                        weight: if active { 600 } else { 500 },
                        color: pal.text,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                if active {
                    canvas.draw_text(
                        RectF::new(rr.right() - 52.0, rr.y, 44.0, rr.h),
                        if is_id { "Aktif" } else { "Active" },
                        TextStyle {
                            family: FontFamilyKind::Sans,
                            size: 10.0,
                            weight: 600,
                            color: pal.link,
                            align: TextAlign::Right,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                }
                hits.push_hover(
                    rr,
                    FlyoutAction::PopoverAction { module_id: id, action: format!("goto:{idx}") },
                    hk,
                );
                y += 34.0;
            }
            y += 4.0;
            let hw = (body.w - 6.0) * 0.5;
            let left_r = RectF::new(body.x, y, hw, 32.0);
            paint_flyout_chip(canvas, left_r, 8.0, pal, ui.is_hovered("vd:prev"));
            draw_chevron_left(canvas, left_r.x + 16.0, left_r.center_y(), 11.0, pal.text_2);
            canvas.draw_text(
                left_r,
                if is_id { "Kiri" } else { "Left" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(left_r, FlyoutAction::PopoverAction { module_id: id, action: "prev".into() }, "vd:prev");

            let right_r = RectF::new(left_r.right() + 6.0, y, hw, 32.0);
            paint_flyout_chip(canvas, right_r, 8.0, pal, ui.is_hovered("vd:next"));
            draw_chevron_right(canvas, right_r.right() - 16.0, right_r.center_y(), 11.0, pal.text_2);
            canvas.draw_text(
                right_r,
                if is_id { "Kanan" } else { "Right" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            hits.push_hover(right_r, FlyoutAction::PopoverAction { module_id: id, action: "next".into() }, "vd:next");
            y += 38.0;

            let tv_r = RectF::new(body.x, y, body.w, 32.0);
            paint_button(
                canvas,
                tv_r,
                if is_id { "Buka Task View (Win+Tab)" } else { "Open Task View (Win+Tab)" },
                pal.tile_active_bg,
                pal.link,
                Some(pal.tile_active_border),
                8.0,
                11.0,
            );
            draw_grid_icon(canvas, tv_r.x + 14.0, tv_r.center_y(), 11.0, pal.link);
            hits.push_hover(tv_r, FlyoutAction::PopoverAction { module_id: id, action: "task_view".into() }, "vd:tv");
            y + 38.0
        }
        ModulePopoverData::HotspotVpn {
            hotspot_on,
            vpn_connected,
            vpn_name,
            error,
        } => {
            let hs_r = RectF::new(body.x, y, body.w, 34.0);
            if *hotspot_on {
                canvas.fill_rounded_rect(hs_r, 8.0, RgbaColor::new(14, 165, 233, 0.22));
                canvas.stroke_rounded_rect(hs_r.inset(0.5, 0.5), 7.5, RgbaColor::new(56, 189, 248, 0.45), 1.0);
            } else {
                paint_flyout_card(canvas, hs_r, pal, Some(8.0));
            }
            draw_radio_icon(canvas, hs_r.x + 16.0, hs_r.center_y(), 13.0, if *hotspot_on { RgbaColor::rgb(56, 189, 248) } else { pal.text_2 });
            canvas.draw_text(
                RectF::new(hs_r.x + 32.0, hs_r.y, hs_r.w - 82.0, hs_r.h),
                "Mobile Hotspot",
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.5,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(hs_r.right() - 48.0, hs_r.y, 38.0, hs_r.h),
                if *hotspot_on {
                    if is_id { "Aktif" } else { "On" }
                } else if is_id {
                    "Mati"
                } else {
                    "Off"
                },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 600,
                    color: if *hotspot_on { pal.link } else { pal.text_muted },
                    align: TextAlign::Right,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            if ui.is_hovered("hs:tog") {
                canvas.fill_rounded_rect(hs_r, 8.0, pal.item_hover);
            }
            hits.push_hover(hs_r, FlyoutAction::ToggleHotspot, "hs:tog");
            y += 42.0;

            let vpn_r = RectF::new(body.x, y, body.w, 34.0);
            paint_flyout_card(canvas, vpn_r, pal, Some(8.0));
            if ui.is_hovered("hs:vpn") {
                canvas.fill_rounded_rect(vpn_r, 8.0, pal.item_hover);
            }
            draw_shield_icon(canvas, vpn_r.x + 16.0, vpn_r.center_y(), 13.0, if *vpn_connected { pal.status_green } else { pal.text_muted });
            let vpn_lbl = if *vpn_connected {
                vpn_name.as_deref().unwrap_or(if is_id { "VPN Aktif" } else { "VPN Active" })
            } else if is_id {
                "Pengaturan VPN"
            } else {
                "VPN Settings"
            };
            canvas.draw_text_ellipsis(
                RectF::new(vpn_r.x + 32.0, vpn_r.y, vpn_r.w - 60.0, vpn_r.h),
                vpn_lbl,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.5,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            draw_external_link_icon(canvas, vpn_r.right() - 16.0, vpn_r.center_y(), 11.0, pal.text_muted);
            hits.push_hover(vpn_r, FlyoutAction::SystemTarget("ms-settings:network-vpn".into()), "hs:vpn");
            y += 40.0;

            if let Some(err) = error {
                canvas.draw_text_ellipsis(
                    RectF::new(body.x, y, body.w, 18.0),
                    err,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 500,
                        color: pal.status_red,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 22.0;
            }
            y
        }
        ModulePopoverData::PrivacyCamMic { cam_in_use, mic_in_use } => {
            let rows = [
                (true, if is_id { "Kamera" } else { "Camera" }, *cam_in_use),
                (false, if is_id { "Mikrofon" } else { "Microphone" }, *mic_in_use),
            ];
            for (is_cam, lbl, active) in rows {
                let rr = RectF::new(body.x, y, body.w, 34.0);
                paint_flyout_card(canvas, rr, pal, Some(8.0));
                let ic_col = if active { pal.status_green } else { pal.text_muted };
                if is_cam {
                    draw_camera_icon(canvas, rr.x + 16.0, rr.center_y(), 13.0, ic_col);
                } else {
                    draw_mic_icon(canvas, rr.x + 16.0, rr.center_y(), 13.0, ic_col);
                }
                canvas.draw_text(
                    RectF::new(rr.x + 32.0, rr.y, rr.w - 110.0, rr.h),
                    lbl,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 11.5,
                        weight: 600,
                        color: pal.text,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                canvas.draw_text(
                    RectF::new(rr.right() - 78.0, rr.y, 68.0, rr.h),
                    if active {
                        if is_id { "Digunakan" } else { "In Use" }
                    } else if is_id {
                        "Tidak aktif"
                    } else {
                        "Inactive"
                    },
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.5,
                        weight: 600,
                        color: if active { pal.status_green } else { pal.text_muted },
                        align: TextAlign::Right,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 40.0;
            }
            let btn = RectF::new(body.x, y + 4.0, body.w, 28.0);
            paint_button(
                canvas,
                btn,
                if is_id { "Pengaturan Izin Privasi" } else { "Privacy Permission Settings" },
                pal.chip_bg,
                pal.text,
                None,
                7.0,
                10.5,
            );
            hits.push_hover(btn, FlyoutAction::SystemTarget("ms-settings:privacy-webcam".into()), "priv:set");
            y + 38.0
        }
        ModulePopoverData::FocusMode { dnd_enabled } => {
            canvas.draw_text(
                RectF::new(body.x, y, body.w, 34.0),
                if is_id {
                    "Saat aktif, banner notifikasi Windows dibisukan agar kamu tetap fokus."
                } else {
                    "When enabled, Windows notification banners are muted so you can stay focused."
                },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 400,
                    color: pal.text_2,
                    align: TextAlign::Left,
                    valign: VAlign::Top,
                    ..Default::default()
                },
            );
            y += 42.0;
            let btn = RectF::new(body.x, y, body.w, 34.0);
            let bg = if *dnd_enabled { RgbaColor::rgb(124, 58, 237) } else { pal.chip_bg };
            let fg = if *dnd_enabled { RgbaColor::WHITE } else { pal.text };
            paint_button(
                canvas,
                btn,
                if *dnd_enabled {
                    if is_id { "Matikan Mode Fokus" } else { "Turn Off Focus Mode" }
                } else if is_id {
                    "Aktifkan Mode Fokus"
                } else {
                    "Turn On Focus Mode"
                },
                bg,
                fg,
                None,
                8.0,
                11.5,
            );
            draw_moon_icon(canvas, btn.x + 16.0, btn.center_y(), 13.0, fg);
            hits.push_hover(btn, FlyoutAction::ToggleDnd, "foc:tog");
            y + 40.0
        }
        ModulePopoverData::AudioOutput {
            volume_pct,
            endpoints,
            error,
        } => {
            canvas.draw_text(
                RectF::new(body.x, y, body.w * 0.65, 18.0),
                if is_id { "Volume Output" } else { "Output Volume" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(body.x + body.w * 0.65, y, body.w * 0.35, 18.0),
                &format!("{volume_pct}%"),
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 11.0,
                    weight: 600,
                    color: pal.link,
                    align: TextAlign::Right,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let tr = RectF::new(body.x, y + 20.0, body.w, 22.0);
            paint_slider_bar(canvas, tr, *volume_pct, pal.slider_fill, pal);
            hits.push_slider(tr, FlyoutAction::VolumeSet(*volume_pct), SliderTarget::MasterVolume);
            y += 48.0;

            if endpoints.is_empty() {
                paint_empty_text(
                    canvas,
                    RectF::new(body.x, y, body.w, 36.0),
                    if is_id { "Mencari perangkat audio..." } else { "Looking for audio devices..." },
                    pal,
                );
                y += 42.0;
            } else {
                for (i, ep) in endpoints.iter().enumerate() {
                    let rr = RectF::new(body.x, y, body.w, 34.0);
                    let hk = format!("ao:{i}");
                    if ep.is_default {
                        canvas.fill_rounded_rect(rr, 8.0, pal.tile_active_bg);
                        canvas.stroke_rounded_rect(rr.inset(0.5, 0.5), 7.5, pal.tile_active_border, 1.0);
                    } else {
                        paint_flyout_card(canvas, rr, pal, Some(8.0));
                        if ui.is_hovered(&hk) {
                            canvas.fill_rounded_rect(rr, 8.0, pal.item_hover);
                        }
                    }
                    canvas.draw_text_ellipsis(
                        RectF::new(rr.x + 10.0, rr.y, rr.w - 34.0, rr.h),
                        &ep.name,
                        TextStyle {
                            family: FontFamilyKind::Sans,
                            size: 11.0,
                            weight: 500,
                            color: pal.text,
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    if ep.is_default {
                        draw_check_icon(canvas, rr.right() - 16.0, rr.center_y(), 11.0, pal.link);
                    }
                    hits.push_hover(rr, FlyoutAction::SelectAudioEndpoint(ep.id.clone()), hk);
                    y += 38.0;
                }
            }
            if let Some(err) = error {
                canvas.draw_text_ellipsis(
                    RectF::new(body.x, y, body.w, 18.0),
                    err,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 500,
                        color: pal.status_red,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 22.0;
            }
            y
        }
        ModulePopoverData::AppMixer { master_pct, sessions } => {
            canvas.draw_text(
                RectF::new(body.x, y, body.w * 0.65, 18.0),
                if is_id { "Volume Utama" } else { "Master Volume" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(body.x + body.w * 0.65, y, body.w * 0.35, 18.0),
                &format!("{master_pct}%"),
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 11.0,
                    weight: 600,
                    color: pal.link,
                    align: TextAlign::Right,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let mtr = RectF::new(body.x, y + 20.0, body.w, 22.0);
            paint_slider_bar(canvas, mtr, *master_pct, pal.slider_fill, pal);
            hits.push_slider(mtr, FlyoutAction::VolumeSet(*master_pct), SliderTarget::MasterVolume);
            y += 48.0;
            canvas.fill_rect(RectF::new(body.x, y - 4.0, body.w, 1.0), pal.separator);

            if sessions.is_empty() {
                paint_empty_text(
                    canvas,
                    RectF::new(body.x, y + 6.0, body.w, 40.0),
                    if is_id { "Tidak ada aplikasi memutar audio." } else { "No separate apps playing audio." },
                    pal,
                );
                y += 50.0;
            } else {
                for s in sessions {
                    let sr = RectF::new(body.x, y + 4.0, body.w, 46.0);
                    paint_flyout_card(canvas, sr, pal, Some(9.0));
                    let mute_r = RectF::new(sr.x + 6.0, sr.y + 4.0, 20.0, 20.0);
                    draw_volume_icon(
                        canvas,
                        mute_r.center_x(),
                        mute_r.center_y(),
                        11.0,
                        s.muted,
                        if s.muted { pal.status_red } else { pal.status_green },
                    );
                    hits.push_hover(mute_r, FlyoutAction::ToggleAppMute(s.pid), format!("am:m:{}", s.pid));
                    canvas.draw_text_ellipsis(
                        RectF::new(mute_r.right() + 6.0, sr.y + 4.0, sr.w - 80.0, 18.0),
                        s.name.strip_suffix(".exe").unwrap_or(&s.name),
                        TextStyle {
                            family: FontFamilyKind::Sans,
                            size: 11.0,
                            weight: 600,
                            color: if s.muted { pal.text_muted } else { pal.text },
                            align: TextAlign::Left,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    let pct_s = if s.muted {
                        if is_id { "Bisu".into() } else { "Muted".into() }
                    } else {
                        format!("{}%", s.volume_pct)
                    };
                    canvas.draw_text(
                        RectF::new(sr.right() - 48.0, sr.y + 4.0, 40.0, 18.0),
                        &pct_s,
                        TextStyle {
                            family: FontFamilyKind::Mono,
                            size: 10.0,
                            weight: 600,
                            color: if s.muted { pal.status_red } else { pal.text_muted },
                            align: TextAlign::Right,
                            valign: VAlign::Center,
                            no_wrap: true,
                            ..Default::default()
                        },
                    );
                    let atr = RectF::new(sr.x + 10.0, sr.y + 24.0, sr.w - 20.0, 18.0);
                    paint_slider_bar(canvas, atr, if s.muted { 0 } else { s.volume_pct }, pal.status_green, pal);
                    hits.push_slider(atr, FlyoutAction::AppVolumeSet(s.pid, s.volume_pct), SliderTarget::AppVolume(s.pid));
                    y += 52.0;
                }
            }
            y + 4.0
        }
        _ => y,
    }
}
