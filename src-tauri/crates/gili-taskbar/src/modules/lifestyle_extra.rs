use crate::model::{NavbarModuleView, TaskbarState};
use crate::modules::primitives::{
    draw_cloud_rain_icon, draw_pause_bars, draw_play_outline, measure_two_line_width,
    paint_circular_ring, paint_corner_badge, paint_module_shell, paint_two_line_text,
};
use crate::renderer::{TaskbarHitAction, TaskbarHitMap, TaskbarPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, SizeF, TextAlign, TextStyle, VAlign};

const VIS_COLORS: [RgbaColor; 4] = [
    RgbaColor::rgb(236, 72, 153),
    RgbaColor::rgb(168, 85, 247),
    RgbaColor::rgb(99, 102, 241),
    RgbaColor::rgb(56, 130, 246),
];

const MOOD_COLORS: [RgbaColor; 5] = [
    RgbaColor::rgb(239, 68, 68),
    RgbaColor::rgb(249, 115, 22),
    RgbaColor::rgb(234, 179, 8),
    RgbaColor::rgb(34, 197, 94),
    RgbaColor::rgb(56, 130, 246),
];

fn draw_wind_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    c.draw_line(PointF::new(ox + 2.0 * s, oy + 8.0 * s), PointF::new(ox + 15.0 * s, oy + 8.0 * s), col, sw, true);
    c.draw_arc(PointF::new(ox + 15.0 * s, oy + 5.75 * s), 2.25 * s, -110.0, 200.0, col, sw, true);
    c.draw_line(PointF::new(ox + 2.0 * s, oy + 12.0 * s), PointF::new(ox + 19.0 * s, oy + 12.0 * s), col, sw, true);
    c.draw_arc(PointF::new(ox + 19.0 * s, oy + 9.75 * s), 2.25 * s, -110.0, 200.0, col, sw, true);
    c.draw_line(PointF::new(ox + 2.0 * s, oy + 16.0 * s), PointF::new(ox + 13.0 * s, oy + 16.0 * s), col, sw, true);
    c.draw_arc(PointF::new(ox + 13.0 * s, oy + 18.25 * s), 2.25 * s, -90.0, 200.0, col, sw, true);
}

fn draw_quote_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    for qx in [4.0, 14.0] {
        c.stroke_rounded_rect(RectF::new(ox + qx * s, oy + 6.0 * s, 6.0 * s, 6.0 * s), 1.5 * s, col, sw);
        c.draw_line(PointF::new(ox + (qx + 6.0) * s, oy + 12.0 * s), PointF::new(ox + (qx + 3.0) * s, oy + 17.0 * s), col, sw, true);
    }
}

fn draw_eye_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.2 * s).max(1.1);
    c.draw_polyline(
        &[
            PointF::new(cx - 8.5 * s, cy),
            PointF::new(cx - 3.5 * s, cy - 5.2 * s),
            PointF::new(cx + 3.5 * s, cy - 5.2 * s),
            PointF::new(cx + 8.5 * s, cy),
            PointF::new(cx + 3.5 * s, cy + 5.2 * s),
            PointF::new(cx - 3.5 * s, cy + 5.2 * s),
        ],
        col,
        sw,
        true,
        true,
    );
    c.fill_circle(PointF::new(cx, cy), 2.3 * s, col);
}

pub fn measure_lifestyle_extra(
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
        "visualizer" => {
            // px-3.5(28) + 13*3 + 12*2.5 + border(2) = 99px
            28.0 + 13.0 * 3.0 + 12.0 * 2.5 + 2.0
        }
        "suara_ambient" => {
            let sub = if d.ambient_playing {
                if is_id { "Sedang diputar" } else { "Now playing" }
            } else {
                "Ambient"
            };
            let tw = measure_two_line_width(canvas, &d.ambient_label, 12.0, 600, sub, 10.0, 110.0);
            // px-3(24) + icon(16) + gap-2(8) + tw + gap-2(8) + ml-0.5(2) + w-6(24) + border(2)
            24.0 + 16.0 + 8.0 + tw + 10.0 + 24.0 + 2.0
        }
        "kutipan_harian" => {
            let txt = format!("\"{}\"", d.daily_quote);
            let tw = canvas.measure_text(&txt, TextStyle { family: FontFamilyKind::Sans, size: 11.0, weight: 400, no_wrap: true, ..Default::default() }, 165.0).width.min(165.0);
            24.0 + 15.0 + 8.0 + tw + 2.0
        }
        "kualitas_udara" => {
            let (top, bot) = aqi_labels(state);
            24.0 + 15.0 + 10.0 + measure_two_line_width(canvas, &top, 11.5, 700, &bot, 10.0, 140.0) + 1.0
        }
        "check_in_mood" => {
            let lbl = mood_label(d.selected_mood, is_id);
            let tw = canvas.measure_text(lbl, TextStyle { family: FontFamilyKind::Sans, size: 11.0, weight: 500, no_wrap: true, ..Default::default() }, 72.0).width.min(72.0);
            // 5 dots (5*10 + 4*6 = 74)
            24.0 + tw + 8.0 + 74.0 + 2.0
        }
        "istirahat_mata" => {
            let ring = (slot_size - 6.0).min(24.0);
            let top = format!("{:02}:{:02}", d.eye_rest_sec / 60, d.eye_rest_sec % 60);
            let tw = measure_two_line_width(canvas, &top, 12.0, 600, "20-20-20", 10.0, 105.0);
            24.0 + ring + 10.0 + tw + 10.0 + 20.0 + 2.0
        }
        _ => return SizeF::new(0.0, 0.0),
    };
    SizeF::new(w.round(), slot_size)
}

fn aqi_labels(state: &TaskbarState) -> (String, String) {
    let d = &state.modules_data.extra;
    let is_id = state.language == Language::Id;
    let (val_str, status) = match d.aqi_value {
        None => ("--".to_string(), if is_id { "Memuat" } else { "Loading" }),
        Some(v) if v <= 50 => (v.to_string(), if is_id { "Baik" } else { "Good" }),
        Some(v) if v <= 100 => (v.to_string(), if is_id { "Sedang" } else { "Moderate" }),
        Some(v) => (v.to_string(), if is_id { "Tidak Sehat" } else { "Unhealthy" }),
    };
    let top = format!("AQI {val_str} · {status}");
    let bot = match d.aqi_pm25 {
        Some(pm) => format!("PM2.5 {pm} · {}", d.aqi_city),
        None => d.aqi_city.clone(),
    };
    (top, bot)
}

fn mood_label(sel: Option<usize>, is_id: bool) -> &'static str {
    match (sel, is_id) {
        (Some(0), true) => "Lelah",
        (Some(0), false) => "Tired",
        (Some(1), true) => "Kurang",
        (Some(1), false) => "Low",
        (Some(2), true) => "Biasa",
        (Some(2), false) => "Okay",
        (Some(3), true) => "Baik",
        (Some(3), false) => "Good",
        (Some(4), true) => "Hebat",
        (Some(4), false) => "Great",
        _ => "Mood?",
    }
}

pub fn paint_lifestyle_extra(
    canvas: &mut GfxCanvas<'_>,
    canon: &str,
    view: NavbarModuleView,
    rect: RectF,
    slot_size: f32,
    is_vertical: bool,
    is_hovered: bool,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_compact = view == NavbarModuleView::Compact || is_vertical;
    let d = &state.modules_data.extra;
    let is_id = state.language == Language::Id;
    let muted = if pal.is_light { pal.fg_muted } else { RgbaColor::rgb(161, 161, 170) };
    let zinc200 = if pal.is_light { pal.fg_primary } else { RgbaColor::rgb(228, 228, 231) };
    let zinc300 = if pal.is_light { pal.fg_primary } else { RgbaColor::rgb(212, 212, 216) };

    paint_module_shell(canvas, rect, is_compact, is_hovered, false, pal, None);

    match canon {
        "visualizer" => {
            let count = if is_compact { 5 } else { 13 };
            let total_w = count as f32 * 3.0 + (count - 1) as f32 * 2.5;
            let sx = rect.center_x() - total_w * 0.5;
            let cy = rect.center_y();
            for i in 0..count {
                let bh = d.visualizer_bars[i % d.visualizer_bars.len()].clamp(4.0, 22.0);
                let bx = sx + i as f32 * 5.5;
                canvas.fill_rounded_rect(RectF::new(bx, cy - bh * 0.5, 3.0, bh), 1.5, VIS_COLORS[i % VIS_COLORS.len()]);
            }
        }
        "suara_ambient" => {
            let accent = RgbaColor::rgb(56, 189, 248);
            if is_compact {
                draw_cloud_rain_icon(canvas, rect.center_x(), rect.center_y(), 16.0, accent);
                if d.ambient_playing {
                    canvas.fill_circle(PointF::new(rect.right() - 9.0, rect.bottom() - 9.0), 3.0, accent);
                }
            } else {
                let icx = rect.x + 13.0 + 8.0;
                draw_cloud_rain_icon(canvas, icx, rect.center_y(), 16.0, accent);
                let sub = if d.ambient_playing {
                    if is_id { "Sedang diputar" } else { "Now playing" }
                } else {
                    "Ambient"
                };
                let btn_r = RectF::new(rect.right() - 13.0 - 24.0, rect.center_y() - 12.0, 24.0, 24.0);
                let tx = icx + 8.0 + 8.0;
                paint_two_line_text(canvas, tx, rect.center_y(), (btn_r.x - 6.0 - tx).clamp(20.0, 110.0), &d.ambient_label, 12.0, 600, pal.fg_primary, sub, 10.0, zinc300);
                let btn_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::WHITE.with_alpha(0.09) };
                canvas.fill_circle(PointF::new(btn_r.center_x(), btn_r.center_y()), 12.0, btn_bg);
                if d.ambient_playing {
                    draw_pause_bars(canvas, btn_r.center_x(), btn_r.center_y(), 10.0, pal.fg_primary);
                } else {
                    draw_play_outline(canvas, btn_r.center_x() + 0.5, btn_r.center_y(), 10.0, pal.fg_primary);
                }
            }
        }
        "kutipan_harian" => {
            let pink = if pal.is_light { RgbaColor::rgb(190, 18, 60) } else { RgbaColor::rgb(244, 114, 182) };
            if is_compact {
                draw_quote_icon(canvas, rect.center_x(), rect.center_y(), 15.0, pink);
            } else {
                let icx = rect.x + 13.0 + 7.5;
                draw_quote_icon(canvas, icx, rect.center_y(), 15.0, pink);
                let txt = format!("\"{}\"", d.daily_quote);
                let tx = icx + 7.5 + 8.0;
                canvas.draw_text_ellipsis(
                    RectF::new(tx, rect.y, (rect.right() - 12.0 - tx).clamp(24.0, 165.0), rect.h),
                    &txt,
                    TextStyle { family: FontFamilyKind::Sans, size: 11.0, weight: 400, color: zinc200, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
                );
            }
        }
        "kualitas_udara" => {
            let green = if pal.is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(74, 222, 128) };
            let (badge_bg, badge_fg) = match d.aqi_value {
                None => (RgbaColor::rgb(100, 116, 139), RgbaColor::WHITE),
                Some(v) if v <= 50 => (RgbaColor::rgb(34, 197, 94), RgbaColor::rgb(5, 46, 22)),
                Some(v) if v <= 100 => (RgbaColor::rgb(245, 158, 11), RgbaColor::rgb(31, 18, 0)),
                Some(_) => (RgbaColor::rgb(239, 68, 68), RgbaColor::WHITE),
            };
            if is_compact {
                draw_wind_icon(canvas, rect.center_x(), rect.center_y(), 15.0, green);
                let b = d.aqi_value.map(|v| v.to_string()).unwrap_or_else(|| "--".into());
                paint_corner_badge(canvas, rect, &b, badge_bg, badge_fg, 8.5);
            } else {
                let icx = rect.x + 13.0 + 7.5;
                draw_wind_icon(canvas, icx, rect.center_y(), 15.0, green);
                let (top, bot) = aqi_labels(state);
                let tx = icx + 7.5 + 10.0;
                paint_two_line_text(canvas, tx, rect.center_y(), (rect.right() - 10.0 - tx).clamp(24.0, 140.0), &top, 11.5, 700, pal.fg_primary, &bot, 10.0, muted);
            }
        }
        "check_in_mood" => {
            if is_compact {
                let c = d.selected_mood.and_then(|i| MOOD_COLORS.get(i).copied()).unwrap_or(RgbaColor::rgb(82, 82, 91));
                canvas.fill_circle(PointF::new(rect.center_x(), rect.center_y()), 8.0, c);
                canvas.stroke_circle(PointF::new(rect.center_x(), rect.center_y()), 7.5, RgbaColor::WHITE.with_alpha(0.25), 1.0);
            } else {
                let lbl = mood_label(d.selected_mood, is_id);
                let dots_x = rect.right() - 13.0 - 74.0;
                canvas.draw_text_ellipsis(
                    RectF::new(rect.x + 13.0, rect.y, (dots_x - 8.0 - (rect.x + 13.0)).clamp(20.0, 72.0), rect.h),
                    lbl,
                    TextStyle { family: FontFamilyKind::Sans, size: 11.0, weight: 500, color: zinc200, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
                );
                for (i, col) in MOOD_COLORS.iter().enumerate() {
                    let cx = dots_x + 5.0 + i as f32 * 16.0;
                    let selected = d.selected_mood == Some(i);
                    let alpha = if selected { 1.0 } else { 0.55 };
                    canvas.fill_circle(PointF::new(cx, rect.center_y()), if selected { 5.5 } else { 5.0 }, col.with_alpha(alpha));
                    if selected {
                        let ring = if pal.is_light { RgbaColor::rgb(24, 24, 27) } else { RgbaColor::WHITE };
                        canvas.stroke_circle(PointF::new(cx, rect.center_y()), 6.5, ring, 1.5);
                    }
                }
            }
        }
        "istirahat_mata" => {
            let ring_sz = (slot_size - 6.0).min(24.0);
            let sky = RgbaColor::rgb(56, 189, 248);
            let progress = (d.eye_rest_sec as f32 / (20.0 * 60.0)).clamp(0.0, 1.0);
            if is_compact {
                paint_circular_ring(canvas, rect.center_x(), rect.center_y(), ring_sz, 2.5, progress, sky, pal);
                draw_eye_icon(canvas, rect.center_x(), rect.center_y(), 10.0, sky);
            } else {
                let rcx = rect.x + 13.0 + ring_sz * 0.5;
                paint_circular_ring(canvas, rcx, rect.center_y(), ring_sz, 2.5, progress, sky, pal);
                draw_eye_icon(canvas, rcx, rect.center_y(), 10.0, sky);
                let btn_r = RectF::new(rect.right() - 13.0 - 20.0, rect.center_y() - 10.0, 20.0, 20.0);
                let top = format!("{:02}:{:02}", d.eye_rest_sec / 60, d.eye_rest_sec % 60);
                let tx = rcx + ring_sz * 0.5 + 10.0;
                paint_two_line_text(canvas, tx, rect.center_y(), (btn_r.x - 8.0 - tx).clamp(24.0, 105.0), &top, 12.0, 600, pal.fg_primary, "20-20-20", 10.0, zinc300);
                let btn_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::WHITE.with_alpha(0.08) };
                canvas.fill_circle(PointF::new(btn_r.center_x(), btn_r.center_y()), 10.0, btn_bg);
                if d.eye_rest_running {
                    draw_pause_bars(canvas, btn_r.center_x(), btn_r.center_y(), 9.0, zinc200);
                } else {
                    draw_play_outline(canvas, btn_r.center_x() + 0.5, btn_r.center_y(), 9.0, zinc200);
                }
            }
        }
        _ => {}
    }

    hits.push(rect, TaskbarHitAction::ModuleClick(canon.to_string()));
}
