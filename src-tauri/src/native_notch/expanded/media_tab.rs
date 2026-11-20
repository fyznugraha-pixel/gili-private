use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign, TextStyle};

use super::{hovered, ts, ExpandedDrawContext, HitAction, HitRegion, Palette};

pub(super) fn draw_media_tab(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    area: RectF,
    hits: &mut Vec<HitRegion>,
) {
    let left_w = 304.0_f32.min(area.w * 0.49);
    let has_media = !ctx.media.title.is_empty() || !ctx.media.artist.is_empty();
    let is_en = ctx.snap.language == "en";

    let art_r = RectF::new(area.x, area.y, 56.0, 56.0);
    let drew_art = has_media && ctx.media.thumbnail.as_deref().filter(|s| !s.is_empty()).and_then(|thumb| {
        surface.draw_cached_image_rounded(&format!("{}|{}", ctx.media.title, ctx.media.artist), thumb, art_r, 12.0)
    }).is_some();
    if !drew_art {
        surface.draw_rounded_rect(art_r, 12.0, Some(Rgba::from_rgb8(38, 38, 38, 0.65)), None);
        surface.draw_lucide_icon(LucideIcon::Music2, RectF::new(art_r.x + 16.0, art_r.y + 16.0, 24.0, 24.0), Rgba::WHITE.with_alpha(0.35), 1.8);
    }
    surface.draw_rounded_rect(art_r, 12.0, None, Some((Rgba::WHITE.with_alpha(0.10), 1.0)));

    let text_w = (left_w - 70.0 - if has_media && ctx.media.is_playing { 24.0 } else { 0.0 }).max(40.0);
    let title = if has_media { ctx.media.title.as_str() } else if is_en { "No Media Playing" } else { "Tidak Ada Media" };
    let artist = if has_media { ctx.media.artist.as_str() } else if is_en { "Play audio from any app" } else { "Putar audio dari aplikasi mana saja" };
    surface.draw_text(title, RectF::new(area.x + 70.0, area.y + 7.0, text_w, 20.0), &ts(16.0, true, Rgba::WHITE.with_alpha(if has_media { 1.0 } else { 0.70 }), TextAlign::Left, true));
    surface.draw_text(artist, RectF::new(area.x + 70.0, area.y + 30.0, text_w, 17.0), &ts(13.0, false, Rgba::WHITE.with_alpha(0.55), TextAlign::Left, true));
    if has_media && ctx.media.is_playing { draw_equalizer(surface, area.x + left_w - 20.0, area.y + 18.0, ctx.now_ms, pal.accent); }

    let dur = ctx.media.duration.max(0.0);
    let pos = if has_media { ctx.media.position.clamp(0.0, dur.max(ctx.media.position)) } else { 0.0 };
    let ratio = if dur > 0.0 { (pos / dur).clamp(0.0, 1.0) as f32 } else { 0.0 };
    let scrub_y = area.y + 70.0;
    let time_col = Rgba::WHITE.with_alpha(0.55);
    surface.draw_text(&fmt_mm_ss(pos as u64), RectF::new(area.x, scrub_y, 34.0, 18.0), &ts(11.0, true, time_col, TextAlign::Left, false));

    let bar_hit = RectF::new(area.x + 38.0, scrub_y, (left_w - 80.0).max(40.0), 18.0);
    let bar_h = if hovered(ctx, bar_hit) { 7.5 } else { 5.0 };
    let bar_r = RectF::new(bar_hit.x, scrub_y + (18.0 - bar_h) * 0.5, bar_hit.w, bar_h);
    surface.draw_rounded_rect(bar_r, bar_h * 0.5, Some(Rgba::WHITE.with_alpha(0.20)), None);
    let fill_w = if dur > 0.0 { bar_r.w * ratio } else { bar_r.w * 0.33 };
    if fill_w > 1.0 {
        let fill_c = Rgba::WHITE.with_alpha(if dur > 0.0 { if hovered(ctx, bar_hit) { 1.0 } else { 0.85 } } else { 0.30 });
        surface.draw_rounded_rect(RectF::new(bar_r.x, bar_r.y, fill_w, bar_r.h), bar_h * 0.5, Some(fill_c), None);
    }
    hits.push(HitRegion { rect: bar_hit, action: HitAction::SeekRatio(0.0), is_slider: true });
    let rem_lbl = if dur > 0.0 { format!("-{}", fmt_mm_ss((dur - pos).max(0.0) as u64)) } else { "-0:00".to_string() };
    surface.draw_text(&rem_lbl, RectF::new(area.x + left_w - 38.0, scrub_y, 38.0, 18.0), &ts(11.0, true, time_col, TextAlign::Right, false));

    let tr_y = area.y + 96.0;
    let lyr_r = RectF::new(area.x + 4.0, tr_y + 4.0, 32.0, 32.0);
    draw_circle_icon(surface, ctx, lyr_r, Rgba::WHITE, Rgba::WHITE.with_alpha(0.90), None, LucideIcon::MessageSquareQuote, 16.0, Rgba::BLACK, Some(HitAction::ShareLyrics), hits);

    let cx = area.x + left_w * 0.5;
    let play_r = RectF::new(cx - 21.0, tr_y - 1.0, 42.0, 42.0);
    let prev_r = RectF::new(play_r.x - 56.0, tr_y + 2.0, 36.0, 36.0);
    let next_r = RectF::new(play_r.x + play_r.w + 20.0, tr_y + 2.0, 36.0, 36.0);
    let play_ic = if has_media && ctx.media.is_playing { LucideIcon::Pause } else { LucideIcon::Play };
    draw_circle_icon(surface, ctx, prev_r, Rgba::TRANSPARENT, Rgba::WHITE.with_alpha(0.10), None, LucideIcon::SkipBack, 20.0, Rgba::WHITE.with_alpha(if hovered(ctx, prev_r) { 1.0 } else { 0.65 }), Some(HitAction::MediaAction("prev")), hits);
    draw_circle_icon(surface, ctx, play_r, Rgba::TRANSPARENT, Rgba::WHITE.with_alpha(0.10), None, play_ic, 25.0, Rgba::WHITE, Some(HitAction::MediaAction("toggle")), hits);
    draw_circle_icon(surface, ctx, next_r, Rgba::TRANSPARENT, Rgba::WHITE.with_alpha(0.10), None, LucideIcon::SkipForward, 20.0, Rgba::WHITE.with_alpha(if hovered(ctx, next_r) { 1.0 } else { 0.65 }), Some(HitAction::MediaAction("next")), hits);

    let pip_r = RectF::new(area.x + left_w - 36.0, tr_y + 4.0, 32.0, 32.0);
    draw_circle_icon(surface, ctx, pip_r, Rgba::WHITE.with_alpha(0.08), Rgba::WHITE.with_alpha(0.16), None, LucideIcon::PictureInPicture2, 16.0, Rgba::WHITE.with_alpha(0.75), Some(HitAction::PowerAction("miniplayer")), hits);

    let vol_y = (area.y + 144.0).min(area.y + area.h - 16.0);
    let vol_ic = if ctx.hw.muted || ctx.hw.volume <= 0.01 { LucideIcon::VolumeX } else { LucideIcon::Volume2 };
    surface.draw_lucide_icon(vol_ic, RectF::new(area.x + 1.0, vol_y + 1.25, 13.5, 13.5), Rgba::WHITE.with_alpha(0.45), 1.9);
    hits.push(HitRegion { rect: RectF::new(area.x, vol_y, 18.0, 16.0), action: HitAction::ToggleMute, is_slider: false });

    let v_hit = RectF::new(area.x + 22.0, vol_y, (left_w - 24.0).max(40.0), 16.0);
    let vh = if hovered(ctx, v_hit) { 7.5 } else { 5.0 };
    let vr = RectF::new(v_hit.x, vol_y + (16.0 - vh) * 0.5, v_hit.w, vh);
    surface.draw_rounded_rect(vr, vh * 0.5, Some(Rgba::WHITE.with_alpha(0.12)), None);
    let vol_ratio = if ctx.hw.muted { 0.0 } else { ctx.hw.volume.clamp(0.0, 1.0) };
    if vol_ratio > 0.01 {
        surface.draw_rounded_rect(RectF::new(vr.x, vr.y, vr.w * vol_ratio, vr.h), vh * 0.5, Some(Rgba::WHITE.with_alpha(if hovered(ctx, v_hit) { 1.0 } else { 0.75 })), None);
    }
    hits.push(HitRegion { rect: v_hit, action: HitAction::SetVolume(0.0), is_slider: true });

    let div_x = area.x + left_w + 12.0;
    surface.draw_line(div_x, area.y + 16.0, div_x, area.y + area.h - 16.0, Rgba::WHITE.with_alpha(0.15), 1.0, false);
    draw_lyrics_panel(surface, ctx, RectF::new(area.x + left_w + 25.0, area.y, (area.w - left_w - 25.0).max(80.0), area.h), dur, hits);
}

fn draw_lyrics_panel(
    surface: &mut D2dCompositionSurface, ctx: &ExpandedDrawContext<'_>, rect: RectF, dur: f64, hits: &mut Vec<HitRegion>,
) {
    let pill_bg = Rgba::WHITE.with_alpha(0.06);
    let pill_bd = (Rgba::WHITE.with_alpha(0.10), 1.0);
    let pill_fg = Rgba::WHITE.with_alpha(0.75);

    if ctx.lyrics.synced {
        let off_r = RectF::new(rect.x, rect.y + 2.0, 64.0, 20.0);
        surface.draw_rounded_rect(off_r, 10.0, Some(pill_bg), Some(pill_bd));
        let off_txt = if ctx.lyrics.offset.abs() < 0.05 { "-  0.0s  +".into() } else { format!("- {:+.1}s +", ctx.lyrics.offset) };
        surface.draw_text(&off_txt, off_r, &ts(9.5, true, pill_fg, TextAlign::Center, false));
    }

    let share_r = RectF::new(rect.x + rect.w - 22.0, rect.y + 1.0, 22.0, 22.0);
    let ref_r = RectF::new(share_r.x - 28.0, rect.y + 1.0, 22.0, 22.0);
    let prov_w = 78.0_f32.min((ref_r.x - rect.x - 68.0).max(52.0));
    let prov_r = RectF::new(ref_r.x - prov_w - 6.0, rect.y + 1.0, prov_w, 22.0);
    surface.draw_rounded_rect(prov_r, 11.0, Some(pill_bg), Some(pill_bd));
    let prov_lbl = if ctx.lyrics.provider_name.is_empty() { "Auto: LRCLIB" } else { ctx.lyrics.provider_name.as_str() };
    surface.draw_text(prov_lbl, prov_r.inset(6.0, 0.0), &ts(9.5, true, pill_fg, TextAlign::Center, true));

    draw_circle_icon(surface, ctx, ref_r, pill_bg, Rgba::WHITE.with_alpha(0.12), Some(pill_bd), LucideIcon::RotateCw, 11.0, pill_fg, None, hits);
    draw_circle_icon(surface, ctx, share_r, pill_bg, Rgba::WHITE.with_alpha(0.12), Some(pill_bd), LucideIcon::Share2, 11.0, pill_fg, Some(HitAction::ShareLyrics), hits);

    let vp = RectF::new(rect.x, rect.y + 30.0, rect.w, (rect.h - 32.0).max(40.0));
    if ctx.lyrics.lines.is_empty() {
        let mid = vp.y + vp.h * 0.5;
        let msg = if ctx.snap.language == "en" { "No lyrics found" } else { "Lirik tidak ditemukan" };
        let sub = if !ctx.media.title.is_empty() { ctx.media.title.as_str() } else { "..." };
        surface.draw_text(msg, RectF::new(vp.x, mid - 18.0, vp.w, 16.0), &ts(12.0, true, Rgba::WHITE.with_alpha(0.65), TextAlign::Center, true));
        surface.draw_text(sub, RectF::new(vp.x, mid + 2.0, vp.w, 14.0), &ts(11.0, false, Rgba::WHITE.with_alpha(0.35), TextAlign::Center, true));
        return;
    }

    let eff_t = ctx.media.position + ctx.lyrics.offset + 0.2;
    let active_idx = if ctx.lyrics.synced { ctx.lyrics.lines.iter().rposition(|l| l.time <= eff_t).unwrap_or(0) } else { 0 };
    let end = (active_idx + 3).min(ctx.lyrics.lines.len());
    let start = end.saturating_sub(5);
    let mut y = vp.y + 2.0;

    for (i, line) in ctx.lyrics.lines[start..end].iter().enumerate() {
        let idx = start + i;
        let txt = if line.text.trim().is_empty() { "..." } else { line.text.trim() };
        if idx == active_idx {
            let st = ts(15.0, true, Rgba::WHITE, TextAlign::Left, true);
            let (l1, l2) = split_two_lines(surface, txt, vp.w - 4.0, &st);
            let h = if l2.is_some() { 38.0 } else { 22.0 };
            if y + h > vp.y + vp.h + 4.0 { break; }
            surface.draw_text(&l1, RectF::new(vp.x, y, vp.w, 19.0), &st);
            if let Some(rest) = l2 { surface.draw_text(&rest, RectF::new(vp.x, y + 18.0, vp.w, 19.0), &st); }
            y += h + 5.0;
        } else {
            if y + 18.0 > vp.y + vp.h + 4.0 { break; }
            let row = RectF::new(vp.x, y, vp.w, 18.0);
            surface.draw_text(txt, row, &ts(12.5, false, Rgba::WHITE.with_alpha(if idx < active_idx { 0.32 } else { 0.52 }), TextAlign::Left, true));
            if ctx.lyrics.synced && dur > 0.0 {
                hits.push(HitRegion { rect: row, action: HitAction::SeekRatio((line.time / dur).clamp(0.0, 1.0) as f32), is_slider: false });
            }
            y += 22.0;
        }
    }
}

fn draw_equalizer(surface: &mut D2dCompositionSurface, x: f32, y: f32, now_ms: u64, accent: Rgba) {
    let t = (now_ms % 10_000) as f32 / 140.0;
    for i in 0..4 {
        let bh = 18.0 * ((t + i as f32 * 1.4).sin() * 0.5 + 0.5).clamp(0.22, 1.0);
        surface.draw_rounded_rect(RectF::new(x + i as f32 * 5.0, y + (18.0 - bh) * 0.5, 2.5, bh), 1.25, Some(accent), None);
    }
}

#[allow(clippy::too_many_arguments)]
fn draw_circle_icon(
    surface: &mut D2dCompositionSurface, ctx: &ExpandedDrawContext<'_>, rect: RectF,
    bg: Rgba, hover_bg: Rgba, stroke: Option<(Rgba, f32)>, icon: LucideIcon, icon_sz: f32, fg: Rgba,
    action: Option<HitAction>, hits: &mut Vec<HitRegion>,
) {
    let fill = if hovered(ctx, rect) { hover_bg } else { bg };
    if fill.a > 0.0 || stroke.is_some() {
        surface.draw_ellipse(rect.x + rect.w * 0.5, rect.y + rect.h * 0.5, rect.w * 0.5, rect.h * 0.5, (fill.a > 0.0).then_some(fill), stroke);
    }
    surface.draw_lucide_icon(icon, RectF::new(rect.x + (rect.w - icon_sz) * 0.5, rect.y + (rect.h - icon_sz) * 0.5, icon_sz, icon_sz), fg, 1.9);
    if let Some(act) = action { hits.push(HitRegion { rect, action: act, is_slider: false }); }
}

fn split_two_lines(surface: &D2dCompositionSurface, text: &str, max_w: f32, style: &TextStyle<'_>) -> (String, Option<String>) {
    if surface.measure_text_width(text, style) <= max_w { return (text.to_string(), None); }
    let words: Vec<&str> = text.split_whitespace().collect();
    for i in (1..words.len()).rev() {
        let cand = words[..i].join(" ");
        if surface.measure_text_width(&cand, style) <= max_w {
            return (cand, Some(words[i..].join(" ")));
        }
    }
    (text.to_string(), None)
}

fn fmt_mm_ss(secs: u64) -> String { format!("{}:{:02}", secs / 60, secs % 60) }
