use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::{Duration, Instant};
use tauri::{AppHandle, Emitter};

use crate::ai_quota_telemetry::{refresh_telemetry_cache_now, LocalAiAgentTelemetry};

static WATCHER_STARTED: AtomicBool = AtomicBool::new(false);

#[derive(PartialEq, Eq)]
struct AgentEmitSignature {
    id: String,
    installed: bool,
    window_5h_turns: u32,
    window_5h_tokens: u64,
    window_7d_turns: u32,
    window_7d_tokens: u64,
    today_turns: u32,
    today_tokens: u64,
    reset_5h_min: Option<u64>,
    reset_7d_min: Option<u64>,
    last_active_ms: Option<u64>,
    account_id: Option<String>,
    account_label: Option<String>,
    account_plan: Option<String>,
    session_started_at_secs: Option<u64>,
}

fn snapshot_signature(items: &[LocalAiAgentTelemetry]) -> Vec<AgentEmitSignature> {
    items
        .iter()
        .map(|a| AgentEmitSignature {
            id: a.id.clone(),
            installed: a.installed,
            window_5h_turns: a.window_5h_turns,
            window_5h_tokens: a.window_5h_tokens,
            window_7d_turns: a.window_7d_turns,
            window_7d_tokens: a.window_7d_tokens,
            today_turns: a.today_turns,
            today_tokens: a.today_tokens,
            reset_5h_min: a.window_reset_in_secs.map(|s| s.div_ceil(60)),
            reset_7d_min: a.window_7d_reset_in_secs.map(|s| s.div_ceil(60)),
            last_active_ms: a.last_active_ms,
            account_id: a.account_id.clone(),
            account_label: a.account_label.clone(),
            account_plan: a.account_plan.clone(),
            session_started_at_secs: a.session_started_at_secs,
        })
        .collect()
}

fn collect_watch_targets() -> Vec<(PathBuf, bool)> {
    let home = std::env::var_os("USERPROFILE").map(PathBuf::from);
    let appdata = std::env::var_os("APPDATA").map(PathBuf::from);

    let mut targets: Vec<(PathBuf, bool)> = Vec::new();
    if let Some(cc_dir) = crate::ai_quota_account::resolve_claude_config_dir(home.as_deref()) {
        targets.push((cc_dir.join("projects"), true));
        targets.push((cc_dir, false));
    }
    if let Some(codex_dir) = crate::ai_quota_account::resolve_codex_home_dir(home.as_deref()) {
        targets.push((codex_dir, true));
    }
    if let Some(h) = &home {
        targets.push((h.join(".gemini").join("antigravity").join("brain"), true));
        targets.push((h.join(".gemini"), false));
        targets.push((h.join(".copilot"), true));
        targets.push((h.join(".cursor").join("projects"), true));
        targets.push((h.join(".vscode").join("extensions"), false));
    }
    if let Some(a) = &appdata {
        targets.push((a.join("Antigravity IDE").join("User").join("globalStorage"), false));
        targets.push((a.join("Antigravity").join("User").join("globalStorage"), false));
        targets.push((a.join("Antigravity"), false));
        targets.push((a.join("Cursor").join("User").join("globalStorage"), false));
        targets.push((a.join("Code").join("User").join("globalStorage"), true));
        targets.push((a.join("Code - Insiders").join("User").join("globalStorage"), true));
    }
    targets
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum WaitPollOutcome {
    Signaled,
    Timeout,
    ErrorRebuild,
}

#[cfg(windows)]
mod win_watch {
    use super::*;
    use std::os::windows::ffi::OsStrExt;
    use windows::core::PCWSTR;
    use windows::Win32::Foundation::{HANDLE, WAIT_OBJECT_0};
    use windows::Win32::Storage::FileSystem::{
        FindCloseChangeNotification, FindFirstChangeNotificationW, FindNextChangeNotification,
        FILE_NOTIFY_CHANGE_FILE_NAME, FILE_NOTIFY_CHANGE_LAST_WRITE, FILE_NOTIFY_CHANGE_SIZE,
    };
    use windows::Win32::System::Threading::WaitForMultipleObjects;

    const WIN32_WAIT_TIMEOUT: u32 = 258;

    pub struct DirWatchers {
        entries: Vec<(PathBuf, bool, HANDLE)>,
    }

    impl DirWatchers {
        pub fn build(targets: Vec<(PathBuf, bool)>) -> Self {
            let filter = FILE_NOTIFY_CHANGE_FILE_NAME
                | FILE_NOTIFY_CHANGE_SIZE
                | FILE_NOTIFY_CHANGE_LAST_WRITE;
            let mut entries = Vec::new();

            for (path, subtree) in targets {
                if !path.is_dir() {
                    continue;
                }
                let wide: Vec<u16> = path
                    .as_os_str()
                    .encode_wide()
                    .chain(std::iter::once(0))
                    .collect();
                if let Ok(handle) =
                    unsafe { FindFirstChangeNotificationW(PCWSTR(wide.as_ptr()), subtree, filter) }
                {
                    if !handle.is_invalid() {
                        entries.push((path, subtree, handle));
                    }
                }
            }
            Self { entries }
        }

        pub fn len(&self) -> usize {
            self.entries.len()
        }

        /// Blocks up to `timeout_ms` waiting for any directory write notification.
        pub fn wait_any(&self, timeout_ms: u32) -> WaitPollOutcome {
            if self.entries.is_empty() {
                std::thread::sleep(Duration::from_millis(timeout_ms as u64));
                return WaitPollOutcome::Timeout;
            }
            let handles: Vec<HANDLE> = self.entries.iter().map(|e| e.2).collect();
            let res = unsafe { WaitForMultipleObjects(&handles, false, timeout_ms) };
            let idx = res.0.wrapping_sub(WAIT_OBJECT_0.0) as usize;
            if idx < self.entries.len() {
                for (_, _, h) in &self.entries {
                    let _ = unsafe { FindNextChangeNotification(*h) };
                }
                return WaitPollOutcome::Signaled;
            }
            if res.0 == WIN32_WAIT_TIMEOUT {
                return WaitPollOutcome::Timeout;
            }
            // WAIT_FAILED (e.g. watched directory deleted): sleep briefly before rebuild to avoid a tight spin loop
            std::thread::sleep(Duration::from_millis(timeout_ms as u64));
            WaitPollOutcome::ErrorRebuild
        }

        pub fn drain_all(&self) {
            for (_, _, h) in &self.entries {
                let _ = unsafe { FindNextChangeNotification(*h) };
            }
        }
    }

    impl Drop for DirWatchers {
        fn drop(&mut self) {
            for (_, _, h) in self.entries.drain(..) {
                let _ = unsafe { FindCloseChangeNotification(h) };
            }
        }
    }
}

#[cfg(not(windows))]
mod win_watch {
    use super::*;
    pub struct DirWatchers;
    impl DirWatchers {
        pub fn build(_targets: Vec<(PathBuf, bool)>) -> Self {
            Self
        }
        pub fn len(&self) -> usize {
            0
        }
        pub fn wait_any(&self, timeout_ms: u32) -> WaitPollOutcome {
            std::thread::sleep(Duration::from_millis(timeout_ms as u64));
            WaitPollOutcome::Timeout
        }
        pub fn drain_all(&self) {}
    }
}

pub fn start_ai_quota_watcher(app_handle: AppHandle) {
    if WATCHER_STARTED.swap(true, Ordering::SeqCst) {
        return;
    }

    std::thread::Builder::new()
        .name("gili-ai-quota-watcher".into())
        .spawn(move || {
            let mut watchers = win_watch::DirWatchers::build(collect_watch_targets());
            let mut last_dir_scan = Instant::now();
            let mut timeout_streak: u8 = 0;

            let initial = refresh_telemetry_cache_now();
            let mut last_sig = snapshot_signature(&initial);
            let _ = app_handle.emit("gili://ai-quota-updated", &initial);

            loop {
                let outcome = watchers.wait_any(1500);
                let mut should_scan_telemetry = false;
                let mut needs_rebuild = outcome == WaitPollOutcome::ErrorRebuild;

                match outcome {
                    WaitPollOutcome::Signaled => {
                        timeout_streak = 0;
                        std::thread::sleep(Duration::from_millis(160));
                        watchers.drain_all();
                        should_scan_telemetry = true;
                    }
                    WaitPollOutcome::Timeout => {
                        timeout_streak = timeout_streak.saturating_add(1);
                        if timeout_streak >= 2 {
                            timeout_streak = 0;
                            should_scan_telemetry = true;
                        }
                    }
                    WaitPollOutcome::ErrorRebuild => {
                        timeout_streak = 0;
                        should_scan_telemetry = true;
                    }
                }

                if needs_rebuild || last_dir_scan.elapsed() >= Duration::from_secs(12) {
                    last_dir_scan = Instant::now();
                    let targets = collect_watch_targets();
                    let existing_count = targets.iter().filter(|(p, _)| p.is_dir()).count();
                    if needs_rebuild || existing_count != watchers.len() {
                        watchers = win_watch::DirWatchers::build(targets);
                        needs_rebuild = false;
                    }
                }

                if should_scan_telemetry {
                    let snapshot = refresh_telemetry_cache_now();
                    let next_sig = snapshot_signature(&snapshot);
                    if next_sig != last_sig {
                        last_sig = next_sig;
                        let _ = app_handle.emit("gili://ai-quota-updated", &snapshot);
                    }
                }
            }
        })
        .ok();
}
