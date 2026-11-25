pub mod background;
pub mod bar_mode;
pub mod card_mode;
pub mod toolbar;

use crate::icons::draw_music_icon;
use crate::model::{MiniPlayerMode, MiniPlayerState, MiniPlayerTheme};
use crate::renderer::background::paint_miniplayer_background;
use crate::renderer::bar_mode::paint_bar_mode;
use crate::renderer::card_mode::paint_card_mode;
use gili_core::color::RgbaColor;
use gili_native_gfx::{GfxCanvas, PointF, RectF};

const ACCENT_BLUE: RgbaColor = RgbaColor::rgb(59, 157, 248);
const EQ_BAR_HEIGHTS: [f32; 5] = [13.0, 19.0, 22.0, 17.0, 12.0];
const EQ_BAR_DURATIONS: [f32; 5] = [0.68, 0.54, 0.78, 0.61, 0.72];
const EQ_BAR_DELAYS: [f32; 5] = [0.0, 0.16, 0.07, 0.24, 0.11];

#[derive(Debug, Clone, PartialEq)]
pub enum MiniPlayerHitAction {
    ToolbarDrag,
    SetMode(MiniPlayerMode),
    CycleProvider,
    RefreshLyrics,
    OffsetDelta(f64),
    OffsetReset,
    ShareLyrics,
    TogglePin,
    ReturnToNotch,
    ProgressSeek(RectF),
    SeekToSec(f64),
}

#[derive(Debug, Clone)]
pub struct MiniPlayerHitEntry {
    pub rect: RectF,
    pub action: MiniPlayerHitAction,
}

#[derive(Debug, Clone, Default)]
pub struct MiniPlayerHitMap {
    pub shell_rect: RectF,
    pub shell_radius: f32,
    pub lyrics_base_scroll_y: f32,
    pub lyrics_min_scroll_y: f32,
    pub entries: Vec<MiniPlayerHitEntry>,
}

impl MiniPlayerHitMap {
    pub fn push(&mut self, rect: RectF, action: MiniPlayerHitAction) {
        self.entries.push(MiniPlayerHitEntry { rect, action });
    }

    /// Topmost hit wins (entries added later take priority over underlying drag strip).
    pub fn hit_test(&self, x: f32, y: f32) -> Option<MiniPlayerHitAction> {
        for entry in self.entries.iter().rev() {
            let r = entry.rect;
            if x >= r.x && x <= r.right() && y >= r.y && y <= r.bottom() {
                return Some(entry.action.clone());
            }
        }
        None
    }

    pub fn is_in_shell(&self, x: f32, y: f32) -> bool {
        let r = self.shell_rect;
        if x < r.x || x > r.right() || y < r.y || y > r.bottom() {
            return false;
        }
        let rad = self.shell_radius.min(r.w * 0.5).min(r.h * 0.5);
        let dx = if x < r.x + rad {
            r.x + rad - x
        } else if x > r.right() - rad {
            x - (r.right() - rad)
        } else {
            0.0
        };
        let dy = if y < r.y + rad {
            r.y + rad - y
        } else if y > r.bottom() - rad {
            y - (r.bottom() - rad)
        } else {
            0.0
        };
        dx * dx + dy * dy <= rad * rad
    }
}

/// Computes the shell outer rect inside the canvas (anchored bottom-right or bottom-left).
pub fn compute_shell_rect(canvas_w: f32, canvas_h: f32, state: &MiniPlayerState) -> (RectF, f32) {
    let (sw, sh, rad) = state.effective_shell_size();
    let w = sw.min(canvas_w);
    let h = sh.min(canvas_h);
    let x = if state.is_anchored_right {
        (canvas_w - w).max(0.0)
    } else {
        0.0
    };
    let y = (canvas_h - h).max(0.0);
    (RectF::new(x, y, w, h), rad)
}

/// Paints the full MiniPlayer onto `canvas` (transparent backdrop by default for DComp,
/// or pass `backdrop: Some(RgbaColor::BLACK)` for parity snapshots) and returns the live hit map.
pub fn paint_miniplayer(
    canvas: &mut GfxCanvas<'_>,
    canvas_w: f32,
    canvas_h: f32,
    state: &MiniPlayerState,
    backdrop: Option<RgbaColor>,
) -> MiniPlayerHitMap {
    canvas.clear(backdrop.unwrap_or(RgbaColor::TRANSPARENT));

    let (shell, radius) = compute_shell_rect(canvas_w, canvas_h, state);
    let mut hits = MiniPlayerHitMap {
        shell_rect: shell,
        shell_radius: radius,
        entries: Vec::new(),
        lyrics_base_scroll_y: 0.0,
        lyrics_min_scroll_y: 0.0,
    };

    let effective_opacity = (state.root_opacity
        * if state.is_faded {
            state.fade_opacity
        } else {
            1.0
        })
    .clamp(0.0, 1.0);
    if effective_opacity < 0.005 {
        return hits;
    }

    let need_opacity_layer = effective_opacity < 0.995;
    if need_opacity_layer {
        canvas.push_layer_opacity(RectF::new(0.0, 0.0, canvas_w, canvas_h), effective_opacity);
    }

    let anchor = PointF::new(
        if state.is_anchored_right { canvas_w } else { 0.0 },
        canvas_h,
    );
    let need_translate = state.root_offset_y.abs() > 0.05;
    let need_scale = (state.root_scale - 1.0).abs() > 0.002;
    if need_translate {
        canvas.push_translate(0.0, state.root_offset_y);
    }
    if need_scale {
        canvas.push_scale(state.root_scale, anchor);
    }

    // CSS `box-border` with `1px` border: inner content & background sit 1px inside `shell`
    let inner = shell.inset(1.0, 1.0);
    let inner_radius = (radius - 1.0).max(0.0);

    paint_miniplayer_background(canvas, inner, inner_radius, state);

    let mode_clipped = canvas.push_clip_rounded_rect(inner, inner_radius);
    match state.mode {
        MiniPlayerMode::Bar => paint_bar_mode(canvas, inner, state, &mut hits),
        MiniPlayerMode::Card => paint_card_mode(canvas, inner, state, &mut hits),
    }
    if mode_clipped {
        canvas.pop_layer();
    }

    // Outer 1px crisp border (matches Tailwind `border-white/[0.09]` solid / `border-white/[0.16]` liquid)
    let border_alpha = match state.theme {
        MiniPlayerTheme::Solid => 0.09,
        MiniPlayerTheme::Liquid => 0.16,
    };
    canvas.stroke_rounded_rect(
        shell.inset(0.5, 0.5),
        (radius - 0.5).max(0.0),
        RgbaColor::WHITE.with_alpha(border_alpha),
        1.0,
    );

    if need_scale {
        canvas.pop_transform();
    }
    if need_translate {
        canvas.pop_transform();
    }
    if need_opacity_layer {
        canvas.pop_layer();
    }

    hits
}

pub(crate) fn paint_album_art(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    radius: f32,
    state: &MiniPlayerState,
) {
    let inner = rect.inset(1.0, 1.0);
    let inner_r = (radius - 1.0).max(0.0);
    let clipped = canvas.push_clip_rounded_rect(inner, inner_r);

    if let Some(ref bmp) = state.cover_bitmap {
        canvas.draw_bitmap_bgra(inner, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
    } else if state.media.has_track() {
        // Matches MediaThumbnail fallback: bg-neutral-800/80 (#262626 @ 0.80) + Music size=20 text-sky-400 (#38BDF8)
        canvas.fill_rect(inner, RgbaColor::new(38, 38, 38, 0.80));
        draw_music_icon(
            canvas,
            inner.center_x(),
            inner.center_y(),
            20.0,
            RgbaColor::rgb(56, 189, 248),
        );
    } else {
        canvas.fill_rect(inner, RgbaColor::WHITE.with_alpha(0.05));
        draw_music_icon(
            canvas,
            inner.center_x(),
            inner.center_y(),
            20.0,
            RgbaColor::WHITE.with_alpha(0.40),
        );
    }

    if clipped {
        canvas.pop_layer();
    }

    canvas.stroke_rounded_rect(
        rect.inset(0.5, 0.5),
        (radius - 0.5).max(0.0),
        RgbaColor::WHITE.with_alpha(0.10),
        1.0,
    );
}

pub(crate) fn paint_equalizer(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    is_playing: bool,
    phase_sec: f32,
) {
    let bar_w = 2.8_f32;
    let gap = (rect.w - bar_w * 5.0) / 4.0;
    for i in 0..5 {
        let base_h = EQ_BAR_HEIGHTS[i];
        let scale_y = if is_playing {
            let t = ((phase_sec + EQ_BAR_DELAYS[i]) / EQ_BAR_DURATIONS[i]) * std::f32::consts::TAU;
            0.28 + 0.72 * (0.5 - 0.5 * t.cos())
        } else {
            0.24
        };
        let h = base_h * scale_y;
        let x = rect.x + i as f32 * (bar_w + gap);
        let y = rect.center_y() - h * 0.5;
        let r = (bar_w * 0.5 * scale_y.sqrt()).clamp(0.4, bar_w * 0.5);
        canvas.fill_rounded_rect(RectF::new(x, y, bar_w, h), r, ACCENT_BLUE);
    }
}

pub(crate) fn paint_progress_bar(
    canvas: &mut GfxCanvas<'_>,
    hit_rect: RectF,
    state: &MiniPlayerState,
    hits: &mut MiniPlayerHitMap,
) {
    let duration = state.media.duration_sec;
    let effective_pos = state.scrub_position_sec.unwrap_or(state.media.position_sec);
    let ratio = if duration > 0.0 {
        (effective_pos / duration).clamp(0.0, 1.0) as f32
    } else {
        0.0
    };
    let can_seek = state.media.has_track() && duration > 0.0 && state.media.can_seek;
    let interacting = (state.progress_hover || state.scrub_position_sec.is_some()) && can_seek;

    let track_h = if interacting { 4.5 } else { 3.0 };
    let track_y = if interacting {
        hit_rect.center_y() - track_h * 0.5
    } else {
        // Snap 3px idle track onto integer pixel rows matching Chromium's flex items-center rounding
        (hit_rect.center_y() - track_h * 0.5).ceil()
    };
    let track = RectF::new(hit_rect.x, track_y, hit_rect.w, track_h);
    let r = track_h * 0.5;
    canvas.fill_rounded_rect(track, r, RgbaColor::WHITE.with_alpha(0.20));

    let fill_w = track.w * ratio;
    if fill_w > 0.25 {
        let clipped = canvas.push_clip_rounded_rect(track, r);
        canvas.fill_rect(RectF::new(track.x, track.y, fill_w, track.h), RgbaColor::WHITE);
        if clipped {
            canvas.pop_layer();
        }
    }

    if interacting {
        let thumb_cx = track.x + fill_w;
        let thumb_cy = track.center_y();
        canvas.fill_circle(PointF::new(thumb_cx, thumb_cy), 6.0, RgbaColor::new(0, 0, 0, 0.28));
        canvas.fill_circle(PointF::new(thumb_cx, thumb_cy), 5.0, RgbaColor::WHITE);
    }

    if can_seek {
        hits.push(hit_rect, MiniPlayerHitAction::ProgressSeek(track));
    }
}
