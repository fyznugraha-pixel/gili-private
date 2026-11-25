use crate::model::{
    FlyoutAction, FlyoutHitMap, FlyoutUiRuntime, FlyoutViewState, ModulePopoverId, SliderTarget,
};
use crate::popovers::helpers::{evaluate_calc_expression, format_calc_number};
use crate::popovers::lifestyle::DAILY_QUOTES_EN;
use crate::popovers::{
    ClassEntry, EventEntry, ModulePopoverData, QuickNoteEntry, TextSnippetEntry, TodoEntry,
};
use crate::system::quick_settings::QuickSubmenu;
use crate::system::search::{build_filtered_results, SearchTab};
use gili_native_gfx::{PointF, RectF};
use std::sync::atomic::{AtomicU64, Ordering};

static POPOVER_ITEM_SEQ: AtomicU64 = AtomicU64::new(100);

fn next_unique_id<'a>(prefix: &str, existing: impl Iterator<Item = &'a str>) -> String {
    let used: Vec<&str> = existing.collect();
    loop {
        let candidate = format!("{prefix}_{}", POPOVER_ITEM_SEQ.fetch_add(1, Ordering::Relaxed));
        if !used.iter().any(|id| *id == candidate) {
            return candidate;
        }
    }
}

#[derive(Debug, Default)]
pub struct InteractionResult {
    pub dirty: bool,
    pub emit: Option<FlyoutAction>,
    pub capture_mouse: bool,
    pub release_capture: bool,
    pub close_window: bool,
}

#[derive(Debug, Default)]
pub struct FlyoutController {
    active_slider: Option<(SliderTarget, RectF, u8)>,
}

const CURRENCY_UNITS: [&str; 10] = ["USD", "IDR", "EUR", "SGD", "JPY", "MYR", "GBP", "AUD", "CNY", "KRW"];
const LENGTH_UNITS: [&str; 8] = ["mm", "cm", "m", "km", "in", "ft", "yd", "mi"];
const WEIGHT_UNITS: [&str; 6] = ["mg", "g", "kg", "ton", "oz", "lb"];
const TEMP_UNITS: [&str; 2] = ["C", "F"];

fn cycle_unit(cat: &str, current: &str) -> String {
    let list: &[&str] = match cat {
        "length" => &LENGTH_UNITS,
        "weight" => &WEIGHT_UNITS,
        "temp" => &TEMP_UNITS,
        _ => &CURRENCY_UNITS,
    };
    let idx = list.iter().position(|u| *u == current).unwrap_or(0);
    list[(idx + 1) % list.len()].to_string()
}

fn ratio_pct(x: f32, rect: RectF) -> u8 {
    (((x - rect.x) / rect.w.max(1.0)).clamp(0.0, 1.0) * 100.0).round() as u8
}

fn apply_slider_pct(target: &SliderTarget, pct: u8, view: &mut FlyoutViewState) -> Option<FlyoutAction> {
    match target {
        SliderTarget::Brightness => {
            if let FlyoutViewState::QuickSettings(q) = view {
                q.brightness_pct = pct;
            }
            Some(FlyoutAction::BrightnessSet(pct))
        }
        SliderTarget::MasterVolume => {
            match view {
                FlyoutViewState::QuickSettings(q) => {
                    q.volume_pct = pct;
                    if pct > 0 {
                        q.volume_muted = false;
                    }
                }
                FlyoutViewState::SoundMixer(m) => {
                    m.master_volume_pct = pct;
                    if pct > 0 {
                        m.master_muted = false;
                    }
                }
                FlyoutViewState::ModulePopover(p) => match &mut p.data {
                    ModulePopoverData::AudioOutput { volume_pct, .. } => *volume_pct = pct,
                    ModulePopoverData::AppMixer { master_pct, .. } => *master_pct = pct,
                    _ => {}
                },
                _ => {}
            }
            Some(FlyoutAction::VolumeSet(pct))
        }
        SliderTarget::AppVolume(pid) => {
            match view {
                FlyoutViewState::SoundMixer(m) => {
                    if let Some(s) = m.sessions.iter_mut().find(|s| s.pid == *pid) {
                        s.volume_pct = pct;
                        if pct > 0 {
                            s.muted = false;
                        }
                    }
                }
                FlyoutViewState::ModulePopover(p) => {
                    if let ModulePopoverData::AppMixer { sessions, .. } = &mut p.data {
                        if let Some(s) = sessions.iter_mut().find(|s| s.pid == *pid) {
                            s.volume_pct = pct;
                            if pct > 0 {
                                s.muted = false;
                            }
                        }
                    }
                }
                _ => {}
            }
            Some(FlyoutAction::AppVolumeSet(*pid, pct))
        }
        SliderTarget::MediaSeek => {
            if let FlyoutViewState::ModulePopover(p) = view {
                if let ModulePopoverData::MediaNowPlaying {
                    position_sec,
                    duration_sec,
                    ..
                } = &mut p.data
                {
                    if *duration_sec > 0.0 {
                        *position_sec = (*duration_sec) * (pct as f64 / 100.0);
                    }
                }
            }
            Some(FlyoutAction::MediaSeekPct(pct))
        }
        SliderTarget::AmbientVolume => {
            if let FlyoutViewState::ModulePopover(p) = view {
                if let ModulePopoverData::AmbientSound { volume_pct, .. } = &mut p.data {
                    *volume_pct = pct;
                }
            }
            Some(FlyoutAction::PopoverAction {
                module_id: ModulePopoverId::SuaraAmbient,
                action: format!("vol:{pct}"),
            })
        }
    }
}

fn active_input_mut<'a>(input_id: &str, view: &'a mut FlyoutViewState) -> Option<&'a mut String> {
    match view {
        FlyoutViewState::Search(s) if input_id == "search:query" => Some(&mut s.query),
        FlyoutViewState::QuickSettings(q)
            if input_id == "qs:wifi_pw"
                && q.submenu == QuickSubmenu::Wifi
                && q.wifi_enabled
                && q.wifi_password_ssid.is_some() =>
        {
            Some(&mut q.wifi_password_input)
        }
        FlyoutViewState::ModulePopover(p) => match (&mut p.data, input_id) {
            (ModulePopoverData::Events { input_time, .. }, "ev:time") => Some(input_time),
            (ModulePopoverData::Events { input_title, .. }, "ev:title") => Some(input_title),
            (ModulePopoverData::Todo { input_text, .. }, "todo:input") => Some(input_text),
            (ModulePopoverData::QuickNote { input_text, .. }, "note:input") => Some(input_text),
            (ModulePopoverData::ClassSchedule { input_subject, .. }, "cls:subj") => Some(input_subject),
            (ModulePopoverData::ClassSchedule { input_room, .. }, "cls:room") => Some(input_room),
            (ModulePopoverData::ClassSchedule { input_time, .. }, "cls:time") => Some(input_time),
            (ModulePopoverData::Countdown { title, .. }, "cd:title") => Some(title),
            (ModulePopoverData::Countdown { target_date, .. }, "cd:date") => Some(target_date),
            (ModulePopoverData::HabitStreak { title, .. }, "str:title") => Some(title),
            (ModulePopoverData::Calculator { expr, .. }, "calc:expr") => Some(expr),
            (ModulePopoverData::Calculator { conv_amount, .. }, "conv:amount") => Some(conv_amount),
            (ModulePopoverData::QuickLauncher { input, .. }, "ql:input") => Some(input),
            (ModulePopoverData::TextSnippet { input_code, .. }, "sn:code") => Some(input_code),
            (ModulePopoverData::TextSnippet { input_text, .. }, "sn:text") => Some(input_text),
            (ModulePopoverData::Weather { input_city, .. }, "wx:city") => Some(input_city),
            (ModulePopoverData::PrayerTimes { input_city, .. }, "pr:city") => Some(input_city),
            (ModulePopoverData::AirQuality { input_city, .. }, "aqi:city") => Some(input_city),
            _ => None,
        },
        _ => None,
    }
}

impl FlyoutController {
    pub fn is_capturing(&self) -> bool {
        self.active_slider.is_some()
    }

    pub fn cancel_capture(&mut self) -> bool {
        self.active_slider.take().is_some()
    }

    pub fn handle_mouse_move(
        &mut self,
        lx: f32,
        ly: f32,
        hits: &FlyoutHitMap,
        view: &mut FlyoutViewState,
        ui: &mut FlyoutUiRuntime,
    ) -> InteractionResult {
        if let Some((ref target, rect, ref mut last_pct)) = self.active_slider {
            let pct = ratio_pct(lx, rect);
            if pct == *last_pct {
                return InteractionResult::default();
            }
            *last_pct = pct;
            let emit = apply_slider_pct(target, pct, view);
            return InteractionResult {
                dirty: true,
                emit,
                ..Default::default()
            };
        }
        let next_hover = hits.hit_test(PointF::new(lx, ly)).and_then(|e| e.hover_key.clone());
        if next_hover != ui.hovered_key {
            ui.hovered_key = next_hover;
            return InteractionResult {
                dirty: true,
                ..Default::default()
            };
        }
        InteractionResult::default()
    }

    pub fn handle_mouse_leave(&mut self, ui: &mut FlyoutUiRuntime) -> bool {
        if ui.hovered_key.take().is_some() {
            return true;
        }
        false
    }

    pub fn handle_wheel(&self, wheel_delta: i32, hits: &FlyoutHitMap, ui: &mut FlyoutUiRuntime) -> bool {
        if hits.max_scroll_y <= 0.5 {
            if ui.scroll_y > 0.25 {
                ui.scroll_y = 0.0;
                return true;
            }
            return false;
        }
        let step = -(wheel_delta as f32 / 120.0) * 44.0;
        let next = (ui.scroll_y + step).clamp(0.0, hits.max_scroll_y);
        if (next - ui.scroll_y).abs() > 0.25 {
            ui.scroll_y = next;
            return true;
        }
        false
    }

    pub fn handle_left_down(
        &mut self,
        lx: f32,
        ly: f32,
        hits: &FlyoutHitMap,
        view: &mut FlyoutViewState,
        ui: &mut FlyoutUiRuntime,
    ) -> InteractionResult {
        let Some(entry) = hits.hit_test(PointF::new(lx, ly)).cloned() else {
            let prev_input = ui.active_input_id.take();
            let mut changed = prev_input.is_some()
                || ui.confirm_power_action.take().is_some()
                || ui.confirm_clear_notifs;
            ui.confirm_clear_notifs = false;
            if let FlyoutViewState::Start(s) = view {
                if s.show_power_menu {
                    s.show_power_menu = false;
                    changed = true;
                }
            }
            let blur_emit = match (prev_input.as_deref(), &*view) {
                (Some("cd:title" | "cd:date"), FlyoutViewState::ModulePopover(p))
                    if p.module_id == ModulePopoverId::HitungMundur =>
                {
                    Some(FlyoutAction::PopoverAction {
                        module_id: ModulePopoverId::HitungMundur,
                        action: "save".into(),
                    })
                }
                (Some("str:title"), FlyoutViewState::ModulePopover(p))
                    if p.module_id == ModulePopoverId::StreakKebiasaan =>
                {
                    Some(FlyoutAction::PopoverAction {
                        module_id: ModulePopoverId::StreakKebiasaan,
                        action: "save".into(),
                    })
                }
                _ => None,
            };
            if changed || blur_emit.is_some() {
                return InteractionResult {
                    dirty: true,
                    emit: blur_emit,
                    ..Default::default()
                };
            }
            return InteractionResult::default();
        };

        if matches!(entry.action, FlyoutAction::Consume) {
            return InteractionResult::default();
        }

        if let FlyoutViewState::Start(s) = view {
            if s.show_power_menu
                && !matches!(
                    entry.action,
                    FlyoutAction::TogglePowerMenu | FlyoutAction::PowerAction(_)
                )
            {
                s.show_power_menu = false;
                ui.confirm_power_action = None;
                return InteractionResult {
                    dirty: true,
                    ..Default::default()
                };
            }
        }

        if let Some(slider) = entry.slider {
            let pct = ratio_pct(lx, entry.rect);
            self.active_slider = Some((slider.clone(), entry.rect, pct));
            let emit = apply_slider_pct(&slider, pct, view);
            return InteractionResult {
                dirty: true,
                emit,
                capture_mouse: true,
                ..Default::default()
            };
        }

        if !matches!(entry.action, FlyoutAction::PowerAction(_)) {
            ui.confirm_power_action = None;
        }
        if !matches!(entry.action, FlyoutAction::ClearAllNotifications) {
            ui.confirm_clear_notifs = false;
        }

        match entry.action.clone() {
            FlyoutAction::FocusInput(id) => {
                ui.active_input_id = Some(id);
                return InteractionResult {
                    dirty: true,
                    ..Default::default()
                };
            }
            FlyoutAction::PowerAction(ref act_id) if act_id == "restart" || act_id == "shutdown" => {
                if ui.confirm_power_action.as_deref() != Some(act_id.as_str()) {
                    ui.confirm_power_action = Some(act_id.clone());
                    return InteractionResult {
                        dirty: true,
                        ..Default::default()
                    };
                }
                ui.confirm_power_action = None;
                return InteractionResult {
                    dirty: true,
                    emit: Some(entry.action),
                    ..Default::default()
                };
            }
            FlyoutAction::ClearAllNotifications => {
                if !ui.confirm_clear_notifs {
                    ui.confirm_clear_notifs = true;
                    return InteractionResult {
                        dirty: true,
                        ..Default::default()
                    };
                }
                ui.confirm_clear_notifs = false;
                if let FlyoutViewState::NotificationsCalendar(nc) = view {
                    nc.notifications.clear();
                }
                return InteractionResult {
                    dirty: true,
                    emit: Some(FlyoutAction::ClearAllNotifications),
                    ..Default::default()
                };
            }
            FlyoutAction::TogglePowerMenu => {
                if let FlyoutViewState::Start(s) = view {
                    s.show_power_menu = !s.show_power_menu;
                }
                return InteractionResult {
                    dirty: true,
                    ..Default::default()
                };
            }
            FlyoutAction::ClearSearch => {
                if let FlyoutViewState::Search(s) = view {
                    s.query.clear();
                    s.selected_idx = 0;
                    ui.scroll_y = 0.0;
                }
                return InteractionResult {
                    dirty: true,
                    ..Default::default()
                };
            }
            FlyoutAction::SelectSearchTab(ref tab_id) => {
                if let FlyoutViewState::Search(s) = view {
                    s.active_tab = SearchTab::from_id(tab_id);
                    s.selected_idx = 0;
                    ui.scroll_y = 0.0;
                }
                return InteractionResult {
                    dirty: true,
                    ..Default::default()
                };
            }
            FlyoutAction::SelectSearchResult(idx) => {
                if let FlyoutViewState::Search(s) = view {
                    s.selected_idx = idx;
                }
                return InteractionResult {
                    dirty: true,
                    ..Default::default()
                };
            }
            FlyoutAction::ConnectWifi(ref ssid) => {
                if let FlyoutViewState::QuickSettings(q) = view {
                    let needs_pw = q
                        .wifi_networks
                        .iter()
                        .find(|n| n.ssid == *ssid)
                        .is_some_and(|n| n.secured && !n.is_saved && !n.connected);
                    if needs_pw {
                        q.wifi_password_ssid = Some(ssid.clone());
                        q.wifi_password_input.clear();
                        ui.active_input_id = Some("qs:wifi_pw".into());
                        return InteractionResult {
                            dirty: true,
                            ..Default::default()
                        };
                    }
                    q.wifi_password_ssid = None;
                    q.wifi_password_input.clear();
                }
            }
            FlyoutAction::SubmitInput(ref payload) => {
                if let Some(q) = payload.strip_prefix("search_fill:") {
                    if let FlyoutViewState::Search(s) = view {
                        s.query = q.to_string();
                        s.selected_idx = 0;
                        ui.scroll_y = 0.0;
                        ui.active_input_id = Some("search:query".into());
                    }
                    return InteractionResult {
                        dirty: true,
                        ..Default::default()
                    };
                }
                if payload == "qs:wifi_cancel" {
                    if let FlyoutViewState::QuickSettings(q) = view {
                        q.wifi_password_ssid = None;
                        q.wifi_password_input.clear();
                        ui.active_input_id = None;
                    }
                    return InteractionResult {
                        dirty: true,
                        ..Default::default()
                    };
                }
                if payload == "qs:wifi_connect" {
                    if let FlyoutViewState::QuickSettings(q) = view {
                        if let Some(ssid) = q.wifi_password_ssid.take() {
                            let password = std::mem::take(&mut q.wifi_password_input);
                            ui.active_input_id = None;
                            return InteractionResult {
                                dirty: true,
                                emit: Some(FlyoutAction::ConnectWifiPassword { ssid, password }),
                                ..Default::default()
                            };
                        }
                    }
                    return InteractionResult::default();
                }
            }
            FlyoutAction::SelectQuickTilePage(page) => {
                if let FlyoutViewState::QuickSettings(q) = view {
                    q.tile_page = page.min(1);
                }
                return InteractionResult {
                    dirty: true,
                    ..Default::default()
                };
            }
            FlyoutAction::OpenSubmenu(ref sub) => {
                if let FlyoutViewState::QuickSettings(q) = view {
                    q.submenu = match sub.as_str() {
                        "wifi" => QuickSubmenu::Wifi,
                        "bluetooth" => QuickSubmenu::Bluetooth,
                        "accessibility" => QuickSubmenu::Accessibility,
                        _ => QuickSubmenu::None,
                    };
                    q.wifi_password_ssid = None;
                    q.wifi_password_input.clear();
                    if ui.active_input_id.as_deref() == Some("qs:wifi_pw") {
                        ui.active_input_id = None;
                    }
                    ui.scroll_y = 0.0;
                }
                return InteractionResult {
                    dirty: true,
                    emit: Some(entry.action),
                    ..Default::default()
                };
            }
            FlyoutAction::CloseSubmenu => {
                if let FlyoutViewState::QuickSettings(q) = view {
                    q.submenu = QuickSubmenu::None;
                    q.wifi_password_ssid = None;
                    q.wifi_password_input.clear();
                    if ui.active_input_id.as_deref() == Some("qs:wifi_pw") {
                        ui.active_input_id = None;
                    }
                    ui.scroll_y = 0.0;
                }
                return InteractionResult {
                    dirty: true,
                    ..Default::default()
                };
            }
            FlyoutAction::ToggleWifi => {
                if let FlyoutViewState::QuickSettings(q) = view {
                    q.wifi_password_ssid = None;
                    q.wifi_password_input.clear();
                    if ui.active_input_id.as_deref() == Some("qs:wifi_pw") {
                        ui.active_input_id = None;
                    }
                }
                return InteractionResult {
                    dirty: true,
                    emit: Some(FlyoutAction::ToggleWifi),
                    ..Default::default()
                };
            }
            FlyoutAction::ToggleCalendarCollapse => {
                if let FlyoutViewState::NotificationsCalendar(nc) = view {
                    nc.calendar_collapsed = !nc.calendar_collapsed;
                    ui.scroll_y = 0.0;
                }
                return InteractionResult {
                    dirty: true,
                    ..Default::default()
                };
            }
            FlyoutAction::AdjustFocusMinutes(delta) => {
                if let FlyoutViewState::NotificationsCalendar(nc) = view {
                    if !nc.focus_running {
                        let next = (nc.focus_minutes as i32 + delta).clamp(15, 240) as u32;
                        nc.focus_minutes = next;
                        nc.focus_seconds_left = next * 60;
                    }
                }
                return InteractionResult {
                    dirty: true,
                    emit: Some(FlyoutAction::AdjustFocusMinutes(delta)),
                    ..Default::default()
                };
            }
            FlyoutAction::ToggleFocusSession => {
                if let FlyoutViewState::NotificationsCalendar(nc) = view {
                    nc.focus_running = !nc.focus_running;
                    if nc.focus_running {
                        nc.focus_seconds_left = nc.focus_minutes * 60;
                    }
                }
                return InteractionResult {
                    dirty: true,
                    emit: Some(FlyoutAction::ToggleFocusSession),
                    ..Default::default()
                };
            }
            FlyoutAction::CopyText(ref txt) => {
                ui.copied_key = Some(txt.clone());
                return InteractionResult {
                    dirty: true,
                    emit: Some(entry.action),
                    ..Default::default()
                };
            }
            FlyoutAction::SwitchModuleView { view: mode, .. } => {
                if let FlyoutViewState::ModulePopover(p) = view {
                    p.view_mode = mode;
                }
                return InteractionResult {
                    dirty: true,
                    emit: Some(entry.action),
                    ..Default::default()
                };
            }
            FlyoutAction::PopoverAction { module_id, ref action } => {
                if module_id == ModulePopoverId::KalkulatorKonverter
                    && (action == "tab:calc" || action == "tab:conv")
                {
                    ui.active_input_id = None;
                }
                let consumed = apply_local_popover_action(module_id, action, view);
                if consumed {
                    return InteractionResult {
                        dirty: true,
                        emit: Some(entry.action),
                        ..Default::default()
                    };
                }
            }
            FlyoutAction::CloseFlyout => {
                return InteractionResult {
                    close_window: true,
                    ..Default::default()
                };
            }
            _ => {}
        }

        InteractionResult {
            dirty: true,
            emit: Some(entry.action),
            ..Default::default()
        }
    }

    pub fn handle_left_up(&mut self) -> InteractionResult {
        if self.active_slider.take().is_some() {
            return InteractionResult {
                release_capture: true,
                dirty: true,
                ..Default::default()
            };
        }
        InteractionResult::default()
    }

    pub fn handle_right_down(&self, lx: f32, ly: f32, hits: &FlyoutHitMap) -> InteractionResult {
        if let Some(entry) = hits.hit_test(PointF::new(lx, ly)) {
            if let Some(ref right_act) = entry.right_action {
                return InteractionResult {
                    dirty: true,
                    emit: Some(right_act.clone()),
                    ..Default::default()
                };
            }
        }
        InteractionResult::default()
    }

    pub fn handle_char(
        &self,
        ch: char,
        view: &mut FlyoutViewState,
        ui: &mut FlyoutUiRuntime,
    ) -> InteractionResult {
        if ch.is_control() && ch != '\x08' {
            return InteractionResult::default();
        }
        // Start-to-Search typeahead!
        if matches!(view, FlyoutViewState::Start(_)) && ch != '\x08' && !ch.is_control() {
            return InteractionResult {
                dirty: true,
                emit: Some(FlyoutAction::SwitchTarget(format!("search:{ch}"))),
                ..Default::default()
            };
        }

        let target_id = ui.active_input_id.clone().or_else(|| {
            if matches!(view, FlyoutViewState::Search(_)) {
                Some("search:query".into())
            } else {
                None
            }
        });
        let Some(input_id) = target_id else {
            return InteractionResult::default();
        };
        let Some(buf) = active_input_mut(&input_id, view) else {
            return InteractionResult::default();
        };
        if ch == '\x08' {
            if buf.pop().is_some() {
                if let FlyoutViewState::Search(s) = view {
                    s.selected_idx = 0;
                    ui.scroll_y = 0.0;
                }
                return InteractionResult {
                    dirty: true,
                    ..Default::default()
                };
            }
            return InteractionResult::default();
        }
        if buf.len() < 96 {
            buf.push(ch);
            if let FlyoutViewState::Search(s) = view {
                s.selected_idx = 0;
                ui.scroll_y = 0.0;
                ui.active_input_id = Some("search:query".into());
            }
            return InteractionResult {
                dirty: true,
                ..Default::default()
            };
        }
        InteractionResult::default()
    }

    pub fn handle_keydown(
        &self,
        vk: u16,
        hits: &FlyoutHitMap,
        view: &mut FlyoutViewState,
        ui: &mut FlyoutUiRuntime,
    ) -> InteractionResult {
        const VK_RETURN: u16 = 0x0D;
        const VK_ESCAPE: u16 = 0x1B;
        const VK_UP: u16 = 0x26;
        const VK_DOWN: u16 = 0x28;

        match vk {
            VK_ESCAPE => {
                if let FlyoutViewState::Start(s) = view {
                    if s.show_power_menu {
                        s.show_power_menu = false;
                        ui.confirm_power_action = None;
                        return InteractionResult {
                            dirty: true,
                            ..Default::default()
                        };
                    }
                }
                if let FlyoutViewState::QuickSettings(q) = view {
                    if q.submenu == QuickSubmenu::Wifi && q.wifi_enabled && q.wifi_password_ssid.is_some() {
                        q.wifi_password_ssid = None;
                        q.wifi_password_input.clear();
                        if ui.active_input_id.as_deref() == Some("qs:wifi_pw") {
                            ui.active_input_id = None;
                        }
                        return InteractionResult {
                            dirty: true,
                            ..Default::default()
                        };
                    }
                    if q.submenu != QuickSubmenu::None {
                        q.submenu = QuickSubmenu::None;
                        q.wifi_password_ssid = None;
                        q.wifi_password_input.clear();
                        if ui.active_input_id.as_deref() == Some("qs:wifi_pw") {
                            ui.active_input_id = None;
                        }
                        ui.scroll_y = 0.0;
                        return InteractionResult {
                            dirty: true,
                            ..Default::default()
                        };
                    }
                }
                InteractionResult {
                    close_window: true,
                    ..Default::default()
                }
            }
            VK_UP => {
                if let FlyoutViewState::Search(s) = view {
                    let in_overview = s.query.trim().is_empty() && s.active_tab == SearchTab::All;
                    if !in_overview && s.selected_idx > 0 {
                        s.selected_idx -= 1;
                        let viewport_h = if hits.viewport_h > 40.0 { hits.viewport_h } else { 575.0 };
                        let row_top = s.selected_idx as f32 * 48.0;
                        let row_bottom = row_top + 48.0;
                        if row_top < ui.scroll_y {
                            ui.scroll_y = row_top;
                        } else if row_bottom > ui.scroll_y + viewport_h {
                            ui.scroll_y = row_bottom - viewport_h;
                        }
                        ui.scroll_y = ui.scroll_y.clamp(0.0, hits.max_scroll_y.max(0.0));
                        return InteractionResult {
                            dirty: true,
                            ..Default::default()
                        };
                    }
                }
                InteractionResult::default()
            }
            VK_DOWN => {
                if let FlyoutViewState::Search(s) = view {
                    let in_overview = s.query.trim().is_empty() && s.active_tab == SearchTab::All;
                    if !in_overview {
                        let count = build_filtered_results(s).len();
                        if count > 0 && s.selected_idx + 1 < count {
                            s.selected_idx += 1;
                            let viewport_h = if hits.viewport_h > 40.0 { hits.viewport_h } else { 575.0 };
                            let row_top = s.selected_idx as f32 * 48.0;
                            let row_bottom = row_top + 48.0;
                            if row_bottom > ui.scroll_y + viewport_h {
                                ui.scroll_y = row_bottom - viewport_h;
                            } else if row_top < ui.scroll_y {
                                ui.scroll_y = row_top;
                            }
                            ui.scroll_y = ui.scroll_y.clamp(0.0, hits.max_scroll_y.max(0.0));
                            return InteractionResult {
                                dirty: true,
                                ..Default::default()
                            };
                        }
                    }
                }
                InteractionResult::default()
            }
            VK_RETURN => {
                if ui.active_input_id.as_deref() == Some("qs:wifi_pw") {
                    if let FlyoutViewState::QuickSettings(q) = view {
                        if q.submenu == QuickSubmenu::Wifi && q.wifi_enabled {
                            if let Some(ssid) = q.wifi_password_ssid.take() {
                                let password = std::mem::take(&mut q.wifi_password_input);
                                ui.active_input_id = None;
                                return InteractionResult {
                                    dirty: true,
                                    emit: Some(FlyoutAction::ConnectWifiPassword { ssid, password }),
                                    ..Default::default()
                                };
                            }
                        }
                    }
                }
                if let FlyoutViewState::Search(s) = view {
                    let in_overview = s.query.trim().is_empty() && s.active_tab == SearchTab::All;
                    if !in_overview {
                        let results = build_filtered_results(s);
                        if let Some(item) = results.get(s.selected_idx).or_else(|| results.first()) {
                            return InteractionResult {
                                dirty: true,
                                emit: Some(item.action.clone()),
                                ..Default::default()
                            };
                        }
                    }
                }
                let submit = if let (Some(inp), FlyoutViewState::ModulePopover(p)) =
                    (ui.active_input_id.as_deref(), &*view)
                {
                    match inp {
                        "ev:time" | "ev:title" => Some((p.module_id, "add")),
                        "todo:input" => Some((p.module_id, "add")),
                        "note:input" => Some((p.module_id, "add")),
                        "cls:subj" | "cls:room" | "cls:time" => Some((p.module_id, "add")),
                        "cd:title" | "cd:date" => Some((p.module_id, "save")),
                        "str:title" => Some((p.module_id, "save")),
                        "ql:input" => Some((p.module_id, "launch_input")),
                        "sn:code" | "sn:text" => Some((p.module_id, "add")),
                        "wx:city" => Some((p.module_id, "save_city")),
                        "pr:city" => Some((p.module_id, "refresh_city")),
                        "aqi:city" => Some((p.module_id, "search_city")),
                        "calc:expr" => Some((p.module_id, "key:=")),
                        _ => None,
                    }
                } else {
                    None
                };
                if let Some((mid, act)) = submit {
                    let _ = apply_local_popover_action(mid, act, view);
                    return InteractionResult {
                        dirty: true,
                        emit: Some(FlyoutAction::PopoverAction {
                            module_id: mid,
                            action: act.into(),
                        }),
                        ..Default::default()
                    };
                }
                InteractionResult::default()
            }
            _ => InteractionResult::default(),
        }
    }
}

fn apply_local_popover_action(
    _module_id: ModulePopoverId,
    action: &str,
    view: &mut FlyoutViewState,
) -> bool {
    let FlyoutViewState::ModulePopover(pop) = view else {
        return false;
    };
    match &mut pop.data {
        ModulePopoverData::Events {
            items,
            input_time,
            input_title,
        } => {
            if action == "add" {
                let title = input_title.trim().to_string();
                if title.is_empty() {
                    return false;
                }
                let time = if input_time.trim().is_empty() {
                    "15:00".to_string()
                } else {
                    input_time.trim().to_string()
                };
                let id = next_unique_id("ev", items.iter().map(|e| e.id.as_str()));
                items.push(EventEntry { id, title, time });
                input_title.clear();
                input_time.clear();
                return true;
            }
            if let Some(id) = action.strip_prefix("del:") {
                items.retain(|e| e.id != id);
                return true;
            }
            false
        }
        ModulePopoverData::Todo { items, input_text } => {
            if action == "add" {
                let text = input_text.trim().to_string();
                if text.is_empty() {
                    return false;
                }
                let id = next_unique_id("td", items.iter().map(|t| t.id.as_str()));
                items.push(TodoEntry {
                    id,
                    text,
                    completed: false,
                });
                input_text.clear();
                return true;
            }
            if let Some(id) = action.strip_prefix("toggle:") {
                if let Some(t) = items.iter_mut().find(|t| t.id == id) {
                    t.completed = !t.completed;
                    return true;
                }
            }
            if let Some(id) = action.strip_prefix("del:") {
                items.retain(|t| t.id != id);
                return true;
            }
            false
        }
        ModulePopoverData::QuickNote { items, input_text } => {
            if action == "add" {
                let text = input_text.trim().to_string();
                if text.is_empty() {
                    return false;
                }
                let id = next_unique_id("nt", items.iter().map(|n| n.id.as_str()));
                items.insert(0, QuickNoteEntry { id, text });
                input_text.clear();
                return true;
            }
            if let Some(id) = action.strip_prefix("del:") {
                items.retain(|n| n.id != id);
                return true;
            }
            false
        }
        ModulePopoverData::Clipboard { items } => {
            if action == "clear" {
                items.clear();
                return true;
            }
            false
        }
        ModulePopoverData::ClassSchedule {
            items,
            next_idx,
            input_subject,
            input_room,
            input_time,
        } => {
            if action == "add" {
                let subject = input_subject.trim().to_string();
                if subject.is_empty() {
                    return false;
                }
                let room = if input_room.trim().is_empty() {
                    "-".to_string()
                } else {
                    input_room.trim().to_string()
                };
                let time = if input_time.trim().is_empty() {
                    "09:00".to_string()
                } else {
                    input_time.trim().to_string()
                };
                let id = next_unique_id("cl", items.iter().map(|c| c.id.as_str()));
                items.push(ClassEntry {
                    id,
                    subject,
                    room,
                    time,
                });
                if next_idx.is_none() {
                    *next_idx = Some(0);
                }
                input_subject.clear();
                input_room.clear();
                input_time.clear();
                return true;
            }
            if let Some(id) = action.strip_prefix("del:") {
                items.retain(|c| c.id != id);
                *next_idx = (!items.is_empty()).then_some(0);
                return true;
            }
            false
        }
        ModulePopoverData::ScreenTime {
            active_seconds,
            offset_seconds,
            ..
        } => {
            if action == "reset_toggle" {
                *offset_seconds = if *offset_seconds > 0 { 0 } else { *active_seconds };
                return true;
            }
            false
        }
        ModulePopoverData::QuickLauncher { history, .. } => {
            if action == "clear_history" {
                history.clear();
                return true;
            }
            false
        }
        ModulePopoverData::TextSnippet {
            items,
            input_code,
            input_text,
        } => {
            if action == "add" {
                let code = input_code.trim().to_string();
                let text = input_text.trim().to_string();
                if code.is_empty() || text.is_empty() {
                    return false;
                }
                let id = next_unique_id("sn", items.iter().map(|s| s.id.as_str()));
                items.push(TextSnippetEntry { id, code, text });
                input_code.clear();
                input_text.clear();
                return true;
            }
            if let Some(id) = action.strip_prefix("del:") {
                items.retain(|s| s.id != id);
                return true;
            }
            false
        }
        ModulePopoverData::Weather {
            city,
            input_city,
            error,
            ..
        } => {
            if action == "save_city" {
                let c = input_city.trim().to_string();
                if !c.is_empty() {
                    *city = c;
                    input_city.clear();
                    *error = None;
                    return true;
                }
            }
            false
        }
        ModulePopoverData::PrayerTimes {
            location,
            input_city,
            error,
            ..
        } => {
            if action == "refresh_city" {
                let c = input_city.trim().to_string();
                if !c.is_empty() {
                    *location = c;
                    input_city.clear();
                    *error = None;
                    return true;
                }
            }
            false
        }
        ModulePopoverData::AirQuality {
            city,
            input_city,
            error,
            ..
        } => {
            if let Some(preset) = action.strip_prefix("city:") {
                *city = preset.to_string();
                *error = None;
                return true;
            }
            if action == "search_city" {
                let c = input_city.trim().to_string();
                if !c.is_empty() {
                    *city = c;
                    input_city.clear();
                    *error = None;
                    return true;
                }
            }
            false
        }
        ModulePopoverData::Pomodoro {
            is_break,
            running,
            remaining_sec,
            focus_mins,
            break_mins,
        } => {
            match action {
                "mode:focus" => {
                    *is_break = false;
                    *running = false;
                    *remaining_sec = *focus_mins * 60;
                }
                "mode:break" => {
                    *is_break = true;
                    *running = false;
                    *remaining_sec = *break_mins * 60;
                }
                "toggle" => *running = !*running,
                "reset" => {
                    *running = false;
                    *remaining_sec = if *is_break { *break_mins } else { *focus_mins } * 60;
                }
                _ => return false,
            }
            true
        }
        ModulePopoverData::Calculator {
            tab_conv,
            expr,
            conv_cat,
            conv_from,
            conv_to,
            ..
        } => {
            if action == "tab:calc" {
                *tab_conv = false;
                return true;
            }
            if action == "tab:conv" {
                *tab_conv = true;
                return true;
            }
            if let Some(k) = action.strip_prefix("key:") {
                match k {
                    "C" => expr.clear(),
                    "⌫" => {
                        expr.pop();
                    }
                    "=" => {
                        if let Some(v) = evaluate_calc_expression(expr) {
                            *expr = format_calc_number(v);
                        }
                    }
                    other => expr.push_str(other),
                }
                return true;
            }
            if let Some(cat) = action.strip_prefix("cat:") {
                *conv_cat = cat.to_string();
                let (f, t) = match cat {
                    "length" => ("km", "m"),
                    "weight" => ("kg", "g"),
                    "temp" => ("C", "F"),
                    _ => ("USD", "IDR"),
                };
                *conv_from = f.into();
                *conv_to = t.into();
                return true;
            }
            match action {
                "swap" => std::mem::swap(conv_from, conv_to),
                "cycle_from" => *conv_from = cycle_unit(conv_cat, conv_from),
                "cycle_to" => *conv_to = cycle_unit(conv_cat, conv_to),
                _ => return false,
            }
            true
        }
        ModulePopoverData::WaterTracker { intake_ml, .. } => {
            if action == "reset" {
                *intake_ml = 0;
                return true;
            }
            if let Some(ml) = action.strip_prefix("add:").and_then(|s| s.parse::<u32>().ok()) {
                *intake_ml = intake_ml.saturating_add(ml);
                return true;
            }
            false
        }
        ModulePopoverData::EyeRest {
            in_break,
            running,
            remaining_sec,
            ..
        } => {
            match action {
                "toggle" => *running = !*running,
                "rest20" => {
                    *in_break = true;
                    *running = true;
                    *remaining_sec = 20;
                }
                "reset" => {
                    *in_break = false;
                    *running = true;
                    *remaining_sec = 20 * 60;
                }
                _ => return false,
            }
            true
        }
        ModulePopoverData::DailyQuote { quote_idx } => {
            if action == "next" {
                *quote_idx = (*quote_idx + 1) % DAILY_QUOTES_EN.len();
                return true;
            }
            false
        }
        ModulePopoverData::MoodCheckin { selected_mood } => {
            if let Some(m) = action.strip_prefix("mood:").and_then(|s| s.parse::<u8>().ok()) {
                *selected_mood = Some(m);
                return true;
            }
            false
        }
        ModulePopoverData::WorldClock { pair_idx, .. } => {
            if let Some(idx) = action.strip_prefix("pair:").and_then(|s| s.parse::<usize>().ok()) {
                *pair_idx = idx % 5;
                return true;
            }
            false
        }
        ModulePopoverData::HabitStreak {
            count,
            checked_today,
            ..
        } => {
            match action {
                "toggle" => {
                    if *checked_today {
                        *checked_today = false;
                        *count = count.saturating_sub(1);
                    } else {
                        *checked_today = true;
                        *count = count.saturating_add(1);
                    }
                }
                "reset" => {
                    *checked_today = false;
                    *count = 0;
                }
                _ => return false,
            }
            true
        }
        ModulePopoverData::AmbientSound {
            active_preset,
            playing,
            ..
        } => {
            if let Some(idx) = action.strip_prefix("preset:").and_then(|s| s.parse::<usize>().ok()) {
                *active_preset = idx.min(3);
                return true;
            }
            if action == "toggle" {
                *playing = !*playing;
                return true;
            }
            false
        }
        _ => false,
    }
}
