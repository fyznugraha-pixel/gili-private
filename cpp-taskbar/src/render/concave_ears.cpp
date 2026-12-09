#include "render/concave_ears.h"

#include <algorithm>
#include <windows.graphics.effects.h>
#include <windows.graphics.interop.h>
#include <winrt/Windows.Graphics.h>

namespace gili {

namespace {

void add_arc(
    ID2D1GeometrySink* sink,
    float end_x,
    float end_y,
    float radius,
    D2D1_SWEEP_DIRECTION sweep
) {
    if (radius <= 0.01f) {
        sink->AddLine(D2D1::Point2F(end_x, end_y));
        return;
    }
    sink->AddArc(D2D1::ArcSegment(
        D2D1::Point2F(end_x, end_y),
        D2D1::SizeF(radius, radius),
        0.0f,
        sweep,
        D2D1_ARC_SIZE_SMALL
    ));
}

struct D2DGeometrySource2D
    : winrt::implements<
          D2DGeometrySource2D,
          winrt::Windows::Graphics::IGeometrySource2D,
          ABI::Windows::Graphics::IGeometrySource2DInterop> {
    winrt::com_ptr<ID2D1Geometry> geometry;

    explicit D2DGeometrySource2D(ID2D1Geometry* geom) {
        geometry.copy_from(geom);
    }

    HRESULT __stdcall GetGeometry(ID2D1Geometry** value) noexcept override {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (!geometry) return E_FAIL;
        geometry->AddRef();
        *value = geometry.get();
        return S_OK;
    }

    HRESULT __stdcall TryGetGeometryUsingFactory(
        ID2D1Factory*,
        ID2D1Geometry** value
    ) noexcept override {
        if (!value) return E_POINTER;
        *value = nullptr;
        return E_NOTIMPL;
    }
};

} // namespace

winrt::com_ptr<ID2D1PathGeometry> build_dock_fill_geometry(
    ID2D1Factory* factory,
    float body_w,
    float body_h,
    float ear_radius,
    float corner_radius,
    DockShape shape,
    DockPosition pos,
    float dpr,
    float inset,
    float pop_headroom
) {
    winrt::com_ptr<ID2D1PathGeometry> path;
    if (!factory || body_w <= 0.0f || body_h <= 0.0f) return path;
    if (FAILED(factory->CreatePathGeometry(path.put()))) return nullptr;

    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(path->Open(sink.put()))) return nullptr;

    const auto m = compute_dock_surface_metrics(body_w, body_h, ear_radius, corner_radius, shape, pos, dpr, pop_headroom);
    const float w = snap_to_physical_pixel(std::max(0.0f, body_w), dpr);
    const float h = snap_to_physical_pixel(std::max(0.0f, body_h), dpr);
    const float re = m.re;
    const float rb = std::max(0.0f, m.rb - inset);
    const float body_left = m.body_left;
    const float body_top = m.body_top;
    const float body_right = snap_to_physical_pixel(body_left + w, dpr);
    const float body_bottom = snap_to_physical_pixel(body_top + h, dpr);

    if (shape == DockShape::FullWidth) {
        float x0 = body_left + inset;
        float y0 = body_top + inset;
        float x1 = std::max(x0, body_right - inset);
        float y1 = std::max(y0, body_bottom - inset);
        sink->BeginFigure(D2D1::Point2F(x0, y0), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(x1, y0));
        sink->AddLine(D2D1::Point2F(x1, y1));
        sink->AddLine(D2D1::Point2F(x0, y1));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        return path;
    }

    if (shape == DockShape::Floating || re <= 0.01f) {
        float x0 = body_left + inset;
        float y0 = body_top + inset;
        float x1 = std::max(x0, body_right - inset);
        float y1 = std::max(y0, body_bottom - inset);
        float r = std::min({ rb, (x1 - x0) * 0.5f, (y1 - y0) * 0.5f });

        sink->BeginFigure(D2D1::Point2F(x0 + r, y0), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(x1 - r, y0));
        add_arc(sink.get(), x1, y0 + r, r, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(x1, y1 - r));
        add_arc(sink.get(), x1 - r, y1, r, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(x0 + r, y1));
        add_arc(sink.get(), x0, y1 - r, r, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(x0, y0 + r));
        add_arc(sink.get(), x0 + r, y0, r, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        return path;
    }

    // Anchored with concave ears — 1:1 with notchGeometry.ts buildNotchPath
    if (pos == DockPosition::Bottom) {
        sink->BeginFigure(D2D1::Point2F(0.0f, body_bottom), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(m.total_w, body_bottom));
        add_arc(sink.get(), body_right, body_bottom - re, re, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_right, body_top + rb));
        add_arc(sink.get(), body_right - rb, body_top, rb, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left + rb, body_top));
        add_arc(sink.get(), body_left, body_top + rb, rb, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left, body_bottom - re));
        add_arc(sink.get(), 0.0f, body_bottom, re, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    } else if (pos == DockPosition::Top) {
        sink->BeginFigure(D2D1::Point2F(0.0f, body_top), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(m.total_w, body_top));
        add_arc(sink.get(), body_right, body_top + re, re, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_right, body_bottom - rb));
        add_arc(sink.get(), body_right - rb, body_bottom, rb, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left + rb, body_bottom));
        add_arc(sink.get(), body_left, body_bottom - rb, rb, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left, body_top + re));
        add_arc(sink.get(), 0.0f, body_top, re, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    } else if (pos == DockPosition::Left) {
        sink->BeginFigure(D2D1::Point2F(body_left, 0.0f), D2D1_FIGURE_BEGIN_FILLED);
        add_arc(sink.get(), body_left + re, body_top, re, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_right - rb, body_top));
        add_arc(sink.get(), body_right, body_top + rb, rb, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_right, body_bottom - rb));
        add_arc(sink.get(), body_right - rb, body_bottom, rb, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left + re, body_bottom));
        add_arc(sink.get(), body_left, m.total_h, re, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    } else {
        // Right
        sink->BeginFigure(D2D1::Point2F(body_right, 0.0f), D2D1_FIGURE_BEGIN_FILLED);
        add_arc(sink.get(), body_right - re, body_top, re, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left + rb, body_top));
        add_arc(sink.get(), body_left, body_top + rb, rb, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left, body_bottom - rb));
        add_arc(sink.get(), body_left + rb, body_bottom, rb, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_right - re, body_bottom));
        add_arc(sink.get(), body_right, m.total_h, re, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    }

    sink->Close();
    return path;
}

winrt::com_ptr<ID2D1PathGeometry> build_dock_outline_geometry(
    ID2D1Factory* factory,
    float body_w,
    float body_h,
    float ear_radius,
    float corner_radius,
    DockShape shape,
    DockPosition pos,
    float dpr,
    float pop_headroom
) {
    if (shape != DockShape::Anchored) {
        return build_dock_fill_geometry(factory, body_w, body_h, 0.0f, corner_radius, shape, pos, dpr, 0.5f, pop_headroom);
    }

    winrt::com_ptr<ID2D1PathGeometry> path;
    if (!factory || body_w <= 0.0f || body_h <= 0.0f) return path;
    if (FAILED(factory->CreatePathGeometry(path.put()))) return nullptr;

    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(path->Open(sink.put()))) return nullptr;

    const auto m = compute_dock_surface_metrics(body_w, body_h, ear_radius, corner_radius, shape, pos, dpr, pop_headroom);
    const float w = snap_to_physical_pixel(std::max(0.0f, body_w), dpr);
    const float h = snap_to_physical_pixel(std::max(0.0f, body_h), dpr);
    const float re = m.re;
    const float rb = m.rb;
    const float body_left = m.body_left;
    const float body_top = m.body_top;
    const float body_right = snap_to_physical_pixel(body_left + w, dpr);
    const float body_bottom = snap_to_physical_pixel(body_top + h, dpr);

    // Open perimeter excluding bezel-flush edge so the outline merges cleanly into display edge
    if (pos == DockPosition::Bottom) {
        sink->BeginFigure(D2D1::Point2F(m.total_w, body_bottom), D2D1_FIGURE_BEGIN_HOLLOW);
        add_arc(sink.get(), body_right, body_bottom - re, re, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_right, body_top + rb));
        add_arc(sink.get(), body_right - rb, body_top + 0.5f, rb, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left + rb, body_top + 0.5f));
        add_arc(sink.get(), body_left, body_top + rb, rb, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left, body_bottom - re));
        add_arc(sink.get(), 0.0f, body_bottom, re, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
    } else if (pos == DockPosition::Top) {
        sink->BeginFigure(D2D1::Point2F(m.total_w, body_top), D2D1_FIGURE_BEGIN_HOLLOW);
        add_arc(sink.get(), body_right, body_top + re, re, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_right, body_bottom - rb));
        add_arc(sink.get(), body_right - rb, body_bottom - 0.5f, rb, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left + rb, body_bottom - 0.5f));
        add_arc(sink.get(), body_left, body_bottom - rb, rb, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left, body_top + re));
        add_arc(sink.get(), 0.0f, body_top, re, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
    } else if (pos == DockPosition::Left) {
        sink->BeginFigure(D2D1::Point2F(body_left, 0.0f), D2D1_FIGURE_BEGIN_HOLLOW);
        add_arc(sink.get(), body_left + re, body_top, re, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_right - rb, body_top));
        add_arc(sink.get(), body_right - 0.5f, body_top + rb, rb, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_right - 0.5f, body_bottom - rb));
        add_arc(sink.get(), body_right - rb, body_bottom, rb, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left + re, body_bottom));
        add_arc(sink.get(), body_left, m.total_h, re, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
    } else {
        sink->BeginFigure(D2D1::Point2F(body_right, 0.0f), D2D1_FIGURE_BEGIN_HOLLOW);
        add_arc(sink.get(), body_right - re, body_top, re, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left + rb, body_top));
        add_arc(sink.get(), body_left + 0.5f, body_top + rb, rb, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_left + 0.5f, body_bottom - rb));
        add_arc(sink.get(), body_left + rb, body_bottom, rb, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE);
        sink->AddLine(D2D1::Point2F(body_right - re, body_bottom));
        add_arc(sink.get(), body_right, m.total_h, re, D2D1_SWEEP_DIRECTION_CLOCKWISE);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
    }

    sink->Close();
    return path;
}

winrt::Windows::UI::Composition::CompositionPath make_composition_path_from_d2d(
    ID2D1Geometry* d2d_geometry
) {
    if (!d2d_geometry) return nullptr;
    auto wrapper = winrt::make<D2DGeometrySource2D>(d2d_geometry);
    return winrt::Windows::UI::Composition::CompositionPath(wrapper);
}

} // namespace gili
