#pragma once

#include "core/types.h"

#include <d2d1_3.h>
#include <string>

namespace gili {

void draw_start_icon_glyph(
    ID2D1DeviceContext* dc,
    const RectF& r,
    float icon_px,
    const std::string& accent_hex,
    ID2D1Brush* accent_brush,
    ID2D1Brush* ink_brush,
    ID2D1Brush* muted_ink_brush,
    StartIconStyle icon_style,
    bool hovered,
    bool pressed,
    DockPosition pos,
    bool is_light,
    ID2D1StrokeStyle* round_stroke
);

} // namespace gili
