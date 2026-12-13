#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace gili {

enum class DockShape {
    Floating,
    Anchored,
    FullWidth,
};

enum class DockPosition {
    Bottom,
    Top,
    Left,
    Right,
};

enum class FullWidthAlign {
    Left,
    Center,
    Right,
};

enum class DockStyle {
    Solid,
    Liquid,
    FollowNotch,
};

enum class DockBackground {
    FollowNotch,
    Black,
    Custom,
};

enum class AutoHideMode {
    Normal,
    MaxSize,
};

enum class IconSpacing {
    Tight,
    Normal,
    Roomy,
};

struct ColorF {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

struct RectF {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
};

struct RectI {
    int32_t left = 0;
    int32_t top = 0;
    int32_t right = 0;
    int32_t bottom = 0;

    int32_t width() const { return right - left; }
    int32_t height() const { return bottom - top; }
};

struct ModuleSlotConfig {
    std::string id;
    int group = 2;
    bool enabled = true;
    std::string view = "compact";
    std::string fw_zone;
};

struct NotchThemeState {
    bool is_light = false;
    float opacity = 0.78f;
    float blur = 68.0f;
    bool is_translucent = true;
};

struct NavbarConfig {
    bool enabled = true;
    bool hide_windows_taskbar = false;
    DockShape shape = DockShape::Floating;
    FullWidthAlign full_width_align = FullWidthAlign::Center;
    DockPosition position = DockPosition::Bottom;
    std::string monitor_id = "all";

    float corner_radius = 15.0f;
    float distance_from_edge = 14.0f;
    float taskbar_height = 48.0f;
    float icon_size = 40.0f;

    IconSpacing icon_spacing = IconSpacing::Tight;
    float module_gap = 4.0f;
    float module_apps_gap = 8.0f;

    DockStyle style = DockStyle::Liquid;
    DockBackground background = DockBackground::Black;
    std::string custom_color;
    std::string accent = "#3882F6";
    float opacity = 78.0f; // 20..100
    float blur = 68.0f;    // 0..100

    std::string module_style = "colorful";
    std::string module_custom_color = "#1d4ed8";
    std::string icon_theme = "fluent";

    bool auto_hide = false;
    AutoHideMode auto_hide_mode = AutoHideMode::Normal;
    bool genie_animation = true;
    bool use_gili_start = false;
    bool use_gili_search = false;
    bool use_gili_quick_settings = false;
    bool use_gili_volume_output = false;
    bool use_gili_notifications_calendar = false;
    bool use_gili_tray = false;
    bool window_previews = true;
    bool magnify = true;
    bool app_labels = false;
    bool clock_24h = true;
    bool optical_refraction = true; // HLSL Liquid Glass silky center blur + curved rim refraction (active only in Liquid style)
    std::string language = "en";

    std::vector<ModuleSlotConfig> modules;
    NotchThemeState notch_theme;

    bool is_vertical() const {
        return position == DockPosition::Left || position == DockPosition::Right;
    }

    bool is_edge_flush() const {
        return shape == DockShape::Anchored || shape == DockShape::FullWidth;
    }

    float base_gap_px() const {
        switch (icon_spacing) {
            case IconSpacing::Roomy: return 8.0f;
            case IconSpacing::Normal: return 4.0f;
            case IconSpacing::Tight:
            default: return 2.0f;
        }
    }
};

struct MonitorDescriptor {
    std::string id;
    std::string device_name;
    int index = 0;
    bool is_primary = false;
    RectI bounds{};
    RectI work_area{};
    float dpi_scale = 1.0f;
};

struct DockWindowRuntimeState {
    bool is_fullscreen = false;
    bool is_window_overlapping = false;
    bool is_cursor_hitting = false;
    bool has_open_flyout = false;
    std::string active_flyout_target;
};

} // namespace gili
