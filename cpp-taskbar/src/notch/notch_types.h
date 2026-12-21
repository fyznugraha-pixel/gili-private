#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace gili {

enum class NotchPosition {
    Top,
    TopLeft,
    TopRight,
    Left,
    Right,
    BottomLeft,
    Bottom,
    BottomRight
};

enum class NotchShape {
    Notch,
    Island
};

// Matches src/components/ui/idle/idleStyleTypes.ts (all 7 Idle Content Styles)
enum class NotchIdleStyle {
    Duotone,      // "duotone"       - SF Duotone (Apple Native)
    Swiss,        // "swiss"         - Swiss Geometric (Ultra Minimal)
    Jewels,       // "jewels"        - Luminous Jewels (Fancy / Glossy)
    SplitWing,    // "split_wing"    - Split-Wing (Dual Capsule)
    Pixel,        // "pixel"         - Pixel 8-Bit (Arcade)
    DotMatrix,    // "dot_matrix"    - Dot Matrix (Nothing LED)
    CompactBadge  // "compact_badge" - Inside-Icon (Ultra Slim)
};

enum class NotchThemeMode {
    Dark,
    Light,
    Auto
};

enum class NotchSurfaceMode {
    Solid,
    Glass,
    Clear
};

enum class NotchAnimSpeed {
    Smooth,
    Normal,
    Bouncy
};

enum class NotchSizePreset {
    Compact,
    Default,
    Large
};

enum class NotchIdleSlotKind {
    Battery,
    Clock,
    Date,
    Cpu,
    Ram,
    NetSpeed,
    Smart,
    Ping,
    Weather,
    Todo,
    Prayer,
    Fps,
    Notifications,
    Shelf,
    None
};

enum class NotchHudKind {
    None,
    Volume,
    Brightness,
    Battery
};

struct NotchConfig {
    NotchPosition position = NotchPosition::Top;
    NotchShape shape = NotchShape::Notch;
    NotchIdleStyle idle_style = NotchIdleStyle::Duotone;
    NotchThemeMode theme_mode = NotchThemeMode::Dark;
    NotchSurfaceMode surface_mode = NotchSurfaceMode::Solid;
    NotchAnimSpeed anim_speed = NotchAnimSpeed::Normal;
    NotchSizePreset idle_size_preset = NotchSizePreset::Default;
    NotchSizePreset tab_size_preset = NotchSizePreset::Default;

    std::vector<int> tab_order;
    bool show_page_dots = true;
    bool settings_in_dock = true;
    bool prevent_auto_open_media = true;
    std::string default_open_behavior = "remember_last";

    bool ears_enabled = true;
    bool optical_refraction = true;
    float island_top_offset = 10.0f;
    float opacity = 1.0f;    // 0.15..1.0
    float blur = 0.0f;       // 0..100

    bool custom_color_enabled = false;
    std::string custom_color = "#121216";
    bool custom_text_color_enabled = false;
    std::string custom_text_color = "#FFFFFF";

    NotchIdleSlotKind left_slot = NotchIdleSlotKind::Battery;
    NotchIdleSlotKind center_slot = NotchIdleSlotKind::Clock;
    NotchIdleSlotKind right_slot = NotchIdleSlotKind::Date;
    std::string target_monitor_id = "primary";
};

struct NotchIdleState {
    std::string time_text = "19:45";
    std::string date_label = "SAB";
    std::string date_num = "05";
    int battery_percent = 86;
    bool battery_charging = true;
    int cpu_pct = 24;
    int ram_pct = 52;
    float net_mbps = 12.4f;
    bool media_playing = false;
    std::string media_title;
    std::string media_artist;
    std::array<float, 16> spectrum{};
    bool pomodoro_active = false;
    std::string pomodoro_text = "25:00";
    int unread_notif_count = 0;
    int ping_ms = 14;
    std::string weather_temp = "28\xC2\xB0";
    int todo_pending_count = 3;
    std::string prayer_next_label = "Ashar";
    int fps_val = 60;
    int shelf_count = 0;
    int focus_mode = 0; // 0 normal, 1 DND, 2 gaming, 3 sleep
    bool ai_thinking = false;
    float ai_thinking_phase = 0.0f;
};

struct NotchHudState {
    NotchHudKind kind = NotchHudKind::None;
    int level = 65; // 0..100
    bool muted = false;
    std::string label = "Volume";
    uint64_t active_until_ms = 0;
    float display_level = 65.0f; // smooth VSync-interpolated bar value (0..100)
};

struct NotchSurfaceMetrics {
    float total_w = 0.0f;
    float total_h = 0.0f;
    float offset_left = 0.0f;
    float offset_top = 0.0f;
    float body_left = 0.0f;
    float body_top = 0.0f;
    float re = 0.0f;
    float rb = 0.0f;
    float rt = 0.0f;
};

struct NotchRectPx {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

} // namespace gili
