#pragma once

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>
#include <vector>

namespace gili {

enum class NotchClipType {
    Text,
    Image
};

struct NotchClipItem {
    int id = 0;
    NotchClipType type = NotchClipType::Text;
    std::string text; // text content or OCR extracted text for image
    std::string time_label = "Just now";
    bool pinned = false;
    int img_w = 0;
    int img_h = 0;
};

struct NotchClipboardState {
    std::vector<NotchClipItem> items;
    int next_id = 10;
    std::string search_query;
    bool search_focused = false;
    float scroll_y = 0.0f;
    float scroll_target_y = 0.0f;
    int copied_id = -1;
    uint64_t copied_until_ms = 0;
    int copied_ocr_id = -1;
    uint64_t copied_ocr_until_ms = 0;
    bool ignore_next_clip_event = false;
};

enum class NotchClipHitZone {
    None,
    SearchBox,
    SearchClearBtn,
    ClearAllBtn,
    ItemBody,
    ItemPinBtn,
    ItemCopyBtn,
    ItemDeleteBtn,
    ItemCopyOcrBtn
};

struct NotchClipHitResult {
    NotchClipHitZone zone = NotchClipHitZone::None;
    int item_id = -1;
};

struct NotchClipInteraction {
    NotchClipHitZone hovered = NotchClipHitZone::None;
    int hovered_item_id = -1;
};

void populate_demo_clipboard_state(NotchClipboardState& st);
void clip_add_text_from_os(NotchClipboardState& st, const std::string& text);
void clip_copy_item_to_os(NotchClipboardState& st, int item_id, bool ocr_only, HWND hwnd);
void clip_toggle_pin(NotchClipboardState& st, int item_id);
void clip_delete_item(NotchClipboardState& st, int item_id);
float clip_compute_max_scroll_y(const D2D1_RECT_F& content_rect, const NotchClipboardState& st);

// Exact 1:1 Direct2D port of src/components/ui/ClipboardPanel.tsx
void draw_notch_clipboard_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchClipboardState& state,
    const NotchClipInteraction& inter,
    bool is_light,
    float alpha
);

NotchClipHitResult hit_test_notch_clipboard_panel(
    const D2D1_RECT_F& content_rect,
    const NotchClipboardState& state,
    float x_dip,
    float y_dip
);

} // namespace gili
