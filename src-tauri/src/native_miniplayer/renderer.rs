use crate::media_lyrics_store::{LyricsPayload, MediaPayload};
use crate::native_d2d::{BackdropStyle, D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign, TextStyle};

use super::layout::{
    card_transport_rects, find_active_lyric_index, resolve_bar_lyrics, seek_bar_rect, surface_size,
    toolbar_row_rect, BASE_LYRICS_OFFSET, MiniHitAction, MiniHitRegion, MiniPlayerMode,
};

pub struct MiniRenderInput<'a> {
    pub media: &'a MediaPayload, pub lyrics: &'a LyricsPayload, pub mode: MiniPlayerMode,
    pub show_toolbar: bool, pub is_pinned: bool, pub is_glass: bool, pub is_en: bool,
    pub provider_label: &'a str, pub live_pos: f64, pub card_scroll_offset: isize,
    pub hover_pos: Option<(f32, f32)>, pub now_ms: u64,
}

fn hov(hover: Option<(f32, f32)>, r: RectF) -> bool { hover.is_some_and(|(x, y)| r.contains(x, y)) }

fn ts(size: f32, bold: bool, color: Rgba, align: TextAlign, ellipsis: bool) -> TextStyle<'static> {
    TextStyle { font_family: "Segoe UI", font_size: size, bold, color, align, ellipsis }
}

pub fn render_miniplayer(surface: &mut D2dCompositionSurface, input: &MiniRenderInput<'_>) -> Vec<MiniHitRegion> {
    let (w, h, rad) = surface_size(input.mode, input.show_toolbar);
    let box_rect = RectF::new(0.0, 0.0, w, h);
    surface.set_backdrop_style(if input.is_glass { BackdropStyle::Glass } else { BackdropStyle::Solid }, rad, true);
    surface.begin_draw();
    let base = if input.is_glass { Rgba::from_rgb8(10, 10, 14, 0.72) } else { Rgba::from_rgb8(5, 5, 8, 0.96) };
    surface.draw_rounded_rect(box_rect.inset(0.5, 0.5), rad, Some(base), Some((Rgba::WHITE.with_alpha(if input.is_glass { 0.16 } else { 0.10 }), 1.0)));

    let has_media = !input.media.title.trim().is_empty() || !input.media.artist.trim().is_empty();
    let art_key = format!("mini:{}:{}", input.media.title, input.media.artist);
    let (art_sz, art_rad) = if input.mode == MiniPlayerMode::Card { (60.0, 13.0) } else { (56.0, 12.0) };
    let top_y = if input.show_toolbar { 48.0 } else { 14.0 };
    let art_rect = RectF::new(16.0, top_y, art_sz, art_sz);

    surface.push_rounded_clip(box_rect, rad);
    let accent = if has_media { input.media.thumbnail.as_deref().filter(|s| !s.is_empty()).and_then(|t| surface.draw_cached_image_rounded(&art_key, t, art_rect, art_rad)) } else { None };
    if let Some(dom) = accent { surface.fill_radial_glow(w * 0.25, h * 0.15, w * 0.72, h * 0.85, dom.with_alpha(0.30), Rgba::TRANSPARENT); }
    surface.draw_line(rad, 1.0, w - rad, 1.0, Rgba::WHITE.with_alpha(0.18), 1.0, false);
    if accent.is_none() {
        surface.draw_rounded_rect(art_rect, art_rad, Some(Rgba::WHITE.with_alpha(0.06)), None);
        surface.draw_lucide_icon(LucideIcon::Music2, art_rect.inset(16.0, 16.0), Rgba::WHITE.with_alpha(0.40), 1.8);
    } else if let Some(t) = input.media.thumbnail.as_deref().filter(|s| !s.is_empty()) {
        let _ = surface.draw_cached_image_rounded(&art_key, t, art_rect, art_rad);
    }
    surface.draw_rounded_rect(art_rect, art_rad, None, Some((Rgba::WHITE.with_alpha(0.12), 1.0)));

    let mut hits = Vec::new();
    if input.show_toolbar { draw_toolbar(surface, input, w, &mut hits); }
    match input.mode {
        MiniPlayerMode::Bar => draw_bar_body(surface, input, w, top_y),
        MiniPlayerMode::Card => draw_card_body(surface, input, w, h, top_y, &mut hits),
    }
    draw_seek_bar(surface, input, w, h, &mut hits);
    surface.pop_clip();
    let _ = surface.end_draw();
    hits
}

fn draw_toolbar(surface: &D2dCompositionSurface, input: &MiniRenderInput<'_>, w: f32, hits: &mut Vec<MiniHitRegion>) {
    let tb = toolbar_row_rect(w);
    let sw = RectF::new(tb.x, tb.y + 2.0, 62.0, 32.0);
    surface.draw_rounded_rect(sw, 11.0, Some(Rgba::WHITE.with_alpha(0.10)), None);
    let (bar_b, card_b) = (RectF::new(sw.x + 2.0, sw.y + 2.0, 28.0, 28.0), RectF::new(sw.x + 32.0, sw.y + 2.0, 28.0, 28.0));
    surface.draw_rounded_rect(if input.mode == MiniPlayerMode::Bar { bar_b } else { card_b }, 9.0, Some(Rgba::WHITE.with_alpha(0.25)), None);
    surface.draw_rounded_rect(RectF::new(bar_b.x + 6.0, bar_b.y + 9.5, 16.0, 9.0), 3.0, None, Some((Rgba::WHITE, 1.5)));
    surface.draw_line(bar_b.x + 10.0, bar_b.y + 14.0, bar_b.x + 18.0, bar_b.y + 14.0, Rgba::WHITE, 1.5, true);
    surface.draw_rounded_rect(RectF::new(card_b.x + 8.0, card_b.y + 5.5, 12.0, 17.0), 3.0, None, Some((Rgba::WHITE.with_alpha(0.85), 1.5)));
    surface.draw_line(card_b.x + 11.0, card_b.y + 11.5, card_b.x + 17.0, card_b.y + 11.5, Rgba::WHITE.with_alpha(0.85), 1.3, true);
    surface.draw_line(card_b.x + 11.0, card_b.y + 15.5, card_b.x + 17.0, card_b.y + 15.5, Rgba::WHITE.with_alpha(0.85), 1.3, true);
    hits.push(MiniHitRegion { rect: bar_b, action: MiniHitAction::SetMode(MiniPlayerMode::Bar), is_slider: false });
    hits.push(MiniHitRegion { rect: card_b, action: MiniHitAction::SetMode(MiniPlayerMode::Card), is_slider: false });

    let mut tx = sw.x + sw.w + 6.0;
    let play_ic = if input.media.is_playing { LucideIcon::Pause } else { LucideIcon::Play };
    for (ic, act) in [(LucideIcon::SkipBack, MiniHitAction::MediaPrev), (play_ic, MiniHitAction::MediaToggle), (LucideIcon::SkipForward, MiniHitAction::MediaNext)] {
        let r = RectF::new(tx, tb.y + 5.0, 26.0, 26.0);
        if hov(input.hover_pos, r) { surface.draw_rounded_rect(r, 8.0, Some(Rgba::WHITE.with_alpha(0.15)), None); }
        surface.draw_lucide_icon(ic, r.inset(6.0, 6.0), Rgba::WHITE.with_alpha(0.88), 1.8);
        hits.push(MiniHitRegion { rect: r, action: act, is_slider: false });
        tx += 26.0;
    }

    let mut rx = tb.x + tb.w;
    for (ic, act, active) in [(LucideIcon::ChevronUp, MiniHitAction::ReturnToNotch, false), (LucideIcon::Pin, MiniHitAction::TogglePin, input.is_pinned), (LucideIcon::Share2, MiniHitAction::ShareLyrics, false)] {
        rx -= 26.0;
        let r = RectF::new(rx, tb.y + 5.0, 26.0, 26.0);
        let bg = if active { Some(Rgba::WHITE.with_alpha(0.22)) } else if hov(input.hover_pos, r) { Some(Rgba::WHITE.with_alpha(0.14)) } else { None };
        surface.draw_rounded_rect(r, 8.0, bg, None);
        surface.draw_lucide_icon(ic, r.inset(6.0, 6.0), if active { Rgba::from_hex("#3B9DF8", 1.0).unwrap() } else { Rgba::WHITE.with_alpha(0.80) }, 1.8);
        hits.push(MiniHitRegion { rect: r, action: act, is_slider: false });
    }
    rx -= 74.0;
    let off_r = RectF::new(rx, tb.y + 5.0, 70.0, 26.0);
    surface.draw_rounded_rect(off_r, 13.0, Some(Rgba::WHITE.with_alpha(0.06)), Some((Rgba::WHITE.with_alpha(0.14), 1.0)));
    let off_lbl = if input.lyrics.offset.abs() < 0.05 { "0.0s".into() } else { format!("{:+.1}s", input.lyrics.offset) };
    surface.draw_text("-", RectF::new(off_r.x, off_r.y, 18.0, 26.0), &ts(12.0, true, Rgba::WHITE.with_alpha(0.7), TextAlign::Center, false));
    surface.draw_text(&off_lbl, RectF::new(off_r.x + 17.0, off_r.y, 36.0, 26.0), &ts(10.5, true, Rgba::WHITE.with_alpha(0.9), TextAlign::Center, false));
    surface.draw_text("+", RectF::new(off_r.x + 52.0, off_r.y, 18.0, 26.0), &ts(12.0, true, Rgba::WHITE.with_alpha(0.7), TextAlign::Center, false));
    hits.push(MiniHitRegion { rect: RectF::new(off_r.x, off_r.y, 18.0, 26.0), action: MiniHitAction::OffsetDelta(-0.2), is_slider: false });
    hits.push(MiniHitRegion { rect: RectF::new(off_r.x + 18.0, off_r.y, 34.0, 26.0), action: MiniHitAction::OffsetReset, is_slider: false });
    hits.push(MiniHitRegion { rect: RectF::new(off_r.x + 52.0, off_r.y, 18.0, 26.0), action: MiniHitAction::OffsetDelta(0.2), is_slider: false });

    rx -= 28.0;
    let ref_r = RectF::new(rx, tb.y + 5.0, 24.0, 26.0);
    if hov(input.hover_pos, ref_r) { surface.draw_rounded_rect(ref_r, 8.0, Some(Rgba::WHITE.with_alpha(0.14)), None); }
    surface.draw_lucide_icon(LucideIcon::RotateCw, ref_r.inset(5.5, 6.5), Rgba::WHITE.with_alpha(0.8), 1.8);
    hits.push(MiniHitRegion { rect: ref_r, action: MiniHitAction::RefreshLyrics, is_slider: false });

    let prov_w = (rx - tx - 8.0).clamp(54.0, 82.0);
    let prov_r = RectF::new(rx - prov_w - 4.0, tb.y + 5.0, prov_w, 26.0);
    if prov_r.x >= tx {
        surface.draw_rounded_rect(prov_r, 13.0, Some(Rgba::WHITE.with_alpha(0.10)), Some((Rgba::WHITE.with_alpha(0.15), 1.0)));
        surface.draw_text(&format!("Src: {}", input.provider_label), prov_r.inset(6.0, 0.0), &ts(10.5, true, Rgba::WHITE.with_alpha(0.9), TextAlign::Center, true));
        hits.push(MiniHitRegion { rect: prov_r, action: MiniHitAction::CycleProvider, is_slider: false });
    }
}

fn draw_bar_body(surface: &D2dCompositionSurface, input: &MiniRenderInput<'_>, w: f32, top_y: f32) {
    let text_w = (w - 130.0).max(80.0);
    let hdr = if input.media.title.trim().is_empty() { "Gili Mini Player".into() }
        else { format!("{} · {}", input.media.title.trim(), if input.media.artist.trim().is_empty() { "Unknown" } else { input.media.artist.trim() }) };
    surface.draw_text(&hdr, RectF::new(84.0, top_y, text_w, 16.0), &ts(11.5, false, Rgba::WHITE.with_alpha(0.60), TextAlign::Left, true));
    let slot = resolve_bar_lyrics(input.media, input.lyrics, input.live_pos, input.is_en);
    surface.draw_text(&slot.active, RectF::new(84.0, top_y + 18.0, text_w, 20.0), &ts(14.5, true, Rgba::WHITE, TextAlign::Left, true));
    surface.draw_text(&slot.context, RectF::new(84.0, top_y + 39.0, text_w, 16.0), &ts(12.0, false, Rgba::WHITE.with_alpha(0.45), TextAlign::Left, true));
    draw_equalizer_5(surface, w - 36.0, top_y + 17.0, input.media.is_playing, input.now_ms);
}

fn draw_card_body(surface: &D2dCompositionSurface, input: &MiniRenderInput<'_>, w: f32, h: f32, top_y: f32, hits: &mut Vec<MiniHitRegion>) {
    let tw = (w - 138.0).max(60.0);
    let title = if input.media.title.trim().is_empty() { "Gili Mini Player" } else { input.media.title.trim() };
    let artist = if input.media.artist.trim().is_empty() { if input.is_en { "No active media" } else { "Belum ada media" } } else { input.media.artist.trim() };
    surface.draw_text(title, RectF::new(90.0, top_y + 8.0, tw, 20.0), &ts(15.0, true, Rgba::WHITE, TextAlign::Left, true));
    surface.draw_text(artist, RectF::new(90.0, top_y + 30.0, tw, 17.0), &ts(12.0, false, Rgba::WHITE.with_alpha(0.60), TextAlign::Left, true));
    draw_equalizer_5(surface, w - 38.0, top_y + 19.0, input.media.is_playing, input.now_ms);

    let vp = RectF::new(18.0, top_y + 68.0, w - 36.0, (h - 52.0 - (top_y + 68.0)).max(60.0));
    if input.lyrics.synced && !input.lyrics.lines.is_empty() {
        let auto_idx = find_active_lyric_index(&input.lyrics.lines, input.live_pos + input.lyrics.offset + BASE_LYRICS_OFFSET).unwrap_or(0);
        let center_idx = (auto_idx as isize + input.card_scroll_offset).clamp(0, input.lyrics.lines.len() as isize - 1) as usize;
        let start = center_idx.saturating_sub(2);
        let row_h = vp.h / 5.0;
        for (slot_i, idx) in (start..(start + 5).min(input.lyrics.lines.len())).enumerate() {
            let dist = idx.abs_diff(auto_idx);
            let alpha = match dist { 0 => 1.0, 1 => 0.55, 2 => 0.30, _ => 0.16 };
            let r = RectF::new(vp.x, vp.y + slot_i as f32 * row_h, vp.w, row_h);
            let txt = if input.lyrics.lines[idx].text.trim().is_empty() { "♪ •••" } else { input.lyrics.lines[idx].text.trim() };
            surface.draw_text(txt, r, &ts(if dist == 0 { 15.5 } else { 13.0 }, dist == 0, Rgba::WHITE.with_alpha(alpha), TextAlign::Center, true));
            hits.push(MiniHitRegion { rect: r, action: MiniHitAction::SeekToSec(input.lyrics.lines[idx].time), is_slider: false });
        }
    } else {
        let msg = resolve_bar_lyrics(input.media, input.lyrics, input.live_pos, input.is_en);
        surface.draw_text(&msg.active, RectF::new(vp.x, vp.y + vp.h * 0.35, vp.w, 22.0), &ts(14.5, true, Rgba::WHITE.with_alpha(0.85), TextAlign::Center, true));
        surface.draw_text(&msg.context, RectF::new(vp.x, vp.y + vp.h * 0.52, vp.w, 18.0), &ts(12.0, false, Rgba::WHITE.with_alpha(0.55), TextAlign::Center, true));
    }
    let play_ic = if input.media.is_playing { LucideIcon::Pause } else { LucideIcon::Play };
    for (r, (ic, act)) in card_transport_rects(w, h).into_iter().zip([(LucideIcon::SkipBack, MiniHitAction::MediaPrev), (play_ic, MiniHitAction::MediaToggle), (LucideIcon::SkipForward, MiniHitAction::MediaNext)]) {
        if hov(input.hover_pos, r) { surface.draw_ellipse(r.x + r.w * 0.5, r.y + r.h * 0.5, r.w * 0.5, r.h * 0.5, Some(Rgba::WHITE.with_alpha(0.14)), None); }
        surface.draw_lucide_icon(ic, r.inset(6.0, 6.0), Rgba::WHITE.with_alpha(0.90), 1.9);
        hits.push(MiniHitRegion { rect: r, action: act, is_slider: false });
    }
}

fn draw_equalizer_5(surface: &D2dCompositionSurface, x: f32, y: f32, playing: bool, now_ms: u64) {
    let (blue, t) = (Rgba::from_hex("#3B9DF8", 1.0).unwrap(), (now_ms % 10_000) as f32 / 120.0);
    for (i, max_h) in [13.0f32, 19.0, 22.0, 17.0, 12.0].iter().enumerate() {
        let bh = if playing { max_h * ((t + i as f32 * 1.15).sin() * 0.38 + 0.62) } else { max_h * 0.24 };
        surface.draw_rounded_rect(RectF::new(x + i as f32 * 4.3, y + (22.0 - bh) * 0.5, 2.8, bh), 1.4, Some(blue), None);
    }
}

fn draw_seek_bar(surface: &D2dCompositionSurface, input: &MiniRenderInput<'_>, w: f32, h: f32, hits: &mut Vec<MiniHitRegion>) {
    let r = seek_bar_rect(input.mode, w, h);
    let (dur, pos) = (input.media.duration.max(0.0), input.live_pos.clamp(0.0, input.media.duration.max(input.live_pos)));
    let ratio = if dur > 0.0 { (pos / dur).clamp(0.0, 1.0) as f32 } else { 0.0 };
    let is_hov = hov(input.hover_pos, r);
    let th = if is_hov { 4.5 } else { 4.0 };
    let bar = RectF::new(r.x + 34.0, r.y + (r.h - th) * 0.5, (r.w - 68.0).max(40.0), th);
    let tc = Rgba::WHITE.with_alpha(0.50);
    surface.draw_text(&format!("{}:{:02}", (pos as u64) / 60, (pos as u64) % 60), RectF::new(r.x, r.y, 30.0, r.h), &ts(10.0, true, tc, TextAlign::Left, false));
    let rem = (dur - pos).max(0.0) as u64;
    surface.draw_text(&format!("-{}:{:02}", rem / 60, rem % 60), RectF::new(r.x + r.w - 30.0, r.y, 30.0, r.h), &ts(10.0, true, tc, TextAlign::Right, false));
    surface.draw_rounded_rect(bar, th * 0.5, Some(Rgba::WHITE.with_alpha(0.20)), None);
    if ratio > 0.0 { surface.draw_rounded_rect(RectF::new(bar.x, bar.y, bar.w * ratio, bar.h), th * 0.5, Some(Rgba::WHITE), None); }
    if is_hov && dur > 0.0 { surface.draw_ellipse(bar.x + bar.w * ratio, bar.y + bar.h * 0.5, 4.5, 4.5, Some(Rgba::WHITE), None); }
    hits.push(MiniHitRegion { rect: RectF::new(bar.x, r.y, bar.w, r.h), action: MiniHitAction::SeekRatio, is_slider: true });
}
