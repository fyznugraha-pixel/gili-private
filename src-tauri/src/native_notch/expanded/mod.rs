use crate::media_lyrics_store::{LyricsPayload, MediaPayload};
use crate::native_d2d::{D2dCompositionSurface, RectF, Rgba, TextAlign, TextStyle};
use crate::system_monitor::SystemMetrics;
use crate::widget_state::WidgetStateSnapshot;

pub use super::actions::QuickHardwareState;
pub use super::audio_sessions::NativeAudioSession;

mod ai_chat_tab;
mod control_tab;
mod header;
mod media_tab;
mod mixer_notif_tabs;
mod monitor_tab;
mod notes_clipboard_tabs;
mod productivity_tabs;
mod shelf_tab;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum TextInputTarget {
    TodoAdd,
    NoteTitle,
    NoteBody,
    AiPrompt,
}

#[derive(Clone, Debug)]
pub enum HitAction {
    SwitchTab(String),
    CloseExpanded,
    MediaAction(&'static str),
    SeekRatio(f32),
    ShareLyrics,
    SetVolume(f32),
    ToggleMute,
    SetBrightness(f32),
    PowerAction(&'static str),
    PomoAction(&'static str),
    ToggleTodo(String),
    DeleteTodo(String),
    FocusInput(TextInputTarget),
    SubmitInput(TextInputTarget),
    WaterDelta(i32),
    PrayerToggle(String),
    NoteNew,
    NoteSelect(String),
    NoteDelete(String),
    NoteCycleColor(String),
    NoteCopy(String),
    ShelfPickFiles,
    ShelfOpenFile(String),
    ShelfRemoveFile(String),
    ShelfClearAll,
    ShelfStartSend,
    ShelfStartReceive,
    ShelfStopTransfer,
    ShelfCopyUrl,
    ClipCopy(String),
    ClipPin(String),
    ClipDelete(String),
    ClipClearAll,
    AppVolume { pid: u32, name: String, volume: f32 },
    AppMute { pid: u32, name: String },
    NotifMarkAllRead,
    NotifClearAll,
    AiSend,
    AiCycleModel,
    AiClear,
}

#[derive(Clone, Debug)]
pub struct HitRegion {
    pub rect: RectF,
    pub action: HitAction,
    pub is_slider: bool,
}

pub struct ExpandedDrawContext<'a> {
    pub box_rect: RectF,
    pub active_tab: &'a str,
    pub available_tabs: &'a [String],
    pub snap: &'a WidgetStateSnapshot,
    pub media: &'a MediaPayload,
    pub lyrics: &'a LyricsPayload,
    pub sys: &'a SystemMetrics,
    pub battery: Option<(bool, u8)>,
    pub hw: QuickHardwareState,
    pub audio_sessions: &'a [NativeAudioSession],
    pub hover_pos: Option<(f32, f32)>,
    pub now_ms: u64,
    pub now_mins: u32,
    pub focused_input: Option<TextInputTarget>,
    pub input_buffer: &'a str,
    pub cursor_blink: bool,
    pub selected_note_id: Option<&'a str>,
    pub accent: Rgba,
    pub is_light: bool,
    pub scale: f32,
}

pub struct Palette {
    pub light: bool,
    pub scale: f32,
    pub fg: Rgba,
    pub sub: Rgba,
    pub dim: Rgba,
    pub card_bg: Rgba,
    pub card_border: Rgba,
    pub pill_bg: Rgba,
    pub pill_hover: Rgba,
    pub pill_active: Rgba,
    pub track_bg: Rgba,
    pub accent: Rgba,
}

pub(super) fn hovered(ctx: &ExpandedDrawContext<'_>, rect: RectF) -> bool {
    ctx.hover_pos.is_some_and(|(x, y)| rect.contains(x, y))
}

pub(super) fn ts(size: f32, bold: bool, color: Rgba, align: TextAlign, ellipsis: bool) -> TextStyle<'static> {
    TextStyle { font_family: "Segoe UI", font_size: size, bold, color, align, ellipsis }
}

pub fn build_palette(light: bool, scale: f32, accent: Rgba) -> Palette {
    if light {
        Palette {
            light, scale, accent,
            fg: Rgba::from_rgb8(16, 24, 40, 1.0),
            sub: Rgba::from_rgb8(82, 82, 91, 1.0),
            dim: Rgba::from_rgb8(113, 113, 122, 1.0),
            card_bg: Rgba::rgba(0.0, 0.0, 0.0, 0.045),
            card_border: Rgba::rgba(0.0, 0.0, 0.0, 0.09),
            pill_bg: Rgba::rgba(0.0, 0.0, 0.0, 0.06),
            pill_hover: Rgba::rgba(0.0, 0.0, 0.0, 0.11),
            pill_active: accent,
            track_bg: Rgba::rgba(0.0, 0.0, 0.0, 0.12),
        }
    } else {
        Palette {
            light, scale, accent,
            fg: Rgba::WHITE,
            sub: Rgba::from_rgb8(161, 161, 170, 1.0),
            dim: Rgba::from_rgb8(113, 113, 122, 1.0),
            card_bg: Rgba::from_rgb8(16, 16, 21, 1.0),
            card_border: Rgba::from_rgb8(30, 30, 37, 1.0),
            pill_bg: Rgba::from_rgb8(23, 23, 28, 1.0),
            pill_hover: Rgba::from_rgb8(35, 35, 42, 1.0),
            pill_active: accent,
            track_bg: Rgba::from_rgb8(29, 29, 37, 1.0),
        }
    }
}

pub fn draw_expanded_panel(
    surface: &mut D2dCompositionSurface,
    ctx: &ExpandedDrawContext<'_>,
) -> Vec<HitRegion> {
    let pal = build_palette(ctx.is_light, ctx.scale, ctx.accent);
    let mut hits = Vec::with_capacity(32);

    header::draw_header_and_dots(surface, ctx, &pal, &mut hits);

    let area = RectF::new(
        ctx.box_rect.x + 24.0,
        ctx.box_rect.y + 74.0,
        (ctx.box_rect.w - 48.0).max(120.0),
        (ctx.box_rect.h - 108.0).max(60.0),
    );

    match ctx.active_tab {
        "media_expanded" => media_tab::draw_media_tab(surface, ctx, &pal, area, &mut hits),
        "pomodoro" => productivity_tabs::draw_pomodoro_tab(surface, ctx, &pal, area, &mut hits),
        "todo" => productivity_tabs::draw_todo_tab(surface, ctx, &pal, area, &mut hits),
        "water_reminder" => productivity_tabs::draw_water_tab(surface, ctx, &pal, area, &mut hits),
        "prayer_reminder" => productivity_tabs::draw_prayer_tab(surface, ctx, &pal, area, &mut hits),
        "sys_monitor" => monitor_tab::draw_monitor_tab(surface, ctx, &pal, area),
        "volume_mixer" => mixer_notif_tabs::draw_volume_mixer_tab(surface, ctx, &pal, area, &mut hits),
        "notif_center" => mixer_notif_tabs::draw_notif_center_tab(surface, ctx, &pal, area, &mut hits),
        "mini_note" => notes_clipboard_tabs::draw_mini_note_tab(surface, ctx, &pal, area, &mut hits),
        "clipboard" => notes_clipboard_tabs::draw_clipboard_tab(surface, ctx, &pal, area, &mut hits),
        "drop_shelf" => shelf_tab::draw_drop_shelf_tab(surface, ctx, &pal, area, &mut hits),
        "ai_chat" => ai_chat_tab::draw_ai_chat_tab(surface, ctx, &pal, area, &mut hits),
        _ => control_tab::draw_control_tab(surface, ctx, &pal, area, &mut hits),
    }

    hits
}
