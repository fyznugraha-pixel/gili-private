#pragma once

#include "core/json_lite.h"
#include "notch/notch_ai_chat_types.h"
#include "notch/notch_clipboard_panel.h"
#include "notch/notch_control_panel.h"
#include "notch/notch_dropshelf_panel.h"
#include "notch/notch_notes_panel.h"
#include "notch/notch_notif_panel.h"
#include "notch/notch_pomodoro_panel.h"
#include "notch/notch_prayer_types.h"
#include "notch/notch_settings_types.h"
#include "notch/notch_sysmon_panel.h"
#include "notch/notch_todo_panel.h"
#include "notch/notch_types.h"
#include "notch/notch_volume_mixer_panel.h"
#include "notch/notch_water_types.h"

#include <string>

namespace gili {

NotchIdleSlotKind parse_notch_idle_slot(const std::string& raw);
const char* notch_idle_slot_to_str(NotchIdleSlotKind slot);
const char* notch_position_to_str(NotchPosition pos);
const char* notch_idle_style_to_str(NotchIdleStyle style);

bool parse_notch_config_json(
    const JsonValue& cfg_obj,
    NotchConfig& cfg,
    NotchSettingsState& settings
);

JsonValue export_notch_config_json(
    const NotchConfig& cfg,
    const NotchSettingsState& settings
);

void apply_notch_stores_json(
    const JsonValue& stores_obj,
    NotchTodoState& todo,
    NotchPomoState& pomo,
    NotchWaterState& water,
    NotchNotesState& notes,
    NotchClipboardState& clip,
    NotchDropShelfState& shelf,
    NotchPrayerState* prayer = nullptr
);

void apply_notch_data_json(
    const JsonValue& data_obj,
    NotchControlState& control,
    NotchVolumeMixerState& mixer,
    NotchNotifState& notifs,
    NotchPrayerState& prayer,
    NotchSysMonState& sysmon,
    NotchIdleState& idle,
    NotchTodoState* todo = nullptr,
    NotchPomoState* pomo = nullptr,
    NotchWaterState* water = nullptr,
    NotchNotesState* notes = nullptr,
    NotchDropShelfState* shelf = nullptr,
    NotchClipboardState* clip = nullptr,
    NotchAiChatState* ai_chat = nullptr
);

void apply_notch_ai_chat_json(
    const JsonValue& ai_obj,
    NotchAiChatState& ai_chat
);

JsonValue export_notch_todos_json(const NotchTodoState& todo);
JsonValue export_notch_pomodoro_json(const NotchPomoState& pomo);
JsonValue export_notch_water_json(const NotchWaterState& water);
JsonValue export_notch_notes_json(const NotchNotesState& notes);
JsonValue export_notch_clipboard_json(const NotchClipboardState& clip);
JsonValue export_notch_shelf_json(const NotchDropShelfState& shelf);
JsonValue export_notch_prayer_json(const NotchPrayerState& prayer);

} // namespace gili
