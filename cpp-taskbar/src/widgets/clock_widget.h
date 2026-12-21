#pragma once

#include "core/types.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <winrt/base.h>

namespace gili {

class ClockWidgetRenderer {
public:
    void init(IDWriteFactory* dw);
    void reset();

    void draw(
        ID2D1DeviceContext* dc,
        const RectF& r,
        ID2D1Brush* ink,
        ID2D1Brush* sub_ink,
        ID2D1Brush* accent,
        const NavbarConfig& cfg,
        bool hovered,
        bool is_light,
        ID2D1StrokeStyle* round_stroke
    );

private:
    winrt::com_ptr<IDWriteTextFormat> time_fmt_;
    winrt::com_ptr<IDWriteTextFormat> large_fmt_;
    winrt::com_ptr<IDWriteTextFormat> date_fmt_;
    winrt::com_ptr<IDWriteTextFormat> seconds_fmt_;
    winrt::com_ptr<IDWriteTextFormat> badge_top_fmt_;
    winrt::com_ptr<IDWriteTextFormat> badge_num_fmt_;
    winrt::com_ptr<IDWriteTextFormat> flip_fmt_;
    winrt::com_ptr<IDWriteTextFormat> serif_fmt_;
    winrt::com_ptr<IDWriteTextFormat> mono_fmt_;
};

} // namespace gili
