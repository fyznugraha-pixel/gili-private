#pragma once

#include "notch/notch_notes_panel.h"
#include "notch/notch_todo_panel.h"

#include <d2d1_3.h>
#include <dwrite.h>

#include <cstdint>
#include <string>

namespace gili {

enum class NotchQuickCaptureKind {
    None,
    QuickTodo,
    QuickNote
};

struct QuickTodoNlpResult {
    bool has_date = false;
    bool has_time = false;
    size_t start_idx = 0;
    size_t end_idx = 0;
    std::string raw_matched;
    std::string clean_text;
    int64_t due_at_ms = 0;
    std::string due_badge;   // Canonical English ("Today", "Tomorrow", "Fri", etc.)
    std::string due_time;    // "HH:MM" or empty
    std::string chip_label;  // Localized chip label ("Besok · 14:00" / "Tomorrow · 14:00")
    bool is_upcoming = false;
};

struct NotchQuickCaptureState {
    NotchQuickCaptureKind kind = NotchQuickCaptureKind::None;
    std::string input_text;
    std::string shortcut_label;

    // Quick Todo options
    int manual_preset = -1; // -1: none, 0: today, 1: tomorrow, 2: weekend, 3: custom
    int64_t manual_due_at_ms = 0;
    bool manual_has_time = false;
    std::string manual_due_badge;
    std::string manual_due_time;
    std::string manual_chip_label;
    bool manual_is_upcoming = false;
    bool custom_picker_open = false;
    int custom_day_offset = 0;
    int custom_hour = 9;
    int custom_minute = 0;
    std::string custom_day_label;
    bool remind_10m = true;
    int repeat_idx = 0; // 0: None, 1: Daily, 2: Weekdays, 3: Weekly, 4: Monthly
    QuickTodoNlpResult nlp{};

    // Quick Note options
    int note_color_idx = 0; // 0: blue, 1: emerald, 2: amber, 3: coral
    bool note_pinned = false;

    // Saved confirmation state
    bool saved = false;
    int saved_id = -1;
    std::string saved_title;
    std::string saved_badge;
    uint64_t opened_at_ms = 0;
    uint64_t saved_at_ms = 0;
    uint64_t auto_close_at_ms = 0;
    int selected_idx = 0;
    bool caret_visible = true;

    bool has_effective_due() const {
        return manual_due_at_ms > 0 || (nlp.has_date && nlp.due_at_ms > 0);
    }

    int64_t effective_due_at_ms() const {
        return (manual_due_at_ms > 0) ? manual_due_at_ms : (nlp.has_date ? nlp.due_at_ms : 0);
    }

    bool effective_has_time() const {
        return (manual_due_at_ms > 0) ? manual_has_time : (nlp.has_date && nlp.has_time);
    }

    std::string effective_chip_label() const {
        return (manual_due_at_ms > 0) ? manual_chip_label : nlp.chip_label;
    }

    std::string effective_due_badge() const {
        return (manual_due_at_ms > 0) ? manual_due_badge : nlp.due_badge;
    }

    std::string effective_due_time() const {
        return (manual_due_at_ms > 0) ? manual_due_time : nlp.due_time;
    }

    bool effective_is_upcoming() const {
        return (manual_due_at_ms > 0) ? manual_is_upcoming : nlp.is_upcoming;
    }
};

enum class NotchQuickCaptureHitZone {
    None,
    Body,
    InputBox,
    CancelBtn,
    SaveBtn,
    UndoBtn,
    OpenFullBtn,
    TodoDateChipClear,
    TodoSetTimeBtn,
    TodoPickerDayPrev,
    TodoPickerDayNext,
    TodoPickerTimePrev,
    TodoPickerTimeNext,
    TodoRemindToggle,
    TodoPresetToday,
    TodoPresetTomorrow,
    TodoPresetWeekend,
    TodoRepeatChip,
    TodoSavedRow,
    NoteColorDot,
    NotePinToggle,
    NoteSavedRow
};

struct NotchQuickCaptureHitResult {
    NotchQuickCaptureHitZone zone = NotchQuickCaptureHitZone::None;
    int id = -1; // repeat_idx, color_idx, todo item id, or note id
};

struct NotchQuickCaptureInteraction {
    NotchQuickCaptureHitZone hovered = NotchQuickCaptureHitZone::None;
    int hovered_id = -1;
};

// Pure NLP date/time parser supporting Indonesian and English phrases.
// If ref_local is nullptr, uses current local time via GetLocalTime.
QuickTodoNlpResult parse_quick_todo_nlp(
    const std::string& text,
    bool is_id_lang,
    const SYSTEMTIME* ref_local = nullptr
);

// Applies or toggles manual date preset (0: today, 1: tomorrow, 2: weekend).
void quick_todo_toggle_preset(
    NotchQuickCaptureState& st,
    int preset_idx,
    bool is_id_lang,
    const SYSTEMTIME* ref_local = nullptr
);

// Toggles inline custom date/time picker and applies custom due time.
void quick_todo_toggle_custom_picker(
    NotchQuickCaptureState& st,
    bool is_id_lang,
    const SYSTEMTIME* ref_local = nullptr
);

// Steps inline custom date/time picker by days and/or minutes (wrapping cleanly across midnight).
void quick_todo_step_custom_picker(
    NotchQuickCaptureState& st,
    int delta_days,
    int delta_minutes,
    bool is_id_lang,
    const SYSTEMTIME* ref_local = nullptr
);

std::vector<int> quick_todo_upcoming_ids(const NotchTodoState& todos);

void quick_capture_compute_dimensions(
    const NotchQuickCaptureState& st,
    bool is_island,
    bool ears_enabled,
    float& out_w,
    float& out_h,
    float& out_rb,
    float& out_re
);

void draw_notch_quick_capture(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchQuickCaptureState& state,
    const NotchQuickCaptureInteraction& inter,
    const NotchTodoState& todos,
    const NotchNotesState& notes,
    bool is_light,
    float alpha
);

NotchQuickCaptureHitResult hit_test_notch_quick_capture(
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchQuickCaptureState& state,
    const NotchTodoState& todos,
    const NotchNotesState& notes,
    float x_dip,
    float y_dip
);

} // namespace gili
