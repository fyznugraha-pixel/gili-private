#pragma once

#include "flyouts/flyout_search.h"

namespace gili {

float draw_search_spotlight_layout(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
);

float draw_search_spotlight_split_layout(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
);

float draw_search_compact_layout(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
);

} // namespace gili
