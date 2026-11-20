use std::sync::{Mutex, OnceLock};

use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};

use super::{ts, ExpandedDrawContext, Palette};

const HISTORY_LEN: usize = 20;

struct MonitorHistory {
    cpu: Vec<f32>,
    gpu: Vec<f32>,
    wifi: Vec<f32>,
    mem: Vec<f32>,
    last_sample_ms: u64,
}

impl MonitorHistory {
    fn push_samples(&mut self, cpu: f32, gpu: f32, wifi: f32, mem: f32, now_ms: u64) {
        if self.cpu.is_empty() {
            self.cpu = vec![cpu; HISTORY_LEN];
            self.gpu = vec![gpu; HISTORY_LEN];
            self.wifi = vec![wifi; HISTORY_LEN];
            self.mem = vec![mem; HISTORY_LEN];
            self.last_sample_ms = now_ms;
            return;
        }
        if now_ms.saturating_sub(self.last_sample_ms) < 500 {
            return;
        }
        self.last_sample_ms = now_ms;
        push_ring(&mut self.cpu, cpu);
        push_ring(&mut self.gpu, gpu);
        push_ring(&mut self.wifi, wifi);
        push_ring(&mut self.mem, mem);
    }
}

fn push_ring(buf: &mut Vec<f32>, value: f32) {
    if buf.len() >= HISTORY_LEN {
        buf.remove(0);
    }
    buf.push(value);
}

static MONITOR_HISTORY: OnceLock<Mutex<MonitorHistory>> = OnceLock::new();

fn history_lock() -> &'static Mutex<MonitorHistory> {
    MONITOR_HISTORY.get_or_init(|| {
        Mutex::new(MonitorHistory {
            cpu: Vec::new(),
            gpu: Vec::new(),
            wifi: Vec::new(),
            mem: Vec::new(),
            last_sample_ms: 0,
        })
    })
}

pub(super) fn draw_monitor_tab(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
    pal: &Palette,
    area: RectF,
) {
    let sys = ctx.sys;
    let is_en = ctx.snap.language.eq_ignore_ascii_case("en");
    let (cpu_hist, gpu_hist, wifi_hist, mem_hist) = {
        let mut h = history_lock().lock().unwrap_or_else(|e| e.into_inner());
        h.push_samples(sys.cpu_usage, sys.gpu_usage, sys.wifi_usage, sys.mem_usage, ctx.now_ms);
        (h.cpu.clone(), h.gpu.clone(), h.wifi.clone(), h.mem.clone())
    };

    let blue = Rgba::from_rgb8(56, 130, 246, 1.0);
    let purple = Rgba::from_rgb8(167, 139, 250, 1.0);
    let teal = Rgba::from_rgb8(52, 195, 160, 1.0);
    let amber = Rgba::from_rgb8(245, 158, 11, 1.0);

    let bar_r = RectF::new(area.x, area.y, area.w, 24.0);
    let bar_bg = if pal.light { pal.card_bg } else { Rgba::from_rgb8(18, 18, 22, 1.0) };
    surface.draw_rounded_rect(bar_r, 10.0, Some(bar_bg), Some((Rgba::WHITE.with_alpha(0.05), 1.0)));

    let tabs: [(&str, Option<Rgba>); 5] = [
        (if is_en { "Summary" } else { "Ringkasan" }, None),
        ("CPU", Some(blue)),
        ("GPU", Some(purple)),
        ("Wi-Fi", Some(teal)),
        (if is_en { "Memory" } else { "Memori" }, Some(amber)),
    ];
    let tab_w = (bar_r.w - 4.0) / 5.0;
    let active_bg = if pal.light { pal.pill_active } else { Rgba::from_rgb8(42, 42, 49, 1.0) };
    for (i, (label, dot)) in tabs.iter().enumerate() {
        let tr = RectF::new(bar_r.x + 2.0 + i as f32 * tab_w, bar_r.y + 2.0, tab_w, 20.0);
        if i == 0 {
            surface.draw_rounded_rect(tr, 8.0, Some(active_bg), None);
        }
        let color = if i == 0 { pal.fg } else { pal.sub };
        if let Some(d) = dot {
            let tw = surface.measure_text_width(label, &ts(11.0, false, color, TextAlign::Left, false));
            let cx = tr.x + (tr.w - tw - 10.0) * 0.5 + 3.0;
            surface.draw_ellipse(cx, tr.y + 10.0, 3.0, 3.0, Some(*d), None);
            surface.draw_text(label, RectF::new(cx + 6.0, tr.y, tw + 4.0, 20.0), &ts(11.0, false, color, TextAlign::Left, true));
        } else {
            surface.draw_text(label, tr, &ts(11.0, true, color, TextAlign::Center, true));
        }
    }

    let grid_y = area.y + 30.0;
    let grid_h = (area.h - 32.0).max(100.0);
    let cw = (area.w - 8.0) * 0.5;
    let ch = (grid_h - 8.0) * 0.5;

    let cards = [
        (RectF::new(area.x, grid_y, cw, ch), LucideIcon::Cpu, "CPU", blue, format!("{:.1} GHz · {}°C", sys.cpu_speed_ghz, sys.cpu_temp_c), format!("{:.0}%", sys.cpu_usage), sys.cpu_usage / 100.0, &cpu_hist),
        (RectF::new(area.x + cw + 8.0, grid_y, cw, ch), LucideIcon::Monitor, "GPU", purple, format!("{}°C · {:.1} GB VRAM", sys.gpu_temp_c, sys.gpu_vram_gb), format!("{:.0}%", sys.gpu_usage), sys.gpu_usage / 100.0, &gpu_hist),
        (RectF::new(area.x, grid_y + ch + 8.0, cw, ch), LucideIcon::Wifi, "Wi-Fi", teal, format!("↑ {:.1} Mbps", sys.wifi_up_mbps), format!("{:.1} Mbps ↓", sys.wifi_down_mbps), sys.wifi_usage / 100.0, &wifi_hist),
        (RectF::new(area.x + cw + 8.0, grid_y + ch + 8.0, cw, ch), LucideIcon::HardDrive, if is_en { "Memory" } else { "Memori" }, amber, format!("{:.1} / {:.0} GB", sys.mem_used_gb, sys.mem_total_gb), format!("{:.0}%", sys.mem_usage), sys.mem_usage / 100.0, &mem_hist),
    ];

    for (rect, icon, title, accent, right_txt, value_txt, ratio, hist) in cards {
        draw_metric_card(surface, pal, rect, icon, title, accent, &right_txt, &value_txt, ratio, hist);
    }
}

#[allow(clippy::too_many_arguments)]
fn draw_metric_card(surface: &mut D2dCompositionSurface, pal: &Palette, r: RectF, icon: LucideIcon, title: &str, accent: Rgba, right_txt: &str, value_txt: &str, ratio: f32, hist: &[f32]) {
    let card_bg = if pal.light { pal.card_bg } else { Rgba::from_rgb8(16, 16, 21, 1.0) };
    let card_border = if pal.light { pal.card_border } else { Rgba::from_rgb8(30, 30, 37, 1.0) };
    let track_bg = if pal.light { pal.track_bg } else { Rgba::from_rgb8(29, 29, 37, 1.0) };

    surface.draw_rounded_rect(r, 16.0, Some(card_bg), Some((card_border, 1.0)));

    let px = r.x + 12.0;
    let pw = (r.w - 24.0).max(40.0);
    surface.draw_ellipse(px + 9.0, r.y + 15.0, 9.0, 9.0, Some(accent.with_alpha(0.15)), None);
    surface.draw_lucide_icon(icon, RectF::new(px + 3.5, r.y + 9.5, 11.0, 11.0), accent, 1.8);
    surface.draw_text(title, RectF::new(px + 24.0, r.y + 6.0, 68.0, 18.0), &ts(11.5, true, pal.fg, TextAlign::Left, true));
    surface.draw_text(right_txt, RectF::new(px + 86.0, r.y + 6.0, pw - 86.0, 18.0), &ts(10.0, false, pal.sub, TextAlign::Right, true));

    let mid_y = r.y + (r.h - 32.0).max(26.0);
    surface.draw_text(value_txt, RectF::new(px, mid_y, pw - 114.0, 22.0), &ts(19.0, true, pal.fg, TextAlign::Left, true));
    let spark_r = RectF::new(r.x + r.w - 120.0, mid_y - 2.0, 108.0, 24.0);
    surface.draw_sparkline(spark_r, hist, accent, 0.16);

    let bar_r = RectF::new(px, r.y + r.h - 10.0, pw, 4.0);
    surface.draw_rounded_rect(bar_r, 2.0, Some(track_bg), None);
    let fill_w = (pw * ratio.clamp(0.0, 1.0)).max(if ratio > 0.0 { 4.0 } else { 0.0 });
    if fill_w > 0.0 {
        surface.draw_rounded_rect(RectF::new(bar_r.x, bar_r.y, fill_w, 4.0), 2.0, Some(accent), None);
    }
}
