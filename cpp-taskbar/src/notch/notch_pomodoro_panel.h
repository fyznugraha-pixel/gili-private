#pragma once

#include "notch/notch_todo_panel.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>

namespace gili {

enum class NotchPomoMode {
    Focus,
    ShortBreak,
    LongBreak
};

struct NotchPomoSettings {
    int focus_min = 25;
    int short_break_min = 5;
    int long_break_min = 15;
    int sessions_per_cycle = 4;
    bool auto_start_next = false;
    bool sound_on_complete = true;
    bool show_idle_timer = true;
    bool mute_notifs_on_focus = false;
};

struct NotchPomoState {
    NotchPomoMode mode = NotchPomoMode::Focus;
    int remaining_sec = 25 * 60;
    int total_sec = 25 * 60;
    bool is_running = false;
    int current_cycle_session = 1;
    int completed_sessions_today = 0;
    int focus_minutes_today = 0;
    int focused_task_id = -1; // -1 = no linked task
    bool show_settings = false;
    bool task_dropdown_open = false;
    NotchPomoSettings settings{};
};

enum class NotchPomoHitZone {
    None,
    ModeFocus,
    ModeShortBreak,
    ModeLongBreak,
    OpenSettingsBtn,
    TaskSelectorBtn,
    TaskDropdownItem,
    ResetBtn,
    PlayPauseBtn,
    SkipBtn,
    SettingsBackBtn,
    SettingsResetDefaultBtn,
    DurationMinus,
    DurationPlus,
    BehaviorToggle,
    OverlayBackdrop
};

struct NotchPomoHitResult {
    NotchPomoHitZone zone = NotchPomoHitZone::None;
    int index = -1; // row index (0..3) or task id (-1 = none)
};

struct NotchPomoInteraction {
    NotchPomoHitZone hovered = NotchPomoHitZone::None;
    int hovered_index = -1;
};

void pomo_select_mode(NotchPomoState& st, NotchPomoMode mode);
void pomo_reset_session(NotchPomoState& st);
void pomo_skip_session(NotchPomoState& st, bool count_as_completed = false);
bool pomo_tick_one_second(NotchPomoState& st);
void pomo_adjust_duration(NotchPomoState& st, int row_idx, int sign);
void pomo_toggle_behavior(NotchPomoState& st, int row_idx);
std::string pomo_format_mmss(int seconds);

// Exact 1:1 Direct2D port of src/components/ui/PomodoroPanel.tsx (Main View + Settings Sub-View)
void draw_notch_pomodoro_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchPomoState& state,
    const NotchTodoState& todo_state,
    const NotchPomoInteraction& inter,
    bool is_light,
    float alpha
);

NotchPomoHitResult hit_test_notch_pomodoro_panel(
    const D2D1_RECT_F& content_rect,
    const NotchPomoState& state,
    const NotchTodoState& todo_state,
    float x_dip,
    float y_dip
);

} // namespace gili
