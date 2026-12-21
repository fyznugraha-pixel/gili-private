use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU64, AtomicU8, Ordering};
use std::sync::mpsc::{self, SyncSender};
use std::sync::{Condvar, Mutex, OnceLock};
use std::time::{Duration, Instant};
use windows::Win32::Foundation::{HINSTANCE, HWND, LPARAM, LRESULT, WPARAM};
use windows::Win32::System::Threading::{
    GetCurrentThread, SetThreadPriority, THREAD_PRIORITY_HIGHEST,
};
use windows::Win32::UI::Input::KeyboardAndMouse::{
    GetAsyncKeyState, MapVirtualKeyW, SendInput, INPUT, INPUT_0, INPUT_KEYBOARD, KEYBDINPUT,
    KEYBD_EVENT_FLAGS, KEYEVENTF_EXTENDEDKEY, KEYEVENTF_KEYUP, MAPVK_VK_TO_VSC, VIRTUAL_KEY,
    VK_BACK, VK_CAPITAL, VK_CONTROL, VK_LWIN, VK_MENU, VK_NUMLOCK, VK_RWIN, VK_SCROLL, VK_SHIFT,
};
use windows::Win32::UI::WindowsAndMessaging::{
    CallNextHookEx, DispatchMessageW, GetMessageW, SetWindowsHookExW, TranslateMessage,
    UnhookWindowsHookEx, HHOOK, KBDLLHOOKSTRUCT, MSG, WH_KEYBOARD_LL, WM_KEYDOWN, WM_KEYUP,
    WM_SYSKEYDOWN, WM_SYSKEYUP,
};

use crate::taskbar_logger::log_taskbar_event;
use crate::taskbar_safety::{
    trigger_emergency_kill_switch, USE_GILI_NOTIF_CAL, USE_GILI_QUICK_SETTINGS,
    USE_GILI_SEARCH, USE_GILI_START, USE_GILI_TRAY, USE_GILI_VOLUME_OUTPUT,
};

static HOOK_HANDLE: AtomicIsize = AtomicIsize::new(0);
static WIN_KEY_MASK: AtomicU8 = AtomicU8::new(0);
static WIN_DEFERRED_MASK: AtomicU8 = AtomicU8::new(0);
static WIN_DEFERRED_LAST_MS: AtomicU64 = AtomicU64::new(0);
static WIN_KEY_INTERRUPTED: AtomicBool = AtomicBool::new(false);
static HOTKEY_THREAD_STARTED: AtomicBool = AtomicBool::new(false);
static KILL_SWITCH_IN_FLIGHT: AtomicBool = AtomicBool::new(false);
static HOTKEY_APP_HANDLE: OnceLock<tauri::AppHandle> = OnceLock::new();
static HOTKEY_EPOCH: OnceLock<Instant> = OnceLock::new();
static HOTKEY_DISPATCH_TX: OnceLock<SyncSender<HotkeyDispatchJob>> = OnceLock::new();
static FLYOUT_WIN_GUARD_SIGNAL: OnceLock<(Mutex<bool>, Condvar)> = OnceLock::new();
static FLYOUT_WIN_GUARD_STARTED: AtomicBool = AtomicBool::new(false);
static FLYOUT_WIN_GUARD_SUPPRESS_UNTIL_MS: AtomicU64 = AtomicU64::new(0);

/// Temporarily suppresses the flyout Win-key polling guard while Gili itself injects
/// a Win-key chord via `SendInput` (e.g. Win+B for Windows System Tray overflow or
/// accessibility hotkeys), preventing the guard from mistaking injected `VK_LWIN` for a
/// user solo-Win Start Menu press.
pub fn suppress_flyout_win_guard_for_ms(ms: u64) {
    let until = hotkey_now_ms().saturating_add(ms);
    FLYOUT_WIN_GUARD_SUPPRESS_UNTIL_MS.fetch_max(until, Ordering::SeqCst);
}

#[inline]
fn is_flyout_win_guard_suppressed() -> bool {
    let until = FLYOUT_WIN_GUARD_SUPPRESS_UNTIL_MS.load(Ordering::SeqCst);
    until != 0 && hotkey_now_ms() < until
}

#[derive(Clone, Copy, Debug)]
enum HotkeyDispatchJob {
    WinStart {
        delay_ms: u64,
    },
    OpenFlyout {
        target: &'static str,
        log_window: &'static str,
        delay_ms: u64,
    },
    ToggleGiliTray {
        delay_ms: u64,
    },
    ToggleNativeTrayOverflow {
        delay_ms: u64,
    },
    EmergencyKillSwitch,
    NotifyOsdActivity,
}

fn flyout_win_guard_signal() -> &'static (Mutex<bool>, Condvar) {
    FLYOUT_WIN_GUARD_SIGNAL.get_or_init(|| (Mutex::new(false), Condvar::new()))
}

/// Wakes or parks the lightweight Win-key guard while `taskbar_flyout` is visible.
/// WebView2 child HWNDs can cause Windows 11 to bypass `WH_KEYBOARD_LL` for `VK_LWIN`;
/// polling `GetAsyncKeyState` only while the flyout is open masks native Start within 4ms
/// and toggles Gili Start cleanly on release, with zero idle CPU when closed.
pub fn notify_flyout_visibility(open: bool) {
    // Native C++ flyout windows are pure Win32 HWNDs (no WebView2 WH_KEYBOARD_LL bypass)
    // and handle SC_TASKLIST / WM_KEYUP fallback themselves; running the polling guard in
    // parallel causes double Win-key toggles.
    let effective_open = open
        && !(crate::taskbar_sidecar::is_cpp_sidecar_mode()
            && crate::taskbar_sidecar::is_sidecar_connected());
    let (lock, cvar) = flyout_win_guard_signal();
    let mut active = lock.lock().unwrap_or_else(|e| e.into_inner());
    if *active != effective_open {
        *active = effective_open;
        if effective_open {
            cvar.notify_all();
        }
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
struct FlyoutWinGuardState {
    prev_win_down: bool,
    tracking_solo_win: bool,
    interrupted: bool,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum FlyoutWinGuardAction {
    None,
    MaskWinDown,
    ToggleStartOnRelease,
}

fn step_flyout_win_guard(
    state: &mut FlyoutWinGuardState,
    win_phys_down: bool,
    hook_tracking_win: bool,
    other_key_down: bool,
    use_gili_start: bool,
) -> FlyoutWinGuardAction {
    if !use_gili_start || hook_tracking_win {
        state.prev_win_down = win_phys_down;
        state.tracking_solo_win = false;
        state.interrupted = false;
        return FlyoutWinGuardAction::None;
    }

    let action = if win_phys_down && !state.prev_win_down {
        state.tracking_solo_win = !other_key_down;
        state.interrupted = other_key_down;
        if other_key_down {
            FlyoutWinGuardAction::None
        } else {
            FlyoutWinGuardAction::MaskWinDown
        }
    } else if win_phys_down && state.tracking_solo_win {
        if other_key_down {
            state.interrupted = true;
        }
        FlyoutWinGuardAction::None
    } else if !win_phys_down && state.prev_win_down {
        let should_toggle = state.tracking_solo_win && !state.interrupted && !other_key_down;
        state.tracking_solo_win = false;
        state.interrupted = false;
        if should_toggle {
            FlyoutWinGuardAction::ToggleStartOnRelease
        } else {
            FlyoutWinGuardAction::None
        }
    } else {
        FlyoutWinGuardAction::None
    };

    state.prev_win_down = win_phys_down;
    action
}

#[inline]
unsafe fn is_any_other_combo_key_down() -> bool {
    for vk in 0x08u16..=0xFEu16 {
        if vk == VK_LWIN.0
            || vk == VK_RWIN.0
            || vk == VK_MASK_UNASSIGNED
            || vk == VK_PACKET_CODE as u16
            || vk == VK_CAPITAL.0
            || vk == VK_NUMLOCK.0
            || vk == VK_SCROLL.0
        {
            continue;
        }
        if is_vk_physically_down(vk) {
            return true;
        }
    }
    false
}

fn ensure_flyout_win_guard() {
    if FLYOUT_WIN_GUARD_STARTED.swap(true, Ordering::SeqCst) {
        return;
    }
    let _ = std::thread::Builder::new()
        .name("gili_flyout_win_guard".into())
        .spawn(|| {
            let (lock, cvar) = flyout_win_guard_signal();
            loop {
                {
                    let mut active = lock.lock().unwrap_or_else(|e| e.into_inner());
                    while !*active {
                        active = cvar.wait(active).unwrap_or_else(|e| e.into_inner());
                    }
                }

                let mut guard_state = FlyoutWinGuardState {
                    prev_win_down: unsafe { is_win_physically_down() },
                    tracking_solo_win: false,
                    interrupted: false,
                };

                while crate::taskbar_flyout::is_flyout_open() {
                    let win_phys = unsafe { is_win_physically_down() };
                    if is_flyout_win_guard_suppressed() {
                        guard_state.prev_win_down = win_phys;
                        guard_state.tracking_solo_win = false;
                        guard_state.interrupted = false;
                        std::thread::sleep(Duration::from_millis(4));
                        continue;
                    }
                    let hook_tracking = WIN_KEY_MASK.load(Ordering::SeqCst) != 0
                        || WIN_DEFERRED_MASK.load(Ordering::SeqCst) != 0;
                    let other_down = if win_phys || guard_state.tracking_solo_win {
                        unsafe { is_any_other_combo_key_down() }
                    } else {
                        false
                    };
                    let use_gili_start = USE_GILI_START.load(Ordering::SeqCst);

                    match step_flyout_win_guard(
                        &mut guard_state,
                        win_phys,
                        hook_tracking,
                        other_down,
                        use_gili_start,
                    ) {
                        FlyoutWinGuardAction::MaskWinDown => {
                            send_mask_key_tap();
                        }
                        FlyoutWinGuardAction::ToggleStartOnRelease => {
                            if crate::taskbar_flyout::is_flyout_open() {
                                dispatch_win_start_hotkey(0);
                            }
                        }
                        FlyoutWinGuardAction::None => {}
                    }

                    std::thread::sleep(Duration::from_millis(4));
                }

                let mut active = lock.lock().unwrap_or_else(|e| e.into_inner());
                if !crate::taskbar_flyout::is_flyout_open() {
                    *active = false;
                }
            }
        });
}

fn ensure_hotkey_dispatcher() -> &'static SyncSender<HotkeyDispatchJob> {
    HOTKEY_DISPATCH_TX.get_or_init(|| {
        let (tx, rx) = mpsc::sync_channel::<HotkeyDispatchJob>(64);
        let _ = std::thread::Builder::new()
            .name("gili_taskbar_hotkey_dispatch".into())
            .spawn(move || {
                while let Ok(job) = rx.recv() {
                    match job {
                        HotkeyDispatchJob::WinStart { delay_ms } => {
                            if delay_ms > 0 {
                                std::thread::sleep(std::time::Duration::from_millis(delay_ms));
                            }
                            if !USE_GILI_START.load(Ordering::SeqCst) {
                                continue;
                            }
                            if crate::shell_surface_toggle::dismiss_native_start_if_open() {
                                log_taskbar_event("mulai", "hotkey_dismiss_native_start", "ok", None);
                                continue;
                            }
                            crate::taskbar_flyout::open_taskbar_flyout_by_target("start");
                            log_taskbar_event("mulai", "hotkey_trigger", "ok", None);
                        }
                        HotkeyDispatchJob::OpenFlyout {
                            target,
                            log_window,
                            delay_ms,
                        } => {
                            if delay_ms > 0 {
                                std::thread::sleep(std::time::Duration::from_millis(delay_ms));
                            }
                            crate::taskbar_flyout::open_taskbar_flyout_by_target(target);
                            log_taskbar_event(log_window, "hotkey_trigger", "ok", None);
                        }
                        HotkeyDispatchJob::ToggleGiliTray { delay_ms } => {
                            if delay_ms > 0 {
                                std::thread::sleep(std::time::Duration::from_millis(delay_ms));
                            }
                            crate::taskbar_flyout::toggle_taskbar_flyout_by_target("tray");
                            log_taskbar_event("tray_tersembunyi", "hotkey_trigger", "ok", None);
                        }
                        HotkeyDispatchJob::ToggleNativeTrayOverflow { delay_ms } => {
                            if delay_ms > 0 {
                                std::thread::sleep(std::time::Duration::from_millis(delay_ms));
                            }
                            let dock_pos = crate::native_settings_sync::get_setting("opt_navbar_config")
                                .and_then(|v| v.get("position").and_then(|p| p.as_str()).map(|s| s.to_string()))
                                .unwrap_or_else(|| "bottom".to_string());
                            crate::windows_tray_overflow::toggle_native_system_tray_overflow(
                                None,
                                1.0,
                                Some(dock_pos),
                            );
                            log_taskbar_event("tray_tersembunyi", "hotkey_trigger", "ok", None);
                        }
                        HotkeyDispatchJob::EmergencyKillSwitch => {
                            trigger_emergency_kill_switch(HOTKEY_APP_HANDLE.get());
                            KILL_SWITCH_IN_FLIGHT.store(false, Ordering::SeqCst);
                        }
                        HotkeyDispatchJob::NotifyOsdActivity => {
                            crate::native_osd::notify_osd_activity();
                        }
                    }
                }
            });
        tx
    })
}

#[inline]
fn enqueue_hotkey_job(job: HotkeyDispatchJob) {
    if let Some(tx) = HOTKEY_DISPATCH_TX.get() {
        let _ = tx.try_send(job);
    }
}

const BIT_LWIN: u8 = 1;
const BIT_RWIN: u8 = 2;
const DEFERRED_WIN_STALE_MS: u64 = 4000;

fn hotkey_now_ms() -> u64 {
    HOTKEY_EPOCH.get_or_init(Instant::now).elapsed().as_millis() as u64 + 1
}

const GILI_HOTKEY_EXTRA_INFO: usize = 0x4749_4C49; // "GILI"
const VK_MASK_UNASSIGNED: u16 = 0xE8;
const VK_PACKET_CODE: u32 = 0xE7;
const VK_OEM_NONE_CODE: u32 = 0xFF;

#[inline]
fn is_ignorable_non_combo_vk(vk: u32) -> bool {
    vk == 0 || vk == VK_MASK_UNASSIGNED as u32 || vk == VK_PACKET_CODE || vk == VK_OEM_NONE_CODE
}

const VK_S_CODE: u32 = 0x53;
const VK_A_CODE: u32 = 0x41;
const VK_B_CODE: u32 = 0x42;
const VK_N_CODE: u32 = 0x4E;
const VK_V_CODE: u32 = 0x56;
const VK_VOLUME_MUTE_CODE: u32 = 0xAD;
const VK_VOLUME_DOWN_CODE: u32 = 0xAE;
const VK_VOLUME_UP_CODE: u32 = 0xAF;

#[inline]
fn make_key_input(vk: u16, flags: KEYBD_EVENT_FLAGS) -> INPUT {
    let scan = unsafe { MapVirtualKeyW(vk as u32, MAPVK_VK_TO_VSC) as u16 };
    INPUT {
        r#type: INPUT_KEYBOARD,
        Anonymous: INPUT_0 {
            ki: KEYBDINPUT {
                wVk: VIRTUAL_KEY(vk),
                wScan: scan,
                dwFlags: flags,
                time: 0,
                dwExtraInfo: GILI_HOTKEY_EXTRA_INFO,
            },
        },
    }
}

/// Replays deferred Win key-down(s) into Windows right before a non-Gili combo key (e.g. Win+D/E/Tab/L)
/// passes through so all native Windows shortcuts work seamlessly.
fn send_win_key_down_replay(deferred_mask: u8) {
    let mut inputs = [INPUT::default(); 2];
    let mut count = 0usize;
    if (deferred_mask & BIT_LWIN) != 0 {
        inputs[count] = make_key_input(VK_LWIN.0, KEYEVENTF_EXTENDEDKEY);
        count += 1;
    }
    if (deferred_mask & BIT_RWIN) != 0 {
        inputs[count] = make_key_input(VK_RWIN.0, KEYEVENTF_EXTENDEDKEY);
        count += 1;
    }
    if count > 0 {
        unsafe {
            SendInput(&inputs[..count], std::mem::size_of::<INPUT>() as i32);
        }
    }
}

/// Masks an already-passed Win press with an unassigned VK (0xE8) tap so releasing Win later never opens native Start.
fn send_mask_key_tap() {
    let inputs = [
        make_key_input(VK_MASK_UNASSIGNED, KEYBD_EVENT_FLAGS(0)),
        make_key_input(VK_MASK_UNASSIGNED, KEYEVENTF_KEYUP),
    ];
    unsafe {
        SendInput(&inputs, std::mem::size_of::<INPUT>() as i32);
    }
}

/// Fallback release when Win key-down had already reached Windows before solo release.
fn send_masked_win_release(win_vk: u16) {
    let inputs = [
        make_key_input(VK_MASK_UNASSIGNED, KEYBD_EVENT_FLAGS(0)),
        make_key_input(VK_MASK_UNASSIGNED, KEYEVENTF_KEYUP),
        make_key_input(win_vk, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP),
    ];
    unsafe {
        SendInput(&inputs, std::mem::size_of::<INPUT>() as i32);
    }
}

#[inline]
unsafe fn is_vk_physically_down(vk: u16) -> bool {
    (GetAsyncKeyState(vk as i32) as u16 & 0x8000) != 0
}

#[inline]
unsafe fn is_win_physically_down() -> bool {
    is_vk_physically_down(VK_LWIN.0) || is_vk_physically_down(VK_RWIN.0)
}

fn dispatch_win_start_hotkey(delay_ms: u64) {
    enqueue_hotkey_job(HotkeyDispatchJob::WinStart { delay_ms });
}

fn dispatch_hotkey_flyout(target: &'static str, log_window: &'static str, delay_ms: u64) {
    enqueue_hotkey_job(HotkeyDispatchJob::OpenFlyout {
        target,
        log_window,
        delay_ms,
    });
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
struct HotkeyState {
    win_key_mask: u8,
    win_deferred_mask: u8,
    win_key_interrupted: bool,
}

impl HotkeyState {
    fn is_win_down(&self) -> bool {
        self.win_key_mask != 0
    }

    #[cfg(test)]
    fn lwin_down(interrupted: bool) -> Self {
        Self {
            win_key_mask: BIT_LWIN,
            win_deferred_mask: 0,
            win_key_interrupted: interrupted,
        }
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
struct ModifierState {
    ctrl: bool,
    alt: bool,
    shift: bool,
    win_physically_down: bool,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
struct HotkeyFlags {
    use_gili_start: bool,
    use_gili_search: bool,
    use_gili_quick_settings: bool,
    use_gili_tray: bool,
    use_gili_notif_cal: bool,
    use_gili_volume_output: bool,
    taskbar_hidden: bool,
}

impl HotkeyFlags {
    fn from_atomics() -> Self {
        Self {
            use_gili_start: USE_GILI_START.load(Ordering::SeqCst),
            use_gili_search: USE_GILI_SEARCH.load(Ordering::SeqCst),
            use_gili_quick_settings: USE_GILI_QUICK_SETTINGS.load(Ordering::SeqCst),
            use_gili_tray: USE_GILI_TRAY.load(Ordering::SeqCst),
            use_gili_notif_cal: USE_GILI_NOTIF_CAL.load(Ordering::SeqCst),
            use_gili_volume_output: USE_GILI_VOLUME_OUTPUT.load(Ordering::SeqCst),
            taskbar_hidden: crate::taskbar_manager::get_windows_taskbar_hidden(),
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum HotkeyAction {
    PassThrough,
    SwallowOnly,
    FlushDeferredWinAndPassThrough {
        deferred_mask: u8,
    },
    TriggerEmergencyKillSwitch,
    WinSoloStart {
        vk: u16,
        was_deferred: bool,
    },
    OpenFlyout {
        target: &'static str,
        log_window: &'static str,
        needs_mask_tap: bool,
    },
    ToggleGiliTray {
        needs_mask_tap: bool,
    },
    ToggleNativeTrayOverflow {
        needs_mask_tap: bool,
    },
}

impl HotkeyAction {
    #[cfg(test)]
    fn suppresses_event(self) -> bool {
        matches!(
            self,
            Self::SwallowOnly
                | Self::TriggerEmergencyKillSwitch
                | Self::WinSoloStart { .. }
                | Self::OpenFlyout { .. }
                | Self::ToggleGiliTray { .. }
                | Self::ToggleNativeTrayOverflow { .. }
        )
    }
}

fn evaluate_hotkey_event(
    state: &mut HotkeyState,
    vk: u32,
    msg: u32,
    mods: ModifierState,
    flags: HotkeyFlags,
) -> HotkeyAction {
    let is_down = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
    let is_up = msg == WM_KEYUP || msg == WM_SYSKEYUP;

    // 1. Emergency Kill-Switch: Ctrl + Alt + Shift + Backspace
    if is_down && vk == VK_BACK.0 as u32 && mods.ctrl && mods.alt && mods.shift {
        return HotkeyAction::TriggerEmergencyKillSwitch;
    }

    let is_win_key = vk == VK_LWIN.0 as u32 || vk == VK_RWIN.0 as u32;

    if is_win_key {
        let win_bit = if vk == VK_LWIN.0 as u32 {
            BIT_LWIN
        } else {
            BIT_RWIN
        };
        let extra_mod = mods.ctrl || mods.alt || mods.shift;
        if is_down {
            // Reconcile stuck mask only when Win was NOT deferred (deferred Win is hidden from GetAsyncKeyState).
            if state.is_win_down() && state.win_deferred_mask == 0 && !mods.win_physically_down {
                state.win_key_mask = 0;
                state.win_key_interrupted = false;
            }
            let was_down = state.is_win_down();
            state.win_key_mask |= win_bit;
            if !was_down {
                state.win_key_interrupted = extra_mod;
                // Defer Win key-down while Gili Start is active so solo Win presses never reach Windows Shell.
                if flags.use_gili_start && !extra_mod {
                    state.win_deferred_mask |= win_bit;
                    return HotkeyAction::SwallowOnly;
                }
            } else {
                if extra_mod {
                    state.win_key_interrupted = true;
                }
                if (state.win_deferred_mask & win_bit) != 0 {
                    return HotkeyAction::SwallowOnly;
                }
                if state.win_deferred_mask != 0 && !state.win_key_interrupted && flags.use_gili_start {
                    state.win_deferred_mask |= win_bit;
                    return HotkeyAction::SwallowOnly;
                }
            }
        } else if is_up {
            let was_down = state.is_win_down();
            let bit_was_deferred = (state.win_deferred_mask & win_bit) != 0;
            state.win_key_mask &= !win_bit;
            state.win_deferred_mask &= !win_bit;
            if !state.is_win_down() {
                let interrupted = state.win_key_interrupted || extra_mod;
                state.win_key_interrupted = false;

                // Solo Win key released without any modifier or other key pressed in between
                if was_down && !interrupted && flags.use_gili_start {
                    return HotkeyAction::WinSoloStart {
                        vk: vk as u16,
                        was_deferred: bit_was_deferred,
                    };
                }
            }
            if bit_was_deferred {
                return HotkeyAction::SwallowOnly;
            }
        }
    } else if state.is_win_down() {
        if state.win_deferred_mask == 0 && !mods.win_physically_down {
            state.win_key_mask = 0;
            state.win_key_interrupted = false;
            return HotkeyAction::PassThrough;
        }

        if is_ignorable_non_combo_vk(vk) {
            return HotkeyAction::PassThrough;
        }

        if is_down {
            state.win_key_interrupted = true;
            let no_extra_mods = !mods.ctrl && !mods.alt && !mods.shift;
            let needs_mask_tap = state.win_deferred_mask == 0;

            // Win + S (Cari)
            if vk == VK_S_CODE && no_extra_mods {
                if flags.use_gili_search {
                    return HotkeyAction::OpenFlyout {
                        target: "search",
                        log_window: "cari",
                        needs_mask_tap,
                    };
                }
            }
            // Win + A (Pengaturan Cepat)
            else if vk == VK_A_CODE && no_extra_mods {
                if flags.use_gili_quick_settings {
                    return HotkeyAction::OpenFlyout {
                        target: "quickSettings",
                        log_window: "pengaturan_cepat",
                        needs_mask_tap,
                    };
                }
            }
            // Win + B (Hidden System Tray)
            else if vk == VK_B_CODE && no_extra_mods {
                if flags.use_gili_tray {
                    return HotkeyAction::ToggleGiliTray { needs_mask_tap };
                }
                if flags.taskbar_hidden {
                    return HotkeyAction::ToggleNativeTrayOverflow { needs_mask_tap };
                }
            }
            // Win + N (Notifikasi + Kalender)
            else if vk == VK_N_CODE && no_extra_mods {
                if flags.use_gili_notif_cal {
                    return HotkeyAction::OpenFlyout {
                        target: "notificationsCalendar",
                        log_window: "notifikasi_kalender",
                        needs_mask_tap,
                    };
                }
            }
            // Win + Ctrl + V (Output Suara / Volume Mixer)
            else if vk == VK_V_CODE && mods.ctrl && !mods.alt && !mods.shift {
                if flags.use_gili_volume_output {
                    return HotkeyAction::OpenFlyout {
                        target: "volume",
                        log_window: "output_suara",
                        needs_mask_tap,
                    };
                }
            }

            // Native Windows combo (Win+D/E/Tab/L/Shift+S/Ctrl+D/etc.): replay deferred Win DOWN first.
            if state.win_deferred_mask != 0 {
                let deferred_mask = state.win_deferred_mask;
                state.win_deferred_mask = 0;
                return HotkeyAction::FlushDeferredWinAndPassThrough { deferred_mask };
            }
        }
    }

    HotkeyAction::PassThrough
}

unsafe extern "system" fn low_level_keyboard_proc(
    n_code: i32,
    wparam: WPARAM,
    lparam: LPARAM,
) -> LRESULT {
    if n_code < 0 {
        return CallNextHookEx(None, n_code, wparam, lparam);
    }

    let kbd = *(lparam.0 as *const KBDLLHOOKSTRUCT);
    const LLKHF_INJECTED_FLAG: u32 = 0x10;
    if (kbd.flags.0 & LLKHF_INJECTED_FLAG) != 0 || kbd.dwExtraInfo == GILI_HOTKEY_EXTRA_INFO {
        return CallNextHookEx(None, n_code, wparam, lparam);
    }

    let vk = kbd.vkCode;
    let msg = wparam.0 as u32;
    let is_win_key = vk == VK_LWIN.0 as u32 || vk == VK_RWIN.0 as u32;
    let is_down = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
    if is_down
        && matches!(
            vk,
            VK_VOLUME_MUTE_CODE | VK_VOLUME_DOWN_CODE | VK_VOLUME_UP_CODE
        )
    {
        crate::native_osd::extend_osd_burst_lockfree();
        // Offload OSD wakeup off WH_KEYBOARD_LL so mutex/thread creation never stalls keyboard input
        enqueue_hotkey_job(HotkeyDispatchJob::NotifyOsdActivity);
    }
    let win_mask_now = WIN_KEY_MASK.load(Ordering::SeqCst);
    let win_down_now = win_mask_now != 0;

    if !is_win_key && !win_down_now && !(is_down && vk == VK_BACK.0 as u32) {
        return CallNextHookEx(None, n_code, wparam, lparam);
    }

    let mods = ModifierState {
        ctrl: is_vk_physically_down(VK_CONTROL.0),
        alt: is_vk_physically_down(VK_MENU.0),
        shift: is_vk_physically_down(VK_SHIFT.0),
        win_physically_down: is_win_physically_down(),
    };

    let flags = HotkeyFlags::from_atomics();
    let mut win_deferred_now = WIN_DEFERRED_MASK.load(Ordering::SeqCst);
    let mut win_mask_effective = win_mask_now;
    let mut win_interrupted_effective = WIN_KEY_INTERRUPTED.load(Ordering::SeqCst);
    if win_deferred_now != 0 && (!is_win_key || is_down) {
        let last_ms = WIN_DEFERRED_LAST_MS.load(Ordering::SeqCst);
        if last_ms != 0 && hotkey_now_ms().saturating_sub(last_ms) > DEFERRED_WIN_STALE_MS {
            win_deferred_now = 0;
            win_mask_effective = 0;
            win_interrupted_effective = false;
        }
    }
    let mut state = HotkeyState {
        win_key_mask: win_mask_effective,
        win_deferred_mask: win_deferred_now,
        win_key_interrupted: win_interrupted_effective,
    };
    let action = evaluate_hotkey_event(&mut state, vk, msg, mods, flags);
    WIN_KEY_MASK.store(state.win_key_mask, Ordering::SeqCst);
    WIN_DEFERRED_MASK.store(state.win_deferred_mask, Ordering::SeqCst);
    if state.win_deferred_mask != 0 && is_win_key && is_down {
        WIN_DEFERRED_LAST_MS.store(hotkey_now_ms(), Ordering::SeqCst);
    } else if state.win_deferred_mask == 0 {
        WIN_DEFERRED_LAST_MS.store(0, Ordering::SeqCst);
    }
    WIN_KEY_INTERRUPTED.store(state.win_key_interrupted, Ordering::SeqCst);

    match action {
        HotkeyAction::SwallowOnly => {
            return LRESULT(1);
        }
        HotkeyAction::FlushDeferredWinAndPassThrough { deferred_mask } => {
            send_win_key_down_replay(deferred_mask);
        }
        HotkeyAction::TriggerEmergencyKillSwitch => {
            if !KILL_SWITCH_IN_FLIGHT.swap(true, Ordering::SeqCst) {
                enqueue_hotkey_job(HotkeyDispatchJob::EmergencyKillSwitch);
            }
            return LRESULT(1); // Suppress event without blocking WH_KEYBOARD_LL
        }
        HotkeyAction::WinSoloStart {
            vk: win_vk,
            was_deferred,
        } => {
            if !was_deferred {
                send_masked_win_release(win_vk);
            }
            dispatch_win_start_hotkey(if was_deferred { 0 } else { 10 });
            return LRESULT(1);
        }
        HotkeyAction::OpenFlyout {
            target,
            log_window,
            needs_mask_tap,
        } => {
            if needs_mask_tap {
                send_mask_key_tap();
            }
            dispatch_hotkey_flyout(target, log_window, if needs_mask_tap { 10 } else { 0 });
            return LRESULT(1);
        }
        HotkeyAction::ToggleGiliTray { needs_mask_tap } => {
            if needs_mask_tap {
                send_mask_key_tap();
            }
            enqueue_hotkey_job(HotkeyDispatchJob::ToggleGiliTray {
                delay_ms: if needs_mask_tap { 10 } else { 0 },
            });
            return LRESULT(1);
        }
        HotkeyAction::ToggleNativeTrayOverflow { needs_mask_tap } => {
            if needs_mask_tap {
                send_mask_key_tap();
            }
            enqueue_hotkey_job(HotkeyDispatchJob::ToggleNativeTrayOverflow {
                delay_ms: if needs_mask_tap { 10 } else { 0 },
            });
            return LRESULT(1);
        }
        HotkeyAction::PassThrough => {}
    }

    CallNextHookEx(None, n_code, wparam, lparam)
}

/// Starts the dedicated background OS thread running the WH_KEYBOARD_LL message loop.
pub fn init_taskbar_hotkey_layer(app_handle: tauri::AppHandle) {
    let _ = HOTKEY_APP_HANDLE.set(app_handle);
    if HOTKEY_THREAD_STARTED.swap(true, Ordering::SeqCst) {
        return;
    }

    // Pre-spawn persistent dispatcher & flyout Win-key guard.
    let _ = ensure_hotkey_dispatcher();
    ensure_flyout_win_guard();

    std::thread::Builder::new()
        .name("gili_taskbar_hotkey_hook".into())
        .spawn(|| {
            unsafe {
                let _ = SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
                let hook = match SetWindowsHookExW(
                    WH_KEYBOARD_LL,
                    Some(low_level_keyboard_proc),
                    HINSTANCE(std::ptr::null_mut()),
                    0,
                ) {
                    Ok(h) => h,
                    Err(e) => {
                        eprintln!("[Gili Taskbar Hotkey] Failed to set hook: {:?}", e);
                        return;
                    }
                };

                HOOK_HANDLE.store(hook.0 as isize, Ordering::SeqCst);

                let mut msg = MSG::default();
                while GetMessageW(&mut msg, HWND(std::ptr::null_mut()), 0, 0).0 > 0 {
                    let _ = TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }

                let _ = UnhookWindowsHookEx(hook);
                HOOK_HANDLE.store(0, Ordering::SeqCst);
            }
        })
        .expect("Failed to spawn taskbar hotkey thread");
}

pub fn cleanup_taskbar_hotkey_layer() {
    let handle = HOOK_HANDLE.swap(0, Ordering::SeqCst);
    if handle != 0 {
        unsafe {
            let _ = UnhookWindowsHookEx(HHOOK(handle as *mut _));
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::taskbar_safety::{
        get_taskbar_window_switches, set_taskbar_window_switches,
        sync_switches_from_navbar_config_value, TaskbarWindowSwitches, SWITCHES_TEST_LOCK,
    };

    struct SwitchesRestoreGuard {
        switches: TaskbarWindowSwitches,
        genie_enabled: bool,
    }

    impl Drop for SwitchesRestoreGuard {
        fn drop(&mut self) {
            set_taskbar_window_switches(self.switches.clone());
            crate::window_dock_anim::set_genie_animation_enabled(self.genie_enabled);
        }
    }

    #[test]
    fn test_hotkey_switch_synchronization_without_installing_hook() {
        let _lock = SWITCHES_TEST_LOCK
            .lock()
            .unwrap_or_else(|e| e.into_inner());
        let _restore = SwitchesRestoreGuard {
            switches: get_taskbar_window_switches(),
            genie_enabled: crate::window_dock_anim::is_genie_animation_enabled(),
        };

        assert_eq!(HOOK_HANDLE.load(Ordering::SeqCst), 0);
        assert!(!HOTKEY_THREAD_STARTED.load(Ordering::SeqCst));
        assert_eq!(WIN_KEY_MASK.load(Ordering::SeqCst), 0);
        assert!(!WIN_KEY_INTERRUPTED.load(Ordering::SeqCst));
        cleanup_taskbar_hotkey_layer();
        assert_eq!(HOOK_HANDLE.load(Ordering::SeqCst), 0);

        set_taskbar_window_switches(TaskbarWindowSwitches {
            use_gili_start: false,
            use_gili_search: true,
            use_gili_quick_settings: false,
            use_gili_volume_output: true,
            use_gili_notif_cal: false,
            use_gili_tray: true,
        });

        assert!(!USE_GILI_START.load(Ordering::SeqCst));
        assert!(USE_GILI_SEARCH.load(Ordering::SeqCst));
        assert!(!USE_GILI_QUICK_SETTINGS.load(Ordering::SeqCst));
        assert!(USE_GILI_VOLUME_OUTPUT.load(Ordering::SeqCst));
        assert!(!USE_GILI_NOTIF_CAL.load(Ordering::SeqCst));
        assert!(USE_GILI_TRAY.load(Ordering::SeqCst));

        sync_switches_from_navbar_config_value(&serde_json::json!({
            "enabled": true,
            "useGiliStart": true,
            "useGiliSearch": false,
            "useGiliQuickSettings": true,
            "useGiliVolumeOutput": false,
            "useGiliNotificationsCalendar": true,
            "useGiliTray": false
        }));

        assert!(USE_GILI_START.load(Ordering::SeqCst));
        assert!(!USE_GILI_SEARCH.load(Ordering::SeqCst));
        assert!(USE_GILI_QUICK_SETTINGS.load(Ordering::SeqCst));
        assert!(!USE_GILI_VOLUME_OUTPUT.load(Ordering::SeqCst));
        assert!(USE_GILI_NOTIF_CAL.load(Ordering::SeqCst));
        assert!(!USE_GILI_TRAY.load(Ordering::SeqCst));

        sync_switches_from_navbar_config_value(&serde_json::json!({
            "enabled": false,
            "useGiliStart": true,
            "useGiliSearch": true,
            "useGiliQuickSettings": true,
            "useGiliVolumeOutput": true,
            "useGiliNotificationsCalendar": true,
            "useGiliTray": true
        }));

        assert!(!USE_GILI_START.load(Ordering::SeqCst));
        assert!(!USE_GILI_SEARCH.load(Ordering::SeqCst));
        assert!(!USE_GILI_QUICK_SETTINGS.load(Ordering::SeqCst));
        assert!(!USE_GILI_VOLUME_OUTPUT.load(Ordering::SeqCst));
        assert!(!USE_GILI_NOTIF_CAL.load(Ordering::SeqCst));
        assert!(!USE_GILI_TRAY.load(Ordering::SeqCst));
        assert_eq!(HOOK_HANDLE.load(Ordering::SeqCst), 0);
    }

    fn all_gili_flags(enabled: bool) -> HotkeyFlags {
        HotkeyFlags {
            use_gili_start: enabled,
            use_gili_search: enabled,
            use_gili_quick_settings: enabled,
            use_gili_tray: enabled,
            use_gili_notif_cal: enabled,
            use_gili_volume_output: enabled,
            taskbar_hidden: false,
        }
    }

    #[test]
    fn test_hotkey_resets_stuck_win_key_when_physical_win_is_up() {
        let flags = all_gili_flags(true);
        let mods_win_up = ModifierState {
            ctrl: false,
            alt: false,
            shift: false,
            win_physically_down: false,
        };

        for vk in [VK_N_CODE, VK_A_CODE, VK_S_CODE, VK_B_CODE] {
            let mut state = HotkeyState::lwin_down(true);
            let action = evaluate_hotkey_event(&mut state, vk, WM_KEYDOWN, mods_win_up, flags);
            assert_eq!(action, HotkeyAction::PassThrough);
            assert!(!action.suppresses_event());
            assert!(!state.is_win_down());
            assert!(!state.win_key_interrupted);
        }

        let mut state_up = HotkeyState::lwin_down(false);
        let action_up = evaluate_hotkey_event(&mut state_up, VK_N_CODE, WM_KEYUP, mods_win_up, flags);
        assert_eq!(action_up, HotkeyAction::PassThrough);
        assert!(!state_up.is_win_down());
        assert!(!state_up.win_key_interrupted);
    }

    #[test]
    fn test_hotkey_wm_keyup_while_win_down_does_not_interrupt_solo_start() {
        let flags = all_gili_flags(true);
        let win_deferred_mods = ModifierState::default();
        let win_held = ModifierState {
            win_physically_down: true,
            ..Default::default()
        };
        let mut state = HotkeyState::default();

        // With use_gili_start enabled, Win DOWN is deferred (swallowed) so Windows never arms Start.
        let down = evaluate_hotkey_event(&mut state, VK_LWIN.0 as u32, WM_KEYDOWN, win_deferred_mods, flags);
        assert_eq!(down, HotkeyAction::SwallowOnly);
        assert!(down.suppresses_event());
        assert!(state.is_win_down());
        assert_eq!(state.win_deferred_mask, BIT_LWIN);
        assert!(!state.win_key_interrupted);

        // Key-repeat Win DOWN while deferred must stay swallowed even though GetAsyncKeyState is false.
        let repeat = evaluate_hotkey_event(&mut state, VK_LWIN.0 as u32, WM_KEYDOWN, win_deferred_mods, flags);
        assert_eq!(repeat, HotkeyAction::SwallowOnly);
        assert_eq!(state.win_deferred_mask, BIT_LWIN);

        // Prior key's WM_KEYUP / WM_SYSKEYUP arriving while Win is held must not mark interrupted or flush Win.
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_N_CODE, WM_KEYUP, win_deferred_mods, flags),
            HotkeyAction::PassThrough
        );
        assert!(!state.win_key_interrupted);
        assert_eq!(state.win_deferred_mask, BIT_LWIN);
        assert_eq!(
            evaluate_hotkey_event(&mut state, 0x43, WM_SYSKEYUP, win_deferred_mods, flags),
            HotkeyAction::PassThrough
        );
        assert!(!state.win_key_interrupted);

        let up = evaluate_hotkey_event(&mut state, VK_LWIN.0 as u32, WM_KEYUP, win_deferred_mods, flags);
        assert_eq!(
            up,
            HotkeyAction::WinSoloStart {
                vk: VK_LWIN.0,
                was_deferred: true,
            }
        );
        assert!(up.suppresses_event());
        assert!(!state.is_win_down());
        assert_eq!(state.win_deferred_mask, 0);
        assert!(!state.win_key_interrupted);

        // Pressing a non-Gili key down flushes deferred Win DOWN so native Win+* combos work.
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_RWIN.0 as u32, WM_KEYDOWN, win_deferred_mods, flags),
            HotkeyAction::SwallowOnly
        );
        assert_eq!(
            evaluate_hotkey_event(&mut state, 0x43, WM_KEYDOWN, win_deferred_mods, flags),
            HotkeyAction::FlushDeferredWinAndPassThrough {
                deferred_mask: BIT_RWIN,
            }
        );
        assert!(state.win_key_interrupted);
        assert_eq!(state.win_deferred_mask, 0);
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_RWIN.0 as u32, WM_KEYDOWN, win_held, flags),
            HotkeyAction::PassThrough
        );
        assert!(state.win_key_interrupted);
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_RWIN.0 as u32, WM_KEYUP, win_deferred_mods, flags),
            HotkeyAction::PassThrough
        );
        assert!(!state.is_win_down());
        assert!(!state.win_key_interrupted);
    }

    #[test]
    fn test_hotkey_win_n_a_b_s_modifiers_and_flags() {
        let win_held = ModifierState {
            win_physically_down: true,
            ..Default::default()
        };

        let cases = [
            (
                VK_N_CODE,
                HotkeyAction::OpenFlyout {
                    target: "notificationsCalendar",
                    log_window: "notifikasi_kalender",
                    needs_mask_tap: true,
                },
            ),
            (
                VK_A_CODE,
                HotkeyAction::OpenFlyout {
                    target: "quickSettings",
                    log_window: "pengaturan_cepat",
                    needs_mask_tap: true,
                },
            ),
            (VK_B_CODE, HotkeyAction::ToggleGiliTray { needs_mask_tap: true }),
            (
                VK_S_CODE,
                HotkeyAction::OpenFlyout {
                    target: "search",
                    log_window: "cari",
                    needs_mask_tap: true,
                },
            ),
        ];

        for (vk, expected) in cases {
            let mut state = HotkeyState::lwin_down(false);
            let action = evaluate_hotkey_event(&mut state, vk, WM_KEYDOWN, win_held, all_gili_flags(true));
            assert_eq!(action, expected);
            assert!(action.suppresses_event());
            assert!(state.win_key_interrupted);

            // Disabled USE_GILI_* flags pass through to OS
            let mut state_disabled = HotkeyState::lwin_down(false);
            let disabled_action = evaluate_hotkey_event(
                &mut state_disabled,
                vk,
                WM_KEYDOWN,
                win_held,
                all_gili_flags(false),
            );
            assert_eq!(disabled_action, HotkeyAction::PassThrough);
            assert!(!disabled_action.suppresses_event());

            // Extra Ctrl, Alt, or Shift blocks Win+N/A/B/S
            for extra in [
                ModifierState { ctrl: true, win_physically_down: true, ..Default::default() },
                ModifierState { alt: true, win_physically_down: true, ..Default::default() },
                ModifierState { shift: true, win_physically_down: true, ..Default::default() },
            ] {
                let mut state_mod = HotkeyState::lwin_down(false);
                assert_eq!(
                    evaluate_hotkey_event(&mut state_mod, vk, WM_KEYDOWN, extra, all_gili_flags(true)),
                    HotkeyAction::PassThrough
                );
            }
        }

        // When Win DOWN was deferred, Win+S needs no mask tap and releasing Win is also swallowed cleanly.
        let mut deferred_state = HotkeyState::default();
        assert_eq!(
            evaluate_hotkey_event(&mut deferred_state, VK_LWIN.0 as u32, WM_KEYDOWN, ModifierState::default(), all_gili_flags(true)),
            HotkeyAction::SwallowOnly
        );
        assert_eq!(
            evaluate_hotkey_event(&mut deferred_state, VK_S_CODE, WM_KEYDOWN, ModifierState::default(), all_gili_flags(true)),
            HotkeyAction::OpenFlyout {
                target: "search",
                log_window: "cari",
                needs_mask_tap: false,
            }
        );
        assert_eq!(
            evaluate_hotkey_event(&mut deferred_state, VK_LWIN.0 as u32, WM_KEYUP, ModifierState::default(), all_gili_flags(true)),
            HotkeyAction::SwallowOnly
        );
        assert!(!deferred_state.is_win_down());

        // Win+B falls back to native tray overflow only when taskbar is hidden and USE_GILI_TRAY is false
        let mut state_hidden = HotkeyState::lwin_down(false);
        let mut flags_hidden = all_gili_flags(false);
        flags_hidden.taskbar_hidden = true;
        let hidden_action =
            evaluate_hotkey_event(&mut state_hidden, VK_B_CODE, WM_KEYDOWN, win_held, flags_hidden);
        assert_eq!(
            hidden_action,
            HotkeyAction::ToggleNativeTrayOverflow { needs_mask_tap: true }
        );
        assert!(hidden_action.suppresses_event());

        // Verify HotkeyFlags::from_atomics mirrors USE_GILI_* atomics
        let _lock = SWITCHES_TEST_LOCK
            .lock()
            .unwrap_or_else(|e| e.into_inner());
        let _restore = SwitchesRestoreGuard {
            switches: get_taskbar_window_switches(),
            genie_enabled: crate::window_dock_anim::is_genie_animation_enabled(),
        };
        set_taskbar_window_switches(TaskbarWindowSwitches {
            use_gili_start: true,
            use_gili_search: false,
            use_gili_quick_settings: true,
            use_gili_volume_output: true,
            use_gili_notif_cal: false,
            use_gili_tray: true,
        });
        let snap = HotkeyFlags::from_atomics();
        assert!(snap.use_gili_start);
        assert!(!snap.use_gili_search);
        assert!(snap.use_gili_quick_settings);
        assert!(snap.use_gili_volume_output);
        assert!(!snap.use_gili_notif_cal);
        assert!(snap.use_gili_tray);
    }

    #[test]
    fn test_hotkey_win_ctrl_v_requires_ctrl_without_alt_or_shift() {
        let flags_on = all_gili_flags(true);
        let flags_off = all_gili_flags(false);

        let mut state_ok = HotkeyState::lwin_down(false);
        let win_ctrl = ModifierState {
            ctrl: true,
            win_physically_down: true,
            ..Default::default()
        };
        let action = evaluate_hotkey_event(&mut state_ok, VK_V_CODE, WM_KEYDOWN, win_ctrl, flags_on);
        assert_eq!(
            action,
            HotkeyAction::OpenFlyout {
                target: "volume",
                log_window: "output_suara",
                needs_mask_tap: true,
            }
        );
        assert!(action.suppresses_event());

        // Disabled USE_GILI_VOLUME_OUTPUT passes through
        let mut state_off = HotkeyState::lwin_down(false);
        assert_eq!(
            evaluate_hotkey_event(&mut state_off, VK_V_CODE, WM_KEYDOWN, win_ctrl, flags_off),
            HotkeyAction::PassThrough
        );

        // Missing Ctrl or holding Alt/Shift passes through
        for invalid_mods in [
            ModifierState { win_physically_down: true, ..Default::default() },
            ModifierState { ctrl: true, alt: true, win_physically_down: true, ..Default::default() },
            ModifierState { ctrl: true, shift: true, win_physically_down: true, ..Default::default() },
        ] {
            let mut st = HotkeyState::lwin_down(false);
            assert_eq!(
                evaluate_hotkey_event(&mut st, VK_V_CODE, WM_KEYDOWN, invalid_mods, flags_on),
                HotkeyAction::PassThrough
            );
        }
    }

    #[test]
    fn test_hotkey_emergency_kill_switch_requires_ctrl_alt_shift_backspace() {
        let flags_off = all_gili_flags(false);
        let all_mods = ModifierState {
            ctrl: true,
            alt: true,
            shift: true,
            win_physically_down: false,
        };

        let mut state = HotkeyState::default();
        let down = evaluate_hotkey_event(&mut state, VK_BACK.0 as u32, WM_KEYDOWN, all_mods, flags_off);
        assert_eq!(down, HotkeyAction::TriggerEmergencyKillSwitch);
        assert!(down.suppresses_event());

        let sys_down = evaluate_hotkey_event(&mut state, VK_BACK.0 as u32, WM_SYSKEYDOWN, all_mods, flags_off);
        assert_eq!(sys_down, HotkeyAction::TriggerEmergencyKillSwitch);

        // Key-up must not trigger kill-switch
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_BACK.0 as u32, WM_KEYUP, all_mods, flags_off),
            HotkeyAction::PassThrough
        );

        // Missing any modifier or pressing a different key must not trigger kill-switch
        for mods in [
            ModifierState { ctrl: true, alt: true, shift: false, win_physically_down: false },
            ModifierState { ctrl: true, alt: false, shift: true, win_physically_down: false },
            ModifierState { ctrl: false, alt: true, shift: true, win_physically_down: false },
        ] {
            let mut st = HotkeyState::default();
            assert_eq!(
                evaluate_hotkey_event(&mut st, VK_BACK.0 as u32, WM_KEYDOWN, mods, flags_off),
                HotkeyAction::PassThrough
            );
        }
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_S_CODE, WM_KEYDOWN, all_mods, flags_off),
            HotkeyAction::PassThrough
        );
    }

    #[test]
    fn test_hotkey_solo_win_respects_use_gili_start() {
        let mut state = HotkeyState::default();
        let flags_off = all_gili_flags(false);
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_LWIN.0 as u32, WM_KEYDOWN, ModifierState::default(), flags_off),
            HotkeyAction::PassThrough
        );
        assert!(state.is_win_down());
        assert_eq!(state.win_deferred_mask, 0);
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_LWIN.0 as u32, WM_KEYUP, ModifierState::default(), flags_off),
            HotkeyAction::PassThrough
        );
        assert!(!state.is_win_down());
    }

    #[test]
    fn test_hotkey_lwin_and_rwin_held_simultaneously() {
        let flags = all_gili_flags(true);
        let no_mods = ModifierState::default();
        let mut state = HotkeyState::default();

        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_LWIN.0 as u32, WM_KEYDOWN, no_mods, flags),
            HotkeyAction::SwallowOnly
        );
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_RWIN.0 as u32, WM_KEYDOWN, no_mods, flags),
            HotkeyAction::SwallowOnly
        );
        assert!(state.is_win_down());
        assert_eq!(state.win_deferred_mask, BIT_LWIN | BIT_RWIN);

        // Releasing LWin while RWin remains held must swallow deferred LWin UP and not fire solo Start yet
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_LWIN.0 as u32, WM_KEYUP, no_mods, flags),
            HotkeyAction::SwallowOnly
        );
        assert!(state.is_win_down());
        assert_eq!(state.win_deferred_mask, BIT_RWIN);

        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_N_CODE, WM_KEYDOWN, no_mods, flags),
            HotkeyAction::OpenFlyout {
                target: "notificationsCalendar",
                log_window: "notifikasi_kalender",
                needs_mask_tap: false,
            }
        );
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_RWIN.0 as u32, WM_KEYUP, no_mods, flags),
            HotkeyAction::SwallowOnly
        );
        assert!(!state.is_win_down());

        // Without interrupting key, solo Start fires only after both Win keys release
        let mut solo_state = HotkeyState::default();
        evaluate_hotkey_event(&mut solo_state, VK_LWIN.0 as u32, WM_KEYDOWN, no_mods, flags);
        evaluate_hotkey_event(&mut solo_state, VK_RWIN.0 as u32, WM_KEYDOWN, no_mods, flags);
        assert_eq!(
            evaluate_hotkey_event(&mut solo_state, VK_LWIN.0 as u32, WM_KEYUP, no_mods, flags),
            HotkeyAction::SwallowOnly
        );
        assert!(solo_state.is_win_down());
        assert_eq!(
            evaluate_hotkey_event(&mut solo_state, VK_RWIN.0 as u32, WM_KEYUP, no_mods, flags),
            HotkeyAction::WinSoloStart {
                vk: VK_RWIN.0,
                was_deferred: true,
            }
        );
        assert!(!solo_state.is_win_down());
    }

    #[test]
    fn test_hotkey_ignores_spurious_non_combo_vks_while_win_deferred() {
        let flags = all_gili_flags(true);
        let no_mods = ModifierState::default();
        let mut state = HotkeyState::default();

        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_LWIN.0 as u32, WM_KEYDOWN, no_mods, flags),
            HotkeyAction::SwallowOnly
        );
        for noise_vk in [0, VK_MASK_UNASSIGNED as u32, VK_PACKET_CODE, VK_OEM_NONE_CODE] {
            assert_eq!(
                evaluate_hotkey_event(&mut state, noise_vk, WM_KEYDOWN, no_mods, flags),
                HotkeyAction::PassThrough
            );
            assert_eq!(state.win_deferred_mask, BIT_LWIN);
            assert!(!state.win_key_interrupted);
        }
        assert_eq!(
            evaluate_hotkey_event(&mut state, VK_LWIN.0 as u32, WM_KEYUP, no_mods, flags),
            HotkeyAction::WinSoloStart {
                vk: VK_LWIN.0,
                was_deferred: true,
            }
        );
        assert!(!state.is_win_down());
    }

    #[test]
    fn test_flyout_win_guard_masks_and_toggles_solo_win_but_allows_combos() {
        let mut st = FlyoutWinGuardState::default();

        // Solo Win press when WH_KEYBOARD_LL was bypassed by WebView2 focus
        assert_eq!(
            step_flyout_win_guard(&mut st, true, false, false, true),
            FlyoutWinGuardAction::MaskWinDown
        );
        assert_eq!(
            step_flyout_win_guard(&mut st, true, false, false, true),
            FlyoutWinGuardAction::None
        );
        assert_eq!(
            step_flyout_win_guard(&mut st, false, false, false, true),
            FlyoutWinGuardAction::ToggleStartOnRelease
        );

        // Combo (e.g. Win+E / Win+Shift+S): masks solo Start on Win DOWN, does not toggle on UP
        assert_eq!(
            step_flyout_win_guard(&mut st, true, false, false, true),
            FlyoutWinGuardAction::MaskWinDown
        );
        assert_eq!(
            step_flyout_win_guard(&mut st, true, false, true, true),
            FlyoutWinGuardAction::None
        );
        assert_eq!(
            step_flyout_win_guard(&mut st, false, false, false, true),
            FlyoutWinGuardAction::None
        );

        // When WH_KEYBOARD_LL is actively tracking Win, guard stays completely out of the way
        assert_eq!(
            step_flyout_win_guard(&mut st, true, true, false, true),
            FlyoutWinGuardAction::None
        );
        assert_eq!(
            step_flyout_win_guard(&mut st, false, false, false, true),
            FlyoutWinGuardAction::None
        );

        // Disabled use_gili_start never interferes
        assert_eq!(
            step_flyout_win_guard(&mut st, true, false, false, false),
            FlyoutWinGuardAction::None
        );
        assert_eq!(
            step_flyout_win_guard(&mut st, false, false, false, false),
            FlyoutWinGuardAction::None
        );
    }

    #[test]
    fn test_native_flyout_visibility_sync_updates_guard_signal() {
        crate::taskbar_flyout::sync_native_flyout_visibility(false, "");
        assert!(!crate::taskbar_flyout::is_flyout_open());

        crate::taskbar_flyout::sync_native_flyout_visibility(true, "start");
        assert!(crate::taskbar_flyout::is_flyout_open());
        {
            let (lock, _) = flyout_win_guard_signal();
            assert!(*lock.lock().unwrap_or_else(|e| e.into_inner()));
        }

        crate::taskbar_flyout::sync_native_flyout_visibility(false, "");
        assert!(!crate::taskbar_flyout::is_flyout_open());
        {
            let (lock, _) = flyout_win_guard_signal();
            assert!(!*lock.lock().unwrap_or_else(|e| e.into_inner()));
        }
    }
}
