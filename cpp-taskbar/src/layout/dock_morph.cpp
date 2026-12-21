#include "layout/dock_morph.h"
#include "anim/easing.h"

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

bool rect_differs(const RectF& a, const RectF& b, float eps = 0.6f) {
    return std::abs(a.x - b.x) > eps
        || std::abs(a.y - b.y) > eps
        || std::abs(a.width - b.width) > eps
        || std::abs(a.height - b.height) > eps;
}

} // namespace

std::string DockLayoutMorph::item_key(const DockHitItem& it) {
    if (it.kind == DockElementKind::AppSlot) {
        return "app:" + it.id;
    }
    if (it.kind == DockElementKind::CatalogModule) {
        return "mod:" + it.id;
    }
    return "btn:" + std::to_string(static_cast<int>(it.kind)) + ":" + it.id;
}

bool DockLayoutMorph::layouts_equal(const DockLayoutResult& a, const DockLayoutResult& b) {
    if (std::abs(a.body_w_css - b.body_w_css) > 0.6f
        || std::abs(a.body_h_css - b.body_h_css) > 0.6f
        || a.items.size() != b.items.size()
        || a.group_separator_positions.size() != b.group_separator_positions.size()) {
        return false;
    }
    for (size_t i = 0; i < a.items.size(); ++i) {
        if (a.items[i].kind != b.items[i].kind
            || a.items[i].id != b.items[i].id
            || rect_differs(a.items[i].rect_css, b.items[i].rect_css)) {
            return false;
        }
    }
    for (size_t i = 0; i < a.group_separator_positions.size(); ++i) {
        if (std::abs(a.group_separator_positions[i] - b.group_separator_positions[i]) > 0.6f) {
            return false;
        }
    }
    return true;
}

bool DockLayoutMorph::start_or_retarget(
    const DockLayoutResult& current_rendered,
    const DockLayoutResult& target,
    float duration_ms_in
) {
    if (current_rendered.body_w_css < 10.0f || current_rendered.body_h_css < 10.0f) {
        cancel();
        return false;
    }

    std::unordered_map<std::string, RectF> prev_map;
    std::unordered_map<std::string, bool> prev_pill;
    prev_map.reserve(current_rendered.items.size());
    prev_pill.reserve(current_rendered.items.size());
    for (const auto& it : current_rendered.items) {
        const std::string key = item_key(it);
        prev_map[key] = it.rect_css;
        if (it.kind == DockElementKind::CatalogModule) {
            prev_pill[key] = it.module_is_pill;
        }
    }

    bool any_diff = (std::abs(current_rendered.body_w_css - target.body_w_css) > 0.6f
        || std::abs(current_rendered.body_h_css - target.body_h_css) > 0.6f);

    if (!any_diff) {
        for (const auto& it : target.items) {
            auto found = prev_map.find(item_key(it));
            if (found == prev_map.end() || rect_differs(found->second, it.rect_css)) {
                any_diff = true;
                break;
            }
        }
    }
    if (!any_diff && current_rendered.items.size() != target.items.size()) {
        any_diff = true;
    }

    if (!any_diff) {
        return false;
    }

    from_body_w = current_rendered.body_w_css;
    from_body_h = current_rendered.body_h_css;
    const float needed_w = std::max(from_body_w, target.body_w_css);
    const float needed_h = std::max(from_body_h, target.body_h_css);
    env_body_w = active ? std::max(env_body_w, needed_w) : needed_w;
    env_body_h = active ? std::max(env_body_h, needed_h) : needed_h;
    from_item_rects = std::move(prev_map);
    from_item_was_pill = std::move(prev_pill);
    from_separators = current_rendered.group_separator_positions;
    elapsed_ms = 0.0f;
    duration_ms = std::max(60.0f, duration_ms_in);
    active = true;
    return true;
}

bool DockLayoutMorph::step(
    float dt_ms,
    const DockLayoutResult& target,
    DockPosition pos,
    float dpr,
    DockLayoutResult& out_interpolated,
    int skip_drag_app_index,
    int skip_drag_mod_slot
) {
    if (!active) {
        out_interpolated = target;
        return false;
    }

    elapsed_ms += std::max(0.0f, dt_ms);
    const float raw_t = std::clamp(elapsed_ms / std::max(1.0f, duration_ms), 0.0f, 1.0f);
    const float e = ease_dock_out(raw_t);

    if (raw_t >= 1.0f) {
        active = false;
        out_interpolated = target;
        return false;
    }

    const float safe_dpr = std::max(1.0f, dpr);
    auto snap_px = [&](float v) {
        return std::round(v * safe_dpr) / safe_dpr;
    };

    const bool is_vert = (pos == DockPosition::Left || pos == DockPosition::Right);

    out_interpolated = target;
    // Snap centered main-axis body dimension to even-pixel steps so half-inset stays locked to exact physical pixels
    if (!is_vert) {
        out_interpolated.body_w_css = std::round(lerpf(from_body_w, target.body_w_css, e) * safe_dpr * 0.5f) * 2.0f / safe_dpr;
        out_interpolated.body_h_css = snap_px(lerpf(from_body_h, target.body_h_css, e));
    } else {
        out_interpolated.body_w_css = snap_px(lerpf(from_body_w, target.body_w_css, e));
        out_interpolated.body_h_css = std::round(lerpf(from_body_h, target.body_h_css, e) * safe_dpr * 0.5f) * 2.0f / safe_dpr;
    }

    for (auto& it : out_interpolated.items) {
        if (skip_drag_app_index >= 0 && it.kind == DockElementKind::AppSlot && it.app_index == skip_drag_app_index) {
            continue;
        }
        if (skip_drag_mod_slot >= 0 && it.module_slot_index == skip_drag_mod_slot) {
            continue;
        }
        const std::string key = item_key(it);
        auto found = from_item_rects.find(key);
        if (found != from_item_rects.end()) {
            const RectF& src = found->second;
            const RectF& dst = it.rect_css;
            it.rect_css = RectF{
                snap_px(lerpf(src.x, dst.x, e)),
                snap_px(lerpf(src.y, dst.y, e)),
                std::max(1.0f, snap_px(lerpf(src.width, dst.width, e))),
                std::max(1.0f, snap_px(lerpf(src.height, dst.height, e)))
            };
            // Keep pill rendering active during Pill -> Icon collapse ONLY while width > height + 8px so click/draw stay in sync
            if (it.kind == DockElementKind::CatalogModule && !it.module_is_pill
                && it.rect_css.width > it.rect_css.height + 8.0f) {
                auto pf = from_item_was_pill.find(key);
                if (pf != from_item_was_pill.end() && pf->second) {
                    it.module_is_pill = true;
                }
            }
        } else {
            // Newly appeared item gently expands from its center
            const RectF& dst = it.rect_css;
            const float s = lerpf(0.35f, 1.0f, e);
            const float w = std::max(1.0f, dst.width * s);
            const float h = std::max(1.0f, dst.height * s);
            it.rect_css = RectF{
                dst.x + (dst.width - w) * 0.5f,
                dst.y + (dst.height - h) * 0.5f,
                w,
                h
            };
        }
    }

    // Interpolate group separator positions
    if (out_interpolated.group_separator_positions.size() == from_separators.size()) {
        for (size_t i = 0; i < from_separators.size(); ++i) {
            out_interpolated.group_separator_positions[i] = lerpf(
                from_separators[i],
                target.group_separator_positions[i],
                e
            );
        }
    }

    // Recompute control center pill around the interpolated Wi-Fi / Volume / Battery icons
    bool has_cc = false;
    float cc_l = 1e9f, cc_t = 1e9f, cc_r = -1e9f, cc_b = -1e9f;
    for (const auto& it : out_interpolated.items) {
        if (it.kind == DockElementKind::WifiButton
            || it.kind == DockElementKind::VolumeButton
            || it.kind == DockElementKind::BatteryButton) {
            has_cc = true;
            cc_l = std::min(cc_l, it.rect_css.x);
            cc_t = std::min(cc_t, it.rect_css.y);
            cc_r = std::max(cc_r, it.rect_css.x + it.rect_css.width);
            cc_b = std::max(cc_b, it.rect_css.y + it.rect_css.height);
        }
    }
    if (has_cc) {
        if (is_vert) {
            out_interpolated.control_center_pill_rect = RectF{
                cc_l + 2.0f, cc_t - 3.0f,
                std::max(20.0f, (cc_r - cc_l) - 4.0f),
                (cc_b - cc_t) + 6.0f
            };
        } else {
            out_interpolated.control_center_pill_rect = RectF{
                cc_l - 3.0f, cc_t + 2.0f,
                (cc_r - cc_l) + 6.0f,
                std::max(20.0f, (cc_b - cc_t) - 4.0f)
            };
        }
    }

    return true;
}

void DockLayoutMorph::compute_envelope_inset(
    float cur_body_w,
    float cur_body_h,
    DockPosition pos,
    float& out_inset_x,
    float& out_inset_y
) const {
    if (!active) {
        out_inset_x = 0.0f;
        out_inset_y = 0.0f;
        return;
    }
    const float dw = std::max(0.0f, env_body_w - cur_body_w);
    const float dh = std::max(0.0f, env_body_h - cur_body_h);
    switch (pos) {
        case DockPosition::Bottom:
            out_inset_x = dw * 0.5f;
            out_inset_y = dh;
            return;
        case DockPosition::Top:
            out_inset_x = dw * 0.5f;
            out_inset_y = 0.0f;
            return;
        case DockPosition::Left:
            out_inset_x = 0.0f;
            out_inset_y = dh * 0.5f;
            return;
        case DockPosition::Right:
            out_inset_x = dw;
            out_inset_y = dh * 0.5f;
            return;
    }
}

void DockLayoutMorph::cancel() {
    active = false;
    elapsed_ms = 0.0f;
    from_item_rects.clear();
    from_item_was_pill.clear();
    from_separators.clear();
}

} // namespace gili
