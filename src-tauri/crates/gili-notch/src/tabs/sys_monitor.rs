use crate::icons::draw_cpu_icon;
use crate::model::NotchHitMap;
use crate::tabs::icons_media::draw_wifi_icon;
use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::GfxCanvas;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};

#[derive(Debug, Clone)]
pub struct SysMonitorTabState {
    pub cpu_usage: f32,
    pub cpu_speed_ghz: f32,
    pub cpu_temp_c: u32,
    pub cpu_history: Vec<f32>,
    pub gpu_usage: f32,
    pub gpu_temp_c: u32,
    pub gpu_vram_gb: f32,
    pub gpu_history: Vec<f32>,
    pub wifi_down_mbps: f32,
    pub wifi_up_mbps: f32,
    pub wifi_usage: f32,
    pub ping_ms: u32,
    pub wifi_history: Vec<f32>,
    pub mem_usage: f32,
    pub mem_used_gb: f32,
    pub mem_total_gb: f32,
    pub mem_history: Vec<f32>,
}

impl Default for SysMonitorTabState {
    fn default() -> Self {
        Self {
            cpu_usage: 24.0,
            cpu_speed_ghz: 3.6,
            cpu_temp_c: 54,
            cpu_history: vec![24.0; 20],
            gpu_usage: 19.0,
            gpu_temp_c: 49,
            gpu_vram_gb: 1.2,
            gpu_history: vec![18.0; 20],
            wifi_down_mbps: 12.4,
            wifi_up_mbps: 2.1,
            wifi_usage: 15.0,
            ping_ms: 16,
            wifi_history: vec![14.0; 20],
            mem_usage: 53.0,
            mem_used_gb: 8.4,
            mem_total_gb: 16.0,
            mem_history: vec![53.0; 20],
        }
    }
}

fn draw_sparkline(canvas: &mut GfxCanvas<'_>, rect: RectF, history: &[f32], color: RgbaColor) {
    if history.len() < 2 {
        return;
    }
    let top_y = rect.y + 4.0;
    let bot_y = rect.bottom() - 2.0;
    let range_y = (bot_y - top_y).max(1.0);
    let denom = (history.len() - 1) as f32;

    let mut line_pts = Vec::with_capacity(history.len());
    for (i, &v) in history.iter().enumerate() {
        let x = rect.x + (i as f32 / denom) * rect.w;
        let y = bot_y - (v.clamp(0.0, 100.0) / 100.0) * range_y;
        line_pts.push(PointF::new(x, y));
    }

    let mut area_pts = Vec::with_capacity(history.len() + 2);
    area_pts.push(PointF::new(rect.x, bot_y));
    area_pts.extend_from_slice(&line_pts);
    area_pts.push(PointF::new(rect.right(), bot_y));

    canvas.fill_polygon(&area_pts, color.with_alpha(0.16));
    canvas.draw_polyline(&line_pts, color, 1.8, true, false);
}

fn paint_metric_card<F>(
    canvas: &mut GfxCanvas<'_>,
    rect: RectF,
    title: &str,
    meta: &str,
    value_str: &str,
    unit_str: &str,
    accent: RgbaColor,
    icon_fg: RgbaColor,
    bar_percent: f32,
    history: &[f32],
    draw_icon: F,
) where
    F: FnOnce(&mut GfxCanvas<'_>, RectF, RgbaColor),
{
    canvas.fill_rounded_rect(rect, 16.0, RgbaColor::rgb(16, 16, 21));
    canvas.stroke_rounded_rect(rect.inset(0.5, 0.5), 15.5, RgbaColor::rgb(30, 30, 37), 1.0);

    // `px-3 py-1.5` (12px horiz, 6px vert) + 1px border
    let cin = rect.inset(13.0, 7.0);

    // Header row (`h = 16px`, `w-4.5` collapses to 11px icon circle)
    let hcy = cin.y + 8.0;
    let ic = PointF::new(cin.x + 6.0, hcy);
    canvas.fill_circle(ic, 6.0, accent.with_alpha(0.15));
    draw_icon(canvas, RectF::new(ic.x - 5.5, ic.y - 5.5, 11.0, 11.0), icon_fg);

    let title_s = TextStyle {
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
    canvas.draw_text(RectF::new(cin.x + 17.5, cin.y, 80.0, 16.0), title, title_s);

    let meta_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.0,
        weight: 400,
        color: RgbaColor::rgb(161, 161, 170),
        align: TextAlign::Right,
        valign: VAlign::Center,
        tabular_nums: true,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text_ellipsis(RectF::new(cin.x + 90.0, cin.y, (cin.w - 90.0).max(40.0), 16.0), meta, meta_s);

    // Bottom progress bar (`h-1 = 4px`)
    let bar_r = RectF::new(cin.x, cin.bottom() - 4.0, cin.w, 4.0);
    canvas.fill_rounded_rect(bar_r, 2.0, RgbaColor::rgb(29, 29, 37));
    let fw = bar_r.w * (bar_percent.clamp(0.0, 100.0) / 100.0);
    if fw > 0.5 {
        canvas.fill_rounded_rect(RectF::new(bar_r.x, bar_r.y, fw, 4.0), 2.0, accent);
    }

    // Middle row: Big value + Sparkline (`108x26`), centered between header and progress bar
    let mid_y = ((cin.y + 16.0) + bar_r.y) * 0.5 - 13.0;
    let spark_r = RectF::new(cin.right() - 108.0, mid_y, 108.0, 26.0);
    draw_sparkline(canvas, spark_r, history, accent);

    let val_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 19.0,
        weight: 600,
        color: RgbaColor::WHITE,
        align: TextAlign::Left,
        valign: VAlign::Bottom,
        tabular_nums: true,
        tracking_em: -0.025,
        no_wrap: true,
    };
    let vw = canvas.measure_text(value_str, val_s, 100.0).width;
    canvas.draw_text(RectF::new(cin.x, spark_r.y + 3.0, vw + 4.0, 22.0), value_str, val_s);

    let unit_s = TextStyle {
        family: FontFamilyKind::Sans,
        size: 10.5,
        weight: 400,
        color: RgbaColor::rgb(161, 161, 170),
        align: TextAlign::Left,
        valign: VAlign::Bottom,
        tabular_nums: false,
        tracking_em: 0.0,
        no_wrap: true,
    };
    canvas.draw_text(RectF::new(cin.x + vw + 2.5, spark_r.y + 7.0, 64.0, 16.0), unit_str, unit_s);
}

/// Exact port of `SystemMonitorPanel.tsx` Summary 2x2 Grid inside expanded `PanelFrame`.
pub fn paint_sys_monitor_tab(
    canvas: &mut GfxCanvas<'_>,
    content_rect: RectF,
    state: &SysMonitorTabState,
    _is_light: bool,
    _hit_map: &mut NotchHitMap,
) {
    let inner = RectF::new(
        content_rect.x + 24.0,
        content_rect.y,
        (content_rect.w - 48.0).max(0.0),
        (content_rect.h - 4.0).max(0.0),
    );

    // 1. Top 5-Tab Bar (`p-0.5 bg-[#121216] rounded-[10px] border-white/5 mb-1.5`, h = 22px in TW v3)
    let tab_bar = RectF::new(inner.x, inner.y, inner.w, 22.0);
    canvas.fill_rounded_rect(tab_bar, 10.0, RgbaColor::rgb(18, 18, 22));
    canvas.stroke_rounded_rect(tab_bar.inset(0.5, 0.5), 9.5, RgbaColor::new(255, 255, 255, 0.05), 1.0);

    let tabs: [(&str, Option<RgbaColor>, bool); 5] = [
        ("Summary", None, true),
        ("CPU", Some(RgbaColor::rgb(56, 130, 246)), false),
        ("GPU", Some(RgbaColor::rgb(167, 139, 250)), false),
        ("Wi-Fi", Some(RgbaColor::rgb(52, 195, 160)), false),
        ("Memory", Some(RgbaColor::rgb(245, 181, 49)), false),
    ];
    let tb_in = tab_bar.inset(3.0, 3.0);
    let tw = (tb_in.w - 8.0) / 5.0;
    for (i, (lbl, dot, active)) in tabs.iter().enumerate() {
        let br = RectF::new(tb_in.x + i as f32 * (tw + 2.0), tb_in.y, tw, tb_in.h);
        if *active {
            canvas.fill_rounded_rect(br, 8.0, RgbaColor::rgb(42, 42, 49));
        }
        let ts = TextStyle {
            family: FontFamilyKind::Sans,
            size: 11.0,
            weight: 500,
            color: if *active { RgbaColor::WHITE } else { RgbaColor::rgb(161, 161, 170) },
            align: TextAlign::Left,
            valign: VAlign::Center,
            tabular_nums: false,
            tracking_em: 0.0,
            no_wrap: true,
        };
        let lw = canvas.measure_text(lbl, ts, tw).width;
        let dot_w = if dot.is_some() { 12.0 } else { 0.0 };
        let sx = br.center_x() - (dot_w + lw) * 0.5;
        if let Some(dc) = dot {
            canvas.fill_circle(PointF::new(sx + 3.0, br.center_y()), 3.0, *dc);
        }
        canvas.draw_text(RectF::new(sx + dot_w, br.y, lw + 4.0, br.h), lbl, ts);
    }

    // 2. 2x2 Summary Cards Grid (`gap-1.5 = 6px`)
    let grid_y = tab_bar.bottom() + 6.0;
    let grid_h = (inner.bottom() - grid_y).max(60.0);
    let cw = (inner.w - 6.0) * 0.5;
    let ch = (grid_h - 6.0) * 0.5;

    let r00 = RectF::new(inner.x, grid_y, cw, ch);
    let r01 = RectF::new(inner.x + cw + 6.0, grid_y, cw, ch);
    let r10 = RectF::new(inner.x, grid_y + ch + 6.0, cw, ch);
    let r11 = RectF::new(inner.x + cw + 6.0, grid_y + ch + 6.0, cw, ch);

    paint_metric_card(
        canvas,
        r00,
        "CPU",
        &format!("{} GHz · {}°C", state.cpu_speed_ghz, state.cpu_temp_c),
        &format!("{}", state.cpu_usage.round() as i32),
        "%",
        RgbaColor::rgb(56, 130, 246),
        RgbaColor::rgb(141, 184, 255),
        state.cpu_usage,
        &state.cpu_history,
        |c, ir, col| draw_cpu_icon(c, ir, col),
    );

    paint_metric_card(
        canvas,
        r01,
        "GPU",
        &format!("{}°C · {} GB VRAM", state.gpu_temp_c, state.gpu_vram_gb),
        &format!("{}", state.gpu_usage.round() as i32),
        "%",
        RgbaColor::rgb(167, 139, 250),
        RgbaColor::rgb(196, 181, 253),
        state.gpu_usage,
        &state.gpu_history,
        |c, ir, col| {
            c.stroke_rounded_rect(ir.inset(1.0, 2.0), 1.5, col, 1.2);
            c.draw_line(PointF::new(ir.center_x() - 2.5, ir.bottom() - 0.5), PointF::new(ir.center_x() + 2.5, ir.bottom() - 0.5), col, 1.2, true);
        },
    );

    paint_metric_card(
        canvas,
        r10,
        "Wi-Fi",
        &format!("↑ {} · {} ms", state.wifi_up_mbps, state.ping_ms),
        &format!("{}", state.wifi_down_mbps),
        "Mbps ↓",
        RgbaColor::rgb(52, 195, 160),
        RgbaColor::rgb(94, 234, 212),
        state.wifi_usage,
        &state.wifi_history,
        |c, ir, col| draw_wifi_icon(c, ir, col, 1.2),
    );

    paint_metric_card(
        canvas,
        r11,
        "Memory",
        &format!("{} / {} GB", state.mem_used_gb, state.mem_total_gb),
        &format!("{}", state.mem_usage.round() as i32),
        "%",
        RgbaColor::rgb(245, 181, 49),
        RgbaColor::rgb(251, 191, 36),
        state.mem_usage,
        &state.mem_history,
        |c, ir, col| {
            c.stroke_rounded_rect(ir.inset(1.0, 2.5), 1.5, col, 1.2);
            c.fill_circle(PointF::new(ir.x + 3.5, ir.center_y() + 1.5), 0.9, col);
        },
    );
}
