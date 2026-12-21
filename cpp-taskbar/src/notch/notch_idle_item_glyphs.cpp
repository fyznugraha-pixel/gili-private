#include "notch/notch_idle_item_glyphs.h"
#include "notch/notch_idle_glyphs.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace gili {

namespace {

constexpr float kPi = 3.14159265358979323846f;

D2D1_COLOR_F with_a(D2D1_COLOR_F c, float a) {
    c.a *= a;
    return c;
}

D2D1_COLOR_F rgb(uint32_t hex, float a = 1.0f) {
    return D2D1::ColorF(
        static_cast<float>((hex >> 16) & 0xFF) / 255.0f,
        static_cast<float>((hex >> 8) & 0xFF) / 255.0f,
        static_cast<float>(hex & 0xFF) / 255.0f,
        a
    );
}

winrt::com_ptr<ID2D1StrokeStyle> round_stroke(ID2D1DeviceContext* dc) {
    winrt::com_ptr<ID2D1Factory> fac;
    dc->GetFactory(fac.put());
    if (!fac) return nullptr;
    D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND
    );
    winrt::com_ptr<ID2D1StrokeStyle> ss;
    fac->CreateStrokeStyle(props, nullptr, 0, ss.put());
    return ss;
}

void fill_rect(ID2D1DeviceContext* dc, float x, float y, float w, float h, D2D1_COLOR_F col, float r = 0.0f) {
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    if (r > 0.01f) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), r, r), br.get());
    } else {
        dc->FillRectangle(D2D1::RectF(x, y, x + w, y + h), br.get());
    }
}

void draw_rect(ID2D1DeviceContext* dc, float x, float y, float w, float h, D2D1_COLOR_F col, float sw, float r = 0.0f) {
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    if (r > 0.01f) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), r, r), br.get(), sw);
    } else {
        dc->DrawRectangle(D2D1::RectF(x, y, x + w, y + h), br.get(), sw);
    }
}

void fill_circle(ID2D1DeviceContext* dc, float cx, float cy, float r, D2D1_COLOR_F col) {
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br.get());
}

void draw_circle(ID2D1DeviceContext* dc, float cx, float cy, float r, D2D1_COLOR_F col, float sw) {
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br.get(), sw);
}

void draw_line(ID2D1DeviceContext* dc, float x1, float y1, float x2, float y2, D2D1_COLOR_F col, float sw, ID2D1StrokeStyle* ss) {
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    dc->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2), br.get(), sw, ss);
}

void draw_arc_seg(
    ID2D1DeviceContext* dc,
    float cx,
    float cy,
    float r,
    float start_deg,
    float sweep_deg,
    D2D1_COLOR_F col,
    float sw,
    ID2D1StrokeStyle* ss
) {
    if (std::abs(sweep_deg) < 0.5f) return;
    winrt::com_ptr<ID2D1Factory> fac;
    dc->GetFactory(fac.put());
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (!fac || FAILED(dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    if (std::abs(sweep_deg) >= 359.5f) {
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br.get(), sw);
        return;
    }
    const float a0 = start_deg * kPi / 180.0f;
    const float a1 = (start_deg + sweep_deg) * kPi / 180.0f;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(fac->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
    sink->BeginFigure(D2D1::Point2F(cx + r * std::cos(a0), cy + r * std::sin(a0)), D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT arc{};
    arc.point = D2D1::Point2F(cx + r * std::cos(a1), cy + r * std::sin(a1));
    arc.size = D2D1::SizeF(r, r);
    arc.sweepDirection = (sweep_deg >= 0.0f) ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
    arc.arcSize = (std::abs(sweep_deg) > 180.0f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
    sink->AddArc(arc);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    dc->DrawGeometry(geo.get(), br.get(), sw, ss);
}

void draw_crescent(ID2D1DeviceContext* dc, float cx, float cy, float r, D2D1_COLOR_F col, bool stroke_only, float sw) {
    winrt::com_ptr<ID2D1Factory> fac;
    dc->GetFactory(fac.put());
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (!fac || FAILED(dc->CreateSolidColorBrush(col, br.put())) || !br) return;

    winrt::com_ptr<ID2D1EllipseGeometry> outer, inner;
    fac->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), outer.put());
    fac->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.45f, cy - r * 0.38f), r * 0.88f, r * 0.88f), inner.put());
    if (!outer || !inner) return;

    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(fac->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
    if (SUCCEEDED(outer->CombineWithGeometry(inner.get(), D2D1_COMBINE_MODE_EXCLUDE, nullptr, sink.get()))) {
        sink->Close();
        if (stroke_only) {
            dc->DrawGeometry(geo.get(), br.get(), sw);
        } else {
            dc->FillGeometry(geo.get(), br.get());
        }
    }
}

D2D1_COLOR_F semantic_usage_color(int pct, int crit_thr, int high_thr, D2D1_COLOR_F fg, bool is_light, float alpha) {
    if (pct >= crit_thr) return rgb(is_light ? 0xDC2626 : 0xF87171, alpha);
    if (pct >= high_thr) return rgb(is_light ? 0xD97706 : 0xFBBF24, alpha);
    return fg;
}

float draw_cpu(ID2D1DeviceContext* dc, float x, float cy, NotchIdleStyle st, int pct, D2D1_COLOR_F base_fg, bool has_custom, bool is_light, float alpha) {
    pct = std::clamp(pct, 0, 100);
    const D2D1_COLOR_F fg = semantic_usage_color(pct, 90, 75, base_fg, is_light, alpha);
    const D2D1_COLOR_F track = is_light ? rgb(0x0F172A, 0.16f * alpha) : rgb(0xFFFFFF, 0.18f * alpha);
    auto ss = round_stroke(dc);

    if (st == NotchIdleStyle::Swiss || st == NotchIdleStyle::SplitWing) {
        // 5-bar stepped equalizer (15x11)
        const float y0 = cy - 5.5f;
        const float scale = std::max(0.22f, static_cast<float>(pct) / 100.0f);
        static constexpr float kW[5] = { 0.42f, 0.72f, 1.0f, 0.58f, 0.84f };
        static constexpr float kOp[5] = { 0.36f, 0.56f, 1.0f, 0.68f, 0.85f };
        const D2D1_COLOR_F hl = (st == NotchIdleStyle::SplitWing && pct < 75 && !has_custom)
            ? rgb(is_light ? 0x0284C7 : 0x38BDF8, alpha)
            : fg;
        for (int i = 0; i < 5; ++i) {
            float bh = std::clamp(kW[i] * scale * 9.5f + 1.4f, 2.2f, 9.5f);
            float bx = x + 0.4f + static_cast<float>(i) * 3.05f;
            fill_rect(dc, bx, y0 + 11.0f - bh, 1.9f, bh, with_a(i == 2 ? hl : fg, kOp[i]), 0.95f);
        }
        return 15.0f;
    }

    if (st == NotchIdleStyle::Jewels) {
        const float cx = x + 6.75f;
        const D2D1_COLOR_F arc_col = (pct >= 75 || has_custom) ? fg : rgb(is_light ? 0x0284C7 : 0x38BDF8, alpha);
        draw_circle(dc, cx, cy, 4.7f, track, 1.85f);
        draw_arc_seg(dc, cx, cy, 4.7f, -90.0f, std::max(0.08f, pct / 100.0f) * 360.0f, arc_col, 1.85f, ss.get());
        fill_circle(dc, cx, cy, 1.65f, with_a(fg, 0.85f));
        return 13.5f;
    }

    if (st == NotchIdleStyle::Pixel) {
        const float y0 = std::round(cy - 5.5f);
        const float px = std::round(x);
        fill_rect(dc, px + 2.0f, y0 + 2.0f, 7.0f, 7.0f, with_a(fg, 0.22f));
        fill_rect(dc, px + 4.0f, y0 + 4.0f, 3.0f, 3.0f, fg);
        D2D1_COLOR_F pin = with_a(fg, 0.65f);
        fill_rect(dc, px + 3.0f, y0 + 0.0f, 1.0f, 2.0f, pin);
        fill_rect(dc, px + 7.0f, y0 + 0.0f, 1.0f, 2.0f, pin);
        fill_rect(dc, px + 3.0f, y0 + 9.0f, 1.0f, 2.0f, pin);
        fill_rect(dc, px + 7.0f, y0 + 9.0f, 1.0f, 2.0f, pin);
        fill_rect(dc, px + 0.0f, y0 + 3.0f, 2.0f, 1.0f, pin);
        fill_rect(dc, px + 0.0f, y0 + 7.0f, 2.0f, 1.0f, pin);
        fill_rect(dc, px + 9.0f, y0 + 3.0f, 2.0f, 1.0f, pin);
        fill_rect(dc, px + 9.0f, y0 + 7.0f, 2.0f, 1.0f, pin);
        return 11.0f;
    }

    if (st == NotchIdleStyle::DotMatrix) {
        const float y0 = cy - 5.5f;
        const int lit = std::max(2, static_cast<int>(std::round((pct / 100.0f) * 9.0f)));
        static constexpr float kPts[9][2] = {
            { 1.5f, 9.5f }, { 5.5f, 9.5f }, { 9.5f, 9.5f },
            { 1.5f, 5.5f }, { 5.5f, 5.5f }, { 9.5f, 5.5f },
            { 5.5f, 1.5f }, { 1.5f, 1.5f }, { 9.5f, 1.5f },
        };
        for (int i = 0; i < 9; ++i) {
            fill_circle(dc, x + kPts[i][0], y0 + kPts[i][1], 1.15f, (i < lit) ? fg : track);
        }
        return 11.0f;
    }

    if (st == NotchIdleStyle::CompactBadge) {
        const D2D1_COLOR_F bar_col = (pct >= 75 || has_custom) ? fg : rgb(is_light ? 0x0284C7 : 0x38BDF8, alpha);
        const float fill_w = std::max(4.0f, (pct / 100.0f) * 20.0f);
        fill_rect(dc, x, cy - 3.0f, 20.0f, 6.0f, track, 3.0f);
        fill_rect(dc, x, cy - 3.0f, fill_w, 6.0f, bar_col, 3.0f);
        return 20.0f;
    }

    // Duotone: 2-layer microchip core with 8 perimeter pins (13.5x13.5)
    const float y0 = cy - 6.75f;
    const float s = 13.5f / 16.0f;
    fill_rect(dc, x + 3.0f * s, y0 + 3.0f * s, 10.0f * s, 10.0f * s, with_a(fg, 0.22f), 2.2f);
    fill_rect(dc, x + 5.6f * s, y0 + 5.6f * s, 4.8f * s, 4.8f * s, fg, 1.0f);
    D2D1_COLOR_F pin = with_a(fg, 0.48f);
    draw_line(dc, x + 6.0f * s, y0 + 1.2f * s, x + 6.0f * s, y0 + 2.5f * s, pin, 1.1f, ss.get());
    draw_line(dc, x + 10.0f * s, y0 + 1.2f * s, x + 10.0f * s, y0 + 2.5f * s, pin, 1.1f, ss.get());
    draw_line(dc, x + 6.0f * s, y0 + 13.5f * s, x + 6.0f * s, y0 + 14.8f * s, pin, 1.1f, ss.get());
    draw_line(dc, x + 10.0f * s, y0 + 13.5f * s, x + 10.0f * s, y0 + 14.8f * s, pin, 1.1f, ss.get());
    draw_line(dc, x + 1.2f * s, y0 + 6.0f * s, x + 2.5f * s, y0 + 6.0f * s, pin, 1.1f, ss.get());
    draw_line(dc, x + 1.2f * s, y0 + 10.0f * s, x + 2.5f * s, y0 + 10.0f * s, pin, 1.1f, ss.get());
    draw_line(dc, x + 13.5f * s, y0 + 6.0f * s, x + 14.8f * s, y0 + 6.0f * s, pin, 1.1f, ss.get());
    draw_line(dc, x + 13.5f * s, y0 + 10.0f * s, x + 14.8f * s, y0 + 10.0f * s, pin, 1.1f, ss.get());
    return 13.5f;
}

float draw_ram(ID2D1DeviceContext* dc, float x, float cy, NotchIdleStyle st, int pct, D2D1_COLOR_F base_fg, bool has_custom, bool is_light, float alpha) {
    pct = std::clamp(pct, 0, 100);
    const D2D1_COLOR_F fg = semantic_usage_color(pct, 88, 75, base_fg, is_light, alpha);
    const D2D1_COLOR_F track = is_light ? rgb(0x0F172A, 0.16f * alpha) : rgb(0xFFFFFF, 0.18f * alpha);

    if (st == NotchIdleStyle::Swiss) {
        const float y0 = cy - 4.5f;
        const float top_w = std::max(2.2f, (pct / 100.0f) * 14.0f);
        const float bot_w = std::clamp(top_w * 0.72f, 1.8f, 14.0f);
        fill_rect(dc, x + 0.4f, y0 + 1.2f, 14.2f, 2.3f, track, 1.15f);
        fill_rect(dc, x + 0.4f, y0 + 1.2f, top_w, 2.3f, fg, 1.15f);
        fill_rect(dc, x + 0.4f, y0 + 5.2f, 14.2f, 2.3f, track, 1.15f);
        fill_rect(dc, x + 0.4f, y0 + 5.2f, bot_w, 2.3f, with_a(fg, 0.62f), 1.15f);
        return 15.0f;
    }

    if (st == NotchIdleStyle::Jewels) {
        const float y0 = cy - 6.0f;
        fill_rect(dc, x + 1.4f, y0 + 1.4f, 11.2f, 4.0f, with_a(fg, 0.32f), 2.0f);
        fill_rect(dc, x + 1.4f, y0 + 7.2f, 11.2f, 4.0f, fg, 2.0f);
        fill_rect(dc, x + 3.0f, y0 + 8.2f, 5.8f, 1.0f, rgb(0xFFFFFF, 0.55f * alpha), 0.5f);
        return 14.0f;
    }

    if (st == NotchIdleStyle::SplitWing) {
        const float y0 = cy - 5.0f;
        const int active = (pct >= 75) ? 3 : (pct >= 40 ? 2 : 1);
        fill_rect(dc, x + 0.5f, y0 + 6.0f, 2.4f, 3.5f, active >= 1 ? fg : track, 0.8f);
        fill_rect(dc, x + 4.3f, y0 + 3.5f, 2.4f, 6.0f, active >= 2 ? fg : track, 0.8f);
        fill_rect(dc, x + 8.1f, y0 + 1.0f, 2.4f, 8.5f, active >= 3 ? fg : track, 0.8f);
        return 11.5f;
    }

    if (st == NotchIdleStyle::Pixel) {
        const float y0 = std::round(cy - 4.5f);
        const float px = std::round(x);
        fill_rect(dc, px, y0, 13.0f, 7.0f, with_a(fg, 0.22f));
        fill_rect(dc, px + 1.0f, y0 + 1.0f, 3.0f, 4.0f, fg);
        fill_rect(dc, px + 5.0f, y0 + 1.0f, 3.0f, 4.0f, fg);
        fill_rect(dc, px + 9.0f, y0 + 1.0f, 3.0f, 4.0f, with_a(fg, 0.45f));
        fill_rect(dc, px + 2.0f, y0 + 7.0f, 1.0f, 2.0f, fg);
        fill_rect(dc, px + 6.0f, y0 + 7.0f, 1.0f, 2.0f, fg);
        fill_rect(dc, px + 10.0f, y0 + 7.0f, 1.0f, 2.0f, fg);
        return 13.0f;
    }

    if (st == NotchIdleStyle::DotMatrix) {
        const float y0 = cy - 4.0f;
        const int lit = std::max(1, static_cast<int>(std::round((pct / 100.0f) * 5.0f)));
        for (int i = 0; i < 5; ++i) {
            float cx = x + 1.5f + static_cast<float>(i) * 3.0f;
            fill_circle(dc, cx, y0 + 2.0f, 1.15f, (i < lit) ? fg : track);
            fill_circle(dc, cx, y0 + 6.0f, 1.15f, (i < std::max(1, lit - 1)) ? with_a(fg, 0.7f) : track);
        }
        return 15.0f;
    }

    if (st == NotchIdleStyle::CompactBadge) {
        const D2D1_COLOR_F bar_col = (pct >= 75 || has_custom) ? fg : rgb(is_light ? 0x7C3AED : 0xA78BFA, alpha);
        const float fill_w = std::max(4.0f, (pct / 100.0f) * 20.0f);
        fill_rect(dc, x, cy - 3.0f, 20.0f, 6.0f, track, 3.0f);
        fill_rect(dc, x, cy - 3.0f, fill_w, 6.0f, bar_col, 3.0f);
        return 20.0f;
    }

    // Duotone: stacked dual memory bars with cutout bar
    const float y0 = cy - 6.0f;
    fill_rect(dc, x + 1.5f, y0 + 1.5f, 10.5f, 3.8f, with_a(fg, 0.32f), 1.4f);
    fill_rect(dc, x + 1.5f, y0 + 6.9f, 10.5f, 3.8f, with_a(fg, 0.92f), 1.4f);
    fill_rect(dc, x + 2.9f, y0 + 8.1f, 4.8f, 1.2f, is_light ? rgb(0xFFFFFF, alpha) : rgb(0x06070B, alpha), 0.6f);
    return 13.5f;
}

float draw_net(ID2D1DeviceContext* dc, float x, float cy, NotchIdleStyle st, float mbps, D2D1_COLOR_F fg, bool has_custom, bool is_light, float alpha) {
    const bool is_active = mbps > 0.001f;
    const D2D1_COLOR_F sky = has_custom ? fg : rgb(is_light ? 0x0284C7 : 0x38BDF8, alpha);
    auto ss = round_stroke(dc);

    if (st == NotchIdleStyle::Swiss) {
        // Exact Swiss Geometric: downward arrow + small indicator dot (11.5x11)
        const float y0 = cy - 5.5f;
        const D2D1_COLOR_F arr_c = with_a(fg, is_active ? 0.95f : 0.45f);
        draw_line(dc, x + 3.4f, y0 + 2.2f, x + 3.4f, y0 + 8.5f, arr_c, 1.45f, ss.get());
        draw_line(dc, x + 1.5f, y0 + 6.7f, x + 3.4f, y0 + 8.6f, arr_c, 1.45f, ss.get());
        draw_line(dc, x + 5.3f, y0 + 6.7f, x + 3.4f, y0 + 8.6f, arr_c, 1.45f, ss.get());
        fill_circle(dc, x + 8.9f, y0 + 4.0f, 1.4f, is_active ? with_a(sky, 0.90f) : with_a(fg, 0.28f));
        return 11.5f;
    }

    if (st == NotchIdleStyle::Jewels) {
        const float cx = x + 6.5f;
        fill_circle(dc, cx, cy, 5.2f, with_a(sky, is_active ? 0.24f : 0.14f));
        const D2D1_COLOR_F arr_c = with_a(sky, is_active ? 1.0f : 0.60f);
        draw_line(dc, cx, cy - 3.0f, cx, cy + 2.8f, arr_c, 1.75f, ss.get());
        draw_line(dc, cx - 2.3f, cy + 0.7f, cx, cy + 2.9f, arr_c, 1.75f, ss.get());
        draw_line(dc, cx + 2.3f, cy + 0.7f, cx, cy + 2.9f, arr_c, 1.75f, ss.get());
        return 13.0f;
    }

    if (st == NotchIdleStyle::Pixel) {
        const float y0 = std::round(cy - 5.0f);
        const float px = std::round(x);
        const D2D1_COLOR_F c = is_active ? sky : fg;
        fill_rect(dc, px + 4.0f, y0 + 1.0f, 2.0f, 6.0f, c);
        fill_rect(dc, px + 2.0f, y0 + 5.0f, 2.0f, 2.0f, c);
        fill_rect(dc, px + 6.0f, y0 + 5.0f, 2.0f, 2.0f, c);
        fill_rect(dc, px + 4.0f, y0 + 7.0f, 2.0f, 2.0f, c);
        return 10.0f;
    }

    if (st == NotchIdleStyle::DotMatrix) {
        const float y0 = cy - 5.5f;
        const D2D1_COLOR_F c = is_active ? sky : fg;
        fill_circle(dc, x + 4.5f, y0 + 1.8f, 1.1f, with_a(c, 0.55f));
        fill_circle(dc, x + 4.5f, y0 + 5.0f, 1.1f, c);
        fill_circle(dc, x + 4.5f, y0 + 8.2f, 1.15f, c);
        fill_circle(dc, x + 1.8f, y0 + 6.2f, 1.05f, c);
        fill_circle(dc, x + 7.2f, y0 + 6.2f, 1.05f, c);
        fill_circle(dc, x + 9.4f, y0 + 2.6f, 1.1f, is_active ? rgb(0xEF4444, 0.95f * alpha) : with_a(fg, 0.25f));
        return 11.0f;
    }

    if (st == NotchIdleStyle::CompactBadge) {
        const float y0 = cy - 5.0f;
        fill_rect(dc, x + 1.5f, y0 + (is_active ? 1.5f : 5.0f), 2.6f, is_active ? 7.5f : 4.0f, is_active ? sky : with_a(fg, 0.40f), 1.3f);
        fill_rect(dc, x + 6.0f, y0 + (is_active ? 2.5f : 6.0f), 2.6f, is_active ? 6.5f : 3.0f, with_a(fg, is_active ? 0.80f : 0.28f), 1.3f);
        return 10.0f;
    }

    // Duotone & SplitWing: twin down + up vertical arrows (13x13)
    const float y0 = cy - 6.5f;
    const float s = 13.0f / 16.0f;
    const D2D1_COLOR_F down_c = is_active ? sky : with_a(fg, 0.48f);
    const D2D1_COLOR_F up_c = with_a(fg, is_active ? 0.72f : 0.28f);
    draw_line(dc, x + 5.5f * s, y0 + 3.0f * s, x + 5.5f * s, y0 + 11.5f * s, down_c, 1.6f, ss.get());
    draw_line(dc, x + 3.0f * s, y0 + 9.0f * s, x + 5.5f * s, y0 + 11.5f * s, down_c, 1.6f, ss.get());
    draw_line(dc, x + 8.0f * s, y0 + 9.0f * s, x + 5.5f * s, y0 + 11.5f * s, down_c, 1.6f, ss.get());

    draw_line(dc, x + 11.0f * s, y0 + 12.5f * s, x + 11.0f * s, y0 + 4.0f * s, up_c, 1.35f, ss.get());
    draw_line(dc, x + 8.8f * s, y0 + 6.2f * s, x + 11.0f * s, y0 + 4.0f * s, up_c, 1.35f, ss.get());
    draw_line(dc, x + 13.2f * s, y0 + 6.2f * s, x + 11.0f * s, y0 + 4.0f * s, up_c, 1.35f, ss.get());
    return 13.0f;
}

float draw_ping(ID2D1DeviceContext* dc, float x, float cy, NotchIdleStyle st, int ping_ms, bool is_light, float alpha) {
    const bool is_offline = ping_ms <= 0;
    const bool is_good = !is_offline && ping_ms <= 60;
    const bool is_med = !is_offline && ping_ms > 60 && ping_ms <= 130;
    const D2D1_COLOR_F col = is_offline
        ? rgb(is_light ? 0xDC2626 : 0xF87171, alpha)
        : (is_good ? rgb(is_light ? 0x059669 : 0x34D399, alpha)
            : (is_med ? rgb(is_light ? 0xD97706 : 0xFBBF24, alpha)
                : rgb(is_light ? 0xDC2626 : 0xF87171, alpha)));
    const D2D1_COLOR_F dim = is_light ? rgb(0x0F172A, 0.16f * alpha) : rgb(0xFFFFFF, 0.18f * alpha);
    auto ss = round_stroke(dc);

    if (st == NotchIdleStyle::Swiss || st == NotchIdleStyle::SplitWing) {
        // Exact Swiss Geometric / Split-Wing concentric target ring + center dot
        const float cx = x + 6.0f;
        draw_circle(dc, cx, cy, 4.5f, with_a(col, 0.34f), 1.25f);
        fill_circle(dc, cx, cy, 2.15f, col);
        return 12.0f;
    }

    if (st == NotchIdleStyle::Pixel) {
        const float y0 = std::round(cy - 4.5f);
        const float px = std::round(x);
        fill_rect(dc, px + 0.0f, y0 + 6.0f, 3.0f, 3.0f, is_offline ? dim : col);
        fill_rect(dc, px + 4.0f, y0 + 3.0f, 3.0f, 6.0f, (is_good || is_med) ? col : dim);
        fill_rect(dc, px + 8.0f, y0 + 0.0f, 3.0f, 9.0f, is_good ? col : dim);
        return 11.0f;
    }

    if (st == NotchIdleStyle::DotMatrix) {
        const float y0 = cy - 4.5f;
        fill_circle(dc, x + 1.5f, y0 + 7.5f, 1.2f, is_offline ? dim : col);
        fill_circle(dc, x + 5.5f, y0 + 7.5f, 1.2f, (is_good || is_med) ? col : dim);
        fill_circle(dc, x + 5.5f, y0 + 4.5f, 1.2f, (is_good || is_med) ? col : dim);
        fill_circle(dc, x + 9.5f, y0 + 7.5f, 1.2f, is_good ? col : dim);
        fill_circle(dc, x + 9.5f, y0 + 4.5f, 1.2f, is_good ? col : dim);
        fill_circle(dc, x + 9.5f, y0 + 1.5f, 1.2f, is_good ? col : dim);
        return 11.0f;
    }

    if (st == NotchIdleStyle::CompactBadge) {
        fill_circle(dc, x + 4.0f, cy, 3.0f, col);
        return 8.0f;
    }

    // Duotone & Jewels: 3-arc signal waves + bottom dot (13.5x12)
    const float cx = x + 6.75f;
    const float dot_y = cy + 3.6f;
    draw_arc_seg(dc, cx, dot_y, 7.2f, -135.0f, 90.0f, with_a(col, is_good ? 0.44f : 0.16f), 1.55f, ss.get());
    draw_arc_seg(dc, cx, dot_y, 4.4f, -135.0f, 90.0f, with_a(col, is_offline ? 0.18f : ((is_good || is_med) ? 0.82f : 0.25f)), 1.55f, ss.get());
    fill_circle(dc, cx, dot_y, 1.45f, col);
    return 13.5f;
}

float draw_weather(ID2D1DeviceContext* dc, float x, float cy, NotchIdleStyle st, D2D1_COLOR_F fg, bool has_custom, bool is_light, float alpha) {
    auto ss = round_stroke(dc);
    const D2D1_COLOR_F sun = rgb(0xFBBF24, alpha);
    const D2D1_COLOR_F cloud = has_custom ? fg : rgb(is_light ? 0x475569 : 0xF1F5F9, 0.94f * alpha);

    if (st == NotchIdleStyle::Swiss) {
        const float y0 = cy - 6.0f;
        const float cx = x + 6.75f;
        draw_line(dc, x + 1.7f, y0 + 9.2f, x + 11.8f, y0 + 9.2f, with_a(fg, 0.38f), 1.25f, ss.get());
        // Bauhaus half-sun rising above horizon
        winrt::com_ptr<ID2D1Factory> fac;
        dc->GetFactory(fac.put());
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        if (fac && SUCCEEDED(dc->CreateSolidColorBrush(fg, br.put())) && br) {
            winrt::com_ptr<ID2D1PathGeometry> geo;
            winrt::com_ptr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(fac->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
                sink->BeginFigure(D2D1::Point2F(cx - 3.1f, y0 + 9.2f), D2D1_FIGURE_BEGIN_FILLED);
                D2D1_ARC_SEGMENT arc{};
                arc.point = D2D1::Point2F(cx + 3.1f, y0 + 9.2f);
                arc.size = D2D1::SizeF(3.1f, 3.1f);
                arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                sink->AddArc(arc);
                sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                sink->Close();
                dc->FillGeometry(geo.get(), br.get());
            }
        }
        fill_circle(dc, cx, y0 + 2.8f, 1.1f, with_a(fg, 0.55f));
        return 13.5f;
    }

    if (st == NotchIdleStyle::Pixel) {
        const float y0 = std::round(cy - 5.5f);
        const float px = std::round(x);
        fill_rect(dc, px + 8.0f, y0 + 0.0f, 4.0f, 4.0f, rgb(0xFACC15, alpha));
        fill_rect(dc, px + 3.0f, y0 + 3.0f, 6.0f, 2.0f, cloud);
        fill_rect(dc, px + 1.0f, y0 + 5.0f, 10.0f, 4.0f, cloud);
        return 14.0f;
    }

    if (st == NotchIdleStyle::DotMatrix) {
        const float y0 = cy - 5.5f;
        fill_circle(dc, x + 11.2f, y0 + 2.2f, 1.2f, rgb(0xEF4444, alpha));
        fill_circle(dc, x + 13.8f, y0 + 4.2f, 1.1f, rgb(0xEF4444, 0.65f * alpha));
        fill_circle(dc, x + 4.8f, y0 + 4.5f, 1.2f, fg);
        fill_circle(dc, x + 7.8f, y0 + 4.5f, 1.2f, fg);
        fill_circle(dc, x + 2.0f, y0 + 7.5f, 1.2f, fg);
        fill_circle(dc, x + 4.8f, y0 + 7.5f, 1.2f, fg);
        fill_circle(dc, x + 7.8f, y0 + 7.5f, 1.2f, fg);
        fill_circle(dc, x + 10.6f, y0 + 7.5f, 1.2f, fg);
        return 15.0f;
    }

    if (st == NotchIdleStyle::CompactBadge) {
        fill_circle(dc, x + 8.8f, cy - 2.0f, 2.7f, sun);
        fill_rect(dc, x + 1.8f, cy - 0.5f, 9.6f, 4.8f, cloud, 2.4f);
        fill_circle(dc, x + 5.4f, cy - 0.4f, 2.8f, cloud);
        return 13.5f;
    }

    // Duotone / Jewels / SplitWing: sun peeking behind soft volumetric cloud (15x13.5)
    fill_circle(dc, x + 10.0f, cy - 2.4f, 3.1f, sun);
    if (st == NotchIdleStyle::Jewels) {
        fill_circle(dc, x + 10.0f, cy - 2.4f, 4.5f, rgb(0xFBBF24, 0.22f * alpha));
    }
    fill_rect(dc, x + 1.6f, cy - 0.4f, 10.8f, 5.2f, cloud, 2.6f);
    fill_circle(dc, x + 5.8f, cy - 0.5f, 3.2f, cloud);
    fill_circle(dc, x + 9.4f, cy + 0.6f, 2.3f, cloud);
    return 15.0f;
}

float draw_prayer(ID2D1DeviceContext* dc, float x, float cy, NotchIdleStyle st, D2D1_COLOR_F fg, bool has_custom, bool is_light, float alpha) {
    const D2D1_COLOR_F emerald = has_custom ? fg : rgb(is_light ? 0x059669 : 0x34D399, alpha);

    if (st == NotchIdleStyle::Swiss) {
        draw_crescent(dc, x + 6.2f, cy, 4.4f, fg, true, 1.3f);
        return 12.5f;
    }
    if (st == NotchIdleStyle::Jewels) {
        draw_crescent(dc, x + 5.8f, cy, 4.6f, emerald, false, 1.0f);
        fill_circle(dc, x + 9.2f, cy - 2.8f, 1.05f, rgb(0xA7F3D0, 0.85f * alpha));
        return 12.5f;
    }
    if (st == NotchIdleStyle::Pixel) {
        const float y0 = std::round(cy - 5.0f);
        const float px = std::round(x);
        fill_rect(dc, px + 4.0f, y0 + 1.0f, 3.0f, 2.0f, emerald);
        fill_rect(dc, px + 2.0f, y0 + 3.0f, 3.0f, 4.0f, emerald);
        fill_rect(dc, px + 4.0f, y0 + 7.0f, 4.0f, 2.0f, emerald);
        return 10.0f;
    }
    if (st == NotchIdleStyle::DotMatrix) {
        const float y0 = cy - 5.5f;
        const D2D1_COLOR_F c = has_custom ? fg : emerald;
        fill_circle(dc, x + 5.5f, y0 + 1.8f, 1.2f, c);
        fill_circle(dc, x + 2.8f, y0 + 4.2f, 1.2f, c);
        fill_circle(dc, x + 2.8f, y0 + 7.2f, 1.2f, c);
        fill_circle(dc, x + 5.5f, y0 + 9.4f, 1.2f, c);
        fill_circle(dc, x + 8.4f, y0 + 8.4f, 1.1f, with_a(c, 0.75f));
        return 11.0f;
    }
    if (st == NotchIdleStyle::CompactBadge) {
        draw_crescent(dc, x + 5.75f, cy, 4.3f, emerald, false, 1.0f);
        return 11.5f;
    }

    // Duotone & SplitWing: emerald halo + crescent
    fill_circle(dc, x + 6.5f, cy, 5.2f, with_a(emerald, 0.16f));
    draw_crescent(dc, x + 6.5f, cy, 4.3f, emerald, false, 1.0f);
    return 13.0f;
}

float draw_todo(ID2D1DeviceContext* dc, float x, float cy, NotchIdleStyle st, bool active, D2D1_COLOR_F fg, bool is_light, float alpha) {
    const D2D1_COLOR_F amber = rgb(is_light ? 0xD97706 : 0xFBBF24, alpha);
    const D2D1_COLOR_F c = active ? amber : fg;
    auto ss = round_stroke(dc);

    if (st == NotchIdleStyle::Swiss) {
        const float cx = x + 6.25f;
        draw_circle(dc, cx, cy, 4.7f, with_a(c, active ? 0.58f : 0.34f), 1.3f);
        draw_line(dc, cx - 2.3f, cy + 0.1f, cx - 0.6f, cy + 1.9f, c, 1.55f, ss.get());
        draw_line(dc, cx - 0.6f, cy + 1.9f, cx + 2.6f, cy - 1.8f, c, 1.55f, ss.get());
        return 12.5f;
    }
    if (st == NotchIdleStyle::Jewels) {
        const float cx = x + 6.25f;
        fill_circle(dc, cx, cy, 5.2f, with_a(c, active ? 1.0f : 0.55f));
        const D2D1_COLOR_F chk = is_light ? rgb(0xFFFFFF, alpha) : rgb(0x090A0E, alpha);
        draw_line(dc, cx - 2.3f, cy + 0.1f, cx - 0.6f, cy + 1.9f, chk, 1.75f, ss.get());
        draw_line(dc, cx - 0.6f, cy + 1.9f, cx + 2.6f, cy - 1.8f, chk, 1.75f, ss.get());
        return 12.5f;
    }
    if (st == NotchIdleStyle::Pixel) {
        const float y0 = std::round(cy - 5.0f);
        const float px = std::round(x);
        const D2D1_COLOR_F pc = active ? rgb(is_light ? 0xD97706 : 0xFDE047, alpha) : fg;
        fill_rect(dc, px, y0, 10.0f, 10.0f, with_a(pc, active ? 0.22f : 0.14f));
        fill_rect(dc, px + 2.0f, y0 + 5.0f, 2.0f, 2.0f, pc);
        fill_rect(dc, px + 4.0f, y0 + 7.0f, 2.0f, 2.0f, pc);
        fill_rect(dc, px + 6.0f, y0 + 4.0f, 2.0f, 3.0f, pc);
        fill_rect(dc, px + 8.0f, y0 + 2.0f, 1.0f, 2.0f, pc);
        return 10.0f;
    }
    if (st == NotchIdleStyle::DotMatrix) {
        const float y0 = cy - 4.5f;
        const D2D1_COLOR_F dc_col = active ? rgb(is_light ? 0xD97706 : 0xFDE047, alpha) : fg;
        fill_circle(dc, x + 1.8f, y0 + 5.0f, 1.15f, dc_col);
        fill_circle(dc, x + 4.2f, y0 + 7.4f, 1.15f, dc_col);
        fill_circle(dc, x + 6.8f, y0 + 4.8f, 1.15f, dc_col);
        fill_circle(dc, x + 9.3f, y0 + 2.2f, 1.15f, dc_col);
        return 11.0f;
    }
    if (st == NotchIdleStyle::CompactBadge) {
        const float cx = x + 5.75f;
        draw_circle(dc, cx, cy, 4.4f, with_a(fg, 0.50f), 1.4f);
        draw_line(dc, cx - 2.1f, cy + 0.1f, cx - 0.5f, cy + 1.6f, fg, 1.45f, ss.get());
        draw_line(dc, cx - 0.5f, cy + 1.6f, cx + 2.3f, cy - 1.6f, fg, 1.45f, ss.get());
        return 11.5f;
    }

    // Duotone & SplitWing: tinted rounded square + checkmark
    const float y0 = cy - 5.25f;
    fill_rect(dc, x + 1.0f, y0, 10.5f, 10.5f, with_a(c, active ? 0.24f : 0.16f), 3.0f);
    draw_rect(dc, x + 1.0f, y0, 10.5f, 10.5f, with_a(c, active ? 0.52f : 0.28f), 1.0f, 3.0f);
    const D2D1_COLOR_F chk = active ? rgb(is_light ? 0xB45309 : 0xFDE68A, alpha) : fg;
    draw_line(dc, x + 3.8f, cy + 0.1f, x + 5.5f, cy + 1.9f, chk, 1.65f, ss.get());
    draw_line(dc, x + 5.5f, cy + 1.9f, x + 8.7f, cy - 1.8f, chk, 1.65f, ss.get());
    return 12.5f;
}

float draw_notif(ID2D1DeviceContext* dc, float x, float cy, NotchIdleStyle st, bool active, D2D1_COLOR_F fg, bool is_light, float alpha) {
    const D2D1_COLOR_F dot_col = rgb(is_light ? 0x4F46E5 : 0x818CF8, alpha);
    const D2D1_COLOR_F cut_col = is_light ? rgb(0xFFFFFF, alpha) : rgb(0x06070A, alpha);

    if (st == NotchIdleStyle::Swiss) {
        const float y0 = cy - 5.2f;
        draw_rect(dc, x + 1.6f, y0 + 1.2f, 9.2f, 8.2f, with_a(fg, active ? 0.72f : 0.38f), 1.3f, 2.5f);
        if (active) {
            fill_circle(dc, x + 9.9f, y0 + 1.9f, 2.1f, dot_col);
            draw_circle(dc, x + 9.9f, y0 + 1.9f, 2.1f, cut_col, 1.0f);
        }
        return 12.5f;
    }
    if (st == NotchIdleStyle::Pixel) {
        const float y0 = std::round(cy - 5.5f);
        const float px = std::round(x);
        fill_rect(dc, px + 3.0f, y0 + 1.0f, 4.0f, 2.0f, fg);
        fill_rect(dc, px + 2.0f, y0 + 3.0f, 6.0f, 4.0f, fg);
        fill_rect(dc, px + 1.0f, y0 + 7.0f, 8.0f, 2.0f, fg);
        fill_rect(dc, px + 4.0f, y0 + 9.0f, 2.0f, 2.0f, with_a(fg, 0.50f));
        if (active) fill_rect(dc, px + 7.0f, y0 + 1.0f, 3.0f, 3.0f, dot_col);
        return 10.0f;
    }
    if (st == NotchIdleStyle::DotMatrix) {
        const float y0 = cy - 5.5f;
        fill_circle(dc, x + 5.5f, y0 + 1.8f, 1.1f, fg);
        fill_circle(dc, x + 3.2f, y0 + 4.6f, 1.1f, fg);
        fill_circle(dc, x + 7.8f, y0 + 4.6f, 1.1f, fg);
        fill_circle(dc, x + 2.0f, y0 + 7.6f, 1.1f, fg);
        fill_circle(dc, x + 5.5f, y0 + 7.6f, 1.1f, fg);
        fill_circle(dc, x + 9.0f, y0 + 7.6f, 1.1f, fg);
        if (active) fill_circle(dc, x + 9.2f, y0 + 2.0f, 1.7f, rgb(0xEF4444, alpha));
        return 11.0f;
    }

    // Duotone / Jewels / SplitWing / CompactBadge(zero): sculpted solid bell
    const float w = (st == NotchIdleStyle::CompactBadge) ? 11.5f : 13.0f;
    const float cx = x + w * 0.5f;
    const D2D1_COLOR_F bell = with_a(fg, active ? 0.92f : 0.65f);
    fill_circle(dc, cx, cy - 1.6f, 3.3f, bell);
    fill_rect(dc, cx - 3.3f, cy - 1.6f, 6.6f, 4.2f, bell, 0.6f);
    fill_rect(dc, cx - 4.4f, cy + 1.8f, 8.8f, 1.6f, bell, 0.8f);
    fill_circle(dc, cx, cy + 4.1f, 1.15f, with_a(fg, 0.42f));
    if (active && st != NotchIdleStyle::CompactBadge) {
        fill_circle(dc, cx + 3.3f, cy - 3.2f, 2.0f, dot_col);
        draw_circle(dc, cx + 3.3f, cy - 3.2f, 2.0f, cut_col, 1.0f);
    }
    return w;
}

float draw_shelf(ID2D1DeviceContext* dc, float x, float cy, NotchIdleStyle st, bool active, D2D1_COLOR_F fg, bool is_light, float alpha) {
    const D2D1_COLOR_F sky = rgb(is_light ? 0x0284C7 : 0x38BDF8, alpha);
    auto ss = round_stroke(dc);

    if (st == NotchIdleStyle::Swiss) {
        const float y0 = cy - 6.0f;
        const D2D1_COLOR_F tray_c = with_a(fg, active ? 0.92f : 0.55f);
        draw_line(dc, x + 2.0f, y0 + 7.4f, x + 2.0f, y0 + 10.2f, tray_c, 1.45f, ss.get());
        draw_line(dc, x + 2.0f, y0 + 10.2f, x + 11.5f, y0 + 10.2f, tray_c, 1.45f, ss.get());
        draw_line(dc, x + 11.5f, y0 + 7.4f, x + 11.5f, y0 + 10.2f, tray_c, 1.45f, ss.get());
        fill_rect(dc, x + 3.8f, y0 + 2.0f, 5.9f, 3.6f, active ? with_a(sky, 0.85f) : with_a(fg, 0.35f), 1.1f);
        return 13.5f;
    }
    if (st == NotchIdleStyle::Pixel) {
        const float y0 = std::round(cy - 5.0f);
        const float px = std::round(x);
        const D2D1_COLOR_F c = active ? sky : fg;
        fill_rect(dc, px, y0 + 1.0f, 5.0f, 2.0f, with_a(c, 0.65f));
        fill_rect(dc, px, y0 + 3.0f, 12.0f, 7.0f, c);
        return 12.0f;
    }
    if (st == NotchIdleStyle::DotMatrix) {
        const float y0 = cy - 4.5f;
        const D2D1_COLOR_F c = active ? sky : fg;
        fill_circle(dc, x + 2.2f, y0 + 2.0f, 1.1f, with_a(c, 0.65f));
        fill_circle(dc, x + 5.5f, y0 + 2.0f, 1.1f, with_a(c, 0.65f));
        for (int row = 0; row < 2; ++row) {
            for (int col = 0; col < 3; ++col) {
                fill_circle(dc, x + 2.2f + col * 3.3f, y0 + 5.0f + row * 3.0f, 1.1f, c);
            }
        }
        return 11.0f;
    }

    // Duotone / Jewels / SplitWing / CompactBadge(zero): 2-tone folder
    const float w = (st == NotchIdleStyle::CompactBadge) ? 12.0f : 13.5f;
    const float y0 = cy - 5.5f;
    const D2D1_COLOR_F back_c = (active && st != NotchIdleStyle::CompactBadge) ? with_a(sky, 0.34f) : with_a(fg, 0.24f);
    const D2D1_COLOR_F front_c = (active && st != NotchIdleStyle::CompactBadge)
        ? rgb(is_light ? 0x0EA5E9 : 0x7DD3FC, alpha)
        : with_a(fg, 0.65f);
    fill_rect(dc, x + 1.0f, y0 + 0.8f, 4.8f, 2.8f, back_c, 1.2f);
    fill_rect(dc, x + 1.0f, y0 + 2.0f, w - 2.0f, 8.2f, back_c, 1.8f);
    fill_rect(dc, x + 1.0f, y0 + 3.8f, w - 2.0f, 6.4f, front_c, 1.8f);
    if (st == NotchIdleStyle::Jewels && active) {
        fill_rect(dc, x + 2.2f, y0 + 4.6f, w - 4.4f, 1.1f, rgb(0xFFFFFF, 0.36f * alpha), 0.55f);
    }
    return w;
}

float compact_badge_pill_width(int count) {
    if (count <= 0) return 14.0f;
    if (count >= 100) return 26.0f;
    if (count >= 10) return 21.0f;
    return 17.0f;
}

} // namespace

float measure_idle_focus_glyph_width(NotchIdleStyle style) {
    switch (style) {
        case NotchIdleStyle::Pixel: return 12.0f;
        case NotchIdleStyle::DotMatrix: return 12.0f;
        default: return 13.0f;
    }
}

float draw_idle_focus_glyph(
    ID2D1DeviceContext* dc,
    float x,
    float cy,
    NotchIdleStyle st,
    int mode,
    bool is_light,
    float alpha
) {
    if (!dc) return 0.0f;
    D2D1_COLOR_F c = (mode == 1) ? rgb(is_light ? 0x4F46E5 : 0xA5B4FC, alpha)
        : (mode == 2 ? rgb(is_light ? 0xE11D48 : 0xFDA4AF, alpha) : rgb(is_light ? 0x0D9488 : 0x5EEAD4, alpha));
    auto ss = round_stroke(dc);
    const float w = measure_idle_focus_glyph_width(st);

    if (st == NotchIdleStyle::Pixel) {
        const float y0 = std::round(cy - 4.5f);
        const float px = std::round(x);
        if (mode == 1) {
            fill_rect(dc, px + 1.0f, y0, 9.0f, 9.0f, with_a(c, 0.22f));
            fill_rect(dc, px + 2.0f, y0 + 3.0f, 7.0f, 2.0f, c);
        } else if (mode == 2) {
            fill_rect(dc, px, y0 + 1.0f, 11.0f, 7.0f, with_a(c, 0.24f));
            fill_rect(dc, px + 2.0f, y0 + 2.0f, 1.0f, 3.0f, c);
            fill_rect(dc, px + 1.0f, y0 + 3.0f, 3.0f, 1.0f, c);
            fill_rect(dc, px + 7.0f, y0 + 2.0f, 1.0f, 1.0f, c);
            fill_rect(dc, px + 8.0f, y0 + 4.0f, 1.0f, 1.0f, c);
        } else {
            fill_rect(dc, px + 3.0f, y0, 3.0f, 2.0f, c);
            fill_rect(dc, px + 1.0f, y0 + 2.0f, 3.0f, 4.0f, c);
            fill_rect(dc, px + 3.0f, y0 + 6.0f, 4.0f, 2.0f, c);
        }
        return w;
    }

    if (st == NotchIdleStyle::DotMatrix) {
        const float y0 = cy - 4.0f;
        if (mode == 1) {
            fill_circle(dc, x + 2.0f, y0 + 4.0f, 1.2f, c);
            fill_circle(dc, x + 5.5f, y0 + 4.0f, 1.2f, c);
            fill_circle(dc, x + 9.0f, y0 + 4.0f, 1.2f, c);
        } else if (mode == 2) {
            fill_circle(dc, x + 3.0f, y0 + 2.5f, 1.1f, c);
            fill_circle(dc, x + 3.0f, y0 + 5.5f, 1.1f, c);
            fill_circle(dc, x + 1.2f, y0 + 4.0f, 1.1f, c);
            fill_circle(dc, x + 4.8f, y0 + 4.0f, 1.1f, c);
            fill_circle(dc, x + 8.8f, y0 + 3.0f, 1.15f, c);
            fill_circle(dc, x + 10.4f, y0 + 5.5f, 1.15f, c);
        } else {
            fill_circle(dc, x + 5.5f, y0 + 1.0f, 1.2f, c);
            fill_circle(dc, x + 2.8f, y0 + 3.4f, 1.2f, c);
            fill_circle(dc, x + 2.8f, y0 + 6.4f, 1.2f, c);
            fill_circle(dc, x + 5.5f, y0 + 8.4f, 1.2f, c);
            fill_circle(dc, x + 8.4f, y0 + 7.6f, 1.1f, with_a(c, 0.75f));
        }
        return w;
    }

    if (mode == 1) {
        fill_circle(dc, x + 6.0f, cy, 6.0f, with_a(c, 0.22f));
        fill_rect(dc, x + 2.6f, cy - 0.9f, 6.8f, 1.8f, c, 0.9f);
    } else if (mode == 2) {
        fill_rect(dc, x + 1.0f, cy - 4.5f, 11.0f, 9.0f, with_a(c, 0.25f), 4.5f);
        draw_rect(dc, x + 1.0f, cy - 4.5f, 11.0f, 9.0f, with_a(c, 0.55f), 1.0f, 4.5f);
        draw_line(dc, x + 4.4f, cy - 1.6f, x + 4.4f, cy + 1.6f, c, 1.3f, ss.get());
        draw_line(dc, x + 2.8f, cy, x + 6.0f, cy, c, 1.3f, ss.get());
        fill_circle(dc, x + 8.9f, cy - 0.9f, 0.95f, c);
        fill_circle(dc, x + 10.4f, cy + 0.8f, 0.95f, c);
    } else {
        fill_circle(dc, x + 6.0f, cy, 5.5f, with_a(c, 0.18f));
        draw_crescent(dc, x + 6.0f, cy, 4.6f, c, false, 1.0f);
    }
    return w;
}

namespace {

} // namespace

float measure_idle_item_glyph_width(
    NotchIdleSlotKind kind,
    NotchIdleStyle style,
    int badge_count
) {
    switch (kind) {
        case NotchIdleSlotKind::Cpu:
            if (style == NotchIdleStyle::CompactBadge) return 20.0f;
            if (style == NotchIdleStyle::Swiss || style == NotchIdleStyle::SplitWing) return 15.0f;
            if (style == NotchIdleStyle::Pixel || style == NotchIdleStyle::DotMatrix) return 11.0f;
            return 13.5f;
        case NotchIdleSlotKind::Ram:
            if (style == NotchIdleStyle::CompactBadge) return 20.0f;
            if (style == NotchIdleStyle::Swiss || style == NotchIdleStyle::DotMatrix) return 15.0f;
            if (style == NotchIdleStyle::SplitWing) return 11.5f;
            if (style == NotchIdleStyle::Pixel) return 13.0f;
            if (style == NotchIdleStyle::Jewels) return 14.0f;
            return 13.5f;
        case NotchIdleSlotKind::NetSpeed:
            if (style == NotchIdleStyle::Swiss) return 11.5f;
            if (style == NotchIdleStyle::Pixel || style == NotchIdleStyle::CompactBadge) return 10.0f;
            if (style == NotchIdleStyle::DotMatrix) return 11.0f;
            return 13.0f;
        case NotchIdleSlotKind::Ping:
            if (style == NotchIdleStyle::CompactBadge) return 8.0f;
            if (style == NotchIdleStyle::Swiss || style == NotchIdleStyle::SplitWing) return 12.0f;
            if (style == NotchIdleStyle::Pixel || style == NotchIdleStyle::DotMatrix) return 11.0f;
            return 13.5f;
        case NotchIdleSlotKind::Weather:
            if (style == NotchIdleStyle::Swiss || style == NotchIdleStyle::CompactBadge) return 13.5f;
            if (style == NotchIdleStyle::Pixel) return 14.0f;
            if (style == NotchIdleStyle::DotMatrix) return 15.0f;
            return 15.0f;
        case NotchIdleSlotKind::Prayer:
            if (style == NotchIdleStyle::Pixel) return 10.0f;
            if (style == NotchIdleStyle::DotMatrix) return 11.0f;
            if (style == NotchIdleStyle::CompactBadge) return 11.5f;
            if (style == NotchIdleStyle::Swiss || style == NotchIdleStyle::Jewels) return 12.5f;
            return 13.0f;
        case NotchIdleSlotKind::Todo:
            if (style == NotchIdleStyle::CompactBadge && badge_count > 0) return compact_badge_pill_width(badge_count);
            if (style == NotchIdleStyle::Pixel) return 10.0f;
            if (style == NotchIdleStyle::DotMatrix) return 11.0f;
            if (style == NotchIdleStyle::CompactBadge) return 11.5f;
            return 12.5f;
        case NotchIdleSlotKind::Notifications:
            if (style == NotchIdleStyle::CompactBadge && badge_count > 0) return compact_badge_pill_width(badge_count);
            if (style == NotchIdleStyle::Pixel) return 10.0f;
            if (style == NotchIdleStyle::DotMatrix) return 11.0f;
            if (style == NotchIdleStyle::CompactBadge) return 11.5f;
            if (style == NotchIdleStyle::Swiss) return 12.5f;
            return 13.0f;
        case NotchIdleSlotKind::Shelf:
            if (style == NotchIdleStyle::CompactBadge && badge_count > 0) return compact_badge_pill_width(badge_count);
            if (style == NotchIdleStyle::DotMatrix) return 11.0f;
            if (style == NotchIdleStyle::Pixel || style == NotchIdleStyle::CompactBadge) return 12.0f;
            return 13.5f;
        case NotchIdleSlotKind::Smart:
            return measure_idle_item_glyph_width(NotchIdleSlotKind::Cpu, style, badge_count);
        case NotchIdleSlotKind::Fps:
            return 0.0f;
        default:
            return 12.0f;
    }
}

float draw_idle_item_glyph(
    ID2D1DeviceContext* dc,
    IDWriteFactory* /*dwrite*/,
    float x,
    float cy,
    NotchIdleSlotKind kind,
    NotchIdleStyle style,
    const NotchIdleState& state,
    D2D1_COLOR_F fg,
    bool has_custom_color,
    bool is_light,
    float alpha
) {
    if (!dc) return 0.0f;
    switch (kind) {
        case NotchIdleSlotKind::Cpu:
            return draw_cpu(dc, x, cy, style, state.cpu_pct, fg, has_custom_color, is_light, alpha);
        case NotchIdleSlotKind::Ram:
            return draw_ram(dc, x, cy, style, state.ram_pct, fg, has_custom_color, is_light, alpha);
        case NotchIdleSlotKind::NetSpeed:
            return draw_net(dc, x, cy, style, state.net_mbps, fg, has_custom_color, is_light, alpha);
        case NotchIdleSlotKind::Ping:
            return draw_ping(dc, x, cy, style, state.ping_ms, is_light, alpha);
        case NotchIdleSlotKind::Weather:
            return draw_weather(dc, x, cy, style, fg, has_custom_color, is_light, alpha);
        case NotchIdleSlotKind::Prayer:
            return draw_prayer(dc, x, cy, style, fg, has_custom_color, is_light, alpha);
        case NotchIdleSlotKind::Todo:
            return draw_todo(dc, x, cy, style, state.todo_pending_count > 0, fg, is_light, alpha);
        case NotchIdleSlotKind::Notifications:
            return draw_notif(dc, x, cy, style, state.unread_notif_count > 0, fg, is_light, alpha);
        case NotchIdleSlotKind::Shelf:
            return draw_shelf(dc, x, cy, style, state.shelf_count > 0, fg, is_light, alpha);
        case NotchIdleSlotKind::Smart:
            return draw_cpu(dc, x, cy, style, std::max(state.cpu_pct, state.ram_pct), fg, has_custom_color, is_light, alpha);
        case NotchIdleSlotKind::Fps:
            return 0.0f;
        default:
            return 0.0f;
    }
}

float draw_idle_compact_count_badge(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    float x,
    float cy,
    int count,
    D2D1_COLOR_F bg_color,
    D2D1_COLOR_F text_color,
    float alpha
) {
    if (!dc || !dwrite || count <= 0) return 0.0f;
    const float w = compact_badge_pill_width(count);
    const float h = 15.0f;
    fill_rect(dc, x, cy - h * 0.5f, w, h, with_a(bg_color, alpha), h * 0.5f);
    std::wstring label = (count > 99) ? L"99+" : std::to_wstring(count);
    draw_notch_text(
        dc, dwrite, label, L"Segoe UI", (count >= 100) ? 7.8f : 9.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(x, cy - h * 0.5f, x + w, cy + h * 0.5f),
        with_a(text_color, alpha), DWRITE_TEXT_ALIGNMENT_CENTER
    );
    return w;
}

} // namespace gili
