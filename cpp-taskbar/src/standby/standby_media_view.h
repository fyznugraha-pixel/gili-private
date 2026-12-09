#pragma once

#include "anim/easing.h"
#include "notch/notch_media_types.h"
#include "standby/standby_render_common.h"

#include <d2d1_1.h>
#include <cstdint>
#include <vector>

namespace gili {

struct StandbyLyricsMotion {
    SpringValue scroll_y{};
    bool scroll_initialized = false;
    int prev_active_idx = -1;
    int curr_active_idx = -1;
    float line_trans_t = 1.0f; // 0..1 smooth eased transition on active line change
};

void standby_clear_media_layout_cache();

bool step_standby_lyrics_motion(
    IDWriteFactory* dwrite,
    float width_dip,
    float height_dip,
    const NotchMediaState& media,
    StandbyLyricsMotion& motion,
    uint64_t now_ms,
    uint64_t user_scroll_until_ms,
    float dt_sec
);

void draw_standby_media_screen(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const StandbyDataState& data,
    const NotchMediaState& media,
    ID2D1Bitmap1* cover_bmp,
    ID2D1Bitmap1* blurred_bg_bmp,
    D2D1_COLOR_F dominant_tint,
    const StandbyLyricsMotion& lyrics_motion,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    std::vector<StandbyHitZone>& hits
);

} // namespace gili
