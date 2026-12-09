#pragma once

#include "notch/notch_control_panel.h"

namespace gili {

// Renders the Wi-Fi or Bluetooth Submenu inside Control Center (1:1 WifiSubmenu.tsx & BluetoothSubmenu.tsx).
void draw_notch_control_submenu(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchControlState& state,
    const NotchControlInteraction& inter,
    bool is_light,
    float alpha
);

NotchControlHitResult hit_test_notch_control_submenu(
    const D2D1_RECT_F& content_rect,
    const NotchControlState& state,
    float x_dip,
    float y_dip
);

// Renders the Focus Mode floating dropdown (anchored under Mode tile).
void draw_notch_mode_dropdown(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& mode_tile_rect,
    const NotchControlState& state,
    const NotchControlInteraction& inter,
    bool is_light,
    float alpha
);

NotchControlHitResult hit_test_notch_mode_dropdown(
    const D2D1_RECT_F& mode_tile_rect,
    float x_dip,
    float y_dip
);

// Renders the Power dropdown with 2-step inline confirmation (anchored under Session card).
void draw_notch_power_dropdown(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& session_card_rect,
    const NotchControlState& state,
    const NotchControlInteraction& inter,
    bool is_light,
    float alpha
);

NotchControlHitResult hit_test_notch_power_dropdown(
    const D2D1_RECT_F& session_card_rect,
    const NotchControlState& state,
    float x_dip,
    float y_dip
);

} // namespace gili
