use crate::host::NativeMiniPlayerAction;
use crate::model::{MiniPlayerMode, MiniPlayerState};
use crate::renderer::{MiniPlayerHitAction, MiniPlayerHitMap};
use gili_native_gfx::{RectF, SpringParams, SpringValue};
use std::time::{Duration, Instant};

// Equivalent to Framer Motion { stiffness: 320, damping: 30, mass: 0.78 }
const SHELL_SPRING: SpringParams = SpringParams {
    response: 0.31,
    damping_ratio: 0.95,
};
const MANUAL_SCROLL_HOLD: Duration = Duration::from_millis(3000);
const REFRESH_SPIN_DURATION: Duration = Duration::from_millis(800);

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum MiniPlayerAnimPhase {
    Entering,
    Visible,
    Closing,
    ToNotch,
    Hidden,
}

#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct CursorHoverState {
    pub in_window: bool,
    pub in_toolbar: bool,
    pub in_progress: bool,
    pub is_anchored_right: bool,
}

pub struct MiniPlayerController {
    pub phase: MiniPlayerAnimPhase,
    phase_started: Instant,
    last_tick: Instant,
    width_spring: SpringValue,
    height_spring: SpringValue,
    cur_radius: f32,
    cur_fade: f32,
    target_faded: bool,
    cur_scale: f32,
    cur_opacity: f32,
    cur_offset_y: f32,
    pub in_notch_zone: bool,
    pub is_dragging: bool,
    pub scrub_track: Option<RectF>,
    manual_scroll_until: Option<Instant>,
    refresh_until: Option<Instant>,
    pub hover: CursorHoverState,
    pub last_visual_changed: bool,
}

impl MiniPlayerController {
    pub fn new(initial: &MiniPlayerState) -> Self {
        let (tw, th, tr) = initial.target_shell_size();
        let now = Instant::now();
        Self {
            phase: MiniPlayerAnimPhase::Entering,
            phase_started: now,
            last_tick: now,
            width_spring: SpringValue::settled(tw),
            height_spring: SpringValue::settled(th),
            cur_radius: tr,
            cur_fade: 1.0,
            target_faded: false,
            cur_scale: if initial.reduced_motion { 1.0 } else { 0.88 },
            cur_opacity: 0.0,
            cur_offset_y: if initial.reduced_motion { 0.0 } else { 20.0 },
            in_notch_zone: false,
            is_dragging: false,
            scrub_track: None,
            manual_scroll_until: None,
            refresh_until: None,
            hover: CursorHoverState {
                is_anchored_right: initial.is_anchored_right,
                ..Default::default()
            },
            last_visual_changed: true,
        }
    }

    pub fn begin_enter(&mut self, state: &MiniPlayerState) {
        let (tw, th, tr) = state.target_shell_size();
        self.width_spring.set_target(tw, true);
        self.height_spring.set_target(th, true);
        self.cur_radius = tr;
        self.phase = MiniPlayerAnimPhase::Entering;
        self.phase_started = Instant::now();
        self.cur_opacity = 0.0;
        self.cur_scale = if state.reduced_motion { 1.0 } else { 0.88 };
        self.cur_offset_y = if state.reduced_motion { 0.0 } else { 20.0 };
        self.in_notch_zone = false;
        self.is_dragging = false;
        self.scrub_track = None;
    }

    pub fn begin_exit(&mut self, to_notch: bool) {
        self.phase = if to_notch {
            MiniPlayerAnimPhase::ToNotch
        } else {
            MiniPlayerAnimPhase::Closing
        };
        self.phase_started = Instant::now();
    }

    pub fn apply_cursor_hover(&mut self, hover: CursorHoverState, state: &mut MiniPlayerState) -> bool {
        let prev_hover = self.hover;
        let prev_tb = state.show_toolbar;
        let prev_faded = self.target_faded;
        let prev_prog = state.progress_hover;
        let prev_anchor = state.is_anchored_right;

        self.hover = hover;
        state.is_anchored_right = hover.is_anchored_right;
        state.progress_hover = hover.in_progress;

        let show_tb = hover.in_window || self.is_dragging || self.scrub_track.is_some();
        state.show_toolbar = show_tb;

        // Bar mode fades body outside toolbar/progress for click-through; Card mode stays opaque for lyric reading/scroll.
        let faded = state.mode == MiniPlayerMode::Bar
            && hover.in_window
            && !hover.in_toolbar
            && !hover.in_progress
            && !self.is_dragging;
        self.target_faded = faded;

        hover != prev_hover
            || state.show_toolbar != prev_tb
            || self.target_faded != prev_faded
            || state.progress_hover != prev_prog
            || state.is_anchored_right != prev_anchor
    }

    pub fn cancel_pointer_interaction(&mut self, state: &mut MiniPlayerState) -> bool {
        let had = self.is_dragging || self.scrub_track.is_some() || state.scrub_position_sec.is_some();
        self.is_dragging = false;
        self.in_notch_zone = false;
        self.scrub_track = None;
        state.scrub_position_sec = None;
        had
    }

    /// Advances springs, transitions, equalizer clock, and live playback progress.
    /// Returns `(hide_complete, wake_ms)`.
    pub fn tick(&mut self, state: &mut MiniPlayerState) -> (bool, u32) {
        let now = Instant::now();
        let dt = now.duration_since(self.last_tick).as_secs_f32().clamp(0.001, 0.05);
        self.last_tick = now;

        if self.phase == MiniPlayerAnimPhase::Hidden {
            return (false, 250);
        }

        // Clear expired manual scroll & refresh spinner
        let mut timer_changed = false;
        if let Some(until) = self.manual_scroll_until {
            if now >= until {
                self.manual_scroll_until = None;
                state.manual_scroll_y = None;
                timer_changed = true;
            }
        }
        if let Some(until) = self.refresh_until {
            if now >= until {
                self.refresh_until = None;
                state.is_refreshing = false;
                timer_changed = true;
            }
        }

        // Advance audio playback & equalizer clock when playing
        if state.media.is_playing && state.scrub_position_sec.is_none() {
            if state.media.duration_sec > 0.0 {
                state.media.position_sec =
                    (state.media.position_sec + dt as f64).min(state.media.duration_sec);
            }
            state.eq_phase_sec = (state.eq_phase_sec + dt) % 60.0;
        } else if state.is_refreshing {
            state.eq_phase_sec = (state.eq_phase_sec + dt) % 60.0;
        }

        // Spring morph for shell width/height + radius ease
        let (tw, th, tr) = state.target_shell_size();
        self.width_spring.set_target(tw, state.reduced_motion);
        self.height_spring.set_target(th, state.reduced_motion);
        self.width_spring.step(dt, SHELL_SPRING, state.reduced_motion);
        self.height_spring.step(dt, SHELL_SPRING, state.reduced_motion);
        if state.reduced_motion {
            self.cur_radius = tr;
        } else {
            let rad_alpha = (1.0 - (-dt * 14.0).exp()).clamp(0.0, 1.0);
            self.cur_radius += (tr - self.cur_radius) * rad_alpha;
        }
        state.shell_w_override = Some(self.width_spring.value);
        state.shell_h_override = Some(self.height_spring.value);
        state.shell_radius_override = Some(self.cur_radius);

        // Smooth hover fade + notch zone shrink
        let target_fade = if self.target_faded { state.fade_opacity } else { 1.0 };
        let fade_alpha = if state.reduced_motion { 1.0 } else { (1.0 - (-dt * 16.0).exp()).clamp(0.0, 1.0) };
        self.cur_fade += (target_fade - self.cur_fade) * fade_alpha;

        let elapsed = now.duration_since(self.phase_started).as_secs_f32();
        let mut hide_done = false;
        let mut animating = !self.width_spring.is_settled()
            || !self.height_spring.is_settled()
            || (self.cur_radius - tr).abs() > 0.1
            || (self.cur_fade - target_fade).abs() > 0.008;

        match self.phase {
            MiniPlayerAnimPhase::Entering => {
                let dur = if state.reduced_motion { 0.15 } else { 0.22 };
                let t = (elapsed / dur).clamp(0.0, 1.0);
                let ease = 1.0 - (1.0 - t).powi(3);
                self.cur_opacity = ease;
                self.cur_scale = if state.reduced_motion { 1.0 } else { 0.88 + 0.12 * ease };
                self.cur_offset_y = if state.reduced_motion { 0.0 } else { 20.0 * (1.0 - ease) };
                animating = true;
                if t >= 1.0 {
                    self.phase = MiniPlayerAnimPhase::Visible;
                }
            }
            MiniPlayerAnimPhase::Visible => {
                let target_scale = if self.in_notch_zone { 0.60 } else { 1.0 };
                let target_op = if self.in_notch_zone { 0.80 } else { 1.0 };
                let k = if state.reduced_motion { 1.0 } else { (1.0 - (-dt * 18.0).exp()).clamp(0.0, 1.0) };
                self.cur_scale += (target_scale - self.cur_scale) * k;
                self.cur_opacity += (target_op - self.cur_opacity) * k;
                self.cur_offset_y += (0.0 - self.cur_offset_y) * k;
                if (self.cur_scale - target_scale).abs() > 0.003
                    || (self.cur_opacity - target_op).abs() > 0.005
                {
                    animating = true;
                }
            }
            MiniPlayerAnimPhase::Closing => {
                let dur = if state.reduced_motion { 0.12 } else { 0.20 };
                let t = (elapsed / dur).clamp(0.0, 1.0);
                let ease = t * t;
                self.cur_opacity = 1.0 - ease;
                self.cur_scale = if state.reduced_motion { 1.0 } else { 1.0 - 0.12 * ease };
                self.cur_offset_y = if state.reduced_motion { 0.0 } else { 16.0 * ease };
                animating = true;
                if t >= 1.0 {
                    self.phase = MiniPlayerAnimPhase::Hidden;
                    hide_done = true;
                }
            }
            MiniPlayerAnimPhase::ToNotch => {
                let dur = if state.reduced_motion { 0.12 } else { 0.22 };
                let t = (elapsed / dur).clamp(0.0, 1.0);
                let ease = t * t;
                self.cur_opacity = 1.0 - ease;
                self.cur_scale = if state.reduced_motion { 1.0 } else { 1.0 - 0.55 * ease };
                self.cur_offset_y = if state.reduced_motion { 0.0 } else { -44.0 * ease };
                animating = true;
                if t >= 1.0 {
                    self.phase = MiniPlayerAnimPhase::Hidden;
                    hide_done = true;
                }
            }
            MiniPlayerAnimPhase::Hidden => {}
        }

        // Write animated fade directly into root_opacity (avoiding double fade inside paint_miniplayer)
        let prev_op = state.root_opacity;
        let prev_sc = state.root_scale;
        let prev_oy = state.root_offset_y;
        state.root_opacity = (self.cur_opacity * self.cur_fade).clamp(0.0, 1.0);
        state.is_faded = false;
        state.root_scale = self.cur_scale;
        state.root_offset_y = self.cur_offset_y;

        self.last_visual_changed = animating
            || timer_changed
            || state.media.is_playing
            || state.is_refreshing
            || (state.root_opacity - prev_op).abs() > 0.002
            || (state.root_scale - prev_sc).abs() > 0.002
            || (state.root_offset_y - prev_oy).abs() > 0.05;

        let wake_ms = if animating || state.media.is_playing || state.is_refreshing || self.is_dragging {
            16
        } else if self.hover.in_window || self.manual_scroll_until.is_some() {
            64
        } else {
            120
        };
        (hide_done, wake_ms)
    }

    pub fn handle_left_down(
        &mut self,
        x: f32,
        y: f32,
        hits: &MiniPlayerHitMap,
        state: &mut MiniPlayerState,
    ) -> (Option<NativeMiniPlayerAction>, bool) {
        let Some(hit) = hits.hit_test(x, y) else {
            return (None, false);
        };
        match hit {
            MiniPlayerHitAction::ToolbarDrag => {
                self.is_dragging = true;
                (None, true)
            }
            MiniPlayerHitAction::SetMode(mode) => {
                if state.mode != mode {
                    state.mode = mode;
                    state.manual_scroll_y = None;
                    (Some(NativeMiniPlayerAction::ModeChanged(mode)), false)
                } else {
                    (None, false)
                }
            }
            MiniPlayerHitAction::CycleProvider => {
                let next = state.provider.next();
                state.provider = next;
                if state.media.has_track() {
                    state.is_refreshing = true;
                    self.refresh_until = Some(Instant::now() + REFRESH_SPIN_DURATION);
                }
                (Some(NativeMiniPlayerAction::ProviderChanged(next)), false)
            }
            MiniPlayerHitAction::RefreshLyrics => {
                if state.media.has_track() {
                    state.is_refreshing = true;
                    self.refresh_until = Some(Instant::now() + REFRESH_SPIN_DURATION);
                    (Some(NativeMiniPlayerAction::RefreshLyricsRequested), false)
                } else {
                    (None, false)
                }
            }
            MiniPlayerHitAction::OffsetDelta(delta) => {
                let next = ((state.lyrics.offset_sec + delta) * 10.0).round() / 10.0;
                state.lyrics.offset_sec = next.clamp(-10.0, 10.0);
                (Some(NativeMiniPlayerAction::OffsetChanged(state.lyrics.offset_sec)), false)
            }
            MiniPlayerHitAction::OffsetReset => {
                state.lyrics.offset_sec = 0.0;
                (Some(NativeMiniPlayerAction::OffsetChanged(0.0)), false)
            }
            MiniPlayerHitAction::ShareLyrics => {
                (Some(NativeMiniPlayerAction::ShareLyricsRequested), false)
            }
            MiniPlayerHitAction::TogglePin => {
                state.is_pinned = !state.is_pinned;
                (Some(NativeMiniPlayerAction::PinChanged(state.is_pinned)), false)
            }
            MiniPlayerHitAction::ReturnToNotch => {
                self.begin_exit(true);
                (Some(NativeMiniPlayerAction::ReturnToNotchRequested), false)
            }
            MiniPlayerHitAction::ProgressSeek(track) => {
                self.scrub_track = Some(track);
                let target = scrub_time(x, track, state.media.duration_sec);
                state.scrub_position_sec = Some(target);
                state.media.position_sec = target;
                (None, false)
            }
            MiniPlayerHitAction::SeekToSec(sec) => {
                self.manual_scroll_until = None;
                state.manual_scroll_y = None;
                state.media.position_sec = sec.clamp(0.0, state.media.duration_sec.max(sec));
                (Some(NativeMiniPlayerAction::SeekRequested(sec)), false)
            }
        }
    }

    pub fn handle_scrub_move(&mut self, x: f32, state: &mut MiniPlayerState) {
        if let Some(track) = self.scrub_track {
            let target = scrub_time(x, track, state.media.duration_sec);
            state.scrub_position_sec = Some(target);
            state.media.position_sec = target;
        }
    }

    pub fn handle_scrub_up(&mut self, x: f32, state: &mut MiniPlayerState) -> Option<NativeMiniPlayerAction> {
        let track = self.scrub_track.take()?;
        let final_sec = scrub_time(x, track, state.media.duration_sec);
        state.scrub_position_sec = None;
        state.media.position_sec = final_sec;
        Some(NativeMiniPlayerAction::SeekRequested(final_sec))
    }

    pub fn handle_double_click(
        &mut self,
        x: f32,
        y: f32,
        hits: &MiniPlayerHitMap,
        state: &mut MiniPlayerState,
    ) -> Option<NativeMiniPlayerAction> {
        if let Some(hit) = hits.hit_test(x, y) {
            if !matches!(hit, MiniPlayerHitAction::ToolbarDrag) {
                return None;
            }
        }
        let next = match state.mode {
            MiniPlayerMode::Bar => MiniPlayerMode::Card,
            MiniPlayerMode::Card => MiniPlayerMode::Bar,
        };
        state.mode = next;
        state.manual_scroll_y = None;
        Some(NativeMiniPlayerAction::ModeChanged(next))
    }

    pub fn handle_wheel(
        &mut self,
        delta: i32,
        base_scroll_y: f32,
        min_scroll_y: f32,
        state: &mut MiniPlayerState,
    ) {
        if state.mode != MiniPlayerMode::Card {
            return;
        }
        let step = (delta as f32 / 120.0) * 36.0;
        let base = state.manual_scroll_y.unwrap_or(base_scroll_y);
        let min_bound = min_scroll_y.min(-240.0);
        let max_bound = if state.lyrics.synced { 260.0 } else { 0.0 };
        state.manual_scroll_y = Some((base + step).clamp(min_bound, max_bound));
        if state.lyrics.synced {
            self.manual_scroll_until = Some(Instant::now() + MANUAL_SCROLL_HOLD);
        } else {
            // Plain lyrics have no synced auto-scroll target, so never snap back to top.
            self.manual_scroll_until = None;
        }
    }
}

fn scrub_time(x: f32, track: RectF, duration: f64) -> f64 {
    if track.w <= 0.0 || duration <= 0.0 {
        return 0.0;
    }
    let ratio = ((x - track.x) / track.w).clamp(0.0, 1.0) as f64;
    ratio * duration
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn double_click_ignores_interactive_buttons_and_capture_cancel_clears_scrub() {
        let mut st = MiniPlayerState::default();
        st.mode = MiniPlayerMode::Bar;
        st.media.duration_sec = 180.0;
        let mut ctrl = MiniPlayerController::new(&st);
        let mut hits = MiniPlayerHitMap::default();
        hits.push(RectF::new(0.0, 0.0, 440.0, 40.0), MiniPlayerHitAction::ToolbarDrag);
        hits.push(RectF::new(100.0, 4.0, 28.0, 28.0), MiniPlayerHitAction::OffsetDelta(0.5));
        hits.push(RectF::new(10.0, 80.0, 420.0, 12.0), MiniPlayerHitAction::ProgressSeek(RectF::new(10.0, 80.0, 420.0, 12.0)));

        // Double click on +0.5 offset button must NOT toggle Bar -> Card
        assert!(ctrl.handle_double_click(110.0, 16.0, &hits, &mut st).is_none());
        assert_eq!(st.mode, MiniPlayerMode::Bar);

        // Double click on drag strip toggles Bar -> Card
        assert!(matches!(
            ctrl.handle_double_click(20.0, 16.0, &hits, &mut st),
            Some(NativeMiniPlayerAction::ModeChanged(MiniPlayerMode::Card))
        ));

        // Start scrub then lose capture -> must clear scrub_track and scrub_position_sec
        ctrl.handle_left_down(220.0, 84.0, &hits, &mut st);
        assert!(ctrl.scrub_track.is_some());
        assert!(st.scrub_position_sec.is_some());
        assert!(ctrl.cancel_pointer_interaction(&mut st));
        assert!(ctrl.scrub_track.is_none());
        assert!(st.scrub_position_sec.is_none());
    }

    #[test]
    fn hover_fade_target_persists_across_ticks_and_card_mode_stays_opaque() {
        let mut st = MiniPlayerState::default();
        st.mode = MiniPlayerMode::Bar;
        st.fade_opacity = 0.25;
        st.media.is_playing = false;
        let mut ctrl = MiniPlayerController::new(&st);

        let body_hover = CursorHoverState {
            in_window: true,
            in_toolbar: false,
            in_progress: false,
            is_anchored_right: false,
        };
        assert!(ctrl.apply_cursor_hover(body_hover, &mut st));
        assert!(ctrl.target_faded);

        // Subsequent ticks must preserve target_faded instead of clobbering it via state.is_faded = false
        let _ = ctrl.tick(&mut st);
        assert!(ctrl.target_faded);
        assert!(!ctrl.apply_cursor_hover(body_hover, &mut st));

        // Card mode stays opaque for lyric reading/scrolling
        st.mode = MiniPlayerMode::Card;
        assert!(ctrl.apply_cursor_hover(body_hover, &mut st));
        assert!(!ctrl.target_faded);
    }
}
