pub mod helpers;
pub mod lifestyle;
pub mod media;
pub mod prod_core;
pub mod prod_planning;
pub mod prod_tools;
pub mod system_control;
pub mod system_monitor;

use crate::model::{
    FlyoutBitmap, FlyoutHitMap, FlyoutUiRuntime, ModulePopoverId, ModuleViewMode,
};
use crate::system::sound_mixer::{AudioEndpointEntry, AudioSessionEntry};
use crate::theme::{paint_popover_surface, FlyoutPalette};
use gili_core::i18n::Language;
use gili_native_gfx::{GfxCanvas, RectF};

#[derive(Debug, Clone)]
pub struct EventEntry {
    pub id: String,
    pub title: String,
    pub time: String,
}

#[derive(Debug, Clone)]
pub struct TodoEntry {
    pub id: String,
    pub text: String,
    pub completed: bool,
}

#[derive(Debug, Clone)]
pub struct QuickNoteEntry {
    pub id: String,
    pub text: String,
}

#[derive(Debug, Clone)]
pub struct ClassEntry {
    pub id: String,
    pub subject: String,
    pub room: String,
    pub time: String,
}

#[derive(Debug, Clone)]
pub struct TextSnippetEntry {
    pub id: String,
    pub code: String,
    pub text: String,
}

#[derive(Debug, Clone)]
pub struct StorageDriveEntry {
    pub letter: String,
    pub free_gb: f32,
    pub total_gb: f32,
    pub used_pct: u8,
}

#[derive(Debug, Clone)]
pub struct BtDeviceBatteryEntry {
    pub name: String,
    pub battery_pct: Option<u8>,
}

#[derive(Debug, Clone)]
pub struct PrayerTimeEntry {
    pub name_en: &'static str,
    pub name_id: &'static str,
    pub time: String,
}

#[derive(Debug, Clone)]
pub struct ModulePopoverState {
    pub module_id: ModulePopoverId,
    pub view_mode: ModuleViewMode,
    pub language: Language,
    pub custom_title: Option<String>,
    pub data: ModulePopoverData,
}

#[derive(Debug, Clone)]
pub enum ModulePopoverData {
    Events {
        items: Vec<EventEntry>,
        input_time: String,
        input_title: String,
    },
    Todo {
        items: Vec<TodoEntry>,
        input_text: String,
    },
    Pomodoro {
        is_break: bool,
        running: bool,
        remaining_sec: u32,
        focus_mins: u32,
        break_mins: u32,
    },
    QuickNote {
        items: Vec<QuickNoteEntry>,
        input_text: String,
    },
    Clipboard {
        items: Vec<String>,
    },
    DropZone {
        files: Vec<String>,
    },
    MiniCalendar {
        month_label: String,
        month_offset: i32,
        cells: Vec<(u8, bool, bool)>,
        today_full: String,
    },
    ClassSchedule {
        items: Vec<ClassEntry>,
        next_idx: Option<usize>,
        input_subject: String,
        input_room: String,
        input_time: String,
    },
    Countdown {
        title: String,
        target_date: String,
        days_diff: i32,
        formatted_target: String,
    },
    DayProgress {
        day_pct: f32,
        day_left_h: u32,
        day_left_m: u32,
        month_name: String,
        day_of_month: u32,
        days_in_month: u32,
        year: i32,
        day_of_year: u32,
        days_in_year: u32,
    },
    HabitStreak {
        title: String,
        count: u32,
        checked_today: bool,
    },
    ScreenTime {
        date_key: String,
        active_seconds: u64,
        offset_seconds: u64,
    },
    Calculator {
        tab_conv: bool,
        expr: String,
        conv_cat: String,
        conv_amount: String,
        conv_from: String,
        conv_to: String,
    },
    Screenshot {
        error: Option<String>,
    },
    QuickLauncher {
        input: String,
        history: Vec<String>,
    },
    TextSnippet {
        items: Vec<TextSnippetEntry>,
        input_code: String,
        input_text: String,
    },
    SystemMonitor {
        cpu_pct: f32,
        cpu_ghz: f32,
        ram_pct: f32,
        ram_used_gb: f32,
        ram_total_gb: f32,
        top_process: Option<String>,
        clean_status: Option<String>,
    },
    Network {
        label: String,
        down_mbps: f32,
        up_mbps: f32,
        ping_ms: Option<u32>,
        testing: bool,
    },
    BatteryPower {
        has_battery: bool,
        percent: u8,
        charging: bool,
        saver: bool,
        seconds_remaining: Option<u32>,
    },
    GpuTemp {
        name: String,
        usage_pct: Option<u8>,
        temp_c: Option<u8>,
        fan_pct: Option<u8>,
        vram_used_gb: Option<f32>,
        vram_total_gb: Option<f32>,
    },
    Storage {
        drives: Vec<StorageDriveEntry>,
    },
    DeviceBattery {
        bt_enabled: bool,
        devices: Vec<BtDeviceBatteryEntry>,
    },
    VirtualDesktop {
        current: usize,
        names: Vec<String>,
    },
    HotspotVpn {
        hotspot_on: bool,
        vpn_connected: bool,
        vpn_name: Option<String>,
        error: Option<String>,
    },
    PrivacyCamMic {
        cam_in_use: bool,
        mic_in_use: bool,
    },
    FocusMode {
        dnd_enabled: bool,
    },
    AudioOutput {
        volume_pct: u8,
        endpoints: Vec<AudioEndpointEntry>,
        error: Option<String>,
    },
    AppMixer {
        master_pct: u8,
        sessions: Vec<AudioSessionEntry>,
    },
    MediaNowPlaying {
        title: String,
        artist: String,
        source: String,
        is_playing: bool,
        position_sec: f64,
        duration_sec: f64,
        artwork: Option<FlyoutBitmap>,
    },
    MediaControls {
        title: String,
        artist: String,
        is_playing: bool,
        artwork: Option<FlyoutBitmap>,
    },
    Visualizer {
        is_playing: bool,
    },
    AmbientSound {
        active_preset: usize,
        playing: bool,
        volume_pct: u8,
    },
    Weather {
        city: String,
        temp_c: i32,
        condition: String,
        humidity: u8,
        is_rain: bool,
        input_city: String,
        error: Option<String>,
    },
    WorldClock {
        pair_idx: usize,
        clock_24h: bool,
        times: [String; 5],
    },
    PrayerTimes {
        location: String,
        entries: Vec<PrayerTimeEntry>,
        next_idx: usize,
        input_city: String,
        error: Option<String>,
    },
    WaterTracker {
        intake_ml: u32,
        target_ml: u32,
    },
    EyeRest {
        in_break: bool,
        running: bool,
        remaining_sec: u32,
        completed_today: u32,
    },
    DailyQuote {
        quote_idx: usize,
    },
    AirQuality {
        city: String,
        aqi: u32,
        pm25: f32,
        pm10: f32,
        input_city: String,
        error: Option<String>,
    },
    MoodCheckin {
        selected_mood: Option<u8>,
    },
}

impl ModulePopoverState {
    pub fn default_for(module_id: ModulePopoverId, view_mode: ModuleViewMode, language: Language) -> Self {
        let is_id = language == Language::Id;
        let data = match module_id {
            ModulePopoverId::AcaraBerikutnya => ModulePopoverData::Events {
                items: vec![
                    EventEntry { id: "e1".into(), title: if is_id { "Rapat tim".into() } else { "Team sync".into() }, time: "14:00".into() },
                    EventEntry { id: "e2".into(), title: if is_id { "Review sprint".into() } else { "Sprint review".into() }, time: "16:30".into() },
                ],
                input_time: "15:00".into(),
                input_title: String::new(),
            },
            ModulePopoverId::ToDoFokus => ModulePopoverData::Todo { items: Vec::new(), input_text: String::new() },
            ModulePopoverId::Pomodoro => ModulePopoverData::Pomodoro { is_break: false, running: false, remaining_sec: 25 * 60, focus_mins: 25, break_mins: 5 },
            ModulePopoverId::CatatCepat => ModulePopoverData::QuickNote { items: Vec::new(), input_text: String::new() },
            ModulePopoverId::Clipboard => ModulePopoverData::Clipboard { items: Vec::new() },
            ModulePopoverId::DropZoneMini => ModulePopoverData::DropZone { files: Vec::new() },
            ModulePopoverId::KalenderMini => ModulePopoverData::MiniCalendar { month_label: String::new(), month_offset: 0, cells: Vec::new(), today_full: String::new() },
            ModulePopoverId::JadwalKelas => ModulePopoverData::ClassSchedule { items: Vec::new(), next_idx: None, input_subject: String::new(), input_room: String::new(), input_time: "09:00".into() },
            ModulePopoverId::HitungMundur => ModulePopoverData::Countdown { title: if is_id { "Target Fokus".into() } else { "Focus Target".into() }, target_date: String::new(), days_diff: 7, formatted_target: String::new() },
            ModulePopoverId::ProgresHari => ModulePopoverData::DayProgress { day_pct: 50.0, day_left_h: 12, day_left_m: 0, month_name: String::new(), day_of_month: 1, days_in_month: 30, year: 2026, day_of_year: 1, days_in_year: 365 },
            ModulePopoverId::StreakKebiasaan => ModulePopoverData::HabitStreak { title: if is_id { "Fokus Harian".into() } else { "Daily Focus".into() }, count: 0, checked_today: false },
            ModulePopoverId::WaktuLayar => ModulePopoverData::ScreenTime { date_key: String::new(), active_seconds: 0, offset_seconds: 0 },
            ModulePopoverId::KalkulatorKonverter => ModulePopoverData::Calculator {
                tab_conv: false,
                expr: if is_id { "15% dari 240".into() } else { "15% of 240".into() },
                conv_cat: "currency".into(),
                conv_amount: "100".into(),
                conv_from: "USD".into(),
                conv_to: "IDR".into(),
            },
            ModulePopoverId::TangkapLayar => ModulePopoverData::Screenshot { error: None },
            ModulePopoverId::PeluncurCepat => ModulePopoverData::QuickLauncher { input: String::new(), history: Vec::new() },
            ModulePopoverId::TextSnippet => ModulePopoverData::TextSnippet {
                items: vec![
                    TextSnippetEntry { id: "s1".into(), code: ";tq".into(), text: "Thank you very much!".into() },
                    TextSnippetEntry { id: "s2".into(), code: ";mtg".into(), text: "Let's sync in 10 minutes.".into() },
                ],
                input_code: String::new(),
                input_text: String::new(),
            },
            ModulePopoverId::PantauSistem => ModulePopoverData::SystemMonitor { cpu_pct: 0.0, cpu_ghz: 0.0, ram_pct: 0.0, ram_used_gb: 0.0, ram_total_gb: 16.0, top_process: None, clean_status: None },
            ModulePopoverId::Jaringan => ModulePopoverData::Network { label: "Wi-Fi".into(), down_mbps: 0.0, up_mbps: 0.0, ping_ms: None, testing: false },
            ModulePopoverId::BateraiDaya => ModulePopoverData::BatteryPower { has_battery: false, percent: 100, charging: true, saver: false, seconds_remaining: None },
            ModulePopoverId::GpuSuhu => ModulePopoverData::GpuTemp { name: String::new(), usage_pct: None, temp_c: None, fan_pct: None, vram_used_gb: None, vram_total_gb: None },
            ModulePopoverId::Penyimpanan => ModulePopoverData::Storage { drives: Vec::new() },
            ModulePopoverId::BateraiPerangkat => ModulePopoverData::DeviceBattery { bt_enabled: false, devices: Vec::new() },
            ModulePopoverId::DesktopVirtual => ModulePopoverData::VirtualDesktop { current: 1, names: vec!["Desktop 1".into()] },
            ModulePopoverId::HotspotVpn => ModulePopoverData::HotspotVpn { hotspot_on: false, vpn_connected: false, vpn_name: None, error: None },
            ModulePopoverId::PrivasiKameraMic => ModulePopoverData::PrivacyCamMic { cam_in_use: false, mic_in_use: false },
            ModulePopoverId::ModeFokus => ModulePopoverData::FocusMode { dnd_enabled: false },
            ModulePopoverId::OutputAudio => ModulePopoverData::AudioOutput { volume_pct: 50, endpoints: Vec::new(), error: None },
            ModulePopoverId::MixerSuara => ModulePopoverData::AppMixer { master_pct: 50, sessions: Vec::new() },
            ModulePopoverId::SedangDiputar => ModulePopoverData::MediaNowPlaying { title: String::new(), artist: String::new(), source: String::new(), is_playing: false, position_sec: 0.0, duration_sec: 0.0, artwork: None },
            ModulePopoverId::KontrolMedia => ModulePopoverData::MediaControls { title: String::new(), artist: String::new(), is_playing: false, artwork: None },
            ModulePopoverId::Visualizer => ModulePopoverData::Visualizer { is_playing: false },
            ModulePopoverId::SuaraAmbient => ModulePopoverData::AmbientSound { active_preset: 0, playing: false, volume_pct: 55 },
            ModulePopoverId::Cuaca => ModulePopoverData::Weather { city: "Jakarta".into(), temp_c: 28, condition: if is_id { "Cerah berawan".into() } else { "Partly cloudy".into() }, humidity: 70, is_rain: false, input_city: String::new(), error: None },
            ModulePopoverId::JamDunia => ModulePopoverData::WorldClock { pair_idx: 0, clock_24h: true, times: ["00:00".into(), "00:00".into(), "00:00".into(), "00:00".into(), "00:00".into()] },
            ModulePopoverId::WaktuSholat => ModulePopoverData::PrayerTimes {
                location: "Jakarta".into(),
                entries: vec![
                    PrayerTimeEntry { name_en: "Fajr", name_id: "Subuh", time: "04:20".into() },
                    PrayerTimeEntry { name_en: "Dhuhr", name_id: "Dzuhur", time: "11:48".into() },
                    PrayerTimeEntry { name_en: "Asr", name_id: "Ashar", time: "15:10".into() },
                    PrayerTimeEntry { name_en: "Maghrib", name_id: "Maghrib", time: "17:58".into() },
                    PrayerTimeEntry { name_en: "Isha", name_id: "Isya", time: "19:12".into() },
                ],
                next_idx: 0,
                input_city: String::new(),
                error: None,
            },
            ModulePopoverId::WaterTracker => ModulePopoverData::WaterTracker { intake_ml: 0, target_ml: 2000 },
            ModulePopoverId::IstirahatMata => ModulePopoverData::EyeRest { in_break: false, running: true, remaining_sec: 20 * 60, completed_today: 0 },
            ModulePopoverId::KutipanHarian => ModulePopoverData::DailyQuote { quote_idx: 0 },
            ModulePopoverId::KualitasUdara => ModulePopoverData::AirQuality { city: "Jakarta".into(), aqi: 42, pm25: 12.4, pm10: 21.0, input_city: String::new(), error: None },
            ModulePopoverId::CheckInMood => ModulePopoverData::MoodCheckin { selected_mood: None },
        };
        Self {
            module_id,
            view_mode,
            language,
            custom_title: None,
            data,
        }
    }
}

pub fn paint_module_popover(
    canvas: &mut GfxCanvas<'_>,
    bounds: RectF,
    state: &ModulePopoverState,
    pal: &FlyoutPalette,
    ui: &FlyoutUiRuntime,
    hits: &mut FlyoutHitMap,
) {
    paint_popover_surface(canvas, bounds, pal);
    let inner = bounds.inset(12.0, 12.0);
    let title = state
        .custom_title
        .as_deref()
        .unwrap_or_else(|| state.module_id.default_title(state.language));

    let body_top = helpers::paint_popover_header(
        canvas,
        inner,
        title,
        state.module_id,
        state.view_mode,
        state.language,
        pal,
        ui,
        hits,
    );
    let body = RectF::new(inner.x, body_top, inner.w, (inner.bottom() - body_top).max(20.0));
    canvas.push_clip_rect(body);
    hits.push_clip(body);

    let y_end = match &state.data {
        ModulePopoverData::Events { .. }
        | ModulePopoverData::Todo { .. }
        | ModulePopoverData::Pomodoro { .. }
        | ModulePopoverData::QuickNote { .. }
        | ModulePopoverData::Clipboard { .. }
        | ModulePopoverData::DropZone { .. } => {
            prod_core::paint(canvas, body, state, pal, ui, hits)
        }
        ModulePopoverData::MiniCalendar { .. }
        | ModulePopoverData::ClassSchedule { .. }
        | ModulePopoverData::Countdown { .. }
        | ModulePopoverData::DayProgress { .. }
        | ModulePopoverData::HabitStreak { .. }
        | ModulePopoverData::ScreenTime { .. } => {
            prod_planning::paint(canvas, body, state, pal, ui, hits)
        }
        ModulePopoverData::Calculator { .. }
        | ModulePopoverData::Screenshot { .. }
        | ModulePopoverData::QuickLauncher { .. }
        | ModulePopoverData::TextSnippet { .. } => {
            prod_tools::paint(canvas, body, state, pal, ui, hits)
        }
        ModulePopoverData::SystemMonitor { .. }
        | ModulePopoverData::Network { .. }
        | ModulePopoverData::BatteryPower { .. }
        | ModulePopoverData::GpuTemp { .. }
        | ModulePopoverData::Storage { .. }
        | ModulePopoverData::DeviceBattery { .. } => {
            system_monitor::paint(canvas, body, state, pal, ui, hits)
        }
        ModulePopoverData::VirtualDesktop { .. }
        | ModulePopoverData::HotspotVpn { .. }
        | ModulePopoverData::PrivacyCamMic { .. }
        | ModulePopoverData::FocusMode { .. }
        | ModulePopoverData::AudioOutput { .. }
        | ModulePopoverData::AppMixer { .. } => {
            system_control::paint(canvas, body, state, pal, ui, hits)
        }
        ModulePopoverData::MediaNowPlaying { .. }
        | ModulePopoverData::MediaControls { .. }
        | ModulePopoverData::Visualizer { .. }
        | ModulePopoverData::AmbientSound { .. } => {
            media::paint(canvas, body, state, pal, ui, hits)
        }
        ModulePopoverData::Weather { .. }
        | ModulePopoverData::WorldClock { .. }
        | ModulePopoverData::PrayerTimes { .. }
        | ModulePopoverData::WaterTracker { .. }
        | ModulePopoverData::EyeRest { .. }
        | ModulePopoverData::DailyQuote { .. }
        | ModulePopoverData::AirQuality { .. }
        | ModulePopoverData::MoodCheckin { .. } => {
            lifestyle::paint(canvas, body, state, pal, ui, hits)
        }
    };

    hits.max_scroll_y = ((y_end + ui.scroll_y) - body.bottom()).max(0.0);
    hits.pop_clip();
    canvas.pop_clip();
}
