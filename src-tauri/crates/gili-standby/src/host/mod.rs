pub mod input;
mod win32_window;

use crate::model::{StandbyDateTime, StandbyState};
use gili_core::config::standby::StandbyConfig;
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};

#[derive(Debug, Clone, Copy)]
pub struct StandbyMonitorPlacement {
    pub left: i32,
    pub top: i32,
    pub width: i32,
    pub height: i32,
    pub top_most: bool,
    pub focus: bool,
}

#[derive(Debug, Clone)]
pub enum NativeStandbyAction {
    CloseRequested,
    OpenSettings,
    ConfigChanged(StandbyConfig),
    MediaAction(&'static str),
    MediaSeek(f64),
    ToggleTodo(String),
    TogglePrayer(String),
    LogWater(u32),
    TogglePomodoro,
    ResetPomodoro,
    WindowDestroyed,
}

pub(crate) enum HostCommand {
    Reopen(StandbyMonitorPlacement),
    Reposition(StandbyMonitorPlacement),
    RequestSmoothClose,
    DestroyImmediate,
}

pub(crate) struct SharedHostInner {
    pub state: StandbyState,
    pub commands: Vec<HostCommand>,
    pub dirty: bool,
    pub stopping: bool,
    pub on_action: Option<Arc<dyn Fn(NativeStandbyAction) + Send + Sync>>,
}

/// Thread-safe handle managing the native Win32 + DirectComposition StandBy host window.
pub struct NativeStandbyHost {
    shared: Arc<Mutex<SharedHostInner>>,
    open: Arc<AtomicBool>,
    closing: Arc<AtomicBool>,
    thread_id: Arc<AtomicU32>,
    hwnd_raw: Arc<AtomicIsize>,
    session_id: Arc<AtomicU64>,
}

impl NativeStandbyHost {
    pub fn new(initial: StandbyState) -> Self {
        Self {
            shared: Arc::new(Mutex::new(SharedHostInner {
                state: initial,
                commands: Vec::new(),
                dirty: true,
                stopping: false,
                on_action: None,
            })),
            open: Arc::new(AtomicBool::new(false)),
            closing: Arc::new(AtomicBool::new(false)),
            thread_id: Arc::new(AtomicU32::new(0)),
            hwnd_raw: Arc::new(AtomicIsize::new(0)),
            session_id: Arc::new(AtomicU64::new(0)),
        }
    }

    pub fn is_open(&self) -> bool {
        self.open.load(Ordering::Acquire)
    }

    pub fn is_foreground(&self) -> bool {
        let raw = self.hwnd_raw.load(Ordering::Acquire);
        if raw == 0 {
            return false;
        }
        win32_window::is_hwnd_foreground(raw)
    }

    pub fn open<F>(&self, placement: StandbyMonitorPlacement, state: StandbyState, on_action: F)
    where
        F: Fn(NativeStandbyAction) + Send + Sync + 'static,
    {
        let my_session = {
            let Ok(mut guard) = self.shared.lock() else {
                return;
            };
            guard.state = state;
            guard.on_action = Some(Arc::new(on_action));
            guard.dirty = true;
            if self.open.load(Ordering::Acquire) && !guard.stopping {
                guard.commands.retain(|c| !matches!(c, HostCommand::RequestSmoothClose));
                guard.commands.push(HostCommand::Reopen(placement));
                self.closing.store(false, Ordering::SeqCst);
                drop(guard);
                self.wake_thread();
                return;
            }
            let next_session = self.session_id.fetch_add(1, Ordering::SeqCst) + 1;
            guard.commands.clear();
            guard.stopping = false;
            self.closing.store(false, Ordering::SeqCst);
            self.open.store(true, Ordering::SeqCst);
            next_session
        };

        let shared = Arc::clone(&self.shared);
        let open = Arc::clone(&self.open);
        let closing = Arc::clone(&self.closing);
        let tid = Arc::clone(&self.thread_id);
        let hwnd_raw = Arc::clone(&self.hwnd_raw);
        let session_id = Arc::clone(&self.session_id);

        if let Err(err) = std::thread::Builder::new()
            .name("gili-native-standby".to_string())
            .spawn(move || {
                win32_window::run_host_loop(
                    placement,
                    shared,
                    open,
                    closing,
                    tid,
                    hwnd_raw,
                    my_session,
                    session_id,
                );
            })
        {
            eprintln!("[gili-standby] Thread spawn failed: {err}");
            if self.session_id.load(Ordering::Acquire) == my_session {
                self.open.store(false, Ordering::SeqCst);
                self.closing.store(false, Ordering::SeqCst);
                self.thread_id.store(0, Ordering::Release);
                self.hwnd_raw.store(0, Ordering::Release);
            }
        }
    }

    pub fn update_state<F>(&self, mutate: F)
    where
        F: FnOnce(&mut StandbyState),
    {
        if let Ok(mut guard) = self.shared.lock() {
            mutate(&mut guard.state);
            guard.dirty = true;
        }
        self.wake_thread();
    }

    pub fn reposition(&self, placement: StandbyMonitorPlacement) {
        if !self.is_open() {
            return;
        }
        if let Ok(mut guard) = self.shared.lock() {
            guard.commands.push(HostCommand::Reposition(placement));
            guard.dirty = true;
        }
        self.wake_thread();
    }

    pub fn request_smooth_close(&self) {
        if !self.is_open() {
            return;
        }
        self.closing.store(true, Ordering::SeqCst);
        if let Ok(mut guard) = self.shared.lock() {
            guard.commands.push(HostCommand::RequestSmoothClose);
            guard.dirty = true;
        }
        self.wake_thread();
    }

    pub fn destroy(&self) {
        if !self.is_open() {
            return;
        }
        self.closing.store(true, Ordering::SeqCst);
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

/// Reads current local wall-clock date/time directly from Win32 GetLocalTime.
pub fn current_local_datetime() -> StandbyDateTime {
    use windows::Win32::System::SystemInformation::GetLocalTime;
    let st = unsafe { GetLocalTime() };
    StandbyDateTime {
        year: st.wYear as i32,
        month: st.wMonth as u8,
        day: st.wDay as u8,
        weekday: st.wDayOfWeek as u8,
        hour: st.wHour as u8,
        minute: st.wMinute as u8,
        second: st.wSecond as u8,
    }
}
