use crate::native_d2d::{BackdropStyle, D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign, TextStyle};

use super::card_render::{card_aspect_size, render_lyrics_card};
use super::state::{
    BgBlurMode, CardRatio, CardStyle, LyricsShareData, StudioHitAction, StudioHitRegion,
    StudioUiState, FONT_COLOR_PRESETS, MAX_SELECTED_LINES, STUDIO_H, STUDIO_W, VISIBLE_PICKER_ROWS,
};

fn ts(size: f32, bold: bool, color: Rgba, align: TextAlign, ellipsis: bool) -> TextStyle<'static> {
    TextStyle { font_family: "Segoe UI", font_size: size, bold, color, align, ellipsis }
}

fn hov(ui: &StudioUiState, r: RectF) -> bool { ui.hover_pos.is_some_and(|(x, y)| r.contains(x, y)) }

pub fn render_studio(surface: &mut D2dCompositionSurface, data: &LyricsShareData, ui: &StudioUiState) -> Vec<StudioHitRegion> {
    let mut hits = Vec::new();
    let win = RectF::new(0.0, 0.0, STUDIO_W, STUDIO_H);
    surface.set_backdrop_style(BackdropStyle::Glass, 16.0, true);
    surface.begin_draw();
    surface.draw_rounded_rect(win.inset(0.5, 0.5), 16.0, Some(Rgba::from_hex("#0f1017", 0.94).unwrap()), Some((Rgba::WHITE.with_alpha(0.10), 1.0)));
    surface.push_rounded_clip(win, 16.0);
    draw_titlebar(surface, data, ui, &mut hits);
    draw_left_controls(surface, data, ui, &mut hits);
    draw_preview_stage(surface, data, ui);
    surface.pop_clip();
    let _ = surface.end_draw();
    hits
}

fn draw_titlebar(surface: &D2dCompositionSurface, data: &LyricsShareData, ui: &StudioUiState, hits: &mut Vec<StudioHitRegion>) {
    let blue = Rgba::from_hex("#3882F6", 1.0).unwrap();
    surface.draw_rounded_rect(RectF::new(0.0, 0.0, STUDIO_W, 44.0), 0.0, Some(Rgba::from_rgb8(16, 16, 23, 0.85)), None);
    surface.draw_line(0.0, 44.0, STUDIO_W, 44.0, Rgba::WHITE.with_alpha(0.08), 1.0, false);
    surface.draw_lucide_icon(LucideIcon::Music2, RectF::new(16.0, 14.0, 16.0, 16.0), blue, 2.0);
    surface.draw_text("Lyrics Share Studio", RectF::new(40.0, 10.0, 142.0, 24.0), &ts(13.5, true, Rgba::WHITE, TextAlign::Left, false));
    let track = if data.title.is_empty() { "No active track".into() } else if data.artist.is_empty() { format!("· {}", data.title) } else { format!("· {} — {}", data.title, data.artist) };
    surface.draw_text(&track, RectF::new(184.0, 10.0, 530.0, 24.0), &ts(12.0, false, Rgba::WHITE.with_alpha(0.55), TextAlign::Left, true));
    let close_r = RectF::new(STUDIO_W - 40.0, 8.0, 28.0, 28.0);
    let close_bg = if hov(ui, close_r) { Rgba::from_hex("#e81123", 1.0).unwrap() } else { Rgba::WHITE.with_alpha(0.06) };
    surface.draw_ellipse(close_r.x + 14.0, close_r.y + 14.0, 14.0, 14.0, Some(close_bg), None);
    surface.draw_lucide_icon(LucideIcon::X, close_r.inset(7.0, 7.0), Rgba::WHITE.with_alpha(0.9), 1.9);
    hits.push(StudioHitRegion { rect: close_r, action: StudioHitAction::Close });
}

fn draw_left_controls(surface: &D2dCompositionSurface, data: &LyricsShareData, ui: &StudioUiState, hits: &mut Vec<StudioHitRegion>) {
    surface.draw_line(368.0, 44.0, 368.0, STUDIO_H, Rgba::WHITE.with_alpha(0.08), 1.0, false);
    let (px, cw, blue) = (16.0, 336.0, Rgba::from_hex("#3882F6", 1.0).unwrap());

    surface.draw_text(&format!("Select Lyric Lines ({}/{})", data.selected_indices.len(), MAX_SELECTED_LINES), RectF::new(px, 54.0, 240.0, 20.0), &ts(11.0, true, Rgba::WHITE.with_alpha(0.70), TextAlign::Left, false));
    for (r, ic, d) in [(RectF::new(px + cw - 48.0, 54.0, 22.0, 20.0), LucideIcon::ChevronUp, -1), (RectF::new(px + cw - 22.0, 54.0, 22.0, 20.0), LucideIcon::ChevronDown, 1)] {
        surface.draw_rounded_rect(r, 6.0, Some(Rgba::WHITE.with_alpha(if hov(ui, r) { 0.14 } else { 0.06 })), None);
        surface.draw_lucide_icon(ic, r.inset(4.0, 3.0), Rgba::WHITE.with_alpha(0.85), 1.8);
        hits.push(StudioHitRegion { rect: r, action: StudioHitAction::ScrollLines(d) });
    }

    let (box_y, row_h) = (78.0, 26.0);
    let box_h = VISIBLE_PICKER_ROWS as f32 * row_h + 8.0;
    surface.draw_rounded_rect(RectF::new(px, box_y, cw, box_h), 10.0, Some(Rgba::from_rgb8(18, 18, 26, 0.85)), Some((Rgba::WHITE.with_alpha(0.08), 1.0)));
    if data.lines.is_empty() {
        surface.draw_text("No lyric lines available", RectF::new(px, box_y, cw, box_h), &ts(12.0, false, Rgba::WHITE.with_alpha(0.45), TextAlign::Center, false));
    } else {
        let start = ui.scroll_offset.min(data.lines.len().saturating_sub(VISIBLE_PICKER_ROWS));
        let end = (start + VISIBLE_PICKER_ROWS).min(data.lines.len());
        for (slot, idx) in (start..end).enumerate() {
            let rr = RectF::new(px + 6.0, box_y + 4.0 + slot as f32 * row_h, cw - 12.0, row_h - 2.0);
            let sel = data.selected_indices.contains(&idx);
            let fill = if sel { Some(blue.with_alpha(0.18)) } else if hov(ui, rr) { Some(Rgba::WHITE.with_alpha(0.06)) } else { None };
            surface.draw_rounded_rect(rr, 7.0, fill, if sel { Some((blue.with_alpha(0.45), 1.0)) } else { None });
            let cb = RectF::new(rr.x + 6.0, rr.y + (rr.h - 15.0) * 0.5, 15.0, 15.0);
            surface.draw_rounded_rect(cb, 4.0, Some(if sel { blue } else { Rgba::WHITE.with_alpha(0.04) }), Some((if sel { blue } else { Rgba::WHITE.with_alpha(0.24) }, 1.0)));
            if sel { surface.draw_lucide_icon(LucideIcon::Check, cb.inset(2.0, 2.0), Rgba::WHITE, 2.2); }
            surface.draw_text(&data.lines[idx], RectF::new(cb.x + 22.0, rr.y, rr.w - 32.0, rr.h), &ts(11.5, sel, Rgba::WHITE.with_alpha(if sel { 1.0 } else { 0.78 }), TextAlign::Left, true));
            hits.push(StudioHitRegion { rect: rr, action: StudioHitAction::ToggleLine(idx) });
        }
    }

    let st_y = box_y + box_h + 12.0;
    surface.draw_text("CARD STYLE & RATIO", RectF::new(px, st_y, cw, 14.0), &ts(10.0, true, Rgba::WHITE.with_alpha(0.48), TextAlign::Left, false));
    let bw = (cw - 8.0) * 0.5;
    for (i, (st, lbl)) in [(CardStyle::Spotify, "Spotify"), (CardStyle::Apple, "Apple Music")].iter().enumerate() {
        let r = RectF::new(px + i as f32 * (bw + 8.0), st_y + 18.0, bw, 32.0);
        let act = ui.style == *st;
        surface.draw_rounded_rect(r, 9.0, Some(if act { blue.with_alpha(0.20) } else { Rgba::WHITE.with_alpha(0.05) }), Some((if act { blue.with_alpha(0.75) } else { Rgba::WHITE.with_alpha(0.09) }, 1.0)));
        surface.draw_text(lbl, r, &ts(12.0, true, Rgba::WHITE.with_alpha(if act { 1.0 } else { 0.75 }), TextAlign::Center, false));
        hits.push(StudioHitRegion { rect: r, action: StudioHitAction::SetStyle(*st) });
    }
    let (ratio_y, rw) = (st_y + 58.0, (cw - 12.0) / 3.0);
    surface.draw_rounded_rect(RectF::new(px, ratio_y, cw, 30.0), 9.0, Some(Rgba::WHITE.with_alpha(0.04)), Some((Rgba::WHITE.with_alpha(0.08), 1.0)));
    for (i, (rat, lbl)) in [(CardRatio::Square1x1, "1:1"), (CardRatio::Portrait4x5, "4:5"), (CardRatio::Story9x16, "9:16")].iter().enumerate() {
        let r = RectF::new(px + 3.0 + i as f32 * (rw + 3.0), ratio_y + 3.0, rw, 24.0);
        let act = ui.ratio == *rat;
        surface.draw_rounded_rect(r, 7.0, if act { Some(blue) } else { None }, None);
        surface.draw_text(lbl, r, &ts(11.5, true, Rgba::WHITE.with_alpha(if act { 1.0 } else { 0.65 }), TextAlign::Center, false));
        hits.push(StudioHitRegion { rect: r, action: StudioHitAction::SetRatio(*rat) });
    }

    let pal_y = ratio_y + 40.0;
    surface.draw_text("PALETTE & BLUR", RectF::new(px, pal_y, cw, 14.0), &ts(10.0, true, Rgba::WHITE.with_alpha(0.48), TextAlign::Left, false));
    for (i, pal) in data.palettes.iter().take(4).enumerate() {
        let (cx, cy, sel) = (px + 14.0 + i as f32 * 34.0, pal_y + 32.0, ui.palette_idx == i);
        surface.draw_ellipse(cx, cy, 12.0, 12.0, Some(pal.bg), Some((if sel { Rgba::WHITE } else { Rgba::WHITE.with_alpha(0.25) }, if sel { 2.0 } else { 1.0 })));
        if sel { surface.draw_lucide_icon(LucideIcon::Check, RectF::new(cx - 6.0, cy - 6.0, 12.0, 12.0), Rgba::WHITE, 2.5); }
        hits.push(StudioHitRegion { rect: RectF::new(cx - 14.0, cy - 14.0, 28.0, 28.0), action: StudioHitAction::SetPalette(i) });
    }
    let (blur_x, blur_w) = (px + 162.0, (cw - 170.0) / 3.0);
    surface.draw_rounded_rect(RectF::new(blur_x, pal_y + 18.0, cw - 162.0, 28.0), 8.0, Some(Rgba::WHITE.with_alpha(0.04)), Some((Rgba::WHITE.with_alpha(0.08), 1.0)));
    for (i, (bm, lbl)) in [(BgBlurMode::None, "Sharp"), (BgBlurMode::Soft, "Soft"), (BgBlurMode::Heavy, "Deep")].iter().enumerate() {
        let r = RectF::new(blur_x + 2.0 + i as f32 * (blur_w + 2.0), pal_y + 20.0, blur_w, 24.0);
        let act = ui.bg_blur == *bm;
        surface.draw_rounded_rect(r, 6.0, if act { Some(Rgba::WHITE.with_alpha(0.16)) } else { None }, None);
        surface.draw_text(lbl, r, &ts(10.5, act, Rgba::WHITE.with_alpha(if act { 1.0 } else { 0.62 }), TextAlign::Center, false));
        hits.push(StudioHitRegion { rect: r, action: StudioHitAction::SetBlur(*bm) });
    }

    let col_y = pal_y + 54.0;
    surface.draw_text("TEXT COLOR & WATERMARK", RectF::new(px, col_y, cw, 14.0), &ts(10.0, true, Rgba::WHITE.with_alpha(0.48), TextAlign::Left, false));
    for (i, (_, hex)) in FONT_COLOR_PRESETS.iter().enumerate() {
        let (cx, cy, sel) = (px + 13.0 + i as f32 * 31.0, col_y + 32.0, ui.font_color_idx == i);
        let c = Rgba::from_hex(hex, 1.0).unwrap_or(Rgba::WHITE);
        surface.draw_ellipse(cx, cy, 11.0, 11.0, Some(c), Some((if sel { blue } else { Rgba::WHITE.with_alpha(0.25) }, if sel { 2.0 } else { 1.0 })));
        if sel { surface.draw_lucide_icon(LucideIcon::Check, RectF::new(cx - 5.5, cy - 5.5, 11.0, 11.0), if c.perceived_luminance() >= 0.4 { Rgba::BLACK } else { Rgba::WHITE }, 2.4); }
        hits.push(StudioHitRegion { rect: RectF::new(cx - 13.0, cy - 13.0, 26.0, 26.0), action: StudioHitAction::SetFontColor(i) });
    }
    let wm_r = RectF::new(px + cw - 118.0, col_y + 19.0, 118.0, 26.0);
    surface.draw_rounded_rect(wm_r, 8.0, Some(if ui.show_watermark { blue.with_alpha(0.18) } else { Rgba::WHITE.with_alpha(0.05) }), Some((if ui.show_watermark { blue.with_alpha(0.6) } else { Rgba::WHITE.with_alpha(0.10) }, 1.0)));
    surface.draw_text(if ui.show_watermark { "Watermark: On" } else { "Watermark: Off" }, wm_r, &ts(10.5, true, Rgba::WHITE.with_alpha(0.9), TextAlign::Center, false));
    hits.push(StudioHitRegion { rect: wm_r, action: StudioHitAction::ToggleWatermark });

    if let Some((msg, is_err)) = &ui.status_msg {
        let sr = RectF::new(px, STUDIO_H - 80.0, cw, 22.0);
        let bg = if *is_err { Rgba::from_rgb8(244, 63, 94, 0.16) } else { Rgba::from_rgb8(16, 185, 129, 0.16) };
        let fg = if *is_err { Rgba::from_rgb8(253, 164, 175, 1.0) } else { Rgba::from_rgb8(110, 231, 183, 1.0) };
        surface.draw_rounded_rect(sr, 7.0, Some(bg), None);
        surface.draw_text(msg, sr.inset(8.0, 0.0), &ts(10.5, false, fg, TextAlign::Left, true));
        if ui.saved_path.is_some() && !*is_err { hits.push(StudioHitRegion { rect: sr, action: StudioHitAction::OpenSavedFolder }); }
    }

    let (btn_y, abw) = (STUDIO_H - 50.0, (cw - 8.0) * 0.5);
    let (save_r, copy_r) = (RectF::new(px, btn_y, abw, 36.0), RectF::new(px + abw + 8.0, btn_y, abw, 36.0));
    surface.draw_rounded_rect(save_r, 10.0, Some(if hov(ui, save_r) { Rgba::from_hex("#2563eb", 1.0).unwrap() } else { blue }), None);
    surface.draw_lucide_icon(LucideIcon::FolderDown, RectF::new(save_r.x + 28.0, save_r.y + 10.0, 15.0, 15.0), Rgba::WHITE, 2.0);
    surface.draw_text("Save PNG", RectF::new(save_r.x + 48.0, save_r.y, save_r.w - 56.0, 36.0), &ts(12.5, true, Rgba::WHITE, TextAlign::Left, false));
    hits.push(StudioHitRegion { rect: save_r, action: StudioHitAction::SavePng });
    surface.draw_rounded_rect(copy_r, 10.0, Some(Rgba::WHITE.with_alpha(if hov(ui, copy_r) { 0.14 } else { 0.08 })), Some((Rgba::WHITE.with_alpha(0.12), 1.0)));
    surface.draw_lucide_icon(LucideIcon::Copy, RectF::new(copy_r.x + 24.0, copy_r.y + 10.0, 15.0, 15.0), Rgba::WHITE, 2.0);
    surface.draw_text("Copy Image", RectF::new(copy_r.x + 44.0, copy_r.y, copy_r.w - 52.0, 36.0), &ts(12.5, true, Rgba::WHITE, TextAlign::Left, false));
    hits.push(StudioHitRegion { rect: copy_r, action: StudioHitAction::CopyImage });
}

fn draw_preview_stage(surface: &mut D2dCompositionSurface, data: &LyricsShareData, ui: &StudioUiState) {
    let stage = RectF::new(368.0, 44.0, STUDIO_W - 368.0, STUDIO_H - 44.0);
    surface.draw_rounded_rect(stage, 0.0, Some(Rgba::from_hex("#08080c", 0.96).unwrap()), None);
    let inner = stage.inset(24.0, 22.0);
    let (aw, ah) = card_aspect_size(ui.ratio, 1080);
    let scale = (inner.w / aw as f32).min(inner.h / ah as f32);
    let (pw, ph) = (aw as f32 * scale, ah as f32 * scale);
    render_lyrics_card(surface, RectF::new(inner.x + (inner.w - pw) * 0.5, inner.y + (inner.h - ph) * 0.5, pw, ph), 14.0, data, ui);
}
