pub mod providers;
pub mod stream;

use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex, OnceLock};

use serde::{Deserialize, Serialize};

pub use providers::{AiChatMsg, AiProvider};

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct AiChatSnapshot {
    pub provider: String,
    pub model_id: String,
    pub has_key: bool,
    pub streaming: bool,
    pub messages: Vec<AiChatMsg>,
    pub error: Option<String>,
}

struct AiChatState {
    provider: AiProvider,
    model_idx: usize,
    has_key: bool,
    streaming: bool,
    generation: u64,
    cancel_flag: Option<Arc<AtomicBool>>,
    messages: Vec<AiChatMsg>,
    error: Option<String>,
}

impl Default for AiChatState {
    fn default() -> Self {
        let provider = AiProvider::Gemini;
        let has_key = !resolve_api_key(provider, provider.default_model()).is_empty();
        Self {
            provider,
            model_idx: 0,
            has_key,
            streaming: false,
            generation: 0,
            cancel_flag: None,
            messages: Vec::new(),
            error: None,
        }
    }
}

static AI_STATE: OnceLock<Mutex<AiChatState>> = OnceLock::new();

fn store() -> &'static Mutex<AiChatState> {
    AI_STATE.get_or_init(|| Mutex::new(AiChatState::default()))
}

fn current_model(state: &AiChatState) -> &'static str {
    let models = state.provider.models();
    models[state.model_idx % models.len()]
}

fn resolve_api_key(provider: AiProvider, model_id: &str) -> String {
    if let Ok(key) = crate::ai_credentials::get_secure_ai_key(provider.as_str().to_string()) {
        if !key.trim().is_empty() { return key.trim().to_string(); }
    }
    if let Ok(keys) = crate::ai_credentials::get_all_secure_ai_model_keys() {
        if let Some(k) = keys.get(model_id).filter(|v| !v.trim().is_empty()) {
            return k.trim().to_string();
        }
    }
    String::new()
}

pub fn get_ai_chat_snapshot() -> AiChatSnapshot {
    let g = store().lock().unwrap_or_else(|e| e.into_inner());
    AiChatSnapshot {
        provider: g.provider.as_str().to_string(),
        model_id: current_model(&g).to_string(),
        has_key: g.has_key,
        streaming: g.streaming,
        messages: g.messages.clone(),
        error: g.error.clone(),
    }
}

pub fn refresh_key_status() {
    let (provider, model_id) = {
        let g = store().lock().unwrap_or_else(|e| e.into_inner());
        (g.provider, current_model(&g))
    };
    let has_key = !resolve_api_key(provider, model_id).is_empty();
    let mut g = store().lock().unwrap_or_else(|e| e.into_inner());
    if g.provider == provider {
        g.has_key = has_key;
        if has_key { g.error = None; }
    }
}

pub fn set_provider(provider: &str) {
    let next = AiProvider::from_name(provider);
    let has_key = !resolve_api_key(next, next.default_model()).is_empty();
    let mut g = store().lock().unwrap_or_else(|e| e.into_inner());
    if let Some(flag) = g.cancel_flag.take() { flag.store(true, Ordering::SeqCst); }
    g.generation = g.generation.wrapping_add(1);
    g.streaming = false;
    g.provider = next;
    g.model_idx = 0;
    g.has_key = has_key;
    g.error = None;
}

pub fn cycle_model() {
    let (provider, next_idx, model_id) = {
        let mut g = store().lock().unwrap_or_else(|e| e.into_inner());
        g.model_idx = (g.model_idx + 1) % g.provider.models().len();
        (g.provider, g.model_idx, current_model(&g))
    };
    let has_key = !resolve_api_key(provider, model_id).is_empty();
    let mut g = store().lock().unwrap_or_else(|e| e.into_inner());
    if g.provider == provider && g.model_idx == next_idx { g.has_key = has_key; }
}

pub fn clear_conversation() {
    let mut g = store().lock().unwrap_or_else(|e| e.into_inner());
    if let Some(flag) = g.cancel_flag.take() { flag.store(true, Ordering::SeqCst); }
    g.generation = g.generation.wrapping_add(1);
    g.streaming = false;
    g.messages.clear();
    g.error = None;
}

pub fn send_prompt(text: &str, on_chunk_callback: impl Fn() + Send + Sync + 'static) {
    let prompt = text.trim().to_string();
    if prompt.is_empty() { return; }
    let (provider, model_id, history, cancel_flag, gen, api_key) = {
        let mut g = store().lock().unwrap_or_else(|e| e.into_inner());
        let provider = g.provider;
        let model_id = current_model(&g);
        let api_key = resolve_api_key(provider, model_id);
        if api_key.is_empty() {
            g.has_key = false;
            g.error = Some(format!("Missing API key for {}", provider.as_str()));
            return;
        }
        if let Some(prev) = g.cancel_flag.take() { prev.store(true, Ordering::SeqCst); }
        g.generation = g.generation.wrapping_add(1);
        let gen = g.generation;
        let flag = Arc::new(AtomicBool::new(false));
        g.cancel_flag = Some(Arc::clone(&flag));
        g.has_key = true;
        g.streaming = true;
        g.error = None;
        g.messages.push(AiChatMsg { role: "user".into(), content: prompt });
        let history = g.messages.clone();
        g.messages.push(AiChatMsg { role: "assistant".into(), content: String::new() });
        (provider, model_id, history, flag, gen, api_key)
    };
    on_chunk_callback();

    std::thread::spawn(move || {
        let res = providers::build_request(provider, model_id, &api_key, &history).and_then(|req| {
            stream::stream_provider_sse(req, &cancel_flag, |chunk| {
                let mut g = store().lock().unwrap_or_else(|e| e.into_inner());
                if g.generation == gen {
                    if let Some(last) = g.messages.last_mut().filter(|m| m.role == "assistant") {
                        last.content.push_str(chunk);
                    }
                    drop(g);
                    on_chunk_callback();
                }
            })
        });
        let mut g = store().lock().unwrap_or_else(|e| e.into_inner());
        if g.generation == gen {
            g.streaming = false;
            g.cancel_flag = None;
            if let Err(err) = res { g.error = Some(err); }
            drop(g);
            on_chunk_callback();
        }
    });
}
