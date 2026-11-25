use gili_core::color::RgbaColor;
use gili_native_gfx::canvas::{GfxCanvas, GradientStop};
use gili_native_gfx::device::GfxDevice;
use gili_native_gfx::geometry::{FontFamilyKind, PointF, RectF, TextAlign, TextStyle, VAlign};
use gili_native_gfx::notch_geometry::NotchPosition;
use gili_native_gfx::snapshot::render_to_png;
use gili_notch::panel_frame::paint_panel_frame;
use gili_notch::surface::paint_notch_surface;
use gili_notch::{
    compute_body_rect, paint_notch, AudioAppSession, BatteryInfo, BrightnessMode,
    ControlCenterTabState, DecodedBitmap, ExpandedTabId, ExpandedTabsState, FocusMode,
    IdleLayoutConfig, IdleRuntimeState, IdleSize, IdleSlotItem, LyricLine, MediaIdleState,
    MediaTabState, NotchFontSize, NotchHitMap, NotchShape, NotchState, NotchSurfaceConfig,
    NotchThemeMode, NotchVariant, NotifAppStat, NotifCenterCard, NotifCenterTabState,
    NotifHudKind, NotifHudState, PanelFrameState, QueueHistoryItem, ShelfTabState,
    VolumeMixerTabState, WeatherInfo,
};
use std::path::Path;

fn make_gradient_artwork(size: u32) -> DecodedBitmap {
    let mut buf = Vec::with_capacity((size * size * 4) as usize);
    for y in 0..size {
        let ty = y as f32 / (size - 1) as f32;
        for x in 0..size {
            let tx = x as f32 / (size - 1) as f32;
            let t = (tx * 0.5 + ty * 0.5).clamp(0.0, 1.0);
            let r = (239.0 * (1.0 - t) + 59.0 * t).round() as u8;
            let g = (68.0 * (1.0 - t) + 130.0 * t).round() as u8;
            let b = (68.0 * (1.0 - t) + 246.0 * t).round() as u8;
            buf.push(b);
            buf.push(g);
            buf.push(r);
            buf.push(255);
        }
    }
    DecodedBitmap { width: size, height: size, bgra_premul: buf }
}

fn load_public_logo(rel_path: &str) -> Option<DecodedBitmap> {
    let manifest_dir = Path::new(env!("CARGO_MANIFEST_DIR"));
    let full = manifest_dir.join("..").join("..").join("..").join("public").join(rel_path);
    let img = image::open(&full).ok()?.to_rgba8();
    let (w, h) = img.dimensions();
    let mut bgra = Vec::with_capacity((w * h * 4) as usize);
    for p in img.pixels() {
        let a = p[3] as u32;
        bgra.push(((p[2] as u32 * a + 127) / 255) as u8);
        bgra.push(((p[1] as u32 * a + 127) / 255) as u8);
        bgra.push(((p[0] as u32 * a + 127) / 255) as u8);
        bgra.push(p[3]);
    }
    Some(DecodedBitmap { width: w, height: h, bgra_premul: bgra })
}

fn paint_backdrop(canvas: &mut GfxCanvas<'_>, w: f32, h: f32, rich: bool) {
    if !rich {
        canvas.clear(RgbaColor::rgb(20, 25, 38));
        return;
    }
    let stops = [
        GradientStop { pos: 0.0, color: RgbaColor::rgb(26, 39, 68) },
        GradientStop { pos: 0.5, color: RgbaColor::rgb(42, 56, 94) },
        GradientStop { pos: 1.0, color: RgbaColor::rgb(24, 34, 60) },
    ];
    canvas.fill_linear_gradient_rect(
        RectF::new(0.0, 0.0, w, h),
        PointF::new(0.0, 0.0),
        PointF::new(0.0, h),
        &stops,
    );
}

fn expanded_tabs_list() -> Vec<ExpandedTabId> {
    vec![
        ExpandedTabId::MediaExpanded,
        ExpandedTabId::QuickControl,
        ExpandedTabId::Todo,
        ExpandedTabId::Pomodoro,
        ExpandedTabId::DropShelf,
        ExpandedTabId::SysMonitor,
        ExpandedTabId::Clipboard,
        ExpandedTabId::MiniNote,
    ]
}

fn base_expanded_frame(tab: ExpandedTabId, title: &str, page_idx: usize, is_music: bool, cam: bool) -> PanelFrameState {
    let tabs = expanded_tabs_list();
    let total = tabs.len();
    PanelFrameState {
        active_tab: tab,
        title: title.into(),
        tabs,
        current_page_index: page_idx,
        has_prev: page_idx > 0,
        has_next: page_idx + 1 < total,
        is_settings_active: false,
        is_notifications_active: false,
        unread_notifications: 3,
        is_music_page: is_music,
        hide_title_bar: false,
        show_page_dots: true,
        nav_hovered: false,
        date_label: "Tue, 24 Nov".into(),
        time_label: "09:41".into(),
        battery: Some(BatteryInfo { percent: 88, is_charging: true }),
        weather: Some(WeatherInfo { temp: "28°C".into(), code: 0, location_name: None }),
        cam_active: cam,
        mic_active: false,
    }
}

fn solid_top_notch() -> NotchSurfaceConfig {
    NotchSurfaceConfig {
        shape: NotchShape::Notch,
        position: NotchPosition::Top,
        theme_mode: NotchThemeMode::Solid,
        is_light: false,
        with_ears: true,
        opacity: 1.0,
        blur: 0.0,
        ..Default::default()
    }
}

fn mock_media_tab(show_lyrics: bool) -> MediaTabState {
    MediaTabState {
        title: "Blinding Lights".into(),
        artist: "The Weeknd".into(),
        source_app: "Spotify".into(),
        is_playing: true,
        position_sec: 84.0,
        duration_sec: 200.0,
        volume_percent: 68,
        show_lyrics,
        lyrics_provider_badge: "Auto: LRCLIB".into(),
        lyrics_offset_sec: 0.0,
        lyrics_lines: vec![
            LyricLine { time_sec: 60.0, text: "I've been tryna call".into() },
            LyricLine { time_sec: 72.0, text: "I've been on my own for long enough".into() },
            LyricLine { time_sec: 84.5, text: "Maybe you can show me how to love".into() },
            LyricLine { time_sec: 96.0, text: "I'm going through withdrawals".into() },
        ],
        active_lyric_index: Some(1),
        artwork: Some(make_gradient_artwork(64)),
        source_logo: load_public_logo("logo/spotify.png"),
        eq_levels: [0.55, 1.0, 0.72, 0.86],
        queue_history: vec![
            QueueHistoryItem { title: "Save Your Tears".into(), artist: "The Weeknd".into(), artwork: None },
            QueueHistoryItem { title: "Starboy".into(), artist: "The Weeknd".into(), artwork: None },
        ],
    }
}

fn build_scene(target: &str) -> (u32, u32, bool, f32, f32, NotchState) {
    match target {
        "notch-idle-solid" => (
            320, 72, false, 196.0, 32.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Idle,
                idle: IdleRuntimeState {
                    layout: IdleLayoutConfig {
                        left: IdleSlotItem::Battery,
                        center: IdleSlotItem::Clock,
                        right: IdleSlotItem::Date,
                    },
                    size: IdleSize::Default,
                    font_size: NotchFontSize::Default,
                    battery: Some(BatteryInfo { percent: 84, is_charging: true }),
                    clock_text: "09:41 AM".into(),
                    date_text: "24 Nov".into(),
                    cam_active: true,
                    ..Default::default()
                },
                ..Default::default()
            },
        ),
        "notch-idle-island-glass" => (
            360, 88, true, 232.0, 32.0,
            NotchState {
                surface: NotchSurfaceConfig {
                    shape: NotchShape::Island,
                    position: NotchPosition::Top,
                    theme_mode: NotchThemeMode::Glass,
                    is_light: false,
                    with_ears: false,
                    opacity: 0.78,
                    blur: 68.0,
                    island_top_offset: 14.0,
                    ..Default::default()
                },
                variant: NotchVariant::Idle,
                idle: IdleRuntimeState {
                    layout: IdleLayoutConfig {
                        left: IdleSlotItem::Weather,
                        center: IdleSlotItem::Clock,
                        right: IdleSlotItem::Cpu,
                    },
                    size: IdleSize::Default,
                    weather: Some(WeatherInfo { temp: "28°C".into(), code: 0, location_name: None }),
                    clock_text: "09:41 AM".into(),
                    cpu_usage: 24.0,
                    cam_active: true,
                    mic_active: true,
                    ..Default::default()
                },
                ..Default::default()
            },
        ),
        "notch-idle-media" => (
            380, 96, false, 264.0, 48.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Media,
                media: MediaIdleState {
                    title: "Blinding Lights".into(),
                    artist: "The Weeknd".into(),
                    is_playing: true,
                    is_video: false,
                    artwork: Some(make_gradient_artwork(64)),
                    eq_levels: [0.55, 1.0, 0.72, 0.86],
                },
                ..Default::default()
            },
        ),
        "notch-hud-volume" => (
            340, 96, true, 250.0, 48.0,
            NotchState {
                surface: NotchSurfaceConfig {
                    shape: NotchShape::Island,
                    position: NotchPosition::Top,
                    theme_mode: NotchThemeMode::Glass,
                    is_light: false,
                    with_ears: false,
                    opacity: 0.78,
                    blur: 68.0,
                    island_top_offset: 14.0,
                    ..Default::default()
                },
                variant: NotchVariant::NotifHud,
                notif: NotifHudState {
                    kind: NotifHudKind::Volume,
                    title: "Volume".into(),
                    body: "72%".into(),
                    percent: Some(72),
                    ..Default::default()
                },
                ..Default::default()
            },
        ),
        "notch-hud-notif" => (
            460, 136, false, 372.0, 88.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::NotifCard,
                notif: NotifHudState {
                    kind: NotifHudKind::Message,
                    app_name: "Slack".into(),
                    title: "Slack".into(),
                    subtitle: "Slack · Design Team".into(),
                    headline: "New mockup uploaded for Gili Native".into(),
                    secondary_text: "Ready for 1:1 visual parity verification.".into(),
                    time_label: "just now".into(),
                    progress_ratio: 1.0,
                    ..Default::default()
                },
                ..Default::default()
            },
        ),
        "notch-expanded-frame" => (
            740, 332, false, 680.0, 292.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Expanded,
                frame: base_expanded_frame(ExpandedTabId::QuickControl, "Control Center", 1, false, true),
                ..Default::default()
            },
        ),
        "notch-tab-media" => (
            740, 332, false, 680.0, 292.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Expanded,
                frame: base_expanded_frame(ExpandedTabId::MediaExpanded, "Now Playing", 0, true, false),
                tabs: ExpandedTabsState {
                    media: mock_media_tab(false),
                    ..Default::default()
                },
                ..Default::default()
            },
        ),
        "notch-tab-lyrics" => (
            740, 332, false, 680.0, 292.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Expanded,
                frame: base_expanded_frame(ExpandedTabId::MediaExpanded, "Now Playing", 0, true, false),
                tabs: ExpandedTabsState {
                    media: mock_media_tab(true),
                    ..Default::default()
                },
                ..Default::default()
            },
        ),
        "notch-tab-control" => (
            740, 332, false, 680.0, 292.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Expanded,
                frame: base_expanded_frame(ExpandedTabId::QuickControl, "Control Center", 1, false, false),
                tabs: ExpandedTabsState {
                    control_center: ControlCenterTabState {
                        wifi_connected: true,
                        wifi_name: "HomeFiber 5G".into(),
                        network_ping: Some(18),
                        bt_connected: true,
                        bt_name: "AirPods Pro".into(),
                        bt_battery: Some("85%".into()),
                        hotspot_on: false,
                        focus_mode: FocusMode::Normal,
                        focus_label: "Normal".into(),
                        stashed_files_count: 2,
                        brightness_percent: 78,
                        brightness_mode: BrightnessMode::Manual,
                        volume_percent: 64,
                    },
                    ..Default::default()
                },
                ..Default::default()
            },
        ),
        "notch-tab-mixer" => (
            740, 332, false, 680.0, 292.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Expanded,
                frame: base_expanded_frame(ExpandedTabId::VolumeMixer, "Volume Mixer", 6, false, false),
                tabs: ExpandedTabsState {
                    volume_mixer: VolumeMixerTabState {
                        master_volume: 68,
                        output_device_name: "Speakers (Realtek Audio)".into(),
                        sessions: vec![
                            AudioAppSession {
                                name: "Spotify".into(),
                                volume_percent: 82,
                                muted: false,
                                badge_color: RgbaColor::rgb(29, 185, 84),
                                icon_bitmap: load_public_logo("logo/spotify.png"),
                            },
                            AudioAppSession {
                                name: "Discord".into(),
                                volume_percent: 55,
                                muted: false,
                                badge_color: RgbaColor::rgb(88, 101, 242),
                                icon_bitmap: load_public_logo("logo/discord.webp"),
                            },
                        ],
                    },
                    ..Default::default()
                },
                ..Default::default()
            },
        ),
        "notch-tab-todo" => (
            740, 332, false, 680.0, 292.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Expanded,
                frame: base_expanded_frame(ExpandedTabId::Todo, "Tasks", 2, false, false),
                ..Default::default()
            },
        ),
        "notch-tab-note" => (
            740, 332, false, 680.0, 292.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Expanded,
                frame: base_expanded_frame(ExpandedTabId::MiniNote, "Mini Note", 7, false, false),
                ..Default::default()
            },
        ),
        "notch-tab-pomodoro" => (
            740, 332, false, 680.0, 292.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Expanded,
                frame: base_expanded_frame(ExpandedTabId::Pomodoro, "Pomodoro", 3, false, false),
                ..Default::default()
            },
        ),
        "notch-tab-sysmon" => (
            740, 332, false, 680.0, 292.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Expanded,
                frame: base_expanded_frame(ExpandedTabId::SysMonitor, "System Monitor", 5, false, false),
                ..Default::default()
            },
        ),
        "notch-tab-water" => (
            740, 332, false, 680.0, 292.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Expanded,
                frame: base_expanded_frame(ExpandedTabId::WaterReminder, "Water Reminder", 4, false, false),
                ..Default::default()
            },
        ),
        "notch-tab-prayer" => {
            let mut frame = base_expanded_frame(ExpandedTabId::PrayerReminder, "Prayer", 4, false, false);
            frame.hide_title_bar = true;
            (
                740, 332, false, 680.0, 292.0,
                NotchState {
                    surface: solid_top_notch(),
                    variant: NotchVariant::Expanded,
                    frame,
                    ..Default::default()
                },
            )
        }
        "notch-tab-shelf" => {
            let mut shelf = ShelfTabState::default();
            if let Some(img_card) = shelf.files.get_mut(1) {
                img_card.thumbnail = Some(make_gradient_artwork(64));
            }
            (
                740, 332, false, 680.0, 292.0,
                NotchState {
                    surface: solid_top_notch(),
                    variant: NotchVariant::Expanded,
                    frame: base_expanded_frame(ExpandedTabId::DropShelf, "Drop Shelf", 4, false, false),
                    tabs: ExpandedTabsState { shelf, ..Default::default() },
                    ..Default::default()
                },
            )
        }
        "notch-tab-clipboard" => (
            740, 332, false, 680.0, 292.0,
            NotchState {
                surface: solid_top_notch(),
                variant: NotchVariant::Expanded,
                frame: base_expanded_frame(ExpandedTabId::Clipboard, "Clipboard", 6, false, false),
                ..Default::default()
            },
        ),
        "notch-tab-notif" => {
            let mut frame = base_expanded_frame(ExpandedTabId::NotifCenter, "Notifications", 1, false, false);
            frame.is_notifications_active = true;
            let chrome_logo = load_public_logo("logo/chrome.png");
            let discord_logo = load_public_logo("logo/discord.webp");
            let sys_logo = load_public_logo("gili-icons/app-icon/png/gili-app-icon-64.png");
            let notif_center = NotifCenterTabState {
                total_count: 3,
                unread_count: 2,
                dnd_active: false,
                items: vec![
                    NotifCenterCard {
                        app_name: "Chrome".into(),
                        title: "Chrome · Design Team".into(),
                        body: "New mockup uploaded for Gili Native verification.".into(),
                        time_label: "09:38".into(),
                        read: false,
                        badge_bg: RgbaColor::new(66, 133, 244, 0.15),
                        badge_fg: RgbaColor::rgb(66, 133, 244),
                        logo: chrome_logo.clone(),
                    },
                    NotifCenterCard {
                        app_name: "Discord".into(),
                        title: "Discord".into(),
                        body: "@faiz build passed on feat/native-migration".into(),
                        time_label: "09:15".into(),
                        read: false,
                        badge_bg: RgbaColor::new(88, 101, 242, 0.15),
                        badge_fg: RgbaColor::rgb(88, 101, 242),
                        logo: discord_logo.clone(),
                    },
                    NotifCenterCard {
                        app_name: "System".into(),
                        title: "System".into(),
                        body: "Battery reached 88% while charging.".into(),
                        time_label: "08:40".into(),
                        read: true,
                        badge_bg: RgbaColor::new(56, 130, 246, 0.15),
                        badge_fg: RgbaColor::rgb(56, 130, 246),
                        logo: sys_logo.clone(),
                    },
                ],
                per_app: vec![
                    NotifAppStat {
                        app_name: "Chrome".into(),
                        count: 1,
                        badge_bg: RgbaColor::new(66, 133, 244, 0.15),
                        badge_fg: RgbaColor::rgb(66, 133, 244),
                        logo: chrome_logo,
                    },
                    NotifAppStat {
                        app_name: "Discord".into(),
                        count: 1,
                        badge_bg: RgbaColor::new(88, 101, 242, 0.15),
                        badge_fg: RgbaColor::rgb(88, 101, 242),
                        logo: discord_logo,
                    },
                    NotifAppStat {
                        app_name: "System".into(),
                        count: 1,
                        badge_bg: RgbaColor::new(56, 130, 246, 0.15),
                        badge_fg: RgbaColor::rgb(56, 130, 246),
                        logo: sys_logo,
                    },
                ],
            };
            (
                740, 416, false, 680.0, 376.0,
                NotchState {
                    surface: solid_top_notch(),
                    variant: NotchVariant::Expanded,
                    frame,
                    tabs: ExpandedTabsState { notif_center, ..Default::default() },
                    ..Default::default()
                },
            )
        }
        "notch-tab-aichat" => {
            let mut frame = base_expanded_frame(ExpandedTabId::AiChat, "AI Chat", 3, false, false);
            frame.hide_title_bar = true;
            (
                740, 470, false, 680.0, 430.0,
                NotchState {
                    surface: solid_top_notch(),
                    variant: NotchVariant::Expanded,
                    frame,
                    ..Default::default()
                },
            )
        }
        other => panic!("Unknown notch parity target: {other}"),
    }
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() < 3 {
        eprintln!("Usage: notch_parity <target> <output.png>");
        std::process::exit(1);
    }
    let target = &args[1];
    let out_path = Path::new(&args[2]);
    let (w, h, rich_bg, body_w, body_h, state) = build_scene(target);

    let gfx = GfxDevice::new().expect("init Direct2D device");
    render_to_png(
        &gfx,
        w,
        h,
        |canvas, wf, hf| {
            paint_backdrop(canvas, wf, hf, rich_bg);
            let body_rect = compute_body_rect(wf, hf, body_w, body_h, &state);

            if target == "notch-expanded-frame" {
                let _ = paint_notch_surface(canvas, body_rect, &state.surface, true);
                let mut hm = NotchHitMap::default();
                let content = paint_panel_frame(
                    canvas,
                    body_rect,
                    &state.frame,
                    state.surface.theme_mode,
                    state.surface.is_light,
                    &mut hm,
                );
                let card = RectF::new(content.x + 24.0, content.y + 8.0, content.w - 48.0, content.h - 16.0);
                canvas.fill_rounded_rect(card, 16.0, RgbaColor::rgb(20, 20, 26));
                canvas.stroke_rounded_rect(card.inset(0.5, 0.5), 15.5, RgbaColor::new(255, 255, 255, 0.08), 1.0);
                let style = TextStyle {
                    family: FontFamilyKind::Sans,
                    size: 13.0,
                    weight: 500,
                    color: RgbaColor::rgb(161, 161, 170),
                    align: TextAlign::Center,
                    valign: VAlign::Center,
                    tabular_nums: false,
                    tracking_em: 0.0,
                    no_wrap: true,
                };
                canvas.draw_text(card, "Tab Content Area", style);
            } else {
                let _ = paint_notch(canvas, body_rect, &state);
            }
        },
        out_path,
    )
    .expect("render notch parity png");
}
