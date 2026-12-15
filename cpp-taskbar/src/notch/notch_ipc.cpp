#include "notch/notch_ipc.h"
#include "core/i18n.h"
#include "notch/notch_geometry.h"
#include "notch/notch_tab_order.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace gili {

namespace {

std::string to_lower_ascii(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

D2D1_COLOR_F color_for_app_name(const std::string& app) {
    const std::string lo = to_lower_ascii(app);
    if (lo.find("whatsapp") != std::string::npos) return D2D1::ColorF(0.15f, 0.83f, 0.40f, 1.0f);
    if (lo.find("spotify") != std::string::npos) return D2D1::ColorF(0.11f, 0.73f, 0.33f, 1.0f);
    if (lo.find("discord") != std::string::npos) return D2D1::ColorF(0.35f, 0.40f, 0.95f, 1.0f);
    if (lo.find("telegram") != std::string::npos) return D2D1::ColorF(0.16f, 0.67f, 0.93f, 1.0f);
    if (lo.find("youtube") != std::string::npos || lo.find("gmail") != std::string::npos) {
        return D2D1::ColorF(0.94f, 0.27f, 0.27f, 1.0f);
    }
    if (lo.find("code") != std::string::npos || lo.find("edge") != std::string::npos || lo.find("chrome") != std::string::npos) {
        return D2D1::ColorF(0.23f, 0.51f, 0.96f, 1.0f);
    }
    if (lo.find("slack") != std::string::npos || lo.find("calendar") != std::string::npos) {
        return D2D1::ColorF(0.96f, 0.62f, 0.05f, 1.0f);
    }
    uint32_t h = 2166136261u;
    for (unsigned char c : lo) h = (h ^ c) * 16777619u;
    static constexpr D2D1_COLOR_F kPalette[6] = {
        { 0.23f, 0.51f, 0.96f, 1.0f },
        { 0.55f, 0.36f, 0.96f, 1.0f },
        { 0.06f, 0.72f, 0.51f, 1.0f },
        { 0.96f, 0.62f, 0.05f, 1.0f },
        { 0.93f, 0.28f, 0.60f, 1.0f },
        { 0.02f, 0.71f, 0.83f, 1.0f }
    };
    return kPalette[h % 6];
}

std::string badge_letter_for(const std::string& name) {
    for (unsigned char c : name) {
        if (std::isalnum(c)) {
            return std::string(1, static_cast<char>(std::toupper(c)));
        }
    }
    return "A";
}

NotchAudioDeviceType classify_audio_device(const std::string& name, const std::string& desc) {
    const std::string lo = to_lower_ascii(name + " " + desc);
    if (lo.find("bluetooth") != std::string::npos || lo.find("airpods") != std::string::npos
        || lo.find("buds") != std::string::npos || lo.find("hands-free") != std::string::npos) {
        return NotchAudioDeviceType::Bluetooth;
    }
    if (lo.find("headphone") != std::string::npos || lo.find("headset") != std::string::npos
        || lo.find("earphone") != std::string::npos) {
        return NotchAudioDeviceType::Headphones;
    }
    if (lo.find("hdmi") != std::string::npos || lo.find("display") != std::string::npos
        || lo.find("monitor") != std::string::npos || lo.find("nvidia") != std::string::npos) {
        return NotchAudioDeviceType::Display;
    }
    return NotchAudioDeviceType::Speaker;
}

NotchNotifCategory classify_notif_category(const std::string& app, const std::string& title) {
    const std::string lo = to_lower_ascii(app + " " + title);
    if (lo.find("whatsapp") != std::string::npos || lo.find("telegram") != std::string::npos
        || lo.find("discord") != std::string::npos || lo.find("slack") != std::string::npos
        || lo.find("messenger") != std::string::npos || lo.find("mail") != std::string::npos) {
        return NotchNotifCategory::Message;
    }
    if (lo.find("reminder") != std::string::npos || lo.find("calendar") != std::string::npos
        || lo.find("todo") != std::string::npos || lo.find("pomodoro") != std::string::npos
        || lo.find("prayer") != std::string::npos || lo.find("water") != std::string::npos) {
        return NotchNotifCategory::Reminder;
    }
    return NotchNotifCategory::System;
}

int parse_hhmm_to_min(const std::string& s, int fallback_min) {
    size_t colon = s.find(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= s.size()) return fallback_min;
    int hh = 0, mm = 0;
    for (size_t i = 0; i < colon; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return fallback_min;
        hh = hh * 10 + (s[i] - '0');
    }
    for (size_t i = colon + 1; i < s.size() && std::isdigit(static_cast<unsigned char>(s[i])); ++i) {
        mm = mm * 10 + (s[i] - '0');
    }
    if (hh >= 0 && hh < 24 && mm >= 0 && mm < 60) {
        return hh * 60 + mm;
    }
    return fallback_min;
}

NotchSizePreset parse_size_preset(const std::string& s, NotchSizePreset fallback) {
    const std::string lo = to_lower_ascii(s);
    if (lo == "compact" || lo == "small") return NotchSizePreset::Compact;
    if (lo == "large") return NotchSizePreset::Large;
    if (lo == "default" || lo == "normal" || lo == "medium") return NotchSizePreset::Default;
    return fallback;
}

const char* size_preset_to_str(NotchSizePreset p) {
    switch (p) {
        case NotchSizePreset::Compact: return "compact";
        case NotchSizePreset::Large: return "large";
        case NotchSizePreset::Default:
        default: return "default";
    }
}

} // namespace

NotchIdleSlotKind parse_notch_idle_slot(const std::string& raw) {
    const std::string lo = to_lower_ascii(raw);
    if (lo == "battery") return NotchIdleSlotKind::Battery;
    if (lo == "clock" || lo == "time") return NotchIdleSlotKind::Clock;
    if (lo == "date") return NotchIdleSlotKind::Date;
    if (lo == "cpu") return NotchIdleSlotKind::Cpu;
    if (lo == "ram" || lo == "memory") return NotchIdleSlotKind::Ram;
    if (lo == "net_speed" || lo == "netspeed" || lo == "network") return NotchIdleSlotKind::NetSpeed;
    if (lo == "smart" || lo == "smart_context") return NotchIdleSlotKind::Smart;
    if (lo == "ping") return NotchIdleSlotKind::Ping;
    if (lo == "weather") return NotchIdleSlotKind::Weather;
    if (lo == "todo" || lo == "todos") return NotchIdleSlotKind::Todo;
    if (lo == "prayer" || lo == "sholat") return NotchIdleSlotKind::Prayer;
    if (lo == "fps") return NotchIdleSlotKind::Fps;
    if (lo == "notifications" || lo == "notif") return NotchIdleSlotKind::Notifications;
    if (lo == "shelf" || lo == "dropshelf" || lo == "files") return NotchIdleSlotKind::Shelf;
    if (lo == "none" || lo == "empty" || lo == "off") return NotchIdleSlotKind::None;
    return NotchIdleSlotKind::Clock;
}

const char* notch_idle_slot_to_str(NotchIdleSlotKind slot) {
    switch (slot) {
        case NotchIdleSlotKind::Battery: return "battery";
        case NotchIdleSlotKind::Clock: return "clock";
        case NotchIdleSlotKind::Date: return "date";
        case NotchIdleSlotKind::Cpu: return "cpu";
        case NotchIdleSlotKind::Ram: return "ram";
        case NotchIdleSlotKind::NetSpeed: return "netspeed";
        case NotchIdleSlotKind::Smart: return "smart";
        case NotchIdleSlotKind::Ping: return "ping";
        case NotchIdleSlotKind::Weather: return "weather";
        case NotchIdleSlotKind::Todo: return "todo";
        case NotchIdleSlotKind::Prayer: return "prayer";
        case NotchIdleSlotKind::Fps: return "fps";
        case NotchIdleSlotKind::Notifications: return "notifications";
        case NotchIdleSlotKind::Shelf: return "shelf";
        case NotchIdleSlotKind::None:
        default: return "none";
    }
}

const char* notch_position_to_str(NotchPosition pos) {
    switch (pos) {
        case NotchPosition::TopLeft: return "top-left";
        case NotchPosition::TopRight: return "top-right";
        case NotchPosition::Left: return "left";
        case NotchPosition::Right: return "right";
        case NotchPosition::BottomLeft: return "bottom-left";
        case NotchPosition::Bottom: return "bottom";
        case NotchPosition::BottomRight: return "bottom-right";
        case NotchPosition::Top:
        default: return "top";
    }
}

const char* notch_idle_style_to_str(NotchIdleStyle style) {
    switch (style) {
        case NotchIdleStyle::Swiss: return "swiss";
        case NotchIdleStyle::Jewels: return "jewels";
        case NotchIdleStyle::SplitWing: return "split_wing";
        case NotchIdleStyle::Pixel: return "pixel";
        case NotchIdleStyle::DotMatrix: return "dot_matrix";
        case NotchIdleStyle::CompactBadge: return "compact_badge";
        case NotchIdleStyle::Duotone:
        default: return "duotone";
    }
}

bool parse_notch_config_json(
    const JsonValue& cfg_obj,
    NotchConfig& cfg,
    NotchSettingsState& settings
) {
    if (!cfg_obj.is_object()) return false;

    if (const auto* v = cfg_obj.get("position"); v && v->is_string()) {
        cfg.position = parse_notch_position(v->as_string());
    }
    if (const auto* v = cfg_obj.get("shape"); v && v->is_string()) {
        cfg.shape = (to_lower_ascii(v->as_string()) == "island") ? NotchShape::Island : NotchShape::Notch;
    }
    if (const auto* v = cfg_obj.get("idleStyle"); v && v->is_string()) {
        cfg.idle_style = parse_notch_idle_style(v->as_string());
    }
    if (const auto* v = cfg_obj.get("themeMode"); v && v->is_string()) {
        const std::string th = to_lower_ascii(v->as_string());
        if (th == "light") cfg.theme_mode = NotchThemeMode::Light;
        else if (th == "auto" || th == "system") cfg.theme_mode = NotchThemeMode::Auto;
        else cfg.theme_mode = NotchThemeMode::Dark;
    }
    if (const auto* v = cfg_obj.get("surfaceMode"); v && v->is_string()) {
        const std::string sm = to_lower_ascii(v->as_string());
        if (sm == "glass" || sm == "liquid" || sm == "liquid_glass") cfg.surface_mode = NotchSurfaceMode::Glass;
        else if (sm == "clear") cfg.surface_mode = NotchSurfaceMode::Clear;
        else cfg.surface_mode = NotchSurfaceMode::Solid;
    }
    if (const auto* v = cfg_obj.get("animSpeed"); v && v->is_string()) {
        const std::string sp = to_lower_ascii(v->as_string());
        if (sp == "smooth") cfg.anim_speed = NotchAnimSpeed::Smooth;
        else if (sp == "bouncy") cfg.anim_speed = NotchAnimSpeed::Bouncy;
        else cfg.anim_speed = NotchAnimSpeed::Normal;
    }
    if (const auto* v = cfg_obj.get("idleSize"); v && v->is_string()) {
        cfg.idle_size_preset = parse_size_preset(v->as_string(), cfg.idle_size_preset);
        settings.idle_size_idx = static_cast<int>(cfg.idle_size_preset);
    }
    if (const auto* v = cfg_obj.get("tabSize"); v && v->is_string()) {
        cfg.tab_size_preset = parse_size_preset(v->as_string(), cfg.tab_size_preset);
        settings.tab_size_idx = static_cast<int>(cfg.tab_size_preset);
    }
    if (const auto* v = cfg_obj.get("tabOrder"); v && v->is_array()) {
        std::vector<int> order;
        for (const auto& entry : v->as_array()) {
            if (!entry.is_string()) continue;
            int id = notch_tab_id_from_name(entry.as_string());
            if (id >= 0 && notch_tab_position(order, id) < 0) order.push_back(id);
        }
        cfg.tab_order = order.empty() ? notch_default_tab_order() : order;
    }
    if (const auto* v = cfg_obj.get("showPageDots"); v && v->is_bool()) {
        cfg.show_page_dots = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("settingsInDock"); v && v->is_bool()) {
        cfg.settings_in_dock = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("preventAutoOpenMedia"); v && v->is_bool()) {
        cfg.prevent_auto_open_media = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("defaultOpenBehavior"); v && v->is_string()) {
        cfg.default_open_behavior = v->as_string();
    }
    if (const auto* v = cfg_obj.get("fontSize"); v && v->is_string()) {
        const std::string fs = to_lower_ascii(v->as_string());
        if (fs == "small" || fs == "compact") settings.font_size_idx = 0;
        else if (fs == "large") settings.font_size_idx = 2;
        else settings.font_size_idx = 1;
    }
    if (const auto* v = cfg_obj.get("earsEnabled"); v && v->is_bool()) {
        cfg.ears_enabled = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("opticalRefraction"); v && v->is_bool()) {
        cfg.optical_refraction = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("islandTopOffset"); v && v->is_number()) {
        cfg.island_top_offset = std::clamp(static_cast<float>(v->as_number()), 4.0f, 32.0f);
    }
    if (const auto* v = cfg_obj.get("opacity"); v && v->is_number()) {
        double raw = v->as_number();
        if (raw > 1.01) raw /= 100.0;
        cfg.opacity = std::clamp(static_cast<float>(raw), 0.15f, 1.0f);
    }
    if (const auto* v = cfg_obj.get("blur"); v && v->is_number()) {
        cfg.blur = std::clamp(static_cast<float>(v->as_number()), 0.0f, 100.0f);
    }
    if (const auto* v = cfg_obj.get("customColorEnabled"); v && v->is_bool()) {
        cfg.custom_color_enabled = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("customColor"); v && v->is_string() && !v->as_string().empty()) {
        cfg.custom_color = v->as_string();
    }
    if (const auto* v = cfg_obj.get("customTextColorEnabled"); v && v->is_bool()) {
        cfg.custom_text_color_enabled = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("customTextColor"); v && v->is_string() && !v->as_string().empty()) {
        cfg.custom_text_color = v->as_string();
    }
    if (const auto* v = cfg_obj.get("leftSlot"); v && v->is_string()) {
        cfg.left_slot = parse_notch_idle_slot(v->as_string());
    }
    if (const auto* v = cfg_obj.get("centerSlot"); v && v->is_string()) {
        cfg.center_slot = parse_notch_idle_slot(v->as_string());
    }
    if (const auto* v = cfg_obj.get("rightSlot"); v && v->is_string()) {
        cfg.right_slot = parse_notch_idle_slot(v->as_string());
    }
    if (const auto* v = cfg_obj.get("autoCompact"); v && v->is_bool()) {
        settings.auto_compact = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("autoCompactMaximized"); v && v->is_bool()) {
        settings.auto_compact_maximized = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("closeDelayIdx"); v && v->is_number()) {
        settings.close_delay_idx = std::clamp(static_cast<int>(v->as_number()), 0, 3);
    } else if (const auto* vd = cfg_obj.get("closeDelay"); vd && vd->is_number()) {
        double sec = vd->as_number();
        settings.close_delay_idx = (sec < 0.0) ? 3 : (sec < 0.5 ? 0 : (sec < 2.0 ? 1 : 2));
    }
    if (const auto* v = cfg_obj.get("soundFx"); v && v->is_bool()) {
        settings.sound_fx = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("clipboardEnabled"); v && v->is_bool()) {
        settings.clipboard_enabled = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("ocrEnabled"); v && v->is_bool()) {
        settings.ocr_enabled = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("followSystemTextScale"); v && v->is_bool()) {
        settings.follow_system_text_scale = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("systemTextScale"); v && v->is_number()) {
        settings.system_text_scale = std::clamp(static_cast<float>(v->as_number()), 0.85f, 1.50f);
    }
    if (const auto* v = cfg_obj.get("mediaEnabled"); v && v->is_bool()) {
        settings.media_enabled = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("weatherCustomCity"); v && v->is_string()) {
        settings.weather_custom_city = v->as_string();
    }
    if (const auto* v = cfg_obj.get("weatherTempFahrenheit"); v && v->is_bool()) {
        settings.weather_temp_fahrenheit = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("systemTempFahrenheit"); v && v->is_bool()) {
        settings.system_temp_fahrenheit = v->as_bool();
    }
    if (const auto* v = cfg_obj.get("targetMonitor"); v && v->is_string() && !v->as_string().empty()) {
        cfg.target_monitor_id = v->as_string();
    }
    if (const auto* v = cfg_obj.get("language"); v && v->is_string()) {
        set_ui_language(v->as_string());
    }
    return true;
}

JsonValue export_notch_config_json(
    const NotchConfig& cfg,
    const NotchSettingsState& settings
) {
    JsonObject o;
    o["position"] = notch_position_to_str(cfg.position);
    o["shape"] = (cfg.shape == NotchShape::Island) ? "island" : "notch";
    o["idleStyle"] = notch_idle_style_to_str(cfg.idle_style);
    o["themeMode"] = (cfg.theme_mode == NotchThemeMode::Light) ? "light"
        : (cfg.theme_mode == NotchThemeMode::Auto ? "auto" : "dark");
    o["surfaceMode"] = (cfg.surface_mode == NotchSurfaceMode::Glass) ? "glass"
        : (cfg.surface_mode == NotchSurfaceMode::Clear ? "clear" : "solid");
    o["animSpeed"] = (cfg.anim_speed == NotchAnimSpeed::Smooth) ? "smooth"
        : (cfg.anim_speed == NotchAnimSpeed::Bouncy ? "bouncy" : "normal");
    o["idleSize"] = size_preset_to_str(cfg.idle_size_preset);
    o["tabSize"] = size_preset_to_str(cfg.tab_size_preset);
    o["fontSize"] = (settings.font_size_idx == 0) ? "small" : (settings.font_size_idx == 2 ? "large" : "default");
    o["followSystemTextScale"] = settings.follow_system_text_scale;
    o["earsEnabled"] = cfg.ears_enabled;
    o["opticalRefraction"] = cfg.optical_refraction;
    o["islandTopOffset"] = static_cast<double>(cfg.island_top_offset);
    o["opacity"] = static_cast<double>(cfg.opacity);
    o["blur"] = static_cast<double>(cfg.blur);
    o["customColorEnabled"] = cfg.custom_color_enabled;
    o["customColor"] = cfg.custom_color;
    o["customTextColorEnabled"] = cfg.custom_text_color_enabled;
    o["customTextColor"] = cfg.custom_text_color;
    o["leftSlot"] = notch_idle_slot_to_str(cfg.left_slot);
    o["centerSlot"] = notch_idle_slot_to_str(cfg.center_slot);
    o["rightSlot"] = notch_idle_slot_to_str(cfg.right_slot);
    o["autoCompact"] = settings.auto_compact;
    o["autoCompactMaximized"] = settings.auto_compact_maximized;
    o["closeDelayIdx"] = settings.close_delay_idx;
    o["soundFx"] = settings.sound_fx;
    o["clipboardEnabled"] = settings.clipboard_enabled;
    o["ocrEnabled"] = settings.ocr_enabled;
    o["mediaEnabled"] = settings.media_enabled;
    o["weatherCustomCity"] = settings.weather_custom_city;
    o["weatherTempFahrenheit"] = settings.weather_temp_fahrenheit;
    o["systemTempFahrenheit"] = settings.system_temp_fahrenheit;
    o["language"] = is_id_ui() ? "id" : "en";
    return JsonValue(std::move(o));
}

void apply_notch_stores_json(
    const JsonValue& stores_obj,
    NotchTodoState& todo,
    NotchPomoState& pomo,
    NotchWaterState& water,
    NotchNotesState& notes,
    NotchClipboardState& clip,
    NotchDropShelfState& shelf,
    NotchPrayerState* prayer
) {
    if (!stores_obj.is_object()) return;

    if (const auto* todos = stores_obj.get("todos"); todos) {
        const JsonValue* arr_val = todos->is_array()
            ? todos
            : (todos->is_object() ? todos->get("items") : nullptr);
        if (arr_val && arr_val->is_array()) {
            std::vector<NotchTodoItem> parsed;
            int max_id = 0;
            for (const auto& item : arr_val->as_array()) {
                if (!item.is_object()) continue;
                NotchTodoItem t{};
                int parsed_id = 0;
                if (const auto* idv = item.get("id"); idv) {
                    if (idv->is_number()) {
                        parsed_id = static_cast<int>(idv->as_number(0.0));
                    } else if (idv->is_string()) {
                        parsed_id = std::atoi(idv->as_string().c_str());
                    }
                }
                t.id = (parsed_id > 0) ? parsed_id : (max_id + 1);
                max_id = std::max(max_id, t.id);
                t.text = item.get_string("text", "");
                if (t.text.empty()) continue;
                t.completed = item.get_bool("completed", false);
                t.is_upcoming = item.get_bool("isUpcoming", false);
                t.repeat_badge = item.get_string("repeatBadge", "");
                t.due_badge = item.get_string("dueBadge", "");
                t.due_time = item.get_string("dueTime", "");
                t.due_at_ms = static_cast<int64_t>(item.get_number("dueAtMs", 0.0));
                t.remind_on_time = item.get_bool("remindOnTime", true);
                t.remind_10m = item.get_bool("remind10m", true);
                t.remind_1h = item.get_bool("remind1h", false);
                parsed.push_back(std::move(t));
            }
            todo.items = std::move(parsed);
            todo.next_id = std::max(todo.next_id, max_id + 1);
        }
    }

    if (const auto* p = stores_obj.get("pomodoro"); p && p->is_object()) {
        const std::string m = to_lower_ascii(p->get_string("mode", "focus"));
        if (m == "short_break" || m == "shortbreak") pomo.mode = NotchPomoMode::ShortBreak;
        else if (m == "long_break" || m == "longbreak") pomo.mode = NotchPomoMode::LongBreak;
        else pomo.mode = NotchPomoMode::Focus;
        pomo.settings.focus_min = std::clamp(static_cast<int>(p->get_number("focusSec", 1500.0) / 60.0), 1, 90);
        pomo.settings.short_break_min = std::clamp(static_cast<int>(p->get_number("shortBreakSec", 300.0) / 60.0), 1, 30);
        pomo.settings.long_break_min = std::clamp(static_cast<int>(p->get_number("longBreakSec", 900.0) / 60.0), 5, 60);
        pomo.total_sec = (pomo.mode == NotchPomoMode::Focus) ? pomo.settings.focus_min * 60
            : (pomo.mode == NotchPomoMode::ShortBreak ? pomo.settings.short_break_min * 60 : pomo.settings.long_break_min * 60);
        pomo.remaining_sec = std::clamp(static_cast<int>(p->get_number("remainingSec", static_cast<double>(pomo.total_sec))), 0, pomo.total_sec);
        pomo.is_running = p->get_bool("isRunning", false);
        pomo.current_cycle_session = std::max(1, static_cast<int>(p->get_number("cycleSession", 1.0)));
        pomo.settings.sessions_per_cycle = std::clamp(static_cast<int>(p->get_number("sessionsPerCycle", 4.0)), 2, 8);
        if (const auto* v = p->get("autoStartNext"); v && v->is_bool()) pomo.settings.auto_start_next = v->as_bool();
        if (const auto* v = p->get("soundOnComplete"); v && v->is_bool()) pomo.settings.sound_on_complete = v->as_bool();
        if (const auto* v = p->get("showIdleTimer"); v && v->is_bool()) pomo.settings.show_idle_timer = v->as_bool();
        if (const auto* v = p->get("muteNotifsOnFocus"); v && v->is_bool()) pomo.settings.mute_notifs_on_focus = v->as_bool();
        if (const auto* v = p->get("completedSessionsToday"); v && v->is_number()) pomo.completed_sessions_today = std::max(0, static_cast<int>(v->as_number()));
        if (const auto* v = p->get("focusMinutesToday"); v && v->is_number()) pomo.focus_minutes_today = std::max(0, static_cast<int>(v->as_number()));
    }

    if (const auto* w = stores_obj.get("water"); w && w->is_object()) {
        if (const auto* tgt = w->get("dailyTargetMl"); tgt && tgt->is_number()) {
            water.settings.daily_target_ml = std::clamp(static_cast<int>(tgt->as_number()), 500, 6000);
        } else if (const auto* tgt2 = w->get("dailyGoalMl"); tgt2 && tgt2->is_number()) {
            water.settings.daily_target_ml = std::clamp(static_cast<int>(tgt2->as_number()), 500, 6000);
        }
        if (const auto* cup = w->get("defaultCupMl"); cup && cup->is_number()) {
            water.settings.default_cup_ml = std::clamp(static_cast<int>(cup->as_number()), 50, 1000);
        }
        if (const auto* v = w->get("unitOz"); v && v->is_bool()) water.settings.unit_oz = v->as_bool();
        if (const auto* v = w->get("reminderEnabled"); v && v->is_bool()) water.settings.reminder_enabled = v->as_bool();
        if (const auto* v = w->get("intervalIdx"); v && v->is_number()) {
            water.settings.interval_idx = std::clamp(static_cast<int>(v->as_number()), 0, 3);
        } else if (const auto* vm = w->get("reminderIntervalMin"); vm && vm->is_number()) {
            int mins = static_cast<int>(vm->as_number());
            water.settings.interval_idx = (mins <= 60) ? 0 : (mins <= 90 ? 1 : (mins <= 120 ? 2 : 3));
        }
        if (const auto* v = w->get("dndFocus"); v && v->is_bool()) water.settings.dnd_focus = v->as_bool();
        if (const auto* v = w->get("snoozeIdx"); v && v->is_number()) water.settings.snooze_idx = std::clamp(static_cast<int>(v->as_number()), 0, 2);
        if (const auto* v = w->get("streakThresholdPct"); v && v->is_number()) water.settings.streak_threshold_pct = std::clamp(static_cast<int>(v->as_number()), 50, 100);
        if (const auto* v = w->get("autoUseFreeze"); v && v->is_bool()) water.settings.auto_use_freeze = v->as_bool();
        if (const auto* v = w->get("freezeCount"); v && v->is_number()) water.freeze_count = std::max(0, static_cast<int>(v->as_number()));
        if (const auto* st = w->get("currentStreak"); st && st->is_number()) {
            water.current_streak = std::max(0, static_cast<int>(st->as_number()));
        }
        if (const auto* bs = w->get("bestStreak"); bs && bs->is_number()) {
            water.best_streak = std::max(water.current_streak, static_cast<int>(bs->as_number()));
        }
        if (const auto* wk = w->get("weekMl"); wk && wk->is_array()) {
            const auto& arr = wk->as_array();
            for (size_t i = 0; i < 7 && i < arr.size(); ++i) {
                if (arr[i].is_number()) water.week_ml[i] = std::max(0, static_cast<int>(arr[i].as_number()));
            }
        }
        if (const auto* today = w->get("todayMl"); today && today->is_number()) {
            water.week_ml[6] = std::max(0, static_cast<int>(today->as_number()));
        } else if (const auto* today2 = w->get("todayIntakeMl"); today2 && today2->is_number()) {
            water.week_ml[6] = std::max(0, static_cast<int>(today2->as_number()));
        }
        if (const auto* recs = w->get("todayRecords"); recs && recs->is_array()) {
            water.today_records.clear();
            int max_rid = 0;
            for (const auto& r : recs->as_array()) {
                if (!r.is_object()) continue;
                NotchWaterRecord rec{};
                rec.id = static_cast<int>(r.get_number("id", static_cast<double>(max_rid + 1)));
                max_rid = std::max(max_rid, rec.id);
                rec.hour = std::clamp(static_cast<int>(r.get_number("hour", 9.0)), 0, 23);
                rec.minute = std::clamp(static_cast<int>(r.get_number("minute", 0.0)), 0, 59);
                rec.amount_ml = std::clamp(static_cast<int>(r.get_number("amountMl", 250.0)), 10, 2000);
                rec.is_manual = r.get_bool("isManual", false);
                water.today_records.push_back(rec);
            }
            water.next_record_id = std::max(water.next_record_id, max_rid + 1);
        }
        water.anim_percent = std::clamp(
            static_cast<float>(water.week_ml[6]) * 100.0f / static_cast<float>(std::max(500, water.settings.daily_target_ml)),
            0.0f, 100.0f
        );
    }

    if (const auto* ns = stores_obj.get("notes"); ns && ns->is_array()) {
        std::vector<NotchNoteItem> parsed;
        int max_id = 0;
        for (const auto& n : ns->as_array()) {
            if (!n.is_object()) continue;
            NotchNoteItem item{};
            item.id = static_cast<int>(n.get_number("id", static_cast<double>(max_id + 1)));
            if (item.id <= 0) item.id = max_id + 1;
            max_id = std::max(max_id, item.id);
            item.title = n.get_string("title", "");
            item.content = n.get_string("content", "");
            item.color_idx = std::clamp(static_cast<int>(n.get_number("colorIdx", 0.0)), 0, 3);
            item.pinned = n.get_bool("pinned", false);
            item.is_checklist = n.get_bool("isChecklist", false);
            if (const auto* cl_arr = n.get("checklist"); cl_arr && cl_arr->is_array()) {
                int max_cid = 0;
                for (const auto& ci : cl_arr->as_array()) {
                    if (!ci.is_object()) continue;
                    NotchNoteCheckItem chk{};
                    chk.id = static_cast<int>(ci.get_number("id", static_cast<double>(max_cid + 1)));
                    if (chk.id <= 0) chk.id = max_cid + 1;
                    max_cid = std::max(max_cid, chk.id);
                    chk.text = ci.get_string("text", "");
                    chk.checked = ci.get_bool("checked", false);
                    item.checklist.push_back(std::move(chk));
                }
            }
            item.time_label = n.get_string("timeLabel", "Now");
            parsed.push_back(std::move(item));
        }
        notes.notes = std::move(parsed);
        notes.next_id = std::max(notes.next_id, max_id + 1);
    }

    if (const auto* cl = stores_obj.get("clipboard"); cl && cl->is_array()) {
        std::vector<NotchClipItem> parsed;
        int max_id = 0;
        for (const auto& c : cl->as_array()) {
            if (!c.is_object()) continue;
            NotchClipItem item{};
            item.id = static_cast<int>(c.get_number("id", static_cast<double>(max_id + 1)));
            if (item.id <= 0) item.id = max_id + 1;
            max_id = std::max(max_id, item.id);
            item.type = (to_lower_ascii(c.get_string("type", "text")) == "image")
                ? NotchClipType::Image : NotchClipType::Text;
            item.text = c.get_string("text", "");
            item.time_label = c.get_string("timeLabel", "Just now");
            item.pinned = c.get_bool("pinned", false);
            if (!item.text.empty() || item.type == NotchClipType::Image) {
                parsed.push_back(std::move(item));
            }
        }
        clip.items = std::move(parsed);
        clip.next_id = std::max(clip.next_id, max_id + 1);
    }

    if (const auto* sh = stores_obj.get("shelf"); sh && sh->is_array()) {
        std::vector<NotchShelfFile> parsed;
        int max_id = 0;
        for (const auto& f : sh->as_array()) {
            if (!f.is_object()) continue;
            NotchShelfFile sf{};
            sf.id = static_cast<int>(f.get_number("id", static_cast<double>(max_id + 1)));
            if (sf.id <= 0) sf.id = max_id + 1;
            max_id = std::max(max_id, sf.id);
            sf.name = f.get_string("name", "");
            sf.path = f.get_string("path", "");
            sf.ext = f.get_string("ext", "");
            sf.size_formatted = f.get_string("sizeFormatted", "");
            sf.from_phone = f.get_bool("fromPhone", false);
            if (!sf.name.empty()) parsed.push_back(std::move(sf));
        }
        shelf.files = std::move(parsed);
        shelf.next_id = std::max(shelf.next_id, max_id + 1);
    }

    if (prayer) {
        if (const auto* pr = stores_obj.get("prayer"); pr && pr->is_object()) {
            if (const auto* v = pr->get("allRemindersEnabled"); v && v->is_bool()) prayer->settings.reminder_enabled = v->as_bool();
            if (const auto* v = pr->get("preReminderEnabled"); v && v->is_bool()) prayer->settings.pre_reminder_enabled = v->as_bool();
            if (const auto* v = pr->get("preReminderMinutes"); v && v->is_number()) prayer->settings.pre_reminder_minutes = std::clamp(static_cast<int>(v->as_number()), 5, 15);
            if (const auto* v = pr->get("alsoAtAdzan"); v && v->is_bool()) prayer->settings.also_at_adzan = v->as_bool();
            if (const auto* v = pr->get("adzanVolume"); v && v->is_number()) prayer->settings.adzan_volume = std::clamp(static_cast<int>(v->as_number()), 0, 100);
            if (const auto* v = pr->get("calcMethod"); v && v->is_number()) prayer->settings.calc_method_idx = std::clamp(static_cast<int>(v->as_number()), 0, 2);
            if (const auto* arr = pr->get("prayerNotif"); arr && arr->is_array()) {
                const auto& a = arr->as_array();
                for (size_t i = 0; i < 5 && i < a.size(); ++i) {
                    if (a[i].is_bool()) prayer->settings.enabled_prayers[i] = a[i].as_bool();
                }
            }
            if (const auto* arr = pr->get("completed"); arr && arr->is_array()) {
                const auto& a = arr->as_array();
                for (size_t i = 0; i < 5 && i < a.size(); ++i) {
                    if (a[i].is_bool()) prayer->completed[i] = a[i].as_bool();
                }
            }
            if (const auto* v = pr->get("isCustomCity"); v && v->is_bool()) prayer->is_custom_city = v->as_bool();
            if (const auto* v = pr->get("cityName"); v && v->is_string() && !v->as_string().empty()) prayer->location_name = v->as_string();
            if (const auto* v = pr->get("cityOffsetMin"); v && v->is_number()) prayer->city_offset_min = static_cast<int>(v->as_number());
        }
    }
}

void apply_notch_data_json(
    const JsonValue& data_obj,
    NotchControlState& control,
    NotchVolumeMixerState& mixer,
    NotchNotifState& notifs,
    NotchPrayerState& prayer,
    NotchSysMonState& sysmon,
    NotchIdleState& idle,
    NotchTodoState* todo,
    NotchPomoState* pomo,
    NotchWaterState* water,
    NotchNotesState* notes,
    NotchDropShelfState* shelf,
    NotchClipboardState* clip,
    NotchAiChatState* ai_chat
) {
    if (!data_obj.is_object()) return;

    if (const auto* ctrl = data_obj.get("control"); ctrl && ctrl->is_object()) {
        if (const auto* v = ctrl->get("wifiEnabled"); v && v->is_bool()) control.wifi_on = v->as_bool();
        if (const auto* v = ctrl->get("wifiSsid"); v && v->is_string()) {
            control.wifi_name = v->as_string();
            control.wifi_connected = !control.wifi_name.empty();
            if (!control.wifi_name.empty()) sysmon.wifi_ssid = control.wifi_name;
        }
        if (const auto* v = ctrl->get("btEnabled"); v && v->is_bool()) control.bt_on = v->as_bool();
        if (const auto* v = ctrl->get("btConnectedName"); v && v->is_string()) {
            control.bt_name = v->as_string();
            control.bt_connected = !control.bt_name.empty();
        }
        if (const auto* v = ctrl->get("hotspotEnabled"); v && v->is_bool()) control.hotspot_on = v->as_bool();
        if (const auto* v = ctrl->get("dndActive"); v && v->is_bool()) {
            control.focus_mode = v->as_bool() ? NotchFocusMode::Dnd : NotchFocusMode::Normal;
            notifs.dnd_active = v->as_bool();
        }
        if (const auto* v = ctrl->get("brightness"); v && v->is_number()) {
            control.brightness_pct = std::clamp(static_cast<int>(v->as_number()), 0, 100);
        }
        if (const auto* v = ctrl->get("masterVolume"); v && v->is_number()) {
            double raw = v->as_number();
            int pct = (raw <= 1.01) ? static_cast<int>(raw * 100.0 + 0.5) : static_cast<int>(raw + 0.5);
            control.volume_pct = std::clamp(pct, 0, 100);
            mixer.master_volume_pct = control.volume_pct;
        }
        if (const auto* v = ctrl->get("batteryPct"); v && v->is_number()) {
            idle.battery_percent = std::clamp(static_cast<int>(v->as_number()), 0, 100);
        }
        if (const auto* v = ctrl->get("batteryCharging"); v && v->is_bool()) {
            idle.battery_charging = v->as_bool();
        }
        if (const auto* nets = ctrl->get("wifiNets"); nets && nets->is_array()) {
            control.wifi_networks.clear();
            for (const auto& n : nets->as_array()) {
                if (!n.is_object()) continue;
                NotchWifiNetwork wn{};
                wn.ssid = n.get_string("ssid", "");
                if (wn.ssid.empty()) continue;
                wn.signal_pct = std::clamp(static_cast<int>(n.get_number("signal", 75.0)), 0, 100);
                wn.is_secure = n.get_bool("secured", true);
                wn.is_connected = n.get_bool("connected", false);
                control.wifi_networks.push_back(std::move(wn));
            }
        }
        if (const auto* bts = ctrl->get("btDevices"); bts && bts->is_array()) {
            control.bt_devices.clear();
            control.bt_battery_pct = -1;
            for (const auto& b : bts->as_array()) {
                if (!b.is_object()) continue;
                NotchBtDevice bd{};
                bd.name = b.get_string("name", "");
                if (bd.name.empty()) continue;
                bd.is_connected = b.get_bool("connected", false);
                bd.battery_pct = static_cast<int>(b.get_number("battery", -1.0));
                if (bd.is_connected && bd.battery_pct >= 0 && control.bt_battery_pct < 0) {
                    control.bt_battery_pct = bd.battery_pct;
                }
                control.bt_devices.push_back(std::move(bd));
            }
        }
    }

    if (const auto* mx = data_obj.get("mixer"); mx && mx->is_object()) {
        if (const auto* v = mx->get("masterVolume"); v && v->is_number()) {
            double raw = v->as_number();
            int pct = (raw <= 1.01) ? static_cast<int>(raw * 100.0 + 0.5) : static_cast<int>(raw + 0.5);
            mixer.master_volume_pct = std::clamp(pct, 0, 100);
            control.volume_pct = mixer.master_volume_pct;
        }
        if (const auto* v = mx->get("masterMuted"); v && v->is_bool()) {
            mixer.master_muted = v->as_bool();
        }
        if (const auto* v = mx->get("micVolume"); v && v->is_number()) {
            double raw = v->as_number();
            int pct = (raw <= 1.01) ? static_cast<int>(raw * 100.0 + 0.5) : static_cast<int>(raw + 0.5);
            mixer.mic_volume_pct = std::clamp(pct, 0, 100);
        }
        if (const auto* v = mx->get("micMuted"); v && v->is_bool()) {
            mixer.mic_muted = v->as_bool();
        }
        if (const auto* ieps = mx->get("inputEndpoints"); ieps && ieps->is_array()) {
            mixer.input_endpoints.clear();
            for (const auto& ep : ieps->as_array()) {
                if (!ep.is_object()) continue;
                NotchAudioEndpoint e{};
                e.id = ep.get_string("id", "");
                e.name = ep.get_string("name", ep.get_string("friendlyName", "Microphone"));
                e.desc = ep.get_string("description", ep.get_string("desc", "Input Device"));
                e.is_default = ep.get_bool("isDefault", ep.get_bool("is_default", false));
                const std::string dt = to_lower_ascii(ep.get_string("device_type", "microphone"));
                if (dt == "headphones") e.type = NotchAudioDeviceType::Headphones;
                else if (dt == "bluetooth") e.type = NotchAudioDeviceType::Bluetooth;
                else e.type = NotchAudioDeviceType::Microphone;
                mixer.input_endpoints.push_back(std::move(e));
            }
        }
        if (const auto* delta = mx->get("appDelta"); delta && delta->is_object()) {
            const uint32_t dpid = static_cast<uint32_t>(std::max(0.0, delta->get_number("pid", 0.0)));
            const std::string dname = to_lower_ascii(delta->get_string("name", ""));
            for (auto& s : mixer.sessions) {
                bool match = (dpid != 0 && static_cast<uint32_t>(std::max(0, s.id)) == dpid)
                    || (!dname.empty() && to_lower_ascii(s.name) == dname);
                if (match) {
                    if (const auto* vol = delta->get("volume"); vol && vol->is_number()) {
                        double raw = vol->as_number();
                        int pct = (raw <= 1.01) ? static_cast<int>(raw * 100.0 + 0.5) : static_cast<int>(raw + 0.5);
                        s.volume_pct = std::clamp(pct, 0, 100);
                    }
                    if (const auto* mu = delta->get("muted"); mu && mu->is_bool()) {
                        s.muted = mu->as_bool();
                    }
                }
            }
        }
        if (const auto* eps = mx->get("endpoints"); eps && eps->is_array()) {
            mixer.endpoints.clear();
            for (const auto& ep : eps->as_array()) {
                if (!ep.is_object()) continue;
                NotchAudioEndpoint e{};
                e.id = ep.get_string("id", "");
                e.name = ep.get_string("name", ep.get_string("friendlyName", "Output Device"));
                e.desc = ep.get_string("description", ep.get_string("desc", "Windows Audio"));
                e.is_default = ep.get_bool("isDefault", ep.get_bool("is_default", false));
                e.type = classify_audio_device(e.name, e.desc);
                mixer.endpoints.push_back(std::move(e));
            }
        }
        if (const auto* sess = mx->get("sessions"); sess && sess->is_array()) {
            mixer.sessions.clear();
            for (const auto& s : sess->as_array()) {
                if (!s.is_object()) continue;
                NotchAudioSession as{};
                as.id = static_cast<int>(s.get_number("pid", s.get_number("id", 0.0)));
                as.name = s.get_string("name", s.get_string("displayName", s.get_string("process_name", "App")));
                if (as.name.empty()) continue;
                as.badge_letter = badge_letter_for(as.name);
                as.badge_color = color_for_app_name(as.name);
                double raw_vol = s.get_number("volume", 0.8);
                int pct = (raw_vol <= 1.01) ? static_cast<int>(raw_vol * 100.0 + 0.5) : static_cast<int>(raw_vol + 0.5);
                as.volume_pct = std::clamp(pct, 0, 100);
                as.muted = s.get_bool("muted", s.get_bool("is_muted", false));
                mixer.sessions.push_back(std::move(as));
            }
        }
    }

    if (const auto* nf = data_obj.get("notifications"); nf && nf->is_object()) {
        if (const auto* dnd = nf->get("dndActive"); dnd && dnd->is_bool()) {
            notifs.dnd_active = dnd->as_bool();
        }
        if (const auto* ma = nf->get("mutedApps"); ma && ma->is_array()) {
            notifs.muted_apps.clear();
            for (const auto& m : ma->as_array()) {
                if (m.is_string() && !m.as_string().empty()) notifs.muted_apps.push_back(m.as_string());
            }
        }
        if (const auto* arr = nf->get("items"); arr && arr->is_array()) {
            notifs.items.clear();
            int seq = 1;
            for (const auto& it : arr->as_array()) {
                if (!it.is_object()) continue;
                NotchNotifItem ni{};
                ni.raw_id = it.get_string("id", "");
                int fallback_id = seq++;
                if (const auto* nid = it.get("numId"); nid && nid->is_number()) {
                    ni.id = static_cast<int>(nid->as_number());
                } else if (!ni.raw_id.empty()) {
                    const char* p = ni.raw_id.c_str();
                    while (*p && (*p < '0' || *p > '9')) ++p;
                    ni.id = (*p >= '0' && *p <= '9') ? std::max(1, std::atoi(p)) : fallback_id;
                } else {
                    ni.id = fallback_id;
                }
                ni.app_name = it.get_string("appName", "Windows");
                ni.aumid = it.get_string("aumid", "");
                ni.badge_letter = badge_letter_for(ni.app_name);
                ni.app_color = color_for_app_name(ni.app_name);
                ni.title = it.get_string("title", "");
                ni.body = it.get_string("body", "");
                ni.time_label = it.get_string("timeStr", "Now");
                ni.date_group = it.get_string("dateGroup", "TODAY");
                ni.category = classify_notif_category(ni.app_name, ni.title);
                ni.read = it.get_bool("read", false);
                notifs.items.push_back(std::move(ni));
            }
        }
    }

    if (const auto* pr = data_obj.get("prayer"); pr && pr->is_object()) {
        if (const auto* loc = pr->get("locationName"); loc && loc->is_string() && !loc->as_string().empty()) {
            prayer.location_name = loc->as_string();
        }
        if (const auto* hijri = pr->get("hijriDate"); hijri && hijri->is_string() && !hijri->as_string().empty()) {
            prayer.hijri_date = hijri->as_string();
        }
        if (const auto* t = pr->get("timings"); t && t->is_object()) {
            prayer.imsak_min = parse_hhmm_to_min(t->get_string("Imsak", ""), prayer.imsak_min);
            prayer.sunrise_min = parse_hhmm_to_min(t->get_string("Sunrise", ""), prayer.sunrise_min);
            prayer.prayer_mins[0] = parse_hhmm_to_min(t->get_string("Fajr", ""), prayer.prayer_mins[0]);
            prayer.prayer_mins[1] = parse_hhmm_to_min(t->get_string("Dhuhr", ""), prayer.prayer_mins[1]);
            prayer.prayer_mins[2] = parse_hhmm_to_min(t->get_string("Asr", ""), prayer.prayer_mins[2]);
            prayer.prayer_mins[3] = parse_hhmm_to_min(t->get_string("Maghrib", ""), prayer.prayer_mins[3]);
            prayer.prayer_mins[4] = parse_hhmm_to_min(t->get_string("Isha", ""), prayer.prayer_mins[4]);
        }
        if (const auto* comp = pr->get("completed"); comp && comp->is_array()) {
            const auto& a = comp->as_array();
            for (size_t i = 0; i < 5 && i < a.size(); ++i) {
                if (a[i].is_bool()) prayer.completed[i] = a[i].as_bool();
            }
        }
    }

    if (const auto* wx = data_obj.get("weather"); wx && wx->is_object()) {
        if (const auto* t = wx->get("temp"); t && t->is_string() && !t->as_string().empty()) {
            idle.weather_temp = t->as_string();
            if (idle.weather_temp.find("\xC2\xB0") == std::string::npos) {
                idle.weather_temp += "\xC2\xB0";
            }
        }
    }

    if (const auto* sm = data_obj.get("sysmon"); sm && sm->is_object()) {
        bool got_full = false;
        if (const auto* v = sm->get("cpuUsage"); v && v->is_number()) {
            sysmon.cpu_usage = std::clamp(static_cast<int>(v->as_number()), 0, 100);
            idle.cpu_pct = sysmon.cpu_usage;
            got_full = true;
        }
        if (const auto* v = sm->get("cpuSpeedGhz"); v && v->is_number() && v->as_number() > 0.1) {
            sysmon.cpu_speed_ghz = static_cast<float>(v->as_number());
        }
        if (const auto* v = sm->get("cpuCores"); v && v->is_array()) {
            const auto& arr = v->as_array();
            for (size_t i = 0; i < sysmon.cpu_cores.size() && i < arr.size(); ++i) {
                if (arr[i].is_number()) sysmon.cpu_cores[i] = std::clamp(static_cast<int>(arr[i].as_number()), 0, 100);
            }
        }
        if (const auto* v = sm->get("processCount"); v && v->is_number()) sysmon.process_count = std::max(0, static_cast<int>(v->as_number()));
        if (const auto* v = sm->get("topProcessCpu"); v && v->is_number()) sysmon.top_process_cpu = std::clamp(static_cast<int>(v->as_number()), 0, 100);
        if (const auto* v = sm->get("gpuUsage"); v && v->is_number()) {
            sysmon.gpu_usage = std::clamp(static_cast<int>(v->as_number()), 0, 100);
            got_full = true;
        }
        if (const auto* v = sm->get("gpuTempC"); v && v->is_number()) sysmon.gpu_temp_c = static_cast<int>(v->as_number());
        if (const auto* v = sm->get("gpuVramGb"); v && v->is_number()) sysmon.gpu_vram_gb = static_cast<float>(v->as_number());
        if (const auto* v = sm->get("cpuTempC"); v && v->is_number()) sysmon.cpu_temp_c = static_cast<int>(v->as_number());
        if (const auto* v = sm->get("memUsedGb"); v && v->is_number()) sysmon.mem_used_gb = static_cast<float>(v->as_number());
        if (const auto* v = sm->get("memTotalGb"); v && v->is_number() && v->as_number() > 0.1) sysmon.mem_total_gb = static_cast<float>(v->as_number());
        if (const auto* v = sm->get("memUsage"); v && v->is_number()) {
            sysmon.mem_usage = std::clamp(static_cast<int>(v->as_number()), 0, 100);
            idle.ram_pct = sysmon.mem_usage;
        }
        if (const auto* v = sm->get("wifiDownMbps"); v && v->is_number()) {
            sysmon.wifi_down_mbps = std::max(0.0f, static_cast<float>(v->as_number()));
            idle.net_mbps = sysmon.wifi_down_mbps;
            got_full = true;
        }
        if (const auto* v = sm->get("wifiUpMbps"); v && v->is_number()) sysmon.wifi_up_mbps = std::max(0.0f, static_cast<float>(v->as_number()));
        if (const auto* v = sm->get("wifiUsage"); v && v->is_number()) sysmon.wifi_usage = std::clamp(static_cast<int>(v->as_number()), 0, 100);
        if (const auto* v = sm->get("pingMs"); v && v->is_number()) {
            sysmon.ping_ms = std::max(0, static_cast<int>(v->as_number()));
            idle.ping_ms = sysmon.ping_ms;
            control.network_ping_ms = sysmon.ping_ms;
        }
        if (const auto* v = sm->get("topProcess"); v && v->is_string() && !v->as_string().empty()) {
            sysmon.top_process = v->as_string();
        }
        if (got_full) {
            sysmon.has_live_rust_metrics = true;
        }
    }

    if (shelf) {
        if (const auto* st = data_obj.get("shelfTransfer"); st && st->is_object()) {
            bool active = st->get_bool("active", false);
            std::string mode = to_lower_ascii(st->get_string("mode", "idle"));
            if (!active || mode == "idle") {
                shelf->transfer_mode = NotchShelfTransferMode::Idle;
                shelf->transfer_url.clear();
                shelf->transfer_qr_size = 0;
                shelf->transfer_qr_bits.clear();
            } else {
                shelf->transfer_mode = (mode == "receive") ? NotchShelfTransferMode::Receive : NotchShelfTransferMode::Send;
                std::string u = st->get_string("url", "");
                if (!u.empty()) shelf->transfer_url = u;
                if (const auto* rem = st->get("remainingSec"); rem && rem->is_number()) {
                    shelf->transfer_remaining_sec = std::max(0, static_cast<int>(rem->as_number()));
                }
                if (const auto* qs = st->get("qrSize"); qs && qs->is_number()) {
                    shelf->transfer_qr_size = std::max(0, static_cast<int>(qs->as_number()));
                }
                if (const auto* qb = st->get("qrBits"); qb && qb->is_string()) {
                    shelf->transfer_qr_bits = qb->as_string();
                }
            }
        }
    }

    if (todo && pomo && water && notes && shelf) {
        if (data_obj.get("todos") || data_obj.get("pomodoro") || data_obj.get("water")
            || data_obj.get("notes") || data_obj.get("shelf") || data_obj.get("clipboard")
            || data_obj.get("prayer")) {
            NotchClipboardState dummy_clip{};
            NotchClipboardState& clip_ref = clip ? *clip : dummy_clip;
            apply_notch_stores_json(data_obj, *todo, *pomo, *water, *notes, clip_ref, *shelf, &prayer);
            control.stashed_files_count = static_cast<int>(shelf->files.size());
            idle.shelf_count = static_cast<int>(shelf->files.size());
        }
    }

    if (ai_chat) {
        if (const auto* ac = data_obj.get("aiChat"); ac && ac->is_object()) {
            apply_notch_ai_chat_json(*ac, *ai_chat);
        }
    }
}

void apply_notch_ai_chat_json(
    const JsonValue& ai_obj,
    NotchAiChatState& ai_chat
) {
    if (!ai_obj.is_object()) return;
    ai_chat.has_synced_once = true;
    if (const auto* v = ai_obj.get("activeConversationId"); v && v->is_string()) {
        ai_chat.active_conv_id = v->as_string();
    }
    if (const auto* v = ai_obj.get("activeProvider"); v && v->is_string()) {
        ai_chat.active_provider = v->as_string();
    }
    if (const auto* v = ai_obj.get("activeModelId"); v && v->is_string()) {
        ai_chat.active_model_id = v->as_string();
    }
    if (const auto* v = ai_obj.get("activeModelLabel"); v && v->is_string()) {
        ai_chat.active_model_label = v->as_string();
    }
    if (const auto* v = ai_obj.get("hasApiKey"); v && v->is_bool()) {
        ai_chat.has_api_key = v->as_bool();
    }
    if (const auto* v = ai_obj.get("giliFreeAvailable"); v && v->is_bool()) {
        ai_chat.gili_free_available = v->as_bool();
    }
    if (const auto* v = ai_obj.get("usingGiliFree"); v && v->is_bool()) {
        ai_chat.using_gili_free = v->as_bool();
    }
    if (const auto* v = ai_obj.get("isStreaming"); v && v->is_bool()) {
        ai_chat.is_streaming = v->as_bool();
    }
    if (const auto* v = ai_obj.get("canRetry"); v && v->is_bool()) {
        ai_chat.can_retry = v->as_bool();
    }
    if (const auto* v = ai_obj.get("errorBanner"); v && v->is_string()) {
        ai_chat.error_banner = v->as_string();
    }
    if (const auto* arr = ai_obj.get("availableModels"); arr && arr->is_array()) {
        ai_chat.available_models.clear();
        for (const auto& item : arr->as_array()) {
            if (!item.is_object()) continue;
            NotchAiModelOption opt{};
            opt.provider = item.get_string("provider", "");
            opt.model_id = item.get_string("modelId", "");
            opt.label = item.get_string("label", opt.model_id);
            opt.is_free = item.get_bool("isFree", false);
            if (!opt.provider.empty() && !opt.model_id.empty()) {
                ai_chat.available_models.push_back(std::move(opt));
            }
        }
    }
    if (const auto* arr = ai_obj.get("conversations"); arr && arr->is_array()) {
        ai_chat.conversations.clear();
        for (const auto& item : arr->as_array()) {
            if (!item.is_object()) continue;
            NotchAiConvSummary cs{};
            cs.id = item.get_string("id", "");
            cs.title = item.get_string("title", "");
            cs.preview = item.get_string("preview", "");
            cs.message_count = static_cast<int>(item.get_number("messageCount", 0.0));
            cs.updated_at_ms = static_cast<uint64_t>(std::max(0.0, item.get_number("updatedAtMs", 0.0)));
            cs.active = item.get_bool("active", false);
            if (!cs.id.empty()) {
                ai_chat.conversations.push_back(std::move(cs));
            }
        }
    }
    if (const auto* arr = ai_obj.get("messages"); arr && arr->is_array()) {
        ai_chat.messages.clear();
        for (const auto& item : arr->as_array()) {
            if (!item.is_object()) continue;
            NotchAiMessage msg{};
            msg.id = item.get_string("id", "");
            msg.role = item.get_string("role", "assistant");
            msg.content = item.get_string("content", "");
            msg.model_name = item.get_string("modelName", "");
            msg.is_error = item.get_bool("isError", false);
            msg.is_streaming = item.get_bool("isStreaming", false);
            if (const auto* acts = item.get("actions"); acts && acts->is_array()) {
                for (const auto& a : acts->as_array()) {
                    if (!a.is_object()) continue;
                    NotchAiActionResult ar{};
                    ar.action_type = a.get_string("actionType", "");
                    ar.success = a.get_bool("success", true);
                    ar.message = a.get_string("message", "");
                    ar.tab_target = a.get_string("tabTarget", "");
                    if (!ar.message.empty()) {
                        msg.actions.push_back(std::move(ar));
                    }
                }
            }
            ai_chat.messages.push_back(std::move(msg));
        }
    }
}

JsonValue export_notch_todos_json(const NotchTodoState& todo) {
    JsonArray arr;
    for (const auto& t : todo.items) {
        JsonObject o;
        o["id"] = t.id;
        o["text"] = t.text;
        o["completed"] = t.completed;
        o["isUpcoming"] = t.is_upcoming;
        o["repeatBadge"] = t.repeat_badge;
        o["dueBadge"] = t.due_badge;
        o["dueTime"] = t.due_time;
        o["dueAtMs"] = static_cast<double>(t.due_at_ms);
        o["remindOnTime"] = t.remind_on_time;
        o["remind10m"] = t.remind_10m;
        o["remind1h"] = t.remind_1h;
        arr.push_back(JsonValue(std::move(o)));
    }
    return JsonValue(std::move(arr));
}

JsonValue export_notch_pomodoro_json(const NotchPomoState& pomo) {
    JsonObject o;
    o["mode"] = (pomo.mode == NotchPomoMode::ShortBreak) ? "short_break"
        : (pomo.mode == NotchPomoMode::LongBreak ? "long_break" : "focus");
    o["focusSec"] = pomo.settings.focus_min * 60;
    o["shortBreakSec"] = pomo.settings.short_break_min * 60;
    o["longBreakSec"] = pomo.settings.long_break_min * 60;
    o["remainingSec"] = pomo.remaining_sec;
    o["isRunning"] = pomo.is_running;
    o["cycleSession"] = pomo.current_cycle_session;
    o["sessionsPerCycle"] = pomo.settings.sessions_per_cycle;
    o["autoStartNext"] = pomo.settings.auto_start_next;
    o["soundOnComplete"] = pomo.settings.sound_on_complete;
    o["showIdleTimer"] = pomo.settings.show_idle_timer;
    o["muteNotifsOnFocus"] = pomo.settings.mute_notifs_on_focus;
    o["completedSessionsToday"] = pomo.completed_sessions_today;
    o["focusMinutesToday"] = pomo.focus_minutes_today;
    return JsonValue(std::move(o));
}

JsonValue export_notch_water_json(const NotchWaterState& water) {
    static constexpr int kIntervalMins[4] = { 60, 90, 120, 180 };
    JsonObject o;
    o["dailyTargetMl"] = water.settings.daily_target_ml;
    o["dailyGoalMl"] = water.settings.daily_target_ml;
    o["defaultCupMl"] = water.settings.default_cup_ml;
    o["unitOz"] = water.settings.unit_oz;
    o["reminderEnabled"] = water.settings.reminder_enabled;
    o["intervalIdx"] = water.settings.interval_idx;
    o["reminderIntervalMin"] = kIntervalMins[std::clamp(water.settings.interval_idx, 0, 3)];
    o["dndFocus"] = water.settings.dnd_focus;
    o["snoozeIdx"] = water.settings.snooze_idx;
    o["streakThresholdPct"] = water.settings.streak_threshold_pct;
    o["autoUseFreeze"] = water.settings.auto_use_freeze;
    o["freezeCount"] = water.freeze_count;
    o["currentStreak"] = water.current_streak;
    o["bestStreak"] = water.best_streak;
    o["todayMl"] = water.week_ml[6];
    o["todayIntakeMl"] = water.week_ml[6];
    JsonArray wk;
    for (int ml : water.week_ml) wk.push_back(JsonValue(ml));
    o["weekMl"] = JsonValue(std::move(wk));
    JsonArray recs;
    for (const auto& r : water.today_records) {
        JsonObject ro;
        ro["id"] = r.id;
        ro["hour"] = r.hour;
        ro["minute"] = r.minute;
        ro["amountMl"] = r.amount_ml;
        ro["isManual"] = r.is_manual;
        recs.push_back(JsonValue(std::move(ro)));
    }
    o["todayRecords"] = JsonValue(std::move(recs));
    return JsonValue(std::move(o));
}

JsonValue export_notch_prayer_json(const NotchPrayerState& prayer) {
    JsonObject o;
    o["allRemindersEnabled"] = prayer.settings.reminder_enabled;
    o["preReminderEnabled"] = prayer.settings.pre_reminder_enabled;
    o["preReminderMinutes"] = prayer.settings.pre_reminder_minutes;
    o["alsoAtAdzan"] = prayer.settings.also_at_adzan;
    o["adzanVolume"] = prayer.settings.adzan_volume;
    o["calcMethod"] = prayer.settings.calc_method_idx;
    o["isCustomCity"] = prayer.is_custom_city;
    o["cityName"] = prayer.location_name;
    o["cityOffsetMin"] = prayer.city_offset_min;
    JsonArray pn;
    for (bool b : prayer.settings.enabled_prayers) pn.push_back(JsonValue(b));
    o["prayerNotif"] = JsonValue(std::move(pn));
    JsonArray comp;
    for (bool b : prayer.completed) comp.push_back(JsonValue(b));
    o["completed"] = JsonValue(std::move(comp));
    return JsonValue(std::move(o));
}

JsonValue export_notch_notes_json(const NotchNotesState& notes) {
    JsonArray arr;
    for (const auto& n : notes.notes) {
        JsonObject o;
        o["id"] = n.id;
        o["title"] = n.title;
        o["content"] = n.content;
        o["colorIdx"] = n.color_idx;
        o["pinned"] = n.pinned;
        o["isChecklist"] = n.is_checklist;
        JsonArray cl;
        for (const auto& ci : n.checklist) {
            JsonObject co;
            co["id"] = ci.id;
            co["text"] = ci.text;
            co["checked"] = ci.checked;
            cl.push_back(JsonValue(std::move(co)));
        }
        o["checklist"] = JsonValue(std::move(cl));
        o["timeLabel"] = n.time_label;
        arr.push_back(JsonValue(std::move(o)));
    }
    return JsonValue(std::move(arr));
}

JsonValue export_notch_clipboard_json(const NotchClipboardState& clip) {
    JsonArray arr;
    for (const auto& c : clip.items) {
        JsonObject o;
        o["id"] = c.id;
        o["type"] = (c.type == NotchClipType::Image) ? "image" : "text";
        o["text"] = c.text;
        o["timeLabel"] = c.time_label;
        o["pinned"] = c.pinned;
        arr.push_back(JsonValue(std::move(o)));
    }
    return JsonValue(std::move(arr));
}

JsonValue export_notch_shelf_json(const NotchDropShelfState& shelf) {
    JsonArray arr;
    for (const auto& f : shelf.files) {
        JsonObject o;
        o["id"] = f.id;
        o["name"] = f.name;
        o["path"] = f.path;
        o["ext"] = f.ext;
        o["sizeFormatted"] = f.size_formatted;
        o["fromPhone"] = f.from_phone;
        arr.push_back(JsonValue(std::move(o)));
    }
    return JsonValue(std::move(arr));
}

} // namespace gili
