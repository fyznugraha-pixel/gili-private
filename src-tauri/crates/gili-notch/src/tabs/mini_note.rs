use crate::model::{NotchHitAction, NotchHitMap};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct MiniNoteCardItem {
    pub title: String,
    pub preview: String,
    pub timestamp: String,
    pub dot_color: RgbaColor,
    pub pinned: bool,
}

#[derive(Debug, Clone)]
pub struct MiniNoteTabState {
    pub notes: Vec<MiniNoteCardItem>,
    pub total_count: usize,
    pub pinned_count: usize,
}

impl Default for MiniNoteTabState {
    fn default() -> Self {
        Self {
            total_count: 3,
            pinned_count: 1,
            notes: vec![
                MiniNoteCardItem {
                    title: "Gili Native Milestones".into(),
                    preview: "StandBy, MiniPlayer, and Taskbar verified 1:1. Finishing Notch expanded tabs next.".into(),
                    timestamp: "09:41".into(),
                    dot_color: RgbaColor::rgb(56, 130, 246),
                    pinned: true,
                },
                MiniNoteCardItem {
                    title: "Design Tokens".into(),
                    preview: "Dark cards #101015, borders #1e1e25, accent #3882F6, pill radii 16px.".into(),
                    timestamp: "08:15".into(),
                    dot_color: RgbaColor::rgb(251, 191, 36),
                    pinned: false,
                },
                MiniNoteCardItem {
                    title: "Weekend Groceries".into(),
                    preview: "○ Coffee beans · ✓ Oat milk · ○ Matcha powder".into(),
                    timestamp: "Sun, Nov 22".into(),
                    dot_color: RgbaColor::rgb(94, 234, 212),
                    pinned: false,
                },
            ],
        }
    }
}

fn draw_search_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let s = rect.w.min(rect.h);
    let c = PointF::new(rect.x + s * 0.44, rect.y + s * 0.44);
    canvas.stroke_circle(c, s * 0.30, color, 1.3);
    canvas.draw_line(
        PointF::new(c.x + s * 0.22, c.y + s * 0.22),
        PointF::new(rect.x + s * 0.86, rect.y + s * 0.86),
        color,
        1.3,
        true,
    );
}

fn draw_pin_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let s = rect.w.min(rect.h);
    let x = rect.x;
    let y = rect.y;
    canvas.draw_line(PointF::new(x + s * 0.50, y + s * 0.62), PointF::new(x + s * 0.50, y + s * 0.90), color, 1.2, true);
    canvas.draw_polyline(
        &[
            PointF::new(x + s * 0.28, y + s * 0.62),
            PointF::new(x + s * 0.72, y + s * 0.62),
            PointF::new(x + s * 0.64, y + s * 0.42),
            PointF::new(x + s * 0.68, y + s * 0.18),
            PointF::new(x + s * 0.32, y + s * 0.18),
            PointF::new(x + s * 0.36, y + s * 0.42),
        ],
        color,
        1.15,
        true,
        true,
    );
}

/// Exact port of `MiniNotePanel.tsx` Horizontal Cards View inside expanded `PanelFrame`.
pub fn paint_mini_note_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &MiniNoteTabState,
    _is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    // Outer `px-6 pb-1`
    let inner = RectF::new(
        content_rect.x + 24.0,
        content_rect.y,
        (content_rect.w - 48.0).max(0.0),
        (content_rect.h - 4.0).max(0.0),
    );

    // 1. Top Toolbar (`h = 26px`, `mb-1 = 4px`)
    let bar_h = 26.0;
    let count_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 12.5,
        weight: 700,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let count_txt = format!("{} notes", state.total_count);
    let cw = canvas.measure_text(&count_txt, count_s, 120.0).width;
    canvas.draw_text(RectF::new(inner.x, inner.y, cw + 4.0, bar_h), &count_txt, count_s);

    if state.pinned_count > 0 {
        let pin_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 400,
            color: RgbaColor::rgb(161, 161, 170),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text(
            RectF::new(inner.x + cw + 8.0, inner.y, 100.0, bar_h),
            &format!("{} pinned", state.pinned_count),
            pin_s,
        );
    }

    // Right New Note button (`h-[26px] px-3 rounded-[9px] bg-[#3882F6]`)
    let new_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.5,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let new_tw = canvas.measure_text("New Note", new_s, 100.0).width;
    let new_w = (24.0 + 13.5 + 6.0 + new_tw).ceil();
    let new_r = RectF::new(inner.right() - new_w, inner.y, new_w, bar_h);
    canvas.fill_rounded_rect(new_r, 9.0, RgbaColor::rgb(56, 130, 246));
    let ncy = new_r.center_y();
    canvas.draw_line(PointF::new(new_r.x + 14.0, ncy), PointF::new(new_r.x + 22.0, ncy), RgbaColor::WHITE, 1.8, true);
    canvas.draw_line(PointF::new(new_r.x + 18.0, ncy - 4.0), PointF::new(new_r.x + 18.0, ncy + 4.0), RgbaColor::WHITE, 1.8, true);
    canvas.draw_text(RectF::new(new_r.x + 31.5, new_r.y, new_tw + 4.0, bar_h), "New Note", new_s);
    hit_map.push(new_r, NotchHitAction::TabAction("note:new".into()));

    // Search box (`w-[180px] h-[26px] rounded-[9px] bg-[#121216] border-[#1e1e25]`)
    let search_r = RectF::new(new_r.x - 6.0 - 180.0, inner.y, 180.0, bar_h);
    canvas.fill_rounded_rect(search_r, 9.0, RgbaColor::rgb(18, 18, 22));
    canvas.stroke_rounded_rect(search_r.inset(0.5, 0.5), 8.5, RgbaColor::rgb(30, 30, 37), 1.0);
    draw_search_icon(canvas, RectF::new(search_r.x + 11.0, search_r.center_y() - 6.25, 12.5, 12.5), RgbaColor::rgb(161, 161, 170));
    let ph_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.5,
        weight: 400,
        color: RgbaColor::rgb(113, 113, 122),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(search_r.x + 29.5, search_r.y, 140.0, bar_h), "Search notes...", ph_s);

    // 2. Horizontal Swipe Cards Row (`py-0.5 gap-2.5`, cards `196x132 rounded-[16px] p-2.5 bg-[#101015]`)
    let cards_y = inner.y + bar_h + 6.0;
    let card_w = 196.0_f32;
    let card_h = 132.0_f32;
    let gap = 10.0_f32;

    canvas.push_clip_rect(RectF::new(inner.x, cards_y, inner.w, card_h + 4.0));
    for (idx, note) in state.notes.iter().enumerate() {
        let cx = inner.x + idx as f32 * (card_w + gap);
        if cx > inner.right() {
            break;
        }
        let cr = RectF::new(cx, cards_y, card_w, card_h);
        canvas.fill_rounded_rect(cr, 16.0, RgbaColor::rgb(16, 16, 21));
        let border_col = if note.pinned {
            RgbaColor::new(56, 130, 246, 0.80)
        } else {
            RgbaColor::rgb(30, 30, 37)
        };
        canvas.stroke_rounded_rect(cr.inset(0.5, 0.5), 15.5, border_col, 1.0);

        let cin = cr.inset(11.0, 11.0); // p-2.5 (10px) + 1px border

        // Card header (`h-5 = 20px`)
        let hcy = cin.y + 10.0;
        canvas.fill_circle(PointF::new(cin.x + 5.0, hcy), 5.0, note.dot_color);
        if note.pinned {
            draw_pin_icon(canvas, RectF::new(cin.x + 16.0, hcy - 5.75, 11.5, 11.5), RgbaColor::rgb(161, 161, 170));
        }

        let ts_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.5,
            weight: 400,
            color: RgbaColor::rgb(161, 161, 170),
            align: TextAlign::Right,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text(RectF::new(cin.right() - 68.0, cin.y, 68.0, 20.0), &note.timestamp, ts_s);

        // Card Title (`13px font-bold text-white`, `gap-1 = 4px` below header)
        let title_y = cin.y + 24.0;
        let title_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 13.0,
            weight: 700,
            color: RgbaColor::WHITE,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text_ellipsis(RectF::new(cin.x, title_y, cin.w, 18.0), &note.title, title_s);

        // Card Preview Body (multi-line wrap `11.5px text-[#a1a1aa]`)
        let body_y = title_y + 22.0;
        let body_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 400,
            color: RgbaColor::rgb(161, 161, 170),
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: false,
        };
        canvas.draw_text(
            RectF::new(cin.x, body_y, cin.w, (cin.bottom() - body_y).max(20.0)),
            &note.preview,
            body_s,
        );
    }
    canvas.pop_clip();
}
