pub mod lifestyle_extra;
pub mod media_weather;
pub mod primitives;
pub mod productivity_core;
pub mod productivity_extra;
pub mod system_extra;
pub mod system_net;
pub mod tools_extra;

use crate::model::{DecodedAppBitmap, NavbarModuleView, NavbarPosition, TaskbarState};
use crate::renderer::{TaskbarHitMap, TaskbarPalette};
use gili_native_gfx::{GfxCanvas, RectF, SizeF};

pub fn canonical_module_id(id: &str) -> &str {
    match id {
        "event" => "acara_berikutnya",
        "todo" => "to_do_fokus",
        "quicknote" | "note" => "catat_cepat",
        "system" => "pantau_sistem",
        "net" => "jaringan",
        "weather" => "cuaca",
        "clock" => "jam_dunia",
        "battery" => "baterai_daya",
        "audiodevice" | "audio_output" => "output_audio",
        "virtual_desktop" => "desktop_virtual",
        "water" => "water_tracker",
        "prayer" => "waktu_sholat",
        "shelf" | "drop_zone" => "drop_zone_mini",
        "media" => "sedang_diputar",
        "media_control" => "kontrol_media",
        "focus" => "mode_fokus",
        "mixer" => "mixer_suara",
        "streak" => "streak_kebiasaan",
        "quote" => "kutipan_harian",
        "countdown" => "hitung_mundur",
        "day_progress" => "progres_hari",
        "eye_rest" => "istirahat_mata",
        "suhu_gpu" => "gpu_suhu",
        "privasi_kamera_mik" => "privasi_kamera_mic",
        other => other,
    }
}

#[derive(Debug, Clone, Default)]
pub struct MediaModuleData {
    pub title: String,
    pub artist: String,
    pub is_playing: bool,
    pub position_sec: f32,
    pub duration_sec: f32,
    pub thumbnail: Option<DecodedAppBitmap>,
}

#[derive(Debug, Clone)]
pub struct WeatherModuleData {
    pub city: String,
    pub temp_c: i32,
    pub condition: String,
    pub is_rain: bool,
    pub humidity: u8,
}

impl Default for WeatherModuleData {
    fn default() -> Self {
        Self {
            city: "Bandung".into(),
            temp_c: 27,
            condition: "Clear".into(),
            is_rain: false,
            humidity: 68,
        }
    }
}

#[derive(Debug, Clone)]
pub struct SystemMonitorData {
    pub cpu_pct: Option<u8>,
    pub ram_pct: Option<u8>,
    pub cpu_history: [f32; 6],
}

impl Default for SystemMonitorData {
    fn default() -> Self {
        Self {
            cpu_pct: None,
            ram_pct: None,
            cpu_history: [8.0; 6],
        }
    }
}

#[derive(Debug, Clone, Default)]
pub struct NetworkModuleData {
    pub down_mbps: f32,
    pub up_mbps: f32,
    pub ping_ms: Option<u32>,
    pub is_online: bool,
}

#[derive(Debug, Clone)]
pub struct PomodoroModuleData {
    pub remaining_sec: u32,
    pub total_sec: u32,
    pub is_focus: bool,
    pub is_running: bool,
    pub cycle_session: u8,
    pub sessions_per_cycle: u8,
}

impl Default for PomodoroModuleData {
    fn default() -> Self {
        Self {
            remaining_sec: 25 * 60,
            total_sec: 25 * 60,
            is_focus: true,
            is_running: false,
            cycle_session: 1,
            sessions_per_cycle: 4,
        }
    }
}

#[derive(Debug, Clone)]
pub struct PrayerModuleData {
    pub next_name: String,
    pub next_time: String,
    pub diff_text: String,
}

impl Default for PrayerModuleData {
    fn default() -> Self {
        Self {
            next_name: "Dhuhr".into(),
            next_time: "11:46".into(),
            diff_text: "in 2h 5m".into(),
        }
    }
}

#[derive(Debug, Clone)]
pub struct WaterModuleData {
    pub total_ml: u32,
    pub target_ml: u32,
}

impl Default for WaterModuleData {
    fn default() -> Self {
        Self {
            total_ml: 0,
            target_ml: 3000,
        }
    }
}

#[derive(Debug, Clone, Default)]
pub struct TodoModuleData {
    pub top_task: String,
    pub pending_count: usize,
}

#[derive(Debug, Clone)]
pub struct ExtraModulesData {
    pub gpu_usage_pct: Option<u8>,
    pub gpu_temp_c: Option<u8>,
    pub gpu_vram_label: String,
    pub gpu_history: [f32; 6],
    pub storage_drive: String,
    pub storage_free_gb: Option<u32>,
    pub storage_used_pct: u8,
    pub battery_pct: Option<u8>,
    pub battery_charging: bool,
    pub bt_device_name: Option<String>,
    pub bt_device_battery: Option<u8>,
    pub vdesk_current: usize,
    pub vdesk_count: usize,
    pub audio_device_name: String,
    pub master_vol_pct: Option<u8>,
    pub privacy_cam: bool,
    pub privacy_mic: bool,
    pub vpn_connected: bool,
    pub hotspot_on: bool,
    pub event_title: String,
    pub event_sub: String,
    pub event_badge: String,
    pub cal_month_short: String,
    pub cal_day_num: u8,
    pub cal_today_weekday_idx: usize,
    pub cal_week_days: [u8; 7],
    pub world_z1_time: String,
    pub world_z1_city: String,
    pub world_z2_time: String,
    pub world_z2_city: String,
    pub day_progress_pct: u8,
    pub streak_days: u32,
    pub streak_title: String,
    pub streak_checked_today: bool,
    pub countdown_title: String,
    pub countdown_sub: String,
    pub countdown_badge: String,
    pub countdown_ring_pct: u8,
    pub quick_note_text: String,
    pub quick_note_count: usize,
    pub clipboard_latest: String,
    pub clipboard_count: usize,
    pub drop_zone_count: usize,
    pub calc_input: String,
    pub calc_result: String,
    pub screen_time_text: String,
    pub next_class_subject: String,
    pub next_class_sub: String,
    pub next_class_badge: String,
    pub snippet_code: String,
    pub snippet_text: String,
    pub visualizer_bars: [f32; 13],
    pub ambient_label: String,
    pub ambient_playing: bool,
    pub daily_quote: String,
    pub aqi_value: Option<u32>,
    pub aqi_pm25: Option<u32>,
    pub aqi_city: String,
    pub selected_mood: Option<usize>,
    pub eye_rest_sec: u32,
    pub eye_rest_running: bool,
}

impl Default for ExtraModulesData {
    fn default() -> Self {
        Self {
            gpu_usage_pct: None,
            gpu_temp_c: None,
            gpu_vram_label: "N/A".into(),
            gpu_history: [8.0; 6],
            storage_drive: "C:".into(),
            storage_free_gb: None,
            storage_used_pct: 0,
            battery_pct: None,
            battery_charging: false,
            bt_device_name: None,
            bt_device_battery: None,
            vdesk_current: 1,
            vdesk_count: 1,
            audio_device_name: "Speaker / Headset".into(),
            master_vol_pct: None,
            privacy_cam: false,
            privacy_mic: false,
            vpn_connected: false,
            hotspot_on: false,
            event_title: "Team sync".into(),
            event_sub: "14:00 · 4h".into(),
            event_badge: "4h".into(),
            cal_month_short: "NOV".into(),
            cal_day_num: 23,
            cal_today_weekday_idx: 0,
            cal_week_days: [23, 24, 25, 26, 27, 28, 29],
            world_z1_time: "JKT 09:41".into(),
            world_z1_city: "Jakarta".into(),
            world_z2_time: "TYO 11:41".into(),
            world_z2_city: "Tokyo".into(),
            day_progress_pct: 40,
            streak_days: 0,
            streak_title: "Daily Focus".into(),
            streak_checked_today: false,
            countdown_title: "Focus Target".into(),
            countdown_sub: "7 days left".into(),
            countdown_badge: "7d".into(),
            countdown_ring_pct: 77,
            quick_note_text:
                "Press Ctrl + Shift + N anytime to create quick notes directly from notch.".into(),
            quick_note_count: 1,
            clipboard_latest: String::new(),
            clipboard_count: 0,
            drop_zone_count: 0,
            calc_input: "15% of 240".into(),
            calc_result: "36".into(),
            screen_time_text: "0m".into(),
            next_class_subject: String::new(),
            next_class_sub: String::new(),
            next_class_badge: String::new(),
            snippet_code: ";tq".into(),
            snippet_text: "Thank you very much for your help.".into(),
            visualizer_bars: [
                4.0, 6.0, 8.0, 5.0, 7.0, 4.0, 6.0, 5.0, 8.0, 6.0, 4.0, 7.0, 4.0,
            ],
            ambient_label: "Rain".into(),
            ambient_playing: false,
            daily_quote: "Focus on progress, not perfection.".into(),
            aqi_value: None,
            aqi_pm25: None,
            aqi_city: "Bandung".into(),
            selected_mood: None,
            eye_rest_sec: 20 * 60,
            eye_rest_running: false,
        }
    }
}

#[derive(Debug, Clone, Default)]
pub struct TaskbarModulesData {
    pub media: MediaModuleData,
    pub weather: WeatherModuleData,
    pub system_monitor: SystemMonitorData,
    pub network: NetworkModuleData,
    pub pomodoro: PomodoroModuleData,
    pub prayer: PrayerModuleData,
    pub water: WaterModuleData,
    pub focus_dnd: bool,
    pub todo: TodoModuleData,
    pub extra: ExtraModulesData,
}

impl TaskbarModulesData {
    pub fn parity_batch1() -> Self {
        Self {
            media: MediaModuleData {
                title: "Midnight City".into(),
                artist: "M83".into(),
                is_playing: false,
                position_sec: 0.0,
                duration_sec: 0.0,
                thumbnail: None,
            },
            weather: WeatherModuleData {
                city: "Bandung".into(),
                temp_c: 27,
                condition: "Clear".into(),
                is_rain: false,
                humidity: 68,
            },
            system_monitor: SystemMonitorData {
                cpu_pct: None,
                ram_pct: None,
                cpu_history: [8.0; 6],
            },
            network: NetworkModuleData {
                down_mbps: 0.0,
                up_mbps: 0.0,
                ping_ms: None,
                is_online: false,
            },
            pomodoro: PomodoroModuleData::default(),
            prayer: PrayerModuleData::default(),
            water: WaterModuleData {
                total_ml: 1500,
                target_ml: 3000,
            },
            focus_dnd: false,
            todo: TodoModuleData {
                top_task: "Ship native taskbar".into(),
                pending_count: 3,
            },
            extra: ExtraModulesData::default(),
        }
    }
}

pub fn is_supported_custom_module(id: &str) -> bool {
    matches!(
        canonical_module_id(id),
        "sedang_diputar"
            | "kontrol_media"
            | "cuaca"
            | "pantau_sistem"
            | "jaringan"
            | "pomodoro"
            | "waktu_sholat"
            | "water_tracker"
            | "mode_fokus"
            | "to_do_fokus"
            | "gpu_suhu"
            | "penyimpanan"
            | "baterai_daya"
            | "baterai_perangkat"
            | "desktop_virtual"
            | "output_audio"
            | "mixer_suara"
            | "privasi_kamera_mic"
            | "hotspot_vpn"
            | "acara_berikutnya"
            | "kalender_mini"
            | "jam_dunia"
            | "progres_hari"
            | "streak_kebiasaan"
            | "hitung_mundur"
            | "catat_cepat"
            | "clipboard"
            | "drop_zone_mini"
            | "tangkap_layar"
            | "peluncur_cepat"
            | "kalkulator_konverter"
            | "waktu_layar"
            | "jadwal_kelas"
            | "text_snippet"
            | "visualizer"
            | "suara_ambient"
            | "kutipan_harian"
            | "kualitas_udara"
            | "check_in_mood"
            | "istirahat_mata"
    )
}

pub fn measure_custom_module(
    canvas: &GfxCanvas<'_>,
    id: &str,
    view: NavbarModuleView,
    slot_size: f32,
    is_vertical: bool,
    state: &TaskbarState,
) -> SizeF {
    let canon = canonical_module_id(id);
    match canon {
        "sedang_diputar" => {
            media_weather::measure_media_now(canvas, view, slot_size, is_vertical, state)
        }
        "kontrol_media" => media_weather::measure_media_controls(view, slot_size, is_vertical),
        "cuaca" => media_weather::measure_weather(canvas, view, slot_size, is_vertical, state),
        "pantau_sistem" => {
            system_net::measure_system_monitor(canvas, view, slot_size, is_vertical, state)
        }
        "jaringan" => system_net::measure_network(canvas, view, slot_size, is_vertical, state),
        "pomodoro" => {
            productivity_core::measure_pomodoro(canvas, view, slot_size, is_vertical, state)
        }
        "waktu_sholat" => {
            productivity_core::measure_prayer(canvas, view, slot_size, is_vertical, state)
        }
        "water_tracker" => {
            productivity_core::measure_water(canvas, view, slot_size, is_vertical, state)
        }
        "mode_fokus" => {
            productivity_core::measure_focus(canvas, view, slot_size, is_vertical, state)
        }
        "to_do_fokus" => {
            productivity_core::measure_todo(canvas, view, slot_size, is_vertical, state)
        }
        "gpu_suhu" | "penyimpanan" | "baterai_daya" | "baterai_perangkat" | "desktop_virtual"
        | "output_audio" | "mixer_suara" | "privasi_kamera_mic" | "hotspot_vpn" => {
            system_extra::measure_system_extra(canvas, canon, view, slot_size, is_vertical, state)
        }
        "acara_berikutnya" | "kalender_mini" | "jam_dunia" | "progres_hari"
        | "streak_kebiasaan" | "hitung_mundur" | "catat_cepat" | "clipboard" | "drop_zone_mini" => {
            productivity_extra::measure_productivity_extra(
                canvas,
                canon,
                view,
                slot_size,
                is_vertical,
                state,
            )
        }
        "tangkap_layar"
        | "peluncur_cepat"
        | "kalkulator_konverter"
        | "waktu_layar"
        | "jadwal_kelas"
        | "text_snippet" => {
            tools_extra::measure_tools_extra(canvas, canon, view, slot_size, is_vertical, state)
        }
        "visualizer" | "suara_ambient" | "kutipan_harian" | "kualitas_udara" | "check_in_mood"
        | "istirahat_mata" => lifestyle_extra::measure_lifestyle_extra(
            canvas,
            canon,
            view,
            slot_size,
            is_vertical,
            state,
        ),
        _ => SizeF::new(0.0, 0.0),
    }
}

pub fn paint_custom_module(
    canvas: &mut GfxCanvas<'_>,
    id: &str,
    view: NavbarModuleView,
    rect: RectF,
    slot_size: f32,
    pos: NavbarPosition,
    state: &TaskbarState,
    pal: &TaskbarPalette,
    hits: &mut TaskbarHitMap,
) {
    let is_vertical = pos.is_vertical();
    let canon = canonical_module_id(id);
    let is_hovered = state
        .hovered_module_id
        .as_deref()
        .map(|h| canonical_module_id(h) == canon)
        .unwrap_or(false);

    match canon {
        "sedang_diputar" => media_weather::paint_media_now(
            canvas,
            view,
            rect,
            slot_size,
            is_vertical,
            is_hovered,
            state,
            pal,
            hits,
        ),
        "kontrol_media" => media_weather::paint_media_controls(
            canvas,
            view,
            rect,
            slot_size,
            is_vertical,
            is_hovered,
            state,
            pal,
            hits,
        ),
        "cuaca" => media_weather::paint_weather(
            canvas,
            view,
            rect,
            is_vertical,
            is_hovered,
            state,
            pal,
            hits,
        ),
        "pantau_sistem" => system_net::paint_system_monitor(
            canvas,
            view,
            rect,
            is_vertical,
            is_hovered,
            state,
            pal,
            hits,
        ),
        "jaringan" => system_net::paint_network(
            canvas,
            view,
            rect,
            is_vertical,
            is_hovered,
            state,
            pal,
            hits,
        ),
        "pomodoro" => productivity_core::paint_pomodoro(
            canvas,
            view,
            rect,
            slot_size,
            is_vertical,
            is_hovered,
            state,
            pal,
            hits,
        ),
        "waktu_sholat" => productivity_core::paint_prayer(
            canvas,
            view,
            rect,
            is_vertical,
            is_hovered,
            state,
            pal,
            hits,
        ),
        "water_tracker" => productivity_core::paint_water(
            canvas,
            view,
            rect,
            slot_size,
            is_vertical,
            is_hovered,
            state,
            pal,
            hits,
        ),
        "mode_fokus" => productivity_core::paint_focus(
            canvas,
            view,
            rect,
            is_vertical,
            is_hovered,
            state,
            pal,
            hits,
        ),
        "to_do_fokus" => productivity_core::paint_todo(
            canvas,
            view,
            rect,
            is_vertical,
            is_hovered,
            state,
            pal,
            hits,
        ),
        "gpu_suhu" | "penyimpanan" | "baterai_daya" | "baterai_perangkat" | "desktop_virtual"
        | "output_audio" | "mixer_suara" | "privasi_kamera_mic" | "hotspot_vpn" => {
            system_extra::paint_system_extra(
                canvas,
                canon,
                view,
                rect,
                slot_size,
                is_vertical,
                is_hovered,
                state,
                pal,
                hits,
            );
        }
        "acara_berikutnya" | "kalender_mini" | "jam_dunia" | "progres_hari"
        | "streak_kebiasaan" | "hitung_mundur" | "catat_cepat" | "clipboard" | "drop_zone_mini" => {
            productivity_extra::paint_productivity_extra(
                canvas,
                canon,
                view,
                rect,
                slot_size,
                is_vertical,
                is_hovered,
                state,
                pal,
                hits,
            );
        }
        "tangkap_layar"
        | "peluncur_cepat"
        | "kalkulator_konverter"
        | "waktu_layar"
        | "jadwal_kelas"
        | "text_snippet" => {
            tools_extra::paint_tools_extra(
                canvas,
                canon,
                view,
                rect,
                is_vertical,
                is_hovered,
                state,
                pal,
                hits,
            );
        }
        "visualizer" | "suara_ambient" | "kutipan_harian" | "kualitas_udara" | "check_in_mood"
        | "istirahat_mata" => {
            lifestyle_extra::paint_lifestyle_extra(
                canvas,
                canon,
                view,
                rect,
                slot_size,
                is_vertical,
                is_hovered,
                state,
                pal,
                hits,
            );
        }
        _ => {}
    }
}
