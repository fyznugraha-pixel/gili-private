use crate::icon_themes::paint_resolved_glyph;
use crate::model::{AppIconKind, DecodedAppBitmap, NavbarAppItem, NavbarPosition};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{
    paint_gaussian_drop_shadow, FontFamilyKind, GfxCanvas, GradientStop, PointF, RectF, TextAlign,
    TextStyle, VAlign,
};

const MAX_VISIBLE_CARDS: usize = 4;

#[derive(Debug, Clone)]
pub struct WindowPreviewEntry {
    pub id: String,
    pub hwnd: Option<u64>,
    pub title: String,
    pub icon_kind: Option<AppIconKind>,
    pub icon_bitmap: Option<DecodedAppBitmap>,
    pub thumbnail: Option<DecodedAppBitmap>,
    pub has_live_dwm: bool,
    pub is_minimized: bool,
}

#[derive(Debug, Clone)]
pub struct WindowPreviewState {
    pub app_name: String,
    pub windows: Vec<WindowPreviewEntry>,
    pub position: NavbarPosition,
    pub is_light: bool,
    pub language: Language,
    pub hovered_card_idx: Option<usize>,
    pub hovered_close_idx: Option<usize>,
}

#[derive(Debug, Clone, PartialEq)]
pub enum WindowPreviewHitAction {
    SelectWindow { id: String, hwnd: Option<u64> },
    CloseWindow { id: String, hwnd: Option<u64> },
}

#[derive(Debug, Clone, Default)]
pub struct WindowPreviewHitMap {
    pub tray_rect: RectF,
    /// Exact screen-relative thumbnail slot rectangles for DWM live preview registration.
    pub dwm_slots: Vec<(u64, RectF)>,
    pub entries: Vec<(RectF, WindowPreviewHitAction)>,
}

impl WindowPreviewHitMap {
    pub fn hit_test(&self, x: f32, y: f32) -> Option<WindowPreviewHitAction> {
        for (r, act) in self.entries.iter().rev() {
            if x >= r.x && x <= r.right() && y >= r.y && y <= r.bottom() {
                return Some(act.clone());
            }
        }
        None
    }
}

fn compute_card_width(count: usize, is_vertical: bool, viewport_w: f32) -> f32 {
    if is_vertical {
        return if count >= 3 { 196.0 } else { 216.0 };
    }
    let max_tray_w = (viewport_w - 36.0).max(320.0);
    let gaps = count.saturating_sub(1) as f32 * 8.0;
    ((max_tray_w - gaps) / count.max(1) as f32).floor().clamp(176.0, 224.0)
}

fn draw_globe_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let r = size * 0.42;
    let sw = (size * 0.12).clamp(1.2, 1.8);
    c.stroke_circle(PointF::new(cx, cy), r, color, sw);
    c.draw_line(PointF::new(cx - r, cy), PointF::new(cx + r, cy), color, sw * 0.85, false);
    c.draw_line(PointF::new(cx, cy - r), PointF::new(cx, cy + r), color, sw * 0.85, false);
}

fn draw_close_x(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, size: f32, color: RgbaColor) {
    let h = size * 0.32;
    let sw = 1.65;
    c.draw_line(PointF::new(cx - h, cy - h), PointF::new(cx + h, cy + h), color, sw, true);
    c.draw_line(PointF::new(cx + h, cy - h), PointF::new(cx - h, cy + h), color, sw, true);
}

/// Paints the 1:1 native `WindowPreviewCard` tray anchored within `(canvas_w, canvas_h)`.
pub fn paint_window_preview_cards(
    canvas: &mut GfxCanvas<'_>,
    anchor_rect: RectF,
    viewport_w: f32,
    state: &WindowPreviewState,
) -> WindowPreviewHitMap {
    let mut hits = WindowPreviewHitMap::default();
    if state.windows.is_empty() {
        return hits;
    }

    let is_vertical = state.position.is_vertical();
    let visible = &state.windows[..state.windows.len().min(MAX_VISIBLE_CARDS)];
    let overflow = state.windows.len().saturating_sub(MAX_VISIBLE_CARDS);
    let card_w = compute_card_width(visible.len(), is_vertical, viewport_w);
    // border(2) + p-2(16) + header(20) + mb-1.5(6) + thumb(122) = 166px
    let card_h = 166.0_f32;
    let gap = 8.0_f32;

    let (cols, rows) = if is_vertical {
        if visible.len() >= 3 {
            (2usize, visible.len().div_ceil(2))
        } else {
            (1usize, visible.len())
        }
    } else {
        (visible.len(), 1usize)
    };

    let tray_w = cols as f32 * card_w + (cols.saturating_sub(1)) as f32 * gap;
    let tray_h = rows as f32 * card_h + (rows.saturating_sub(1)) as f32 * gap;
    let bridge = 12.0_f32; // pb-3 / pt-3 / pl-3 / pr-3

    let (mut origin_x, mut origin_y) = match state.position {
        NavbarPosition::Bottom => (anchor_rect.center_x() - tray_w * 0.5, anchor_rect.y - bridge - tray_h),
        NavbarPosition::Top => (anchor_rect.center_x() - tray_w * 0.5, anchor_rect.bottom() + bridge),
        NavbarPosition::Left => (anchor_rect.right() + bridge, anchor_rect.center_y() - tray_h * 0.5),
        NavbarPosition::Right => (anchor_rect.x - bridge - tray_w, anchor_rect.center_y() - tray_h * 0.5),
    };
    origin_x = origin_x.clamp(10.0, (viewport_w - tray_w - 10.0).max(10.0)).round();
    origin_y = origin_y.max(10.0).round();
    hits.tray_rect = RectF::new(origin_x, origin_y, tray_w, tray_h);

    let is_id = state.language == Language::Id;
    let min_lbl = if is_id { "Diminimalkan" } else { "Minimized" };
    let open_lbl = if is_id { "Klik untuk membuka" } else { "Click to open" };

    for (idx, win) in visible.iter().enumerate() {
        let (col, row) = if is_vertical && cols == 2 {
            (idx % 2, idx / 2)
        } else if is_vertical {
            (0, idx)
        } else {
            (idx, 0)
        };
        let card = RectF::new(
            origin_x + col as f32 * (card_w + gap),
            origin_y + row as f32 * (card_h + gap),
            card_w,
            card_h,
        );
        let is_hovered = state.hovered_card_idx == Some(idx);
        let close_hovered = state.hovered_close_idx == Some(idx);

        // Card drop shadow matching CSS `0 16px 40px rgba(0,0,0,0.72)` / `0 14px 34px rgba(15,23,42,0.18)`
        if state.is_light {
            paint_gaussian_drop_shadow(canvas, card, 13.0, 14.0, 34.0, 0.18);
        } else {
            paint_gaussian_drop_shadow(canvas, card, 13.0, 16.0, 40.0, 0.72);
        }

        let card_bg = if state.is_light {
            if is_hovered { RgbaColor::WHITE } else { RgbaColor::new(255, 255, 255, 0.96) }
        } else if is_hovered {
            RgbaColor::rgb(25, 27, 35)
        } else {
            RgbaColor::new(19, 20, 26, 0.96)
        };
        let card_border = if state.is_light {
            if is_hovered { RgbaColor::new(0, 0, 0, 0.18) } else { RgbaColor::new(0, 0, 0, 0.10) }
        } else if is_hovered {
            RgbaColor::new(255, 255, 255, 0.24)
        } else {
            RgbaColor::new(255, 255, 255, 0.14)
        };
        let ring_inset = if state.is_light {
            RgbaColor::new(0, 0, 0, 0.04)
        } else {
            RgbaColor::new(255, 255, 255, 0.06)
        };

        canvas.fill_rounded_rect(card, 13.0, card_bg);
        canvas.stroke_rounded_rect(card.inset(1.5, 1.5), 11.5, ring_inset, 1.0);
        canvas.stroke_rounded_rect(card.inset(0.5, 0.5), 12.5, card_border, 1.0);

        // Header bar: border(1) + p-2(8) = +9px top/left, h=20px, px-0.5 (+2px)
        let hdr = RectF::new(card.x + 11.0, card.y + 9.0, card.w - 22.0, 20.0);
        let icon_cx = hdr.x + 7.0;
        let icon_cy = hdr.center_y();
        if let Some(ref bmp) = win.icon_bitmap {
            canvas.draw_bitmap_bgra(
                RectF::new(hdr.x, icon_cy - 7.0, 14.0, 14.0),
                bmp.width,
                bmp.height,
                &bmp.bgra_premul,
                1.0,
            );
        } else if let Some(kind) = win.icon_kind {
            let tmp_app = NavbarAppItem {
                id: win.id.clone(),
                name: win.title.clone(),
                icon_kind: kind,
                bitmap: None,
                is_running: true,
                is_active: false,
                hwnd: win.hwnd,
            };
            paint_resolved_glyph(canvas, &tmp_app, icon_cx, icon_cy, 14.0, false, false);
        } else {
            draw_globe_icon(
                canvas,
                icon_cx,
                icon_cy,
                13.0,
                if state.is_light { RgbaColor::rgb(113, 113, 122) } else { RgbaColor::WHITE.with_alpha(0.60) },
            );
        }

        // Right-side controls: optional Min badge + 20x20 close button
        let close_r = RectF::new(hdr.right() - 20.0, hdr.y, 20.0, 20.0);
        let mut title_right = close_r.x - 4.0;
        if win.is_minimized {
            let badge_w = 27.0;
            let badge_r = RectF::new(close_r.x - 4.0 - badge_w, hdr.center_y() - 7.0, badge_w, 14.0);
            let badge_bg = if state.is_light {
                RgbaColor::new(0, 0, 0, 0.07)
            } else {
                RgbaColor::new(255, 255, 255, 0.09)
            };
            let badge_fg = if state.is_light {
                RgbaColor::rgb(82, 82, 91)
            } else {
                RgbaColor::WHITE.with_alpha(0.65)
            };
            canvas.fill_rounded_rect(badge_r, 4.0, badge_bg);
            canvas.draw_text(
                badge_r,
                "Min",
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 9.0,
                    weight: 500,
                    color: badge_fg,
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            title_right = badge_r.x - 6.0;
        }

        if close_hovered {
            canvas.fill_rounded_rect(close_r, 5.0, RgbaColor::rgb(232, 17, 35));
        }
        let close_fg = if close_hovered {
            RgbaColor::WHITE
        } else if state.is_light {
            RgbaColor::rgb(113, 113, 122)
        } else {
            RgbaColor::WHITE.with_alpha(0.55)
        };
        draw_close_x(canvas, close_r.center_x(), close_r.center_y(), 11.0, close_fg);

        let title_x = hdr.x + 20.0;
        let title_w = (title_right - title_x).max(16.0);
        canvas.draw_text_ellipsis(
            RectF::new(title_x, hdr.y, title_w, hdr.h),
            &win.title,
            TextStyle {
                family: FontFamilyKind::Sans,
                size: 11.5,
                weight: 500,
                color: if state.is_light { RgbaColor::rgb(24, 24, 27) } else { RgbaColor::WHITE.with_alpha(0.90) },
                align: TextAlign::Left,
                valign: VAlign::Center,
                no_wrap: true,
                ..Default::default()
            },
        );

        // Thumbnail frame: h=122px below header (card.y + 9 + 20 + 6 = card.y + 35)
        let thumb_r = RectF::new(card.x + 9.0, card.y + 35.0, card.w - 18.0, 122.0);
        let thumb_bg = if state.is_light { RgbaColor::rgb(244, 244, 245) } else { RgbaColor::rgb(12, 13, 18) };
        let thumb_border = if state.is_light { RgbaColor::new(0, 0, 0, 0.08) } else { RgbaColor::new(255, 255, 255, 0.08) };
        canvas.fill_rounded_rect(thumb_r, 8.0, thumb_bg);

        if let Some(hwnd) = win.hwnd {
            hits.dwm_slots.push((hwnd, thumb_r.inset(1.0, 1.0)));
        }

        let clipped = canvas.push_clip_rounded_rect(thumb_r.inset(1.0, 1.0), 7.0);
        if win.has_live_dwm {
            // Live DWM thumbnail will be composited directly over this slot in the Win32 host
        } else if let Some(ref bmp) = win.thumbnail {
            // object-contain aspect fit inside thumb_r
            let inner = thumb_r.inset(1.0, 1.0);
            let scale = (inner.w / bmp.width.max(1) as f32).min(inner.h / bmp.height.max(1) as f32);
            let dw = bmp.width as f32 * scale;
            let dh = bmp.height as f32 * scale;
            canvas.draw_bitmap_bgra(
                RectF::new(inner.center_x() - dw * 0.5, inner.center_y() - dh * 0.5, dw, dh),
                bmp.width,
                bmp.height,
                &bmp.bgra_premul,
                1.0,
            );
        } else {
            // Exact styled fallback card matching `LiveThumbnail`
            let grad = if state.is_light {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::new(0, 0, 0, 0.03) },
                    GradientStop { pos: 0.5, color: RgbaColor::TRANSPARENT },
                    GradientStop { pos: 1.0, color: RgbaColor::new(0, 0, 0, 0.06) },
                ]
            } else {
                [
                    GradientStop { pos: 0.0, color: RgbaColor::new(255, 255, 255, 0.05) },
                    GradientStop { pos: 0.5, color: RgbaColor::TRANSPARENT },
                    GradientStop { pos: 1.0, color: RgbaColor::new(0, 0, 0, 0.25) },
                ]
            };
            canvas.fill_linear_gradient_rect(
                thumb_r,
                PointF::new(thumb_r.x, thumb_r.y),
                PointF::new(thumb_r.x, thumb_r.bottom()),
                &grad,
            );

            // Centered 36px icon badge + title + subtitle (total col h=76px -> top = center_y - 38)
            let icon_y = thumb_r.center_y() - 20.0;
            if let Some(ref bmp) = win.icon_bitmap {
                canvas.draw_bitmap_bgra(
                    RectF::new(thumb_r.center_x() - 18.0, icon_y - 18.0, 36.0, 36.0),
                    bmp.width,
                    bmp.height,
                    &bmp.bgra_premul,
                    1.0,
                );
            } else {
                let badge = RectF::new(thumb_r.center_x() - 18.0, icon_y - 18.0, 36.0, 36.0);
                let badge_bg = if state.is_light { RgbaColor::new(0, 0, 0, 0.07) } else { RgbaColor::new(255, 255, 255, 0.10) };
                canvas.fill_rounded_rect(badge, 8.0, badge_bg);
                draw_globe_icon(
                    canvas,
                    badge.center_x(),
                    badge.center_y(),
                    18.0,
                    if state.is_light { RgbaColor::rgb(113, 113, 122) } else { RgbaColor::WHITE.with_alpha(0.60) },
                );
            }

            let fb_title_w = (thumb_r.w - 24.0).min(164.0);
            canvas.draw_text_ellipsis(
                RectF::new(thumb_r.center_x() - fb_title_w * 0.5, icon_y + 26.0, fb_title_w, 16.0),
                &win.title,
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 11.0,
                    weight: 500,
                    color: if state.is_light { RgbaColor::rgb(39, 39, 42) } else { RgbaColor::WHITE.with_alpha(0.85) },
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
            canvas.draw_text(
                RectF::new(thumb_r.x + 12.0, icon_y + 44.0, thumb_r.w - 24.0, 14.0),
                if win.is_minimized { min_lbl } else { open_lbl },
                TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 9.5,
                    weight: 400,
                    color: if state.is_light { RgbaColor::rgb(113, 113, 122) } else { RgbaColor::WHITE.with_alpha(0.45) },
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    no_wrap: true,
                    ..Default::default()
                },
            );
        }
        if clipped {
            canvas.pop_layer();
        }
        canvas.stroke_rounded_rect(thumb_r.inset(0.5, 0.5), 7.5, thumb_border, 1.0);

        hits.entries.push((
            card,
            WindowPreviewHitAction::SelectWindow { id: win.id.clone(), hwnd: win.hwnd },
        ));
        hits.entries.push((
            close_r,
            WindowPreviewHitAction::CloseWindow { id: win.id.clone(), hwnd: win.hwnd },
        ));
    }

    if overflow > 0 {
        let txt = if is_id {
            format!("+{overflow} jendela lainnya")
        } else if overflow == 1 {
            "+1 more window".to_string()
        } else {
            format!("+{overflow} more windows")
        };
        let style = TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.0,
            weight: 500,
            color: if state.is_light { RgbaColor::rgb(63, 63, 70) } else { RgbaColor::WHITE.with_alpha(0.80) },
            align: TextAlign::Center,
            valign: VAlign::Center,
            no_wrap: true,
            ..Default::default()
        };
        let pill_w = canvas.measure_text(&txt, style, 200.0).width + 20.0;
        let pill_r = RectF::new(origin_x + tray_w - pill_w, origin_y + tray_h + 6.0, pill_w, 18.0);
        let pill_bg = if state.is_light { RgbaColor::new(255, 255, 255, 0.96) } else { RgbaColor::new(19, 20, 26, 0.96) };
        let pill_bd = if state.is_light { RgbaColor::new(0, 0, 0, 0.10) } else { RgbaColor::new(255, 255, 255, 0.14) };
        canvas.fill_rounded_rect(pill_r, 9.0, pill_bg);
        canvas.stroke_rounded_rect(pill_r.inset(0.5, 0.5), 8.5, pill_bd, 1.0);
        canvas.draw_text(pill_r, &txt, style);
    }

    hits
}
