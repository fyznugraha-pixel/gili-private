#include "widgets/start_icon_glyphs.h"
#include "core/glass_math.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

D2D1_COLOR_F srgba(float r, float g, float b, float a) {
    return D2D1::ColorF(r, g, b, a);
}

D2D1_COLOR_F resolve_accent_color(const std::string& hex, float alpha = 1.0f) {
    auto c = parse_hex_color(hex);
    if (c) return D2D1::ColorF(c->r, c->g, c->b, alpha);
    return D2D1::ColorF(56.0f / 255.0f, 189.0f / 255.0f, 248.0f / 255.0f, alpha);
}

D2D1_MATRIX_3X2_F make_start_transform(const RectF& r, float scale, float ox, float oy) {
    float cx = r.x + r.width * 0.5f;
    float cy = r.y + r.height * 0.5f;
    return D2D1::Matrix3x2F::Scale(scale, scale, D2D1::Point2F(cx, cy))
         * D2D1::Matrix3x2F::Translation(ox, oy);
}

winrt::com_ptr<ID2D1LinearGradientBrush> make_linear_grad(
    ID2D1DeviceContext* dc,
    D2D1_POINT_2F p0,
    D2D1_POINT_2F p1,
    const D2D1_GRADIENT_STOP* stops,
    UINT32 count
) {
    winrt::com_ptr<ID2D1GradientStopCollection> gsc;
    winrt::com_ptr<ID2D1LinearGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(stops, count, gsc.put())) && gsc) {
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(p0, p1), gsc.get(), br.put());
    }
    return br;
}

winrt::com_ptr<ID2D1RadialGradientBrush> make_radial_grad(
    ID2D1DeviceContext* dc,
    D2D1_POINT_2F center,
    float rx,
    float ry,
    const D2D1_GRADIENT_STOP* stops,
    UINT32 count
) {
    winrt::com_ptr<ID2D1GradientStopCollection> gsc;
    winrt::com_ptr<ID2D1RadialGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(stops, count, gsc.put())) && gsc) {
        dc->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(center, D2D1::Point2F(0.0f, 0.0f), rx, ry),
            gsc.get(),
            br.put()
        );
    }
    return br;
}

void fill_polygon(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    const D2D1_POINT_2F* pts,
    size_t count,
    ID2D1Brush* fill_br
) {
    if (!dc || !factory || !pts || count < 3 || !fill_br) return;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
    sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_FILLED);
    for (size_t i = 1; i < count; ++i) {
        sink->AddLine(pts[i]);
    }
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    dc->FillGeometry(geo.get(), fill_br);
}

void fill_wave_pane(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    D2D1_POINT_2F tl,
    D2D1_POINT_2F top_ctrl,
    D2D1_POINT_2F tr,
    D2D1_POINT_2F br,
    D2D1_POINT_2F bot_ctrl,
    D2D1_POINT_2F bl,
    D2D1_COLOR_F col
) {
    if (!dc || !factory) return;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    winrt::com_ptr<ID2D1SolidColorBrush> brush;
    if (FAILED(factory->CreatePathGeometry(geo.put())) ||
        FAILED(geo->Open(sink.put())) ||
        FAILED(dc->CreateSolidColorBrush(col, brush.put())) || !brush) {
        return;
    }
    sink->BeginFigure(tl, D2D1_FIGURE_BEGIN_FILLED);
    sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(top_ctrl, tr));
    sink->AddLine(br);
    sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(bot_ctrl, bl));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    dc->FillGeometry(geo.get(), brush.get());
}

} // namespace

void draw_start_icon_glyph(
    ID2D1DeviceContext* dc,
    const RectF& r,
    float icon_px,
    const std::string& accent_hex,
    ID2D1Brush* accent,
    ID2D1Brush* ink,
    ID2D1Brush* muted_ink,
    StartIconStyle icon_style,
    bool hovered,
    bool pressed,
    DockPosition pos,
    bool is_light,
    ID2D1StrokeStyle* /*round_stroke*/
) {
    if (!dc) return;

    const float scale = pressed ? 0.95f : (hovered ? 1.07f : 1.0f);
    const float oy = hovered ? (pos == DockPosition::Bottom ? -2.0f : (pos == DockPosition::Top ? 2.0f : 0.0f)) : 0.0f;
    const float ox = hovered ? (pos == DockPosition::Left ? 2.0f : (pos == DockPosition::Right ? -2.0f : 0.0f)) : 0.0f;

    D2D1_MATRIX_3X2_F prev;
    dc->GetTransform(&prev);
    dc->SetTransform(make_start_transform(r, scale, ox, oy) * prev);

    const float cx = r.x + r.width * 0.5f;
    const float cy = r.y + r.height * 0.5f;
    const float slot_min = std::min(r.width, r.height);
    const float max_glyph = std::max(16.0f, slot_min - 8.0f);
    const float glyph_sz = std::clamp(icon_px * 0.78f, 16.0f, max_glyph);
    const float u = glyph_sz / 17.0f;
    const float s24 = glyph_sz / 20.0f;
    auto pt24 = [&](float x, float y) -> D2D1_POINT_2F {
        return D2D1::Point2F(cx + (x - 12.0f) * s24, cy + (y - 12.0f) * s24);
    };
    auto rect24 = [&](float x, float y, float w, float h) -> D2D1_RECT_F {
        return D2D1::RectF(
            cx + (x - 12.0f) * s24,
            cy + (y - 12.0f) * s24,
            cx + (x + w - 12.0f) * s24,
            cy + (y + h - 12.0f) * s24
        );
    };

    const D2D1_COLOR_F acc_col = resolve_accent_color(accent_hex, 1.0f);
    const D2D1_COLOR_F ink_tint = is_light ? srgba(0.06f, 0.09f, 0.16f, 1.0f) : srgba(0.97f, 0.98f, 1.0f, 1.0f);

    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());

    switch (icon_style) {
        case StartIconStyle::Monochrome: {
            float sq = 7.7f * u;
            float half_g = 0.75f * u;
            float rad = std::clamp(1.6f * u, 1.4f, 3.2f);
            ID2D1Brush* hi = ink ? ink : accent;
            ID2D1Brush* lo = muted_ink ? muted_ink : hi;
            if (hi && lo) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - sq - half_g, cy - sq - half_g, cx - half_g, cy - half_g), rad, rad), hi);
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + half_g, cy - sq - half_g, cx + sq + half_g, cy - half_g), rad, rad), lo);
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - sq - half_g, cy + half_g, cx - half_g, cy + sq + half_g), rad, rad), lo);
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + half_g, cy + half_g, cx + sq + half_g, cy + sq + half_g), rad, rad), hi);
            }
            break;
        }

        case StartIconStyle::Classic: {
            winrt::com_ptr<ID2D1SolidColorBrush> b1, b2, b3;
            dc->CreateSolidColorBrush(srgba(125.0f / 255.0f, 211.0f / 255.0f, 252.0f / 255.0f, 0.96f), b1.put());
            dc->CreateSolidColorBrush(srgba(56.0f / 255.0f, 189.0f / 255.0f, 248.0f / 255.0f, 0.90f), b2.put());
            dc->CreateSolidColorBrush(srgba(14.0f / 255.0f, 165.0f / 255.0f, 233.0f / 255.0f, 0.88f), b3.put());
            float x0 = cx - 8.2f * u, x1 = cx - 0.8f * u, x2 = cx + 0.6f * u, x3 = cx + 8.4f * u;
            D2D1_POINT_2F q0[4] = { { x0, cy - 5.9f * u }, { x1, cy - 7.1f * u }, { x1, cy - 0.65f * u }, { x0, cy - 0.65f * u } };
            D2D1_POINT_2F q1[4] = { { x2, cy - 7.3f * u }, { x3, cy - 8.5f * u }, { x3, cy - 0.65f * u }, { x2, cy - 0.65f * u } };
            D2D1_POINT_2F q2[4] = { { x0, cy + 0.65f * u }, { x1, cy + 0.65f * u }, { x1, cy + 7.1f * u }, { x0, cy + 5.9f * u } };
            D2D1_POINT_2F q3[4] = { { x2, cy + 0.65f * u }, { x3, cy + 0.65f * u }, { x3, cy + 8.5f * u }, { x2, cy + 7.3f * u } };
            fill_polygon(dc, factory.get(), q0, 4, b1.get());
            fill_polygon(dc, factory.get(), q1, 4, b2.get());
            fill_polygon(dc, factory.get(), q2, 4, b2.get());
            fill_polygon(dc, factory.get(), q3, 4, b3.get());
            break;
        }

        case StartIconStyle::Win7Orb: {
            float rad = 9.6f * s24;
            D2D1_GRADIENT_STOP bg_stops[3] = {
                { 0.0f, srgba(56.0f / 255.0f, 189.0f / 255.0f, 248.0f / 255.0f, 1.0f) },
                { 0.48f, srgba(7.0f / 255.0f, 89.0f / 255.0f, 133.0f / 255.0f, 1.0f) },
                { 1.0f, srgba(11.0f / 255.0f, 21.0f / 255.0f, 38.0f / 255.0f, 1.0f) },
            };
            auto bg_br = make_radial_grad(dc, pt24(12.0f, 19.2f), 14.4f * s24, 14.4f * s24, bg_stops, 3);
            if (bg_br) {
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), bg_br.get());
            }

            D2D1_GRADIENT_STOP gloss_stops[2] = {
                { 0.0f, srgba(1.0f, 1.0f, 1.0f, 0.60f) },
                { 1.0f, srgba(1.0f, 1.0f, 1.0f, 0.04f) },
            };
            auto gloss_br = make_linear_grad(dc, pt24(12.0f, 3.8f), pt24(12.0f, 11.0f), gloss_stops, 2);
            if (gloss_br) {
                dc->FillEllipse(D2D1::Ellipse(pt24(12.0f, 7.4f), 6.6f * s24, 3.6f * s24), gloss_br.get());
            }

            fill_wave_pane(dc, factory.get(), pt24(7.2f, 8.2f), pt24(9.3f, 7.3f), pt24(11.4f, 8.2f), pt24(11.1f, 11.5f), pt24(9.2f, 10.7f), pt24(7.0f, 11.5f), srgba(242.0f / 255.0f, 80.0f / 255.0f, 34.0f / 255.0f, 1.0f));
            fill_wave_pane(dc, factory.get(), pt24(12.5f, 8.5f), pt24(14.7f, 9.4f), pt24(16.9f, 8.5f), pt24(16.6f, 11.8f), pt24(14.6f, 12.6f), pt24(12.3f, 11.8f), srgba(127.0f / 255.0f, 186.0f / 255.0f, 0.0f, 1.0f));
            fill_wave_pane(dc, factory.get(), pt24(6.9f, 12.5f), pt24(9.0f, 11.6f), pt24(11.1f, 12.5f), pt24(10.8f, 15.8f), pt24(8.8f, 15.0f), pt24(6.7f, 15.8f), srgba(0.0f, 164.0f / 255.0f, 239.0f / 255.0f, 1.0f));
            fill_wave_pane(dc, factory.get(), pt24(12.2f, 12.8f), pt24(14.4f, 13.7f), pt24(16.6f, 12.8f), pt24(16.3f, 16.1f), pt24(14.2f, 16.9f), pt24(12.0f, 16.1f), srgba(1.0f, 185.0f / 255.0f, 0.0f, 1.0f));

            winrt::com_ptr<ID2D1SolidColorBrush> rim_br;
            if (SUCCEEDED(dc->CreateSolidColorBrush(srgba(125.0f / 255.0f, 211.0f / 255.0f, 252.0f / 255.0f, 0.58f), rim_br.put())) && rim_br) {
                dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), rim_br.get(), std::clamp(1.15f * s24, 1.0f, 2.0f));
            }
            break;
        }

        case StartIconStyle::WinRetro: {
            fill_wave_pane(dc, factory.get(), pt24(3.2f, 5.4f), pt24(7.2f, 3.8f), pt24(11.2f, 5.4f), pt24(10.4f, 11.3f), pt24(6.8f, 9.9f), pt24(2.8f, 11.3f), srgba(242.0f / 255.0f, 80.0f / 255.0f, 34.0f / 255.0f, 1.0f));
            fill_wave_pane(dc, factory.get(), pt24(12.9f, 5.9f), pt24(16.9f, 7.5f), pt24(21.0f, 5.9f), pt24(20.2f, 11.8f), pt24(16.5f, 13.2f), pt24(12.2f, 11.8f), srgba(127.0f / 255.0f, 186.0f / 255.0f, 0.0f, 1.0f));
            fill_wave_pane(dc, factory.get(), pt24(2.6f, 12.8f), pt24(6.6f, 11.2f), pt24(10.6f, 12.8f), pt24(9.8f, 18.7f), pt24(6.2f, 17.3f), pt24(2.2f, 18.7f), srgba(0.0f, 164.0f / 255.0f, 239.0f / 255.0f, 1.0f));
            fill_wave_pane(dc, factory.get(), pt24(12.2f, 13.3f), pt24(16.2f, 14.9f), pt24(20.4f, 13.3f), pt24(19.6f, 19.2f), pt24(15.9f, 20.6f), pt24(11.5f, 19.2f), srgba(1.0f, 185.0f / 255.0f, 0.0f, 1.0f));
            break;
        }

        case StartIconStyle::WinAccent: {
            float rad = std::clamp(1.8f * s24, 1.4f, 3.2f);
            D2D1_COLOR_F lifted = srgba(
                std::min(1.0f, acc_col.r + (1.0f - acc_col.r) * 0.28f),
                std::min(1.0f, acc_col.g + (1.0f - acc_col.g) * 0.28f),
                std::min(1.0f, acc_col.b + (1.0f - acc_col.b) * 0.28f),
                1.0f
            );
            winrt::com_ptr<ID2D1SolidColorBrush> br_hi, br_mid, br_full;
            dc->CreateSolidColorBrush(lifted, br_hi.put());
            dc->CreateSolidColorBrush(srgba(acc_col.r, acc_col.g, acc_col.b, 0.82f), br_mid.put());
            dc->CreateSolidColorBrush(acc_col, br_full.put());
            if (br_hi) dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(2.5f, 2.5f, 8.6f, 8.6f), rad, rad), br_hi.get());
            if (br_mid) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(12.9f, 2.5f, 8.6f, 8.6f), rad, rad), br_mid.get());
                dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(2.5f, 12.9f, 8.6f, 8.6f), rad, rad), br_mid.get());
            }
            if (br_full) dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(12.9f, 12.9f, 8.6f, 8.6f), rad, rad), br_full.get());
            break;
        }

        case StartIconStyle::WinOutline: {
            float rad = std::clamp(1.8f * s24, 1.4f, 3.2f);
            float sw = std::clamp(1.5f * s24, 1.25f, 2.3f);
            winrt::com_ptr<ID2D1SolidColorBrush> fill_tint, stroke_hi, stroke_lo;
            dc->CreateSolidColorBrush(srgba(ink_tint.r, ink_tint.g, ink_tint.b, 0.14f), fill_tint.put());
            dc->CreateSolidColorBrush(srgba(ink_tint.r, ink_tint.g, ink_tint.b, 0.96f), stroke_hi.put());
            dc->CreateSolidColorBrush(srgba(ink_tint.r, ink_tint.g, ink_tint.b, 0.70f), stroke_lo.put());

            D2D1_ROUNDED_RECT tl = D2D1::RoundedRect(rect24(3.0f, 3.0f, 7.9f, 7.9f), rad, rad);
            D2D1_ROUNDED_RECT tr = D2D1::RoundedRect(rect24(13.1f, 3.0f, 7.9f, 7.9f), rad, rad);
            D2D1_ROUNDED_RECT bl = D2D1::RoundedRect(rect24(3.0f, 13.1f, 7.9f, 7.9f), rad, rad);
            D2D1_ROUNDED_RECT br = D2D1::RoundedRect(rect24(13.1f, 13.1f, 7.9f, 7.9f), rad, rad);
            if (fill_tint) {
                dc->FillRoundedRectangle(tl, fill_tint.get());
                dc->FillRoundedRectangle(br, fill_tint.get());
            }
            if (stroke_hi) {
                dc->DrawRoundedRectangle(tl, stroke_hi.get(), sw);
                dc->DrawRoundedRectangle(br, stroke_hi.get(), sw);
            }
            if (stroke_lo) {
                dc->DrawRoundedRectangle(tr, stroke_lo.get(), sw);
                dc->DrawRoundedRectangle(bl, stroke_lo.get(), sw);
            }
            break;
        }

        case StartIconStyle::AuroraTile: {
            float rad = std::clamp(5.5f * s24, 4.2f, 9.5f);
            D2D1_RECT_F tile_rc = rect24(2.0f, 2.0f, 20.0f, 20.0f);
            D2D1_GRADIENT_STOP stops[3] = {
                { 0.0f, srgba(56.0f / 255.0f, 189.0f / 255.0f, 248.0f / 255.0f, 0.98f) },
                { 0.55f, srgba(2.0f / 255.0f, 132.0f / 255.0f, 199.0f / 255.0f, 0.98f) },
                { 1.0f, srgba(29.0f / 255.0f, 78.0f / 255.0f, 216.0f / 255.0f, 0.98f) },
            };
            auto bg_br = make_linear_grad(dc, D2D1::Point2F(tile_rc.left, tile_rc.top), D2D1::Point2F(tile_rc.right, tile_rc.bottom), stops, 3);
            if (bg_br) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(tile_rc, rad, rad), bg_br.get());
            }
            winrt::com_ptr<ID2D1SolidColorBrush> rim_br, pane_hi, pane_lo;
            dc->CreateSolidColorBrush(srgba(1.0f, 1.0f, 1.0f, 0.34f), rim_br.put());
            dc->CreateSolidColorBrush(srgba(1.0f, 1.0f, 1.0f, 0.96f), pane_hi.put());
            dc->CreateSolidColorBrush(srgba(1.0f, 1.0f, 1.0f, 0.78f), pane_lo.put());
            if (rim_br) {
                D2D1_RECT_F ir = D2D1::RectF(tile_rc.left + 0.6f, tile_rc.top + 0.6f, tile_rc.right - 0.6f, tile_rc.bottom - 0.6f);
                dc->DrawRoundedRectangle(D2D1::RoundedRect(ir, std::max(2.0f, rad - 0.5f), std::max(2.0f, rad - 0.5f)), rim_br.get(), 1.0f);
            }
            if (pane_hi && pane_lo) {
                float prad = std::clamp(1.1f * s24, 0.9f, 2.2f);
                dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(6.7f, 6.7f, 4.7f, 4.7f), prad, prad), pane_hi.get());
                dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(12.6f, 6.7f, 4.7f, 4.7f), prad, prad), pane_lo.get());
                dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(6.7f, 12.6f, 4.7f, 4.7f), prad, prad), pane_lo.get());
                dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(12.6f, 12.6f, 4.7f, 4.7f), prad, prad), pane_hi.get());
            }
            break;
        }

        case StartIconStyle::WinBloom: {
            float rad = std::clamp(2.1f * s24, 1.6f, 3.6f);
            float rim_w = std::clamp(0.75f * s24, 0.65f, 1.25f);
            D2D1_GRADIENT_STOP st_tl[2] = {
                { 0.0f, srgba(224.0f / 255.0f, 242.0f / 255.0f, 254.0f / 255.0f, 1.0f) },
                { 1.0f, srgba(125.0f / 255.0f, 211.0f / 255.0f, 252.0f / 255.0f, 1.0f) },
            };
            D2D1_GRADIENT_STOP st_mid[2] = {
                { 0.0f, srgba(125.0f / 255.0f, 211.0f / 255.0f, 252.0f / 255.0f, 1.0f) },
                { 1.0f, srgba(14.0f / 255.0f, 165.0f / 255.0f, 233.0f / 255.0f, 1.0f) },
            };
            D2D1_GRADIENT_STOP st_br[2] = {
                { 0.0f, srgba(2.0f / 255.0f, 132.0f / 255.0f, 199.0f / 255.0f, 1.0f) },
                { 1.0f, srgba(30.0f / 255.0f, 64.0f / 255.0f, 175.0f / 255.0f, 1.0f) },
            };
            auto br_tl = make_linear_grad(dc, pt24(2.5f, 2.5f), pt24(11.1f, 11.1f), st_tl, 2);
            auto br_tr = make_linear_grad(dc, pt24(12.9f, 2.5f), pt24(21.5f, 11.1f), st_mid, 2);
            auto br_bl = make_linear_grad(dc, pt24(2.5f, 12.9f), pt24(11.1f, 21.5f), st_mid, 2);
            auto br_br = make_linear_grad(dc, pt24(12.9f, 12.9f), pt24(21.5f, 21.5f), st_br, 2);

            winrt::com_ptr<ID2D1SolidColorBrush> r_hi, r_mid, r_lo;
            dc->CreateSolidColorBrush(srgba(1.0f, 1.0f, 1.0f, 0.48f), r_hi.put());
            dc->CreateSolidColorBrush(srgba(1.0f, 1.0f, 1.0f, 0.30f), r_mid.put());
            dc->CreateSolidColorBrush(srgba(1.0f, 1.0f, 1.0f, 0.22f), r_lo.put());

            D2D1_ROUNDED_RECT tl = D2D1::RoundedRect(rect24(2.5f, 2.5f, 8.6f, 8.6f), rad, rad);
            D2D1_ROUNDED_RECT tr = D2D1::RoundedRect(rect24(12.9f, 2.5f, 8.6f, 8.6f), rad, rad);
            D2D1_ROUNDED_RECT bl = D2D1::RoundedRect(rect24(2.5f, 12.9f, 8.6f, 8.6f), rad, rad);
            D2D1_ROUNDED_RECT br = D2D1::RoundedRect(rect24(12.9f, 12.9f, 8.6f, 8.6f), rad, rad);

            if (br_tl) dc->FillRoundedRectangle(tl, br_tl.get());
            if (br_tr) dc->FillRoundedRectangle(tr, br_tr.get());
            if (br_bl) dc->FillRoundedRectangle(bl, br_bl.get());
            if (br_br) dc->FillRoundedRectangle(br, br_br.get());
            if (r_hi) dc->DrawRoundedRectangle(tl, r_hi.get(), rim_w);
            if (r_mid) {
                dc->DrawRoundedRectangle(tr, r_mid.get(), rim_w);
                dc->DrawRoundedRectangle(bl, r_mid.get(), rim_w);
            }
            if (r_lo) dc->DrawRoundedRectangle(br, r_lo.get(), rim_w);
            break;
        }

        case StartIconStyle::WinPearl: {
            float rad = 9.6f * s24;
            D2D1_GRADIENT_STOP stops[2] = {
                { 0.0f, srgba(51.0f / 255.0f, 65.0f / 255.0f, 85.0f / 255.0f, 0.98f) },
                { 1.0f, srgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.98f) },
            };
            auto bg_br = make_linear_grad(dc, pt24(12.0f, 2.4f), pt24(12.0f, 21.6f), stops, 2);
            if (bg_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), bg_br.get());

            winrt::com_ptr<ID2D1SolidColorBrush> rim_br, p1, p2, p3;
            dc->CreateSolidColorBrush(srgba(ink_tint.r, ink_tint.g, ink_tint.b, 0.50f), rim_br.put());
            dc->CreateSolidColorBrush(srgba(125.0f / 255.0f, 211.0f / 255.0f, 252.0f / 255.0f, 0.98f), p1.put());
            dc->CreateSolidColorBrush(srgba(56.0f / 255.0f, 189.0f / 255.0f, 248.0f / 255.0f, 0.86f), p2.put());
            dc->CreateSolidColorBrush(srgba(14.0f / 255.0f, 165.0f / 255.0f, 233.0f / 255.0f, 0.98f), p3.put());

            float prad = std::clamp(1.0f * s24, 0.85f, 2.0f);
            if (p1) dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(7.1f, 7.1f, 4.3f, 4.3f), prad, prad), p1.get());
            if (p2) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(12.6f, 7.1f, 4.3f, 4.3f), prad, prad), p2.get());
                dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(7.1f, 12.6f, 4.3f, 4.3f), prad, prad), p2.get());
            }
            if (p3) dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(12.6f, 12.6f, 4.3f, 4.3f), prad, prad), p3.get());
            if (rim_br) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), rim_br.get(), std::clamp(1.3f * s24, 1.1f, 2.2f));
            break;
        }

        case StartIconStyle::WinMetro: {
            float r_lg = std::clamp(1.8f * s24, 1.4f, 3.0f);
            float r_sm = std::clamp(1.5f * s24, 1.2f, 2.6f);
            winrt::com_ptr<ID2D1SolidColorBrush> br_sky, br_az, br_hi;
            dc->CreateSolidColorBrush(srgba(56.0f / 255.0f, 189.0f / 255.0f, 248.0f / 255.0f, 0.96f), br_sky.put());
            dc->CreateSolidColorBrush(srgba(14.0f / 255.0f, 165.0f / 255.0f, 233.0f / 255.0f, 0.96f), br_az.put());
            dc->CreateSolidColorBrush(srgba(125.0f / 255.0f, 211.0f / 255.0f, 252.0f / 255.0f, 0.96f), br_hi.put());

            if (br_sky) dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(2.5f, 2.5f, 8.0f, 19.0f), r_lg, r_lg), br_sky.get());
            if (br_az) dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(12.1f, 2.5f, 9.4f, 8.7f), r_lg, r_lg), br_az.get());
            if (accent) dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(12.1f, 12.8f, 4.1f, 8.7f), r_sm, r_sm), accent);
            if (br_hi) dc->FillRoundedRectangle(D2D1::RoundedRect(rect24(17.4f, 12.8f, 4.1f, 8.7f), r_sm, r_sm), br_hi.get());
            break;
        }

        case StartIconStyle::Grid: {
            float dot = 3.8f * u;
            float step = 5.6f * u;
            float rad = std::clamp(1.15f * u, 1.0f, 2.4f);
            ID2D1Brush* dot_br = hovered ? (ink ? ink : accent) : (muted_ink ? muted_ink : ink);
            for (int row = -1; row <= 1; ++row) {
                for (int col = -1; col <= 1; ++col) {
                    float px = cx + static_cast<float>(col) * step - dot * 0.5f;
                    float py = cy + static_cast<float>(row) * step - dot * 0.5f;
                    ID2D1Brush* br = (row == 0 && col == 0 && accent) ? accent : dot_br;
                    if (br) {
                        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(px, py, px + dot, py + dot), rad, rad), br);
                    }
                }
            }
            break;
        }

        case StartIconStyle::Windows11:
        default: {
            float sq = 7.7f * u;
            float g = 1.5f * u;
            float half_g = g * 0.5f;
            float rad = std::clamp(1.6f * u, 1.4f, 3.2f);
            D2D1_GRADIENT_STOP stops_hi[2] = {
                { 0.0f, srgba(125.0f / 255.0f, 211.0f / 255.0f, 252.0f / 255.0f, 0.98f) },
                { 1.0f, srgba(56.0f / 255.0f, 189.0f / 255.0f, 248.0f / 255.0f, 0.96f) },
            };
            D2D1_GRADIENT_STOP stops_lo[2] = {
                { 0.0f, srgba(56.0f / 255.0f, 189.0f / 255.0f, 248.0f / 255.0f, 0.78f) },
                { 1.0f, srgba(14.0f / 255.0f, 165.0f / 255.0f, 233.0f / 255.0f, 0.74f) },
            };
            auto br_hi = make_linear_grad(dc, D2D1::Point2F(cx - sq, cy - sq), D2D1::Point2F(cx + sq, cy + sq), stops_hi, 2);
            auto br_lo = make_linear_grad(dc, D2D1::Point2F(cx - sq, cy - sq), D2D1::Point2F(cx + sq, cy + sq), stops_lo, 2);
            if (br_hi && br_lo) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - sq - half_g, cy - sq - half_g, cx - half_g, cy - half_g), rad, rad), br_hi.get());
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + half_g, cy - sq - half_g, cx + sq + half_g, cy - half_g), rad, rad), br_lo.get());
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - sq - half_g, cy + half_g, cx - half_g, cy + sq + half_g), rad, rad), br_lo.get());
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + half_g, cy + half_g, cx + sq + half_g, cy + sq + half_g), rad, rad), br_hi.get());
            }
            break;
        }
    }

    dc->SetTransform(prev);
}

} // namespace gili
