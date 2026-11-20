use crate::native_d2d::{RectF, Rgba, TextAlign, TextStyle};

use super::offscreen_ops::CardCanvas;
use super::state::{BgBlurMode, CardPalette, CardRatio, CardStyle, LyricsShareData, StudioUiState, FONT_COLOR_PRESETS};

pub fn card_aspect_size(ratio: CardRatio, target_w: u32) -> (u32, u32) {
    match ratio {
        CardRatio::Square1x1 => (target_w, target_w),
        CardRatio::Portrait4x5 => (target_w, ((target_w as f32 * 5.0) / 4.0).round() as u32),
        CardRatio::Story9x16 => (target_w, ((target_w as f32 * 16.0) / 9.0).round() as u32),
    }
}

pub fn render_lyrics_card<C: CardCanvas>(
    canvas: &mut C,
    bounds: RectF,
    radius: f32,
    data: &LyricsShareData,
    ui: &StudioUiState,
) {
    let palette = data.palettes.get(ui.palette_idx).cloned().unwrap_or_else(|| super::state::fallback_palettes()[0].clone());
    let hex = FONT_COLOR_PRESETS.get(ui.font_color_idx).map(|x| x.1).unwrap_or("#ffffff");
    let text_col = Rgba::from_hex(hex, 1.0).unwrap_or(Rgba::WHITE);
    let is_light_text = text_col.perceived_luminance() >= 0.34;
    let muted_col = text_col.with_alpha(0.76);

    canvas.push_rounded_clip(bounds, radius);
    draw_backdrop(canvas, bounds, ui.style, &palette, data, ui.bg_blur, is_light_text);

    let (cx, cy, cw, ch) = if ui.ratio == CardRatio::Story9x16 {
        let fw = bounds.w * 0.87;
        let fh = fw * 1.28;
        let fx = bounds.x + (bounds.w - fw) * 0.5;
        let fy = bounds.y + (bounds.h - fh) * 0.5;
        let s = bounds.w / 1080.0;
        let fill = if !is_light_text { Rgba::rgba(1.0, 1.0, 1.0, 0.56) } else if ui.style == CardStyle::Apple { Rgba::from_rgb8(22, 22, 28, 0.40) } else { palette.bg_secondary.with_alpha(0.45) };
        let bd = if !is_light_text { Rgba::from_rgb8(17, 17, 20, 0.14) } else if ui.style == CardStyle::Apple { Rgba::WHITE.with_alpha(0.22) } else { palette.bg.with_alpha(0.38) };
        canvas.draw_rounded_rect(RectF::new(fx, fy, fw, fh), 40.0 * s, Some(fill), Some((bd, (2.0 * s).max(1.0))));
        (fx, fy, fw, fh)
    } else {
        (bounds.x, bounds.y, bounds.w, bounds.h)
    };

    let cs = cw / 1080.0;
    let (pad_x, pad_y) = (86.0 * cs, 88.0 * cs);
    let content_x = cx + pad_x;
    let content_w = cw - pad_x * 2.0;

    let cover_sz = if ui.style == CardStyle::Apple { 160.0 } else { 142.0 } * cs;
    let cover_rad = if ui.style == CardStyle::Apple { 22.0 } else { 14.0 } * cs;
    let header_y = cy + pad_y;
    let cover_rect = RectF::new(content_x, header_y, cover_sz, cover_sz);
    let art_drawn = data.artwork_b64.as_deref().and_then(|b| canvas.draw_image_rounded(&format!("card_art:{}:{}", data.title, data.artist), b, cover_rect, cover_rad)).is_some();
    if !art_drawn {
        let fb_bg = if is_light_text { Rgba::WHITE.with_alpha(0.14) } else { Rgba::BLACK.with_alpha(0.09) };
        canvas.draw_rounded_rect(cover_rect, cover_rad, Some(fb_bg), Some((Rgba::WHITE.with_alpha(0.18), 1.0)));
        canvas.draw_text("♪", cover_rect, &TextStyle { font_family: "Segoe UI", font_size: cover_sz * 0.42, bold: true, color: muted_col, align: TextAlign::Center, ellipsis: false });
    }

    let meta_x = content_x + cover_sz + 32.0 * cs;
    let meta_w = (content_w - cover_sz - 32.0 * cs).max(40.0);
    let title = if data.title.trim().is_empty() { "Unknown Track" } else { data.title.trim() };
    let artist = if data.artist.trim().is_empty() { "Unknown Artist" } else { data.artist.trim() };
    let subtitle = data.album.as_deref().filter(|a| !a.trim().is_empty()).map_or_else(|| artist.to_string(), |a| format!("{} · {}", artist, a.trim()));
    canvas.draw_text(title, RectF::new(meta_x, header_y + cover_sz * 0.16, meta_w, 50.0 * cs), &TextStyle { font_family: "Segoe UI", font_size: (40.0 * cs).max(8.0), bold: true, color: text_col, align: TextAlign::Left, ellipsis: true });
    canvas.draw_text(&subtitle, RectF::new(meta_x, header_y + cover_sz * 0.52, meta_w, 38.0 * cs), &TextStyle { font_family: "Segoe UI", font_size: (29.0 * cs).max(6.5), bold: false, color: muted_col, align: TextAlign::Left, ellipsis: true });

    let footer_h = if ui.show_watermark { 64.0 * cs } else { 16.0 * cs };
    let body_top = header_y + cover_sz + 52.0 * cs;
    let body_h = (cy + ch - pad_y - footer_h - body_top).max(60.0 * cs);

    let selected: Vec<String> = data.selected_indices.iter().filter_map(|&i| data.lines.get(i)).map(|s| s.trim().to_string()).filter(|s| !s.is_empty()).collect();
    let quote_pad = if ui.style == CardStyle::Spotify { 28.0 * cs } else { 0.0 };
    let fitted = fit_lyrics(canvas, &selected, content_w - quote_pad, body_h, cs);
    let total_h = fitted.blocks.iter().map(|b| b.len() as f32 * fitted.line_h).sum::<f32>() + (fitted.blocks.len().saturating_sub(1) as f32) * fitted.para_gap;
    let text_top = body_top + ((body_h - total_h) * 0.5).max(0.0);

    if ui.style == CardStyle::Spotify {
        let bar_w = (6.0 * cs).max(2.0);
        canvas.draw_rounded_rect(RectF::new(content_x, text_top + 4.0 * cs, bar_w, (total_h - 8.0 * cs).max(12.0 * cs)), bar_w * 0.5, Some(palette.bg.with_alpha(0.92)), None);
    }

    let mut y = text_top;
    let l_style = TextStyle { font_family: "Segoe UI", font_size: fitted.font_size.max(7.0), bold: true, color: text_col, align: TextAlign::Left, ellipsis: false };
    for (bi, block) in fitted.blocks.iter().enumerate() {
        for line in block {
            if ui.style == CardStyle::Apple {
                let glow = if is_light_text { Rgba::BLACK.with_alpha(0.35) } else { Rgba::WHITE.with_alpha(0.45) };
                canvas.draw_text(line, RectF::new(content_x + quote_pad, y + 2.0 * cs, content_w - quote_pad, fitted.line_h), &TextStyle { color: glow, ..l_style });
            }
            canvas.draw_text(line, RectF::new(content_x + quote_pad, y, content_w - quote_pad, fitted.line_h), &l_style);
            y += fitted.line_h;
        }
        if bi + 1 < fitted.blocks.len() { y += fitted.para_gap; }
    }

    if ui.show_watermark {
        let wm_y = cy + ch - pad_y - 42.0 * cs;
        let b_sz = (36.0 * cs).max(10.0);
        canvas.draw_rounded_rect(RectF::new(content_x, wm_y, b_sz, b_sz), 9.0 * cs, Some(Rgba::from_hex("#3882F6", 0.90).unwrap()), None);
        canvas.draw_text("G", RectF::new(content_x, wm_y, b_sz, b_sz), &TextStyle { font_family: "Segoe UI", font_size: (21.0 * cs).max(6.0), bold: true, color: Rgba::WHITE, align: TextAlign::Center, ellipsis: false });
        canvas.draw_text("Shared via Gili", RectF::new(content_x + b_sz + 14.0 * cs, wm_y, 340.0 * cs, b_sz), &TextStyle { font_family: "Segoe UI", font_size: (26.0 * cs).max(7.0), bold: true, color: text_col.with_alpha(0.88), align: TextAlign::Left, ellipsis: false });
    }
    canvas.pop_clip();
}

fn draw_backdrop<C: CardCanvas>(canvas: &mut C, b: RectF, style: CardStyle, pal: &CardPalette, data: &LyricsShareData, blur: BgBlurMode, light_text: bool) {
    canvas.fill_rect(b, if light_text { Rgba::from_rgb8(5, 5, 8, 1.0) } else { Rgba::from_rgb8(242, 242, 246, 1.0) });
    let bg_img = match blur {
        BgBlurMode::None => data.artwork_b64.as_deref(),
        BgBlurMode::Soft => data.blur_cache.get("soft").map(String::as_str).or(data.artwork_b64.as_deref()),
        BgBlurMode::Heavy => data.blur_cache.get("heavy").map(String::as_str).or(data.artwork_b64.as_deref()),
    };
    if let Some(src) = bg_img {
        let key = format!("bg:{:?}:{}:{}", blur, data.title, data.artist);
        let _ = canvas.draw_image_rounded(&key, src, b, 0.0);
    }
    if pal.id != "noir" {
        let alpha = if pal.id == "bright" { 0.42 } else if style == CardStyle::Spotify { 0.36 } else { 0.30 };
        canvas.fill_radial_glow(b.x + b.w * 0.25, b.y + b.h * 0.15, b.w.max(b.h) * 0.82, b.w.max(b.h) * 0.82, pal.bg.with_alpha(alpha), Rgba::TRANSPARENT);
    }
    let scrim = if light_text {
        [(0.0, Rgba::BLACK.with_alpha(0.14)), (0.5, Rgba::BLACK.with_alpha(0.28)), (1.0, Rgba::BLACK.with_alpha(0.58))]
    } else {
        [(0.0, Rgba::WHITE.with_alpha(0.42)), (0.5, Rgba::WHITE.with_alpha(0.48)), (1.0, Rgba::WHITE.with_alpha(0.62))]
    };
    canvas.fill_linear_gradient(b, 0.0, (b.x, b.y), (b.x, b.y + b.h), &scrim);
}

struct FittedLyrics { font_size: f32, line_h: f32, para_gap: f32, blocks: Vec<Vec<String>> }

fn fit_lyrics<C: CardCanvas>(canvas: &C, paras: &[String], max_w: f32, max_h: f32, cs: f32) -> FittedLyrics {
    let eff: Vec<String> = if paras.is_empty() { vec!["Select lyric lines...".into()] } else { paras.to_vec() };
    for &base in &[68.0f32, 62.0, 56.0, 50.0, 45.0, 40.0, 36.0, 32.0, 26.0] {
        let fs = base * cs;
        let line_h = fs * 1.24;
        let para_gap = fs * 0.42;
        let st = TextStyle { font_family: "Segoe UI", font_size: fs.max(7.0), bold: true, color: Rgba::WHITE, align: TextAlign::Left, ellipsis: false };
        let blocks: Vec<Vec<String>> = eff.iter().map(|p| wrap_words(canvas, p, max_w, &st)).collect();
        let total = blocks.iter().map(|b| b.len().max(1) as f32 * line_h).sum::<f32>() + blocks.len().saturating_sub(1) as f32 * para_gap;
        if total <= max_h || base <= 26.0 {
            return FittedLyrics { font_size: fs, line_h, para_gap, blocks };
        }
    }
    FittedLyrics { font_size: 26.0 * cs, line_h: 32.0 * cs, para_gap: 10.0 * cs, blocks: eff.into_iter().map(|p| vec![p]).collect() }
}

fn wrap_words<C: CardCanvas>(canvas: &C, text: &str, max_w: f32, st: &TextStyle<'_>) -> Vec<String> {
    let mut out = Vec::new();
    let mut line = String::new();
    for w in text.split_whitespace() {
        let cand = if line.is_empty() { w.to_string() } else { format!("{} {}", line, w) };
        if canvas.measure_text_width(&cand, st) <= max_w || line.is_empty() {
            line = cand;
        } else {
            out.push(line);
            line = w.to_string();
        }
    }
    if !line.is_empty() { out.push(line); }
    if out.is_empty() { out.push(String::new()); }
    out
}
