use std::collections::{HashSet, VecDeque};
use std::sync::atomic::{AtomicBool, AtomicIsize, AtomicU32, Ordering};
use std::time::Duration;

const MAX_SEEN_IDS: usize = 2048;

static WATCHER_STARTED: AtomicBool = AtomicBool::new(false);
static ACCESS_RECHECK_REQUESTED: AtomicBool = AtomicBool::new(false);
static WAKE_EVENT_RAW: AtomicIsize = AtomicIsize::new(0);
static WNF_EVENT_RAW: AtomicIsize = AtomicIsize::new(0);
static WNF_LAST_STAMP: AtomicU32 = AtomicU32::new(0);

#[derive(serde::Serialize, Clone, Debug, PartialEq, Eq)]
pub struct RealNotifPayload {
    pub app_name: String,
    pub title: String,
    pub body: String,
    pub aumid: String,
    pub windows_id: Option<u32>,
}

/// Splits raw `ToastGeneric` text elements into `(title, body)`.
pub(crate) fn assemble_toast_text(lines: &[String]) -> (String, String) {
    let Some(first) = lines.first() else {
        return (String::new(), String::new());
    };
    let title = first.clone();
    let body = lines
        .iter()
        .skip(1)
        .map(|s| s.trim())
        .filter(|s| !s.is_empty())
        .collect::<Vec<_>>()
        .join("\n");
    (title, body)
}

/// Filters out empty non-toast events (badge/tile/silent updates) that have no visible text.
pub(crate) fn is_meaningful_payload(payload: &RealNotifPayload) -> bool {
    !payload.title.trim().is_empty() || !payload.body.trim().is_empty()
}

/// Bounded set of already-seen Windows notification IDs so restarts/evictions stay predictable.
#[derive(Debug, Default)]
pub(crate) struct SeenNotificationTracker {
    ids: HashSet<u32>,
    order: VecDeque<u32>,
}

impl SeenNotificationTracker {
    pub(crate) fn new() -> Self {
        Self::default()
    }

    pub(crate) fn contains(&self, id: u32) -> bool {
        self.ids.contains(&id)
    }

    pub(crate) fn record_added(&mut self, id: u32) -> bool {
        if !self.ids.insert(id) {
            return false;
        }
        self.order.push_back(id);
        while self.ids.len() > MAX_SEEN_IDS {
            if let Some(oldest) = self.order.pop_front() {
                self.ids.remove(&oldest);
            } else {
                break;
            }
        }
        if self.order.len() > MAX_SEEN_IDS * 2 {
            self.order.retain(|entry| self.ids.contains(entry));
        }
        true
    }

    pub(crate) fn record_removed(&mut self, id: u32) {
        self.ids.remove(&id);
    }

    /// Seeds initial active IDs without removing IDs that arrived concurrently from live events.
    pub(crate) fn seed_ids(&mut self, ids: &HashSet<u32>) {
        for &id in ids {
            let _ = self.record_added(id);
        }
    }

    pub(crate) fn sync_current(&mut self, current_ids: &HashSet<u32>) -> Vec<u32> {
        let mut newly_added = Vec::new();
        for &id in current_ids {
            if self.record_added(id) {
                newly_added.push(id);
            }
        }
        self.ids.retain(|id| current_ids.contains(id));
        self.order.retain(|id| self.ids.contains(id));
        newly_added
    }

    #[cfg(test)]
    pub(crate) fn len(&self) -> usize {
        self.ids.len()
    }
}

/// Snapshot of SQLite's 48-byte WAL-index header (`wpndatabase.db-shm`).
/// WpnUserService keeps the WAL/SHM handles open, so NTFS directory watches never fire on
/// incoming toasts, whereas these RAM-cached header fields update immediately on every commit.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub(crate) struct WpnShmSignature {
    pub i_change: u32,
    pub mx_frame: u32,
    pub frame_cksum1: u32,
    pub frame_cksum2: u32,
    pub salt1: u32,
    pub salt2: u32,
}

impl WpnShmSignature {
    pub(crate) fn from_header_bytes(bytes: &[u8]) -> Option<Self> {
        if bytes.len() < 40 {
            return None;
        }
        Some(Self {
            i_change: u32::from_le_bytes(bytes[8..12].try_into().ok()?),
            mx_frame: u32::from_le_bytes(bytes[16..20].try_into().ok()?),
            frame_cksum1: u32::from_le_bytes(bytes[24..28].try_into().ok()?),
            frame_cksum2: u32::from_le_bytes(bytes[28..32].try_into().ok()?),
            salt1: u32::from_le_bytes(bytes[32..36].try_into().ok()?),
            salt2: u32::from_le_bytes(bytes[36..40].try_into().ok()?),
        })
    }
}

/// Starts the single event-driven Windows notification watcher thread.
pub fn start_notification_watcher(app: tauri::AppHandle) {
    if WATCHER_STARTED.swap(true, Ordering::AcqRel) {
        return;
    }
    #[cfg(windows)]
    {
        if std::thread::Builder::new()
            .name("gili-notif-watcher".to_string())
            .spawn(move || {
                win_impl::run_watcher(app);
            })
            .is_err()
        {
            WATCHER_STARTED.store(false, Ordering::Release);
        }
    }
    #[cfg(not(windows))]
    {
        let _ = app;
    }
}

/// Wakes the notification watcher immediately when the user grants/changes notification access.
pub fn notify_access_changed() {
    ACCESS_RECHECK_REQUESTED.store(true, Ordering::Release);
    #[cfg(windows)]
    {
        let raw = WAKE_EVENT_RAW.load(Ordering::Acquire);
        if raw != 0 {
            use windows::Win32::Foundation::HANDLE;
            use windows::Win32::System::Threading::SetEvent;
            let handle = HANDLE(raw as *mut std::ffi::c_void);
            unsafe {
                let _ = SetEvent(handle);
            }
        }
    }
}

/// Removes a single Windows Action Center notification by its WinRT notification ID.
pub fn dismiss_windows_notification(win_id: u32) {
    if win_id == 0 {
        return;
    }
    #[cfg(windows)]
    {
        let _ = std::thread::Builder::new()
            .name("gili-notif-dismiss".to_string())
            .spawn(move || {
                win_impl::remove_notification_by_id(win_id);
            });
    }
    #[cfg(not(windows))]
    {
        let _ = win_id;
    }
}

/// Clears all notifications from Windows Action Center when user invokes Clear All.
pub fn clear_all_windows_notifications() {
    #[cfg(windows)]
    {
        let _ = std::thread::Builder::new()
            .name("gili-notif-clear".to_string())
            .spawn(|| {
                win_impl::clear_all_notifications();
            });
    }
}

#[cfg(windows)]
mod win_impl {
    use super::*;
    use std::fs::OpenOptions;
    use std::io::Read;
    use std::os::windows::fs::OpenOptionsExt;
    use std::path::{Path, PathBuf};
    use std::sync::{Arc, Mutex};
    use tauri::Emitter;
    use windows::core::{HSTRING, PCWSTR};
    use windows::Foundation::TypedEventHandler;
    use windows::UI::Notifications::Management::{
        UserNotificationListener, UserNotificationListenerAccessStatus,
    };
    use windows::UI::Notifications::{
        NotificationBinding, NotificationKinds, UserNotification, UserNotificationChangedEventArgs,
        UserNotificationChangedKind,
    };
    use windows::Win32::Foundation::{CloseHandle, HANDLE, WAIT_OBJECT_0, WAIT_TIMEOUT};
    use windows::Win32::System::Com::COINIT_MULTITHREADED;
    use windows::Win32::System::Threading::{
        CreateEventW, SetEvent, WaitForMultipleObjects, WaitForSingleObject, INFINITE,
    };

    // WNF_SHEL_NOTIFICATIONS: published by Windows Shell / WpnUserService whenever
    // Action Center notifications are added, replaced, or removed.
    const WNF_SHEL_NOTIFICATIONS: u64 = 0x0D83063EA3BC1035;
    const FILE_SHARE_ALL: u32 = 0x1 | 0x2 | 0x4;

    type WnfUserCallback = unsafe extern "system" fn(
        state_name: u64,
        change_stamp: u32,
        type_id: *const std::ffi::c_void,
        callback_context: *mut std::ffi::c_void,
        buffer: *const std::ffi::c_void,
        length: u32,
    ) -> i32;

    #[link(name = "ntdll")]
    extern "system" {
        fn NtQueryWnfStateData(
            state_name: *const u64,
            type_id: *const std::ffi::c_void,
            explicit_scope: *const std::ffi::c_void,
            change_stamp: *mut u32,
            buffer: *mut u8,
            buffer_size: *mut u32,
        ) -> i32;

        fn RtlSubscribeWnfStateChangeNotification(
            subscription: *mut *mut std::ffi::c_void,
            state_name: u64,
            change_stamp: u32,
            callback: WnfUserCallback,
            callback_context: *mut std::ffi::c_void,
            type_id: *const std::ffi::c_void,
            serialization_group: u32,
            unknown: u32,
        ) -> i32;

        fn RtlUnsubscribeWnfNotificationWaitForCompletion(
            subscription: *mut std::ffi::c_void,
        ) -> i32;
    }

    unsafe extern "system" fn wnf_notif_callback(
        _state_name: u64,
        change_stamp: u32,
        _type_id: *const std::ffi::c_void,
        _callback_context: *mut std::ffi::c_void,
        _buffer: *const std::ffi::c_void,
        _length: u32,
    ) -> i32 {
        let prev = WNF_LAST_STAMP.swap(change_stamp, Ordering::AcqRel);
        if prev != change_stamp {
            let raw = WNF_EVENT_RAW.load(Ordering::Acquire);
            if raw != 0 {
                let _ = SetEvent(HANDLE(raw as *mut std::ffi::c_void));
            }
        }
        0
    }

    struct HandleGuard(HANDLE);
    impl Drop for HandleGuard {
        fn drop(&mut self) {
            if !self.0.is_invalid() && !self.0.0.is_null() {
                unsafe {
                    let _ = CloseHandle(self.0);
                }
            }
        }
    }

    struct WnfSubscription {
        handle: *mut std::ffi::c_void,
    }

    impl WnfSubscription {
        fn subscribe(wnf_event: HANDLE) -> Option<Self> {
            let mut initial_stamp: u32 = 0;
            let mut buf = [0u8; 16];
            let mut buf_size = buf.len() as u32;
            let query_status = unsafe {
                NtQueryWnfStateData(
                    &WNF_SHEL_NOTIFICATIONS,
                    std::ptr::null(),
                    std::ptr::null(),
                    &mut initial_stamp,
                    buf.as_mut_ptr(),
                    &mut buf_size,
                )
            };
            let seed_stamp = if query_status == 0 { initial_stamp } else { 0 };
            WNF_LAST_STAMP.store(seed_stamp, Ordering::Release);
            WNF_EVENT_RAW.store(wnf_event.0 as isize, Ordering::Release);

            let mut sub: *mut std::ffi::c_void = std::ptr::null_mut();
            let status = unsafe {
                RtlSubscribeWnfStateChangeNotification(
                    &mut sub,
                    WNF_SHEL_NOTIFICATIONS,
                    seed_stamp,
                    wnf_notif_callback,
                    std::ptr::null_mut(),
                    std::ptr::null(),
                    0,
                    0,
                )
            };
            if status == 0 && !sub.is_null() {
                Some(Self { handle: sub })
            } else {
                WNF_EVENT_RAW.store(0, Ordering::Release);
                None
            }
        }
    }

    impl Drop for WnfSubscription {
        fn drop(&mut self) {
            // Clear the event handle BEFORE unsubscribing so no new callback can signal it,
            // then wait synchronously for any in-flight callback to finish before CloseHandle.
            WNF_EVENT_RAW.store(0, Ordering::Release);
            if !self.handle.is_null() {
                unsafe {
                    let _ = RtlUnsubscribeWnfNotificationWaitForCompletion(self.handle);
                }
            }
        }
    }

    fn collect_binding_text(binding: &NotificationBinding, lines: &mut Vec<String>) {
        if let Ok(elements) = binding.GetTextElements() {
            if let Ok(count) = elements.Size() {
                lines.reserve(count as usize);
                for i in 0..count {
                    if let Ok(elem) = elements.GetAt(i) {
                        lines.push(elem.Text().unwrap_or_default().to_string());
                    }
                }
            }
        }
    }

    fn extract_payload(notif: &UserNotification) -> RealNotifPayload {
        let app_name = notif
            .AppInfo()
            .and_then(|i| i.DisplayInfo())
            .and_then(|i| i.DisplayName())
            .map(|s| s.to_string())
            .unwrap_or_default();
        let aumid = notif
            .AppInfo()
            .and_then(|i| i.AppUserModelId())
            .map(|s| s.to_string())
            .unwrap_or_default();

        let mut lines = Vec::new();
        if let Ok(notification) = notif.Notification() {
            if let Ok(visual) = notification.Visual() {
                if let Ok(binding) = visual.GetBinding(&HSTRING::from("ToastGeneric")) {
                    collect_binding_text(&binding, &mut lines);
                }
                // Fallback for legacy toast templates (ToastText01/02, etc.)
                if lines.is_empty() {
                    if let Ok(bindings) = visual.Bindings() {
                        if let Ok(count) = bindings.Size() {
                            for i in 0..count {
                                if let Ok(binding) = bindings.GetAt(i) {
                                    collect_binding_text(&binding, &mut lines);
                                    if !lines.is_empty() {
                                        break;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        let (title, body) = assemble_toast_text(&lines);
        let windows_id = notif.Id().ok();
        RealNotifPayload {
            app_name,
            title,
            body,
            aumid,
            windows_id,
        }
    }

    pub(super) fn remove_notification_by_id(win_id: u32) {
        let _com = crate::ComGuard::init(COINIT_MULTITHREADED);
        if let Ok(listener) = UserNotificationListener::Current() {
            if let Ok(UserNotificationListenerAccessStatus::Allowed) = listener.GetAccessStatus() {
                let _ = listener.RemoveNotification(win_id);
            }
        }
    }

    pub(super) fn clear_all_notifications() {
        let _com = crate::ComGuard::init(COINIT_MULTITHREADED);
        if let Ok(listener) = UserNotificationListener::Current() {
            if let Ok(UserNotificationListenerAccessStatus::Allowed) = listener.GetAccessStatus() {
                let _ = listener.ClearNotifications();
            }
        }
    }

    fn emit_real_notif(app: &tauri::AppHandle, payload: RealNotifPayload) {
        let low_app = payload.app_name.trim().to_ascii_lowercase();
        let low_aumid = payload.aumid.trim().to_ascii_lowercase();
        if low_app == "gili"
            || low_aumid.contains("com.faiz.notch")
            || low_app.contains("snipping tool")
            || low_app.contains("snip & sketch")
            || low_aumid.contains("screensketch")
            || crate::taskbar_sidecar_flyouts::is_notif_app_muted(&payload.app_name)
        {
            return;
        }
        if !payload.aumid.is_empty() {
            crate::toast_banners::suppress_app_if_active(&payload.aumid);
        }
        let notif_id = crate::taskbar_sidecar_flyouts::record_live_notification(
            &payload.app_name,
            &payload.aumid,
            payload.windows_id,
            &payload.title,
            &payload.body,
        );
        crate::taskbar_sidecar_notch::push_live_notification_to_notch(
            &notif_id,
            &payload.app_name,
            &payload.aumid,
            payload.windows_id,
            &payload.title,
            &payload.body,
        );
        let _ = app.emit("real-notif", payload);
    }

    fn seed_existing_toasts(
        listener: &UserNotificationListener,
        tracker: &Arc<Mutex<SeenNotificationTracker>>,
    ) {
        let Ok(notifs) = listener
            .GetNotificationsAsync(NotificationKinds::Toast)
            .and_then(|op| op.get())
        else {
            return;
        };
        let mut current = HashSet::new();
        for notif in notifs {
            if let Ok(id) = notif.Id() {
                current.insert(id);
            }
        }
        if let Ok(mut guard) = tracker.lock() {
            guard.seed_ids(&current);
        }
    }

    fn sync_toasts_diff(
        app: &tauri::AppHandle,
        listener: &UserNotificationListener,
        tracker: &Arc<Mutex<SeenNotificationTracker>>,
    ) -> bool {
        let Ok(notifs) = listener
            .GetNotificationsAsync(NotificationKinds::Toast)
            .and_then(|op| op.get())
        else {
            return false;
        };
        let mut current_ids = HashSet::new();
        let mut payloads_by_id = Vec::new();
        for notif in notifs {
            if let Ok(id) = notif.Id() {
                current_ids.insert(id);
                payloads_by_id.push((id, extract_payload(&notif)));
            }
        }
        let newly_added: Vec<u32> = if let Ok(mut guard) = tracker.lock() {
            guard.sync_current(&current_ids)
        } else {
            return false;
        };
        if newly_added.is_empty() {
            return false;
        }
        let new_set: HashSet<u32> = newly_added.into_iter().collect();
        let mut emitted = false;
        for (id, payload) in payloads_by_id {
            if new_set.contains(&id) && is_meaningful_payload(&payload) {
                emit_real_notif(app, payload);
                emitted = true;
            }
        }
        emitted
    }

    fn wpn_shm_path() -> Option<PathBuf> {
        let local_app_data = std::env::var_os("LOCALAPPDATA")?;
        Some(
            PathBuf::from(local_app_data)
                .join("Microsoft")
                .join("Windows")
                .join("Notifications")
                .join("wpndatabase.db-shm"),
        )
    }

    fn read_wpn_shm_signature(path: &Path) -> Option<WpnShmSignature> {
        let mut file = OpenOptions::new()
            .read(true)
            .share_mode(FILE_SHARE_ALL)
            .open(path)
            .ok()?;
        let mut buf = [0u8; 48];
        let n = file.read(&mut buf).ok()?;
        WpnShmSignature::from_header_bytes(&buf[..n])
    }

    fn run_wnf_and_shm_watcher(
        app: &tauri::AppHandle,
        listener: &UserNotificationListener,
        tracker: &Arc<Mutex<SeenNotificationTracker>>,
        wake_event: HANDLE,
    ) {
        let wnf_event = unsafe { CreateEventW(None, false, false, PCWSTR::null()) }.ok();
        let _wnf_event_guard = wnf_event.map(HandleGuard);
        let wnf_sub = wnf_event.and_then(WnfSubscription::subscribe);
        let shm_path = wpn_shm_path();
        let mut last_shm_sig = shm_path.as_deref().and_then(read_wpn_shm_signature);
        let mut missing_shm_ticks: u32 = 0;

        loop {
            let wait_res = if let (Some(event_h), true) = (wnf_event, wnf_sub.is_some()) {
                let handles = [wake_event, event_h];
                unsafe { WaitForMultipleObjects(&handles, false, 2_000) }
            } else {
                let poll_ms = if shm_path.is_some() { 500 } else { 5_000 };
                unsafe { WaitForSingleObject(wake_event, poll_ms) }
            };

            if wait_res == WAIT_OBJECT_0 {
                if ACCESS_RECHECK_REQUESTED.swap(false, Ordering::AcqRel) {
                    if let Ok(status) = listener.GetAccessStatus() {
                        if status != UserNotificationListenerAccessStatus::Allowed {
                            return;
                        }
                    }
                }
                let _ = sync_toasts_diff(app, listener, tracker);
                last_shm_sig = shm_path.as_deref().and_then(read_wpn_shm_signature);
                missing_shm_ticks = 0;
                continue;
            }

            let wnf_triggered = wnf_sub.is_some() && wait_res.0 == WAIT_OBJECT_0.0 + 1;
            if wnf_triggered {
                // Brief coalesce delay so WpnUserService finishes committing toast XML.
                std::thread::sleep(Duration::from_millis(80));
                let found_new = sync_toasts_diff(app, listener, tracker);
                if !found_new {
                    // Single follow-up in case WNF signaled slightly before GetNotificationsAsync exposed the row.
                    let re_signaled = wnf_event
                        .map(|h| unsafe { WaitForSingleObject(h, 220) } == WAIT_OBJECT_0)
                        .unwrap_or(false);
                    if re_signaled {
                        std::thread::sleep(Duration::from_millis(60));
                    }
                    let _ = sync_toasts_diff(app, listener, tracker);
                }
                last_shm_sig = shm_path.as_deref().and_then(read_wpn_shm_signature);
                missing_shm_ticks = 0;
                continue;
            }

            if wait_res == WAIT_TIMEOUT {
                if let Some(ref path) = shm_path {
                    match read_wpn_shm_signature(path) {
                        Some(current_sig) => {
                            missing_shm_ticks = 0;
                            if Some(current_sig) != last_shm_sig {
                                std::thread::sleep(Duration::from_millis(80));
                                let _ = sync_toasts_diff(app, listener, tracker);
                                last_shm_sig = read_wpn_shm_signature(path);
                            }
                        }
                        None => {
                            last_shm_sig = None;
                            if wnf_sub.is_none() {
                                missing_shm_ticks = missing_shm_ticks.saturating_add(1);
                                if missing_shm_ticks >= 10 {
                                    missing_shm_ticks = 0;
                                    let _ = sync_toasts_diff(app, listener, tracker);
                                }
                            }
                        }
                    }
                } else if wnf_sub.is_none() {
                    let _ = sync_toasts_diff(app, listener, tracker);
                }
                continue;
            }

            std::thread::sleep(Duration::from_secs(2));
        }
    }

    pub(crate) fn run_watcher(app: tauri::AppHandle) {
        let _com = crate::ComGuard::init(COINIT_MULTITHREADED);

        let Ok(wake_event) = (unsafe { CreateEventW(None, false, false, PCWSTR::null()) }) else {
            WATCHER_STARTED.store(false, Ordering::Release);
            return;
        };
        let _wake_guard = HandleGuard(wake_event);
        WAKE_EVENT_RAW.store(wake_event.0 as isize, Ordering::Release);

        let Ok(listener) = UserNotificationListener::Current() else {
            WAKE_EVENT_RAW.store(0, Ordering::Release);
            WATCHER_STARTED.store(false, Ordering::Release);
            return;
        };

        let tracker = Arc::new(Mutex::new(SeenNotificationTracker::new()));

        loop {
            let mut allowed = listener
                .GetAccessStatus()
                .map(|s| s == UserNotificationListenerAccessStatus::Allowed)
                .unwrap_or(false);

            while !allowed {
                unsafe {
                    let _ = WaitForSingleObject(wake_event, 60_000);
                }
                let _ = ACCESS_RECHECK_REQUESTED.swap(false, Ordering::AcqRel);
                allowed = listener
                    .GetAccessStatus()
                    .map(|s| s == UserNotificationListenerAccessStatus::Allowed)
                    .unwrap_or(false);
            }

            let handler_app = app.clone();
            let handler_tracker = tracker.clone();
            let handler =
                TypedEventHandler::<UserNotificationListener, UserNotificationChangedEventArgs>::new(
                    move |sender, args| {
                        let Some(listener_ref) = sender.as_ref() else {
                            return Ok(());
                        };
                        let Some(args_ref) = args.as_ref() else {
                            return Ok(());
                        };
                        let Ok(id) = args_ref.UserNotificationId() else {
                            return Ok(());
                        };
                        match args_ref.ChangeKind() {
                            Ok(UserNotificationChangedKind::Removed) => {
                                if let Ok(mut guard) = handler_tracker.lock() {
                                    guard.record_removed(id);
                                }
                            }
                            Ok(UserNotificationChangedKind::Added) => {
                                let already_seen = handler_tracker
                                    .lock()
                                    .map(|guard| guard.contains(id))
                                    .unwrap_or(false);
                                if already_seen {
                                    return Ok(());
                                }
                                let Ok(notif) = listener_ref.GetNotification(id) else {
                                    return Ok(());
                                };
                                let payload = extract_payload(&notif);
                                let is_new = handler_tracker
                                    .lock()
                                    .map(|mut guard| guard.record_added(id))
                                    .unwrap_or(false);
                                if is_new && is_meaningful_payload(&payload) {
                                    emit_real_notif(&handler_app, payload);
                                }
                            }
                            _ => {}
                        }
                        Ok(())
                    },
                );

            // Register live WinRT event handler BEFORE seeding existing toasts when available.
            match listener.NotificationChanged(&handler) {
                Ok(token) => {
                    seed_existing_toasts(&listener, &tracker);
                    loop {
                        unsafe {
                            let _ = WaitForSingleObject(wake_event, INFINITE);
                        }
                        if ACCESS_RECHECK_REQUESTED.swap(false, Ordering::AcqRel) {
                            if let Ok(status) = listener.GetAccessStatus() {
                                if status != UserNotificationListenerAccessStatus::Allowed {
                                    let _ = listener.RemoveNotificationChanged(token);
                                    break;
                                }
                            }
                        }
                    }
                }
                Err(_) => {
                    seed_existing_toasts(&listener, &tracker);
                    run_wnf_and_shm_watcher(&app, &listener, &tracker, wake_event);
                }
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn assemble_toast_text_extracts_title_and_trims_body_lines() {
        let (title, body) = assemble_toast_text(&[
            "WhatsApp".to_string(),
            "  Budi  ".to_string(),
            "   ".to_string(),
            "Halo dunia".to_string(),
        ]);
        assert_eq!(title, "WhatsApp");
        assert_eq!(body, "Budi\nHalo dunia");
        assert_eq!(assemble_toast_text(&[]), (String::new(), String::new()));
    }

    #[test]
    fn is_meaningful_payload_filters_empty_or_whitespace_only_updates() {
        let empty = RealNotifPayload {
            app_name: "App".into(),
            title: "  ".into(),
            body: "\n\t ".into(),
            aumid: "app!id".into(),
            windows_id: None,
        };
        assert!(!is_meaningful_payload(&empty));

        let title_only = RealNotifPayload {
            title: "Pesan baru".into(),
            ..empty.clone()
        };
        assert!(is_meaningful_payload(&title_only));

        let body_only = RealNotifPayload {
            body: "Isi pesan".into(),
            ..empty
        };
        assert!(is_meaningful_payload(&body_only));
    }

    #[test]
    fn seen_tracker_deduplicates_removes_and_bounds_size() {
        let mut tracker = SeenNotificationTracker::new();
        assert!(tracker.record_added(10));
        assert!(!tracker.record_added(10));
        assert!(tracker.contains(10));

        tracker.record_removed(10);
        assert!(!tracker.contains(10));
        assert!(tracker.record_added(10));

        // seed_ids preserves concurrently observed live IDs instead of wiping them
        let seed: HashSet<u32> = [20, 21].into_iter().collect();
        tracker.seed_ids(&seed);
        assert!(tracker.contains(10));
        assert!(tracker.contains(20));
        assert!(tracker.contains(21));

        for i in 100..(100 + MAX_SEEN_IDS as u32 + 50) {
            tracker.record_added(i);
        }
        assert!(tracker.len() <= MAX_SEEN_IDS);

        let active: HashSet<u32> = [9999].into_iter().collect();
        let added = tracker.sync_current(&active);
        assert_eq!(added, vec![9999]);
        assert_eq!(tracker.len(), 1);
        assert!(tracker.contains(9999));
    }

    #[test]
    fn wpn_shm_signature_parses_sqlite_wal_index_header() {
        assert_eq!(WpnShmSignature::from_header_bytes(&[0u8; 39]), None);

        let mut header = [0u8; 48];
        header[8..12].copy_from_slice(&640u32.to_le_bytes());
        header[16..20].copy_from_slice(&38u32.to_le_bytes());
        header[24..28].copy_from_slice(&0x11223344u32.to_le_bytes());
        header[28..32].copy_from_slice(&0x55667788u32.to_le_bytes());
        header[32..36].copy_from_slice(&0xAABBCCDDu32.to_le_bytes());
        header[36..40].copy_from_slice(&0xEEFF0011u32.to_le_bytes());

        let sig1 = WpnShmSignature::from_header_bytes(&header).expect("valid 48-byte header");
        assert_eq!(sig1.i_change, 640);
        assert_eq!(sig1.mx_frame, 38);
        assert_eq!(sig1.frame_cksum1, 0x11223344);
        assert_eq!(sig1.frame_cksum2, 0x55667788);
        assert_eq!(sig1.salt1, 0xAABBCCDD);
        assert_eq!(sig1.salt2, 0xEEFF0011);

        // Mutating mx_frame or i_change produces a distinct signature
        header[8..12].copy_from_slice(&642u32.to_le_bytes());
        let sig2 = WpnShmSignature::from_header_bytes(&header).expect("updated header");
        assert_ne!(sig1, sig2);
    }
}
