#pragma once

#include "standby/standby_types.h"

#include <string>

namespace gili {

StandbyScreen parse_standby_screen(const std::string& s);
const char* standby_screen_to_str(StandbyScreen s);

StandbyLeftWidget parse_standby_left_widget(const std::string& s);
const char* standby_left_widget_to_str(StandbyLeftWidget w);

StandbyRightWidget parse_standby_right_widget(const std::string& s);
const char* standby_right_widget_to_str(StandbyRightWidget w);

StandbyClockStyle parse_standby_clock_style(const std::string& s);
const char* standby_clock_style_to_str(StandbyClockStyle s);

StandbyNightMode parse_standby_night_mode(const std::string& s);
const char* standby_night_mode_to_str(StandbyNightMode m);

bool is_standby_night_active(StandbyNightMode mode, int local_hour, int manual_override);
void compute_standby_burn_in_offset(int step_index, bool deep_eco, float& out_dx, float& out_dy);

StandbyConfig parse_standby_config_json(const JsonValue& obj, const StandbyConfig& fallback = StandbyConfig{});
JsonValue standby_config_to_json(const StandbyConfig& cfg);
StandbyLaunchContext parse_standby_context_json(const JsonValue& obj);
StandbyOpenRequest parse_standby_open_json(const JsonValue& payload);
void apply_standby_data_json(const JsonValue& data_obj, StandbyDataState& state);

std::string build_standby_opened_message(int64_t hwnd);
std::string build_standby_action_message(const StandbyActionEvent& ev);
std::string build_standby_closed_message(const std::string& reason);

} // namespace gili
