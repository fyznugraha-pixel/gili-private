#pragma once

#include "core/dock_items.h"
#include "core/dock_modules.h"
#include "core/types.h"

#include <unordered_map>
#include <vector>

namespace gili {

struct DockLayoutResult {
    float body_w_css = 560.0f;
    float body_h_css = 48.0f;
    float content_scale = 1.0f;
    RectF control_center_pill_rect{};
    std::vector<float> group_separator_positions;
    std::vector<DockHitItem> items;
};

struct AppMagnifyTransform {
    float scale = 1.0f;
    float offset_x = 0.0f;
    float offset_y = 0.0f;
};

// Computes 1:1 dock dimensions and element hit rects for all 3 shapes, 4 orientations, and 40 catalog modules.
DockLayoutResult compute_dock_layout(
    const NavbarConfig& cfg,
    const std::vector<DockAppItem>& apps,
    const SystemTrayTelemetry& telemetry,
    float monitor_w_css,
    float monitor_h_css,
    const std::unordered_map<std::string, ModuleSnapshot>* module_snapshots = nullptr
);

// Smooth macOS magnification wave (dist 0/1/2 fallback without horizontal jitter).
AppMagnifyTransform compute_app_magnification(
    int app_index,
    int hovered_app_index,
    bool magnify_enabled,
    DockPosition pos
);

// Continuous cursor-driven magnification wave for silky boundary-free scaling.
AppMagnifyTransform compute_app_magnification_continuous(
    const RectF& slot_rect_css,
    float cursor_main_css,
    bool magnify_enabled,
    DockPosition pos
);

int hit_test_dock_items(const std::vector<DockHitItem>& items, float x_css, float y_css, float cross_bridge_css = 8.0f);

} // namespace gili
