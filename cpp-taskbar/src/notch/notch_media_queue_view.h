#pragma once

#include "notch/notch_media_types.h"

#include <d2d1_3.h>
#include <dwrite.h>

namespace gili {

// Renders the right-column App Source + Recently Played view (1:1 port of src/components/ui/MediaQueueView.tsx).
void draw_notch_media_queue_view(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& rect,
    const NotchMediaState& media,
    const NotchMediaInteraction& inter,
    bool is_light,
    float alpha
);

// Hit-tests the [Open ↗] app button and Recently Played track rows.
NotchMediaHitResult hit_test_notch_media_queue_view(
    const D2D1_RECT_F& rect,
    const NotchMediaState& media,
    float scroll_y,
    float x_dip,
    float y_dip
);

// Filters out the currently playing track so Recently Played matches MediaQueueView.tsx:168-175.
std::vector<const NotchQueueTrackItem*> collect_display_queue_history(const NotchMediaState& media);

void notch_clear_media_queue_cache();
void notch_clear_media_queue_cache_for_dc(ID2D1DeviceContext* dc);

} // namespace gili
