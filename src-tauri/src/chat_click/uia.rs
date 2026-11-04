use serde::{Deserialize, Serialize};
use std::path::Path;
use std::sync::{mpsc, Arc, Condvar, Mutex, OnceLock};
use std::time::{Duration, Instant};

#[cfg(target_os = "windows")]
use windows::core::{implement, Interface, BSTR, VARIANT};
#[cfg(target_os = "windows")]
use windows::Win32::Foundation::CloseHandle;
#[cfg(target_os = "windows")]
use windows::Win32::System::Com::{
    CoCreateInstance, CoInitializeEx, CoUninitialize, CLSCTX_INPROC_SERVER,
    COINIT_MULTITHREADED, SAFEARRAY,
};
#[cfg(target_os = "windows")]
use windows::Win32::System::Threading::{
    OpenProcess, QueryFullProcessImageNameW, PROCESS_NAME_WIN32,
    PROCESS_QUERY_LIMITED_INFORMATION,
};
#[cfg(target_os = "windows")]
use windows::Win32::UI::Accessibility::{
    CUIAutomation, IUIAutomation, IUIAutomationCacheRequest, IUIAutomationCondition,
    IUIAutomationElement, IUIAutomationEventHandler, IUIAutomationEventHandler_Impl,
    IUIAutomationInvokePattern, IUIAutomationLegacyIAccessiblePattern,
    IUIAutomationStructureChangedEventHandler, IUIAutomationStructureChangedEventHandler_Impl,
    StructureChangeType, TreeScope_Children, TreeScope_Descendants, TreeScope_Element,
    TreeScope_Subtree, UIA_AutomationIdPropertyId, UIA_ClassNamePropertyId,
    UIA_ControlTypePropertyId, UIA_ExpandCollapsePatternId, UIA_InvokePatternId,
    UIA_IsOffscreenPropertyId, UIA_LegacyIAccessiblePatternId, UIA_ListItemControlTypeId,
    UIA_NamePropertyId, UIA_ProcessIdPropertyId, UIA_ScrollItemPatternId,
    UIA_SelectionItemPatternId, UIA_TogglePatternId, UIA_ValuePatternId, UIA_WindowPatternId,
    UIA_Window_WindowOpenedEventId, UIA_EVENT_ID,
};
#[cfg(target_os = "windows")]
use windows::Win32::UI::Input::KeyboardAndMouse::{
    SendInput, INPUT, INPUT_0, INPUT_KEYBOARD, KEYBDINPUT, KEYBD_EVENT_FLAGS, KEYEVENTF_KEYUP,
    VK_ESCAPE, VK_LWIN, VK_N,
};
#[cfg(target_os = "windows")]
use windows::Win32::UI::WindowsAndMessaging::{GetForegroundWindow, SetForegroundWindow};

use super::strip_invisible_marks;

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ActiveToastInvokeOutcome {
    pub invoked: bool,
    pub cache_hit: bool,
    pub duration_ms: u64,
    pub detail: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct DumpToastTreeResult {
    pub file_path: String,
    pub windows_found: usize,
    pub elements_dumped: usize,
    pub preview: String,
}

/// Extracts a normalized, lowercase snippet from the notification body for UIA text matching.
/// Never logs or persists the body text.
pub fn extract_body_snippet(body: &str) -> String {
    let first_line = body
        .lines()
        .map(strip_invisible_marks)
        .map(|l| l.trim().to_string())
        .find(|l| !l.is_empty())
        .unwrap_or_default();

    if first_line.is_empty() {
        return String::new();
    }

    // In group notifications, the first body line may be "Sender: message".
    // Keep the message portion if present so it matches even if Windows splits sender and body.
    let candidate = if let Some((_prefix, msg)) = first_line.split_once(": ") {
        let trimmed_msg = msg.trim();
        if trimmed_msg.chars().count() >= 3 {
            trimmed_msg
        } else {
            first_line.as_str()
        }
    } else {
        first_line.as_str()
    };

    candidate
        .chars()
        .take(32)
        .collect::<String>()
        .to_lowercase()
        .split_whitespace()
        .collect::<Vec<_>>()
        .join(" ")
}

/// Pure text matcher used by both Strategy 1 (Active Toast) and Strategy 2 (Notification Center).
/// Checks whether an aggregated notification text block matches the sender/title and body snippet.
pub fn matches_notification_text(
    candidate_text: &str,
    sender: &str,
    title: &str,
    body_snippet: &str,
    require_body: bool,
) -> bool {
    let hay = strip_invisible_marks(candidate_text)
        .to_lowercase()
        .split_whitespace()
        .collect::<Vec<_>>()
        .join(" ");
    if hay.is_empty() {
        return false;
    }

    let sender_needle = strip_invisible_marks(sender)
        .to_lowercase()
        .split_whitespace()
        .collect::<Vec<_>>()
        .join(" ");
    let title_needle = strip_invisible_marks(title)
        .to_lowercase()
        .split_whitespace()
        .collect::<Vec<_>>()
        .join(" ");

    let header_matched = (!sender_needle.is_empty() && hay.contains(&sender_needle))
        || (!title_needle.is_empty() && hay.contains(&title_needle));
    if !header_matched {
        return false;
    }

    if require_body && !body_snippet.is_empty() {
        return hay.contains(body_snippet);
    }

    true
}

/// Filters out secondary utility buttons inside a Toast or Notification Center item
/// (e.g. Dismiss, Clear, Close, Settings, Expand/Collapse) so we only invoke the notification card itself.
pub fn is_utility_button(auto_id: &str, name: &str, class_name: &str) -> bool {
    let a = auto_id.to_lowercase();
    let n = name.to_lowercase();
    let c = class_name.to_lowercase();

    let blocked_ids = [
        "dismiss",
        "close",
        "clear",
        "settings",
        "snooze",
        "expand",
        "collapse",
        "more",
        "verb",
        "inline",
        "header",
        "group",
    ];
    if blocked_ids.iter().any(|tok| a.contains(tok)) {
        return true;
    }

    let blocked_names = [
        "dismiss",
        "close",
        "clear all",
        "clear",
        "hapus",
        "tutup",
        "abaikan",
        "pengaturan",
        "settings",
        "snooze",
        "tunda",
        "see more",
        "lihat selengkapnya",
        "expand",
        "collapse",
    ];
    if blocked_names.iter().any(|tok| n == *tok || n.starts_with(tok)) {
        return true;
    }

    c.contains("AppBarButton") || c.contains("appbarbutton")
}

/// Determines whether a UIA element `Name` is a standard Windows shell / control label
/// rather than user/notification content.
pub fn is_standard_uia_name(name: &str) -> bool {
    let trimmed = strip_invisible_marks(name).trim().to_lowercase();
    if trimmed.is_empty() {
        return true;
    }

    const STANDARD_NAMES: &[&str] = &[
        "new notification",
        "notifikasi baru",
        "pemberitahuan baru",
        "notification",
        "notifications",
        "notifikasi",
        "pemberitahuan",
        "notification center",
        "pusat notifikasi",
        "action center",
        "pusat tindakan",
        "control center",
        "quick settings",
        "pengaturan cepat",
        "dismiss",
        "close",
        "clear all",
        "clear all notifications",
        "clear",
        "hapus",
        "hapus semua",
        "tutup",
        "abaikan",
        "settings",
        "all settings",
        "notification settings",
        "pengaturan",
        "snooze",
        "tunda",
        "expand",
        "collapse",
        "see more",
        "lihat selengkapnya",
        "focus",
        "fokus",
        "do not disturb",
        "jangan ganggu",
        "send",
        "kirim",
        "reply",
        "balas",
        "whatsapp",
        "whatsapp desktop",
        "telegram",
        "telegram desktop",
        "discord",
        "slack",
        "gili",
        "desktop",
        "shellexperiencehost",
        "windows.ui.input.inputsite.injection.inputsite",
    ];

    STANDARD_NAMES.contains(&trimmed.as_str())
}

/// Censors non-standard UIA element names by replacing them with `<redacted:len=N>`
/// so message content and sender names are never written to disk in `dump_toast_tree`.
pub fn censor_uia_name(name: &str) -> String {
    let trimmed = name.trim();
    if trimmed.is_empty() {
        return String::new();
    }
    if is_standard_uia_name(trimmed) {
        return trimmed.to_string();
    }
    format!("<redacted:len={}>", trimmed.chars().count())
}

// ============================================================================
// Background Toast Pre-Caching Worker (Part C.1)
// ============================================================================

#[cfg(target_os = "windows")]
enum UiaWorkerCmd {
    Prefetch {
        sender: String,
        title: String,
        body_snippet: String,
        received_at: Instant,
    },
    InvokeCached {
        sender: String,
        title: String,
        body_snippet: String,
        reply_tx: mpsc::Sender<ActiveToastInvokeOutcome>,
    },
}

#[cfg(target_os = "windows")]
struct CachedToastEntry {
    sender: String,
    title: String,
    body_snippet: String,
    element: IUIAutomationElement,
    invoke_pattern: Option<IUIAutomationInvokePattern>,
    legacy_pattern: Option<IUIAutomationLegacyIAccessiblePattern>,
    cached_at: Instant,
}

#[cfg(target_os = "windows")]
static UIA_WORKER_TX: OnceLock<Mutex<mpsc::Sender<UiaWorkerCmd>>> = OnceLock::new();

#[cfg(target_os = "windows")]
fn get_uia_worker_tx() -> Option<mpsc::Sender<UiaWorkerCmd>> {
    let mtx = UIA_WORKER_TX.get_or_init(|| {
        let (tx, rx) = mpsc::channel::<UiaWorkerCmd>();
        std::thread::Builder::new()
            .name("gili-uia-toast-cache".to_string())
            .spawn(move || uia_worker_loop(rx))
            .ok();
        Mutex::new(tx)
    });
    mtx.lock().ok().map(|g| g.clone())
}

/// Called by the notification listener in `lib.rs` immediately when a chat notification arrives.
/// Spawns/queues a background search for the toast element and caches its `IUIAutomationElement` + `InvokePattern`.
pub fn prefetch_active_toast(sender: String, title: String, body_snippet: String) {
    #[cfg(target_os = "windows")]
    {
        if sender.trim().is_empty() && title.trim().is_empty() {
            return;
        }
        if let Some(tx) = get_uia_worker_tx() {
            let _ = tx.send(UiaWorkerCmd::Prefetch {
                sender,
                title,
                body_snippet,
                received_at: Instant::now(),
            });
        }
    }
    #[cfg(not(target_os = "windows"))]
    {
        let _ = (sender, title, body_snippet);
    }
}

#[cfg(target_os = "windows")]
fn uia_worker_loop(rx: mpsc::Receiver<UiaWorkerCmd>) {
    unsafe {
        let _ = CoInitializeEx(None, COINIT_MULTITHREADED);
        let Ok(automation): Result<IUIAutomation, _> =
            CoCreateInstance(&CUIAutomation, None, CLSCTX_INPROC_SERVER)
        else {
            CoUninitialize();
            return;
        };

        let Ok(true_cond) = automation.CreateTrueCondition() else {
            CoUninitialize();
            return;
        };

        let Some(subtree_cache_req) = create_subtree_cache_request(&automation) else {
            CoUninitialize();
            return;
        };
        let card_cond = create_card_property_condition(&automation);

        let mut cache: Vec<CachedToastEntry> = Vec::new();
        let mut last_prefetch_meta: Option<(String, String, String, Instant)> = None;

        while let Ok(cmd) = rx.recv() {
            // Prune entries older than 12 seconds
            cache.retain(|e| e.cached_at.elapsed() < Duration::from_secs(12));

            match cmd {
                UiaWorkerCmd::Prefetch {
                    sender,
                    title,
                    body_snippet,
                    received_at,
                } => {
                    last_prefetch_meta = Some((
                        sender.clone(),
                        title.clone(),
                        body_snippet.clone(),
                        received_at,
                    ));

                    // Poll every 25ms up to 550ms as the Windows toast banner animates in.
                    let deadline = Instant::now() + Duration::from_millis(550);
                    while Instant::now() < deadline {
                        if let Some((el, inv, leg)) = find_active_toast_invokable_cached(
                            &automation,
                            &true_cond,
                            card_cond.as_ref(),
                            &subtree_cache_req,
                            &sender,
                            &title,
                            &body_snippet,
                        ) {
                            cache.retain(|e| {
                                !matches_notification_text(
                                    &format!("{} {}", e.sender, e.body_snippet),
                                    &sender,
                                    &title,
                                    &body_snippet,
                                    false,
                                )
                            });
                            cache.push(CachedToastEntry {
                                sender: sender.clone(),
                                title: title.clone(),
                                body_snippet: body_snippet.clone(),
                                element: el,
                                invoke_pattern: inv,
                                legacy_pattern: leg,
                                cached_at: Instant::now(),
                            });
                            break;
                        }
                        std::thread::sleep(Duration::from_millis(25));
                    }
                }
                UiaWorkerCmd::InvokeCached {
                    sender,
                    title,
                    body_snippet,
                    reply_tx,
                } => {
                    let start = Instant::now();
                    let mut invoked = false;
                    let mut cache_hit = false;
                    let mut detail = String::from("cache_miss");

                    // Search newest cached entries first
                    let mut matched_idx = None;
                    for (idx, entry) in cache.iter().enumerate().rev() {
                        let same_target = matches_notification_text(
                            &format!("{} {} {}", entry.sender, entry.title, entry.body_snippet),
                            &sender,
                            &title,
                            &body_snippet,
                            !body_snippet.is_empty() && !entry.body_snippet.is_empty(),
                        ) || matches_notification_text(
                            &format!("{} {}", entry.sender, entry.title),
                            &sender,
                            &title,
                            &body_snippet,
                            false,
                        );
                        if same_target {
                            matched_idx = Some(idx);
                            break;
                        }
                    }

                    if let Some(idx) = matched_idx {
                        let entry = cache.remove(idx);
                        cache_hit = true;
                        // Verify element is still live and on-screen, then invoke directly from cached pattern
                        let is_offscreen = entry
                            .element
                            .CurrentIsOffscreen()
                            .map(|b| b.as_bool())
                            .unwrap_or(true);

                        if !is_offscreen {
                            if let Some(ref inv) = entry.invoke_pattern {
                                if inv.Invoke().is_ok() {
                                    invoked = true;
                                    detail = String::from("invoked_from_cached_pattern");
                                }
                            }
                            if !invoked {
                                if let Some(ref leg) = entry.legacy_pattern {
                                    if leg.DoDefaultAction().is_ok() {
                                        invoked = true;
                                        detail = String::from("invoked_from_cached_legacy_pattern");
                                    }
                                }
                            }
                            if !invoked && invoke_single_element(&entry.element) {
                                invoked = true;
                                detail = String::from("invoked_from_cached_element");
                            }
                        } else {
                            detail = String::from("cached_element_offscreen_or_closed");
                        }
                    } else {
                        // If notification arrived very recently (< 700ms) or toast is currently visible on screen,
                        // do a single fast CacheRequest lookup (< 120ms) before declaring cache invalid.
                        let recently_prefetched = last_prefetch_meta
                            .as_ref()
                            .map(|(_, _, _, t)| t.elapsed() < Duration::from_millis(1200))
                            .unwrap_or(false);

                        if let Some((el, inv, leg)) = find_active_toast_invokable_cached(
                            &automation,
                            &true_cond,
                            card_cond.as_ref(),
                            &subtree_cache_req,
                            &sender,
                            &title,
                            &body_snippet,
                        ) {
                            if let Some(inv_pat) = inv {
                                if inv_pat.Invoke().is_ok() {
                                    invoked = true;
                                    detail = if recently_prefetched {
                                        String::from("invoked_live_during_prefetch")
                                    } else {
                                        String::from("invoked_live_fast_cache_scan")
                                    };
                                }
                            }
                            if !invoked {
                                if let Some(leg_pat) = leg {
                                    if leg_pat.DoDefaultAction().is_ok() {
                                        invoked = true;
                                        detail = String::from("invoked_live_legacy_pattern");
                                    }
                                }
                            }
                            if !invoked && invoke_single_element(&el) {
                                invoked = true;
                                detail = String::from("invoked_live_element");
                            }
                        }
                    }

                    let _ = reply_tx.send(ActiveToastInvokeOutcome {
                        invoked,
                        cache_hit,
                        duration_ms: start.elapsed().as_millis() as u64,
                        detail,
                    });
                }
            }
        }

        CoUninitialize();
    }
}

/// Strategy 1: Invokes active toast from the background cache (or fast CacheRequest check).
/// Target latency: < 300 ms (typically 1-15 ms on cache hit).
#[cfg(target_os = "windows")]
pub fn try_invoke_active_toast_detailed(
    sender: &str,
    title: &str,
    body_snippet_or_body: &str,
) -> ActiveToastInvokeOutcome {
    let start = Instant::now();
    let body_snippet = extract_body_snippet(body_snippet_or_body);

    if sender.trim().is_empty() && title.trim().is_empty() {
        return ActiveToastInvokeOutcome {
            invoked: false,
            cache_hit: false,
            duration_ms: 0,
            detail: "empty_sender_and_title".to_string(),
        };
    }

    if let Some(tx) = get_uia_worker_tx() {
        let (reply_tx, reply_rx) = mpsc::channel();
        if tx
            .send(UiaWorkerCmd::InvokeCached {
                sender: sender.to_string(),
                title: title.to_string(),
                body_snippet: body_snippet.clone(),
                reply_tx,
            })
            .is_ok()
        {
            if let Ok(outcome) = reply_rx.recv_timeout(Duration::from_millis(260)) {
                return outcome;
            }
        }
    }

    ActiveToastInvokeOutcome {
        invoked: false,
        cache_hit: false,
        duration_ms: start.elapsed().as_millis() as u64,
        detail: "worker_timeout".to_string(),
    }
}

#[cfg(not(target_os = "windows"))]
pub fn try_invoke_active_toast_detailed(
    _sender: &str,
    _title: &str,
    _body_snippet_or_body: &str,
) -> ActiveToastInvokeOutcome {
    ActiveToastInvokeOutcome {
        invoked: false,
        cache_hit: false,
        duration_ms: 0,
        detail: "unsupported_os".to_string(),
    }
}

pub fn try_invoke_active_toast(sender: &str, title: &str, body: &str) -> bool {
    try_invoke_active_toast_detailed(sender, title, body).invoked
}

// ============================================================================
// Strategy 2: Fast Notification Center (Win+N) with Event Wait + CacheRequest
// ============================================================================

#[cfg(target_os = "windows")]
#[implement(IUIAutomationEventHandler, IUIAutomationStructureChangedEventHandler)]
struct UiaWakeupHandler {
    signal: Arc<(Mutex<bool>, Condvar)>,
}

#[cfg(target_os = "windows")]
impl IUIAutomationEventHandler_Impl for UiaWakeupHandler_Impl {
    fn HandleAutomationEvent(
        &self,
        _sender: Option<&IUIAutomationElement>,
        _eventid: UIA_EVENT_ID,
    ) -> windows::core::Result<()> {
        if let Ok(mut guard) = self.signal.0.lock() {
            *guard = true;
            self.signal.1.notify_all();
        }
        Ok(())
    }
}

#[cfg(target_os = "windows")]
impl IUIAutomationStructureChangedEventHandler_Impl for UiaWakeupHandler_Impl {
    fn HandleStructureChangedEvent(
        &self,
        _sender: Option<&IUIAutomationElement>,
        _changetype: StructureChangeType,
        _runtimeid: *const SAFEARRAY,
    ) -> windows::core::Result<()> {
        if let Ok(mut guard) = self.signal.0.lock() {
            *guard = true;
            self.signal.1.notify_all();
        }
        Ok(())
    }
}

/// Strategy 2: Notification Center (`Win+N`) via Windows UI Automation.
/// Waits for `WindowOpened` / `StructureChanged` events (with max 25 ms condvar timeout <= 30 ms),
/// uses `FindFirstBuildCache` / `FindAllBuildCache` with property conditions and `CacheRequest`.
/// Total timeout: strictly 1.5 seconds (1500 ms).
#[cfg(target_os = "windows")]
pub fn try_invoke_notification_center(sender: &str, title: &str, body: &str) -> bool {
    if sender.trim().is_empty() && title.trim().is_empty() {
        return false;
    }

    let start = Instant::now();
    let total_deadline = start + Duration::from_millis(1500);
    let panel_appear_deadline = start + Duration::from_millis(1150);
    let body_snippet = extract_body_snippet(body);

    unsafe {
        let prev_fg_hwnd = GetForegroundWindow();
        let _ = CoInitializeEx(None, COINIT_MULTITHREADED);

        let invoked = (|| -> bool {
            let Ok(automation): Result<IUIAutomation, _> =
                CoCreateInstance(&CUIAutomation, None, CLSCTX_INPROC_SERVER)
            else {
                return false;
            };
            let Ok(root) = automation.GetRootElement() else {
                return false;
            };
            let Ok(true_cond) = automation.CreateTrueCondition() else {
                return false;
            };
            let Some(subtree_cache_req) = create_subtree_cache_request(&automation) else {
                return false;
            };
            let Some(shallow_cache_req) = create_shallow_cache_request(&automation) else {
                return false;
            };
            let host_window_cond = create_host_window_property_condition(&automation)
                .unwrap_or_else(|| true_cond.clone());
            let card_cond = create_card_property_condition(&automation);

            // Set up UIA event signal for WindowOpened & StructureChanged
            let signal = Arc::new((Mutex::new(false), Condvar::new()));
            let handler_obj = UiaWakeupHandler {
                signal: signal.clone(),
            };
            let event_handler: IUIAutomationEventHandler = handler_obj.into();
            let struct_handler: IUIAutomationStructureChangedEventHandler =
                event_handler.cast().unwrap();

            // Register WindowOpened event handler on root
            let _ = automation.AddAutomationEventHandler(
                UIA_Window_WindowOpenedEventId,
                &root,
                TreeScope_Children,
                None,
                &event_handler,
            );

            // Send Win+N to open Notification Center
            send_win_n_shortcut();

            let mut structure_hooked_window: Option<IUIAutomationElement> = None;
            let mut success = false;

            while Instant::now() < panel_appear_deadline {
                // Wait on WindowOpened / StructureChanged signal with max 25ms timeout (<= 30ms requirement)
                if let Ok(guard) = signal.0.lock() {
                    if !*guard {
                        let _ = signal.1.wait_timeout(guard, Duration::from_millis(25));
                    }
                }
                if let Ok(mut guard) = signal.0.lock() {
                    *guard = false;
                }

                let Some(nc_window) = find_notification_center_window_cached(
                    &root,
                    &host_window_cond,
                    &shallow_cache_req,
                ) else {
                    continue;
                };

                // Attach StructureChanged handler to the Notification Center window once found
                if structure_hooked_window.is_none() {
                    let _ = automation.AddStructureChangedEventHandler(
                        &nc_window,
                        TreeScope_Subtree,
                        None,
                        &struct_handler,
                    );
                    structure_hooked_window = Some(nc_window.clone());
                }

                if let Some((el, inv, leg)) = find_matching_invokable_in_window_cached(
                    &nc_window,
                    &true_cond,
                    card_cond.as_ref(),
                    &subtree_cache_req,
                    sender,
                    title,
                    &body_snippet,
                    total_deadline,
                ) {
                    if invoke_resolved_target(&el, inv, leg) {
                        success = true;
                        break;
                    }
                }
            }

            // Clean up UIA event handlers
            let _ = automation.RemoveAutomationEventHandler(
                UIA_Window_WindowOpenedEventId,
                &root,
                &event_handler,
            );
            if let Some(ref hooked_win) = structure_hooked_window {
                let _ =
                    automation.RemoveStructureChangedEventHandler(hooked_win, &struct_handler);
            }

            if success {
                // Brief pause for Windows to dispatch toast activation, then close panel if still open
                std::thread::sleep(Duration::from_millis(65));
                if find_notification_center_window_cached(
                    &root,
                    &host_window_cond,
                    &shallow_cache_req,
                )
                .is_some()
                {
                    send_escape_key();
                }
                return true;
            }

            // Not found: close Notification Center immediately and restore previous foreground window
            if find_notification_center_window_cached(&root, &host_window_cond, &shallow_cache_req)
                .is_some()
            {
                send_escape_key();
                std::thread::sleep(Duration::from_millis(35));
            }
            if !prev_fg_hwnd.0.is_null() {
                let _ = SetForegroundWindow(prev_fg_hwnd);
            }
            false
        })();

        CoUninitialize();
        invoked
    }
}

#[cfg(not(target_os = "windows"))]
pub fn try_invoke_notification_center(_sender: &str, _title: &str, _body: &str) -> bool {
    false
}

// ============================================================================
// UIA CacheRequest & PropertyCondition Builders
// ============================================================================

#[cfg(target_os = "windows")]
unsafe fn create_shallow_cache_request(
    automation: &IUIAutomation,
) -> Option<IUIAutomationCacheRequest> {
    let req = automation.CreateCacheRequest().ok()?;
    let _ = req.AddProperty(UIA_NamePropertyId);
    let _ = req.AddProperty(UIA_ClassNamePropertyId);
    let _ = req.AddProperty(UIA_AutomationIdPropertyId);
    let _ = req.AddProperty(UIA_ControlTypePropertyId);
    let _ = req.AddProperty(UIA_ProcessIdPropertyId);
    let _ = req.AddProperty(UIA_IsOffscreenPropertyId);
    let _ = req.AddPattern(UIA_InvokePatternId);
    let _ = req.AddPattern(UIA_LegacyIAccessiblePatternId);
    let _ = req.SetTreeScope(TreeScope_Element);
    Some(req)
}

#[cfg(target_os = "windows")]
unsafe fn create_subtree_cache_request(
    automation: &IUIAutomation,
) -> Option<IUIAutomationCacheRequest> {
    let req = automation.CreateCacheRequest().ok()?;
    let _ = req.AddProperty(UIA_NamePropertyId);
    let _ = req.AddProperty(UIA_ClassNamePropertyId);
    let _ = req.AddProperty(UIA_AutomationIdPropertyId);
    let _ = req.AddProperty(UIA_ControlTypePropertyId);
    let _ = req.AddProperty(UIA_ProcessIdPropertyId);
    let _ = req.AddProperty(UIA_IsOffscreenPropertyId);
    let _ = req.AddPattern(UIA_InvokePatternId);
    let _ = req.AddPattern(UIA_LegacyIAccessiblePatternId);
    let _ = req.SetTreeScope(TreeScope_Subtree);
    Some(req)
}

#[cfg(target_os = "windows")]
unsafe fn create_host_window_property_condition(
    automation: &IUIAutomation,
) -> Option<IUIAutomationCondition> {
    let c1 = automation
        .CreatePropertyCondition(
            UIA_ClassNamePropertyId,
            &VARIANT::from("Windows.UI.Core.CoreWindow"),
        )
        .ok()?;
    let c2 = automation
        .CreatePropertyCondition(
            UIA_ClassNamePropertyId,
            &VARIANT::from("XamlExplorerHostIslandWindow"),
        )
        .ok()?;
    automation.CreateOrCondition(&c1, &c2).ok()
}

#[cfg(target_os = "windows")]
unsafe fn create_card_property_condition(
    automation: &IUIAutomation,
) -> Option<IUIAutomationCondition> {
    let mut conds: Vec<Option<IUIAutomationCondition>> = Vec::new();

    if let Ok(c) = automation.CreatePropertyCondition(
        UIA_ControlTypePropertyId,
        &VARIANT::from(UIA_ListItemControlTypeId.0),
    ) {
        conds.push(Some(c));
    }

    for class_name in [
        "FlexibleToastView",
        "ToastContentView",
        "NormalToastView",
        "FlexibleItemView",
        "ListViewItem",
    ] {
        if let Ok(c) =
            automation.CreatePropertyCondition(UIA_ClassNamePropertyId, &VARIANT::from(class_name))
        {
            conds.push(Some(c));
        }
    }

    for auto_id in ["ToastRoot", "ToastButton", "ContentRoot", "ToastCenter"] {
        if let Ok(c) =
            automation.CreatePropertyCondition(UIA_AutomationIdPropertyId, &VARIANT::from(auto_id))
        {
            conds.push(Some(c));
        }
    }

    if conds.is_empty() {
        return None;
    }
    automation.CreateOrConditionFromNativeArray(&conds).ok()
}

#[cfg(target_os = "windows")]
unsafe fn find_active_toast_invokable_cached(
    automation: &IUIAutomation,
    true_cond: &IUIAutomationCondition,
    card_cond: Option<&IUIAutomationCondition>,
    subtree_cache_req: &IUIAutomationCacheRequest,
    sender: &str,
    title: &str,
    body_snippet: &str,
) -> Option<(
    IUIAutomationElement,
    Option<IUIAutomationInvokePattern>,
    Option<IUIAutomationLegacyIAccessiblePattern>,
)> {
    let root = automation.GetRootElement().ok()?;
    let shallow_req = create_shallow_cache_request(automation)?;
    let host_cond =
        create_host_window_property_condition(automation).unwrap_or_else(|| true_cond.clone());

    let children = root
        .FindAllBuildCache(TreeScope_Children, &host_cond, &shallow_req)
        .ok()?;
    let count = children.Length().ok()?;
    let deadline = Instant::now() + Duration::from_millis(220);

    for i in 0..count {
        if Instant::now() >= deadline {
            break;
        }
        let Ok(win_el) = children.GetElement(i) else {
            continue;
        };
        let class_name = win_el
            .CachedClassName()
            .or_else(|_| win_el.CurrentClassName())
            .unwrap_or_else(|_| BSTR::default())
            .to_string();
        let win_name = win_el
            .CachedName()
            .or_else(|_| win_el.CurrentName())
            .unwrap_or_else(|_| BSTR::default())
            .to_string()
            .to_lowercase();

        let is_candidate_toast_host = (class_name.contains("CoreWindow")
            || class_name.contains("XamlExplorerHostIslandWindow"))
            && (win_name.contains("new notification")
                || win_name.contains("notifikasi baru")
                || win_name.contains("pemberitahuan baru")
                || win_name.contains("notification")
                || win_name.contains("notifikasi")
                || win_name.contains("toast"))
            && !win_name.contains("notification center")
            && !win_name.contains("pusat notifikasi")
            && !win_name.contains("action center");

        if !is_candidate_toast_host {
            continue;
        }

        if let Some(found) = find_matching_invokable_in_window_cached(
            &win_el,
            true_cond,
            card_cond,
            subtree_cache_req,
            sender,
            title,
            body_snippet,
            deadline,
        ) {
            return Some(found);
        }
    }

    None
}

#[cfg(target_os = "windows")]
unsafe fn find_notification_center_window_cached(
    root: &IUIAutomationElement,
    host_window_cond: &IUIAutomationCondition,
    shallow_cache_req: &IUIAutomationCacheRequest,
) -> Option<IUIAutomationElement> {
    let children = root
        .FindAllBuildCache(TreeScope_Children, host_window_cond, shallow_cache_req)
        .ok()?;
    let count = children.Length().ok()?;

    for i in 0..count {
        let Ok(win_el) = children.GetElement(i) else {
            continue;
        };
        let is_offscreen = win_el
            .CachedIsOffscreen()
            .or_else(|_| win_el.CurrentIsOffscreen())
            .map(|b| b.as_bool())
            .unwrap_or(false);
        if is_offscreen {
            continue;
        }
        let class_name = win_el
            .CachedClassName()
            .or_else(|_| win_el.CurrentClassName())
            .unwrap_or_else(|_| BSTR::default())
            .to_string();
        let win_name = win_el
            .CachedName()
            .or_else(|_| win_el.CurrentName())
            .unwrap_or_else(|_| BSTR::default())
            .to_string()
            .to_lowercase();

        let is_nc = (class_name.contains("CoreWindow")
            || class_name.contains("XamlExplorerHostIslandWindow"))
            && (win_name.contains("notification center")
                || win_name.contains("pusat notifikasi")
                || win_name.contains("action center")
                || win_name.contains("pusat tindakan")
                || win_name.contains("control center"));

        if is_nc {
            return Some(win_el);
        }
    }
    None
}

#[cfg(target_os = "windows")]
unsafe fn find_matching_invokable_in_window_cached(
    win_el: &IUIAutomationElement,
    true_cond: &IUIAutomationCondition,
    card_cond: Option<&IUIAutomationCondition>,
    subtree_cache_req: &IUIAutomationCacheRequest,
    sender: &str,
    title: &str,
    body_snippet: &str,
    deadline: Instant,
) -> Option<(
    IUIAutomationElement,
    Option<IUIAutomationInvokePattern>,
    Option<IUIAutomationLegacyIAccessiblePattern>,
)> {
    // Fast Path 1: Use FindFirstBuildCache / FindAllBuildCache with card property condition + Subtree CacheRequest
    if let Some(cond) = card_cond {
        // First try FindFirstBuildCache for single-toast / top-of-list speed
        if let Ok(first_card) =
            win_el.FindFirstBuildCache(TreeScope_Descendants, cond, subtree_cache_req)
        {
            let text = collect_cached_subtree_text(&first_card);
            if matches_notification_text(&text, sender, title, body_snippet, true) {
                if let Some(target) = resolve_invokable_from_cached_subtree(&first_card) {
                    return Some(target);
                }
            }
        }

        // Next check all matching card containers via FindAllBuildCache
        if let Ok(cards) = win_el.FindAllBuildCache(TreeScope_Descendants, cond, subtree_cache_req)
        {
            if let Ok(len) = cards.Length() {
                let mut cached_cards = Vec::with_capacity(len as usize);
                for i in 0..len {
                    if Instant::now() >= deadline {
                        return None;
                    }
                    if let Ok(card_el) = cards.GetElement(i) {
                        let (auto_id, name, class_name) = get_cached_ident(&card_el);
                        if is_utility_button(&auto_id, &name, &class_name) {
                            continue;
                        }
                        let text = collect_cached_subtree_text(&card_el);
                        cached_cards.push((card_el, text));
                    }
                }

                // Pass 1: Strict match (sender/title + body_snippet)
                for (card_el, card_text) in &cached_cards {
                    if matches_notification_text(card_text, sender, title, body_snippet, true) {
                        if let Some(target) = resolve_invokable_from_cached_subtree(card_el) {
                            return Some(target);
                        }
                    }
                }

                // Pass 2: Header-only match on card containers
                for (card_el, card_text) in &cached_cards {
                    if matches_notification_text(card_text, sender, title, body_snippet, false) {
                        if let Some(target) = resolve_invokable_from_cached_subtree(card_el) {
                            return Some(target);
                        }
                    }
                }
            }
        }
    }

    if Instant::now() >= deadline {
        return None;
    }

    // Fallback Path: BuildUpdatedCache on the entire window subtree in one IPC call
    if let Ok(cached_win) = win_el.BuildUpdatedCache(subtree_cache_req) {
        let win_text = collect_cached_subtree_text(&cached_win);
        if matches_notification_text(&win_text, sender, title, body_snippet, true)
            || matches_notification_text(&win_text, sender, title, body_snippet, false)
        {
            if let Some(target) = resolve_invokable_from_cached_subtree(&cached_win) {
                return Some(target);
            }
        }
    } else {
        // Legacy fallback if BuildUpdatedCache is unsupported by a custom provider
        let _ = true_cond;
    }

    None
}

#[cfg(target_os = "windows")]
unsafe fn get_cached_ident(el: &IUIAutomationElement) -> (String, String, String) {
    let auto_id = el
        .CachedAutomationId()
        .or_else(|_| el.CurrentAutomationId())
        .unwrap_or_else(|_| BSTR::default())
        .to_string();
    let name = el
        .CachedName()
        .or_else(|_| el.CurrentName())
        .unwrap_or_else(|_| BSTR::default())
        .to_string();
    let class_name = el
        .CachedClassName()
        .or_else(|_| el.CurrentClassName())
        .unwrap_or_else(|_| BSTR::default())
        .to_string();
    (auto_id, name, class_name)
}

#[cfg(target_os = "windows")]
unsafe fn collect_cached_subtree_text(el: &IUIAutomationElement) -> String {
    let mut out = String::new();
    collect_cached_subtree_text_inner(el, &mut out, 0);
    out
}

#[cfg(target_os = "windows")]
unsafe fn collect_cached_subtree_text_inner(
    el: &IUIAutomationElement,
    out: &mut String,
    depth: usize,
) {
    if depth > 16 {
        return;
    }
    let (auto_id, name, class_name) = get_cached_ident(el);
    if !name.trim().is_empty() && !is_utility_button(&auto_id, &name, &class_name) {
        if !out.is_empty() {
            out.push(' ');
        }
        out.push_str(name.trim());
    }

    if let Ok(children) = el.GetCachedChildren() {
        if let Ok(len) = children.Length() {
            for i in 0..len {
                if let Ok(child) = children.GetElement(i) {
                    collect_cached_subtree_text_inner(&child, out, depth + 1);
                }
            }
        }
    }
}

#[cfg(target_os = "windows")]
unsafe fn extract_cached_patterns(
    el: &IUIAutomationElement,
) -> (
    Option<IUIAutomationInvokePattern>,
    Option<IUIAutomationLegacyIAccessiblePattern>,
) {
    let inv = el
        .GetCachedPattern(UIA_InvokePatternId)
        .or_else(|_| el.GetCurrentPattern(UIA_InvokePatternId))
        .ok()
        .and_then(|u| u.cast::<IUIAutomationInvokePattern>().ok());

    let leg = el
        .GetCachedPattern(UIA_LegacyIAccessiblePatternId)
        .or_else(|_| el.GetCurrentPattern(UIA_LegacyIAccessiblePatternId))
        .ok()
        .and_then(|u| u.cast::<IUIAutomationLegacyIAccessiblePattern>().ok());

    (inv, leg)
}

#[cfg(target_os = "windows")]
unsafe fn resolve_invokable_from_cached_subtree(
    root_el: &IUIAutomationElement,
) -> Option<(
    IUIAutomationElement,
    Option<IUIAutomationInvokePattern>,
    Option<IUIAutomationLegacyIAccessiblePattern>,
)> {
    resolve_invokable_recursive(root_el, 0)
}

#[cfg(target_os = "windows")]
unsafe fn resolve_invokable_recursive(
    el: &IUIAutomationElement,
    depth: usize,
) -> Option<(
    IUIAutomationElement,
    Option<IUIAutomationInvokePattern>,
    Option<IUIAutomationLegacyIAccessiblePattern>,
)> {
    if depth > 14 {
        return None;
    }
    let (auto_id, name, class_name) = get_cached_ident(el);
    if is_utility_button(&auto_id, &name, &class_name) {
        return None;
    }

    let (inv, leg) = extract_cached_patterns(el);
    if inv.is_some() {
        return Some((el.clone(), inv, leg));
    }

    if let Ok(children) = el.GetCachedChildren() {
        if let Ok(len) = children.Length() {
            for i in 0..len {
                if let Ok(child) = children.GetElement(i) {
                    if let Some(found) = resolve_invokable_recursive(&child, depth + 1) {
                        return Some(found);
                    }
                }
            }
        }
    }

    if leg.is_some() {
        return Some((el.clone(), None, leg));
    }

    None
}

#[cfg(target_os = "windows")]
unsafe fn invoke_resolved_target(
    el: &IUIAutomationElement,
    inv: Option<IUIAutomationInvokePattern>,
    leg: Option<IUIAutomationLegacyIAccessiblePattern>,
) -> bool {
    if let Some(inv_pat) = inv {
        if inv_pat.Invoke().is_ok() {
            return true;
        }
    }
    if let Some(leg_pat) = leg {
        if leg_pat.DoDefaultAction().is_ok() {
            return true;
        }
    }
    invoke_single_element(el)
}

#[cfg(target_os = "windows")]
unsafe fn invoke_single_element(el: &IUIAutomationElement) -> bool {
    if let Ok(pat_unk) = el.GetCurrentPattern(UIA_InvokePatternId) {
        if let Ok(inv) = pat_unk.cast::<IUIAutomationInvokePattern>() {
            if inv.Invoke().is_ok() {
                return true;
            }
        }
    }
    if let Ok(leg_unk) = el.GetCurrentPattern(UIA_LegacyIAccessiblePatternId) {
        if let Ok(leg) = leg_unk.cast::<IUIAutomationLegacyIAccessiblePattern>() {
            if leg.DoDefaultAction().is_ok() {
                return true;
            }
        }
    }
    false
}

// ============================================================================
// Part B: Dev-Only UI Automation Tree Dumper (`dump_toast_tree`)
// ============================================================================

#[cfg(target_os = "windows")]
fn get_process_name_by_pid(pid: u32) -> String {
    if pid == 0 {
        return String::new();
    }
    unsafe {
        let Ok(handle) = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, false, pid) else {
            return String::new();
        };
        let mut buf = [0u16; 512];
        let mut size = buf.len() as u32;
        let ok = QueryFullProcessImageNameW(
            handle,
            PROCESS_NAME_WIN32,
            windows::core::PWSTR(buf.as_mut_ptr()),
            &mut size,
        )
        .is_ok();
        let _ = CloseHandle(handle);
        if !ok || size == 0 {
            return String::new();
        }
        let full = String::from_utf16_lossy(&buf[..size as usize]);
        full.rsplit('\\').next().unwrap_or(&full).to_string()
    }
}

#[cfg(target_os = "windows")]
fn format_control_type(ctrl_id: i32) -> String {
    let label = match ctrl_id {
        50000 => "Button",
        50001 => "Calendar",
        50002 => "CheckBox",
        50003 => "ComboBox",
        50004 => "Edit",
        50005 => "Hyperlink",
        50006 => "Image",
        50007 => "ListItem",
        50008 => "List",
        50009 => "Menu",
        50010 => "MenuBar",
        50011 => "MenuItem",
        50012 => "ProgressBar",
        50013 => "RadioButton",
        50014 => "ScrollBar",
        50015 => "Slider",
        50016 => "Spinner",
        50017 => "StatusBar",
        50018 => "Tab",
        50019 => "TabItem",
        50020 => "Text",
        50021 => "ToolBar",
        50022 => "ToolTip",
        50023 => "Tree",
        50024 => "TreeItem",
        50025 => "Custom",
        50026 => "Group",
        50027 => "Thumb",
        50028 => "DataGrid",
        50029 => "DataItem",
        50030 => "Document",
        50031 => "SplitButton",
        50032 => "Window",
        50033 => "Pane",
        50034 => "Header",
        50035 => "HeaderItem",
        50036 => "Table",
        50037 => "TitleBar",
        50038 => "Separator",
        _ => "Other",
    };
    format!("{}({})", label, ctrl_id)
}

#[cfg(target_os = "windows")]
unsafe fn detect_available_patterns(el: &IUIAutomationElement) -> Vec<&'static str> {
    let mut patterns = Vec::new();
    let checks = [
        (UIA_InvokePatternId, "InvokePattern"),
        (UIA_LegacyIAccessiblePatternId, "LegacyIAccessiblePattern"),
        (UIA_SelectionItemPatternId, "SelectionItemPattern"),
        (UIA_ExpandCollapsePatternId, "ExpandCollapsePattern"),
        (UIA_TogglePatternId, "TogglePattern"),
        (UIA_ValuePatternId, "ValuePattern"),
        (UIA_ScrollItemPatternId, "ScrollItemPattern"),
        (UIA_WindowPatternId, "WindowPattern"),
    ];
    for (pat_id, name) in checks {
        if let Ok(unk) = el.GetCurrentPattern(pat_id) {
            if !unk.as_raw().is_null() {
                patterns.push(name);
            }
        }
    }
    patterns
}

#[cfg(target_os = "windows")]
unsafe fn dump_element_recursive(
    el: &IUIAutomationElement,
    walker: &windows::Win32::UI::Accessibility::IUIAutomationTreeWalker,
    depth: usize,
    out: &mut String,
    elements_count: &mut usize,
) {
    if depth > 18 || *elements_count > 1500 {
        return;
    }
    *elements_count += 1;

    let indent = "  ".repeat(depth);
    let ctrl_type = el.CurrentControlType().map(|c| c.0).unwrap_or(0);
    let class_name = el
        .CurrentClassName()
        .unwrap_or_else(|_| BSTR::default())
        .to_string();
    let auto_id = el
        .CurrentAutomationId()
        .unwrap_or_else(|_| BSTR::default())
        .to_string();
    let raw_name = el
        .CurrentName()
        .unwrap_or_else(|_| BSTR::default())
        .to_string();
    let censored_name = censor_uia_name(&raw_name);
    let is_offscreen = el
        .CurrentIsOffscreen()
        .map(|b| b.as_bool())
        .unwrap_or(false);
    let patterns = detect_available_patterns(el);

    out.push_str(&format!(
        "{}- ControlType={} | ClassName=\"{}\" | AutomationId=\"{}\" | Name=\"{}\" | Offscreen={} | Patterns=[{}]\n",
        indent,
        format_control_type(ctrl_type),
        class_name,
        auto_id,
        censored_name,
        is_offscreen,
        patterns.join(", ")
    ));

    if let Ok(first_child) = walker.GetFirstChildElement(el) {
        dump_element_recursive(&first_child, walker, depth + 1, out, elements_count);
        let mut current = first_child;
        while let Ok(next_sibling) = walker.GetNextSiblingElement(&current) {
            dump_element_recursive(&next_sibling, walker, depth + 1, out, elements_count);
            current = next_sibling;
        }
    }
}

#[cfg(target_os = "windows")]
unsafe fn dump_matching_shell_windows(
    automation: &IUIAutomation,
    root: &IUIAutomationElement,
    true_cond: &IUIAutomationCondition,
    section_title: &str,
    out: &mut String,
    windows_found: &mut usize,
    elements_dumped: &mut usize,
) {
    out.push_str(&format!("=== {} ===\n", section_title));
    let Ok(walker) = automation.ControlViewWalker() else {
        out.push_str("ERROR: Failed to obtain ControlViewWalker\n\n");
        return;
    };
    let Ok(children) = root.FindAll(TreeScope_Children, true_cond) else {
        out.push_str("ERROR: Failed to enumerate root children\n\n");
        return;
    };
    let count = children.Length().unwrap_or(0);
    let mut section_wins = 0usize;

    for i in 0..count {
        let Ok(win_el) = children.GetElement(i) else {
            continue;
        };
        let pid = win_el.CurrentProcessId().unwrap_or(0) as u32;
        let proc_name = get_process_name_by_pid(pid);
        let proc_low = proc_name.to_lowercase();
        let class_name = win_el
            .CurrentClassName()
            .unwrap_or_else(|_| BSTR::default())
            .to_string();
        let raw_win_name = win_el
            .CurrentName()
            .unwrap_or_else(|_| BSTR::default())
            .to_string();
        let win_name_low = raw_win_name.to_lowercase();

        let is_shell_experience = proc_low.contains("shellexperiencehost");
        let is_notif_island = (class_name.contains("CoreWindow")
            || class_name.contains("XamlExplorerHostIslandWindow"))
            && (win_name_low.contains("notification")
                || win_name_low.contains("notifikasi")
                || win_name_low.contains("pemberitahuan")
                || win_name_low.contains("action center")
                || win_name_low.contains("pusat tindakan")
                || win_name_low.contains("toast"));

        if !is_shell_experience && !is_notif_island {
            continue;
        }

        section_wins += 1;
        *windows_found += 1;
        out.push_str(&format!(
            "\n[Window #{}] Process=\"{}\" (PID={}) | ClassName=\"{}\" | Name=\"{}\"\n",
            section_wins,
            proc_name,
            pid,
            class_name,
            censor_uia_name(&raw_win_name)
        ));

        dump_element_recursive(&win_el, &walker, 1, out, elements_dumped);
    }

    if section_wins == 0 {
        out.push_str("(Tidak ada jendela ShellExperienceHost / Toast / Notification Center yang ditemukan pada tahap ini)\n");
    }
    out.push('\n');
}

/// Dumps all `ShellExperienceHost` windows (Active Toast banners & Notification Center)
/// to `<app_data_dir>/uia_toast_tree_dump.txt` with non-standard `Name` values censored to `<redacted:len=N>`.
#[cfg(target_os = "windows")]
pub fn dump_shell_experience_host_tree(
    app_data_dir: &Path,
    open_notification_center: bool,
    delay_ms: u64,
) -> Result<DumpToastTreeResult, String> {
    if delay_ms > 0 {
        std::thread::sleep(Duration::from_millis(delay_ms.min(10_000)));
    }

    let mut out = String::new();
    out.push_str("# Gili UI Automation Tree Dump (ShellExperienceHost: Toast & Notification Center)\n");
    out.push_str("# Privasi: Semua Name yang bukan nama elemen standar telah disensor menjadi <redacted:len=N>\n\n");

    let mut windows_found = 0usize;
    let mut elements_dumped = 0usize;

    unsafe {
        let prev_fg_hwnd = GetForegroundWindow();
        let _ = CoInitializeEx(None, COINIT_MULTITHREADED);

        let Ok(automation): Result<IUIAutomation, _> =
            CoCreateInstance(&CUIAutomation, None, CLSCTX_INPROC_SERVER)
        else {
            CoUninitialize();
            return Err("Gagal menginisialisasi CUIAutomation".to_string());
        };
        let Ok(root) = automation.GetRootElement() else {
            CoUninitialize();
            return Err("Gagal membaca RootElement UIA".to_string());
        };
        let Ok(true_cond) = automation.CreateTrueCondition() else {
            CoUninitialize();
            return Err("Gagal membuat CreateTrueCondition".to_string());
        };

        // Pass 1: Dump currently visible ShellExperienceHost windows (e.g. Active Toast Banner)
        dump_matching_shell_windows(
            &automation,
            &root,
            &true_cond,
            "PASS 1: Jendela ShellExperienceHost Saat Ini (Toast Aktif / Idle)",
            &mut out,
            &mut windows_found,
            &mut elements_dumped,
        );

        // Pass 2: Optionally open Win+N Notification Center, dump its tree, and close it
        if open_notification_center {
            send_win_n_shortcut();
            let wait_deadline = Instant::now() + Duration::from_millis(900);
            if let Some(shallow_req) = create_shallow_cache_request(&automation) {
                let host_cond = create_host_window_property_condition(&automation)
                    .unwrap_or_else(|| true_cond.clone());
                while Instant::now() < wait_deadline {
                    std::thread::sleep(Duration::from_millis(30));
                    if find_notification_center_window_cached(&root, &host_cond, &shallow_req)
                        .is_some()
                    {
                        // Give XAML Islands 120ms to finish populating list items
                        std::thread::sleep(Duration::from_millis(120));
                        break;
                    }
                }
            } else {
                std::thread::sleep(Duration::from_millis(450));
            }

            dump_matching_shell_windows(
                &automation,
                &root,
                &true_cond,
                "PASS 2: Setelah Kirim Win+N (Notification Center)",
                &mut out,
                &mut windows_found,
                &mut elements_dumped,
            );

            send_escape_key();
            std::thread::sleep(Duration::from_millis(45));
            if !prev_fg_hwnd.0.is_null() {
                let _ = SetForegroundWindow(prev_fg_hwnd);
            }
        }

        CoUninitialize();
    }

    if !app_data_dir.exists() {
        let _ = std::fs::create_dir_all(app_data_dir);
    }
    let file_path = app_data_dir.join("uia_toast_tree_dump.txt");
    std::fs::write(&file_path, &out)
        .map_err(|e| format!("Gagal menulis file dump UIA: {}", e))?;

    let preview: String = out.lines().take(60).collect::<Vec<_>>().join("\n");

    Ok(DumpToastTreeResult {
        file_path: file_path.to_string_lossy().to_string(),
        windows_found,
        elements_dumped,
        preview,
    })
}

#[cfg(not(target_os = "windows"))]
pub fn dump_shell_experience_host_tree(
    _app_data_dir: &Path,
    _open_notification_center: bool,
    _delay_ms: u64,
) -> Result<DumpToastTreeResult, String> {
    Err("Hanya didukung di Windows".to_string())
}

// ============================================================================
// Keyboard Helpers (Win+N and Escape)
// ============================================================================

#[cfg(target_os = "windows")]
unsafe fn send_win_n_shortcut() {
    let inputs = [
        INPUT {
            r#type: INPUT_KEYBOARD,
            Anonymous: INPUT_0 {
                ki: KEYBDINPUT {
                    wVk: VK_LWIN,
                    wScan: 0,
                    dwFlags: KEYBD_EVENT_FLAGS(0),
                    time: 0,
                    dwExtraInfo: 0,
                },
            },
        },
        INPUT {
            r#type: INPUT_KEYBOARD,
            Anonymous: INPUT_0 {
                ki: KEYBDINPUT {
                    wVk: VK_N,
                    wScan: 0,
                    dwFlags: KEYBD_EVENT_FLAGS(0),
                    time: 0,
                    dwExtraInfo: 0,
                },
            },
        },
        INPUT {
            r#type: INPUT_KEYBOARD,
            Anonymous: INPUT_0 {
                ki: KEYBDINPUT {
                    wVk: VK_N,
                    wScan: 0,
                    dwFlags: KEYEVENTF_KEYUP,
                    time: 0,
                    dwExtraInfo: 0,
                },
            },
        },
        INPUT {
            r#type: INPUT_KEYBOARD,
            Anonymous: INPUT_0 {
                ki: KEYBDINPUT {
                    wVk: VK_LWIN,
                    wScan: 0,
                    dwFlags: KEYEVENTF_KEYUP,
                    time: 0,
                    dwExtraInfo: 0,
                },
            },
        },
    ];
    let _ = SendInput(&inputs, std::mem::size_of::<INPUT>() as i32);
}

#[cfg(target_os = "windows")]
unsafe fn send_escape_key() {
    let inputs = [
        INPUT {
            r#type: INPUT_KEYBOARD,
            Anonymous: INPUT_0 {
                ki: KEYBDINPUT {
                    wVk: VK_ESCAPE,
                    wScan: 0,
                    dwFlags: KEYBD_EVENT_FLAGS(0),
                    time: 0,
                    dwExtraInfo: 0,
                },
            },
        },
        INPUT {
            r#type: INPUT_KEYBOARD,
            Anonymous: INPUT_0 {
                ki: KEYBDINPUT {
                    wVk: VK_ESCAPE,
                    wScan: 0,
                    dwFlags: KEYEVENTF_KEYUP,
                    time: 0,
                    dwExtraInfo: 0,
                },
            },
        },
    ];
    let _ = SendInput(&inputs, std::mem::size_of::<INPUT>() as i32);
}
