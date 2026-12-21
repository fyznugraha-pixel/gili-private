#pragma once

#include "flyouts/flyout_quick_settings.h"

namespace gili {

float draw_qs_bento_layout(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& on_switch_to_volume,
    const std::function<void()>& close_flyout
);

float draw_qs_compact_layout(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& on_switch_to_volume,
    const std::function<void()>& close_flyout
);

float draw_qs_deck_layout(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& on_switch_to_volume,
    const std::function<void()>& close_flyout
);

} // namespace gili
