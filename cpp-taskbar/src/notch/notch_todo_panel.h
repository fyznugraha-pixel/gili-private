#pragma once

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>
#include <vector>

namespace gili {

enum class NotchTodoFilter {
    Today,
    Upcoming,
    All
};

enum class NotchTodoDueStatus {
    None,
    Overdue,
    Urgent,
    Soon,
    Upcoming
};

struct NotchTodoItem {
    int id = 0;
    std::string text;
    bool completed = false;
    bool is_upcoming = false;
    std::string repeat_badge; // "", "Daily", "Weekdays", "Weekly"
    std::string due_badge;    // e.g., "12 min", "Tomorrow", "Overdue 1h"
    std::string due_time;     // e.g., "20:00"
    NotchTodoDueStatus due_status = NotchTodoDueStatus::None;
    int64_t due_at_ms = 0;
    bool remind_on_time = true;
    bool remind_10m = true;
    bool remind_1h = false;
};

struct NotchTodoCalendarState {
    bool open = false;
    int target_task_id = -1; // -1 = new task composer, >0 = existing task id
    std::string title;
    int view_year = 2026;
    int view_month = 12;     // 1..12
    int sel_year = 2026;
    int sel_month = 12;
    int sel_day = 5;
    int sel_hour = 21;
    int sel_minute = 30;
    bool remind_on_time = true;
    bool remind_10m = true;
    bool remind_1h = false;
    int repeat_idx = 0;      // 0: None, 1: Daily, 2: Weekdays, 3: Weekly
};

struct NotchTodoState {
    NotchTodoFilter filter = NotchTodoFilter::Today;
    bool composer_open = false;
    std::string composer_text;
    int composer_due_preset = 0; // 0: Today 20:00, 1: Tomorrow, 2: No Time, 3: Custom
    int composer_repeat = 0;     // 0: None, 1: Daily, 2: Weekdays, 3: Weekly
    std::string composer_custom_time;
    std::string composer_custom_badge;
    bool composer_custom_upcoming = false;
    bool show_completed = false;
    int armed_delete_id = -1;
    uint64_t armed_delete_until_ms = 0;
    int editing_task_id = -1;
    std::string editing_text;
    NotchTodoCalendarState calendar{};
    int next_id = 10;
    float scroll_y = 0.0f;
    std::vector<NotchTodoItem> items;
};

enum class NotchTodoHitZone {
    None,
    FilterToday,
    FilterUpcoming,
    FilterAll,
    ComposerBox,
    ComposerSubmit,
    ComposerCancel,
    ComposerPresetToday,
    ComposerPresetTomorrow,
    ComposerPresetNone,
    ComposerPresetCalendar,
    ComposerPresetRepeat,
    TaskCheckbox,
    TaskRow,
    TaskPomodoroBtn,
    TaskReminderBtn,
    TaskSnoozeBtn,
    TaskEditBtn,
    TaskDeleteBtn,
    TaskDueBadge,
    CompletedHeader,
    CalBack,
    CalRemove,
    CalSave,
    CalPrevMonth,
    CalNextMonth,
    CalDayCell,
    CalPresetToday,
    CalPresetTomorrow,
    CalPresetWeekend,
    CalPresetNextWeek,
    CalStepMinus15,
    CalStepPlus15,
    CalRemindOnTime,
    CalRemind10m,
    CalRemind1h,
    CalRepeatCycle
};

struct NotchTodoHitResult {
    NotchTodoHitZone zone = NotchTodoHitZone::None;
    int task_id = -1;
    int day_value = 0;
};

struct NotchTodoInteraction {
    NotchTodoHitZone hovered = NotchTodoHitZone::None;
    int hovered_task_id = -1;
};

void populate_demo_todo_state(NotchTodoState& out);

// Exact 1:1 Direct2D port of src/components/ui/TodoListPanel.tsx
void draw_notch_todo_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchTodoState& state,
    const NotchTodoInteraction& inter,
    bool is_light,
    float alpha
);

NotchTodoHitResult hit_test_notch_todo_panel(
    const D2D1_RECT_F& content_rect,
    const NotchTodoState& state,
    float x_dip,
    float y_dip
);

void todo_add_from_composer(NotchTodoState& state);
void todo_toggle_item(NotchTodoState& state, int task_id);
void todo_request_delete_item(NotchTodoState& state, int task_id);
void todo_snooze_one_hour(NotchTodoState& state, int task_id);
void todo_open_calendar_for_task(NotchTodoState& state, int task_id);
void todo_save_calendar(NotchTodoState& state, bool clear_deadline);
void todo_commit_inline_edit(NotchTodoState& state);

} // namespace gili
