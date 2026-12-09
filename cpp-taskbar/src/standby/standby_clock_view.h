#pragma once

#include "notch/notch_media_types.h"
#include "standby/standby_render_common.h"

#include <d2d1_1.h>
#include <vector>

namespace gili {

void draw_standby_clock_screen(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const StandbyConfig& cfg,
    const StandbyDataState& data,
    const NotchMediaState& media,
    ID2D1Bitmap1* cover_bmp,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    std::vector<StandbyHitZone>& hits
);

} // namespace gili
