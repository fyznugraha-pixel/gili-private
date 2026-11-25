pub mod about;
pub mod appearance;
pub(crate) mod appearance_preview;
pub mod general;
pub mod idle_bar;
pub mod notifications;
pub mod shortcuts;
pub mod standby;
pub mod support;
pub mod system;
pub mod tabs_nav;
pub mod taskbar;
pub(crate) mod taskbar_cards;
pub mod widgets;
pub(crate) mod widgets_customizer;

use crate::controls::SettingsPalette;
use crate::model::{SettingsHitMap, SettingsSectionId, SettingsWindowState};
use gili_native_gfx::canvas::GfxCanvas;

pub fn paint_active_tab(
    canvas: &mut GfxCanvas<'_>,
    x: f32,
    y: f32,
    w: f32,
    state: &SettingsWindowState,
    pal: &SettingsPalette,
    hits: &mut SettingsHitMap,
) -> f32 {
    match state.active_section {
        SettingsSectionId::General => general::paint_general_tab(canvas, x, y, w, state, pal, hits),
        SettingsSectionId::Tabs => tabs_nav::paint_tabs_nav_tab(canvas, x, y, w, state, pal, hits),
        SettingsSectionId::Appearance => {
            appearance::paint_appearance_tab(canvas, x, y, w, state, pal, hits)
        }
        SettingsSectionId::Idle => idle_bar::paint_idle_bar_tab(canvas, x, y, w, state, pal, hits),
        SettingsSectionId::Navbar => taskbar::paint_taskbar_tab(canvas, x, y, w, state, pal, hits),
        SettingsSectionId::Notifications => {
            notifications::paint_notifications_tab(canvas, x, y, w, state, pal, hits)
        }
        SettingsSectionId::Shortcuts => {
            shortcuts::paint_shortcuts_tab(canvas, x, y, w, state, pal, hits)
        }
        SettingsSectionId::System => system::paint_system_tab(canvas, x, y, w, state, pal, hits),
        SettingsSectionId::Standby => standby::paint_standby_tab(canvas, x, y, w, state, pal, hits),
        SettingsSectionId::Widgets => widgets::paint_widgets_tab(canvas, x, y, w, state, pal, hits),
        SettingsSectionId::About => about::paint_about_tab(canvas, x, y, w, state, pal, hits),
        SettingsSectionId::Support => support::paint_support_tab(canvas, x, y, w, state, pal, hits),
    }
}
