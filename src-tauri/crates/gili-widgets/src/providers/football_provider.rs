use crate::providers::network_providers::{FootballMatchItem, FootballScoreSnapshot};
use serde::{Deserialize, Serialize};
use std::time::Duration;

pub const FOOTBALL_CRED_TARGET: &str = "GiliNotch/DesktopWidget/football_api_key";

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct FootballConfig {
    /// "espn" (instant, no API key), "football_data" (football-data.org v4 BYOK), "api_football" (api-sports.io v3 BYOK)
    #[serde(default = "default_provider")]
    pub provider: String,
    /// League code: "eng.1", "esp.1", "ita.1", "ger.1", "fra.1", "uefa.champions", "idn.1", "all"
    #[serde(default = "default_league")]
    pub league: String,
    /// Optional team name substring to pin matching fixtures to the top
    #[serde(default)]
    pub favorite_team: String,
}

fn default_provider() -> String {
    "espn".to_string()
}

fn default_league() -> String {
    "eng.1".to_string()
}

impl Default for FootballConfig {
    fn default() -> Self {
        Self {
            provider: default_provider(),
            league: default_league(),
            favorite_team: String::new(),
        }
    }
}

pub fn normalize_football_provider(raw: &str) -> String {
    match raw.trim().to_ascii_lowercase().as_str() {
        "football_data" | "football-data" => "football_data".to_string(),
        "api_football" | "api-football" => "api_football".to_string(),
        _ => "espn".to_string(),
    }
}

pub fn normalize_football_league(raw: &str) -> String {
    match raw.trim().to_ascii_lowercase().as_str() {
        "eng.1" | "pl" | "epl" => "eng.1".to_string(),
        "esp.1" | "pd" | "laliga" => "esp.1".to_string(),
        "ita.1" | "sa" | "seriea" => "ita.1".to_string(),
        "ger.1" | "bl1" | "bundesliga" => "ger.1".to_string(),
        "fra.1" | "fl1" | "ligue1" => "fra.1".to_string(),
        "uefa.champions" | "cl" | "ucl" => "uefa.champions".to_string(),
        "idn.1" | "liga1" => "idn.1".to_string(),
        "all" => "all".to_string(),
        _ => "eng.1".to_string(),
    }
}

pub fn league_display_name(league: &str) -> &'static str {
    match league {
        "eng.1" => "Premier League",
        "esp.1" => "La Liga",
        "ita.1" => "Serie A",
        "ger.1" => "Bundesliga",
        "fra.1" => "Ligue 1",
        "uefa.champions" => "Champions League",
        "idn.1" => "Liga 1 Indonesia",
        "all" => "Top Leagues",
        _ => "Premier League",
    }
}

fn football_data_competition_code(league: &str) -> &'static str {
    match league {
        "eng.1" => "PL",
        "esp.1" => "PD",
        "ita.1" => "SA",
        "ger.1" => "BL1",
        "fra.1" => "FL1",
        "uefa.champions" => "CL",
        _ => "PL",
    }
}

fn api_football_league_id(league: &str) -> u32 {
    match league {
        "eng.1" => 39,
        "esp.1" => 140,
        "ita.1" => 135,
        "ger.1" => 78,
        "fra.1" => 61,
        "uefa.champions" => 2,
        "idn.1" => 274,
        _ => 39,
    }
}

fn short_team_name(name: &str) -> String {
    let trimmed = name.trim();
    if trimmed.chars().count() <= 14 {
        return trimmed.to_string();
    }
    trimmed.chars().take(13).collect::<String>() + "."
}

fn parse_espn_scoreboard_json(
    v: &serde_json::Value,
    fallback_league: &str,
) -> Vec<FootballMatchItem> {
    let league_name = v
        .get("leagues")
        .and_then(|l| l.as_array())
        .and_then(|arr| arr.first())
        .and_then(|l| l.get("abbreviation").or_else(|| l.get("name")))
        .and_then(|s| s.as_str())
        .unwrap_or(fallback_league)
        .to_string();

    let Some(events) = v.get("events").and_then(|e| e.as_array()) else {
        return Vec::new();
    };

    let mut out = Vec::new();
    for ev in events {
        let Some(comp) = ev
            .get("competitions")
            .and_then(|c| c.as_array())
            .and_then(|a| a.first())
        else {
            continue;
        };
        let Some(competitors) = comp.get("competitors").and_then(|c| c.as_array()) else {
            continue;
        };
        let mut home_name = String::new();
        let mut away_name = String::new();
        let mut home_score = String::new();
        let mut away_score = String::new();

        for c in competitors {
            let side = c.get("homeAway").and_then(|s| s.as_str()).unwrap_or("");
            let team = c.get("team");
            let name = team
                .and_then(|t| {
                    t.get("shortDisplayName")
                        .or_else(|| t.get("abbreviation"))
                        .or_else(|| t.get("displayName"))
                })
                .and_then(|s| s.as_str())
                .unwrap_or("");
            let score = c.get("score").and_then(|s| s.as_str()).unwrap_or("");
            if side.eq_ignore_ascii_case("home") {
                home_name = short_team_name(name);
                home_score = score.to_string();
            } else if side.eq_ignore_ascii_case("away") {
                away_name = short_team_name(name);
                away_score = score.to_string();
            }
        }
        if home_name.is_empty() || away_name.is_empty() {
            continue;
        }

        let status_obj = comp.get("status").or_else(|| ev.get("status"));
        let st_type = status_obj.and_then(|s| s.get("type"));
        let state = st_type
            .and_then(|t| t.get("state"))
            .and_then(|s| s.as_str())
            .unwrap_or("pre");
        let short_detail = st_type
            .and_then(|t| t.get("shortDetail").or_else(|| t.get("description")))
            .and_then(|s| s.as_str())
            .unwrap_or("")
            .trim();

        let (score_str, status_str) = match state {
            "in" => {
                let sc = format!(
                    "{} - {}",
                    if home_score.is_empty() { "0" } else { &home_score },
                    if away_score.is_empty() { "0" } else { &away_score }
                );
                let st = if short_detail.is_empty() {
                    "LIVE".to_string()
                } else {
                    format!("LIVE {short_detail}")
                };
                (sc, st)
            }
            "post" => {
                let sc = format!(
                    "{} - {}",
                    if home_score.is_empty() { "0" } else { &home_score },
                    if away_score.is_empty() { "0" } else { &away_score }
                );
                let st = if short_detail.is_empty() {
                    "FT".to_string()
                } else {
                    short_detail.to_string()
                };
                (sc, st)
            }
            _ => {
                let st = if short_detail.is_empty() {
                    "UPCOMING".to_string()
                } else {
                    short_detail.to_string()
                };
                ("vs".to_string(), st)
            }
        };

        out.push(FootballMatchItem {
            league: league_name.clone(),
            home: home_name,
            away: away_name,
            score: score_str,
            status: status_str,
        });
    }
    out
}

fn parse_football_data_json(v: &serde_json::Value, fallback_league: &str) -> Vec<FootballMatchItem> {
    let comp_name = v
        .get("competition")
        .and_then(|c| c.get("name"))
        .and_then(|s| s.as_str())
        .unwrap_or(fallback_league)
        .to_string();
    let Some(matches) = v.get("matches").and_then(|m| m.as_array()) else {
        return Vec::new();
    };
    let mut out = Vec::new();
    for m in matches {
        let home = m
            .get("homeTeam")
            .and_then(|t| t.get("shortName").or_else(|| t.get("tla")).or_else(|| t.get("name")))
            .and_then(|s| s.as_str())
            .unwrap_or("");
        let away = m
            .get("awayTeam")
            .and_then(|t| t.get("shortName").or_else(|| t.get("tla")).or_else(|| t.get("name")))
            .and_then(|s| s.as_str())
            .unwrap_or("");
        if home.is_empty() || away.is_empty() {
            continue;
        }
        let status_raw = m.get("status").and_then(|s| s.as_str()).unwrap_or("SCHEDULED");
        let ft = m.get("score").and_then(|s| s.get("fullTime"));
        let hs = ft.and_then(|f| f.get("home")).and_then(|n| n.as_i64());
        let as_ = ft.and_then(|f| f.get("away")).and_then(|n| n.as_i64());

        let (score_str, status_str) = match (status_raw, hs, as_) {
            ("IN_PLAY" | "PAUSED", Some(h), Some(a)) => (
                format!("{h} - {a}"),
                if status_raw == "PAUSED" { "LIVE HT" } else { "LIVE" }.to_string(),
            ),
            ("FINISHED", Some(h), Some(a)) => (format!("{h} - {a}"), "FT".to_string()),
            _ => {
                let utc = m.get("utcDate").and_then(|s| s.as_str()).unwrap_or("");
                let hhmm = utc.get(11..16).unwrap_or("TBD");
                ("vs".to_string(), format!("{hhmm} UTC"))
            }
        };

        out.push(FootballMatchItem {
            league: comp_name.clone(),
            home: short_team_name(home),
            away: short_team_name(away),
            score: score_str,
            status: status_str,
        });
    }
    out
}

fn parse_api_football_json(v: &serde_json::Value, fallback_league: &str) -> Vec<FootballMatchItem> {
    let Some(items) = v.get("response").and_then(|r| r.as_array()) else {
        return Vec::new();
    };
    let mut out = Vec::new();
    for item in items {
        let league = item
            .get("league")
            .and_then(|l| l.get("name"))
            .and_then(|s| s.as_str())
            .unwrap_or(fallback_league)
            .to_string();
        let home = item
            .get("teams")
            .and_then(|t| t.get("home"))
            .and_then(|h| h.get("name"))
            .and_then(|s| s.as_str())
            .unwrap_or("");
        let away = item
            .get("teams")
            .and_then(|t| t.get("away"))
            .and_then(|a| a.get("name"))
            .and_then(|s| s.as_str())
            .unwrap_or("");
        if home.is_empty() || away.is_empty() {
            continue;
        }
        let st = item.get("fixture").and_then(|f| f.get("status"));
        let short_st = st.and_then(|s| s.get("short")).and_then(|s| s.as_str()).unwrap_or("NS");
        let elapsed = st.and_then(|s| s.get("elapsed")).and_then(|n| n.as_i64());
        let hg = item.get("goals").and_then(|g| g.get("home")).and_then(|n| n.as_i64());
        let ag = item.get("goals").and_then(|g| g.get("away")).and_then(|n| n.as_i64());

        let is_live = matches!(short_st, "1H" | "2H" | "HT" | "ET" | "P" | "LIVE");
        let (score_str, status_str) = match (hg, ag) {
            (Some(h), Some(a)) if is_live => {
                let s = elapsed
                    .map(|m| format!("LIVE {m}'"))
                    .unwrap_or_else(|| format!("LIVE {short_st}"));
                (format!("{h} - {a}"), s)
            }
            (Some(h), Some(a)) => (format!("{h} - {a}"), short_st.to_string()),
            _ => ("vs".to_string(), short_st.to_string()),
        };

        out.push(FootballMatchItem {
            league,
            home: short_team_name(home),
            away: short_team_name(away),
            score: score_str,
            status: status_str,
        });
    }
    out
}

fn prioritize_matches(mut matches: Vec<FootballMatchItem>, favorite_team: &str) -> Vec<FootballMatchItem> {
    let fav = favorite_team.trim().to_ascii_lowercase();
    matches.sort_by_key(|m| {
        let fav_hit = !fav.is_empty()
            && (m.home.to_ascii_lowercase().contains(&fav)
                || m.away.to_ascii_lowercase().contains(&fav));
        let is_live = m.status.to_ascii_uppercase().starts_with("LIVE");
        let is_ft = m.status.eq_ignore_ascii_case("FT") || m.status.eq_ignore_ascii_case("AET");
        let rank = if fav_hit {
            0u8
        } else if is_live {
            1u8
        } else if !is_ft {
            2u8
        } else {
            3u8
        };
        rank
    });
    matches.truncate(6);
    matches
}

pub fn fetch_football_scores(
    cfg: &FootballConfig,
    api_key: Option<&str>,
) -> Result<FootballScoreSnapshot, String> {
    let provider = normalize_football_provider(&cfg.provider);
    let league = normalize_football_league(&cfg.league);
    let agent = ureq::AgentBuilder::new()
        .timeout(Duration::from_secs(8))
        .build();

    let mut matches: Vec<FootballMatchItem> = Vec::new();

    match provider.as_str() {
        "football_data" => {
            let key = api_key
                .map(str::trim)
                .filter(|k| !k.is_empty())
                .ok_or_else(|| "API key football-data.org belum diisi.".to_string())?;
            let code = football_data_competition_code(&league);
            let url = format!("https://api.football-data.org/v4/competitions/{code}/matches?status=IN_PLAY,PAUSED,SCHEDULED,FINISHED");
            let resp = agent
                .get(&url)
                .set("X-Auth-Token", key)
                .set("User-Agent", "Gili-Desktop-Widgets/1.0")
                .call()
                .map_err(|e| match e {
                    ureq::Error::Status(401 | 403, _) => {
                        "API key football-data.org tidak valid atau kuota liga terbatas.".to_string()
                    }
                    ureq::Error::Status(429, _) => {
                        "Batas permintaan football-data.org tercapai. Coba sebentar lagi.".to_string()
                    }
                    ureq::Error::Status(c, _) => format!("football-data.org mengembalikan HTTP {c}."),
                    ureq::Error::Transport(_) => "Gagal terhubung ke football-data.org.".to_string(),
                })?;
            let body_str = resp
                .into_string()
                .map_err(|_| "Gagal membaca respons football-data.org.".to_string())?;
            let v: serde_json::Value = serde_json::from_str(&body_str)
                .map_err(|_| "Gagal membaca respons JSON football-data.org.".to_string())?;
            let mut parsed = parse_football_data_json(&v, league_display_name(&league));
            // Keep the most recent finished + upcoming/live slice if competition returns full season
            if parsed.len() > 16 {
                let live_or_upcoming: Vec<_> = parsed
                    .iter()
                    .filter(|m| m.status != "FT")
                    .cloned()
                    .take(8)
                    .collect();
                let recent_ft: Vec<_> = parsed
                    .iter()
                    .rev()
                    .filter(|m| m.status == "FT")
                    .cloned()
                    .take(6)
                    .collect();
                parsed = live_or_upcoming;
                parsed.extend(recent_ft);
            }
            matches.extend(parsed);
        }
        "api_football" => {
            let key = api_key
                .map(str::trim)
                .filter(|k| !k.is_empty())
                .ok_or_else(|| "API key API-Football belum diisi.".to_string())?;
            let lid = api_football_league_id(&league);
            let url = format!("https://v3.football.api-sports.io/fixtures?league={lid}&next=6");
            let resp = agent
                .get(&url)
                .set("x-apisports-key", key)
                .set("User-Agent", "Gili-Desktop-Widgets/1.0")
                .call()
                .map_err(|e| match e {
                    ureq::Error::Status(401 | 403, _) => {
                        "API key API-Football tidak valid.".to_string()
                    }
                    ureq::Error::Status(429, _) => {
                        "Kuota harian API-Football tercapai.".to_string()
                    }
                    ureq::Error::Status(c, _) => format!("API-Football mengembalikan HTTP {c}."),
                    ureq::Error::Transport(_) => "Gagal terhubung ke API-Football.".to_string(),
                })?;
            let body_str = resp
                .into_string()
                .map_err(|_| "Gagal membaca respons API-Football.".to_string())?;
            let v: serde_json::Value = serde_json::from_str(&body_str)
                .map_err(|_| "Gagal membaca respons JSON API-Football.".to_string())?;
            matches.extend(parse_api_football_json(&v, league_display_name(&league)));
        }
        _ => {
            let slugs: Vec<&str> = if league == "all" {
                vec!["eng.1", "uefa.champions", "esp.1"]
            } else {
                vec![league.as_str()]
            };
            let mut last_err: Option<String> = None;
            for slug in slugs {
                let url = format!(
                    "https://site.api.espn.com/apis/site/v2/sports/soccer/{slug}/scoreboard"
                );
                match agent
                    .get(&url)
                    .set("User-Agent", "Gili-Desktop-Widgets/1.0")
                    .set("Accept", "application/json")
                    .call()
                {
                    Ok(resp) => {
                        if let Ok(body_str) = resp.into_string() {
                            if let Ok(v) = serde_json::from_str::<serde_json::Value>(&body_str) {
                                matches.extend(parse_espn_scoreboard_json(&v, league_display_name(slug)));
                            }
                        }
                    }
                    Err(e) => {
                        last_err = Some(match e {
                            ureq::Error::Status(c, _) => format!("ESPN mengembalikan HTTP {c}."),
                            ureq::Error::Transport(_) => "Gagal terhubung ke server ESPN.".to_string(),
                        });
                    }
                }
            }
            if matches.is_empty() {
                if let Some(err) = last_err {
                    return Err(err);
                }
            }
        }
    }

    let prioritized = prioritize_matches(matches, &cfg.favorite_team);
    let note = if prioritized.is_empty() {
        format!("Belum ada pertandingan aktif ({}).", league_display_name(&league))
    } else {
        format!("{} . {}", league_display_name(&league), provider.to_uppercase())
    };

    Ok(FootballScoreSnapshot {
        provider_configured: true,
        provider_note: note,
        matches: prioritized,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn espn_parser_and_favorite_team_pinning() {
        let sample = serde_json::json!({
            "leagues": [{ "abbreviation": "EPL" }],
            "events": [
                {
                    "competitions": [{
                        "status": { "type": { "state": "post", "shortDetail": "FT" } },
                        "competitors": [
                            { "homeAway": "home", "score": "2", "team": { "shortDisplayName": "Chelsea" } },
                            { "homeAway": "away", "score": "1", "team": { "shortDisplayName": "Everton" } }
                        ]
                    }]
                },
                {
                    "competitions": [{
                        "status": { "type": { "state": "in", "shortDetail": "64'" } },
                        "competitors": [
                            { "homeAway": "home", "score": "3", "team": { "shortDisplayName": "Arsenal" } },
                            { "homeAway": "away", "score": "0", "team": { "shortDisplayName": "Liverpool" } }
                        ]
                    }]
                }
            ]
        });
        let items = parse_espn_scoreboard_json(&sample, "Premier League");
        assert_eq!(items.len(), 2);
        let sorted = prioritize_matches(items, "arsenal");
        assert_eq!(sorted[0].home, "Arsenal");
        assert_eq!(sorted[0].score, "3 - 0");
        assert_eq!(sorted[0].status, "LIVE 64'");
    }
}
