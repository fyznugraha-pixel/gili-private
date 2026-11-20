use crate::native_d2d::{D2dCompositionSurface, LucideIcon, RectF, Rgba, TextAlign, TextStyle};

#[derive(Clone, Debug)]
pub enum FlyoutHitAction {
    SwitchTarget(&'static str),
    CloseFlyout,
    LaunchApp { lnk_path: String, target_path: String, arguments: String },
    LaunchFile(String),
    OpenGiliSettings,
    OpenWinSettings(&'static str),
    PowerAction(&'static str),
    FocusSearch,
    ClearSearch,
    ToggleWifi,
    ToggleBluetooth,
    ToggleAirplane,
    ToggleSaver,
    ToggleNightLight,
    ToggleHotspot,
    SetVolume(f32),
    ToggleMute,
    SetBrightness(f32),
    MediaAction(&'static str),
    SelectAudioEndpoint(String),
    AppVolume { pid: u32, name: String, volume: f32 },
    AppMute { pid: u32, name: String },
    CalendarPrevMonth,
    CalendarNextMonth,
    CalendarToday,
    ToggleDnd,
    NotifMarkRead,
    NotifClear,
    TrayRefresh,
    TrayOpenWindows,
    TrayActivate {
        is_system_tray: bool,
        tray_item_id: Option<String>,
        name: String,
        exe_path: String,
        hwnd: Option<isize>,
    },
    TrayClose { pid: u32, process_name: String, exe_path: String },
}

#[derive(Clone, Debug)]
pub struct FlyoutHitRegion {
    pub rect: RectF,
    pub action: FlyoutHitAction,
    pub is_slider: bool,
}

#[derive(Default)]
pub struct FlyoutUiState {
    pub hover_pos: Option<(f32, f32)>,
    pub tracking_leave: bool,
    pub active_slider: Option<(RectF, FlyoutHitAction)>,
    pub search_query: String,
    pub search_focused: bool,
    pub pending_surrogate: Option<u16>,
    pub month_offset: i32,
    pub confirm_power: Option<&'static str>,
    pub now_ms: u64,
    pub hit_regions: Vec<FlyoutHitRegion>,
    pub scale: f32,
}

pub struct FlyoutPalette {
    pub light: bool,
    pub bg: Rgba,
    pub border: Rgba,
    pub card: Rgba,
    pub card_border: Rgba,
    pub chip: Rgba,
    pub chip_hover: Rgba,
    pub fg: Rgba,
    pub sub: Rgba,
    pub dim: Rgba,
    pub accent: Rgba,
    pub accent_fg: Rgba,
    pub track: Rgba,
    pub slider_fill: Rgba,
    pub danger_bg: Rgba,
    pub danger_fg: Rgba,
    pub green: Rgba,
}

pub fn build_palette(light: bool, liquid: bool, accent: Rgba) -> FlyoutPalette {
    let alpha = if liquid { 0.80 } else { 0.96 };
    if light {
        FlyoutPalette {
            light: true,
            bg: Rgba::from_rgb8(246, 247, 250, alpha),
            border: Rgba::rgba(0.0, 0.0, 0.0, 0.14),
            card: Rgba::rgba(1.0, 1.0, 1.0, 0.72),
            card_border: Rgba::rgba(0.0, 0.0, 0.0, 0.08),
            chip: Rgba::rgba(0.0, 0.0, 0.0, 0.06),
            chip_hover: Rgba::rgba(0.0, 0.0, 0.0, 0.12),
            fg: Rgba::from_rgb8(17, 24, 39, 1.0),
            sub: Rgba::from_rgb8(75, 85, 99, 1.0),
            dim: Rgba::from_rgb8(107, 114, 128, 1.0),
            accent,
            accent_fg: Rgba::WHITE,
            track: Rgba::rgba(0.0, 0.0, 0.0, 0.12),
            slider_fill: accent,
            danger_bg: Rgba::from_rgb8(239, 68, 68, 0.14),
            danger_fg: Rgba::from_rgb8(220, 38, 38, 1.0),
            green: Rgba::from_rgb8(22, 163, 74, 1.0),
        }
    } else {
        FlyoutPalette {
            light: false,
            bg: Rgba::from_rgb8(16, 17, 22, alpha),
            border: Rgba::WHITE.with_alpha(0.14),
            card: Rgba::from_rgb8(26, 27, 34, 0.92),
            card_border: Rgba::WHITE.with_alpha(0.09),
            chip: Rgba::WHITE.with_alpha(0.07),
            chip_hover: Rgba::WHITE.with_alpha(0.14),
            fg: Rgba::WHITE,
            sub: Rgba::from_rgb8(161, 161, 170, 1.0),
            dim: Rgba::from_rgb8(113, 113, 122, 1.0),
            accent,
            accent_fg: Rgba::WHITE,
            track: Rgba::WHITE.with_alpha(0.12),
            slider_fill: Rgba::from_rgb8(228, 228, 231, 1.0),
            danger_bg: Rgba::from_rgb8(239, 68, 68, 0.16),
            danger_fg: Rgba::from_rgb8(248, 113, 113, 1.0),
            green: Rgba::from_rgb8(74, 222, 128, 1.0),
        }
    }
}

pub fn ts(size: f32, bold: bool, color: Rgba, align: TextAlign, ellipsis: bool) -> TextStyle<'static> {
    TextStyle { font_family: "Segoe UI", font_size: size, bold, color, align, ellipsis }
}

pub fn hovered(ui: &FlyoutUiState, rect: RectF) -> bool {
    ui.hover_pos.is_some_and(|(x, y)| rect.contains(x, y))
}

pub fn draw_icon_chip(
    surface: &D2dCompositionSurface,
    pal: &FlyoutPalette,
    ui: &FlyoutUiState,
    rect: RectF,
    radius: f32,
    icon: LucideIcon,
    icon_color: Rgba,
) {
    let bg = if hovered(ui, rect) { pal.chip_hover } else { pal.chip };
    surface.draw_rounded_rect(rect, radius, Some(bg), Some((pal.card_border, 1.0)));
    let pad = (rect.w.min(rect.h) * 0.28).max(4.0);
    surface.draw_lucide_icon(icon, rect.inset(pad, pad), icon_color, 1.9);
}

#[allow(clippy::too_many_arguments)]
pub fn draw_slider_pill(
    surface: &D2dCompositionSurface,
    pal: &FlyoutPalette,
    rect: RectF,
    ratio: f32,
    icon: LucideIcon,
    icon_clickable: Option<FlyoutHitAction>,
    slider_action: FlyoutHitAction,
    hits: &mut Vec<FlyoutHitRegion>,
) {
    let r = (rect.h * 0.5).min(14.0);
    let clamped = ratio.clamp(0.0, 1.0);
    surface.draw_rounded_rect(rect, r, Some(pal.track), Some((pal.card_border, 1.0)));
    surface.push_rounded_clip(rect, r);
    let fill_w = rect.w * clamped;
    if fill_w > 0.5 {
        surface.draw_rounded_rect(RectF::new(rect.x, rect.y, fill_w, rect.h), 0.0, Some(pal.slider_fill), None);
    }
    surface.pop_clip();

    let icon_col = if clamped > 0.14 {
        if pal.light { Rgba::WHITE } else { Rgba::from_rgb8(11, 11, 13, 1.0) }
    } else {
        pal.fg
    };
    let icon_r = RectF::new(rect.x + 8.0, rect.y + (rect.h - 15.0) * 0.5, 15.0, 15.0);
    surface.draw_lucide_icon(icon, icon_r, icon_col, 2.0);
    hits.push(FlyoutHitRegion { rect, action: slider_action, is_slider: true });
    if let Some(act) = icon_clickable {
        let click_r = RectF::new(rect.x, rect.y, 32.0, rect.h);
        hits.push(FlyoutHitRegion { rect: click_r, action: act, is_slider: false });
    }
}
