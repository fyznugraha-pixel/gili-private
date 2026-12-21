#include "notch/notch_geometry.h"

#include <algorithm>
#include <cmath>

namespace gili {

bool is_bottom_notch_position(NotchPosition pos) {
    return pos == NotchPosition::Bottom ||
           pos == NotchPosition::BottomLeft ||
           pos == NotchPosition::BottomRight;
}

bool is_top_notch_position(NotchPosition pos) {
    return pos == NotchPosition::Top ||
           pos == NotchPosition::TopLeft ||
           pos == NotchPosition::TopRight;
}

bool is_left_notch_position(NotchPosition pos) {
    return pos == NotchPosition::Left ||
           pos == NotchPosition::TopLeft ||
           pos == NotchPosition::BottomLeft;
}

bool is_right_notch_position(NotchPosition pos) {
    return pos == NotchPosition::Right ||
           pos == NotchPosition::TopRight ||
           pos == NotchPosition::BottomRight;
}

bool is_side_center_notch_position(NotchPosition pos) {
    return pos == NotchPosition::Left || pos == NotchPosition::Right;
}

float snap_notch_physical_pixel(float value, float dpr) {
    float safe_dpr = dpr > 0.1f ? dpr : 1.0f;
    float snapped = std::round(value * safe_dpr) / safe_dpr;
    return snapped == 0.0f ? 0.0f : snapped;
}

NotchSurfaceMetrics compute_notch_surface_metrics(
    float width,
    float height,
    float ear_radius,
    float bottom_radius,
    float top_radius,
    NotchShape shape,
    NotchPosition position,
    float dpr
) {
    float safe_dpr = dpr > 0.1f ? dpr : 1.0f;
    float w = snap_notch_physical_pixel(std::max(0.0f, width), safe_dpr);
    float h = snap_notch_physical_pixel(std::max(0.0f, height), safe_dpr);

    float raw_re = std::max(0.0f, ear_radius);
    float raw_rb = std::max(0.0f, bottom_radius);
    float raw_rt = top_radius >= 0.0f ? top_radius : raw_rb;

    float rb = snap_notch_physical_pixel(std::min({ raw_rb, h * 0.5f, w * 0.5f }), safe_dpr);
    float rt = snap_notch_physical_pixel(std::min({ raw_rt, h * 0.5f, w * 0.5f }), safe_dpr);

    bool is_island = (shape == NotchShape::Island);
    bool is_side = is_side_center_notch_position(position);
    float max_re_along_wall = is_side ? std::max(0.0f, w - rb) : std::max(0.0f, h - rb);
    float max_re = is_side ? (h > 0.0f ? 48.0f : 0.0f) : (w > 0.0f ? 48.0f : 0.0f);
    float re = is_island
        ? 0.0f
        : snap_notch_physical_pixel(std::min({ raw_re, max_re_along_wall, max_re }), safe_dpr);

    NotchSurfaceMetrics m{};
    m.re = re;
    m.rb = rb;
    m.rt = is_island ? rt : 0.0f;

    if (is_island) {
        m.total_w = w;
        m.total_h = h;
        return m;
    }

    if (is_side) {
        m.total_w = w;
        m.total_h = snap_notch_physical_pixel(h + 2.0f * re, safe_dpr);
        m.offset_left = 0.0f;
        m.offset_top = snap_notch_physical_pixel(-re, safe_dpr);
        m.body_left = 0.0f;
        m.body_top = re;
        return m;
    }

    if (position == NotchPosition::TopLeft || position == NotchPosition::BottomLeft) {
        m.total_w = snap_notch_physical_pixel(w + re, safe_dpr);
        m.total_h = h;
        m.offset_left = 0.0f;
        m.offset_top = 0.0f;
        m.body_left = 0.0f;
        m.body_top = 0.0f;
        return m;
    }

    if (position == NotchPosition::TopRight || position == NotchPosition::BottomRight) {
        m.total_w = snap_notch_physical_pixel(w + re, safe_dpr);
        m.total_h = h;
        m.offset_left = snap_notch_physical_pixel(-re, safe_dpr);
        m.offset_top = 0.0f;
        m.body_left = re;
        m.body_top = 0.0f;
        return m;
    }

    m.total_w = snap_notch_physical_pixel(w + 2.0f * re, safe_dpr);
    m.total_h = h;
    m.offset_left = snap_notch_physical_pixel(-re, safe_dpr);
    m.offset_top = 0.0f;
    m.body_left = re;
    m.body_top = 0.0f;
    return m;
}

SpringParams notch_spring_params_for_speed(NotchAnimSpeed speed) {
    // Smooth: critically damped glide (0% overshoot)
    // Normal: crisp Dynamic Island spring with subtle gentle bounce (~2% overshoot)
    // Bouncy: expressive playful spring (~10% overshoot)
    switch (speed) {
        case NotchAnimSpeed::Smooth: return SpringParams{ 310.0f, 31.0f, 0.78f };
        case NotchAnimSpeed::Bouncy: return SpringParams{ 295.0f, 18.0f, 0.80f };
        case NotchAnimSpeed::Normal:
        default:                     return SpringParams{ 315.0f, 24.5f, 0.78f };
    }
}

NotchIdleSpacing compute_notch_idle_spacing(const NotchConfig& cfg) {
    NotchIdleSpacing sp{};
    const bool is_compact_preset = (cfg.idle_size_preset == NotchSizePreset::Compact);
    const bool is_large_preset = (cfg.idle_size_preset == NotchSizePreset::Large);

    if (cfg.idle_style == NotchIdleStyle::SplitWing) {
        sp.slot_gap = is_compact_preset ? 6.0f : (is_large_preset ? 11.0f : 9.0f);
        sp.side_pad = is_compact_preset ? 8.0f : (is_large_preset ? 13.0f : 11.0f);
        sp.wing_pad_x = is_compact_preset ? 6.0f : 7.0f;
        sp.min_width = is_compact_preset ? 96.0f : (is_large_preset ? 128.0f : 114.0f);
    } else if (cfg.idle_style == NotchIdleStyle::CompactBadge) {
        sp.slot_gap = is_compact_preset ? 7.0f : (is_large_preset ? 12.0f : 10.0f);
        sp.side_pad = is_compact_preset ? 10.0f : (is_large_preset ? 17.0f : 14.0f);
        sp.wing_pad_x = 0.0f;
        sp.min_width = is_compact_preset ? 86.0f : (is_large_preset ? 116.0f : 102.0f);
    } else {
        sp.slot_gap = is_compact_preset ? 7.5f : (is_large_preset ? 14.0f : 11.0f);
        sp.side_pad = is_compact_preset ? 11.0f : (is_large_preset ? 19.0f : 16.0f);
        sp.wing_pad_x = 0.0f;
        sp.min_width = is_compact_preset ? 92.0f : (is_large_preset ? 126.0f : 112.0f);
    }

    float base_h = (cfg.shape == NotchShape::Island) ? 32.0f : 30.0f;
    if (is_compact_preset) sp.height = base_h - 3.0f;
    else if (is_large_preset) sp.height = base_h + 4.0f;
    else sp.height = base_h;
    return sp;
}

namespace {

float estimate_idle_slot_fallback_width(
    NotchIdleSlotKind kind,
    NotchIdleStyle st,
    const NotchIdleState& state,
    bool is_left_slot
) {
    if (kind == NotchIdleSlotKind::None) return 0.0f;
    if (is_left_slot && state.media_playing) return 20.0f;

    const bool is_pixel = (st == NotchIdleStyle::Pixel);
    const bool is_mono = (st == NotchIdleStyle::Swiss || st == NotchIdleStyle::DotMatrix);
    const bool is_compact = (st == NotchIdleStyle::CompactBadge);
    const bool hide_pct = (st == NotchIdleStyle::Swiss || is_pixel || st == NotchIdleStyle::DotMatrix);
    const float char_w = is_pixel ? 7.0f : (is_mono ? 6.2f : 6.0f);
    const float clk_char_w = is_pixel ? 8.2f : (is_mono ? 7.2f : 6.8f);

    switch (kind) {
        case NotchIdleSlotKind::Battery: {
            if (is_compact) return 25.0f;
            float gw = (st == NotchIdleStyle::Jewels) ? 18.0f
                : (st == NotchIdleStyle::DotMatrix ? 17.0f
                : (is_pixel ? 16.0f : (st == NotchIdleStyle::Swiss ? 15.0f : 17.0f)));
            int digits = (state.battery_percent >= 100) ? 3 : 2;
            float txt_w = static_cast<float>(std::max(2, digits)) * char_w + (hide_pct ? 0.0f : 8.0f);
            return gw + 5.0f + txt_w;
        }
        case NotchIdleSlotKind::Clock: {
            size_t len = std::max<size_t>(5, state.time_text.size());
            return static_cast<float>(len) * clk_char_w;
        }
        case NotchIdleSlotKind::Date: {
            if (is_compact) return 19.0f;
            if (st == NotchIdleStyle::Swiss) {
                return 2.0f + 4.5f + 3.0f * 5.8f + 3.5f + 2.0f * char_w;
            }
            if (st == NotchIdleStyle::DotMatrix) {
                return 13.0f + 4.5f + 3.0f * 5.8f + 3.5f + 2.0f * char_w;
            }
            if (is_pixel) {
                return 13.0f + 5.0f + 2.0f * 6.5f;
            }
            float gw = (st == NotchIdleStyle::Jewels || st == NotchIdleStyle::SplitWing) ? 15.5f : 15.0f;
            size_t dlen = std::max<size_t>(3, state.date_label.size());
            return gw + 5.0f + static_cast<float>(dlen) * 5.8f;
        }
        case NotchIdleSlotKind::Cpu:
        case NotchIdleSlotKind::Ram: {
            if (is_compact) return 20.0f;
            const float gw = (st == NotchIdleStyle::Swiss || st == NotchIdleStyle::DotMatrix) ? 15.0f
                : (st == NotchIdleStyle::Pixel ? 12.0f : 14.0f);
            return gw + 4.5f + 2.0f * char_w + 7.0f;
        }
        case NotchIdleSlotKind::Smart: {
            if (state.focus_mode != 0) return 13.0f + 4.5f + 4.0f * char_w;
            if (state.todo_pending_count > 0 || state.shelf_count > 0) {
                return is_compact ? 17.0f : 13.5f + 4.5f + char_w;
            }
            return 15.0f + 5.0f + 3.0f * 5.8f;
        }
        case NotchIdleSlotKind::NetSpeed: {
            const bool compact_unit = (st == NotchIdleStyle::Swiss || is_pixel
                || st == NotchIdleStyle::DotMatrix || is_compact);
            const float unit_w = compact_unit ? 7.0f : 24.0f;
            return 13.0f + 4.5f + 3.0f * char_w + 2.0f + unit_w;
        }
        case NotchIdleSlotKind::Ping:
            return 13.5f + 4.5f + 2.0f * char_w + 15.0f;
        case NotchIdleSlotKind::Weather: {
            size_t chars = std::max<size_t>(3, state.weather_temp.size());
            return 16.0f + static_cast<float>(chars) * char_w;
        }
        case NotchIdleSlotKind::Prayer: {
            size_t chars = std::max<size_t>(5, state.prayer_next_label.size());
            return 16.0f + static_cast<float>(chars) * char_w;
        }
        case NotchIdleSlotKind::Fps: {
            size_t chars = (state.fps_val >= 100) ? 3 : 2;
            return static_cast<float>(std::max<size_t>(3, chars)) * char_w + 2.0f + 16.0f;
        }
        case NotchIdleSlotKind::Todo:
        case NotchIdleSlotKind::Notifications:
        case NotchIdleSlotKind::Shelf:
            return 13.0f + 4.5f + 2.0f * char_w;
        case NotchIdleSlotKind::None:
        default:
            return 0.0f;
    }
}

} // namespace

void compute_notch_idle_dimensions(
    const NotchConfig& cfg,
    const NotchIdleState& state,
    float& out_w,
    float& out_h,
    float& out_rb,
    float& out_re
) {
    const NotchIdleSpacing sp = compute_notch_idle_spacing(cfg);
    const NotchIdleSlotKind kinds[3] = { cfg.left_slot, cfg.center_slot, cfg.right_slot };

    int active_count = 0;
    for (int i = 0; i < 3; ++i) {
        if (kinds[i] != NotchIdleSlotKind::None) ++active_count;
    }

    float content_w = 0.0f;
    int drawn = 0;
    for (int i = 0; i < 3; ++i) {
        float sw = estimate_idle_slot_fallback_width(kinds[i], cfg.idle_style, state, i == 0);
        if (sw <= 0.0f) continue;
        if (cfg.idle_style == NotchIdleStyle::SplitWing && active_count > 1 && i != 1) {
            sw += sp.wing_pad_x * 2.0f;
        }
        if (drawn > 0) content_w += sp.slot_gap;
        content_w += sw;
        ++drawn;
    }

    if (state.pomodoro_active) content_w += 22.0f;
    if (state.ai_thinking) content_w += (drawn > 0 ? 20.0f : 14.0f);

    float total_w = sp.side_pad * 2.0f + content_w;
    out_w = std::round(std::max(sp.min_width, total_w));
    out_h = std::round(sp.height);

    float scale = (cfg.idle_size_preset == NotchSizePreset::Compact) ? 0.88f
        : (cfg.idle_size_preset == NotchSizePreset::Large ? 1.08f : 1.0f);
    if (cfg.shape == NotchShape::Island) {
        out_rb = out_h * 0.5f;
        out_re = 0.0f;
    } else {
        out_rb = std::round(13.0f * scale);
        out_re = cfg.ears_enabled ? std::round(12.0f * scale) : 0.0f;
    }
}

float notch_expanded_content_scale(NotchSizePreset preset) {
    return (preset == NotchSizePreset::Compact) ? 0.80f : 1.0f;
}

void compute_notch_expanded_dimensions(
    const NotchConfig& cfg,
    float& out_w,
    float& out_h,
    float& out_rb,
    float& out_re
) {
    // Slim 20px collapsed bottom bezel (keeps identical 180px logical content height; expands +26px when navbar is hovered)
    float base_h = is_bottom_notch_position(cfg.position) ? 314.0f : 276.0f;
    if (cfg.tab_size_preset == NotchSizePreset::Compact) {
        float s = notch_expanded_content_scale(cfg.tab_size_preset);
        out_w = std::round(680.0f * s);
        out_h = std::round(base_h * s);
        out_rb = std::round(32.0f * s);
        out_re = (cfg.shape == NotchShape::Island || !cfg.ears_enabled) ? 0.0f : std::round(22.0f * s);
        return;
    }

    float base_w = 680.0f;
    float h_mult = 1.0f;
    if (cfg.tab_size_preset == NotchSizePreset::Large) { base_w = 740.0f; h_mult = 1.06f; }

    out_w = std::round(base_w);
    out_h = std::round(base_h * h_mult);
    out_rb = 32.0f;
    out_re = (cfg.shape == NotchShape::Island || !cfg.ears_enabled) ? 0.0f : 22.0f;
}

NotchRectPx compute_notch_window_rect(
    const NotchConfig& cfg,
    int mon_left,
    int mon_top,
    int mon_w,
    int mon_h,
    float canvas_w_dip,
    float canvas_h_dip,
    float dpr
) {
    float safe_dpr = dpr > 0.1f ? dpr : 1.0f;
    int w_px = std::max(1, static_cast<int>(std::round(canvas_w_dip * safe_dpr)));
    int h_px = std::max(1, static_cast<int>(std::round(canvas_h_dip * safe_dpr)));
    w_px = std::min(w_px, mon_w);
    h_px = std::min(h_px, mon_h);

    int x = mon_left + (mon_w - w_px) / 2;
    int y = mon_top;

    switch (cfg.position) {
        case NotchPosition::TopLeft:
            x = mon_left;
            y = mon_top;
            break;
        case NotchPosition::Top:
            x = mon_left + (mon_w - w_px) / 2;
            y = mon_top;
            break;
        case NotchPosition::TopRight:
            x = mon_left + mon_w - w_px;
            y = mon_top;
            break;
        case NotchPosition::Left:
            x = mon_left;
            y = mon_top + (mon_h - h_px) / 2;
            break;
        case NotchPosition::Right:
            x = mon_left + mon_w - w_px;
            y = mon_top + (mon_h - h_px) / 2;
            break;
        case NotchPosition::BottomLeft:
            x = mon_left;
            y = mon_top + mon_h - h_px;
            break;
        case NotchPosition::Bottom:
            x = mon_left + (mon_w - w_px) / 2;
            y = mon_top + mon_h - h_px;
            break;
        case NotchPosition::BottomRight:
            x = mon_left + mon_w - w_px;
            y = mon_top + mon_h - h_px;
            break;
    }

    return NotchRectPx{ x, y, w_px, h_px };
}

void compute_notch_body_origin_in_canvas(
    const NotchConfig& cfg,
    float canvas_w_dip,
    float canvas_h_dip,
    float body_w_dip,
    float body_h_dip,
    float& out_origin_x,
    float& out_origin_y
) {
    float inset = (cfg.shape == NotchShape::Island) ? std::max(0.0f, cfg.island_top_offset) : 0.0f;

    switch (cfg.position) {
        case NotchPosition::TopLeft:
            out_origin_x = inset;
            out_origin_y = inset;
            break;
        case NotchPosition::Top:
            out_origin_x = (canvas_w_dip - body_w_dip) * 0.5f;
            out_origin_y = inset;
            break;
        case NotchPosition::TopRight:
            out_origin_x = canvas_w_dip - body_w_dip - inset;
            out_origin_y = inset;
            break;
        case NotchPosition::Left:
            out_origin_x = inset;
            out_origin_y = (canvas_h_dip - body_h_dip) * 0.5f;
            break;
        case NotchPosition::Right:
            out_origin_x = canvas_w_dip - body_w_dip - inset;
            out_origin_y = (canvas_h_dip - body_h_dip) * 0.5f;
            break;
        case NotchPosition::BottomLeft:
            out_origin_x = inset;
            out_origin_y = canvas_h_dip - body_h_dip - inset;
            break;
        case NotchPosition::Bottom:
            out_origin_x = (canvas_w_dip - body_w_dip) * 0.5f;
            out_origin_y = canvas_h_dip - body_h_dip - inset;
            break;
        case NotchPosition::BottomRight:
            out_origin_x = canvas_w_dip - body_w_dip - inset;
            out_origin_y = canvas_h_dip - body_h_dip - inset;
            break;
    }
}

void snap_notch_body_rect_to_pixel_grid(
    const NotchConfig& cfg,
    float canvas_w_dip,
    float canvas_h_dip,
    float dpr,
    float& io_bw_dip,
    float& io_bh_dip,
    float& io_rb_dip,
    float& io_re_dip,
    float& out_bx_dip,
    float& out_by_dip
) {
    const float safe_dpr = dpr > 0.1f ? dpr : 1.0f;
    const int canvas_px_w = std::max(1, static_cast<int>(std::round(canvas_w_dip * safe_dpr)));
    const int canvas_px_h = std::max(1, static_cast<int>(std::round(canvas_h_dip * safe_dpr)));

    const bool centered_x = (cfg.position == NotchPosition::Top || cfg.position == NotchPosition::Bottom);
    const bool centered_y = (cfg.position == NotchPosition::Left || cfg.position == NotchPosition::Right);

    auto snap_dim_px = [&](float val_dip, bool match_parity, int canvas_px) -> float {
        float raw_px = std::max(2.0f, val_dip * safe_dpr);
        if (!match_parity) {
            return std::round(raw_px) / safe_dpr;
        }
        int parity = canvas_px & 1;
        int snapped_px = static_cast<int>(std::round((raw_px - static_cast<float>(parity)) * 0.5f)) * 2 + parity;
        if (snapped_px < 2) snapped_px = 2 + parity;
        return static_cast<float>(snapped_px) / safe_dpr;
    };

    io_bw_dip = snap_dim_px(io_bw_dip, centered_x, canvas_px_w);
    io_bh_dip = snap_dim_px(io_bh_dip, centered_y, canvas_px_h);
    io_rb_dip = snap_notch_physical_pixel(std::max(0.0f, io_rb_dip), safe_dpr);
    io_re_dip = snap_notch_physical_pixel(std::max(0.0f, io_re_dip), safe_dpr);

    NotchConfig snapped_cfg = cfg;
    snapped_cfg.island_top_offset = snap_notch_physical_pixel(std::max(0.0f, cfg.island_top_offset), safe_dpr);
    compute_notch_body_origin_in_canvas(
        snapped_cfg,
        static_cast<float>(canvas_px_w) / safe_dpr,
        static_cast<float>(canvas_px_h) / safe_dpr,
        io_bw_dip,
        io_bh_dip,
        out_bx_dip,
        out_by_dip
    );
    out_bx_dip = snap_notch_physical_pixel(out_bx_dip, safe_dpr);
    out_by_dip = snap_notch_physical_pixel(out_by_dip, safe_dpr);
}

NotchPosition parse_notch_position(const std::string& name) {
    if (name == "top-left") return NotchPosition::TopLeft;
    if (name == "top-right") return NotchPosition::TopRight;
    if (name == "left") return NotchPosition::Left;
    if (name == "right") return NotchPosition::Right;
    if (name == "bottom-left") return NotchPosition::BottomLeft;
    if (name == "bottom") return NotchPosition::Bottom;
    if (name == "bottom-right") return NotchPosition::BottomRight;
    return NotchPosition::Top;
}

const char* notch_position_name(NotchPosition pos) {
    switch (pos) {
        case NotchPosition::TopLeft:     return "top-left";
        case NotchPosition::Top:         return "top";
        case NotchPosition::TopRight:    return "top-right";
        case NotchPosition::Left:        return "left";
        case NotchPosition::Right:       return "right";
        case NotchPosition::BottomLeft:  return "bottom-left";
        case NotchPosition::Bottom:      return "bottom";
        case NotchPosition::BottomRight: return "bottom-right";
    }
    return "top";
}

NotchPosition next_notch_position(NotchPosition pos) {
    switch (pos) {
        case NotchPosition::Top:         return NotchPosition::TopRight;
        case NotchPosition::TopRight:    return NotchPosition::Right;
        case NotchPosition::Right:       return NotchPosition::BottomRight;
        case NotchPosition::BottomRight: return NotchPosition::Bottom;
        case NotchPosition::Bottom:      return NotchPosition::BottomLeft;
        case NotchPosition::BottomLeft:  return NotchPosition::Left;
        case NotchPosition::Left:        return NotchPosition::TopLeft;
        case NotchPosition::TopLeft:     return NotchPosition::Top;
    }
    return NotchPosition::Top;
}

NotchIdleStyle parse_notch_idle_style(const std::string& name) {
    if (name == "swiss") return NotchIdleStyle::Swiss;
    if (name == "jewels") return NotchIdleStyle::Jewels;
    if (name == "split_wing") return NotchIdleStyle::SplitWing;
    if (name == "pixel") return NotchIdleStyle::Pixel;
    if (name == "dot_matrix") return NotchIdleStyle::DotMatrix;
    if (name == "compact_badge") return NotchIdleStyle::CompactBadge;
    return NotchIdleStyle::Duotone;
}

const char* notch_idle_style_name(NotchIdleStyle style) {
    switch (style) {
        case NotchIdleStyle::Duotone:      return "duotone";
        case NotchIdleStyle::Swiss:        return "swiss";
        case NotchIdleStyle::Jewels:       return "jewels";
        case NotchIdleStyle::SplitWing:    return "split_wing";
        case NotchIdleStyle::Pixel:        return "pixel";
        case NotchIdleStyle::DotMatrix:    return "dot_matrix";
        case NotchIdleStyle::CompactBadge: return "compact_badge";
    }
    return "duotone";
}

const char* notch_idle_style_label(NotchIdleStyle style) {
    switch (style) {
        case NotchIdleStyle::Duotone:      return "SF Duotone";
        case NotchIdleStyle::Swiss:        return "Swiss Geometric";
        case NotchIdleStyle::Jewels:       return "Luminous Jewels";
        case NotchIdleStyle::SplitWing:    return "Split-Wing";
        case NotchIdleStyle::Pixel:        return "Pixel 8-Bit";
        case NotchIdleStyle::DotMatrix:    return "Dot Matrix";
        case NotchIdleStyle::CompactBadge: return "Inside-Icon";
    }
    return "SF Duotone";
}

NotchIdleStyle next_notch_idle_style(NotchIdleStyle style) {
    switch (style) {
        case NotchIdleStyle::Duotone:      return NotchIdleStyle::Swiss;
        case NotchIdleStyle::Swiss:        return NotchIdleStyle::Jewels;
        case NotchIdleStyle::Jewels:       return NotchIdleStyle::SplitWing;
        case NotchIdleStyle::SplitWing:    return NotchIdleStyle::Pixel;
        case NotchIdleStyle::Pixel:        return NotchIdleStyle::DotMatrix;
        case NotchIdleStyle::DotMatrix:    return NotchIdleStyle::CompactBadge;
        case NotchIdleStyle::CompactBadge: return NotchIdleStyle::Duotone;
    }
    return NotchIdleStyle::Duotone;
}

NotchSurfaceMode resolve_notch_surface_mode(float opacity, float blur) {
    if (opacity >= 0.96f && blur <= 2.0f) return NotchSurfaceMode::Solid;
    if (opacity >= 0.66f) return NotchSurfaceMode::Glass;
    return NotchSurfaceMode::Clear;
}

} // namespace gili
