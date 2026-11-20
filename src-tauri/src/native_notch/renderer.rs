use crate::media_lyrics_store::{LyricsPayload, MediaPayload};
use crate::native_d2d::{BackdropStyle, D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign, TextStyle};
use crate::system_monitor::SystemMetrics;
use crate::widget_state::WidgetStateSnapshot;

use super::actions::QuickHardwareState;
use super::audio_sessions::NativeAudioSession;
use super::expanded::{draw_expanded_panel, ExpandedDrawContext, HitAction, HitRegion, TextInputTarget};
use super::geometry::{build_notch_path_geometry, NotchSurfaceMetrics};
use super::layout::NotchVariant;
use super::slots::draw_idle_slots;

pub struct NotchRenderInput<'a> {
    pub snap: &'a WidgetStateSnapshot, pub media: &'a MediaPayload, pub lyrics: &'a LyricsPayload,
    pub sys: &'a SystemMetrics, pub battery: Option<(bool, u8)>, pub hw: QuickHardwareState,
    pub audio_sessions: &'a [NativeAudioSession], pub variant: &'a NotchVariant,
    pub metrics: &'a NotchSurfaceMetrics, pub hover_pos: Option<(f32, f32)>,
    pub now_ms: u64, pub now_mins: u32, pub focused_input: Option<TextInputTarget>,
    pub input_buffer: &'a str, pub cursor_blink: bool, pub selected_note_id: Option<&'a str>,
    pub cam_active: bool, pub mic_active: bool,
}

pub fn render_notch(surface: &mut D2dCompositionSurface, input: &NotchRenderInput<'_>) -> Vec<HitRegion> {
    let app = &input.snap.appearance;
    let is_light = app.is_light_mode;
    let m = input.metrics;
    let box_rect = m.body_rect();
    let accent = Rgba::from_hex(&app.accent, 1.0).unwrap_or_else(|| Rgba::from_rgb8(56, 130, 246, 1.0));
    let is_translucent = app.theme_mode == "glass" || app.theme_mode == "clear" || app.opacity < 0.98 || app.blur > 1.0;

    let backdrop = if !is_translucent { BackdropStyle::Solid } else if app.theme_mode == "clear" || app.opacity < 0.66 { BackdropStyle::Clear } else { BackdropStyle::Glass };
    surface.set_backdrop_style(backdrop, if m.is_island { m.rb } else { 0.0 }, true);
    surface.begin_draw();

    if let Some(geom) = build_notch_path_geometry(surface.factory(), m) {
        if !is_translucent {
            if is_light {
                surface.fill_geometry(&geom, Rgba::from_rgb8(248, 248, 250, 1.0));
                surface.stroke_geometry(&geom, Rgba::rgba(0.0, 0.0, 0.0, 0.12), 1.0, None);
            } else {
                // Pure pitch black #000000 in solid dark mode with ZERO gradient and ZERO outer border
                surface.fill_geometry(&geom, Rgba::BLACK);
                if m.is_island {
                    surface.draw_line(box_rect.x + m.rt, 0.5, box_rect.x + box_rect.w - m.rt, 0.5, Rgba::rgba(1.0, 1.0, 1.0, 0.25), 1.0, false);
                }
            }
        } else {
            let op = app.opacity.clamp(0.15, 0.96);
            let stops = if is_light {
                [(0.0, Rgba::rgba(1.0, 1.0, 1.0, (op * 0.58).min(0.88))), (1.0, Rgba::rgba(0.92, 0.92, 0.95, (op * 0.54).min(0.88)))]
            } else {
                [(0.0, Rgba::from_rgb8(24, 24, 34, (op * 0.62).max(0.22))), (1.0, Rgba::from_rgb8(10, 10, 15, (op * 0.72).max(0.28)))]
            };
            surface.fill_linear_gradient_geometry(&geom, (0.0, 0.0), (0.0, m.total_h), &stops);
            let rim_y = if m.pos.is_bottom() { m.total_h - 0.5 } else { 0.5 };
            surface.draw_line(box_rect.x + m.re + m.rt, rim_y, box_rect.x + box_rect.w - m.rt, rim_y, Rgba::rgba(1.0, 1.0, 1.0, 0.28), 1.0, false);
            surface.stroke_geometry(&geom, Rgba::rgba(1.0, 1.0, 1.0, if is_light { 0.55 } else { 0.22 }), 1.0, None);
        }
    }

    let mut hits = Vec::new();
    match input.variant {
        NotchVariant::Compact => {
            let dot = Rgba::rgba(if is_light { 0.0 } else { 1.0 }, if is_light { 0.0 } else { 1.0 }, if is_light { 0.0 } else { 1.0 }, 0.28);
            surface.draw_rounded_rect(box_rect.inset(12.0, 2.5), 1.5, Some(dot), None);
        }
        NotchVariant::Idle => {
            draw_idle_slots(surface, box_rect, input.snap, input.sys, input.battery, input.cam_active, input.mic_active, is_light);
        }
        NotchVariant::Media => draw_media_idle(surface, box_rect, input, is_light, accent, &mut hits),
        NotchVariant::LyricsIdle => draw_lyrics_idle(surface, box_rect, input, is_light, accent, &mut hits),
        NotchVariant::Expanded(active_tab) => {
            // Ambient album art glow ONLY when expanded AND active_tab == "media_expanded"
            if active_tab == "media_expanded" && !input.media.title.trim().is_empty() {
                if let Some(thumb) = input.media.thumbnail.as_deref().filter(|s| !s.is_empty()) {
                    let key = format!("media:{}:{}", input.media.title, input.media.artist);
                    surface.push_rounded_clip(box_rect, m.rb);
                    if let Some(dom) = surface.draw_cached_image_rounded(&key, thumb, RectF::new(-100.0, -100.0, 1.0, 1.0), 0.0) {
                        surface.fill_radial_glow(box_rect.x + box_rect.w * 0.26, box_rect.y + box_rect.h * 0.45, box_rect.w * 0.55, box_rect.h * 0.80, dom.with_alpha(0.32), Rgba::TRANSPARENT);
                    }
                    surface.pop_clip();
                }
            }
            let ctx = ExpandedDrawContext {
                box_rect, active_tab: active_tab.as_str(), available_tabs: &input.snap.tabs.enabled_tabs,
                snap: input.snap, media: input.media, lyrics: input.lyrics, sys: input.sys,
                battery: input.battery, hw: input.hw, audio_sessions: input.audio_sessions,
                hover_pos: input.hover_pos, now_ms: input.now_ms, now_mins: input.now_mins,
                focused_input: input.focused_input, input_buffer: input.input_buffer,
                cursor_blink: input.cursor_blink, selected_note_id: input.selected_note_id,
                accent, is_light, scale: match app.font_size.as_str() { "small" => 0.94, "large" => 1.08, _ => 1.0 },
            };
            hits = draw_expanded_panel(surface, &ctx);
        }
    }

    let _ = surface.end_draw();
    hits
}

fn draw_idle_thumb(surface: &mut D2dCompositionSurface, media: &MediaPayload, rect: RectF, radius: f32) {
    let key = format!("media:{}:{}", media.title, media.artist);
    if !media.thumbnail.as_deref().filter(|s| !s.is_empty()).is_some_and(|t| surface.draw_cached_image_rounded(&key, t, rect, radius).is_some()) {
        surface.draw_rounded_rect(rect, radius, Some(Rgba::from_rgb8(38, 38, 42, 0.9)), Some((Rgba::rgba(1.0, 1.0, 1.0, 0.1), 1.0)));
        surface.draw_lucide_icon(LucideIcon::Music2, rect.inset(7.0, 7.0), Rgba::WHITE.with_alpha(0.5), 2.0);
    }
}

fn draw_media_idle(
    surface: &mut D2dCompositionSurface, box_rect: RectF, input: &NotchRenderInput<'_>,
    is_light: bool, accent: Rgba, hits: &mut Vec<HitRegion>,
) {
    let compact = input.snap.appearance.idle_size == "compact";
    let art_sz = if compact { 26.0 } else { 32.0 };
    let art_rect = RectF::new(box_rect.x + 12.0, box_rect.y + (box_rect.h - art_sz) * 0.5, art_sz, art_sz);
    draw_idle_thumb(surface, input.media, art_rect, if compact { 7.0 } else { 9.0 });

    let tx = art_rect.x + art_sz + 10.0;
    let tw = (box_rect.x + box_rect.w - 44.0 - tx).max(40.0);
    let fg = if is_light { Rgba::from_rgb8(29, 29, 31, 1.0) } else { Rgba::WHITE };
    let sub = if is_light { Rgba::from_rgb8(82, 82, 91, 1.0) } else { Rgba::WHITE.with_alpha(0.55) };
    surface.draw_text(&input.media.title, RectF::new(tx, box_rect.y + 6.0, tw, 18.0), &TextStyle { font_family: "Segoe UI", font_size: 13.0, bold: true, color: fg, align: TextAlign::Left, ellipsis: true });
    surface.draw_text(&input.media.artist, RectF::new(tx, box_rect.y + 24.0, tw, 15.0), &TextStyle { font_family: "Segoe UI", font_size: 10.5, bold: false, color: sub, align: TextAlign::Left, ellipsis: true });

    let eq_rect = RectF::new(box_rect.x + box_rect.w - 36.0, box_rect.y + (box_rect.h - 24.0) * 0.5, 24.0, 24.0);
    draw_eq_bars(surface, eq_rect, input.media.is_playing, input.now_ms, accent);
    hits.push(HitRegion { rect: eq_rect, action: HitAction::MediaAction("toggle"), is_slider: false });
}

fn draw_lyrics_idle(
    surface: &mut D2dCompositionSurface, box_rect: RectF, input: &NotchRenderInput<'_>,
    is_light: bool, accent: Rgba, hits: &mut Vec<HitRegion>,
) {
    let art_rect = RectF::new(box_rect.x + 12.0, box_rect.y + (box_rect.h - 30.0) * 0.5, 30.0, 30.0);
    draw_idle_thumb(surface, input.media, art_rect, 8.0);
    let pos = input.media.position + input.lyrics.offset;
    let line = input.lyrics.lines.iter().rfind(|l| l.time <= pos).map(|l| l.text.as_str()).filter(|s| !s.is_empty()).unwrap_or(&input.media.title);
    let fg = if is_light { Rgba::from_rgb8(29, 29, 31, 1.0) } else { Rgba::WHITE };
    surface.draw_text(line, RectF::new(art_rect.x + 38.0, box_rect.y + 4.0, (box_rect.w - 94.0).max(40.0), box_rect.h - 8.0), &TextStyle { font_family: "Segoe UI", font_size: 12.5, bold: true, color: fg, align: TextAlign::Left, ellipsis: true });
    let eq_rect = RectF::new(box_rect.x + box_rect.w - 36.0, box_rect.y + (box_rect.h - 24.0) * 0.5, 24.0, 24.0);
    draw_eq_bars(surface, eq_rect, input.media.is_playing, input.now_ms, accent);
    hits.push(HitRegion { rect: eq_rect, action: HitAction::MediaAction("toggle"), is_slider: false });
}

fn draw_eq_bars(surface: &D2dCompositionSurface, rect: RectF, playing: bool, now_ms: u64, accent: Rgba) {
    if !playing {
        surface.draw_lucide_icon(LucideIcon::Play, rect.inset(5.5, 5.5), Rgba::WHITE.with_alpha(0.8), 2.0);
        return;
    }
    let t = (now_ms as f32) / 140.0;
    for i in 0..4 {
        let h = 4.0 + (((t + i as f32 * 1.15).sin() * 0.5 + 0.5) * 10.0);
        surface.draw_rounded_rect(RectF::new(rect.x + 3.0 + i as f32 * 5.0, rect.y + (rect.h - h) * 0.5, 2.5, h), 1.25, Some(accent), None);
    }
}
