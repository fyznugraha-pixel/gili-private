use crate::icons::{
    draw_external_link_icon, draw_music_icon, draw_pause_icon, draw_play_icon, draw_skip_back,
    draw_skip_fwd, draw_volume_icon,
};
use crate::model::{FlyoutAction, FlyoutHitMap, FlyoutUiRuntime, SliderTarget};
use crate::popovers::helpers::{paint_button, paint_empty_text};
use crate::popovers::{ModulePopoverData, ModulePopoverState};
use crate::theme::{paint_flyout_card, paint_flyout_chip, paint_slider_bar, FlyoutPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, TextAlign, TextStyle, VAlign};

fn fmt_mmss(sec: f64) -> String {
    let t = sec.max(0.0).floor() as u32;
    format!("{}:{:02}", t / 60, t % 60)
}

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
        ModulePopoverData::MediaNowPlaying {
            title,
            artist,
            source,
            is_playing,
            position_sec,
            duration_sec,
            artwork,
        } => {
            let card = RectF::new(body.x, y, body.w, 76.0);
            paint_flyout_card(canvas, card, pal, Some(14.0));
            let art = RectF::new(card.x + 10.0, card.y + 10.0, 56.0, 56.0);
            if let Some(ref bmp) = artwork {
                canvas.draw_bitmap_bgra(art, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
            } else {
                canvas.fill_rounded_rect(art, 10.0, RgbaColor::rgb(236, 72, 153).with_alpha(0.24));
                draw_music_icon(canvas, art.center_x(), art.center_y(), 20.0, RgbaColor::rgb(244, 114, 182));
            }
            let title_show = if title.is_empty() {
                if is_id { "Tidak ada media aktif" } else { "No active media" }
            } else {
                title.as_str()
            };
            canvas.draw_text_ellipsis(
                RectF::new(art.right() + 10.0, card.y + 10.0, card.w - 86.0, 18.0),
                title_show,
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
                RectF::new(art.right() + 10.0, card.y + 30.0, card.w - 86.0, 16.0),
                artist,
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
            if !source.is_empty() {
                canvas.draw_text_ellipsis(
                    RectF::new(art.right() + 10.0, card.y + 49.0, card.w - 86.0, 15.0),
                    source,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 9.5,
                        weight: 600,
                        color: pal.link,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
            }
            y += 84.0;

            if *duration_sec > 0.0 {
                let pct = ((*position_sec / *duration_sec) * 100.0).round().clamp(0.0, 100.0) as u8;
                let seek_r = RectF::new(body.x, y, body.w, 18.0);
                paint_slider_bar(canvas, seek_r, pct, pal.accent, pal);
                hits.push_slider(seek_r, FlyoutAction::MediaSeekPct(pct), SliderTarget::MediaSeek);
                let rem = (duration_sec - position_sec).max(0.0);
                canvas.draw_text(
                    RectF::new(body.x, y + 18.0, 60.0, 14.0),
                    &fmt_mmss(*position_sec),
                    TextStyle {
                        family: FontFamilyKind::Mono,
                        size: 9.5,
                        weight: 500,
                        color: pal.text_muted,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                canvas.draw_text(
                    RectF::new(body.right() - 60.0, y + 18.0, 60.0, 14.0),
                    &format!("-{}", fmt_mmss(rem)),
                    TextStyle {
                        family: FontFamilyKind::Mono,
                        size: 9.5,
                        weight: 500,
                        color: pal.text_muted,
                        align: TextAlign::Right,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 38.0;
            }

            // Transport row
            let cy = y + 24.0;
            let prev = RectF::new(body.center_x() - 68.0, cy - 18.0, 36.0, 36.0);
            let play = RectF::new(body.center_x() - 22.0, cy - 22.0, 44.0, 44.0);
            let next = RectF::new(body.center_x() + 32.0, cy - 18.0, 36.0, 36.0);
            paint_flyout_chip(canvas, prev, 18.0, pal, ui.is_hovered("np:prev"));
            draw_skip_back(canvas, prev.center_x(), prev.center_y(), 14.0, pal.text);
            hits.push_hover(prev, FlyoutAction::MediaPrev, "np:prev");

            canvas.fill_rounded_rect(play, 22.0, if pal.is_light { pal.accent } else { RgbaColor::WHITE });
            let play_fg = if pal.is_light { RgbaColor::WHITE } else { RgbaColor::rgb(15, 23, 42) };
            if *is_playing {
                draw_pause_icon(canvas, play.center_x(), play.center_y(), 16.0, play_fg);
            } else {
                draw_play_icon(canvas, play.center_x() + 1.0, play.center_y(), 15.0, play_fg);
            }
            hits.push_hover(play, FlyoutAction::MediaToggle, "np:play");

            paint_flyout_chip(canvas, next, 18.0, pal, ui.is_hovered("np:next"));
            draw_skip_fwd(canvas, next.center_x(), next.center_y(), 14.0, pal.text);
            hits.push_hover(next, FlyoutAction::MediaNext, "np:next");
            y += 56.0;

            let cta = RectF::new(body.x, y, body.w, 32.0);
            paint_flyout_chip(canvas, cta, 9.0, pal, ui.is_hovered("np:island"));
            canvas.draw_text_ellipsis(
                RectF::new(cta.x + 10.0, cta.y, cta.w - 34.0, cta.h),
                if is_id { "Buka di Island (Lirik & Antrean)" } else { "Open in Island (Lyrics & Queue)" },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 10.5,
                    weight: 600,
                    color: pal.text,
                    align: TextAlign::Left,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            draw_external_link_icon(canvas, cta.right() - 15.0, cta.center_y(), 11.0, pal.link);
            hits.push_hover(cta, FlyoutAction::OpenNotchTab("media_expanded".into()), "np:island");
            y + 38.0
        }
        ModulePopoverData::MediaControls {
            title,
            artist,
            is_playing,
            artwork,
        } => {
            if title.is_empty() {
                paint_empty_text(
                    canvas,
                    RectF::new(body.x, y, body.w, 46.0),
                    if is_id { "Belum ada pemutar media aktif." } else { "No active media player." },
                    pal,
                );
                y += 52.0;
            } else {
                let card = RectF::new(body.x, y, body.w, 48.0);
                paint_flyout_card(canvas, card, pal, Some(10.0));
                let art = RectF::new(card.x + 6.0, card.y + 6.0, 36.0, 36.0);
                if let Some(ref bmp) = artwork {
                    canvas.draw_bitmap_bgra(art, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
                } else {
                    canvas.fill_rounded_rect(art, 8.0, pal.tile_active_bg);
                    draw_music_icon(canvas, art.center_x(), art.center_y(), 15.0, pal.link);
                }
                canvas.draw_text_ellipsis(
                    RectF::new(art.right() + 8.0, card.y + 6.0, card.w - 58.0, 18.0),
                    title,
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
                    RectF::new(art.right() + 8.0, card.y + 24.0, card.w - 58.0, 15.0),
                    artist,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 10.0,
                        weight: 400,
                        color: pal.text_muted,
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                y += 56.0;
            }

            let cy = y + 22.0;
            let prev = RectF::new(body.center_x() - 62.0, cy - 17.0, 34.0, 34.0);
            let play = RectF::new(body.center_x() - 20.0, cy - 20.0, 40.0, 40.0);
            let next = RectF::new(body.center_x() + 28.0, cy - 17.0, 34.0, 34.0);
            paint_flyout_chip(canvas, prev, 17.0, pal, ui.is_hovered("mc:prev"));
            draw_skip_back(canvas, prev.center_x(), prev.center_y(), 13.0, pal.text);
            hits.push_hover(prev, FlyoutAction::MediaPrev, "mc:prev");

            canvas.fill_rounded_rect(play, 20.0, pal.accent);
            if *is_playing {
                draw_pause_icon(canvas, play.center_x(), play.center_y(), 14.0, pal.accent_text);
            } else {
                draw_play_icon(canvas, play.center_x() + 1.0, play.center_y(), 13.0, pal.accent_text);
            }
            hits.push_hover(play, FlyoutAction::MediaToggle, "mc:play");

            paint_flyout_chip(canvas, next, 17.0, pal, ui.is_hovered("mc:next"));
            draw_skip_fwd(canvas, next.center_x(), next.center_y(), 13.0, pal.text);
            hits.push_hover(next, FlyoutAction::MediaNext, "mc:next");
            y += 52.0;

            let cta = RectF::new(body.x, y, body.w, 30.0);
            paint_button(
                canvas,
                cta,
                if is_id { "Buka Musik di Island" } else { "Open Music in Island" },
                pal.chip_bg,
                pal.text,
                None,
                8.0,
                11.0,
            );
            hits.push_hover(cta, FlyoutAction::OpenNotchTab("media_expanded".into()), "mc:island");
            y + 36.0
        }
        ModulePopoverData::Visualizer { is_playing } => {
            canvas.draw_text(
                RectF::new(body.x, y, body.w, 36.0),
                if is_id {
                    "Spektrum berdenyut otomatis saat musik di Windows sedang diputar."
                } else {
                    "The spectrum pulses automatically while music is playing on Windows."
                },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 400,
                    color: pal.text_2,
                    align: TextAlign::Left,
                    valign: VAlign::Top,
                    ..Default::default()
                },
            );
            y += 44.0;
            let row = RectF::new(body.x, y, body.w, 34.0);
            paint_flyout_card(canvas, row, pal, Some(9.0));
            canvas.fill_circle(
                PointF::new(row.x + 16.0, row.center_y()),
                4.5,
                if *is_playing { pal.status_green } else { pal.text_muted },
            );
            canvas.draw_text(
                RectF::new(row.x + 28.0, row.y, row.w - 36.0, row.h),
                if *is_playing {
                    if is_id { "Musik Aktif Berputar" } else { "Music Playing" }
                } else if is_id {
                    "Musik Sedang Jeda"
                } else {
                    "Music Paused"
                },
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
            y + 40.0
        }
        ModulePopoverData::AmbientSound {
            active_preset,
            playing,
            volume_pct,
        } => {
            let presets = [
                (
                    if is_id { "Hujan" } else { "Rain" },
                    if is_id { "Rintik tenang" } else { "Calm drizzle" },
                    if pal.is_light { RgbaColor::rgb(3, 105, 161) } else { RgbaColor::rgb(56, 189, 248) },
                ),
                (
                    if is_id { "Kafe" } else { "Cafe" },
                    if is_id { "Suasana ruangan" } else { "Room ambience" },
                    if pal.is_light { RgbaColor::rgb(180, 83, 9) } else { RgbaColor::rgb(245, 158, 11) },
                ),
                (
                    if is_id { "Ombak" } else { "Waves" },
                    if is_id { "Pasang surut" } else { "Tidal swell" },
                    if pal.is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(52, 211, 153) },
                ),
                (
                    if is_id { "Api Unggun" } else { "Fireplace" },
                    if is_id { "Kayu & bara" } else { "Wood & embers" },
                    if pal.is_light { RgbaColor::rgb(190, 18, 60) } else { RgbaColor::rgb(251, 113, 133) },
                ),
            ];
            let cw = (body.w - 6.0) * 0.5;
            let ch = 52.0;
            for (i, (title, sub, col)) in presets.iter().enumerate() {
                let r = i / 2;
                let c = i % 2;
                let pr = RectF::new(body.x + c as f32 * (cw + 6.0), y + r as f32 * (ch + 6.0), cw, ch);
                let sel = *active_preset == i;
                let hk = format!("amb:p:{i}");
                if sel {
                    canvas.fill_rounded_rect(pr, 10.0, col.with_alpha(0.18));
                    canvas.stroke_rounded_rect(pr.inset(0.5, 0.5), 9.5, col.with_alpha(0.55), 1.0);
                } else {
                    paint_flyout_card(canvas, pr, pal, Some(10.0));
                    if ui.is_hovered(&hk) {
                        canvas.fill_rounded_rect(pr, 10.0, pal.item_hover);
                    }
                }
                canvas.draw_text(
                    RectF::new(pr.x + 10.0, pr.y + 8.0, pr.w - 20.0, 18.0),
                    title,
                    TextStyle {
                        family: FontFamilyKind::Sans,
                        size: 11.5,
                        weight: 600,
                        color: if sel { *col } else { pal.text },
                        align: TextAlign::Left,
                        valign: VAlign::Center,
                        no_wrap: true,
                        ..Default::default()
                    },
                );
                canvas.draw_text_ellipsis(
                    RectF::new(pr.x + 10.0, pr.y + 27.0, pr.w - 20.0, 15.0),
                    sub,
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
                hits.push_hover(
                    pr,
                    FlyoutAction::PopoverAction { module_id: id, action: format!("preset:{i}") },
                    format!("amb:p:{i}"),
                );
            }
            y += 2.0 * (ch + 6.0) + 6.0;

            draw_volume_icon(canvas, body.x + 12.0, y + 12.0, 13.0, *volume_pct == 0, pal.text_2);
            let tr = RectF::new(body.x + 28.0, y, body.w - 64.0, 24.0);
            paint_slider_bar(canvas, tr, *volume_pct, pal.accent, pal);
            hits.push_slider(tr, FlyoutAction::PopoverAction { module_id: id, action: format!("vol:{volume_pct}") }, SliderTarget::AmbientVolume);
            canvas.draw_text(
                RectF::new(body.right() - 32.0, y, 32.0, 24.0),
                &format!("{volume_pct}%"),
                TextStyle {
                    family: FontFamilyKind::Mono,
                    size: 10.5,
                    weight: 600,
                    color: pal.text_muted,
                    align: TextAlign::Right,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            y += 32.0;

            let cur_lbl = presets[(*active_preset).min(3)].0;
            let btn_lbl = if *playing {
                if is_id { format!("Hentikan {cur_lbl}") } else { format!("Stop {cur_lbl}") }
            } else if is_id {
                format!("Putar {cur_lbl}")
            } else {
                format!("Play {cur_lbl}")
            };
            let btn = RectF::new(body.x, y, body.w, 32.0);
            paint_button(
                canvas,
                btn,
                &btn_lbl,
                if *playing { RgbaColor::rgb(225, 29, 72) } else { pal.accent },
                RgbaColor::WHITE,
                None,
                9.0,
                11.5,
            );
            hits.push_hover(btn, FlyoutAction::PopoverAction { module_id: id, action: "toggle".into() }, "amb:tog");
            y + 38.0
        }
        _ => y,
    }
}
