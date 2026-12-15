#pragma once

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>
#include <vector>

namespace gili {

struct NotchShelfFile {
    int id = 0;
    std::string name;
    std::string path;
    std::string ext;
    std::string size_formatted;
    bool from_phone = false;
    bool is_new = false;
    bool selected = false;
};

enum class NotchShelfTransferMode {
    Idle,
    Send,
    Receive
};

struct NotchShelfSettings {
    bool auto_remove_on_drop = false;
    bool cache_cleared = false;
};

struct NotchDropShelfState {
    std::vector<NotchShelfFile> files;
    int next_id = 10;
    float scroll_x = 0.0f;
    float scroll_target_x = 0.0f;
    bool is_drag_over = false;
    bool show_settings = false;
    NotchShelfTransferMode transfer_mode = NotchShelfTransferMode::Idle;
    int transfer_remaining_sec = 300;
    std::string transfer_url;
    int transfer_qr_size = 0;
    std::string transfer_qr_bits;
    bool link_copied = false;
    int copied_file_id = -1;
    uint64_t copied_until_ms = 0;
    NotchShelfSettings settings{};
};

enum class NotchShelfHitZone {
    None,
    // Empty state
    EmptyChooseFiles,
    EmptyReceivePhone,
    EmptySettingsBtn,
    // Toolbar (filled state)
    ToolbarDragSelected,
    ToolbarSendPhone,
    ToolbarReceivePhone,
    ToolbarSelectAll,
    ToolbarDeleteOrClear,
    ToolbarSettingsBtn,
    // File row
    ScrollLeftBtn,
    ScrollRightBtn,
    FileCardBody,
    FileCardSelectCircle,
    FileCardSendBtn,
    FileCardExplorerBtn,
    FileCardRemoveBtn,
    AddFilesCard,
    // Settings sub-view
    SettingsBackBtn,
    SettingsAutoRemoveToggle,
    SettingsOpenFolderBtn,
    SettingsClearCacheBtn,
    // Transfer modal
    TransferBackBtn,
    TransferCopyUrlBtn,
    TransferCancelBtn
};

struct NotchShelfHitResult {
    NotchShelfHitZone zone = NotchShelfHitZone::None;
    int file_id = -1;
};

struct NotchShelfInteraction {
    NotchShelfHitZone hovered = NotchShelfHitZone::None;
    int hovered_file_id = -1;
    bool dragging_row = false;
    bool dragging_file_pending = false;
    bool drag_selected_group = false;
    int drag_file_id = -1;
    bool has_dragged = false;
    float drag_start_x = 0.0f;
    float drag_start_y = 0.0f;
    float scroll_start_x = 0.0f;
};

float shelf_compute_max_scroll_x(const D2D1_RECT_F& content_rect, const NotchDropShelfState& st);
bool shelf_is_point_in_file_row(const D2D1_RECT_F& content_rect, float x_dip, float y_dip);

void populate_demo_dropshelf_state(NotchDropShelfState& st);
void shelf_add_file_path(NotchDropShelfState& st, const std::string& full_path);
void shelf_remove_file(NotchDropShelfState& st, int file_id);
void shelf_toggle_select(NotchDropShelfState& st, int file_id);
void shelf_toggle_select_all(NotchDropShelfState& st);
void shelf_delete_or_clear(NotchDropShelfState& st);
int shelf_selected_count(const NotchDropShelfState& st);

// Exact 1:1 Direct2D port of src/components/ui/DropShelfPanel.tsx (+ DropShelfSettingsView + DropShelfTransferModal)
void draw_notch_dropshelf_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchDropShelfState& state,
    const NotchShelfInteraction& inter,
    bool is_light,
    float alpha
);

NotchShelfHitResult hit_test_notch_dropshelf_panel(
    const D2D1_RECT_F& content_rect,
    const NotchDropShelfState& state,
    float x_dip,
    float y_dip
);

} // namespace gili
