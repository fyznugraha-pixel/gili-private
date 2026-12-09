#pragma once

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>
#include <vector>

namespace gili {

struct NotchNoteCheckItem {
    int id = 0;
    std::string text;
    bool checked = false;
};

struct NotchNoteItem {
    int id = 0;
    std::string title;
    std::string content;
    int color_idx = 0; // 0:blue, 1:emerald, 2:amber, 3:coral
    bool pinned = false;
    bool is_checklist = false;
    std::vector<NotchNoteCheckItem> checklist;
    std::string time_label = "09:20";
};

enum class NotchNoteEditField {
    None,
    Search,
    Title,
    Body
};

struct NotchNotesState {
    std::vector<NotchNoteItem> notes;
    int next_id = 10;
    int editing_note_id = -1; // -1 = cards view
    NotchNoteEditField focused_field = NotchNoteEditField::None;
    std::string search_query;
    float scroll_x = 0.0f;
    float scroll_target_x = 0.0f;
    int focused_check_idx = -1;
    int armed_delete_id = -1;
    uint64_t armed_delete_until_ms = 0;
    bool copied = false;
    uint64_t copied_until_ms = 0;
};

enum class NotchNotesHitZone {
    None,
    // Cards View
    SearchBox,
    SearchClearBtn,
    NewNoteBtn,
    ToolbarScrollLeftBtn,
    ToolbarScrollRightBtn,
    ScrollLeftBtn,
    ScrollRightBtn,
    CardBody,
    CardPinBtn,
    CardDeleteBtn,
    // Editor View
    EditorBackBtn,
    EditorPinBtn,
    EditorCopyBtn,
    EditorDeleteBtn,
    EditorDoneBtn,
    EditorTitleBox,
    EditorBodyBox,
    EditorChecklistToggleItem,
    EditorChecklistFocusText,
    FmtChecklistBtn,
    FmtBulletBtn,
    FmtBoldBtn,
    FmtLinkBtn,
    ColorDotBtn
};

struct NotchNotesHitResult {
    NotchNotesHitZone zone = NotchNotesHitZone::None;
    int id = -1; // note id, check item idx, or color idx
};

struct NotchNotesInteraction {
    NotchNotesHitZone hovered = NotchNotesHitZone::None;
    int hovered_id = -1;
    bool dragging_row = false;
    bool has_dragged = false;
    float drag_start_x = 0.0f;
    float scroll_start_x = 0.0f;
};

float notes_compute_max_scroll_x(const D2D1_RECT_F& content_rect, const NotchNotesState& st);
bool notes_is_point_in_cards_row(const D2D1_RECT_F& content_rect, float x_dip, float y_dip);

void populate_demo_notes_state(NotchNotesState& st);
NotchNoteItem* notes_find_by_id(NotchNotesState& st, int id);
int notes_create_new(NotchNotesState& st);
void notes_toggle_pin(NotchNotesState& st, int id);
void notes_request_delete(NotchNotesState& st, int id);
void notes_toggle_checklist_mode(NotchNoteItem& n);
void notes_copy_active_to_clipboard(NotchNotesState& st, HWND hwnd);

// Exact 1:1 Direct2D port of src/components/ui/MiniNotePanel.tsx (Cards View + Editor View)
void draw_notch_notes_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchNotesState& state,
    const NotchNotesInteraction& inter,
    bool is_light,
    float alpha
);

NotchNotesHitResult hit_test_notch_notes_panel(
    const D2D1_RECT_F& content_rect,
    const NotchNotesState& state,
    float x_dip,
    float y_dip
);

} // namespace gili
