#pragma once

#include "core/types.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace gili {

struct GlassSurfacePalette {
    float effective_opacity = 0.78f;
    float effective_blur = 68.0f;
    float blur_ratio = 0.68f;
    bool is_translucent = true;
    bool is_light = false;
    bool is_custom_light = false;
    float light_blend = -1.0f; // < 0 uses is_light ? 1 : 0; 0..1 smooth adaptive transition
    bool use_native_blur = true;
    float blur_sigma = 23.8f;

    // 3-stop vertical gradient (or solid fill when stop0 == stop1 == stop2)
    ColorF bg_stop0{};
    ColorF bg_stop1{};
    ColorF bg_stop2{};

    // Optical diffusion gradient
    ColorF diff_top{};
    ColorF diff_bottom{};

    float grain_opacity = 0.78f;
    float rim_opacity = 0.50f;
    float reflection_opacity = 0.75f;
};

struct DockSurfaceMetrics {
    float total_w = 0.0f;
    float total_h = 0.0f;
    float offset_left = 0.0f;
    float offset_top = 0.0f;
    float body_left = 0.0f;
    float body_top = 0.0f;
    float re = 0.0f;
    float rb = 0.0f;
};

std::optional<ColorF> parse_hex_color(const std::string& hex);
bool is_hex_light(const std::string& hex);
float perceived_luminance(const ColorF& c);

float compute_ear_radius(const NavbarConfig& cfg);
float compute_dock_pop_headroom(const NavbarConfig& cfg);
float compute_blur_sigma(float blur_strength);
GlassSurfacePalette compute_dock_glass_palette(const NavbarConfig& cfg);

float snap_to_physical_pixel(float value, float dpr);
DockSurfaceMetrics compute_dock_surface_metrics(
    float body_w,
    float body_h,
    float ear_radius,
    float corner_radius,
    DockShape shape,
    DockPosition pos,
    float dpr,
    float pop_headroom = 0.0f
);

// Generates 64x64 BGRA premultiplied deterministic frosted grain matching frostedGlass.ts (seed 0x9e3779b9).
std::vector<uint8_t> generate_frosted_grain_bgra64();

} // namespace gili
