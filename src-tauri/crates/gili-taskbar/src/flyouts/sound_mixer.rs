use crate::flyouts::icons::{
    draw_bluetooth_icon, draw_chevron_left, draw_chevron_right, draw_headphones_outline,
    draw_radio_dot, draw_settings_gear, draw_tv_icon,
};
use crate::flyouts::theme::{paint_flyout_card, paint_flyout_chip, paint_flyout_shell, FlyoutPalette};
use crate::flyouts::{FlyoutAction, FlyoutHitMap};
use crate::icons::draw_volume_icon;
use crate::modules::primitives::draw_music_icon;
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

impl SoundMixerState {
    pub fn parity_fixture() -> Self {
        Self {
            language: Language::En,
            endpoints: vec![
                AudioEndpointEntry {
                    id: "ep-1".into(),
                    name: "Speakers (Realtek High Definition Audio)".into(),
                    desc: "Realtek Audio".into(),
                    is_default: true,
                    device_type: "speaker".into(),
                },
                AudioEndpointEntry {
                    id: "ep-2".into(),
                    name: "WH-1000XM5 Stereo".into(),
                    desc: "Bluetooth Headphones".into(),
                    is_default: false,
                    device_type: "headphones".into(),
                },
            ],
            spatial_enabled: false,
            spatial_name: "Windows Sonic for Headphones".into(),
            master_volume_pct: 72,
            master_muted: false,
            sessions: vec![
                AudioSessionEntry { pid: 101, name: "Music App".into(), volume_pct: 80, muted: false },
                AudioSessionEntry { pid: 102, name: "Audio Stream".into(), volume_pct: 60, muted: false },
            ],
        }
    }
}

pub fn paint_sound_mixer(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &SoundMixerState,
    pal: &FlyoutPalette,
    hits: &mut FlyoutHitMap,
) {
    paint_flyout_shell(canvas, bounds, pal);
    let is_id = state.language == Language::Id;
    let inner = bounds.inset(15.0, 15.0);
    let content_w = inner.w - 2.0; // pr-0.5 on scroll container

    // 1. Header (h-10 gap-3)
    let back_r = RectF::new(inner.x, inner.y + 4.0, 32.0, 32.0);
    paint_flyout_chip(canvas, back_r, 16.0, false, pal);
    draw_chevron_left(canvas, back_r.center_x(), back_r.center_y(), 16.0, pal.text_2, 2.2);
    hits.push(back_r, FlyoutAction::SwitchTarget("quickSettings".into()));

    let kbd_st = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: 600,
        color: pal.text_muted,
        align: TextAlign::Center,
        valign: VAlign::Center,
        no_wrap: true,
        ..Default::default()
    };
    let kbd_w = canvas.measure_text("Win + Ctrl + V", kbd_st, 110.0).width.ceil() + 18.0;
    let kbd_r = RectF::new(inner.right() - kbd_w, inner.y + 10.0, kbd_w, 20.0);
    canvas.stroke_rounded_rect(kbd_r.inset(0.5, 0.5), 6.5, pal.separator, 1.0);
    canvas.draw_text(kbd_r, "Win + Ctrl + V", kbd_st);

    canvas.draw_text_ellipsis(
        RectF::new(back_r.right() + 12.0, inner.y, kbd_r.x - back_r.right() - 20.0, 40.0),
        if is_id { "Output suara" } else { "Sound output" },
        TextStyle { family: FontFamilyKind::Sans, size: 15.0, weight: 600, color: pal.text, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
    );

    let mut y = inner.y + 48.0;
    let sec_st = TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 600, color: pal.text, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() };

    // Section 1: Output devices
    canvas.draw_text(RectF::new(inner.x, y, content_w, 28.0), if is_id { "Perangkat keluaran" } else { "Output devices" }, sec_st);
    y += 32.0;

    for ep in &state.endpoints {
        let rr = RectF::new(inner.x, y, content_w, 50.0);
        if ep.is_default {
            canvas.fill_rounded_rect(rr, 13.0, pal.item_selected);
        }
        let ir = RectF::new(rr.x + 10.0, rr.center_y() - 17.0, 34.0, 34.0);
        paint_flyout_card(canvas, ir, 10.0, pal);
        match ep.device_type.as_str() {
            "headphones" => draw_headphones_outline(canvas, ir.center_x(), ir.center_y(), 17.0, pal.text_2),
            "bluetooth" => draw_bluetooth_icon(canvas, ir.center_x(), ir.center_y(), 17.0, pal.text_2),
            "display" => draw_tv_icon(canvas, ir.center_x(), ir.center_y(), 17.0, pal.text_2),
            _ => draw_volume_icon(canvas, ir.center_x(), ir.center_y(), 17.0, pal.text_2),
        }
        let tx = ir.right() + 12.0;
        let tw = (rr.right() - 40.0 - tx).max(30.0);
        canvas.draw_text_ellipsis(
            RectF::new(tx, rr.y + 8.0, tw, 18.0),
            &ep.name,
            TextStyle { family: FontFamilyKind::Sans, size: 13.0, weight: 500, color: pal.text, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
        );
        canvas.draw_text_ellipsis(
            RectF::new(tx, rr.y + 27.0, tw, 15.0),
            &ep.desc,
            TextStyle { family: FontFamilyKind::Sans, size: 11.0, weight: 400, color: pal.text_muted, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
        );
        draw_radio_dot(canvas, rr.right() - 19.0, rr.center_y(), ep.is_default, pal.accent, pal.text_muted);
        hits.push(rr, FlyoutAction::SelectAudioEndpoint(ep.id.clone()));
        y += 54.0;
    }

    y += 8.0;

    // Section 2: Spatial sound
    canvas.draw_text(RectF::new(inner.x, y, content_w, 28.0), if is_id { "Suara spasial" } else { "Spatial sound" }, sec_st);
    y += 32.0;
    let spatial_opts = [
        (if is_id { "Mati" } else { "Off" }, !state.spatial_enabled),
        (state.spatial_name.as_str(), state.spatial_enabled),
    ];
    for (lbl, selected) in spatial_opts {
        let rr = RectF::new(inner.x, y, content_w, 42.0);
        if selected {
            canvas.fill_rounded_rect(rr, 12.0, pal.item_selected);
        }
        canvas.draw_text_ellipsis(
            RectF::new(rr.x + 10.0, rr.y, rr.w - 44.0, rr.h),
            lbl,
            TextStyle { family: FontFamilyKind::Sans, size: 13.0, weight: 500, color: if selected { pal.text } else { pal.text_2 }, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
        );
        draw_radio_dot(canvas, rr.right() - 19.0, rr.center_y(), selected, pal.accent, pal.text_muted);
        hits.push(rr, FlyoutAction::OpenSoundSettings);
        y += 46.0;
    }

    y += 8.0;

    // Section 3: Volume mixer
    canvas.draw_text(RectF::new(inner.x, y, content_w - 34.0, 28.0), if is_id { "Mixer volume" } else { "Volume mixer" }, sec_st);
    let mix_set = RectF::new(inner.x + content_w - 28.0, y, 28.0, 28.0);
    paint_flyout_chip(canvas, mix_set, 9.0, false, pal);
    draw_settings_gear(canvas, mix_set.center_x(), mix_set.center_y(), 14.0, pal.text_2);
    hits.push(mix_set, FlyoutAction::OpenSoundSettings);
    y += 34.0;

    // Master Volume Slider (y=381..416, h=36px)
    let mpct = if state.master_muted { 0 } else { state.master_volume_pct };
    let m_slider = RectF::new(inner.x, y + 4.0, content_w - 50.0, 36.0);
    paint_mixer_slider(canvas, m_slider, mpct, state.master_muted, pal, 16.0);
    canvas.draw_text(
        RectF::new(m_slider.right() + 10.0, y, 40.0, 44.0),
        &format!("{mpct}%"),
        TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 600, color: pal.text, align: TextAlign::Right, valign: VAlign::Center, tabular_nums: true, no_wrap: true, ..Default::default() },
    );
    hits.push(m_slider, FlyoutAction::VolumeSlider);
    y += 54.0;

    let footer_top = bounds.bottom() - 45.0;
    if !state.sessions.is_empty() && y + 46.0 < footer_top {
        canvas.fill_rect(RectF::new(inner.x, y, content_w, 1.0), pal.separator);
        y += 7.0;
        for s in &state.sessions {
            if y + 42.0 > footer_top {
                break;
            }
            let apct = if s.muted { 0 } else { s.volume_pct };
            let ir = RectF::new(inner.x, y + 6.0, 30.0, 30.0);
            paint_flyout_card(canvas, ir, 9.0, pal);
            draw_music_icon(canvas, ir.center_x(), ir.center_y(), 14.0, pal.text_2);
            canvas.draw_text_ellipsis(
                RectF::new(ir.right() + 10.0, y, 68.0, 42.0),
                &s.name,
                TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 400, color: pal.text_2, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
            );
            let sx = ir.right() + 10.0 + 68.0 + 10.0;
            let sw = (inner.x + content_w - 44.0 - sx).max(40.0);
            let sr = RectF::new(sx, y + 6.0, sw, 30.0);
            paint_mixer_slider(canvas, sr, apct, s.muted, pal, 15.0);
            canvas.draw_text(
                RectF::new(sr.right() + 10.0, y, 34.0, 42.0),
                &format!("{apct}%"),
                TextStyle { family: FontFamilyKind::Sans, size: 11.5, weight: 400, color: pal.text_2, align: TextAlign::Right, valign: VAlign::Center, tabular_nums: true, no_wrap: true, ..Default::default() },
            );
            hits.push(sr, FlyoutAction::AppVolumeSlider(s.pid));
            y += 46.0;
        }
    }

    // Footer (h-11 border-t)
    canvas.fill_rect(RectF::new(bounds.x + 1.0, footer_top, bounds.w - 2.0, 1.0), pal.separator);
    let link_lbl = if is_id { "Pengaturan volume lainnya" } else { "More volume settings" };
    let l_st = TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 400, color: pal.link, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() };
    let lw = canvas.measure_text(link_lbl, l_st, inner.w - 30.0).width;
    let fr = RectF::new(inner.x, footer_top, lw + 20.0, 44.0);
    canvas.draw_text(RectF::new(fr.x, fr.y, lw, fr.h), link_lbl, l_st);
    draw_chevron_right(canvas, fr.x + lw + 12.0, fr.center_y(), 13.0, pal.link, 2.0);
    hits.push(fr, FlyoutAction::OpenSoundSettings);
}

fn paint_mixer_slider(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    pct: u8,
    muted: bool,
    pal: &FlyoutPalette,
    icon_sz: f32,
) {
    canvas.fill_rounded_rect(rect, 12.0, pal.slider_track);
    let fill_w = rect.w * (pct.min(100) as f32 / 100.0);
    if fill_w > 0.5 {
        let clipped = canvas.push_clip_rounded_rect(rect, 12.0);
        canvas.fill_rect(RectF::new(rect.x, rect.y, fill_w, rect.h), pal.slider_fill);
        if clipped {
            canvas.pop_layer();
        }
    }
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 11.5, pal.text, 1.0);
    let ic = if muted || pct < 14 { pal.text } else { pal.accent_text };
    draw_volume_icon(canvas, rect.x + 12.0 + icon_sz * 0.5, rect.center_y(), icon_sz, ic);
}
