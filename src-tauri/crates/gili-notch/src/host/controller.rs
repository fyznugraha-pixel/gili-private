use crate::host::NativeNotchAction;
use crate::model::{
    ExpandedTabId, IdleSize, NotchHitAction, NotchHitMap, NotchState, NotchVariant,
};
use crate::renderer::compute_body_rect;
use crate::surface::is_bottom_position;
use gili_native_gfx::{PointF, RectF, SpringParams, SpringValue};
use std::time::{Duration, Instant};

const MORPH_SPRING: SpringParams = SpringParams {
    response: 0.28,
    damping_ratio: 0.88,
};
const HOVER_EXPAND_DELAY: Duration = Duration::from_millis(160);
const HOVER_COLLAPSE_DELAY: Duration = Duration::from_millis(280);

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum NotchTriggerMode {
    #[default]
    Hover,
    Click,
}

pub struct NotchController {
    last_tick: Instant,
    width_spring: SpringValue,
    height_spring: SpringValue,
    pub trigger_mode: NotchTriggerMode,
    pub is_hovered: bool,
    hover_entered_at: Option<Instant>,
    hover_left_at: Option<Instant>,
    pub collapsed_variant: NotchVariant,
    pub active_body_rect: RectF,
    pub reduced_motion: bool,
}

impl NotchController {
    pub fn new(initial: &NotchState) -> Self {
        let (tw, th) = target_body_size(initial);
        let collapsed = match initial.variant {
            NotchVariant::Idle
            | NotchVariant::Media
            | NotchVariant::Compact
            | NotchVariant::PomoIdle => initial.variant,
            _ => NotchVariant::Idle,
        };
        Self {
            last_tick: Instant::now(),
            width_spring: SpringValue::settled(tw),
            height_spring: SpringValue::settled(th),
            trigger_mode: NotchTriggerMode::Hover,
            is_hovered: false,
            hover_entered_at: None,
            hover_left_at: None,
            collapsed_variant: collapsed,
            active_body_rect: RectF::new(0.0, 0.0, tw, th),
            reduced_motion: false,
        }
    }

    pub fn current_size(&self) -> (f32, f32) {
        (
            self.width_spring.value.max(1.0),
            self.height_spring.value.max(1.0),
        )
    }

    pub fn is_point_in_active_body(&self, x: f32, y: f32) -> bool {
        let r = self.active_body_rect;
        if r.w <= 1.5 || r.h <= 1.5 {
            return false;
        }
        let pad = 6.0;
        x >= r.x - pad && x <= r.right() + pad && y >= r.y - pad && y <= r.bottom() + pad
    }

    pub fn is_animating(&self, state: &NotchState) -> bool {
        !self.width_spring.is_settled()
            || !self.height_spring.is_settled()
            || (state.variant != NotchVariant::Hidden && state.media.is_playing)
    }

    pub fn update_hover(&mut self, inside: bool, state: &mut NotchState) -> Option<NativeNotchAction> {
        if state.variant == NotchVariant::Hidden {
            self.is_hovered = false;
            self.hover_entered_at = None;
            self.hover_left_at = None;
            return None;
        }
        let now = Instant::now();
        if inside {
            self.hover_left_at = None;
            if !self.is_hovered {
                self.is_hovered = true;
                if state.variant != NotchVariant::Expanded {
                    self.hover_entered_at = Some(now);
                }
            }
            if state.variant == NotchVariant::Expanded {
                self.hover_entered_at = None;
            } else if self.trigger_mode == NotchTriggerMode::Hover {
                if let Some(entered) = self.hover_entered_at {
                    if now.duration_since(entered) >= HOVER_EXPAND_DELAY {
                        self.hover_entered_at = None;
                        return self.expand(state);
                    }
                }
            }
        } else {
            self.hover_entered_at = None;
            if self.is_hovered {
                self.is_hovered = false;
                if state.variant == NotchVariant::Expanded {
                    self.hover_left_at = Some(now);
                }
            }
            if state.variant != NotchVariant::Expanded {
                self.hover_left_at = None;
            } else if self.trigger_mode == NotchTriggerMode::Hover {
                if let Some(left) = self.hover_left_at {
                    if now.duration_since(left) >= HOVER_COLLAPSE_DELAY {
                        self.hover_left_at = None;
                        return self.collapse(state);
                    }
                }
            }
        }
        None
    }

    pub fn expand(&mut self, state: &mut NotchState) -> Option<NativeNotchAction> {
        self.hover_entered_at = None;
        self.hover_left_at = None;
        if state.variant == NotchVariant::Expanded || state.variant == NotchVariant::Hidden {
            return None;
        }
        if matches!(
            state.variant,
            NotchVariant::Idle | NotchVariant::Media | NotchVariant::Compact | NotchVariant::PomoIdle
        ) {
            self.collapsed_variant = state.variant;
        }
        state.variant = NotchVariant::Expanded;
        Some(NativeNotchAction::VariantChanged(NotchVariant::Expanded))
    }

    pub fn collapse(&mut self, state: &mut NotchState) -> Option<NativeNotchAction> {
        self.hover_left_at = None;
        self.hover_entered_at = None;
        if !matches!(
            state.variant,
            NotchVariant::Expanded
                | NotchVariant::NotifHud
                | NotchVariant::NotifCompact
                | NotchVariant::NotifCard
        ) {
            return None;
        }
        let target = if state.media.is_playing && !state.media.title.is_empty() {
            NotchVariant::Media
        } else if self.collapsed_variant == NotchVariant::Media {
            NotchVariant::Idle
        } else {
            self.collapsed_variant
        };
        state.variant = target;
        Some(NativeNotchAction::VariantChanged(target))
    }

    pub fn step_tab(&mut self, delta: isize, state: &mut NotchState) -> Option<NativeNotchAction> {
        if state.frame.tabs.is_empty() {
            return None;
        }
        let len = state.frame.tabs.len() as isize;
        let next_idx = (state.frame.current_page_index as isize + delta).clamp(0, len - 1) as usize;
        if next_idx == state.frame.current_page_index {
            return None;
        }
        self.select_tab_index(next_idx, state)
    }

    pub fn select_tab_index(
        &mut self,
        index: usize,
        state: &mut NotchState,
    ) -> Option<NativeNotchAction> {
        let tab = *state.frame.tabs.get(index)?;
        state.frame.current_page_index = index;
        state.frame.active_tab = tab;
        state.frame.title = tab.default_title(false).to_string();
        state.frame.has_prev = index > 0;
        state.frame.has_next = index + 1 < state.frame.tabs.len();
        state.frame.is_music_page = tab == ExpandedTabId::MediaExpanded;
        state.frame.hide_title_bar = matches!(tab, ExpandedTabId::PrayerReminder | ExpandedTabId::AiChat);
        state.frame.is_notifications_active = tab == ExpandedTabId::NotifCenter;
        state.frame.is_settings_active = tab == ExpandedTabId::Settings;
        Some(NativeNotchAction::TabChanged(tab))
    }

    pub fn handle_left_down(
        &mut self,
        x: f32,
        y: f32,
        hits: &NotchHitMap,
        state: &mut NotchState,
    ) -> Option<NativeNotchAction> {
        if state.variant == NotchVariant::Hidden {
            return None;
        }

        let Some(hit) = hits.hit_test(PointF::new(x, y)).cloned() else {
            return if state.variant != NotchVariant::Expanded {
                self.expand(state)
            } else {
                None
            };
        };
        match hit {
            NotchHitAction::NavPrev => self.step_tab(-1, state),
            NotchHitAction::NavNext => self.step_tab(1, state),
            NotchHitAction::SelectTab(idx) => self.select_tab_index(idx, state),
            NotchHitAction::ToggleNotifications => {
                if state.frame.active_tab == ExpandedTabId::NotifCenter {
                    let target_idx = state
                        .frame
                        .tabs
                        .get(state.frame.current_page_index)
                        .filter(|t| **t != ExpandedTabId::NotifCenter)
                        .map(|_| state.frame.current_page_index)
                        .or_else(|| {
                            state
                                .frame
                                .tabs
                                .iter()
                                .position(|t| *t == ExpandedTabId::QuickControl)
                        })
                        .or_else(|| {
                            state
                                .frame
                                .tabs
                                .iter()
                                .position(|t| *t != ExpandedTabId::NotifCenter)
                        })
                        .unwrap_or(0);
                    self.select_tab_index(target_idx, state)
                } else {
                    state.frame.active_tab = ExpandedTabId::NotifCenter;
                    state.frame.title = ExpandedTabId::NotifCenter.default_title(false).to_string();
                    state.frame.is_notifications_active = true;
                    state.frame.is_music_page = false;
                    state.frame.is_settings_active = false;
                    state.frame.hide_title_bar = false;
                    Some(NativeNotchAction::TabChanged(ExpandedTabId::NotifCenter))
                }
            }
            NotchHitAction::ToggleSettings => Some(NativeNotchAction::OpenSettingsRequested),
            NotchHitAction::ToggleMediaPlay => {
                state.tabs.media.is_playing = !state.tabs.media.is_playing;
                state.media.is_playing = state.tabs.media.is_playing;
                Some(NativeNotchAction::MediaCommand("play_pause".into()))
            }
            NotchHitAction::MediaPrev => Some(NativeNotchAction::MediaCommand("prev".into())),
            NotchHitAction::MediaNext => Some(NativeNotchAction::MediaCommand("next".into())),
            NotchHitAction::MediaToggleLyrics => {
                state.tabs.media.show_lyrics = !state.tabs.media.show_lyrics;
                Some(NativeNotchAction::LyricsToggled(state.tabs.media.show_lyrics))
            }
            NotchHitAction::OpenMiniPlayer => Some(NativeNotchAction::OpenMiniPlayerRequested),
            NotchHitAction::ExpandNotch => self.expand(state),
            NotchHitAction::IdleSlotClick(slot) => {
                let target_tab = match slot {
                    crate::model::IdleSlotItem::Todo => Some(ExpandedTabId::Todo),
                    crate::model::IdleSlotItem::Prayer => Some(ExpandedTabId::PrayerReminder),
                    crate::model::IdleSlotItem::Shelf => Some(ExpandedTabId::DropShelf),
                    crate::model::IdleSlotItem::Notifications => Some(ExpandedTabId::NotifCenter),
                    crate::model::IdleSlotItem::Cpu
                    | crate::model::IdleSlotItem::Ram
                    | crate::model::IdleSlotItem::Netspeed
                    | crate::model::IdleSlotItem::Ping
                    | crate::model::IdleSlotItem::Fps => Some(ExpandedTabId::SysMonitor),
                    _ => None,
                };
                if let Some(tab) = target_tab {
                    if let Some(idx) = state.frame.tabs.iter().position(|t| *t == tab) {
                        let _ = self.select_tab_index(idx, state);
                    } else {
                        state.frame.active_tab = tab;
                        state.frame.title = tab.default_title(false).to_string();
                        state.frame.is_notifications_active = tab == ExpandedTabId::NotifCenter;
                        state.frame.is_music_page = tab == ExpandedTabId::MediaExpanded;
                        state.frame.is_settings_active = tab == ExpandedTabId::Settings;
                        state.frame.hide_title_bar =
                            matches!(tab, ExpandedTabId::PrayerReminder | ExpandedTabId::AiChat);
                    }
                }
                self.expand(state)
            }
            NotchHitAction::TabAction(cmd) => Some(NativeNotchAction::TabAction(cmd)),
            NotchHitAction::NotifClick => Some(NativeNotchAction::NotifOpened),
            NotchHitAction::NotifDismiss => self.collapse(state),
        }
    }

    pub fn handle_wheel(&mut self, delta: i32, state: &mut NotchState) -> Option<NativeNotchAction> {
        if state.variant != NotchVariant::Expanded || delta == 0 {
            return None;
        }
        let step = if delta > 0 { -1 } else { 1 };
        self.step_tab(step, state)
    }

    /// Advances width & height springs and updates `active_body_rect`.
    /// Returns recommended sleep timeout in ms (`16` when animating, `32` when hovered, `64` when idle).
    pub fn tick(&mut self, canvas_w: f32, canvas_h: f32, state: &NotchState) -> u32 {
        let now = Instant::now();
        let dt = now.duration_since(self.last_tick).as_secs_f32().clamp(0.001, 0.05);
        self.last_tick = now;
        self.tick_dt(dt, canvas_w, canvas_h, state)
    }

    /// Deterministic step with caller-supplied delta time in seconds.
    pub fn tick_dt(&mut self, dt: f32, canvas_w: f32, canvas_h: f32, state: &NotchState) -> u32 {
        let (tw, th) = target_body_size(state);
        self.width_spring.set_target(tw, self.reduced_motion);
        self.height_spring.set_target(th, self.reduced_motion);
        self.width_spring.step(dt, MORPH_SPRING, self.reduced_motion);
        self.height_spring.step(dt, MORPH_SPRING, self.reduced_motion);

        let (cw, ch) = self.current_size();
        self.active_body_rect = compute_body_rect(canvas_w, canvas_h, cw, ch, state);

        let animating = !self.width_spring.is_settled()
            || !self.height_spring.is_settled()
            || self.hover_entered_at.is_some()
            || self.hover_left_at.is_some();

        if animating || state.media.is_playing {
            16
        } else if self.is_hovered {
            32
        } else {
            64
        }
    }
}

pub fn target_body_size(state: &NotchState) -> (f32, f32) {
    let h_scale = state.idle.size.height() / 32.0;
    match state.variant {
        NotchVariant::Hidden => (0.0, 0.0),
        NotchVariant::Compact => ((52.0 * h_scale).round(), (7.0 * h_scale).round()),
        NotchVariant::Idle => match state.idle.size {
            IdleSize::Compact => (176.0, 28.0),
            IdleSize::Default => (208.0, 32.0),
            IdleSize::Large => (240.0, 36.0),
        },
        NotchVariant::Media => (264.0, (48.0 * h_scale).round()),
        NotchVariant::PomoIdle => (280.0, (40.0 * h_scale).round()),
        NotchVariant::NotifHud => (250.0, (48.0 * h_scale).round()),
        NotchVariant::NotifCompact => (280.0, (48.0 * h_scale).round()),
        NotchVariant::NotifCard => (372.0, 88.0),
        NotchVariant::Expanded => match state.frame.active_tab {
            ExpandedTabId::AiChat => (680.0, 430.0),
            ExpandedTabId::NotifCenter => (680.0, 376.0),
            _ if is_bottom_position(state.surface.position) => (680.0, 330.0),
            _ => (680.0, 292.0),
        },
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn expanded_tab_heights_match_spec() {
        let mut st = NotchState::default();
        st.variant = NotchVariant::Expanded;
        st.frame.active_tab = ExpandedTabId::MediaExpanded;
        assert_eq!(target_body_size(&st), (680.0, 292.0));

        st.frame.active_tab = ExpandedTabId::NotifCenter;
        assert_eq!(target_body_size(&st), (680.0, 376.0));

        st.frame.active_tab = ExpandedTabId::AiChat;
        assert_eq!(target_body_size(&st), (680.0, 430.0));
    }

    #[test]
    fn spring_morphs_smoothly_between_idle_and_expanded() {
        let mut st = NotchState::default();
        st.variant = NotchVariant::Idle;
        let mut ctrl = NotchController::new(&st);
        assert_eq!(ctrl.current_size(), (208.0, 32.0));

        ctrl.expand(&mut st);
        assert_eq!(st.variant, NotchVariant::Expanded);
        for _ in 0..75 {
            ctrl.tick_dt(1.0 / 60.0, 740.0, 480.0, &st);
        }
        let (w, h) = ctrl.current_size();
        assert!((w - 680.0).abs() < 2.0, "expected w~680, got {w}");
        assert!((h - 292.0).abs() < 2.0, "expected h~292, got {h}");
    }

    #[test]
    fn tab_navigation_updates_title_bar_flags() {
        let mut st = NotchState::default();
        st.variant = NotchVariant::Expanded;
        st.frame.tabs = vec![
            ExpandedTabId::MediaExpanded,
            ExpandedTabId::PrayerReminder,
            ExpandedTabId::AiChat,
        ];
        st.frame.current_page_index = 0;
        let mut ctrl = NotchController::new(&st);

        ctrl.step_tab(1, &mut st);
        assert_eq!(st.frame.active_tab, ExpandedTabId::PrayerReminder);
        assert!(st.frame.hide_title_bar);

        ctrl.step_tab(1, &mut st);
        assert_eq!(st.frame.active_tab, ExpandedTabId::AiChat);
        assert!(st.frame.hide_title_bar);
        assert!(!st.frame.has_next);
    }

    #[test]
    fn hidden_variant_has_no_hit_body_and_ignores_clicks() {
        let mut st = NotchState::default();
        st.variant = NotchVariant::Hidden;
        let mut ctrl = NotchController::new(&st);
        ctrl.tick_dt(1.0 / 60.0, 740.0, 480.0, &st);
        let r = ctrl.active_body_rect;
        assert!(!ctrl.is_point_in_active_body(r.x, r.y));
        let hits = NotchHitMap::default();
        assert!(ctrl.handle_left_down(r.x, r.y, &hits, &mut st).is_none());
        assert_eq!(st.variant, NotchVariant::Hidden);
    }

    #[test]
    fn hover_leave_clears_when_collapsed_and_programmatic_expand_holds() {
        let mut st = NotchState::default();
        st.variant = NotchVariant::Idle;
        let mut ctrl = NotchController::new(&st);

        // Hover over Idle then leave before expand delay
        ctrl.update_hover(true, &mut st);
        ctrl.update_hover(false, &mut st);
        assert_eq!(ctrl.tick_dt(1.0 / 60.0, 740.0, 480.0, &st), 64);

        // Programmatic expand while cursor is outside should not collapse immediately
        assert!(ctrl.expand(&mut st).is_some());
        assert_eq!(st.variant, NotchVariant::Expanded);
        assert!(ctrl.update_hover(false, &mut st).is_none());
        assert_eq!(st.variant, NotchVariant::Expanded);
    }

    #[test]
    fn non_expanded_hit_actions_fire_before_fallback_expand() {
        let mut st = NotchState::default();
        st.variant = NotchVariant::NotifCard;
        let mut ctrl = NotchController::new(&st);
        let mut hits = NotchHitMap::default();
        hits.push(RectF::new(10.0, 10.0, 24.0, 24.0), NotchHitAction::NotifDismiss);

        let act = ctrl.handle_left_down(20.0, 20.0, &hits, &mut st);
        assert!(matches!(
            act,
            Some(NativeNotchAction::VariantChanged(NotchVariant::Idle))
        ));
        assert_eq!(st.variant, NotchVariant::Idle);
    }

    #[test]
    fn collapse_escapes_empty_media_pill_and_notif_toggle_never_traps() {
        let mut st = NotchState::default();
        st.variant = NotchVariant::Media;
        st.media.title = "Song".into();
        st.media.is_playing = true;
        let mut ctrl = NotchController::new(&st);

        // Expand from Media, then media stops while expanded -> collapse must return to Idle
        ctrl.expand(&mut st);
        st.media.is_playing = false;
        st.media.title.clear();
        ctrl.collapse(&mut st);
        assert_eq!(st.variant, NotchVariant::Idle);

        // ToggleNotifications enters NotifCenter clearing stale flags, and toggles back out even if current_page_index is NotifCenter
        ctrl.expand(&mut st);
        st.frame.tabs = vec![ExpandedTabId::QuickControl, ExpandedTabId::NotifCenter];
        st.frame.current_page_index = 1;
        st.frame.is_music_page = true;
        let mut hits = NotchHitMap::default();
        hits.push(RectF::new(0.0, 0.0, 20.0, 20.0), NotchHitAction::ToggleNotifications);
        ctrl.handle_left_down(10.0, 10.0, &hits, &mut st);
        assert_eq!(st.frame.active_tab, ExpandedTabId::NotifCenter);
        assert!(!st.frame.is_music_page);

        ctrl.handle_left_down(10.0, 10.0, &hits, &mut st);
        assert_eq!(st.frame.active_tab, ExpandedTabId::QuickControl);
    }
}
