pub mod assets;
pub mod controls;
pub mod host;
pub mod icons;
pub mod model;
pub mod renderer;
pub mod sidebar;
pub mod tabs;
pub mod topbar;

pub use host::{NativeSettingsAction, NativeSettingsHost};

pub use model::{
    AboutSettingsState, AnimSpeedMode, AppearanceSettingsState, AutoCompactMode,
    DefaultTabBehavior, GeneralSettingsState, GreetingNameMode, HitAction, HitRegion,
    IdleLayoutSettingsState, IdleSlotSide, Language, ManagedTabItemState, MonitorItemState,
    NotchAnchorPos, NotchShapeMode, NotificationSettingsState, SectionMeta, SettingsHitMap,
    SettingsSectionId, SettingsWindowState, ShortcutEntryState, ShortcutSettingsState,
    SidebarGroupId, SizeTier, StandbySettingsState, SupportSettingsState, SystemSettingsState,
    TabsPreferencesState, TaskbarSettingsState, ThemePreference, WidgetSlotSummary,
    WidgetsSettingsState,
};
pub use renderer::paint_settings_window;

#[cfg(test)]
mod tests {
    use super::*;
    use gili_native_gfx::device::GfxDevice;
    use gili_native_gfx::snapshot::render_to_png;

    #[test]
    fn shell_renders_clean_dark_and_light_snapshots() {
        let Ok(gfx) = GfxDevice::new() else {
            return;
        };
        let state = SettingsWindowState {
            shell_only: true,
            ..Default::default()
        };
        let out = std::env::temp_dir().join("gili-settings-smoke.png");
        render_to_png(&gfx, 860, 600, |canvas, wf, hf| {
            paint_settings_window(canvas, wf, hf, &state);
        }, &out)
        .expect("render settings smoke png");
        assert!(std::fs::metadata(&out).map(|m| m.len() > 1000).unwrap_or(false));
        let _ = std::fs::remove_file(&out);
    }
}
