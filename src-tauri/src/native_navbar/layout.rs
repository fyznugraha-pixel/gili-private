use crate::native_d2d::{MonitorRectInfo, RectF};

use super::apps::DockAppItem;
use super::config::NavbarConfigData;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum DockHitAction { SystemButton(&'static str), AppItem(usize) }

#[derive(Clone, Debug)]
pub struct DockHitRegion { pub rect: RectF, pub action: DockHitAction }

#[derive(Clone, Debug)]
pub struct DockLayout {
    pub is_vertical: bool, pub is_anchored: bool, pub position: String, pub dock_rect: RectF,
    pub win_x: i32, pub win_y: i32, pub win_w: u32, pub win_h: u32, pub corner_radius: f32,
    pub start_rect: RectF, pub search_rect: Option<RectF>, pub task_view_rect: Option<RectF>,
    pub divider1: Option<RectF>, pub divider2: Option<RectF>, pub app_rects: Vec<(RectF, usize)>,
    pub tray_rect: Option<RectF>, pub sys_icons_rect: Option<RectF>, pub volume_rect: Option<RectF>,
    pub clock_rect: Option<RectF>, pub volume_pct: u8, pub volume_muted: bool,
    pub battery: Option<(bool, u8)>, pub unread_notifs: usize, pub time_text: String,
    pub date_text: String, pub hits: Vec<DockHitRegion>,
}

impl DockLayout {
    pub fn hit_test(&self, x: f32, y: f32) -> Option<DockHitAction> {
        self.hits.iter().rev().find(|h| h.rect.contains(x, y)).map(|h| h.action)
    }
    pub fn hit_rect(&self, action: DockHitAction) -> Option<RectF> {
        self.hits.iter().find(|h| h.action == action).map(|h| h.rect)
    }
}

#[repr(C)]
#[derive(Default)]
struct WinTime { year: u16, month: u16, dow: u16, day: u16, hour: u16, min: u16, sec: u16, ms: u16 }
#[link(name = "kernel32")]
extern "system" { fn GetLocalTime(lp: *mut WinTime); }

pub fn format_dock_clock(cfg: &NavbarConfigData, lang: &str) -> (String, String) {
    let mut st = WinTime::default();
    unsafe { GetLocalTime(&mut st); }
    let time = if cfg.clock_24h {
        if cfg.show_seconds { format!("{:02}:{:02}:{:02}", st.hour, st.min, st.sec) } else { format!("{:02}:{:02}", st.hour, st.min) }
    } else {
        let (p, h12) = (if st.hour >= 12 { "PM" } else { "AM" }, if st.hour % 12 == 0 { 12 } else { st.hour % 12 });
        if cfg.show_seconds { format!("{h12}:{:02}:{:02} {p}", st.min, st.sec) } else { format!("{h12}:{:02} {p}", st.min) }
    };
    let en = lang.eq_ignore_ascii_case("en");
    let days = if en { ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"] } else { ["Min", "Sen", "Sel", "Rab", "Kam", "Jum", "Sab"] };
    let months = if en { ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"] } else { ["Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des"] };
    let m_txt = months[(st.month as usize).saturating_sub(1).min(11)];
    let date = if cfg.show_day_of_week { format!("{}, {} {}", days[(st.dow as usize).min(6)], st.day, m_txt) } else { format!("{} {}", st.day, m_txt) };
    (time, date)
}

struct Cursor { vertical: bool, pos: f32, cross_center: f32, slot: f32 }
impl Cursor {
    fn push(&mut self, len: f32, thickness: f32, gap: f32) -> RectF {
        let r = if self.vertical { RectF::new(self.cross_center - thickness * 0.5, self.pos, thickness, len) }
            else { RectF::new(self.pos, self.cross_center - thickness * 0.5, len, thickness) };
        self.pos += len + gap;
        r
    }
    fn push_slot(&mut self, gap: f32) -> RectF { self.push(self.slot, self.slot, gap) }
}

#[allow(clippy::too_many_arguments)]
pub fn compute_dock_layout(
    mon: &MonitorRectInfo, cfg: &NavbarConfigData, apps: &[DockAppItem], volume_pct: u8,
    volume_muted: bool, battery: Option<(bool, u8)>, unread_notifs: usize,
    time_text: String, date_text: String, clock_w: f32, vol_w: f32,
) -> DockLayout {
    let pos = cfg.position.as_str();
    let (is_vertical, is_anchored) = (matches!(pos, "left" | "right"), cfg.shape == "anchored");
    let scale = if mon.scale_factor > 0.0 { mon.scale_factor } else { 1.0 };
    let (mon_w, mon_h) = ((mon.width as f32 / scale).max(320.0), (mon.height as f32 / scale).max(240.0));
    let thickness = cfg.taskbar_height.clamp(36.0, 64.0);
    let slot = (thickness - 8.0).max(28.0);
    let (pad, gap, corner_radius) = (if is_anchored { 10.0 } else { 14.0 }, 4.0f32, if is_anchored { 0.0 } else { 16.0 });

    let (sys_w, tray_len) = (if is_vertical { 36.0 } else { 46.0 }, 28.0);
    let vol_len = if is_vertical { 36.0 } else { (vol_w + 26.0).max(52.0) };
    let clock_len = if is_vertical { 44.0 } else { (clock_w.max(66.0) + 18.0).max(84.0) };

    let left_len = slot + if cfg.show_search { gap + slot } else { 0.0 } + if cfg.show_task_view { gap + slot } else { 0.0 };
    let apps_len = if apps.is_empty() { 0.0 } else { apps.len() as f32 * slot + (apps.len() - 1) as f32 * gap };
    let show_vol = cfg.show_system_icons || cfg.use_gili_volume_output;
    let show_clk = cfg.show_clock_date || cfg.show_notifications;
    let mut r_parts = Vec::new();
    if cfg.show_hidden_tray { r_parts.push(tray_len); }
    if cfg.show_system_icons { r_parts.push(sys_w); }
    if show_vol { r_parts.push(vol_len); }
    if show_clk { r_parts.push(clock_len); }
    let right_len: f32 = r_parts.iter().sum::<f32>() + r_parts.len().saturating_sub(1) as f32 * gap;

    let div_span = 11.0;
    let content_len = left_len + if apps_len > 0.0 { div_span + apps_len } else { 0.0 } + if right_len > 0.0 { div_span + right_len } else { 0.0 };
    let dock_len = if is_anchored { if is_vertical { mon_h } else { mon_w } } else { (content_len + pad * 2.0).min(if is_vertical { mon_h } else { mon_w } - 16.0) };
    let (dock_w, dock_h) = if is_vertical { (thickness, dock_len) } else { (dock_len, thickness) };
    let (edge_gap, shadow_pad) = if is_anchored { (0.0, 0.0) } else { (12.0, 6.0) };
    let (win_w_dip, win_h_dip) = (dock_w + shadow_pad * 2.0, dock_h + shadow_pad * 2.0);
    let (wx_dip, wy_dip) = match pos {
        "top" => ((mon_w - win_w_dip) * 0.5, edge_gap - shadow_pad),
        "left" => (edge_gap - shadow_pad, (mon_h - win_h_dip) * 0.5),
        "right" => (mon_w - edge_gap - win_w_dip + shadow_pad, (mon_h - win_h_dip) * 0.5),
        _ => ((mon_w - win_w_dip) * 0.5, mon_h - edge_gap - win_h_dip + shadow_pad),
    };
    let dock_rect = RectF::new(shadow_pad, shadow_pad, dock_w, dock_h);
    let mut cur = Cursor {
        vertical: is_vertical, pos: if is_vertical { dock_rect.y + pad } else { dock_rect.x + pad },
        cross_center: if is_vertical { dock_rect.x + dock_w * 0.5 } else { dock_rect.y + dock_h * 0.5 }, slot,
    };

    let mut hits = Vec::new();
    let mut reg = |r: RectF, a: DockHitAction| { hits.push(DockHitRegion { rect: r, action: a }); r };
    let start_rect = reg(cur.push_slot(gap), DockHitAction::SystemButton("start"));
    let search_rect = cfg.show_search.then(|| reg(cur.push_slot(gap), DockHitAction::SystemButton("search")));
    let task_view_rect = cfg.show_task_view.then(|| reg(cur.push_slot(gap), DockHitAction::SystemButton("task_view")));
    let divider1 = (!apps.is_empty()).then(|| { cur.pos += 2.0; cur.push(1.0, 20.0, 6.0) });

    let end_lim = if is_anchored { (if is_vertical { dock_rect.y + dock_h } else { dock_rect.x + dock_w }) - pad - right_len - div_span - 4.0 } else { f32::MAX };
    let mut app_rects = Vec::with_capacity(apps.len());
    for idx in 0..apps.len() {
        if cur.pos + slot > end_lim { break; }
        app_rects.push((reg(cur.push_slot(gap), DockHitAction::AppItem(idx)), idx));
    }
    if is_anchored && right_len > 0.0 {
        cur.pos = ((if is_vertical { dock_rect.y + dock_h } else { dock_rect.x + dock_w }) - pad - right_len - div_span).max(cur.pos);
    }
    let divider2 = (right_len > 0.0).then(|| { cur.pos += 2.0; cur.push(1.0, 20.0, 6.0) });
    let tray_h = if is_vertical { slot } else { 34.0 };
    let tray_rect = cfg.show_hidden_tray.then(|| reg(cur.push(tray_len, tray_h, gap), DockHitAction::SystemButton("tray")));
    let sys_icons_rect = cfg.show_system_icons.then(|| reg(cur.push(sys_w, tray_h, gap), DockHitAction::SystemButton("quicksettings")));
    let volume_rect = show_vol.then(|| reg(cur.push(vol_len, tray_h, gap), DockHitAction::SystemButton("volume")));
    let clock_rect = show_clk.then(|| reg(cur.push(clock_len, if is_vertical { slot } else { 38.0 }, 0.0), DockHitAction::SystemButton("notificationscalendar")));

    DockLayout {
        is_vertical, is_anchored, position: cfg.position.clone(), dock_rect,
        win_x: mon.x + (wx_dip * scale).round() as i32, win_y: mon.y + (wy_dip * scale).round() as i32,
        win_w: (win_w_dip * scale).round().max(1.0) as u32, win_h: (win_h_dip * scale).round().max(1.0) as u32,
        corner_radius, start_rect, search_rect, task_view_rect, divider1, divider2, app_rects,
        tray_rect, sys_icons_rect, volume_rect, clock_rect, volume_pct, volume_muted, battery,
        unread_notifs, time_text, date_text, hits,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn mon() -> MonitorRectInfo {
        MonitorRectInfo { id: "D1".into(), name: "D1".into(), x: 0, y: 0, width: 1920, height: 1080, work_x: 0, work_y: 0, work_width: 1920, work_height: 1032, dpi: 96.0, scale_factor: 1.0, is_primary: true }
    }
    #[test]
    fn horizontal_and_vertical_layout_and_hit_test() {
        let mut cfg = NavbarConfigData::default();
        let l = compute_dock_layout(&mon(), &cfg, &[], 65, false, Some((true, 90)), 1, "10:30".into(), "Fri, 20 Nov".into(), 64.0, 28.0);
        assert!(!l.is_vertical && l.win_h == 60 && l.corner_radius == 16.0);
        assert_eq!(l.hit_test(l.start_rect.x + 4.0, l.start_rect.y + 4.0), Some(DockHitAction::SystemButton("start")));
        assert_eq!(l.hit_test(l.clock_rect.unwrap().x + 4.0, l.clock_rect.unwrap().y + 4.0), Some(DockHitAction::SystemButton("notificationscalendar")));

        cfg.position = "left".into();
        cfg.shape = "anchored".into();
        let v = compute_dock_layout(&mon(), &cfg, &[], 65, false, None, 0, "10:30".into(), "20 Nov".into(), 40.0, 24.0);
        assert!(v.is_vertical && v.is_anchored && v.win_h == 1080 && v.corner_radius == 0.0);
        assert_eq!(v.hit_test(v.search_rect.unwrap().x + 4.0, v.search_rect.unwrap().y + 4.0), Some(DockHitAction::SystemButton("search")));
    }
}
