use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign};
use crate::widget_state::calculators::compute_next_prayer;
use crate::widget_state::WidgetStateSnapshot;

use super::cache::FlyoutDataSnapshot;
use super::ui::{draw_icon_chip, hovered, ts, FlyoutHitAction, FlyoutHitRegion, FlyoutPalette, FlyoutUiState};

#[repr(C)]
#[derive(Default)]
struct WinSysTime { year: u16, month: u16, dow: u16, day: u16, hour: u16, min: u16, sec: u16, ms: u16 }

#[link(name = "kernel32")]
extern "system" { fn GetLocalTime(lp: *mut WinSysTime); }

fn local_ymd_mins() -> (i32, u32, u32, u32) {
    let mut st = WinSysTime::default();
    unsafe { GetLocalTime(&mut st); }
    (st.year as i32, st.month as u32, st.day as u32, st.hour as u32 * 60 + st.min as u32)
}

pub fn is_leap_year(y: i32) -> bool { (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0) }

pub fn days_in_month(year: i32, month: u32) -> u32 {
    match month { 1 | 3 | 5 | 7 | 8 | 10 | 12 => 31, 4 | 6 | 9 | 11 => 30, 2 => if is_leap_year(year) { 29 } else { 28 }, _ => 30 }
}

pub fn shift_year_month(year: i32, month: u32, offset: i32) -> (i32, u32) {
    let total = year * 12 + (month as i32 - 1) + offset;
    (total.div_euclid(12), total.rem_euclid(12) as u32 + 1)
}

pub fn weekday_sunday0(year: i32, month: u32, day: u32) -> u32 {
    const T: [i32; 12] = [0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4];
    let y = if month < 3 { year - 1 } else { year };
    (y + y / 4 - y / 100 + y / 400 + T[(month - 1).min(11) as usize] + day as i32).rem_euclid(7) as u32
}

pub fn month_name(month: u32) -> &'static str {
    const NAMES: [&str; 12] = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"];
    NAMES[month.saturating_sub(1).min(11) as usize]
}

pub fn render_notifications_calendar(
    surface: &mut D2dCompositionSurface, pal: &FlyoutPalette, ui: &FlyoutUiState,
    data: &FlyoutDataSnapshot, snap: &WidgetStateSnapshot, area: RectF, hits: &mut Vec<FlyoutHitRegion>,
) {
    let (ty, tm, td, mins_now) = local_ymd_mins();
    let (vy, vm) = shift_year_month(ty, tm, ui.month_offset);
    let (py, pm) = shift_year_month(vy, vm, -1);
    let (prev_days, cur_days, first_wd) = (days_in_month(py, pm), days_in_month(vy, vm), weekday_sunday0(vy, vm, 1));

    let cal = RectF::new(area.x, area.y, area.w, 214.0);
    surface.draw_rounded_rect(cal, 14.0, Some(pal.card), Some((pal.card_border, 1.0)));
    surface.draw_text(&format!("{} {}", month_name(vm), vy), RectF::new(cal.x + 12.0, cal.y + 8.0, 170.0, 24.0), &ts(13.0, true, pal.fg, TextAlign::Left, true));

    let prev_r = RectF::new(cal.x + cal.w - 116.0, cal.y + 8.0, 24.0, 24.0);
    let today_r = RectF::new(cal.x + cal.w - 88.0, cal.y + 8.0, 52.0, 24.0);
    let next_r = RectF::new(cal.x + cal.w - 32.0, cal.y + 8.0, 24.0, 24.0);
    draw_icon_chip(surface, pal, ui, prev_r, 8.0, LucideIcon::ChevronLeft, pal.sub);
    surface.draw_rounded_rect(today_r, 8.0, Some(if hovered(ui, today_r) { pal.chip_hover } else { pal.chip }), Some((pal.card_border, 1.0)));
    surface.draw_text("Today", today_r, &ts(10.5, true, pal.accent, TextAlign::Center, false));
    draw_icon_chip(surface, pal, ui, next_r, 8.0, LucideIcon::ChevronRight, pal.sub);
    hits.push(FlyoutHitRegion { rect: prev_r, action: FlyoutHitAction::CalendarPrevMonth, is_slider: false });
    hits.push(FlyoutHitRegion { rect: today_r, action: FlyoutHitAction::CalendarToday, is_slider: false });
    hits.push(FlyoutHitRegion { rect: next_r, action: FlyoutHitAction::CalendarNextMonth, is_slider: false });

    let cw = (cal.w - 16.0) / 7.0;
    for (i, dh) in ["Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"].iter().enumerate() {
        surface.draw_text(dh, RectF::new(cal.x + 8.0 + i as f32 * cw, cal.y + 36.0, cw, 18.0), &ts(10.0, true, pal.dim, TextAlign::Center, false));
    }
    for cell in 0..42u32 {
        let (day_num, in_cur) = if cell < first_wd { (prev_days - (first_wd - 1 - cell), false) }
            else if cell < first_wd + cur_days { (cell - first_wd + 1, true) }
            else { (cell - (first_wd + cur_days) + 1, false) };
        let is_today = in_cur && vy == ty && vm == tm && day_num == td;
        let cr = RectF::new(cal.x + 8.0 + (cell % 7) as f32 * cw + (cw - 22.0) * 0.5, cal.y + 57.5 + (cell / 7) as f32 * 25.0, 22.0, 22.0);
        if is_today { surface.draw_rounded_rect(cr, 11.0, Some(pal.accent), None); }
        let col = if is_today { pal.accent_fg } else if in_cur { pal.fg } else { pal.dim.with_alpha(0.45) };
        surface.draw_text(&day_num.to_string(), cr, &ts(11.0, is_today, col, TextAlign::Center, false));
    }

    let pr_y = cal.y + cal.h + 8.0;
    let next_p = compute_next_prayer(&snap.prayer.timings, mins_now);
    let pr_card = RectF::new(area.x, pr_y, area.w, 36.0);
    surface.draw_rounded_rect(pr_card, 11.0, Some(Rgba::from_rgb8(16, 185, 129, 0.14)), Some((Rgba::from_rgb8(16, 185, 129, 0.35), 1.0)));
    surface.draw_lucide_icon(LucideIcon::Moon, RectF::new(pr_card.x + 10.0, pr_card.y + 10.0, 16.0, 16.0), pal.green, 1.9);
    surface.draw_text(&format!("Next: {} at {}", next_p.next_prayer, next_p.next_time), RectF::new(pr_card.x + 32.0, pr_card.y, 190.0, 36.0), &ts(11.5, true, pal.fg, TextAlign::Left, true));
    let (h, m) = (next_p.minutes_until / 60, next_p.minutes_until % 60);
    let cd = if h > 0 { format!("in {h}h {m}m") } else { format!("in {m}m") };
    surface.draw_text(&cd, RectF::new(pr_card.x + pr_card.w - 92.0, pr_card.y, 80.0, 36.0), &ts(11.0, true, pal.green, TextAlign::Right, false));

    let nh_y = pr_y + 44.0;
    surface.draw_text(&format!("Notifications ({})", snap.notifications.len()), RectF::new(area.x + 2.0, nh_y, 160.0, 24.0), &ts(12.5, true, pal.fg, TextAlign::Left, false));
    let dnd_r = RectF::new(area.x + area.w - 150.0, nh_y, 26.0, 24.0);
    let mark_r = RectF::new(area.x + area.w - 118.0, nh_y, 76.0, 24.0);
    let clr_r = RectF::new(area.x + area.w - 36.0, nh_y, 36.0, 24.0);
    surface.draw_rounded_rect(dnd_r, 8.0, Some(if data.dnd_on { pal.accent } else { pal.chip }), None);
    surface.draw_lucide_icon(LucideIcon::Moon, dnd_r.inset(6.0, 5.0), if data.dnd_on { pal.accent_fg } else { pal.sub }, 1.9);
    surface.draw_rounded_rect(mark_r, 8.0, Some(if hovered(ui, mark_r) { pal.chip_hover } else { pal.chip }), None);
    surface.draw_lucide_icon(LucideIcon::CheckCheck, RectF::new(mark_r.x + 6.0, mark_r.y + 6.0, 12.0, 12.0), pal.accent, 2.0);
    surface.draw_text("Mark Read", RectF::new(mark_r.x + 20.0, mark_r.y, 52.0, 24.0), &ts(9.5, true, pal.fg, TextAlign::Left, false));
    draw_icon_chip(surface, pal, ui, clr_r, 8.0, LucideIcon::Trash2, pal.danger_fg);
    hits.push(FlyoutHitRegion { rect: dnd_r, action: FlyoutHitAction::ToggleDnd, is_slider: false });
    hits.push(FlyoutHitRegion { rect: mark_r, action: FlyoutHitAction::NotifMarkRead, is_slider: false });
    hits.push(FlyoutHitRegion { rect: clr_r, action: FlyoutHitAction::NotifClear, is_slider: false });

    let mut ny = nh_y + 30.0;
    if snap.notifications.is_empty() {
        surface.draw_text("No new notifications", RectF::new(area.x, ny + 32.0, area.w, 24.0), &ts(11.5, false, pal.sub, TextAlign::Center, false));
        return;
    }
    for n in &snap.notifications {
        if ny + 48.0 > area.y + area.h { break; }
        let nr = RectF::new(area.x, ny, area.w, 46.0);
        surface.draw_rounded_rect(nr, 11.0, Some(pal.card), Some((pal.card_border, 1.0)));
        if !n.read { surface.draw_ellipse(nr.x + 10.0, nr.y + 13.0, 3.0, 3.0, Some(pal.accent), None); }
        surface.draw_text(&n.title, RectF::new(nr.x + 18.0, nr.y + 4.0, nr.w - 28.0, 17.0), &ts(11.5, true, pal.fg, TextAlign::Left, true));
        surface.draw_text(&n.body, RectF::new(nr.x + 18.0, nr.y + 22.0, nr.w - 28.0, 18.0), &ts(10.0, false, pal.sub, TextAlign::Left, true));
        ny += 50.0;
    }
}

pub fn render_tray(
    surface: &mut D2dCompositionSurface, pal: &FlyoutPalette, ui: &FlyoutUiState,
    data: &FlyoutDataSnapshot, area: RectF, hits: &mut Vec<FlyoutHitRegion>,
) {
    surface.draw_text("System Tray", RectF::new(area.x + 2.0, area.y, 140.0, 26.0), &ts(13.0, true, pal.fg, TextAlign::Left, false));
    let win_r = RectF::new(area.x + area.w - 86.0, area.y, 52.0, 24.0);
    let ref_r = RectF::new(area.x + area.w - 28.0, area.y, 26.0, 24.0);
    surface.draw_rounded_rect(win_r, 8.0, Some(if hovered(ui, win_r) { pal.chip_hover } else { pal.chip }), None);
    surface.draw_lucide_icon(LucideIcon::ChevronUp, RectF::new(win_r.x + 5.0, win_r.y + 6.0, 12.0, 12.0), pal.sub, 2.0);
    surface.draw_text("Win", RectF::new(win_r.x + 19.0, win_r.y, 28.0, 24.0), &ts(10.0, true, pal.fg, TextAlign::Left, false));
    draw_icon_chip(surface, pal, ui, ref_r, 8.0, LucideIcon::RotateCw, pal.sub);
    hits.push(FlyoutHitRegion { rect: win_r, action: FlyoutHitAction::TrayOpenWindows, is_slider: false });
    hits.push(FlyoutHitRegion { rect: ref_r, action: FlyoutHitAction::TrayRefresh, is_slider: false });

    let mut y = area.y + 32.0;
    if data.tray_apps.is_empty() {
        surface.draw_text("No tray apps detected", RectF::new(area.x, y + 60.0, area.w, 24.0), &ts(11.5, false, pal.sub, TextAlign::Center, false));
        return;
    }
    for app in &data.tray_apps {
        if y + 34.0 > area.y + area.h { break; }
        let row = RectF::new(area.x, y, area.w, 32.0);
        surface.draw_rounded_rect(row, 10.0, Some(if hovered(ui, row) { pal.chip_hover } else { pal.card }), Some((pal.card_border, 1.0)));
        let ir = RectF::new(row.x + 7.0, row.y + 6.0, 20.0, 20.0);
        let title = app.tooltip.as_deref().filter(|s| !s.is_empty()).unwrap_or(&app.name);
        if !app.icon_base64.as_deref().is_some_and(|b| surface.draw_cached_image_rounded(&format!("tray:{}:{}", app.pid, app.process_name), b, ir, 5.0).is_some()) {
            surface.draw_rounded_rect(ir, 5.0, Some(pal.chip), None);
            surface.draw_text(&title.chars().take(1).collect::<String>().to_uppercase(), ir, &ts(10.0, true, pal.accent, TextAlign::Center, false));
        }
        let text_w = if app.can_close { row.w - 64.0 } else { row.w - 40.0 };
        surface.draw_text(title, RectF::new(row.x + 33.0, row.y, text_w, 32.0), &ts(11.5, false, pal.fg, TextAlign::Left, true));
        hits.push(FlyoutHitRegion {
            rect: RectF::new(row.x, row.y, if app.can_close { row.w - 30.0 } else { row.w }, row.h),
            action: FlyoutHitAction::TrayActivate { is_system_tray: app.is_system_tray, tray_item_id: app.tray_item_id.clone(), name: title.to_string(), exe_path: app.exe_path.clone(), hwnd: app.hwnd },
            is_slider: false,
        });
        if app.can_close {
            let cls = RectF::new(row.x + row.w - 26.0, row.y + 5.0, 22.0, 22.0);
            draw_icon_chip(surface, pal, ui, cls, 6.0, LucideIcon::X, pal.sub);
            hits.push(FlyoutHitRegion { rect: cls, action: FlyoutHitAction::TrayClose { pid: app.pid, process_name: app.process_name.clone(), exe_path: app.exe_path.clone() }, is_slider: false });
        }
        y += 36.0;
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn test_calendar_leap_year_and_month_rollover() {
        assert!(is_leap_year(2024) && !is_leap_year(2023) && is_leap_year(2000) && !is_leap_year(1900));
        assert_eq!((days_in_month(2024, 2), days_in_month(2023, 2)), (29, 28));
        assert_eq!(shift_year_month(2026, 12, 1), (2027, 1));
        assert_eq!(shift_year_month(2026, 1, -1), (2025, 12));
        assert_eq!(shift_year_month(2024, 3, -15), (2022, 12));
    }
}
