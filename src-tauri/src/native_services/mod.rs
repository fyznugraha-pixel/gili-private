pub mod lyrics_fetcher;
pub mod pomodoro_runner;
pub mod reminders;
pub mod weather_prayer;

use std::sync::atomic::{AtomicBool, Ordering};

static SERVICES_STARTED: AtomicBool = AtomicBool::new(false);

pub fn start_native_services(on_repaint: fn()) {
    lyrics_fetcher::register_repaint_hook(on_repaint);
    if SERVICES_STARTED.swap(true, Ordering::SeqCst) {
        return;
    }
    pomodoro_runner::spawn_pomodoro_runner(on_repaint);
    weather_prayer::spawn_weather_prayer_loop(on_repaint);
    reminders::spawn_reminders_and_clipboard(on_repaint);
}

pub fn notify_media_track(artist: &str, title: &str, duration_sec: f64) {
    lyrics_fetcher::on_media_track_changed(artist, title, duration_sec);
}
