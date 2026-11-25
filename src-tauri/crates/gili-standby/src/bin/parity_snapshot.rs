use gili_core::color::RgbaColor;
use gili_core::config::standby::{
    StandbyClockStyle, StandbyLeftWidget, StandbyRightWidget, StandbyScreen,
};
use gili_core::i18n::Language;
use gili_core::theme::StandbyPalette;
use gili_native_gfx::{render_to_png, GfxDevice, GradientStop, PointF, RectF};
use gili_standby::model::StandbyState;
use gili_standby::overlay::paint_standby_overlay;
use gili_standby::views::clock_face::paint_clock_face_view;
use gili_standby::views::media_view::paint_media_view;
use gili_standby::views::weather_board::paint_weather_board_view;
use gili_standby::views::widget_stack::paint_widget_stack_view;
use gili_standby::widgets::analog_clock::paint_analog_clock;
use gili_standby::widgets::calendar::paint_calendar_widget;
use gili_standby::widgets::digital_clock::paint_digital_clock_widget;
use gili_standby::widgets::focus_todo::{paint_pomodoro_widget, paint_todo_widget};
use gili_standby::widgets::hydration_metrics::{paint_hydration_widget, paint_system_metrics_widget};
use gili_standby::widgets::media_widget::paint_media_widget;
use gili_standby::widgets::weather_prayer::paint_weather_prayer_widget;
use std::path::Path;

fn paint_standby_card(c: &mut gili_native_gfx::GfxCanvas<'_>, card: RectF, pal: &StandbyPalette) {
    // Exact CSS linear-gradient(155deg, card_bg_top 0%, card_bg_bottom 100%)
    let rad = (155.0_f32 - 90.0).to_radians();
    let dx = rad.cos();
    let dy = rad.sin();
    let half_len = (card.w * dx.abs() + card.h * dy.abs()) * 0.5;
    let cx = card.center_x();
    let cy = card.center_y();
    let stops = [
        GradientStop { pos: 0.0, color: pal.card_bg_top },
        GradientStop { pos: 1.0, color: pal.card_bg_bottom },
    ];
    c.fill_linear_gradient_rounded_rect(
        card,
        28.0,
        PointF::new(cx - dx * half_len, cy - dy * half_len),
        PointF::new(cx + dx * half_len, cy + dy * half_len),
        &stops,
    );
    c.stroke_rounded_rect(card.inset(0.5, 0.5), 27.5, pal.card_border, 1.0);
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() < 3 {
        eprintln!("Usage: parity_snapshot <target> <out.png>");
        std::process::exit(2);
    }
    let target = args[1].as_str();
    let out_path = Path::new(&args[2]);

    let dev = GfxDevice::new().expect("Failed to initialize GfxDevice");

    let res = match target {
        "standby-analog" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::AnalogRail, false, Language::En);
            let pal = StandbyPalette::resolve(false, &st.config.clock_accent);
            render_to_png(&dev, 560, 560, |c, w, h| {
                c.clear(RgbaColor::BLACK);
                let dial = w.min(h * 0.58).min(560.0);
                let rect = RectF::new((w - dial) * 0.5, (h - dial) * 0.5, dial, dial);
                paint_analog_clock(c, rect, &st.now, &pal, true, st.language);
            }, out_path)
        }
        "standby-analog-night" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::AnalogRail, true, Language::En);
            let pal = StandbyPalette::resolve(true, &st.config.clock_accent);
            render_to_png(&dev, 560, 560, |c, w, h| {
                c.clear(RgbaColor::BLACK);
                let dial = w.min(h * 0.58).min(560.0);
                let rect = RectF::new((w - dial) * 0.5, (h - dial) * 0.5, dial, dial);
                paint_analog_clock(c, rect, &st.now, &pal, true, st.language);
            }, out_path)
        }
        "standby-clock-bold" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            render_to_png(&dev, 1280, 720, |c, w, h| {
                paint_clock_face_view(c, w, h, &st);
            }, out_path)
        }
        "standby-clock-analog" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::AnalogRail, false, Language::En);
            render_to_png(&dev, 1280, 720, |c, w, h| {
                paint_clock_face_view(c, w, h, &st);
            }, out_path)
        }
        "standby-clock-serif-night" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::EditorialSerif, true, Language::En);
            render_to_png(&dev, 1280, 720, |c, w, h| {
                paint_clock_face_view(c, w, h, &st);
            }, out_path)
        }
        "standby-calendar" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            let pal = StandbyPalette::resolve(false, &st.config.clock_accent);
            render_to_png(&dev, 560, 420, |c, w, h| {
                c.clear(RgbaColor::BLACK);
                let card = RectF::new(16.0, 16.0, w - 32.0, h - 32.0);
                paint_standby_card(c, card, &pal);
                paint_calendar_widget(
                    c,
                    card.inset(13.0, 13.0),
                    w,
                    h,
                    &st.now,
                    &pal,
                    st.language,
                    st.pending_todos,
                );
            }, out_path)
        }
        "standby-digital-widget" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            let pal = StandbyPalette::resolve(false, &st.config.clock_accent);
            render_to_png(&dev, 560, 320, |c, w, h| {
                c.clear(RgbaColor::BLACK);
                let card = RectF::new(16.0, 16.0, w - 32.0, h - 32.0);
                paint_standby_card(c, card, &pal);
                paint_digital_clock_widget(
                    c,
                    card.inset(13.0, 13.0),
                    w,
                    h,
                    &st.now,
                    &pal,
                    true,
                    true,
                    st.language,
                    st.battery.as_ref(),
                );
            }, out_path)
        }
        "standby-weather-prayer" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            let pal = StandbyPalette::resolve(false, &st.config.clock_accent);
            render_to_png(&dev, 560, 420, |c, w, h| {
                c.clear(RgbaColor::BLACK);
                let card = RectF::new(16.0, 16.0, w - 32.0, h - 32.0);
                paint_standby_card(c, card, &pal);
                paint_weather_prayer_widget(
                    c,
                    card.inset(13.0, 13.0),
                    w,
                    h,
                    &pal,
                    st.language,
                    st.weather.as_ref(),
                    &st.prayer,
                );
            }, out_path)
        }
        "standby-pomodoro" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            let pal = StandbyPalette::resolve(false, &st.config.clock_accent);
            render_to_png(&dev, 560, 420, |c, w, h| {
                c.clear(RgbaColor::BLACK);
                let card = RectF::new(16.0, 16.0, w - 32.0, h - 32.0);
                paint_standby_card(c, card, &pal);
                paint_pomodoro_widget(c, card.inset(13.0, 13.0), w, h, &pal, st.language, &st.pomodoro);
            }, out_path)
        }
        "standby-todo" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            let pal = StandbyPalette::resolve(false, &st.config.clock_accent);
            render_to_png(&dev, 560, 420, |c, w, h| {
                c.clear(RgbaColor::BLACK);
                let card = RectF::new(16.0, 16.0, w - 32.0, h - 32.0);
                paint_standby_card(c, card, &pal);
                paint_todo_widget(c, card.inset(13.0, 13.0), w, h, &pal, st.language, &st.todos);
            }, out_path)
        }
        "standby-hydration" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            let pal = StandbyPalette::resolve(false, &st.config.clock_accent);
            render_to_png(&dev, 560, 320, |c, w, h| {
                c.clear(RgbaColor::BLACK);
                let card = RectF::new(16.0, 16.0, w - 32.0, h - 32.0);
                paint_standby_card(c, card, &pal);
                paint_hydration_widget(c, card.inset(13.0, 13.0), w, h, &pal, st.language, &st.hydration);
            }, out_path)
        }
        "standby-system" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            let pal = StandbyPalette::resolve(false, &st.config.clock_accent);
            render_to_png(&dev, 560, 320, |c, w, h| {
                c.clear(RgbaColor::BLACK);
                let card = RectF::new(16.0, 16.0, w - 32.0, h - 32.0);
                paint_standby_card(c, card, &pal);
                paint_system_metrics_widget(
                    c,
                    card.inset(13.0, 13.0),
                    w,
                    h,
                    &pal,
                    st.language,
                    st.system_metrics.as_ref(),
                );
            }, out_path)
        }
        "standby-media-widget" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            let pal = StandbyPalette::resolve(false, &st.config.clock_accent);
            render_to_png(&dev, 560, 460, |c, w, h| {
                c.clear(RgbaColor::BLACK);
                let card = RectF::new(16.0, 16.0, w - 32.0, h - 32.0);
                paint_standby_card(c, card, &pal);
                paint_media_widget(
                    c,
                    card.inset(13.0, 13.0),
                    w,
                    h,
                    &pal,
                    st.language,
                    &st.media,
                    &st.lyrics,
                );
            }, out_path)
        }
        "standby-widget-stack" => {
            let mut st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            st.config.left_widget = StandbyLeftWidget::ClockAnalog;
            st.config.right_widget = StandbyRightWidget::WeatherPrayer;
            render_to_png(&dev, 1280, 720, |c, w, h| {
                paint_widget_stack_view(c, w, h, &st);
            }, out_path)
        }
        "standby-weather-board" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            render_to_png(&dev, 1280, 720, |c, w, h| {
                paint_weather_board_view(c, w, h, &st);
            }, out_path)
        }
        "standby-media-view" => {
            let st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            render_to_png(&dev, 1280, 720, |c, w, h| {
                paint_media_view(c, w, h, &st);
            }, out_path)
        }
        "standby-overlay-widgets" => {
            let mut st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            st.config.active_screen = StandbyScreen::Widgets;
            st.config.left_widget = StandbyLeftWidget::ClockAnalog;
            st.config.right_widget = StandbyRightWidget::WeatherPrayer;
            render_to_png(&dev, 1280, 720, |c, w, h| {
                let _ = paint_standby_overlay(c, w, h, &st);
            }, out_path)
        }
        "standby-overlay-clock" => {
            let mut st = StandbyState::parity_fixture(StandbyClockStyle::BoldDuo, false, Language::En);
            st.config.active_screen = StandbyScreen::Clock;
            render_to_png(&dev, 1280, 720, |c, w, h| {
                let _ = paint_standby_overlay(c, w, h, &st);
            }, out_path)
        }
        other => {
            eprintln!("Unknown parity target: {other}");
            std::process::exit(2);
        }
    };

    if let Err(err) = res {
        eprintln!("Render error: {err}");
        std::process::exit(1);
    }
    println!("Wrote native snapshot: {}", out_path.display());
}
