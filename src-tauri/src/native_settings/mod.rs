pub mod host;
pub mod renderer;
pub mod sections;

use std::sync::atomic::{AtomicBool, AtomicIsize, Ordering};
use std::sync::{Mutex, OnceLock};

use windows::Win32::Foundation::{HGLOBAL, HWND, LPARAM, WPARAM};
use windows::Win32::System::DataExchange::{CloseClipboard, GetClipboardData, OpenClipboard};
use windows::Win32::System::Memory::{GlobalLock, GlobalUnlock};
use windows::Win32::UI::WindowsAndMessaging::{PostMessageW, WM_CLOSE};

use crate::native_d2d::{D2dCompositionSurface, RectF, Rgba, TextAlign, TextStyle};
use crate::widget_state::subscribe_state_changed;
use sections::{HitRegion, SettingsAction, SettingsSection, SettingsUiState, SliderKind};

static OPEN: AtomicBool = AtomicBool::new(false);
static STARTING: AtomicBool = AtomicBool::new(false);
static SUBSCRIBED: AtomicBool = AtomicBool::new(false);
static HOST_HWND: AtomicIsize = AtomicIsize::new(0);
static APP_HANDLE: OnceLock<Mutex<Option<tauri::AppHandle>>> = OnceLock::new();
static REQUESTED_SECTION: OnceLock<Mutex<Option<SettingsSection>>> = OnceLock::new();

pub struct SettingsPalette {
    pub light: bool, pub win_bg: Rgba, pub sidebar_bg: Rgba, pub titlebar_bg: Rgba, pub card_bg: Rgba,
    pub card_border: Rgba, pub pill_bg: Rgba, pub pill_hover: Rgba, pub fg: Rgba, pub sub: Rgba, pub accent: Rgba,
}

impl SettingsPalette {
    pub fn from_light(light: bool) -> Self {
        let accent = Rgba::from_hex("#0a84ff", 1.0).unwrap();
        if light {
            Self {
                light: true, win_bg: Rgba::from_hex("#f5f5f7", 1.0).unwrap(), sidebar_bg: Rgba::from_hex("#f2f2f7", 1.0).unwrap(),
                titlebar_bg: Rgba::from_hex("#ffffff", 1.0).unwrap(), card_bg: Rgba::from_hex("#ffffff", 1.0).unwrap(),
                card_border: Rgba::BLACK.with_alpha(0.09), pill_bg: Rgba::BLACK.with_alpha(0.05), pill_hover: Rgba::BLACK.with_alpha(0.10),
                fg: Rgba::from_rgb8(24, 24, 27, 1.0), sub: Rgba::from_rgb8(113, 113, 122, 1.0), accent,
            }
        } else {
            Self {
                light: false, win_bg: Rgba::from_hex("#0c0c10", 1.0).unwrap(), sidebar_bg: Rgba::from_hex("#121216", 1.0).unwrap(),
                titlebar_bg: Rgba::from_hex("#141419", 1.0).unwrap(), card_bg: Rgba::from_hex("#17171c", 1.0).unwrap(),
                card_border: Rgba::from_hex("#23232a", 1.0).unwrap(), pill_bg: Rgba::WHITE.with_alpha(0.06), pill_hover: Rgba::WHITE.with_alpha(0.11),
                fg: Rgba::WHITE, sub: Rgba::from_rgb8(161, 161, 170, 1.0), accent,
            }
        }
    }
}

pub(super) fn ts(size: f32, bold: bool, color: Rgba, align: TextAlign) -> TextStyle<'static> {
    TextStyle { font_family: "Segoe UI", font_size: size, bold, color, align, ellipsis: true }
}
pub(super) fn hov(ui: &SettingsUiState, r: RectF) -> bool { ui.hover_pos.is_some_and(|(x, y)| r.contains(x, y)) }
pub(super) fn hit(hits: &mut Vec<HitRegion>, rect: RectF, action: SettingsAction) { hits.push(HitRegion { rect, action, is_slider: false }); }

pub(super) fn draw_card(s: &D2dCompositionSurface, r: RectF, pal: &SettingsPalette, title: &str) {
    s.draw_rounded_rect(r, 12.0, Some(pal.card_bg), Some((pal.card_border, 1.0)));
    s.draw_text(title, RectF::new(r.x + 14.0, r.y + 10.0, r.w - 28.0, 18.0), &ts(11.5, true, pal.sub, TextAlign::Left));
}

pub(super) fn draw_seg(s: &D2dCompositionSurface, ui: &SettingsUiState, pal: &SettingsPalette, hits: &mut Vec<HitRegion>, x: f32, y: f32, w: f32, label: &str, opts: &[(&str, bool, SettingsAction)]) {
    s.draw_text(label, RectF::new(x, y, 175.0, 26.0), &ts(12.5, false, pal.fg, TextAlign::Left));
    let bw = ((opts.len() as f32) * 76.0).min(w - 180.0);
    let (iw, bx) = (bw / opts.len().max(1) as f32, x + w - bw);
    s.draw_rounded_rect(RectF::new(bx, y, bw, 26.0), 8.0, Some(pal.pill_bg), None);
    for (i, (txt, on, act)) in opts.iter().enumerate() {
        let r = RectF::new(bx + i as f32 * iw + 2.0, y + 2.0, iw - 4.0, 22.0);
        s.draw_rounded_rect(r, 6.0, if *on { Some(pal.accent) } else if hov(ui, r) { Some(pal.pill_hover) } else { None }, None);
        s.draw_text(txt, r, &ts(11.5, *on, if *on { Rgba::WHITE } else { pal.fg }, TextAlign::Center));
        hit(hits, r, act.clone());
    }
}

pub(super) fn draw_toggle(s: &D2dCompositionSurface, ui: &SettingsUiState, pal: &SettingsPalette, hits: &mut Vec<HitRegion>, x: f32, y: f32, w: f32, label: &str, on: bool, act: SettingsAction) {
    s.draw_text(label, RectF::new(x, y, w - 50.0, 24.0), &ts(12.5, false, pal.fg, TextAlign::Left));
    let pill = RectF::new(x + w - 40.0, y + 1.0, 40.0, 22.0);
    s.draw_rounded_rect(pill, 11.0, Some(if on { Rgba::from_rgb8(48, 209, 88, 1.0) } else if hov(ui, pill) { pal.pill_hover } else { pal.pill_bg }), None);
    s.draw_ellipse(if on { pill.x + 29.0 } else { pill.x + 11.0 }, pill.y + 11.0, 8.5, 8.5, Some(Rgba::WHITE), None);
    hit(hits, pill, act);
}

pub(super) fn draw_slider(s: &D2dCompositionSurface, pal: &SettingsPalette, hits: &mut Vec<HitRegion>, x: f32, y: f32, w: f32, label: &str, val: &str, ratio: f32, kind: SliderKind) {
    s.draw_text(label, RectF::new(x, y, w - 64.0, 18.0), &ts(12.0, false, pal.fg, TextAlign::Left));
    s.draw_text(val, RectF::new(x + w - 60.0, y, 60.0, 18.0), &ts(11.5, true, pal.accent, TextAlign::Right));
    let (track, r) = (RectF::new(x, y + 26.0, w, 6.0), ratio.clamp(0.0, 1.0));
    s.draw_rounded_rect(track, 3.0, Some(pal.pill_bg), None);
    s.draw_rounded_rect(RectF::new(track.x, track.y, (track.w * r).max(6.0), 6.0), 3.0, Some(pal.accent), None);
    s.draw_ellipse(track.x + track.w * r, track.y + 3.0, 6.5, 6.5, Some(Rgba::WHITE), Some((pal.accent, 1.5)));
    hits.push(HitRegion { rect: RectF::new(track.x - 4.0, track.y - 8.0, track.w + 8.0, 22.0), action: SettingsAction::Slider(kind, r), is_slider: true });
}

pub fn set_app_handle(app: &tauri::AppHandle) {
    *APP_HANDLE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()) = Some(app.clone());
}

pub(crate) fn get_app_handle() -> Option<tauri::AppHandle> {
    APP_HANDLE.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()).clone()
}

pub(crate) fn set_host_hwnd(raw: isize) {
    HOST_HWND.store(raw, Ordering::SeqCst);
    if raw != 0 { STARTING.store(false, Ordering::SeqCst); }
}

pub(crate) fn clear_starting_flag() { STARTING.store(false, Ordering::SeqCst); }
pub(crate) fn mark_closed() { OPEN.store(false, Ordering::SeqCst); }

pub(crate) fn take_requested_section() -> Option<SettingsSection> {
    REQUESTED_SECTION.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()).take()
}

pub(crate) fn read_clipboard_text() -> Option<String> {
    unsafe {
        if OpenClipboard(None).is_err() { return None; }
        let out = GetClipboardData(13u32).ok().and_then(|h| {
            let ptr = GlobalLock(HGLOBAL(h.0)) as *const u16;
            if ptr.is_null() { return None; }
            let mut len = 0usize;
            while len < 4096 && *ptr.add(len) != 0 { len += 1; }
            let text = String::from_utf16_lossy(std::slice::from_raw_parts(ptr, len));
            let _ = GlobalUnlock(HGLOBAL(h.0));
            Some(text)
        });
        let _ = CloseClipboard();
        out
    }
}

pub fn open_native_settings(section: Option<&str>) {
    if !SUBSCRIBED.swap(true, Ordering::SeqCst) { subscribe_state_changed(notify_settings_state_changed); }
    if let Some(sec) = section.map(SettingsSection::from_str) {
        *REQUESTED_SECTION.get_or_init(|| Mutex::new(None)).lock().unwrap_or_else(|e| e.into_inner()) = Some(sec);
    }
    OPEN.store(true, Ordering::SeqCst);
    let hwnd = HOST_HWND.load(Ordering::SeqCst);
    if hwnd == 0 {
        if !STARTING.swap(true, Ordering::SeqCst) { host::start_host_thread(); }
    } else {
        host::post_sync(hwnd);
    }
}

pub fn close_native_settings() {
    OPEN.store(false, Ordering::SeqCst);
    notify_settings_state_changed();
}

pub fn is_native_settings_open() -> bool { OPEN.load(Ordering::SeqCst) }

pub fn notify_settings_state_changed() {
    let hwnd = HOST_HWND.load(Ordering::SeqCst);
    if hwnd != 0 { host::post_sync(hwnd); }
}

pub fn shutdown_native_settings() {
    OPEN.store(false, Ordering::SeqCst);
    STARTING.store(false, Ordering::SeqCst);
    let raw = HOST_HWND.swap(0, Ordering::SeqCst);
    if raw != 0 { unsafe { let _ = PostMessageW(HWND(raw as *mut _), WM_CLOSE, WPARAM(0), LPARAM(0)); } }
}
