use serde::Serialize;
use std::collections::HashMap;
use std::fs::{self, File};
use std::io::{BufRead, BufReader, Seek, SeekFrom};
use std::path::{Path, PathBuf};
use std::sync::{Mutex, OnceLock};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};
use tauri::Emitter;

#[derive(Serialize, Clone, Debug, PartialEq, Eq)]
pub struct LocalAiAgentTelemetry {
    pub id: String,
    pub name: String,
    pub installed: bool,
    pub window_5h_turns: u32,
    pub window_5h_tokens: u64,
    pub window_7d_turns: u32,
    pub window_7d_tokens: u64,
    pub today_turns: u32,
    pub today_tokens: u64,
    pub window_reset_in_secs: Option<u64>,
    pub window_7d_reset_in_secs: Option<u64>,
    pub last_active_ms: Option<u64>,
    pub account_id: Option<String>,
    pub account_label: Option<String>,
    pub account_plan: Option<String>,
    pub session_started_at_secs: Option<u64>,
}

#[derive(Default)]
struct WindowAccum {
    turns_5h: u32,
    tokens_5h: u64,
    oldest_5h_secs: Option<u64>,
    turns_24h: u32,
    tokens_24h: u64,
    turns_7d: u32,
    tokens_7d: u64,
    oldest_7d_secs: Option<u64>,
    last_active_ms: Option<u64>,
}

static TELEMETRY_CACHE: OnceLock<Mutex<Option<(Instant, Vec<LocalAiAgentTelemetry>)>>> =
    OnceLock::new();
static TELEMETRY_SCAN_MUTEX: OnceLock<Mutex<()>> = OnceLock::new();

#[derive(Clone, Debug)]
struct CachedJsonlFile {
    file_len: u64,
    parsed_offset: u64,
    mtime_secs: u64,
    events: Vec<TelemetryLineEvent>,
}

static FILE_SCAN_CACHE: OnceLock<Mutex<HashMap<PathBuf, CachedJsonlFile>>> = OnceLock::new();

fn days_from_civil(y: i64, m: i64, d: i64) -> i64 {
    let y = y - if m <= 2 { 1 } else { 0 };
    let era = if y >= 0 { y } else { y - 399 } / 400;
    let yoe = y - era * 400;
    let doy = (153 * (m + if m > 2 { -3 } else { 9 }) + 2) / 5 + d - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    era * 146097 + doe - 719468
}

pub fn parse_iso8601_utc_secs(raw: &str) -> Option<u64> {
    let s = raw.trim();
    if s.len() < 19 {
        return None;
    }
    let bytes = s.as_bytes();
    if bytes[4] != b'-' || bytes[7] != b'-' || (bytes[10] != b'T' && bytes[10] != b' ') {
        return None;
    }
    let year: i64 = s[0..4].parse().ok()?;
    let month: i64 = s[5..7].parse().ok()?;
    let day: i64 = s[8..10].parse().ok()?;
    let hour: i64 = s[11..13].parse().ok()?;
    let min: i64 = s[14..16].parse().ok()?;
    let sec: i64 = s[17..19].parse().ok()?;
    if !(1..=12).contains(&month) || !(1..=31).contains(&day) || hour > 23 || min > 59 || sec > 59 {
        return None;
    }

    let mut offset_secs: i64 = 0;
    let tail = &s[19..];
    if let Some(pos) = tail.find(['+', '-']) {
        let sign = if tail.as_bytes()[pos] == b'-' { -1 } else { 1 };
        let tz = tail[pos + 1..].trim();
        let (hh, mm) = if let Some((h, m)) = tz.split_once(':') {
            (h.parse::<i64>().ok()?, m.parse::<i64>().ok()?)
        } else if tz.len() >= 4 {
            (tz[0..2].parse::<i64>().ok()?, tz[2..4].parse::<i64>().ok()?)
        } else {
            return None;
        };
        offset_secs = sign * (hh * 3600 + mm * 60);
    }

    let total =
        days_from_civil(year, month, day) * 86400 + hour * 3600 + min * 60 + sec - offset_secs;
    u64::try_from(total).ok()
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct TelemetryLineEvent {
    pub ts: u64,
    pub turn_delta: u32,
    pub tokens: u64,
}

pub fn parse_antigravity_transcript_line(line: &str) -> Option<TelemetryLineEvent> {
    if line.contains("\"USER_INPUT\"") {
        let v: serde_json::Value = serde_json::from_str(line).ok()?;
        if v.get("type")?.as_str()? != "USER_INPUT" {
            return None;
        }
        if let Some(src) = v.get("source").and_then(|s| s.as_str()) {
            if src != "USER_EXPLICIT" {
                return None;
            }
        }
        let ts = parse_iso8601_utc_secs(v.get("created_at")?.as_str()?)?;
        return Some(TelemetryLineEvent {
            ts,
            turn_delta: 1,
            tokens: 0,
        });
    }
    if line.contains("\"PLANNER_RESPONSE\"") {
        let v: serde_json::Value = serde_json::from_str(line).ok()?;
        if v.get("type")?.as_str()? != "PLANNER_RESPONSE" {
            return None;
        }
        let ts = parse_iso8601_utc_secs(v.get("created_at")?.as_str()?)?;
        let in_tok = v.get("input_tokens").and_then(|x| x.as_u64()).unwrap_or(0);
        let out_tok = v.get("output_tokens").and_then(|x| x.as_u64()).unwrap_or(0);
        return Some(TelemetryLineEvent {
            ts,
            turn_delta: 0,
            tokens: in_tok.saturating_add(out_tok),
        });
    }
    None
}

pub fn parse_claude_jsonl_line(line: &str) -> Option<TelemetryLineEvent> {
    if !line.contains("\"usage\"") || !line.contains("\"assistant\"") {
        return None;
    }
    let v: serde_json::Value = serde_json::from_str(line).ok()?;
    if v.get("type").and_then(|x| x.as_str()) != Some("assistant") {
        return None;
    }
    let usage = v
        .get("message")
        .and_then(|m| m.get("usage"))
        .or_else(|| v.get("usage"))?;
    let ts = v
        .get("timestamp")
        .and_then(|t| t.as_str())
        .and_then(parse_iso8601_utc_secs)?;
    let in_tok = usage
        .get("input_tokens")
        .and_then(|x| x.as_u64())
        .unwrap_or(0);
    let cache_create_tok = usage
        .get("cache_creation_input_tokens")
        .and_then(|x| x.as_u64())
        .unwrap_or(0);
    let cache_read_tok = usage
        .get("cache_read_input_tokens")
        .and_then(|x| x.as_u64())
        .unwrap_or(0);
    let out_tok = usage
        .get("output_tokens")
        .and_then(|x| x.as_u64())
        .unwrap_or(0);
    Some(TelemetryLineEvent {
        ts,
        turn_delta: 1,
        tokens: in_tok
            .saturating_add(cache_create_tok)
            .saturating_add(cache_read_tok)
            .saturating_add(out_tok),
    })
}

fn parse_codex_jsonl_line(line: &str) -> Option<TelemetryLineEvent> {
    if !line.contains("\"timestamp\"") && !line.contains("\"ts\"") {
        return None;
    }
    let v: serde_json::Value = serde_json::from_str(line).ok()?;
    let ts = v
        .get("timestamp")
        .and_then(|t| t.as_str())
        .and_then(parse_iso8601_utc_secs)
        .or_else(|| v.get("ts").and_then(|t| t.as_u64()))?;
    let usage = v
        .pointer("/payload/info/last_token_usage")
        .or_else(|| v.get("usage"));
    let tokens = usage
        .map(|u| {
            u.get("input_tokens").and_then(|x| x.as_u64()).unwrap_or(0)
                + u.get("output_tokens").and_then(|x| x.as_u64()).unwrap_or(0)
        })
        .unwrap_or(0);
    Some(TelemetryLineEvent {
        ts,
        turn_delta: 1,
        tokens,
    })
}

fn read_file_metadata(path: &Path) -> Option<(u64, u64)> {
    let meta = fs::metadata(path).ok()?;
    let mtime = meta
        .modified()
        .ok()?
        .duration_since(UNIX_EPOCH)
        .ok()
        .map(|d| d.as_secs())?;
    Some((meta.len(), mtime))
}

fn modified_secs(path: &Path) -> Option<u64> {
    read_file_metadata(path).map(|(_, m)| m)
}

fn update_last_active(acc: &mut WindowAccum, mtime_secs: u64) {
    let ms = mtime_secs.saturating_mul(1000);
    if acc.last_active_ms.is_none_or(|prev| ms > prev) {
        acc.last_active_ms = Some(ms);
    }
}

fn scan_jsonl_file_incremental(
    path: &Path,
    now_secs: u64,
    parser: fn(&str) -> Option<TelemetryLineEvent>,
    cache: &mut HashMap<PathBuf, CachedJsonlFile>,
) -> Vec<TelemetryLineEvent> {
    let Some((file_len, mtime)) = read_file_metadata(path) else {
        cache.remove(path);
        return Vec::new();
    };
    if now_secs.saturating_sub(mtime) > 7 * 86400 {
        cache.remove(path);
        return Vec::new();
    }

    if let Some(prev) = cache.get(path) {
        if prev.file_len == file_len && prev.mtime_secs == mtime {
            return prev.events.clone();
        }
    }

    let mut entry = match cache.get(path) {
        Some(prev) if file_len >= prev.parsed_offset => prev.clone(),
        _ => CachedJsonlFile {
            file_len: 0,
            parsed_offset: 0,
            mtime_secs: mtime,
            events: Vec::new(),
        },
    };

    if file_len > entry.parsed_offset {
        if let Ok(mut file) = File::open(path) {
            if file.seek(SeekFrom::Start(entry.parsed_offset)).is_ok() {
                let mut reader = BufReader::new(file);
                let mut raw = Vec::with_capacity(2048);
                while let Ok(n) = reader.read_until(b'\n', &mut raw) {
                    if n == 0 || !raw.ends_with(b"\n") {
                        break;
                    }
                    entry.parsed_offset = entry.parsed_offset.saturating_add(n as u64);
                    if let Ok(text) = std::str::from_utf8(&raw) {
                        if let Some(ev) = parser(text) {
                            entry.events.push(ev);
                        }
                    }
                    raw.clear();
                }
            }
        }
    }
    entry.file_len = file_len;
    entry.mtime_secs = mtime;

    let min_keep_ts = now_secs.saturating_sub(8 * 86400);
    let max_valid_ts = now_secs.saturating_add(300);
    entry
        .events
        .retain(|ev| ev.ts >= min_keep_ts && ev.ts <= max_valid_ts);

    let out = entry.events.clone();
    cache.insert(path.to_path_buf(), entry);
    out
}

fn scan_jsonl_file(
    path: &Path,
    now_secs: u64,
    parser: fn(&str) -> Option<TelemetryLineEvent>,
    session: Option<&crate::ai_quota_account::AgentSessionState>,
    acc: &mut WindowAccum,
    cache: &mut HashMap<PathBuf, CachedJsonlFile>,
) {
    let events = scan_jsonl_file_incremental(path, now_secs, parser, cache);
    let max_valid_ts = now_secs.saturating_add(300);
    for ev in events {
        if ev.ts > max_valid_ts {
            continue;
        }
        if session.is_some_and(|st| !crate::ai_quota_account::event_matches_session(st, ev.ts)) {
            continue;
        }
        let age = now_secs.saturating_sub(ev.ts);
        if age <= 7 * 86400 {
            acc.tokens_7d = acc.tokens_7d.saturating_add(ev.tokens);
            if ev.turn_delta > 0 {
                acc.turns_7d = acc.turns_7d.saturating_add(ev.turn_delta);
                if acc.oldest_7d_secs.is_none_or(|old| ev.ts < old) {
                    acc.oldest_7d_secs = Some(ev.ts);
                }
            }
            if age <= 24 * 3600 {
                acc.tokens_24h = acc.tokens_24h.saturating_add(ev.tokens);
                if ev.turn_delta > 0 {
                    acc.turns_24h = acc.turns_24h.saturating_add(ev.turn_delta);
                }
                if age <= 5 * 3600 {
                    acc.tokens_5h = acc.tokens_5h.saturating_add(ev.tokens);
                    if ev.turn_delta > 0 {
                        acc.turns_5h = acc.turns_5h.saturating_add(ev.turn_delta);
                        if acc.oldest_5h_secs.is_none_or(|old| ev.ts < old) {
                            acc.oldest_5h_secs = Some(ev.ts);
                        }
                    }
                }
            }
            update_last_active(acc, ev.ts);
        }
    }
}

fn has_any_extension_file(dir: &Path, ext: &str, depth: u8) -> bool {
    if depth == 0 || !dir.is_dir() {
        return false;
    }
    let Ok(entries) = fs::read_dir(dir) else {
        return false;
    };
    for entry in entries.flatten() {
        let path = entry.path();
        if path.is_dir() {
            if has_any_extension_file(&path, ext, depth - 1) {
                return true;
            }
        } else if path
            .extension()
            .and_then(|e| e.to_str())
            .is_some_and(|e| e.eq_ignore_ascii_case(ext))
        {
            return true;
        }
    }
    false
}

fn cli_binary_exists(names: &[&str], extra_paths: &[PathBuf], ignore_substrings: &[&str]) -> bool {
    if extra_paths.iter().any(|p| p.is_file()) {
        return true;
    }
    let Some(path_var) = std::env::var_os("PATH") else {
        return false;
    };
    for dir in std::env::split_paths(&path_var) {
        let lower_dir = dir.to_string_lossy().to_ascii_lowercase();
        if ignore_substrings.iter().any(|s| lower_dir.contains(s)) {
            continue;
        }
        if names.iter().any(|name| dir.join(name).is_file()) {
            return true;
        }
    }
    false
}

fn collect_recent_extension_files(
    dir: &Path,
    ext: &str,
    depth: u8,
    now_secs: u64,
    out: &mut Vec<PathBuf>,
) {
    if depth == 0 || !dir.is_dir() {
        return;
    }
    let Ok(entries) = fs::read_dir(dir) else {
        return;
    };
    for entry in entries.flatten() {
        let path = entry.path();
        if path.is_dir() {
            collect_recent_extension_files(&path, ext, depth - 1, now_secs, out);
        } else if path
            .extension()
            .and_then(|e| e.to_str())
            .is_some_and(|e| e.eq_ignore_ascii_case(ext))
        {
            if modified_secs(&path).is_some_and(|m| now_secs.saturating_sub(m) <= 7 * 86400) {
                out.push(path);
            }
        }
    }
}

fn into_telemetry(
    id: &str,
    name: &str,
    installed: bool,
    mut acc: WindowAccum,
    account: &crate::ai_quota_account::DetectedAgentAccount,
    session: Option<&crate::ai_quota_account::AgentSessionState>,
    now_secs: u64,
) -> LocalAiAgentTelemetry {
    let session_started_at_secs =
        session.and_then(crate::ai_quota_account::current_session_start_secs);
    if let Some(start_secs) = session_started_at_secs {
        let start_ms = start_secs.saturating_mul(1000);
        if installed && acc.last_active_ms.is_none_or(|ms| ms < start_ms) {
            acc.last_active_ms = Some(start_ms);
        }
    }

    let reset = acc
        .oldest_5h_secs
        .map(|old| old.saturating_add(5 * 3600).saturating_sub(now_secs));
    let reset_7d = acc
        .oldest_7d_secs
        .map(|old| old.saturating_add(7 * 86400).saturating_sub(now_secs));
    let account_id = session
        .and_then(|s| s.active_fingerprint.clone())
        .or_else(|| account.fingerprint.clone());

    LocalAiAgentTelemetry {
        id: id.to_string(),
        name: name.to_string(),
        installed,
        window_5h_turns: acc.turns_5h,
        window_5h_tokens: acc.tokens_5h,
        window_7d_turns: acc.turns_7d,
        window_7d_tokens: acc.tokens_7d,
        today_turns: acc.turns_24h,
        today_tokens: acc.tokens_24h,
        window_reset_in_secs: reset,
        window_7d_reset_in_secs: reset_7d,
        last_active_ms: acc.last_active_ms,
        account_id,
        account_label: account.display_label.clone(),
        account_plan: account.plan_label.clone(),
        session_started_at_secs,
    }
}

pub fn scan_all_local_agents() -> Vec<LocalAiAgentTelemetry> {
    let home = std::env::var_os("USERPROFILE").map(PathBuf::from);
    let appdata = std::env::var_os("APPDATA").map(PathBuf::from);
    let localapp = std::env::var_os("LOCALAPPDATA").map(PathBuf::from);
    let now_secs = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0);

    let agent_ids = ["antigravity", "claude_code", "cursor", "codex", "copilot"];
    let mut accounts: HashMap<&'static str, crate::ai_quota_account::DetectedAgentAccount> =
        HashMap::with_capacity(agent_ids.len());
    let mut detected_fps: Vec<(String, Option<String>)> = Vec::with_capacity(agent_ids.len());
    for id in agent_ids {
        let info =
            crate::ai_quota_account::detect_agent_account(id, home.as_deref(), appdata.as_deref());
        detected_fps.push((id.to_string(), info.fingerprint.clone()));
        accounts.insert(id, info);
    }
    let sessions = crate::ai_quota_account::sync_all_agent_sessions(&detected_fps, now_secs);

    let file_cache_lock = FILE_SCAN_CACHE.get_or_init(|| Mutex::new(HashMap::new()));
    let mut file_cache = file_cache_lock.lock().unwrap_or_else(|e| e.into_inner());
    let cutoff_7d = now_secs.saturating_sub(7 * 86400);
    file_cache.retain(|_, v| v.mtime_secs >= cutoff_7d);

    // 1. Google Antigravity
    let mut ag_acc = WindowAccum::default();
    let ag_brain = home
        .as_ref()
        .map(|h| h.join(".gemini").join("antigravity").join("brain"));
    let mut ag_has_jsonl = false;
    if let Some(brain_dir) = ag_brain.filter(|p| p.is_dir()) {
        if let Ok(dirs) = fs::read_dir(&brain_dir) {
            for entry in dirs.flatten() {
                let transcript = entry
                    .path()
                    .join(".system_generated")
                    .join("logs")
                    .join("transcript.jsonl");
                if transcript.is_file() {
                    ag_has_jsonl = true;
                    scan_jsonl_file(
                        &transcript,
                        now_secs,
                        parse_antigravity_transcript_line,
                        sessions.get("antigravity"),
                        &mut ag_acc,
                        &mut file_cache,
                    );
                }
            }
        }
    }
    let ag_extra_bins: Vec<PathBuf> = localapp
        .iter()
        .flat_map(|l| {
            [
                l.join("Programs")
                    .join("Antigravity IDE")
                    .join("Antigravity IDE.exe"),
                l.join("Programs")
                    .join("Antigravity")
                    .join("Antigravity.exe"),
                l.join("Programs")
                    .join("Antigravity")
                    .join("bin")
                    .join("antigravity.cmd"),
            ]
        })
        .collect();
    let ag_installed = ag_has_jsonl
        || cli_binary_exists(
            &["antigravity.exe", "antigravity.cmd", "agy.exe", "agy.cmd"],
            &ag_extra_bins,
            &[],
        );

    // 2. Claude Code
    let mut cc_acc = WindowAccum::default();
    let cc_dir = crate::ai_quota_account::resolve_claude_config_dir(home.as_deref());
    let cc_proj_dir = cc_dir.as_ref().map(|d| d.join("projects"));
    let cc_has_jsonl = cc_proj_dir
        .as_ref()
        .is_some_and(|d| has_any_extension_file(d, "jsonl", 4));
    let mut cc_extra_bins = Vec::new();
    if let Some(h) = &home {
        cc_extra_bins.push(h.join(".local").join("bin").join("claude.exe"));
    }
    if let Some(a) = &appdata {
        cc_extra_bins.push(a.join("npm").join("claude.cmd"));
    }
    if let Some(l) = &localapp {
        cc_extra_bins.push(l.join("Programs").join("claude").join("claude.exe"));
    }
    let cc_installed = cc_has_jsonl
        || cli_binary_exists(
            &["claude.exe", "claude.cmd", "claude.bat"],
            &cc_extra_bins,
            &[],
        );
    if let Some(proj_dir) = cc_proj_dir {
        let mut files = Vec::new();
        collect_recent_extension_files(&proj_dir, "jsonl", 4, now_secs, &mut files);
        for f in files {
            scan_jsonl_file(
                &f,
                now_secs,
                parse_claude_jsonl_line,
                sessions.get("claude_code"),
                &mut cc_acc,
                &mut file_cache,
            );
        }
    }

    // 3. Cursor
    let mut cur_acc = WindowAccum::default();
    let cur_home = home.as_ref().map(|h| h.join(".cursor"));
    let cur_has_jsonl = cur_home
        .as_ref()
        .is_some_and(|c| has_any_extension_file(&c.join("projects"), "jsonl", 4));
    let cur_extra_bins: Vec<PathBuf> = localapp
        .iter()
        .flat_map(|l| {
            [
                l.join("Programs").join("cursor").join("Cursor.exe"),
                l.join("Programs").join("Cursor").join("Cursor.exe"),
                l.join("Programs")
                    .join("cursor")
                    .join("resources")
                    .join("app")
                    .join("bin")
                    .join("cursor.cmd"),
            ]
        })
        .collect();
    let cur_installed =
        cur_has_jsonl || cli_binary_exists(&["cursor.exe", "cursor.cmd"], &cur_extra_bins, &[]);
    if cur_installed {
        if let Some(gs) = appdata
            .as_ref()
            .map(|a| a.join("Cursor").join("User").join("globalStorage"))
        {
            if let Some(m) = modified_secs(&gs) {
                if sessions
                    .get("cursor")
                    .is_none_or(|st| crate::ai_quota_account::event_matches_session(st, m))
                {
                    update_last_active(&mut cur_acc, m);
                }
            }
        }
    }

    // 4. OpenAI Codex
    let mut codex_acc = WindowAccum::default();
    let codex_dir = crate::ai_quota_account::resolve_codex_home_dir(home.as_deref());
    let codex_has_jsonl = codex_dir
        .as_ref()
        .is_some_and(|cd| has_any_extension_file(cd, "jsonl", 4));
    let mut codex_extra_bins = Vec::new();
    if let Some(h) = &home {
        codex_extra_bins.push(h.join(".local").join("bin").join("codex.exe"));
    }
    if let Some(a) = &appdata {
        codex_extra_bins.push(a.join("npm").join("codex.cmd"));
    }
    let codex_installed =
        codex_has_jsonl || cli_binary_exists(&["codex.exe", "codex.cmd"], &codex_extra_bins, &[]);
    if let Some(cd) = codex_dir {
        let mut files = Vec::new();
        collect_recent_extension_files(&cd, "jsonl", 4, now_secs, &mut files);
        for f in files {
            scan_jsonl_file(
                &f,
                now_secs,
                parse_codex_jsonl_line,
                sessions.get("codex"),
                &mut codex_acc,
                &mut file_cache,
            );
        }
    }

    // 5. GitHub Copilot
    let mut copilot_acc = WindowAccum::default();
    let copilot_gs = appdata.as_ref().map(|a| {
        a.join("Code")
            .join("User")
            .join("globalStorage")
            .join("github.copilot-chat")
    });
    let copilot_home = home.as_ref().map(|h| h.join(".copilot"));
    let copilot_has_jsonl = copilot_home
        .as_ref()
        .is_some_and(|p| has_any_extension_file(p, "jsonl", 3))
        || copilot_gs
            .as_ref()
            .is_some_and(|p| has_any_extension_file(p, "jsonl", 3));
    let vscode_has_copilot = home.as_ref().is_some_and(|h| {
        fs::read_dir(h.join(".vscode").join("extensions"))
            .ok()
            .into_iter()
            .flatten()
            .flatten()
            .any(|e| {
                e.file_name()
                    .to_string_lossy()
                    .to_ascii_lowercase()
                    .starts_with("github.copilot")
            })
    });
    let mut copilot_extra_bins = Vec::new();
    if let Some(h) = &home {
        copilot_extra_bins.push(h.join(".local").join("bin").join("copilot.exe"));
    }
    if let Some(a) = &appdata {
        copilot_extra_bins.push(a.join("npm").join("copilot.cmd"));
        copilot_extra_bins.push(a.join("npm").join("github-copilot-cli.cmd"));
    }
    let copilot_installed = copilot_has_jsonl
        || vscode_has_copilot
        || cli_binary_exists(
            &["copilot.exe", "copilot.cmd", "github-copilot-cli.cmd"],
            &copilot_extra_bins,
            &["copilot-shim"],
        );
    if copilot_installed {
        if let Some(gs) = copilot_gs.filter(|p| p.is_dir()) {
            if let Some(m) = modified_secs(&gs) {
                if sessions
                    .get("copilot")
                    .is_none_or(|st| crate::ai_quota_account::event_matches_session(st, m))
                {
                    update_last_active(&mut copilot_acc, m);
                }
            }
        }
    }

    vec![
        into_telemetry(
            "antigravity",
            "Antigravity",
            ag_installed,
            ag_acc,
            &accounts["antigravity"],
            sessions.get("antigravity"),
            now_secs,
        ),
        into_telemetry(
            "claude_code",
            "Claude Code",
            cc_installed,
            cc_acc,
            &accounts["claude_code"],
            sessions.get("claude_code"),
            now_secs,
        ),
        into_telemetry(
            "cursor",
            "Cursor",
            cur_installed,
            cur_acc,
            &accounts["cursor"],
            sessions.get("cursor"),
            now_secs,
        ),
        into_telemetry(
            "codex",
            "Codex",
            codex_installed,
            codex_acc,
            &accounts["codex"],
            sessions.get("codex"),
            now_secs,
        ),
        into_telemetry(
            "copilot",
            "GitHub Copilot",
            copilot_installed,
            copilot_acc,
            &accounts["copilot"],
            sessions.get("copilot"),
            now_secs,
        ),
    ]
}

pub fn refresh_telemetry_cache_now() -> Vec<LocalAiAgentTelemetry> {
    let scan_lock = TELEMETRY_SCAN_MUTEX.get_or_init(|| Mutex::new(()));
    let _scan_guard = scan_lock.lock().unwrap_or_else(|e| e.into_inner());
    let snapshot = scan_all_local_agents();
    let cache = TELEMETRY_CACHE.get_or_init(|| Mutex::new(None));
    if let Ok(mut guard) = cache.lock() {
        *guard = Some((Instant::now(), snapshot.clone()));
    }
    snapshot
}

#[tauri::command]
pub async fn get_local_ai_agents_telemetry(
    force_refresh: Option<bool>,
) -> Vec<LocalAiAgentTelemetry> {
    let force = force_refresh.unwrap_or(false);
    let cache = TELEMETRY_CACHE.get_or_init(|| Mutex::new(None));
    if !force {
        if let Ok(guard) = cache.lock() {
            if let Some((fetched_at, data)) = &*guard {
                if fetched_at.elapsed() < Duration::from_millis(500) {
                    return data.clone();
                }
            }
        }
    }

    tauri::async_runtime::spawn_blocking(refresh_telemetry_cache_now)
        .await
        .unwrap_or_default()
}

#[tauri::command]
pub async fn reset_ai_agent_usage_session(
    app: tauri::AppHandle,
    agent_id: String,
) -> Vec<LocalAiAgentTelemetry> {
    let snapshot = tauri::async_runtime::spawn_blocking(move || {
        let home = std::env::var_os("USERPROFILE").map(PathBuf::from);
        let appdata = std::env::var_os("APPDATA").map(PathBuf::from);
        let now_secs = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map(|d| d.as_secs())
            .unwrap_or(0);
        let detected = crate::ai_quota_account::detect_agent_account(
            &agent_id,
            home.as_deref(),
            appdata.as_deref(),
        );
        crate::ai_quota_account::trigger_manual_agent_session_reset(
            &agent_id,
            detected.fingerprint.as_deref(),
            now_secs,
        );
        refresh_telemetry_cache_now()
    })
    .await
    .unwrap_or_default();

    let _ = app.emit("gili://ai-quota-updated", &snapshot);
    snapshot
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Write;

    #[test]
    fn test_parse_iso8601_utc_secs_variants() {
        let z = parse_iso8601_utc_secs("2026-11-17T10:00:00Z").unwrap();
        let frac = parse_iso8601_utc_secs("2026-11-17T10:00:00.456Z").unwrap();
        let wib = parse_iso8601_utc_secs("2026-11-17T17:00:00+07:00").unwrap();
        assert_eq!(z, frac);
        assert_eq!(z, wib);
        assert!(parse_iso8601_utc_secs("invalid").is_none());
    }

    #[test]
    fn test_parse_antigravity_and_claude_jsonl_lines() {
        let user_line = r#"{"type":"USER_INPUT","source":"USER_EXPLICIT","created_at":"2026-11-17T09:59:00Z","content":"hello"}"#;
        let user_ev = parse_antigravity_transcript_line(user_line).unwrap();
        assert_eq!(
            user_ev.ts,
            parse_iso8601_utc_secs("2026-11-17T09:59:00Z").unwrap()
        );
        assert_eq!(user_ev.turn_delta, 1);
        assert_eq!(user_ev.tokens, 0);

        let ag_line = r#"{"type":"PLANNER_RESPONSE","created_at":"2026-11-17T10:00:00Z","input_tokens":1200,"output_tokens":340}"#;
        let ag_ev = parse_antigravity_transcript_line(ag_line).unwrap();
        assert_eq!(
            ag_ev.ts,
            parse_iso8601_utc_secs("2026-11-17T10:00:00Z").unwrap()
        );
        assert_eq!(ag_ev.turn_delta, 0);
        assert_eq!(ag_ev.tokens, 1540);
        assert!(parse_antigravity_transcript_line(r#"{"type":"SYSTEM_MESSAGE"}"#).is_none());

        let cc_line = r#"{"type":"assistant","timestamp":"2026-11-17T10:05:00Z","message":{"role":"assistant","usage":{"input_tokens":800,"output_tokens":200}}}"#;
        let cc_ev = parse_claude_jsonl_line(cc_line).unwrap();
        assert_eq!(
            cc_ev.ts,
            parse_iso8601_utc_secs("2026-11-17T10:05:00Z").unwrap()
        );
        assert_eq!(cc_ev.turn_delta, 1);
        assert_eq!(cc_ev.tokens, 1000);
    }

    #[test]
    fn test_incremental_scan_reads_appended_lines_without_reparse() {
        let p = std::env::temp_dir().join(format!(
            "gili_inc_scan_test_{}_{}.jsonl",
            std::process::id(),
            SystemTime::now()
                .duration_since(UNIX_EPOCH)
                .unwrap()
                .as_nanos()
        ));
        struct RemoveGuard(PathBuf);
        impl Drop for RemoveGuard {
            fn drop(&mut self) {
                let _ = fs::remove_file(&self.0);
            }
        }
        let _guard = RemoveGuard(p.clone());

        let now_secs = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_secs();
        let t1 = format!(
            r#"{{"type":"USER_INPUT","source":"USER_EXPLICIT","created_at":"{}"}}"#,
            parse_iso8601_for_test(now_secs.saturating_sub(120))
        );

        fs::write(&p, format!("{}\n", t1)).unwrap();
        let mut cache = HashMap::new();
        let evs1 = scan_jsonl_file_incremental(
            &p,
            now_secs,
            parse_antigravity_transcript_line,
            &mut cache,
        );
        assert_eq!(evs1.len(), 1);
        let first_offset = cache.get(&p).unwrap().parsed_offset;
        assert!(first_offset > 0);

        // Write partial line without newline -> must not duplicate or lose once flushed
        let mut f = fs::OpenOptions::new().append(true).open(&p).unwrap();
        let t2 = format!(
            r#"{{"type":"USER_INPUT","source":"USER_EXPLICIT","created_at":"{}"}}"#,
            parse_iso8601_for_test(now_secs.saturating_sub(30))
        );
        let half = &t2[..t2.len() / 2];
        write!(f, "{}", half).unwrap();
        f.flush().unwrap();
        let evs2 = scan_jsonl_file_incremental(
            &p,
            now_secs,
            parse_antigravity_transcript_line,
            &mut cache,
        );
        assert_eq!(evs2.len(), 1);
        assert_eq!(cache.get(&p).unwrap().parsed_offset, first_offset);

        // Complete the newline + inject a future-dated entry (> now + 300s) which must be ignored
        let future_line = format!(
            r#"{{"type":"USER_INPUT","source":"USER_EXPLICIT","created_at":"{}"}}"#,
            parse_iso8601_for_test(now_secs.saturating_add(86400))
        );
        writeln!(f, "{}\n{}", &t2[t2.len() / 2..], future_line).unwrap();
        f.flush().unwrap();
        let evs3 = scan_jsonl_file_incremental(
            &p,
            now_secs,
            parse_antigravity_transcript_line,
            &mut cache,
        );
        assert_eq!(evs3.len(), 2);
        assert!(cache.get(&p).unwrap().parsed_offset > first_offset);
    }

    fn parse_iso8601_for_test(secs: u64) -> String {
        let days = (secs / 86400) as i64;
        let rem = secs % 86400;
        let h = rem / 3600;
        let m = (rem % 3600) / 60;
        let s = rem % 60;
        let z = days + 719468;
        let era = if z >= 0 { z } else { z - 146096 } / 146097;
        let doe = z - era * 146097;
        let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
        let y = yoe + era * 400;
        let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
        let mp = (5 * doy + 2) / 153;
        let d = doy - (153 * mp + 2) / 5 + 1;
        let mo = mp + if mp < 10 { 3 } else { -9 };
        let yr = y + if mo <= 2 { 1 } else { 0 };
        format!("{:04}-{:02}-{:02}T{:02}:{:02}:{:02}Z", yr, mo, d, h, m, s)
    }

    #[test]
    fn test_get_local_ai_agents_telemetry_live() {
        let items = tauri::async_runtime::block_on(get_local_ai_agents_telemetry(Some(true)));
        assert_eq!(items.len(), 5);
        for a in &items {
            println!(
                "{}: installed={}, acct={:?} ({:?}), 5h_turns={}, 5h_tokens={}, 7d_turns={}, 7d_tokens={}",
                a.id,
                a.installed,
                a.account_id,
                a.account_label,
                a.window_5h_turns,
                a.window_5h_tokens,
                a.window_7d_turns,
                a.window_7d_tokens
            );
        }
        assert!(items.iter().any(|a| a.id == "antigravity"));
        assert!(items.iter().any(|a| a.id == "claude_code"));
        assert!(items.iter().any(|a| a.id == "cursor"));
        assert!(items.iter().any(|a| a.id == "codex"));
        assert!(items.iter().any(|a| a.id == "copilot"));
    }
}
