#pragma once

#include "standby/standby_render_common.h"

#include <vector>

namespace gili {

void draw_standby_weather_screen(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const StandbyDataState& data,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    std::vector<StandbyHitZone>& hits
);

} // namespace gili
