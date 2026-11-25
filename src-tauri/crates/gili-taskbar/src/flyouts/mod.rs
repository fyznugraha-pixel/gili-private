pub mod icons;
pub mod notifications_calendar;
pub mod quick_settings;
pub mod search;
pub mod sound_mixer;
pub mod start_menu;
pub mod theme;
pub mod tray_flyout;

use gili_native_gfx::{GfxCanvas, PointF, RectF};
use notifications_calendar::{paint_notifications_calendar, NotificationsCalendarState};
use quick_settings::{paint_quick_settings, QuickSettingsState};
use search::{paint_search_flyout, SearchFlyoutState};
use sound_mixer::{paint_sound_mixer, SoundMixerState};
use start_menu::{paint_start_menu, StartMenuState};
use theme::{FlyoutPalette, FlyoutThemeMode};
use tray_flyout::{paint_tray_flyout, TrayFlyoutState};

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum FlyoutAction {
    SwitchTarget(String),
    LaunchApp(String),
    OpenRecentFile(String),
    SystemTarget(String),
    TogglePowerMenu,
    PowerAction(String),
    ClearSearch,
    SelectSearchTab(String),
    SetSearchQuery(String),
    MediaPrev,
    MediaToggle,
    MediaNext,
    ToggleWifi,
    ToggleBluetooth,
    ToggleAirplane,
    ToggleBatterySaver,
    ToggleNightLight,
    OpenSubmenu(String),
    BrightnessSlider,
    VolumeSlider,
    SelectAudioEndpoint(String),
    OpenSoundSettings,
    AppVolumeSlider(u32),
    ClearAllNotifications,
    DismissNotification(String),
    ToggleDnd,
    ToggleCalendarCollapse,
    PrevMonth,
    NextMonth,
    AdjustFocusMinutes(i32),
    ToggleFocusSession,
    RefreshTray,
    OpenNativeTrayOverflow,
    TrayItemClick(u32),
}

#[derive(Debug, Clone, Default)]
pub struct FlyoutHitMap {
    pub items: Vec<(RectF, FlyoutAction)>,
}

impl FlyoutHitMap {
    pub fn push(&mut self, rect: RectF, action: FlyoutAction) {
        self.items.push((rect, action));
    }

    pub fn hit_test(&self, pt: PointF) -> Option<&FlyoutAction> {
        self.items
            .iter()
            .rev()
            .find(|(r, _)| pt.x >= r.x && pt.x <= r.right() && pt.y >= r.y && pt.y <= r.bottom())
            .map(|(_, a)| a)
    }
}

#[derive(Debug, Clone)]
pub enum FlyoutViewState {
    Start(StartMenuState),
    Search(SearchFlyoutState),
    QuickSettings(QuickSettingsState),
    SoundMixer(SoundMixerState),
    NotificationsCalendar(NotificationsCalendarState),
    Tray(TrayFlyoutState),
}

pub fn paint_flyout_view(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    view: &FlyoutViewState,
    theme: FlyoutThemeMode,
    is_light: bool,
) -> FlyoutHitMap {
    let pal = FlyoutPalette::resolve(theme, is_light);
    let mut hits = FlyoutHitMap::default();
    match view {
        FlyoutViewState::Start(s) => paint_start_menu(canvas, bounds, s, &pal, &mut hits),
        FlyoutViewState::Search(s) => paint_search_flyout(canvas, bounds, s, &pal, &mut hits),
        FlyoutViewState::QuickSettings(s) => paint_quick_settings(canvas, bounds, s, &pal, &mut hits),
        FlyoutViewState::SoundMixer(s) => paint_sound_mixer(canvas, bounds, s, &pal, &mut hits),
        FlyoutViewState::NotificationsCalendar(s) => {
            paint_notifications_calendar(canvas, bounds, s, &pal, &mut hits)
        }
        FlyoutViewState::Tray(s) => paint_tray_flyout(canvas, bounds, s, &pal, &mut hits),
    }
    hits
}
