use crate::controls::{text_style, SettingsPalette};
use crate::model::{HitAction, Language, NotchAnchorPos, SettingsHitMap};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{PointF, RectF, TextAlign};

fn pos_label(pos: NotchAnchorPos, is_id: bool) -> &'static str {
    match (pos, is_id) {
        (NotchAnchorPos::TopLeft, true) => "Pojok Kiri Atas",
        (NotchAnchorPos::TopLeft, false) => "Top Left",
        (NotchAnchorPos::Top, true) => "Atas Tengah",
        (NotchAnchorPos::Top, false) => "Top Center",
        (NotchAnchorPos::TopRight, true) => "Pojok Kanan Atas",
        (NotchAnchorPos::TopRight, false) => "Top Right",
        (NotchAnchorPos::Left, true) => "Kiri Tengah",
        (NotchAnchorPos::Left, false) => "Left Center",
        (NotchAnchorPos::Right, true) => "Kanan Tengah",
        (NotchAnchorPos::Right, false) => "Right Center",
        (NotchAnchorPos::BottomLeft, true) => "Pojok Kiri Bawah",
        (NotchAnchorPos::BottomLeft, false) => "Bottom Left",
        (NotchAnchorPos::Bottom, true) => "Bawah Tengah",
        (NotchAnchorPos::Bottom, false) => "Bottom Center",
        (NotchAnchorPos::BottomRight, true) => "Pojok Kanan Bawah",
        (NotchAnchorPos::BottomRight, false) => "Bottom Right",
    }
}

fn pos_action_id(pos: NotchAnchorPos) -> &'static str {
    match pos {
        NotchAnchorPos::TopLeft => "ap:pos:top_left",
        NotchAnchorPos::Top => "ap:pos:top",
        NotchAnchorPos::TopRight => "ap:pos:top_right",
        NotchAnchorPos::Left => "ap:pos:left",
        NotchAnchorPos::Right => "ap:pos:right",
        NotchAnchorPos::BottomLeft => "ap:pos:bottom_left",
        NotchAnchorPos::Bottom => "ap:pos:bottom",
        NotchAnchorPos::BottomRight => "ap:pos:bottom_right",
    }
}

fn pos_arrow(pos: NotchAnchorPos) -> &'static str {
    match pos {
        NotchAnchorPos::TopLeft => "↖",
        NotchAnchorPos::Top => "↑",
        NotchAnchorPos::TopRight => "↗",
        NotchAnchorPos::Left => "←",
        NotchAnchorPos::Right => "→",
        NotchAnchorPos::BottomLeft => "↙",
        NotchAnchorPos::Bottom => "↓",
        NotchAnchorPos::BottomRight => "↘",
    }
}

fn ear_note(pos: NotchAnchorPos, is_id: bool) -> &'static str {
    match (pos, is_id) {
        (NotchAnchorPos::Top, true) => "2 telinga bezel atas • Buka ke bawah",
        (NotchAnchorPos::Top, false) => "2 top bezel ears • Expands down",
        (NotchAnchorPos::Bottom, true) => "2 telinga bezel bawah • Buka ke atas",
        (NotchAnchorPos::Bottom, false) => "2 bottom bezel ears • Expands up",
        (NotchAnchorPos::Left, true) => "2 telinga bezel kiri • Buka ke kanan",
        (NotchAnchorPos::Left, false) => "2 left bezel ears • Expands right",
        (NotchAnchorPos::Right, true) => "2 telinga bezel kanan • Buka ke kiri",
        (NotchAnchorPos::Right, false) => "2 right bezel ears • Expands left",
        (NotchAnchorPos::TopLeft, true) => "1 telinga kanan • Buka ke kanan-bawah",
        (NotchAnchorPos::TopLeft, false) => "1 right ear • Expands bottom-right",
        (NotchAnchorPos::TopRight, true) => "1 telinga kiri • Buka ke kiri-bawah",
        (NotchAnchorPos::TopRight, false) => "1 left ear • Expands bottom-left",
        (NotchAnchorPos::BottomLeft, true) => "1 telinga kanan • Buka ke kanan-atas",
        (NotchAnchorPos::BottomLeft, false) => "1 right ear • Expands top-right",
        (NotchAnchorPos::BottomRight, true) => "1 telinga kiri • Buka ke kiri-atas",
        (NotchAnchorPos::BottomRight, false) => "1 left ear • Expands top-left",
    }
}

fn sample_cubic(p0: (f32, f32), p1: (f32, f32), p2: (f32, f32), p3: (f32, f32), steps: usize, out: &mut Vec<PointF>, ox: f32, oy: f32, sx: f32, sy: f32) {
    for i in 1..=steps {
        let t = i as f32 / steps as f32;
        let u = 1.0 - t;
        let x = u * u * u * p0.0 + 3.0 * u * u * t * p1.0 + 3.0 * u * t * t * p2.0 + t * t * t * p3.0;
        let y = u * u * u * p0.1 + 3.0 * u * u * t * p1.1 + 3.0 * u * t * t * p2.1 + t * t * t * p3.1;
        out.push(PointF::new(ox + x * sx, oy + y * sy));
    }
}

fn draw_anchored_notch_diagram(
    canvas: &mut GfxCanvas<'_>,
    ox: f32,
    oy: f32,
    sx: f32,
    sy: f32,
    fill: RgbaColor,
    stroke: RgbaColor,
    stroke_w: f32,
) {
    // M 18 3 H 26 C 29 3 31 5 32 8 V 16 C 32 23 37 28 44 28 C 51 28 56 23 56 16 V 8 C 57 5 59 3 62 3 H 66
    let mut pts = Vec::with_capacity(32);
    pts.push(PointF::new(ox + 18.0 * sx, oy + 3.0 * sy));
    pts.push(PointF::new(ox + 26.0 * sx, oy + 3.0 * sy));
    sample_cubic((26.0, 3.0), (29.0, 3.0), (31.0, 5.0), (32.0, 8.0), 5, &mut pts, ox, oy, sx, sy);
    pts.push(PointF::new(ox + 32.0 * sx, oy + 16.0 * sy));
    sample_cubic((32.0, 16.0), (32.0, 23.0), (37.0, 28.0), (44.0, 28.0), 6, &mut pts, ox, oy, sx, sy);
    sample_cubic((44.0, 28.0), (51.0, 28.0), (56.0, 23.0), (56.0, 16.0), 6, &mut pts, ox, oy, sx, sy);
    sample_cubic((56.0, 8.0), (57.0, 5.0), (59.0, 3.0), (62.0, 3.0), 5, &mut pts, ox, oy, sx, sy);
    pts.push(PointF::new(ox + 66.0 * sx, oy + 3.0 * sy));

    canvas.fill_polygon(&pts, fill);
    canvas.draw_polyline(&pts, stroke, stroke_w, true, false);
}

pub fn paint_shape_cards(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    is_island: bool,
    is_id: bool,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let card_w = (w - 10.0) * 0.5;
    let card_h = 80.0;
    let blue = RgbaColor::rgb(56, 130, 246);

    for (idx, island_card) in [false, true].into_iter().enumerate() {
        let cx = x + (idx as f32) * (card_w + 10.0);
        let rect = RectF::new(cx, y, card_w, card_h);
        let selected = is_island == island_card;
        let bg = if selected {
            RgbaColor::new(56, 130, 246, 0.08)
        } else if pal.is_light {
            RgbaColor::rgb(250, 250, 250)
        } else {
            RgbaColor::new(255, 255, 255, 0.03)
        };
        let border = if selected { blue } else { pal.card_border };
        canvas.fill_rounded_rect(rect, 14.0, bg);
        canvas.stroke_rounded_rect(rect, 14.0, border, if selected { 1.8 } else { 1.0 });

        // 84x36 diagram centered horizontally
        let sx = rect.center_x() - 42.0;
        let sy = rect.y + 12.0;
        let line_c = if selected {
            if pal.is_light { RgbaColor::new(0, 0, 0, 0.28) } else { RgbaColor::new(255, 255, 255, 0.35) }
        } else if pal.is_light {
            RgbaColor::new(0, 0, 0, 0.18)
        } else {
            RgbaColor::new(255, 255, 255, 0.14)
        };
        canvas.draw_line(PointF::new(sx + 4.0, sy + 3.0), PointF::new(sx + 80.0, sy + 3.0), line_c, 1.5, true);

        let shape_fill = if selected {
            RgbaColor::new(56, 130, 246, if pal.is_light { 0.16 } else { 0.22 })
        } else if pal.is_light {
            RgbaColor::new(0, 0, 0, 0.05)
        } else {
            RgbaColor::new(255, 255, 255, 0.05)
        };
        let shape_stroke = if selected {
            blue
        } else if pal.is_light {
            RgbaColor::new(0, 0, 0, 0.45)
        } else {
            RgbaColor::new(255, 255, 255, 0.32)
        };

        if island_card {
            let pill = RectF::new(sx + 24.0, sy + 11.0, 36.0, 18.0);
            canvas.fill_rounded_rect(pill, 9.0, shape_fill);
            canvas.stroke_rounded_rect(pill, 9.0, shape_stroke, 2.0);
        } else {
            draw_anchored_notch_diagram(canvas, sx, sy, 1.0, 1.0, shape_fill, shape_stroke, 2.0);
        }

        let lbl = match (island_card, is_id) {
            (false, true) => "Menempel",
            (false, false) => "Anchored",
            (true, true) => "Melayang",
            (true, false) => "Floating",
        };
        let lcolor = if selected {
            if pal.is_light { RgbaColor::rgb(0, 122, 255) } else { RgbaColor::WHITE }
        } else if pal.is_light {
            RgbaColor::rgb(99, 99, 102)
        } else {
            RgbaColor::rgb(161, 161, 170)
        };
        let mut st = text_style(12.0, if selected { 600 } else { 500 }, lcolor);
        st.align = TextAlign::Center;
        canvas.draw_text(RectF::new(rect.x, sy + 44.0, rect.w, 16.0), lbl, st);

        hits.push(
            rect,
            HitAction::ContentAction(if island_card { "shape:island" } else { "shape:notch" }),
            true,
        );
    }

    card_h
}

pub fn paint_position_selector(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    pos: NotchAnchorPos,
    is_island: bool,
    lang: Language,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    let is_id = lang == Language::Id;
    let preview_box_h = 196.0;
    let preview_box = RectF::new(x, y, w, preview_box_h);
    let box_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.03) } else { RgbaColor::rgb(12, 12, 16) };
    canvas.fill_rounded_rect(preview_box, 14.0, box_bg);
    canvas.stroke_rounded_rect(preview_box, 14.0, pal.card_border, 1.0);

    // 260 x 146.5 screen preview canvas centered
    let scr_w = 260.0_f32.min(w - 20.0);
    let scr_h = scr_w * (124.0 / 220.0);
    let scr = RectF::new(preview_box.center_x() - scr_w * 0.5, preview_box.y + 10.0, scr_w, scr_h);
    canvas.fill_rounded_rect(scr, 10.0, RgbaColor::rgb(16, 18, 26));
    canvas.stroke_rounded_rect(scr, 10.0, RgbaColor::new(255, 255, 255, 0.15), 1.0);

    let sx = scr_w / 220.0;
    let sy = scr_h / 124.0;
    canvas.draw_line(
        PointF::new(scr.x + 110.0 * sx, scr.y),
        PointF::new(scr.x + 110.0 * sx, scr.bottom()),
        RgbaColor::new(255, 255, 255, 0.04), 1.0, false,
    );
    canvas.draw_line(
        PointF::new(scr.x, scr.y + 62.0 * sy),
        PointF::new(scr.right(), scr.y + 62.0 * sy),
        RgbaColor::new(255, 255, 255, 0.04), 1.0, false,
    );

    // Ghost expanded box + notch pill
    let exp_rect = match pos {
        NotchAnchorPos::Top => RectF::new(55.0, if is_island { 7.0 } else { 1.0 }, 110.0, 54.0),
        NotchAnchorPos::TopLeft => RectF::new(if is_island { 8.0 } else { 1.0 }, if is_island { 7.0 } else { 1.0 }, 106.0, 54.0),
        NotchAnchorPos::TopRight => RectF::new(if is_island { 106.0 } else { 113.0 }, if is_island { 7.0 } else { 1.0 }, 106.0, 54.0),
        NotchAnchorPos::Left => RectF::new(if is_island { 7.0 } else { 1.0 }, 32.0, 104.0, 60.0),
        NotchAnchorPos::Right => RectF::new(if is_island { 109.0 } else { 115.0 }, 32.0, 104.0, 60.0),
        NotchAnchorPos::BottomLeft => RectF::new(if is_island { 8.0 } else { 1.0 }, if is_island { 63.0 } else { 69.0 }, 106.0, 54.0),
        NotchAnchorPos::Bottom => RectF::new(55.0, if is_island { 63.0 } else { 69.0 }, 110.0, 54.0),
        NotchAnchorPos::BottomRight => RectF::new(if is_island { 106.0 } else { 113.0 }, if is_island { 63.0 } else { 69.0 }, 106.0, 54.0),
    };
    let abs_exp = RectF::new(scr.x + exp_rect.x * sx, scr.y + exp_rect.y * sy, exp_rect.w * sx, exp_rect.h * sy);
    canvas.fill_rounded_rect(abs_exp, 8.0, RgbaColor::new(56, 130, 246, 0.08));
    canvas.stroke_rounded_rect(abs_exp, 8.0, RgbaColor::new(56, 130, 246, 0.45), 1.0);

    let notch_r = match pos {
        NotchAnchorPos::Top => RectF::new(82.0, if is_island { 7.0 } else { 0.0 }, 56.0, 15.0),
        NotchAnchorPos::TopLeft => RectF::new(if is_island { 8.0 } else { 0.0 }, if is_island { 7.0 } else { 0.0 }, 56.0, 15.0),
        NotchAnchorPos::TopRight => RectF::new(if is_island { 158.0 } else { 164.0 }, if is_island { 7.0 } else { 0.0 }, 56.0, 15.0),
        NotchAnchorPos::Left => RectF::new(if is_island { 7.0 } else { 0.0 }, 38.0, 17.0, 48.0),
        NotchAnchorPos::Right => RectF::new(if is_island { 197.0 } else { 203.0 }, 38.0, 17.0, 48.0),
        NotchAnchorPos::BottomLeft => RectF::new(if is_island { 8.0 } else { 0.0 }, if is_island { 103.0 } else { 109.0 }, 56.0, 15.0),
        NotchAnchorPos::Bottom => RectF::new(82.0, if is_island { 103.0 } else { 109.0 }, 56.0, 15.0),
        NotchAnchorPos::BottomRight => RectF::new(if is_island { 158.0 } else { 164.0 }, if is_island { 103.0 } else { 109.0 }, 56.0, 15.0),
    };
    let abs_n = RectF::new(scr.x + notch_r.x * sx, scr.y + notch_r.y * sy, notch_r.w * sx, notch_r.h * sy);
    canvas.fill_rounded_rect(abs_n, 7.0, RgbaColor::rgb(9, 9, 11));
    canvas.stroke_rounded_rect(abs_n, 7.0, RgbaColor::rgb(56, 130, 246), 1.4);

    // 8 Clickable Anchor Hotspots
    let hotspots = [
        (NotchAnchorPos::TopLeft, 22.0, 10.0),
        (NotchAnchorPos::Top, 110.0, 10.0),
        (NotchAnchorPos::TopRight, 198.0, 10.0),
        (NotchAnchorPos::Left, 11.0, 62.0),
        (NotchAnchorPos::Right, 209.0, 62.0),
        (NotchAnchorPos::BottomLeft, 22.0, 114.0),
        (NotchAnchorPos::Bottom, 110.0, 114.0),
        (NotchAnchorPos::BottomRight, 198.0, 114.0),
    ];
    for (hp, hcx, hcy) in hotspots {
        let selected = hp == pos;
        let pt = PointF::new(scr.x + hcx * sx, scr.y + hcy * sy);
        let rad = if selected { 4.2 * sx } else { 3.2 * sx };
        let fill = if selected { RgbaColor::rgb(56, 130, 246) } else { RgbaColor::new(255, 255, 255, 0.28) };
        let stroke = if selected { RgbaColor::WHITE } else { RgbaColor::new(0, 0, 0, 0.50) };
        canvas.fill_circle(pt, rad, fill);
        canvas.stroke_circle(pt, rad, stroke, if selected { 1.3 * sx } else { 1.0 * sx });
        let hit_rad = (rad + 7.0).max(11.0);
        hits.push(
            RectF::new(pt.x - hit_rad, pt.y - hit_rad, hit_rad * 2.0, hit_rad * 2.0),
            HitAction::ContentAction(pos_action_id(hp)),
            true,
        );
    }

    // Active position info row under canvas
    let info_y = scr.bottom() + 8.0;
    canvas.draw_text(
        RectF::new(scr.x + 4.0, info_y, 100.0, 16.0),
        pos_label(pos, is_id),
        text_style(11.0, 600, if pal.is_light { RgbaColor::rgb(38, 38, 38) } else { RgbaColor::new(255, 255, 255, 0.90) }),
    );
    let mut est = text_style(10.0, 500, RgbaColor::rgb(56, 130, 246));
    est.align = TextAlign::Right;
    canvas.draw_text(
        RectF::new(scr.x + 80.0, info_y, scr.w - 84.0, 16.0),
        ear_note(pos, is_id),
        est,
    );

    // 3x3 Position Button Grid
    let gy = preview_box.bottom() + 10.0;
    let col_w = (w - 12.0) / 3.0;
    let btn_h = 30.0;
    let slots: [Option<NotchAnchorPos>; 9] = [
        Some(NotchAnchorPos::TopLeft),
        Some(NotchAnchorPos::Top),
        Some(NotchAnchorPos::TopRight),
        Some(NotchAnchorPos::Left),
        None,
        Some(NotchAnchorPos::Right),
        Some(NotchAnchorPos::BottomLeft),
        Some(NotchAnchorPos::Bottom),
        Some(NotchAnchorPos::BottomRight),
    ];

    for (idx, slot) in slots.iter().enumerate() {
        let col = (idx % 3) as f32;
        let row = (idx / 3) as f32;
        let brect = RectF::new(x + col * (col_w + 6.0), gy + row * (btn_h + 6.0), col_w, btn_h);
        match slot {
            None => {
                let cbg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.015) } else { RgbaColor::new(255, 255, 255, 0.01) };
                let cbd = if pal.is_light { RgbaColor::new(0, 0, 0, 0.10) } else { RgbaColor::new(255, 255, 255, 0.06) };
                canvas.fill_rounded_rect(brect, 9.0, cbg);
                canvas.stroke_rounded_rect(brect, 9.0, cbd, 1.0);
                let mut st = text_style(10.0, 500, if pal.is_light { RgbaColor::rgb(163, 163, 163) } else { RgbaColor::new(255, 255, 255, 0.25) });
                st.align = TextAlign::Center;
                canvas.draw_text(brect, if is_id { "Layar" } else { "Screen" }, st);
            }
            Some(p) => {
                let selected = *p == pos;
                let bg = if selected {
                    RgbaColor::rgb(56, 130, 246)
                } else if pal.is_light {
                    RgbaColor::new(0, 0, 0, 0.04)
                } else {
                    RgbaColor::rgb(23, 23, 29)
                };
                canvas.fill_rounded_rect(brect, 9.0, bg);
                if !selected {
                    let bd = if pal.is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::new(255, 255, 255, 0.05) };
                    canvas.stroke_rounded_rect(brect, 9.0, bd, 1.0);
                }
                let fg = if selected {
                    RgbaColor::WHITE
                } else if pal.is_light {
                    RgbaColor::rgb(64, 64, 64)
                } else {
                    RgbaColor::new(255, 255, 255, 0.75)
                };
                let label = format!("{}  {}", pos_arrow(*p), pos_label(*p, is_id));
                let mut st = text_style(11.0, 500, fg);
                st.align = TextAlign::Center;
                canvas.draw_text_ellipsis(brect.inset(6.0, 0.0), &label, st);
                hits.push(brect, HitAction::ContentAction(pos_action_id(*p)), true);
            }
        }
    }

    preview_box_h + 10.0 + (btn_h * 3.0 + 12.0)
}
