#pragma once

#include "flyouts/flyout_types.h"
#include "flyouts/flyout_ui.h"

#include <functional>
#include <string>
#include <vector>

namespace gili {

struct TrayFlyoutState {
    std::vector<TrayItemData> items;
    bool is_loading = false;
    bool load_error = false;
    std::string feedback_text;
    bool feedback_is_error = false;
};

// Draws TrayFlyoutView 1:1 (260x300) and emits hit controls + content height for scrolling.
float draw_tray_flyout(
    FlyoutDrawCtx& ctx,
    const TrayFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
);

} // namespace gili
