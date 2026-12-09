#pragma once

#include "core/dock_modules.h"

#include <d2d1_3.h>

namespace gili {

// Renders crisp vector Direct2D glyphs for all 40 catalog modules (literal domain icons only).
void draw_module_vector_icon(
    ID2D1DeviceContext* dc,
    ID2D1Factory* d2d_factory,
    ModuleIconKind kind,
    float cx,
    float cy,
    float size,
    ID2D1Brush* stroke_brush,
    ID2D1Brush* accent_brush,
    ID2D1StrokeStyle* round_stroke
);

} // namespace gili
