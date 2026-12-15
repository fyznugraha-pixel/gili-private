#pragma once

#include "notch/notch_media_types.h"

#include <d2d1_3.h>
#include <winrt/base.h>

#include <string>

namespace gili {

// Caches the active track's crisp cover bitmap (real WIC image/data-URL or demo artwork)
// and pre-bakes the 1:1 React NotchSurface blurred+saturated ambient mesh ONCE per track change.
class NotchMediaArtworkCache {
public:
    void clear();

    // Must be called OUTSIDE an active BeginDraw()/EndDraw() pair on dc.
    // Restores dc's previous target bitmap automatically.
    // Set allow_procedural_demo=false in live SMTC mode so missing artwork shows clean neutral icon, never fake demo art.
    void ensure_ready(ID2D1DeviceContext* dc, const NotchMediaState& media, bool allow_procedural_demo = true);

    // Draws the pre-blurred & saturated album cover clipped to fill_geo_dip (zero PushLayer, ~0.03ms GPU blit).
    void draw_ambient_mesh(
        ID2D1DeviceContext* dc,
        ID2D1Geometry* fill_geo_dip,
        const D2D1_RECT_F& body_rect,
        bool is_light,
        bool is_translucent,
        float opacity_mult
    ) const;

    ID2D1Bitmap1* cover_bitmap() const { return cover_bmp_.get(); }
    ID2D1Bitmap1* ambient_bitmap() const { return ambient_bmp_.get(); }
    float top_luma() const { return top_luma_; }
    float bottom_luma() const { return bottom_luma_; }
    float avg_luma() const { return avg_luma_; }

private:
    bool load_cover_from_source(ID2D1DeviceContext* dc, const std::string& src);
    bool build_procedural_cover(ID2D1DeviceContext* dc, const NotchMediaState& media);
    bool bake_ambient_mesh(ID2D1DeviceContext* dc);

    std::string cached_key_;
    float top_luma_ = 0.0f;
    float bottom_luma_ = 0.0f;
    float avg_luma_ = 0.0f;
    winrt::com_ptr<ID2D1Bitmap1> cover_bmp_;
    winrt::com_ptr<ID2D1Bitmap1> ambient_bmp_;
    winrt::com_ptr<ID2D1BitmapBrush1> ambient_brush_;
};

} // namespace gili
