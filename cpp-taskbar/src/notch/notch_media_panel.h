#pragma once

#include "notch/notch_media_types.h"

#include <d2d1_3.h>
#include <dwrite.h>

namespace gili {

// Renders Tab 1: Media Expanded Panel (1:1 port of src/components/ui/MediaExpandedPanel.tsx)
// Left column: Album Art, Title/Artist, Live Visualizer, Seekbar, Prev/Play-Pause/Next, Lyrics & MiniPlayer toggles, Volume slider.
// Right column: Synced Syllable Word-Fill Lyrics or Queue / App Source view.
void draw_notch_media_expanded_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchMediaState& media,
    const NotchMediaInteraction& inter,
    bool is_light,
    float alpha,
    ID2D1Bitmap1* cover_bitmap = nullptr
);

NotchMediaHitResult hit_test_notch_media_panel(
    const D2D1_RECT_F& content_rect,
    const NotchMediaState& media,
    const NotchMediaInteraction& inter,
    float x_dip,
    float y_dip,
    IDWriteFactory* dwrite = nullptr
);

} // namespace gili
