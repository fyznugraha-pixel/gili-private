use crate::popovers::ModulePopoverState;
use crate::system::notifications_cal::NotificationsCalendarState;
use crate::system::quick_settings::QuickSettingsState;
use crate::system::search::SearchFlyoutState;
use crate::system::sound_mixer::SoundMixerState;
use crate::system::start_menu::StartMenuState;
use crate::system::tray_flyout::TrayFlyoutState;
use base64::{engine::general_purpose::STANDARD, Engine as _};
use gili_core::i18n::Language;
use gili_native_gfx::{PointF, RectF};
use serde::{Deserialize, Serialize};
use std::sync::Arc;

#[derive(Debug, Clone)]
pub struct FlyoutBitmap {
    pub width: u32,
    pub height: u32,
    pub bgra_premul: Arc<Vec<u8>>,
}

pub fn decode_icon_base64(raw: &str) -> Option<FlyoutBitmap> {
    let b64 = raw.split(',').next_back()?.trim();
    let bytes = STANDARD.decode(b64).ok()?;
    let img = image::load_from_memory(&bytes).ok()?.to_rgba8();
    let (width, height) = img.dimensions();
    let mut bgra = Vec::with_capacity((width * height * 4) as usize);
    for px in img.pixels() {
        let [r, g, b, a] = px.0;
        let af = a as f32 / 255.0;
        bgra.push((b as f32 * af).round() as u8);
        bgra.push((g as f32 * af).round() as u8);
        bgra.push((r as f32 * af).round() as u8);
        bgra.push(a);
    }
    Some(FlyoutBitmap {
        width,
        height,
        bgra_premul: Arc::new(bgra),
    })
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum ModuleViewMode {
    Compact,
    Full,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum ModulePopoverId {
    AcaraBerikutnya,
    ToDoFokus,
    Pomodoro,
    CatatCepat,
    Clipboard,
    WaterTracker,
    PantauSistem,
    Jaringan,
    BateraiDaya,
    OutputAudio,
    DesktopVirtual,
    ModeFokus,
    SedangDiputar,
    Cuaca,
    JamDunia,
    Visualizer,
    KalenderMini,
    StreakKebiasaan,
    TangkapLayar,
    PeluncurCepat,
    GpuSuhu,
    Penyimpanan,
    KontrolMedia,
    KutipanHarian,
    PrivasiKameraMic,
    MixerSuara,
    BateraiPerangkat,
    HotspotVpn,
    HitungMundur,
    KalkulatorKonverter,
    WaktuLayar,
    JadwalKelas,
    TextSnippet,
    DropZoneMini,
    SuaraAmbient,
    ProgresHari,
    WaktuSholat,
    KualitasUdara,
    CheckInMood,
    IstirahatMata,
}

impl ModulePopoverId {
    pub const ALL: [ModulePopoverId; 40] = [
        Self::AcaraBerikutnya,
        Self::ToDoFokus,
        Self::Pomodoro,
        Self::CatatCepat,
        Self::Clipboard,
        Self::WaterTracker,
        Self::PantauSistem,
        Self::Jaringan,
        Self::BateraiDaya,
        Self::OutputAudio,
        Self::DesktopVirtual,
        Self::ModeFokus,
        Self::SedangDiputar,
        Self::Cuaca,
        Self::JamDunia,
        Self::Visualizer,
        Self::KalenderMini,
        Self::StreakKebiasaan,
        Self::TangkapLayar,
        Self::PeluncurCepat,
        Self::GpuSuhu,
        Self::Penyimpanan,
        Self::KontrolMedia,
        Self::KutipanHarian,
        Self::PrivasiKameraMic,
        Self::MixerSuara,
        Self::BateraiPerangkat,
        Self::HotspotVpn,
        Self::HitungMundur,
        Self::KalkulatorKonverter,
        Self::WaktuLayar,
        Self::JadwalKelas,
        Self::TextSnippet,
        Self::DropZoneMini,
        Self::SuaraAmbient,
        Self::ProgresHari,
        Self::WaktuSholat,
        Self::KualitasUdara,
        Self::CheckInMood,
        Self::IstirahatMata,
    ];

    pub fn from_id(raw: &str) -> Option<Self> {
        let key = raw.trim().strip_prefix("module:").unwrap_or(raw.trim()).to_ascii_lowercase();
        Some(match key.as_str() {
            "acara_berikutnya" | "event" => Self::AcaraBerikutnya,
            "to_do_fokus" | "todo" => Self::ToDoFokus,
            "pomodoro" => Self::Pomodoro,
            "catat_cepat" | "quicknote" | "note" => Self::CatatCepat,
            "clipboard" => Self::Clipboard,
            "water_tracker" | "water" => Self::WaterTracker,
            "pantau_sistem" | "system" => Self::PantauSistem,
            "jaringan" | "net" => Self::Jaringan,
            "baterai_daya" | "battery" => Self::BateraiDaya,
            "output_audio" | "audiodevice" | "audio_output" => Self::OutputAudio,
            "desktop_virtual" | "virtual_desktop" => Self::DesktopVirtual,
            "mode_fokus" | "focus" => Self::ModeFokus,
            "sedang_diputar" | "media" => Self::SedangDiputar,
            "cuaca" | "weather" => Self::Cuaca,
            "jam_dunia" | "clock" => Self::JamDunia,
            "visualizer" => Self::Visualizer,
            "kalender_mini" => Self::KalenderMini,
            "streak_kebiasaan" | "streak" => Self::StreakKebiasaan,
            "tangkap_layar" => Self::TangkapLayar,
            "peluncur_cepat" => Self::PeluncurCepat,
            "gpu_suhu" | "suhu_gpu" => Self::GpuSuhu,
            "penyimpanan" => Self::Penyimpanan,
            "kontrol_media" | "media_control" => Self::KontrolMedia,
            "kutipan_harian" | "quote" => Self::KutipanHarian,
            "privasi_kamera_mic" | "privasi_kamera_mik" => Self::PrivasiKameraMic,
            "mixer_suara" | "mixer" => Self::MixerSuara,
            "baterai_perangkat" => Self::BateraiPerangkat,
            "hotspot_vpn" => Self::HotspotVpn,
            "hitung_mundur" | "countdown" => Self::HitungMundur,
            "kalkulator_konverter" => Self::KalkulatorKonverter,
            "waktu_layar" => Self::WaktuLayar,
            "jadwal_kelas" => Self::JadwalKelas,
            "text_snippet" => Self::TextSnippet,
            "drop_zone_mini" | "drop_zone" | "shelf" => Self::DropZoneMini,
            "suara_ambient" => Self::SuaraAmbient,
            "progres_hari" | "day_progress" => Self::ProgresHari,
            "waktu_sholat" | "prayer" => Self::WaktuSholat,
            "kualitas_udara" => Self::KualitasUdara,
            "check_in_mood" => Self::CheckInMood,
            "istirahat_mata" | "eye_rest" => Self::IstirahatMata,
            _ => return None,
        })
    }

    pub fn canonical_id(self) -> &'static str {
        match self {
            Self::AcaraBerikutnya => "acara_berikutnya",
            Self::ToDoFokus => "to_do_fokus",
            Self::Pomodoro => "pomodoro",
            Self::CatatCepat => "catat_cepat",
            Self::Clipboard => "clipboard",
            Self::WaterTracker => "water_tracker",
            Self::PantauSistem => "pantau_sistem",
            Self::Jaringan => "jaringan",
            Self::BateraiDaya => "baterai_daya",
            Self::OutputAudio => "output_audio",
            Self::DesktopVirtual => "desktop_virtual",
            Self::ModeFokus => "mode_fokus",
            Self::SedangDiputar => "sedang_diputar",
            Self::Cuaca => "cuaca",
            Self::JamDunia => "jam_dunia",
            Self::Visualizer => "visualizer",
            Self::KalenderMini => "kalender_mini",
            Self::StreakKebiasaan => "streak_kebiasaan",
            Self::TangkapLayar => "tangkap_layar",
            Self::PeluncurCepat => "peluncur_cepat",
            Self::GpuSuhu => "gpu_suhu",
            Self::Penyimpanan => "penyimpanan",
            Self::KontrolMedia => "kontrol_media",
            Self::KutipanHarian => "kutipan_harian",
            Self::PrivasiKameraMic => "privasi_kamera_mic",
            Self::MixerSuara => "mixer_suara",
            Self::BateraiPerangkat => "baterai_perangkat",
            Self::HotspotVpn => "hotspot_vpn",
            Self::HitungMundur => "hitung_mundur",
            Self::KalkulatorKonverter => "kalkulator_konverter",
            Self::WaktuLayar => "waktu_layar",
            Self::JadwalKelas => "jadwal_kelas",
            Self::TextSnippet => "text_snippet",
            Self::DropZoneMini => "drop_zone_mini",
            Self::SuaraAmbient => "suara_ambient",
            Self::ProgresHari => "progres_hari",
            Self::WaktuSholat => "waktu_sholat",
            Self::KualitasUdara => "kualitas_udara",
            Self::CheckInMood => "check_in_mood",
            Self::IstirahatMata => "istirahat_mata",
        }
    }

    pub fn dimensions(self) -> (f64, f64) {
        match self {
            Self::AcaraBerikutnya => (280.0, 260.0),
            Self::ToDoFokus => (280.0, 278.0),
            Self::Pomodoro => (256.0, 212.0),
            Self::CatatCepat => (280.0, 272.0),
            Self::Clipboard => (280.0, 278.0),
            Self::WaterTracker => (256.0, 178.0),
            Self::PantauSistem => (268.0, 224.0),
            Self::Jaringan => (272.0, 182.0),
            Self::BateraiDaya => (268.0, 162.0),
            Self::OutputAudio => (260.0, 260.0),
            Self::DesktopVirtual => (266.0, 258.0),
            Self::ModeFokus => (264.0, 162.0),
            Self::SedangDiputar => (280.0, 278.0),
            Self::Cuaca => (268.0, 198.0),
            Self::JamDunia => (256.0, 256.0),
            Self::Visualizer => (256.0, 146.0),
            Self::KalenderMini => (256.0, 298.0),
            Self::StreakKebiasaan => (264.0, 238.0),
            Self::TangkapLayar => (256.0, 174.0),
            Self::PeluncurCepat => (272.0, 294.0),
            Self::GpuSuhu => (268.0, 214.0),
            Self::Penyimpanan => (268.0, 246.0),
            Self::KontrolMedia => (256.0, 206.0),
            Self::KutipanHarian => (268.0, 186.0),
            Self::PrivasiKameraMic => (268.0, 192.0),
            Self::MixerSuara => (265.0, 276.0),
            Self::BateraiPerangkat => (272.0, 226.0),
            Self::HotspotVpn => (264.0, 166.0),
            Self::HitungMundur => (264.0, 274.0),
            Self::KalkulatorKonverter => (284.0, 356.0),
            Self::WaktuLayar => (268.0, 244.0),
            Self::JadwalKelas => (276.0, 294.0),
            Self::TextSnippet => (278.0, 284.0),
            Self::DropZoneMini => (268.0, 228.0),
            Self::SuaraAmbient => (268.0, 264.0),
            Self::ProgresHari => (260.0, 228.0),
            Self::WaktuSholat => (268.0, 320.0),
            Self::KualitasUdara => (272.0, 232.0),
            Self::CheckInMood => (276.0, 164.0),
            Self::IstirahatMata => (268.0, 224.0),
        }
    }

    pub fn default_title(self, lang: Language) -> &'static str {
        let is_id = lang == Language::Id;
        match self {
            Self::AcaraBerikutnya => if is_id { "Acara Berikutnya" } else { "Next Event" },
            Self::ToDoFokus => if is_id { "To-Do Fokus" } else { "Focus To-Do" },
            Self::Pomodoro => "Pomodoro Timer",
            Self::CatatCepat => if is_id { "Catat Cepat" } else { "Quick Note" },
            Self::Clipboard => if is_id { "Riwayat Clipboard" } else { "Clipboard History" },
            Self::WaterTracker => "Water Tracker",
            Self::PantauSistem => if is_id { "Pantau Sistem" } else { "System Monitor" },
            Self::Jaringan => if is_id { "Jaringan" } else { "Network" },
            Self::BateraiDaya => if is_id { "Baterai & Daya Sistem" } else { "Battery & Power" },
            Self::OutputAudio => if is_id { "Output Audio" } else { "Audio Output" },
            Self::DesktopVirtual => if is_id { "Desktop Virtual Windows" } else { "Windows Virtual Desktop" },
            Self::ModeFokus => if is_id { "Mode Fokus (Jangan Ganggu)" } else { "Focus Mode (Do Not Disturb)" },
            Self::SedangDiputar => if is_id { "Sedang Diputar" } else { "Now Playing" },
            Self::Cuaca => if is_id { "Cuaca & Lokasi" } else { "Weather & Location" },
            Self::JamDunia => if is_id { "Jam Dunia" } else { "World Clock" },
            Self::Visualizer => if is_id { "Visualizer Spektrum Musik" } else { "Music Spectrum Visualizer" },
            Self::KalenderMini => if is_id { "Kalender Mini" } else { "Mini Calendar" },
            Self::StreakKebiasaan => if is_id { "Streak Kebiasaan" } else { "Habit Streak" },
            Self::TangkapLayar => if is_id { "Tangkap Layar" } else { "Screenshot" },
            Self::PeluncurCepat => if is_id { "Peluncur Cepat" } else { "Quick Launcher" },
            Self::GpuSuhu => if is_id { "Suhu & Performa GPU" } else { "GPU Temp & Performance" },
            Self::Penyimpanan => if is_id { "Penyimpanan Disk" } else { "Disk Storage" },
            Self::KontrolMedia => if is_id { "Kontrol Media" } else { "Media Controls" },
            Self::KutipanHarian => if is_id { "Kutipan Harian" } else { "Daily Quote" },
            Self::PrivasiKameraMic => if is_id { "Privasi Kamera & Mikrofon" } else { "Camera & Mic Privacy" },
            Self::MixerSuara => if is_id { "Mixer Suara Aplikasi" } else { "App Sound Mixer" },
            Self::BateraiPerangkat => if is_id { "Baterai Perangkat Bluetooth" } else { "Bluetooth Device Battery" },
            Self::HotspotVpn => "Hotspot & VPN",
            Self::HitungMundur => if is_id { "Hitung Mundur Target" } else { "Target Countdown" },
            Self::KalkulatorKonverter => if is_id { "Kalkulator & Konverter" } else { "Calculator & Converter" },
            Self::WaktuLayar => if is_id { "Waktu Layar Windows" } else { "Windows Screen Time" },
            Self::JadwalKelas => if is_id { "Jadwal Kelas" } else { "Class Schedule" },
            Self::TextSnippet => "Text Snippet",
            Self::DropZoneMini => "Drop Zone Mini",
            Self::SuaraAmbient => if is_id { "Suara Ambient" } else { "Ambient Sound" },
            Self::ProgresHari => if is_id { "Progres Waktu" } else { "Time Progress" },
            Self::WaktuSholat => if is_id { "Jadwal Sholat" } else { "Prayer Times" },
            Self::KualitasUdara => if is_id { "Indeks Kualitas Udara (AQI)" } else { "Air Quality Index (AQI)" },
            Self::CheckInMood => if is_id { "Check-in Mood Harian" } else { "Daily Mood Check-in" },
            Self::IstirahatMata => if is_id { "Istirahat Mata (20-20-20)" } else { "Eye Rest (20-20-20)" },
        }
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum SliderTarget {
    Brightness,
    MasterVolume,
    AppVolume(u32),
    MediaSeek,
    AmbientVolume,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum FlyoutAction {
    SwitchTarget(String),
    LaunchApp {
        target_path: String,
        lnk_path: Option<String>,
        arguments: Option<String>,
    },
    OpenRecentFile(String),
    SystemTarget(String),
    OpenUrl(String),
    TogglePowerMenu,
    PowerAction(String),
    ClearSearch,
    SelectSearchTab(String),
    SelectSearchResult(usize),
    ActivateSearchSelected,
    FocusInput(String),
    SubmitInput(String),
    MediaPrev,
    MediaToggle,
    MediaNext,
    MediaSeekPct(u8),
    ToggleWifi,
    ToggleBluetooth,
    ToggleAirplane,
    ToggleBatterySaver,
    ToggleNightLight,
    ToggleHotspot,
    ToggleDnd,
    ToggleAccessibility(String),
    ConnectWifi(String),
    ConnectWifiPassword {
        ssid: String,
        password: String,
    },
    RescanWifi,
    OpenSubmenu(String),
    CloseSubmenu,
    SelectQuickTilePage(u8),
    BrightnessSet(u8),
    VolumeSet(u8),
    ToggleMasterMute,
    SelectAudioEndpoint(String),
    OpenSoundSettings(String),
    AppVolumeSet(u32, u8),
    ToggleAppMute(u32),
    ClearAllNotifications,
    DismissNotification(String),
    ActivateNotification {
        app_name: String,
        aumid: Option<String>,
        body: String,
    },
    ToggleCalendarCollapse,
    PrevMonth,
    NextMonth,
    JumpToday,
    AdjustFocusMinutes(i32),
    ToggleFocusSession,
    RefreshTray,
    OpenNativeTrayOverflow,
    TrayItemClick {
        pid: u32,
        tray_item_id: Option<String>,
        hwnd: Option<isize>,
    },
    TrayItemContextMenu {
        pid: u32,
        tray_item_id: Option<String>,
        x: i32,
        y: i32,
    },
    TrayItemClose {
        pid: u32,
        process_name: String,
    },
    SwitchModuleView {
        module_id: ModulePopoverId,
        view: ModuleViewMode,
    },
    PopoverAction {
        module_id: ModulePopoverId,
        action: String,
    },
    CopyText(String),
    OpenNotchTab(String),
    TriggerFileExplorer,
    TriggerTaskManager,
    TriggerFullscreenScreenshot,
    TriggerSnippingTool,
    Consume,
    CloseFlyout,
}

#[derive(Debug, Clone)]
pub struct FlyoutHitEntry {
    pub rect: RectF,
    pub action: FlyoutAction,
    pub right_action: Option<FlyoutAction>,
    pub slider: Option<SliderTarget>,
    pub hover_key: Option<String>,
}

#[derive(Debug, Clone, Default)]
pub struct FlyoutHitMap {
    pub items: Vec<FlyoutHitEntry>,
    pub max_scroll_y: f32,
    pub viewport_h: f32,
    clip_stack: Vec<RectF>,
}

fn intersect_rect(a: RectF, b: RectF) -> Option<RectF> {
    let x1 = a.x.max(b.x);
    let y1 = a.y.max(b.y);
    let x2 = a.right().min(b.right());
    let y2 = a.bottom().min(b.bottom());
    if x2 > x1 && y2 > y1 {
        Some(RectF::new(x1, y1, x2 - x1, y2 - y1))
    } else {
        None
    }
}

impl FlyoutHitMap {
    pub fn push_clip(&mut self, rect: RectF) {
        let next = match self.clip_stack.last().copied() {
            Some(prev) => intersect_rect(prev, rect).unwrap_or(RectF::new(0.0, 0.0, 0.0, 0.0)),
            None => rect,
        };
        self.clip_stack.push(next);
    }

    pub fn pop_clip(&mut self) {
        self.clip_stack.pop();
    }

    pub fn push(&mut self, rect: RectF, action: FlyoutAction) {
        self.push_full(rect, action, None, None, None);
    }

    pub fn push_hover(&mut self, rect: RectF, action: FlyoutAction, hover_key: impl Into<String>) {
        self.push_full(rect, action, None, None, Some(hover_key.into()));
    }

    pub fn push_slider(&mut self, rect: RectF, action: FlyoutAction, slider: SliderTarget) {
        self.push_full(rect, action, None, Some(slider), None);
    }

    pub fn push_full(
        &mut self,
        rect: RectF,
        action: FlyoutAction,
        right_action: Option<FlyoutAction>,
        slider: Option<SliderTarget>,
        hover_key: Option<String>,
    ) {
        let clipped = match self.clip_stack.last().copied() {
            Some(clip) => match intersect_rect(rect, clip) {
                Some(r) => r,
                None => return,
            },
            None => rect,
        };
        self.items.push(FlyoutHitEntry {
            rect: clipped,
            action,
            right_action,
            slider,
            hover_key,
        });
    }

    pub fn hit_test(&self, pt: PointF) -> Option<&FlyoutHitEntry> {
        self.items.iter().rev().find(|e| {
            pt.x >= e.rect.x
                && pt.x <= e.rect.right()
                && pt.y >= e.rect.y
                && pt.y <= e.rect.bottom()
        })
    }
}

#[derive(Debug, Clone, Default)]
pub struct FlyoutUiRuntime {
    pub hovered_key: Option<String>,
    pub scroll_y: f32,
    pub active_input_id: Option<String>,
    pub confirm_power_action: Option<String>,
    pub confirm_clear_notifs: bool,
    pub status_banner: Option<String>,
    pub copied_key: Option<String>,
}

impl FlyoutUiRuntime {
    pub fn is_hovered(&self, key: &str) -> bool {
        self.hovered_key.as_deref() == Some(key)
    }

    pub fn reset_transient(&mut self) {
        self.hovered_key = None;
        self.scroll_y = 0.0;
        self.confirm_power_action = None;
        self.confirm_clear_notifs = false;
        self.status_banner = None;
        self.copied_key = None;
    }
}

#[derive(Debug, Clone)]
pub enum FlyoutViewState {
    Start(StartMenuState),
    Search(SearchFlyoutState),
    QuickSettings(QuickSettingsState),
    SoundMixer(SoundMixerState),
    NotificationsCalendar(NotificationsCalendarState),
    Tray(TrayFlyoutState),
    ModulePopover(ModulePopoverState),
}
