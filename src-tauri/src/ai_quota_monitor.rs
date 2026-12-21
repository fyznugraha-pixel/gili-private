use serde::{Deserialize, Serialize};
use serde_json::{json, Map, Value};
use std::fs;
use std::io::{BufRead, BufReader};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

const CACHE_TTL_SECS: u64 = 6;
const FIVE_HOURS_SECS: u64 = 5 * 3600;
const ONE_DAY_SECS: u64 = 24 * 3600;
const SEVEN_DAYS_SECS: u64 = 7 * 24 * 3600;

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct AiProviderQuota {
    pub id: String,
    pub name: String,
    pub short_code: String,
    /// "live" | "local_tokens" | "hook_ready" | "not_detected"
    pub status: String,
    /// "statusline" | "session_log" | "local_activity" | "none"
    pub source: String,
    pub primary_label: String,
    pub primary_remaining_pct: Option<f32>,
    pub primary_reset_text: String,
    pub secondary_label: String,
    pub secondary_remaining_pct: Option<f32>,
    pub secondary_reset_text: String,
    pub context_used_pct: Option<f32>,
    pub tokens_5h: u64,
    pub tokens_today: u64,
    pub model_name: String,
    pub hook_installed: bool,
    pub hook_supported: bool,
    pub enabled_in_bar: bool,
    pub detail_text: String,
    pub updated_at_ms: u64,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct AiQuotaSnapshot {
    pub providers: Vec<AiProviderQuota>,
    pub visible_providers: Vec<String>,
    pub summary_primary: String,
    pub summary_secondary: String,
    pub summary_compact: String,
    pub overall_remaining_ratio: f32,
    pub lowest_provider: String,
    pub alert: bool,
    pub updated_at_ms: u64,
}

struct CachedQuota {
    fetched_at: Instant,
    is_id: bool,
    snapshot: AiQuotaSnapshot,
}

static QUOTA_CACHE: OnceLock<Mutex<Option<CachedQuota>>> = OnceLock::new();
static WATCHER_STARTED: AtomicBool = AtomicBool::new(false);
static LAST_SOURCE_FINGERPRINT: AtomicU64 = AtomicU64::new(0);

fn cache_lock() -> &'static Mutex<Option<CachedQuota>> {
    QUOTA_CACHE.get_or_init(|| Mutex::new(None))
}

fn now_epoch_secs() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_secs())
        .unwrap_or(0)
}

fn now_epoch_ms() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map(|d| d.as_millis() as u64)
        .unwrap_or(0)
}

fn user_home_dir() -> PathBuf {
    std::env::var_os("USERPROFILE")
        .or_else(|| std::env::var_os("HOME"))
        .map(PathBuf::from)
        .unwrap_or_else(|| PathBuf::from("."))
}

fn gili_ai_quota_dir() -> PathBuf {
    let base = std::env::var_os("LOCALAPPDATA")
        .map(PathBuf::from)
        .unwrap_or_else(std::env::temp_dir);
    base.join("gili").join("ai_quota")
}

fn ensure_quota_dir() -> Result<PathBuf, String> {
    let dir = gili_ai_quota_dir();
    fs::create_dir_all(&dir).map_err(|e| format!("Gagal membuat folder ai_quota: {}", e))?;
    Ok(dir)
}

fn claude_root_dir() -> PathBuf {
    std::env::var_os("CLAUDE_CONFIG_DIR")
        .map(PathBuf::from)
        .unwrap_or_else(|| user_home_dir().join(".claude"))
}

fn codex_root_dir() -> PathBuf {
    std::env::var_os("CODEX_HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|| user_home_dir().join(".codex"))
}

fn antigravity_cli_dir() -> PathBuf {
    user_home_dir().join(".gemini").join("antigravity-cli")
}

fn antigravity_brain_dir() -> PathBuf {
    user_home_dir().join(".gemini").join("antigravity").join("brain")
}

// Howard Hinnant's civil-to-days algorithm (UTC, zero external dependencies).
fn days_from_civil(y: i64, m: u32, d: u32) -> i64 {
    let y = y - if m <= 2 { 1 } else { 0 };
    let era = if y >= 0 { y } else { y - 399 } / 400;
    let yoe = (y - era * 400) as u64;
    let m = m as u64;
    let d = d as u64;
    let doy = (153 * (if m > 2 { m - 3 } else { m + 9 }) + 2) / 5 + d - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    era * 146_097 + doe as i64 - 719_468
}

fn parse_iso8601_utc_secs(s: &str) -> Option<u64> {
    let b = s.trim().as_bytes();
    if b.len() < 19 {
        return None;
    }
    let parse_u = |range: std::ops::Range<usize>| -> Option<u32> {
        std::str::from_utf8(b.get(range)?).ok()?.parse::<u32>().ok()
    };
    let year = std::str::from_utf8(b.get(0..4)?).ok()?.parse::<i64>().ok()?;
    let month = parse_u(5..7)?;
    let day = parse_u(8..10)?;
    let hour = parse_u(11..13)?;
    let min = parse_u(14..16)?;
    let sec = parse_u(17..19)?;
    if !(1..=12).contains(&month) || !(1..=31).contains(&day) || hour > 23 || min > 59 || sec > 60 {
        return None;
    }
    let days = days_from_civil(year, month, day);
    let secs = days * 86_400 + (hour as i64) * 3_600 + (min as i64) * 60 + (sec as i64);
    if secs < 0 {
        return None;
    }
    Some(secs as u64)
}

fn format_reset_countdown(secs_left: Option<u64>, is_id: bool) -> String {
    let Some(s) = secs_left else {
        return String::new();
    };
    if s == 0 {
        return "Reset".to_string();
    }
    let days = s / 86_400;
    let hours = (s % 86_400) / 3_600;
    let mins = (s % 3_600) / 60;
    if days > 0 {
        if is_id {
            format!("{}h {}j", days, hours)
        } else {
            format!("{}d {}h", days, hours)
        }
    } else if hours > 0 {
        if is_id {
            format!("{}j {}m", hours, mins)
        } else {
            format!("{}h {}m", hours, mins)
        }
    } else {
        format!("{}m", mins.max(1))
    }
}

pub fn format_token_count(tokens: u64) -> String {
    if tokens >= 1_000_000 {
        format!("{:.1}M", tokens as f64 / 1_000_000.0)
    } else if tokens >= 1_000 {
        format!("{:.0}K", tokens as f64 / 1_000.0)
    } else {
        tokens.to_string()
    }
}

fn file_mtime_secs(path: &Path) -> u64 {
    fs::metadata(path)
        .and_then(|m| m.modified())
        .ok()
        .and_then(|t| t.duration_since(UNIX_EPOCH).ok())
        .map(|d| d.as_secs())
        .unwrap_or(0)
}

fn collect_recent_jsonl_files(
    dir: &Path,
    prefix: Option<&str>,
    cutoff_secs: u64,
    max_depth: usize,
    out: &mut Vec<(u64, PathBuf)>,
) {
    if max_depth == 0 {
        return;
    }
    let Ok(entries) = fs::read_dir(dir) else {
        return;
    };
    for entry in entries.flatten() {
        let path = entry.path();
        let Ok(meta) = entry.metadata() else {
            continue;
        };
        if meta.is_dir() {
            collect_recent_jsonl_files(&path, prefix, cutoff_secs, max_depth - 1, out);
        } else if meta.is_file() {
            let name = entry.file_name();
            let Some(name_s) = name.to_str() else {
                continue;
            };
            if !name_s.ends_with(".jsonl") {
                continue;
            }
            if let Some(p) = prefix {
                if !name_s.starts_with(p) {
                    continue;
                }
            }
            let mtime = meta
                .modified()
                .ok()
                .and_then(|t| t.duration_since(UNIX_EPOCH).ok())
                .map(|d| d.as_secs())
                .unwrap_or(0);
            if mtime >= cutoff_secs {
                out.push((mtime, path));
            }
        }
    }
}

fn read_json_file(path: &Path) -> Option<Value> {
    let text = fs::read_to_string(path).ok()?;
    let trimmed = text.trim_start_matches('\u{feff}').trim();
    if trimmed.is_empty() {
        return None;
    }
    serde_json::from_str::<Value>(trimmed).ok()
}

fn check_hook_in_settings(settings_path: &Path, marker: &str) -> bool {
    let Some(val) = read_json_file(settings_path) else {
        return false;
    };
    let Some(sl) = val.get("statusLine") else {
        return false;
    };
    if sl.get("enabled").and_then(|v| v.as_bool()) == Some(false) {
        return false;
    }
    sl.get("command")
        .and_then(|v| v.as_str())
        .map(|cmd| cmd.to_ascii_lowercase().contains(&marker.to_ascii_lowercase()))
        .unwrap_or(false)
}

fn extract_bridge_updated_secs(val: &Value, path: &Path) -> u64 {
    if let Some(ms) = val.get("gili_updated_at_ms").and_then(|v| v.as_u64()) {
        return ms / 1000;
    }
    file_mtime_secs(path)
}

fn shorten_model_name(raw: &str) -> String {
    let trimmed = raw.trim();
    if trimmed.is_empty() {
        return String::new();
    }
    if trimmed.len() <= 26 {
        return trimmed.to_string();
    }
    trimmed.chars().take(25).collect::<String>() + "\u{2026}"
}

// --- 1. Claude Code Reader (Bridge StatusLine JSON + ~/.claude/projects JSONL) ---

fn scan_claude_local_tokens(now_s: u64) -> (u64, u64, String, u64) {
    let projects_dir = claude_root_dir().join("projects");
    if !projects_dir.exists() {
        return (0, 0, String::new(), 0);
    }
    let cutoff_24h = now_s.saturating_sub(ONE_DAY_SECS);
    let cutoff_5h = now_s.saturating_sub(FIVE_HOURS_SECS);
    let mut files = Vec::new();
    collect_recent_jsonl_files(&projects_dir, None, cutoff_24h, 4, &mut files);
    files.sort_by(|a, b| b.0.cmp(&a.0));
    files.truncate(40);

    let mut tokens_5h = 0u64;
    let mut tokens_today = 0u64;
    let mut latest_model = String::new();
    let mut latest_ts = 0u64;

    for (mtime, path) in files {
        let Ok(file) = fs::File::open(&path) else {
            continue;
        };
        let reader = BufReader::new(file);
        for line in reader.lines().map_while(Result::ok) {
            if !line.contains("\"usage\"") {
                continue;
            }
            let Ok(v) = serde_json::from_str::<Value>(&line) else {
                continue;
            };
            let msg = v.get("message").unwrap_or(&v);
            let Some(usage) = msg.get("usage") else {
                continue;
            };
            let inp = usage.get("input_tokens").and_then(|x| x.as_u64()).unwrap_or(0);
            let out = usage.get("output_tokens").and_then(|x| x.as_u64()).unwrap_or(0);
            let cw = usage
                .get("cache_creation_input_tokens")
                .and_then(|x| x.as_u64())
                .unwrap_or(0);
            let cr = usage
                .get("cache_read_input_tokens")
                .and_then(|x| x.as_u64())
                .unwrap_or(0);
            let total = inp + out + cw + cr;
            if total == 0 {
                continue;
            }
            let ts = v
                .get("timestamp")
                .and_then(|x| x.as_str())
                .and_then(parse_iso8601_utc_secs)
                .unwrap_or(mtime);
            if ts >= cutoff_24h {
                tokens_today = tokens_today.saturating_add(total);
            }
            if ts >= cutoff_5h {
                tokens_5h = tokens_5h.saturating_add(total);
            }
            if ts >= latest_ts {
                latest_ts = ts;
                if let Some(m) = msg.get("model").and_then(|x| x.as_str()) {
                    if !m.trim().is_empty() {
                        latest_model = shorten_model_name(m);
                    }
                }
            }
        }
    }

    (tokens_5h, tokens_today, latest_model, latest_ts)
}

fn read_claude_provider(now_s: u64, is_id: bool) -> AiProviderQuota {
    let claude_dir = claude_root_dir();
    let settings_path = claude_dir.join("settings.json");
    let hook_installed = check_hook_in_settings(&settings_path, "gili_claude_statusline");
    let bridge_path = gili_ai_quota_dir().join("claude.json");
    let (mut tokens_5h, mut tokens_today, mut model_name, local_ts) = scan_claude_local_tokens(now_s);

    let mut primary_remaining: Option<f32> = None;
    let mut primary_reset_text = String::new();
    let mut secondary_remaining: Option<f32> = None;
    let mut secondary_reset_text = String::new();
    let mut context_used: Option<f32> = None;
    let mut updated_s = local_ts;
    let mut has_bridge_quota = false;

    if let Some(val) = read_json_file(&bridge_path) {
        let b_ts = extract_bridge_updated_secs(&val, &bridge_path);
        updated_s = updated_s.max(b_ts);

        if let Some(m) = val
            .pointer("/model/display_name")
            .or_else(|| val.pointer("/model/id"))
            .and_then(|x| x.as_str())
        {
            if !m.trim().is_empty() {
                model_name = shorten_model_name(m);
            }
        }

        if let Some(cw) = val.get("context_window") {
            context_used = cw
                .get("used_percentage")
                .and_then(|x| x.as_f64())
                .map(|x| x.clamp(0.0, 100.0) as f32);
            let cw_in = cw.get("total_input_tokens").and_then(|x| x.as_u64()).unwrap_or(0);
            let cw_out = cw.get("total_output_tokens").and_then(|x| x.as_u64()).unwrap_or(0);
            let cw_sum = cw_in.saturating_add(cw_out);
            if cw_sum > tokens_5h && now_s.saturating_sub(b_ts) < FIVE_HOURS_SECS {
                tokens_5h = cw_sum;
            }
            if cw_sum > tokens_today && now_s.saturating_sub(b_ts) < ONE_DAY_SECS {
                tokens_today = cw_sum;
            }
        }

        if let Some(rl) = val.get("rate_limits") {
            if let Some(fh) = rl.get("five_hour") {
                if let Some(used) = fh.get("used_percentage").and_then(|x| x.as_f64()) {
                    let resets_at = fh.get("resets_at").and_then(|x| x.as_u64());
                    let (rem, reset_str) = match resets_at {
                        Some(ra) if ra <= now_s => (100.0f32, "Reset".to_string()),
                        Some(ra) => (
                            (100.0 - used).clamp(0.0, 100.0) as f32,
                            format_reset_countdown(Some(ra.saturating_sub(now_s)), is_id),
                        ),
                        None => ((100.0 - used).clamp(0.0, 100.0) as f32, String::new()),
                    };
                    primary_remaining = Some(rem);
                    primary_reset_text = reset_str;
                    has_bridge_quota = true;
                }
            }
            if let Some(sd) = rl.get("seven_day") {
                if let Some(used) = sd.get("used_percentage").and_then(|x| x.as_f64()) {
                    let resets_at = sd.get("resets_at").and_then(|x| x.as_u64());
                    let (rem, reset_str) = match resets_at {
                        Some(ra) if ra <= now_s => (100.0f32, "Reset".to_string()),
                        Some(ra) => (
                            (100.0 - used).clamp(0.0, 100.0) as f32,
                            format_reset_countdown(Some(ra.saturating_sub(now_s)), is_id),
                        ),
                        None => ((100.0 - used).clamp(0.0, 100.0) as f32, String::new()),
                    };
                    secondary_remaining = Some(rem);
                    secondary_reset_text = reset_str;
                    has_bridge_quota = true;
                }
            }
        }
    }

    let exists = claude_dir.exists();
    let (status, source, detail_text) = if has_bridge_quota {
        let p = primary_remaining.map(|v| format!("{:.0}%", v)).unwrap_or_else(|| "--".to_string());
        let s = secondary_remaining.map(|v| format!("{:.0}%", v)).unwrap_or_else(|| "--".to_string());
        let detail = if is_id {
            format!("5j: {} · 7h: {}", p, s)
        } else {
            format!("5h: {} · 7d: {}", p, s)
        };
        ("live", "statusline", detail)
    } else if tokens_today > 0 {
        let detail = if is_id {
            format!("5j: {} · Hari ini: {}", format_token_count(tokens_5h), format_token_count(tokens_today))
        } else {
            format!("5h: {} · Today: {}", format_token_count(tokens_5h), format_token_count(tokens_today))
        };
        ("local_tokens", "session_log", detail)
    } else if hook_installed {
        (
            "hook_ready",
            "statusline",
            if is_id {
                "Hook aktif · kirim 1 prompt di Claude".to_string()
            } else {
                "Hook ready · run 1 prompt in Claude".to_string()
            },
        )
    } else if exists {
        (
            "hook_ready",
            "none",
            if is_id {
                "Terdeteksi · pasang Hook untuk % kuota".to_string()
            } else {
                "Detected · enable Hook for live %".to_string()
            },
        )
    } else {
        (
            "not_detected",
            "none",
            if is_id {
                "Claude Code belum terdeteksi".to_string()
            } else {
                "Claude Code not detected".to_string()
            },
        )
    };

    AiProviderQuota {
        id: "claude".to_string(),
        name: "Claude".to_string(),
        short_code: "CL".to_string(),
        status: status.to_string(),
        source: source.to_string(),
        primary_label: if is_id { "5 Jam".to_string() } else { "5h Window".to_string() },
        primary_remaining_pct: primary_remaining,
        primary_reset_text,
        secondary_label: if is_id { "7 Hari".to_string() } else { "7d Weekly".to_string() },
        secondary_remaining_pct: secondary_remaining,
        secondary_reset_text,
        context_used_pct: context_used,
        tokens_5h,
        tokens_today,
        model_name,
        hook_installed,
        hook_supported: true,
        enabled_in_bar: true,
        detail_text,
        updated_at_ms: updated_s.saturating_mul(1000),
    }
}

// --- 2. Google Antigravity Reader (Bridge StatusLine JSON + ~/.gemini/antigravity/brain activity) ---

fn count_recent_antigravity_sessions(now_s: u64) -> (usize, u64) {
    let cutoff = now_s.saturating_sub(ONE_DAY_SECS);
    let mut count = 0usize;
    let mut latest = 0u64;

    for dir in [antigravity_brain_dir(), antigravity_cli_dir().join("conversations")] {
        let Ok(entries) = fs::read_dir(&dir) else {
            continue;
        };
        for entry in entries.flatten() {
            let mtime = entry
                .metadata()
                .ok()
                .and_then(|m| m.modified().ok())
                .and_then(|t| t.duration_since(UNIX_EPOCH).ok())
                .map(|d| d.as_secs())
                .unwrap_or(0);
            if mtime >= cutoff {
                count += 1;
                latest = latest.max(mtime);
            }
        }
    }
    (count, latest)
}

fn friendly_bucket_label(bucket_id: &str, is_id: bool) -> String {
    let lower = bucket_id.to_ascii_lowercase();
    if lower.contains("5h") || lower.contains("session") {
        if is_id { "5 Jam".to_string() } else { "5h Window".to_string() }
    } else if lower.contains("week") || lower.contains("7d") {
        if is_id { "Mingguan".to_string() } else { "Weekly".to_string() }
    } else if lower.contains("daily") || lower.contains("day") {
        if is_id { "Harian".to_string() } else { "Daily".to_string() }
    } else {
        bucket_id.chars().take(14).collect()
    }
}

fn read_antigravity_provider(now_s: u64, is_id: bool) -> AiProviderQuota {
    let agy_dir = antigravity_cli_dir();
    let settings_path = agy_dir.join("settings.json");
    let hook_installed = check_hook_in_settings(&settings_path, "gili_antigravity_statusline");
    let bridge_path = gili_ai_quota_dir().join("antigravity.json");
    let (recent_sessions, brain_ts) = count_recent_antigravity_sessions(now_s);

    let mut primary_label = if is_id { "5 Jam".to_string() } else { "5h Window".to_string() };
    let mut primary_remaining: Option<f32> = None;
    let mut primary_reset_text = String::new();
    let mut secondary_label = if is_id { "Mingguan".to_string() } else { "Weekly".to_string() };
    let mut secondary_remaining: Option<f32> = None;
    let mut secondary_reset_text = String::new();
    let mut context_used: Option<f32> = None;
    let mut tokens_5h = 0u64;
    let mut tokens_today = 0u64;
    let mut model_name = String::new();
    let mut updated_s = brain_ts;
    let mut has_bridge_quota = false;

    if let Some(val) = read_json_file(&bridge_path) {
        let b_ts = extract_bridge_updated_secs(&val, &bridge_path);
        updated_s = updated_s.max(b_ts);

        if let Some(m) = val
            .pointer("/model/display_name")
            .or_else(|| val.pointer("/model/id"))
            .and_then(|x| x.as_str())
        {
            model_name = shorten_model_name(m);
        }

        if let Some(cw) = val.get("context_window") {
            context_used = cw
                .get("used_percentage")
                .and_then(|x| x.as_f64())
                .map(|x| x.clamp(0.0, 100.0) as f32);
            let t_in = cw.get("total_input_tokens").and_then(|x| x.as_u64()).unwrap_or(0);
            let t_out = cw.get("total_output_tokens").and_then(|x| x.as_u64()).unwrap_or(0);
            let sum = t_in.saturating_add(t_out);
            if now_s.saturating_sub(b_ts) < FIVE_HOURS_SECS {
                tokens_5h = sum;
            }
            if now_s.saturating_sub(b_ts) < ONE_DAY_SECS {
                tokens_today = sum;
            }
        }

        if let Some(quota_obj) = val.get("quota").and_then(|q| q.as_object()) {
            let mut buckets: Vec<(u64, String, f32, Option<u64>)> = Vec::new();
            for (k, bval) in quota_obj {
                if bval.get("disabled").and_then(|x| x.as_bool()) == Some(true) {
                    continue;
                }
                let Some(frac) = bval.get("remaining_fraction").and_then(|x| x.as_f64()) else {
                    continue;
                };
                let reset_secs_left = bval
                    .get("reset_time")
                    .and_then(|x| x.as_str())
                    .and_then(parse_iso8601_utc_secs)
                    .map(|rt| rt.saturating_sub(now_s))
                    .or_else(|| {
                        bval.get("reset_in_seconds").and_then(|x| x.as_u64()).map(|ris| {
                            let elapsed = now_s.saturating_sub(b_ts);
                            ris.saturating_sub(elapsed)
                        })
                    });
                let rem_pct = if reset_secs_left == Some(0) {
                    100.0f32
                } else {
                    (frac * 100.0).clamp(0.0, 100.0) as f32
                };
                let sort_key = reset_secs_left.unwrap_or(u64::MAX);
                buckets.push((sort_key, k.clone(), rem_pct, reset_secs_left));
            }
            buckets.sort_by_key(|b| b.0);

            if let Some((_, bk, rem, rsec)) = buckets.first() {
                primary_label = friendly_bucket_label(bk, is_id);
                primary_remaining = Some(*rem);
                primary_reset_text = format_reset_countdown(*rsec, is_id);
                has_bridge_quota = true;
            }
            if let Some((_, bk, rem, rsec)) = buckets.get(1) {
                secondary_label = friendly_bucket_label(bk, is_id);
                secondary_remaining = Some(*rem);
                secondary_reset_text = format_reset_countdown(*rsec, is_id);
            }
        }
    }

    let exists = agy_dir.exists() || antigravity_brain_dir().exists();
    let (status, source, detail_text) = if has_bridge_quota {
        let p = primary_remaining.map(|v| format!("{:.0}%", v)).unwrap_or_else(|| "--".to_string());
        let detail = if let Some(sr) = secondary_remaining {
            format!("{}: {} · {}: {:.0}%", primary_label, p, secondary_label, sr)
        } else if !primary_reset_text.is_empty() {
            format!("{}: {} · {}", primary_label, p, primary_reset_text)
        } else {
            format!("{}: {}", primary_label, p)
        };
        ("live", "statusline", detail)
    } else if hook_installed {
        (
            "hook_ready",
            "statusline",
            if is_id {
                "Hook aktif · buka 1 sesi agy CLI".to_string()
            } else {
                "Hook ready · run 1 agy CLI turn".to_string()
            },
        )
    } else if recent_sessions > 0 {
        let detail = if is_id {
            format!("{} sesi hari ini · pasang Hook", recent_sessions)
        } else {
            format!("{} sessions today · enable Hook", recent_sessions)
        };
        ("local_tokens", "local_activity", detail)
    } else if exists {
        (
            "hook_ready",
            "none",
            if is_id {
                "Terdeteksi · pasang Hook untuk % kuota".to_string()
            } else {
                "Detected · enable Hook for live %".to_string()
            },
        )
    } else {
        (
            "not_detected",
            "none",
            if is_id {
                "Antigravity CLI belum terdeteksi".to_string()
            } else {
                "Antigravity CLI not detected".to_string()
            },
        )
    };

    AiProviderQuota {
        id: "antigravity".to_string(),
        name: "Antigravity".to_string(),
        short_code: "AG".to_string(),
        status: status.to_string(),
        source: source.to_string(),
        primary_label,
        primary_remaining_pct: primary_remaining,
        primary_reset_text,
        secondary_label,
        secondary_remaining_pct: secondary_remaining,
        secondary_reset_text,
        context_used_pct: context_used,
        tokens_5h,
        tokens_today,
        model_name,
        hook_installed,
        hook_supported: true,
        enabled_in_bar: true,
        detail_text,
        updated_at_ms: updated_s.saturating_mul(1000),
    }
}

// --- 3. OpenAI Codex CLI Reader (~/.codex/sessions/**/rollout-*.jsonl) ---

fn parse_codex_window(w: &Value, event_ts: u64, now_s: u64, is_id: bool) -> Option<(f32, String)> {
    let used = w
        .get("used_percent")
        .or_else(|| w.get("used_percentage"))
        .and_then(|x| x.as_f64())?;

    let reset_left = w
        .get("resets_at")
        .and_then(|x| x.as_u64())
        .map(|ra| ra.saturating_sub(now_s))
        .or_else(|| {
            w.get("resets_at")
                .and_then(|x| x.as_str())
                .and_then(parse_iso8601_utc_secs)
                .map(|ra| ra.saturating_sub(now_s))
        })
        .or_else(|| {
            w.get("resets_in_seconds").and_then(|x| x.as_u64()).map(|ris| {
                let elapsed = now_s.saturating_sub(event_ts);
                ris.saturating_sub(elapsed)
            })
        });

    let rem = if reset_left == Some(0) {
        100.0f32
    } else {
        (100.0 - used).clamp(0.0, 100.0) as f32
    };
    Some((rem, format_reset_countdown(reset_left, is_id)))
}

fn read_codex_provider(now_s: u64, is_id: bool) -> AiProviderQuota {
    let codex_dir = codex_root_dir();
    let sessions_dir = codex_dir.join("sessions");
    let cutoff_7d = now_s.saturating_sub(SEVEN_DAYS_SECS);
    let cutoff_24h = now_s.saturating_sub(ONE_DAY_SECS);
    let cutoff_5h = now_s.saturating_sub(FIVE_HOURS_SECS);

    let mut files = Vec::new();
    if sessions_dir.exists() {
        collect_recent_jsonl_files(&sessions_dir, Some("rollout-"), cutoff_7d, 5, &mut files);
    }
    files.sort_by(|a, b| b.0.cmp(&a.0));
    files.truncate(32);

    let mut primary_remaining: Option<f32> = None;
    let mut primary_reset_text = String::new();
    let mut secondary_remaining: Option<f32> = None;
    let mut secondary_reset_text = String::new();
    let mut best_rl_ts = 0u64;
    let mut tokens_5h = 0u64;
    let mut tokens_today = 0u64;
    let mut model_name = String::new();
    let mut latest_ts = 0u64;

    for (mtime, path) in files {
        let Ok(file) = fs::File::open(&path) else {
            continue;
        };
        let reader = BufReader::new(file);
        let mut session_max_tokens = 0u64;
        let mut session_last_ts = mtime;

        for line in reader.lines().map_while(Result::ok) {
            if !line.contains("token_count") && !line.contains("\"model\"") {
                continue;
            }
            let Ok(v) = serde_json::from_str::<Value>(&line) else {
                continue;
            };
            let ev_ts = v
                .get("timestamp")
                .and_then(|x| x.as_str())
                .and_then(parse_iso8601_utc_secs)
                .unwrap_or(mtime);
            session_last_ts = session_last_ts.max(ev_ts);

            if model_name.is_empty() {
                if let Some(m) = v
                    .pointer("/payload/model")
                    .or_else(|| v.pointer("/payload/info/model"))
                    .and_then(|x| x.as_str())
                {
                    if !m.trim().is_empty() {
                        model_name = shorten_model_name(m);
                    }
                }
            }

            if v.pointer("/payload/type").and_then(|x| x.as_str()) != Some("token_count") {
                continue;
            }

            if let Some(tot) = v
                .pointer("/payload/info/total_token_usage/total_tokens")
                .and_then(|x| x.as_u64())
                .or_else(|| {
                    let i = v
                        .pointer("/payload/info/total_token_usage/input_tokens")
                        .and_then(|x| x.as_u64())
                        .unwrap_or(0);
                    let o = v
                        .pointer("/payload/info/total_token_usage/output_tokens")
                        .and_then(|x| x.as_u64())
                        .unwrap_or(0);
                    (i + o > 0).then_some(i + o)
                })
            {
                session_max_tokens = session_max_tokens.max(tot);
            }

            if ev_ts >= best_rl_ts {
                if let Some(rl) = v.pointer("/payload/rate_limits") {
                    if !rl.is_null() {
                        let mut found = false;
                        if let Some(prim) = rl.get("primary") {
                            if let Some((rem, rtxt)) = parse_codex_window(prim, ev_ts, now_s, is_id) {
                                primary_remaining = Some(rem);
                                primary_reset_text = rtxt;
                                found = true;
                            }
                        }
                        if let Some(sec) = rl.get("secondary") {
                            if let Some((rem, rtxt)) = parse_codex_window(sec, ev_ts, now_s, is_id) {
                                secondary_remaining = Some(rem);
                                secondary_reset_text = rtxt;
                                found = true;
                            }
                        }
                        if found {
                            best_rl_ts = ev_ts;
                        }
                    }
                }
            }
        }

        if session_max_tokens > 0 {
            latest_ts = latest_ts.max(session_last_ts);
            if session_last_ts >= cutoff_24h {
                tokens_today = tokens_today.saturating_add(session_max_tokens);
            }
            if session_last_ts >= cutoff_5h {
                tokens_5h = tokens_5h.saturating_add(session_max_tokens);
            }
        }
    }

    latest_ts = latest_ts.max(best_rl_ts);

    let exists = codex_dir.exists();
    let has_quota = primary_remaining.is_some() || secondary_remaining.is_some();
    let (status, source, detail_text) = if has_quota {
        let p = primary_remaining.map(|v| format!("{:.0}%", v)).unwrap_or_else(|| "--".to_string());
        let s = secondary_remaining.map(|v| format!("{:.0}%", v)).unwrap_or_else(|| "--".to_string());
        let detail = if is_id {
            format!("5j: {} · 7h: {}", p, s)
        } else {
            format!("5h: {} · 7d: {}", p, s)
        };
        ("live", "session_log", detail)
    } else if tokens_today > 0 {
        let detail = if is_id {
            format!("Hari ini: {} token", format_token_count(tokens_today))
        } else {
            format!("Today: {} tokens", format_token_count(tokens_today))
        };
        ("local_tokens", "session_log", detail)
    } else if exists {
        (
            "hook_ready",
            "session_log",
            if is_id {
                "Auto-baca siap · jalankan sesi Codex".to_string()
            } else {
                "Auto-read ready · start a Codex session".to_string()
            },
        )
    } else {
        (
            "not_detected",
            "none",
            if is_id {
                "Codex CLI belum terdeteksi".to_string()
            } else {
                "Codex CLI not detected".to_string()
            },
        )
    };

    AiProviderQuota {
        id: "codex".to_string(),
        name: "Codex".to_string(),
        short_code: "CX".to_string(),
        status: status.to_string(),
        source: source.to_string(),
        primary_label: if is_id { "5 Jam".to_string() } else { "5h Window".to_string() },
        primary_remaining_pct: primary_remaining,
        primary_reset_text,
        secondary_label: if is_id { "7 Hari".to_string() } else { "7d Weekly".to_string() },
        secondary_remaining_pct: secondary_remaining,
        secondary_reset_text,
        context_used_pct: None,
        tokens_5h,
        tokens_today,
        model_name,
        hook_installed: true, // Codex logs rate_limits natively with zero hook needed
        hook_supported: false,
        enabled_in_bar: true,
        detail_text,
        updated_at_ms: latest_ts.saturating_mul(1000),
    }
}

// --- Persisted Visible Providers Preferences ---

const ALL_PROVIDER_IDS: [&str; 3] = ["claude", "antigravity", "codex"];

fn prefs_path() -> PathBuf {
    gili_ai_quota_dir().join("prefs.json")
}

fn load_visible_providers() -> Vec<String> {
    if let Some(val) = read_json_file(&prefs_path()) {
        if let Some(arr) = val.get("visible").and_then(|v| v.as_array()) {
            let mut out: Vec<String> = Vec::new();
            for item in arr {
                if let Some(id) = item.as_str() {
                    if ALL_PROVIDER_IDS.contains(&id) && !out.iter().any(|x| x == id) {
                        out.push(id.to_string());
                    }
                }
            }
            if !out.is_empty() {
                return out;
            }
        }
    }
    ALL_PROVIDER_IDS.iter().map(|s| (*s).to_string()).collect()
}

fn save_visible_providers(visible: &[String]) -> Result<(), String> {
    let dir = ensure_quota_dir()?;
    let body = serde_json::to_string_pretty(&json!({ "visible": visible }))
        .map_err(|e| format!("Gagal serialisasi prefs.json: {}", e))?;
    fs::write(dir.join("prefs.json"), body)
        .map_err(|e| format!("Gagal menyimpan prefs.json: {}", e))
}

pub fn set_provider_visible_internal(provider_id: &str, enabled: bool) -> AiQuotaSnapshot {
    let mut visible = load_visible_providers();
    if ALL_PROVIDER_IDS.contains(&provider_id) {
        if enabled {
            if !visible.iter().any(|x| x == provider_id) {
                visible.push(provider_id.to_string());
            }
        } else if visible.len() > 1 {
            visible.retain(|x| x != provider_id);
        }
        // Keep canonical ordering [claude, antigravity, codex]
        let ordered: Vec<String> = ALL_PROVIDER_IDS
            .iter()
            .filter(|id| visible.iter().any(|v| v == **id))
            .map(|id| (*id).to_string())
            .collect();
        if !ordered.is_empty() {
            let _ = save_visible_providers(&ordered);
        }
    }
    invalidate_cache();
    get_ai_quota_snapshot_internal(true)
}

// --- Public Snapshot & Taskbar Summary ---

fn compute_snapshot(is_id: bool) -> AiQuotaSnapshot {
    let now_s = now_epoch_secs();
    let visible = load_visible_providers();
    let mut claude = read_claude_provider(now_s, is_id);
    let mut antigravity = read_antigravity_provider(now_s, is_id);
    let mut codex = read_codex_provider(now_s, is_id);
    claude.enabled_in_bar = visible.iter().any(|v| v == "claude");
    antigravity.enabled_in_bar = visible.iter().any(|v| v == "antigravity");
    codex.enabled_in_bar = visible.iter().any(|v| v == "codex");
    let providers = vec![claude, antigravity, codex];

    let shown: Vec<&AiProviderQuota> = providers.iter().filter(|p| p.enabled_in_bar).collect();
    let active_pool: &[&AiProviderQuota] = if shown.is_empty() { &[] } else { &shown };

    let mut live_pcts: Vec<(&AiProviderQuota, f32)> = Vec::new();
    let mut total_tokens_today = 0u64;
    let mut detected_count = 0usize;

    for p in active_pool {
        if p.status != "not_detected" {
            detected_count += 1;
        }
        total_tokens_today = total_tokens_today.saturating_add(p.tokens_today);
        if let Some(pct) = p.primary_remaining_pct.or(p.secondary_remaining_pct) {
            live_pcts.push((p, pct));
        }
    }

    let mut lowest_provider = String::new();
    let mut lowest_pct = 100.0f32;
    let mut alert = false;

    for (p, pct) in &live_pcts {
        if *pct < lowest_pct {
            lowest_pct = *pct;
            lowest_provider = p.name.clone();
        }
        if *pct <= 15.0 {
            alert = true;
        }
    }

    let summary_secondary = active_pool
        .iter()
        .map(|p| {
            if let Some(pct) = p.primary_remaining_pct.or(p.secondary_remaining_pct) {
                format!("{} {:.0}%", p.short_code, pct)
            } else if p.tokens_today > 0 {
                format!("{} {}", p.short_code, format_token_count(p.tokens_today))
            } else {
                format!("{} --", p.short_code)
            }
        })
        .collect::<Vec<_>>()
        .join(" · ");

    let (summary_primary, summary_compact, overall_ratio) = if !live_pcts.is_empty() {
        let avg = live_pcts.iter().map(|(_, pct)| *pct).sum::<f32>() / live_pcts.len() as f32;
        let show_pct = if alert { lowest_pct } else { avg };
        let prim = if active_pool.len() == 1 {
            format!("{} {:.0}%", active_pool[0].name, show_pct)
        } else if alert && !lowest_provider.is_empty() {
            format!("{} {:.0}%", lowest_provider, lowest_pct)
        } else {
            format!("AI {:.0}%", show_pct)
        };
        (prim, format!("{:.0}%", show_pct), (show_pct / 100.0).clamp(0.02, 1.0))
    } else if total_tokens_today > 0 {
        let tok_s = format_token_count(total_tokens_today);
        (format!("AI {}", tok_s), tok_s, 0.72)
    } else if detected_count > 0 {
        (
            if active_pool.len() == 1 {
                active_pool[0].name.clone()
            } else if is_id {
                format!("{} AI Siap", detected_count)
            } else {
                format!("{} AI Ready", detected_count)
            },
            if active_pool.len() == 1 {
                active_pool[0].short_code.clone()
            } else {
                "AI".to_string()
            },
            0.0,
        )
    } else {
        (
            if is_id { "Kuota AI".to_string() } else { "AI Quota".to_string() },
            "AI".to_string(),
            0.0,
        )
    };

    AiQuotaSnapshot {
        providers,
        visible_providers: visible,
        summary_primary,
        summary_secondary,
        summary_compact,
        overall_remaining_ratio: overall_ratio,
        lowest_provider,
        alert,
        updated_at_ms: now_epoch_ms(),
    }
}

pub fn get_ai_quota_snapshot_internal(force_refresh: bool) -> AiQuotaSnapshot {
    let is_id = crate::native_settings_sync::is_language_id();
    if !force_refresh {
        if let Ok(guard) = cache_lock().lock() {
            if let Some(ref c) = *guard {
                if c.is_id == is_id && c.fetched_at.elapsed() < Duration::from_secs(CACHE_TTL_SECS) {
                    return c.snapshot.clone();
                }
            }
        }
    }
    let snap = compute_snapshot(is_id);
    if let Ok(mut guard) = cache_lock().lock() {
        *guard = Some(CachedQuota {
            fetched_at: Instant::now(),
            is_id,
            snapshot: snap.clone(),
        });
    }
    snap
}

pub fn build_taskbar_module_snapshot(force_refresh: bool) -> Value {
    let snap = get_ai_quota_snapshot_internal(force_refresh);
    let mut items: Vec<Value> = Vec::new();
    let mut bars: Vec<f32> = Vec::new();
    let mut mask: i32 = 0;

    for (idx, p) in snap.providers.iter().enumerate() {
        if !p.enabled_in_bar {
            continue;
        }
        mask |= 1 << idx;
        let (title, ratio, is_low) = if let Some(pct) = p.primary_remaining_pct.or(p.secondary_remaining_pct) {
            (format!("{:.0}%", pct), (pct / 100.0).clamp(0.02, 1.0), pct < 20.0)
        } else if p.tokens_today > 0 {
            (format_token_count(p.tokens_today), 0.55, false)
        } else {
            ("--".to_string(), 0.0, false)
        };
        bars.push(ratio);
        items.push(json!({
            "id": p.id,
            "title": title,
            "sub": format!("{:.3}", ratio),
            "done": is_low
        }));
    }

    let any_live = snap.providers.iter().any(|p| p.enabled_in_bar && (p.status == "live" || p.status == "local_tokens"));
    json!({
        "id": "kuota_ai",
        "primaryText": snap.summary_primary,
        "secondaryText": snap.summary_secondary,
        "compactText": snap.summary_compact,
        "tooltip": format!("Kuota AI — {}", snap.summary_secondary),
        "progress": snap.overall_remaining_ratio,
        "bars": bars,
        "items": items,
        "activeIndex": mask,
        "totalCount": items.len(),
        "active": any_live,
        "alert": snap.alert
    })
}

pub fn invalidate_cache() {
    if let Ok(mut guard) = cache_lock().lock() {
        *guard = None;
    }
}

fn mix_path_meta(hash: &mut u64, path: &Path) {
    let Ok(meta) = fs::metadata(path) else {
        return;
    };
    let mtime_ms = meta
        .modified()
        .ok()
        .and_then(|t| t.duration_since(UNIX_EPOCH).ok())
        .map(|d| d.as_millis() as u64)
        .unwrap_or(0);
    let len = meta.len();
    *hash = hash.wrapping_mul(1099511628211).wrapping_add(mtime_ms ^ (len.rotate_left(17)));
}

fn compute_watched_fingerprint() -> u64 {
    let mut h: u64 = 14695981039346656037;
    let dir = gili_ai_quota_dir();
    mix_path_meta(&mut h, &dir.join("claude.json"));
    mix_path_meta(&mut h, &dir.join("antigravity.json"));
    mix_path_meta(&mut h, &dir.join("codex.json"));
    mix_path_meta(&mut h, &claude_root_dir().join("projects"));
    mix_path_meta(&mut h, &codex_root_dir().join("sessions"));
    mix_path_meta(&mut h, &antigravity_brain_dir());
    h
}

pub fn start_ai_quota_watcher() {
    if WATCHER_STARTED.swap(true, Ordering::SeqCst) {
        return;
    }
    LAST_SOURCE_FINGERPRINT.store(compute_watched_fingerprint(), Ordering::Relaxed);
    let _ = std::thread::Builder::new()
        .name("gili-ai-quota-watch".to_string())
        .spawn(|| loop {
            std::thread::sleep(Duration::from_millis(700));
            if !crate::taskbar_sidecar::is_sidecar_connected() {
                continue;
            }
            let fp = compute_watched_fingerprint();
            let prev = LAST_SOURCE_FINGERPRINT.swap(fp, Ordering::Relaxed);
            if fp != prev {
                let snap = get_ai_quota_snapshot_internal(true);
                crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[
                    build_taskbar_module_snapshot(false),
                ]);
                crate::taskbar_sidecar::send_flyout_data(
                    "module:kuota_ai",
                    &json!({ "aiQuota": snap }),
                );
            }
        });
}

// --- Safe 1-Click Official StatusLine Hook Installer ---

fn build_statusline_ps1(provider: &str, out_json_path: &Path) -> String {
    let escaped_out = out_json_path.to_string_lossy().replace('\'', "''");
    if provider == "claude" {
        format!(
            r#"[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$raw = [Console]::In.ReadToEnd()
if ([string]::IsNullOrWhiteSpace($raw)) {{ exit 0 }}
$outPath = '{out}'
$tmpPath = "$outPath.tmp"
try {{
    $obj = $raw | ConvertFrom-Json
    $obj | Add-Member -NotePropertyName 'gili_updated_at_ms' -NotePropertyValue ([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()) -Force
    $jsonOut = $obj | ConvertTo-Json -Depth 12 -Compress
    [System.IO.File]::WriteAllText($tmpPath, $jsonOut, [System.Text.UTF8Encoding]::new($false))
    Move-Item -Path $tmpPath -Destination $outPath -Force
    $parts = @()
    if ($obj.model -and $obj.model.display_name) {{ $parts += $obj.model.display_name }}
    if ($obj.rate_limits -and $obj.rate_limits.five_hour -and $null -ne $obj.rate_limits.five_hour.used_percentage) {{
        $rem5 = [Math]::Max(0, [Math]::Round(100 - [double]$obj.rate_limits.five_hour.used_percentage))
        $parts += "5h $rem5%"
    }}
    if ($obj.context_window -and $null -ne $obj.context_window.used_percentage) {{
        $ctx = [Math]::Round([double]$obj.context_window.used_percentage)
        $parts += "ctx $ctx%"
    }}
    if ($parts.Count -gt 0) {{ [Console]::Write(($parts -join ' | ')) }}
}} catch {{
    try {{ [System.IO.File]::WriteAllText($outPath, $raw, [System.Text.UTF8Encoding]::new($false)) }} catch {{}}
}}
"#,
            out = escaped_out
        )
    } else {
        format!(
            r#"[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$raw = [Console]::In.ReadToEnd()
if ([string]::IsNullOrWhiteSpace($raw)) {{ exit 0 }}
$outPath = '{out}'
$tmpPath = "$outPath.tmp"
try {{
    $obj = $raw | ConvertFrom-Json
    $obj | Add-Member -NotePropertyName 'gili_updated_at_ms' -NotePropertyValue ([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()) -Force
    $jsonOut = $obj | ConvertTo-Json -Depth 12 -Compress
    [System.IO.File]::WriteAllText($tmpPath, $jsonOut, [System.Text.UTF8Encoding]::new($false))
    Move-Item -Path $tmpPath -Destination $outPath -Force
}} catch {{
    try {{ [System.IO.File]::WriteAllText($outPath, $raw, [System.Text.UTF8Encoding]::new($false)) }} catch {{}}
}}
"#,
            out = escaped_out
        )
    }
}

pub fn install_hook_internal(provider: &str) -> Result<AiQuotaSnapshot, String> {
    let dir = ensure_quota_dir()?;
    let (settings_path, script_name, out_name, backup_name, stack_default) = match provider {
        "claude" => (
            claude_root_dir().join("settings.json"),
            "gili_claude_statusline.ps1",
            "claude.json",
            "claude_prev_statusline.json",
            false,
        ),
        "antigravity" => (
            antigravity_cli_dir().join("settings.json"),
            "gili_antigravity_statusline.ps1",
            "antigravity.json",
            "antigravity_prev_statusline.json",
            true,
        ),
        _ => return Err("Provider ini tidak memerlukan StatusLine hook.".to_string()),
    };

    let script_path = dir.join(script_name);
    let out_json_path = dir.join(out_name);
    let backup_path = dir.join(backup_name);

    fs::write(&script_path, build_statusline_ps1(provider, &out_json_path))
        .map_err(|e| format!("Gagal menulis script statusLine: {}", e))?;

    if let Some(parent) = settings_path.parent() {
        fs::create_dir_all(parent).map_err(|e| format!("Gagal membuat folder settings: {}", e))?;
    }

    let mut root_obj: Map<String, Value> = read_json_file(&settings_path)
        .and_then(|v| v.as_object().cloned())
        .unwrap_or_default();

    // Preserve any existing non-Gili statusLine so uninstall restores it cleanly.
    if let Some(existing_sl) = root_obj.get("statusLine") {
        let is_ours = existing_sl
            .get("command")
            .and_then(|v| v.as_str())
            .map(|c| c.contains(script_name))
            .unwrap_or(false);
        if !is_ours {
            if let Ok(pretty) = serde_json::to_string_pretty(existing_sl) {
                let _ = fs::write(&backup_path, pretty);
            }
        }
    }

    let cmd = format!(
        "powershell -NoProfile -ExecutionPolicy Bypass -File \"{}\"",
        script_path.to_string_lossy()
    );
    let mut sl_obj = Map::new();
    sl_obj.insert("type".to_string(), json!("command"));
    sl_obj.insert("command".to_string(), json!(cmd));
    if stack_default {
        sl_obj.insert("enabled".to_string(), json!(true));
        sl_obj.insert("padding".to_string(), json!(0));
        sl_obj.insert("stack_with_default".to_string(), json!(true));
    }
    root_obj.insert("statusLine".to_string(), Value::Object(sl_obj));

    let serialized = serde_json::to_string_pretty(&Value::Object(root_obj))
        .map_err(|e| format!("Gagal serialisasi settings.json: {}", e))?;
    fs::write(&settings_path, serialized)
        .map_err(|e| format!("Gagal menyimpan settings.json: {}", e))?;

    invalidate_cache();
    Ok(get_ai_quota_snapshot_internal(true))
}

pub fn uninstall_hook_internal(provider: &str) -> Result<AiQuotaSnapshot, String> {
    let dir = gili_ai_quota_dir();
    let (settings_path, backup_name) = match provider {
        "claude" => (claude_root_dir().join("settings.json"), "claude_prev_statusline.json"),
        "antigravity" => (
            antigravity_cli_dir().join("settings.json"),
            "antigravity_prev_statusline.json",
        ),
        _ => return Err("Provider ini tidak menggunakan StatusLine hook.".to_string()),
    };

    if let Some(mut root_obj) = read_json_file(&settings_path).and_then(|v| v.as_object().cloned()) {
        let backup_path = dir.join(backup_name);
        if let Some(prev) = read_json_file(&backup_path) {
            root_obj.insert("statusLine".to_string(), prev);
            let _ = fs::remove_file(&backup_path);
        } else {
            root_obj.remove("statusLine");
        }
        let serialized = serde_json::to_string_pretty(&Value::Object(root_obj))
            .map_err(|e| format!("Gagal serialisasi settings.json: {}", e))?;
        fs::write(&settings_path, serialized)
            .map_err(|e| format!("Gagal menyimpan settings.json: {}", e))?;
    }

    invalidate_cache();
    Ok(get_ai_quota_snapshot_internal(true))
}

#[tauri::command]
pub async fn get_ai_quota_snapshot(force_refresh: Option<bool>) -> AiQuotaSnapshot {
    let force = force_refresh.unwrap_or(false);
    tauri::async_runtime::spawn_blocking(move || get_ai_quota_snapshot_internal(force))
        .await
        .unwrap_or_else(|_| get_ai_quota_snapshot_internal(false))
}

#[tauri::command]
pub async fn install_ai_quota_hook(provider: String) -> Result<AiQuotaSnapshot, String> {
    tauri::async_runtime::spawn_blocking(move || {
        let snap = install_hook_internal(&provider)?;
        crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[
            build_taskbar_module_snapshot(false),
        ]);
        Ok(snap)
    })
    .await
    .map_err(|e| format!("Hook install task failed: {e}"))?
}

#[tauri::command]
pub async fn uninstall_ai_quota_hook(provider: String) -> Result<AiQuotaSnapshot, String> {
    tauri::async_runtime::spawn_blocking(move || {
        let snap = uninstall_hook_internal(&provider)?;
        crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[
            build_taskbar_module_snapshot(false),
        ]);
        Ok(snap)
    })
    .await
    .map_err(|e| format!("Hook uninstall task failed: {e}"))?
}

#[tauri::command]
pub async fn set_ai_quota_provider_visible(provider: String, enabled: bool) -> AiQuotaSnapshot {
    tauri::async_runtime::spawn_blocking(move || {
        let snap = set_provider_visible_internal(&provider, enabled);
        let mod_snap = build_taskbar_module_snapshot(false);
        crate::taskbar_sidecar_modules::merge_and_push_module_snapshots(&[mod_snap]);
        crate::taskbar_sidecar::send_flyout_data("module:kuota_ai", &json!({ "aiQuota": snap }));
        snap
    })
    .await
    .unwrap_or_else(|_| get_ai_quota_snapshot_internal(false))
}
