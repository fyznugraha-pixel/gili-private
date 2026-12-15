#pragma once

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>
#include <vector>

namespace gili {

enum class NotchNotifCategory {
    All = 0,
    Unread = 1,
    Reminder = 2,
    Message = 3,
    System = 4
};

struct NotchNotifItem {
    int id = 0;
    std::string app_name;
    std::string badge_letter;
    D2D1_COLOR_F app_color{ 0.22f, 0.51f, 0.96f, 1.0f };
    std::string title;
    std::string body;
    std::string time_label; // "08:52"
    std::string date_group; // "TODAY", "YESTERDAY"
    NotchNotifCategory category = NotchNotifCategory::Message;
    bool read = false;
    std::string raw_id;
    std::string aumid;
};

struct NotchNotifState {
    std::vector<NotchNotifItem> items;
    std::vector<std::string> muted_apps;
    NotchNotifCategory filter_category = NotchNotifCategory::All;
    std::string filter_app; // empty = all apps
    bool dnd_active = false;
    bool armed_clear_all = false;
    uint64_t armed_clear_until_ms = 0;
    float list_scroll_y = 0.0f;
};

enum class NotchNotifHitZone {
    None,
    FilterAll,
    FilterUnread,
    FilterReminder,
    FilterMessage,
    FilterSystem,
    ClearAppFilterChip,
    MarkAllReadBtn,
    ClearAllBtn,
    NotifItemBody,
    NotifItemDeleteBtn,
    DndToggleCard,
    PerAppResetBtn,
    PerAppRow,
    PerAppMuteBtn
};

struct NotchNotifHitResult {
    NotchNotifHitZone zone = NotchNotifHitZone::None;
    int item_id = -1;
    std::string app_name;
};

struct NotchNotifInteraction {
    NotchNotifHitZone hovered = NotchNotifHitZone::None;
    int hovered_item_id = -1;
    std::string hovered_app;
};

void populate_demo_notif_state(NotchNotifState& st);
int notif_unread_count(const NotchNotifState& st);
void notif_mark_read(NotchNotifState& st, int item_id);
void notif_mark_all_read(NotchNotifState& st);
void notif_delete_item(NotchNotifState& st, int item_id);
void notif_toggle_mute_app(NotchNotifState& st, const std::string& app_name);
bool notif_is_app_muted(const NotchNotifState& st, const std::string& app_name);

// Exact 1:1 Direct2D port of src/components/ui/NotificationCenterPanel.tsx
void draw_notch_notif_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchNotifState& state,
    const NotchNotifInteraction& inter,
    bool is_light,
    float alpha
);

NotchNotifHitResult hit_test_notch_notif_panel(
    const D2D1_RECT_F& content_rect,
    const NotchNotifState& state,
    float x_dip,
    float y_dip
);

} // namespace gili
