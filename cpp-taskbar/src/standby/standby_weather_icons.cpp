#include "standby/standby_render_common.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

constexpr float kPi = 3.14159265358979323846f;

D2D1_COLOR_F rgba(uint32_t hex, float a) {
    float r = static_cast<float>((hex >> 16) & 0xFF) / 255.0f;
    float g = static_cast<float>((hex >> 8) & 0xFF) / 255.0f;
    float b = static_cast<float>(hex & 0xFF) / 255.0f;
    return D2D1::ColorF(r, g, b, std::clamp(a, 0.0f, 1.0f));
}

winrt::com_ptr<ID2D1StrokeStyle> create_round_stroke(ID2D1Factory* factory) {
    winrt::com_ptr<ID2D1StrokeStyle> style;
    if (!factory) return style;
    D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
        D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_SOLID, 0.0f
    );
    factory->CreateStrokeStyle(props, nullptr, 0, style.put());
    return style;
}

winrt::com_ptr<ID2D1LinearGradientBrush> make_vgrad(
    ID2D1DeviceContext* dc,
    float y0,
    float y1,
    D2D1_COLOR_F top_col,
    D2D1_COLOR_F mid_col,
    D2D1_COLOR_F bot_col
) {
    D2D1_GRADIENT_STOP stops[3] = {
        { 0.0f, top_col },
        { 0.55f, mid_col },
        { 1.0f, bot_col },
    };
    winrt::com_ptr<ID2D1GradientStopCollection> coll;
    if (FAILED(dc->CreateGradientStopCollection(stops, 3, coll.put())) || !coll) return nullptr;
    winrt::com_ptr<ID2D1LinearGradientBrush> br;
    dc->CreateLinearGradientBrush(
        D2D1::LinearGradientBrushProperties(D2D1::Point2F(0.0f, y0), D2D1::Point2F(0.0f, y1)),
        coll.get(),
        br.put()
    );
    return br;
}

winrt::com_ptr<ID2D1RadialGradientBrush> make_rgrad(
    ID2D1DeviceContext* dc,
    float cx,
    float cy,
    float ox,
    float oy,
    float r,
    D2D1_COLOR_F c0,
    D2D1_COLOR_F c1,
    D2D1_COLOR_F c2
) {
    D2D1_GRADIENT_STOP stops[3] = {
        { 0.0f, c0 },
        { 0.58f, c1 },
        { 1.0f, c2 },
    };
    winrt::com_ptr<ID2D1GradientStopCollection> coll;
    if (FAILED(dc->CreateGradientStopCollection(stops, 3, coll.put())) || !coll) return nullptr;
    winrt::com_ptr<ID2D1RadialGradientBrush> br;
    dc->CreateRadialGradientBrush(
        D2D1::RadialGradientBrushProperties(D2D1::Point2F(cx, cy), D2D1::Point2F(ox, oy), r, r),
        coll.get(),
        br.put()
    );
    return br;
}

bool union_into(ID2D1Factory* factory, winrt::com_ptr<ID2D1PathGeometry>& accum, ID2D1Geometry* next) {
    if (!factory || !next) return false;
    winrt::com_ptr<ID2D1PathGeometry> out;
    if (FAILED(factory->CreatePathGeometry(out.put())) || !out) return false;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(out->Open(sink.put())) || !sink) return false;
    HRESULT hr = accum->CombineWithGeometry(next, D2D1_COMBINE_MODE_UNION, nullptr, sink.get());
    sink->Close();
    if (FAILED(hr)) return false;
    accum = std::move(out);
    return true;
}

// Builds a single unified SF Symbols-proportioned cloud silhouette (aspect ~1.60:1)
// with zero internal overlap seams so vertical shading renders like iOS Apple Weather.
winrt::com_ptr<ID2D1PathGeometry> build_ios_cloud_geometry(ID2D1Factory* factory, float ox, float base_y, float u) {
    if (!factory || u <= 0.5f) return nullptr;

    winrt::com_ptr<ID2D1EllipseGeometry> g_left, g_dome, g_shoulder, g_right;
    winrt::com_ptr<ID2D1RectangleGeometry> g_base;

    factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(ox - 0.42f * u, base_y - 0.28f * u), 0.28f * u, 0.28f * u), g_left.put());
    factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(ox - 0.05f * u, base_y - 0.46f * u), 0.41f * u, 0.41f * u), g_dome.put());
    factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(ox + 0.25f * u, base_y - 0.35f * u), 0.27f * u, 0.27f * u), g_shoulder.put());
    factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(ox + 0.44f * u, base_y - 0.25f * u), 0.25f * u, 0.25f * u), g_right.put());
    factory->CreateRectangleGeometry(D2D1::RectF(ox - 0.42f * u, base_y - 0.48f * u, ox + 0.44f * u, base_y), g_base.put());
    if (!g_left || !g_dome || !g_shoulder || !g_right || !g_base) return nullptr;

    winrt::com_ptr<ID2D1PathGeometry> cloud;
    if (FAILED(factory->CreatePathGeometry(cloud.put())) || !cloud) return nullptr;
    {
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (FAILED(cloud->Open(sink.put())) || !sink) return nullptr;
        HRESULT hr = g_left->CombineWithGeometry(g_dome.get(), D2D1_COMBINE_MODE_UNION, nullptr, sink.get());
        sink->Close();
        if (FAILED(hr)) return nullptr;
    }
    if (!union_into(factory, cloud, g_shoulder.get())) return nullptr;
    if (!union_into(factory, cloud, g_right.get())) return nullptr;
    if (!union_into(factory, cloud, g_base.get())) return nullptr;
    return cloud;
}

winrt::com_ptr<ID2D1PathGeometry> build_ios_crescent_geometry(ID2D1Factory* factory, float cx, float cy, float r) {
    if (!factory || r <= 0.5f) return nullptr;
    winrt::com_ptr<ID2D1EllipseGeometry> outer, cut;
    factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), outer.put());
    factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.42f, cy - r * 0.28f), r * 0.84f, r * 0.84f), cut.put());
    if (!outer || !cut) return nullptr;

    winrt::com_ptr<ID2D1PathGeometry> crescent;
    if (FAILED(factory->CreatePathGeometry(crescent.put())) || !crescent) return nullptr;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(crescent->Open(sink.put())) || !sink) return nullptr;
    HRESULT hr = outer->CombineWithGeometry(cut.get(), D2D1_COMBINE_MODE_EXCLUDE, nullptr, sink.get());
    sink->Close();
    return SUCCEEDED(hr) ? crescent : nullptr;
}

void draw_ios_sun(ID2D1DeviceContext* dc, ID2D1Factory* factory, float cx, float cy, float r, bool with_rays, bool monochrome, D2D1_COLOR_F tint, float a) {
    // Soft atmospheric halo around sun
    if (!monochrome && r >= 8.0f) {
        if (auto halo = make_rgrad(dc, cx, cy, 0.0f, 0.0f, r * 1.55f,
            rgba(0xFFCC00, 0.26f * a), rgba(0xFF9F0A, 0.10f * a), rgba(0xFF9F0A, 0.0f))) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 1.55f, r * 1.55f), halo.get());
        }
    }

    if (with_rays && r >= 8.5f) {
        auto round_style = create_round_stroke(factory);
        D2D1_COLOR_F ray_col = monochrome ? sb_with_alpha(tint, 0.90f) : rgba(0xFFD026, 0.95f * a);
        winrt::com_ptr<ID2D1SolidColorBrush> br_ray;
        if (SUCCEEDED(dc->CreateSolidColorBrush(ray_col, br_ray.put())) && br_ray) {
            float rw = std::max(1.8f, r * 0.22f);
            float r0 = r * 1.28f;
            float r1 = r * 1.66f;
            for (int i = 0; i < 8; ++i) {
                float ang = static_cast<float>(i) * (kPi * 0.25f);
                float cs = std::cos(ang);
                float sn = std::sin(ang);
                dc->DrawLine(
                    D2D1::Point2F(cx + cs * r0, cy + sn * r0),
                    D2D1::Point2F(cx + cs * r1, cy + sn * r1),
                    br_ray.get(), rw, round_style.get()
                );
            }
        }
    }

    if (monochrome) {
        if (auto br = make_rgrad(dc, cx, cy, -r * 0.22f, -r * 0.24f, r * 1.15f,
            sb_with_alpha(tint, 1.0f), sb_with_alpha(tint, 0.88f), sb_with_alpha(tint, 0.72f))) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br.get());
        }
    } else {
        if (auto br = make_rgrad(dc, cx, cy, -r * 0.24f, -r * 0.26f, r * 1.18f,
            rgba(0xFFF5A8, a), rgba(0xFFD426, a), rgba(0xFF9500, a))) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br.get());
        }
    }
}

void draw_ios_moon(ID2D1DeviceContext* dc, ID2D1Factory* factory, float cx, float cy, float r, bool with_stars, bool monochrome, D2D1_COLOR_F tint, float a) {
    auto crescent = build_ios_crescent_geometry(factory, cx, cy, r);
    if (!crescent) return;

    if (!monochrome && r >= 8.0f) {
        if (auto halo = make_rgrad(dc, cx - r * 0.1f, cy + r * 0.05f, 0.0f, 0.0f, r * 1.45f,
            rgba(0x9EC2FF, 0.18f * a), rgba(0x7EA4F0, 0.07f * a), rgba(0x7EA4F0, 0.0f))) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - r * 0.1f, cy + r * 0.05f), r * 1.45f, r * 1.45f), halo.get());
        }
    }

    if (monochrome) {
        if (auto br = make_vgrad(dc, cy - r, cy + r, sb_with_alpha(tint, 0.98f), sb_with_alpha(tint, 0.82f), sb_with_alpha(tint, 0.66f))) {
            dc->FillGeometry(crescent.get(), br.get());
        }
    } else {
        if (auto br = make_vgrad(dc, cy - r, cy + r, rgba(0xFFF4C8, a), rgba(0xE6CF8A, a), rgba(0xC2A75A, a))) {
            dc->FillGeometry(crescent.get(), br.get());
        }
    }

    if (with_stars && r >= 7.0f) {
        D2D1_COLOR_F star_col = monochrome ? sb_with_alpha(tint, 0.72f) : rgba(0xFFF4D0, 0.86f * a);
        sb_fill_circle(dc, cx + r * 0.44f, cy - r * 0.34f, std::max(1.2f, r * 0.115f), star_col);
        sb_fill_circle(dc, cx + r * 0.68f, cy - r * 0.02f, std::max(0.9f, r * 0.075f), sb_with_alpha(star_col, 0.75f));
    }
}

void fill_ios_cloud(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    float ox,
    float base_y,
    float u,
    bool storm_tint,
    bool back_layer,
    bool monochrome,
    D2D1_COLOR_F tint,
    float a
) {
    auto cloud = build_ios_cloud_geometry(factory, ox, base_y, u);
    if (!cloud) return;

    float top_y = base_y - 0.88f * u;

    // Subtle soft separation shadow under foreground cloud when overlapping sun/back-cloud
    if (!back_layer && u >= 12.0f) {
        D2D1_MATRIX_3X2_F saved{};
        dc->GetTransform(&saved);
        dc->SetTransform(D2D1::Matrix3x2F::Translation(0.0f, std::max(1.0f, u * 0.055f)) * saved);
        winrt::com_ptr<ID2D1SolidColorBrush> br_sh;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.22f * a), br_sh.put())) && br_sh) {
            dc->FillGeometry(cloud.get(), br_sh.get());
        }
        dc->SetTransform(saved);
    }

    winrt::com_ptr<ID2D1LinearGradientBrush> fill;
    if (monochrome) {
        auto tone = [&](float k) {
            return D2D1::ColorF(tint.r * k, tint.g * k, tint.b * k, a);
        };
        if (back_layer) {
            fill = make_vgrad(dc, top_y, base_y, tone(0.58f), tone(0.46f), tone(0.36f));
        } else {
            fill = make_vgrad(dc, top_y, base_y, tone(0.84f), tone(0.70f), tone(0.54f));
        }
    } else if (back_layer) {
        fill = make_vgrad(dc, top_y, base_y,
            rgba(0xB9C7DA, 0.92f * a),
            rgba(0x98AAC2, 0.92f * a),
            rgba(0x7B8FA9, 0.92f * a));
    } else if (storm_tint) {
        fill = make_vgrad(dc, top_y, base_y,
            rgba(0xE8EFF7, a),
            rgba(0xC3D1E2, a),
            rgba(0x98ABBF, a));
    } else {
        fill = make_vgrad(dc, top_y, base_y,
            rgba(0xFFFFFF, a),
            rgba(0xEAEFF6, a),
            rgba(0xC6D4E5, a));
    }
    if (fill) {
        dc->FillGeometry(cloud.get(), fill.get());
    }

    // Gentle 3D top dome sheen on non-tiny foreground clouds
    if (!back_layer && !monochrome && u >= 14.0f) {
        if (auto sheen = make_rgrad(dc, ox - 0.10f * u, base_y - 0.58f * u, 0.0f, 0.0f, 0.42f * u,
            rgba(0xFFFFFF, 0.36f * a), rgba(0xFFFFFF, 0.12f * a), rgba(0xFFFFFF, 0.0f))) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ox - 0.10f * u, base_y - 0.58f * u), 0.34f * u, 0.28f * u), sheen.get());
        }
    }
}

void draw_ios_rain_drops(ID2D1DeviceContext* dc, ID2D1Factory* factory, float ox, float base_y, float u, bool monochrome, D2D1_COLOR_F tint, float a) {
    auto round_style = create_round_stroke(factory);
    float sw = std::max(1.7f, u * 0.115f);
    float drop_len = u * 0.30f;
    float slant_x = u * 0.095f;

    struct DropSpec { float dx; float dy; };
    const DropSpec drops[3] = {
        { -0.34f, 0.15f },
        {  0.00f, 0.24f },
        {  0.34f, 0.15f },
    };
    for (const auto& d : drops) {
        float x0 = ox + d.dx * u;
        float y0 = base_y + d.dy * u;
        float x1 = x0 - slant_x;
        float y1 = y0 + drop_len;
        winrt::com_ptr<ID2D1LinearGradientBrush> br = monochrome
            ? make_vgrad(dc, y0, y1, sb_with_alpha(tint, 0.90f), sb_with_alpha(tint, 0.78f), sb_with_alpha(tint, 0.60f))
            : make_vgrad(dc, y0, y1, rgba(0x64D2FF, a), rgba(0x32ADE6, a), rgba(0x0A84FF, a));
        if (br) {
            dc->DrawLine(D2D1::Point2F(x0, y0), D2D1::Point2F(x1, y1), br.get(), sw, round_style.get());
        }
    }
}

void draw_ios_snow_flakes(ID2D1DeviceContext* dc, float ox, float base_y, float u, bool monochrome, D2D1_COLOR_F tint, float a) {
    D2D1_COLOR_F c1 = monochrome ? sb_with_alpha(tint, 0.90f) : rgba(0xE8F6FF, 0.96f * a);
    D2D1_COLOR_F c2 = monochrome ? sb_with_alpha(tint, 0.68f) : rgba(0xA6DCFF, 0.88f * a);
    float r_big = std::max(1.4f, u * 0.085f);
    float r_sm = std::max(1.1f, u * 0.065f);
    sb_fill_circle(dc, ox - 0.32f * u, base_y + 0.20f * u, r_big, c1);
    sb_fill_circle(dc, ox + 0.00f * u, base_y + 0.30f * u, r_big, c1);
    sb_fill_circle(dc, ox + 0.32f * u, base_y + 0.20f * u, r_big, c1);
    sb_fill_circle(dc, ox - 0.16f * u, base_y + 0.44f * u, r_sm, c2);
    sb_fill_circle(dc, ox + 0.18f * u, base_y + 0.44f * u, r_sm, c2);
}

void draw_ios_lightning_bolt(ID2D1DeviceContext* dc, ID2D1Factory* factory, float ox, float base_y, float u, bool monochrome, D2D1_COLOR_F tint, float a) {
    if (!factory) return;
    winrt::com_ptr<ID2D1PathGeometry> bolt;
    if (FAILED(factory->CreatePathGeometry(bolt.put())) || !bolt) return;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(bolt->Open(sink.put())) || !sink) return;

    const D2D1_POINT_2F pts[6] = {
        D2D1::Point2F(ox + 0.06f * u, base_y - 0.10f * u),
        D2D1::Point2F(ox - 0.20f * u, base_y + 0.24f * u),
        D2D1::Point2F(ox - 0.02f * u, base_y + 0.24f * u),
        D2D1::Point2F(ox - 0.14f * u, base_y + 0.56f * u),
        D2D1::Point2F(ox + 0.22f * u, base_y + 0.16f * u),
        D2D1::Point2F(ox + 0.03f * u, base_y + 0.16f * u),
    };
    sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLines(&pts[1], 5);
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();

    winrt::com_ptr<ID2D1LinearGradientBrush> br = monochrome
        ? make_vgrad(dc, base_y - 0.10f * u, base_y + 0.56f * u, sb_with_alpha(tint, 1.0f), sb_with_alpha(tint, 0.88f), sb_with_alpha(tint, 0.72f))
        : make_vgrad(dc, base_y - 0.10f * u, base_y + 0.56f * u, rgba(0xFFF05A, a), rgba(0xFFD426, a), rgba(0xFF9F0A, a));
    if (br) {
        dc->FillGeometry(bolt.get(), br.get());
    }
}

void draw_ios_fog_bars(ID2D1DeviceContext* dc, float ox, float base_y, float u, bool monochrome, D2D1_COLOR_F tint, float a) {
    float bar_h = std::max(1.8f, u * 0.10f);
    D2D1_COLOR_F c1 = monochrome ? sb_with_alpha(tint, 0.72f) : rgba(0xCBD7E6, 0.86f * a);
    D2D1_COLOR_F c2 = monochrome ? sb_with_alpha(tint, 0.52f) : rgba(0xAEBFD4, 0.68f * a);
    sb_fill_round_rect(dc, D2D1::RectF(ox - 0.54f * u, base_y + 0.16f * u, ox + 0.52f * u, base_y + 0.16f * u + bar_h), bar_h * 0.5f, c1);
    sb_fill_round_rect(dc, D2D1::RectF(ox - 0.38f * u, base_y + 0.36f * u, ox + 0.44f * u, base_y + 0.36f * u + bar_h), bar_h * 0.5f, c2);
}

} // namespace

void sb_draw_weather_icon(
    ID2D1DeviceContext* dc,
    int wmo_code,
    bool is_night_hour,
    float cx,
    float cy,
    float size,
    D2D1_COLOR_F color,
    bool monochrome
) {
    if (!dc || color.a <= 0.002f || size <= 2.0f) return;
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;

    const float a = std::clamp(color.a, 0.0f, 1.0f);
    const float s = size * 0.5f;

    // 1. Clear sky (WMO 0)
    if (wmo_code == 0) {
        if (is_night_hour) {
            draw_ios_moon(dc, factory.get(), cx - s * 0.04f, cy, s * 0.66f, size >= 22.0f, monochrome, color, a);
        } else {
            draw_ios_sun(dc, factory.get(), cx, cy, s * 0.46f, size >= 22.0f, monochrome, color, a);
        }
        return;
    }

    // 2. Mainly clear / Partly cloudy (WMO 1-2): golden sun or crescent moon peeking upper-right behind pearl-white iOS cloud
    if (wmo_code == 1 || wmo_code == 2) {
        float u = s * 1.02f;
        float cloud_ox = cx - s * 0.12f;
        float cloud_base = cy + s * 0.56f;
        if (is_night_hour) {
            draw_ios_moon(dc, factory.get(), cx + s * 0.36f, cy - s * 0.24f, s * 0.40f, false, monochrome, color, a);
        } else {
            draw_ios_sun(dc, factory.get(), cx + s * 0.34f, cy - s * 0.22f, s * 0.39f, false, monochrome, color, a);
        }
        fill_ios_cloud(dc, factory.get(), cloud_ox, cloud_base, u, is_night_hour, false, monochrome, color, a);
        return;
    }

    // 3. Overcast (WMO 3): layered two-tone Apple clouds
    if (wmo_code == 3) {
        float u = s * 1.00f;
        fill_ios_cloud(dc, factory.get(), cx + s * 0.20f, cy + s * 0.24f, u * 0.76f, false, true, monochrome, color, a);
        fill_ios_cloud(dc, factory.get(), cx - s * 0.08f, cy + s * 0.50f, u, false, false, monochrome, color, a);
        return;
    }

    // 4. Fog (WMO 45, 48)
    if (wmo_code == 45 || wmo_code == 48) {
        float u = s * 0.96f;
        float cloud_base = cy + s * 0.22f;
        fill_ios_cloud(dc, factory.get(), cx, cloud_base, u, false, false, monochrome, color, a);
        draw_ios_fog_bars(dc, cx, cloud_base, u, monochrome, color, a);
        return;
    }

    // 5. Thunderstorm (WMO 95-99)
    if (wmo_code >= 95) {
        float u = s * 0.98f;
        float cloud_base = cy + s * 0.22f;
        fill_ios_cloud(dc, factory.get(), cx, cloud_base, u, true, false, monochrome, color, a);
        draw_ios_lightning_bolt(dc, factory.get(), cx, cloud_base, u, monochrome, color, a);
        return;
    }

    // 6. Snow (WMO 71-77, 85-86)
    const bool is_snow = (wmo_code >= 71 && wmo_code <= 77) || wmo_code == 85 || wmo_code == 86;
    if (is_snow) {
        float u = s * 0.98f;
        float cloud_base = cy + s * 0.22f;
        fill_ios_cloud(dc, factory.get(), cx, cloud_base, u, false, false, monochrome, color, a);
        draw_ios_snow_flakes(dc, cx, cloud_base, u, monochrome, color, a);
        return;
    }

    // 7. Drizzle / Rain / Showers (WMO 51-67, 80-82, or any other precipitation code)
    float u = s * 0.98f;
    float cloud_base = cy + s * 0.22f;
    fill_ios_cloud(dc, factory.get(), cx, cloud_base, u, true, false, monochrome, color, a);
    draw_ios_rain_drops(dc, factory.get(), cx, cloud_base, u, monochrome, color, a);
}

void sb_draw_battery_icon(
    ID2D1DeviceContext* dc,
    int percent,
    bool charging,
    float cx,
    float cy,
    float width,
    D2D1_COLOR_F tint,
    bool monochrome
) {
    if (!dc || tint.a <= 0.002f || width <= 6.0f) return;
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;

    const float a = std::clamp(tint.a, 0.0f, 1.0f);
    const int pct = std::clamp(percent, 0, 100);
    const float body_w = width * 0.87f;
    const float body_h = width * 0.48f;
    const float x0 = cx - width * 0.50f;
    const float y0 = cy - body_h * 0.50f;
    const float x1 = x0 + body_w;
    const float y1 = y0 + body_h;
    const float body_rad = body_h * 0.28f;
    const float border_w = std::max(1.15f, body_h * 0.105f);

    D2D1_COLOR_F shell_bg = monochrome
        ? D2D1::ColorF(tint.r * 0.22f, tint.g * 0.22f, tint.b * 0.22f, 0.65f * a)
        : rgba(0xFFFFFF, 0.13f * a);
    D2D1_COLOR_F shell_bd = monochrome
        ? D2D1::ColorF(tint.r, tint.g, tint.b, 0.54f * a)
        : rgba(0xFFFFFF, 0.48f * a);

    // Subtle capsule interior + crisp outer rim
    sb_fill_round_rect(dc, D2D1::RectF(x0, y0, x1, y1), body_rad, shell_bg);
    sb_stroke_round_rect(dc, D2D1::RectF(x0 + border_w * 0.5f, y0 + border_w * 0.5f, x1 - border_w * 0.5f, y1 - border_w * 0.5f),
        std::max(1.5f, body_rad - border_w * 0.35f), shell_bd, border_w);

    // Detached positive terminal nub on the right (iOS D-cap)
    const float cap_gap = std::max(1.1f, width * 0.048f);
    const float cap_w = std::max(1.7f, width * 0.078f);
    const float cap_h = body_h * 0.36f;
    sb_fill_round_rect(
        dc,
        D2D1::RectF(x1 + cap_gap, cy - cap_h * 0.5f, x1 + cap_gap + cap_w, cy + cap_h * 0.5f),
        cap_w * 0.55f,
        shell_bd
    );

    // Proportional inner fill bar
    if (pct > 0) {
        const float inset = std::max(1.85f, body_h * 0.165f);
        const float ix0 = x0 + inset;
        const float iy0 = y0 + inset;
        const float iy1 = y1 - inset;
        const float inner_w = std::max(1.0f, body_w - inset * 2.0f);
        const float inner_h = std::max(1.0f, body_h - inset * 2.0f);
        const float frac = static_cast<float>(pct) / 100.0f;
        const float fill_w = std::clamp(inner_w * frac, std::min(inner_w, inner_h * 0.45f), inner_w);
        const float fill_rad = std::max(1.2f, inner_h * 0.24f);

        D2D1_COLOR_F fill_col{};
        if (monochrome) {
            fill_col = D2D1::ColorF(tint.r * 0.92f, tint.g * 0.92f, tint.b * 0.92f, a);
        } else if (charging) {
            fill_col = rgba(0x30D158, a);
        } else if (pct <= 20) {
            fill_col = rgba(0xFF453A, a);
        } else {
            fill_col = rgba(0xF5F5F7, a);
        }
        sb_fill_round_rect(dc, D2D1::RectF(ix0, iy0, ix0 + fill_w, iy1), fill_rad, fill_col);
    }

    // Crisp iOS filled lightning bolt overlay when charging (with subtle dark knockout halo)
    if (charging) {
        const float bx = (x0 + x1) * 0.5f;
        const float bh = body_h * 0.96f;
        const float bw = bh * 0.58f;
        winrt::com_ptr<ID2D1PathGeometry> bolt;
        if (SUCCEEDED(factory->CreatePathGeometry(bolt.put())) && bolt) {
            winrt::com_ptr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(bolt->Open(sink.put())) && sink) {
                const D2D1_POINT_2F pts[6] = {
                    D2D1::Point2F(bx + bw * 0.16f, cy - bh * 0.50f),
                    D2D1::Point2F(bx - bw * 0.48f, cy + bh * 0.06f),
                    D2D1::Point2F(bx - bw * 0.04f, cy + bh * 0.06f),
                    D2D1::Point2F(bx - bw * 0.18f, cy + bh * 0.50f),
                    D2D1::Point2F(bx + bw * 0.48f, cy - bh * 0.08f),
                    D2D1::Point2F(bx + bw * 0.05f, cy - bh * 0.08f),
                };
                sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_FILLED);
                sink->AddLines(&pts[1], 5);
                sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                sink->Close();

                auto round_style = create_round_stroke(factory.get());
                D2D1_COLOR_F ko_col = monochrome
                    ? D2D1::ColorF(0x12 / 255.0f, 0x06 / 255.0f, 0x07 / 255.0f, 0.92f * a)
                    : D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.84f * a);
                winrt::com_ptr<ID2D1SolidColorBrush> br_ko, br_fg;
                if (SUCCEEDED(dc->CreateSolidColorBrush(ko_col, br_ko.put())) && br_ko) {
                    dc->DrawGeometry(bolt.get(), br_ko.get(), std::max(1.6f, bh * 0.17f), round_style.get());
                }
                D2D1_COLOR_F fg_col = monochrome
                    ? D2D1::ColorF(1.0f, 0.62f, 0.58f, a)
                    : rgba(0xFFFFFF, a);
                if (SUCCEEDED(dc->CreateSolidColorBrush(fg_col, br_fg.put())) && br_fg) {
                    dc->FillGeometry(bolt.get(), br_fg.get());
                }
            }
        }
    }
}

} // namespace gili
