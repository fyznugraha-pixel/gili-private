use gili_native_gfx::device::GfxDevice;
use gili_native_gfx::snapshot::render_to_png;
use gili_settings::{paint_settings_window, Language, SettingsSectionId, SettingsWindowState};
use std::path::Path;

fn build_state(target: &str) -> (u32, u32, SettingsWindowState) {
    match target {
        "settings-shell-dark" => (
            860,
            600,
            SettingsWindowState {
                active_section: SettingsSectionId::General,
                language: Language::En,
                is_light_mode: false,
                is_sidebar_collapsed: false,
                shell_only: true,
                ..Default::default()
            },
        ),
        "settings-shell-light" => (
            860,
            600,
            SettingsWindowState {
                active_section: SettingsSectionId::General,
                language: Language::En,
                is_light_mode: true,
                is_sidebar_collapsed: false,
                shell_only: true,
                ..Default::default()
            },
        ),
        "settings-sidebar-collapsed" => (
            860,
            600,
            SettingsWindowState {
                active_section: SettingsSectionId::Appearance,
                language: Language::En,
                is_light_mode: false,
                is_sidebar_collapsed: true,
                shell_only: true,
                ..Default::default()
            },
        ),
        "settings-tab-general" => (
            860,
            680,
            SettingsWindowState {
                active_section: SettingsSectionId::General,
                ..Default::default()
            },
        ),
        "settings-tab-appearance" => (
            860,
            820,
            SettingsWindowState {
                active_section: SettingsSectionId::Appearance,
                ..Default::default()
            },
        ),
        "settings-tab-appearance-lower" => (
            860,
            780,
            SettingsWindowState {
                active_section: SettingsSectionId::Appearance,
                scroll_y: 720.0,
                ..Default::default()
            },
        ),
        "settings-tab-notifications" => (
            860,
            740,
            SettingsWindowState {
                active_section: SettingsSectionId::Notifications,
                ..Default::default()
            },
        ),
        "settings-tab-shortcuts" => (
            860,
            860,
            SettingsWindowState {
                active_section: SettingsSectionId::Shortcuts,
                ..Default::default()
            },
        ),
        "settings-tab-system" => (
            860,
            600,
            SettingsWindowState {
                active_section: SettingsSectionId::System,
                ..Default::default()
            },
        ),
        "settings-tab-tabs" => (
            860,
            960,
            SettingsWindowState {
                active_section: SettingsSectionId::Tabs,
                ..Default::default()
            },
        ),
        "settings-tab-tabs-lower" => (
            860,
            680,
            SettingsWindowState {
                active_section: SettingsSectionId::Tabs,
                scroll_y: 560.0,
                ..Default::default()
            },
        ),
        "settings-tab-idle" => (
            860,
            760,
            SettingsWindowState {
                active_section: SettingsSectionId::Idle,
                ..Default::default()
            },
        ),
        "settings-tab-taskbar" => (
            860,
            880,
            SettingsWindowState {
                active_section: SettingsSectionId::Navbar,
                ..Default::default()
            },
        ),
        "settings-tab-taskbar-cards" => (
            860,
            920,
            SettingsWindowState {
                active_section: SettingsSectionId::Navbar,
                scroll_y: 900.0,
                ..Default::default()
            },
        ),
        "settings-tab-taskbar-lower" => (
            860,
            960,
            SettingsWindowState {
                active_section: SettingsSectionId::Navbar,
                scroll_y: 1920.0,
                ..Default::default()
            },
        ),
        "settings-tab-standby" => (
            860,
            880,
            SettingsWindowState {
                active_section: SettingsSectionId::Standby,
                ..Default::default()
            },
        ),
        "settings-tab-standby-lower" => (
            860,
            820,
            SettingsWindowState {
                active_section: SettingsSectionId::Standby,
                scroll_y: 640.0,
                ..Default::default()
            },
        ),
        "settings-tab-widgets" => (
            860,
            880,
            SettingsWindowState {
                active_section: SettingsSectionId::Widgets,
                ..Default::default()
            },
        ),
        "settings-tab-widgets-lower" => (
            860,
            880,
            SettingsWindowState {
                active_section: SettingsSectionId::Widgets,
                scroll_y: 900.0,
                ..Default::default()
            },
        ),
        "settings-tab-about" => (
            860,
            860,
            SettingsWindowState {
                active_section: SettingsSectionId::About,
                ..Default::default()
            },
        ),
        "settings-tab-about-lower" => (
            860,
            720,
            SettingsWindowState {
                active_section: SettingsSectionId::About,
                scroll_y: 640.0,
                ..Default::default()
            },
        ),
        "settings-tab-support" => (
            860,
            780,
            SettingsWindowState {
                active_section: SettingsSectionId::Support,
                ..Default::default()
            },
        ),
        other => panic!("Unknown settings parity target: {other}"),
    }
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() < 3 {
        eprintln!("Usage: settings_parity <target-id> <output.png>");
        std::process::exit(2);
    }
    let target = &args[1];
    let out_path = Path::new(&args[2]);
    let (w, h, state) = build_state(target);

    let gfx = GfxDevice::new().expect("init Direct2D/DWrite device");
    render_to_png(
        &gfx,
        w,
        h,
        |canvas, wf, hf| {
            paint_settings_window(canvas, wf, hf, &state);
        },
        out_path,
    )
    .expect("render settings parity png");
}
