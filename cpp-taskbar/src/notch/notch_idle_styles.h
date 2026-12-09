#pragma once

#include "notch/notch_types.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <winrt/base.h>

namespace gili {

// Exact 1:1 Direct2D port of buildNotchPath() in src/utils/notchGeometry.ts (all 8 positions + Island).
winrt::com_ptr<ID2D1PathGeometry> build_notch_fill_geometry(
    ID2D1Factory* factory,
    float body_x,
    float body_y,
    float body_w,
    float body_h,
    float ear_radius,
    float bottom_radius,
    float top_radius,
    NotchShape shape,
    NotchPosition position,
    float dpr
);

// Open bezel-seamless stroke path matching buildNotchOutlinePath() in src/utils/notchGeometry.ts.
winrt::com_ptr<ID2D1PathGeometry> build_notch_outline_geometry(
    ID2D1Factory* factory,
    float body_x,
    float body_y,
    float body_w,
    float body_h,
    float ear_radius,
    float bottom_radius,
    float top_radius,
    NotchShape shape,
    NotchPosition position,
    float dpr
);

// Draws the Notch surface fill, glass specular rim, and bezel-seamless outline stroke.
void draw_notch_surface_backdrop(
    ID2D1DeviceContext* dc,
    ID2D1PathGeometry* fill_geo,
    ID2D1PathGeometry* outline_geo,
    const D2D1_RECT_F& body_rect,
    const NotchConfig& cfg,
    bool is_light,
    bool optical_shader_active,
    float expand_t = 0.0f
);

// Computes exact DirectWrite-measured, jitter-free Idle Pill dimensions for all 15 slots x 7 styles.
void compute_notch_idle_dimensions_measured(
    IDWriteFactory* dwrite,
    const NotchConfig& cfg,
    const NotchIdleState& state,
    float& out_w,
    float& out_h,
    float& out_rb,
    float& out_re
);

// Draws the Idle Pill content using one of the 7 IdleContentStyle presets.
void draw_notch_idle_content(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchConfig& cfg,
    const NotchIdleState& state,
    bool is_light,
    float alpha
);

// Draws the HUD toast (Volume / Brightness / Battery) inside the Notch body.
void draw_notch_hud_content(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchHudState& hud,
    bool is_light,
    float alpha
);

// Draws the Expanded Shell header skeleton (tab bar + Milestone 1 interactive preview status).
void draw_notch_expanded_shell_skeleton(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchConfig& cfg,
    const NotchIdleState& state,
    bool is_light,
    float expand_t,
    bool demo_mode,
    int hovered_action_idx
);

} // namespace gili
