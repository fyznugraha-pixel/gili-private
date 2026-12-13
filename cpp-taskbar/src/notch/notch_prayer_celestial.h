#pragma once

#include "notch/notch_prayer_types.h"

#include <d2d1_3.h>

namespace gili {

struct CelestialPalette {
    D2D1_COLOR_F core;
    D2D1_COLOR_F edge;
    D2D1_COLOR_F trail;
    D2D1_COLOR_F glow;
    bool is_moon = false;
};

CelestialPalette celestial_palette_for_prayer(int pidx, bool is_light, float alpha);
D2D1_POINT_2F celestial_eval_qbezier(D2D1_POINT_2F p0, D2D1_POINT_2F p1, D2D1_POINT_2F p2, float t);
D2D1_POINT_2F celestial_lerp_pt(D2D1_POINT_2F a, D2D1_POINT_2F b, float t);

void draw_celestial_body_orb(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    D2D1_POINT_2F pos,
    float radius,
    float ray_angle_rad,
    const CelestialPalette& pal,
    bool is_light,
    float alpha,
    bool draw_rays
);

// Full celestial sky canopy + curved orbit arc used by the Adhan notification toast.
void draw_celestial_sky_orbit(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& body_rect,
    float rail_left,
    float rail_right,
    float horizon_y,
    float sun_t,
    int pidx,
    const NotchPrayerState& prayer,
    bool is_light,
    float alpha
);

// Compact curved celestial orbit horizon used at the bottom of the Prayer tab.
void draw_celestial_horizon_bar(
    ID2D1DeviceContext* dc,
    float rail_left,
    float rail_right,
    float apex_y,
    float horizon_y,
    float sun_t,
    int sky_pidx,
    const float milestone_ts[5],
    const std::array<bool, 5>& completed,
    bool is_light,
    float alpha
);

// Clipped atmospheric sky canopy + top sweeping orbit arc inside the Prayer Hero Stage card.
void draw_celestial_stage_orbit(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& stage_rect,
    float corner_radius,
    float sun_t,
    int sky_pidx,
    const float milestone_ts[5],
    const std::array<bool, 5>& completed,
    bool is_light,
    float alpha
);

} // namespace gili
