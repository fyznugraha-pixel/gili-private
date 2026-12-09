#pragma once

#include "core/dock_items.h"
#include "core/glass_math.h"
#include "core/types.h"
#include "layout/dock_layout.h"
#include "widgets/core_widgets.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <winrt/base.h>

#include <vector>

namespace gili {

class SurfaceGlassRenderer {
public:
    SurfaceGlassRenderer() = default;
    void shutdown();

    void render_dock_surface(
        ID2D1DeviceContext* dc,
        ID2D1Factory* d2d_factory,
        IDWriteFactory* dwrite_factory,
        const NavbarConfig& cfg,
        const GlassSurfacePalette& pal,
        float body_w,
        float body_h,
        float ear_radius,
        float dpr,
        const DockLayoutResult& layout,
        const std::vector<DockAppItem>& apps,
        const SystemTrayTelemetry& telemetry,
        const DockInteractionRenderState& interaction,
        bool optical_shader_active = false
    );

private:
    winrt::com_ptr<ID2D1Bitmap> grain_bitmap_;
    CoreWidgetsRenderer widgets_renderer_;

    void ensure_grain_bitmap(ID2D1DeviceContext* dc);
};

} // namespace gili
