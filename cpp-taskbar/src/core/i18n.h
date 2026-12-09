#pragma once

#include <atomic>
#include <string>

namespace gili {

inline std::atomic<bool>& ui_lang_is_id_flag() {
    static std::atomic<bool> flag{ false };
    return flag;
}

inline void set_ui_language(const std::string& lang) {
    const bool is_id = (lang == "id" || lang == "ID" || lang == "id-ID");
    ui_lang_is_id_flag().store(is_id, std::memory_order_relaxed);
}

inline bool is_id_ui() {
    return ui_lang_is_id_flag().load(std::memory_order_relaxed);
}

inline const char* tr(const char* id_text, const char* en_text) {
    return is_id_ui() ? id_text : en_text;
}

inline const wchar_t* trw(const wchar_t* id_text, const wchar_t* en_text) {
    return is_id_ui() ? id_text : en_text;
}

inline std::string tr_live_text(const std::string& raw) {
    if (is_id_ui() || raw.empty()) return raw;
    if (raw == "Fokus Aktif") return "Focus On";
    if (raw == "Mode Fokus") return "Focus Mode";
    if (raw == "DND aktif") return "DND active";
    if (raw == "Nonaktif") return "Off";
    if (raw == "Mode baterai") return "Battery mode";
    if (raw == "Mengisi daya") return "Charging";
    if (raw == "Penuh") return "Full";
    if (raw == "Tidak ada media") return "No media";
    if (raw == "Sedang diputar") return "Now playing";
    if (raw == "Putar musik") return "Play music";
    if (raw == "Diputar") return "Playing";
    if (raw == "Jeda") return "Paused";
    if (raw == "Gerimis") return "Drizzle";
    if (raw == "Cerah") return "Clear";
    if (raw == "Cerah Berawan") return "Partly Cloudy";
    if (raw == "Berawan") return "Cloudy";
    if (raw == "Hujan") return "Rain";
    if (raw == "Hujan Ringan") return "Light Rain";
    if (raw == "Hujan Deras") return "Heavy Rain";
    if (raw == "Badai Petir") return "Thunderstorm";
    if (raw == "Berkabut") return "Foggy";
    if (raw == "Kamera & Mikrofon aman (tidak dipakai)") return "Camera & Mic idle";

    std::string out = raw;
    auto replace_all = [&](const std::string& from, const std::string& to) {
        size_t pos = 0;
        while ((pos = out.find(from, pos)) != std::string::npos) {
            out.replace(pos, from.size(), to);
            pos += to.size();
        }
    };
    replace_all("% hari", "% day");
    replace_all("% Hari", "% Day");
    replace_all("j tersisa", "h left");
    replace_all("m tersisa", "m left");
    replace_all(" tersisa", " left");
    replace_all(" aplikasi", " apps");
    replace_all(" perangkat", " devices");
    replace_all(" tugas", " tasks");
    replace_all(" catatan", " notes");
    replace_all(" pintasan", " shortcuts");
    replace_all(" jadwal", " classes");
    return out;
}

} // namespace gili
