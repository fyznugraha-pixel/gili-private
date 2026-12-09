#pragma once

#include <cstdint>

namespace gili {

// Exact 1:1 port of src/components/standby/standbyWheelGesture.ts
// Suppresses touchpad momentum tails while preserving snappy single-notch mouse wheel steps.
class StandbyWheelGesture {
public:
    static constexpr float kStepThreshold = 72.0f;
    static constexpr uint64_t kMinStepCooldownMs = 320;
    static constexpr uint64_t kGestureIdleResetMs = 150;
    static constexpr uint64_t kReaccelWindowMs = 280;

    // Returns -1 (up/prev), +1 (down/next), or 0 (no step).
    int consume(float delta_x, float delta_y, uint64_t now_ms);
    void reset();

private:
    float accum_ = 0.0f;
    uint64_t last_event_ms_ = 0;
    uint64_t last_step_ms_ = 0;
    int locked_dir_ = 0;
    float tail_peak_ = 0.0f;
};

} // namespace gili
