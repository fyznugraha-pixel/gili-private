pub mod controller;
mod win32_window;

use crate::model::{FlyoutAction, FlyoutUiRuntime, FlyoutViewState};
use crate::theme::FlyoutThemeMode;
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};

#[derive(Debug, Clone, Copy)]
pub struct FlyoutPlacement {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
}

#[derive(Debug, Clone)]
pub enum NativeFlyoutEvent {
    Action(FlyoutAction),
    Closed,
}

pub(crate) enum HostCommand {
    Open(FlyoutPlacement, u64),
    Close,
    Destroy,
}

pub(crate) struct SharedHostInner {
    pub view: Option<FlyoutViewState>,
    pub theme: FlyoutThemeMode,
    pub is_light: bool,
    pub ui: FlyoutUiRuntime,
    pub commands: Vec<HostCommand>,
    pub open_seq: u64,
    pub dirty: bool,
    pub stopping: bool,
    pub on_event: Option<Arc<dyn Fn(NativeFlyoutEvent) + Send + Sync>>,
}

/// Thread-safe handle owning the native Win32 + DirectComposition flyout/popover window.
pub struct NativeFlyoutHost {
    shared: Arc<Mutex<SharedHostInner>>,
    running: Arc<AtomicBool>,
    visible: Arc<AtomicBool>,
    thread_id: Arc<AtomicU32>,
    hwnd_raw: Arc<AtomicIsize>,
    session_id: Arc<AtomicU64>,
}

impl Default for NativeFlyoutHost {
    fn default() -> Self {
        Self::new()
    }
}

impl NativeFlyoutHost {
    pub fn new() -> Self {
        Self {
            shared: Arc::new(Mutex::new(SharedHostInner {
                view: None,
                theme: FlyoutThemeMode::Solid,
                is_light: false,
                ui: FlyoutUiRuntime::default(),
                commands: Vec::new(),
                open_seq: 0,
                dirty: true,
                stopping: false,
                on_event: None,
            })),
            running: Arc::new(AtomicBool::new(false)),
            visible: Arc::new(AtomicBool::new(false)),
            thread_id: Arc::new(AtomicU32::new(0)),
            hwnd_raw: Arc::new(AtomicIsize::new(0)),
            session_id: Arc::new(AtomicU64::new(0)),
        }
    }

    pub fn set_event_handler<F>(&self, on_event: F)
    where
        F: Fn(NativeFlyoutEvent) + Send + Sync + 'static,
    {
        if let Ok(mut g) = self.shared.lock() {
            g.on_event = Some(Arc::new(on_event));
        }
    }

    pub fn is_running(&self) -> bool {
        self.running.load(Ordering::Acquire)
    }

    pub fn is_open(&self) -> bool {
        self.visible.load(Ordering::Acquire)
    }

    pub fn hwnd_raw(&self) -> isize {
        self.hwnd_raw.load(Ordering::Acquire)
    }

    pub fn open(
        &self,
        placement: FlyoutPlacement,
        view: FlyoutViewState,
        theme: FlyoutThemeMode,
        is_light: bool,
        auto_focus_input: Option<String>,
    ) {
        let (my_session, init_open_seq) = {
            let Ok(mut guard) = self.shared.lock() else {
                return;
            };
            guard.view = Some(view);
            guard.theme = theme;
            guard.is_light = is_light;
            guard.ui.reset_transient();
            guard.ui.active_input_id = auto_focus_input;
            guard.open_seq = guard.open_seq.wrapping_add(1);
            let seq = guard.open_seq;
            guard.dirty = true;
            if self.running.load(Ordering::Acquire) && !guard.stopping {
                guard
                    .commands
                    .retain(|c| !matches!(c, HostCommand::Close | HostCommand::Open(_, _)));
                guard.commands.push(HostCommand::Open(placement, seq));
                self.visible.store(true, Ordering::SeqCst);
                drop(guard);
                win32_window::post_wake(self.thread_id.load(Ordering::Acquire));
                return;
            }
            let next_session = self.session_id.fetch_add(1, Ordering::SeqCst) + 1;
            guard.commands.clear();
            guard.stopping = false;
            self.running.store(true, Ordering::SeqCst);
            self.visible.store(true, Ordering::SeqCst);
            (next_session, seq)
        };

        let shared = Arc::clone(&self.shared);
        let running = Arc::clone(&self.running);
        let visible = Arc::clone(&self.visible);
        let tid = Arc::clone(&self.thread_id);
        let hwnd = Arc::clone(&self.hwnd_raw);
        let session = Arc::clone(&self.session_id);

        if let Err(err) = std::thread::Builder::new()
            .name("gili-native-flyouts".to_string())
            .spawn(move || {
                win32_window::run_flyout_loop(
                    placement,
                    shared,
                    running,
                    visible,
                    tid,
                    hwnd,
                    my_session,
                    init_open_seq,
                    session,
                );
            })
        {
            eprintln!("[gili-flyouts] Thread spawn failed: {err}");
            if self.session_id.load(Ordering::Acquire) == my_session {
                self.running.store(false, Ordering::SeqCst);
                self.visible.store(false, Ordering::SeqCst);
                self.thread_id.store(0, Ordering::Release);
                self.hwnd_raw.store(0, Ordering::Release);
            }
        }
    }

    pub fn update_view<F>(&self, mutate: F)
    where
        F: FnOnce(&mut FlyoutViewState),
    {
        if !self.running.load(Ordering::Acquire) {
            return;
        }
        if let Ok(mut g) = self.shared.lock() {
            if let Some(ref mut view) = g.view {
                mutate(view);
                g.dirty = true;
            }
        }
        win32_window::post_wake(self.thread_id.load(Ordering::Acquire));
    }

    pub fn set_status_banner(&self, banner: Option<String>) {
        if let Ok(mut g) = self.shared.lock() {
            g.ui.status_banner = banner;
            g.dirty = true;
        }
        win32_window::post_wake(self.thread_id.load(Ordering::Acquire));
    }

    pub fn snapshot_view(&self) -> Option<FlyoutViewState> {
        self.shared.lock().ok().and_then(|g| g.view.clone())
    }

    pub fn close(&self) {
        if !self.running.load(Ordering::Acquire) {
            return;
        }
        self.visible.store(false, Ordering::SeqCst);
        if let Ok(mut g) = self.shared.lock() {
            g.commands.push(HostCommand::Close);
        }
        win32_window::post_wake(self.thread_id.load(Ordering::Acquire));
    }

    pub fn destroy(&self) {
        if !self.running.load(Ordering::Acquire) {
            return;
        }
        self.visible.store(false, Ordering::SeqCst);
        if let Ok(mut g) = self.shared.lock() {
            g.stopping = true;
            g.commands.push(HostCommand::Destroy);
        }
        win32_window::post_wake(self.thread_id.load(Ordering::Acquire));
    }
}
