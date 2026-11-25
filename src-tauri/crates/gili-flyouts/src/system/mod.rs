pub mod notifications_cal;
pub mod quick_settings;
pub mod search;
pub mod sound_mixer;
pub mod start_menu;
pub mod tray_flyout;

use crate::model::{FlyoutHitMap, FlyoutUiRuntime, FlyoutViewState};
use crate::popovers::paint_module_popover;
use crate::theme::{FlyoutPalette, FlyoutThemeMode};
use gili_core::color::RgbaColor;
use gili_native_gfx::{GfxCanvas, RectF};

pub fn paint_flyout_view(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    view: &FlyoutViewState,
    theme: FlyoutThemeMode,
    is_light: bool,
    ui: &FlyoutUiRuntime,
) -> FlyoutHitMap {
    canvas.clear(RgbaColor::TRANSPARENT);
    let pal = FlyoutPalette::resolve(theme, is_light);
    let mut hits = FlyoutHitMap::default();
    match view {
        FlyoutViewState::Start(s) => start_menu::paint_start_menu(canvas, bounds, s, &pal, ui, &mut hits),
        FlyoutViewState::Search(s) => search::paint_search_flyout(canvas, bounds, s, &pal, ui, &mut hits),
        FlyoutViewState::QuickSettings(s) => quick_settings::paint_quick_settings(canvas, bounds, s, &pal, ui, &mut hits),
        FlyoutViewState::SoundMixer(s) => sound_mixer::paint_sound_mixer(canvas, bounds, s, &pal, ui, &mut hits),
        FlyoutViewState::NotificationsCalendar(s) => {
            notifications_cal::paint_notifications_calendar(canvas, bounds, s, &pal, ui, &mut hits)
        }
        FlyoutViewState::Tray(s) => tray_flyout::paint_tray_flyout(canvas, bounds, s, &pal, ui, &mut hits),
        FlyoutViewState::ModulePopover(s) => paint_module_popover(canvas, bounds, s, &pal, ui, &mut hits),
    }
    hits
}
