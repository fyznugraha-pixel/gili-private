use serde::{Deserialize, Serialize};

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum AiProvider {
    Gemini,
    OpenAi,
    DeepSeek,
}

impl AiProvider {
    pub fn as_str(self) -> &'static str {
        match self {
            Self::Gemini => "gemini",
            Self::OpenAi => "openai",
            Self::DeepSeek => "deepseek",
        }
    }

    pub fn from_name(raw: &str) -> Self {
        match raw.trim().to_ascii_lowercase().as_str() {
            "openai" | "gpt" => Self::OpenAi,
            "deepseek" => Self::DeepSeek,
            _ => Self::Gemini,
        }
    }

    pub fn models(self) -> &'static [&'static str] {
        match self {
            Self::Gemini => &["gemini-2.5-flash", "gemini-2.5-pro", "gemini-2.0-flash"],
            Self::OpenAi => &["gpt-4o-mini", "gpt-4o", "o3-mini"],
            Self::DeepSeek => &["deepseek-chat", "deepseek-reasoner"],
        }
    }

    pub fn default_model(self) -> &'static str {
        self.models()[0]
    }
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize, Deserialize)]
pub struct AiChatMsg {
    pub role: String,
    pub content: String,
}

pub struct ProviderRequest {
    pub provider: AiProvider,
    pub url: String,
    pub headers: Vec<(String, String)>,
    pub body: String,
}

const SYSTEM_PROMPT: &str =
    "You are a concise, helpful AI assistant embedded inside Gili desktop notch on Windows. Reply directly.";

pub fn build_endpoint(provider: AiProvider, model_id: &str) -> String {
    match provider {
        AiProvider::Gemini => {
            let clean = model_id.trim();
            let clean = clean.strip_prefix("models/").or_else(|| clean.strip_prefix("MODELS/")).unwrap_or(clean);
            format!(
                "https://generativelanguage.googleapis.com/v1beta/models/{}:streamGenerateContent?alt=sse",
                clean
            )
        }
        AiProvider::OpenAi => "https://api.openai.com/v1/chat/completions".to_string(),
        AiProvider::DeepSeek => "https://api.deepseek.com/chat/completions".to_string(),
    }
}

pub fn build_request(
    provider: AiProvider,
    model_id: &str,
    api_key: &str,
    history: &[AiChatMsg],
) -> Result<ProviderRequest, String> {
    let url = build_endpoint(provider, model_id);
    crate::http_guard::validate_ai_url_syntax(&url)?;

    let windowed: Vec<&AiChatMsg> = history
        .iter()
        .filter(|m| !m.content.trim().is_empty() && m.role != "system")
        .rev()
        .take(10)
        .collect::<Vec<_>>()
        .into_iter()
        .rev()
        .collect();

    let (headers, body) = match provider {
        AiProvider::Gemini => {
            let contents: Vec<serde_json::Value> = windowed
                .iter()
                .map(|m| serde_json::json!({
                    "role": if m.role == "assistant" { "model" } else { "user" },
                    "parts": [{ "text": m.content }]
                }))
                .collect();
            let payload = serde_json::json!({
                "contents": contents,
                "system_instruction": { "parts": [{ "text": SYSTEM_PROMPT }] },
                "generationConfig": { "maxOutputTokens": 2048 }
            });
            (
                vec![("Content-Type".into(), "application/json".into()), ("x-goog-api-key".into(), api_key.into())],
                payload.to_string(),
            )
        }
        AiProvider::OpenAi | AiProvider::DeepSeek => {
            let mut msgs = vec![serde_json::json!({ "role": "system", "content": SYSTEM_PROMPT })];
            for m in windowed {
                msgs.push(serde_json::json!({
                    "role": if m.role == "assistant" { "assistant" } else { "user" },
                    "content": m.content
                }));
            }
            let lower = model_id.to_ascii_lowercase();
            let is_o = provider == AiProvider::OpenAi
                && (lower.starts_with("o1") || lower.starts_with("o3") || lower.starts_with("o4"));
            let mut payload = serde_json::json!({ "model": model_id, "messages": msgs, "stream": true });
            if is_o {
                payload["max_completion_tokens"] = serde_json::json!(2048);
            } else {
                payload["max_tokens"] = serde_json::json!(2048);
            }
            (
                vec![("Content-Type".into(), "application/json".into()), ("Authorization".into(), format!("Bearer {api_key}"))],
                payload.to_string(),
            )
        }
    };

    Ok(ProviderRequest { provider, url, headers, body })
}

pub fn parse_sse_delta(provider: AiProvider, line: &str) -> Result<Option<String>, String> {
    let Some(data) = line.trim().strip_prefix("data:") else { return Ok(None); };
    let payload = data.trim();
    if payload.is_empty() || payload == "[DONE]" { return Ok(None); }
    let Ok(val) = serde_json::from_str::<serde_json::Value>(payload) else { return Ok(None); };
    if let Some(err_msg) = val.pointer("/error/message").and_then(|v| v.as_str()) {
        return Err(err_msg.to_string());
    }
    match provider {
        AiProvider::Gemini => {
            if let Some(parts) = val.pointer("/candidates/0/content/parts").and_then(|v| v.as_array()) {
                let mut out = String::new();
                for part in parts {
                    if !part.get("thought").and_then(|v| v.as_bool()).unwrap_or(false) {
                        if let Some(t) = part.get("text").and_then(|v| v.as_str()) { out.push_str(t); }
                    }
                }
                return Ok((!out.is_empty()).then_some(out));
            }
            Ok(val.pointer("/delta/text").and_then(|v| v.as_str()).filter(|s| !s.is_empty()).map(str::to_string))
        }
        AiProvider::OpenAi | AiProvider::DeepSeek => {
            Ok(val.pointer("/choices/0/delta/content").and_then(|v| v.as_str()).filter(|s| !s.is_empty()).map(str::to_string))
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn builds_endpoints_and_parses_sse() {
        assert_eq!(
            build_endpoint(AiProvider::Gemini, "models/gemini-2.5-flash"),
            "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash:streamGenerateContent?alt=sse"
        );
        assert_eq!(build_endpoint(AiProvider::OpenAi, "gpt-4o-mini"), "https://api.openai.com/v1/chat/completions");
        assert_eq!(build_endpoint(AiProvider::DeepSeek, "deepseek-chat"), "https://api.deepseek.com/chat/completions");

        let gem = r#"data: {"candidates":[{"content":{"parts":[{"thought":true,"text":"hmm"},{"text":"Hello "},{"text":"world"}]}}]}"#;
        assert_eq!(parse_sse_delta(AiProvider::Gemini, gem).unwrap(), Some("Hello world".into()));
        let oai = r#"data: {"choices":[{"delta":{"content":"Hi GPT"}}]}"#;
        assert_eq!(parse_sse_delta(AiProvider::OpenAi, oai).unwrap(), Some("Hi GPT".into()));
        let ds = r#"data: {"choices":[{"delta":{"reasoning_content":"step","content":"42"}}]}"#;
        assert_eq!(parse_sse_delta(AiProvider::DeepSeek, ds).unwrap(), Some("42".into()));
        assert_eq!(parse_sse_delta(AiProvider::OpenAi, "data: [DONE]").unwrap(), None);
        assert!(parse_sse_delta(AiProvider::OpenAi, r#"data: {"error":{"message":"bad key"}}"#).is_err());
    }
}
