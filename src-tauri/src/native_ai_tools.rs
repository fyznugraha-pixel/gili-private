use serde::{Deserialize, Serialize};
use serde_json::{json, Value};

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ExecutedNotchAction {
    pub action_type: String,
    pub success: bool,
    pub message: String,
    #[serde(default)]
    pub tab_target: String,
}

fn local_system_time() -> (u16, u16, u16, u16, u16, u16) {
    unsafe {
        let st = windows::Win32::System::SystemInformation::GetLocalTime();
        (st.wYear, st.wMonth, st.wDay, st.wDayOfWeek, st.wHour, st.wMinute)
    }
}

pub fn build_realtime_notch_context(is_id: bool) -> String {
    let mut parts: Vec<String> = Vec::new();
    let (year, month, day, dow, hour, minute) = local_system_time();

    const DAYS_ID: [&str; 7] = ["Minggu", "Senin", "Selasa", "Rabu", "Kamis", "Jumat", "Sabtu"];
    const DAYS_EN: [&str; 7] = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"];
    const MONTHS_ID: [&str; 12] = [
        "Januari", "Februari", "Maret", "April", "Mei", "Juni",
        "Juli", "Agustus", "September", "Oktober", "November", "Desember",
    ];
    const MONTHS_EN: [&str; 12] = [
        "January", "February", "March", "April", "May", "June",
        "July", "August", "September", "October", "November", "December",
    ];
    let d_name = if is_id { DAYS_ID[(dow as usize) % 7] } else { DAYS_EN[(dow as usize) % 7] };
    let m_idx = (month as usize).saturating_sub(1).min(11);
    let m_name = if is_id { MONTHS_ID[m_idx] } else { MONTHS_EN[m_idx] };
    parts.push(if is_id {
        format!("1. Waktu Lokal: {}, {} {} {} {:02}:{:02}", d_name, day, m_name, year, hour, minute)
    } else {
        format!("1. Local Time: {}, {} {} {} {:02}:{:02}", d_name, day, m_name, year, hour, minute)
    });

    // 2. Active media
    let media = crate::media_lyrics_store::get_current_media();
    if !media.title.trim().is_empty() {
        let status = match (is_id, media.is_playing) {
            (true, true) => "Sedang diputar",
            (true, false) => "Dijeda",
            (false, true) => "Playing",
            (false, false) => "Paused",
        };
        let artist = if media.artist.trim().is_empty() {
            if is_id { "Artis Tidak Diketahui" } else { "Unknown Artist" }
        } else {
            media.artist.trim()
        };
        parts.push(if is_id {
            format!("2. Musik Aktif ({}): \"{}\" oleh {}", status, media.title.trim(), artist)
        } else {
            format!("2. Active Music ({}): \"{}\" by {}", status, media.title.trim(), artist)
        });
    } else {
        parts.push(if is_id {
            "2. Musik Aktif: Tidak ada media yang sedang diputar.".to_string()
        } else {
            "2. Active Music: No media currently playing.".to_string()
        });
    }

    let stores = crate::native_stores::get_stores_snapshot();

    // 3. To-Do List
    if let Some(arr) = stores.todos.as_array() {
        let mut pending: Vec<String> = Vec::new();
        let mut completed_count = 0usize;
        for item in arr {
            let text = item.get("text").and_then(|v| v.as_str()).unwrap_or("").trim();
            if text.is_empty() {
                continue;
            }
            if item.get("completed").and_then(|v| v.as_bool()).unwrap_or(false) {
                completed_count += 1;
            } else if pending.len() < 10 {
                let due_time = item.get("dueTime").and_then(|v| v.as_str()).unwrap_or("").trim();
                let due_badge = item.get("dueBadge").and_then(|v| v.as_str()).unwrap_or("").trim();
                let due_info = if !due_badge.is_empty() && !due_time.is_empty() {
                    format!(" ({} {})", due_badge, due_time)
                } else if !due_time.is_empty() {
                    format!(" ({})", due_time)
                } else if !due_badge.is_empty() {
                    format!(" ({})", due_badge)
                } else {
                    String::new()
                };
                pending.push(format!("{}. \"{}\"{}", pending.len() + 1, text, due_info));
            }
        }
        let total_pending = arr
            .iter()
            .filter(|i| {
                !i.get("completed").and_then(|v| v.as_bool()).unwrap_or(false)
                    && !i.get("text").and_then(|v| v.as_str()).unwrap_or("").trim().is_empty()
            })
            .count();
        if total_pending > 0 {
            parts.push(if is_id {
                format!(
                    "3. To-Do List ({} belum selesai, {} selesai): {}",
                    total_pending,
                    completed_count,
                    pending.join("; ")
                )
            } else {
                format!(
                    "3. To-Do List ({} pending, {} completed): {}",
                    total_pending,
                    completed_count,
                    pending.join("; ")
                )
            });
        } else {
            parts.push(if is_id {
                format!("3. To-Do List: 0 tugas belum selesai ({} selesai).", completed_count)
            } else {
                format!("3. To-Do List: 0 pending tasks ({} completed).", completed_count)
            });
        }
    }

    // 4. Mini Notes
    if let Some(arr) = stores.notes.as_array() {
        if !arr.is_empty() {
            let summaries: Vec<String> = arr
                .iter()
                .take(5)
                .enumerate()
                .map(|(i, n)| {
                    let title = n
                        .get("title")
                        .and_then(|v| v.as_str())
                        .filter(|s| !s.trim().is_empty())
                        .unwrap_or(if is_id { "Tanpa Judul" } else { "Untitled" });
                    let body: String = n
                        .get("content")
                        .and_then(|v| v.as_str())
                        .unwrap_or("")
                        .split_whitespace()
                        .collect::<Vec<_>>()
                        .join(" ")
                        .chars()
                        .take(100)
                        .collect();
                    format!("{}. \"{}\": {}", i + 1, title, body)
                })
                .collect();
            parts.push(if is_id {
                format!("4. Mini Note ({} catatan): {}", arr.len(), summaries.join(" | "))
            } else {
                format!("4. Mini Notes ({} saved): {}", arr.len(), summaries.join(" | "))
            });
        }
    }

    // 5. Pomodoro
    let pomo = &stores.pomodoro;
    if pomo.is_running {
        let mins = pomo.remaining_sec / 60;
        let secs = pomo.remaining_sec % 60;
        let mode_str = match pomo.mode {
            crate::native_stores::PomodoroMode::Focus => "focus",
            crate::native_stores::PomodoroMode::ShortBreak => "shortBreak",
            crate::native_stores::PomodoroMode::LongBreak => "longBreak",
        };
        parts.push(if is_id {
            format!("5. Pomodoro Timer: Aktif ({}), sisa {}m {}d", mode_str, mins, secs)
        } else {
            format!("5. Pomodoro Timer: Active ({}), {}m {}s left", mode_str, mins, secs)
        });
    } else {
        parts.push(if is_id {
            "5. Pomodoro Timer: Tidak berjalan (Idle)".to_string()
        } else {
            "5. Pomodoro Timer: Idle".to_string()
        });
    }

    // 6. Water Reminder
    if let Some(w) = stores.water.as_object() {
        let today_ml = w
            .get("todayMl")
            .or_else(|| w.get("todayIntakeMl"))
            .and_then(|v| v.as_i64())
            .unwrap_or(0);
        let target_ml = w
            .get("dailyTargetMl")
            .or_else(|| w.get("dailyGoalMl"))
            .and_then(|v| v.as_i64())
            .unwrap_or(2000)
            .max(500);
        let streak = w.get("currentStreak").and_then(|v| v.as_i64()).unwrap_or(0);
        let pct = ((today_ml * 100) / target_ml).clamp(0, 999);
        parts.push(if is_id {
            format!(
                "6. Water Reminder Hari Ini: {} / {} ml ({}%, streak {} hari)",
                today_ml, target_ml, pct, streak
            )
        } else {
            format!(
                "6. Water Reminder Today: {} / {} ml ({}%, streak {} days)",
                today_ml, target_ml, pct, streak
            )
        });
    }

    // 7. Prayer Schedule
    if let Some(prayer_data) = crate::native_background_services::get_cached_prayer_popover_data() {
        let loc = prayer_data
            .get("locationName")
            .and_then(|v| v.as_str())
            .unwrap_or("Local");
        let comp = stores
            .prayer
            .get("completed")
            .and_then(|v| v.as_array())
            .cloned()
            .unwrap_or_default();
        if let Some(timings) = prayer_data.get("timings").and_then(|v| v.as_object()) {
            const KEYS: [(&str, &str, &str); 5] = [
                ("Fajr", "Subuh", "Fajr"),
                ("Dhuhr", "Dzuhur", "Dhuhr"),
                ("Asr", "Ashar", "Asr"),
                ("Maghrib", "Maghrib", "Maghrib"),
                ("Isha", "Isya", "Isha"),
            ];
            let items: Vec<String> = KEYS
                .iter()
                .enumerate()
                .filter_map(|(i, (k, id_n, en_n))| {
                    let t = timings.get(*k)?.as_str()?;
                    let done = comp.get(i).and_then(|v| v.as_bool()).unwrap_or(false);
                    let mark = if done { " [done]" } else { "" };
                    Some(format!("{} {}{}", if is_id { id_n } else { en_n }, t, mark))
                })
                .collect();
            if !items.is_empty() {
                parts.push(if is_id {
                    format!("7. Jadwal Sholat ({}): {}", loc, items.join(", "))
                } else {
                    format!("7. Prayer Schedule ({}): {}", loc, items.join(", "))
                });
            }
        }
    }

    // 8. Drop Shelf
    if let Some(arr) = stores.shelf.as_array() {
        if !arr.is_empty() {
            let names: Vec<String> = arr
                .iter()
                .take(5)
                .filter_map(|f| f.get("name").and_then(|v| v.as_str()).map(|s| format!("\"{}\"", s)))
                .collect();
            if !names.is_empty() {
                parts.push(if is_id {
                    format!("8. Drop Shelf: {} file ({})", arr.len(), names.join(", "))
                } else {
                    format!("8. Drop Shelf: {} files ({})", arr.len(), names.join(", "))
                });
            }
        }
    }

    // 9. Recent Clipboard
    if let Some(arr) = stores.clipboard.as_array() {
        let clips: Vec<String> = arr
            .iter()
            .filter(|c| c.get("type").and_then(|v| v.as_str()).unwrap_or("text") != "image")
            .filter_map(|c| c.get("text").and_then(|v| v.as_str()))
            .filter(|s| !s.trim().is_empty())
            .take(3)
            .enumerate()
            .map(|(i, s)| {
                let preview: String = s.split_whitespace().collect::<Vec<_>>().join(" ").chars().take(72).collect();
                format!("#{}: \"{}\"", i + 1, preview)
            })
            .collect();
        if !clips.is_empty() {
            parts.push(if is_id {
                format!("9. Riwayat Clipboard Terbaru: {}", clips.join(" | "))
            } else {
                format!("9. Recent Clipboard History: {}", clips.join(" | "))
            });
        }
    }

    parts.join("\n")
}

pub fn build_notch_tools_system_instruction(is_id: bool) -> String {
    let ctx = build_realtime_notch_context(is_id);
    if is_id {
        format!(
            "\n[INTEGRASI FITUR GILI NOTCH]:\n\
Kamu terintegrasi langsung dengan seluruh fitur Gili Desktop Notch di Windows.\n\
Status real-time sistem notch pengguna saat ini:\n{}\n\n\
KEMAMPUAN AKSI OTOMATIS:\n\
Jika pengguna meminta aksi terkait fitur notch mana pun, kamu WAJIB menyertakan satu atau lebih blok kode ```gili_action di paling akhir jawabanmu dalam format JSON valid:\n\
```gili_action\n\
{{ \"action\": \"add_todo\", \"params\": {{ \"text\": \"Nama tugas\", \"dueTime\": \"19:00\" }} }}\n\
```\n\n\
Daftar Aksi:\n\
1. add_todo: {{ \"text\": string, \"dueTime\"?: \"HH:MM\", \"dueBadge\"?: string, \"repeat\"?: \"none\"|\"daily\"|\"weekdays\"|\"weekly\" }}\n\
2. complete_todo: {{ \"query\": string }}\n\
3. delete_todo: {{ \"query\": string }}\n\
4. create_note: {{ \"title\": string, \"content\": string, \"color\"?: \"blue\"|\"mint\"|\"amber\"|\"coral\", \"pinned\"?: boolean }}\n\
5. update_note: {{ \"query\": string, \"title\"?: string, \"content\": string, \"append\"?: boolean }}\n\
6. delete_note: {{ \"query\": string }}\n\
7. control_pomodoro: {{ \"action\": \"start\"|\"pause\"|\"reset\"|\"skip\", \"minutes\"?: number, \"mode\"?: \"focus\"|\"shortBreak\"|\"longBreak\" }}\n\
8. control_music: {{ \"action\": \"play\"|\"pause\"|\"toggle\"|\"next\"|\"prev\" }}\n\
9. log_water: {{ \"amountMl\"?: number }}\n\
10. undo_water: {{}}\n\
11. mark_prayer: {{ \"prayer\": \"Fajr\"|\"Dhuhr\"|\"Asr\"|\"Maghrib\"|\"Isha\" }}\n\
12. set_system_control: {{ \"focusMode\"?: \"Normal\"|\"DND\", \"volume\"?: number, \"brightness\"?: number }}\n\
13. open_tab: {{ \"tab\": \"quick_control\"|\"media_expanded\"|\"ai_chat\"|\"clipboard\"|\"todo\"|\"pomodoro\"|\"drop_shelf\"|\"sys_monitor\"|\"mini_note\"|\"water_reminder\"|\"prayer_reminder\"|\"volume_mixer\"|\"notif_center\"|\"settings\" }}\n\
Selalu beri respon singkat yang ramah sebelum blok ```gili_action.",
            ctx
        )
    } else {
        format!(
            "\n[GILI NOTCH FEATURE INTEGRATION]:\n\
You are directly integrated with all Gili Desktop Notch features on Windows.\n\
Live state of the user's notch system:\n{}\n\n\
AUTOMATED ACTION CAPABILITY:\n\
Whenever the user requests an action related to any Gili Notch feature, include one or more ```gili_action fenced JSON blocks at the VERY END of your response:\n\
```gili_action\n\
{{ \"action\": \"add_todo\", \"params\": {{ \"text\": \"Task name\", \"dueTime\": \"19:00\" }} }}\n\
```\n\n\
Available Actions:\n\
1. add_todo: {{ \"text\": string, \"dueTime\"?: \"HH:MM\", \"dueBadge\"?: string, \"repeat\"?: \"none\"|\"daily\"|\"weekdays\"|\"weekly\" }}\n\
2. complete_todo: {{ \"query\": string }}\n\
3. delete_todo: {{ \"query\": string }}\n\
4. create_note: {{ \"title\": string, \"content\": string, \"color\"?: \"blue\"|\"mint\"|\"amber\"|\"coral\", \"pinned\"?: boolean }}\n\
5. update_note: {{ \"query\": string, \"title\"?: string, \"content\": string, \"append\"?: boolean }}\n\
6. delete_note: {{ \"query\": string }}\n\
7. control_pomodoro: {{ \"action\": \"start\"|\"pause\"|\"reset\"|\"skip\", \"minutes\"?: number, \"mode\"?: \"focus\"|\"shortBreak\"|\"longBreak\" }}\n\
8. control_music: {{ \"action\": \"play\"|\"pause\"|\"toggle\"|\"next\"|\"prev\" }}\n\
9. log_water: {{ \"amountMl\"?: number }}\n\
10. undo_water: {{}}\n\
11. mark_prayer: {{ \"prayer\": \"Fajr\"|\"Dhuhr\"|\"Asr\"|\"Maghrib\"|\"Isha\" }}\n\
12. set_system_control: {{ \"focusMode\"?: \"Normal\"|\"DND\", \"volume\"?: number, \"brightness\"?: number }}\n\
13. open_tab: {{ \"tab\": \"quick_control\"|\"media_expanded\"|\"ai_chat\"|\"clipboard\"|\"todo\"|\"pomodoro\"|\"drop_shelf\"|\"sys_monitor\"|\"mini_note\"|\"water_reminder\"|\"prayer_reminder\"|\"volume_mixer\"|\"notif_center\"|\"settings\" }}\n\
Always provide a brief friendly confirmation before the ```gili_action block.",
            ctx
        )
    }
}

/// Strips both complete and in-progress trailing ```gili_action blocks from display text
/// while collecting all valid parsed JSON action payloads.
pub fn extract_and_strip_gili_actions(raw: &str) -> (String, Vec<Value>) {
    let mut cleaned = String::with_capacity(raw.len());
    let mut actions: Vec<Value> = Vec::new();
    let mut cursor = 0usize;

    while let Some(rel_start) = raw[cursor..].find("```gili_action") {
        let start = cursor + rel_start;
        cleaned.push_str(&raw[cursor..start]);

        let after_tag = start + "```gili_action".len();
        let body_start = match raw[after_tag..].find('\n') {
            Some(nl) => after_tag + nl + 1,
            None => {
                // Still streaming the fence header line
                cursor = raw.len();
                break;
            }
        };

        if let Some(rel_end) = raw[body_start..].find("```") {
            let block_body = raw[body_start..body_start + rel_end].trim();
            if let Ok(parsed) = serde_json::from_str::<Value>(block_body) {
                if let Some(arr) = parsed.as_array() {
                    for item in arr {
                        if item.is_object() {
                            actions.push(item.clone());
                        }
                    }
                } else if parsed.is_object() {
                    actions.push(parsed);
                }
            }
            cursor = body_start + rel_end + 3;
            while cursor < raw.len()
                && matches!(raw.as_bytes()[cursor], b'\r' | b'\n' | b' ' | b'\t')
            {
                cursor += 1;
            }
        } else {
            // Incomplete trailing ```gili_action block during live streaming: hide it cleanly
            cursor = raw.len();
            break;
        }
    }

    if cursor < raw.len() {
        cleaned.push_str(&raw[cursor..]);
    }
    (cleaned.trim_end().to_string(), actions)
}

fn next_numeric_id(arr: &[Value]) -> i64 {
    let max_id = arr
        .iter()
        .filter_map(|v| {
            v.get("id")
                .and_then(|id| id.as_i64().or_else(|| id.as_str().and_then(|s| s.parse().ok())))
        })
        .max()
        .unwrap_or(0);
    max_id + 1
}

fn parse_note_color_idx(raw: &str) -> i64 {
    match raw.trim().to_ascii_lowercase().as_str() {
        "mint" | "green" => 1,
        "amber" | "yellow" => 2,
        "coral" | "red" | "pink" => 3,
        _ => 0,
    }
}

fn resolve_prayer_index(raw: &str) -> Option<(usize, &'static str, &'static str)> {
    let norm = raw.trim().to_ascii_lowercase();
    if norm.contains("fajr") || norm.contains("subuh") || norm.contains("shubuh") {
        Some((0, "Subuh", "Fajr"))
    } else if norm.contains("dhuhr") || norm.contains("dzuhur") || norm.contains("zuhur") || norm.contains("lohor") {
        Some((1, "Dzuhur", "Dhuhr"))
    } else if norm.contains("asr") || norm.contains("ashar") || norm.contains("asar") {
        Some((2, "Ashar", "Asr"))
    } else if norm.contains("maghrib") || norm.contains("magrib") {
        Some((3, "Maghrib", "Maghrib"))
    } else if norm.contains("isha") || norm.contains("isya") {
        Some((4, "Isya", "Isha"))
    } else {
        None
    }
}

pub fn notch_tab_id_from_name(name: &str) -> Option<i32> {
    match name.trim().to_ascii_lowercase().as_str() {
        "media_expanded" | "media" | "music" => Some(0),
        "quick_control" | "control" => Some(1),
        "todo" => Some(2),
        "pomodoro" => Some(3),
        "drop_shelf" | "shelf" => Some(4),
        "sys_monitor" | "sysmon" => Some(5),
        "volume_mixer" | "mixer" => Some(6),
        "mini_note" | "notes" | "note" => Some(7),
        "clipboard" => Some(8),
        "water_reminder" | "water" => Some(9),
        "prayer_reminder" | "prayer" => Some(10),
        "ai_chat" | "ai" => Some(11),
        _ => None,
    }
}

pub fn send_smtc_media_action(action: &str) {
    let act = action.trim().to_ascii_lowercase();
    std::thread::spawn(move || {
        use windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager;
        use windows::Win32::System::Com::{CoInitializeEx, CoUninitialize, COINIT_MULTITHREADED};
        use windows::Win32::UI::Input::KeyboardAndMouse::{keybd_event, KEYEVENTF_KEYUP};

        let com_ok = unsafe { CoInitializeEx(None, COINIT_MULTITHREADED).is_ok() };
        let session = GlobalSystemMediaTransportControlsSessionManager::RequestAsync()
            .ok()
            .and_then(|op| op.get().ok())
            .and_then(|mgr| mgr.GetCurrentSession().ok());

        if let Some(s) = session {
            match act.as_str() {
                "play" => { let _ = s.TryPlayAsync().and_then(|o| o.get()); }
                "pause" => { let _ = s.TryPauseAsync().and_then(|o| o.get()); }
                "next" => { let _ = s.TrySkipNextAsync().and_then(|o| o.get()); }
                "prev" | "previous" => { let _ = s.TrySkipPreviousAsync().and_then(|o| o.get()); }
                _ => { let _ = s.TryTogglePlayPauseAsync().and_then(|o| o.get()); }
            }
        } else {
            let vk: u8 = match act.as_str() {
                "next" => 0xB0,
                "prev" | "previous" => 0xB1,
                _ => 0xB3,
            };
            unsafe {
                keybd_event(vk, 0, Default::default(), 0);
                keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
            }
        }
        if com_ok {
            unsafe { CoUninitialize(); }
        }
    });
}

fn push_all_surfaces_after_store_change() {
    crate::taskbar_sidecar_notch::push_notch_sidecar_stores_now();
    crate::taskbar_native_feeder::push_stateful_module_snapshots_now();
    crate::desktop_widgets_bridge::sync_native_stores_to_widgets();
    crate::standby_window::native_bridge::push_native_standby_data_now();
}

pub fn execute_single_action(action_type: &str, params: &Value, is_id: bool) -> ExecutedNotchAction {
    match action_type {
        "add_todo" => {
            let text = params
                .get("text")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .trim()
                .to_string();
            if text.is_empty() {
                return ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: false,
                    message: if is_id { "Teks tugas kosong.".to_string() } else { "Task text is empty.".to_string() },
                    tab_target: String::new(),
                };
            }
            let due_time = params
                .get("dueTime")
                .and_then(|v| v.as_str())
                .or_else(|| {
                    params.get("dueAt").and_then(|v| v.as_str()).and_then(|iso| {
                        iso.split('T').nth(1).map(|t| &t[..t.len().min(5)])
                    })
                })
                .unwrap_or("")
                .trim()
                .to_string();
            let due_badge = params
                .get("dueBadge")
                .and_then(|v| v.as_str())
                .unwrap_or(if due_time.is_empty() { "" } else if is_id { "Hari ini" } else { "Today" })
                .trim()
                .to_string();
            let repeat_badge = match params
                .get("repeat")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .to_ascii_lowercase()
                .as_str()
            {
                "daily" => "Daily",
                "weekdays" => "Weekdays",
                "weekly" => "Weekly",
                _ => "",
            };

            let stores = crate::native_stores::get_stores_snapshot();
            let mut arr = stores.todos.as_array().cloned().unwrap_or_default();
            let id = next_numeric_id(&arr);
            arr.insert(
                0,
                json!({
                    "id": id,
                    "text": text,
                    "completed": false,
                    "isUpcoming": false,
                    "repeatBadge": repeat_badge,
                    "dueBadge": due_badge,
                    "dueTime": due_time,
                    "dueAtMs": 0,
                    "remindOnTime": true,
                    "remind10m": true,
                    "remind1h": false,
                }),
            );
            let _ = crate::native_stores::update_store_section("todos", Value::Array(arr));
            push_all_surfaces_after_store_change();

            ExecutedNotchAction {
                action_type: action_type.to_string(),
                success: true,
                message: if is_id {
                    format!("Tugas ditambahkan: \"{}\"", text)
                } else {
                    format!("Task added: \"{}\"", text)
                },
                tab_target: "todo".to_string(),
            }
        }
        "complete_todo" => {
            let query = params
                .get("query")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .trim()
                .to_ascii_lowercase();
            let stores = crate::native_stores::get_stores_snapshot();
            let mut arr = stores.todos.as_array().cloned().unwrap_or_default();
            let mut matched_text = None;
            for item in &mut arr {
                let completed = item.get("completed").and_then(|v| v.as_bool()).unwrap_or(false);
                let txt = item.get("text").and_then(|v| v.as_str()).unwrap_or("").to_string();
                if !completed && !query.is_empty() && txt.to_ascii_lowercase().contains(&query) {
                    item["completed"] = Value::Bool(true);
                    matched_text = Some(txt);
                    break;
                }
            }
            if let Some(txt) = matched_text {
                let _ = crate::native_stores::update_store_section("todos", Value::Array(arr));
                crate::native_audio::play_cue("task_complete", None);
                push_all_surfaces_after_store_change();
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: true,
                    message: if is_id {
                        format!("Tugas selesai: \"{}\"", txt)
                    } else {
                        format!("Task completed: \"{}\"", txt)
                    },
                    tab_target: "todo".to_string(),
                }
            } else {
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: false,
                    message: if is_id {
                        format!("Tugas \"{}\" tidak ditemukan.", query)
                    } else {
                        format!("Task \"{}\" not found.", query)
                    },
                    tab_target: "todo".to_string(),
                }
            }
        }
        "delete_todo" => {
            let query = params
                .get("query")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .trim()
                .to_ascii_lowercase();
            let stores = crate::native_stores::get_stores_snapshot();
            let mut arr = stores.todos.as_array().cloned().unwrap_or_default();
            if let Some(pos) = arr.iter().position(|item| {
                !query.is_empty()
                    && item
                        .get("text")
                        .and_then(|v| v.as_str())
                        .unwrap_or("")
                        .to_ascii_lowercase()
                        .contains(&query)
            }) {
                let txt = arr[pos].get("text").and_then(|v| v.as_str()).unwrap_or("").to_string();
                arr.remove(pos);
                let _ = crate::native_stores::update_store_section("todos", Value::Array(arr));
                push_all_surfaces_after_store_change();
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: true,
                    message: if is_id {
                        format!("Tugas dihapus: \"{}\"", txt)
                    } else {
                        format!("Task deleted: \"{}\"", txt)
                    },
                    tab_target: "todo".to_string(),
                }
            } else {
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: false,
                    message: if is_id {
                        format!("Tugas \"{}\" tidak ditemukan.", query)
                    } else {
                        format!("Task \"{}\" not found.", query)
                    },
                    tab_target: "todo".to_string(),
                }
            }
        }
        "create_note" => {
            let title = params
                .get("title")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .trim()
                .to_string();
            let content = params
                .get("content")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .trim()
                .to_string();
            let color_idx = params
                .get("color")
                .and_then(|v| v.as_str())
                .map(parse_note_color_idx)
                .unwrap_or(0);
            let pinned = params.get("pinned").and_then(|v| v.as_bool()).unwrap_or(false);
            let final_title = if title.is_empty() {
                content.chars().take(28).collect::<String>()
            } else {
                title
            };

            let stores = crate::native_stores::get_stores_snapshot();
            let mut arr = stores.notes.as_array().cloned().unwrap_or_default();
            let id = next_numeric_id(&arr);
            arr.insert(
                0,
                json!({
                    "id": id,
                    "title": final_title,
                    "content": content,
                    "colorIdx": color_idx,
                    "pinned": pinned,
                    "isChecklist": false,
                    "checklist": [],
                    "timeLabel": if is_id { "Baru saja" } else { "Just now" },
                }),
            );
            let _ = crate::native_stores::update_store_section("notes", Value::Array(arr));
            push_all_surfaces_after_store_change();

            ExecutedNotchAction {
                action_type: action_type.to_string(),
                success: true,
                message: if is_id {
                    format!("Catatan disimpan: \"{}\"", final_title)
                } else {
                    format!("Note saved: \"{}\"", final_title)
                },
                tab_target: "mini_note".to_string(),
            }
        }
        "update_note" => {
            let query = params
                .get("query")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .trim()
                .to_ascii_lowercase();
            let new_content = params
                .get("content")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .trim()
                .to_string();
            let new_title = params.get("title").and_then(|v| v.as_str()).map(|s| s.trim().to_string());
            let append = params.get("append").and_then(|v| v.as_bool()).unwrap_or(false);

            let stores = crate::native_stores::get_stores_snapshot();
            let mut arr = stores.notes.as_array().cloned().unwrap_or_default();
            let mut found_title = None;
            for n in &mut arr {
                let t = n.get("title").and_then(|v| v.as_str()).unwrap_or("").to_string();
                let c = n.get("content").and_then(|v| v.as_str()).unwrap_or("").to_string();
                if !query.is_empty()
                    && (t.to_ascii_lowercase().contains(&query)
                        || c.to_ascii_lowercase().contains(&query))
                {
                    if let Some(ref nt) = new_title {
                        if !nt.is_empty() {
                            n["title"] = Value::String(nt.clone());
                        }
                    }
                    let merged = if append && !c.is_empty() {
                        format!("{}\n{}", c, new_content)
                    } else {
                        new_content.clone()
                    };
                    n["content"] = Value::String(merged);
                    n["timeLabel"] = Value::String(if is_id { "Baru saja" } else { "Just now" }.to_string());
                    found_title = Some(n.get("title").and_then(|v| v.as_str()).unwrap_or(&t).to_string());
                    break;
                }
            }
            if let Some(ft) = found_title {
                let _ = crate::native_stores::update_store_section("notes", Value::Array(arr));
                push_all_surfaces_after_store_change();
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: true,
                    message: if is_id {
                        format!("Catatan diperbarui: \"{}\"", ft)
                    } else {
                        format!("Note updated: \"{}\"", ft)
                    },
                    tab_target: "mini_note".to_string(),
                }
            } else {
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: false,
                    message: if is_id {
                        format!("Catatan \"{}\" tidak ditemukan.", query)
                    } else {
                        format!("Note \"{}\" not found.", query)
                    },
                    tab_target: "mini_note".to_string(),
                }
            }
        }
        "delete_note" => {
            let query = params
                .get("query")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .trim()
                .to_ascii_lowercase();
            let stores = crate::native_stores::get_stores_snapshot();
            let mut arr = stores.notes.as_array().cloned().unwrap_or_default();
            if let Some(pos) = arr.iter().position(|n| {
                !query.is_empty()
                    && (n.get("title").and_then(|v| v.as_str()).unwrap_or("").to_ascii_lowercase().contains(&query)
                        || n.get("content").and_then(|v| v.as_str()).unwrap_or("").to_ascii_lowercase().contains(&query))
            }) {
                let title = arr[pos].get("title").and_then(|v| v.as_str()).unwrap_or("").to_string();
                arr.remove(pos);
                let _ = crate::native_stores::update_store_section("notes", Value::Array(arr));
                push_all_surfaces_after_store_change();
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: true,
                    message: if is_id {
                        format!("Catatan dihapus: \"{}\"", title)
                    } else {
                        format!("Note deleted: \"{}\"", title)
                    },
                    tab_target: "mini_note".to_string(),
                }
            } else {
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: false,
                    message: if is_id {
                        format!("Catatan \"{}\" tidak ditemukan.", query)
                    } else {
                        format!("Note \"{}\" not found.", query)
                    },
                    tab_target: "mini_note".to_string(),
                }
            }
        }
        "control_pomodoro" => {
            let act = params
                .get("action")
                .and_then(|v| v.as_str())
                .unwrap_or("start")
                .trim()
                .to_ascii_lowercase();
            let mode_opt = params.get("mode").and_then(|v| v.as_str()).map(|s| s.to_ascii_lowercase());
            let minutes_opt = params.get("minutes").and_then(|v| v.as_u64());

            let _ = crate::native_stores::mutate_stores_and_save(|s| {
                let now = crate::native_stores::now_epoch_ms();
                s.pomodoro.tick_to(now);
                if let Some(ref m) = mode_opt {
                    let next_mode = match m.as_str() {
                        "shortbreak" | "short_break" => crate::native_stores::PomodoroMode::ShortBreak,
                        "longbreak" | "long_break" => crate::native_stores::PomodoroMode::LongBreak,
                        _ => crate::native_stores::PomodoroMode::Focus,
                    };
                    s.pomodoro.set_mode(next_mode);
                }
                if let Some(mins) = minutes_opt {
                    let secs = (mins.clamp(1, 90) as u32) * 60;
                    match s.pomodoro.mode {
                        crate::native_stores::PomodoroMode::Focus => s.pomodoro.focus_sec = secs,
                        crate::native_stores::PomodoroMode::ShortBreak => s.pomodoro.short_break_sec = secs,
                        crate::native_stores::PomodoroMode::LongBreak => s.pomodoro.long_break_sec = secs,
                    }
                    s.pomodoro.remaining_sec = secs;
                }
                match act.as_str() {
                    "pause" | "stop" => {
                        s.pomodoro.is_running = false;
                        s.pomodoro.last_tick_epoch_ms = 0;
                    }
                    "reset" => s.pomodoro.reset(),
                    "skip" => {
                        let next = match s.pomodoro.mode {
                            crate::native_stores::PomodoroMode::Focus => crate::native_stores::PomodoroMode::ShortBreak,
                            _ => crate::native_stores::PomodoroMode::Focus,
                        };
                        s.pomodoro.set_mode(next);
                    }
                    _ => {
                        s.pomodoro.is_running = true;
                        s.pomodoro.last_tick_epoch_ms = now;
                    }
                }
                true
            });
            push_all_surfaces_after_store_change();

            let label = match act.as_str() {
                "pause" | "stop" => if is_id { "Pomodoro dijeda" } else { "Pomodoro paused" },
                "reset" => if is_id { "Pomodoro direset" } else { "Pomodoro reset" },
                "skip" => if is_id { "Sesi Pomodoro dilewati" } else { "Pomodoro phase skipped" },
                _ => if is_id { "Pomodoro dimulai" } else { "Pomodoro started" },
            };
            ExecutedNotchAction {
                action_type: action_type.to_string(),
                success: true,
                message: label.to_string(),
                tab_target: "pomodoro".to_string(),
            }
        }
        "control_music" => {
            let act = params
                .get("action")
                .and_then(|v| v.as_str())
                .unwrap_or("toggle")
                .trim()
                .to_ascii_lowercase();
            send_smtc_media_action(&act);
            let msg = match act.as_str() {
                "play" => if is_id { "Musik diputar" } else { "Playback resumed" },
                "pause" => if is_id { "Musik dijeda" } else { "Playback paused" },
                "next" => if is_id { "Lagu berikutnya" } else { "Skipped to next track" },
                "prev" | "previous" => if is_id { "Lagu sebelumnya" } else { "Previous track" },
                _ => if is_id { "Status pemutar musik diubah" } else { "Toggled media playback" },
            };
            ExecutedNotchAction {
                action_type: action_type.to_string(),
                success: true,
                message: msg.to_string(),
                tab_target: "media_expanded".to_string(),
            }
        }
        "log_water" => {
            let amount = params
                .get("amountMl")
                .and_then(|v| v.as_i64())
                .unwrap_or(250)
                .clamp(50, 2000);
            let (_, _, _, _, h, m) = local_system_time();
            let stores = crate::native_stores::get_stores_snapshot();
            let mut obj = stores.water.as_object().cloned().unwrap_or_default();
            let cur = obj
                .get("todayMl")
                .or_else(|| obj.get("todayIntakeMl"))
                .and_then(|v| v.as_i64())
                .unwrap_or(0);
            let next_total = cur + amount;
            obj.insert("todayMl".to_string(), json!(next_total));
            obj.insert("todayIntakeMl".to_string(), json!(next_total));
            let mut week = obj
                .get("weekMl")
                .and_then(|v| v.as_array())
                .cloned()
                .unwrap_or_else(|| vec![json!(0); 7]);
            while week.len() < 7 {
                week.insert(0, json!(0));
            }
            week[6] = json!(next_total);
            obj.insert("weekMl".to_string(), Value::Array(week));

            let mut recs = obj
                .get("todayRecords")
                .and_then(|v| v.as_array())
                .cloned()
                .unwrap_or_default();
            let rid = next_numeric_id(&recs);
            recs.insert(
                0,
                json!({
                    "id": rid,
                    "hour": h,
                    "minute": m,
                    "amountMl": amount,
                    "isManual": false,
                }),
            );
            obj.insert("todayRecords".to_string(), Value::Array(recs));

            let _ = crate::native_stores::update_store_section("water", Value::Object(obj));
            push_all_surfaces_after_store_change();

            ExecutedNotchAction {
                action_type: action_type.to_string(),
                success: true,
                message: if is_id {
                    format!("Dicatat minum +{} ml (Total {} ml)", amount, next_total)
                } else {
                    format!("Logged +{} ml water (Total {} ml)", amount, next_total)
                },
                tab_target: "water_reminder".to_string(),
            }
        }
        "undo_water" => {
            let stores = crate::native_stores::get_stores_snapshot();
            let mut obj = stores.water.as_object().cloned().unwrap_or_default();
            let mut recs = obj
                .get("todayRecords")
                .and_then(|v| v.as_array())
                .cloned()
                .unwrap_or_default();
            let removed_ml = if !recs.is_empty() {
                let r = recs.remove(0);
                r.get("amountMl").and_then(|v| v.as_i64()).unwrap_or(250)
            } else {
                0
            };
            if removed_ml > 0 {
                let cur = obj
                    .get("todayMl")
                    .or_else(|| obj.get("todayIntakeMl"))
                    .and_then(|v| v.as_i64())
                    .unwrap_or(0);
                let next_total = (cur - removed_ml).max(0);
                obj.insert("todayMl".to_string(), json!(next_total));
                obj.insert("todayIntakeMl".to_string(), json!(next_total));
                let mut week = obj
                    .get("weekMl")
                    .and_then(|v| v.as_array())
                    .cloned()
                    .unwrap_or_else(|| vec![json!(0); 7]);
                while week.len() < 7 {
                    week.insert(0, json!(0));
                }
                week[6] = json!(next_total);
                obj.insert("weekMl".to_string(), Value::Array(week));
                obj.insert("todayRecords".to_string(), Value::Array(recs));
                let _ = crate::native_stores::update_store_section("water", Value::Object(obj));
                push_all_surfaces_after_store_change();
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: true,
                    message: if is_id {
                        format!("Catatan minum -{} ml dibatalkan", removed_ml)
                    } else {
                        format!("Undid last {} ml drink", removed_ml)
                    },
                    tab_target: "water_reminder".to_string(),
                }
            } else {
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: false,
                    message: if is_id {
                        "Belum ada catatan minum hari ini.".to_string()
                    } else {
                        "No drink logs to undo today.".to_string()
                    },
                    tab_target: "water_reminder".to_string(),
                }
            }
        }
        "mark_prayer" => {
            let raw = params.get("prayer").and_then(|v| v.as_str()).unwrap_or("");
            if let Some((idx, id_name, en_name)) = resolve_prayer_index(raw) {
                let stores = crate::native_stores::get_stores_snapshot();
                let mut obj = stores.prayer.as_object().cloned().unwrap_or_default();
                let mut comp = obj
                    .get("completed")
                    .and_then(|v| v.as_array())
                    .cloned()
                    .unwrap_or_else(|| vec![json!(false); 5]);
                while comp.len() < 5 {
                    comp.push(json!(false));
                }
                let next_val = !comp[idx].as_bool().unwrap_or(false);
                comp[idx] = json!(next_val);
                obj.insert("completed".to_string(), Value::Array(comp));
                let _ = crate::native_stores::update_store_section("prayer", Value::Object(obj));
                push_all_surfaces_after_store_change();
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: true,
                    message: if is_id {
                        format!(
                            "Sholat {} ditandai {}",
                            id_name,
                            if next_val { "selesai" } else { "belum" }
                        )
                    } else {
                        format!(
                            "{} prayer marked {}",
                            en_name,
                            if next_val { "completed" } else { "pending" }
                        )
                    },
                    tab_target: "prayer_reminder".to_string(),
                }
            } else {
                ExecutedNotchAction {
                    action_type: action_type.to_string(),
                    success: false,
                    message: if is_id {
                        "Nama waktu sholat tidak dikenali.".to_string()
                    } else {
                        "Unrecognized prayer name.".to_string()
                    },
                    tab_target: "prayer_reminder".to_string(),
                }
            }
        }
        "set_system_control" => {
            let mut applied: Vec<String> = Vec::new();
            if let Some(vol) = params.get("volume").and_then(|v| v.as_f64()) {
                let clamped = vol.round().clamp(0.0, 100.0);
                crate::sidecar_set_master_volume((clamped / 100.0) as f32);
                applied.push(format!("Volume {}%", clamped as i32));
            }
            if let Some(br) = params.get("brightness").and_then(|v| v.as_f64()) {
                let clamped = br.round().clamp(0.0, 100.0) as u8;
                crate::sidecar_set_brightness(clamped);
                applied.push(if is_id {
                    format!("Kecerahan {}%", clamped)
                } else {
                    format!("Brightness {}%", clamped)
                });
            }
            if let Some(fm) = params.get("focusMode").and_then(|v| v.as_str()) {
                let dnd = !fm.eq_ignore_ascii_case("normal");
                let _ = crate::windows_dnd::set_windows_dnd(dnd);
                crate::taskbar_sidecar_modules::push_focus_dnd_snapshot_now(dnd);
                applied.push(if dnd { "DND On".to_string() } else { "DND Off".to_string() });
            }
            if let Some(app) = crate::taskbar_sidecar::sidecar_app_handle() {
                crate::taskbar_sidecar_notch::spawn_push_notch_os_data(app, "control".to_string());
            }
            ExecutedNotchAction {
                action_type: action_type.to_string(),
                success: !applied.is_empty(),
                message: if applied.is_empty() {
                    if is_id { "Tidak ada kontrol sistem diubah.".to_string() } else { "No system controls changed.".to_string() }
                } else {
                    applied.join(" · ")
                },
                tab_target: "quick_control".to_string(),
            }
        }
        "open_tab" => {
            let raw_tab = params
                .get("tab")
                .and_then(|v| v.as_str())
                .unwrap_or("")
                .trim()
                .to_ascii_lowercase();
            let ok = if raw_tab == "notif_center" || raw_tab == "notifications" {
                crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({ "cmd": "open_notifications" }));
                true
            } else if raw_tab == "settings" {
                crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({ "cmd": "open_settings" }));
                true
            } else if let Some(tid) = notch_tab_id_from_name(&raw_tab) {
                crate::taskbar_sidecar_notch::send_notch_sidecar_cmd(json!({
                    "cmd": "set_tab",
                    "tab": tid,
                    "expand": true,
                }));
                true
            } else {
                false
            };
            ExecutedNotchAction {
                action_type: action_type.to_string(),
                success: ok,
                message: if ok {
                    if is_id {
                        format!("Membuka tab {}", raw_tab)
                    } else {
                        format!("Opened {} tab", raw_tab)
                    }
                } else if is_id {
                    "Tab tidak dikenali.".to_string()
                } else {
                    "Unknown tab.".to_string()
                },
                tab_target: raw_tab,
            }
        }
        _ => ExecutedNotchAction {
            action_type: action_type.to_string(),
            success: false,
            message: if is_id {
                format!("Aksi tidak dikenal: {}", action_type)
            } else {
                format!("Unknown action: {}", action_type)
            },
            tab_target: String::new(),
        },
    }
}

pub fn execute_gili_actions(actions: &[Value], is_id: bool) -> Vec<ExecutedNotchAction> {
    let mut results = Vec::new();
    for item in actions {
        let Some(act_name) = item.get("action").and_then(|v| v.as_str()) else {
            continue;
        };
        let params = item.get("params").cloned().unwrap_or_else(|| json!({}));
        results.push(execute_single_action(act_name, &params, is_id));
    }
    results
}

#[tauri::command]
pub fn execute_native_notch_ai_action(action: String, params: Value) -> ExecutedNotchAction {
    let is_id = crate::native_settings_sync::is_language_id();
    execute_single_action(&action, &params, is_id)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_extract_and_strip_gili_actions_handles_complete_and_streaming_blocks() {
        let complete = "Siap, sudah kutambahkan!\n\n```gili_action\n{\"action\":\"add_todo\",\"params\":{\"text\":\"Beli kopi\"}}\n```";
        let (clean, acts) = extract_and_strip_gili_actions(complete);
        assert_eq!(clean, "Siap, sudah kutambahkan!");
        assert_eq!(acts.len(), 1);
        assert_eq!(acts[0]["action"], "add_todo");

        let streaming = "Oke sebentar...\n```gili_action\n{\"action\":\"log_wa";
        let (clean_s, acts_s) = extract_and_strip_gili_actions(streaming);
        assert_eq!(clean_s, "Oke sebentar...");
        assert!(acts_s.is_empty());
    }
}
