use crate::model::{NavbarModuleView, TaskbarState};
use crate::modules::primitives::{
    draw_cloud_rain_icon, draw_music_icon, draw_pause_bars, draw_play_tri, draw_skip_back,
    draw_skip_fwd, draw_sun_icon, measure_two_line_width, paint_module_shell, paint_two_line_text,
};
use crate::renderer::{TaskbarHitAction, TaskbarHitMap, TaskbarPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{
    FontFamilyKind, GfxCanvas, GradientStop, PointF, RectF, SizeF, TextAlign, TextStyle, VAlign,
};

pub fn measure_media_now(
    canvas: &GfxCanvas<'_>,
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    if view == NavbarModuleView::Compact || is_vertical {
        return SizeF::new(slot_size, slot_size);
    }
    let m = &state.modules_data.media;
    let is_id = state.language == Language::Id;
    let title = if m.title.is_empty() {
        if is_id { "Tidak ada media" } else { "No media playing" }
    } else {
        m.title.as_str()
    };
    let artist = if m.artist.is_empty() {
        if is_id { "Pemutar Media" } else { "Media Player" }
    } else {
        m.artist.as_str()
    };
    let thumb = (slot_size - 8.0).min(26.0);
    // ScrollingText uses tracking-tight (-0.025em) -> ~2px tighter than default tracking
    let text_w = (measure_two_line_width(canvas, title, 11.5, 600, artist, 10.0, 125.0) - 2.0).max(20.0);
    let btn_part = if !m.title.is_empty() { 8.0 + 2.0 + 24.0 } else { 0.0 };
    // px-2.5(10*2) + thumb + gap-2.5(10) + text_w + btn_part + border(2) -> exact 165px match
    let w = 20.0 + thumb + 10.0 + text_w + btn_part + 2.0;
    SizeF::new(w.round(), slot_size)
}

pub fn paint_media_now(
    canvas: &mut GfxCanvas<'_>,
    view: NavbarModuleView,
    rect: RectF,
    slot_size: f32,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let m = &state.modules_data.media;
    let has_cover_ctx = !m.title.is_empty() || !m.artist.is_empty() || m.thumbnail.is_some();
    paint_module_shell(canvas, rect, is_compact, is_hovered, true, pal, None);

    let paint_cover = |c: &mut GfxCanvas<'_>, r: RectF, rad: f32| {
        let clipped = c.push_clip_rounded_rect(r, rad);
        if let Some(ref bmp) = m.thumbnail {
            c.draw_bitmap_bgra(r, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
        } else {
            c.fill_linear_gradient_rect(
                r,
                PointF::new(r.x, r.y),
                PointF::new(r.right(), r.bottom()),
                &[
                    GradientStop { pos: 0.0, color: RgbaColor::rgb(236, 72, 153) },
                    GradientStop { pos: 0.5, color: RgbaColor::rgb(244, 63, 94) },
                    GradientStop { pos: 1.0, color: RgbaColor::rgb(79, 70, 229) },
                ],
            );
            if has_cover_ctx {
                // Exact `MediaThumbnail` compact fallback over gradient container
                let overlay = if pal.is_light {
                    RgbaColor::new(0, 0, 0, 0.06)
                } else {
                    RgbaColor::new(38, 38, 38, 0.80)
                };
                c.fill_rect(r, overlay);
                let note_c = if pal.is_light { RgbaColor::rgb(3, 105, 161) } else { RgbaColor::rgb(56, 189, 248) };
                draw_music_icon(c, r.center_x(), r.center_y(), 14.0, note_c);
            } else {
                draw_music_icon(c, r.center_x(), r.center_y(), 13.0, RgbaColor::WHITE.with_alpha(0.90));
            }
        }
        if clipped {
            c.pop_layer();
        }
        c.stroke_rounded_rect(r.inset(0.5, 0.5), (rad - 0.5).max(0.0), RgbaColor::WHITE.with_alpha(0.10), 1.0);
    };

    if is_compact {
        let sz = (slot_size - 6.0).min(28.0);
        let cr = RectF::new(rect.center_x() - sz * 0.5, rect.center_y() - sz * 0.5, sz, sz);
        paint_cover(canvas, cr, 8.0);
        if m.is_playing {
            let eq_r = RectF::new(cr.right() - 12.5, cr.bottom() - 10.0, 12.5, 10.0);
            canvas.fill_rounded_rect(eq_r, 4.0, RgbaColor::new(9, 10, 15, 0.95));
            canvas.stroke_rounded_rect(eq_r.inset(0.5, 0.5), 3.5, RgbaColor::WHITE.with_alpha(0.15), 1.0);
            for (i, bh) in [4.0_f32, 6.0, 4.5].iter().enumerate() {
                let bx = eq_r.x + 2.5 + i as f32 * 3.0;
                canvas.fill_rounded_rect(
                    RectF::new(bx, eq_r.center_y() - bh * 0.5, 1.5, *bh),
                    0.75,
                    RgbaColor::rgb(52, 211, 153),
                );
            }
        }
        hits.push(rect, TaskbarHitAction::ModuleClick("sedang_diputar".into()));
        return;
    }

    let is_id = state.language == Language::Id;
    let title = if m.title.is_empty() {
        if is_id { "Tidak ada media" } else { "No media playing" }
    } else {
        m.title.as_str()
    };
    let artist = if m.artist.is_empty() {
        if is_id { "Pemutar Media" } else { "Media Player" }
    } else {
        m.artist.as_str()
    };

    let thumb = (slot_size - 8.0).min(26.0);
    let cr = RectF::new(rect.x + 11.0, rect.center_y() - thumb * 0.5, thumb, thumb);
    paint_cover(canvas, cr, 7.0);

    let has_media = !m.title.is_empty();
    let tx = cr.right() + 10.0;
    let right_reserved = if has_media { 40.0 } else { 11.0 };
    let tw = (rect.right() - right_reserved - tx).clamp(24.0, 125.0);
    paint_two_line_text(
        canvas,
        tx,
        rect.center_y(),
        tw,
        title,
        11.5,
        600,
        if pal.is_light { pal.fg_primary } else { RgbaColor::WHITE.with_alpha(0.95) },
        artist,
        10.0,
        if pal.is_light { pal.fg_muted } else { RgbaColor::rgb(161, 161, 170) },
    );

    hits.push(rect, TaskbarHitAction::ModuleClick("sedang_diputar".into()));

    if has_media {
        let btn = RectF::new(rect.right() - 11.0 - 24.0, rect.center_y() - 12.0, 24.0, 24.0);
        let btn_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::WHITE.with_alpha(0.08) };
        let btn_bd = if pal.is_light { RgbaColor::new(0, 0, 0, 0.12) } else { RgbaColor::WHITE.with_alpha(0.08) };
        canvas.fill_circle(PointF::new(btn.center_x(), btn.center_y()), 12.0, btn_bg);
        canvas.stroke_circle(PointF::new(btn.center_x(), btn.center_y()), 11.5, btn_bd, 1.0);
        let fg = if pal.is_light { pal.fg_primary } else { RgbaColor::WHITE.with_alpha(0.90) };
        if m.is_playing {
            draw_pause_bars(canvas, btn.center_x(), btn.center_y(), 10.0, fg);
        } else {
            draw_play_tri(canvas, btn.center_x() + 0.8, btn.center_y(), 10.0, fg);
        }
        hits.push(
            btn,
            TaskbarHitAction::ModuleSubAction {
                module_id: "sedang_diputar".into(),
                action: "toggle".into(),
            },
        );
    }

    if m.duration_sec > 0.0 && m.is_playing {
        let pct = (m.position_sec / m.duration_sec).clamp(0.0, 1.0);
        let track = RectF::new(rect.x + 8.0, rect.bottom() - 2.5, rect.w - 16.0, 2.0);
        canvas.fill_rounded_rect(
            track,
            1.0,
            if pal.is_light { RgbaColor::new(0, 0, 0, 0.14) } else { RgbaColor::WHITE.with_alpha(0.12) },
        );
        let fill_w = (track.w * pct).max(2.0);
        let fill_r = RectF::new(track.x, track.y, fill_w, track.h);
        canvas.fill_linear_gradient_rect(
            fill_r,
            PointF::new(track.x, track.y),
            PointF::new(track.right(), track.y),
            &[
                GradientStop { pos: 0.0, color: RgbaColor::rgb(236, 72, 153) },
                GradientStop { pos: 0.5, color: RgbaColor::rgb(251, 113, 133) },
                GradientStop { pos: 1.0, color: RgbaColor::rgb(129, 140, 248) },
            ],
        );
    }
}

pub fn measure_media_controls(
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
) -> SizeF {
    if view == NavbarModuleView::Compact || is_vertical {
        return SizeF::new(slot_size, slot_size);
    }
    let play_sz = (slot_size - 6.0).min(28.0);
    // px-3(24) + prev(14) + gap(12) + play(28) + gap(12) + next(14) + border(2) = 106px
    SizeF::new((24.0 + 14.0 + 12.0 + play_sz + 12.0 + 14.0 + 2.0).round(), slot_size)
}

pub fn paint_media_controls(
    canvas: &mut GfxCanvas<'_>,
    view: NavbarModuleView,
    rect: RectF,
    slot_size: f32,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let is_playing = state.modules_data.media.is_playing;
    paint_module_shell(canvas, rect, is_compact, is_hovered, true, pal, None);

    if is_compact {
        let fg = if pal.is_light { pal.fg_primary } else { RgbaColor::WHITE.with_alpha(0.95) };
        if is_playing {
            draw_pause_bars(canvas, rect.center_x(), rect.center_y(), 15.0, fg);
        } else {
            draw_play_tri(canvas, rect.center_x() + 1.0, rect.center_y(), 15.0, fg);
        }
        hits.push(rect, TaskbarHitAction::ModuleClick("kontrol_media".into()));
        return;
    }

    hits.push(rect, TaskbarHitAction::ModuleClick("kontrol_media".into()));
    let play_sz = (slot_size - 6.0).min(28.0);
    let cy = rect.center_y();
    let prev_cx = rect.x + 13.0 + 7.0;
    let play_cx = prev_cx + 7.0 + 12.0 + play_sz * 0.5;
    let next_cx = play_cx + play_sz * 0.5 + 12.0 + 7.0;
    let side_fg = if pal.is_light { pal.fg_primary } else { RgbaColor::WHITE.with_alpha(0.75) };

    draw_skip_back(canvas, prev_cx, cy, 14.0, side_fg);
    hits.push(
        RectF::new(prev_cx - 10.0, cy - 12.0, 20.0, 24.0),
        TaskbarHitAction::ModuleSubAction {
            module_id: "kontrol_media".into(),
            action: "prev".into(),
        },
    );

    let circle_bg = if pal.is_light { RgbaColor::rgb(24, 24, 27) } else { RgbaColor::WHITE };
    let circle_fg = if pal.is_light { RgbaColor::WHITE } else { RgbaColor::rgb(23, 23, 23) };
    canvas.fill_circle(PointF::new(play_cx, cy), play_sz * 0.5, circle_bg);
    if is_playing {
        draw_pause_bars(canvas, play_cx, cy, 12.0, circle_fg);
    } else {
        draw_play_tri(canvas, play_cx + 0.8, cy, 12.0, circle_fg);
    }
    hits.push(
        RectF::new(play_cx - play_sz * 0.5, cy - play_sz * 0.5, play_sz, play_sz),
        TaskbarHitAction::ModuleSubAction {
            module_id: "kontrol_media".into(),
            action: "toggle".into(),
        },
    );

    draw_skip_fwd(canvas, next_cx, cy, 14.0, side_fg);
    hits.push(
        RectF::new(next_cx - 10.0, cy - 12.0, 20.0, 24.0),
        TaskbarHitAction::ModuleSubAction {
            module_id: "kontrol_media".into(),
            action: "next".into(),
        },
    );
}

pub fn measure_weather(
    canvas: &GfxCanvas<'_>,
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    if view == NavbarModuleView::Compact || is_vertical {
        return SizeF::new(slot_size, slot_size);
    }
    let w = &state.modules_data.weather;
    let top = format!("{}°C · {}", w.temp_c, w.city);
    let tw = measure_two_line_width(canvas, &top, 11.5, 700, &w.condition, 10.0, 140.0);
    // px-3(24) + icon(16) + gap-2.5(10) + tw + border(2)
    SizeF::new((24.0 + 16.0 + 10.0 + tw + 2.0).round(), slot_size)
}

pub fn paint_weather(
    canvas: &mut GfxCanvas<'_>,
    view: NavbarModuleView,
    rect: RectF,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let w = &state.modules_data.weather;
    paint_module_shell(canvas, rect, is_compact, is_hovered, false, pal, None);

    let icon_color = if w.is_rain {
        if pal.is_light { RgbaColor::rgb(2, 132, 199) } else { RgbaColor::rgb(56, 189, 248) }
    } else if pal.is_light {
        RgbaColor::rgb(217, 119, 6)
    } else {
        RgbaColor::rgb(250, 204, 21)
    };

    if is_compact {
        let cy = rect.center_y();
        if w.is_rain {
            draw_cloud_rain_icon(canvas, rect.center_x(), cy - 5.5, 13.0, icon_color);
        } else {
            draw_sun_icon(canvas, rect.center_x(), cy - 5.5, 13.0, icon_color);
        }
        let lbl = format!("{}°", w.temp_c);
        canvas.draw_text(
            RectF::new(rect.x, cy + 2.5, rect.w, 12.0),
            &lbl,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 9.5,
                weight: 700,
                color: pal.fg_primary,
                align: TextAlign::Center,
                valign: VAlign::Center,
                tabular_nums: true,
                no_wrap: true,
                ..Default::default()
            },
        );
    } else {
        let icx = rect.x + 13.0 + 8.0;
        if w.is_rain {
            draw_cloud_rain_icon(canvas, icx, rect.center_y(), 16.0, icon_color);
        } else {
            draw_sun_icon(canvas, icx, rect.center_y(), 16.0, icon_color);
        }
        let top = format!("{}°C · {}", w.temp_c, w.city);
        let tx = icx + 8.0 + 10.0;
        let tw = (rect.right() - 12.0 - tx).clamp(24.0, 140.0);
        paint_two_line_text(
            canvas,
            tx,
            rect.center_y(),
            tw,
            &top,
            11.5,
            700,
            pal.fg_primary,
            &w.condition,
            10.0,
            if pal.is_light { pal.fg_muted } else { RgbaColor::rgb(161, 161, 170) },
        );
    }
    hits.push(rect, TaskbarHitAction::ModuleClick("cuaca".into()));
}
