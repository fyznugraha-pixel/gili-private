#include "render/surface_glass.h"
#include "render/concave_ears.h"

#include <Windows.h>
#include <algorithm>
#include <cstdio>
#include <string>

namespace gili {

namespace {

D2D1_COLOR_F to_d2d(const ColorF& c) {
    return D2D1::ColorF(c.r, c.g, c.b, c.a);
}

D2D1_COLOR_F rgba(float r, float g, float b, float a) {
    return D2D1::ColorF(r, g, b, a);
}

} // namespace

void SurfaceGlassRenderer::shutdown() {
    grain_bitmap_ = nullptr;
    widgets_renderer_.shutdown();
}

void SurfaceGlassRenderer::ensure_grain_bitmap(ID2D1DeviceContext* dc) {
    if (grain_bitmap_ || !dc) return;
    auto pixels = generate_frosted_grain_bgra64();
    D2D1_BITMAP_PROPERTIES props = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f,
        96.0f
    );
    dc->CreateBitmap(D2D1::SizeU(64, 64), pixels.data(), 64 * 4, props, grain_bitmap_.put());
}

void SurfaceGlassRenderer::render_dock_surface(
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
    bool optical_shader_active
) {
    if (!dc || !d2d_factory || body_w <= 0.0f || body_h <= 0.0f) return;

    const float pop_headroom = compute_dock_pop_headroom(cfg);
    const auto metrics = compute_dock_surface_metrics(
        body_w, body_h, ear_radius, cfg.corner_radius, cfg.shape, cfg.position, dpr, pop_headroom
    );
    auto fill_geom = build_dock_fill_geometry(
        d2d_factory, body_w, body_h, ear_radius, cfg.corner_radius, cfg.shape, cfg.position, dpr, 0.0f, pop_headroom
    );
    if (!fill_geom) return;

    const float surf_w = metrics.total_w;
    const float surf_h = metrics.total_h;
    const float body_l = metrics.body_left;
    const float body_t = metrics.body_top;
    const float body_r = body_l + body_w;
    const float body_b = body_t + body_h;
    const bool is_bottom = (cfg.position == DockPosition::Bottom);
    const bool use_light_optics = pal.is_custom_light;

    // 1. Background fill: 1:1 parity with frostedGlass.ts computeCalibratedGlassPalette
    if (!pal.is_translucent) {
        winrt::com_ptr<ID2D1SolidColorBrush> solid;
        dc->CreateSolidColorBrush(to_d2d(pal.bg_stop0), solid.put());
        if (solid) dc->FillGeometry(fill_geom.get(), solid.get());
    } else if (optical_shader_active) {
        // Opt-in HLSL Liquid Glass shader owns the glass body
    } else {
        D2D1_GRADIENT_STOP stops[3] = {
            { 0.0f, to_d2d(pal.bg_stop0) },
            { 0.45f, to_d2d(pal.bg_stop1) },
            { 1.0f, to_d2d(pal.bg_stop2) },
        };
        winrt::com_ptr<ID2D1GradientStopCollection> stop_col;
        dc->CreateGradientStopCollection(stops, 3, stop_col.put());
        winrt::com_ptr<ID2D1LinearGradientBrush> bg_brush;
        if (stop_col) {
            dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(body_l, body_t), D2D1::Point2F(body_l, body_b)),
                stop_col.get(),
                bg_brush.put()
            );
        }
        if (bg_brush) dc->FillGeometry(fill_geom.get(), bg_brush.get());
    }

    // 2. Optical glass layers matching FrostedGlassOverlay.tsx 1:1 (clipped strictly to dock geometry)
    if (pal.is_translucent && !optical_shader_active) {
        winrt::com_ptr<ID2D1Layer> clip_layer;
        dc->CreateLayer(nullptr, clip_layer.put());
        D2D1_LAYER_PARAMETERS layer_params = D2D1::LayerParameters(
            D2D1::RectF(0.0f, 0.0f, surf_w, surf_h),
            fill_geom.get()
        );
        dc->PushLayer(layer_params, clip_layer.get());

        // 2a. Optical diffusion + 64x64 frosted grain ("buram kasar") matching FrostedGlassOverlay.tsx
        if (pal.effective_blur > 0.0f) {
            D2D1_GRADIENT_STOP diff_stops[2] = {
                { 0.0f, to_d2d(pal.diff_top) },
                { 1.0f, to_d2d(pal.diff_bottom) },
            };
            winrt::com_ptr<ID2D1GradientStopCollection> diff_col;
            dc->CreateGradientStopCollection(diff_stops, 2, diff_col.put());
            winrt::com_ptr<ID2D1LinearGradientBrush> diff_brush;
            if (diff_col) {
                dc->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(body_l, body_t), D2D1::Point2F(body_l, body_b)),
                    diff_col.get(),
                    diff_brush.put()
                );
            }
            if (diff_brush) dc->FillRectangle(D2D1::RectF(0.0f, 0.0f, surf_w, surf_h), diff_brush.get());

            ensure_grain_bitmap(dc);
            if (grain_bitmap_) {
                winrt::com_ptr<ID2D1BitmapBrush> grain_brush;
                D2D1_BITMAP_BRUSH_PROPERTIES bprops = D2D1::BitmapBrushProperties(
                    D2D1_EXTEND_MODE_WRAP,
                    D2D1_EXTEND_MODE_WRAP,
                    D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR
                );
                D2D1_BRUSH_PROPERTIES op_props = D2D1::BrushProperties(pal.grain_opacity);
                dc->CreateBitmapBrush(grain_bitmap_.get(), bprops, op_props, grain_brush.put());
                if (grain_brush) {
                    dc->FillRectangle(D2D1::RectF(0.0f, 0.0f, surf_w, surf_h), grain_brush.get());
                }
            }
        }

        // 2c. Radial specular lustre
        {
            D2D1_GRADIENT_STOP spec_stops[3] = {
                { 0.0f, rgba(1.0f, 1.0f, 1.0f, 0.14f) },
                { 0.35f, rgba(1.0f, 1.0f, 1.0f, 0.03f) },
                { 1.0f, rgba(1.0f, 1.0f, 1.0f, 0.0f) },
            };
            winrt::com_ptr<ID2D1GradientStopCollection> col;
            dc->CreateGradientStopCollection(spec_stops, 3, col.put());
            winrt::com_ptr<ID2D1RadialGradientBrush> brush;
            if (col) {
                dc->CreateRadialGradientBrush(
                    D2D1::RadialGradientBrushProperties(
                        D2D1::Point2F(body_l + body_w * 0.5f, is_bottom ? body_t : body_b),
                        D2D1::Point2F(0.0f, 0.0f),
                        body_w * 0.85f,
                        body_h * 0.85f
                    ),
                    col.get(),
                    brush.put()
                );
            }
            if (brush) dc->FillRectangle(D2D1::RectF(0.0f, 0.0f, surf_w, surf_h), brush.get());
        }

        // 2d. Corner reflection glint
        {
            D2D1_GRADIENT_STOP refl_stops[3] = {
                { 0.0f, rgba(1.0f, 1.0f, 1.0f, 0.14f * pal.reflection_opacity) },
                { 0.50f, rgba(1.0f, 1.0f, 1.0f, 0.03f * pal.reflection_opacity) },
                { 1.0f, rgba(1.0f, 1.0f, 1.0f, 0.0f) },
            };
            winrt::com_ptr<ID2D1GradientStopCollection> col;
            dc->CreateGradientStopCollection(refl_stops, 3, col.put());
            winrt::com_ptr<ID2D1RadialGradientBrush> brush;
            if (col) {
                dc->CreateRadialGradientBrush(
                    D2D1::RadialGradientBrushProperties(
                        D2D1::Point2F(body_l + body_w * 0.96f, body_t + body_h * (is_bottom ? 0.08f : 0.92f)),
                        D2D1::Point2F(0.0f, 0.0f),
                        body_w * 0.32f,
                        body_h * 0.32f
                    ),
                    col.get(),
                    brush.put()
                );
            }
            if (brush) dc->FillRectangle(D2D1::RectF(0.0f, 0.0f, surf_w, surf_h), brush.get());
        }

        // 2e. Crisp 1px optical rim glint (Floating & Anchored only; keep Full-Width top edge seamless)
        if (cfg.shape != DockShape::FullWidth) {
            const float rim = pal.rim_opacity;
            D2D1_GRADIENT_STOP rim_stops[5] = {
                { 0.0f, rgba(1.0f, 1.0f, 1.0f, 0.0f) },
                { 0.25f, rgba(1.0f, 1.0f, 1.0f, 0.20f * rim) },
                { 0.50f, rgba(1.0f, 1.0f, 1.0f, 0.40f * rim) },
                { 0.75f, rgba(1.0f, 1.0f, 1.0f, 0.20f * rim) },
                { 1.0f, rgba(1.0f, 1.0f, 1.0f, 0.0f) },
            };
            winrt::com_ptr<ID2D1GradientStopCollection> col;
            dc->CreateGradientStopCollection(rim_stops, 5, col.put());
            winrt::com_ptr<ID2D1LinearGradientBrush> rim_brush;
            if (col) {
                dc->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(0.0f, 0.0f), D2D1::Point2F(surf_w, 0.0f)),
                    col.get(),
                    rim_brush.put()
                );
            }
            if (rim_brush) {
                float y = is_bottom ? body_t : std::max(body_t, body_b - 1.0f);
                dc->FillRectangle(D2D1::RectF(0.0f, y, surf_w, y + 1.0f), rim_brush.get());
            }
        }

        dc->PopLayer();
    }

    // 3. 1px optical bevel border (Floating & Anchored only; Full-Width stays borderless without a white top hairline)
    if (cfg.shape != DockShape::FullWidth) {
        auto outline_geom = build_dock_outline_geometry(
            d2d_factory, body_w, body_h, ear_radius, cfg.corner_radius, cfg.shape, cfg.position, dpr, pop_headroom
        );
        if (outline_geom) {
            if (pal.is_translucent) {
                winrt::com_ptr<ID2D1GradientStopCollection> col;
                winrt::com_ptr<ID2D1LinearGradientBrush> bevel;
                if (optical_shader_active && cfg.shape == DockShape::Anchored && metrics.re > 0.5f && surf_w > 1.0f && !cfg.is_vertical()) {
                    // Split iOS corner catchlight hairline: bright near left/right shoulders, whisper-thin in center, 0 on concave ear tips
                    float ear_l = std::clamp((metrics.body_left + 4.0f) / surf_w, 0.02f, 0.36f);
                    float corner_l = std::clamp((metrics.body_left + 22.0f) / surf_w, ear_l + 0.01f, 0.42f);
                    float mid_l = std::clamp((metrics.body_left + body_w * 0.30f) / surf_w, corner_l + 0.01f, 0.48f);
                    float mid_r = std::clamp((metrics.body_left + body_w * 0.70f) / surf_w, 0.52f, 0.90f);
                    float corner_r = std::clamp((metrics.body_left + body_w - 22.0f) / surf_w, mid_r + 0.01f, 0.96f);
                    float ear_r = std::clamp((metrics.body_left + body_w - 4.0f) / surf_w, corner_r + 0.01f, 0.98f);
                    D2D1_COLOR_F hl0 = use_light_optics ? rgba(0.06f, 0.09f, 0.16f, 0.0f) : rgba(1.0f, 1.0f, 1.0f, 0.0f);
                    D2D1_COLOR_F hl_l = use_light_optics ? rgba(0.06f, 0.09f, 0.16f, 0.18f) : rgba(1.0f, 1.0f, 1.0f, 0.34f);
                    D2D1_COLOR_F hl_m = use_light_optics ? rgba(0.06f, 0.09f, 0.16f, 0.04f) : rgba(1.0f, 1.0f, 1.0f, 0.05f);
                    D2D1_COLOR_F hl_r = use_light_optics ? rgba(0.06f, 0.09f, 0.16f, 0.14f) : rgba(1.0f, 1.0f, 1.0f, 0.24f);
                    D2D1_GRADIENT_STOP s[8] = {
                        { 0.0f, hl0 },
                        { ear_l, hl0 },
                        { corner_l, hl_l },
                        { mid_l, hl_m },
                        { mid_r, hl_m },
                        { corner_r, hl_r },
                        { ear_r, hl0 },
                        { 1.0f, hl0 },
                    };
                    dc->CreateGradientStopCollection(s, 8, col.put());
                    if (col) {
                        dc->CreateLinearGradientBrush(
                            D2D1::LinearGradientBrushProperties(D2D1::Point2F(0.0f, 0.0f), D2D1::Point2F(surf_w, 0.0f)),
                            col.get(),
                            bevel.put()
                        );
                    }
                } else if (cfg.shape == DockShape::Anchored) {
                    // Exact NavbarDock.tsx:1451-1455 anchored concave ears stroke
                    winrt::com_ptr<ID2D1SolidColorBrush> ear_border;
                    D2D1_COLOR_F ecol = pal.is_light ? rgba(1.0f, 1.0f, 1.0f, 0.52f) : rgba(1.0f, 1.0f, 1.0f, 0.20f);
                    dc->CreateSolidColorBrush(ecol, ear_border.put());
                    if (ear_border) dc->DrawGeometry(outline_geom.get(), ear_border.get(), 1.0f);
                } else {
                    // Exact FrostedGlassOverlay.tsx:43-45 135deg bevel gradient for Floating dock
                    if (use_light_optics) {
                        D2D1_GRADIENT_STOP s[4] = {
                            { 0.0f, rgba(1.0f, 1.0f, 1.0f, 0.85f) },
                            { 0.35f, rgba(1.0f, 1.0f, 1.0f, 0.25f) },
                            { 0.70f, rgba(1.0f, 1.0f, 1.0f, 0.40f) },
                            { 1.0f, rgba(1.0f, 1.0f, 1.0f, 0.80f) },
                        };
                        dc->CreateGradientStopCollection(s, 4, col.put());
                    } else {
                        D2D1_GRADIENT_STOP s[5] = {
                            { 0.0f, rgba(1.0f, 1.0f, 1.0f, 0.38f) },
                            { 0.25f, rgba(1.0f, 1.0f, 1.0f, 0.16f) },
                            { 0.70f, rgba(1.0f, 1.0f, 1.0f, 0.08f) },
                            { 0.90f, rgba(1.0f, 1.0f, 1.0f, 0.18f) },
                            { 1.0f, rgba(1.0f, 1.0f, 1.0f, 0.38f) },
                        };
                        dc->CreateGradientStopCollection(s, 5, col.put());
                    }
                    if (col) {
                        dc->CreateLinearGradientBrush(
                            D2D1::LinearGradientBrushProperties(D2D1::Point2F(body_l, body_t), D2D1::Point2F(body_r, body_b)),
                            col.get(),
                            bevel.put()
                        );
                    }
                }
                if (bevel) dc->DrawGeometry(outline_geom.get(), bevel.get(), 1.0f);
            } else {
                winrt::com_ptr<ID2D1SolidColorBrush> solid_border;
                D2D1_COLOR_F bcol = pal.is_light ? rgba(0.0f, 0.0f, 0.0f, 0.10f) : rgba(1.0f, 1.0f, 1.0f, 0.08f);
                dc->CreateSolidColorBrush(bcol, solid_border.put());
                if (solid_border) dc->DrawGeometry(outline_geom.get(), solid_border.get(), 1.0f);
            }
        }
    }

    widgets_renderer_.render(
        dc,
        dwrite_factory,
        cfg,
        pal,
        metrics,
        layout,
        apps,
        telemetry,
        interaction
    );
}

} // namespace gili
