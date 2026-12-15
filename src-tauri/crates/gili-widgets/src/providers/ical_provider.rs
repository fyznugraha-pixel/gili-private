use crate::providers::AgendaItem;
use serde::{Deserialize, Serialize};
use std::collections::{BTreeSet, HashSet};
use std::io::Read;
use std::time::Duration;

pub const ICAL_CRED_TARGET: &str = "GiliNotch/DesktopWidget/ical_url";
const MAX_ICS_BYTES: u64 = 4 * 1024 * 1024;
const MAX_EVENTS_OUT: usize = 256;
const MAX_MULTIDAY_SPAN: i64 = 14;

#[derive(Debug, Clone, Serialize, Deserialize, Default)]
pub struct IcalFeedSnapshot {
    pub configured: bool,
    pub events: Vec<AgendaItem>,
    pub synced_count: usize,
    pub updated_label: String,
    pub error: Option<String>,
}

/// Validates and normalizes an iCal feed URL (`webcal://` -> `https://`), blocking local/private hosts.
pub fn validate_ical_url(raw: &str) -> Result<String, String> {
    let trimmed = raw.trim();
    if trimmed.is_empty() {
        return Err("URL iCal tidak boleh kosong.".to_string());
    }
    if trimmed
        .bytes()
        .any(|b| b <= 0x20 || b == 0x7F)
    {
        return Err("URL iCal mengandung spasi atau karakter tidak valid.".to_string());
    }
    let normalized = if let Some(rest) = trimmed
        .get(..9)
        .filter(|p| p.eq_ignore_ascii_case("webcal://"))
        .and_then(|_| trimmed.get(9..))
    {
        format!("https://{rest}")
    } else if trimmed
        .get(..8)
        .map(|p| p.eq_ignore_ascii_case("https://"))
        .unwrap_or(false)
    {
        trimmed.to_string()
    } else {
        return Err("URL iCal wajib menggunakan https:// atau webcal://.".to_string());
    };

    let after = &normalized["https://".len()..];
    let authority = after.split(&['/', '?', '#'][..]).next().unwrap_or("");
    let host_port = authority.rsplit('@').next().unwrap_or(authority);
    let host = if host_port.starts_with('[') {
        host_port
            .split(']')
            .next()
            .unwrap_or("")
            .trim_start_matches('[')
            .to_ascii_lowercase()
    } else {
        host_port.split(':').next().unwrap_or("").to_ascii_lowercase()
    };

    if is_disallowed_ical_host(&host) {
        return Err("Host lokal atau privat tidak diizinkan untuk feed iCal.".to_string());
    }
    Ok(normalized)
}

pub(crate) fn is_disallowed_ip(ip: std::net::IpAddr) -> bool {
    match ip {
        std::net::IpAddr::V4(v4) => {
            let oct = v4.octets();
            let is_cgnat = oct[0] == 100 && (64..=127).contains(&oct[1]);
            v4.is_loopback()
                || v4.is_private()
                || v4.is_link_local()
                || v4.is_unspecified()
                || v4.is_multicast()
                || v4.is_broadcast()
                || is_cgnat
        }
        std::net::IpAddr::V6(v6) => {
            if let Some(v4) = v6.to_ipv4_mapped() {
                return is_disallowed_ip(std::net::IpAddr::V4(v4));
            }
            let seg0 = v6.segments()[0];
            v6.is_loopback()
                || v6.is_unspecified()
                || v6.is_multicast()
                || (seg0 & 0xfe00) == 0xfc00
                || (seg0 & 0xffc0) == 0xfe80
        }
    }
}

fn is_numeric_or_shorthand_ip_host(h: &str) -> bool {
    let labels: Vec<&str> = h.split('.').collect();
    if labels.is_empty() {
        return false;
    }
    labels.iter().all(|part| {
        !part.is_empty()
            && (part.bytes().all(|b| b.is_ascii_digit())
                || part
                    .strip_prefix("0x")
                    .map(|hex| !hex.is_empty() && hex.bytes().all(|b| b.is_ascii_hexdigit()))
                    .unwrap_or(false))
    })
}

pub(crate) fn is_disallowed_ical_host(host: &str) -> bool {
    let h = host.trim().trim_end_matches('.').to_ascii_lowercase();
    if h.is_empty()
        || h == "localhost"
        || h == "0.0.0.0"
        || h == "::"
        || h == "::1"
        || h.ends_with(".local")
        || h.ends_with(".internal")
        || h.starts_with("127.")
        || h.starts_with("10.")
        || h.starts_with("192.168.")
        || h.starts_with("169.254.")
        || h.starts_with("fe80:")
        || h.starts_with("::ffff:")
    {
        return true;
    }
    if let Ok(ip) = h.parse::<std::net::IpAddr>() {
        return is_disallowed_ip(ip);
    }
    // Reject non-canonical / shorthand numeric IPv4 literals (e.g. 127.1, 2130706433, 0x7f000001)
    if is_numeric_or_shorthand_ip_host(&h) {
        return true;
    }
    if let Some(rest) = h.strip_prefix("172.") {
        if let Some(second_octet) = rest.split('.').next().and_then(|s| s.parse::<u8>().ok()) {
            if (16..=31).contains(&second_octet) {
                return true;
            }
        }
    }
    false
}

pub(crate) fn extract_host_and_port_https(url: &str) -> Option<(String, u16)> {
    let after = url.strip_prefix("https://")?;
    let authority = after.split(&['/', '?', '#'][..]).next().unwrap_or("");
    let host_port = authority.rsplit('@').next().unwrap_or(authority);
    if host_port.starts_with('[') {
        let end_bracket = host_port.find(']')?;
        let host = host_port[1..end_bracket].to_ascii_lowercase();
        let port = host_port[end_bracket + 1..]
            .strip_prefix(':')
            .and_then(|p| p.parse::<u16>().ok())
            .unwrap_or(443);
        Some((host, port))
    } else if let Some((h, p)) = host_port.rsplit_once(':') {
        let port = p.parse::<u16>().ok().unwrap_or(443);
        Some((h.to_ascii_lowercase(), port))
    } else {
        Some((host_port.to_ascii_lowercase(), 443))
    }
}

pub(crate) fn verify_resolved_host_public(url: &str) -> Result<(), String> {
    use std::net::ToSocketAddrs;
    let (host, port) = extract_host_and_port_https(url)
        .ok_or_else(|| "Host URL tidak valid.".to_string())?;
    if is_disallowed_ical_host(&host) {
        return Err("Host lokal atau privat tidak diizinkan.".to_string());
    }
    let addrs = (host.as_str(), port)
        .to_socket_addrs()
        .map_err(|_| "Gagal menyelesaikan alamat host.".to_string())?;
    let mut resolved_any = false;
    for addr in addrs {
        resolved_any = true;
        if is_disallowed_ip(addr.ip()) {
            return Err("Host mengarah ke alamat IP lokal atau privat yang tidak diizinkan.".to_string());
        }
    }
    if !resolved_any {
        return Err("Host tidak memiliki alamat IP yang valid.".to_string());
    }
    Ok(())
}

pub(crate) fn resolve_redirect_url(base_url: &str, location: &str) -> Result<String, String> {
    let loc = location.trim();
    if loc.is_empty() {
        return Err("Header Location redirect kosong.".to_string());
    }
    if loc.starts_with("https://") || loc.starts_with("http://") || loc.starts_with("webcal://") {
        return Ok(loc.to_string());
    }
    if loc.starts_with("//") {
        return Ok(format!("https:{loc}"));
    }
    let after_scheme = base_url
        .strip_prefix("https://")
        .ok_or_else(|| "Base URL redirect tidak valid.".to_string())?;
    let authority = after_scheme.split(&['/', '?', '#'][..]).next().unwrap_or("");
    if loc.starts_with('/') {
        Ok(format!("https://{authority}{loc}"))
    } else {
        let base_no_q = base_url.split(&['?', '#'][..]).next().unwrap_or(base_url);
        let prefix = match base_no_q.rfind('/') {
            Some(idx) if idx >= "https://".len() => &base_no_q[..=idx],
            _ => return Ok(format!("https://{authority}/{loc}")),
        };
        Ok(format!("{prefix}{loc}"))
    }
}

/// Converts Gregorian `(year, month 1..=12, day 1..=31)` to days since `1970-01-01`.
pub fn days_from_civil(y: i32, m: u32, d: u32) -> i64 {
    let mut yr = y as i64;
    let mn = m as i64;
    if mn <= 2 {
        yr -= 1;
    }
    let era = if yr >= 0 { yr } else { yr - 399 } / 400;
    let yoe = yr - era * 400;
    let adj_m = if mn > 2 { mn - 3 } else { mn + 9 };
    let doy = (153 * adj_m + 2) / 5 + d as i64 - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    era * 146_097 + doe - 719_468
}

/// Inverse of `days_from_civil`: returns `(year, month 1..=12, day 1..=31)`.
pub fn civil_from_days(z: i64) -> (i32, u32, u32) {
    let shifted = z + 719_468;
    let era = if shifted >= 0 {
        shifted
    } else {
        shifted - 146_096
    } / 146_097;
    let doe = shifted - era * 146_097;
    let yoe = (doe - doe / 1460 + doe / 36_524 - doe / 146_096) / 365;
    let mut y = yoe + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let m = if mp < 10 { mp + 3 } else { mp - 9 };
    if m <= 2 {
        y += 1;
    }
    (y as i32, m as u32, d as u32)
}

/// Returns Sunday-based weekday (`0 = SU .. 6 = SA`) for a day serial from `days_from_civil`.
fn weekday_from_days(day_serial: i64) -> u8 {
    // 1970-01-01 (day 0) was Thursday (4)
    (day_serial + 4).rem_euclid(7) as u8
}

fn days_in_month_gregorian(year: i32, month: u32) -> u32 {
    let leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    match month {
        1 | 3 | 5 | 7 | 8 | 10 | 12 => 31,
        4 | 6 | 9 | 11 => 30,
        2 => {
            if leap {
                29
            } else {
                28
            }
        }
        _ => 30,
    }
}

fn unfold_ics_lines(raw: &str) -> Vec<String> {
    let mut lines: Vec<String> = Vec::new();
    for part in raw.split('\n') {
        let line = part.trim_end_matches('\r');
        if let Some(cont) = line.strip_prefix(' ').or_else(|| line.strip_prefix('\t')) {
            if let Some(prev) = lines.last_mut() {
                prev.push_str(cont);
            }
        } else if !line.is_empty() {
            lines.push(line.to_string());
        }
    }
    lines
}

fn unescape_ics_text(raw: &str) -> String {
    let mut out = String::with_capacity(raw.len());
    let mut chars = raw.chars();
    while let Some(ch) = chars.next() {
        if ch == '\\' {
            match chars.next() {
                Some('n') | Some('N') => out.push(' '),
                Some('\\') => out.push('\\'),
                Some(',') => out.push(','),
                Some(';') => out.push(';'),
                Some(other) => out.push(other),
                None => {}
            }
        } else {
            out.push(ch);
        }
    }
    out.split_whitespace().collect::<Vec<_>>().join(" ")
}

#[derive(Debug, Clone, Copy)]
struct ParsedIcsDt {
    day_serial: i64,
    ymd: (i32, u32, u32),
    hhmm: Option<(u32, u32)>,
}

fn parse_tzid_utc_offset_mins(params_upper: &str) -> Option<i32> {
    let idx = params_upper.find("TZID=")?;
    let rest = &params_upper[idx + 5..];
    let raw = rest.split(';').next().unwrap_or("").trim().trim_matches('"');
    if raw == "UTC" || raw == "GMT" || raw == "ETC/UTC" || raw == "ETC/GMT" {
        return Some(0);
    }
    // Outlook/Exchange form: "(UTC+07:00) BANGKOK, HANOI, JAKARTA" or "UTC-05:00"
    if let Some(u_idx) = raw.find("UTC").or_else(|| raw.find("GMT")) {
        let after = &raw[u_idx + 3..];
        let sign = match after.as_bytes().first().copied() {
            Some(b'+') => 1,
            Some(b'-') => -1,
            _ => return None,
        };
        let digits = &after[1..];
        let hh: i32 = digits.get(0..2)?.parse().ok()?;
        let mm: i32 = if digits.as_bytes().get(2) == Some(&b':') {
            digits.get(3..5)?.parse().ok()?
        } else {
            digits.get(2..4).and_then(|s| s.parse().ok()).unwrap_or(0)
        };
        if hh <= 14 && mm < 60 {
            return Some(sign * (hh * 60 + mm));
        }
    }
    // Common IANA timezone identifiers used by Google Calendar / Apple iCloud / Outlook
    match raw {
        "ASIA/JAKARTA" | "ASIA/PONTIANAK" | "ASIA/BANGKOK" | "ASIA/HO_CHI_MINH" | "ASIA/SAIGON" => Some(420),
        "ASIA/MAKASSAR" | "ASIA/SINGAPORE" | "ASIA/KUALA_LUMPUR" | "ASIA/MANILA" | "ASIA/SHANGHAI" | "ASIA/HONG_KONG" | "ASIA/TAIPEI" | "AUSTRALIA/PERTH" => Some(480),
        "ASIA/JAYAPURA" | "ASIA/TOKYO" | "ASIA/SEOUL" => Some(540),
        "ASIA/KOLKATA" | "ASIA/CALCUTTA" => Some(330),
        "ASIA/DUBAI" | "ASIA/MUSCAT" => Some(240),
        "ASIA/RIYADH" | "ASIA/QATAR" | "EUROPE/ISTANBUL" | "EUROPE/MOSCOW" => Some(180),
        "EUROPE/LONDON" => Some(0),
        "EUROPE/PARIS" | "EUROPE/BERLIN" | "EUROPE/AMSTERDAM" | "EUROPE/MADRID" | "EUROPE/ROME" | "EUROPE/ZURICH" => Some(60),
        "EUROPE/ATHENS" | "EUROPE/HELSINKI" | "AFRICA/CAIRO" => Some(120),
        "AMERICA/NEW_YORK" | "AMERICA/TORONTO" => Some(-300),
        "AMERICA/CHICAGO" | "AMERICA/MEXICO_CITY" => Some(-360),
        "AMERICA/DENVER" => Some(-420),
        "AMERICA/LOS_ANGELES" | "AMERICA/VANCOUVER" => Some(-480),
        "AMERICA/SAO_PAULO" => Some(-180),
        "AUSTRALIA/SYDNEY" | "AUSTRALIA/MELBOURNE" | "AUSTRALIA/BRISBANE" => Some(600),
        "PACIFIC/AUCKLAND" => Some(720),
        _ => None,
    }
}

fn split_ics_line_quote_aware(line: &str) -> Option<(&str, &str)> {
    let mut in_quotes = false;
    for (idx, b) in line.bytes().enumerate() {
        match b {
            b'"' => in_quotes = !in_quotes,
            b':' if !in_quotes => return Some((&line[..idx], &line[idx + 1..])),
            _ => {}
        }
    }
    None
}

fn parse_ics_datetime(params_upper: &str, val: &str, tz_offset_mins: i32) -> Option<ParsedIcsDt> {
    let s = val.trim();
    let force_date = params_upper.contains("VALUE=DATE") && !params_upper.contains("DATE-TIME");
    if s.len() < 8 {
        return None;
    }
    let y: i32 = s.get(0..4)?.parse().ok()?;
    let m: u32 = s.get(4..6)?.parse().ok()?;
    let d: u32 = s.get(6..8)?.parse().ok()?;
    if !(1..=12).contains(&m) || !(1..=31).contains(&d) {
        return None;
    }

    if force_date || s.len() == 8 {
        let ds = days_from_civil(y, m, d);
        return Some(ParsedIcsDt {
            day_serial: ds,
            ymd: (y, m, d),
            hhmm: None,
        });
    }

    if s.as_bytes().get(8) != Some(&b'T') || s.len() < 13 {
        let ds = days_from_civil(y, m, d);
        return Some(ParsedIcsDt {
            day_serial: ds,
            ymd: (y, m, d),
            hhmm: None,
        });
    }

    let hh: u32 = s.get(9..11)?.parse().ok()?;
    let mm: u32 = s.get(11..13)?.parse().ok()?;
    if hh >= 24 || mm >= 60 {
        return None;
    }

    let src_offset_mins = if s.ends_with('Z') || s.ends_with('z') {
        Some(0)
    } else {
        parse_tzid_utc_offset_mins(params_upper)
    };
    if let Some(src_off) = src_offset_mins {
        let src_days = days_from_civil(y, m, d);
        let delta_mins = (tz_offset_mins - src_off) as i64;
        let total_mins = src_days * 1440 + (hh as i64) * 60 + (mm as i64) + delta_mins;
        let local_days = total_mins.div_euclid(1440);
        let rem_mins = total_mins.rem_euclid(1440);
        let local_ymd = civil_from_days(local_days);
        return Some(ParsedIcsDt {
            day_serial: local_days,
            ymd: local_ymd,
            hhmm: Some(((rem_mins / 60) as u32, (rem_mins % 60) as u32)),
        });
    }

    let ds = days_from_civil(y, m, d);
    Some(ParsedIcsDt {
        day_serial: ds,
        ymd: (y, m, d),
        hhmm: Some((hh, mm)),
    })
}

fn parse_byday_token(code: &str) -> Option<(Option<i32>, u8)> {
    let trimmed = code.trim();
    if !trimmed.is_ascii() || trimmed.len() < 2 {
        return None;
    }
    let (prefix, suffix) = trimmed.split_at(trimmed.len() - 2);
    let wd = match suffix.to_ascii_uppercase().as_str() {
        "SU" => 0,
        "MO" => 1,
        "TU" => 2,
        "WE" => 3,
        "TH" => 4,
        "FR" => 5,
        "SA" => 6,
        _ => return None,
    };
    let ord = if prefix.is_empty() {
        None
    } else {
        prefix.parse::<i32>().ok().filter(|&n| n != 0 && (-5..=5).contains(&n))
    };
    Some((ord, wd))
}

fn parse_byday_code(code: &str) -> Option<u8> {
    parse_byday_token(code).map(|(_, wd)| wd)
}

#[derive(Default)]
struct RawVEvent {
    uid: String,
    summary: String,
    dtstart_params: String,
    dtstart_val: String,
    dtend_params: String,
    dtend_val: String,
    recurrence_id_params: String,
    recurrence_id_val: String,
    rrule: Option<String>,
    rdates: Vec<(String, String)>,
    exdates: Vec<(String, String)>,
    cancelled: bool,
}

fn expand_rrule_days(
    start: ParsedIcsDt,
    rrule: &str,
    tz_offset_mins: i32,
    win_start: i64,
    win_end: i64,
) -> Vec<i64> {
    let mut freq = "";
    let mut interval: i64 = 1;
    let mut count: Option<usize> = None;
    let mut until_day: Option<i64> = None;
    let mut byday_specs: Vec<(Option<i32>, u8)> = Vec::new();
    let mut bydays: Vec<u8> = Vec::new();
    let mut wkst: u8 = 1; // RFC 5545 default WKST=MO

    for part in rrule.split(';') {
        let Some((k, v)) = part.split_once('=') else {
            continue;
        };
        match k.trim().to_ascii_uppercase().as_str() {
            "FREQ" => freq = v.trim(),
            "INTERVAL" => {
                if let Ok(n) = v.trim().parse::<i64>() {
                    interval = n.clamp(1, 52);
                }
            }
            "COUNT" => {
                if let Ok(n) = v.trim().parse::<usize>() {
                    count = Some(n.clamp(1, 2000));
                }
            }
            "UNTIL" => {
                if let Some(u) = parse_ics_datetime("", v.trim(), tz_offset_mins) {
                    until_day = Some(u.day_serial);
                }
            }
            "WKST" => {
                if let Some(wd) = parse_byday_code(v) {
                    wkst = wd;
                }
            }
            "BYDAY" => {
                for tok in v.split(',') {
                    if let Some((ord, wd)) = parse_byday_token(tok) {
                        byday_specs.push((ord, wd));
                        bydays.push(wd);
                    }
                }
            }
            _ => {}
        }
    }

    let max_day = until_day.map(|u| u.min(win_end)).unwrap_or(win_end);
    if start.day_serial > max_day {
        return Vec::new();
    }

    let mut days = Vec::new();
    let max_occ = count.unwrap_or(usize::MAX);

    match freq.to_ascii_uppercase().as_str() {
        "DAILY" => {
            let mut d = start.day_serial;
            let mut seen = 0usize;
            while d <= max_day && seen < max_occ {
                if d >= win_start {
                    days.push(d);
                }
                d += interval;
                seen += 1;
            }
        }
        "WEEKLY" => {
            if bydays.is_empty() {
                bydays.push(weekday_from_days(start.day_serial));
            }
            let start_dow = weekday_from_days(start.day_serial) as i64;
            let days_since_wkst = (start_dow - wkst as i64).rem_euclid(7);
            let start_week_anchor = start.day_serial - days_since_wkst;
            let mut week_idx: i64 = 0;
            let mut seen = 0usize;
            loop {
                let week_start = start_week_anchor + week_idx * 7 * interval;
                if week_start > max_day || seen >= max_occ {
                    break;
                }
                for offset in 0..7i64 {
                    let candidate = week_start + offset;
                    if candidate < start.day_serial {
                        continue;
                    }
                    if candidate > max_day || seen >= max_occ {
                        break;
                    }
                    let cand_wd = weekday_from_days(candidate);
                    if bydays.contains(&cand_wd) {
                        if candidate >= win_start {
                            days.push(candidate);
                        }
                        seen += 1;
                    }
                }
                week_idx += 1;
            }
        }
        "MONTHLY" => {
            let (mut y, mut m, target_d) = start.ymd;
            let mut seen = 0usize;
            for _ in 0..600 {
                let dim = days_in_month_gregorian(y, m);
                let mut month_candidates: Vec<i64> = Vec::new();
                if byday_specs.is_empty() {
                    if target_d <= dim {
                        month_candidates.push(days_from_civil(y, m, target_d));
                    }
                } else {
                    for &(ord_opt, wd) in &byday_specs {
                        let matching: Vec<i64> = (1..=dim)
                            .map(|d| days_from_civil(y, m, d))
                            .filter(|&ds| weekday_from_days(ds) == wd)
                            .collect();
                        match ord_opt {
                            Some(n) if n > 0 => {
                                if let Some(&ds) = matching.get((n - 1) as usize) {
                                    month_candidates.push(ds);
                                }
                            }
                            Some(n) if n < 0 => {
                                let rev = (-n) as usize;
                                if matching.len() >= rev {
                                    month_candidates.push(matching[matching.len() - rev]);
                                }
                            }
                            _ => month_candidates.extend(matching),
                        }
                    }
                    month_candidates.sort_unstable();
                    month_candidates.dedup();
                }

                let mut hit_limit = false;
                for cand in month_candidates {
                    if cand > max_day || seen >= max_occ {
                        hit_limit = true;
                        break;
                    }
                    if cand >= start.day_serial {
                        if cand >= win_start {
                            days.push(cand);
                        }
                        seen += 1;
                    }
                }
                if hit_limit {
                    break;
                }
                let total_m = (y * 12 + (m as i32 - 1)) + interval as i32;
                y = total_m.div_euclid(12);
                m = total_m.rem_euclid(12) as u32 + 1;
            }
        }
        "YEARLY" => {
            let (mut y, target_m, target_d) = start.ymd;
            let mut seen = 0usize;
            for _ in 0..120 {
                if target_d <= days_in_month_gregorian(y, target_m) {
                    let cand = days_from_civil(y, target_m, target_d);
                    if cand > max_day || seen >= max_occ {
                        break;
                    }
                    if cand >= start.day_serial {
                        if cand >= win_start {
                            days.push(cand);
                        }
                        seen += 1;
                    }
                }
                y += interval as i32;
            }
        }
        _ => {
            if start.day_serial >= win_start && start.day_serial <= max_day {
                days.push(start.day_serial);
            }
        }
    }

    days
}

/// Parses an RFC 5545 `.ics` calendar string into sorted `AgendaItem`s around `today_ymd`
/// (from 7 days prior through 120 days ahead so both current and upcoming months are covered).
pub fn parse_ics_events(
    ics_text: &str,
    today_ymd: (i32, u32, u32),
    tz_offset_mins: i32,
) -> Vec<AgendaItem> {
    let today_serial = days_from_civil(today_ymd.0, today_ymd.1, today_ymd.2);
    parse_ics_events_in_window(
        ics_text,
        today_serial - 3,
        today_serial + 120,
        tz_offset_mins,
        MAX_EVENTS_OUT,
    )
}

/// Parses an RFC 5545 `.ics` calendar string into sorted `AgendaItem`s strictly within
/// `[win_start, win_end]` (inclusive civil day serials), expanding RRULE, RDATE, multi-day
/// DTEND spans, and RECURRENCE-ID overrides.
pub fn parse_ics_events_in_window(
    ics_text: &str,
    win_start: i64,
    win_end: i64,
    tz_offset_mins: i32,
    max_events: usize,
) -> Vec<AgendaItem> {
    let mut raw_events: Vec<RawVEvent> = Vec::new();
    let mut current: Option<RawVEvent> = None;
    let mut in_valarm = false;

    for line in unfold_ics_lines(ics_text) {
        if line.eq_ignore_ascii_case("BEGIN:VEVENT") {
            current = Some(RawVEvent::default());
            in_valarm = false;
            continue;
        }
        if line.eq_ignore_ascii_case("END:VEVENT") {
            in_valarm = false;
            if let Some(ev) = current.take() {
                if !ev.dtstart_val.is_empty() && (!ev.summary.is_empty() || !ev.recurrence_id_val.is_empty()) {
                    raw_events.push(ev);
                }
            }
            continue;
        }
        if line.eq_ignore_ascii_case("BEGIN:VALARM") {
            in_valarm = true;
            continue;
        }
        if line.eq_ignore_ascii_case("END:VALARM") {
            in_valarm = false;
            continue;
        }
        if in_valarm {
            continue;
        }
        let Some(ref mut ev) = current else {
            continue;
        };
        let Some((head, val)) = split_ics_line_quote_aware(&line) else {
            continue;
        };
        let (name_raw, params_raw) = head.split_once(';').unwrap_or((head, ""));
        let name = name_raw.trim().to_ascii_uppercase();
        let params_upper = params_raw.to_ascii_uppercase();

        match name.as_str() {
            "UID" => ev.uid = val.trim().to_string(),
            "SUMMARY" => ev.summary = unescape_ics_text(val),
            "DTSTART" => {
                ev.dtstart_params = params_upper;
                ev.dtstart_val = val.trim().to_string();
            }
            "DTEND" => {
                ev.dtend_params = params_upper;
                ev.dtend_val = val.trim().to_string();
            }
            "RECURRENCE-ID" => {
                ev.recurrence_id_params = params_upper;
                ev.recurrence_id_val = val.trim().to_string();
            }
            "RRULE" => ev.rrule = Some(val.trim().to_string()),
            "RDATE" => ev.rdates.push((params_upper, val.trim().to_string())),
            "EXDATE" => ev.exdates.push((params_upper, val.trim().to_string())),
            "STATUS" => {
                if val.trim().eq_ignore_ascii_case("CANCELLED") {
                    ev.cancelled = true;
                }
            }
            _ => {}
        }
    }

    // Track (UID, original_day_serial) overridden or cancelled by a RECURRENCE-ID VEVENT
    let mut overridden_instances: HashSet<(String, i64)> = HashSet::new();
    for ev in &raw_events {
        if !ev.uid.is_empty() && !ev.recurrence_id_val.is_empty() {
            if let Some(rec_dt) =
                parse_ics_datetime(&ev.recurrence_id_params, &ev.recurrence_id_val, tz_offset_mins)
            {
                overridden_instances.insert((ev.uid.clone(), rec_dt.day_serial));
            }
        }
    }

    // Tuple: (date_key, sort_time, display_time, title)
    let mut collected: BTreeSet<(String, String, String, String)> = BTreeSet::new();

    for ev in raw_events {
        if ev.cancelled || ev.summary.is_empty() {
            continue;
        }
        let Some(dtstart) = parse_ics_datetime(&ev.dtstart_params, &ev.dtstart_val, tz_offset_mins)
        else {
            continue;
        };

        // Compute multi-day span in days (RFC 5545 DTEND is exclusive for VALUE=DATE and midnight endings)
        let span_days: i64 = if !ev.dtend_val.is_empty() {
            if let Some(dtend) = parse_ics_datetime(&ev.dtend_params, &ev.dtend_val, tz_offset_mins)
            {
                let raw_diff = dtend.day_serial - dtstart.day_serial;
                if raw_diff <= 0 {
                    1
                } else {
                    let exclusive_end = dtend.hhmm.is_none() || dtend.hhmm == Some((0, 0));
                    let inclusive_days = if exclusive_end { raw_diff } else { raw_diff + 1 };
                    inclusive_days.clamp(1, MAX_MULTIDAY_SPAN)
                }
            } else {
                1
            }
        } else {
            1
        };

        let mut excluded_days: HashSet<i64> = HashSet::new();
        for (ex_params, ex_vals) in &ev.exdates {
            for item in ex_vals.split(',') {
                if let Some(ex_dt) = parse_ics_datetime(ex_params, item, tz_offset_mins) {
                    excluded_days.insert(ex_dt.day_serial);
                }
            }
        }

        // Expand search window backwards by (span_days - 1) so multi-day events starting just before win_start still appear
        let eff_win_start = win_start - (span_days - 1);
        let mut occ_days: Vec<i64> = if let Some(ref rrule) = ev.rrule {
            let src_offset_mins = if ev.dtstart_val.ends_with('Z') || ev.dtstart_val.ends_with('z')
            {
                Some(0)
            } else {
                parse_tzid_utc_offset_mins(&ev.dtstart_params)
            };
            let (day_delta, rrule_tz_offset) = if let Some(src_off) = src_offset_mins {
                let raw_src_day = parse_ics_datetime(&ev.dtstart_params, &ev.dtstart_val, src_off)
                    .map(|d| d.day_serial);
                let delta = raw_src_day
                    .map(|raw_d| dtstart.day_serial - raw_d)
                    .unwrap_or(0);
                (delta, src_off)
            } else {
                (0, tz_offset_mins)
            };
            if day_delta != 0 {
                let src_start = ParsedIcsDt {
                    day_serial: dtstart.day_serial - day_delta,
                    ymd: civil_from_days(dtstart.day_serial - day_delta),
                    hhmm: dtstart.hhmm,
                };
                expand_rrule_days(
                    src_start,
                    rrule,
                    rrule_tz_offset,
                    eff_win_start - day_delta,
                    win_end - day_delta,
                )
                .into_iter()
                .map(|d| d + day_delta)
                .collect()
            } else {
                expand_rrule_days(dtstart, rrule, rrule_tz_offset, eff_win_start, win_end)
            }
        } else if dtstart.day_serial >= eff_win_start && dtstart.day_serial <= win_end {
            vec![dtstart.day_serial]
        } else {
            Vec::new()
        };

        for (r_params, r_vals) in &ev.rdates {
            for item in r_vals.split(',') {
                if let Some(rd) = parse_ics_datetime(r_params, item, tz_offset_mins) {
                    if rd.day_serial >= eff_win_start && rd.day_serial <= win_end {
                        occ_days.push(rd.day_serial);
                    }
                }
            }
        }

        let is_master_series = ev.recurrence_id_val.is_empty() && !ev.uid.is_empty();
        let (sort_time, display_time) = match dtstart.hhmm {
            Some((hh, mm)) => {
                let t = format!("{hh:02}:{mm:02}");
                (t.clone(), t)
            }
            None => ("00:00_ALLDAY".to_string(), "all_day".to_string()),
        };

        for start_day in occ_days {
            if excluded_days.contains(&start_day) {
                continue;
            }
            if is_master_series && overridden_instances.contains(&(ev.uid.clone(), start_day)) {
                continue;
            }
            for offset in 0..span_days {
                let day_serial = start_day + offset;
                if day_serial < win_start || day_serial > win_end {
                    continue;
                }
                let (y, m, d) = civil_from_days(day_serial);
                let date_key = format!("{y:04}-{m:02}-{d:02}");
                let (s_time, d_time) = if offset == 0 {
                    (sort_time.clone(), display_time.clone())
                } else {
                    ("00:00_ALLDAY".to_string(), "all_day".to_string())
                };
                collected.insert((date_key, s_time, d_time, ev.summary.clone()));
            }
        }
    }

    collected
        .into_iter()
        .take(max_events.max(1))
        .enumerate()
        .map(|(i, (date_key, _, time, title))| AgendaItem {
            id: format!("ical_{i}"),
            title,
            time,
            date_key: Some(date_key),
        })
        .collect()
}

/// Fetches and parses a remote iCal (`.ics`) feed without ever leaking the secret URL in errors.
pub fn fetch_ical_feed(
    raw_url: &str,
    today_ymd: (i32, u32, u32),
    tz_offset_mins: i32,
) -> Result<IcalFeedSnapshot, String> {
    let mut current_url = validate_ical_url(raw_url)?;
    let agent = ureq::AgentBuilder::new()
        .redirects(0)
        .timeout(Duration::from_secs(10))
        .build();

    let mut final_resp = None;
    for _ in 0..=5 {
        verify_resolved_host_public(&current_url)?;
        let resp = agent
            .get(&current_url)
            .set("User-Agent", "Gili-Desktop-Widgets/1.0")
            .set("Accept", "text/calendar, text/plain, */*")
            .call()
            .map_err(|err| match err {
                ureq::Error::Status(code, _) => {
                    format!("Server kalender mengembalikan status HTTP {code}.")
                }
                ureq::Error::Transport(_) => {
                    "Gagal terhubung ke server kalender (periksa koneksi atau URL).".to_string()
                }
            })?;
        let status = resp.status();
        if matches!(status, 301 | 302 | 303 | 307 | 308) {
            let loc = resp
                .header("Location")
                .ok_or_else(|| "Redirect kalender tidak memiliki header Location.".to_string())?;
            let resolved = resolve_redirect_url(&current_url, loc)?;
            current_url = validate_ical_url(&resolved)?;
            continue;
        }
        final_resp = Some(resp);
        break;
    }
    let resp = final_resp
        .ok_or_else(|| "Terlalu banyak redirect pada tautan kalender.".to_string())?;

    let mut buf = Vec::with_capacity(16 * 1024);
    resp.into_reader()
        .take(MAX_ICS_BYTES)
        .read_to_end(&mut buf)
        .map_err(|_| "Gagal membaca data kalender iCal.".to_string())?;
    let body = String::from_utf8_lossy(&buf);

    if !body.contains("BEGIN:VCALENDAR") {
        return Err("URL tidak mengembalikan berkas iCal (.ics) yang valid.".to_string());
    }

    let events = parse_ics_events(&body, today_ymd, tz_offset_mins);
    Ok(IcalFeedSnapshot {
        configured: true,
        synced_count: events.len(),
        events,
        updated_label: "iCal".to_string(),
        error: None,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn url_validation_normalizes_webcal_and_blocks_private_hosts() {
        assert_eq!(
            validate_ical_url("webcal://calendar.google.com/calendar/ical/test/basic.ics")
                .expect("webcal upgrades to https"),
            "https://calendar.google.com/calendar/ical/test/basic.ics"
        );
        assert!(validate_ical_url("http://calendar.google.com/a.ics").is_err());
        assert!(validate_ical_url("https://localhost/cal.ics").is_err());
        assert!(validate_ical_url("https://127.0.0.1:8080/cal.ics").is_err());
        assert!(validate_ical_url("https://192.168.1.5/cal.ics").is_err());
        assert!(validate_ical_url("https://172.20.0.1/cal.ics").is_err());
        assert!(validate_ical_url("https://127.1/cal.ics").is_err());
        assert!(validate_ical_url("https://2130706433/cal.ics").is_err());
        assert!(validate_ical_url("https://0x7f000001/cal.ics").is_err());
        assert!(validate_ical_url("https://[fc00::1]/cal.ics").is_err());
        assert!(validate_ical_url("https://fdroid.org/cal.ics").is_ok());
        assert!(validate_ical_url("https://fcm.googleapis.com/cal.ics").is_ok());
    }

    #[test]
    fn ics_rrule_with_tzid_crossing_utc_midnight_preserves_weekday() {
        let wib_sample = concat!(
            "BEGIN:VCALENDAR\r\n",
            "BEGIN:VEVENT\r\n",
            "SUMMARY:Morning Run WIB\r\n",
            "DTSTART;TZID=Asia/Jakarta:20260402T050000\r\n",
            "RRULE:FREQ=WEEKLY;BYDAY=TH;COUNT=3\r\n",
            "END:VEVENT\r\n",
            "END:VCALENDAR\r\n",
        );
        let wib_events = parse_ics_events(wib_sample, (2026, 4, 1), 420);
        let wib_dates: Vec<_> = wib_events
            .iter()
            .filter_map(|e| e.date_key.as_deref())
            .collect();
        assert_eq!(wib_dates, vec!["2026-04-02", "2026-04-09", "2026-04-16"]);

        let ny_sample = concat!(
            "BEGIN:VCALENDAR\r\n",
            "BEGIN:VEVENT\r\n",
            "SUMMARY:Late Study NY\r\n",
            "DTSTART;TZID=America/New_York:20260401T210000\r\n",
            "RRULE:FREQ=WEEKLY;BYDAY=WE;COUNT=2\r\n",
            "END:VEVENT\r\n",
            "END:VCALENDAR\r\n",
        );
        let ny_events = parse_ics_events(ny_sample, (2026, 4, 1), -300);
        let ny_dates: Vec<_> = ny_events
            .iter()
            .filter_map(|e| e.date_key.as_deref())
            .collect();
        assert_eq!(ny_dates, vec!["2026-04-01", "2026-04-08"]);
    }

    #[test]
    fn ics_parser_handles_folding_utc_rollover_rrule_exdate_and_allday() {
        let sample = concat!(
            "BEGIN:VCALENDAR\r\n",
            "VERSION:2.0\r\n",
            "BEGIN:VEVENT\r\n",
            "SUMMARY:Late UTC Sync\\, Team\r\n",
            " Wrap\r\n",
            "DTSTART:20261121T183000Z\r\n",
            "END:VEVENT\r\n",
            "BEGIN:VEVENT\r\n",
            "SUMMARY:All Day Holiday\r\n",
            "DTSTART;VALUE=DATE:20261122\r\n",
            "END:VEVENT\r\n",
            "BEGIN:VEVENT\r\n",
            "SUMMARY:Cancelled Meeting\r\n",
            "DTSTART:20261121T100000\r\n",
            "STATUS:CANCELLED\r\n",
            "END:VEVENT\r\n",
            "BEGIN:VEVENT\r\n",
            "SUMMARY:Weekly Standup\r\n",
            "DTSTART;TZID=Asia/Jakarta:20261114T093000\r\n",
            "RRULE:FREQ=WEEKLY;BYDAY=SA;COUNT=3\r\n",
            "EXDATE;TZID=Asia/Jakarta:20261128T093000\r\n",
            "END:VEVENT\r\n",
            "END:VCALENDAR\r\n",
        );

        // UTC+7 (420 mins): 2026-11-21T18:30Z becomes 2026-11-22 01:30 local
        let events = parse_ics_events(sample, (2026, 11, 21), 420);
        assert!(
            !events.iter().any(|e| e.title == "Cancelled Meeting"),
            "CANCELLED events must be omitted"
        );
        assert!(
            events.iter().any(|e| {
                e.title == "Late UTC Sync, TeamWrap"
                    && e.date_key.as_deref() == Some("2026-11-22")
                    && e.time == "01:30"
            }),
            "UTC event must fold cleanly and roll over to local date: {events:?}"
        );
        assert!(
            events.iter().any(|e| {
                e.title == "All Day Holiday"
                    && e.date_key.as_deref() == Some("2026-11-22")
                    && e.time == "all_day"
            }),
            "All-day event must parse with all_day marker"
        );
        let standups: Vec<_> = events
            .iter()
            .filter(|e| e.title == "Weekly Standup")
            .collect();
        assert_eq!(standups.len(), 1);
        assert_eq!(standups[0].date_key.as_deref(), Some("2026-11-21"));
        assert_eq!(standups[0].time, "09:30");
    }

    #[test]
    fn ics_parser_handles_multiday_recurrence_override_and_next_month_horizon() {
        let sample = concat!(
            "BEGIN:VCALENDAR\r\n",
            "VERSION:2.0\r\n",
            "BEGIN:VEVENT\r\n",
            "UID:trip-1\r\n",
            "SUMMARY:Company Retreat\r\n",
            "DTSTART;VALUE=DATE:20270110\r\n",
            "DTEND;VALUE=DATE:20270113\r\n",
            "END:VEVENT\r\n",
            "BEGIN:VEVENT\r\n",
            "UID:sync-1\r\n",
            "SUMMARY:Design Review\r\n",
            "DTSTART;TZID=Asia/Tokyo:20270105T100000\r\n",
            "RRULE:FREQ=WEEKLY;COUNT=2\r\n",
            "END:VEVENT\r\n",
            "BEGIN:VEVENT\r\n",
            "UID:sync-1\r\n",
            "RECURRENCE-ID;TZID=Asia/Tokyo:20270112T100000\r\n",
            "SUMMARY:Design Review Moved\r\n",
            "DTSTART;TZID=Asia/Tokyo:20270113T110000\r\n",
            "END:VEVENT\r\n",
            "END:VCALENDAR\r\n",
        );

        // Today is Dec 13, 2026 (UTC+7); events are in Jan 2027 (+30..+45+ days)
        let events = parse_ics_events(sample, (2026, 12, 13), 420);
        let retreat_days: Vec<_> = events
            .iter()
            .filter(|e| e.title == "Company Retreat")
            .filter_map(|e| e.date_key.as_deref())
            .collect();
        assert_eq!(retreat_days, vec!["2027-01-10", "2027-01-11", "2027-01-12"]);

        // Tokyo (UTC+9) 10:00 -> Jakarta (UTC+7) 08:00; Jan 12 overridden to Jan 13 09:00
        assert!(events.iter().any(|e| {
            e.title == "Design Review"
                && e.date_key.as_deref() == Some("2027-01-05")
                && e.time == "08:00"
        }));
        assert!(!events.iter().any(|e| {
            e.title == "Design Review" && e.date_key.as_deref() == Some("2027-01-12")
        }));
        assert!(events.iter().any(|e| {
            e.title == "Design Review Moved"
                && e.date_key.as_deref() == Some("2027-01-13")
                && e.time == "09:00"
        }));
    }
}
