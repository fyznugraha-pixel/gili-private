use crate::icons::draw_settings_icon;
use crate::model::{DecodedBitmap, NotchHitAction, NotchHitMap};
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ShelfFileKind {
    Document,
    Image,
    Archive,
    Code,
    Generic,
}

#[derive(Debug, Clone)]
pub struct ShelfFileCard {
    pub path: String,
    pub name: String,
    pub ext_badge: String,
    pub size_label: String,
    pub kind: ShelfFileKind,
    pub thumbnail: Option<DecodedBitmap>,
}

#[derive(Debug, Clone)]
pub struct ShelfTabState {
    pub files: Vec<ShelfFileCard>,
}

impl Default for ShelfTabState {
    fn default() -> Self {
        Self {
            files: vec![
                ShelfFileCard {
                    path: String::new(),
                    name: "gili-roadmap.pdf".into(),
                    ext_badge: "PDF".into(),
                    size_label: "1.4 MB".into(),
                    kind: ShelfFileKind::Document,
                    thumbnail: None,
                },
                ShelfFileCard {
                    path: String::new(),
                    name: "notch-preview.png".into(),
                    ext_badge: "PNG".into(),
                    size_label: "420 KB".into(),
                    kind: ShelfFileKind::Image,
                    thumbnail: None,
                },
                ShelfFileCard {
                    path: String::new(),
                    name: "release-assets.zip".into(),
                    ext_badge: "ZIP".into(),
                    size_label: "18.2 MB".into(),
                    kind: ShelfFileKind::Archive,
                    thumbnail: None,
                },
            ],
        }
    }
}

fn draw_phone_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let r = rect.inset(rect.w * 0.20, rect.h * 0.08);
    canvas.stroke_rounded_rect(r, 2.0, color, sw);
    canvas.fill_circle(PointF::new(rect.center_x(), r.bottom() - 2.2), 0.75, color);
}

fn draw_trash_icon(canvas: &mut GfxCanvas<'_>, rect: RectF, color: RgbaColor, sw: f32) {
    let x = rect.x;
    let y = rect.y;
    let w = rect.w;
    let h = rect.h;
    canvas.draw_line(PointF::new(x + w * 0.14, y + h * 0.25), PointF::new(x + w * 0.86, y + h * 0.25), color, sw, true);
    canvas.draw_line(PointF::new(x + w * 0.36, y + h * 0.14), PointF::new(x + w * 0.64, y + h * 0.14), color, sw, true);
    canvas.stroke_rounded_rect(RectF::new(x + w * 0.22, y + h * 0.25, w * 0.56, h * 0.62), 1.5, color, sw);
    canvas.draw_line(PointF::new(x + w * 0.42, y + h * 0.44), PointF::new(x + w * 0.42, y + h * 0.70), color, sw, true);
    canvas.draw_line(PointF::new(x + w * 0.58, y + h * 0.44), PointF::new(x + w * 0.58, y + h * 0.70), color, sw, true);
}

fn draw_file_kind_icon(canvas: &mut GfxCanvas<'_>, center: PointF, kind: ShelfFileKind) {
    let (r, col) = match kind {
        ShelfFileKind::Document => (RectF::new(center.x - 10.0, center.y - 12.0, 20.0, 24.0), RgbaColor::new(255, 255, 255, 0.90)),
        ShelfFileKind::Archive => (RectF::new(center.x - 11.0, center.y - 10.0, 22.0, 20.0), RgbaColor::rgb(252, 211, 77)),
        ShelfFileKind::Image => (RectF::new(center.x - 11.0, center.y - 10.0, 22.0, 20.0), RgbaColor::rgb(125, 211, 252)),
        ShelfFileKind::Code => (RectF::new(center.x - 11.0, center.y - 10.0, 22.0, 20.0), RgbaColor::new(255, 255, 255, 0.90)),
        ShelfFileKind::Generic => (RectF::new(center.x - 10.0, center.y - 12.0, 20.0, 24.0), RgbaColor::new(255, 255, 255, 0.60)),
    };
    match kind {
        ShelfFileKind::Document | ShelfFileKind::Generic => {
            canvas.stroke_rounded_rect(r, 2.5, col, 1.8);
            canvas.draw_line(PointF::new(r.x + 4.5, r.y + 9.0), PointF::new(r.right() - 4.5, r.y + 9.0), col, 1.6, true);
            canvas.draw_line(PointF::new(r.x + 4.5, r.y + 13.5), PointF::new(r.right() - 4.5, r.y + 13.5), col, 1.6, true);
            canvas.draw_line(PointF::new(r.x + 4.5, r.y + 18.0), PointF::new(r.right() - 7.5, r.y + 18.0), col, 1.6, true);
        }
        ShelfFileKind::Archive => {
            canvas.stroke_rounded_rect(RectF::new(r.x, r.y, r.w, 6.0), 1.5, col, 1.8);
            canvas.stroke_rounded_rect(RectF::new(r.x + 1.5, r.y + 6.0, r.w - 3.0, r.h - 6.0), 1.5, col, 1.8);
            canvas.draw_line(PointF::new(center.x - 3.0, r.y + 11.5), PointF::new(center.x + 3.0, r.y + 11.5), col, 1.8, true);
        }
        _ => {
            canvas.stroke_rounded_rect(r, 2.5, col, 1.8);
            canvas.fill_circle(PointF::new(r.x + 6.0, r.y + 6.0), 2.0, col);
        }
    }
}

/// Exact port of `DropShelfPanel.tsx` Filled State inside expanded `PanelFrame`.
pub fn paint_shelf_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &ShelfTabState,
    _is_light: bool,
    hit_map: &mut NotchHitMap,
) {
    let inner = RectF::new(
        content_rect.x + 24.0,
        content_rect.y,
        (content_rect.w - 48.0).max(0.0),
        (content_rect.h - 4.0).max(0.0),
    );

    // 1. Toolbar (`mt-0.5 mb-1.5 h-[28px]`)
    let bar_y = inner.y + 2.0;
    let bar_h = 28.0;
    let bar_cy = bar_y + bar_h * 0.5;

    // Left file count pill
    let cnt_txt = format!("{} {}", state.files.len(), if state.files.len() == 1 { "file" } else { "files" });
    let cnt_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 500,
        color: RgbaColor::rgb(228, 228, 231),
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let cnt_w = (canvas.measure_text(&cnt_txt, cnt_s, 100.0).width + 20.0).ceil();
    let cnt_r = RectF::new(inner.x, bar_cy - 10.5, cnt_w, 21.0);
    canvas.fill_rounded_rect(cnt_r, 10.5, RgbaColor::new(255, 255, 255, 0.07));
    canvas.stroke_rounded_rect(cnt_r.inset(0.5, 0.5), 10.0, RgbaColor::new(255, 255, 255, 0.08), 1.0);
    canvas.draw_text(cnt_r, &cnt_txt, cnt_s);

    // Right action buttons (`gap-2 = 8px`, `h-[26px] rounded-lg`)
    let btn_y = bar_cy - 13.0;
    let mut rx = inner.right();

    // Settings square button (`26x26`)
    rx -= 26.0;
    let set_r = RectF::new(rx, btn_y, 26.0, 26.0);
    canvas.fill_rounded_rect(set_r, 8.0, RgbaColor::new(255, 255, 255, 0.04));
    draw_settings_icon(canvas, set_r.inset(6.75, 6.75), RgbaColor::rgb(212, 212, 216), 1.3);
    hit_map.push(set_r, NotchHitAction::ToggleSettings);
    rx -= 8.0;

    // Clear button (`bg-rose-500/10 text-rose-400`)
    let clr_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 500,
        color: RgbaColor::rgb(251, 113, 133),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let clr_tw = canvas.measure_text("Clear", clr_s, 80.0).width;
    let clr_w = (20.0 + 11.5 + 6.0 + clr_tw).ceil();
    rx -= clr_w;
    let clr_r = RectF::new(rx, btn_y, clr_w, 26.0);
    canvas.fill_rounded_rect(clr_r, 8.0, RgbaColor::new(244, 63, 94, 0.10));
    draw_trash_icon(canvas, RectF::new(clr_r.x + 10.0, bar_cy - 5.75, 11.5, 11.5), clr_s.color, 1.2);
    canvas.draw_text(RectF::new(clr_r.x + 27.5, clr_r.y, clr_tw + 4.0, 26.0), "Clear", clr_s);
    hit_map.push(clr_r, NotchHitAction::TabAction("shelf:clear".into()));
    rx -= 8.0;

    // Select All button
    let sel_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 500,
        color: RgbaColor::rgb(212, 212, 216),
        align: TextAlign::Center,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let sel_w = (canvas.measure_text("Select All", sel_s, 100.0).width + 20.0).ceil();
    rx -= sel_w;
    let sel_r = RectF::new(rx, btn_y, sel_w, 26.0);
    canvas.fill_rounded_rect(sel_r, 8.0, RgbaColor::new(255, 255, 255, 0.04));
    canvas.draw_text(sel_r, "Select All", sel_s);
    rx -= 8.0;

    // Receive from Phone button
    let rec_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 500,
        color: RgbaColor::rgb(228, 228, 231),
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let rec_tw = canvas.measure_text("Receive from Phone", rec_s, 140.0).width;
    let rec_w = (20.0 + 12.5 + 6.0 + rec_tw).ceil();
    rx -= rec_w;
    let rec_r = RectF::new(rx, btn_y, rec_w, 26.0);
    canvas.fill_rounded_rect(rec_r, 8.0, RgbaColor::new(255, 255, 255, 0.05));
    canvas.stroke_rounded_rect(rec_r.inset(0.5, 0.5), 7.5, RgbaColor::new(255, 255, 255, 0.08), 1.0);
    draw_phone_icon(canvas, RectF::new(rec_r.x + 10.0, bar_cy - 6.25, 12.5, 12.5), rec_s.color, 1.3);
    canvas.draw_text(RectF::new(rec_r.x + 28.5, rec_r.y, rec_tw + 4.0, 26.0), "Receive from Phone", rec_s);
    rx -= 8.0;

    // Send to Phone primary button (`bg-[#3882F6]`)
    let snd_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 11.0,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Center,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    let snd_tw = canvas.measure_text("Send to Phone", snd_s, 120.0).width;
    let snd_w = (20.0 + 12.5 + 6.0 + snd_tw).ceil();
    rx -= snd_w;
    let snd_r = RectF::new(rx, btn_y, snd_w, 26.0);
    canvas.fill_rounded_rect(snd_r, 8.0, RgbaColor::rgb(56, 130, 246));
    draw_phone_icon(canvas, RectF::new(snd_r.x + 10.0, bar_cy - 6.25, 12.5, 12.5), RgbaColor::WHITE, 1.4);
    canvas.draw_text(RectF::new(snd_r.x + 28.5, snd_r.y, snd_tw + 4.0, 26.0), "Send to Phone", snd_s);

    // 2. Horizontal File Cards Row (`flex-1 flex items-center`, cards `138x(94 + 4 + 30)`)
    let row_area_y = bar_y + bar_h + 6.0;
    let row_area_h = (inner.bottom() - row_area_y).max(120.0);
    let total_card_h = 128.0_f32;
    let card_y = row_area_y + ((row_area_h - total_card_h) * 0.5).max(0.0);
    let card_w = 138.0_f32;
    let thumb_h = 94.0_f32;
    let gap = 10.0_f32;

    canvas.push_clip_rect(RectF::new(inner.x, row_area_y, inner.w, row_area_h + 2.0));
    let mut cx = inner.x;
    for (idx, file) in state.files.iter().enumerate() {
        if cx > inner.right() {
            break;
        }
        let tr = RectF::new(cx, card_y, card_w, thumb_h);
        canvas.fill_rounded_rect(tr, 14.0, RgbaColor::rgb(18, 18, 23));
        canvas.stroke_rounded_rect(tr.inset(0.5, 0.5), 13.5, RgbaColor::new(255, 255, 255, 0.10), 1.0);
        hit_map.push(
            RectF::new(cx, card_y, card_w, total_card_h),
            NotchHitAction::TabAction(format!("shelf:open:{idx}")),
        );
        let rm_r = RectF::new(tr.right() - 22.0, tr.y + 4.0, 18.0, 18.0);
        canvas.fill_circle(PointF::new(rm_r.center_x(), rm_r.center_y()), 8.0, RgbaColor::new(0, 0, 0, 0.55));
        canvas.draw_line(PointF::new(rm_r.center_x() - 3.0, rm_r.center_y() - 3.0), PointF::new(rm_r.center_x() + 3.0, rm_r.center_y() + 3.0), RgbaColor::new(255, 255, 255, 0.8), 1.2, true);
        canvas.draw_line(PointF::new(rm_r.center_x() + 3.0, rm_r.center_y() - 3.0), PointF::new(rm_r.center_x() - 3.0, rm_r.center_y() + 3.0), RgbaColor::new(255, 255, 255, 0.8), 1.2, true);
        hit_map.push(rm_r, NotchHitAction::TabAction(format!("shelf:remove:{idx}")));

        if let Some(bmp) = &file.thumbnail {
            // `object-contain p-1.5` (6px pad)
            let avail_h = thumb_h - 12.0;
            let avail_w = card_w - 12.0;
            let side = avail_h.min(avail_w);
            let dst = RectF::new(tr.center_x() - side * 0.5, tr.center_y() - side * 0.5, side, side);
            canvas.draw_bitmap_bgra(dst, bmp.width, bmp.height, &bmp.bgra_premul, 1.0);
        } else {
            draw_file_kind_icon(canvas, PointF::new(tr.center_x(), tr.center_y()), file.kind);
        }

        // Caption (`gap-1 = 4px` below thumb, `px-0.5`)
        let cap_y = tr.bottom() + 4.0;
        let name_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.5,
            weight: 500,
            color: RgbaColor::new(255, 255, 255, 0.90),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text_ellipsis(RectF::new(cx + 2.0, cap_y, card_w - 4.0, 14.0), &file.name, name_s);

        let meta_y = cap_y + 16.0;
        let badge_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 8.5,
            weight: 600,
            color: RgbaColor::rgb(212, 212, 216),
            align: TextAlign::Center,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.05,
            no_wrap: true,
        };
        let bw = (canvas.measure_text(&file.ext_badge, badge_s, 44.0).width + 8.0).ceil();
        let br = RectF::new(cx + 2.0, meta_y, bw, 13.0);
        canvas.fill_rounded_rect(br, 4.0, RgbaColor::new(255, 255, 255, 0.08));
        canvas.draw_text(br, &file.ext_badge, badge_s);

        let sz_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.0,
            weight: 400,
            color: RgbaColor::rgb(161, 161, 170),
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: true,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text_ellipsis(
            RectF::new(br.right() + 6.0, meta_y, (cx + card_w - br.right() - 8.0).max(20.0), 13.0),
            &file.size_label,
            sz_s,
        );

        cx += card_w + gap;
    }

    // Add Tile (`138x94 rounded-[14px] border-dashed border-white/15`)
    if cx < inner.right() {
        let add_r = RectF::new(cx, card_y, card_w, thumb_h);
        canvas.stroke_rounded_rect(add_r.inset(0.5, 0.5), 13.5, RgbaColor::new(255, 255, 255, 0.14), 1.0);
        let pc = PointF::new(add_r.center_x(), add_r.center_y() - 9.0);
        canvas.fill_circle(pc, 14.0, RgbaColor::new(255, 255, 255, 0.05));
        let fg = RgbaColor::rgb(161, 161, 170);
        canvas.draw_line(PointF::new(pc.x - 5.0, pc.y), PointF::new(pc.x + 5.0, pc.y), fg, 1.6, true);
        canvas.draw_line(PointF::new(pc.x, pc.y - 5.0), PointF::new(pc.x, pc.y + 5.0), fg, 1.6, true);
        let add_s = TextStyle {
            family: FontFamilyKind::Sans,
            size: 10.5,
            weight: 500,
            color: fg,
            align: TextAlign::Center,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        canvas.draw_text(RectF::new(add_r.x + 6.0, pc.y + 18.0, add_r.w - 12.0, 16.0), "Drag files to add", add_s);
    }
    canvas.pop_clip();
}
