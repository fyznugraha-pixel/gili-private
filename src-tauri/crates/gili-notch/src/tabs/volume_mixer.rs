use crate::icons::{draw_chevron_right, draw_music_icon, draw_volume_icon};
use crate::model::{DecodedBitmap, NotchHitAction, NotchHitMap};
use crate::tabs::icons_media::draw_speaker_icon;
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct AudioAppSession {
    pub name: String,
    pub volume_percent: u8,
    pub muted: bool,
    pub badge_color: RgbaColor,
    pub icon_bitmap: Option<DecodedBitmap>,
}

#[derive(Debug, Clone)]
pub struct VolumeMixerTabState {
    pub master_volume: u8,
    pub output_device_name: String,
    pub sessions: Vec<AudioAppSession>,
}

impl Default for VolumeMixerTabState {
    fn default() -> Self {
        Self {
            master_volume: 68,
            output_device_name: "Speakers (Realtek Audio)".into(),
            sessions: vec![
                AudioAppSession {
                    name: "Spotify".into(),
                    volume_percent: 82,
                    muted: false,
                    badge_color: RgbaColor::rgb(29, 185, 84),
                    icon_bitmap: None,
                },
                AudioAppSession {
                    name: "Discord".into(),
                    volume_percent: 55,
                    muted: false,
                    badge_color: RgbaColor::rgb(88, 101, 242),
                    icon_bitmap: None,
                },
            ],
        }
    }
}

/// Exact port of `VolumeMixerPanel.tsx` inside expanded `PanelFrame`.
pub fn paint_volume_mixer_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &VolumeMixerTabState,
    is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    // Outer `px-6 pb-1.5` -> inner `px-0.5 gap-3.5` (26px left/right, 6px bottom)
    let inner = RectF::new(
        content_rect.x + 26.0,
        content_rect.y,
        (content_rect.w - 52.0).max(0.0),
        (content_rect.h - 6.0).max(0.0),
    );

    // 1. Left Column: Vertical iOS Master Volume Capsule (`w-[46px] h-full rounded-[16px]`)
    let cap_rect = RectF::new(inner.x, inner.y, 46.0, inner.h);
    hit_map.push(cap_rect, NotchHitAction::TabAction("mixer:master_step".into()));
    let pct = state.master_volume.min(100);
    let clipped = canvas.push_clip_rounded_rect(cap_rect, 16.0);
    let track_bg = if is_light { RgbaColor::new(0, 0, 0, 0.08) } else { RgbaColor::rgb(44, 44, 46) };
    canvas.fill_rect(cap_rect, track_bg);

    let fill_h = cap_rect.h * (pct as f32 / 100.0);
    let fill_bg = if is_light { RgbaColor::rgb(29, 29, 31) } else { RgbaColor::WHITE };
    if fill_h > 0.5 {
        canvas.fill_rect(RectF::new(cap_rect.x, cap_rect.bottom() - fill_h, cap_rect.w, fill_h), fill_bg);
    }
    if clipped {
        canvas.pop_layer();
    }

    let pct_col = if pct >= 82 {
        if is_light { RgbaColor::WHITE } else { RgbaColor::rgb(28, 28, 30) }
    } else if is_light {
        RgbaColor::rgb(29, 29, 31)
    } else {
        RgbaColor::WHITE
    };
    let pct_s = TextStyle {
        family: FontFamilyKind::Mono,
        size: 12.0,
        weight: 700,
        color: pct_col,
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(cap_rect.x, cap_rect.y + 8.0, cap_rect.w, 18.0), &format!("{pct}%"), pct_s);

    let spk_col = if pct >= 20 {
        if is_light { RgbaColor::WHITE } else { RgbaColor::rgb(28, 28, 30) }
    } else if is_light {
        RgbaColor::rgb(29, 29, 31)
    } else {
        RgbaColor::WHITE
    };
    draw_volume_icon(
        canvas,
        RectF::new(cap_rect.center_x() - 10.0, cap_rect.bottom() - 12.0 - 20.0, 20.0, 20.0),
        spk_col,
        2.0,
    );

    // 2. Right Column: Output Card & Apps List (`gap-3.5 = 14px`)
    let rx = cap_rect.right() + 14.0;
    let rw = (inner.right() - rx).max(80.0);

    let sec_lbl_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 600,
        color: RgbaColor::rgb(142, 142, 147),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.05,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(rx + 6.0, inner.y, rw - 12.0, 16.0), "OUTPUT", sec_lbl_s);

    let out_card = RectF::new(rx, inner.y + 16.0, rw, 38.0);
    hit_map.push(out_card, NotchHitAction::TabAction("mixer:open_sound".into()));
    canvas.fill_rounded_rect(out_card, 12.0, RgbaColor::new(28, 28, 30, 0.90));
    canvas.stroke_rounded_rect(out_card.inset(0.5, 0.5), 11.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);

    let out_icon = RectF::new(out_card.x + 11.0, out_card.center_y() - 13.0, 26.0, 26.0);
    canvas.fill_rounded_rect(out_icon, 7.0, RgbaColor::rgb(10, 132, 255));
    draw_speaker_icon(canvas, out_icon.inset(5.0, 5.0), RgbaColor::WHITE, 1.5);

    let dev_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.5,
        weight: 500,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text_ellipsis(
        RectF::new(out_icon.right() + 10.0, out_card.y, (out_card.right() - 32.0 - (out_icon.right() + 10.0)).max(20.0), out_card.h),
        &state.output_device_name,
        dev_s,
    );
    draw_chevron_right(canvas, RectF::new(out_card.right() - 25.0, out_card.center_y() - 7.5, 15.0, 15.0), RgbaColor::rgb(142, 142, 147), 1.7);

    // Apps Section (`gap-1.5 = 6px` below output card)
    let apps_hdr_y = out_card.bottom() + 6.0;
    canvas.draw_text(RectF::new(rx + 6.0, apps_hdr_y, rw - 40.0, 16.0), "APP VOLUMES", sec_lbl_s);
    let cnt_s = TextStyle {
        family: FontFamilyKind::Mono,
        size: 10.0,
        weight: 400,
        color: RgbaColor::new(255, 255, 255, 0.40),
        align: TextAlign::Right,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(rx + rw - 36.0, apps_hdr_y, 30.0, 16.0), &state.sessions.len().to_string(), cnt_s);

    let list_card = RectF::new(rx, apps_hdr_y + 16.0, rw, (inner.bottom() - (apps_hdr_y + 16.0)).max(44.0));
    canvas.fill_rounded_rect(list_card, 12.0, RgbaColor::new(28, 28, 30, 0.90));
    canvas.stroke_rounded_rect(list_card.inset(0.5, 0.5), 11.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);

    let list_in = list_card.inset(1.0, 1.0);
    let clipped_list = canvas.push_clip_rounded_rect(list_in, 11.0);
    if state.sessions.is_empty() {
        let empty_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 500,
            color: RgbaColor::new(255, 255, 255, 0.40),
            align: TextAlign::Center,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text(list_in, "No active audio apps", empty_s);
    } else {
        for (idx, sess) in state.sessions.iter().enumerate() {
            let row_y = list_in.y + idx as f32 * 42.0;
            if row_y + 42.0 > list_in.bottom() + 8.0 {
                break;
            }
            let row_r = RectF::new(list_in.x, row_y, list_in.w, 42.0);
            hit_map.push(row_r, NotchHitAction::TabAction(format!("mixer:app_step:{idx}")));
            if idx + 1 < state.sessions.len() {
                canvas.draw_line(
                    PointF::new(row_r.x, row_r.bottom() - 0.5),
                    PointF::new(row_r.right(), row_r.bottom() - 0.5),
                    RgbaColor::new(56, 56, 58, 0.40),
                    1.0,
                    false,
                );
            }

            let icon_r = RectF::new(row_r.x + 12.0, row_r.center_y() - 14.0, 28.0, 28.0);
            canvas.fill_rounded_rect(icon_r, 8.0, RgbaColor::new(255, 255, 255, 0.10));
            canvas.stroke_rounded_rect(icon_r.inset(0.5, 0.5), 7.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
            if let Some(bmp) = &sess.icon_bitmap {
                let ir = RectF::new(icon_r.center_x() - 8.0, icon_r.center_y() - 8.0, 16.0, 16.0);
                canvas.draw_bitmap_bgra(ir, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
            } else {
                draw_music_icon(canvas, icon_r.inset(6.0, 6.0), sess.badge_color, 1.5);
            }

            let tx = icon_r.right() + 10.0;
            let tw = (row_r.right() - 12.0 - tx).max(40.0);
            let is_muted = sess.muted || sess.volume_percent == 0;

            let app_s = TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.0,
                weight: 500,
                color: RgbaColor::WHITE,
                align: TextAlign::Left,
                valign: VAlign::Center,
                tabular_nums: false,
                tracking_em: 0.0,
                no_wrap: true,
            };
            canvas.draw_text_ellipsis(RectF::new(tx, row_r.y + 7.0, tw - 44.0, 14.0), &sess.name, app_s);

            let vp_s = TextStyle {
                family: FontFamilyKind::Mono,
                size: 10.5,
                weight: if is_muted { 600 } else { 400 },
                color: if is_muted { RgbaColor::rgb(255, 69, 58) } else { RgbaColor::rgb(142, 142, 147) },
                align: TextAlign::Right,
                valign: VAlign::Center,
                tabular_nums: true,
                tracking_em: 0.0,
                no_wrap: true,
            };
            let vlbl = if is_muted { "Bisu".into() } else { format!("{}%", sess.volume_percent) };
            canvas.draw_text(RectF::new(tx + tw - 44.0, row_r.y + 7.0, 44.0, 14.0), &vlbl, vp_s);

            // iOS Slider (`h-[3.5px] bg-[#3a3a3c]`, fill `#0a84ff`, white 18px knob)
            let sl_y = row_r.y + 27.0;
            let sl_r = RectF::new(tx, sl_y, tw, 3.5);
            canvas.fill_rounded_rect(sl_r, 1.75, RgbaColor::rgb(58, 58, 60));
            let frac = (sess.volume_percent.min(100) as f32) / 100.0;
            let fill_w = tw * frac;
            if fill_w > 0.5 {
                canvas.fill_rounded_rect(RectF::new(sl_r.x, sl_r.y, fill_w, 3.5), 1.75, RgbaColor::rgb(10, 132, 255));
            }
            let knob_cx = tx + fill_w;
            let knob_cy = sl_y + 1.75;
            canvas.fill_circle(PointF::new(knob_cx, knob_cy + 1.5), 9.5, RgbaColor::new(0, 0, 0, 0.22));
            canvas.fill_circle(PointF::new(knob_cx, knob_cy), 9.0, RgbaColor::WHITE);
        }
    }
    if clipped_list {
        canvas.pop_layer();
    }
}
