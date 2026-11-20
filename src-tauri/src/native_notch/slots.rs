use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign, TextStyle};
use crate::system_monitor::SystemMetrics;
use crate::widget_state::calculators::{compute_next_prayer, count_pending_todos};
use crate::widget_state::WidgetStateSnapshot;

#[derive(Clone, Copy, Debug)]
pub struct LocalClockInfo {
    pub hour: u32, pub minute: u32, pub day: u32, pub month: u32, pub weekday: u32, pub mins_of_day: u32,
}

#[repr(C)]
#[derive(Default)]
struct WinSystemTime { year: u16, month: u16, day_of_week: u16, day: u16, hour: u16, minute: u16, second: u16, ms: u16 }

#[link(name = "kernel32")]
extern "system" { fn GetLocalTime(lp: *mut WinSystemTime); }

pub fn local_clock_now() -> LocalClockInfo {
    let mut st = WinSystemTime::default();
    unsafe { GetLocalTime(&mut st); }
    LocalClockInfo {
        hour: st.hour as u32, minute: st.minute as u32, day: st.day as u32, month: st.month as u32,
        weekday: st.day_of_week as u32, mins_of_day: st.hour as u32 * 60 + st.minute as u32,
    }
}

pub fn format_date_display(c: LocalClockInfo, lang: &str) -> String {
    let en = lang.eq_ignore_ascii_case("en");
    let days = if en { ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"] } else { ["Min", "Sen", "Sel", "Rab", "Kam", "Jum", "Sab"] };
    let months = if en { ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"] } else { ["Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des"] };
    format!("{}, {} {}", days[(c.weekday as usize).min(6)], c.day, months[c.month.saturating_sub(1).min(11) as usize])
}

pub fn format_header_datetime(c: LocalClockInfo, lang: &str) -> String {
    format!("{}  {:02}:{:02}", format_date_display(c, lang), c.hour, c.minute)
}

pub fn format_net_speed(mbps: f32) -> String {
    if mbps <= 0.001 { return "0 KB/s".into(); }
    let bps = mbps * 1_000_000.0 / 8.0;
    if bps >= 1024.0 * 1024.0 * 100.0 { format!("{} MB/s", (bps / (1024.0 * 1024.0)).round() as u32) }
    else if bps >= 1024.0 * 1024.0 { format!("{:.1} MB/s", bps / (1024.0 * 1024.0)) }
    else if bps >= 1024.0 { format!("{} KB/s", (bps / 1024.0).round() as u32) }
    else { "0 KB/s".into() }
}

pub fn weather_icon_for_code(code: i32, mins: u32) -> (LucideIcon, Rgba) {
    if code >= 51 { (LucideIcon::Droplet, Rgba::from_rgb8(96, 165, 250, 1.0)) }
    else if mins >= 18 * 60 || mins < 6 * 60 { (LucideIcon::Moon, Rgba::from_rgb8(147, 197, 253, 1.0)) }
    else { (LucideIcon::Sun, Rgba::from_rgb8(251, 191, 36, 1.0)) }
}

fn slot_content(
    slot: &str, snap: &WidgetStateSnapshot, sys: &SystemMetrics, battery: Option<(bool, u8)>,
    c: LocalClockInfo, is_light: bool,
) -> Option<(Option<(LucideIcon, Rgba)>, String, Rgba)> {
    let base_fg = if is_light { Rgba::from_rgb8(16, 24, 40, 1.0) } else { Rgba::from_rgb8(229, 229, 229, 1.0) };
    match slot {
        "none" => None,
        "battery" => Some(match battery {
            Some((chg, pct)) if pct <= 100 => {
                let col = if chg {
                    if is_light { Rgba::from_rgb8(21, 128, 61, 1.0) } else { Rgba::from_rgb8(74, 222, 128, 1.0) }
                } else if pct <= 20 {
                    if is_light { Rgba::from_rgb8(185, 28, 28, 1.0) } else { Rgba::from_rgb8(248, 113, 113, 1.0) }
                } else if is_light { Rgba::BLACK } else { Rgba::WHITE };
                (None, format!("{pct}%"), col)
            }
            _ => (None, format_date_display(c, &snap.language), base_fg),
        }),
        "clock" => Some((None, format!("{:02}:{:02}", c.hour, c.minute), base_fg)),
        "date" => Some((None, format_date_display(c, &snap.language), base_fg)),
        "weather" => {
            let ic = weather_icon_for_code(snap.weather.weather_code, c.mins_of_day);
            let txt = if snap.weather.temp_display.is_empty() { "28°".into() } else { snap.weather.temp_display.clone() };
            Some((Some(ic), txt, base_fg))
        }
        "cpu" => Some((Some((LucideIcon::Cpu, Rgba::from_rgb8(167, 139, 250, 1.0))), format!("{}%", sys.cpu_usage.round() as u32), base_fg)),
        "ram" => Some((Some((LucideIcon::MemoryStick, Rgba::from_rgb8(192, 132, 252, 1.0))), format!("{}%", sys.mem_usage.round() as u32), base_fg)),
        "netspeed" => Some((Some((LucideIcon::ArrowDown, Rgba::from_rgb8(56, 189, 248, 1.0))), format_net_speed(sys.wifi_down_mbps), base_fg)),
        "todo" => Some((Some((LucideIcon::ListTodo, Rgba::from_rgb8(251, 191, 36, 1.0))), count_pending_todos(&snap.todos).to_string(), Rgba::from_rgb8(252, 211, 77, 1.0))),
        "prayer" => {
            let next = compute_next_prayer(&snap.prayer.timings, c.mins_of_day);
            let en = snap.language.eq_ignore_ascii_case("en");
            let short = match next.next_prayer {
                "Fajr" => if en { "Fajr" } else { "Sub" }, "Dhuhr" => if en { "Dhuhr" } else { "Dzu" },
                "Asr" => if en { "Asr" } else { "Ash" }, "Maghrib" => "Mag",
                _ => if en { "Isha" } else { "Isy" },
            };
            Some((Some((LucideIcon::Moon, Rgba::from_rgb8(52, 211, 153, 1.0))), format!("{short} {}", next.next_time), base_fg))
        }
        "notifications" => {
            let n = snap.notifications.iter().filter(|x| !x.read).count();
            Some((Some((LucideIcon::Bell, Rgba::from_rgb8(129, 140, 248, 1.0))), n.to_string(), Rgba::from_rgb8(165, 180, 252, 1.0)))
        }
        "shelf" => Some((Some((LucideIcon::FolderDown, Rgba::from_rgb8(34, 211, 238, 1.0))), snap.shelf_files.len().to_string(), Rgba::from_rgb8(103, 232, 249, 1.0))),
        "smart" => {
            let todos = count_pending_todos(&snap.todos);
            if todos > 0 { Some((Some((LucideIcon::ListTodo, Rgba::from_rgb8(251, 191, 36, 1.0))), todos.to_string(), Rgba::from_rgb8(252, 211, 77, 1.0))) }
            else if !snap.shelf_files.is_empty() { Some((Some((LucideIcon::FolderSync, Rgba::from_rgb8(34, 211, 238, 1.0))), snap.shelf_files.len().to_string(), Rgba::from_rgb8(103, 232, 249, 1.0))) }
            else { Some((None, format_date_display(c, &snap.language), base_fg)) }
        }
        _ => None,
    }
}

fn stat_style(color: Rgba, size: f32) -> TextStyle<'static> {
    TextStyle { font_family: "Segoe UI", font_size: size, bold: true, color, align: TextAlign::Left, ellipsis: false }
}

pub fn measure_idle_width(
    surface: &D2dCompositionSurface, snap: &WidgetStateSnapshot, sys: &SystemMetrics,
    battery: Option<(bool, u8)>, cam: bool, mic: bool,
) -> f32 {
    let c = local_clock_now();
    let app = &snap.appearance;
    let font_sz = match app.font_size.as_str() { "small" => 9.5, "large" => 11.0, _ => 10.0 };
    let (gap, pad, min_w) = match app.idle_size.as_str() { "compact" => (8.0, 14.0, 96.0), "large" => (12.0, 20.0, 130.0), _ => (10.0, 16.0, 112.0) };
    let mut total = 0.0f32;
    let mut count = 0usize;
    for s in [app.idle_left.as_str(), app.idle_center.as_str(), app.idle_right.as_str()] {
        if let Some((icon, txt, col)) = slot_content(s, snap, sys, battery, c, app.is_light_mode) {
            total += surface.measure_text_width(&txt, &stat_style(col, font_sz)) + if icon.is_some() { 14.5 } else { 2.0 };
            count += 1;
        }
    }
    if cam || mic { total += if cam && mic { 22.0 } else { 14.0 }; }
    (total + count.saturating_sub(1) as f32 * gap + pad * 2.0).max(min_w)
}

#[allow(clippy::too_many_arguments)]
pub fn draw_idle_slots(
    surface: &D2dCompositionSurface, box_rect: RectF, snap: &WidgetStateSnapshot, sys: &SystemMetrics,
    battery: Option<(bool, u8)>, cam: bool, mic: bool, is_light: bool,
) {
    let c = local_clock_now();
    let app = &snap.appearance;
    let font_sz = match app.font_size.as_str() { "small" => 9.5, "large" => 11.0, _ => 10.0 };
    let gap = match app.idle_size.as_str() { "compact" => 8.0, "large" => 12.0, _ => 10.0 };
    let items: Vec<_> = [app.idle_left.as_str(), app.idle_center.as_str(), app.idle_right.as_str()]
        .into_iter()
        .filter_map(|s| slot_content(s, snap, sys, battery, c, is_light))
        .map(|(ic, txt, col)| {
            let w = surface.measure_text_width(&txt, &stat_style(col, font_sz)) + if ic.is_some() { 14.0 } else { 0.0 };
            (ic, txt, col, w)
        })
        .collect();
    let priv_w = match (cam, mic) { (true, true) => 20.0, (true, false) | (false, true) => 12.0, _ => 0.0 };
    let items_w: f32 = items.iter().map(|x| x.3).sum::<f32>() + items.len().saturating_sub(1) as f32 * gap;
    let total_w = items_w + if priv_w > 0.0 && !items.is_empty() { gap + priv_w } else { priv_w };
    let mut x = box_rect.x + (box_rect.w - total_w) * 0.5;
    let cy = box_rect.y + box_rect.h * 0.5;

    for (idx, (ic, txt, col, w)) in items.iter().enumerate() {
        if idx > 0 { x += gap; }
        let mut tx = x;
        if let Some((icon, ic_col)) = ic {
            surface.draw_lucide_icon(*icon, RectF::new(tx, cy - 5.25, 10.5, 10.5), *ic_col, 2.0);
            tx += 13.5;
        }
        surface.draw_text(txt, RectF::new(tx, box_rect.y, (w - (tx - x)).max(12.0) + 4.0, box_rect.h), &stat_style(*col, font_sz));
        x += *w;
    }
    if cam || mic {
        if !items.is_empty() { x += gap; }
        if cam { surface.draw_ellipse(x + 4.0, cy, 4.0, 4.0, Some(Rgba::from_rgb8(48, 209, 88, 1.0)), None); x += 12.0; }
        if mic { surface.draw_ellipse(x + 4.0, cy, 4.0, 4.0, Some(Rgba::from_rgb8(255, 159, 10, 1.0)), None); }
    }
}
