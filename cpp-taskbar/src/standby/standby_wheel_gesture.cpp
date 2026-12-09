#include "standby/standby_wheel_gesture.h"

#include <algorithm>
#include <cmath>

namespace gili {

void StandbyWheelGesture::reset() {
    accum_ = 0.0f;
    last_event_ms_ = 0;
    last_step_ms_ = 0;
    locked_dir_ = 0;
    tail_peak_ = 0.0f;
}

int StandbyWheelGesture::consume(float delta_x, float delta_y, uint64_t now_ms) {
    float abs_dy = std::abs(delta_y);
    if (abs_dy < 0.01f || std::abs(delta_x) > abs_dy) {
        return 0;
    }

    if (last_event_ms_ != 0 && now_ms >= last_event_ms_ && (now_ms - last_event_ms_) >= kGestureIdleResetMs) {
        accum_ = 0.0f;
        locked_dir_ = 0;
        tail_peak_ = 0.0f;
    }
    last_event_ms_ = now_ms;

    int dir = (delta_y > 0.0f) ? 1 : -1;
    uint64_t since_step = (last_step_ms_ != 0 && now_ms >= last_step_ms_) ? (now_ms - last_step_ms_) : 10000;

    if (locked_dir_ != 0) {
        if (dir != locked_dir_) {
            locked_dir_ = 0;
            accum_ = 0.0f;
            tail_peak_ = 0.0f;
        } else {
            bool reaccelerated = (since_step >= kReaccelWindowMs && abs_dy >= 28.0f && abs_dy > tail_peak_ * 1.55f);
            tail_peak_ = std::max(tail_peak_ * 0.88f, abs_dy);
            if (!reaccelerated) {
                return 0;
            }
            locked_dir_ = 0;
            accum_ = 0.0f;
        }
    }

    if (since_step < kMinStepCooldownMs) {
        return 0;
    }

    if ((accum_ > 0.0f && delta_y < 0.0f) || (accum_ < 0.0f && delta_y > 0.0f)) {
        accum_ = 0.0f;
    }
    accum_ += delta_y;

    if (std::abs(accum_) >= kStepThreshold) {
        int step = (accum_ > 0.0f) ? 1 : -1;
        accum_ = 0.0f;
        last_step_ms_ = now_ms;
        locked_dir_ = step;
        tail_peak_ = abs_dy;
        return step;
    }
    return 0;
}

} // namespace gili
