#pragma once

#include "notch/notch_types.h"

#include <cstdint>
#include <d2d1_3.h>
#include <dwrite.h>
#include <string>

namespace gili {

struct NotchColorPickerState {
    int category_idx = 0;      // 0..3 (4 template categories)
    std::string hex_draft;     // active hex editing buffer without '#'
    bool hex_focused = false;
    uint64_t copied_until_ms = 0;
};

struct NotchSettingsState {
    // Sizing & Typography (AppearanceTab.tsx)
    int idle_size_idx = 1;            // 0:Compact, 1:Default, 2:Large
    int tab_size_idx = 1;             // 0:Compact, 1:Default, 2:Large
    int font_size_idx = 1;            // 0:Small, 1:Default, 2:Large
    bool follow_system_text_scale = true;
    float system_text_scale = 1.0f;

    // Custom Color Pickers (AppearanceTab.tsx -> CustomColorPicker.tsx)
    NotchColorPickerState surface_picker{};
    NotchColorPickerState text_picker{};

    // Quick Core Behavior (SettingsPanel.tsx)
    int close_delay_idx = 1;          // 0:Instant, 1:1s, 2:3s, 3:Manual
    bool auto_compact = true;
    bool auto_compact_maximized = false;
    bool sound_fx = true;
    bool clipboard_enabled = true;
    bool ocr_enabled = false;
    bool media_enabled = true;

    // Weather Location (WeatherLocationSetting.tsx)
    bool weather_expanded = false;
    std::string weather_custom_city;
    std::string weather_custom_admin;
    std::string weather_search_query;
    bool weather_search_focused = false;

    // Temperature Units (TemperatureUnitSetting.tsx: Weather + System CPU/GPU)
    bool weather_temp_fahrenheit = false;
    bool system_temp_fahrenheit = false;

    // Smooth vertical scroll
    float scroll_y = 0.0f;
    float scroll_target_y = 0.0f;
};

enum class NotchSettingsSlider {
    None,
    TopOffset,
    Transparency,
    Blur,
    SurfaceHue,
    SurfaceLightness,
    SurfaceSaturation,
    TextHue,
    TextLightness,
    TextSaturation
};

enum class NotchSettingsHitZone {
    None,
    OpenFullWindowBanner,
    ShapeNotchCard,
    ShapeIslandCard,
    TopOffsetSlider,
    PositionBtn,              // index 0..7 matching NotchPosition
    EarsSwitch,
    ThemeSegBtn,              // index 0:Dark, 1:Light, 2:Auto
    SurfacePresetBtn,         // index 0:Solid, 1:Liquid Glass, 2:Clear
    TransparencySlider,
    BlurSlider,
    PreviewTabBtn,            // index 0:Control Center (1), 1:SysMonitor (5), 2:Music (0)
    IdleSizeSegBtn,           // index 0..2
    TabSizeSegBtn,            // index 0..2
    FontSizeSegBtn,           // index 0..2
    FollowTextScaleSwitch,
    IdleColorSwitch,
    IdleTextColorSwitch,
    // Embedded CustomColorPicker controls (index encodes category/swatch; picker_is_text distinguishes surface vs text)
    ColorHexInput,
    ColorCopyBtn,
    ColorResetBtn,
    ColorHueSlider,
    ColorLightnessSlider,
    ColorSaturationSlider,
    ColorCategoryBtn,         // index 0..3
    ColorSwatchBtn,           // index 0..7
    AnimSpeedSegBtn,          // index 0:Smooth, 1:Normal, 2:Bouncy
    CloseDelaySegBtn,         // index 0..3
    AutoCompactSwitch,
    AutoCompactModeBtn,       // index 0:Browser, 1:Maximized
    SoundFxSwitch,
    WeatherAccordionRow,
    WeatherSearchBox,
    WeatherSearchClearBtn,
    WeatherResetAutoBtn,
    WeatherRestartOnboardingBtn,
    WeatherCityResultItem,    // index into preset/filtered city list
    WeatherTempUnitBtn,       // index 0:C, 1:F
    SystemTempUnitBtn         // index 0:C, 1:F
};

struct NotchSettingsHitResult {
    NotchSettingsHitZone zone = NotchSettingsHitZone::None;
    int index = -1;
    bool picker_is_text = false;
    float slider_ratio = 0.0f;
};

struct NotchSettingsInteraction {
    NotchSettingsHitZone hovered = NotchSettingsHitZone::None;
    int hovered_index = -1;
    NotchSettingsSlider dragging = NotchSettingsSlider::None;
};

float settings_compute_max_scroll_y(
    const D2D1_RECT_F& content_rect,
    const NotchConfig& cfg,
    const NotchSettingsState& st
);

float settings_compute_slider_ratio(
    const D2D1_RECT_F& content_rect,
    NotchSettingsSlider slider,
    float x_dip
);

void settings_apply_hsl_slider(
    std::string& hex_color,
    NotchColorPickerState& picker,
    int channel, // 0:Hue, 1:Lightness, 2:Saturation
    float ratio
);

void settings_apply_swatch(
    std::string& hex_color,
    NotchColorPickerState& picker,
    bool is_text_mode,
    int swatch_idx
);

void settings_copy_hex_to_clipboard(
    const std::string& hex_color,
    NotchColorPickerState& picker,
    HWND owner_hwnd
);

void draw_notch_settings_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchConfig& cfg,
    const NotchSettingsState& state,
    const NotchSettingsInteraction& inter,
    bool is_light,
    float alpha
);

NotchSettingsHitResult hit_test_notch_settings_panel(
    const D2D1_RECT_F& content_rect,
    const NotchConfig& cfg,
    const NotchSettingsState& state,
    float x_dip,
    float y_dip
);

} // namespace gili
