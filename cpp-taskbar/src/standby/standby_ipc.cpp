#include "standby/standby_ipc.h"

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

int parse_hhmm_minutes(const std::string& s, int fallback) {
    size_t colon = s.find(':');
    if (colon == std::string::npos || colon == 0 || colon + 1 >= s.size()) return fallback;
    int h = 0;
    int m = 0;
    for (size_t i = 0; i < colon; ++i) {
        if (s[i] < '0' || s[i] > '9') return fallback;
        h = h * 10 + (s[i] - '0');
    }
    size_t m_digits = 0;
    for (size_t i = colon + 1; i < s.size() && m_digits < 2; ++i) {
        if (s[i] < '0' || s[i] > '9') break;
        m = m * 10 + (s[i] - '0');
        ++m_digits;
    }
    if (m_digits == 0 || h < 0 || h > 23 || m < 0 || m > 59) return fallback;
    return h * 60 + m;
}

} // namespace

StandbyScreen parse_standby_screen(const std::string& s) {
    if (s == "clock") return StandbyScreen::Clock;
    if (s == "media") return StandbyScreen::Media;
    if (s == "weather") return StandbyScreen::Weather;
    return StandbyScreen::Widgets;
}

const char* standby_screen_to_str(StandbyScreen s) {
    switch (s) {
        case StandbyScreen::Clock: return "clock";
        case StandbyScreen::Media: return "media";
        case StandbyScreen::Weather: return "weather";
        case StandbyScreen::Widgets:
        default: return "widgets";
    }
}

StandbyLeftWidget parse_standby_left_widget(const std::string& s) {
    if (s == "clock_digital") return StandbyLeftWidget::ClockDigital;
    if (s == "pomodoro") return StandbyLeftWidget::Pomodoro;
    if (s == "todo") return StandbyLeftWidget::Todo;
    return StandbyLeftWidget::ClockAnalog;
}

const char* standby_left_widget_to_str(StandbyLeftWidget w) {
    switch (w) {
        case StandbyLeftWidget::ClockDigital: return "clock_digital";
        case StandbyLeftWidget::Pomodoro: return "pomodoro";
        case StandbyLeftWidget::Todo: return "todo";
        case StandbyLeftWidget::ClockAnalog:
        default: return "clock_analog";
    }
}

StandbyRightWidget parse_standby_right_widget(const std::string& s) {
    if (s == "media") return StandbyRightWidget::Media;
    if (s == "calendar") return StandbyRightWidget::Calendar;
    if (s == "hydration") return StandbyRightWidget::Hydration;
    if (s == "system") return StandbyRightWidget::System;
    return StandbyRightWidget::WeatherPrayer;
}

const char* standby_right_widget_to_str(StandbyRightWidget w) {
    switch (w) {
        case StandbyRightWidget::Media: return "media";
        case StandbyRightWidget::Calendar: return "calendar";
        case StandbyRightWidget::Hydration: return "hydration";
        case StandbyRightWidget::System: return "system";
        case StandbyRightWidget::WeatherPrayer:
        default: return "weather_prayer";
    }
}

StandbyClockStyle parse_standby_clock_style(const std::string& s) {
    if (s == "editorial_serif") return StandbyClockStyle::EditorialSerif;
    if (s == "minimal_mono") return StandbyClockStyle::MinimalMono;
    if (s == "analog_rail") return StandbyClockStyle::AnalogRail;
    return StandbyClockStyle::BoldDuo;
}

const char* standby_clock_style_to_str(StandbyClockStyle s) {
    switch (s) {
        case StandbyClockStyle::EditorialSerif: return "editorial_serif";
        case StandbyClockStyle::MinimalMono: return "minimal_mono";
        case StandbyClockStyle::AnalogRail: return "analog_rail";
        case StandbyClockStyle::BoldDuo:
        default: return "bold_duo";
    }
}

StandbyNightMode parse_standby_night_mode(const std::string& s) {
    if (s == "off") return StandbyNightMode::Off;
    if (s == "always") return StandbyNightMode::Always;
    return StandbyNightMode::Auto;
}

const char* standby_night_mode_to_str(StandbyNightMode m) {
    switch (m) {
        case StandbyNightMode::Off: return "off";
        case StandbyNightMode::Always: return "always";
        case StandbyNightMode::Auto:
        default: return "auto";
    }
}

bool is_standby_night_active(StandbyNightMode mode, int local_hour, int manual_override) {
    if (manual_override == 1) return true;
    if (manual_override == 0) return false;
    if (mode == StandbyNightMode::Always) return true;
    if (mode == StandbyNightMode::Off) return false;
    return (local_hour >= 21 || local_hour < 6);
}

void compute_standby_burn_in_offset(int step_index, bool deep_eco, float& out_dx, float& out_dy) {
    static constexpr float kCycle[8][2] = {
        {  0.0f,  0.0f },
        {  2.0f,  0.0f },
        {  2.0f,  2.0f },
        {  0.0f,  2.0f },
        { -2.0f,  2.0f },
        { -2.0f,  0.0f },
        { -2.0f, -2.0f },
        {  0.0f, -2.0f },
    };
    int idx = ((step_index % 8) + 8) % 8;
    float scale = deep_eco ? 1.5f : 1.0f;
    out_dx = std::round(kCycle[idx][0] * scale);
    out_dy = std::round(kCycle[idx][1] * scale);
}

StandbyConfig parse_standby_config_json(const JsonValue& obj, const StandbyConfig& fallback) {
    StandbyConfig c = fallback;
    if (!obj.is_object()) return c;

    c.activation_mode = obj.get_string("activation_mode", c.activation_mode);
    if (const auto* tm = obj.get("target_monitor_id")) {
        c.target_monitor_id = tm->is_string() ? tm->as_string() : std::string{};
    }
    c.idle_minutes = std::clamp(static_cast<int>(obj.get_number("idle_minutes", static_cast<double>(c.idle_minutes))), 1, 120);
    c.exit_on_mouse_move = obj.get_bool("exit_on_mouse_move", c.exit_on_mouse_move);
    c.pause_during_fullscreen = obj.get_bool("pause_during_fullscreen", c.pause_during_fullscreen);
    c.pause_during_media_video = obj.get_bool("pause_during_media_video", c.pause_during_media_video);
    c.always_on_top = obj.get_bool("always_on_top", c.always_on_top);
    c.active_screen = parse_standby_screen(obj.get_string("active_screen", standby_screen_to_str(c.active_screen)));
    c.left_widget = parse_standby_left_widget(obj.get_string("left_widget", standby_left_widget_to_str(c.left_widget)));
    c.right_widget = parse_standby_right_widget(obj.get_string("right_widget", standby_right_widget_to_str(c.right_widget)));
    c.clock_style = parse_standby_clock_style(obj.get_string("clock_style", standby_clock_style_to_str(c.clock_style)));
    c.clock_accent = obj.get_string("clock_accent", c.clock_accent);
    if (c.clock_accent.empty()) c.clock_accent = "#f5f5f7";
    c.use_24h = obj.get_bool("use_24h", c.use_24h);
    c.show_seconds = obj.get_bool("show_seconds", c.show_seconds);
    c.night_mode = parse_standby_night_mode(obj.get_string("night_mode", standby_night_mode_to_str(c.night_mode)));
    c.burn_in_protection = obj.get_bool("burn_in_protection", c.burn_in_protection);
    c.screensaver_eco_enabled = obj.get_bool("screensaver_eco_enabled", c.screensaver_eco_enabled);
    c.screensaver_eco_minutes = std::clamp(
        static_cast<int>(obj.get_number("screensaver_eco_minutes", static_cast<double>(c.screensaver_eco_minutes))),
        1, 60
    );
    c.screensaver_dim_enabled = obj.get_bool("screensaver_dim_enabled", c.screensaver_dim_enabled);
    return c;
}

JsonValue standby_config_to_json(const StandbyConfig& cfg) {
    JsonObject o;
    o["activation_mode"] = cfg.activation_mode;
    if (cfg.target_monitor_id.empty()) {
        o["target_monitor_id"] = nullptr;
    } else {
        o["target_monitor_id"] = cfg.target_monitor_id;
    }
    o["idle_minutes"] = cfg.idle_minutes;
    o["exit_on_mouse_move"] = cfg.exit_on_mouse_move;
    o["pause_during_fullscreen"] = cfg.pause_during_fullscreen;
    o["pause_during_media_video"] = cfg.pause_during_media_video;
    o["always_on_top"] = cfg.always_on_top;
    o["active_screen"] = standby_screen_to_str(cfg.active_screen);
    o["left_widget"] = standby_left_widget_to_str(cfg.left_widget);
    o["right_widget"] = standby_right_widget_to_str(cfg.right_widget);
    o["clock_style"] = standby_clock_style_to_str(cfg.clock_style);
    o["clock_accent"] = cfg.clock_accent;
    o["use_24h"] = cfg.use_24h;
    o["show_seconds"] = cfg.show_seconds;
    o["night_mode"] = standby_night_mode_to_str(cfg.night_mode);
    o["burn_in_protection"] = cfg.burn_in_protection;
    o["screensaver_eco_enabled"] = cfg.screensaver_eco_enabled;
    o["screensaver_eco_minutes"] = cfg.screensaver_eco_minutes;
    o["screensaver_dim_enabled"] = cfg.screensaver_dim_enabled;
    return JsonValue(std::move(o));
}

StandbyLaunchContext parse_standby_context_json(const JsonValue& obj) {
    StandbyLaunchContext ctx{};
    if (!obj.is_object()) return ctx;
    ctx.trigger = obj.get_string("trigger", "manual");
    ctx.close_on_activity = obj.get_bool("close_on_activity", false);
    if (const auto* mid = obj.get("monitor_id"); mid && mid->is_string()) {
        ctx.monitor_id = mid->as_string();
    }
    ctx.is_secondary_monitor = obj.get_bool("is_secondary_monitor", false);
    return ctx;
}

StandbyOpenRequest parse_standby_open_json(const JsonValue& payload) {
    StandbyOpenRequest req{};
    if (!payload.is_object()) return req;
    if (const auto* mon = payload.get("monitor"); mon && mon->is_object()) {
        req.monitor.id = mon->get_string("id", "");
        req.monitor.is_primary = mon->get_bool("isPrimary", true);
        req.monitor.left = static_cast<int32_t>(mon->get_number("left", 0.0));
        req.monitor.top = static_cast<int32_t>(mon->get_number("top", 0.0));
        req.monitor.width = std::max<int32_t>(320, static_cast<int32_t>(mon->get_number("width", 1920.0)));
        req.monitor.height = std::max<int32_t>(240, static_cast<int32_t>(mon->get_number("height", 1080.0)));
    }
    req.top_most = payload.get_bool("topMost", true);
    req.should_focus = payload.get_bool("shouldFocus", true);
    req.animate = payload.get_bool("animate", true);
    if (const auto* cfg = payload.get("config"); cfg && cfg->is_object()) {
        req.config = parse_standby_config_json(*cfg);
    }
    if (const auto* ctx = payload.get("context"); ctx && ctx->is_object()) {
        req.context = parse_standby_context_json(*ctx);
    }
    if (const auto* d = payload.get("data"); d && d->is_object()) {
        req.has_data = true;
        req.initial_data = *d;
    }
    return req;
}

void apply_standby_data_json(const JsonValue& data_obj, StandbyDataState& state) {
    if (!data_obj.is_object()) return;

    if (const auto* lang = data_obj.get("language"); lang && lang->is_string()) {
        state.is_id_lang = (lang->as_string() == "id" || lang->as_string() == "ID");
    }

    if (const auto* wx = data_obj.get("weather"); wx && wx->is_object()) {
        state.has_weather = true;
        state.weather_city = wx->get_string("locationName", state.weather_city);
        state.weather_temp = wx->get_string("temp", state.weather_temp);
        state.weather_cond = wx->get_string("condition", state.weather_cond);
        state.weather_code = static_cast<int>(wx->get_number("code", static_cast<double>(state.weather_code)));
    }

    if (const auto* pr = data_obj.get("prayer"); pr && pr->is_object()) {
        state.has_prayer = true;
        if (const auto* hij = pr->get("hijriDate"); hij && hij->is_string()) {
            state.hijri_date = hij->as_string();
        }
        if (const auto* mask = pr->get("completedMask"); mask && mask->is_number()) {
            state.prayer_completed_mask = static_cast<uint8_t>(static_cast<int>(mask->as_number()) & 0x1F);
        }
        if (const auto* t = pr->get("timings"); t && t->is_object()) {
            static constexpr const char* kKeys[5] = { "Fajr", "Dhuhr", "Asr", "Maghrib", "Isha" };
            for (int i = 0; i < 5; ++i) {
                std::string ts = t->get_string(kKeys[i], "");
                if (!ts.empty()) {
                    state.prayer_times[i] = ts;
                    state.prayer_mins[i] = parse_hhmm_minutes(ts, state.prayer_mins[i]);
                }
            }
        }
    }

    if (const auto* pm = data_obj.get("pomodoro"); pm && pm->is_object()) {
        state.pomo_mode = pm->get_string("mode", state.pomo_mode);
        state.pomo_remaining_sec = std::max(0, static_cast<int>(pm->get_number("remainingSec", static_cast<double>(state.pomo_remaining_sec))));
        state.pomo_total_sec = std::max(1, static_cast<int>(pm->get_number("totalSec", static_cast<double>(state.pomo_total_sec))));
        state.pomo_running = pm->get_bool("isRunning", state.pomo_running);
        state.pomo_session = std::max(1, static_cast<int>(pm->get_number("cycleSession", static_cast<double>(state.pomo_session))));
        state.pomo_sessions_per_cycle = std::max(1, static_cast<int>(pm->get_number("sessionsPerCycle", static_cast<double>(state.pomo_sessions_per_cycle))));
    }

    if (const auto* td = data_obj.get("todos"); td && td->is_object()) {
        state.todo_done_count = std::max(0, static_cast<int>(td->get_number("doneCount", 0.0)));
        state.todo_total_count = std::max(0, static_cast<int>(td->get_number("totalCount", 0.0)));
        if (const auto* arr = td->get("pending"); arr && arr->is_array()) {
            state.todos.clear();
            for (const auto& item : arr->as_array()) {
                if (!item.is_object()) continue;
                StandbyTodoItem ti;
                ti.id = item.get_string("id", "");
                ti.text = item.get_string("text", "");
                ti.completed = item.get_bool("completed", false);
                if (!ti.text.empty()) {
                    state.todos.push_back(std::move(ti));
                }
            }
        }
    }

    if (const auto* wa = data_obj.get("water"); wa && wa->is_object()) {
        state.water_ml = std::max(0, static_cast<int>(wa->get_number("intakeMl", static_cast<double>(state.water_ml))));
        state.water_goal_ml = std::max(250, static_cast<int>(wa->get_number("goalMl", static_cast<double>(state.water_goal_ml))));
        state.water_cup_ml = std::max(50, static_cast<int>(wa->get_number("cupMl", static_cast<double>(state.water_cup_ml))));
    }

    if (const auto* sys = data_obj.get("sysmon"); sys && sys->is_object()) {
        state.cpu_usage = std::clamp(static_cast<float>(sys->get_number("cpuUsage", state.cpu_usage)), 0.0f, 100.0f);
        state.cpu_ghz = std::max(0.0f, static_cast<float>(sys->get_number("cpuGhz", state.cpu_ghz)));
        state.mem_usage = std::clamp(static_cast<float>(sys->get_number("memUsage", state.mem_usage)), 0.0f, 100.0f);
        state.mem_used_gb = std::max(0.0f, static_cast<float>(sys->get_number("memUsedGb", state.mem_used_gb)));
        state.mem_total_gb = std::max(1.0f, static_cast<float>(sys->get_number("memTotalGb", state.mem_total_gb)));
    }

    if (const auto* bat = data_obj.get("battery"); bat && bat->is_object()) {
        state.battery_present = bat->get_bool("present", state.battery_present);
        state.battery_percent = std::clamp(static_cast<int>(bat->get_number("percent", static_cast<double>(state.battery_percent))), 0, 100);
        state.battery_charging = bat->get_bool("charging", state.battery_charging);
    }
}

std::string build_standby_opened_message(int64_t hwnd) {
    JsonObject root;
    root["type"] = "standby_opened";
    root["hwnd"] = static_cast<double>(hwnd);
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_standby_action_message(const StandbyActionEvent& ev) {
    JsonObject root;
    root["type"] = "standby_action";
    root["action"] = ev.action;
    if (!ev.id.empty()) root["id"] = ev.id;
    if (!ev.extra.empty()) root["extra"] = ev.extra;
    root["value"] = ev.value;
    root["flag"] = ev.flag;
    if (!ev.payload.is_null()) root["payload"] = ev.payload;
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_standby_closed_message(const std::string& reason) {
    JsonObject root;
    root["type"] = "standby_closed";
    root["reason"] = reason;
    return stringify_json(JsonValue(std::move(root)));
}

} // namespace gili
