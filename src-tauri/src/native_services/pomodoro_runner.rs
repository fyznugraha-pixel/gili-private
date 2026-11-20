use std::time::Duration;

use crate::widget_state::get_widget_state_snapshot;
use crate::widget_state::os_ingest::ingest_os_notification;
use crate::widget_state::service_updates::tick_pomodoro;

use super::weather_prayer::now_epoch_ms;

#[link(name = "user32")]
extern "system" {
    fn MessageBeep(u_type: u32) -> i32;
}

pub fn play_system_chime() {
    unsafe {
        let _ = MessageBeep(0x0000_0040);
    }
}

pub fn step_pomodoro(now_ms: u64, on_repaint: fn()) -> bool {
    let was_running = get_widget_state_snapshot().pomodoro.running;
    let completed = tick_pomodoro(now_ms);
    if let Some(finished_mode) = completed {
        let snap = get_widget_state_snapshot();
        if snap.pomodoro.sound_on_complete {
            play_system_chime();
        }
        let is_en = snap.language.eq_ignore_ascii_case("en");
        let (title, body) = match (finished_mode.as_str(), is_en) {
            ("focus", true) => ("Focus Session Complete", "Time for a well-earned break."),
            ("focus", false) => ("Sesi Fokus Selesai", "Waktunya istirahat sejenak."),
            (_, true) => ("Break Complete", "Ready to focus again."),
            (_, false) => ("Waktu Istirahat Selesai", "Siap untuk fokus kembali."),
        };
        ingest_os_notification(title, body, "pomodoro", "Gili Pomodoro");
        on_repaint();
        return true;
    }
    if was_running {
        on_repaint();
    }
    false
}

pub fn spawn_pomodoro_runner(on_repaint: fn()) {
    std::thread::Builder::new()
        .name("gili-pomodoro".to_string())
        .spawn(move || loop {
            std::thread::sleep(Duration::from_secs(1));
            step_pomodoro(now_epoch_ms(), on_repaint);
        })
        .ok();
}
