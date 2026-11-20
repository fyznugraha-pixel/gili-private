use crate::native_ai::get_ai_chat_snapshot;
use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};

use super::{hovered, ts, ExpandedDrawContext, HitAction, HitRegion, Palette, TextInputTarget};

pub(super) fn draw_ai_chat_tab(surface: &mut D2dCompositionSurface, ctx: &ExpandedDrawContext<'_>, pal: &Palette, area: RectF, hits: &mut Vec<HitRegion>) {
    let ai = get_ai_chat_snapshot();
    let is_en = ctx.snap.language.eq_ignore_ascii_case("en");
    let blue = Rgba::from_rgb8(56, 130, 246, 1.0);
    draw_ai_header(surface, ctx, pal, area, &ai.provider, &ai.model_id, ai.has_key, blue, hits);

    let center_r = RectF::new(area.x, area.y + 4.0, area.w, (area.h - 56.0).max(80.0));
    if ai.messages.is_empty() {
        draw_empty_state(surface, ctx, pal, center_r, ai.has_key, is_en, blue, hits);
    } else {
        draw_conversation(surface, pal, center_r, &ai.messages, ai.streaming, ai.error.as_deref(), is_en, blue);
    }
    draw_input_bar(surface, ctx, pal, area, is_en, blue, hits);
}

#[allow(clippy::too_many_arguments)]
fn draw_ai_header(surface: &mut D2dCompositionSurface, ctx: &ExpandedDrawContext<'_>, pal: &Palette, area: RectF, provider: &str, model_id: &str, has_key: bool, blue: Rgba, hits: &mut Vec<HitRegion>) {
    let hy = area.y - 34.0;
    let tabs = ctx.available_tabs;
    let cur = tabs.iter().position(|t| t == ctx.active_tab).unwrap_or(0);
    let prev_tab = if tabs.is_empty() { "quick_control".into() } else { tabs[(cur + tabs.len() - 1) % tabs.len()].clone() };
    let next_tab = if tabs.is_empty() { "quick_control".into() } else { tabs[(cur + 1) % tabs.len()].clone() };

    let btn_bg = if pal.light { pal.pill_bg } else { Rgba::WHITE.with_alpha(0.06) };
    let btn_bdr = if pal.light { pal.card_border } else { Rgba::WHITE.with_alpha(0.10) };

    let prev_r = RectF::new(area.x, hy, 34.0, 34.0);
    surface.draw_rounded_rect(prev_r, 17.0, Some(if hovered(ctx, prev_r) { pal.pill_hover } else { btn_bg }), Some((btn_bdr, 1.0)));
    surface.draw_lucide_icon(LucideIcon::ChevronLeft, prev_r.inset(9.0, 9.0), pal.fg, 2.0);
    hits.push(HitRegion { rect: prev_r, action: HitAction::SwitchTab(prev_tab), is_slider: false });

    surface.draw_text("AI Chat", RectF::new(area.x + 44.0, hy + 2.0, 72.0, 30.0), &ts(18.0, true, pal.fg, TextAlign::Left, false));

    let model_lbl = format!("{} · {}", provider, model_id);
    let mw = (surface.measure_text_width(&model_lbl, &ts(12.0, true, pal.fg, TextAlign::Left, false)) + 42.0).min(230.0);
    let model_r = RectF::new(area.x + 122.0, hy + 3.0, mw, 28.0);
    surface.draw_rounded_rect(model_r, 14.0, Some(if hovered(ctx, model_r) { pal.pill_hover } else { btn_bg }), Some((btn_bdr, 1.0)));
    let dot_col = if has_key { blue } else { Rgba::from_rgb8(239, 68, 68, 1.0) };
    surface.draw_ellipse(model_r.x + 13.5, model_r.y + 14.0, 3.5, 3.5, Some(dot_col), None);
    surface.draw_text(&model_lbl, RectF::new(model_r.x + 22.0, model_r.y, mw - 40.0, 28.0), &ts(12.0, true, pal.fg, TextAlign::Left, true));
    surface.draw_lucide_icon(LucideIcon::ChevronDown, RectF::new(model_r.x + mw - 18.0, model_r.y + 8.0, 12.0, 12.0), pal.sub, 2.0);
    hits.push(HitRegion { rect: model_r, action: HitAction::AiCycleModel, is_slider: false });

    let right_btns = [
        (area.x + area.w - 118.0, LucideIcon::Plus, HitAction::AiClear),
        (area.x + area.w - 76.0, LucideIcon::Settings, HitAction::PowerAction("gili_settings")),
        (area.x + area.w - 34.0, LucideIcon::ChevronRight, HitAction::SwitchTab(next_tab)),
    ];
    for (bx, icon, act) in right_btns {
        let br = RectF::new(bx, hy, 34.0, 34.0);
        surface.draw_rounded_rect(br, 17.0, Some(if hovered(ctx, br) { pal.pill_hover } else { btn_bg }), Some((btn_bdr, 1.0)));
        surface.draw_lucide_icon(icon, br.inset(9.5, 9.5), pal.fg, 2.0);
        hits.push(HitRegion { rect: br, action: act, is_slider: false });
    }
}

#[allow(clippy::too_many_arguments)]
fn draw_empty_state(surface: &mut D2dCompositionSurface, ctx: &ExpandedDrawContext<'_>, pal: &Palette, r: RectF, has_key: bool, is_en: bool, blue: Rgba, hits: &mut Vec<HitRegion>) {
    let cx = r.x + r.w * 0.5;
    let top_y = r.y + (r.h - 210.0).max(10.0) * 0.45;
    surface.fill_radial_glow(cx, top_y + 28.0, 48.0, 48.0, blue.with_alpha(0.32), blue.with_alpha(0.0));
    let icon_r = RectF::new(cx - 28.0, top_y, 56.0, 56.0);
    surface.draw_rounded_rect(icon_r, 20.0, Some(blue), None);
    surface.draw_lucide_icon(LucideIcon::MessageCircle, icon_r.inset(15.0, 15.0), Rgba::from_rgb8(4, 16, 31, 1.0), 2.2);

    let title = if is_en { "How can I help you?" } else { "Apa yang bisa saya bantu?" };
    surface.draw_text(title, RectF::new(r.x + 20.0, top_y + 68.0, r.w - 40.0, 26.0), &ts(20.0, true, pal.fg, TextAlign::Center, true));
    let sub = if !has_key {
        if is_en { "Set your API key in Settings to start chatting" } else { "Atur API key di Pengaturan untuk mulai chat" }
    } else if is_en {
        "Ask anything or choose a quick prompt below"
    } else {
        "Tanyakan apa saja atau pilih prompt cepat di bawah"
    };
    surface.draw_text(sub, RectF::new(r.x + 20.0, top_y + 98.0, r.w - 40.0, 18.0), &ts(12.0, false, Rgba::from_rgb8(161, 161, 170, 1.0), TextAlign::Center, true));

    let chips = [
        (LucideIcon::ClipboardList, if is_en { "Summarize clipboard" } else { "Ringkas clipboard" }),
        (LucideIcon::MessageSquareQuote, if is_en { "Translate to English" } else { "Terjemahkan ke Inggris" }),
        (LucideIcon::Zap, if is_en { "Explain error" } else { "Jelaskan error" }),
        (LucideIcon::FileText, if is_en { "Draft an email" } else { "Buat draf email" }),
    ];
    let chip_w = 190.0;
    let gx = cx - chip_w - 4.0;
    let gy = top_y + 128.0;
    for (idx, (icon, lbl)) in chips.iter().enumerate() {
        let col = (idx % 2) as f32;
        let row = (idx / 2) as f32;
        let cr = RectF::new(gx + col * (chip_w + 8.0), gy + row * 38.0, chip_w, 32.0);
        let bg = if hovered(ctx, cr) { pal.pill_hover } else { Rgba::WHITE.with_alpha(0.06) };
        surface.draw_rounded_rect(cr, 16.0, Some(bg), Some((Rgba::WHITE.with_alpha(0.10), 1.0)));
        surface.draw_lucide_icon(*icon, RectF::new(cr.x + 12.0, cr.y + 9.5, 13.0, 13.0), Rgba::from_rgb8(141, 184, 255, 1.0), 2.0);
        surface.draw_text(lbl, RectF::new(cr.x + 31.0, cr.y, chip_w - 40.0, 32.0), &ts(12.0, true, pal.fg, TextAlign::Left, true));
        hits.push(HitRegion { rect: cr, action: HitAction::FocusInput(TextInputTarget::AiPrompt), is_slider: false });
    }
}

#[allow(clippy::too_many_arguments)]
fn draw_conversation(surface: &mut D2dCompositionSurface, pal: &Palette, r: RectF, messages: &[crate::native_ai::AiChatMsg], streaming: bool, error: Option<&str>, is_en: bool, blue: Rgba) {
    surface.push_rounded_clip(r, 12.0);
    let mut y = r.y + r.h - 4.0;
    if let Some(err) = error {
        y -= 36.0;
        let er = RectF::new(r.x, y, r.w, 32.0);
        surface.draw_rounded_rect(er, 12.0, Some(Rgba::from_rgb8(127, 29, 29, 0.40)), Some((Rgba::from_rgb8(239, 68, 68, 0.45), 1.0)));
        surface.draw_text(err, er.inset(12.0, 4.0), &ts(11.5, false, Rgba::from_rgb8(255, 177, 167, 1.0), TextAlign::Left, true));
        y -= 8.0;
    }

    for (idx, msg) in messages.iter().enumerate().rev() {
        let is_user = msg.role == "user";
        let text = if msg.content.is_empty() && streaming && idx + 1 == messages.len() {
            if is_en { "Thinking..." } else { "Sedang berpikir..." }
        } else {
            msg.content.as_str()
        };
        let bw = (r.w * 0.78).min(surface.measure_text_width(text, &ts(12.5, false, pal.fg, TextAlign::Left, false)) + 28.0).max(90.0);
        let bh = if text.len() > 70 { 52.0 } else { 36.0 };
        y -= bh;
        if y + bh < r.y { break; }
        let bx = if is_user { r.x + r.w - bw } else { r.x };
        let br = RectF::new(bx, y, bw, bh);
        let bg = if is_user { blue.with_alpha(0.24) } else if pal.light { pal.card_bg } else { Rgba::from_rgb8(16, 16, 21, 1.0) };
        let bdr = if is_user { blue.with_alpha(0.45) } else { Rgba::WHITE.with_alpha(0.10) };
        surface.draw_rounded_rect(br, 14.0, Some(bg), Some((bdr, 1.0)));
        surface.draw_text(text, br.inset(12.0, 6.0), &ts(12.5, false, pal.fg, TextAlign::Left, bh < 45.0));
        y -= 8.0;
    }
    surface.pop_clip();
}

fn draw_input_bar(surface: &mut D2dCompositionSurface, ctx: &ExpandedDrawContext<'_>, pal: &Palette, area: RectF, is_en: bool, blue: Rgba, hits: &mut Vec<HitRegion>) {
    let by = area.y + area.h - 48.0;
    let focused = ctx.focused_input == Some(TextInputTarget::AiPrompt);
    let pill_w = (area.w - 42.0).max(160.0);
    let pill = RectF::new(area.x, by + 4.0, pill_w, 36.0);
    let bg = if pal.light { pal.card_bg } else { Rgba::from_rgb8(16, 16, 21, 1.0) };
    let bdr = if focused { blue } else { Rgba::WHITE.with_alpha(0.12) };
    surface.draw_rounded_rect(pill, 18.0, Some(bg), Some((bdr, 1.0)));

    let caret = if focused && ctx.cursor_blink { "|" } else { "" };
    let txt = if ctx.input_buffer.is_empty() && !focused {
        if is_en { "Ask AI anything...".into() } else { "Tanyakan apa saja ke AI...".into() }
    } else {
        format!("{}{}", ctx.input_buffer, caret)
    };
    let col = if ctx.input_buffer.is_empty() && !focused { pal.dim } else { pal.fg };
    surface.draw_text(&txt, pill.inset(14.0, 4.0), &ts(12.5, false, col, TextAlign::Left, true));
    hits.push(HitRegion { rect: pill, action: HitAction::FocusInput(TextInputTarget::AiPrompt), is_slider: false });

    let send_r = RectF::new(area.x + area.w - 34.0, by + 5.0, 34.0, 34.0);
    surface.draw_rounded_rect(send_r, 17.0, Some(blue), None);
    surface.draw_lucide_icon(LucideIcon::Send, send_r.inset(9.5, 9.5), Rgba::WHITE, 2.0);
    hits.push(HitRegion { rect: send_r, action: HitAction::AiSend, is_slider: false });
}
