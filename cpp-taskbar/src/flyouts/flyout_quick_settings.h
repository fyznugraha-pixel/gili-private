#pragma once

#include "flyouts/flyout_types.h"
#include "flyouts/flyout_ui.h"

#include <functional>
#include <string>
#include <vector>

namespace gili {

struct QuickWifiNet {
    std::string ssid;
    int signal_pct = 80;
    bool secured = true;
    bool connected = false;
};

struct QuickBtDevice {
    std::string name;
    std::string address;
    bool connected = false;
    int battery_pct = -1;
};

struct QuickSettingsFlyoutState {
    // Submenu: "" (main), "wifi", "bluetooth", "accessibility"
    std::string submenu;
    int tile_page = 0; // 0 = Connectivity & Display, 1 = System Tools

    // Optional media card
    bool has_media = false;
    bool media_playing = false;
    std::string media_title;
    std::string media_artist;
    float media_progress = 0.35f;

    // Toggles
    bool wifi_enabled = true;
    std::string wifi_ssid = "Wi-Fi";
    bool bt_enabled = true;
    std::string bt_connected_name;
    bool airplane_mode = false;
    bool battery_saver = false;
    bool night_light = false;
    bool hotspot_enabled = false;
    bool dnd_enabled = false;
    int accessibility_active_count = 0;
    bool a11y_magnifier = false;
    bool a11y_color_filter = false;
    bool a11y_narrator = false;
    bool a11y_mono_audio = false;
    bool a11y_live_captions = false;

    // Sliders & power
    int brightness_pct = 75;
    float master_volume = 0.72f;
    bool master_muted = false;
    int battery_pct = 100;
    bool battery_charging = false;

    // Submenu lists
    std::vector<QuickWifiNet> wifi_nets;
    std::vector<QuickBtDevice> bt_devices;
};

void compute_quick_settings_flyout_size(
    QuickSettingsStyle style,
    const QuickSettingsFlyoutState& state,
    float& out_w,
    float& out_h
);

// Shared helpers for modular Quick Settings layout renderers
void qs_draw_compact_media_card(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    float x0,
    float y,
    float width,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action
);

void qs_draw_footer_bar(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    float x0,
    float x1,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
);

float draw_quick_settings_flyout(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    QuickSettingsStyle style,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& on_switch_to_volume,
    const std::function<void()>& close_flyout
);

} // namespace gili
