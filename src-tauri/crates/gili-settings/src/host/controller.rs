use crate::host::actions::{apply_content_action, apply_slider_value};
use crate::host::NativeSettingsAction;
use crate::model::{HitAction, SettingsHitMap, SettingsWindowState};
use crate::sidebar::sidebar_width;
use gili_native_gfx::geometry::RectF;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum WindowCmd {
    DragMove,
    Minimize,
    ToggleMaximize,
    Close,
    CaptureMouse,
    ReleaseCapture,
}

#[derive(Debug, Default)]
pub struct ControllerOutcome {
    pub action: Option<NativeSettingsAction>,
    pub window_cmd: Option<WindowCmd>,
    pub needs_redraw: bool,
}

#[derive(Debug, Default)]
pub struct SettingsController {
    pub search_focused: bool,
    pub greeting_focused: bool,
    pub active_slider: Option<(&'static str, RectF)>,
}

impl SettingsController {
    pub fn handle_mouse_move(
        &mut self,
        x: f32,
        y: f32,
        hits: &SettingsHitMap,
        state: &mut SettingsWindowState,
    ) -> (bool, bool) {
        if let Some((slider_id, track)) = self.active_slider {
            let ratio = ((x - track.x) / track.w.max(1.0)).clamp(0.0, 1.0);
            let changed = apply_slider_value(slider_id, ratio, state);
            return (changed, true);
        }
        let hit = hits.hit_test(x, y);
        let next_hover = hit.and_then(|h| {
            if matches!(h.action, HitAction::Blocker) {
                None
            } else {
                Some(h.action)
            }
        });
        let cursor_hand = hit.is_some_and(|h| h.cursor_hand);
        let changed = next_hover != state.hovered_control;
        if changed {
            state.hovered_control = next_hover;
        }
        (changed, cursor_hand)
    }

    pub fn handle_mouse_leave(&self, state: &mut SettingsWindowState) -> bool {
        if state.hovered_control.is_some() {
            state.hovered_control = None;
            return true;
        }
        false
    }

    pub fn handle_left_down(
        &mut self,
        x: f32,
        y: f32,
        hits: &SettingsHitMap,
        state: &mut SettingsWindowState,
    ) -> ControllerOutcome {
        let Some(hit) = hits.hit_test(x, y) else {
            let mut redraw = false;
            self.search_focused = false;
            if self.greeting_focused || state.greeting_input_focused {
                self.greeting_focused = false;
                state.greeting_input_focused = false;
                redraw = true;
            }
            return ControllerOutcome {
                needs_redraw: redraw,
                ..Default::default()
            };
        };

        self.search_focused = matches!(hit.action, HitAction::FocusSearch | HitAction::ClearSearch);
        let next_greeting_focus = matches!(hit.action, HitAction::FocusGreetingInput);
        let focus_changed = state.greeting_input_focused != next_greeting_focus;
        self.greeting_focused = next_greeting_focus;
        state.greeting_input_focused = next_greeting_focus;

        match hit.action {
            HitAction::Blocker => ControllerOutcome::default(),
            HitAction::DragTitlebar => ControllerOutcome {
                action: None,
                window_cmd: Some(WindowCmd::DragMove),
                needs_redraw: false,
            },
            HitAction::MinimizeWindow => ControllerOutcome {
                action: None,
                window_cmd: Some(WindowCmd::Minimize),
                needs_redraw: false,
            },
            HitAction::MaximizeWindow => ControllerOutcome {
                action: None,
                window_cmd: Some(WindowCmd::ToggleMaximize),
                needs_redraw: true,
            },
            HitAction::CloseWindow => ControllerOutcome {
                action: None,
                window_cmd: Some(WindowCmd::Close),
                needs_redraw: false,
            },
            HitAction::ToggleSidebar => {
                state.is_sidebar_collapsed = !state.is_sidebar_collapsed;
                ControllerOutcome {
                    action: Some(NativeSettingsAction::StateChanged(state.clone())),
                    window_cmd: None,
                    needs_redraw: true,
                }
            }
            HitAction::SelectSection(sec) => {
                state.active_section = sec;
                state.scroll_y = 0.0;
                state.search_query.clear();
                ControllerOutcome {
                    action: Some(NativeSettingsAction::SectionSelected(sec)),
                    window_cmd: None,
                    needs_redraw: true,
                }
            }
            HitAction::FocusSearch => {
                if state.is_sidebar_collapsed {
                    state.is_sidebar_collapsed = false;
                }
                ControllerOutcome {
                    action: None,
                    window_cmd: None,
                    needs_redraw: true,
                }
            }
            HitAction::ClearSearch => {
                if !state.search_query.is_empty() {
                    state.search_query.clear();
                    state.scroll_y = 0.0;
                }
                ControllerOutcome {
                    action: None,
                    window_cmd: None,
                    needs_redraw: true,
                }
            }
            HitAction::FocusGreetingInput => ControllerOutcome {
                action: None,
                window_cmd: None,
                needs_redraw: true,
            },
            HitAction::Slider(id) => {
                let track = hit.rect;
                self.active_slider = Some((id, track));
                let ratio = ((x - track.x) / track.w.max(1.0)).clamp(0.0, 1.0);
                let _ = apply_slider_value(id, ratio, state);
                ControllerOutcome {
                    action: None,
                    window_cmd: Some(WindowCmd::CaptureMouse),
                    needs_redraw: true,
                }
            }
            HitAction::ContentAction(id) => {
                let mutated = apply_content_action(id, state);
                ControllerOutcome {
                    action: Some(NativeSettingsAction::ContentAction(id.to_string())),
                    window_cmd: None,
                    needs_redraw: mutated || focus_changed,
                }
            }
            HitAction::IndexedAction(prefix, idx) => {
                let full_id = format!("{prefix}:{idx}");
                let mutated = apply_content_action(&full_id, state);
                ControllerOutcome {
                    action: Some(NativeSettingsAction::ContentAction(full_id)),
                    window_cmd: None,
                    needs_redraw: mutated || focus_changed,
                }
            }
        }
    }

    pub fn handle_left_up(&mut self, state: &SettingsWindowState) -> ControllerOutcome {
        if self.active_slider.take().is_some() {
            return ControllerOutcome {
                action: Some(NativeSettingsAction::StateChanged(state.clone())),
                window_cmd: Some(WindowCmd::ReleaseCapture),
                needs_redraw: true,
            };
        }
        ControllerOutcome::default()
    }

    pub fn cancel_slider(&mut self) -> bool {
        self.active_slider.take().is_some()
    }

    pub fn handle_wheel(
        &self,
        x: f32,
        _y: f32,
        wheel_delta: i32,
        hits: &SettingsHitMap,
        state: &mut SettingsWindowState,
    ) -> bool {
        let step = -(wheel_delta as f32 / 120.0) * 48.0;
        let sb_w = sidebar_width(state.is_sidebar_collapsed);
        if x <= sb_w && hits.max_sidebar_scroll_y > 0.0 {
            let next = (state.sidebar_scroll_y + step).clamp(0.0, hits.max_sidebar_scroll_y);
            if (next - state.sidebar_scroll_y).abs() > 0.25 {
                state.sidebar_scroll_y = next;
                return true;
            }
            return false;
        }

        let next = (state.scroll_y + step).clamp(0.0, hits.max_scroll_y);
        if (next - state.scroll_y).abs() > 0.25 {
            state.scroll_y = next;
            return true;
        }
        false
    }

    pub fn handle_char(&mut self, ch: char, state: &mut SettingsWindowState) -> bool {
        if self.greeting_focused {
            if ch == '\x08' {
                return state.general.custom_greeting_name.pop().is_some();
            }
            if ch == '\r' || ch == '\n' || ch == '\x1b' {
                self.greeting_focused = false;
                state.greeting_input_focused = false;
                return true;
            }
            if !ch.is_control() && state.general.custom_greeting_name.chars().count() < 36 {
                state.general.custom_greeting_name.push(ch);
                return true;
            }
            return false;
        }
        if ch == '\x08' {
            if state.search_query.pop().is_some() {
                state.scroll_y = 0.0;
                return true;
            }
            return false;
        }
        if ch == '\x1b' {
            if !state.search_query.is_empty() {
                state.search_query.clear();
                state.scroll_y = 0.0;
                return true;
            }
            return false;
        }
        if !ch.is_control()
            && (self.search_focused || !state.search_query.is_empty())
            && state.search_query.len() < 64
        {
            state.search_query.push(ch);
            state.scroll_y = 0.0;
            return true;
        }
        false
    }
}
