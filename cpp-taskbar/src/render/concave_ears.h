#pragma once

#include "core/glass_math.h"
#include "core/types.h"

#include <d2d1_3.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/base.h>

namespace gili {

winrt::com_ptr<ID2D1PathGeometry> build_dock_fill_geometry(
    ID2D1Factory* factory,
    float body_w,
    float body_h,
    float ear_radius,
    float corner_radius,
    DockShape shape,
    DockPosition pos,
    float dpr,
    float inset = 0.0f,
    float pop_headroom = 0.0f
);

// Builds an open stroke path for Anchored (omits bezel-touching edge), or closed outline for Floating.
winrt::com_ptr<ID2D1PathGeometry> build_dock_outline_geometry(
    ID2D1Factory* factory,
    float body_w,
    float body_h,
    float ear_radius,
    float corner_radius,
    DockShape shape,
    DockPosition pos,
    float dpr,
    float pop_headroom = 0.0f
);

// Wraps an ID2D1Geometry as WinRT IGeometrySource2D for CompositionPath / CompositionGeometricClip.
winrt::Windows::UI::Composition::CompositionPath make_composition_path_from_d2d(
    ID2D1Geometry* d2d_geometry
);

} // namespace gili
