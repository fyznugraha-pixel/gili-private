#pragma once

#include "core/types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace gili {

struct DockAppWindow {
    int64_t hwnd = 0;
    std::string title;
    bool is_active = false;
    bool is_minimized = false;
};

struct DockAppItem {
    std::string id;
    std::string name;
    std::string exe_name;
    std::string lnk_path;
    std::string target_path;
    std::string arguments;
    std::string icon_data_url;
    bool is_curated_icon = false;
    bool is_pinned = false;
    bool is_running = false;
    bool is_active = false;
    std::vector<DockAppWindow> windows;
};

struct SystemTrayTelemetry {
    float volume = 0.75f; // 0.0..1.0
    bool muted = false;
    bool wifi_connected = true;
    bool battery_present = false;
    int battery_percent = 100;
    bool battery_charging = false;
    int unread_notifs = 0;
};

enum class DockElementKind {
    None,
    StartButton,
    SearchButton,
    AppSlot,
    CatalogModule,
    HiddenTrayButton,
    WifiButton,
    VolumeButton,
    BatteryButton,
    NotificationsButton,
    ClockDateButton,
};

struct DockHitItem {
    DockElementKind kind = DockElementKind::None;
    std::string id;
    RectF rect_css{};
    int app_index = -1;
    int module_slot_index = -1; // index into NavbarConfig::modules for CatalogModule
    bool module_is_pill = false;
    std::string tooltip_title;
    bool is_active = false;
    int zone = 1; // 0=left, 1=center, 2=right (for FullWidth)
};

} // namespace gili
