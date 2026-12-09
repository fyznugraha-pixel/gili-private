#pragma once

#include "standby/standby_render_common.h"

#include <vector>

namespace gili {

// Reusable analog clock dial (used in Screen 1 left widget & Screen 2 analog_rail clock face)
void draw_standby_analog_clock(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& bounds,
    bool show_seconds,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    bool is_id
);

// Renders Screen 1 Left Widget Slot + outer left cycler rail
void draw_standby_left_slot(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& slot_rect,
    const StandbyConfig& cfg,
    const StandbyDataState& data,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    bool show_rail,
    float slide_offset_y,
    std::vector<StandbyHitZone>& hits
);

} // namespace gili
