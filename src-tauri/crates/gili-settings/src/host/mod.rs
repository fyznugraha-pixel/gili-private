pub mod actions;
pub mod controller;
mod win32_window;

pub use controller::SettingsController;

use crate::model::{SettingsSectionId, SettingsWindowState};
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};

#[derive(Debug, Clone)]
pub enum NativeSettingsAction {
    SectionSelected(SettingsSectionId),
    StateChanged(SettingsWindowState),
    ContentAction(String),
    WindowClosed,
}

pub(crate) enum HostCommand {
    Show(Option<SettingsSectionId>),
    Hide,
    Invalidate,
    Destroy,
}

pub(crate) struct SharedHostInner {
    pub state: SettingsWindowState,
    pub commands: Vec<HostCommand>,
    pub stopping: bool,
    pub on_action: Option<Arc<dyn Fn(NativeSettingsAction) + Send + Sync>>,
}

/// Thread-safe handle owning the native Win32 + DirectComposition Gili Settings window.
pub struct NativeSettingsHost {
    shared: Arc<Mutex<SharedHostInner>>,
    running: Arc<AtomicBool>,
    visible: Arc<AtomicBool>,
    thread_id: Arc<AtomicU32>,
    hwnd_raw: Arc<AtomicIsize>,
    session_id: Arc<AtomicU64>,
}

impl NativeSettingsHost {
    pub fn new(initial: SettingsWindowState) -> Self {
        Self {
            shared: Arc::new(Mutex::new(SharedHostInner {
                state: initial,
                commands: Vec::new(),
                stopping: false,
                on_action: None,
            })),
            running: Arc::new(AtomicBool::new(false)),
            visible: Arc::new(AtomicBool::new(false)),
            thread_id: Arc::new(AtomicU32::new(0)),
            hwnd_raw: Arc::new(AtomicIsize::new(0)),
            session_id: Arc::new(AtomicU64::new(0)),
        }
    }

    pub fn snapshot_state(&self) -> SettingsWindowState {
        self.shared
            .lock()
            .map(|g| g.state.clone())
            .unwrap_or_default()
    }

    pub fn is_running(&self) -> bool {
        self.running.load(Ordering::Acquire)
    }

    pub fn is_visible(&self) -> bool {
        self.visible.load(Ordering::Acquire)
    }

    pub fn hwnd_raw(&self) -> isize {
        self.hwnd_raw.load(Ordering::Acquire)
    }

    pub fn show<F>(
        &self,
        section: Option<SettingsSectionId>,
        state: Option<SettingsWindowState>,
        on_action: F,
    ) where
        F: Fn(NativeSettingsAction) + Send + Sync + 'static,
    {
        let my_session = {
            let Ok(mut guard) = self.shared.lock() else {
                return;
            };
            if let Some(mut st) = state {
                if let Some(sec) = section {
                    st.active_section = sec;
                    st.scroll_y = 0.0;
                }
                guard.state = st;
            } else if let Some(sec) = section {
                guard.state.active_section = sec;
                guard.state.scroll_y = 0.0;
                guard.state.search_query.clear();
            }
            guard.on_action = Some(Arc::new(on_action));
            if self.running.load(Ordering::Acquire) && !guard.stopping {
                guard.commands.retain(|c| !matches!(c, HostCommand::Hide));
                guard.commands.push(HostCommand::Show(section));
                self.visible.store(true, Ordering::SeqCst);
                drop(guard);
                self.wake_thread();
                return;
            }
            let next_session = self.session_id.fetch_add(1, Ordering::SeqCst) + 1;
            guard.commands.clear();
            guard.stopping = false;
            self.running.store(true, Ordering::SeqCst);
            self.visible.store(true, Ordering::SeqCst);
            next_session
        };

        let shared = Arc::clone(&self.shared);
        let running = Arc::clone(&self.running);
        let visible = Arc::clone(&self.visible);
        let tid = Arc::clone(&self.thread_id);
        let hwnd_raw = Arc::clone(&self.hwnd_raw);
        let session_id = Arc::clone(&self.session_id);

        if let Err(err) = std::thread::Builder::new()
            .name("gili-native-settings".to_string())
            .spawn(move || {
                win32_window::run_host_loop(
                    shared,
                    running,
                    visible,
                    tid,
                    hwnd_raw,
                    my_session,
                    session_id,
                );
            })
        {
            eprintln!("[gili-settings] Thread spawn failed: {err}");
            if self.session_id.load(Ordering::Acquire) == my_session {
                self.running.store(false, Ordering::SeqCst);
                self.visible.store(false, Ordering::SeqCst);
                self.thread_id.store(0, Ordering::Release);
                self.hwnd_raw.store(0, Ordering::Release);
            }
        }
    }

    pub fn update_state<F>(&self, mutate: F)
    where
        F: FnOnce(&mut SettingsWindowState),
    {
        if let Ok(mut guard) = self.shared.lock() {
            mutate(&mut guard.state);
            guard.commands.push(HostCommand::Invalidate);
        }
        self.wake_thread();
    }

    pub fn hide(&self) {
        if !self.is_running() {
            return;
        }
        self.visible.store(false, Ordering::SeqCst);
        if let Ok(mut guard) = self.shared.lock() {
            guard.commands.push(HostCommand::Hide);
        }
        self.wake_thread();
    }

    pub fn destroy(&self) {
        if !self.is_running() {
            return;
        }
        self.visible.store(false, Ordering::SeqCst);
        if let Ok(mut guard) = self.shared.lock() {
            guard.stopping = true;
            guard.commands.push(HostCommand::Destroy);
        }
        self.wake_thread();
    }

    pub fn wake_thread(&self) {
        let tid = self.thread_id.load(Ordering::Acquire);
        if tid != 0 {
            win32_window::post_wake(tid);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::model::{HitAction, Language, SettingsHitMap, ThemePreference};
    use gili_native_gfx::geometry::RectF;

    #[test]
    fn controller_handles_navigation_search_wheel_and_actions() {
        let mut state = SettingsWindowState::default();
        let mut ctrl = SettingsController::default();
        let mut hits = SettingsHitMap::default();
        hits.max_scroll_y = 400.0;

        let nav_rect = RectF::new(10.0, 120.0, 200.0, 32.0);
        hits.push(nav_rect, HitAction::SelectSection(SettingsSectionId::About), true);
        let theme_rect = RectF::new(300.0, 180.0, 60.0, 28.0);
        hits.push(theme_rect, HitAction::ContentAction("theme:light"), true);
        let lang_rect = RectF::new(300.0, 240.0, 60.0, 28.0);
        hits.push(lang_rect, HitAction::ContentAction("lang:id"), true);

        let out = ctrl.handle_left_down(20.0, 130.0, &hits, &mut state);
        assert_eq!(state.active_section, SettingsSectionId::About);
        assert!(out.needs_redraw);

        ctrl.handle_left_down(320.0, 190.0, &hits, &mut state);
        assert_eq!(state.appearance.theme_mode, ThemePreference::Light);
        assert!(state.is_light_mode);

        ctrl.handle_left_down(320.0, 250.0, &hits, &mut state);
        assert_eq!(state.language, Language::Id);

        assert!(ctrl.handle_wheel(400.0, 200.0, -240, &hits, &mut state));
        assert!(state.scroll_y > 0.0);

        ctrl.search_focused = true;
        assert!(ctrl.handle_char('t', &mut state));
        assert_eq!(state.search_query, "t");
        assert!(ctrl.handle_char('\x08', &mut state));
        assert!(state.search_query.is_empty());
    }

    #[test]
    fn hit_clip_prevents_scrolled_content_from_overriding_topbar() {
        let mut hits = SettingsHitMap::default();
        hits.push(RectF::new(820.0, 6.0, 32.0, 32.0), HitAction::CloseWindow, true);
        hits.push_clip(RectF::new(232.0, 44.0, 628.0, 556.0));
        // Scrolled content button positioned above topbar cutoff (y = 8..40) must be dropped.
        hits.push(RectF::new(810.0, 8.0, 44.0, 32.0), HitAction::ContentAction("wg:enable"), true);
        // Partially scrolled button (y = 30..62) is clipped to y = 44..62.
        hits.push(RectF::new(810.0, 30.0, 44.0, 32.0), HitAction::ContentAction("wg:lock"), true);
        hits.pop_clip();

        assert_eq!(hits.hit_test(830.0, 20.0).map(|h| h.action), Some(HitAction::CloseWindow));
        assert_eq!(hits.hit_test(830.0, 36.0).map(|h| h.action), Some(HitAction::CloseWindow));
        assert_eq!(
            hits.hit_test(830.0, 50.0).map(|h| h.action),
            Some(HitAction::ContentAction("wg:lock"))
        );
    }

    #[test]
    fn sticky_blocker_sliders_pro_guards_and_tabs_work() {
        let mut state = SettingsWindowState::default();
        state.is_taskbar_pro_locked = true;
        state.idle.battery_percent = 42;
        state.idle.clock_text = "14:22".into();

        let mut ctrl = SettingsController::default();
        let mut hits = SettingsHitMap::default();
        hits.push(RectF::new(260.0, 80.0, 120.0, 32.0), HitAction::ContentAction("lang:id"), true);
        hits.push(RectF::new(250.0, 60.0, 400.0, 140.0), HitAction::Blocker, false);
        hits.push(RectF::new(300.0, 240.0, 200.0, 16.0), HitAction::Slider("ap:blur"), true);

        // Click inside sticky preview blocker must NOT click through to lang:id underneath
        let blocked = ctrl.handle_left_down(300.0, 95.0, &hits, &mut state);
        assert!(!blocked.needs_redraw);
        assert_eq!(state.language, Language::En);

        // Slider click + drag updates blur smoothly and releases on left up
        let down = ctrl.handle_left_down(400.0, 248.0, &hits, &mut state);
        assert_eq!(down.window_cmd, Some(crate::host::controller::WindowCmd::CaptureMouse));
        assert_eq!(state.appearance.blur, 50);
        let (moved, hand) = ctrl.handle_mouse_move(460.0, 248.0, &hits, &mut state);
        assert!(moved && hand);
        assert_eq!(state.appearance.blur, 80);
        let up = ctrl.handle_left_up(&state);
        assert_eq!(up.window_cmd, Some(crate::host::controller::WindowCmd::ReleaseCapture));

        // Pro-locked toggles must not mutate when locked
        assert!(!actions::apply_content_action("tb:toggle", &mut state));
        assert!(!state.taskbar.navbar.enabled);
        assert!(!actions::apply_content_action("wg:enable", &mut state));
        assert!(!state.widgets.enabled);
        assert!(!actions::apply_content_action("sb:act:idle", &mut state));
        assert_eq!(state.standby.activation_mode, "off");

        // idle:reset must keep live telemetry intact
        assert!(actions::apply_content_action("idle:reset", &mut state));
        assert_eq!(state.idle.battery_percent, 42);
        assert_eq!(state.idle.clock_text, "14:22");

        // delay:-1 and tabs reorder/toggle
        assert!(actions::apply_content_action("delay:-1", &mut state));
        assert_eq!(state.general.close_delay_sec, -1);
        let first_before = state.tabs.items[0].id;
        let second_before = state.tabs.items[1].id;
        assert!(actions::apply_content_action("tabs:dn:media_expanded", &mut state));
        assert_eq!(state.tabs.items[0].id, second_before);
        assert_eq!(state.tabs.items[1].id, first_before);
        assert!(!actions::apply_content_action("tabs:tog:quick_control", &mut state));
    }
}
