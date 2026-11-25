pub mod controller;
mod win32_window;

pub use controller::{NotchController, NotchTriggerMode};

use crate::model::{ExpandedTabId, NotchState, NotchVariant};
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};

#[derive(Debug, Clone, Copy)]
pub struct NotchPlacement {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
}

#[derive(Debug, Clone)]
pub enum NativeNotchAction {
    VariantChanged(NotchVariant),
    TabChanged(ExpandedTabId),
    MediaCommand(String),
    LyricsToggled(bool),
    OpenSettingsRequested,
    OpenMiniPlayerRequested,
    NotifOpened,
    FilesDropped(Vec<String>),
    TabAction(String),
    WindowDestroyed,
}

pub(crate) enum HostCommand {
    Show(Option<NotchPlacement>),
    Reposition(NotchPlacement),
    Hide,
    Destroy,
}

pub(crate) struct SharedHostInner {
    pub state: NotchState,
    pub trigger_mode: NotchTriggerMode,
    pub dirty: bool,
    pub stopping: bool,
    pub commands: Vec<HostCommand>,
    pub on_action: Option<Arc<dyn Fn(NativeNotchAction) + Send + Sync>>,
}

/// Thread-safe handle owning the native Win32 + DirectComposition Dynamic Island window.
pub struct NativeNotchHost {
    shared: Arc<Mutex<SharedHostInner>>,
    running: Arc<AtomicBool>,
    visible: Arc<AtomicBool>,
    thread_id: Arc<AtomicU32>,
    hwnd_raw: Arc<AtomicIsize>,
    session_id: Arc<AtomicU64>,
}

impl NativeNotchHost {
    pub fn new(initial: NotchState) -> Self {
        Self {
            shared: Arc::new(Mutex::new(SharedHostInner {
                state: initial,
                trigger_mode: NotchTriggerMode::Hover,
                dirty: true,
                stopping: false,
                commands: Vec::new(),
                on_action: None,
            })),
            running: Arc::new(AtomicBool::new(false)),
            visible: Arc::new(AtomicBool::new(false)),
            thread_id: Arc::new(AtomicU32::new(0)),
            hwnd_raw: Arc::new(AtomicIsize::new(0)),
            session_id: Arc::new(AtomicU64::new(0)),
        }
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

    pub fn show<F>(&self, placement: NotchPlacement, state: Option<NotchState>, on_action: F)
    where
        F: Fn(NativeNotchAction) + Send + Sync + 'static,
    {
        let my_session = {
            let Ok(mut guard) = self.shared.lock() else {
                return;
            };
            if let Some(st) = state {
                guard.state = st;
            }
            guard.dirty = true;
            guard.on_action = Some(Arc::new(on_action));
            if self.running.load(Ordering::Acquire) && !guard.stopping {
                guard.commands.retain(|c| !matches!(c, HostCommand::Hide));
                guard.commands.push(HostCommand::Show(Some(placement)));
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
            .name("gili-native-notch".to_string())
            .spawn(move || {
                win32_window::run_host_loop(
                    placement,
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
            eprintln!("[gili-notch] Thread spawn failed: {err}");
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
        F: FnOnce(&mut NotchState),
    {
        if let Ok(mut guard) = self.shared.lock() {
            mutate(&mut guard.state);
            guard.dirty = true;
        }
        self.wake_thread();
    }

    pub fn set_trigger_mode(&self, mode: NotchTriggerMode) {
        if let Ok(mut guard) = self.shared.lock() {
            guard.trigger_mode = mode;
            guard.dirty = true;
        }
        self.wake_thread();
    }

    pub fn reposition(&self, placement: NotchPlacement) {
        if !self.is_running() {
            return;
        }
        if let Ok(mut guard) = self.shared.lock() {
            guard.commands.retain(|c| !matches!(c, HostCommand::Reposition(_)));
            guard.commands.push(HostCommand::Reposition(placement));
            guard.dirty = true;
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
