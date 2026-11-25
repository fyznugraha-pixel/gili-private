use crate::icons::{draw_chevron_left, draw_chevron_right, draw_settings_icon, draw_zap_icon};
use crate::model::{NotchHitAction, NotchHitMap};
use crate::tabs::icons_media::{draw_chevron_down, draw_sliders_horizontal};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::{GfxCanvas, GradientStop};
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct AiChatTabState {
    pub model_badge: String,
    pub user_prompt: String,
    pub assistant_reply: String,
    pub tokens_label: String,
    pub tier_badge: String,
    pub response_style: String,
    pub input_placeholder: String,
}

impl Default for AiChatTabState {
    fn default() -> Self {
        Self {
            model_badge: "Auto (Saver)".into(),
            user_prompt: "How does DirectComposition keep Gili Notch at 120fps?".into(),
            assistant_reply: "DirectComposition renders into a premultiplied Direct2D swap chain composited directly by the Windows DWM, eliminating WebView2 IPC and DOM reflows.".into(),
            tokens_label: "42 tokens".into(),
            tier_badge: "T1 · Normal".into(),
            response_style: "Normal".into(),
            input_placeholder: "Balas...".into(),
        }
    }
}

fn draw_hdr_btn(canvas: &mut GfxCanvas<'_>, rect: RectF, disabled: bool) {
    let bg = if disabled {
        RgbaColor::new(255, 255, 255, 0.03)
    } else {
        RgbaColor::new(255, 255, 255, 0.06)
    };
    let bd = if disabled {
        RgbaColor::new(255, 255, 255, 0.06)
    } else {
        RgbaColor::new(255, 255, 255, 0.10)
    };
    canvas.fill_rounded_rect(rect, 17.0, bg);
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 16.5, bd, 1.0);
}

fn draw_bar_chart_icon(canvas: &mut GfxCanvas<'_>, r: RectF, color: RgbaColor) {
    let x = r.x;
    let y = r.y;
    let w = r.w;
    let h = r.h;
    canvas.draw_line(PointF::new(x + w * 0.22, y + h * 0.84), PointF::new(x + w * 0.22, y + h * 0.52), color, 1.5, true);
    canvas.draw_line(PointF::new(x + w * 0.50, y + h * 0.84), PointF::new(x + w * 0.50, y + h * 0.20), color, 1.5, true);
    canvas.draw_line(PointF::new(x + w * 0.78, y + h * 0.84), PointF::new(x + w * 0.78, y + h * 0.38), color, 1.5, true);
}

fn draw_history_icon(canvas: &mut GfxCanvas<'_>, r: RectF, color: RgbaColor) {
    let c = PointF::new(r.center_x(), r.center_y());
    let rad = r.w.min(r.h) * 0.38;
    canvas.draw_arc(c, rad, -145.0, 290.0, color, 1.4, true);
    canvas.draw_polyline(
        &[PointF::new(c.x, c.y - rad * 0.55), c, PointF::new(c.x + rad * 0.45, c.y + rad * 0.30)],
        color,
        1.3,
        true,
        false,
    );
}

fn draw_copy_mini(canvas: &mut GfxCanvas<'_>, r: RectF, color: RgbaColor) {
    let x = r.x;
    let y = r.y;
    let w = r.w;
    let h = r.h;
    canvas.stroke_rounded_rect(RectF::new(x + w * 0.32, y + h * 0.32, w * 0.54, h * 0.54), 1.4, color, 1.15);
    canvas.draw_polyline(
        &[
            PointF::new(x + w * 0.24, y + h * 0.68),
            PointF::new(x + w * 0.16, y + h * 0.68),
            PointF::new(x + w * 0.16, y + h * 0.16),
            PointF::new(x + w * 0.68, y + h * 0.16),
            PointF::new(x + w * 0.68, y + h * 0.24),
        ],
        color,
        1.15,
        true,
        false,
    );
}

/// Exact port of `AiChatPanel.tsx` (`AiChatHeader` + `AiChatConversationView` + `AiChatInputBar`, `680x430`, `hide_title_bar: true`).
pub fn paint_ai_chat_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &AiChatTabState,
    _is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    let accent = RgbaColor::rgb(56, 130, 246);

    // Subtle ambient top radial glow (`radial-gradient(80% 55% at 50% 38%, rgba(56,130,246,0.16), transparent 70%)`)
    let glow_stops = [
        GradientStop { pos: 0.0, color: RgbaColor::new(56, 130, 246, 0.16) },
        GradientStop { pos: 0.70, color: RgbaColor::new(0, 0, 0, 0.0) },
    ];
    canvas.fill_radial_gradient_rect(
        content_rect,
        PointF::new(content_rect.center_x(), content_rect.y + content_rect.h * 0.38),
        content_rect.w * 0.80,
        content_rect.h * 0.55,
        &glow_stops,
    );

    // Outer `px-6 pt-1 pb-3`
    let inner = RectF::new(
        content_rect.x + 24.0,
        content_rect.y + 4.0,
        (content_rect.w - 48.0).max(0.0),
        (content_rect.h - 16.0).max(0.0),
    );

    // 1. AiChatHeader (`mt-2.5 = 10px`, `h = 34px`, `gap-2.5 = 10px`)
    let hdr_y = inner.y + 10.0;
    let hdr_h = 34.0;
    let hcy = hdr_y + hdr_h * 0.5;
    let icon_fg = RgbaColor::rgb(228, 228, 231);

    let prev_r = RectF::new(inner.x, hdr_y, 34.0, 34.0);
    draw_hdr_btn(canvas, prev_r, false);
    draw_chevron_left(canvas, prev_r.inset(9.0, 9.0), icon_fg, 1.6);
    hit_map.push(prev_r, NotchHitAction::NavPrev);

    let title_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 18.0,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: -0.02,
        no_wrap: true,
    };
    let tw = canvas.measure_text("AI Chat", title_s, 100.0).width;
    canvas.draw_text(RectF::new(prev_r.right() + 10.0, hdr_y, tw + 4.0, hdr_h), "AI Chat", title_s);

    // Model selector pill (`h-7 = 28px`, `rounded-[14px]`)
    let mod_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.0,
        weight: 500,
        color: icon_fg,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let mw = canvas.measure_text(&state.model_badge, mod_s, 140.0).width;
    let mod_w = (20.0 + 7.0 + 6.0 + mw + 6.0 + 12.0).ceil();
    let mod_r = RectF::new(prev_r.right() + 10.0 + tw + 10.0, hcy - 14.0, mod_w, 28.0);
    canvas.fill_rounded_rect(mod_r, 14.0, RgbaColor::new(255, 255, 255, 0.06));
    canvas.stroke_rounded_rect(mod_r.inset(0.5, 0.5), 13.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
    canvas.fill_circle(PointF::new(mod_r.x + 13.5, hcy), 3.5, accent);
    canvas.draw_text(RectF::new(mod_r.x + 23.0, mod_r.y, mw + 4.0, 28.0), &state.model_badge, mod_s);
    draw_chevron_down(canvas, RectF::new(mod_r.right() - 21.0, hcy - 6.0, 12.0, 12.0), RgbaColor::rgb(161, 161, 170), 1.3);

    // Right 5 action buttons (`34x34`, `gap-2.5 = 10px`): [Usage] [History] [+] [Settings] [Next]
    let mut rx = inner.right();
    let next_r = RectF::new(rx - 34.0, hdr_y, 34.0, 34.0);
    draw_hdr_btn(canvas, next_r, false);
    draw_chevron_right(canvas, next_r.inset(9.0, 9.0), icon_fg, 1.6);
    hit_map.push(next_r, NotchHitAction::NavNext);
    rx = next_r.x - 10.0;

    let set_r = RectF::new(rx - 34.0, hdr_y, 34.0, 34.0);
    draw_hdr_btn(canvas, set_r, false);
    draw_settings_icon(canvas, set_r.inset(9.5, 9.5), icon_fg, 1.4);
    hit_map.push(set_r, NotchHitAction::ToggleSettings);
    rx = set_r.x - 10.0;

    let new_r = RectF::new(rx - 34.0, hdr_y, 34.0, 34.0);
    draw_hdr_btn(canvas, new_r, false);
    canvas.draw_line(PointF::new(new_r.center_x() - 5.5, hcy), PointF::new(new_r.center_x() + 5.5, hcy), icon_fg, 1.6, true);
    canvas.draw_line(PointF::new(new_r.center_x(), hcy - 5.5), PointF::new(new_r.center_x(), hcy + 5.5), icon_fg, 1.6, true);
    rx = new_r.x - 10.0;

    let hist_r = RectF::new(rx - 34.0, hdr_y, 34.0, 34.0);
    draw_hdr_btn(canvas, hist_r, false);
    draw_history_icon(canvas, hist_r.inset(9.5, 9.5), icon_fg);
    rx = hist_r.x - 10.0;

    let usg_r = RectF::new(rx - 34.0, hdr_y, 34.0, 34.0);
    draw_hdr_btn(canvas, usg_r, false);
    draw_bar_chart_icon(canvas, usg_r.inset(9.5, 9.5), icon_fg);

    // 2. Bottom Input Capsule + Helper Line (`h=48` + `mt-1.5=6` + `h=14` = `68px`)
    let helper_h = 14.0;
    let helper_y = inner.bottom() - helper_h;
    let inp_r = RectF::new(inner.x, helper_y - 6.0 - 48.0, inner.w, 48.0);
    canvas.fill_rounded_rect(inp_r, 24.0, RgbaColor::new(255, 255, 255, 0.06));
    canvas.stroke_rounded_rect(inp_r.inset(0.5, 0.5), 23.5, RgbaColor::new(255, 255, 255, 0.14), 1.0);
    let icy = inp_r.center_y();

    let ph_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 13.5,
        weight: 400,
        color: RgbaColor::rgb(161, 161, 170),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(inp_r.x + 17.0, inp_r.y, 260.0, 48.0), &state.input_placeholder, ph_s);

    // Right inside capsule: [Normal v] [+] [↑] (`gap-2 = 8px`, `pr-1.5 = 6px`)
    let send_r = RectF::new(inp_r.right() - 7.0 - 34.0, icy - 17.0, 34.0, 34.0);
    canvas.fill_circle(PointF::new(send_r.center_x(), send_r.center_y()), 17.0, RgbaColor::new(255, 255, 255, 0.08));
    let sc = PointF::new(send_r.center_x(), send_r.center_y());
    let sfg = RgbaColor::rgb(122, 122, 134);
    canvas.draw_line(PointF::new(sc.x, sc.y + 5.5), PointF::new(sc.x, sc.y - 5.5), sfg, 1.8, true);
    canvas.draw_polyline(
        &[PointF::new(sc.x - 4.5, sc.y - 1.0), PointF::new(sc.x, sc.y - 5.5), PointF::new(sc.x + 4.5, sc.y - 1.0)],
        sfg,
        1.8,
        true,
        false,
    );

    let att_r = RectF::new(send_r.x - 8.0 - 34.0, icy - 17.0, 34.0, 34.0);
    canvas.fill_circle(PointF::new(att_r.center_x(), att_r.center_y()), 17.0, RgbaColor::new(255, 255, 255, 0.08));
    canvas.draw_line(PointF::new(att_r.center_x() - 5.5, icy), PointF::new(att_r.center_x() + 5.5, icy), icon_fg, 1.7, true);
    canvas.draw_line(PointF::new(att_r.center_x(), icy - 5.5), PointF::new(att_r.center_x(), icy + 5.5), icon_fg, 1.7, true);

    let len_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.0,
        weight: 500,
        color: RgbaColor::rgb(244, 244, 245),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let ltw = canvas.measure_text(&state.response_style, len_s, 80.0).width;
    let len_w = (20.0 + 13.0 + 6.0 + ltw + 6.0 + 12.0).ceil();
    let len_r = RectF::new(att_r.x - 8.0 - len_w, icy - 17.0, len_w, 34.0);
    canvas.fill_rounded_rect(len_r, 17.0, RgbaColor::new(255, 255, 255, 0.08));
    draw_sliders_horizontal(canvas, RectF::new(len_r.x + 10.0, icy - 6.5, 13.0, 13.0), RgbaColor::rgb(161, 161, 170), 1.3);
    canvas.draw_text(RectF::new(len_r.x + 29.0, len_r.y, ltw + 4.0, 34.0), &state.response_style, len_s);
    draw_chevron_down(canvas, RectF::new(len_r.right() - 21.0, icy - 6.0, 12.0, 12.0), RgbaColor::rgb(161, 161, 170), 1.3);

    // Helper line
    let help_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 400,
        color: RgbaColor::rgb(161, 161, 170),
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(
        RectF::new(inner.x, helper_y, inner.w, helper_h),
        "Enter send  ·  Ctrl + V paste image / text  ·  Paste or drag image",
        help_s,
    );

    // 3. Conversation Body (`mt-3 = 12px` below header, down to `inp_r.y - 8`)
    let conv_y = hdr_y + hdr_h + 12.0;
    let conv_r = RectF::new(inner.x, conv_y, inner.w - 4.0, (inp_r.y - 6.0 - conv_y).max(60.0));
    canvas.push_clip_rect(conv_r);

    // 3a. User Message Bubble (right-aligned, `px-4 py-2.5`)
    let msg_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 13.5,
        weight: 400,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Top,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: false,
    };
    let u_meas = canvas.measure_text(&state.user_prompt, msg_s, 428.0);
    let bub_w = (u_meas.width + 34.0).clamp(120.0, 460.0);
    let bub_h = (u_meas.height + 24.0).max(42.0);
    let bub_r = RectF::new(conv_r.right() - bub_w, conv_r.y, bub_w, bub_h);
    canvas.fill_rounded_rect(bub_r, 18.0, RgbaColor::new(56, 130, 246, 0.32));
    canvas.stroke_rounded_rect(bub_r.inset(0.5, 0.5), 17.5, RgbaColor::new(56, 130, 246, 0.45), 1.0);
    canvas.draw_text(RectF::new(bub_r.x + 17.0, bub_r.y + 11.0, bub_r.w - 34.0, bub_r.h - 18.0), &state.user_prompt, msg_s);

    // Tiny copy + edit circles below user bubble (`22x22`, `gap-1.5 = 6px`)
    let uact_y = bub_r.bottom() + 6.0;
    let edit_r = RectF::new(conv_r.right() - 2.0 - 22.0, uact_y, 22.0, 22.0);
    let ucpy_r = RectF::new(edit_r.x - 6.0 - 22.0, uact_y, 22.0, 22.0);
    for r in [ucpy_r, edit_r] {
        canvas.fill_circle(PointF::new(r.center_x(), r.center_y()), 11.0, RgbaColor::new(255, 255, 255, 0.03));
        canvas.stroke_circle(PointF::new(r.center_x(), r.center_y()), 10.5, RgbaColor::new(255, 255, 255, 0.07), 1.0);
    }
    draw_copy_mini(canvas, ucpy_r.inset(5.5, 5.5), RgbaColor::new(161, 161, 170, 0.65));
    canvas.draw_line(
        PointF::new(edit_r.x + 7.5, edit_r.bottom() - 7.5),
        PointF::new(edit_r.right() - 7.5, edit_r.y + 7.5),
        RgbaColor::new(161, 161, 170, 0.65),
        1.2,
        true,
    );

    // 3b. Assistant Reply (`gap-3.5 = 14px` below user group)
    let ay = uact_y + 22.0 + 16.0;
    let av_r = RectF::new(conv_r.x, ay + 2.0, 28.0, 28.0);
    canvas.fill_rounded_rect(av_r, 10.0, RgbaColor::WHITE);
    let ac = PointF::new(av_r.center_x(), av_r.center_y());
    canvas.fill_polygon(
        &[
            PointF::new(ac.x, ac.y - 8.5),
            PointF::new(ac.x + 2.6, ac.y - 2.6),
            PointF::new(ac.x + 8.5, ac.y),
            PointF::new(ac.x + 2.6, ac.y + 2.6),
            PointF::new(ac.x, ac.y + 8.5),
            PointF::new(ac.x - 2.6, ac.y + 2.6),
            PointF::new(ac.x - 8.5, ac.y),
            PointF::new(ac.x - 2.6, ac.y - 2.6),
        ],
        RgbaColor::rgb(66, 133, 244),
    );

    let atx = av_r.right() + 10.0;
    let atw = (conv_r.right() - atx).max(160.0);
    let reply_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 13.5,
        weight: 400,
        color: RgbaColor::rgb(244, 244, 245),
        align: TextAlign::Left,
        valign: VAlign::Top,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: false,
    };
    let r_meas = canvas.measure_text(&state.assistant_reply, reply_s, atw);
    canvas.draw_text(RectF::new(atx, ay + 2.0, atw, r_meas.height + 12.0), &state.assistant_reply, reply_s);

    // Bottom status pills row (`mt-2 = 8px` below relaxed 2-line reply)
    let py = ay + r_meas.height + 18.0;
    let mut px = atx;

    // Tokens pill
    let tok_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 400,
        color: RgbaColor::rgb(161, 161, 170),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let tok_tw = canvas.measure_text(&state.tokens_label, tok_s, 120.0).width;
    let tok_w = (20.0 + 6.0 + 6.0 + tok_tw).ceil();
    let tok_r = RectF::new(px, py, tok_w, 22.0);
    canvas.fill_rounded_rect(tok_r, 11.0, RgbaColor::new(255, 255, 255, 0.05));
    canvas.stroke_rounded_rect(tok_r.inset(0.5, 0.5), 10.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
    canvas.fill_circle(PointF::new(tok_r.x + 13.0, tok_r.center_y()), 3.0, accent);
    canvas.draw_text(RectF::new(tok_r.x + 22.0, tok_r.y, tok_tw + 4.0, 22.0), &state.tokens_label, tok_s);
    px = tok_r.right() + 8.0;

    // Tier pill (`T1 · Normal`)
    let tier_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: 500,
        color: RgbaColor::rgb(147, 197, 253),
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let tier_w = (canvas.measure_text(&state.tier_badge, tier_s, 140.0).width + 18.0).ceil();
    let tier_r = RectF::new(px, py, tier_w, 22.0);
    canvas.fill_rounded_rect(tier_r, 11.0, RgbaColor::new(59, 130, 246, 0.10));
    canvas.stroke_rounded_rect(tier_r.inset(0.5, 0.5), 10.5, RgbaColor::new(59, 130, 246, 0.30), 1.0);
    canvas.draw_text(tier_r, &state.tier_badge, tier_s);
    px = tier_r.right() + 8.0;

    // Deep reasoning button
    let esc_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: 500,
        color: RgbaColor::rgb(196, 196, 204),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let esc_tw = canvas.measure_text("Deep reasoning", esc_s, 120.0).width;
    let esc_w = (16.0 + 10.0 + 4.0 + esc_tw).ceil();
    let esc_r = RectF::new(px, py, esc_w, 22.0);
    canvas.fill_rounded_rect(esc_r, 11.0, RgbaColor::new(255, 255, 255, 0.04));
    canvas.stroke_rounded_rect(esc_r.inset(0.5, 0.5), 10.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
    draw_zap_icon(canvas, RectF::new(esc_r.x + 8.0, esc_r.center_y() - 5.0, 10.0, 10.0), RgbaColor::rgb(251, 191, 36), 1.2);
    canvas.draw_text(RectF::new(esc_r.x + 22.0, esc_r.y, esc_tw + 4.0, 22.0), "Deep reasoning", esc_s);
    px = esc_r.right() + 8.0;

    // Copy response circle (`22x22`)
    let acpy_r = RectF::new(px, py, 22.0, 22.0);
    canvas.fill_circle(PointF::new(acpy_r.center_x(), acpy_r.center_y()), 11.0, RgbaColor::new(255, 255, 255, 0.04));
    canvas.stroke_circle(PointF::new(acpy_r.center_x(), acpy_r.center_y()), 10.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
    draw_copy_mini(canvas, acpy_r.inset(5.5, 5.5), RgbaColor::rgb(161, 161, 170));

    canvas.pop_clip();
}
