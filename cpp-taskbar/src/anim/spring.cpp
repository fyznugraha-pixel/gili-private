#include "anim/easing.h"

namespace gili {

namespace {

float sample_bezier(float a1, float a2, float u) {
    float inv = 1.0f - u;
    return 3.0f * inv * inv * u * a1 + 3.0f * inv * u * u * a2 + u * u * u;
}

float sample_bezier_deriv(float a1, float a2, float u) {
    float inv = 1.0f - u;
    return 3.0f * inv * inv * a1 + 6.0f * inv * u * (a2 - a1) + 3.0f * u * u * (1.0f - a2);
}

} // namespace

float cubic_bezier(float x1, float y1, float x2, float y2, float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;

    float u = t;
    for (int i = 0; i < 6; ++i) {
        float x = sample_bezier(x1, x2, u) - t;
        if (std::abs(x) < 1e-5f) break;
        float dx = sample_bezier_deriv(x1, x2, u);
        if (std::abs(dx) < 1e-6f) break;
        u = std::clamp(u - x / dx, 0.0f, 1.0f);
    }
    return sample_bezier(y1, y2, u);
}

bool SpringValue::step(float dt_sec, const SpringParams& p) {
    float dt = std::clamp(dt_sec, 0.0f, 0.05f);
    if (dt <= 0.0f) return false;

    // Semi-implicit Euler substepped at <= 4ms for unconditional stability at high stiffness
    int steps = std::max(1, static_cast<int>(std::ceil(dt / 0.004f)));
    float sub_dt = dt / static_cast<float>(steps);
    for (int i = 0; i < steps; ++i) {
        float force = -p.stiffness * (position - target) - p.damping * velocity;
        float accel = force / std::max(0.05f, p.mass);
        velocity += accel * sub_dt;
        position += velocity * sub_dt;
    }

    if (std::abs(position - target) < 0.02f && std::abs(velocity) < 0.05f) {
        position = target;
        velocity = 0.0f;
        return false;
    }
    return true;
}

void SpringValue::snap(float value) {
    position = value;
    target = value;
    velocity = 0.0f;
}

void TimedTransition::set_target(float next_target, float dur_ms) {
    if (std::abs(target_val - next_target) < 1e-4f) return;
    start_val = current_val;
    target_val = next_target;
    elapsed_ms = 0.0f;
    duration_ms = std::max(1.0f, dur_ms);
    active = true;
}

void TimedTransition::snap(float value) {
    start_val = value;
    target_val = value;
    current_val = value;
    elapsed_ms = duration_ms;
    active = false;
}

bool TimedTransition::step(float dt_ms) {
    if (!active) return false;
    elapsed_ms += std::max(0.0f, dt_ms);
    float progress = std::clamp(elapsed_ms / duration_ms, 0.0f, 1.0f);
    float eased = smooth_in_out
        ? cubic_bezier(0.40f, 0.0f, 0.20f, 1.0f, progress)
        : ease_dock_out(progress);
    current_val = start_val + (target_val - start_val) * eased;
    if (progress >= 1.0f) {
        current_val = target_val;
        active = false;
        return false;
    }
    return true;
}

} // namespace gili
