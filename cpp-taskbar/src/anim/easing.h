#pragma once

#include <algorithm>
#include <cmath>

namespace gili {

struct SpringParams {
    float stiffness = 440.0f;
    float damping = 34.0f;
    float mass = 0.6f;
};

// Exact spring presets matching NavbarDock.tsx & PinnedAppsGroup.tsx
inline constexpr SpringParams kHoverPillSpring{ 440.0f, 34.0f, 0.6f };
inline constexpr SpringParams kAppDragSpring{ 460.0f, 36.0f, 0.7f };
inline constexpr SpringParams kModuleDragSpring{ 380.0f, 34.0f, 0.6f };

struct SpringValue {
    float position = 0.0f;
    float velocity = 0.0f;
    float target = 0.0f;

    bool step(float dt_sec, const SpringParams& p);
    void snap(float value);
};

// Evaluates CSS cubic-bezier(x1, y1, x2, y2) at normalized progress t in [0, 1].
float cubic_bezier(float x1, float y1, float x2, float y2, float t);

// Exact dock ease curve: cubic-bezier(0.22, 1, 0.36, 1)
inline float ease_dock_out(float t) {
    return cubic_bezier(0.22f, 1.0f, 0.36f, 1.0f, t);
}

struct TimedTransition {
    float start_val = 0.0f;
    float target_val = 0.0f;
    float current_val = 0.0f;
    float elapsed_ms = 0.0f;
    float duration_ms = 500.0f;
    bool active = false;
    bool smooth_in_out = false;

    void set_target(float next_target, float dur_ms);
    void snap(float value);
    bool step(float dt_ms);
};

} // namespace gili
