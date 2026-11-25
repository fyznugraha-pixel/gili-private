use crate::host::{current_local_datetime, NativeStandbyAction};
use crate::model::StandbyState;
use crate::overlay::{StandbyHitAction, StandbyHitMap};
use gili_core::config::standby::{
    StandbyClockStyle, StandbyLeftWidget, StandbyNightMode, StandbyRightWidget, StandbyScreen,
};
use gili_native_gfx::cubic_bezier_ease;
use std::time::{Duration, Instant};

const BURN_IN_OFFSETS: [(f32, f32); 8] = [
    (0.0, 0.0),
    (2.0, 0.0),
    (2.0, 2.0),
    (0.0, 2.0),
    (-2.0, 2.0),
    (-2.0, 0.0),
    (-2.0, -2.0),
    (0.0, -2.0),
];

const SCREENS: [StandbyScreen; 4] = [
    StandbyScreen::Widgets,
    StandbyScreen::Clock,
    StandbyScreen::Media,
    StandbyScreen::Weather,
];

const CLOCK_STYLES: [StandbyClockStyle; 4] = [
    StandbyClockStyle::BoldDuo,
    StandbyClockStyle::EditorialSerif,
    StandbyClockStyle::MinimalMono,
    StandbyClockStyle::AnalogRail,
];

const LEFT_WIDGETS: [StandbyLeftWidget; 4] = [
    StandbyLeftWidget::ClockAnalog,
    StandbyLeftWidget::ClockDigital,
    StandbyLeftWidget::Pomodoro,
    StandbyLeftWidget::Todo,
];

const RIGHT_WIDGETS: [StandbyRightWidget; 5] = [
    StandbyRightWidget::WeatherPrayer,
    StandbyRightWidget::Media,
    StandbyRightWidget::Calendar,
    StandbyRightWidget::Hydration,
    StandbyRightWidget::System,
];

const HUD_AUTO_HIDE_MS: u64 = 4500;
const ENTER_ANIM_MS: f32 = 320.0;
const EXIT_ANIM_MS: f32 = 240.0;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum TransitionPhase {
    Entering,
    Visible,
    Exiting,
}

/// Manages HUD auto-hide, enter/exit dissolve, burn-in pixel shift, and 1:1 StandbyApp.tsx input semantics.
pub struct StandbyInputController {
    pub opened_at: Instant,
    pub phase: TransitionPhase,
    pub phase_started_at: Instant,
    pub last_tick_at: Instant,
    pub hud_last_bump: Instant,
    pub hud_visible: bool,
    pub initial_pointer: Option<(i32, i32)>,
    pub night_override: Option<bool>,
    pub shift_index: usize,
    pub last_shift_at: Instant,
    pub wheel_accum_left: i32,
    pub wheel_accum_right: i32,
    pub last_visual_changed: bool,
}

impl StandbyInputController {
    pub fn new(reduced_motion: bool) -> Self {
        let now = Instant::now();
        Self {
            opened_at: now,
            phase: if reduced_motion {
                TransitionPhase::Visible
            } else {
                TransitionPhase::Entering
            },
            phase_started_at: now,
            last_tick_at: now,
            hud_last_bump: now,
            hud_visible: true,
            initial_pointer: None,
            night_override: None,
            shift_index: 0,
            last_shift_at: now,
            wheel_accum_left: 0,
            wheel_accum_right: 0,
            last_visual_changed: true,
        }
    }

    pub fn reset_for_reopen(&mut self, reduced_motion: bool) {
        let now = Instant::now();
        self.opened_at = now;
        self.initial_pointer = None;
        self.hud_visible = true;
        self.hud_last_bump = now;
        self.last_tick_at = now;
        self.phase_started_at = now;
        self.phase = if reduced_motion {
            TransitionPhase::Visible
        } else {
            TransitionPhase::Entering
        };
        self.last_visual_changed = true;
    }

    pub fn begin_exit(&mut self, reduced_motion: bool) {
        if self.phase == TransitionPhase::Exiting {
            return;
        }
        self.phase = TransitionPhase::Exiting;
        self.phase_started_at = if reduced_motion {
            Instant::now() - Duration::from_secs(1)
        } else {
            Instant::now()
        };
    }

    pub fn bump_hud(&mut self) {
        self.hud_visible = true;
        self.hud_last_bump = Instant::now();
    }

    /// Advances time, transitions, burn-in pixel shift, and returns `(should_close_now, next_wake_ms)`.
    pub fn tick(&mut self, state: &mut StandbyState) -> (bool, u32) {
        let now = Instant::now();
        let dt_sec = now.duration_since(self.last_tick_at).as_secs_f64().clamp(0.0, 2.0);
        self.last_tick_at = now;
        let prev_media_sec = state.media.live_position_sec.floor() as i64;
        let prev_lyric_idx = state.lyrics.active_index;
        if state.media.is_playing && dt_sec > 0.0 {
            if state.media.live_duration_sec > 0.0 {
                state.media.live_position_sec =
                    (state.media.live_position_sec + dt_sec).min(state.media.live_duration_sec);
            } else {
                state.media.live_position_sec += dt_sec;
            }
            if state.lyrics.synced && !state.lyrics.lines.is_empty() {
                let eff = state.media.live_position_sec + 0.12;
                let mut next_idx: isize = -1;
                for (idx, ln) in state.lyrics.lines.iter().enumerate() {
                    if eff >= ln.time_sec {
                        next_idx = idx as isize;
                    } else {
                        break;
                    }
                }
                state.lyrics.active_index = next_idx;
            }
        }
        let media_visual_changed = state.config.active_screen == StandbyScreen::Media
            && state.media.is_playing
            && (state.lyrics.active_index != prev_lyric_idx
                || state.media.live_position_sec.floor() as i64 != prev_media_sec);

        let needs_sec = state.config.show_seconds
            || (state.config.active_screen == StandbyScreen::Widgets
                && state.config.left_widget == StandbyLeftWidget::Pomodoro
                && state.pomodoro.running);
        let prev_time = (
            state.now.year,
            state.now.month,
            state.now.day,
            state.now.hour,
            state.now.minute,
            if needs_sec { state.now.second } else { 0 },
        );
        let prev_night = state.night;
        let prev_shift = state.burn_in_offset;
        let prev_hud_op = state.hud_opacity;
        let prev_stage_op = state.stage_opacity;
        let prev_stage_scale = state.stage_scale;
        let prev_interactive = state.interactive_controls_visible;

        state.now = current_local_datetime();

        // Night mode resolution (override or auto 21:00..06:00 / always / off)
        state.night = self.night_override.unwrap_or_else(|| match state.config.night_mode {
            StandbyNightMode::Always => true,
            StandbyNightMode::Off => false,
            StandbyNightMode::Auto => state.now.hour >= 21 || state.now.hour < 6,
        });

        // Burn-in pixel shift every 60s
        if state.config.burn_in_protection && !state.reduced_motion {
            if now.duration_since(self.last_shift_at) >= Duration::from_secs(60) {
                self.shift_index = (self.shift_index + 1) % BURN_IN_OFFSETS.len();
                self.last_shift_at = now;
            }
            let (rx, ry) = BURN_IN_OFFSETS[self.shift_index];
            let scale = if state.deep_eco_active { 1.5 } else { 1.0 };
            state.burn_in_offset = ((rx * scale).round(), (ry * scale).round());
        } else {
            state.burn_in_offset = (0.0, 0.0);
        }

        // HUD auto-hide after 4.5s of pointer inactivity
        let hud_elapsed = now.duration_since(self.hud_last_bump).as_millis() as u64;
        if self.hud_visible && hud_elapsed >= HUD_AUTO_HIDE_MS {
            self.hud_visible = false;
        }
        let target_hud = if self.phase == TransitionPhase::Visible && self.hud_visible {
            1.0
        } else {
            0.0
        };
        let hud_delta = target_hud - state.hud_opacity;
        if hud_delta.abs() < 0.03 {
            state.hud_opacity = target_hud;
        } else {
            state.hud_opacity += hud_delta * 0.25;
        }
        state.interactive_controls_visible = !state.close_on_activity && state.hud_opacity > 0.05;

        // Enter/exit stage animation
        let mut animating = hud_delta.abs() >= 0.03;
        match self.phase {
            TransitionPhase::Entering => {
                let t = (now.duration_since(self.phase_started_at).as_secs_f32() * 1000.0 / ENTER_ANIM_MS)
                    .clamp(0.0, 1.0);
                let ease = cubic_bezier_ease(0.22, 1.0, 0.36, 1.0, t);
                state.stage_opacity = ease;
                state.stage_scale = 1.032 - 0.032 * ease;
                if t >= 1.0 {
                    self.phase = TransitionPhase::Visible;
                    state.stage_opacity = 1.0;
                    state.stage_scale = 1.0;
                } else {
                    animating = true;
                }
            }
            TransitionPhase::Visible => {
                state.stage_opacity = 1.0;
                state.stage_scale = 1.0;
            }
            TransitionPhase::Exiting => {
                let t = (now.duration_since(self.phase_started_at).as_secs_f32() * 1000.0 / EXIT_ANIM_MS)
                    .clamp(0.0, 1.0);
                let ease = 1.0 - (1.0 - t).powi(2);
                state.stage_opacity = (1.0 - ease).clamp(0.0, 1.0);
                state.stage_scale = 1.0 - 0.028 * ease;
                state.hud_opacity = 0.0;
                if t >= 1.0 {
                    return (true, 0);
                }
                animating = true;
            }
        }

        // Adaptive frame pacing (exact mirror of standbyClockPolicy.ts)
        let wake_ms = if animating {
            16
        } else if state.config.active_screen == StandbyScreen::Media && state.media.is_playing {
            if state.deep_eco_active { 1000 } else { 250 }
        } else if self.hud_visible && !state.close_on_activity {
            let rem = HUD_AUTO_HIDE_MS.saturating_sub(hud_elapsed).clamp(100, 1000);
            rem as u32
        } else if state.config.show_seconds
            || (state.config.active_screen == StandbyScreen::Widgets
                && state.config.left_widget == StandbyLeftWidget::Pomodoro
                && state.pomodoro.running)
        {
            1000
        } else {
            15_000
        };

        let cur_time = (
            state.now.year,
            state.now.month,
            state.now.day,
            state.now.hour,
            state.now.minute,
            if needs_sec { state.now.second } else { 0 },
        );
        self.last_visual_changed = animating
            || cur_time != prev_time
            || state.night != prev_night
            || state.burn_in_offset != prev_shift
            || (state.hud_opacity - prev_hud_op).abs() > 0.001
            || (state.stage_opacity - prev_stage_op).abs() > 0.001
            || (state.stage_scale - prev_stage_scale).abs() > 0.0005
            || state.interactive_controls_visible != prev_interactive
            || media_visual_changed;

        (false, wake_ms)
    }

    pub fn on_pointer_move(&mut self, x: i32, y: i32, close_on_activity: bool) -> Option<NativeStandbyAction> {
        if close_on_activity {
            if self.opened_at.elapsed() < Duration::from_millis(850) {
                return None;
            }
            match self.initial_pointer {
                None => {
                    self.initial_pointer = Some((x, y));
                    return None;
                }
                Some((ix, iy)) => {
                    let dist = (((x - ix) as f32).powi(2) + ((y - iy) as f32).powi(2)).sqrt();
                    if dist > 12.0 {
                        return Some(NativeStandbyAction::CloseRequested);
                    }
                    return None;
                }
            }
        }
        self.bump_hud();
        None
    }

    pub fn on_key_down(&mut self, vk: u32, state: &mut StandbyState) -> Option<NativeStandbyAction> {
        if state.close_on_activity {
            if self.opened_at.elapsed() >= Duration::from_millis(500) {
                return Some(NativeStandbyAction::CloseRequested);
            }
            return None;
        }
        self.bump_hud();
        match vk {
            0x1B => Some(NativeStandbyAction::CloseRequested), // VK_ESCAPE
            0x27 => {
                // VK_RIGHT
                let idx = SCREENS.iter().position(|&s| s == state.config.active_screen).unwrap_or(0);
                state.config.active_screen = SCREENS[(idx + 1) % SCREENS.len()];
                Some(NativeStandbyAction::ConfigChanged(state.config.clone()))
            }
            0x25 => {
                // VK_LEFT
                let idx = SCREENS.iter().position(|&s| s == state.config.active_screen).unwrap_or(0);
                state.config.active_screen = SCREENS[(idx + SCREENS.len() - 1) % SCREENS.len()];
                Some(NativeStandbyAction::ConfigChanged(state.config.clone()))
            }
            0x4E => {
                // 'N' toggle night mode override
                self.night_override = Some(!state.night);
                state.night = !state.night;
                None
            }
            0x20 => Some(NativeStandbyAction::MediaAction("toggle")), // VK_SPACE
            _ => None,
        }
    }

    pub fn on_wheel(
        &mut self,
        x_logical: f32,
        viewport_w: f32,
        delta: i32,
        state: &mut StandbyState,
    ) -> Option<NativeStandbyAction> {
        if state.close_on_activity {
            if self.opened_at.elapsed() >= Duration::from_millis(500) {
                return Some(NativeStandbyAction::CloseRequested);
            }
            return None;
        }
        self.bump_hud();
        if state.config.active_screen != StandbyScreen::Widgets {
            return None;
        }
        let is_left = x_logical < viewport_w * 0.5;
        let accum = if is_left {
            &mut self.wheel_accum_left
        } else {
            &mut self.wheel_accum_right
        };
        *accum += delta;
        if accum.abs() < 120 {
            return None;
        }
        let step = if *accum > 0 { -1 } else { 1 };
        *accum = 0;
        if is_left {
            cycle_left(&mut state.config, step);
        } else {
            cycle_right(&mut state.config, step);
        }
        Some(NativeStandbyAction::ConfigChanged(state.config.clone()))
    }

    pub fn on_click(
        &mut self,
        x_logical: f32,
        y_logical: f32,
        hits: &StandbyHitMap,
        state: &mut StandbyState,
    ) -> Option<NativeStandbyAction> {
        if state.close_on_activity {
            if self.opened_at.elapsed() >= Duration::from_millis(500) {
                return Some(NativeStandbyAction::CloseRequested);
            }
            return None;
        }
        self.bump_hud();
        let hit = hits.hit_test(x_logical, y_logical)?;
        match hit {
            StandbyHitAction::SelectScreen(scr) => {
                state.config.active_screen = scr;
                Some(NativeStandbyAction::ConfigChanged(state.config.clone()))
            }
            StandbyHitAction::ToggleNightMode => {
                self.night_override = Some(!state.night);
                state.night = !state.night;
                None
            }
            StandbyHitAction::OpenSettings => Some(NativeStandbyAction::OpenSettings),
            StandbyHitAction::Dismiss => Some(NativeStandbyAction::CloseRequested),
            StandbyHitAction::StepLeftWidget(delta) => {
                cycle_left(&mut state.config, delta);
                Some(NativeStandbyAction::ConfigChanged(state.config.clone()))
            }
            StandbyHitAction::StepRightWidget(delta) => {
                cycle_right(&mut state.config, delta);
                Some(NativeStandbyAction::ConfigChanged(state.config.clone()))
            }
            StandbyHitAction::CycleClockStyle => {
                let idx = CLOCK_STYLES.iter().position(|&s| s == state.config.clock_style).unwrap_or(0);
                state.config.clock_style = CLOCK_STYLES[(idx + 1) % CLOCK_STYLES.len()];
                Some(NativeStandbyAction::ConfigChanged(state.config.clone()))
            }
            StandbyHitAction::TogglePomodoro => Some(NativeStandbyAction::TogglePomodoro),
            StandbyHitAction::ResetPomodoro => Some(NativeStandbyAction::ResetPomodoro),
            StandbyHitAction::ToggleTodo(id) => Some(NativeStandbyAction::ToggleTodo(id)),
            StandbyHitAction::LogWater(ml) => Some(NativeStandbyAction::LogWater(ml)),
            StandbyHitAction::TogglePrayer(id) => Some(NativeStandbyAction::TogglePrayer(id)),
            StandbyHitAction::MediaPrev => Some(NativeStandbyAction::MediaAction("prev")),
            StandbyHitAction::MediaToggle => Some(NativeStandbyAction::MediaAction("toggle")),
            StandbyHitAction::MediaNext => Some(NativeStandbyAction::MediaAction("next")),
            StandbyHitAction::MediaSeekRatio(ratio) => {
                if state.media.live_duration_sec > 0.0 {
                    let pos = (ratio as f64) * state.media.live_duration_sec;
                    state.media.live_position_sec = pos;
                    Some(NativeStandbyAction::MediaSeek(pos))
                } else {
                    None
                }
            }
        }
    }
}

fn cycle_left(cfg: &mut gili_core::config::standby::StandbyConfig, delta: i32) {
    let len = LEFT_WIDGETS.len() as i32;
    let idx = LEFT_WIDGETS.iter().position(|&w| w == cfg.left_widget).unwrap_or(0) as i32;
    cfg.left_widget = LEFT_WIDGETS[(idx + delta).rem_euclid(len) as usize];
}

fn cycle_right(cfg: &mut gili_core::config::standby::StandbyConfig, delta: i32) {
    let len = RIGHT_WIDGETS.len() as i32;
    let idx = RIGHT_WIDGETS.iter().position(|&w| w == cfg.right_widget).unwrap_or(0) as i32;
    cfg.right_widget = RIGHT_WIDGETS[(idx + delta).rem_euclid(len) as usize];
}

#[cfg(test)]
mod tests {
    use super::*;
    use gili_core::i18n::Language;

    #[test]
    fn wheel_and_keyboard_cycle_screens_and_widgets() {
        let mut st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
        st.config.active_screen = StandbyScreen::Widgets;
        let mut ctrl = StandbyInputController::new(true);

        let ev = ctrl.on_key_down(0x27, &mut st);
        assert!(matches!(ev, Some(NativeStandbyAction::ConfigChanged(_))));
        assert_eq!(st.config.active_screen, StandbyScreen::Clock);

        let ev2 = ctrl.on_key_down(0x25, &mut st);
        assert!(matches!(ev2, Some(NativeStandbyAction::ConfigChanged(_))));
        assert_eq!(st.config.active_screen, StandbyScreen::Widgets);

        let w = ctrl.on_wheel(100.0, 1280.0, -120, &mut st);
        assert!(matches!(w, Some(NativeStandbyAction::ConfigChanged(_))));
        assert_eq!(st.config.left_widget, StandbyLeftWidget::ClockDigital);
    }
}
