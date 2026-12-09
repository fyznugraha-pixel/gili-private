#pragma once

#include "flyouts/flyout_types.h"
#include "flyouts/flyout_ui.h"

#include <functional>
#include <vector>

namespace gili {

struct VolumeFlyoutState {
    std::vector<AudioEndpointData> endpoints;
    std::vector<AudioEndpointData> input_endpoints;
    std::vector<AudioSessionData> sessions;
    SpatialAudioData spatial{};
    float master_volume = 0.72f;
    bool master_muted = false;
    float mic_volume = 0.80f;
    bool mic_muted = false;
};

// Draws SoundOutputMixerView 1:1 (400x540) and returns max scroll offset in CSS px.
float draw_volume_flyout(
    FlyoutDrawCtx& ctx,
    VolumeFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& on_back
);

} // namespace gili
