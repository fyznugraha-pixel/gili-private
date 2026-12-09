#pragma once

#include "core/json_lite.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace gili {

enum class StandbyScreen {
    Widgets = 0,
    Clock = 1,
    Media = 2,
    Weather = 3,
};

enum class StandbyLeftWidget {
    ClockAnalog = 0,
    ClockDigital = 1,
    Pomodoro = 2,
    Todo = 3,
};

enum class StandbyRightWidget {
    WeatherPrayer = 0,
    Media = 1,
    Calendar = 2,
    Hydration = 3,
    System = 4,
};

enum class StandbyClockStyle {
    BoldDuo = 0,
    EditorialSerif = 1,
    MinimalMono = 2,
    AnalogRail = 3,
};

enum class StandbyNightMode {
    Off = 0,
    Auto = 1,
    Always = 2,
};

struct StandbyConfig {
    std::string activation_mode = "off";
    std::string target_monitor_id;
    int idle_minutes = 5;
    bool exit_on_mouse_move = true;
    bool pause_during_fullscreen = true;
    bool pause_during_media_video = true;
    bool always_on_top = true;
    StandbyScreen active_screen = StandbyScreen::Widgets;
    StandbyLeftWidget left_widget = StandbyLeftWidget::ClockAnalog;
    StandbyRightWidget right_widget = StandbyRightWidget::WeatherPrayer;
    StandbyClockStyle clock_style = StandbyClockStyle::BoldDuo;
    std::string clock_accent = "#f5f5f7";
    bool use_24h = true;
    bool show_seconds = true;
    StandbyNightMode night_mode = StandbyNightMode::Auto;
    bool burn_in_protection = true;
    bool screensaver_eco_enabled = true;
    int screensaver_eco_minutes = 5;
    bool screensaver_dim_enabled = true;
};

struct StandbyLaunchContext {
    std::string trigger = "manual";
    bool close_on_activity = false;
    std::string monitor_id;
    bool is_secondary_monitor = false;
};

struct StandbyMonitorRect {
    std::string id;
    bool is_primary = true;
    int32_t left = 0;
    int32_t top = 0;
    int32_t width = 1920;
    int32_t height = 1080;
};

struct StandbyOpenRequest {
    StandbyMonitorRect monitor;
    bool top_most = true;
    bool should_focus = true;
    bool animate = true;
    StandbyConfig config;
    StandbyLaunchContext context;
    bool has_data = false;
    JsonValue initial_data;
};

struct StandbyTodoItem {
    std::string id;
    std::string text;
    bool completed = false;
};

struct StandbyDataState {
    bool is_id_lang = false;

    // Weather
    bool has_weather = false;
    std::string weather_city = "Jakarta";
    std::string weather_temp = "29\xC2\xB0";
    std::string weather_cond = "Partly Cloudy";
    int weather_code = 2;

    // Prayer (Fajr, Dhuhr, Asr, Maghrib, Isha)
    bool has_prayer = false;
    std::string hijri_date;
    std::array<std::string, 5> prayer_times = { "04:38", "11:56", "15:18", "17:58", "19:10" };
    std::array<int, 5> prayer_mins = { 278, 716, 918, 1078, 1150 };
    uint8_t prayer_completed_mask = 0;

    // Pomodoro
    std::string pomo_mode = "focus"; // focus | short_break | long_break
    int pomo_remaining_sec = 1500;
    int pomo_total_sec = 1500;
    bool pomo_running = false;
    int pomo_session = 1;
    int pomo_sessions_per_cycle = 4;

    // Todo
    std::vector<StandbyTodoItem> todos;
    int todo_done_count = 0;
    int todo_total_count = 0;

    // Hydration
    int water_ml = 0;
    int water_goal_ml = 2000;
    int water_cup_ml = 250;

    // System Telemetry
    float cpu_usage = 0.0f;
    float cpu_ghz = 0.0f;
    float mem_usage = 0.0f;
    float mem_used_gb = 0.0f;
    float mem_total_gb = 16.0f;

    // Battery
    bool battery_present = false;
    int battery_percent = 100;
    bool battery_charging = false;
};

struct StandbyActionEvent {
    std::string action;
    std::string id;
    std::string extra;
    double value = 0.0;
    bool flag = false;
    JsonValue payload;
};

} // namespace gili
