#pragma once

#include "anim/easing.h"
#include "notch/notch_types.h"

#include <string>

namespace gili {

bool is_bottom_notch_position(NotchPosition pos);
bool is_top_notch_position(NotchPosition pos);
bool is_left_notch_position(NotchPosition pos);
bool is_right_notch_position(NotchPosition pos);
bool is_side_center_notch_position(NotchPosition pos);

float snap_notch_physical_pixel(float value, float dpr);

// Exact 1:1 C++ port of getNotchSurfaceMetrics() in src/utils/notchGeometry.ts
NotchSurfaceMetrics compute_notch_surface_metrics(
    float width,
    float height,
    float ear_radius,
    float bottom_radius,
    float top_radius,
    NotchShape shape,
    NotchPosition position,
    float dpr
);

SpringParams notch_spring_params_for_speed(NotchAnimSpeed speed);

struct NotchIdleSpacing {
    float slot_gap = 11.0f;
    float side_pad = 16.0f;
    float wing_pad_x = 0.0f;
    float min_width = 112.0f;
    float height = 30.0f;
};

NotchIdleSpacing compute_notch_idle_spacing(const NotchConfig& cfg);

void compute_notch_idle_dimensions(
    const NotchConfig& cfg,
    const NotchIdleState& state,
    float& out_w,
    float& out_h,
    float& out_rb,
    float& out_re
);

float notch_expanded_content_scale(NotchSizePreset preset);

void compute_notch_expanded_dimensions(
    const NotchConfig& cfg,
    float& out_w,
    float& out_h,
    float& out_rb,
    float& out_re
);

// Computes the static physical-pixel HWND bounds for the Notch overlay canvas on a monitor.
NotchRectPx compute_notch_window_rect(
    const NotchConfig& cfg,
    int mon_left,
    int mon_top,
    int mon_w,
    int mon_h,
    float canvas_w_dip,
    float canvas_h_dip,
    float dpr
);

// Computes the body top-left inside the static canvas (in DIPs) for the current animated size.
void compute_notch_body_origin_in_canvas(
    const NotchConfig& cfg,
    float canvas_w_dip,
    float canvas_h_dip,
    float body_w_dip,
    float body_h_dip,
    float& out_origin_x,
    float& out_origin_y
);

// Snaps animated Notch body dimensions and origin to exact physical pixels with canvas-parity centering
// so centered edges never alternate between .0px and .5px across D2D and HLSL Liquid Glass passes.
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
);

NotchPosition parse_notch_position(const std::string& name);
const char* notch_position_name(NotchPosition pos);
NotchPosition next_notch_position(NotchPosition pos);

NotchIdleStyle parse_notch_idle_style(const std::string& name);
const char* notch_idle_style_name(NotchIdleStyle style);
const char* notch_idle_style_label(NotchIdleStyle style);
NotchIdleStyle next_notch_idle_style(NotchIdleStyle style);

NotchSurfaceMode resolve_notch_surface_mode(float opacity, float blur);

} // namespace gili
