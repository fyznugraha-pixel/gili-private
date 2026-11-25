pub mod dock_window;
pub mod flyout_window;

use crate::flyouts::theme::FlyoutThemeMode;
use crate::flyouts::{FlyoutAction, FlyoutViewState};
use crate::model::TaskbarState;
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};

#[derive(Debug, Clone, Copy)]
pub struct DockPlacement {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
}

#[derive(Debug, Clone, Copy)]
pub struct FlyoutPlacement {
    pub x: i32,
    pub y: i32,
    pub width: i32,
    pub height: i32,
}

#[derive(Debug, Clone)]
pub enum NativeTaskbarAction {
    ToggleFlyout {
        target: String,
        anchor_x: i32,
        anchor_y: i32,
        anchor_w: i32,
        anchor_h: i32,
    },
    ActivateApp {
        app_id: String,
        hwnd: Option<isize>,
    },
    ModuleClick {
        module_id: String,
        anchor_x: i32,
        anchor_y: i32,
        anchor_w: i32,
        anchor_h: i32,
    },
    ModuleSubAction {
        module_id: String,
        action: String,
    },
    ContextMenu {
        app_id: Option<String>,
        hwnd: Option<isize>,
        screen_x: i32,
        screen_y: i32,
    },
    FlyoutTriggered(FlyoutAction),
    FlyoutClosed,
}

pub(crate) enum DockCommand {
    Show(Option<DockPlacement>),
    Hide,
    Resize(DockPlacement),
    Destroy,
}

pub(crate) enum FlyoutCommand {
    Open {
        placement: FlyoutPlacement,
        view: FlyoutViewState,
        theme: FlyoutThemeMode,
        is_light: bool,
    },
    Close,
    Destroy,
}

pub(crate) struct SharedDockInner {
    pub state: TaskbarState,
    pub commands: Vec<DockCommand>,
    pub dirty: bool,
    pub stopping: bool,
    pub on_action: Option<Arc<dyn Fn(NativeTaskbarAction) + Send + Sync>>,
}

pub(crate) struct SharedFlyoutInner {
    pub view: Option<FlyoutViewState>,
    pub theme: FlyoutThemeMode,
    pub is_light: bool,
    pub commands: Vec<FlyoutCommand>,
    pub dirty: bool,
    pub stopping: bool,
    pub on_action: Option<Arc<dyn Fn(NativeTaskbarAction) + Send + Sync>>,
}

/// Thread-safe native Win32 + DirectComposition host for Gili's Taskbar Dock and Flyouts.
pub struct NativeTaskbarHost {
    dock_shared: Arc<Mutex<SharedDockInner>>,
    dock_running: Arc<AtomicBool>,
    dock_visible: Arc<AtomicBool>,
    dock_tid: Arc<AtomicU32>,
    dock_hwnd: Arc<AtomicIsize>,
    dock_session: Arc<AtomicU64>,
    flyout_shared: Arc<Mutex<SharedFlyoutInner>>,
    flyout_running: Arc<AtomicBool>,
    flyout_visible: Arc<AtomicBool>,
    flyout_tid: Arc<AtomicU32>,
    flyout_hwnd: Arc<AtomicIsize>,
    flyout_session: Arc<AtomicU64>,
}

impl NativeTaskbarHost {
    pub fn new(initial: TaskbarState) -> Self {
        Self {
            dock_shared: Arc::new(Mutex::new(SharedDockInner {
                state: initial,
                commands: Vec::new(),
                dirty: true,
                stopping: false,
                on_action: None,
            })),
            dock_running: Arc::new(AtomicBool::new(false)),
            dock_visible: Arc::new(AtomicBool::new(false)),
            dock_tid: Arc::new(AtomicU32::new(0)),
            dock_hwnd: Arc::new(AtomicIsize::new(0)),
            dock_session: Arc::new(AtomicU64::new(0)),
            flyout_shared: Arc::new(Mutex::new(SharedFlyoutInner {
                view: None,
                theme: FlyoutThemeMode::Solid,
                is_light: false,
                commands: Vec::new(),
                dirty: false,
                stopping: false,
                on_action: None,
            })),
            flyout_running: Arc::new(AtomicBool::new(false)),
            flyout_visible: Arc::new(AtomicBool::new(false)),
            flyout_tid: Arc::new(AtomicU32::new(0)),
            flyout_hwnd: Arc::new(AtomicIsize::new(0)),
            flyout_session: Arc::new(AtomicU64::new(0)),
        }
    }

    pub fn set_action_handler<F>(&self, on_action: F)
    where
        F: Fn(NativeTaskbarAction) + Send + Sync + 'static,
    {
        let cb: Arc<dyn Fn(NativeTaskbarAction) + Send + Sync> = Arc::new(on_action);
        if let Ok(mut fg) = self.flyout_shared.lock() {
            fg.on_action = Some(Arc::clone(&cb));
        }
        if let Ok(mut dg) = self.dock_shared.lock() {
            dg.on_action = Some(cb);
        }
    }

    pub fn is_dock_visible(&self) -> bool {
        self.dock_visible.load(Ordering::Acquire)
    }

    pub fn is_flyout_open(&self) -> bool {
        self.flyout_visible.load(Ordering::Acquire)
    }

    pub fn dock_hwnd_raw(&self) -> isize {
        self.dock_hwnd.load(Ordering::Acquire)
    }

    pub fn flyout_hwnd_raw(&self) -> isize {
        self.flyout_hwnd.load(Ordering::Acquire)
    }

    pub fn show_dock<F>(&self, placement: DockPlacement, state: Option<TaskbarState>, on_action: F)
    where
        F: Fn(NativeTaskbarAction) + Send + Sync + 'static,
    {
        let cb: Arc<dyn Fn(NativeTaskbarAction) + Send + Sync> = Arc::new(on_action);
        if let Ok(mut fg) = self.flyout_shared.lock() {
            fg.on_action = Some(Arc::clone(&cb));
        }
        let my_session = {
            let Ok(mut guard) = self.dock_shared.lock() else {
                return;
            };
            if let Some(st) = state {
                guard.state = st;
            }
            guard.on_action = Some(cb);
            guard.dirty = true;
            if self.dock_running.load(Ordering::Acquire) && !guard.stopping {
                guard.commands.retain(|c| !matches!(c, DockCommand::Hide));
                guard.commands.push(DockCommand::Show(Some(placement)));
                self.dock_visible.store(true, Ordering::SeqCst);
                drop(guard);
                dock_window::post_wake(self.dock_tid.load(Ordering::Acquire));
                return;
            }
            let next_session = self.dock_session.fetch_add(1, Ordering::SeqCst) + 1;
            guard.commands.clear();
            guard.stopping = false;
            self.dock_running.store(true, Ordering::SeqCst);
            self.dock_visible.store(true, Ordering::SeqCst);
            next_session
        };

        let shared = Arc::clone(&self.dock_shared);
        let running = Arc::clone(&self.dock_running);
        let visible = Arc::clone(&self.dock_visible);
        let tid = Arc::clone(&self.dock_tid);
        let hwnd = Arc::clone(&self.dock_hwnd);
        let session = Arc::clone(&self.dock_session);

        if let Err(err) = std::thread::Builder::new()
            .name("gili-native-taskbar-dock".to_string())
            .spawn(move || {
                dock_window::run_dock_loop(
                    placement,
                    shared,
                    running,
                    visible,
                    tid,
                    hwnd,
                    my_session,
                    session,
                );
            })
        {
            eprintln!("[gili-taskbar] Dock thread spawn failed: {err}");
            if self.dock_session.load(Ordering::Acquire) == my_session {
                self.dock_running.store(false, Ordering::SeqCst);
                self.dock_visible.store(false, Ordering::SeqCst);
                self.dock_tid.store(0, Ordering::Release);
                self.dock_hwnd.store(0, Ordering::Release);
            }
        }
    }

    pub fn hide_dock(&self) {
        if !self.dock_running.load(Ordering::Acquire) {
            return;
        }
        self.dock_visible.store(false, Ordering::SeqCst);
        if let Ok(mut g) = self.dock_shared.lock() {
            g.commands.push(DockCommand::Hide);
        }
        dock_window::post_wake(self.dock_tid.load(Ordering::Acquire));
    }

    pub fn resize_dock(&self, placement: DockPlacement) {
        if !self.dock_running.load(Ordering::Acquire) {
            return;
        }
        if let Ok(mut g) = self.dock_shared.lock() {
            g.commands.push(DockCommand::Resize(placement));
            g.dirty = true;
        }
        dock_window::post_wake(self.dock_tid.load(Ordering::Acquire));
    }

    pub fn update_dock_state<F>(&self, mutate: F)
    where
        F: FnOnce(&mut TaskbarState),
    {
        if let Ok(mut g) = self.dock_shared.lock() {
            mutate(&mut g.state);
            g.dirty = true;
        }
        dock_window::post_wake(self.dock_tid.load(Ordering::Acquire));
    }

    pub fn open_flyout(
        &self,
        placement: FlyoutPlacement,
        view: FlyoutViewState,
        theme: FlyoutThemeMode,
        is_light: bool,
    ) {
        let my_session = {
            let Ok(mut guard) = self.flyout_shared.lock() else {
                return;
            };
            guard.view = Some(view.clone());
            guard.theme = theme;
            guard.is_light = is_light;
            guard.dirty = true;
            if self.flyout_running.load(Ordering::Acquire) && !guard.stopping {
                guard.commands.retain(|c| !matches!(c, FlyoutCommand::Close));
                guard.commands.push(FlyoutCommand::Open {
                    placement,
                    view,
                    theme,
                    is_light,
                });
                self.flyout_visible.store(true, Ordering::SeqCst);
                drop(guard);
                flyout_window::post_wake(self.flyout_tid.load(Ordering::Acquire));
                return;
            }
            let next_session = self.flyout_session.fetch_add(1, Ordering::SeqCst) + 1;
            guard.commands.clear();
            guard.stopping = false;
            self.flyout_running.store(true, Ordering::SeqCst);
            self.flyout_visible.store(true, Ordering::SeqCst);
            next_session
        };

        let shared = Arc::clone(&self.flyout_shared);
        let running = Arc::clone(&self.flyout_running);
        let visible = Arc::clone(&self.flyout_visible);
        let tid = Arc::clone(&self.flyout_tid);
        let hwnd = Arc::clone(&self.flyout_hwnd);
        let session = Arc::clone(&self.flyout_session);

        if let Err(err) = std::thread::Builder::new()
            .name("gili-native-taskbar-flyout".to_string())
            .spawn(move || {
                flyout_window::run_flyout_loop(
                    placement,
                    shared,
                    running,
                    visible,
                    tid,
                    hwnd,
                    my_session,
                    session,
                );
            })
        {
            eprintln!("[gili-taskbar] Flyout thread spawn failed: {err}");
            if self.flyout_session.load(Ordering::Acquire) == my_session {
                self.flyout_running.store(false, Ordering::SeqCst);
                self.flyout_visible.store(false, Ordering::SeqCst);
                self.flyout_tid.store(0, Ordering::Release);
                self.flyout_hwnd.store(0, Ordering::Release);
            }
        }
    }

    pub fn close_flyout(&self) {
        if !self.flyout_running.load(Ordering::Acquire) {
            return;
        }
        self.flyout_visible.store(false, Ordering::SeqCst);
        if let Ok(mut g) = self.flyout_shared.lock() {
            g.commands.push(FlyoutCommand::Close);
        }
        flyout_window::post_wake(self.flyout_tid.load(Ordering::Acquire));
    }

    pub fn update_flyout_view<F>(&self, mutate: F)
    where
        F: FnOnce(&mut FlyoutViewState),
    {
        if !self.flyout_running.load(Ordering::Acquire) {
            return;
        }
        if let Ok(mut g) = self.flyout_shared.lock() {
            if let Some(ref mut view) = g.view {
                mutate(view);
                g.dirty = true;
            }
        }
        flyout_window::post_wake(self.flyout_tid.load(Ordering::Acquire));
    }

    pub fn destroy_all(&self) {
        if self.flyout_running.load(Ordering::Acquire) {
            self.flyout_visible.store(false, Ordering::SeqCst);
            if let Ok(mut g) = self.flyout_shared.lock() {
                g.stopping = true;
                g.commands.push(FlyoutCommand::Destroy);
            }
            flyout_window::post_wake(self.flyout_tid.load(Ordering::Acquire));
        }
        if self.dock_running.load(Ordering::Acquire) {
            self.dock_visible.store(false, Ordering::SeqCst);
            if let Ok(mut g) = self.dock_shared.lock() {
                g.stopping = true;
                g.commands.push(DockCommand::Destroy);
            }
            dock_window::post_wake(self.dock_tid.load(Ordering::Acquire));
        }
    }
}
