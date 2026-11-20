use std::collections::HashMap;
use std::io::{BufReader, Read};
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::Duration;

use super::providers::{parse_sse_delta, ProviderRequest};

pub fn stream_provider_sse(
    req: ProviderRequest,
    cancel: &AtomicBool,
    mut on_chunk: impl FnMut(&str),
) -> Result<(), String> {
    crate::http_guard::validate_ai_url(&req.url)?;

    let header_map: HashMap<String, String> = req.headers.into_iter().collect();
    let clean_headers = crate::http_guard::sanitize_headers(Some(header_map))?;

    if cancel.load(Ordering::SeqCst) {
        return Ok(());
    }

    let agent = ureq::AgentBuilder::new()
        .redirects(0)
        .timeout_connect(Duration::from_secs(10))
        .timeout_read(Duration::from_secs(60))
        .timeout_write(Duration::from_secs(15))
        .build();

    let mut request = agent.post(&req.url);
    for (k, v) in &clean_headers {
        request = request.set(k, v);
    }

    let response = match request.send_string(&req.body) {
        Ok(resp) => resp,
        Err(ureq::Error::Status(status, resp)) => {
            let body = resp.into_string().unwrap_or_default();
            let preview: String = body.chars().take(240).collect();
            return Err(crate::http_guard::redact_url_secrets(&format!(
                "HTTP {}: {}",
                status, preview
            )));
        }
        Err(e) => {
            return Err(crate::http_guard::redact_url_secrets(&format!(
                "Network error: {}",
                e
            )));
        }
    };

    let capped = response
        .into_reader()
        .take(crate::http_guard::MAX_AI_STREAM_TOTAL_BYTES as u64);
    let mut reader = BufReader::new(capped);

    loop {
        if cancel.load(Ordering::SeqCst) {
            return Ok(());
        }
        match crate::http_guard::read_bounded_line(
            &mut reader,
            crate::http_guard::MAX_AI_STREAM_LINE_BYTES,
        ) {
            Ok(Some(line)) => {
                if let Some(delta) = parse_sse_delta(req.provider, &line)? {
                    on_chunk(&delta);
                }
            }
            Ok(None) => return Ok(()),
            Err(e) => return Err(crate::http_guard::redact_url_secrets(&e)),
        }
    }
}
