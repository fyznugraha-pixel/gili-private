#pragma once

#include "notch/notch_settings_types.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>

namespace gili {

constexpr float kNotchColorPickerHeight = 278.0f;

struct HslColor {
    int h = 220; // 0..360
    int s = 60;  // 0..100
    int l = 20;  // 2..95
};

std::string normalize_hex_str(const std::string& raw, const std::string& fallback);
HslColor hex_to_hsl_color(const std::string& hex);
std::string hsl_to_hex_color(int h, int s, int l);
D2D1_COLOR_F hex_to_d2d_color(const std::string& hex, float alpha = 1.0f);
float hex_perceived_luminance(const std::string& hex);

// Exact 1:1 Direct2D port of CustomColorPicker.tsx (Live Idle Notch Preview + HEX Input/Copy/Reset + 3 HSL Gradient Sliders + 4x8 Templates)
void draw_notch_color_picker(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& box,
    const std::string& hex_value,
    const NotchColorPickerState& picker,
    bool is_text_mode,
    const std::string& partner_hex,
    bool is_light,
    float alpha
);

NotchSettingsHitResult hit_test_notch_color_picker(
    const D2D1_RECT_F& box,
    bool is_text_mode,
    float x_dip,
    float y_dip
);

} // namespace gili
