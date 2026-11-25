pub mod host;
pub mod icons;
pub mod model;
pub mod popovers;
pub mod system;
pub mod theme;

pub use host::{FlyoutPlacement, NativeFlyoutEvent, NativeFlyoutHost};
pub use model::{
    decode_icon_base64, FlyoutAction, FlyoutBitmap, FlyoutHitMap, FlyoutUiRuntime, FlyoutViewState,
    ModulePopoverId, ModuleViewMode,
};
pub use popovers::ModulePopoverState;
pub use theme::{FlyoutPalette, FlyoutThemeMode};

#[cfg(test)]
mod tests {
    use super::*;
    use crate::host::controller::FlyoutController;
    use crate::model::SliderTarget;
    use crate::popovers::helpers::{convert_unit_value, evaluate_calc_expression};
    use crate::popovers::ModulePopoverData;
    use crate::system::notifications_cal::{FlyoutNotificationItem, NotificationsCalendarState};
    use crate::system::paint_flyout_view;
    use crate::system::quick_settings::QuickSettingsState;
    use crate::system::search::SearchFlyoutState;
    use crate::system::sound_mixer::SoundMixerState;
    use crate::system::start_menu::StartMenuState;
    use crate::system::tray_flyout::TrayFlyoutState;
    use gili_core::i18n::Language;
    use gili_native_gfx::{render_to_png, GfxDevice, RectF};

    #[test]
    fn all_40_module_popovers_resolve_aliases_dimensions_and_titles() {
        assert_eq!(ModulePopoverId::ALL.len(), 40);
        for &id in &ModulePopoverId::ALL {
            let canon = id.canonical_id();
            assert_eq!(ModulePopoverId::from_id(canon), Some(id));
            assert_eq!(ModulePopoverId::from_id(&format!("module:{canon}")), Some(id));
            let (w, h) = id.dimensions();
            assert!(w >= 240.0 && h >= 140.0, "invalid dims for {canon}: {w}x{h}");
            assert!(!id.default_title(Language::En).is_empty());
            assert!(!id.default_title(Language::Id).is_empty());
        }
        assert_eq!(
            ModulePopoverId::from_id("privasi_kamera_mik"),
            Some(ModulePopoverId::PrivasiKameraMic)
        );
        assert_eq!(ModulePopoverId::from_id("unknown_module_xyz"), None);
    }

    #[test]
    fn calculator_and_unit_converter_math_is_accurate() {
        assert_eq!(evaluate_calc_expression("2 + 3 * 4"), Some(14.0));
        assert_eq!(evaluate_calc_expression("(2 + 3) * 4"), Some(20.0));
        assert_eq!(evaluate_calc_expression("15% of 200"), Some(30.0));
        assert_eq!(evaluate_calc_expression("20% dari 500"), Some(100.0));
        assert_eq!(evaluate_calc_expression("10 / 0"), None);

        let f0 = convert_unit_value("temp", 0.0, "C", "F");
        assert!((f0 - 32.0).abs() < 1e-4);
        let f100 = convert_unit_value("temp", 100.0, "C", "F");
        assert!((f100 - 212.0).abs() < 1e-4);
        let km = convert_unit_value("length", 1000.0, "m", "km");
        assert!((km - 1.0).abs() < 1e-4);
        let kg = convert_unit_value("weight", 1000.0, "g", "kg");
        assert!((kg - 1.0).abs() < 1e-4);
        assert!(convert_unit_value("currency", 1.0, "USD", "IDR") > 1000.0);
    }

    #[test]
    fn controller_enforces_two_step_confirmations_and_slider_capture() {
        let mut ctrl = FlyoutController::default();
        let mut ui = FlyoutUiRuntime::default();

        // 1. Two-step Restart confirmation
        let mut start_view = FlyoutViewState::Start(StartMenuState::default());
        let mut hits = FlyoutHitMap::default();
        let btn = RectF::new(10.0, 10.0, 80.0, 28.0);
        hits.push(btn, FlyoutAction::PowerAction("restart".into()));

        let first = ctrl.handle_left_down(20.0, 20.0, &hits, &mut start_view, &mut ui);
        assert!(first.dirty);
        assert!(first.emit.is_none());
        assert_eq!(ui.confirm_power_action.as_deref(), Some("restart"));

        let second = ctrl.handle_left_down(20.0, 20.0, &hits, &mut start_view, &mut ui);
        assert_eq!(second.emit, Some(FlyoutAction::PowerAction("restart".into())));
        assert!(ui.confirm_power_action.is_none());

        // 2. Two-step Clear All notifications confirmation
        let mut nc = NotificationsCalendarState::default();
        nc.notifications.push(FlyoutNotificationItem {
            id: "n1".into(),
            app_name: "Mail".into(),
            aumid: None,
            time_label: "1m".into(),
            title: "Hello".into(),
            body: "Test".into(),
            icon_bitmap: None,
        });
        let mut nc_view = FlyoutViewState::NotificationsCalendar(nc);
        let mut nc_hits = FlyoutHitMap::default();
        nc_hits.push(btn, FlyoutAction::ClearAllNotifications);

        let c1 = ctrl.handle_left_down(20.0, 20.0, &nc_hits, &mut nc_view, &mut ui);
        assert!(c1.emit.is_none());
        assert!(ui.confirm_clear_notifs);
        let c2 = ctrl.handle_left_down(20.0, 20.0, &nc_hits, &mut nc_view, &mut ui);
        assert_eq!(c2.emit, Some(FlyoutAction::ClearAllNotifications));
        if let FlyoutViewState::NotificationsCalendar(st) = &nc_view {
            assert!(st.notifications.is_empty());
        }

        // 3. Slider drag capture + release
        let mut qs_view = FlyoutViewState::QuickSettings(QuickSettingsState::default());
        let mut s_hits = FlyoutHitMap::default();
        let track = RectF::new(100.0, 50.0, 200.0, 24.0);
        s_hits.push_slider(track, FlyoutAction::VolumeSet(0), SliderTarget::MasterVolume);

        let down = ctrl.handle_left_down(200.0, 60.0, &s_hits, &mut qs_view, &mut ui);
        assert!(down.capture_mouse);
        assert_eq!(down.emit, Some(FlyoutAction::VolumeSet(50)));

        let drag = ctrl.handle_mouse_move(250.0, 60.0, &s_hits, &mut qs_view, &mut ui);
        assert_eq!(drag.emit, Some(FlyoutAction::VolumeSet(75)));

        let up = ctrl.handle_left_up();
        assert!(up.release_capture);
    }

    #[test]
    fn controller_handles_typeahead_search_nav_scroll_and_popover_enter() {
        let mut ctrl = FlyoutController::default();
        let mut ui = FlyoutUiRuntime::default();

        // Start -> Search typeahead
        let mut start = FlyoutViewState::Start(StartMenuState::default());
        let ta = ctrl.handle_char('d', &mut start, &mut ui);
        assert_eq!(ta.emit, Some(FlyoutAction::SwitchTarget("search:d".into())));

        // Search typing + Up/Down + Enter
        let mut search = FlyoutViewState::Search(SearchFlyoutState::default());
        ui.active_input_id = Some("search:query".into());
        for ch in "display".chars() {
            let r = ctrl.handle_char(ch, &mut search, &mut ui);
            assert!(r.dirty);
        }
        let empty_hits = FlyoutHitMap::default();
        let enter = ctrl.handle_keydown(0x0D, &empty_hits, &mut search, &mut ui);
        assert!(matches!(enter.emit, Some(FlyoutAction::SystemTarget(_))));

        // Wheel scroll clamping + hover leave
        let mut hits = FlyoutHitMap::default();
        hits.max_scroll_y = 120.0;
        assert!(ctrl.handle_wheel(-120, &hits, &mut ui));
        assert!(ui.scroll_y > 0.0 && ui.scroll_y <= 120.0);
        ui.hovered_key = Some("chip".into());
        assert!(ctrl.handle_mouse_leave(&mut ui));
        assert!(ui.hovered_key.is_none());

        // Popover Enter mutates real view state (To-Do item added)
        let mut todo_view = FlyoutViewState::ModulePopover(ModulePopoverState::default_for(
            ModulePopoverId::ToDoFokus,
            ModuleViewMode::Compact,
            Language::En,
        ));
        let before_count = match &todo_view {
            FlyoutViewState::ModulePopover(p) => match &p.data {
                ModulePopoverData::Todo { items, .. } => items.len(),
                _ => 0,
            },
            _ => 0,
        };
        ui.active_input_id = Some("todo:input".into());
        for ch in "Ship native flyouts".chars() {
            let _ = ctrl.handle_char(ch, &mut todo_view, &mut ui);
        }
        let sub = ctrl.handle_keydown(0x0D, &hits, &mut todo_view, &mut ui);
        assert!(sub.dirty);
        let after_count = match &todo_view {
            FlyoutViewState::ModulePopover(p) => match &p.data {
                ModulePopoverData::Todo { items, .. } => items.len(),
                _ => 0,
            },
            _ => 0,
        };
        assert_eq!(after_count, before_count + 1);
    }

    #[test]
    fn direct2d_smoke_render_all_6_system_flyouts_and_all_40_popovers() {
        let dev = GfxDevice::new().expect("GfxDevice init");
        let ui = FlyoutUiRuntime::default();
        let tmp_png = std::env::temp_dir().join("gili_flyouts_smoke_test.png");

        let system_views: Vec<(FlyoutViewState, u32, u32)> = vec![
            (FlyoutViewState::Start(StartMenuState::default()), 600, 640),
            (FlyoutViewState::Search(SearchFlyoutState::default()), 740, 700),
            (FlyoutViewState::QuickSettings(QuickSettingsState::default()), 400, 548),
            (FlyoutViewState::SoundMixer(SoundMixerState::default()), 400, 540),
            (
                FlyoutViewState::NotificationsCalendar(NotificationsCalendarState::default()),
                392,
                616,
            ),
            (FlyoutViewState::Tray(TrayFlyoutState::default()), 260, 300),
        ];

        for (view, w, h) in &system_views {
            for &(mode, is_light) in &[
                (FlyoutThemeMode::Solid, false),
                (FlyoutThemeMode::Liquid, true),
            ] {
                let mut hit_count = 0usize;
                render_to_png(
                    &dev,
                    *w,
                    *h,
                    |canvas, lw, lh| {
                        let hits = paint_flyout_view(
                            canvas,
                            RectF::new(0.0, 0.0, lw, lh),
                            view,
                            mode,
                            is_light,
                            &ui,
                        );
                        hit_count = hits.items.len();
                    },
                    &tmp_png,
                )
                .expect("system flyout smoke render failed");
                assert!(hit_count > 0, "system flyout produced zero hitboxes");
            }
        }

        for &mod_id in &ModulePopoverId::ALL {
            let (fw, fh) = mod_id.dimensions();
            let view = FlyoutViewState::ModulePopover(ModulePopoverState::default_for(
                mod_id,
                ModuleViewMode::Compact,
                Language::Id,
            ));
            let mut hit_count = 0usize;
            render_to_png(
                &dev,
                fw.round() as u32,
                fh.round() as u32,
                |canvas, lw, lh| {
                    let hits = paint_flyout_view(
                        canvas,
                        RectF::new(0.0, 0.0, lw, lh),
                        &view,
                        FlyoutThemeMode::Solid,
                        false,
                        &ui,
                    );
                    hit_count = hits.items.len();
                },
                &tmp_png,
            )
            .unwrap_or_else(|e| panic!("popover {:?} failed render: {e}", mod_id));
            assert!(
                hit_count >= 2,
                "popover {:?} should at least have Icon/Pill view switcher hitboxes",
                mod_id
            );
        }

        let _ = std::fs::remove_file(&tmp_png);
    }

    #[test]
    fn batch1_scroll_lockout_recovery_and_transparent_corner_clear() {
        let ctrl = FlyoutController::default();
        let mut ui = FlyoutUiRuntime::default();
        let mut hits = FlyoutHitMap::default();

        // F07: scrolled list shrinks to max_scroll_y == 0 -> wheel snaps scroll_y back to 0.0
        ui.scroll_y = 240.0;
        hits.max_scroll_y = 0.0;
        assert!(ctrl.handle_wheel(120, &hits, &mut ui));
        assert_eq!(ui.scroll_y, 0.0);
        assert!(!ctrl.handle_wheel(120, &hits, &mut ui));

        // F07: Search typing & backspace reset scroll_y
        let mut search = FlyoutViewState::Search(SearchFlyoutState::default());
        ui.active_input_id = Some("search:query".into());
        ui.scroll_y = 320.0;
        let _ = ctrl.handle_char('a', &mut search, &mut ui);
        assert_eq!(ui.scroll_y, 0.0);
        ui.scroll_y = 180.0;
        let _ = ctrl.handle_char('\x08', &mut search, &mut ui);
        assert_eq!(ui.scroll_y, 0.0);

        // F01: paint_flyout_view clears corners to transparent (alpha == 0 at outer corner)
        let dev = GfxDevice::new().expect("GfxDevice init");
        let tmp_png = std::env::temp_dir().join("gili_flyouts_clear_test.png");
        let view = FlyoutViewState::ModulePopover(ModulePopoverState::default_for(
            ModulePopoverId::Pomodoro,
            ModuleViewMode::Compact,
            Language::En,
        ));
        render_to_png(
            &dev,
            264,
            260,
            |canvas, lw, lh| {
                // Pre-fill opaque red to simulate stale FLIP_SEQUENTIAL backbuffer frame
                canvas.fill_rect(RectF::new(0.0, 0.0, lw, lh), gili_core::color::RgbaColor::rgb(255, 0, 0));
                let _ = paint_flyout_view(
                    canvas,
                    RectF::new(0.0, 0.0, lw, lh),
                    &view,
                    FlyoutThemeMode::Liquid,
                    false,
                    &ui,
                );
            },
            &tmp_png,
        )
        .expect("clear test render");
        let img = image::open(&tmp_png).expect("read png").to_rgba8();
        assert_eq!(
            img.get_pixel(0, 0).0[3],
            0,
            "outer rounded corner must be cleared to transparent"
        );
        let _ = std::fs::remove_file(&tmp_png);
    }

    #[test]
    fn batch2_wifi_password_power_blocker_slider_dedupe_and_search_encoding() {
        use crate::system::quick_settings::WifiNetworkItem;
        use crate::system::search::percent_encode_query_component;

        let mut ctrl = FlyoutController::default();
        let mut ui = FlyoutUiRuntime::default();

        // F09: Clicking secured unsaved Wi-Fi opens password prompt; Enter emits ConnectWifiPassword
        let mut qs = QuickSettingsState::default();
        qs.submenu = crate::system::quick_settings::QuickSubmenu::Wifi;
        qs.wifi_networks.push(WifiNetworkItem {
            ssid: "Office5G".into(),
            signal_pct: 90,
            secured: true,
            is_saved: false,
            connected: false,
        });
        let mut qs_view = FlyoutViewState::QuickSettings(qs);
        let mut hits = FlyoutHitMap::default();
        let row = RectF::new(10.0, 40.0, 300.0, 40.0);
        hits.push(row, FlyoutAction::ConnectWifi("Office5G".into()));

        let click = ctrl.handle_left_down(20.0, 50.0, &hits, &mut qs_view, &mut ui);
        assert!(click.dirty);
        assert!(click.emit.is_none());
        assert_eq!(ui.active_input_id.as_deref(), Some("qs:wifi_pw"));
        for ch in "s3cr3t!".chars() {
            let _ = ctrl.handle_char(ch, &mut qs_view, &mut ui);
        }
        let empty_hits = FlyoutHitMap::default();
        let submit = ctrl.handle_keydown(0x0D, &empty_hits, &mut qs_view, &mut ui);
        assert_eq!(
            submit.emit,
            Some(FlyoutAction::ConnectWifiPassword {
                ssid: "Office5G".into(),
                password: "s3cr3t!".into(),
            })
        );

        // F11 + R15: Clicking inside power menu padding does nothing; clicking app underneath closes power menu without launching
        let mut start = StartMenuState::default();
        start.show_power_menu = true;
        let mut start_view = FlyoutViewState::Start(start);
        let mut start_hits = FlyoutHitMap::default();
        start_hits.push(
            RectF::new(10.0, 10.0, 200.0, 200.0),
            FlyoutAction::OpenRecentFile("should_not_open.txt".into()),
        );
        start_hits.push(RectF::new(50.0, 50.0, 100.0, 100.0), FlyoutAction::Consume);
        let blocked = ctrl.handle_left_down(60.0, 60.0, &start_hits, &mut start_view, &mut ui);
        assert!(blocked.emit.is_none());
        if let FlyoutViewState::Start(s) = &start_view {
            assert!(s.show_power_menu);
        }
        let dismiss_over_file = ctrl.handle_left_down(20.0, 20.0, &start_hits, &mut start_view, &mut ui);
        assert!(dismiss_over_file.dirty);
        assert!(dismiss_over_file.emit.is_none());
        if let FlyoutViewState::Start(s) = &start_view {
            assert!(!s.show_power_menu);
        }

        // F12: Slider drag within same pct does not spam duplicate VolumeSet
        let mut s_hits = FlyoutHitMap::default();
        s_hits.push_slider(
            RectF::new(0.0, 0.0, 1000.0, 20.0),
            FlyoutAction::VolumeSet(0),
            SliderTarget::MasterVolume,
        );
        let d0 = ctrl.handle_left_down(500.0, 10.0, &s_hits, &mut qs_view, &mut ui);
        assert_eq!(d0.emit, Some(FlyoutAction::VolumeSet(50)));
        let same = ctrl.handle_mouse_move(501.0, 10.0, &s_hits, &mut qs_view, &mut ui);
        assert!(same.emit.is_none());
        let moved = ctrl.handle_mouse_move(520.0, 10.0, &s_hits, &mut qs_view, &mut ui);
        assert_eq!(moved.emit, Some(FlyoutAction::VolumeSet(52)));
        let _ = ctrl.handle_left_up();

        // F15: Overview ignores Enter + percent encoding handles +, #, &, %
        let mut search_view = FlyoutViewState::Search(SearchFlyoutState::default());
        let ov_enter = ctrl.handle_keydown(0x0D, &empty_hits, &mut search_view, &mut ui);
        assert!(ov_enter.emit.is_none());
        assert_eq!(
            percent_encode_query_component("C++ & C# 100%"),
            "C%2B%2B+%26+C%23+100%25"
        );
    }

    #[test]
    fn batch3_unique_ids_calculator_focus_and_narrow_slider_guards() {
        use crate::popovers::helpers::format_calc_number;
        use crate::popovers::TodoEntry;
        use crate::theme::paint_slider_bar;

        let mut ctrl = FlyoutController::default();
        let mut ui = FlyoutUiRuntime::default();

        // F19: Deleting first item then adding another never collides with remaining IDs
        let mut todo_view = FlyoutViewState::ModulePopover(ModulePopoverState {
            module_id: ModulePopoverId::ToDoFokus,
            custom_title: None,
            view_mode: ModuleViewMode::Compact,
            language: Language::En,
            data: ModulePopoverData::Todo {
                items: vec![
                    TodoEntry { id: "td1".into(), text: "First".into(), completed: false },
                    TodoEntry { id: "td2".into(), text: "Second".into(), completed: false },
                ],
                input_text: "Third".into(),
            },
        });
        let mut hits = FlyoutHitMap::default();
        let del_r = RectF::new(0.0, 0.0, 40.0, 20.0);
        let add_r = RectF::new(50.0, 0.0, 40.0, 20.0);
        hits.push(
            del_r,
            FlyoutAction::PopoverAction {
                module_id: ModulePopoverId::ToDoFokus,
                action: "del:td1".into(),
            },
        );
        hits.push(
            add_r,
            FlyoutAction::PopoverAction {
                module_id: ModulePopoverId::ToDoFokus,
                action: "add".into(),
            },
        );
        let _ = ctrl.handle_left_down(10.0, 10.0, &hits, &mut todo_view, &mut ui);
        let _ = ctrl.handle_left_down(60.0, 10.0, &hits, &mut todo_view, &mut ui);
        if let FlyoutViewState::ModulePopover(p) = &todo_view {
            if let ModulePopoverData::Todo { items, .. } = &p.data {
                assert_eq!(items.len(), 2);
                assert_ne!(items[0].id, items[1].id);
            }
        }

        // F21: Enter on Countdown / HabitStreak inputs emits save
        let mut cd_view = FlyoutViewState::ModulePopover(ModulePopoverState::default_for(
            ModulePopoverId::HitungMundur,
            ModuleViewMode::Compact,
            Language::En,
        ));
        ui.active_input_id = Some("cd:date".into());
        let cd_enter = ctrl.handle_keydown(0x0D, &hits, &mut cd_view, &mut ui);
        assert_eq!(
            cd_enter.emit,
            Some(FlyoutAction::PopoverAction {
                module_id: ModulePopoverId::HitungMundur,
                action: "save".into(),
            })
        );

        // R17: Blurring cd:date by clicking empty popover background also emits save
        ui.active_input_id = Some("cd:date".into());
        let empty_hits = FlyoutHitMap::default();
        let cd_blur = ctrl.handle_left_down(5.0, 5.0, &empty_hits, &mut cd_view, &mut ui);
        assert_eq!(
            cd_blur.emit,
            Some(FlyoutAction::PopoverAction {
                module_id: ModulePopoverId::HitungMundur,
                action: "save".into(),
            })
        );

        // R01: AdjustFocusMinutes emits action to bridge so FOCUS_SESSION stays in sync
        let mut nc_view = FlyoutViewState::NotificationsCalendar(NotificationsCalendarState::default());
        let mut nc_hits = FlyoutHitMap::default();
        nc_hits.push(RectF::new(0.0, 0.0, 30.0, 30.0), FlyoutAction::AdjustFocusMinutes(15));
        let adj = ctrl.handle_left_down(10.0, 10.0, &nc_hits, &mut nc_view, &mut ui);
        assert_eq!(adj.emit, Some(FlyoutAction::AdjustFocusMinutes(15)));

        // R10: CloseSubmenu clears qs:wifi_pw so Escape closes QuickSettings instead of being swallowed
        let mut qs = QuickSettingsState::default();
        qs.submenu = crate::system::quick_settings::QuickSubmenu::Wifi;
        qs.wifi_password_ssid = Some("CorpWiFi".into());
        qs.wifi_password_input = "abc".into();
        let mut qs_v = FlyoutViewState::QuickSettings(qs);
        ui.active_input_id = Some("qs:wifi_pw".into());
        let mut back_hits = FlyoutHitMap::default();
        back_hits.push(RectF::new(0.0, 0.0, 28.0, 28.0), FlyoutAction::CloseSubmenu);
        let _ = ctrl.handle_left_down(10.0, 10.0, &back_hits, &mut qs_v, &mut ui);
        assert!(ui.active_input_id.is_none());
        let esc = ctrl.handle_keydown(0x1B, &empty_hits, &mut qs_v, &mut ui);
        assert!(esc.close_window);

        // R14: Search VK_DOWN respects real viewport_h and clamps to max_scroll_y
        let mut sr = SearchFlyoutState::default();
        sr.active_tab = crate::system::search::SearchTab::Apps;
        for i in 0..15 {
            sr.all_apps.push(crate::system::start_menu::FlyoutAppEntry {
                id: format!("app{i}"),
                name: format!("App {i}"),
                target_path: format!("C:\\app{i}.exe"),
                lnk_path: None,
                arguments: None,
                icon_bitmap: None,
            });
        }
        let mut sr_v = FlyoutViewState::Search(sr);
        let mut sr_hits = FlyoutHitMap::default();
        sr_hits.viewport_h = 575.0;
        sr_hits.max_scroll_y = 145.0;
        ui.scroll_y = 0.0;
        for _ in 0..14 {
            let _ = ctrl.handle_keydown(0x28, &sr_hits, &mut sr_v, &mut ui);
        }
        assert!(ui.scroll_y <= 145.0 && ui.scroll_y >= 0.0);

        // R08: Calculator precedence, finiteness, leading 0 comma, unclosed paren & compact scientific format
        use crate::popovers::helpers::normalize_number_input;
        assert_eq!(evaluate_calc_expression("15% of 200 + 10"), Some(40.0));
        assert_eq!(evaluate_calc_expression("10 + 15% of 200"), Some(40.0));
        assert_eq!(evaluate_calc_expression("(15% of 200) + 10"), Some(40.0));
        assert_eq!(evaluate_calc_expression("1e308% of 1e308"), None);
        assert_eq!(evaluate_calc_expression("0,125"), Some(0.125));
        assert_eq!(evaluate_calc_expression("((2 + 3"), None);
        assert_eq!(normalize_number_input("1,000"), "1000");
        assert_eq!(normalize_number_input("1,000,000"), "1000000");
        assert_eq!(normalize_number_input("0,125"), "0.125");
        assert_eq!(format_calc_number(1e300), "1e300");
        assert_eq!(format_calc_number(1e-7), "1e-7");
        assert_eq!(format_calc_number(f64::INFINITY), "—");

        // R20: Dragging muted slider to 0% keeps muted true; >0% unmutes
        let mut qs_m = QuickSettingsState::default();
        qs_m.volume_muted = true;
        qs_m.volume_pct = 40;
        let mut qs_mv = FlyoutViewState::QuickSettings(qs_m);
        let mut vol_hits = FlyoutHitMap::default();
        vol_hits.push_slider(
            RectF::new(0.0, 0.0, 100.0, 20.0),
            FlyoutAction::VolumeSet(0),
            SliderTarget::MasterVolume,
        );
        let _ = ctrl.handle_left_down(0.0, 10.0, &vol_hits, &mut qs_mv, &mut ui);
        if let FlyoutViewState::QuickSettings(q) = &qs_mv {
            assert!(q.volume_muted);
        }
        let _ = ctrl.handle_mouse_move(25.0, 10.0, &vol_hits, &mut qs_mv, &mut ui);
        if let FlyoutViewState::QuickSettings(q) = &qs_mv {
            assert!(!q.volume_muted);
            assert_eq!(q.volume_pct, 25);
        }
        let _ = ctrl.handle_left_up();

        // F24: Enhanced calculator expressions, formatting, and tab switch clearing focus
        assert_eq!(evaluate_calc_expression("1,000 + 500"), Some(1500.0));
        assert_eq!(evaluate_calc_expression("15% of (100 + 100)"), Some(30.0));
        assert_eq!(evaluate_calc_expression("(50)%"), Some(0.5));
        assert_eq!(evaluate_calc_expression("50 %"), Some(0.5));
        assert_eq!(evaluate_calc_expression("1 / 1e-16"), Some(1e16));
        assert_eq!(format_calc_number(-0.0), "0");

        let mut calc_view = FlyoutViewState::ModulePopover(ModulePopoverState::default_for(
            ModulePopoverId::KalkulatorKonverter,
            ModuleViewMode::Compact,
            Language::En,
        ));
        ui.active_input_id = Some("calc:expr".into());
        let mut tab_hits = FlyoutHitMap::default();
        tab_hits.push(
            RectF::new(0.0, 0.0, 80.0, 24.0),
            FlyoutAction::PopoverAction {
                module_id: ModulePopoverId::KalkulatorKonverter,
                action: "tab:conv".into(),
            },
        );
        let _ = ctrl.handle_left_down(10.0, 10.0, &tab_hits, &mut calc_view, &mut ui);
        assert!(ui.active_input_id.is_none());

        // F25: paint_slider_bar never panics when track width < 12px
        let dev = GfxDevice::new().expect("GfxDevice init");
        let tmp_png = std::env::temp_dir().join("gili_flyouts_narrow_slider.png");
        let pal = FlyoutPalette::resolve(FlyoutThemeMode::Solid, false);
        render_to_png(
            &dev,
            64,
            32,
            |canvas, _, _| {
                paint_slider_bar(canvas, RectF::new(4.0, 8.0, 6.0, 12.0), 50, pal.accent, &pal);
            },
            &tmp_png,
        )
        .expect("narrow slider render should not panic");
        let _ = std::fs::remove_file(&tmp_png);
    }
}
