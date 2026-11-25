use crate::model::{NavbarModuleView, TaskbarState};
use crate::modules::primitives::{measure_two_line_width, paint_corner_badge, paint_module_shell, paint_two_line_text};
use crate::modules::system_extra::draw_camera_icon;
use crate::renderer::{TaskbarHitAction, TaskbarHitMap, TaskbarPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, SizeF, TextAlign, TextStyle, VAlign};

fn draw_zap(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.25);
    c.draw_polyline(
        &[
            PointF::new(cx + 1.0 * s, cy - 9.0 * s),
            PointF::new(cx - 6.5 * s, cy + 1.0 * s),
            PointF::new(cx, cy + 1.0 * s),
            PointF::new(cx - 1.0 * s, cy + 9.0 * s),
            PointF::new(cx + 6.5 * s, cy - 1.0 * s),
            PointF::new(cx, cy - 1.0 * s),
        ],
        col,
        sw,
        true,
        true,
    );
}

fn draw_calc_glyph(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    c.stroke_rounded_rect(RectF::new(ox + 4.0 * s, oy + 2.5 * s, 16.0 * s, 19.0 * s), 2.0 * s, col, sw);
    c.draw_line(PointF::new(ox + 7.5 * s, oy + 7.0 * s), PointF::new(ox + 16.5 * s, oy + 7.0 * s), col, sw, true);
    for (x, y) in [(8.5, 12.5), (12.0, 12.5), (15.5, 12.5), (8.5, 16.5), (12.0, 16.5), (15.5, 16.5)] {
        c.fill_circle(PointF::new(ox + x * s, oy + y * s), 1.0 * s, col);
    }
}

fn draw_hourglass(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    c.draw_line(PointF::new(cx - 6.0 * s, cy - 8.5 * s), PointF::new(cx + 6.0 * s, cy - 8.5 * s), col, sw, true);
    c.draw_line(PointF::new(cx - 6.0 * s, cy + 8.5 * s), PointF::new(cx + 6.0 * s, cy + 8.5 * s), col, sw, true);
    c.draw_polyline(
        &[
            PointF::new(cx - 5.0 * s, cy - 8.0 * s),
            PointF::new(cx + 5.0 * s, cy + 8.0 * s),
            PointF::new(cx - 5.0 * s, cy + 8.0 * s),
            PointF::new(cx + 5.0 * s, cy - 8.0 * s),
        ],
        col,
        sw,
        true,
        false,
    );
}

fn draw_book_open(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    c.draw_polyline(
        &[
            PointF::new(cx, cy - 5.5 * s),
            PointF::new(cx - 8.0 * s, cy - 7.0 * s),
            PointF::new(cx - 8.0 * s, cy + 6.0 * s),
            PointF::new(cx, cy + 7.5 * s),
            PointF::new(cx + 8.0 * s, cy + 6.0 * s),
            PointF::new(cx + 8.0 * s, cy - 7.0 * s),
            PointF::new(cx, cy - 5.5 * s),
            PointF::new(cx, cy + 7.5 * s),
        ],
        col,
        sw,
        true,
        false,
    );
}

fn draw_align_left(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.25);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    c.draw_line(PointF::new(ox + 3.0 * s, oy + 6.0 * s), PointF::new(ox + 21.0 * s, oy + 6.0 * s), col, sw, true);
    c.draw_line(PointF::new(ox + 3.0 * s, oy + 12.0 * s), PointF::new(ox + 15.0 * s, oy + 12.0 * s), col, sw, true);
    c.draw_line(PointF::new(ox + 3.0 * s, oy + 18.0 * s), PointF::new(ox + 18.0 * s, oy + 18.0 * s), col, sw, true);
}

pub fn measure_tools_extra(
    canvas: &GfxCanvas<'_>,
    canon: &str,
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    if view == NavbarModuleView::Compact || is_vertical {
        return SizeF::new(slot_size, slot_size);
    }
    let d = &state.modules_data.extra;
    let is_id = state.language == Language::Id;
    let w = match canon {
        "tangkap_layar" => {
            let st = TextStyle { family: FontFamilyKind::Sans, size: 10.5, weight: 600, no_wrap: true, ..Default::default() };
            let scr = if is_id { "Layar" } else { "Screen" };
            let aw = canvas.measure_text("Area", st, 60.0).width + 16.0;
            let sw = canvas.measure_text(scr, st, 60.0).width + 16.0;
            20.0 + 16.0 + 7.0 + aw + 4.0 + sw + 2.0
        }
        "peluncur_cepat" => {
            let lbl = if is_id { "Buka cepat..." } else { "Quick open..." };
            let st1 = TextStyle { family: FontFamilyKind::Sans, size: 11.5, weight: 400, no_wrap: true, ..Default::default() };
            let st2 = TextStyle { family: FontFamilyKind::Sans, size: 9.5, weight: 500, no_wrap: true, ..Default::default() };
            let tw = canvas.measure_text(lbl, st1, 95.0).width.min(95.0);
            let bw = canvas.measure_text("Run / Web", st2, 64.0).width + 12.0;
            24.0 + 16.0 + 8.0 + tw + 8.0 + bw + 2.0
        }
        "kalkulator_konverter" => {
            let st1 = TextStyle { family: FontFamilyKind::Sans, size: 11.0, weight: 400, no_wrap: true, ..Default::default() };
            let st2 = TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 700, tabular_nums: true, no_wrap: true, ..Default::default() };
            let res = format!("= {}", d.calc_result);
            let rw = canvas.measure_text(&res, st2, 60.0).width;
            let iw = canvas.measure_text(&d.calc_input, st1, (140.0 - rw - 6.0).max(20.0)).width;
            24.0 + 16.0 + 8.0 + (iw + 6.0 + rw).min(140.0) + 2.0
        }
        "waktu_layar" => {
            let bot = if is_id { "Waktu layar" } else { "Screen time" };
            24.0 + 15.0 + 8.0 + measure_two_line_width(canvas, &d.screen_time_text, 12.0, 700, bot, 10.0, 100.0) + 2.0
        }
        "jadwal_kelas" => {
            let top = if d.next_class_subject.is_empty() {
                if is_id { "Jadwal kelas" } else { "Class schedule" }
            } else {
                d.next_class_subject.as_str()
            };
            let bot = if d.next_class_sub.is_empty() {
                if is_id { "Tambah jadwal" } else { "Add schedule" }
            } else {
                d.next_class_sub.as_str()
            };
            24.0 + 16.0 + 8.0 + measure_two_line_width(canvas, top, 12.0, 600, bot, 10.0, 140.0) + 2.0
        }
        "text_snippet" => {
            let st_code = TextStyle { family: FontFamilyKind::Mono, size: 10.0, weight: 400, no_wrap: true, ..Default::default() };
            let st_txt = TextStyle { family: FontFamilyKind::Sans, size: 11.0, weight: 400, no_wrap: true, ..Default::default() };
            let cw = canvas.measure_text(&d.snippet_code, st_code, 48.0).width + 12.0;
            let tw = canvas.measure_text(&d.snippet_text, st_txt, (145.0 - cw - 6.0).max(20.0)).width;
            24.0 + 16.0 + 8.0 + (cw + 6.0 + tw).min(145.0) + 2.0
        }
        _ => return SizeF::new(0.0, 0.0),
    };
    SizeF::new(w.round(), slot_size)
}

pub fn paint_tools_extra(
    canvas: &mut GfxCanvas<'_>,
    canon: &str,
    view: NavbarModuleView,
    rect: RectF,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let d = &state.modules_data.extra;
    let is_id = state.language == Language::Id;
    let zinc200 = if pal.is_light { pal.fg_primary } else { RgbaColor::rgb(228, 228, 231) };
    let zinc300 = if pal.is_light { pal.fg_primary } else { RgbaColor::rgb(212, 212, 216) };

    paint_module_shell(canvas, rect, is_compact, is_hovered, false, pal, None);

    match canon {
        "tangkap_layar" => {
            if is_compact {
                draw_camera_icon(canvas, rect.center_x(), rect.center_y(), 16.0, zinc200);
            } else {
                let icx = rect.x + 11.0 + 8.0;
                draw_camera_icon(canvas, icx, rect.center_y(), 16.0, zinc200);
                let chip_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.07) } else { RgbaColor::WHITE.with_alpha(0.09) };
                let st = TextStyle { family: FontFamilyKind::Sans, size: 10.5, weight: 600, color: pal.fg_primary, align: TextAlign::Center, valign: VAlign::Center, no_wrap: true, ..Default::default() };
                let scr = if is_id { "Layar" } else { "Screen" };
                let aw = canvas.measure_text("Area", st, 60.0).width + 16.0;
                let ar = RectF::new(icx + 8.0 + 8.0, rect.center_y() - 10.5, aw, 21.0);
                canvas.fill_rounded_rect(ar, 7.0, chip_bg);
                canvas.draw_text(ar, "Area", st);
                let sw = canvas.measure_text(scr, st, 60.0).width + 16.0;
                let sr = RectF::new(ar.right() + 4.0, rect.center_y() - 10.5, sw, 21.0);
                canvas.fill_rounded_rect(sr, 7.0, chip_bg);
                canvas.draw_text(sr, scr, st);
            }
        }
        "peluncur_cepat" => {
            let yel = if pal.is_light { RgbaColor::rgb(217, 119, 6) } else { RgbaColor::rgb(250, 204, 21) };
            if is_compact {
                draw_zap(canvas, rect.center_x(), rect.center_y(), 16.0, yel);
            } else {
                let icx = rect.x + 13.0 + 8.0;
                draw_zap(canvas, icx, rect.center_y(), 16.0, yel);
                let b_st = TextStyle { family: FontFamilyKind::Sans, size: 9.5, weight: 500, color: zinc300, align: TextAlign::Center, valign: VAlign::Center, no_wrap: true, ..Default::default() };
                let bw = canvas.measure_text("Run / Web", b_st, 64.0).width + 12.0;
                let br = RectF::new(rect.right() - 13.0 - bw, rect.center_y() - 9.0, bw, 18.0);
                let tx = icx + 8.0 + 8.0;
                canvas.draw_text_ellipsis(
                    RectF::new(tx, rect.y, (br.x - 8.0 - tx).clamp(20.0, 95.0), rect.h),
                    if is_id { "Buka cepat..." } else { "Quick open..." },
                    TextStyle { family: FontFamilyKind::Sans, size: 11.5, weight: 400, color: zinc300, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
                );
                let chip_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::WHITE.with_alpha(0.09) };
                canvas.fill_rounded_rect(br, 5.0, chip_bg);
                canvas.draw_text(br, "Run / Web", b_st);
            }
        }
        "kalkulator_konverter" => {
            let cyan = if pal.is_light { RgbaColor::rgb(3, 105, 161) } else { RgbaColor::rgb(76, 194, 255) };
            if is_compact {
                draw_calc_glyph(canvas, rect.center_x(), rect.center_y(), 16.0, cyan);
            } else {
                let icx = rect.x + 13.0 + 8.0;
                draw_calc_glyph(canvas, icx, rect.center_y(), 16.0, cyan);
                let res = format!("= {}", d.calc_result);
                let st2 = TextStyle { family: FontFamilyKind::Sans, size: 12.0, weight: 700, color: cyan, align: TextAlign::Right, valign: VAlign::Center, tabular_nums: true, no_wrap: true, ..Default::default() };
                let rw = canvas.measure_text(&res, st2, 60.0).width.ceil();
                let rx = rect.right() - 12.5 - rw;
                let tx = icx + 8.0 + 8.0;
                canvas.draw_text_ellipsis(
                    RectF::new(tx, rect.y, (rx - 4.0 - tx).max(16.0), rect.h),
                    &d.calc_input,
                    TextStyle { family: FontFamilyKind::Sans, size: 11.0, weight: 400, color: zinc300, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
                );
                canvas.draw_text(RectF::new(rx, rect.y, rw, rect.h), &res, st2);
            }
        }
        "waktu_layar" => {
            let sky = if pal.is_light { RgbaColor::rgb(3, 105, 161) } else { RgbaColor::rgb(56, 189, 248) };
            if is_compact {
                draw_hourglass(canvas, rect.center_x(), rect.center_y(), 15.0, sky);
            } else {
                let icx = rect.x + 13.0 + 7.5;
                draw_hourglass(canvas, icx, rect.center_y(), 15.0, sky);
                let tx = icx + 7.5 + 8.0;
                let bot = if is_id { "Waktu layar" } else { "Screen time" };
                paint_two_line_text(canvas, tx, rect.center_y(), (rect.right() - 12.0 - tx).clamp(24.0, 100.0), &d.screen_time_text, 12.0, 700, pal.fg_primary, bot, 10.0, zinc300);
            }
        }
        "jadwal_kelas" => {
            let blue = if pal.is_light { RgbaColor::rgb(29, 78, 216) } else { RgbaColor::rgb(96, 165, 250) };
            if is_compact {
                draw_book_open(canvas, rect.center_x(), rect.center_y(), 16.0, blue);
                if !d.next_class_badge.is_empty() {
                    paint_corner_badge(canvas, rect, &d.next_class_badge, RgbaColor::rgb(56, 130, 246), RgbaColor::WHITE, 8.5);
                }
            } else {
                let icx = rect.x + 13.0 + 8.0;
                draw_book_open(canvas, icx, rect.center_y(), 16.0, blue);
                let top = if d.next_class_subject.is_empty() {
                    if is_id { "Jadwal kelas" } else { "Class schedule" }
                } else {
                    d.next_class_subject.as_str()
                };
                let bot = if d.next_class_sub.is_empty() {
                    if is_id { "Tambah jadwal" } else { "Add schedule" }
                } else {
                    d.next_class_sub.as_str()
                };
                let tx = icx + 8.0 + 8.0;
                paint_two_line_text(canvas, tx, rect.center_y(), (rect.right() - 12.0 - tx).clamp(24.0, 140.0), top, 12.0, 600, pal.fg_primary, bot, 10.0, zinc300);
            }
        }
        "text_snippet" => {
            if is_compact {
                draw_align_left(canvas, rect.center_x(), rect.center_y(), 16.0, zinc200);
            } else {
                let icx = rect.x + 13.0 + 8.0;
                draw_align_left(canvas, icx, rect.center_y(), 16.0, zinc200);
                let code_fg = if pal.is_light { RgbaColor::rgb(29, 78, 216) } else { RgbaColor::rgb(147, 197, 253) };
                let code_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.08) } else { RgbaColor::WHITE.with_alpha(0.12) };
                let c_st = TextStyle { family: FontFamilyKind::Mono, size: 10.0, weight: 400, color: code_fg, align: TextAlign::Center, valign: VAlign::Center, no_wrap: true, ..Default::default() };
                let cw = canvas.measure_text(&d.snippet_code, c_st, 48.0).width + 12.0;
                let cr = RectF::new(icx + 8.0 + 8.0, rect.center_y() - 9.0, cw, 18.0);
                canvas.fill_rounded_rect(cr, 5.0, code_bg);
                canvas.draw_text(cr, &d.snippet_code, c_st);
                let tx = cr.right() + 6.0;
                canvas.draw_text_ellipsis(
                    RectF::new(tx, rect.y, (rect.right() - 12.0 - tx).max(16.0), rect.h),
                    &d.snippet_text,
                    TextStyle { family: FontFamilyKind::Sans, size: 11.0, weight: 400, color: zinc200, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
                );
            }
        }
        _ => {}
    }

    hits.push(rect, TaskbarHitAction::ModuleClick(canon.to_string()));
}
