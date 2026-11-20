use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Mutex, OnceLock};
use std::time::Duration;

use serde_json::Value;

use crate::media_lyrics_store::{normalize_track_key, set_current_lyrics, LyricLinePayload, LyricsPayload};

static TRACK_GEN: AtomicU64 = AtomicU64::new(0);
static LAST_TRACK_KEY: OnceLock<Mutex<String>> = OnceLock::new();
static REPAINT_HOOK: OnceLock<fn()> = OnceLock::new();

pub fn register_repaint_hook(on_repaint: fn()) {
    let _ = REPAINT_HOOK.set(on_repaint);
}

pub fn clean_title(title: &str) -> String {
    let mut s = title.split('|').next().unwrap_or("").trim().to_string();
    for (open, close) in [('(', ')'), ('[', ']')] {
        while let Some(start) = s.find(open) {
            let Some(rel_end) = s[start..].find(close) else { break };
            let inner = s[start + 1..start + rel_end].to_ascii_lowercase();
            let strip = ["official", "audio", "video", "lyric", "visualizer", "feat", "ft.", "remaster", "live", "4k", "hd"]
                .iter().any(|kw| inner.contains(kw));
            if strip {
                s = format!("{}{}", s[..start].trim_end(), &s[start + rel_end + 1..]).trim().to_string();
            } else { break; }
        }
    }
    s
}

pub fn clean_artist(artist: &str) -> String {
    let (t, l) = (artist.trim(), artist.trim().to_ascii_lowercase());
    const BROWSERS: &[&str] = &["brave", "brave browser", "google chrome", "chrome", "microsoft edge", "edge", "firefox", "mozilla firefox", "opera", "vivaldi", "zen browser", "youtube"];
    if BROWSERS.contains(&l.as_str()) { return String::new(); }
    if l.ends_with("- topic") { t[..t.len() - 7].trim().into() } else if l.ends_with("vevo") && t.len() > 4 { t[..t.len() - 4].trim().into() } else { t.into() }
}

pub fn parse_lrc(lrc: &str) -> Vec<LyricLinePayload> {
    let mut out = Vec::new();
    for raw in lrc.lines() {
        let mut rest = raw.trim();
        let mut times = Vec::new();
        while rest.starts_with('[') {
            let Some(close) = rest.find(']') else { break };
            if let Some(secs) = parse_lrc_tag(&rest[1..close]) {
                times.push(secs);
                rest = rest[close + 1..].trim_start();
            } else { break; }
        }
        let text = rest.trim().to_string();
        for time in times { out.push(LyricLinePayload { time, text: text.clone(), words: None }); }
    }
    out.sort_by(|a, b| a.time.partial_cmp(&b.time).unwrap_or(std::cmp::Ordering::Equal));
    out
}

fn parse_lrc_tag(tag: &str) -> Option<f64> {
    let (mm, sec_part) = tag.split_once(':')?;
    let mins: f64 = mm.trim().parse().ok()?;
    let (ss, frac_str) = sec_part.split_once('.').or_else(|| sec_part.split_once(':')).unwrap_or((sec_part, "0"));
    let secs: f64 = ss.trim().parse().ok()?;
    let frac: f64 = match frac_str.len() {
        0 => 0.0,
        1 => frac_str.parse::<f64>().ok()? / 10.0,
        2 => frac_str.parse::<f64>().ok()? / 100.0,
        _ => frac_str[..3].parse::<f64>().ok()? / 1000.0,
    };
    Some(mins * 60.0 + secs + frac)
}

fn url_encode(input: &str) -> String {
    let mut out = String::with_capacity(input.len());
    for b in input.bytes() {
        if b.is_ascii_alphanumeric() || matches!(b, b'-' | b'_' | b'.' | b'~') { out.push(b as char); }
        else if b == b' ' { out.push_str("%20"); }
        else { out.push_str(&format!("%{:02X}", b)); }
    }
    out
}

pub(crate) fn parse_lrclib_entry(item: &Value, artist: &str, title: &str) -> Option<LyricsPayload> {
    if let Some(synced) = item.get("syncedLyrics").and_then(|v| v.as_str()).filter(|s| !s.trim().is_empty()) {
        let lines = parse_lrc(synced);
        if lines.len() >= 2 {
            return Some(LyricsPayload {
                artist: artist.into(), title: title.into(), state: "synced".into(), synced: true, lines,
                plain_lyrics: item.get("plainLyrics").and_then(|v| v.as_str()).map(str::to_string),
                provider: "lrclib".into(), provider_name: "LRCLIB".into(), offset: 0.0,
            });
        }
    }
    if let Some(plain) = item.get("plainLyrics").and_then(|v| v.as_str()).filter(|s| !s.trim().is_empty()) {
        let lines: Vec<LyricLinePayload> = plain.lines().enumerate().map(|(i, l)| LyricLinePayload { time: i as f64, text: l.trim().into(), words: None }).collect();
        if lines.len() >= 2 {
            return Some(LyricsPayload {
                artist: artist.into(), title: title.into(), state: "plain".into(), synced: false, lines,
                plain_lyrics: Some(plain.into()), provider: "lrclib".into(), provider_name: "LRCLIB".into(), offset: 0.0,
            });
        }
    }
    None
}

fn fetch_json(agent: &ureq::Agent, url: &str) -> Option<Value> {
    crate::http_guard::validate_ai_url(url).ok()?;
    let body = agent.get(url).set("User-Agent", "Gili/5.1.2 (https://github.com/faiz)").call().ok()?.into_string().ok()?;
    serde_json::from_str(&body).ok()
}

pub fn fetch_lrclib_lyrics(artist: &str, title: &str, duration_sec: f64) -> Option<LyricsPayload> {
    let (ca, ct) = (clean_artist(artist), clean_title(title));
    let q_title = if ct.is_empty() { title.trim() } else { ct.as_str() };
    if q_title.is_empty() { return None; }
    let agent = ureq::AgentBuilder::new().timeout_connect(Duration::from_secs(4)).timeout_read(Duration::from_secs(6)).build();
    let get_url = format!("https://lrclib.net/api/get?track_name={}&artist_name={}", url_encode(q_title), url_encode(&ca));
    if let Some(val) = fetch_json(&agent, &get_url) {
        if let Some(res) = parse_lrclib_entry(&val, artist, title).filter(|r| r.synced) { return Some(res); }
    }
    let search_url = if ca.is_empty() {
        format!("https://lrclib.net/api/search?track_name={}", url_encode(q_title))
    } else {
        format!("https://lrclib.net/api/search?track_name={}&artist_name={}", url_encode(q_title), url_encode(&ca))
    };
    if let Some(Value::Array(items)) = fetch_json(&agent, &search_url) {
        let best = items.iter().min_by(|a, b| {
            let score = |v: &Value| {
                let d = v.get("duration").and_then(|x| x.as_f64()).unwrap_or(0.0);
                let diff = if duration_sec > 0.0 && d > 0.0 { (d - duration_sec).abs() } else { 0.0 };
                diff + if v.get("syncedLyrics").and_then(|x| x.as_str()).is_some() { 0.0 } else { 1000.0 }
            };
            score(a).partial_cmp(&score(b)).unwrap_or(std::cmp::Ordering::Equal)
        });
        if let Some(item) = best { return parse_lrclib_entry(item, artist, title); }
    }
    None
}

pub fn on_media_track_changed(artist: &str, title: &str, duration_sec: f64) {
    let key = normalize_track_key(artist, title);
    {
        let mut g = LAST_TRACK_KEY.get_or_init(|| Mutex::new(String::new())).lock().unwrap_or_else(|e| e.into_inner());
        if *g == key { return; }
        *g = key;
    }
    let gen = TRACK_GEN.fetch_add(1, Ordering::SeqCst) + 1;
    let (a, t) = (artist.to_string(), title.to_string());
    if t.trim().is_empty() {
        set_current_lyrics(LyricsPayload { state: "empty".into(), ..Default::default() });
        return;
    }
    set_current_lyrics(LyricsPayload { artist: a.clone(), title: t.clone(), state: "loading".into(), ..Default::default() });
    std::thread::spawn(move || {
        let payload = fetch_lrclib_lyrics(&a, &t, duration_sec).unwrap_or_else(|| LyricsPayload {
            artist: a, title: t, state: "not_found".into(), provider: "lrclib".into(), provider_name: "LRCLIB".into(), ..Default::default()
        });
        if TRACK_GEN.load(Ordering::SeqCst) == gen {
            set_current_lyrics(payload);
            if let Some(repaint) = REPAINT_HOOK.get() { repaint(); }
        }
    });
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cleans_metadata_and_parses_lrc() {
        assert_eq!(clean_title("Blinding Lights (Official Video)"), "Blinding Lights");
        assert_eq!(clean_artist("The Weeknd - Topic"), "The Weeknd");
        assert_eq!(clean_artist("Google Chrome"), "");
        let lines = parse_lrc("[00:12.50]First\n[01:02.300]Second");
        assert_eq!(lines.len(), 2);
        assert!((lines[0].time - 12.5).abs() < 0.01 && (lines[1].time - 62.3).abs() < 0.01);
    }
}
