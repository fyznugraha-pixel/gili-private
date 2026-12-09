#include "flyouts/flyout_types.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace gili {

namespace {

float cubic_bezier_sample(float x, float x1, float y1, float x2, float y2) {
    float t = std::clamp(x, 0.0f, 1.0f);
    for (int i = 0; i < 6; ++i) {
        float u = 1.0f - t;
        float bx = 3.0f * u * u * t * x1 + 3.0f * u * t * t * x2 + t * t * t;
        float dbx = 3.0f * u * u * x1 + 6.0f * u * t * (x2 - x1) + 3.0f * t * t * (1.0f - x2);
        if (std::fabs(dbx) < 1e-5f) break;
        t = std::clamp(t - (bx - x) / dbx, 0.0f, 1.0f);
    }
    float u = 1.0f - t;
    return 3.0f * u * u * t * y1 + 3.0f * u * t * t * y2 + t * t * t;
}

float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

} // namespace

FlyoutTarget parse_flyout_target(const std::string& s, std::string* out_module_id) {
    std::string lower;
    lower.reserve(s.size());
    for (char c : s) {
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    if (lower.rfind("module:", 0) == 0) {
        if (out_module_id) *out_module_id = s.substr(7);
        return FlyoutTarget::CatalogModule;
    }
    if (lower == "start") return FlyoutTarget::Start;
    if (lower == "search") return FlyoutTarget::Search;
    if (lower == "quicksettings" || lower == "quick_settings") return FlyoutTarget::QuickSettings;
    if (lower == "volume") return FlyoutTarget::Volume;
    if (lower == "notificationscalendar" || lower == "notifications_calendar" || lower == "calendar") {
        return FlyoutTarget::NotificationsCalendar;
    }
    if (lower == "tray") return FlyoutTarget::Tray;
    return FlyoutTarget::None;
}

void get_flyout_default_size(
    FlyoutTarget target,
    const std::string& module_id,
    bool has_media,
    float& out_w,
    float& out_h
) {
    switch (target) {
        case FlyoutTarget::Start:
            out_w = 600.0f;
            out_h = 640.0f;
            return;
        case FlyoutTarget::Search:
            out_w = 740.0f;
            out_h = 700.0f;
            return;
        case FlyoutTarget::Tray:
            out_w = 260.0f;
            out_h = 300.0f;
            return;
        case FlyoutTarget::QuickSettings:
            out_w = 400.0f;
            out_h = has_media ? 548.0f : 374.0f;
            return;
        case FlyoutTarget::Volume:
            out_w = 400.0f;
            out_h = 540.0f;
            return;
        case FlyoutTarget::NotificationsCalendar:
            out_w = 392.0f;
            out_h = 616.0f;
            return;
        case FlyoutTarget::CatalogModule:
            if (module_id == "kalkulator_konverter") {
                out_w = 320.0f;
                out_h = 420.0f;
            } else {
                out_w = 300.0f;
                out_h = 340.0f;
            }
            return;
        case FlyoutTarget::None:
        default:
            out_w = 400.0f;
            out_h = 500.0f;
            return;
    }
}

FlyoutPlacement compute_flyout_placement(
    DockPosition pos,
    float desired_w,
    float desired_h,
    const RectF& work_area_css,
    const RectF* trigger_screen_css,
    float dpr
) {
    const float safe_dpr = std::max(1.0f, dpr);
    const float margin = 12.0f;
    const float left_b = work_area_css.x;
    const float top_b = work_area_css.y;
    const float right_b = work_area_css.x + work_area_css.width;
    const float bottom_b = work_area_css.y + work_area_css.height;

    const float avail_w = std::max(200.0f, work_area_css.width - 24.0f);
    const float avail_h = std::max(160.0f, work_area_css.height - 24.0f);
    const float w = std::round(std::min(desired_w, avail_w));
    const float h = std::round(std::min(desired_h, avail_h));

    float tx = (left_b + right_b - w) * 0.5f;
    float ty = bottom_b - h - margin;

    if (pos == DockPosition::Top) {
        if (trigger_screen_css) {
            tx = trigger_screen_css->x + (trigger_screen_css->width - w) * 0.5f;
            ty = trigger_screen_css->y + trigger_screen_css->height + margin;
        } else {
            tx = (left_b + right_b - w) * 0.5f;
            ty = top_b + margin;
        }
    } else if (pos == DockPosition::Left) {
        if (trigger_screen_css) {
            tx = trigger_screen_css->x + trigger_screen_css->width + margin;
            ty = trigger_screen_css->y + (trigger_screen_css->height - h) * 0.5f;
        } else {
            tx = left_b + margin;
            ty = (top_b + bottom_b - h) * 0.5f;
        }
    } else if (pos == DockPosition::Right) {
        if (trigger_screen_css) {
            tx = trigger_screen_css->x - w - margin;
            ty = trigger_screen_css->y + (trigger_screen_css->height - h) * 0.5f;
        } else {
            tx = right_b - w - margin;
            ty = (top_b + bottom_b - h) * 0.5f;
        }
    } else {
        // Bottom (default)
        if (trigger_screen_css) {
            tx = trigger_screen_css->x + (trigger_screen_css->width - w) * 0.5f;
            ty = trigger_screen_css->y - h - margin;
        } else {
            tx = (left_b + right_b - w) * 0.5f;
            ty = bottom_b - h - margin;
        }
    }

    const float min_x = left_b + margin;
    const float max_x = std::max(min_x, right_b - w - margin);
    const float min_y = top_b + margin;
    const float max_y = std::max(min_y, bottom_b - h - margin);
    tx = std::round(std::clamp(tx, min_x, max_x));
    ty = std::round(std::clamp(ty, min_y, max_y));

    float ox = w * 0.5f;
    float oy = h;
    if (trigger_screen_css) {
        float rel_cx = trigger_screen_css->x + trigger_screen_css->width * 0.5f - tx;
        float rel_cy = trigger_screen_css->y + trigger_screen_css->height * 0.5f - ty;
        float cx_clamped = std::clamp(rel_cx, 24.0f, std::max(24.0f, w - 24.0f));
        float cy_clamped = std::clamp(rel_cy, 24.0f, std::max(24.0f, h - 24.0f));
        if (pos == DockPosition::Top) {
            ox = cx_clamped;
            oy = 0.0f;
        } else if (pos == DockPosition::Left) {
            ox = 0.0f;
            oy = cy_clamped;
        } else if (pos == DockPosition::Right) {
            ox = w;
            oy = cy_clamped;
        } else {
            ox = cx_clamped;
            oy = h;
        }
    } else if (pos == DockPosition::Top) {
        oy = 0.0f;
    } else if (pos == DockPosition::Left) {
        ox = 0.0f;
        oy = h * 0.5f;
    } else if (pos == DockPosition::Right) {
        ox = w;
        oy = h * 0.5f;
    }

    FlyoutPlacement out{};
    out.log_x = tx;
    out.log_y = ty;
    out.log_w = w;
    out.log_h = h;
    out.origin_x = ox;
    out.origin_y = oy;
    out.dpr = safe_dpr;
    out.phys_x = static_cast<int>(std::round(tx * safe_dpr));
    out.phys_y = static_cast<int>(std::round(ty * safe_dpr));
    out.phys_w = std::max(1, static_cast<int>(std::round(w * safe_dpr)));
    out.phys_h = std::max(1, static_cast<int>(std::round(h * safe_dpr)));
    return out;
}

FlyoutAnimSample evaluate_flyout_animation(
    float elapsed_ms,
    bool is_exit,
    bool use_genie,
    DockPosition pos,
    bool* out_finished
) {
    const bool is_vert = (pos == DockPosition::Left || pos == DockPosition::Right);
    const float duration = use_genie ? (is_exit ? 170.0f : 240.0f) : (is_exit ? 120.0f : 160.0f);
    const float raw_t = std::clamp(elapsed_ms / std::max(1.0f, duration), 0.0f, 1.0f);
    if (out_finished) *out_finished = (raw_t >= 1.0f);

    if (!use_genie) {
        const float eased = is_exit
            ? cubic_bezier_sample(raw_t, 0.32f, 0.0f, 0.67f, 0.0f)
            : cubic_bezier_sample(raw_t, 0.16f, 1.0f, 0.3f, 1.0f);
        const float slide = 10.0f;
        const float dx = (pos == DockPosition::Left) ? -slide : (pos == DockPosition::Right ? slide : 0.0f);
        const float dy = (pos == DockPosition::Top) ? -slide : (is_vert ? 0.0f : slide);
        const float k = is_exit ? (1.0f - eased) : eased;

        FlyoutAnimSample s{};
        s.opacity = k;
        s.scale_x = lerpf(0.97f, 1.0f, k);
        s.scale_y = lerpf(0.97f, 1.0f, k);
        s.tx_css = lerpf(dx, 0.0f, k);
        s.ty_css = lerpf(dy, 0.0f, k);
        s.tilt_deg = 0.0f;
        return s;
    }

    // Exact 3-keyframe Genie curve from TaskbarFlyoutApp.tsx:
    // pinch (0) <-> throat (0.42 enter / 0.38 exit) <-> full (1)
    const float eased = is_exit
        ? cubic_bezier_sample(raw_t, 0.36f, 0.0f, 0.72f, 0.15f)
        : cubic_bezier_sample(raw_t, 0.22f, 1.0f, 0.36f, 1.0f);

    const float delta = 24.0f;
    const float dx = (pos == DockPosition::Left) ? -delta : (pos == DockPosition::Right ? delta : 0.0f);
    const float dy = (pos == DockPosition::Top) ? -delta : (is_vert ? 0.0f : delta);
    const float tilt_deg = (pos == DockPosition::Bottom || pos == DockPosition::Left) ? 13.0f : -13.0f;

    const float pinch_sx = is_vert ? 0.08f : 0.14f;
    const float pinch_sy = is_vert ? 0.14f : 0.08f;
    const float mid_sx = is_vert ? 1.02f : 0.58f;
    const float mid_sy = is_vert ? 0.58f : 1.02f;

    const float mid_off = is_exit ? 0.38f : 0.42f;
    const float mid_op = is_exit ? 0.92f : 0.88f;

    FlyoutAnimSample s{};
    if (!is_exit) {
        if (eased <= mid_off) {
            float u = eased / mid_off;
            s.opacity = lerpf(0.0f, mid_op, u);
            s.scale_x = lerpf(pinch_sx, mid_sx, u);
            s.scale_y = lerpf(pinch_sy, mid_sy, u);
            s.tx_css = lerpf(dx, dx * 0.22f, u);
            s.ty_css = lerpf(dy, dy * 0.22f, u);
            s.tilt_deg = lerpf(tilt_deg, tilt_deg * 0.35f, u);
        } else {
            float u = (eased - mid_off) / (1.0f - mid_off);
            s.opacity = lerpf(mid_op, 1.0f, u);
            s.scale_x = lerpf(mid_sx, 1.0f, u);
            s.scale_y = lerpf(mid_sy, 1.0f, u);
            s.tx_css = lerpf(dx * 0.22f, 0.0f, u);
            s.ty_css = lerpf(dy * 0.22f, 0.0f, u);
            s.tilt_deg = lerpf(tilt_deg * 0.35f, 0.0f, u);
        }
    } else {
        if (eased <= mid_off) {
            float u = eased / mid_off;
            s.opacity = lerpf(1.0f, mid_op, u);
            s.scale_x = lerpf(1.0f, mid_sx, u);
            s.scale_y = lerpf(1.0f, mid_sy, u);
            s.tx_css = lerpf(0.0f, dx * 0.22f, u);
            s.ty_css = lerpf(0.0f, dy * 0.22f, u);
            s.tilt_deg = lerpf(0.0f, tilt_deg * 0.35f, u);
        } else {
            float u = (eased - mid_off) / (1.0f - mid_off);
            s.opacity = lerpf(mid_op, 0.0f, u);
            s.scale_x = lerpf(mid_sx, pinch_sx, u);
            s.scale_y = lerpf(mid_sy, pinch_sy, u);
            s.tx_css = lerpf(dx * 0.22f, dx, u);
            s.ty_css = lerpf(dy * 0.22f, dy, u);
            s.tilt_deg = lerpf(tilt_deg * 0.35f, tilt_deg, u);
        }
    }
    return s;
}

} // namespace gili
