#include "core/glass_math.h"

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

} // namespace

std::optional<ColorF> parse_hex_color(const std::string& hex) {
    size_t start = (!hex.empty() && hex[0] == '#') ? 1 : 0;
    if (hex.size() - start != 6) return std::nullopt;
    int vals[6];
    for (int i = 0; i < 6; ++i) {
        vals[i] = hex_nibble(hex[start + i]);
        if (vals[i] < 0) return std::nullopt;
    }
    int r = (vals[0] << 4) | vals[1];
    int g = (vals[2] << 4) | vals[3];
    int b = (vals[4] << 4) | vals[5];
    return ColorF{ r / 255.0f, g / 255.0f, b / 255.0f, 1.0f };
}

float perceived_luminance(const ColorF& c) {
    return c.r * 0.299f + c.g * 0.587f + c.b * 0.114f;
}

bool is_hex_light(const std::string& hex) {
    auto c = parse_hex_color(hex);
    if (!c) return false;
    return ((c->r * 255.0f) * 299.0f + (c->g * 255.0f) * 587.0f + (c->b * 255.0f) * 114.0f) / 1000.0f > 165.0f;
}

float compute_ear_radius(const NavbarConfig& cfg) {
    if (cfg.shape != DockShape::Anchored) return 0.0f;
    float thickness = std::clamp(cfg.taskbar_height, 36.0f, 64.0f);
    float raw = std::round(thickness * 0.58f + (cfg.corner_radius - 10.0f) * 0.4f);
    return std::clamp(raw, 28.0f, 40.0f);
}

float compute_blur_sigma(float blur_strength) {
    return std::clamp(blur_strength * 0.35f, 6.0f, 36.0f);
}

GlassSurfacePalette compute_dock_glass_palette(const NavbarConfig& cfg) {
    const bool is_follow_notch = (cfg.style == DockStyle::FollowNotch) || (cfg.background == DockBackground::FollowNotch);
    const bool is_liquid = (cfg.style == DockStyle::Liquid);
    const float manual_alpha = std::clamp(cfg.opacity / 100.0f, 0.20f, 1.0f);
    const float manual_blur = is_liquid ? std::clamp(cfg.blur, 0.0f, 100.0f) : 0.0f;

    const float effective_alpha = is_follow_notch
        ? std::clamp(cfg.notch_theme.opacity, 0.15f, 1.0f)
        : manual_alpha;
    const float effective_blur_raw = is_follow_notch ? cfg.notch_theme.blur : manual_blur;
    const bool is_translucent = is_follow_notch
        ? cfg.notch_theme.is_translucent
        : (is_liquid || manual_alpha < 0.98f);

    std::optional<ColorF> custom_col;
    std::string custom_hex;
    if (!is_follow_notch && cfg.background == DockBackground::Custom) {
        custom_hex = cfg.custom_color.empty() ? "#0f172a" : cfg.custom_color;
        custom_col = parse_hex_color(custom_hex);
    }

    const bool is_light = is_follow_notch
        ? cfg.notch_theme.is_light
        : (custom_col ? is_hex_light(custom_hex) : false);

    GlassSurfacePalette pal{};
    pal.effective_opacity = std::clamp(effective_alpha, 0.15f, 1.0f);
    pal.is_translucent = is_translucent;
    pal.effective_blur = is_translucent ? std::clamp(effective_blur_raw, 0.0f, 100.0f) : 0.0f;
    pal.blur_ratio = pal.effective_blur / 100.0f;
    pal.is_light = is_light;
    pal.is_custom_light = custom_col ? (perceived_luminance(*custom_col) >= 0.55f) : is_light;
    pal.use_native_blur = pal.is_translucent && std::round(pal.effective_blur) > 1.0f;
    pal.blur_sigma = pal.use_native_blur ? compute_blur_sigma(pal.effective_blur) : 0.0f;

    if (!pal.is_translucent) {
        ColorF solid{};
        if (custom_col) {
            solid = *custom_col;
        } else if (is_light) {
            solid = ColorF{ 1.0f, 1.0f, 1.0f, 0.94f };
        } else {
            solid = ColorF{ 0.0f, 0.0f, 0.0f, 1.0f };
        }
        pal.bg_stop0 = solid;
        pal.bg_stop1 = solid;
        pal.bg_stop2 = solid;
    } else if (custom_col) {
        float top_a = std::clamp(pal.effective_opacity * 0.62f, 0.18f, 0.88f);
        float bot_a = std::clamp(pal.effective_opacity * 0.72f, 0.22f, 0.92f);
        float mid_a = (top_a + bot_a) * 0.5f;
        pal.bg_stop0 = ColorF{ custom_col->r, custom_col->g, custom_col->b, top_a };
        pal.bg_stop1 = ColorF{ custom_col->r, custom_col->g, custom_col->b, mid_a };
        pal.bg_stop2 = ColorF{ custom_col->r, custom_col->g, custom_col->b, bot_a };
    } else if (is_light) {
        float a0 = std::clamp(pal.effective_opacity * 0.54f, 0.18f, 0.88f);
        float a1 = std::clamp(pal.effective_opacity * 0.48f, 0.16f, 0.86f);
        float a2 = std::clamp(pal.effective_opacity * 0.52f, 0.18f, 0.88f);
        pal.bg_stop0 = ColorF{ 1.0f, 1.0f, 1.0f, a0 };
        pal.bg_stop1 = ColorF{ 246.0f / 255.0f, 246.0f / 255.0f, 250.0f / 255.0f, a1 };
        pal.bg_stop2 = ColorF{ 235.0f / 255.0f, 235.0f / 255.0f, 242.0f / 255.0f, a2 };
    } else {
        float a0 = std::clamp(pal.effective_opacity * 0.56f, 0.18f, 0.88f);
        float a1 = std::clamp(pal.effective_opacity * 0.62f, 0.22f, 0.90f);
        float a2 = std::clamp(pal.effective_opacity * 0.68f, 0.26f, 0.92f);
        pal.bg_stop0 = ColorF{ 24.0f / 255.0f, 24.0f / 255.0f, 34.0f / 255.0f, a0 };
        pal.bg_stop1 = ColorF{ 16.0f / 255.0f, 16.0f / 255.0f, 24.0f / 255.0f, a1 };
        pal.bg_stop2 = ColorF{ 10.0f / 255.0f, 10.0f / 255.0f, 15.0f / 255.0f, a2 };
    }

    if (is_light) {
        pal.diff_top = ColorF{ 240.0f / 255.0f, 240.0f / 255.0f, 248.0f / 255.0f, pal.blur_ratio * 0.14f };
        pal.diff_bottom = ColorF{ 224.0f / 255.0f, 224.0f / 255.0f, 236.0f / 255.0f, pal.blur_ratio * 0.18f };
    } else {
        pal.diff_top = ColorF{ 18.0f / 255.0f, 18.0f / 255.0f, 24.0f / 255.0f, pal.blur_ratio * 0.16f };
        pal.diff_bottom = ColorF{ 10.0f / 255.0f, 10.0f / 255.0f, 16.0f / 255.0f, pal.blur_ratio * 0.22f };
    }

    pal.grain_opacity = std::min(1.0f, pal.blur_ratio * 1.15f);
    pal.rim_opacity = pal.is_custom_light ? 0.35f : 0.50f;
    pal.reflection_opacity = (pal.effective_opacity < 0.66f)
        ? (pal.is_custom_light ? 0.25f : 0.35f)
        : (pal.is_custom_light ? 0.55f : 0.75f);

    return pal;
}

float compute_dock_pop_headroom(const NavbarConfig& cfg) {
    return cfg.magnify ? 24.0f : 6.0f;
}

float snap_to_physical_pixel(float value, float dpr) {
    float safe_dpr = dpr > 0.01f ? dpr : 1.0f;
    float snapped = std::round(value * safe_dpr) / safe_dpr;
    return snapped == 0.0f ? 0.0f : snapped;
}

DockSurfaceMetrics compute_dock_surface_metrics(
    float body_w,
    float body_h,
    float ear_radius,
    float corner_radius,
    DockShape shape,
    DockPosition pos,
    float dpr,
    float pop_headroom
) {
    float w = snap_to_physical_pixel(std::max(0.0f, body_w), dpr);
    float h = snap_to_physical_pixel(std::max(0.0f, body_h), dpr);
    float hr = snap_to_physical_pixel(std::max(0.0f, pop_headroom), dpr);
    float raw_rb = (shape == DockShape::FullWidth) ? 0.0f : std::max(0.0f, corner_radius);
    float rb = snap_to_physical_pixel(std::min({ raw_rb, h * 0.5f, w * 0.5f }), dpr);

    bool is_side = (pos == DockPosition::Left || pos == DockPosition::Right);
    float max_re_along_wall = is_side ? std::max(0.0f, w - rb) : std::max(0.0f, h - rb);
    float max_re = is_side ? (h > 0.0f ? 48.0f : 0.0f) : (w > 0.0f ? 48.0f : 0.0f);
    float re = (shape != DockShape::Anchored)
        ? 0.0f
        : snap_to_physical_pixel(std::min({ std::max(0.0f, ear_radius), max_re_along_wall, max_re }), dpr);

    if (is_side) {
        const float body_left = (pos == DockPosition::Right) ? hr : 0.0f;
        return DockSurfaceMetrics{
            snap_to_physical_pixel(w + hr, dpr),
            snap_to_physical_pixel(h + 2.0f * re, dpr),
            snap_to_physical_pixel(-body_left, dpr),
            snap_to_physical_pixel(-re, dpr),
            body_left,
            re,
            re,
            rb,
        };
    }

    const float body_top = (pos == DockPosition::Bottom) ? hr : 0.0f;
    return DockSurfaceMetrics{
        snap_to_physical_pixel(w + 2.0f * re, dpr),
        snap_to_physical_pixel(h + hr, dpr),
        snap_to_physical_pixel(-re, dpr),
        snap_to_physical_pixel(-body_top, dpr),
        re,
        body_top,
        re,
        rb,
    };
}

std::vector<uint8_t> generate_frosted_grain_bgra64() {
    constexpr size_t kSize = 64;
    std::vector<uint8_t> bgra(kSize * kSize * 4, 0);
    uint32_t seed = 0x9e3779b9u;
    for (size_t i = 0; i < bgra.size(); i += 4) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        double noise = static_cast<double>(seed) / 4294967295.0;
        uint8_t alpha = static_cast<uint8_t>(std::round(noise * 22.0));
        // Premultiplied BGRA white grain (255 * alpha / 255 == alpha)
        bgra[i + 0] = alpha;
        bgra[i + 1] = alpha;
        bgra[i + 2] = alpha;
        bgra[i + 3] = alpha;
    }
    return bgra;
}

} // namespace gili
