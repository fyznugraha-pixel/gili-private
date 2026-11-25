pub mod controller;
mod win32_window;

use crate::model::{LyricsProvider, MiniPlayerMode, MiniPlayerState};
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};

#[derive(Debug, Clone, Copy)]
pub struct MiniPlayerPlacement {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
    pub always_on_top: bool,
}

#[derive(Debug, Clone)]
pub enum NativeMiniPlayerAction {
    ModeChanged(MiniPlayerMode),
    ProviderChanged(LyricsProvider),
    RefreshLyricsRequested,
    OffsetChanged(f64),
    PinChanged(bool),
    ShareLyricsRequested,
    SeekRequested(f64),
    ReturnToNotchRequested,
    DragProximityChanged { is_near: bool, is_in_zone: bool },
    Closed,
    WindowDestroyed,
}

pub(crate) enum HostCommand {
    Show(Option<MiniPlayerPlacement>),
    HideSmooth { to_notch: bool },
    HideImmediate,
    SetAlwaysOnTop(bool),
    ResetBottomRight,
    ResizeCanvas { width: i32, height: i32 },
    DestroyImmediate,
}

pub(crate) struct SharedHostInner {
    pub state: MiniPlayerState,
    pub commands: Vec<HostCommand>,
    pub dirty: bool,
    pub stopping: bool,
    pub text_scale: f32,
    pub on_action: Option<Arc<dyn Fn(NativeMiniPlayerAction) + Send + Sync>>,
}

/// Thread-safe handle managing the native Win32 + DirectComposition MiniPlayer window.
pub struct NativeMiniPlayerHost {
    shared: Arc<Mutex<SharedHostInner>>,
    running: Arc<AtomicBool>,
    visible: Arc<AtomicBool>,
    thread_id: Arc<AtomicU32>,
    hwnd_raw: Arc<AtomicIsize>,
    session_id: Arc<AtomicU64>,
}

impl NativeMiniPlayerHost {
    pub fn new(initial: MiniPlayerState) -> Self {
        Self {
            shared: Arc::new(Mutex::new(SharedHostInner {
                state: initial,
                commands: Vec::new(),
                dirty: true,
                stopping: false,
                text_scale: 1.0,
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

    pub fn show<F>(
        &self,
        placement: MiniPlayerPlacement,
        text_scale: f32,
        state: Option<MiniPlayerState>,
        on_action: F,
    ) where
        F: Fn(NativeMiniPlayerAction) + Send + Sync + 'static,
    {
        self.show_inner(Some(placement), text_scale, state, on_action);
    }

    pub fn show_preserving_position<F>(
        &self,
        fallback_placement: MiniPlayerPlacement,
        text_scale: f32,
        state: Option<MiniPlayerState>,
        on_action: F,
    ) where
        F: Fn(NativeMiniPlayerAction) + Send + Sync + 'static,
    {
        let existing_running = self.running.load(Ordering::Acquire);
        self.show_inner(
            if existing_running { None } else { Some(fallback_placement) },
            text_scale,
            state,
            on_action,
        );
    }

    fn show_inner<F>(
        &self,
        placement: Option<MiniPlayerPlacement>,
        text_scale: f32,
        state: Option<MiniPlayerState>,
        on_action: F,
    ) where
        F: Fn(NativeMiniPlayerAction) + Send + Sync + 'static,
    {
        let my_session = {
            let Ok(mut guard) = self.shared.lock() else {
                return;
            };
            if let Some(st) = state {
                guard.state = st;
            }
            guard.text_scale = text_scale.clamp(1.0, 1.5);
            guard.on_action = Some(Arc::new(on_action));
            guard.dirty = true;
            if self.running.load(Ordering::Acquire) && !guard.stopping {
                guard.commands.retain(|c| !matches!(c, HostCommand::HideSmooth { .. } | HostCommand::HideImmediate));
                guard.commands.push(HostCommand::Show(placement));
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

        let init_placement = placement.unwrap_or(MiniPlayerPlacement {
            x: 800,
            y: 500,
            width: 440,
            height: 340,
            always_on_top: true,
        });
        let shared = Arc::clone(&self.shared);
        let running = Arc::clone(&self.running);
        let visible = Arc::clone(&self.visible);
        let tid = Arc::clone(&self.thread_id);
        let hwnd_raw = Arc::clone(&self.hwnd_raw);
        let session_id = Arc::clone(&self.session_id);

        if let Err(err) = std::thread::Builder::new()
            .name("gili-native-miniplayer".to_string())
            .spawn(move || {
                win32_window::run_host_loop(
                    init_placement,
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
            eprintln!("[gili-miniplayer] Thread spawn failed: {err}");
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
        F: FnOnce(&mut MiniPlayerState),
    {
        if let Ok(mut guard) = self.shared.lock() {
            mutate(&mut guard.state);
            guard.dirty = true;
        }
        self.wake_thread();
    }

    pub fn hide_smooth(&self, to_notch: bool) {
        if !self.is_running() {
            return;
        }
        self.visible.store(false, Ordering::SeqCst);
        if let Ok(mut guard) = self.shared.lock() {
            guard.commands.push(HostCommand::HideSmooth { to_notch });
            guard.dirty = true;
        }
        self.wake_thread();
    }

    pub fn hide_immediate(&self) {
        if !self.is_running() {
            return;
        }
        self.visible.store(false, Ordering::SeqCst);
        if let Ok(mut guard) = self.shared.lock() {
            guard.commands.push(HostCommand::HideImmediate);
            guard.dirty = true;
        }
        self.wake_thread();
    }

    pub fn set_always_on_top(&self, always_on_top: bool) {
        if let Ok(mut guard) = self.shared.lock() {
            guard.state.is_pinned = always_on_top;
            guard.commands.push(HostCommand::SetAlwaysOnTop(always_on_top));
            guard.dirty = true;
        }
        self.wake_thread();
    }

    pub fn reset_bottom_right(&self) {
        if !self.is_running() {
            return;
        }
        if let Ok(mut guard) = self.shared.lock() {
            guard.commands.push(HostCommand::ResetBottomRight);
            guard.dirty = true;
        }
        self.wake_thread();
    }

    pub fn resize_canvas(&self, width: i32, height: i32, text_scale: f32) {
        if let Ok(mut guard) = self.shared.lock() {
            guard.text_scale = text_scale.clamp(1.0, 1.5);
            guard.commands.push(HostCommand::ResizeCanvas { width, height });
            guard.dirty = true;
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
            guard.commands.push(HostCommand::DestroyImmediate);
            guard.dirty = true;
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
