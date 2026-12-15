#pragma once

#include <string>
#include <vector>

namespace gili {

// Native panel ids: 0 media, 1 control, 2 todo, 3 pomodoro, 4 shelf, 5 sysmon,
// 6 mixer, 7 notes, 8 clipboard, 9 water, 10 prayer, 11 ai_chat.
// Virtual dock tab ids: 12 settings, 13 notifications.
constexpr int kNotchTabCount = 12;
constexpr int kNotchAiChatTabId = 11;
constexpr int kNotchSettingsTabId = 12;
constexpr int kNotchNotifTabId = 13;

inline std::vector<int> notch_default_tab_order() {
    std::vector<int> order;
    for (int i = 0; i < kNotchTabCount; ++i) order.push_back(i);
    return order;
}

// Names match ManageableTabId in tabConfigService.ts. Returns -1 for unknown tabs.
inline int notch_tab_id_from_name(const std::string& name) {
    static const char* kNames[kNotchTabCount] = {
        "media_expanded", "quick_control", "todo", "pomodoro", "drop_shelf", "sys_monitor",
        "volume_mixer", "mini_note", "clipboard", "water_reminder", "prayer_reminder", "ai_chat"
    };
    for (int i = 0; i < kNotchTabCount; ++i) {
        if (name == kNames[i]) return i;
    }
    if (name == "notif_center") return kNotchNotifTabId;
    return -1;
}

inline int notch_tab_position(const std::vector<int>& order, int tab_id) {
    for (size_t i = 0; i < order.size(); ++i) {
        if (order[i] == tab_id) return static_cast<int>(i);
    }
    return -1;
}

} // namespace gili
