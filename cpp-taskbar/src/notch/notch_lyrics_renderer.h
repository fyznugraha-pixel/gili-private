#pragma once

#include "notch/notch_media_types.h"

#include <d2d1_3.h>
#include <dwrite.h>

namespace gili {

// Renders the right-column Lyrics viewport with whole-word discrete glow, offset calibrator,
// 7-provider library dropdown (matching React LyricsView.tsx), refresh button, and spring scrolling.
void draw_notch_lyrics_view(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& rect,
    const NotchMediaState& media,
    const NotchMediaInteraction& inter,
    bool is_light,
    float alpha
);

// Hit-tests toolbar controls (offset -/0/+, provider dropdown + items, refresh), fallback library chips, and lyric lines.
NotchMediaHitResult hit_test_notch_lyrics_view(
    const D2D1_RECT_F& rect,
    const NotchMediaState& media,
    const NotchMediaInteraction& inter,
    float x_dip,
    float y_dip,
    IDWriteFactory* dwrite = nullptr
);

// Updates the smooth spring scroll target for the active lyric line.
bool step_notch_lyrics_scroll(
    const NotchMediaState& media,
    NotchMediaInteraction& inter,
    float dt_sec,
    IDWriteFactory* dwrite = nullptr,
    float view_w = 296.0f
);

} // namespace gili
