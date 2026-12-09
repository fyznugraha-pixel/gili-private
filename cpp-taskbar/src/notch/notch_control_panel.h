#pragma once

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>
#include <vector>

namespace gili {

enum class NotchFocusMode {
    Normal,
    Dnd,
    Gaming,
    Sleep
};

enum class NotchBrightnessMode {
    Auto,
    Manual,
    Reading
};

enum class NotchControlSubmenu {
    None,
    Wifi,
    Bluetooth
};

enum class NotchPendingPower {
    None,
    Restart,
    Shutdown
};

struct NotchWifiNetwork {
    std::string ssid;
    int signal_pct = 85;
    bool is_connected = false;
    bool is_secure = true;
};

struct NotchBtDevice {
    std::string name;
    bool is_connected = false;
    int battery_pct = -1; // < 0 means unknown
};

struct NotchControlState {
    bool wifi_on = true;
    bool wifi_connected = true;
    std::string wifi_name = "Gili_5G";
    int network_ping_ms = 12;

    NotchFocusMode focus_mode = NotchFocusMode::Normal;

    bool bt_on = false;
    bool bt_connected = false;
    std::string bt_name;
    int bt_battery_pct = -1;

    bool hotspot_on = false;
    int stashed_files_count = 0;

    int brightness_pct = 82; // 0..100
    int saved_brightness_before_sleep = -1;
    NotchBrightnessMode brightness_mode = NotchBrightnessMode::Auto;
    int volume_pct = 74;     // 0..100

    // Submenus & Popover Overlays (1:1 ControlCenterPanel.tsx)
    NotchControlSubmenu active_submenu = NotchControlSubmenu::None;
    bool mode_dropdown_open = false;
    bool power_menu_open = false;
    NotchPendingPower pending_power = NotchPendingPower::None;

    std::vector<NotchWifiNetwork> wifi_networks;
    std::vector<NotchBtDevice> bt_devices;
};

enum class NotchControlHitZone {
    None,
    WifiToggleIcon,
    WifiOpenSubmenu,
    ModeQuickDndIcon,
    ModeOpenDropdown,
    ModeDropdownItem,
    BluetoothToggleIcon,
    BluetoothOpenSubmenu,
    HotspotTile,
    LockBtn,
    SleepBtn,
    PowerBtn,
    PowerRestartItem,
    PowerShutdownItem,
    PowerConfirmCancel,
    PowerConfirmExecute,
    SnipBtn,
    ClipboardBtn,
    TodoBtn,
    FilesBtn,
    BrightnessSlider,
    BrightnessModeBtn,
    VolumeSlider,
    VolumeMixerBtn,
    SubmenuBack,
    SubmenuToggleSwitch,
    SubmenuItemRow,
    SubmenuRefreshBtn,
    SubmenuSettingsBtn,
    OverlayBackdrop
};

struct NotchControlHitResult {
    NotchControlHitZone zone = NotchControlHitZone::None;
    float bar_ratio = 0.0f;
    int item_index = -1;
};

struct NotchControlInteraction {
    NotchControlHitZone hovered = NotchControlHitZone::None;
    int hovered_item_index = -1;
    bool dragging_brightness = false;
    bool dragging_volume = false;
};

void populate_demo_control_center_state(NotchControlState& out);

// Exact 1:1 Direct2D port of src/components/ui/ControlCenterPanel.tsx
void draw_notch_control_center_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchControlState& state,
    const NotchControlInteraction& inter,
    bool is_light,
    float alpha
);

NotchControlHitResult hit_test_notch_control_center_panel(
    const D2D1_RECT_F& content_rect,
    const NotchControlState& state,
    float x_dip,
    float y_dip
);

const char* notch_focus_mode_label(NotchFocusMode mode);
const char* notch_focus_mode_desc(NotchFocusMode mode);
NotchFocusMode next_notch_focus_mode(NotchFocusMode mode);
NotchBrightnessMode next_notch_brightness_mode(NotchBrightnessMode mode);

} // namespace gili
