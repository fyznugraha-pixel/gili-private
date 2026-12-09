#pragma once

#include "notch/notch_idle_overlays.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>

namespace gili {

struct NotchNotifBannerLayout {
    float pill_w = 220.0f;
    float pill_h = 56.0f;
    float corner_rb_island = 24.0f;
    float corner_rb_notch = 18.0f;
    float ear_re = 15.0f;

    float pad_left = 14.0f;
    float icon_size = 32.0f;
    float icon_gap = 10.0f;
    float pad_right = 16.0f;
    float pad_top = 11.0f;
    float pad_bottom = 11.0f;
    float bottom_reserve = 0.0f;

    float text_w = 148.0f;
    float title_h = 17.0f;
    float body_h = 0.0f;
    float row_gap = 1.0f;
    float inline_gap = 8.0f;
    float title_width = 0.0f;
    float body_font_size = 12.5f;

    bool single_row = false;
    bool multiline = false;
    bool has_title = false;
    bool has_body = false;

    std::wstring title_w;
    std::wstring body_w;
};

void notch_clear_notif_banner_cache();

NotchNotifBannerLayout compute_notch_notif_banner_layout(
    const NotchIdleNotifState& notif,
    IDWriteFactory* dwrite
);

void draw_notch_notif_banner_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchNotifBannerLayout& layout,
    D2D1_COLOR_F title_col,
    D2D1_COLOR_F body_col
);

} // namespace gili
