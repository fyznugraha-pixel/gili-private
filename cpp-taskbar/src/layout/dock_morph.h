#pragma once

#include "layout/dock_layout.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace gili {

// Smooth 120Hz layout morphing state for the taskbar dock (body dimensions + per-item rects + separators).
struct DockLayoutMorph {
    bool active = false;
    float elapsed_ms = 0.0f;
    float duration_ms = 230.0f;

    float from_body_w = 0.0f;
    float from_body_h = 0.0f;
    float env_body_w = 0.0f;
    float env_body_h = 0.0f;

    std::unordered_map<std::string, RectF> from_item_rects;
    std::unordered_map<std::string, bool> from_item_was_pill;
    std::vector<float> from_separators;

    static std::string item_key(const DockHitItem& it);
    static bool layouts_equal(const DockLayoutResult& a, const DockLayoutResult& b);

    bool start_or_retarget(
        const DockLayoutResult& current_rendered,
        const DockLayoutResult& target,
        float duration_ms_in
    );

    bool step(
        float dt_ms,
        const DockLayoutResult& target,
        DockPosition pos,
        float dpr,
        DockLayoutResult& out_interpolated,
        int skip_drag_app_index = -1,
        int skip_drag_mod_slot = -1
    );

    void compute_envelope_inset(
        float cur_body_w,
        float cur_body_h,
        DockPosition pos,
        float& out_inset_x,
        float& out_inset_y
    ) const;

    void cancel();
};

} // namespace gili
