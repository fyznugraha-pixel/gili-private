use crate::model::{NavbarModuleView, TaskbarState};
use crate::modules::primitives::{
    draw_cpu_icon, measure_two_line_width, paint_circular_ring, paint_corner_badge,
    paint_module_shell, paint_sparkline_bars, paint_two_line_text,
};
use crate::renderer::{TaskbarHitAction, TaskbarHitMap, TaskbarPalette};
use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{FontFamilyKind, GfxCanvas, PointF, RectF, SizeF, TextAlign, TextStyle, VAlign};

fn draw_hard_drive(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.2 * s).max(1.1);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    c.stroke_rounded_rect(RectF::new(ox + 2.5 * s, oy + 12.0 * s, 19.0 * s, 8.0 * s), 2.0 * s, col, sw);
    c.draw_polyline(
        &[
            PointF::new(ox + 3.0 * s, oy + 12.5 * s),
            PointF::new(ox + 6.0 * s, oy + 5.0 * s),
            PointF::new(ox + 18.0 * s, oy + 5.0 * s),
            PointF::new(ox + 21.0 * s, oy + 12.5 * s),
        ],
        col,
        sw,
        true,
        false,
    );
}

fn draw_plug(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.25);
    c.draw_line(PointF::new(cx - 3.0 * s, cy - 8.0 * s), PointF::new(cx - 3.0 * s, cy - 3.0 * s), col, sw, true);
    c.draw_line(PointF::new(cx + 3.0 * s, cy - 8.0 * s), PointF::new(cx + 3.0 * s, cy - 3.0 * s), col, sw, true);
    c.stroke_rounded_rect(RectF::new(cx - 5.5 * s, cy - 3.0 * s, 11.0 * s, 7.5 * s), 3.0 * s, col, sw);
    c.draw_line(PointF::new(cx, cy + 4.5 * s), PointF::new(cx, cy + 9.0 * s), col, sw, true);
}

fn draw_headphones(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.25);
    c.draw_arc(PointF::new(cx, cy + 1.0 * s), 8.2 * s, 180.0, 180.0, col, sw, true);
    c.stroke_rounded_rect(RectF::new(cx - 9.2 * s, cy + 1.0 * s, 3.8 * s, 6.8 * s), 1.6 * s, col, sw);
    c.stroke_rounded_rect(RectF::new(cx + 5.4 * s, cy + 1.0 * s, 3.8 * s, 6.8 * s), 1.6 * s, col, sw);
}

fn draw_layout_grid(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    for (x, y) in [(3.5, 3.5), (13.5, 3.5), (3.5, 13.5), (13.5, 13.5)] {
        c.stroke_rounded_rect(RectF::new(ox + x * s, oy + y * s, 7.0 * s, 7.0 * s), 1.2 * s, col, sw);
    }
}

fn draw_sliders(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    for (x, ky) in [(6.0, 14.0), (12.0, 9.0), (18.0, 15.0)] {
        c.draw_line(PointF::new(ox + x * s, oy + 4.0 * s), PointF::new(ox + x * s, oy + 20.0 * s), col, sw, true);
        c.draw_line(PointF::new(ox + (x - 2.2) * s, oy + ky * s), PointF::new(ox + (x + 2.2) * s, oy + ky * s), col, sw, true);
    }
}

pub fn draw_camera_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    let ox = cx - sz * 0.5;
    let oy = cy - sz * 0.5;
    c.stroke_rounded_rect(RectF::new(ox + 2.5 * s, oy + 6.5 * s, 19.0 * s, 13.5 * s), 2.5 * s, col, sw);
    c.stroke_circle(PointF::new(cx, oy + 13.2 * s), 3.3 * s, col, sw);
    c.draw_line(PointF::new(ox + 8.5 * s, oy + 4.2 * s), PointF::new(ox + 15.5 * s, oy + 4.2 * s), col, sw, true);
}

fn draw_mic_icon(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    c.stroke_rounded_rect(RectF::new(cx - 3.0 * s, cy - 8.5 * s, 6.0 * s, 10.5 * s), 3.0 * s, col, sw);
    c.draw_arc(PointF::new(cx, cy - 0.5 * s), 6.2 * s, 0.0, 180.0, col, sw, true);
    c.draw_line(PointF::new(cx, cy + 5.7 * s), PointF::new(cx, cy + 9.2 * s), col, sw, true);
}

fn draw_shield_check(c: &mut GfxCanvas<'_>, cx: f32, cy: f32, sz: f32, col: RgbaColor) {
    let s = sz / 24.0;
    let sw = (2.0 * s).max(1.2);
    c.draw_polyline(
        &[
            PointF::new(cx, cy - 9.0 * s),
            PointF::new(cx + 7.5 * s, cy - 5.5 * s),
            PointF::new(cx + 6.5 * s, cy + 2.5 * s),
            PointF::new(cx, cy + 9.0 * s),
            PointF::new(cx - 6.5 * s, cy + 2.5 * s),
            PointF::new(cx - 7.5 * s, cy - 5.5 * s),
        ],
        col,
        sw,
        true,
        true,
    );
    c.draw_polyline(
        &[
            PointF::new(cx - 3.0 * s, cy),
            PointF::new(cx - 0.5 * s, cy + 2.5 * s),
            PointF::new(cx + 3.5 * s, cy - 2.5 * s),
        ],
        col,
        sw,
        true,
        false,
    );
}

pub fn measure_system_extra(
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
        "gpu_suhu" => {
            let load = d.gpu_usage_pct.map(|v| format!("{v}%")).unwrap_or_else(|| "N/A".into());
            let temp = d.gpu_temp_c.map(|v| format!("{v}°C")).unwrap_or_else(|| "N/A".into());
            let top = format!("GPU {load}");
            let bot = format!("{temp} · VRAM {}", d.gpu_vram_label);
            24.0 + 25.0 + 10.0 + measure_two_line_width(canvas, &top, 11.5, 700, &bot, 10.0, 130.0) + 2.0
        }
        "penyimpanan" => {
            let top = d.storage_free_gb.map(|v| format!("{v} GB")).unwrap_or_else(|| "--".into());
            let bot = if is_id { format!("bebas di {}", d.storage_drive) } else { format!("free on {}", d.storage_drive) };
            let ring = (slot_size - 6.0).min(24.0);
            24.0 + ring + 10.0 + measure_two_line_width(canvas, &top, 11.5, 700, &bot, 10.0, 110.0) + 2.0
        }
        "baterai_daya" => {
            let (top, bot) = battery_power_labels(state);
            let icon_w = if state.modules_data.extra.battery_pct.is_some() { (slot_size - 6.0).min(26.0) } else { 15.0 };
            24.0 + icon_w + 10.0 + measure_two_line_width(canvas, &top, 11.5, 700, &bot, 10.0, 125.0) + 2.0
        }
        "baterai_perangkat" => {
            let (top, bot) = device_battery_labels(state);
            let bar = if d.bt_device_battery.is_some() { 10.0 + 22.0 } else { 0.0 };
            24.0 + 15.0 + 10.0 + measure_two_line_width(canvas, &top, 11.5, 600, &bot, 10.0, 100.0) + bar + 2.0
        }
        "desktop_virtual" => {
            let dots_w = 14.0 + d.vdesk_count.saturating_sub(1) as f32 * 11.0;
            let lbl = format!("Desktop {}", d.vdesk_current);
            let tw = canvas.measure_text(&lbl, TextStyle { family: FontFamilyKind::Sans, size: 11.5, weight: 600, no_wrap: true, ..Default::default() }, 95.0).width.min(95.0);
            24.0 + dots_w + 8.0 + tw + 2.0
        }
        "output_audio" => {
            let top = d.audio_device_name.as_str();
            let bot = d.master_vol_pct.map(|v| format!("Vol {v}%")).unwrap_or_else(|| "Vol --".into());
            24.0 + 15.0 + 10.0 + measure_two_line_width(canvas, top, 11.5, 600, &bot, 10.0, 115.0) + 2.0
        }
        "mixer_suara" => {
            let bot = d.master_vol_pct.map(|v| format!("Master {v}%")).unwrap_or_else(|| "Master --".into());
            let ts = TextStyle { family: FontFamilyKind::Sans, size: 11.5, weight: 600, no_wrap: true, ..Default::default() };
            let bs = TextStyle { family: FontFamilyKind::Sans, size: 10.0, weight: 400, no_wrap: true, ..Default::default() };
            let tw = canvas.measure_text("Mixer", ts, 115.0).width.max(canvas.measure_text(&bot, bs, 115.0).width).min(115.0);
            // 3 bars: 3*3 + 2*3 = 15px
            24.0 + 15.0 + 10.0 + tw + 1.0
        }
        "privasi_kamera_mic" => {
            let (top, bot) = privacy_labels(state);
            24.0 + 14.0 + 8.0 + 14.0 + 8.0 + measure_two_line_width(canvas, top, 11.0, 600, bot, 9.5, 115.0) + 2.0
        }
        "hotspot_vpn" => {
            let vpn_lbl = if d.vpn_connected { "VPN On" } else { "VPN" };
            let st = TextStyle { family: FontFamilyKind::Sans, size: 10.5, weight: 600, no_wrap: true, ..Default::default() };
            let vw = canvas.measure_text(vpn_lbl, st, 60.0).width + 16.0;
            let hw = canvas.measure_text("Hotspot", st, 64.0).width + 16.0;
            24.0 + 15.0 + 8.0 + vw + 6.0 + hw + 2.0
        }
        _ => return SizeF::new(0.0, 0.0),
    };
    SizeF::new(w.round(), slot_size)
}

fn battery_power_labels(state: &TaskbarState) -> (String, String) {
    let d = &state.modules_data.extra;
    let is_id = state.language == Language::Id;
    match d.battery_pct {
        Some(pct) => {
            let top = if d.battery_charging {
                if is_id { format!("{pct}% · Mengisi") } else { format!("{pct}% · Charging") }
            } else {
                format!("{pct}%")
            };
            let bot = if d.battery_charging {
                if is_id { "Terhubung charger".into() } else { "Plugged in".into() }
            } else if is_id {
                "Mode Baterai".into()
            } else {
                "Battery Mode".into()
            };
            (top, bot)
        }
        None => (
            if is_id { "Daya AC".into() } else { "AC Power".into() },
            if is_id { "Tanpa baterai".into() } else { "No battery".into() },
        ),
    }
}

fn device_battery_labels(state: &TaskbarState) -> (String, String) {
    let d = &state.modules_data.extra;
    let is_id = state.language == Language::Id;
    let top = if let Some(ref name) = d.bt_device_name {
        name.clone()
    } else if is_id {
        "Bluetooth Mati".into()
    } else {
        "Bluetooth Off".into()
    };
    let bot = if let Some(pct) = d.bt_device_battery {
        format!("{pct}%")
    } else if d.bt_device_name.is_some() {
        if is_id { "Terhubung".into() } else { "Connected".into() }
    } else if is_id {
        "Tidak terhubung".into()
    } else {
        "Disconnected".into()
    };
    (top, bot)
}

fn privacy_labels(state: &TaskbarState) -> (&'static str, &'static str) {
    let d = &state.modules_data.extra;
    let is_id = state.language == Language::Id;
    let any = d.privacy_cam || d.privacy_mic;
    let top = match (any, is_id) {
        (true, true) => "Sedang Aktif",
        (true, false) => "In Use",
        (false, true) => "Privasi Aman",
        (false, false) => "Privacy Safe",
    };
    let bot = match (d.privacy_cam, d.privacy_mic, is_id) {
        (true, true, true) => "Kamera & Mik",
        (true, true, false) => "Camera & Mic",
        (true, false, true) => "Kamera aktif",
        (true, false, false) => "Camera active",
        (false, true, true) => "Mikrofon aktif",
        (false, true, false) => "Mic active",
        (false, false, true) => "Kamera & Mik mati",
        (false, false, false) => "Camera & Mic off",
    };
    (top, bot)
}

pub fn paint_system_extra(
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

    let tint = if canon == "privasi_kamera_mic" && !is_compact && (d.privacy_cam || d.privacy_mic) {
        Some((RgbaColor::new(16, 185, 129, 0.15), RgbaColor::new(16, 185, 129, 0.35)))
    } else {
        None
    };
    paint_module_shell(canvas, rect, is_compact, is_hovered, false, pal, tint);

    match canon {
        "gpu_suhu" => {
            let load = d.gpu_usage_pct.map(|v| format!("{v}%")).unwrap_or_else(|| "N/A".into());
            let temp = d.gpu_temp_c.map(|v| format!("{v}°C")).unwrap_or_else(|| "N/A".into());
            let orange = if pal.is_light { RgbaColor::rgb(180, 83, 9) } else { RgbaColor::rgb(251, 146, 60) };
            if is_compact {
                draw_cpu_icon(canvas, rect.center_x(), rect.center_y(), 15.0, orange);
                let b = d.gpu_temp_c.map(|v| format!("{v}°")).unwrap_or(load);
                paint_corner_badge(canvas, rect, &b, RgbaColor::rgb(249, 115, 22), RgbaColor::WHITE, 8.5);
            } else {
                paint_sparkline_bars(canvas, rect.x + 13.0, rect.center_y(), &d.gpu_history, RgbaColor::rgb(249, 115, 22), RgbaColor::rgb(251, 146, 60));
                let top = format!("GPU {load}");
                let bot = format!("{temp} · VRAM {}", d.gpu_vram_label);
                let tx = rect.x + 13.0 + 25.0 + 10.0;
                paint_two_line_text(canvas, tx, rect.center_y(), (rect.right() - 12.0 - tx).clamp(24.0, 130.0), &top, 11.5, 700, pal.fg_primary, &bot, 10.0, orange);
            }
        }
        "penyimpanan" => {
            let ring_sz = (slot_size - 6.0).min(24.0);
            let col = if d.storage_used_pct >= 90 { RgbaColor::rgb(239, 68, 68) } else { RgbaColor::rgb(16, 185, 129) };
            let ic = if pal.is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(110, 231, 183) };
            if is_compact {
                paint_circular_ring(canvas, rect.center_x(), rect.center_y(), ring_sz, 2.4, d.storage_used_pct as f32 / 100.0, col, pal);
                draw_hard_drive(canvas, rect.center_x(), rect.center_y(), 10.0, ic);
            } else {
                let rcx = rect.x + 13.0 + ring_sz * 0.5;
                paint_circular_ring(canvas, rcx, rect.center_y(), ring_sz, 2.4, d.storage_used_pct as f32 / 100.0, col, pal);
                draw_hard_drive(canvas, rcx, rect.center_y(), 10.0, ic);
                let top = d.storage_free_gb.map(|v| format!("{v} GB")).unwrap_or_else(|| "--".into());
                let bot = if is_id { format!("bebas di {}", d.storage_drive) } else { format!("free on {}", d.storage_drive) };
                let tx = rcx + ring_sz * 0.5 + 10.0;
                paint_two_line_text(canvas, tx, rect.center_y(), (rect.right() - 12.0 - tx).clamp(24.0, 110.0), &top, 11.5, 700, pal.fg_primary, &bot, 10.0, muted);
            }
        }
        "baterai_daya" => {
            let em = if pal.is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(52, 211, 153) };
            let ring_sz = (slot_size - 6.0).min(26.0);
            if is_compact {
                if let Some(pct) = d.battery_pct {
                    paint_circular_ring(canvas, rect.center_x(), rect.center_y(), ring_sz, 2.2, pct as f32 / 100.0, RgbaColor::rgb(16, 185, 129), pal);
                    canvas.draw_text(
                        rect,
                        &pct.to_string(),
                        TextStyle { family: FontFamilyKind::Sans, size: 8.5, weight: 700, color: RgbaColor::rgb(110, 231, 183), align: TextAlign::Center, valign: VAlign::Center, tabular_nums: true, no_wrap: true, ..Default::default() },
                    );
                } else {
                    draw_plug(canvas, rect.center_x(), rect.center_y(), 15.0, em);
                }
            } else {
                let (top, bot) = battery_power_labels(state);
                let icon_w = if let Some(pct) = d.battery_pct {
                    let rcx = rect.x + 13.0 + ring_sz * 0.5;
                    paint_circular_ring(canvas, rcx, rect.center_y(), ring_sz, 2.2, pct as f32 / 100.0, RgbaColor::rgb(16, 185, 129), pal);
                    canvas.draw_text(
                        RectF::new(rcx - ring_sz * 0.5, rect.center_y() - ring_sz * 0.5, ring_sz, ring_sz),
                        &pct.to_string(),
                        TextStyle { family: FontFamilyKind::Sans, size: 8.5, weight: 700, color: RgbaColor::rgb(110, 231, 183), align: TextAlign::Center, valign: VAlign::Center, tabular_nums: true, no_wrap: true, ..Default::default() },
                    );
                    ring_sz
                } else {
                    draw_plug(canvas, rect.x + 13.0 + 7.5, rect.center_y(), 15.0, em);
                    15.0
                };
                let tx = rect.x + 13.0 + icon_w + 10.0;
                paint_two_line_text(canvas, tx, rect.center_y(), (rect.right() - 12.0 - tx).clamp(24.0, 125.0), &top, 11.5, 700, pal.fg_primary, &bot, 10.0, muted);
            }
        }
        "baterai_perangkat" => {
            let ic = if d.bt_device_name.is_some() { RgbaColor::rgb(16, 185, 129) } else { muted };
            if is_compact {
                draw_headphones(canvas, rect.center_x(), rect.center_y(), 15.0, ic);
                if let Some(pct) = d.bt_device_battery {
                    paint_corner_badge(canvas, rect, &format!("{pct}%"), RgbaColor::rgb(16, 185, 129), RgbaColor::rgb(5, 46, 22), 8.5);
                }
            } else {
                let icx = rect.x + 13.0 + 7.5;
                draw_headphones(canvas, icx, rect.center_y(), 15.0, ic);
                let (top, bot) = device_battery_labels(state);
                let tx = icx + 7.5 + 10.0;
                let sub_c = if pal.is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(52, 211, 153) };
                paint_two_line_text(canvas, tx, rect.center_y(), (rect.right() - 12.0 - tx).clamp(24.0, 100.0), &top, 11.5, 600, pal.fg_primary, &bot, 10.0, sub_c);
            }
        }
        "desktop_virtual" => {
            if is_compact {
                draw_layout_grid(canvas, rect.center_x(), rect.center_y(), 15.0, zinc200);
            } else {
                let mut x = rect.x + 13.0;
                let cy = rect.center_y();
                for i in 1..=d.vdesk_count.max(1) {
                    let active = i == d.vdesk_current;
                    let dw = if active { 14.0 } else { 7.0 };
                    let c = if active {
                        RgbaColor::rgb(56, 130, 246)
                    } else if pal.is_light {
                        RgbaColor::rgb(161, 161, 170)
                    } else {
                        RgbaColor::rgb(82, 82, 91)
                    };
                    canvas.fill_rounded_rect(RectF::new(x, cy - 3.5, dw, 7.0), 3.5, c);
                    x += dw + 4.0;
                }
                let lbl = format!("Desktop {}", d.vdesk_current);
                canvas.draw_text_ellipsis(
                    RectF::new(x + 4.0, rect.y, (rect.right() - 12.0 - x - 4.0).clamp(24.0, 95.0), rect.h),
                    &lbl,
                    TextStyle { family: FontFamilyKind::Sans, size: 11.5, weight: 600, color: pal.fg_primary, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
                );
            }
        }
        "output_audio" => {
            let ic = if pal.is_light { RgbaColor::rgb(29, 78, 216) } else { RgbaColor::rgb(96, 165, 250) };
            if is_compact {
                draw_headphones(canvas, rect.center_x(), rect.center_y(), 15.0, ic);
            } else {
                let icx = rect.x + 13.0 + 7.5;
                draw_headphones(canvas, icx, rect.center_y(), 15.0, ic);
                let bot = d.master_vol_pct.map(|v| format!("Vol {v}%")).unwrap_or_else(|| "Vol --".into());
                let tx = icx + 7.5 + 10.0;
                paint_two_line_text(canvas, tx, rect.center_y(), (rect.right() - 12.0 - tx).clamp(24.0, 115.0), &d.audio_device_name, 11.5, 600, pal.fg_primary, &bot, 10.0, muted);
            }
        }
        "mixer_suara" => {
            if is_compact {
                draw_sliders(canvas, rect.center_x(), rect.center_y(), 15.0, zinc200);
            } else {
                let by = rect.center_y() + 8.0;
                for (i, (bh, col)) in [
                    (12.0_f32, RgbaColor::rgb(34, 197, 94)),
                    (8.0, RgbaColor::rgb(56, 130, 246)),
                    (15.0, RgbaColor::rgb(168, 85, 247)),
                ]
                .iter()
                .enumerate()
                {
                    canvas.fill_rounded_rect(RectF::new(rect.x + 13.0 + i as f32 * 6.0, by - *bh, 3.0, *bh), 1.5, *col);
                }
                let bot = d.master_vol_pct.map(|v| format!("Master {v}%")).unwrap_or_else(|| "Master --".into());
                let tx = rect.x + 13.0 + 15.0 + 10.0;
                let max_w = (rect.right() - 10.0 - tx).clamp(24.0, 115.0);
                let top_h = (11.5_f32 * 1.18).ceil();
                let bot_h = (10.0_f32 * 1.2).ceil();
                let sy = rect.center_y() - (top_h + bot_h) * 0.5;
                canvas.draw_text_ellipsis(
                    RectF::new(tx, sy, max_w, top_h),
                    "Mixer",
                    TextStyle { family: FontFamilyKind::Sans, size: 11.5, weight: 600, color: pal.fg_primary, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
                );
                canvas.draw_text_ellipsis(
                    RectF::new(tx, sy + top_h, max_w, bot_h),
                    &bot,
                    TextStyle { family: FontFamilyKind::Sans, size: 10.0, weight: 400, color: muted, align: TextAlign::Left, valign: VAlign::Center, no_wrap: true, ..Default::default() },
                );
            }
        }
        "privasi_kamera_mic" => {
            let any = d.privacy_cam || d.privacy_mic;
            let active_c = if pal.is_light { RgbaColor::rgb(4, 120, 87) } else { RgbaColor::rgb(52, 211, 153) };
            let cam_c = if any { active_c } else if pal.is_light { pal.fg_primary } else { RgbaColor::rgb(212, 212, 216) };
            if is_compact {
                draw_camera_icon(canvas, rect.center_x(), rect.center_y(), 14.0, cam_c);
                let dot = if any { RgbaColor::rgb(52, 211, 153) } else { RgbaColor::rgb(113, 113, 122) };
                canvas.fill_circle(PointF::new(rect.right() - 9.5, rect.y + 9.5), 3.5, dot);
            } else {
                let cx1 = rect.x + 13.0 + 7.0;
                draw_camera_icon(canvas, cx1, rect.center_y(), 14.0, cam_c);
                let cx2 = cx1 + 14.0 + 8.0;
                draw_mic_icon(canvas, cx2, rect.center_y(), 14.0, if d.privacy_mic { active_c } else { muted });
                let (top, bot) = privacy_labels(state);
                let tx = cx2 + 7.0 + 8.0;
                paint_two_line_text(canvas, tx, rect.center_y(), (rect.right() - 12.0 - tx).clamp(24.0, 115.0), top, 11.0, 600, if any { active_c } else { pal.fg_primary }, bot, 9.5, muted);
            }
        }
        "hotspot_vpn" => {
            let sc = if d.vpn_connected { RgbaColor::rgb(16, 185, 129) } else { muted };
            if is_compact {
                draw_shield_check(canvas, rect.center_x(), rect.center_y(), 15.0, sc);
            } else {
                let icx = rect.x + 13.0 + 7.5;
                draw_shield_check(canvas, icx, rect.center_y(), 15.0, sc);
                let chip_bg = if pal.is_light { RgbaColor::new(0, 0, 0, 0.06) } else { RgbaColor::WHITE.with_alpha(0.06) };
                let chip_fg = if pal.is_light { pal.fg_primary } else { RgbaColor::rgb(212, 212, 216) };
                let st = TextStyle { family: FontFamilyKind::Sans, size: 10.5, weight: 600, color: chip_fg, align: TextAlign::Center, valign: VAlign::Center, no_wrap: true, ..Default::default() };
                let vpn_lbl = if d.vpn_connected { "VPN On" } else { "VPN" };
                let vw = canvas.measure_text(vpn_lbl, st, 60.0).width + 16.0;
                let vr = RectF::new(icx + 7.5 + 8.0, rect.center_y() - 9.5, vw, 19.0);
                canvas.fill_rounded_rect(vr, 6.0, if d.vpn_connected { RgbaColor::new(16, 185, 129, 0.20) } else { chip_bg });
                canvas.draw_text(vr, vpn_lbl, st);
                let hw = canvas.measure_text("Hotspot", st, 64.0).width + 16.0;
                let hr = RectF::new(vr.right() + 6.0, rect.center_y() - 9.5, hw, 19.0);
                canvas.fill_rounded_rect(hr, 6.0, if d.hotspot_on { RgbaColor::new(14, 165, 233, 0.20) } else { chip_bg });
                canvas.draw_text(hr, "Hotspot", st);
            }
        }
        _ => {}
    }

    hits.push(rect, TaskbarHitAction::ModuleClick(canon.to_string()));
}
