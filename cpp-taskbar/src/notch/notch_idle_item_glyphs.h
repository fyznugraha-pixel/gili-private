#pragma once

#include "notch/notch_types.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>

namespace gili {

// Exact width in DIPs of each style-specific Idle Bar item glyph (1:1 IdleSlotIcons.tsx + IdleExtraStyleIcons.tsx).
float measure_idle_item_glyph_width(
    NotchIdleSlotKind kind,
    NotchIdleStyle style,
    int badge_count = 0
);

// Draws the style-specific Direct2D vector glyph for CPU, RAM, NetSpeed, Ping, Weather,
// Prayer, Todo, Notifications, Shelf, and Smart across all 7 idle visual styles.
// Returns exact drawn width in DIPs.
float draw_idle_item_glyph(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    float x,
    float cy,
    NotchIdleSlotKind kind,
    NotchIdleStyle style,
    const NotchIdleState& state,
    D2D1_COLOR_F fg,
    bool has_custom_color,
    bool is_light,
    float alpha
);

// Focus-mode glyph for the Smart slot (mode: 1 DND, 2 Gaming, 3 Sleep). Returns drawn width in DIPs.
float measure_idle_focus_glyph_width(NotchIdleStyle style);
float draw_idle_focus_glyph(
    ID2D1DeviceContext* dc,
    float x,
    float cy,
    NotchIdleStyle style,
    int mode,
    bool is_light,
    float alpha
);

// Draws a CompactBadge solid count pill (Todo / Notifications / Shelf when count > 0).
// Returns exact drawn width in DIPs.
float draw_idle_compact_count_badge(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    float x,
    float cy,
    int count,
    D2D1_COLOR_F bg_color,
    D2D1_COLOR_F text_color,
    float alpha
);

} // namespace gili
