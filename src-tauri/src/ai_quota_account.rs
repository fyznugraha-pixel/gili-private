use base64::Engine;
use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::ffi::{c_char, c_int, c_void, CString};
use std::fs;
use std::path::{Path, PathBuf};
use std::sync::{Mutex, OnceLock};

#[derive(Debug, Clone, PartialEq, Eq, Default)]
pub struct DetectedAgentAccount {
    pub fingerprint: Option<String>,
    pub display_label: Option<String>,
    pub plan_label: Option<String>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct AccountUsageWindow {
    pub fingerprint: String,
    pub start_secs: u64,
    pub end_secs: Option<u64>,
}

#[derive(Debug, Clone, Serialize, Deserialize, Default, PartialEq, Eq)]
pub struct AgentSessionState {
    pub active_fingerprint: Option<String>,
    pub windows: Vec<AccountUsageWindow>,
}

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
pub struct AccountSessionStore {
    pub agents: HashMap<String, AgentSessionState>,
}

static SESSION_STORE: OnceLock<Mutex<Option<AccountSessionStore>>> = OnceLock::new();

pub fn hash_account_fingerprint(raw: &str) -> String {
    let norm = raw.trim().to_ascii_lowercase();
    let mut h1: u64 = 0xcbf29ce484222325;
    let mut h2: u64 = 0xaf63bd4c8601b7df;
    for &b in norm.as_bytes() {
        h1 ^= b as u64;
        h1 = h1.wrapping_mul(0x100000001b3);
        h2 ^= (b as u64).wrapping_add(0x9e);
        h2 = h2.wrapping_mul(0x100000001b3).rotate_left(7);
    }
    format!("acct_{:08x}{:08x}", h1 as u32, h2 as u32)
}

#[cfg(windows)]
mod sqlite_ro {
    use super::*;
    use std::ptr::{null, null_mut};
    use windows::core::w;
    use windows::Win32::System::LibraryLoader::{GetProcAddress, LoadLibraryW};

    const SQLITE_OK: c_int = 0;
    const SQLITE_ROW: c_int = 100;
    const SQLITE_DONE: c_int = 101;
    const SQLITE_OPEN_READONLY: c_int = 0x0000_0001;
    const SQLITE_OPEN_URI: c_int = 0x0000_0040;

    type FnOpenV2 =
        unsafe extern "C" fn(*const c_char, *mut *mut c_void, c_int, *const c_char) -> c_int;
    type FnBusyTimeout = unsafe extern "C" fn(*mut c_void, c_int) -> c_int;
    type FnPrepareV2 = unsafe extern "C" fn(
        *mut c_void,
        *const c_char,
        c_int,
        *mut *mut c_void,
        *mut *const c_char,
    ) -> c_int;
    type FnStep = unsafe extern "C" fn(*mut c_void) -> c_int;
    type FnColBlob = unsafe extern "C" fn(*mut c_void, c_int) -> *const c_void;
    type FnColBytes = unsafe extern "C" fn(*mut c_void, c_int) -> c_int;
    type FnFinalize = unsafe extern "C" fn(*mut c_void) -> c_int;
    type FnClose = unsafe extern "C" fn(*mut c_void) -> c_int;

    struct WinSqliteApi {
        open_v2: FnOpenV2,
        busy_timeout: FnBusyTimeout,
        prepare_v2: FnPrepareV2,
        step: FnStep,
        column_blob: FnColBlob,
        column_bytes: FnColBytes,
        finalize: FnFinalize,
        close: FnClose,
    }

    static API: OnceLock<Option<WinSqliteApi>> = OnceLock::new();

    unsafe fn sym<T>(module: windows::Win32::Foundation::HMODULE, name: &std::ffi::CStr) -> Option<T> {
        let p = GetProcAddress(module, windows::core::PCSTR(name.as_ptr() as *const u8))?;
        Some(std::mem::transmute_copy(&p))
    }

    fn load_api() -> Option<&'static WinSqliteApi> {
        API.get_or_init(|| unsafe {
            let module = LoadLibraryW(w!("winsqlite3.dll")).ok()?;
            Some(WinSqliteApi {
                open_v2: sym(module, c"sqlite3_open_v2")?,
                busy_timeout: sym(module, c"sqlite3_busy_timeout")?,
                prepare_v2: sym(module, c"sqlite3_prepare_v2")?,
                step: sym(module, c"sqlite3_step")?,
                column_blob: sym(module, c"sqlite3_column_blob")?,
                column_bytes: sym(module, c"sqlite3_column_bytes")?,
                finalize: sym(module, c"sqlite3_finalize")?,
                close: sym(module, c"sqlite3_close")?,
            })
        })
        .as_ref()
    }

    pub fn read_item_table_keys(db_path: &Path) -> Result<HashMap<String, String>, ()> {
        let mut out = HashMap::new();
        if !db_path.is_file() {
            return Ok(out);
        }
        let Some(api) = load_api() else {
            return Err(());
        };

        let normalized = db_path.to_string_lossy().replace('\\', "/");
        let uri_str = if normalized.starts_with('/') {
            format!("file:{}?mode=ro", normalized)
        } else {
            format!("file:///{}?mode=ro", normalized)
        };
        let Ok(c_uri) = CString::new(uri_str) else {
            return Err(());
        };

        unsafe {
            let mut db: *mut c_void = null_mut();
            if (api.open_v2)(
                c_uri.as_ptr(),
                &mut db,
                SQLITE_OPEN_READONLY | SQLITE_OPEN_URI,
                null(),
            ) != SQLITE_OK
                || db.is_null()
            {
                if !db.is_null() {
                    let _ = (api.close)(db);
                }
                return Err(());
            }

            let _ = (api.busy_timeout)(db, 250);
            let sql = c"SELECT key, value FROM ItemTable WHERE key IN (\
                'antigravityUnifiedStateSync.userStatus',\
                'antigravity.profileUrl',\
                'google.google-antigravity',\
                'cursorAuth/cachedEmail',\
                'cursorAuth/stripeMembershipType',\
                'github.copilot-github',\
                'extensionsAssignmentFilterProvider.copilotSku'\
            )";
            let mut stmt: *mut c_void = null_mut();
            let result = if (api.prepare_v2)(db, sql.as_ptr(), -1, &mut stmt, null_mut()) == SQLITE_OK
                && !stmt.is_null()
            {
                let mut rc = (api.step)(stmt);
                while rc == SQLITE_ROW {
                    let k = read_col_string(api, stmt, 0);
                    let v = read_col_string(api, stmt, 1);
                    if let (Some(key), Some(val)) = (k, v) {
                        out.insert(key, val);
                    }
                    rc = (api.step)(stmt);
                }
                let _ = (api.finalize)(stmt);
                if rc == SQLITE_DONE {
                    Ok(out)
                } else {
                    Err(())
                }
            } else {
                Err(())
            };
            let _ = (api.close)(db);
            result
        }
    }

    unsafe fn read_col_string(api: &WinSqliteApi, stmt: *mut c_void, idx: c_int) -> Option<String> {
        let len = (api.column_bytes)(stmt, idx);
        if len <= 0 {
            return None;
        }
        let ptr = (api.column_blob)(stmt, idx) as *const u8;
        if ptr.is_null() {
            return None;
        }
        let slice = std::slice::from_raw_parts(ptr, len as usize);
        Some(String::from_utf8_lossy(slice).into_owned())
    }
}

#[cfg(not(windows))]
mod sqlite_ro {
    use super::*;
    pub fn read_item_table_keys(_db_path: &Path) -> HashMap<String, String> {
        HashMap::new()
    }
}

fn read_pb_varint(buf: &[u8], pos: &mut usize) -> Option<u64> {
    let mut val: u64 = 0;
    let mut shift = 0u32;
    while *pos < buf.len() && shift < 64 {
        let byte = buf[*pos];
        *pos += 1;
        val |= ((byte & 0x7f) as u64) << shift;
        if (byte & 0x80) == 0 {
            return Some(val);
        }
        shift += 7;
    }
    None
}

fn iter_pb_fields<'a>(buf: &'a [u8]) -> Option<Vec<(u32, u8, &'a [u8])>> {
    let mut pos = 0;
    let mut fields = Vec::new();
    while pos < buf.len() {
        let tag = read_pb_varint(buf, &mut pos)?;
        let fnum = (tag >> 3) as u32;
        let wtype = (tag & 0x7) as u8;
        if fnum == 0 {
            return None;
        }
        match wtype {
            0 => {
                let start = pos;
                let _ = read_pb_varint(buf, &mut pos)?;
                fields.push((fnum, wtype, &buf[start..pos]));
            }
            1 => {
                if pos + 8 > buf.len() {
                    return None;
                }
                fields.push((fnum, wtype, &buf[pos..pos + 8]));
                pos += 8;
            }
            2 => {
                let len = read_pb_varint(buf, &mut pos)? as usize;
                if pos.checked_add(len).is_none_or(|end| end > buf.len()) {
                    return None;
                }
                fields.push((fnum, wtype, &buf[pos..pos + len]));
                pos += len;
            }
            5 => {
                if pos + 4 > buf.len() {
                    return None;
                }
                fields.push((fnum, wtype, &buf[pos..pos + 4]));
                pos += 4;
            }
            _ => return None,
        }
    }
    Some(fields)
}

struct ParsedAntigravityUserStatus {
    account: DetectedAgentAccount,
    email_lower: Option<String>,
}

fn parse_antigravity_user_status_detailed(encoded: &str) -> ParsedAntigravityUserStatus {
    let Ok(outer) = base64::engine::general_purpose::STANDARD.decode(encoded.trim()) else {
        return ParsedAntigravityUserStatus {
            account: DetectedAgentAccount::default(),
            email_lower: None,
        };
    };
    let Some(outer_fields) = iter_pb_fields(&outer) else {
        return ParsedAntigravityUserStatus {
            account: DetectedAgentAccount::default(),
            email_lower: None,
        };
    };

    // Envelope: field 1 -> field 2 -> field 1 (base64 UserStatus message)
    let mut inner_b64: Option<&[u8]> = None;
    for (fnum, wt, payload) in outer_fields {
        if fnum == 1 && wt == 2 {
            if let Some(sub) = iter_pb_fields(payload) {
                for (f2, wt2, p2) in sub {
                    if f2 == 2 && wt2 == 2 {
                        if let Some(sub2) = iter_pb_fields(p2) {
                            for (f3, wt3, p3) in sub2 {
                                if f3 == 1 && wt3 == 2 {
                                    inner_b64 = Some(p3);
                                    break;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    let Some(b64_bytes) = inner_b64 else {
        return ParsedAntigravityUserStatus {
            account: DetectedAgentAccount::default(),
            email_lower: None,
        };
    };
    let Ok(b64_str) = std::str::from_utf8(b64_bytes) else {
        return ParsedAntigravityUserStatus {
            account: DetectedAgentAccount::default(),
            email_lower: None,
        };
    };
    let Ok(user_bytes) = base64::engine::general_purpose::STANDARD.decode(b64_str.trim()) else {
        return ParsedAntigravityUserStatus {
            account: DetectedAgentAccount::default(),
            email_lower: None,
        };
    };
    let Some(user_fields) = iter_pb_fields(&user_bytes) else {
        return ParsedAntigravityUserStatus {
            account: DetectedAgentAccount::default(),
            email_lower: None,
        };
    };

    let mut display_name: Option<String> = None;
    let mut email: Option<String> = None;
    let mut plan_label: Option<String> = None;
    let mut avatar_url: Option<String> = None;

    for (fnum, wt, val) in user_fields {
        if wt != 2 {
            continue;
        }
        match fnum {
            3 => {
                let s = String::from_utf8_lossy(val).trim().to_string();
                if !s.is_empty() {
                    display_name = Some(s);
                }
            }
            7 => {
                let s = String::from_utf8_lossy(val).trim().to_string();
                if !s.is_empty() {
                    email = Some(s);
                }
            }
            36 => {
                if let Some(tier_fields) = iter_pb_fields(val) {
                    for (tf, twt, tval) in tier_fields {
                        if twt == 2 && (tf == 2 || tf == 3) {
                            let s = String::from_utf8_lossy(tval).trim().to_string();
                            if !s.is_empty() {
                                plan_label = Some(s);
                                break;
                            }
                        }
                    }
                }
            }
            38 => {
                let s = String::from_utf8_lossy(val).trim().to_string();
                if !s.is_empty() {
                    avatar_url = Some(s);
                }
            }
            _ => {}
        }
    }

    let id_source = email.as_deref().or(avatar_url.as_deref());
    let fingerprint = id_source.map(|s| hash_account_fingerprint(&format!("ag:{}", s)));
    let label = display_name.or_else(|| email.clone());

    ParsedAntigravityUserStatus {
        account: DetectedAgentAccount {
            fingerprint,
            display_label: label,
            plan_label,
        },
        email_lower: email.map(|s| s.to_ascii_lowercase()),
    }
}

pub fn parse_antigravity_user_status_b64(encoded: &str) -> DetectedAgentAccount {
    parse_antigravity_user_status_detailed(encoded).account
}

fn resolve_antigravity_account_from_kv(kv: &HashMap<String, String>) -> DetectedAgentAccount {
    let last_login_user = kv
        .get("google.google-antigravity")
        .and_then(|raw| serde_json::from_str::<serde_json::Value>(raw).ok())
        .and_then(|v| {
            v.pointer("/antigravity-storage/agy.onboarding.lastLoginUsername")
                .and_then(|u| u.as_str())
                .map(|s| s.trim().to_string())
                .filter(|s| !s.is_empty())
        });

    let user_status = kv
        .get("antigravityUnifiedStateSync.userStatus")
        .map(|raw| parse_antigravity_user_status_detailed(raw));

    if let Some(login_user) = last_login_user {
        let fp = hash_account_fingerprint(&format!("ag:{}", login_user));
        let login_lower = login_user.to_ascii_lowercase();
        // Only merge display name/tier from userStatus if its email matches the active login;
        // Antigravity IDE may leave a stale migrated userStatus blob from an older account.
        if let Some(us) = user_status.as_ref() {
            if us.email_lower.as_deref() == Some(login_lower.as_str()) {
                return DetectedAgentAccount {
                    fingerprint: Some(fp),
                    display_label: us.account.display_label.clone().or(Some(login_user)),
                    plan_label: us.account.plan_label.clone(),
                };
            }
        }
        return DetectedAgentAccount {
            fingerprint: Some(fp),
            display_label: Some(login_user),
            plan_label: None,
        };
    }

    if let Some(us) = user_status {
        if us.account.fingerprint.is_some() {
            return us.account;
        }
    }

    if let Some(profile_url) = kv.get("antigravity.profileUrl") {
        if !profile_url.trim().is_empty() {
            return DetectedAgentAccount {
                fingerprint: Some(hash_account_fingerprint(&format!(
                    "ag_avatar:{}",
                    profile_url
                ))),
                display_label: None,
                plan_label: None,
            };
        }
    }

    DetectedAgentAccount::default()
}

fn read_json_strip_bom(path: &Path) -> Option<serde_json::Value> {
    let raw = fs::read_to_string(path).ok()?;
    let trimmed = raw.trim_start_matches('\u{feff}');
    if let Ok(v) = serde_json::from_str(trimmed.trim()) {
        return Some(v);
    }
    let without_comments: String = trimmed
        .lines()
        .filter(|line| !line.trim_start().starts_with("//"))
        .collect::<Vec<_>>()
        .join("\n");
    serde_json::from_str(without_comments.trim()).ok()
}

fn decode_jwt_profile_claims(jwt: &str) -> (Option<String>, Option<String>) {
    let mut parts = jwt.trim().split('.');
    let _header = parts.next();
    let Some(payload_b64) = parts.next() else {
        return (None, None);
    };
    let Ok(bytes) = base64::engine::general_purpose::URL_SAFE_NO_PAD.decode(payload_b64) else {
        return (None, None);
    };
    let Ok(v) = serde_json::from_slice::<serde_json::Value>(&bytes) else {
        return (None, None);
    };
    let email = v
        .get("email")
        .or_else(|| v.pointer("/https:~1~1api.openai.com~1profile/email"))
        .and_then(|x| x.as_str())
        .map(|s| s.trim().to_string())
        .filter(|s| !s.is_empty());
    let plan = v
        .pointer("/https:~1~1api.openai.com~1auth/chatgpt_plan_type")
        .and_then(|x| x.as_str())
        .map(|s| {
            let trimmed = s.trim();
            let mut chars = trimmed.chars();
            match chars.next() {
                Some(first) => format!("{}{}", first.to_uppercase(), chars.as_str()),
                None => String::new(),
            }
        })
        .filter(|s| !s.is_empty());
    (email, plan)
}

fn format_copilot_sku_label(raw: &str) -> Option<String> {
    let s = raw.trim().to_ascii_lowercase();
    if s.is_empty() {
        return None;
    }
    if s.contains("enterprise") {
        Some("Copilot Enterprise".to_string())
    } else if s.contains("business") {
        Some("Copilot Business".to_string())
    } else if s.contains("pro_plus") || s.contains("pro+") {
        Some("Copilot Pro+".to_string())
    } else if s.contains("pro") || s.contains("plus") {
        Some("Copilot Pro".to_string())
    } else if s.contains("free") {
        Some("Copilot Free".to_string())
    } else {
        Some(raw.trim().to_string())
    }
}

pub fn detect_antigravity_account(
    home: Option<&Path>,
    appdata: Option<&Path>,
) -> DetectedAgentAccount {
    if let Some(ad) = appdata {
        for folder in ["Antigravity IDE", "Antigravity"] {
            let db_path = ad.join(folder).join("User").join("globalStorage").join("state.vscdb");
            if !db_path.is_file() {
                continue;
            }
            let Ok(kv) = sqlite_ro::read_item_table_keys(&db_path) else {
                // Keep active identity sticky if IDE temporarily locks state.vscdb rather than falling through to stale files
                return DetectedAgentAccount::default();
            };
            let resolved = resolve_antigravity_account_from_kv(&kv);
            if resolved.fingerprint.is_some() {
                return resolved;
            }
        }

        let app_storage = ad.join("Antigravity").join("app_storage.json");
        if let Some(v) = read_json_strip_bom(&app_storage) {
            if let Some(user) = v
                .get("jetski.onboarding.lastLoginUsername")
                .and_then(|u| u.as_str())
                .filter(|s| !s.trim().is_empty())
            {
                return DetectedAgentAccount {
                    fingerprint: Some(hash_account_fingerprint(&format!("ag:{}", user))),
                    display_label: Some(user.trim().to_string()),
                    plan_label: None,
                };
            }
        }
    }

    if let Some(h) = home {
        let ga_path = h.join(".gemini").join("google_accounts.json");
        if let Some(v) = read_json_strip_bom(&ga_path) {
            if let Some(active) = v
                .get("active")
                .and_then(|x| x.as_str())
                .filter(|s| !s.trim().is_empty())
            {
                return DetectedAgentAccount {
                    fingerprint: Some(hash_account_fingerprint(&format!("ag:{}", active))),
                    display_label: Some(active.trim().to_string()),
                    plan_label: None,
                };
            }
        }
    }

    DetectedAgentAccount::default()
}

pub fn resolve_claude_config_dir(home: Option<&Path>) -> Option<PathBuf> {
    std::env::var_os("CLAUDE_CONFIG_DIR")
        .filter(|s| !s.to_string_lossy().trim().is_empty())
        .map(PathBuf::from)
        .or_else(|| home.map(|h| h.join(".claude")))
}

pub fn resolve_codex_home_dir(home: Option<&Path>) -> Option<PathBuf> {
    std::env::var_os("CODEX_HOME")
        .filter(|s| !s.to_string_lossy().trim().is_empty())
        .map(PathBuf::from)
        .or_else(|| home.map(|h| h.join(".codex")))
}

fn fnv1a_case_sensitive_hex(raw: &str) -> String {
    let mut h1: u64 = 0xcbf29ce484222325;
    let mut h2: u64 = 0xaf63bd4c8601b7df;
    for &b in raw.as_bytes() {
        h1 ^= b as u64;
        h1 = h1.wrapping_mul(0x100000001b3);
        h2 ^= (b as u64).wrapping_add(0x51);
        h2 = h2.wrapping_mul(0x100000001b3).rotate_left(9);
    }
    format!("{:08x}{:08x}", h1 as u32, h2 as u32)
}

fn extract_url_host_label(url: &str) -> Option<String> {
    let trimmed = url.trim();
    if trimmed.is_empty() {
        return None;
    }
    let without_scheme = trimmed
        .split_once("://")
        .map(|(_, rest)| rest)
        .unwrap_or(trimmed);
    let host_port = without_scheme.split(['/', '?']).next()?.trim();
    if host_port.is_empty() {
        return None;
    }
    Some(host_port.to_string())
}

fn merge_claude_settings_env(config_dir: &Path, out: &mut HashMap<String, String>) {
    for file_name in ["settings.json", "settings.local.json"] {
        let Some(v) = read_json_strip_bom(&config_dir.join(file_name)) else {
            continue;
        };
        if let Some(env_obj) = v.get("env").and_then(|x| x.as_object()) {
            for (k, val) in env_obj {
                if let Some(s) = val.as_str().map(str::trim).filter(|s| !s.is_empty()) {
                    out.insert(k.clone(), s.to_string());
                }
            }
        }
    }
}

fn resolve_claude_account_from_inputs(
    claude_json: Option<&serde_json::Value>,
    settings_env: &HashMap<String, String>,
) -> DetectedAgentAccount {
    let api_key = settings_env
        .get("ANTHROPIC_API_KEY")
        .or_else(|| settings_env.get("ANTHROPIC_AUTH_TOKEN"))
        .map(|s| s.trim())
        .filter(|s| !s.is_empty());
    let base_url = settings_env
        .get("ANTHROPIC_BASE_URL")
        .map(|s| s.trim())
        .filter(|s| !s.is_empty());
    let use_bedrock = settings_env
        .get("CLAUDE_CODE_USE_BEDROCK")
        .is_some_and(|v| v.trim() == "1" || v.eq_ignore_ascii_case("true"));
    let use_vertex = settings_env
        .get("CLAUDE_CODE_USE_VERTEX")
        .is_some_and(|v| v.trim() == "1" || v.eq_ignore_ascii_case("true"));

    // Explicit API key, Bedrock, or Vertex configuration overrides OAuth in Claude Code
    if api_key.is_some() || use_bedrock || use_vertex {
        let sig_raw = format!(
            "{}|{}|{}|{}",
            base_url.unwrap_or(""),
            api_key.unwrap_or(""),
            use_bedrock,
            use_vertex
        );
        let profile_hash = fnv1a_case_sensitive_hex(&sig_raw);
        let display_label = if use_bedrock {
            Some("Bedrock".to_string())
        } else if use_vertex {
            Some("Vertex AI".to_string())
        } else if let Some(host) = base_url.and_then(extract_url_host_label) {
            Some(format!("API · {}", host))
        } else {
            Some("API Key".to_string())
        };
        return DetectedAgentAccount {
            fingerprint: Some(hash_account_fingerprint(&format!("cc-api:{}", profile_hash))),
            display_label,
            plan_label: None,
        };
    }

    let Some(v) = claude_json else {
        return DetectedAgentAccount::default();
    };
    let oauth_uuid = v
        .pointer("/oauthAccount/accountUuid")
        .and_then(|x| x.as_str())
        .filter(|s| !s.trim().is_empty());
    let email = v
        .pointer("/oauthAccount/emailAddress")
        .and_then(|x| x.as_str())
        .filter(|s| !s.trim().is_empty());
    let display_name = v
        .pointer("/oauthAccount/displayName")
        .and_then(|x| x.as_str())
        .filter(|s| !s.trim().is_empty());
    let org_role = v
        .pointer("/oauthAccount/organizationRole")
        .and_then(|x| x.as_str())
        .filter(|s| !s.trim().is_empty())
        .map(str::to_string);
    let user_id = v
        .get("userID")
        .and_then(|x| x.as_str())
        .filter(|s| !s.trim().is_empty());

    if let Some(id_raw) = oauth_uuid.or(email) {
        let label = display_name
            .map(str::to_string)
            .or_else(|| email.map(|s| s.trim().to_string()));
        return DetectedAgentAccount {
            fingerprint: Some(hash_account_fingerprint(&format!("cc:{}", id_raw))),
            display_label: label,
            plan_label: org_role,
        };
    }

    if let Some(primary_key) = v
        .get("primaryApiKey")
        .and_then(|x| x.as_str())
        .map(str::trim)
        .filter(|s| !s.is_empty())
    {
        let key_hash = fnv1a_case_sensitive_hex(primary_key);
        let label = base_url
            .and_then(extract_url_host_label)
            .map(|h| format!("API · {}", h))
            .unwrap_or_else(|| "API Key".to_string());
        return DetectedAgentAccount {
            fingerprint: Some(hash_account_fingerprint(&format!("cc-api:{}", key_hash))),
            display_label: Some(label),
            plan_label: None,
        };
    }

    let Some(uid) = user_id else {
        return DetectedAgentAccount::default();
    };
    DetectedAgentAccount {
        fingerprint: Some(hash_account_fingerprint(&format!("cc:{}", uid))),
        display_label: None,
        plan_label: None,
    }
}

pub fn detect_claude_account(home: Option<&Path>) -> DetectedAgentAccount {
    let mut candidate_files: Vec<PathBuf> = Vec::new();
    if let Some(cfg_dir) = std::env::var_os("CLAUDE_CONFIG_DIR")
        .filter(|s| !s.to_string_lossy().trim().is_empty())
        .map(PathBuf::from)
    {
        candidate_files.push(cfg_dir.join(".claude.json"));
    }
    if let Some(h) = home {
        candidate_files.push(h.join(".claude.json"));
    }
    let claude_json = candidate_files.iter().find_map(|p| read_json_strip_bom(p));

    let mut settings_env: HashMap<String, String> = HashMap::new();
    if let Some(cfg_dir) = resolve_claude_config_dir(home) {
        merge_claude_settings_env(&cfg_dir, &mut settings_env);
    }
    for key in [
        "ANTHROPIC_API_KEY",
        "ANTHROPIC_AUTH_TOKEN",
        "ANTHROPIC_BASE_URL",
        "CLAUDE_CODE_USE_BEDROCK",
        "CLAUDE_CODE_USE_VERTEX",
    ] {
        if let Some(val) = std::env::var(key).ok().filter(|s| !s.trim().is_empty()) {
            settings_env.insert(key.to_string(), val);
        }
    }

    resolve_claude_account_from_inputs(claude_json.as_ref(), &settings_env)
}

pub fn detect_codex_account(home: Option<&Path>) -> DetectedAgentAccount {
    let mut candidate_files: Vec<PathBuf> = Vec::new();
    if let Some(codex_home) = std::env::var_os("CODEX_HOME").map(PathBuf::from) {
        candidate_files.push(codex_home.join("auth.json"));
    }
    if let Some(h) = home {
        candidate_files.push(h.join(".codex").join("auth.json"));
    }
    let Some(v) = candidate_files.iter().find_map(|p| read_json_strip_bom(p)) else {
        return DetectedAgentAccount::default();
    };
    let acct_id = v
        .pointer("/tokens/account_id")
        .and_then(|x| x.as_str())
        .filter(|s| !s.trim().is_empty());
    let auth_mode = v
        .get("auth_mode")
        .and_then(|x| x.as_str())
        .filter(|s| !s.trim().is_empty());
    let api_key = v
        .get("OPENAI_API_KEY")
        .and_then(|x| x.as_str())
        .filter(|s| !s.trim().is_empty());
    let (jwt_email, jwt_plan) = v
        .pointer("/tokens/id_token")
        .and_then(|x| x.as_str())
        .map(decode_jwt_profile_claims)
        .unwrap_or((None, None));

    let Some(raw) = acct_id.or(jwt_email.as_deref()).or(api_key).or(auth_mode) else {
        return DetectedAgentAccount::default();
    };
    DetectedAgentAccount {
        fingerprint: Some(hash_account_fingerprint(&format!("codex:{}", raw))),
        display_label: jwt_email.or_else(|| auth_mode.map(str::to_string)),
        plan_label: jwt_plan,
    }
}

pub fn detect_cursor_account(appdata: Option<&Path>) -> DetectedAgentAccount {
    let Some(ad) = appdata else {
        return DetectedAgentAccount::default();
    };
    let db_path = ad
        .join("Cursor")
        .join("User")
        .join("globalStorage")
        .join("state.vscdb");
    let kv = sqlite_ro::read_item_table_keys(&db_path).unwrap_or_default();
    let email = kv
        .get("cursorAuth/cachedEmail")
        .map(|s| s.trim())
        .filter(|s| !s.is_empty());
    let plan = kv
        .get("cursorAuth/stripeMembershipType")
        .map(|s| s.trim().to_string())
        .filter(|s| !s.is_empty());

    let Some(raw) = email else {
        return DetectedAgentAccount::default();
    };
    DetectedAgentAccount {
        fingerprint: Some(hash_account_fingerprint(&format!("cursor:{}", raw))),
        display_label: Some(raw.to_string()),
        plan_label: plan,
    }
}

pub fn detect_copilot_account(
    home: Option<&Path>,
    appdata: Option<&Path>,
) -> DetectedAgentAccount {
    let mut cfg_login: Option<String> = None;
    if let Some(h) = home {
        let cfg_path = h.join(".copilot").join("config.json");
        if let Some(v) = read_json_strip_bom(&cfg_path) {
            cfg_login = v
                .pointer("/last_logged_in_user/login")
                .or_else(|| v.get("user"))
                .or_else(|| v.get("github_user"))
                .and_then(|x| x.as_str())
                .map(|s| s.trim().to_string())
                .filter(|s| !s.is_empty());
        }
    }

    let mut matched_sku: Option<String> = None;
    if let Some(ad) = appdata {
        for editor_dir in ["Code", "Code - Insiders", "Cursor", "Antigravity IDE"] {
            let db_path = ad
                .join(editor_dir)
                .join("User")
                .join("globalStorage")
                .join("state.vscdb");
            let kv = sqlite_ro::read_item_table_keys(&db_path).unwrap_or_default();
            if matched_sku.is_none() {
                matched_sku = kv
                    .get("extensionsAssignmentFilterProvider.copilotSku")
                    .and_then(|s| format_copilot_sku_label(s));
            }
            if cfg_login.is_some() && matched_sku.is_some() {
                break;
            }
            if cfg_login.is_none() {
                if let Some(user) = kv
                    .get("github.copilot-github")
                    .map(|s| s.trim())
                    .filter(|s| !s.is_empty())
                {
                    return DetectedAgentAccount {
                        fingerprint: Some(hash_account_fingerprint(&format!("copilot:{}", user))),
                        display_label: Some(user.to_string()),
                        plan_label: matched_sku,
                    };
                }
            }
        }
    }

    if let Some(login) = cfg_login {
        return DetectedAgentAccount {
            fingerprint: Some(hash_account_fingerprint(&format!("copilot:{}", login))),
            display_label: Some(login),
            plan_label: matched_sku,
        };
    }

    DetectedAgentAccount::default()
}

pub fn detect_agent_account(
    agent_id: &str,
    home: Option<&Path>,
    appdata: Option<&Path>,
) -> DetectedAgentAccount {
    match agent_id {
        "antigravity" => detect_antigravity_account(home, appdata),
        "claude_code" => detect_claude_account(home),
        "codex" => detect_codex_account(home),
        "cursor" => detect_cursor_account(appdata),
        "copilot" => detect_copilot_account(home, appdata),
        _ => DetectedAgentAccount::default(),
    }
}

fn session_store_path() -> Option<PathBuf> {
    let localapp = std::env::var_os("LOCALAPPDATA")?;
    Some(PathBuf::from(localapp).join("Gili").join("ai_account_sessions.json"))
}

fn load_store_from_disk() -> AccountSessionStore {
    let Some(path) = session_store_path() else {
        return AccountSessionStore::default();
    };
    let Ok(raw) = fs::read_to_string(&path) else {
        return AccountSessionStore::default();
    };
    serde_json::from_str(&raw).unwrap_or_default()
}

fn save_store_to_disk(store: &AccountSessionStore) {
    let Some(path) = session_store_path() else {
        return;
    };
    if let Some(parent) = path.parent() {
        let _ = fs::create_dir_all(parent);
    }
    if let Ok(json) = serde_json::to_string_pretty(store) {
        let tmp = path.with_extension("json.tmp");
        if fs::write(&tmp, &json).is_ok() {
            if fs::rename(&tmp, &path).is_err() {
                let _ = fs::write(&path, &json);
                let _ = fs::remove_file(&tmp);
            }
        } else {
            let _ = fs::write(&path, &json);
        }
    }
}

fn prune_stale_windows(state: &mut AgentSessionState, now_secs: u64) {
    let cutoff = now_secs.saturating_sub(8 * 86400);
    state
        .windows
        .retain(|w| w.end_secs.is_none_or(|end| end >= cutoff));
    if state.windows.len() > 32 {
        let drop_n = state.windows.len() - 32;
        state.windows.drain(0..drop_n);
    }
}

/// Keeps rolling per-account time windows aligned with the signed-in account.
/// Returns `true` when state changed and should be persisted.
pub fn sync_agent_session_state(
    state: &mut AgentSessionState,
    detected_fp: Option<&str>,
    now_secs: u64,
) -> bool {
    let target_fp = detected_fp.unwrap_or("_default");
    let mut dirty = false;

    match state.active_fingerprint.as_deref() {
        None => {
            state.active_fingerprint = Some(target_fp.to_string());
            if state.windows.is_empty() {
                state.windows.push(AccountUsageWindow {
                    fingerprint: target_fp.to_string(),
                    start_secs: 0,
                    end_secs: None,
                });
            }
            dirty = true;
        }
        Some(prev) if prev != target_fp => {
            // Only treat an actual identity transition (skipping anonymous -> real first identity unless manual reset)
            let is_initial_anonymous_upgrade = prev == "_default" && detected_fp.is_some();
            if is_initial_anonymous_upgrade {
                for w in &mut state.windows {
                    if w.fingerprint == "_default" {
                        w.fingerprint = target_fp.to_string();
                    }
                }
            } else if detected_fp.is_some() {
                for w in &mut state.windows {
                    if w.end_secs.is_none() {
                        w.end_secs = Some(now_secs);
                    }
                }
                state.windows.push(AccountUsageWindow {
                    fingerprint: target_fp.to_string(),
                    start_secs: now_secs,
                    end_secs: None,
                });
            }
            if detected_fp.is_some() {
                state.active_fingerprint = Some(target_fp.to_string());
                dirty = true;
            }
        }
        Some(_) => {
            if !state
                .windows
                .iter()
                .any(|w| w.end_secs.is_none() && w.fingerprint == target_fp)
            {
                state.windows.push(AccountUsageWindow {
                    fingerprint: target_fp.to_string(),
                    start_secs: now_secs,
                    end_secs: None,
                });
                dirty = true;
            }
        }
    }

    if dirty {
        prune_stale_windows(state, now_secs);
    }
    dirty
}

pub fn reset_agent_session_state(
    state: &mut AgentSessionState,
    detected_fp: Option<&str>,
    now_secs: u64,
) {
    let fp = detected_fp
        .map(str::to_string)
        .or_else(|| state.active_fingerprint.clone())
        .unwrap_or_else(|| "_default".to_string());

    for w in &mut state.windows {
        if w.end_secs.is_none() {
            w.end_secs = Some(now_secs);
        }
    }
    // Trim historical windows for the active fingerprint below now_secs so reset zeroes both 5h and 7d
    state.windows.retain(|w| w.fingerprint != fp);
    state.active_fingerprint = Some(fp.clone());
    state.windows.push(AccountUsageWindow {
        fingerprint: fp,
        start_secs: now_secs,
        end_secs: None,
    });
    prune_stale_windows(state, now_secs);
}

pub fn event_matches_session(state: &AgentSessionState, ev_ts: u64) -> bool {
    if state.windows.is_empty() {
        return true;
    }
    let Some(active) = state.active_fingerprint.as_deref() else {
        return true;
    };
    state.windows.iter().any(|w| {
        w.fingerprint == active && ev_ts >= w.start_secs && w.end_secs.is_none_or(|e| ev_ts < e)
    })
}

pub fn current_session_start_secs(state: &AgentSessionState) -> Option<u64> {
    let active = state.active_fingerprint.as_deref()?;
    state
        .windows
        .iter()
        .rev()
        .find(|w| w.fingerprint == active && w.end_secs.is_none() && w.start_secs > 0)
        .map(|w| w.start_secs)
}

pub fn sync_all_agent_sessions(
    detected: &[(String, Option<String>)],
    now_secs: u64,
) -> HashMap<String, AgentSessionState> {
    let cell = SESSION_STORE.get_or_init(|| Mutex::new(None));
    let mut guard = cell.lock().unwrap_or_else(|e| e.into_inner());
    let store = guard.get_or_insert_with(load_store_from_disk);

    let mut dirty = false;
    for (agent_id, fp) in detected {
        let entry = store.agents.entry(agent_id.clone()).or_default();
        if sync_agent_session_state(entry, fp.as_deref(), now_secs) {
            dirty = true;
        }
    }
    if dirty {
        save_store_to_disk(store);
    }
    store.agents.clone()
}

pub fn trigger_manual_agent_session_reset(
    agent_id: &str,
    detected_fp: Option<&str>,
    now_secs: u64,
) -> AgentSessionState {
    let cell = SESSION_STORE.get_or_init(|| Mutex::new(None));
    let mut guard = cell.lock().unwrap_or_else(|e| e.into_inner());
    let store = guard.get_or_insert_with(load_store_from_disk);

    let entry = store.agents.entry(agent_id.to_string()).or_default();
    reset_agent_session_state(entry, detected_fp, now_secs);
    let snapshot = entry.clone();
    save_store_to_disk(store);
    snapshot
}

#[cfg(test)]
mod tests {
    use super::*;

    fn encode_varint(mut v: u64, out: &mut Vec<u8>) {
        loop {
            let b = (v & 0x7f) as u8;
            v >>= 7;
            if v == 0 {
                out.push(b);
                break;
            }
            out.push(b | 0x80);
        }
    }

    fn encode_ld(field: u32, bytes: &[u8], out: &mut Vec<u8>) {
        encode_varint(((field as u64) << 3) | 2, out);
        encode_varint(bytes.len() as u64, out);
        out.extend_from_slice(bytes);
    }

    #[test]
    fn test_account_switch_and_reset_isolation() {
        let mut st = AgentSessionState::default();
        assert!(sync_agent_session_state(&mut st, Some("acct_a"), 1000));
        assert!(event_matches_session(&st, 900));
        assert_eq!(current_session_start_secs(&st), None);

        // Switch A -> B at t=2000: historical events < 2000 must no longer count for B
        assert!(sync_agent_session_state(&mut st, Some("acct_b"), 2000));
        assert!(!event_matches_session(&st, 900));
        assert!(!event_matches_session(&st, 1999));
        assert!(event_matches_session(&st, 2000));
        assert!(event_matches_session(&st, 2500));
        assert_eq!(current_session_start_secs(&st), Some(2000));

        // Switch back B -> A at t=3000: A keeps [0..2000) and [3000..), excludes B's [2000..3000)
        assert!(sync_agent_session_state(&mut st, Some("acct_a"), 3000));
        assert!(event_matches_session(&st, 900));
        assert!(!event_matches_session(&st, 2500));
        assert!(event_matches_session(&st, 3100));

        // Manual reset for A at t=4000 discards prior A prompts
        reset_agent_session_state(&mut st, Some("acct_a"), 4000);
        assert!(!event_matches_session(&st, 900));
        assert!(!event_matches_session(&st, 3500));
        assert!(event_matches_session(&st, 4000));
        assert_eq!(current_session_start_secs(&st), Some(4000));
    }

    #[test]
    fn test_parse_antigravity_user_status_b64_extracts_safe_fields() {
        let mut plan_msg = Vec::new();
        encode_ld(2, b"Google AI Pro", &mut plan_msg);

        let mut user_msg = Vec::new();
        encode_ld(3, b"Work Studio", &mut user_msg);
        encode_ld(7, b"developer@example.com", &mut user_msg);
        encode_ld(36, &plan_msg, &mut user_msg);

        let inner_b64 = base64::engine::general_purpose::STANDARD.encode(&user_msg);
        let mut b64_wrap = Vec::new();
        encode_ld(1, inner_b64.as_bytes(), &mut b64_wrap);

        let mut f2_wrap = Vec::new();
        encode_ld(1, b"userStatusSentinelKey", &mut f2_wrap);
        encode_ld(2, &b64_wrap, &mut f2_wrap);

        let mut outer = Vec::new();
        encode_ld(1, &f2_wrap, &mut outer);
        let encoded = base64::engine::general_purpose::STANDARD.encode(&outer);

        let parsed = parse_antigravity_user_status_b64(&encoded);
        assert_eq!(parsed.display_label.as_deref(), Some("Work Studio"));
        assert_eq!(parsed.plan_label.as_deref(), Some("Google AI Pro"));
        let fp = parsed.fingerprint.expect("fingerprint should be derived");
        assert!(fp.starts_with("acct_"));
        assert!(!fp.contains("developer@example.com"));
    }

    #[test]
    fn test_resolve_antigravity_prefers_active_login_over_stale_user_status() {
        let mut plan_msg = Vec::new();
        encode_ld(2, b"Google AI Pro", &mut plan_msg);
        let mut stale_user = Vec::new();
        encode_ld(3, b"Stale Workspace", &mut stale_user);
        encode_ld(7, b"old-stale@example.com", &mut stale_user);
        encode_ld(36, &plan_msg, &mut stale_user);
        let inner_b64 = base64::engine::general_purpose::STANDARD.encode(&stale_user);
        let mut b64_wrap = Vec::new();
        encode_ld(1, inner_b64.as_bytes(), &mut b64_wrap);
        let mut f2_wrap = Vec::new();
        encode_ld(1, b"userStatusSentinelKey", &mut f2_wrap);
        encode_ld(2, &b64_wrap, &mut f2_wrap);
        let mut outer = Vec::new();
        encode_ld(1, &f2_wrap, &mut outer);
        let stale_b64 = base64::engine::general_purpose::STANDARD.encode(&outer);

        let mut kv = HashMap::new();
        kv.insert("antigravityUnifiedStateSync.userStatus".to_string(), stale_b64);
        kv.insert(
            "google.google-antigravity".to_string(),
            r#"{"antigravity-storage":{"agy.onboarding.lastLoginUsername":"active-user@example.com"}}"#.to_string(),
        );

        let mismatch_res = resolve_antigravity_account_from_kv(&kv);
        assert_eq!(
            mismatch_res.display_label.as_deref(),
            Some("active-user@example.com")
        );
        assert_eq!(mismatch_res.plan_label, None);

        // When userStatus email matches active login, display_label and plan_label merge cleanly
        kv.insert(
            "google.google-antigravity".to_string(),
            r#"{"antigravity-storage":{"agy.onboarding.lastLoginUsername":"old-stale@example.com"}}"#.to_string(),
        );
        let matched_res = resolve_antigravity_account_from_kv(&kv);
        assert_eq!(matched_res.display_label.as_deref(), Some("Stale Workspace"));
        assert_eq!(matched_res.plan_label.as_deref(), Some("Google AI Pro"));
    }

    #[test]
    fn test_codex_jwt_claims_and_copilot_sku_helpers() {
        let header = base64::engine::general_purpose::URL_SAFE_NO_PAD.encode(b"{}");
        let payload = base64::engine::general_purpose::URL_SAFE_NO_PAD.encode(
            br#"{"email":"codex@example.com","https://api.openai.com/auth":{"chatgpt_plan_type":"plus"}}"#,
        );
        let fake_jwt = format!("{}.{}.sig", header, payload);
        let (email, plan) = decode_jwt_profile_claims(&fake_jwt);
        assert_eq!(email.as_deref(), Some("codex@example.com"));
        assert_eq!(plan.as_deref(), Some("Plus"));

        assert_eq!(
            format_copilot_sku_label("free_limited_copilot").as_deref(),
            Some("Copilot Free")
        );
        assert_eq!(
            format_copilot_sku_label("copilot_pro_plus").as_deref(),
            Some("Copilot Pro+")
        );
    }

    #[test]
    fn test_resolve_claude_account_oauth_api_profile_and_fallback() {
        let empty_env = HashMap::new();
        let anon = serde_json::json!({ "userID": "anon-user-123" });
        let d_anon = resolve_claude_account_from_inputs(Some(&anon), &empty_env);
        assert_eq!(d_anon.display_label, None);
        assert_eq!(
            d_anon.fingerprint.as_deref(),
            Some(hash_account_fingerprint("cc:anon-user-123").as_str())
        );

        let oauth_a = serde_json::json!({
            "userID": "anon-user-123",
            "oauthAccount": {
                "accountUuid": "uuid-acc-1",
                "emailAddress": "alice@example.com",
                "displayName": "Alice",
                "organizationRole": "admin"
            }
        });
        let oauth_b = serde_json::json!({
            "userID": "anon-user-123",
            "oauthAccount": {
                "accountUuid": "uuid-acc-2",
                "emailAddress": "bob@example.com",
                "displayName": "Bob"
            }
        });
        let d_a = resolve_claude_account_from_inputs(Some(&oauth_a), &empty_env);
        let d_b = resolve_claude_account_from_inputs(Some(&oauth_b), &empty_env);
        assert_eq!(d_a.display_label.as_deref(), Some("Alice"));
        assert_eq!(d_a.plan_label.as_deref(), Some("admin"));
        assert_eq!(d_b.display_label.as_deref(), Some("Bob"));
        assert_eq!(d_b.plan_label, None);
        assert_ne!(d_a.fingerprint, d_b.fingerprint);
        assert_ne!(d_a.fingerprint, d_anon.fingerprint);

        let mut api_env = HashMap::new();
        api_env.insert("ANTHROPIC_BASE_URL".into(), "https://api.z.ai/api/anthropic".into());
        api_env.insert("ANTHROPIC_AUTH_TOKEN".into(), "sk-secret-value-1".into());
        let d_api_1 = resolve_claude_account_from_inputs(Some(&oauth_a), &api_env);
        assert_eq!(d_api_1.display_label.as_deref(), Some("API · api.z.ai"));
        assert_ne!(d_api_1.fingerprint, d_a.fingerprint);

        api_env.insert("ANTHROPIC_AUTH_TOKEN".into(), "sk-secret-value-2".into());
        let d_api_2 = resolve_claude_account_from_inputs(Some(&oauth_a), &api_env);
        assert_ne!(d_api_1.fingerprint, d_api_2.fingerprint);
    }
}
