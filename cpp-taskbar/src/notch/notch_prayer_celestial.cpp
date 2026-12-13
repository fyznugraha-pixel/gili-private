#include "notch/notch_prayer_celestial.h"

#include <algorithm>
#include <cmath>
#include <winrt/base.h>

namespace gili {

CelestialPalette celestial_palette_for_prayer(int pidx, bool is_light, float alpha) {
    if (pidx == 4) {
        return {
            is_light ? D2D1::ColorF(0.231f, 0.510f, 0.965f, alpha) : D2D1::ColorF(0.973f, 0.980f, 0.996f, alpha),
            is_light ? D2D1::ColorF(0.118f, 0.251f, 0.686f, alpha) : D2D1::ColorF(0.576f, 0.773f, 0.992f, alpha),
            is_light ? D2D1::ColorF(0.145f, 0.388f, 0.922f, alpha) : D2D1::ColorF(0.576f, 0.773f, 0.992f, alpha),
            is_light ? D2D1::ColorF(0.145f, 0.388f, 0.922f, alpha) : D2D1::ColorF(0.376f, 0.647f, 0.980f, alpha),
            true
        };
    }
    if (pidx == 3) {
        return {
            is_light ? D2D1::ColorF(0.996f, 0.843f, 0.667f, alpha) : D2D1::ColorF(1.0f, 0.969f, 0.929f, alpha),
            is_light ? D2D1::ColorF(0.761f, 0.255f, 0.047f, alpha) : D2D1::ColorF(0.976f, 0.451f, 0.086f, alpha),
            is_light ? D2D1::ColorF(0.761f, 0.255f, 0.047f, alpha) : D2D1::ColorF(0.984f, 0.573f, 0.235f, alpha),
            is_light ? D2D1::ColorF(0.918f, 0.345f, 0.047f, alpha) : D2D1::ColorF(0.976f, 0.451f, 0.086f, alpha),
            false
        };
    }
    if (pidx == 0) {
        return {
            is_light ? D2D1::ColorF(0.996f, 0.953f, 0.780f, alpha) : D2D1::ColorF(1.0f, 0.984f, 0.922f, alpha),
            is_light ? D2D1::ColorF(0.706f, 0.325f, 0.035f, alpha) : D2D1::ColorF(0.984f, 0.749f, 0.141f, alpha),
            is_light ? D2D1::ColorF(0.706f, 0.325f, 0.035f, alpha) : D2D1::ColorF(0.984f, 0.749f, 0.141f, alpha),
            is_light ? D2D1::ColorF(0.851f, 0.467f, 0.024f, alpha) : D2D1::ColorF(0.961f, 0.620f, 0.043f, alpha),
            false
        };
    }
    return {
        is_light ? D2D1::ColorF(0.996f, 0.953f, 0.780f, alpha) : D2D1::ColorF(1.0f, 0.984f, 0.922f, alpha),
        is_light ? D2D1::ColorF(0.706f, 0.325f, 0.035f, alpha) : D2D1::ColorF(0.961f, 0.620f, 0.043f, alpha),
        is_light ? D2D1::ColorF(0.706f, 0.325f, 0.035f, alpha) : D2D1::ColorF(0.984f, 0.749f, 0.141f, alpha),
        is_light ? D2D1::ColorF(0.851f, 0.467f, 0.024f, alpha) : D2D1::ColorF(0.961f, 0.620f, 0.043f, alpha),
        false
    };
}

D2D1_POINT_2F celestial_eval_qbezier(D2D1_POINT_2F p0, D2D1_POINT_2F p1, D2D1_POINT_2F p2, float t) {
    float u = 1.0f - t;
    return D2D1::Point2F(
        u * u * p0.x + 2.0f * u * t * p1.x + t * t * p2.x,
        u * u * p0.y + 2.0f * u * t * p1.y + t * t * p2.y
    );
}

D2D1_POINT_2F celestial_lerp_pt(D2D1_POINT_2F a, D2D1_POINT_2F b, float t) {
    return D2D1::Point2F(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
}

void draw_celestial_body_orb(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    D2D1_POINT_2F pos,
    float radius,
    float ray_angle_rad,
    const CelestialPalette& pal,
    bool is_light,
    float alpha,
    bool draw_rays
) {
    if (!dc) return;
    D2D1_COLOR_F g0 = pal.glow; g0.a = (is_light ? 0.24f : 0.38f) * alpha;
    D2D1_COLOR_F g1 = pal.glow; g1.a = (is_light ? 0.08f : 0.14f) * alpha;
    D2D1_COLOR_F g2 = pal.glow; g2.a = 0.0f;
    D2D1_GRADIENT_STOP bstops[3] = { { 0.0f, g0 }, { 0.48f, g1 }, { 1.0f, g2 } };
    winrt::com_ptr<ID2D1GradientStopCollection> bgsc;
    winrt::com_ptr<ID2D1RadialGradientBrush> bgrad;
    float halo_r = radius * 3.1f;
    if (SUCCEEDED(dc->CreateGradientStopCollection(bstops, 3, bgsc.put())) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(pos, D2D1::Point2F(0, 0), halo_r, halo_r),
            bgsc.get(), bgrad.put()))) {
        dc->FillEllipse(D2D1::Ellipse(pos, halo_r, halo_r), bgrad.get());
    }

    if (pal.is_moon && factory) {
        winrt::com_ptr<ID2D1EllipseGeometry> outer_g, cut_g;
        winrt::com_ptr<ID2D1PathGeometry> cres_g;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(factory->CreateEllipseGeometry(D2D1::Ellipse(pos, radius * 1.08f, radius * 1.08f), outer_g.put())) &&
            SUCCEEDED(factory->CreateEllipseGeometry(
                D2D1::Ellipse(D2D1::Point2F(pos.x + radius * 0.42f, pos.y - radius * 0.30f), radius * 0.90f, radius * 0.90f),
                cut_g.put())) &&
            SUCCEEDED(factory->CreatePathGeometry(cres_g.put())) &&
            SUCCEEDED(cres_g->Open(sink.put())) &&
            SUCCEEDED(outer_g->CombineWithGeometry(cut_g.get(), D2D1_COMBINE_MODE_EXCLUDE, nullptr, sink.get())) &&
            SUCCEEDED(sink->Close())) {
            D2D1_GRADIENT_STOP mstops[2] = { { 0.0f, pal.core }, { 1.0f, pal.edge } };
            winrt::com_ptr<ID2D1GradientStopCollection> mgsc;
            winrt::com_ptr<ID2D1RadialGradientBrush> mgrad;
            if (SUCCEEDED(dc->CreateGradientStopCollection(mstops, 2, mgsc.put())) &&
                SUCCEEDED(dc->CreateRadialGradientBrush(
                    D2D1::RadialGradientBrushProperties(D2D1::Point2F(pos.x - radius * 0.3f, pos.y + radius * 0.2f), D2D1::Point2F(0, 0), radius * 1.4f, radius * 1.4f),
                    mgsc.get(), mgrad.put()))) {
                dc->FillGeometry(cres_g.get(), mgrad.get());
            }
        }
        return;
    }

    if (draw_rays && factory) {
        winrt::com_ptr<ID2D1StrokeStyle> rstyle;
        D2D1_STROKE_STYLE_PROPERTIES rprops = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND);
        factory->CreateStrokeStyle(rprops, nullptr, 0, rstyle.put());
        D2D1_COLOR_F rcol = pal.trail;
        rcol.a = (is_light ? 0.62f : 0.68f) * alpha;
        winrt::com_ptr<ID2D1SolidColorBrush> rbr;
        if (SUCCEEDED(dc->CreateSolidColorBrush(rcol, rbr.put())) && rbr) {
            float r_in = radius + 2.6f;
            float r_out = radius + 5.6f;
            for (int k = 0; k < 8; ++k) {
                float a = ray_angle_rad + static_cast<float>(k) * 0.78539816f;
                float ca = std::cos(a), sa = std::sin(a);
                dc->DrawLine(
                    D2D1::Point2F(pos.x + ca * r_in, pos.y + sa * r_in),
                    D2D1::Point2F(pos.x + ca * r_out, pos.y + sa * r_out),
                    rbr.get(), 1.2f, rstyle.get());
            }
        }
    }

    D2D1_GRADIENT_STOP sstops[2] = { { 0.0f, pal.core }, { 1.0f, pal.edge } };
    winrt::com_ptr<ID2D1GradientStopCollection> sgsc;
    winrt::com_ptr<ID2D1RadialGradientBrush> sgrad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(sstops, 2, sgsc.put())) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(
                D2D1::Point2F(pos.x - radius * 0.22f, pos.y - radius * 0.22f),
                D2D1::Point2F(0, 0), radius * 1.15f, radius * 1.15f),
            sgsc.get(), sgrad.put()))) {
        dc->FillEllipse(D2D1::Ellipse(pos, radius, radius), sgrad.get());
    }
}

namespace {

void draw_orbit_curve_layers(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    D2D1_POINT_2F p0,
    D2D1_POINT_2F p1,
    D2D1_POINT_2F p2,
    float rail_left,
    float rail_right,
    float horizon_y,
    float t,
    const CelestialPalette& pal,
    bool is_light,
    float alpha
) {
    D2D1_POINT_2F sun_pos = celestial_eval_qbezier(p0, p1, p2, t);

    // Delicate edge-fading horizon baseline + dawn/dusk endpoint ticks
    D2D1_GRADIENT_STOP hstops[3] = {
        { 0.0f, is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.0f) : D2D1::ColorF(1, 1, 1, 0.0f) },
        { 0.5f, is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha) },
        { 1.0f, is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.0f) : D2D1::ColorF(1, 1, 1, 0.0f) }
    };
    winrt::com_ptr<ID2D1GradientStopCollection> hgsc;
    winrt::com_ptr<ID2D1LinearGradientBrush> hgrad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(hstops, 3, hgsc.put())) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(rail_left, horizon_y), D2D1::Point2F(rail_right, horizon_y)),
            hgsc.get(), hgrad.put()))) {
        dc->DrawLine(D2D1::Point2F(rail_left, horizon_y), D2D1::Point2F(rail_right, horizon_y), hgrad.get(), 1.0f);
    }
    winrt::com_ptr<ID2D1SolidColorBrush> tick_br;
    D2D1_COLOR_F tick_col = is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.22f * alpha) : D2D1::ColorF(1, 1, 1, 0.22f * alpha);
    if (SUCCEEDED(dc->CreateSolidColorBrush(tick_col, tick_br.put())) && tick_br) {
        dc->FillEllipse(D2D1::Ellipse(p0, 2.0f, 2.0f), tick_br.get());
        dc->FillEllipse(D2D1::Ellipse(p2, 2.0f, 2.0f), tick_br.get());
    }

    // Future curved orbit path ahead of the sun (dashed astronomical arc)
    winrt::com_ptr<ID2D1PathGeometry> rem_geo;
    winrt::com_ptr<ID2D1GeometrySink> rem_sink;
    if (t < 0.99f && SUCCEEDED(factory->CreatePathGeometry(rem_geo.put())) && SUCCEEDED(rem_geo->Open(rem_sink.put()))) {
        D2D1_POINT_2F r1 = celestial_lerp_pt(p1, p2, t);
        rem_sink->BeginFigure(sun_pos, D2D1_FIGURE_BEGIN_HOLLOW);
        rem_sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(r1, p2));
        rem_sink->EndFigure(D2D1_FIGURE_END_OPEN);
        if (SUCCEEDED(rem_sink->Close())) {
            const float dashes[2] = { 2.5f, 4.5f };
            winrt::com_ptr<ID2D1StrokeStyle> dash_st;
            D2D1_STROKE_STYLE_PROPERTIES dp = D2D1::StrokeStyleProperties(
                D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f);
            factory->CreateStrokeStyle(dp, dashes, 2, dash_st.put());
            D2D1_COLOR_F rem_col = is_light
                ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.18f * alpha)
                : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.17f * alpha);
            winrt::com_ptr<ID2D1SolidColorBrush> rem_br;
            if (SUCCEEDED(dc->CreateSolidColorBrush(rem_col, rem_br.put())) && rem_br) {
                dc->DrawGeometry(rem_geo.get(), rem_br.get(), 1.25f, dash_st.get());
            }
        }
    }

    // Illuminated traversed curved orbit trail [0 .. t] via De Casteljau split
    winrt::com_ptr<ID2D1PathGeometry> tr_geo;
    winrt::com_ptr<ID2D1GeometrySink> tr_sink;
    if (t > 0.01f && SUCCEEDED(factory->CreatePathGeometry(tr_geo.put())) && SUCCEEDED(tr_geo->Open(tr_sink.put()))) {
        D2D1_POINT_2F q1 = celestial_lerp_pt(p0, p1, t);
        tr_sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
        tr_sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(q1, sun_pos));
        tr_sink->EndFigure(D2D1_FIGURE_END_OPEN);
        if (SUCCEEDED(tr_sink->Close())) {
            winrt::com_ptr<ID2D1StrokeStyle> round_st;
            D2D1_STROKE_STYLE_PROPERTIES rp = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND);
            factory->CreateStrokeStyle(rp, nullptr, 0, round_st.put());

            D2D1_COLOR_F tg0 = pal.trail; tg0.a = 0.0f;
            D2D1_COLOR_F tg1 = pal.trail; tg1.a = (is_light ? 0.18f : 0.28f) * alpha;
            D2D1_GRADIENT_STOP tgstops[2] = { { 0.0f, tg0 }, { 1.0f, tg1 } };
            winrt::com_ptr<ID2D1GradientStopCollection> tggsc;
            winrt::com_ptr<ID2D1LinearGradientBrush> tggrad;
            if (SUCCEEDED(dc->CreateGradientStopCollection(tgstops, 2, tggsc.put())) &&
                SUCCEEDED(dc->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(p0, sun_pos), tggsc.get(), tggrad.put()))) {
                dc->DrawGeometry(tr_geo.get(), tggrad.get(), 5.0f, round_st.get());
            }

            D2D1_COLOR_F tc0 = pal.trail; tc0.a = 0.08f * alpha;
            D2D1_COLOR_F tc1 = pal.trail; tc1.a = 0.96f * alpha;
            D2D1_GRADIENT_STOP tcstops[2] = { { 0.0f, tc0 }, { 1.0f, tc1 } };
            winrt::com_ptr<ID2D1GradientStopCollection> tcgsc;
            winrt::com_ptr<ID2D1LinearGradientBrush> tcgrad;
            if (SUCCEEDED(dc->CreateGradientStopCollection(tcstops, 2, tcgsc.put())) &&
                SUCCEEDED(dc->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(p0, sun_pos), tcgsc.get(), tcgrad.put()))) {
                dc->DrawGeometry(tr_geo.get(), tcgrad.get(), 1.9f, round_st.get());
            }
        }
    }
}

} // namespace

void draw_celestial_sky_orbit(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& body_rect,
    float rail_left,
    float rail_right,
    float horizon_y,
    float sun_t,
    int pidx,
    const NotchPrayerState& prayer,
    bool is_light,
    float alpha
) {
    if (!dc) return;
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;

    float t = std::clamp(sun_t, 0.02f, 0.98f);
    CelestialPalette pal = celestial_palette_for_prayer(pidx, is_light, alpha);

    D2D1_POINT_2F p0 = D2D1::Point2F(rail_left + 4.0f, horizon_y);
    D2D1_POINT_2F p2 = D2D1::Point2F(rail_right - 4.0f, horizon_y);
    D2D1_POINT_2F p1 = D2D1::Point2F((rail_left + rail_right) * 0.5f, body_rect.top - 10.0f);
    D2D1_POINT_2F sun_pos = celestial_eval_qbezier(p0, p1, p2, t);

    winrt::com_ptr<ID2D1RoundedRectangleGeometry> clip_geo;
    winrt::com_ptr<ID2D1Layer> layer;
    bool layer_pushed = false;
    if (SUCCEEDED(factory->CreateRoundedRectangleGeometry(D2D1::RoundedRect(body_rect, 26.0f, 26.0f), clip_geo.put())) &&
        SUCCEEDED(dc->CreateLayer(layer.put()))) {
        dc->PushLayer(D2D1::LayerParameters(body_rect, clip_geo.get()), layer.get());
        layer_pushed = true;
    }

    D2D1_COLOR_F a0 = pal.glow; a0.a = (is_light ? 0.16f : 0.22f) * alpha;
    D2D1_COLOR_F a1 = pal.glow; a1.a = (is_light ? 0.05f : 0.06f) * alpha;
    D2D1_COLOR_F a2 = pal.glow; a2.a = 0.0f;
    D2D1_GRADIENT_STOP astops[3] = { { 0.0f, a0 }, { 0.52f, a1 }, { 1.0f, a2 } };
    winrt::com_ptr<ID2D1GradientStopCollection> agsc;
    winrt::com_ptr<ID2D1RadialGradientBrush> agrad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(astops, 3, agsc.put())) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(sun_pos, D2D1::Point2F(0, 0), 145.0f, 62.0f),
            agsc.get(), agrad.put()))) {
        dc->FillEllipse(D2D1::Ellipse(sun_pos, 145.0f, 62.0f), agrad.get());
    }

    if (pal.is_moon) {
        D2D1_COLOR_F star_col = is_light
            ? D2D1::ColorF(0.145f, 0.388f, 0.922f, 0.30f * alpha)
            : D2D1::ColorF(0.886f, 0.910f, 0.941f, 0.45f * alpha);
        winrt::com_ptr<ID2D1SolidColorBrush> sbr;
        if (SUCCEEDED(dc->CreateSolidColorBrush(star_col, sbr.put())) && sbr) {
            const float sx[4] = { 0.16f, 0.34f, 0.57f, 0.90f };
            const float sy[4] = { 19.0f, 12.0f, 15.0f, 24.0f };
            const float sr[4] = { 1.0f, 1.3f, 0.95f, 1.1f };
            for (int k = 0; k < 4; ++k) {
                float px = rail_left + (rail_right - rail_left) * sx[k];
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(px, body_rect.top + sy[k]), sr[k], sr[k]), sbr.get());
            }
        }
    }

    if (layer_pushed) {
        dc->PopLayer();
    }

    draw_orbit_curve_layers(dc, factory.get(), p0, p1, p2, rail_left, rail_right, horizon_y, t, pal, is_light, alpha);

    static constexpr float kNodeT[5] = { 0.14f, 0.34f, 0.50f, 0.72f, 0.86f };
    for (int i = 0; i < 5; ++i) {
        if (std::abs(kNodeT[i] - t) < 0.055f) continue;
        D2D1_POINT_2F np = celestial_eval_qbezier(p0, p1, p2, kNodeT[i]);
        bool passed = (kNodeT[i] < t) || prayer.completed[static_cast<size_t>(i)];
        D2D1_COLOR_F ncol = passed
            ? D2D1::ColorF(pal.trail.r, pal.trail.g, pal.trail.b, 0.72f * alpha)
            : (is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.24f * alpha) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.24f * alpha));
        winrt::com_ptr<ID2D1SolidColorBrush> nbr;
        if (SUCCEEDED(dc->CreateSolidColorBrush(ncol, nbr.put())) && nbr) {
            dc->FillEllipse(D2D1::Ellipse(np, passed ? 2.4f : 1.9f, passed ? 2.4f : 1.9f), nbr.get());
        }
    }

    draw_celestial_body_orb(dc, factory.get(), sun_pos, 6.2f, t * 1.6f, pal, is_light, alpha, true);
}

void draw_celestial_horizon_bar(
    ID2D1DeviceContext* dc,
    float rail_left,
    float rail_right,
    float apex_y,
    float horizon_y,
    float sun_t,
    int sky_pidx,
    const float milestone_ts[5],
    const std::array<bool, 5>& completed,
    bool is_light,
    float alpha
) {
    if (!dc) return;
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;

    float t = std::clamp(sun_t, 0.02f, 0.98f);
    CelestialPalette pal = celestial_palette_for_prayer(sky_pidx, is_light, alpha);

    // Quadratic Bezier control point so apex at t=0.5 hits apex_y exactly: 0.5*horizon_y + 0.5*p1.y = apex_y
    float p1_y = 2.0f * apex_y - horizon_y;
    D2D1_POINT_2F p0 = D2D1::Point2F(rail_left + 4.0f, horizon_y);
    D2D1_POINT_2F p2 = D2D1::Point2F(rail_right - 4.0f, horizon_y);
    D2D1_POINT_2F p1 = D2D1::Point2F((rail_left + rail_right) * 0.5f, p1_y);
    D2D1_POINT_2F sun_pos = celestial_eval_qbezier(p0, p1, p2, t);

    draw_orbit_curve_layers(dc, factory.get(), p0, p1, p2, rail_left, rail_right, horizon_y, t, pal, is_light, alpha);

    D2D1_COLOR_F accent = is_light
        ? D2D1::ColorF(0.016f, 0.471f, 0.341f, alpha)
        : D2D1::ColorF(0.290f, 0.871f, 0.502f, alpha);
    winrt::com_ptr<ID2D1SolidColorBrush> done_br, pass_br, up_br, mask_br;
    dc->CreateSolidColorBrush(accent, done_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(pal.trail.r, pal.trail.g, pal.trail.b, 0.78f * alpha), pass_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.28f * alpha) : D2D1::ColorF(1, 1, 1, 0.26f * alpha), up_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.96f, 0.97f, 0.98f, alpha) : D2D1::ColorF(0.04f, 0.04f, 0.05f, alpha), mask_br.put());

    for (int i = 0; i < 5; ++i) {
        float mt = std::clamp(milestone_ts[i], 0.01f, 0.99f);
        if (std::abs(mt - t) < 0.038f) continue;
        D2D1_POINT_2F mp = celestial_eval_qbezier(p0, p1, p2, mt);
        if (completed[static_cast<size_t>(i)]) {
            if (mask_br) dc->FillEllipse(D2D1::Ellipse(mp, 4.4f, 4.4f), mask_br.get());
            if (done_br) dc->FillEllipse(D2D1::Ellipse(mp, 3.0f, 3.0f), done_br.get());
        } else if (mt < t) {
            if (pass_br) dc->FillEllipse(D2D1::Ellipse(mp, 2.5f, 2.5f), pass_br.get());
        } else {
            if (mask_br) dc->FillEllipse(D2D1::Ellipse(mp, 3.6f, 3.6f), mask_br.get());
            if (up_br) dc->DrawEllipse(D2D1::Ellipse(mp, 2.8f, 2.8f), up_br.get(), 1.3f);
        }
    }

    draw_celestial_body_orb(dc, factory.get(), sun_pos, 5.2f, t * 1.6f, pal, is_light, alpha, true);
}

void draw_celestial_stage_orbit(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& stage_rect,
    float corner_radius,
    float sun_t,
    int sky_pidx,
    const float milestone_ts[5],
    const std::array<bool, 5>& completed,
    bool is_light,
    float alpha
) {
    if (!dc) return;
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;

    float t = std::clamp(sun_t, 0.03f, 0.97f);
    CelestialPalette pal = celestial_palette_for_prayer(sky_pidx, is_light, alpha);

    float rail_left = stage_rect.left + 18.0f;
    float rail_right = stage_rect.right - 18.0f;
    float horizon_y = stage_rect.top + 25.0f;
    float apex_y = stage_rect.top + 11.5f;
    float p1_y = 2.0f * apex_y - horizon_y;

    D2D1_POINT_2F p0 = D2D1::Point2F(rail_left + 4.0f, horizon_y);
    D2D1_POINT_2F p2 = D2D1::Point2F(rail_right - 4.0f, horizon_y);
    D2D1_POINT_2F p1 = D2D1::Point2F((rail_left + rail_right) * 0.5f, p1_y);
    D2D1_POINT_2F orb_pos = celestial_eval_qbezier(p0, p1, p2, t);

    // Clipped atmospheric sky glow + subtle pinpoint night stars inside the rounded stage card
    winrt::com_ptr<ID2D1RoundedRectangleGeometry> clip_geo;
    winrt::com_ptr<ID2D1Layer> layer;
    bool layer_pushed = false;
    if (SUCCEEDED(factory->CreateRoundedRectangleGeometry(D2D1::RoundedRect(stage_rect, corner_radius, corner_radius), clip_geo.put())) &&
        SUCCEEDED(dc->CreateLayer(layer.put()))) {
        dc->PushLayer(D2D1::LayerParameters(stage_rect, clip_geo.get()), layer.get());
        layer_pushed = true;
    }

    // Soft top atmospheric gradient wash + orb-centered radial sky aura
    D2D1_COLOR_F wash_top = pal.glow; wash_top.a = (is_light ? 0.09f : 0.11f) * alpha;
    D2D1_COLOR_F wash_bot = pal.glow; wash_bot.a = 0.0f;
    D2D1_GRADIENT_STOP wstops[2] = { { 0.0f, wash_top }, { 1.0f, wash_bot } };
    winrt::com_ptr<ID2D1GradientStopCollection> wgsc;
    winrt::com_ptr<ID2D1LinearGradientBrush> wgrad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(wstops, 2, wgsc.put())) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(stage_rect.left, stage_rect.top), D2D1::Point2F(stage_rect.left, stage_rect.bottom)),
            wgsc.get(), wgrad.put()))) {
        dc->FillRectangle(stage_rect, wgrad.get());
    }

    D2D1_COLOR_F a0 = pal.glow; a0.a = (is_light ? 0.17f : 0.24f) * alpha;
    D2D1_COLOR_F a1 = pal.glow; a1.a = (is_light ? 0.05f : 0.07f) * alpha;
    D2D1_COLOR_F a2 = pal.glow; a2.a = 0.0f;
    D2D1_GRADIENT_STOP astops[3] = { { 0.0f, a0 }, { 0.52f, a1 }, { 1.0f, a2 } };
    winrt::com_ptr<ID2D1GradientStopCollection> agsc;
    winrt::com_ptr<ID2D1RadialGradientBrush> agrad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(astops, 3, agsc.put())) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(orb_pos, D2D1::Point2F(0, 0), 175.0f, 68.0f),
            agsc.get(), agrad.put()))) {
        dc->FillEllipse(D2D1::Ellipse(orb_pos, 175.0f, 68.0f), agrad.get());
    }

    if (pal.is_moon) {
        D2D1_COLOR_F star_col = is_light
            ? D2D1::ColorF(0.145f, 0.388f, 0.922f, 0.28f * alpha)
            : D2D1::ColorF(0.886f, 0.910f, 0.941f, 0.44f * alpha);
        winrt::com_ptr<ID2D1SolidColorBrush> sbr;
        if (SUCCEEDED(dc->CreateSolidColorBrush(star_col, sbr.put())) && sbr) {
            const float sx[5] = { 0.13f, 0.27f, 0.43f, 0.64f, 0.84f };
            const float sy[5] = { 12.0f, 9.0f, 14.0f, 9.5f, 13.0f };
            const float sr[5] = { 0.95f, 1.2f, 0.85f, 1.15f, 1.0f };
            for (int k = 0; k < 5; ++k) {
                float px = rail_left + (rail_right - rail_left) * sx[k];
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(px, stage_rect.top + sy[k]), sr[k], sr[k]), sbr.get());
            }
        }
    }

    if (layer_pushed) {
        dc->PopLayer();
    }

    // Sweeping orbit curve + dashed future arc + illuminated trail
    draw_orbit_curve_layers(dc, factory.get(), p0, p1, p2, rail_left, rail_right, horizon_y, t, pal, is_light, alpha);

    // 5 balanced prayer waypoints along the celestial arc
    D2D1_COLOR_F accent = is_light
        ? D2D1::ColorF(0.016f, 0.471f, 0.341f, alpha)
        : D2D1::ColorF(0.290f, 0.871f, 0.502f, alpha);
    winrt::com_ptr<ID2D1SolidColorBrush> done_br, pass_br, up_br, mask_br;
    dc->CreateSolidColorBrush(accent, done_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(pal.trail.r, pal.trail.g, pal.trail.b, 0.82f * alpha), pass_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.26f * alpha) : D2D1::ColorF(1, 1, 1, 0.24f * alpha), up_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.95f, 0.96f, 0.98f, alpha) : D2D1::ColorF(0.05f, 0.055f, 0.07f, alpha), mask_br.put());

    for (int i = 0; i < 5; ++i) {
        float mt = std::clamp(milestone_ts[i], 0.04f, 0.96f);
        if (std::abs(mt - t) < 0.042f) continue;
        D2D1_POINT_2F mp = celestial_eval_qbezier(p0, p1, p2, mt);
        if (completed[static_cast<size_t>(i)]) {
            if (mask_br) dc->FillEllipse(D2D1::Ellipse(mp, 4.0f, 4.0f), mask_br.get());
            if (done_br) dc->FillEllipse(D2D1::Ellipse(mp, 2.7f, 2.7f), done_br.get());
        } else if (mt < t) {
            if (pass_br) dc->FillEllipse(D2D1::Ellipse(mp, 2.3f, 2.3f), pass_br.get());
        } else {
            if (mask_br) dc->FillEllipse(D2D1::Ellipse(mp, 3.2f, 3.2f), mask_br.get());
            if (up_br) dc->DrawEllipse(D2D1::Ellipse(mp, 2.4f, 2.4f), up_br.get(), 1.25f);
        }
    }

    draw_celestial_body_orb(dc, factory.get(), orb_pos, 5.6f, t * 1.6f, pal, is_light, alpha, true);
}

} // namespace gili
