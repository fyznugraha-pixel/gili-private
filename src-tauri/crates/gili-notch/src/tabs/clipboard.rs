use crate::model::{NotchHitAction, NotchHitMap};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct ClipboardEntry {
    pub text: String,
    pub is_url: bool,
    pub pinned: bool,
    pub time_ago: String,
}

#[derive(Debug, Clone)]
pub struct ClipboardTabState {
    pub items: Vec<ClipboardEntry>,
}

impl Default for ClipboardTabState {
    fn default() -> Self {
        Self {
            items: vec![
                ClipboardEntry {
                    text: "https://github.com/gili-app/island/releases/tag/v5.3.0".into(),
                    is_url: true,
                    pinned: true,
                    time_ago: "2m ago".into(),
                },
                ClipboardEntry {
                    text: "cargo test -p gili-core -p gili-native-gfx -p gili-notch --no-fail-fast".into(),
                    is_url: false,
                    pinned: false,
                    time_ago: "18m ago".into(),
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

fn draw_trash_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let x = rect.x;
    let y = rect.y;
    let w = rect.w;
    let h = rect.h;
    canvas.draw_line(PointF::new(x + w * 0.14, y + h * 0.25), PointF::new(x + w * 0.86, y + h * 0.25), color, 1.2, true);
    canvas.draw_line(PointF::new(x + w * 0.36, y + h * 0.14), PointF::new(x + w * 0.64, y + h * 0.14), color, 1.2, true);
    canvas.stroke_rounded_rect(RectF::new(x + w * 0.22, y + h * 0.25, w * 0.56, h * 0.62), 1.4, color, 1.2);
}

fn draw_copy_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let x = rect.x;
    let y = rect.y;
    let w = rect.w;
    let h = rect.h;
    canvas.stroke_rounded_rect(RectF::new(x + w * 0.32, y + h * 0.32, w * 0.54, h * 0.54), 1.5, color, 1.2);
    canvas.draw_polyline(
        &[
            PointF::new(x + w * 0.24, y + h * 0.68),
            PointF::new(x + w * 0.16, y + h * 0.68),
            PointF::new(x + w * 0.16, y + h * 0.16),
            PointF::new(x + w * 0.68, y + h * 0.16),
            PointF::new(x + w * 0.68, y + h * 0.24),
        ],
        color,
        1.2,
        true,
        false,
    );
}

fn draw_pin_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor) {
    let s = rect.w.min(rect.h);
    let x = rect.x;
    let y = rect.y;
    canvas.draw_line(PointF::new(x + s * 0.50, y + s * 0.62), PointF::new(x + s * 0.50, y + s * 0.88), color, 1.15, true);
    canvas.draw_polyline(
        &[
            PointF::new(x + s * 0.28, y + s * 0.60),
            PointF::new(x + s * 0.72, y + s * 0.60),
            PointF::new(x + s * 0.62, y + s * 0.40),
            PointF::new(x + s * 0.66, y + s * 0.18),
            PointF::new(x + s * 0.34, y + s * 0.18),
            PointF::new(x + s * 0.38, y + s * 0.40),
        ],
        color,
        1.1,
        true,
        true,
    );
}

/// Exact port of `ClipboardPanel.tsx` inside expanded `PanelFrame`.
pub fn paint_clipboard_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &ClipboardTabState,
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

    // 1. Top Search & Clear Bar (`px-0.5 mb-1.5`, `h = 26px`)
    let bar_h = 26.0;
    let clr_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 600,
        color: RgbaColor::rgb(255, 69, 58),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let clr_tw = canvas.measure_text("Clear", clr_s, 80.0).width;
    let clr_w = (20.0 + 11.0 + 6.0 + clr_tw).ceil();
    let clr_r = RectF::new(inner.right() - 2.0 - clr_w, inner.y, clr_w, bar_h);
    canvas.fill_rounded_rect(clr_r, 12.0, RgbaColor::new(239, 68, 68, 0.10));
    canvas.stroke_rounded_rect(clr_r.inset(0.5, 0.5), 11.5, RgbaColor::new(239, 68, 68, 0.20), 1.0);
    draw_trash_icon(canvas, RectF::new(clr_r.x + 10.0, clr_r.center_y() - 5.5, 11.0, 11.0), clr_s.color);
    canvas.draw_text(RectF::new(clr_r.x + 27.0, clr_r.y, clr_tw + 4.0, bar_h), "Clear", clr_s);
    hit_map.push(clr_r, NotchHitAction::TabAction("clip:clear".into()));

    let search_r = RectF::new(inner.x + 2.0, inner.y, (clr_r.x - 8.0 - (inner.x + 2.0)).max(120.0), bar_h);
    canvas.fill_rounded_rect(search_r, 12.0, RgbaColor::new(28, 28, 30, 0.90));
    canvas.stroke_rounded_rect(search_r.inset(0.5, 0.5), 11.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
    draw_search_icon(canvas, RectF::new(search_r.x + 10.0, search_r.center_y() - 6.25, 12.5, 12.5), RgbaColor::new(255, 255, 255, 0.40));
    let ph_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.5,
        weight: 400,
        color: RgbaColor::new(255, 255, 255, 0.30),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(search_r.x + 30.5, search_r.y, search_r.w - 40.0, bar_h), "Spotlight Search...", ph_s);

    // 2. Clipboard Cards List (`gap-1.5 = 6px`)
    let list_top = inner.y + bar_h + 6.0;
    canvas.push_clip_rect(RectF::new(inner.x, list_top, inner.w, (inner.bottom() - list_top).max(0.0)));
    let mut y = list_top;
    for (idx, item) in state.items.iter().enumerate() {
        if y >= inner.bottom() {
            break;
        }
        let card_h = 68.0_f32;
        let cr = RectF::new(inner.x, y, inner.w - 2.0, card_h);
        let (bg, border) = if item.pinned {
            (RgbaColor::new(28, 28, 30, 0.95), RgbaColor::new(251, 191, 36, 0.35))
        } else {
            (RgbaColor::new(28, 28, 30, 0.85), RgbaColor::new(255, 255, 255, 0.05))
        };
        canvas.fill_rounded_rect(cr, 16.0, bg);
        canvas.stroke_rounded_rect(cr.inset(0.5, 0.5), 15.5, border, 1.0);

        let cin = cr.inset(11.0, 10.0); // p-2.5 + 1px border
        let hdr_h = 24.0;
        let hcy = cin.y + hdr_h * 0.5;
        let mut bx = cin.x;

        if item.pinned {
            let ps = TextStyle {
                family: FontFamilyKind::Sans,
                size: 9.5,
                weight: 600,
                color: RgbaColor::rgb(252, 211, 77),
                align: TextAlign::Left,
                valign: VAlign::Center,
                tabular_nums: false,
                tracking_em: 0.0,
                no_wrap: true,
            };
            let pw = (12.0 + 9.0 + 4.0 + canvas.measure_text("Pinned", ps, 60.0).width).ceil();
            let pr = RectF::new(bx, hcy - 9.0, pw, 18.0);
            canvas.fill_rounded_rect(pr, 9.0, RgbaColor::new(251, 191, 36, 0.20));
            draw_pin_icon(canvas, RectF::new(pr.x + 6.0, hcy - 4.5, 9.0, 9.0), ps.color);
            canvas.draw_text(RectF::new(pr.x + 19.0, pr.y, pw - 22.0, 18.0), "Pinned", ps);
            bx = pr.right() + 6.0;
        }

        let badge_txt = if item.is_url {
            "Link".into()
        } else {
            format!("{} chars", item.text.len())
        };
        let (bbg, bfg) = if item.is_url {
            (RgbaColor::new(10, 132, 255, 0.20), RgbaColor::rgb(10, 132, 255))
        } else {
            (RgbaColor::new(255, 255, 255, 0.10), RgbaColor::new(255, 255, 255, 0.60))
        };
        let bs = TextStyle {
            family: FontFamilyKind::Sans,
            size: 9.5,
            weight: 600,
            color: bfg,
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let bw = (16.0 + 10.0 + 4.0 + canvas.measure_text(&badge_txt, bs, 90.0).width).ceil();
        let br = RectF::new(bx, hcy - 9.0, bw, 18.0);
        canvas.fill_rounded_rect(br, 9.0, bbg);
        if item.is_url {
            canvas.stroke_rounded_rect(RectF::new(br.x + 8.0, hcy - 2.5, 5.5, 5.0), 2.0, bfg, 1.1);
            canvas.stroke_rounded_rect(RectF::new(br.x + 11.5, hcy - 2.5, 5.5, 5.0), 2.0, bfg, 1.1);
        } else {
            canvas.stroke_rounded_rect(RectF::new(br.x + 8.5, hcy - 4.5, 8.0, 9.0), 1.4, bfg, 1.1);
        }
        canvas.draw_text(RectF::new(br.x + 22.0, br.y, bw - 26.0, 18.0), &badge_txt, bs);
        bx = br.right() + 6.0;

        let ago_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.0,
            weight: 500,
            color: RgbaColor::new(255, 255, 255, 0.35),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text(RectF::new(bx, cin.y, 90.0, hdr_h), &item.time_ago, ago_s);

        // Right 3 action buttons (`w-6 h-6 rounded-lg`, `gap-1 = 4px`): [Pin] [Copy] [Trash]
        let del_r = RectF::new(cin.right() - 24.0, cin.y, 24.0, 24.0);
        let cpy_r = RectF::new(del_r.x - 4.0 - 24.0, cin.y, 24.0, 24.0);
        let pin_r = RectF::new(cpy_r.x - 4.0 - 24.0, cin.y, 24.0, 24.0);
        if item.pinned {
            canvas.fill_rounded_rect(pin_r, 8.0, RgbaColor::new(251, 191, 36, 0.20));
        }
        draw_pin_icon(
            canvas,
            pin_r.inset(6.25, 6.25),
            if item.pinned { RgbaColor::rgb(252, 211, 77) } else { RgbaColor::new(255, 255, 255, 0.35) },
        );
        draw_copy_icon(canvas, cpy_r.inset(6.0, 6.0), RgbaColor::new(255, 255, 255, 0.40));
        draw_trash_icon(canvas, del_r.inset(6.0, 6.0), RgbaColor::new(255, 255, 255, 0.18));
        hit_map.push(pin_r, NotchHitAction::TabAction(format!("clip:pin:{idx}")));
        hit_map.push(cpy_r, NotchHitAction::TabAction(format!("clip:copy:{idx}")));
        hit_map.push(del_r, NotchHitAction::TabAction(format!("clip:del:{idx}")));

        // Body text (`text-[11.5px] text-white/80 leading-snug`)
        let body_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 400,
            color: RgbaColor::new(255, 255, 255, 0.80),
            align: TextAlign::Left,
            valign: VAlign::Top,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: false,
        };
        canvas.draw_text(
            RectF::new(cin.x, cin.y + hdr_h + 6.0, cin.w, (cin.bottom() - (cin.y + hdr_h + 6.0)).max(16.0)),
            &item.text,
            body_s,
        );

        y += card_h + 6.0;
    }
    canvas.pop_clip();
}
