#include "core/dock_modules.h"
#include "core/i18n.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <unordered_map>

namespace gili {

namespace {

std::string to_lower_ascii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

const std::vector<CatalogModuleTheme>& catalog_table() {
    static const std::vector<CatalogModuleTheme> kThemes = {
        // 1..6 Produktif
        { "acara_berikutnya", "Acara berikutnya", "Upcoming Events", "Rapat tim", "14:00 · 25m", "25m",
          0x1d4ed8, 0x1e40af, 0x172554, 0x38bdf8, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Calendar },
        { "to_do_fokus", "To-Do fokus", "Focus To-Do", "Tubes SIA BAB 1", "3 tugas", "3",
          0x6b1d30, 0x881d38, 0x4a1222, 0xff5a5f, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::CheckCircle },
        { "pomodoro", "Pomodoro", "Pomodoro", "17:40", "Fokus 2/4", "17m",
          0x7c2d12, 0xb4472a, 0x5c1c14, 0xfb7185, false, false, 2, ModuleVisualKind::RingGauge, ModuleIconKind::Timer },
        { "catat_cepat", "Catat cepat", "Quick Note", "Catat ide...", "Ctrl+Alt+5", "Note",
          0x2d2719, 0x262116, 0x201c14, 0xfacc15, false, true, 2, ModuleVisualKind::IconText, ModuleIconKind::Note },
        { "clipboard", "Clipboard", "Clipboard", "INV-2026-1024", "Disalin barusan", "+4",
          0x3b3773, 0x4c468f, 0x2d295c, 0x818cf8, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Clipboard },
        { "water_tracker", "Water tracker", "Water Tracker", "1,2 / 2 L", "Minum lagi", "60%",
          0x1b6b83, 0x185f77, 0x16546b, 0x38bdf8, false, true, 2, ModuleVisualKind::RingGauge, ModuleIconKind::Droplet },

        // 7..12 Sistem
        { "pantau_sistem", "Pantau sistem", "System Monitor", "CPU 34%", "RAM 61%", "34%",
          0x0b241d, 0x091c17, 0x071411, 0x34d399, false, true, 3, ModuleVisualKind::AreaSparkline, ModuleIconKind::Cpu },
        { "jaringan", "Jaringan", "Network", "\xE2\x86\x93 12M", "\xE2\x86\x91 2M", "12M",
          0x0b2942, 0x091f34, 0x071626, 0x38bdf8, false, true, 3, ModuleVisualKind::AreaSparkline, ModuleIconKind::Wifi },
        { "baterai_daya", "Baterai & daya", "Battery & Power", "87%", "3j 40m", "87%",
          0x092c1d, 0x14532d, 0x071d14, 0x22c55e, false, false, 3, ModuleVisualKind::RingGauge, ModuleIconKind::Battery },
        { "output_audio", "Output audio", "Audio Output", "Headset", "Output", "Out",
          0x9ca3af, 0xcbd5e1, 0x64748b, 0x0f172a, true, false, 3, ModuleVisualKind::IconText, ModuleIconKind::Speaker },
        { "desktop_virtual", "Desktop virtual", "Virtual Desktop", "Desktop 2", "dari 3", "D2",
          0x27446b, 0x3b638f, 0x1d3454, 0x60a5fa, false, false, 3, ModuleVisualKind::DesktopPager, ModuleIconKind::Desktop },
        { "mode_fokus", "Mode fokus", "Focus Mode", "Fokus", "Sampai 15.00", "On",
          0x281959, 0x3c2485, 0x1c1240, 0x6d4aff, false, false, 3, ModuleVisualKind::TogglePill, ModuleIconKind::Moon },

        // 13..16 Media & estetika
        { "sedang_diputar", "Sedang diputar", "Now Playing", "Lagu Favorit", "Lirik tampil di sini", "Play",
          0x4c1122, 0x70192f, 0x290b16, 0xf472b6, false, false, 2, ModuleVisualKind::MediaNowPlaying, ModuleIconKind::Music },
        { "cuaca", "Cuaca", "Weather", "29\xC2\xB0", "Cerah", "29\xC2\xB0",
          0x2b64b8, 0x5b89c9, 0x9e8d84, 0xfbbf24, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::CloudSun },
        { "jam_dunia", "Jam dunia", "World Clock", "01:30", "Tokyo (+2j)", "TYO",
          0x0f172a, 0x1e293b, 0x475569, 0xfb923c, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Globe },
        { "visualizer", "Visualizer", "Audio Visualizer", "Visualizer", "Live Audio", "EQ",
          0x2b103f, 0x6b1d6d, 0x171b3d, 0xe879f9, false, false, 2, ModuleVisualKind::AudioSpectrum, ModuleIconKind::Waveform },

        // 17..20 Produktif
        { "kalender_mini", "Kalender mini", "Mini Calendar", "Jumat, 4 Des", "Minggu 49", "04",
          0x202024, 0x1c1c20, 0x18181b, 0xef4444, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::CalendarGrid },
        { "streak_kebiasaan", "Streak kebiasaan", "Habit Streak", "12 Hari", "Streak aktif", "12",
          0x6b3410, 0x9a4a16, 0x4a2109, 0xfb923c, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Flame },
        { "tangkap_layar", "Tangkap layar", "Screenshot", "Snip Layar", "Win+Shift+S", "SS",
          0x4b5563, 0x374151, 0x1f2937, 0xe2e8f0, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Camera },
        { "peluncur_cepat", "Peluncur cepat", "Quick Launcher", "Peluncur", "4 app", "4",
          0x27272a, 0x3f3f46, 0x18181b, 0xc084fc, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Launcher },

        // 21..22 Sistem
        { "gpu_suhu", "GPU & suhu", "GPU & Temp", "54\xC2\xB0" "C", "GPU 28%", "54\xC2\xB0",
          0x5c2c0e, 0x7c3f16, 0x2b1307, 0xfb923c, false, false, 3, ModuleVisualKind::AreaSparkline, ModuleIconKind::Thermometer },
        { "penyimpanan", "Penyimpanan", "Storage", "182 GB", "Drive C:", "68%",
          0x1b2230, 0x273044, 0x131822, 0x38bdf8, false, false, 3, ModuleVisualKind::IconText, ModuleIconKind::HardDrive },

        // 23..24 Media & estetika
        { "kontrol_media", "Kontrol media", "Media Controls", "Media", "Kontrol", "Play",
          0x252834, 0x34394a, 0x191c25, 0xe2e8f0, false, false, 2, ModuleVisualKind::MediaControls, ModuleIconKind::Play },
        { "kutipan_harian", "Kutipan harian", "Daily Quote", "Fokus pada satu hal", "Kutipan hari ini", "Q",
          0x4b3f35, 0x5c4d41, 0x342b24, 0xfbbf24, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Quote },

        // 25..28 Sistem
        { "privasi_kamera_mic", "Privasi kamera & mic", "Camera & Mic Privacy", "Cam", "Mic", "OK",
          0x24272c, 0x2f333a, 0x1a1d22, 0x4ade80, false, false, 3, ModuleVisualKind::PrivacyIndicator, ModuleIconKind::Shield },
        { "mixer_suara", "Mixer suara", "Volume Mixer", "Mixer", "4 app", "75%",
          0x272a34, 0x22242d, 0x1c1e26, 0xa78bfa, false, true, 3, ModuleVisualKind::VolumeBars, ModuleIconKind::Sliders },
        { "baterai_perangkat", "Baterai perangkat", "Device Battery", "Mouse 82%", "Headset 65%", "92%",
          0x102620, 0x15352c, 0x0c1b18, 0x34d399, false, false, 3, ModuleVisualKind::RingGauge, ModuleIconKind::Headphones },
        { "hotspot_vpn", "Hotspot & VPN", "Hotspot & VPN", "VPN", "Singapore", "VPN",
          0x0d2e3d, 0x114357, 0x091f2a, 0x34d399, false, false, 3, ModuleVisualKind::TogglePill, ModuleIconKind::Radio },

        // 29..34 Produktif
        { "hitung_mundur", "Hitung mundur", "Countdown", "H-7", "Target Fokus", "H-7",
          0x1e1b6e, 0x312e81, 0x171554, 0xa5b4fc, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Hourglass },
        { "kalkulator_konverter", "Kalkulator & konverter", "Calculator & Converter", "1.250", "Konversi", "=",
          0x242428, 0x1c1c1e, 0x141416, 0xff9500, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Calculator },
        { "waktu_layar", "Waktu layar", "Screen Time", "4j 15m", "Hari ini", "4j",
          0x162938, 0x1e3a4c, 0x111e2a, 0x38bdf8, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Clock },
        { "jadwal_kelas", "Jadwal kelas", "Class Schedule", "Basis Data", "13:00 · R.302", "SBD",
          0x172554, 0x1e3a8a, 0x0f1b3d, 0x38bdf8, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Book },
        { "text_snippet", "Text snippet", "Text Snippets", "Snippet", "6 template", "</>",
          0x182a2c, 0x1f3a3c, 0x122022, 0x34d399, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Code },
        { "drop_zone_mini", "Drop Zone mini", "Mini Drop Zone", "Drop Zone", "3 file", "3",
          0x1e3a8a, 0x2563eb, 0x1d4ed8, 0x93c5fd, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Inbox },

        // 35..36 Media & estetika
        { "suara_ambient", "Suara ambient", "Ambient Sound", "Hujan Ringan", "45%", "Amb",
          0x1b2847, 0x2a3d66, 0x141e38, 0x7dd3fc, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Wind },
        { "progres_hari", "Progres hari", "Day Progress", "64% Hari", "8j 30m", "64%",
          0x3c65a6, 0x7d86a8, 0xc79a82, 0xfbbf24, false, false, 2, ModuleVisualKind::RingGauge, ModuleIconKind::Sun },

        // 37..40 Gaya hidup
        { "waktu_sholat", "Waktu sholat", "Prayer Times", "Ashar 15:18", "42m", "15:18",
          0x164e4d, 0x1e3a5f, 0x2b3563, 0x5eead4, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Crescent },
        { "kualitas_udara", "Kualitas udara", "Air Quality", "AQI 42 · Baik", "PM2.5 9.8", "42",
          0x0d5c46, 0x157a5d, 0x0a4031, 0x34d399, false, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Leaf },
        { "check_in_mood", "Check-in mood", "Mood Check-in", "Tenang", "Mood hari ini", "Good",
          0xfde6c4, 0xf5d0dc, 0xc8b6f0, 0xec4899, true, false, 2, ModuleVisualKind::IconText, ModuleIconKind::Smile },
        { "istirahat_mata", "Istirahat mata", "Eye Rest", "14 mnt", "20-20-20", "14m",
          0x5e8f81, 0x7aa899, 0x4d7c70, 0xd1fae5, false, false, 2, ModuleVisualKind::RingGauge, ModuleIconKind::Eye },
        { "kuota_ai", "Kuota AI", "AI Quota", "AI 84%", "CL 78 · AG 92 · CX 82", "84%",
          0x16203a, 0x1e3252, 0x0f172a, 0x38bdf8, false, false, 2, ModuleVisualKind::RingGauge, ModuleIconKind::Cpu },
    };
    return kThemes;
}

int gregorian_to_jdn(int y, int m, int d) {
    int a = (14 - m) / 12;
    int y2 = y + 4800 - a;
    int m2 = m + 12 * a - 3;
    return d + (153 * m2 + 2) / 5 + 365 * y2 + y2 / 4 - y2 / 100 + y2 / 400 - 32045;
}

std::string next_holiday_countdown_label(int year, int month, int day, bool id_ui) {
    struct FixedHoliday {
        int month;
        int day;
        const char* name_en;
        const char* name_id;
    };
    static const FixedHoliday kHolidays[] = {
        { 1,  1, "New Year",         "Tahun Baru"     },
        { 5,  1, "Labor Day",        "Hari Buruh"     },
        { 6,  1, "Pancasila Day",    "Hari Pancasila" },
        { 8, 17, "Independence Day", "Hari Merdeka"   },
        { 12, 25, "Christmas",       "Natal"          },
    };
    const int today_jdn = gregorian_to_jdn(year, month, day);
    int best_days = 9999;
    const FixedHoliday* best = nullptr;
    for (const auto& h : kHolidays) {
        int target_jdn = gregorian_to_jdn(year, h.month, h.day);
        if (target_jdn < today_jdn) {
            target_jdn = gregorian_to_jdn(year + 1, h.month, h.day);
        }
        int diff = target_jdn - today_jdn;
        if (diff < best_days) {
            best_days = diff;
            best = &h;
        }
    }
    if (!best || best_days > 60) {
        return id_ui ? "Tidak ada acara" : "No events";
    }
    const char* name = id_ui ? best->name_id : best->name_en;
    char buf[64]{};
    if (best_days == 0) {
        std::snprintf(buf, sizeof(buf), id_ui ? "Hari ini \xC2\xB7 %s" : "Today \xC2\xB7 %s", name);
    } else if (best_days == 1) {
        std::snprintf(buf, sizeof(buf), id_ui ? "Besok \xC2\xB7 %s" : "Tomorrow \xC2\xB7 %s", name);
    } else {
        std::snprintf(buf, sizeof(buf), id_ui ? "%dh ke %s" : "%dd to %s", best_days, name);
    }
    return buf;
}

} // namespace

LocalCalendarLabels current_local_calendar_labels() {
    static const char* kMonthsUpperId[12] = {
        "JAN", "FEB", "MAR", "APR", "MEI", "JUN",
        "JUL", "AGU", "SEP", "OKT", "NOV", "DES"
    };
    static const char* kMonthsUpperEn[12] = {
        "JAN", "FEB", "MAR", "APR", "MAY", "JUN",
        "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"
    };
    static const char* kDaysFullId[7] = { "Minggu", "Senin", "Selasa", "Rabu", "Kamis", "Jumat", "Sabtu" };
    static const char* kDaysFullEn[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };

    SYSTEMTIME st{};
    GetLocalTime(&st);
    const int m = std::clamp<int>(st.wMonth - 1, 0, 11);
    const int dow = std::clamp<int>(st.wDayOfWeek, 0, 6);
    const int day = static_cast<int>(st.wDay);
    const bool id_ui = is_id_ui();

    LocalCalendarLabels out;
    out.month_short = id_ui ? kMonthsUpperId[m] : kMonthsUpperEn[m];

    char day_buf[8]{};
    std::snprintf(day_buf, sizeof(day_buf), "%02d", day);
    out.day_num = day_buf;

    out.primary_text = id_ui ? kDaysFullId[dow] : kDaysFullEn[dow];
    out.secondary_text = next_holiday_countdown_label(static_cast<int>(st.wYear), static_cast<int>(st.wMonth), day, id_ui);
    return out;
}

bool is_builtin_dock_module_id(const std::string& id) {
    return id == "start"
        || id == "search"
        || id == "startSearch"
        || id == "pinnedApps"
        || id == "runningApps"
        || id == "hiddenTray"
        || id == "systemIcons"
        || id == "notifications"
        || id == "clockDate";
}

std::string canonicalize_catalog_module_id(const std::string& id) {
    static const std::unordered_map<std::string, std::string> kAliases = {
        { "event", "acara_berikutnya" },
        { "todo", "to_do_fokus" },
        { "quicknote", "catat_cepat" },
        { "water", "water_tracker" },
        { "system", "pantau_sistem" },
        { "net", "jaringan" },
        { "battery", "baterai_daya" },
        { "audiodevice", "output_audio" },
        { "audio_output", "output_audio" },
        { "virtual_desktop", "desktop_virtual" },
        { "focus", "mode_fokus" },
        { "media", "sedang_diputar" },
        { "weather", "cuaca" },
        { "clock", "jam_dunia" },
        { "streak", "streak_kebiasaan" },
        { "suhu_gpu", "gpu_suhu" },
        { "media_control", "kontrol_media" },
        { "quote", "kutipan_harian" },
        { "privasi_kamera_mik", "privasi_kamera_mic" },
        { "mixer", "mixer_suara" },
        { "prayer", "waktu_sholat" },
        { "dropzone", "drop_zone_mini" },
        { "ai_quota", "kuota_ai" },
        { "ai_token", "kuota_ai" },
        { "token_ai", "kuota_ai" },
    };
    std::string lower = to_lower_ascii(id);
    auto it = kAliases.find(lower);
    return (it != kAliases.end()) ? it->second : lower;
}

const CatalogModuleTheme* find_catalog_module_theme(const std::string& id) {
    const std::string canonical = canonicalize_catalog_module_id(id);
    for (const auto& t : catalog_table()) {
        if (canonical == t.id) return &t;
    }
    return nullptr;
}

const char* localized_catalog_module_name(const CatalogModuleTheme& t) {
    return is_id_ui() ? t.name : t.name_en;
}

const std::vector<CatalogModuleTheme>& all_catalog_module_themes() {
    return catalog_table();
}

ModuleSnapshot make_default_module_snapshot(const std::string& id) {
    const std::string canonical = canonicalize_catalog_module_id(id);
    const auto* t = find_catalog_module_theme(canonical);
    ModuleSnapshot s{};
    s.id = canonical;
    if (!t) {
        s.primary_text = id;
        s.compact_text = id.substr(0, std::min<size_t>(4, id.size()));
        s.tooltip = id;
        return s;
    }

    s.primary_text = tr_live_text(t->default_primary);
    s.secondary_text = tr_live_text(t->default_secondary);
    s.compact_text = tr_live_text(t->default_compact);
    s.tooltip = std::string(localized_catalog_module_name(*t)) + ": " + s.primary_text;

    if (canonical == "kalender_mini") {
        const auto cal = current_local_calendar_labels();
        s.primary_text = cal.primary_text;
        s.secondary_text = cal.secondary_text;
        s.compact_text = cal.day_num;
        s.tooltip = std::string(localized_catalog_module_name(*t)) + ": " + s.primary_text;
    } else if (!is_id_ui()) {
        if (canonical == "acara_berikutnya") { s.primary_text = "Team sync"; s.secondary_text = "14:00 · 25m"; }
        else if (canonical == "to_do_fokus") { s.primary_text = "Focus task"; s.secondary_text = "3 tasks"; }
        else if (canonical == "pomodoro") { s.secondary_text = "Focus 2/4"; }
        else if (canonical == "catat_cepat") { s.primary_text = "Quick note..."; }
        else if (canonical == "clipboard") { s.secondary_text = "Copied just now"; }
        else if (canonical == "water_tracker") { s.primary_text = "1.2 / 2 L"; s.secondary_text = "Drink more"; }
        else if (canonical == "baterai_daya") { s.secondary_text = "3h 40m"; }
        else if (canonical == "desktop_virtual") { s.secondary_text = "of 3"; }
        else if (canonical == "mode_fokus") { s.primary_text = "Focus"; s.secondary_text = "Until 15:00"; }
        else if (canonical == "sedang_diputar") { s.primary_text = "Now Playing"; s.secondary_text = "Play music"; }
        else if (canonical == "cuaca") { s.secondary_text = "Clear"; }
        else if (canonical == "jam_dunia") { s.secondary_text = "Tokyo (+2h)"; }
        else if (canonical == "streak_kebiasaan") { s.primary_text = "12 Days"; s.secondary_text = "Active streak"; }
        else if (canonical == "tangkap_layar") { s.primary_text = "Screen Snip"; }
        else if (canonical == "peluncur_cepat") { s.primary_text = "Launcher"; s.secondary_text = "4 apps"; }
        else if (canonical == "kontrol_media") { s.secondary_text = "Controls"; }
        else if (canonical == "kutipan_harian") { s.primary_text = "Focus on one thing"; s.secondary_text = "Daily quote"; }
        else if (canonical == "mixer_suara") { s.secondary_text = "4 apps"; }
        else if (canonical == "hitung_mundur") { s.primary_text = "7d"; s.secondary_text = "Focus Target"; s.compact_text = "7d"; }
        else if (canonical == "kalkulator_konverter") { s.secondary_text = "Convert"; }
        else if (canonical == "waktu_layar") { s.primary_text = "4h 15m"; s.secondary_text = "Today"; s.compact_text = "4h"; }
        else if (canonical == "jadwal_kelas") { s.primary_text = "Databases"; s.secondary_text = "13:00 · Rm 302"; }
        else if (canonical == "text_snippet") { s.secondary_text = "6 templates"; }
        else if (canonical == "drop_zone_mini") { s.secondary_text = "3 files"; }
        else if (canonical == "suara_ambient") { s.primary_text = "Light Rain"; }
        else if (canonical == "progres_hari") { s.primary_text = "64% Day"; s.secondary_text = "8h 30m"; }
        else if (canonical == "waktu_sholat") { s.primary_text = "Asr 15:18"; }
        else if (canonical == "kualitas_udara") { s.primary_text = "AQI 42 · Good"; }
        else if (canonical == "check_in_mood") { s.primary_text = "Calm"; s.secondary_text = "Today's mood"; }
        else if (canonical == "istirahat_mata") { s.primary_text = "14 min"; }
        else if (canonical == "kuota_ai") { s.tooltip = "AI Quota: " + s.primary_text; }
    }

    if (canonical == "pomodoro") {
        s.progress = 0.70f;
        s.active = true;
    } else if (canonical == "water_tracker") {
        s.progress = 0.60f;
    } else if (canonical == "baterai_daya") {
        s.progress = 0.87f;
    } else if (canonical == "baterai_perangkat") {
        s.progress = 0.82f;
    } else if (canonical == "progres_hari") {
        s.progress = 0.64f;
    } else if (canonical == "istirahat_mata") {
        s.progress = 0.72f;
    } else if (canonical == "kuota_ai") {
        s.progress = 0.84f;
        s.bars = { 0.78f, 0.92f, 0.82f };
        s.active_index = 7;
        s.total_count = 3;
        s.has_items = true;
        s.items = {
            { "claude", "78%", "0.78", false },
            { "antigravity", "92%", "0.92", false },
            { "codex", "82%", "0.82", false },
        };
        s.active = true;
    } else if (canonical == "penyimpanan") {
        s.progress = 0.64f;
    } else if (canonical == "pantau_sistem") {
        s.bars = { 0.24f, 0.36f, 0.31f, 0.45f, 0.38f, 0.52f, 0.41f, 0.34f, 0.48f, 0.37f, 0.33f, 0.34f };
    } else if (canonical == "jaringan") {
        s.bars = { 0.18f, 0.25f, 0.42f, 0.36f, 0.58f, 0.44f, 0.30f, 0.51f, 0.47f, 0.35f, 0.40f, 0.45f };
    } else if (canonical == "gpu_suhu") {
        s.bars = { 0.44f, 0.46f, 0.48f, 0.52f, 0.50f, 0.55f, 0.54f, 0.53f, 0.56f, 0.54f, 0.52f, 0.54f };
    } else if (canonical == "visualizer") {
        s.active = true;
        s.bars = { 0.28f, 0.54f, 0.78f, 0.62f, 0.86f, 0.48f, 0.70f, 0.92f,
                   0.66f, 0.50f, 0.80f, 0.58f, 0.42f, 0.64f, 0.36f, 0.26f };
    } else if (canonical == "sedang_diputar") {
        s.active = true;
        s.bars = { 0.35f, 0.82f, 0.55f, 0.94f, 0.46f };
    } else if (canonical == "kontrol_media") {
        s.active = true;
    } else if (canonical == "mode_fokus" || canonical == "hotspot_vpn") {
        s.active = true;
    } else if (canonical == "desktop_virtual") {
        s.active_index = 1;
        s.total_count = 3;
    } else if (canonical == "mixer_suara") {
        s.bars = { 0.78f, 0.55f, 0.88f, 0.42f };
    } else if (canonical == "acara_berikutnya") {
        s.badge_text = "25m";
    } else if (canonical == "to_do_fokus") {
        s.badge_text = "3";
        s.badge_color = "#ef4444";
    } else if (canonical == "clipboard") {
        s.badge_text = "+4";
    }
    return s;
}

} // namespace gili
