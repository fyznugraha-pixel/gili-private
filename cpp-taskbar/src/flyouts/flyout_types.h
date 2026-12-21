#pragma once

#include "core/glass_math.h"
#include "core/types.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <winrt/base.h>

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace gili {

enum class FlyoutTarget {
    None,
    Start,
    Search,
    QuickSettings,
    Volume,
    NotificationsCalendar,
    Tray,
    CatalogModule,
};

struct FlyoutPalette {
    bool is_light = false;
    bool is_liquid = true;
    D2D1_COLOR_F text{};
    D2D1_COLOR_F text_2{};
    D2D1_COLOR_F text_muted{};
    D2D1_COLOR_F accent{};
    D2D1_COLOR_F accent_text{};
    D2D1_COLOR_F link{};
    D2D1_COLOR_F card_bg{};
    D2D1_COLOR_F card_border{};
    D2D1_COLOR_F chip_bg{};
    D2D1_COLOR_F chip_hover{};
    D2D1_COLOR_F item_hover{};
    D2D1_COLOR_F item_selected{};
    D2D1_COLOR_F separator{};
    D2D1_COLOR_F slider_track{};
    D2D1_COLOR_F slider_fill{};
    D2D1_COLOR_F danger_bg{};
    D2D1_COLOR_F danger_text{};
};

struct FlyoutAnimSample {
    float opacity = 1.0f;
    float scale_x = 1.0f;
    float scale_y = 1.0f;
    float tx_css = 0.0f;
    float ty_css = 0.0f;
    float tilt_deg = 0.0f;
};

struct FlyoutPlacement {
    int phys_x = 0;
    int phys_y = 0;
    int phys_w = 0;
    int phys_h = 0;
    float log_x = 0.0f;
    float log_y = 0.0f;
    float log_w = 0.0f;
    float log_h = 0.0f;
    float origin_x = 0.0f;
    float origin_y = 0.0f;
    float dpr = 1.0f;
};

struct FlyoutHitControl {
    std::string id;
    RectF rect{}; // in content-local CSS coords (scroll-adjusted before hit-testing)
    bool is_slider = false;
    bool is_scrollable = true;
    std::function<void()> on_click;
    std::function<void()> on_right_click;
    std::function<void(float norm_0_1)> on_drag;
    bool is_vertical_slider = false;
};

struct TrayItemData {
    uint32_t pid = 0;
    int64_t hwnd = 0;
    std::string name;
    std::string process_name;
    std::string exe_path;
    std::string tray_item_id;
    std::string tooltip;
    std::string icon_base64;
    bool is_system_tray = false;
    bool is_background_tray = false;
    bool is_minimized = false;
    bool can_close = false;
};

struct AudioEndpointData {
    std::string id;
    std::string name;
    std::string desc;
    std::string device_type; // speaker | headphones | bluetooth | display | other
    bool is_default = false;
};

struct AudioSessionData {
    uint32_t pid = 0;
    std::string name;
    std::string display_name;
    std::string exe_path;
    float volume = 1.0f;
    bool muted = false;
};

struct SpatialAudioData {
    std::string format_name;
    bool is_enabled = false;
    bool supported = true;
};

struct FlyoutActionEvent {
    std::string target;
    std::string action;
    std::string id;
    std::string extra;
    double value = 0.0;
    bool flag = false;
    int64_t hwnd = 0;
    uint32_t pid = 0;
};

// Pure layout & animation math (unit-testable without HWND)
FlyoutTarget parse_flyout_target(const std::string& s, std::string* out_module_id = nullptr);
void get_flyout_default_size(FlyoutTarget target, const std::string& module_id, bool has_media, float& out_w, float& out_h);
FlyoutPlacement compute_flyout_placement(
    DockPosition pos,
    float desired_w,
    float desired_h,
    const RectF& work_area_css,
    const RectF* trigger_screen_css,
    float dpr
);
FlyoutAnimSample evaluate_flyout_animation(
    float elapsed_ms,
    bool is_exit,
    bool use_genie,
    DockPosition pos,
    bool* out_finished = nullptr
);

} // namespace gili
