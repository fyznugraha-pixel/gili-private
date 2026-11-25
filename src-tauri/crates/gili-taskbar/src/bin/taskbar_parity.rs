use gili_core::color::RgbaColor;
use gili_core::i18n::Language;
use gili_native_gfx::{render_to_png, GfxDevice, GradientStop, PointF, RectF};
use gili_taskbar::flyouts::notifications_calendar::NotificationsCalendarState;
use gili_taskbar::flyouts::quick_settings::QuickSettingsState;
use gili_taskbar::flyouts::search::SearchFlyoutState;
use gili_taskbar::flyouts::sound_mixer::SoundMixerState;
use gili_taskbar::flyouts::start_menu::StartMenuState;
use gili_taskbar::flyouts::theme::FlyoutThemeMode;
use gili_taskbar::flyouts::tray_flyout::TrayFlyoutState;
use gili_taskbar::flyouts::{paint_flyout_view, FlyoutViewState};
use gili_taskbar::model::{NavbarPosition, TaskbarState};
use gili_taskbar::renderer::paint_taskbar_dock;
use gili_taskbar::renderer::window_preview::{
    paint_window_preview_cards, WindowPreviewEntry, WindowPreviewState,
};
use std::path::Path;

fn paint_parity_wallpaper(c: &mut gili_native_gfx::GfxCanvas<'_>, w: f32, h: f32, rich: bool) {
    if rich {
        let rad = (135.0_f32 - 90.0).to_radians();
        let dx = rad.cos();
        let dy = rad.sin();
        let half_len = (w * dx.abs() + h * dy.abs()) * 0.5;
        let cx = w * 0.5;
        let cy = h * 0.5;
        let stops = [
            GradientStop { pos: 0.0, color: RgbaColor::rgb(30, 58, 138) },
            GradientStop { pos: 0.5, color: RgbaColor::rgb(88, 28, 135) },
            GradientStop { pos: 1.0, color: RgbaColor::rgb(15, 118, 110) },
        ];
        c.fill_linear_gradient_rect(
            RectF::new(0.0, 0.0, w, h),
            PointF::new(cx - dx * half_len, cy - dy * half_len),
            PointF::new(cx + dx * half_len, cy + dy * half_len),
            &stops,
        );
    } else {
        c.clear(RgbaColor::rgb(18, 22, 32));
    }
}

fn parity_window_preview_state() -> WindowPreviewState {
    WindowPreviewState {
        app_name: "VS Code".to_string(),
        position: NavbarPosition::Bottom,
        is_light: false,
        language: Language::En,
        hovered_card_idx: None,
        hovered_close_idx: None,
        windows: vec![
            WindowPreviewEntry {
                id: "win-1".into(),
                hwnd: None,
                title: "NavbarDock.tsx — island".into(),
                icon_kind: None,
                icon_bitmap: None,
                thumbnail: None,
                has_live_dwm: false,
                is_minimized: false,
            },
            WindowPreviewEntry {
                id: "win-2".into(),
                hwnd: None,
                title: "gili-taskbar — Cargo.toml".into(),
                icon_kind: None,
                icon_bitmap: None,
                thumbnail: None,
                has_live_dwm: false,
                is_minimized: true,
            },
        ],
    }
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() < 3 {
        eprintln!("Usage: taskbar_parity <target> <out.png>");
        std::process::exit(2);
    }
    let target = args[1].as_str();
    let out_path = Path::new(&args[2]);

    let dev = GfxDevice::new().expect("Failed to initialize GfxDevice");

    if let Some((fw, fh, view)) = match target {
        "taskbar-flyout-start" => Some((600, 640, FlyoutViewState::Start(StartMenuState::parity_fixture()))),
        "taskbar-flyout-search" => Some((740, 700, FlyoutViewState::Search(SearchFlyoutState::parity_fixture()))),
        "taskbar-flyout-quick" => Some((400, 374, FlyoutViewState::QuickSettings(QuickSettingsState::parity_fixture()))),
        "taskbar-flyout-sound" => Some((400, 540, FlyoutViewState::SoundMixer(SoundMixerState::parity_fixture()))),
        "taskbar-flyout-notif-cal" => Some((392, 616, FlyoutViewState::NotificationsCalendar(NotificationsCalendarState::parity_fixture()))),
        "taskbar-flyout-tray" => Some((260, 300, FlyoutViewState::Tray(TrayFlyoutState::parity_fixture()))),
        _ => None,
    } {
        if let Err(err) = render_to_png(
            &dev,
            fw,
            fh,
            |c, lw, lh| {
                paint_parity_wallpaper(c, lw, lh, false);
                let _ = paint_flyout_view(c, RectF::new(0.0, 0.0, lw, lh), &view, FlyoutThemeMode::Solid, false);
            },
            out_path,
        ) {
            eprintln!("Render error: {err}");
            std::process::exit(1);
        }
        println!("Wrote native taskbar flyout snapshot: {}", out_path.display());
        return;
    }

    if target == "taskbar-window-preview" {
        let preview = parity_window_preview_state();
        if let Err(err) = render_to_png(
            &dev,
            520,
            210,
            |c, lw, lh| {
                paint_parity_wallpaper(c, lw, lh, false);
                let _ = paint_window_preview_cards(c, RectF::new(lw * 0.5, 194.0, 0.0, 0.0), lw, &preview);
            },
            out_path,
        ) {
            eprintln!("Render error: {err}");
            std::process::exit(1);
        }
        println!("Wrote native taskbar snapshot: {}", out_path.display());
        return;
    }

    let (w, h, state, rich_bg) = match target {
        "taskbar-floating-solid" => (720, 96, TaskbarState::parity_floating_solid(), false),
        "taskbar-floating-liquid" => (720, 96, TaskbarState::parity_floating_liquid(), true),
        "taskbar-anchored-solid" => (780, 96, TaskbarState::parity_anchored_solid(), false),
        "taskbar-floating-light" => (720, 96, TaskbarState::parity_floating_light(), false),
        "taskbar-vertical-left" => (104, 560, TaskbarState::parity_vertical_left(), false),
        "taskbar-theme-glass" => (720, 96, TaskbarState::parity_theme_glass(), true),
        "taskbar-theme-neon-labels" => (820, 96, TaskbarState::parity_theme_neon_labels(), false),
        "taskbar-theme-ios" => (720, 96, TaskbarState::parity_theme_ios(), false),
        "taskbar-mods-b1-compact" => (780, 96, TaskbarState::parity_mods_b1_compact(), false),
        "taskbar-mods-b1-pills-a" => (900, 96, TaskbarState::parity_mods_b1_pills_a(), false),
        "taskbar-mods-b1-pills-b" => (760, 96, TaskbarState::parity_mods_b1_pills_b(), false),
        "taskbar-mods-b2-sys" => (1080, 96, TaskbarState::parity_mods_b2_sys(), false),
        "taskbar-mods-b2-life" => (1160, 96, TaskbarState::parity_mods_b2_life(), false),
        "taskbar-mods-b2-compact" => (760, 96, TaskbarState::parity_mods_b2_compact(), false),
        other => {
            eprintln!("Unknown taskbar parity target: {other}");
            std::process::exit(2);
        }
    };

    if let Err(err) = render_to_png(
        &dev,
        w,
        h,
        |c, lw, lh| {
            paint_parity_wallpaper(c, lw, lh, rich_bg);
            let _ = paint_taskbar_dock(c, lw, lh, &state, true);
        },
        out_path,
    ) {
        eprintln!("Render error: {err}");
        std::process::exit(1);
    }
    println!("Wrote native taskbar snapshot: {}", out_path.display());
}
