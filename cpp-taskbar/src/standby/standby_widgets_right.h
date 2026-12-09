#pragma once

#include "notch/notch_media_panel.h"
#include "standby/standby_render_common.h"

#include <d2d1_1.h>
#include <vector>

namespace gili {

// Renders Screen 1 Right Widget Slot + outer right cycler rail
void draw_standby_right_slot(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& slot_rect,
    const StandbyConfig& cfg,
    const StandbyDataState& data,
    const NotchMediaState& media,
    ID2D1Bitmap1* cover_bmp,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    bool show_rail,
    float slide_offset_y,
    std::vector<StandbyHitZone>& hits,
    float smooth_lyrics_line = -1.0f
);

} // namespace gili
