use crate::icons::{draw_music_icon, draw_play_triangle, draw_volume_icon};
use crate::model::{DecodedBitmap, NotchHitAction, NotchHitMap};
use crate::tabs::icons_media::{
    draw_chevron_down, draw_external_link_icon, draw_list_music, draw_lyrics_quote,
    draw_pause_bars, draw_pip_icon, draw_radio_icon, draw_refresh_icon, draw_share_icon,
    draw_skip_back, draw_skip_forward,
};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::{GfxCanvas, GradientStop};
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct LyricLine {
    pub time_sec: f32,
    pub text: String,
}

#[derive(Debug, Clone)]
pub struct QueueHistoryItem {
    pub title: String,
    pub artist: String,
    pub artwork: Option<DecodedBitmap>,
}

#[derive(Debug, Clone)]
pub struct MediaTabState {
    pub title: String,
    pub artist: String,
    pub source_app: String,
    pub is_playing: bool,
    pub position_sec: f32,
    pub duration_sec: f32,
    pub volume_percent: u8,
    pub show_lyrics: bool,
    pub lyrics_provider_badge: String,
    pub lyrics_offset_sec: f32,
    pub lyrics_lines: Vec<LyricLine>,
    pub active_lyric_index: Option<usize>,
    pub artwork: Option<DecodedBitmap>,
    pub source_logo: Option<DecodedBitmap>,
    pub eq_levels: [f32; 4],
    pub queue_history: Vec<QueueHistoryItem>,
}

impl Default for MediaTabState {
    fn default() -> Self {
        Self {
            title: "Blinding Lights".into(),
            artist: "The Weeknd".into(),
            source_app: "Spotify".into(),
            is_playing: true,
            position_sec: 84.0,
            duration_sec: 200.0,
            volume_percent: 68,
            show_lyrics: true,
            lyrics_provider_badge: "Auto: LRCLIB".into(),
            lyrics_offset_sec: 0.0,
            lyrics_lines: Vec::new(),
            active_lyric_index: Some(1),
            artwork: None,
            source_logo: None,
            eq_levels: [0.55, 1.0, 0.72, 0.86],
            queue_history: Vec::new(),
        }
    }
}

fn format_mmss(sec: f32) -> String {
    let total = sec.max(0.0).floor() as u32;
    let m = total / 60;
    let s = total % 60;
    format!("{m}:{s:02}")
}

/// Exact port of `MediaExpandedPanel.tsx` + `LyricsView.tsx` / `MediaQueueView.tsx`.
pub fn paint_media_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &MediaTabState,
    _is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    // Outer `px-3 pb-2.5 pt-1.5 gap-3`
    let inner = RectF::new(
        content_rect.x + 12.0,
        content_rect.y + 6.0,
        (content_rect.w - 24.0).max(0.0),
        (content_rect.h - 16.0).max(0.0),
    );
    let left_w = 320.0_f32.min(inner.w * 0.52);
    let left_rect = RectF::new(inner.x, inner.y, left_w, inner.h);
    paint_left_controls(canvas, left_rect, state, hit_map);

    // Vertical divider: `gap-3` (12px) + `w-[1px] h-[80%]` + `mr-3` (12px)
    let div_x = left_rect.right() + 12.0;
    let div_h = inner.h * 0.80;
    let div_y = inner.center_y() - div_h * 0.5;
    let div_stops = [
        GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.0) },
        GradientStop { pos: 0.5, color: RgbaColor::new(255, 255, 255, 0.15) },
        GradientStop { pos: 1.0, color: RgbaColor::new(255, 255, 255, 0.0) },
    ];
    canvas.fill_linear_gradient_rect(
        RectF::new(div_x, div_y, 1.0, div_h),
        PointF::new(div_x, div_y),
        PointF::new(div_x, div_y + div_h),
        &div_stops,
    );

    let right_x = div_x + 1.0 + 12.0;
    let right_rect = RectF::new(right_x, inner.y, (inner.right() - right_x).max(0.0), inner.h);
    if state.show_lyrics {
        paint_lyrics_column(canvas, right_rect, state);
    } else {
        paint_queue_column(canvas, right_rect, state);
    }
}

fn paint_left_controls(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    state: &MediaTabState,
    hit_map: &mut NotchHitMap,
) {
    // 1. Header row (`px-0.5 gap-3.5 items-center`, artwork 56x56)
    let art = RectF::new(rect.x + 2.0, rect.y, 56.0, 56.0);
    let art_in = art.inset(1.0, 1.0);
    let clipped = canvas.push_clip_rounded_rect(art_in, 11.0);
    if let Some(bmp) = &state.artwork {
        canvas.draw_bitmap_bgra(art_in, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
    } else {
        canvas.fill_rect(art_in, RgbaColor::new(38, 38, 38, 0.50));
        draw_music_icon(canvas, RectF::new(art.center_x() - 12.0, art.center_y() - 12.0, 24.0, 24.0), RgbaColor::new(255, 255, 255, 0.35), 1.8);
    }
    if clipped {
        canvas.pop_layer();
    }
    canvas.stroke_rounded_rect(art.inset(0.5, 0.5), 11.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);

    // Right visualizer inside header (`pr-1`, `w-6 = 24px`)
    let viz_w = if state.is_playing { 28.0 } else { 0.0 };
    if state.is_playing {
        let viz_cx = rect.right() - 2.0 - 4.0 - 12.0;
        let cy = art.center_y();
        let bar_w = 2.5;
        let bar_gap = 2.5;
        let start_x = viz_cx - (4.0 * bar_w + 3.0 * bar_gap) * 0.5;
        for (i, &lvl) in state.eq_levels.iter().enumerate() {
            let h = (14.0 * lvl.clamp(0.28, 1.0)).max(3.5);
            let bx = start_x + i as f32 * (bar_w + bar_gap);
            canvas.fill_rounded_rect(RectF::new(bx, cy - h * 0.5, bar_w, h), 1.25, RgbaColor::rgb(56, 189, 248));
        }
    }

    let text_x = art.right() + 14.0;
    let text_w = (rect.right() - 2.0 - viz_w - if viz_w > 0.0 { 14.0 } else { 0.0 } - text_x).max(40.0);
    let title_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 16.0,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: -0.025,
        no_wrap: true,
    };
    let artist_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 13.0,
        weight: 500,
        color: RgbaColor::new(255, 255, 255, 0.55),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let text_top = art.center_y() - 23.0;
    canvas.draw_text_ellipsis(RectF::new(text_x, text_top, text_w, 22.0), &state.title, title_style);
    canvas.draw_text_ellipsis(RectF::new(text_x, text_top + 22.0, text_w, 18.0), &state.artist, artist_style);

    // 2. Bottom Controls Block (anchored to bottom of left_rect via `justify-between`)
    // Bottom-to-top: Volume row (14px) + gap-2 (8px) + mt-0.5 (2px) + Buttons row (44px) + gap-2 (8px) + mb-1.5 (6px) + Scrubber (16px)
    let vol_h = 14.0;
    let vol_y = rect.bottom() - vol_h;
    let btn_row_h = 44.0;
    let btn_row_y = vol_y - 10.0 - btn_row_h;
    let scrub_h = 16.0;
    let scrub_y = btn_row_y - 14.0 - scrub_h;

    // Scrubber row
    let time_style_l = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 600,
        color: RgbaColor::new(255, 255, 255, 0.50),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: -0.025,
        no_wrap: true,
    };
    let mut time_style_r = time_style_l;
    time_style_r.align = TextAlign::Right;

    let elapsed = format_mmss(state.position_sec);
    let rem = format!("-{}", format_mmss((state.duration_sec - state.position_sec).max(0.0)));
    canvas.draw_text(RectF::new(rect.x, scrub_y, 36.0, scrub_h), &elapsed, time_style_l);
    canvas.draw_text(RectF::new(rect.right() - 36.0, scrub_y, 36.0, scrub_h), &rem, time_style_r);

    let track_x = rect.x + 36.0 + 10.0;
    let track_w = (rect.right() - 36.0 - 10.0 - track_x).max(20.0);
    let track_r = RectF::new(track_x, scrub_y + (scrub_h - 5.0) * 0.5, track_w, 5.0);
    canvas.fill_rounded_rect(track_r, 2.5, RgbaColor::new(255, 255, 255, 0.20));
    let frac = if state.duration_sec > 0.0 {
        (state.position_sec / state.duration_sec).clamp(0.0, 1.0)
    } else {
        0.33
    };
    if frac > 0.005 {
        canvas.fill_rounded_rect(RectF::new(track_r.x, track_r.y, track_w * frac, 5.0), 2.5, RgbaColor::new(255, 255, 255, 0.85));
    }

    // Transport buttons row (`px-1 justify-between items-center`)
    let btn_cy = btn_row_y + btn_row_h * 0.5;
    let lyr_rect = RectF::new(rect.x + 4.0, btn_cy - 16.0, 32.0, 32.0);
    hit_map.push(lyr_rect, NotchHitAction::MediaToggleLyrics);
    let (lyr_bg, lyr_fg) = if state.show_lyrics {
        (RgbaColor::WHITE, RgbaColor::BLACK)
    } else {
        (RgbaColor::new(255, 255, 255, 0.08), RgbaColor::new(255, 255, 255, 0.70))
    };
    canvas.fill_circle(PointF::new(lyr_rect.center_x(), lyr_rect.center_y()), 16.0, lyr_bg);
    if state.show_lyrics {
        draw_lyrics_quote(canvas, lyr_rect.inset(8.0, 8.0), lyr_fg, 1.5);
    } else {
        draw_list_music(canvas, lyr_rect.inset(8.0, 8.0), lyr_fg, 1.5);
    }

    let cx = rect.center_x();
    let play_rect = RectF::new(cx - 22.0, btn_cy - 22.0, 44.0, 44.0);
    hit_map.push(play_rect, NotchHitAction::ToggleMediaPlay);
    if state.is_playing {
        draw_pause_bars(canvas, RectF::new(cx - 13.0, btn_cy - 13.0, 26.0, 26.0), RgbaColor::WHITE);
    } else {
        draw_play_triangle(canvas, RectF::new(cx - 13.0, btn_cy - 13.0, 26.0, 26.0), RgbaColor::WHITE);
    }

    // Prev & Next (`gap-6 = 24px`, 40x40 buttons -> center offset = 22 + 24 + 20 = 66px)
    let skip_col = RgbaColor::new(255, 255, 255, 0.60);
    let prev_btn_r = RectF::new(cx - 66.0 - 20.0, btn_cy - 20.0, 40.0, 40.0);
    let next_btn_r = RectF::new(cx + 66.0 - 20.0, btn_cy - 20.0, 40.0, 40.0);
    hit_map.push(prev_btn_r, NotchHitAction::MediaPrev);
    hit_map.push(next_btn_r, NotchHitAction::MediaNext);
    draw_skip_back(canvas, RectF::new(cx - 66.0 - 11.0, btn_cy - 11.0, 22.0, 22.0), skip_col);
    draw_skip_forward(canvas, RectF::new(cx + 66.0 - 11.0, btn_cy - 11.0, 22.0, 22.0), skip_col);

    // Right PiP toggle button (`32x32`)
    let pip_rect = RectF::new(rect.right() - 4.0 - 32.0, btn_cy - 16.0, 32.0, 32.0);
    hit_map.push(pip_rect, NotchHitAction::OpenMiniPlayer);
    canvas.fill_circle(PointF::new(pip_rect.center_x(), pip_rect.center_y()), 16.0, RgbaColor::new(255, 255, 255, 0.08));
    draw_pip_icon(canvas, pip_rect.inset(8.0, 8.0), RgbaColor::new(255, 255, 255, 0.70), 1.4);

    // Volume slider row (`px-0.5 gap-2 h-3.5`)
    let vol_cy = vol_y + vol_h * 0.5;
    draw_volume_icon(
        canvas,
        RectF::new(rect.x + 2.0, vol_cy - 6.75, 13.5, 13.5),
        RgbaColor::new(255, 255, 255, 0.45),
        1.3,
    );
    let vt_x = rect.x + 2.0 + 13.5 + 8.0;
    let vt_w = (rect.right() - 2.0 - vt_x).max(20.0);
    let vt_r = RectF::new(vt_x, vol_cy - 2.5, vt_w, 5.0);
    canvas.fill_rounded_rect(vt_r, 2.5, RgbaColor::new(255, 255, 255, 0.12));
    let vf = (state.volume_percent.min(100) as f32) / 100.0;
    if vf > 0.005 {
        canvas.fill_rounded_rect(RectF::new(vt_r.x, vt_r.y, vt_w * vf, 5.0), 2.5, RgbaColor::new(255, 255, 255, 0.75));
    }
}

fn paint_lyrics_column(canvas: &mut GfxCanvas<'_>, rect: RectF, state: &MediaTabState) {
    // Top bar (`py-1.5 pl-1.5 pr-2`, height 36px)
    let bar_y = rect.y + 6.0;
    let bar_h = 24.0;

    // Sync offset pill (`[- 0.0s +]`)
    let off_txt = if state.lyrics_offset_sec.abs() < 0.05 {
        "0.0s".to_string()
    } else if state.lyrics_offset_sec > 0.0 {
        format!("+{:.1}s", state.lyrics_offset_sec)
    } else {
        format!("{:.1}s", state.lyrics_offset_sec)
    };
    let off_pill = RectF::new(rect.x + 6.0, bar_y + 2.0, 68.0, 20.0);
    canvas.fill_rounded_rect(off_pill, 10.0, RgbaColor::new(255, 255, 255, 0.06));
    canvas.stroke_rounded_rect(off_pill.inset(0.5, 0.5), 9.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
    let mono_s = TextStyle {
        family: FontFamilyKind::Mono,
        size: 9.0,
        weight: 600,
        color: RgbaColor::new(255, 255, 255, 0.75),
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(off_pill.x + 4.0, off_pill.y, 14.0, 20.0), "-", mono_s);
    canvas.draw_text(RectF::new(off_pill.x + 18.0, off_pill.y, 32.0, 20.0), &off_txt, mono_s);
    canvas.draw_text(RectF::new(off_pill.right() - 18.0, off_pill.y, 14.0, 20.0), "+", mono_s);

    // Right cluster: [Provider pill] [Refresh 24x24] [Share 24x24]
    let share_r = RectF::new(rect.right() - 8.0 - 24.0, bar_y, 24.0, 24.0);
    let ref_r = RectF::new(share_r.x - 6.0 - 24.0, bar_y, 24.0, 24.0);
    for (r, is_share) in [(ref_r, false), (share_r, true)] {
        let c = PointF::new(r.center_x(), r.center_y());
        canvas.fill_circle(c, 12.0, RgbaColor::new(255, 255, 255, 0.06));
        canvas.stroke_circle(c, 11.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
        if is_share {
            draw_share_icon(canvas, r.inset(6.5, 6.5), RgbaColor::new(255, 255, 255, 0.75), 1.2);
        } else {
            draw_refresh_icon(canvas, r.inset(6.5, 6.5), RgbaColor::new(255, 255, 255, 0.75), 1.2);
        }
    }

    let badge_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 500,
        color: RgbaColor::new(255, 255, 255, 0.75),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let bw = canvas.measure_text(&state.lyrics_provider_badge, badge_style, 96.0).width.min(96.0);
    let prov_w = bw + 16.0 + 14.0;
    let prov_r = RectF::new(ref_r.x - 6.0 - prov_w, bar_y, prov_w, bar_h);
    canvas.fill_rounded_rect(prov_r, 12.0, RgbaColor::new(255, 255, 255, 0.06));
    canvas.stroke_rounded_rect(prov_r.inset(0.5, 0.5), 11.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
    canvas.draw_text_ellipsis(RectF::new(prov_r.x + 8.0, prov_r.y, bw + 2.0, bar_h), &state.lyrics_provider_badge, badge_style);
    draw_chevron_down(canvas, RectF::new(prov_r.right() - 16.0, prov_r.center_y() - 5.0, 10.0, 10.0), RgbaColor::new(255, 255, 255, 0.50), 1.3);

    // Lyrics list area (`px-2`, `py-6 space-y-3`) with active-line auto-center matching LyricsView.tsx
    let list_r = RectF::new(
        rect.x + 8.0,
        bar_y + bar_h + 6.0,
        (rect.w - 16.0).max(20.0),
        (rect.bottom() - (bar_y + bar_h + 6.0)).max(20.0),
    );
    let mut line_tops: Vec<(f32, f32)> = Vec::with_capacity(state.lyrics_lines.len());
    let mut cur_y = 24.0_f32; // py-6
    for idx in 0..state.lyrics_lines.len() {
        let is_active = state.active_lyric_index == Some(idx);
        let h = if is_active { 24.0 } else { 20.0 };
        line_tops.push((cur_y, h));
        cur_y += h + 12.0; // space-y-3
    }
    let scroll_y = if let Some(ai) = state.active_lyric_index.and_then(|i| line_tops.get(i)) {
        (ai.0 - list_r.h * 0.5 + ai.1 * 0.5).max(0.0)
    } else {
        0.0
    };

    canvas.push_clip_rect(list_r);
    for (idx, line) in state.lyrics_lines.iter().enumerate() {
        let (ly, row_h) = line_tops[idx];
        let y = list_r.y + ly - scroll_y;
        if y + row_h < list_r.y - 4.0 || y > list_r.bottom() + 4.0 {
            continue;
        }
        let is_active = state.active_lyric_index == Some(idx);
        let rel = ((y + row_h * 0.5) - list_r.y) / list_r.h.max(1.0);
        let mask_alpha = if rel < 0.14 {
            (rel / 0.14).clamp(0.0, 1.0)
        } else if rel > 0.72 {
            ((1.0 - rel) / 0.28).clamp(0.0, 1.0)
        } else {
            1.0
        };
        let base_a = if is_active { 1.0 } else { 0.30 };
        let style = TextStyle {
            family: FontFamilyKind::Sans,
            size: if is_active { 14.5 } else { 12.5 },
            weight: if is_active { 700 } else { 500 },
            color: RgbaColor::new(255, 255, 255, base_a * mask_alpha),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text_ellipsis(RectF::new(list_r.x + 4.0, y, list_r.w - 8.0, row_h), &line.text, style);
    }
    canvas.pop_clip();
}

fn paint_queue_column(canvas: &mut GfxCanvas<'_>, rect: RectF, state: &MediaTabState) {
    // Header (`PLAYING FROM`)
    draw_radio_icon(canvas, RectF::new(rect.x + 4.0, rect.y + 1.0, 13.0, 13.0), RgbaColor::new(255, 255, 255, 0.60), 1.3);
    let hdr_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: 700,
        color: RgbaColor::new(255, 255, 255, 0.50),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.05,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(rect.x + 23.0, rect.y, rect.w - 28.0, 16.0), "MUSIC APP", hdr_style);

    // Source App Row
    let app_y = rect.y + 24.0;
    let icon_r = RectF::new(rect.x + 8.0, app_y + 6.0, 32.0, 32.0);
    canvas.fill_rounded_rect(icon_r, 8.0, RgbaColor::new(29, 185, 84, 0.133));
    if let Some(logo) = &state.source_logo {
        let ir = icon_r.inset(4.0, 4.0);
        canvas.draw_bitmap_bgra(ir, logo.width, logo.height, &logo.bgra_premul, 1.0);
    } else {
        draw_music_icon(canvas, icon_r.inset(7.0, 7.0), RgbaColor::rgb(29, 185, 84), 1.6);
    }

    let name_style = TextStyle {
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
    let nw = canvas.measure_text(&state.source_app, name_style, 130.0).width;
    canvas.draw_text(RectF::new(icon_r.right() + 10.0, app_y + 6.0, nw + 4.0, 16.0), &state.source_app, name_style);
    let dot_col = if state.is_playing { RgbaColor::rgb(52, 211, 153) } else { RgbaColor::new(255, 255, 255, 0.40) };
    canvas.fill_circle(PointF::new(icon_r.right() + 10.0 + nw + 9.0, app_y + 14.0), 3.0, dot_col);

    let sub_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: 400,
        color: RgbaColor::new(255, 255, 255, 0.45),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(
        RectF::new(icon_r.right() + 10.0, app_y + 23.0, 140.0, 14.0),
        if state.is_playing { "Playing Audio" } else { "Connected" },
        sub_style,
    );

    let open_btn = RectF::new(rect.right() - 12.0 - 66.0, app_y + 9.0, 66.0, 26.0);
    canvas.fill_rounded_rect(open_btn, 8.0, RgbaColor::new(255, 255, 255, 0.10));
    canvas.stroke_rounded_rect(open_btn.inset(0.5, 0.5), 7.5, RgbaColor::new(255, 255, 255, 0.05), 1.0);
    let btn_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(open_btn.x + 10.0, open_btn.y, 34.0, open_btn.h), "Open", btn_style);
    draw_external_link_icon(canvas, RectF::new(open_btn.right() - 21.0, open_btn.center_y() - 5.5, 11.5, 11.5), RgbaColor::WHITE, 1.3);

    // History section (`space-y-2.5` = 10px + `pt-1` = 4px below 44px app row => +58px)
    if !state.queue_history.is_empty() {
        let hist_y = app_y + 58.0;
        let h_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: 9.5,
            weight: 700,
            color: RgbaColor::new(255, 255, 255, 0.40),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.05,
            no_wrap: true,
        };
        canvas.draw_text(RectF::new(rect.x + 18.0, hist_y, rect.w - 24.0, 14.0), "RECENTLY PLAYED", h_style);
        let mut ry = hist_y + 20.0;
        for (idx, item) in state.queue_history.iter().take(2).enumerate() {
            let thumb = RectF::new(rect.x + 8.0, ry + 6.0, 32.0, 32.0);
            if let Some(bmp) = &item.artwork {
                let c = canvas.push_clip_rounded_rect(thumb, 8.0);
                canvas.draw_bitmap_bgra(thumb, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
                if c {
                    canvas.pop_layer();
                }
            } else if let Some(logo) = &state.source_logo {
                canvas.fill_rounded_rect(thumb, 8.0, RgbaColor::new(29, 185, 84, 0.133));
                canvas.draw_bitmap_bgra(thumb.inset(4.0, 4.0), logo.width, logo.height, &logo.bgra_premul, 1.0);
            } else {
                canvas.fill_rounded_rect(thumb, 8.0, RgbaColor::new(38, 38, 38, 0.80));
                draw_music_icon(canvas, thumb.inset(9.0, 9.0), RgbaColor::new(255, 255, 255, 0.40), 1.4);
            }
            let t_s = TextStyle {
                family: FontFamilyKind::Sans,
                size: 12.0,
                weight: 500,
                color: RgbaColor::new(255, 255, 255, 0.90),
                align: TextAlign::Left,
                valign: VAlign::Center,
                tabular_nums: false,
                tracking_em: 0.0,
                no_wrap: true,
            };
            canvas.draw_text_ellipsis(RectF::new(thumb.right() + 10.0, ry + 6.0, rect.w - 92.0, 16.0), &item.title, t_s);
            canvas.draw_text_ellipsis(RectF::new(thumb.right() + 10.0, ry + 23.0, rect.w - 92.0, 14.0), &item.artist, sub_style);
            let idx_s = TextStyle {
                family: FontFamilyKind::Sans,
                size: 10.0,
                weight: 400,
                color: RgbaColor::new(255, 255, 255, 0.30),
                align: TextAlign::Right,
                valign: VAlign::Center,
                tabular_nums: true,
                tracking_em: 0.0,
                no_wrap: true,
            };
            canvas.draw_text(RectF::new(rect.right() - 36.0, ry + 14.0, 24.0, 16.0), &format!("#{}", idx + 1), idx_s);
            ry += 46.0;
        }
    }
}
