use std::time::Duration;

use windows::Win32::Foundation::HGLOBAL;
use windows::Win32::System::DataExchange::{
    CloseClipboard, GetClipboardData, GetClipboardSequenceNumber, OpenClipboard,
};
use windows::Win32::System::Memory::{GlobalLock, GlobalUnlock};

use crate::widget_state::calculators::{compute_next_prayer, format_water_progress, parse_hhmm_to_minutes};
use crate::widget_state::get_widget_state_snapshot;
use crate::widget_state::os_ingest::{ingest_clipboard_text, ingest_os_notification};
use crate::widget_state::service_updates::{mark_prayer_reminded, mark_water_reminded};

use super::pomodoro_runner::play_system_chime;
use super::weather_prayer::{current_local_clock, now_epoch_ms, LocalClock};

const CF_UNICODETEXT: u32 = 13;

fn read_clipboard_unicode_text() -> Option<String> {
    unsafe {
        if OpenClipboard(None).is_err() {
            return None;
        }
        let result = (|| {
            let handle = GetClipboardData(CF_UNICODETEXT).ok()?;
            let hglobal = HGLOBAL(handle.0);
            let ptr = GlobalLock(hglobal) as *const u16;
            if ptr.is_null() {
                return None;
            }
            let mut len = 0usize;
            while len < 65_536 && *ptr.add(len) != 0 {
                len += 1;
            }
            let slice = std::slice::from_raw_parts(ptr, len);
            let text = String::from_utf16_lossy(slice);
            let _ = GlobalUnlock(hglobal);
            Some(text)
        })();
        let _ = CloseClipboard();
        result
    }
}

pub fn poll_clipboard_once(last_seq: &mut u32, on_repaint: fn()) -> bool {
    let seq = unsafe { GetClipboardSequenceNumber() };
    if seq == 0 || seq == *last_seq {
        return false;
    }
    *last_seq = seq;
    if let Some(text) = read_clipboard_unicode_text() {
        let trimmed = text.trim();
        if !trimmed.is_empty() {
            ingest_clipboard_text(trimmed);
            on_repaint();
            return true;
        }
    }
    false
}

fn check_water_reminder(clock: LocalClock, now_ms: u64, on_repaint: fn()) {
    let snap = get_widget_state_snapshot();
    let w = &snap.water;
    if !w.reminder_enabled || w.consumed_ml >= w.daily_target_ml {
        return;
    }
    let hr = clock.hour as u8;
    if hr < w.active_start_hour || hr > w.active_end_hour {
        return;
    }
    let interval_ms = ((w.reminder_interval_hours.max(0.5) * 3600.0) * 1000.0) as u64;
    let last_activity = w.last_reminded_ms.max(w.last_drink_ms);
    if last_activity > 0 && now_ms.saturating_sub(last_activity) < interval_ms {
        return;
    }
    mark_water_reminded(now_ms);
    let progress = format_water_progress(w);
    let is_en = snap.language.eq_ignore_ascii_case("en");
    let title = if is_en { "Hydration Reminder" } else { "Pengingat Minum Air" };
    let body = if is_en {
        format!("Time to drink water ({progress})")
    } else {
        format!("Waktunya minum air ({progress})")
    };
    ingest_os_notification(title, &body, "water", "Gili Hydration");
    if !crate::windows_dnd::get_windows_dnd() {
        play_system_chime();
    }
    on_repaint();
}

fn check_prayer_reminder(clock: LocalClock, now_ms: u64, on_repaint: fn()) {
    let snap = get_widget_state_snapshot();
    let p = &snap.prayer;
    if !p.reminder_enabled {
        return;
    }
    let date_key = clock.date_key();
    let cur_mins = clock.minutes_of_day();
    let is_en = snap.language.eq_ignore_ascii_case("en");
    let dnd = crate::windows_dnd::get_windows_dnd();

    let prayers = [
        ("Fajr", p.timings.fajr.as_str()),
        ("Dhuhr", p.timings.dhuhr.as_str()),
        ("Asr", p.timings.asr.as_str()),
        ("Maghrib", p.timings.maghrib.as_str()),
        ("Isha", p.timings.isha.as_str()),
    ];
    for (name, hhmm) in prayers {
        if parse_hhmm_to_minutes(hhmm) == Some(cur_mins) {
            let key = format!("{date_key}:{name}:adzan");
            if p.last_reminded_key != key {
                mark_prayer_reminded(&key, now_ms);
                let title = if is_en { format!("{name} Prayer Time") } else { format!("Waktu Sholat {name}") };
                let body = format!("{hhmm} — {}", p.location_name);
                ingest_os_notification(&title, &body, "prayer", "Gili Prayer");
                if !dnd {
                    play_system_chime();
                }
                on_repaint();
            }
            return;
        }
    }

    if p.pre_reminder_minutes > 0 {
        let next = compute_next_prayer(&p.timings, cur_mins);
        if !next.is_tomorrow && next.minutes_until > 0 && next.minutes_until <= p.pre_reminder_minutes {
            let key = format!("{date_key}:{}:pre", next.next_prayer);
            if p.last_reminded_key != key {
                mark_prayer_reminded(&key, now_ms);
                let title = if is_en {
                    format!("{} in {}m", next.next_prayer, next.minutes_until)
                } else {
                    format!("{} {} menit lagi", next.next_prayer, next.minutes_until)
                };
                let body = format!("{} — {}", next.next_time, p.location_name);
                ingest_os_notification(&title, &body, "prayer", "Gili Prayer");
                on_repaint();
            }
        }
    }
}

pub fn spawn_reminders_and_clipboard(on_repaint: fn()) {
    std::thread::Builder::new()
        .name("gili-clipboard".to_string())
        .spawn(move || {
            let mut last_seq = unsafe { GetClipboardSequenceNumber() };
            loop {
                std::thread::sleep(Duration::from_millis(800));
                poll_clipboard_once(&mut last_seq, on_repaint);
            }
        })
        .ok();

    std::thread::Builder::new()
        .name("gili-reminders".to_string())
        .spawn(move || loop {
            std::thread::sleep(Duration::from_secs(30));
            let clock = current_local_clock();
            let now_ms = now_epoch_ms();
            check_water_reminder(clock, now_ms, on_repaint);
            check_prayer_reminder(clock, now_ms, on_repaint);
        })
        .ok();
}
