use crate::icons::draw_notif_box_icon;
use crate::model::{NotchHitAction, NotchHitMap, NotifHudKind, NotifHudState};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

/// Exact port of `UniformHudPill` (`src/components/ui/NotchNotifications.tsx`).
pub fn paint_uniform_hud_pill(
    canvas: &mut GfxCanvas<'_>,
    body_rect: RectF,
    notif: &NotifHudState,
    is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    hit_map.push(body_rect, NotchHitAction::NotifClick);

    let is_bar = matches!(
        notif.kind,
        NotifHudKind::Volume | NotifHudKind::Brightness | NotifHudKind::Battery
    ) && notif.percent.is_some();

    let pad_x = 16.0; // px-4
    let cy = body_rect.center_y();

    let icon_box = RectF::new(body_rect.x + pad_x, cy - 16.0, 32.0, 32.0);
    draw_notif_box_icon(canvas, icon_box, 10.0, notif.kind, 17.0);

    let right_end = body_rect.right() - pad_x;
    let right_slot_w = if is_bar { 36.0 } else { 8.0 };

    if is_bar {
        let pct = notif.percent.unwrap_or(0).min(100);
        let pct_color = if notif.kind == NotifHudKind::Battery {
            if is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(52, 199, 89) }
        } else if is_light {
            RgbaColor::rgb(29, 29, 31)
        } else {
            RgbaColor::WHITE
        };
        let pct_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.0,
            weight: 700,
            color: pct_color,
            align: TextAlign::Right,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text(
            RectF::new(right_end - right_slot_w - 4.0, cy - 10.0, right_slot_w + 4.0, 20.0),
            &format!("{pct}%"),
            pct_style,
        );
    } else {
        canvas.fill_circle(PointF::new(right_end - 4.0, cy), 4.0, RgbaColor::rgb(56, 130, 246));
    }

    let text_x = icon_box.right() + 10.0; // gap-2.5
    let text_w = (right_end - right_slot_w - 12.0 - text_x).max(20.0); // gap-3

    let title_color = if is_light { RgbaColor::rgb(29, 29, 31) } else { RgbaColor::WHITE };
    let title_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.5,
        weight: 600,
        color: title_color,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: -0.025,
        no_wrap: true,
    };

    if is_bar {
        let pct = notif.percent.unwrap_or(0).min(100) as f32 / 100.0;
        let title_h = 16.0;
        let track_h = 6.0;
        let top_y = body_rect.y + 9.0;
        canvas.draw_text_ellipsis(RectF::new(text_x, top_y, text_w, title_h), &notif.title, title_style);

        let track_rect = RectF::new(text_x, body_rect.y + 32.0, text_w, track_h);
        let track_bg = if is_light { RgbaColor::new(0, 0, 0, 0.10) } else { RgbaColor::new(255, 255, 255, 0.15) };
        canvas.fill_rounded_rect(track_rect, 3.0, track_bg);

        let bar_color = match notif.kind {
            NotifHudKind::Brightness => RgbaColor::rgb(251, 191, 36),
            NotifHudKind::Battery => {
                if notif.percent.unwrap_or(100) <= 20 {
                    RgbaColor::rgb(244, 63, 94)
                } else if is_light {
                    RgbaColor::rgb(4, 120, 87)
                } else {
                    RgbaColor::rgb(52, 199, 89)
                }
            }
            _ => RgbaColor::rgb(56, 130, 246),
        };
        let fill_w = (text_w * pct).max(0.0);
        if fill_w > 0.5 {
            canvas.fill_rounded_rect(RectF::new(track_rect.x, track_rect.y, fill_w, track_h), 3.0, bar_color);
        }
    } else if !notif.body.is_empty() {
        let title_h = 17.0;
        let sub_h = 15.0;
        let top_y = cy - (title_h + 2.0 + sub_h) * 0.5;
        canvas.draw_text_ellipsis(RectF::new(text_x, top_y, text_w, title_h), &notif.title, title_style);
        let sub_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 500,
            color: RgbaColor::rgb(161, 161, 170),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text_ellipsis(RectF::new(text_x, top_y + title_h + 2.0, text_w, sub_h), &notif.body, sub_style);
    } else {
        canvas.draw_text_ellipsis(RectF::new(text_x, cy - 9.0, text_w, 18.0), &notif.title, title_style);
    }
}

/// Exact port of `AutoLayoutNotifCard` (`src/components/ui/NotchNotifications.tsx`).
pub fn paint_auto_layout_notif_card(
    canvas: &mut GfxCanvas<'_>,
    body_rect: RectF,
    notif: &NotifHudState,
    hit_map: &mut NotchHitMap,
) {
    hit_map.push(body_rect, NotchHitAction::NotifClick);

    let pad_x = 16.0; // px-4
    let pad_y = 12.0; // py-3
    let inner = RectF::new(
        body_rect.x + pad_x,
        body_rect.y + pad_y,
        body_rect.w - pad_x * 2.0,
        body_rect.h - pad_y * 2.0,
    );

    let has_secondary = !notif.secondary_text.is_empty();
    let headline = if notif.headline.is_empty() { &notif.body } else { &notif.headline };
    let subtitle = if notif.subtitle.is_empty() { &notif.title } else { &notif.subtitle };
    let time_label = if notif.time_label.is_empty() { "Just now" } else { &notif.time_label };

    let headline_sz: f32 = if notif.kind == NotifHudKind::Clipboard {
        14.0
    } else if has_secondary {
        14.5
    } else if headline.chars().count() <= 28 {
        16.0
    } else {
        14.5
    };

    let meta_h: f32 = 18.0;
    let head_h: f32 = 20.0;
    let sec_h: f32 = if has_secondary { 18.0 } else { 0.0 };
    let text_stack_h: f32 = meta_h + 4.0 + head_h + if has_secondary { 2.0 + sec_h } else { 0.0 };
    let row_h = text_stack_h.max(38.0);
    let row_top = inner.center_y() - row_h * 0.5;

    let align_start = has_secondary || headline.chars().count() > 36;
    let icon_y = if align_start { row_top } else { row_top + (row_h - 38.0) * 0.5 };
    let icon_box = RectF::new(inner.x, icon_y, 38.0, 38.0);
    draw_notif_box_icon(canvas, icon_box, 11.0, notif.kind, 20.0);

    let text_x = icon_box.right() + 12.0; // gap-3
    let text_w = (inner.right() - text_x).max(40.0);
    let text_top = row_top + (row_h - text_stack_h) * 0.5 + 1.0;

    let sub_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.5,
        weight: 500,
        color: RgbaColor::rgb(161, 161, 170),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let sub_w = canvas.measure_text(subtitle, sub_style, text_w - 48.0).width;
    canvas.draw_text_ellipsis(RectF::new(text_x, text_top, sub_w + 4.0, meta_h), subtitle, sub_style);

    let time_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 400,
        color: RgbaColor::new(255, 255, 255, 0.40),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(
        RectF::new(text_x + sub_w + 6.0, text_top, (text_w - sub_w - 6.0).max(20.0), meta_h),
        time_label,
        time_style,
    );

    let head_style = TextStyle {
        family: FontFamilyKind::Sans,
        size: headline_sz,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: -0.01,
        no_wrap: true,
    };
    canvas.draw_text_ellipsis(RectF::new(text_x, text_top + meta_h + 4.0, text_w, head_h), headline, head_style);

    if has_secondary {
        let sec_style = TextStyle {
            family: FontFamilyKind::Sans,
            size: 12.5,
            weight: 400,
            color: RgbaColor::rgb(196, 196, 204),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text_ellipsis(
            RectF::new(text_x, text_top + meta_h + 4.0 + head_h + 1.0, text_w, sec_h),
            &notif.secondary_text,
            sec_style,
        );
    }

    let prog = notif.progress_ratio.clamp(0.0, 1.0);
    if prog > 0.005 {
        canvas.fill_rect(
            RectF::new(body_rect.x, body_rect.bottom() - 3.0, body_rect.w * prog, 3.0),
            RgbaColor::new(255, 255, 255, 0.28),
        );
    }
}
