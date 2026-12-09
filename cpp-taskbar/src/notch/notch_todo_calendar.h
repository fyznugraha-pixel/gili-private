#pragma once

#include "notch/notch_todo_panel.h"

namespace gili {

// Exact 1:1 Direct2D port of src/components/ui/todo/TodoCalendarView.tsx
void draw_notch_todo_calendar_view(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchTodoState& state,
    const NotchTodoInteraction& inter,
    bool is_light,
    float alpha
);

NotchTodoHitResult hit_test_notch_todo_calendar_view(
    const D2D1_RECT_F& content_rect,
    const NotchTodoState& state,
    float x_dip,
    float y_dip
);

void todo_calendar_step_minutes(NotchTodoCalendarState& cal, int delta_min);
void todo_calendar_apply_preset(NotchTodoCalendarState& cal, int preset_idx);

} // namespace gili
