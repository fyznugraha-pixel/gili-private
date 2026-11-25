use crate::icons::{
    draw_check_icon, draw_chevron_left, draw_chevron_right, draw_music_icon, draw_settings_gear,
    draw_volume_icon,
};
use crate::model::{FlyoutAction, FlyoutBitmap, FlyoutHitMap, FlyoutUiRuntime, SliderTarget};
use crate::theme::{
    paint_flyout_card, paint_flyout_chip, paint_flyout_shell, paint_slider_bar, FlyoutPalette,
};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct AudioEndpointEntry {
    pub id: String,
    pub name: String,
    pub desc: String,
    pub is_default: bool,
    pub device_type: String,
}

#[derive(Debug, Clone)]
pub struct AudioSessionEntry {
    pub pid: u32,
    pub name: String,
    pub volume_pct: u8,
    pub muted: bool,
    pub icon_bitmap: Option<FlyoutBitmap>,
}

#[derive(Debug, Clone)]
pub struct SoundMixerState {
    pub language: Language,
    pub endpoints: Vec<AudioEndpointEntry>,
    pub spatial_enabled: bool,
    pub spatial_name: String,
    pub master_volume_pct: u8,
    pub master_muted: bool,
    pub sessions: Vec<AudioSessionEntry>,
}

impl Default for SoundMixerState {
    fn default() -> Self {
        Self {
            language: Language::En,
            endpoints: Vec::new(),
            spatial_enabled: false,
            spatial_name: "Windows Sonic for Headphones".into(),
            master_volume_pct: 60,
            master_muted: false,
            sessions: Vec::new(),
        }
    }
}

fn clean_process_name(raw: &str) -> &str {
    raw.strip_suffix(".exe")
        .or_else(|| raw.strip_suffix(".EXE"))
        .unwrap_or(raw)
}

pub fn paint_sound_mixer(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &SoundMixerState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let is_id = state.language == Language::Id;
    let inner = bounds.inset(14.0, 14.0);

    // Header
    let back_r = RectF::new(inner.x, inner.y, 28.0, 28.0);
    paint_flyout_chip(canvas, back_r, 8.0, pal, ui.is_hovered("snd:back"));
    draw_chevron_left(canvas, back_r.center_x(), back_r.center_y(), 13.0, pal.text);
    hits.push_hover(back_r, FlyoutAction::SwitchTarget("quickSettings".into()), "snd:back");

    canvas.draw_text(
        RectF::new(back_r.right() + 10.0, inner.y, inner.w - 80.0, 28.0),
        if is_id { "Output & Mixer Suara" } else { "Sound Output & Mixer" },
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

    let gear_r = RectF::new(inner.right() - 28.0, inner.y, 28.0, 28.0);
    paint_flyout_chip(canvas, gear_r, 8.0, pal, ui.is_hovered("snd:gear"));
    draw_settings_gear(canvas, gear_r.center_x(), gear_r.center_y(), 13.0, pal.text_2);
    hits.push_hover(gear_r, FlyoutAction::OpenSoundSettings("apps-volume".into()), "snd:gear");

    let footer_h = 34.0;
    let footer_y = inner.bottom() - footer_h;
    let body = RectF::new(inner.x, inner.y + 38.0, inner.w, (footer_y - inner.y - 44.0).max(40.0));
    canvas.push_clip_rect(body);
    hits.push_clip(body);

    let mut y = body.y - ui.scroll_y;

    // 1. Output devices card
    canvas.draw_text(
        RectF::new(body.x, y, body.w, 18.0),
        if is_id { "Perangkat output" } else { "Output devices" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 600,
            color: pal.text_muted,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    y += 22.0;

    if state.endpoints.is_empty() {
        let empty = RectF::new(body.x, y, body.w, 42.0);
        paint_flyout_card(canvas, empty, pal, Some(12.0));
        canvas.draw_text(
            empty,
            if is_id { "Mencari perangkat audio..." } else { "Looking for audio devices..." },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.5,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        y += 50.0;
    } else {
        for (i, ep) in state.endpoints.iter().enumerate() {
            let rr = RectF::new(body.x, y, body.w, 40.0);
            let hk = format!("snd:ep:{i}");
            if ep.is_default {
                canvas.fill_rounded_rect(rr, 10.0, pal.tile_active_bg);
                canvas.stroke_rounded_rect(rr.inset(0.5, 0.5), 9.5, pal.tile_active_border, 1.0);
            } else {
                paint_flyout_card(canvas, rr, pal, Some(10.0));
                if ui.is_hovered(&hk) {
                    canvas.fill_rounded_rect(rr, 10.0, pal.item_hover);
                }
            }
            canvas.draw_text_ellipsis(
                RectF::new(rr.x + 12.0, rr.y + 4.0, rr.w - 42.0, 17.0),
                &ep.name,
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
            canvas.draw_text_ellipsis(
                RectF::new(rr.x + 12.0, rr.y + 21.0, rr.w - 42.0, 14.0),
                &ep.desc,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 9.5,
                    weight: 400,
                    color: pal.text_muted,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            if ep.is_default {
                draw_check_icon(canvas, rr.right() - 18.0, rr.center_y(), 13.0, pal.link);
            }
            hits.push_hover(rr, FlyoutAction::SelectAudioEndpoint(ep.id.clone()), hk);
            y += 44.0;
        }
    }

    // 2. Spatial Audio row (routes to "sound")
    let sp_r = RectF::new(body.x, y + 4.0, body.w, 36.0);
    paint_flyout_card(canvas, sp_r, pal, Some(10.0));
    if ui.is_hovered("snd:spatial") {
        canvas.fill_rounded_rect(sp_r, 10.0, pal.item_hover);
    }
    canvas.draw_text(
        RectF::new(sp_r.x + 12.0, sp_r.y, 120.0, sp_r.h),
        if is_id { "Audio Spasial" } else { "Spatial Audio" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 500,
            color: pal.text,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    let sp_val = if state.spatial_enabled {
        state.spatial_name.as_str()
    } else if is_id {
        "Mati"
    } else {
        "Off"
    };
    canvas.draw_text_ellipsis(
        RectF::new(sp_r.x + 132.0, sp_r.y, sp_r.w - 160.0, sp_r.h),
        sp_val,
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.5,
            weight: 500,
            color: pal.text_muted,
            align: TextAlign::Right,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    draw_chevron_right(canvas, sp_r.right() - 14.0, sp_r.center_y(), 11.0, pal.text_muted);
    hits.push_hover(sp_r, FlyoutAction::OpenSoundSettings("sound".into()), "snd:spatial");
    y += 48.0;

    // 3. Master Volume card with Mute toggle & draggable slider
    let mv_card = RectF::new(body.x, y, body.w, 46.0);
    paint_flyout_card(canvas, mv_card, pal, Some(12.0));
    let mute_r = RectF::new(mv_card.x + 8.0, mv_card.center_y() - 14.0, 28.0, 28.0);
    if ui.is_hovered("snd:master_mute") {
        canvas.fill_rounded_rect(mute_r, 8.0, pal.item_hover);
    }
    draw_volume_icon(
        canvas,
        mute_r.center_x(),
        mute_r.center_y(),
        15.0,
        state.master_muted || state.master_volume_pct == 0,
        if state.master_muted { pal.status_red } else { pal.link },
    );
    hits.push_hover(mute_r, FlyoutAction::ToggleMasterMute, "snd:master_mute");

    let mv_track = RectF::new(mute_r.right() + 8.0, mv_card.y + 6.0, mv_card.w - 90.0, 34.0);
    paint_slider_bar(canvas, mv_track, if state.master_muted { 0 } else { state.master_volume_pct }, pal.slider_fill, pal);
    hits.push_slider(mv_track, FlyoutAction::VolumeSet(state.master_volume_pct), SliderTarget::MasterVolume);

    canvas.draw_text(
        RectF::new(mv_card.right() - 42.0, mv_card.y, 34.0, mv_card.h),
        &format!("{}%", if state.master_muted { 0 } else { state.master_volume_pct }),
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 600,
            color: pal.text,
            align: TextAlign::Right,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    y += 56.0;

    // 4. Per-app volume mixer sessions
    canvas.draw_text(
        RectF::new(body.x, y, body.w, 18.0),
        if is_id { "Volume per aplikasi" } else { "App volume mixer" },
        TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 600,
            color: pal.text_muted,
            align: TextAlign::Left,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        },
    );
    y += 22.0;

    if state.sessions.is_empty() {
        canvas.draw_text(
            RectF::new(body.x, y, body.w, 34.0),
            if is_id { "Tidak ada aplikasi yang memutar audio." } else { "No apps currently playing audio." },
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.0,
                weight: 400,
                color: pal.text_muted,
                align: TextAlign::Center,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );
        y += 38.0;
    } else {
        for s in &state.sessions {
            let sr = RectF::new(body.x, y, body.w, 54.0);
            paint_flyout_card(canvas, sr, pal, Some(11.0));

            let app_mute = RectF::new(sr.x + 8.0, sr.y + 8.0, 24.0, 24.0);
            let hk = format!("snd:mute:{}", s.pid);
            if ui.is_hovered(&hk) {
                canvas.fill_rounded_rect(app_mute, 6.0, pal.item_hover);
            }
            if let Some(ref bmp) = s.icon_bitmap {
                canvas.draw_bitmap_bgra(app_mute.inset(2.0, 2.0), bmp.width, bmp.height, &bmp.bgra_premul, if s.muted { 0.45 } else { 1.0 });
            } else if s.muted {
                draw_volume_icon(canvas, app_mute.center_x(), app_mute.center_y(), 13.0, true, pal.status_red);
            } else {
                draw_music_icon(canvas, app_mute.center_x(), app_mute.center_y(), 13.0, pal.status_green);
            }
            hits.push_hover(app_mute, FlyoutAction::ToggleAppMute(s.pid), hk);

            canvas.draw_text_ellipsis(
                RectF::new(app_mute.right() + 6.0, sr.y + 6.0, sr.w - 94.0, 18.0),
                clean_process_name(&s.name),
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.5,
                    weight: 600,
                    color: if s.muted { pal.text_muted } else { pal.text },
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            let pct_lbl = if s.muted {
                if is_id { "Bisu".into() } else { "Muted".into() }
            } else {
                format!("{}%", s.volume_pct)
            };
            canvas.draw_text(
                RectF::new(sr.right() - 52.0, sr.y + 6.0, 42.0, 18.0),
                &pct_lbl,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 600,
                    color: if s.muted { pal.status_red } else { pal.text_muted },
                    align: TextAlign::Right,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );

            let track = RectF::new(sr.x + 12.0, sr.y + 28.0, sr.w - 24.0, 22.0);
            paint_slider_bar(canvas, track, if s.muted { 0 } else { s.volume_pct }, pal.status_green, pal);
            hits.push_slider(track, FlyoutAction::AppVolumeSet(s.pid, s.volume_pct), SliderTarget::AppVolume(s.pid));
            y += 60.0;
        }
    }

    hits.max_scroll_y = ((y + ui.scroll_y) - body.bottom()).max(0.0);
    hits.pop_clip();
    canvas.pop_clip();

    if let Some(ref banner) = ui.status_banner {
        if !banner.trim().is_empty() {
            let br = RectF::new(inner.x, footer_y - 28.0, inner.w, 24.0);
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

    // Footer link -> apps-volume
    let more_r = RectF::new(inner.x, footer_y + 2.0, inner.w, 30.0);
    paint_flyout_chip(canvas, more_r, 8.0, pal, ui.is_hovered("snd:more"));
    canvas.draw_text(
        more_r,
        if is_id { "Pengaturan mixer volume lainnya" } else { "More volume mixer settings" },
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
    hits.push_hover(more_r, FlyoutAction::OpenSoundSettings("apps-volume".into()), "snd:more");
}
