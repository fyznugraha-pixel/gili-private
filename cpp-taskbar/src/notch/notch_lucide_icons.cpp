#include "notch/notch_lucide_icons.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

constexpr float kPi = 3.14159265358979323846f;

struct CachedNotchStroke {
    ID2D1Factory* factory = nullptr;
    winrt::com_ptr<ID2D1StrokeStyle> style;
};

CachedNotchStroke& notch_round_stroke_cache() {
    thread_local CachedNotchStroke cache;
    return cache;
}

ID2D1StrokeStyle* get_cached_notch_round_stroke(ID2D1Factory* factory) {
    if (!factory) return nullptr;
    auto& cache = notch_round_stroke_cache();
    if (cache.factory != factory || !cache.style) {
        cache.style = nullptr;
        cache.factory = factory;
        D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
            D2D1_LINE_JOIN_ROUND, 4.0f, D2D1_DASH_STYLE_SOLID, 0.0f
        );
        factory->CreateStrokeStyle(props, nullptr, 0, cache.style.put());
    }
    return cache.style.get();
}

struct IconCtx {
    ID2D1DeviceContext* dc = nullptr;
    ID2D1Factory* factory = nullptr;
    ID2D1SolidColorBrush* brush = nullptr;
    ID2D1StrokeStyle* stroke = nullptr;
    float ox = 0.0f;
    float oy = 0.0f;
    float s = 1.0f;
    float sw = 1.5f;

    D2D1_POINT_2F p(float x, float y) const { return D2D1::Point2F(ox + x * s, oy + y * s); }
    D2D1_RECT_F rc(float x, float y, float w, float h) const {
        return D2D1::RectF(ox + x * s, oy + y * s, ox + (x + w) * s, oy + (y + h) * s);
    }

    void line(float x1, float y1, float x2, float y2) const {
        dc->DrawLine(p(x1, y1), p(x2, y2), brush, sw, stroke);
    }
    void circle(float cx, float cy, float r, bool filled = false) const {
        D2D1_ELLIPSE e = D2D1::Ellipse(p(cx, cy), r * s, r * s);
        if (filled) dc->FillEllipse(e, brush);
        else dc->DrawEllipse(e, brush, sw, stroke);
    }
    void rrect(float x, float y, float w, float h, float r, bool filled = false) const {
        D2D1_ROUNDED_RECT rr{ rc(x, y, w, h), r * s, r * s };
        if (filled) dc->FillRoundedRectangle(rr, brush);
        else dc->DrawRoundedRectangle(rr, brush, sw, stroke);
    }
    void polyline(const float* pts, int count, bool closed = false, bool filled = false) const {
        if (!factory || count < 2) return;
        winrt::com_ptr<ID2D1PathGeometry> geo;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (FAILED(factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
        sink->BeginFigure(p(pts[0], pts[1]), filled ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
        for (int i = 1; i < count; ++i) {
            sink->AddLine(p(pts[i * 2], pts[i * 2 + 1]));
        }
        sink->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
        sink->Close();
        if (filled) dc->FillGeometry(geo.get(), brush);
        else dc->DrawGeometry(geo.get(), brush, sw, stroke);
    }
    void rounded_polyline(const float* pts, int count, float radius, bool closed = false, bool filled = false) const {
        if (!factory || count < 3) {
            polyline(pts, count, closed, filled);
            return;
        }
        winrt::com_ptr<ID2D1PathGeometry> geo;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (FAILED(factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
        auto pt = [&](int idx) -> D2D1_POINT_2F {
            int k = ((idx % count) + count) % count;
            return p(pts[k * 2], pts[k * 2 + 1]);
        };
        const float r_px = radius * s;
        auto move_toward = [&](D2D1_POINT_2F a, D2D1_POINT_2F b, float dist) -> D2D1_POINT_2F {
            float dx = b.x - a.x;
            float dy = b.y - a.y;
            float len = std::hypot(dx, dy);
            float t = (len > 0.001f) ? std::min(0.45f, dist / len) : 0.0f;
            return D2D1::Point2F(a.x + dx * t, a.y + dy * t);
        };
        if (closed) {
            D2D1_POINT_2F start = move_toward(pt(0), pt(1), r_px);
            sink->BeginFigure(start, filled ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
            for (int i = 0; i < count; ++i) {
                D2D1_POINT_2F prev = pt(i);
                D2D1_POINT_2F curr = pt(i + 1);
                D2D1_POINT_2F next = pt(i + 2);
                sink->AddLine(move_toward(curr, prev, r_px));
                sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(curr, move_toward(curr, next, r_px)));
            }
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        } else {
            sink->BeginFigure(pt(0), D2D1_FIGURE_BEGIN_HOLLOW);
            for (int i = 1; i < count - 1; ++i) {
                D2D1_POINT_2F prev = pt(i - 1);
                D2D1_POINT_2F curr = pt(i);
                D2D1_POINT_2F next = pt(i + 1);
                sink->AddLine(move_toward(curr, prev, r_px));
                sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(curr, move_toward(curr, next, r_px)));
            }
            sink->AddLine(pt(count - 1));
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
        }
        sink->Close();
        if (filled) dc->FillGeometry(geo.get(), brush);
        else dc->DrawGeometry(geo.get(), brush, sw, stroke);
    }
    void arc(float cx, float cy, float r, float start_deg, float end_deg, bool cw = true) const {
        if (!factory) return;
        winrt::com_ptr<ID2D1PathGeometry> geo;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (FAILED(factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
        float a0 = start_deg * kPi / 180.0f;
        float a1 = end_deg * kPi / 180.0f;
        sink->BeginFigure(p(cx + r * std::cos(a0), cy + r * std::sin(a0)), D2D1_FIGURE_BEGIN_HOLLOW);
        D2D1_ARC_SEGMENT seg{};
        seg.point = p(cx + r * std::cos(a1), cy + r * std::sin(a1));
        seg.size = D2D1::SizeF(r * s, r * s);
        seg.sweepDirection = cw ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
        float diff = cw ? (end_deg - start_deg) : (start_deg - end_deg);
        while (diff < 0.0f) diff += 360.0f;
        seg.arcSize = diff > 180.0f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
        sink->AddArc(seg);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        dc->DrawGeometry(geo.get(), brush, sw, stroke);
    }
    void draw_bell_body() const {
        if (!factory) return;
        winrt::com_ptr<ID2D1PathGeometry> geo;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (FAILED(factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
        sink->BeginFigure(p(6.5f, 9.0f), D2D1_FIGURE_BEGIN_HOLLOW);
        D2D1_ARC_SEGMENT dome{};
        dome.point = p(17.5f, 9.0f);
        dome.size = D2D1::SizeF(5.5f * s, 5.5f * s);
        dome.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
        dome.arcSize = D2D1_ARC_SIZE_SMALL;
        sink->AddArc(dome);
        sink->AddBezier(D2D1::BezierSegment(p(17.5f, 13.8f), p(18.6f, 15.8f), p(20.0f, 17.0f)));
        sink->AddLine(p(4.0f, 17.0f));
        sink->AddBezier(D2D1::BezierSegment(p(5.4f, 15.8f), p(6.5f, 13.8f), p(6.5f, 9.0f)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        dc->DrawGeometry(geo.get(), brush, sw, stroke);
        arc(12.0f, 19.2f, 2.0f, 20.0f, 160.0f, true);
    }
    void draw_speaker_cone() const {
        const float spk[] = { 2.4f, 9.0f, 6.4f, 9.0f, 11.2f, 5.0f, 11.2f, 19.0f, 6.4f, 15.0f, 2.4f, 15.0f };
        rounded_polyline(spk, 6, 1.15f, true, false);
    }
};

} // namespace

void draw_lucide_icon(
    ID2D1DeviceContext* dc,
    LucideIcon icon,
    float cx,
    float cy,
    float size_dip,
    D2D1_COLOR_F color,
    float stroke_width_24
) {
    if (!dc || size_dip <= 0.5f) return;
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1SolidColorBrush> brush;
    if (!factory || FAILED(dc->CreateSolidColorBrush(color, brush.put()))) return;

    ID2D1StrokeStyle* stroke = get_cached_notch_round_stroke(factory.get());

    float s = size_dip / 24.0f;
    IconCtx g{ dc, factory.get(), brush.get(), stroke, cx - size_dip * 0.5f, cy - size_dip * 0.5f, s, stroke_width_24 * s };

    switch (icon) {
        case LucideIcon::ChevronLeft: {
            const float pts[] = { 15, 18, 9, 12, 15, 6 };
            g.polyline(pts, 3);
            break;
        }
        case LucideIcon::ChevronRight: {
            const float pts[] = { 9, 18, 15, 12, 9, 6 };
            g.polyline(pts, 3);
            break;
        }
        case LucideIcon::ChevronDown: {
            const float pts[] = { 6, 9, 12, 15, 18, 9 };
            g.polyline(pts, 3);
            break;
        }
        case LucideIcon::Bell: {
            g.draw_bell_body();
            break;
        }
        case LucideIcon::Settings: {
            // Continuous 8-tooth scalloped SF Symbols gearshape
            if (g.factory) {
                winrt::com_ptr<ID2D1PathGeometry> gear;
                winrt::com_ptr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(g.factory->CreatePathGeometry(gear.put())) && SUCCEEDED(gear->Open(sink.put()))) {
                    constexpr int kTeeth = 8;
                    const float step = (2.0f * kPi) / static_cast<float>(kTeeth);
                    auto pt_at = [&](float ang, float rad) {
                        return g.p(12.0f + std::cos(ang) * rad, 12.0f + std::sin(ang) * rad);
                    };
                    for (int i = 0; i < kTeeth; ++i) {
                        float a0 = static_cast<float>(i) * step;
                        D2D1_POINT_2F p0 = pt_at(a0 - step * 0.17f, 9.6f);
                        D2D1_POINT_2F p1 = pt_at(a0 + step * 0.17f, 9.6f);
                        D2D1_POINT_2F p2 = pt_at(a0 + step * 0.31f, 6.9f);
                        D2D1_POINT_2F p3 = pt_at(a0 + step * 0.69f, 6.9f);
                        if (i == 0) sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
                        else sink->AddLine(p0);
                        sink->AddLine(p1);
                        sink->AddLine(p2);
                        sink->AddLine(p3);
                    }
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sink->Close();
                    g.dc->DrawGeometry(gear.get(), g.brush, g.sw * 0.92f, g.stroke);
                }
            }
            g.circle(12.0f, 12.0f, 3.0f);
            break;
        }
        case LucideIcon::Sun: {
            g.circle(12.0f, 12.0f, 4.2f);
            for (int i = 0; i < 8; ++i) {
                float a = static_cast<float>(i) * kPi * 0.25f;
                g.line(12.0f + 7.3f * std::cos(a), 12.0f + 7.3f * std::sin(a), 12.0f + 9.9f * std::cos(a), 12.0f + 9.9f * std::sin(a));
            }
            break;
        }
        case LucideIcon::Music2: {
            // Exact Lucide Music2: hollow circle head (8,18 r=4) + vertical stem (12,18->12,2) + flag (12,2->19,6)
            g.circle(8.2f, 17.8f, 3.8f);
            const float stem[] = { 12.0f, 17.8f, 12.0f, 2.5f, 19.0f, 6.2f };
            g.polyline(stem, 3);
            break;
        }
        case LucideIcon::Sliders: {
            // Exact Lucide Sliders: vertical rails with horizontal slider tick bars
            g.line(4.5f, 21.0f, 4.5f, 14.0f); g.line(4.5f, 10.0f, 4.5f, 3.0f); g.line(2.0f, 14.0f, 7.0f, 14.0f);
            g.line(12.0f, 21.0f, 12.0f, 12.0f); g.line(12.0f, 8.0f, 12.0f, 3.0f); g.line(9.5f, 8.0f, 14.5f, 8.0f);
            g.line(19.5f, 21.0f, 19.5f, 16.0f); g.line(19.5f, 12.0f, 19.5f, 3.0f); g.line(17.0f, 16.0f, 22.0f, 16.0f);
            break;
        }
        case LucideIcon::ListTodo: {
            g.rrect(3, 5, 6, 6, 1.4f);
            const float chk[] = { 3, 17, 5, 19, 9, 15 };
            g.polyline(chk, 3);
            g.line(13, 6, 21, 6);
            g.line(13, 12, 21, 12);
            g.line(13, 18, 21, 18);
            break;
        }
        case LucideIcon::Timer: {
            // Exact Lucide Timer: top bar + circle face + 1:30 hand
            g.line(10.0f, 2.5f, 14.0f, 2.5f);
            g.circle(12.0f, 14.0f, 7.8f);
            g.line(12.0f, 14.0f, 15.0f, 11.0f);
            break;
        }
        case LucideIcon::FolderDown: {
            const float folder[] = { 3.0f, 5.8f, 3.0f, 19.0f, 21.0f, 19.0f, 21.0f, 8.2f, 12.0f, 8.2f, 9.8f, 5.8f };
            g.rounded_polyline(folder, 6, 1.8f, true);
            g.line(12.0f, 11.2f, 12.0f, 16.4f);
            const float arr[] = { 9.6f, 14.0f, 12.0f, 16.5f, 14.4f, 14.0f };
            g.polyline(arr, 3);
            break;
        }
        case LucideIcon::Activity: {
            const float pts[] = { 2, 12, 6, 12, 9, 4, 15, 20, 18, 12, 22, 12 };
            g.polyline(pts, 6);
            break;
        }
        case LucideIcon::MessageSquareQuote: {
            const float bubble[] = { 3.5f, 4.0f, 20.5f, 4.0f, 20.5f, 17.0f, 9.0f, 17.0f, 3.5f, 20.8f };
            g.rounded_polyline(bubble, 5, 2.0f, true);
            g.circle(9.2f, 10.2f, 1.15f, true);
            g.line(10.2f, 10.8f, 8.9f, 13.0f);
            g.circle(14.6f, 10.2f, 1.15f, true);
            g.line(15.6f, 10.8f, 14.3f, 13.0f);
            break;
        }
        case LucideIcon::ListMusic: {
            g.line(3, 6, 15, 6);
            g.line(3, 12, 12, 12);
            g.line(3, 18, 10, 18);
            g.circle(16.5f, 18.0f, 2.3f, true);
            const float stem[] = { 18.6f, 18.0f, 18.6f, 9.5f, 21.5f, 8.5f };
            g.polyline(stem, 3);
            break;
        }
        case LucideIcon::RotateCw: {
            // Exact trig-anchored 295-deg CW arc + arrowhead
            const float r = 7.8f;
            const float a1 = 330.0f * kPi / 180.0f;
            const float ex = 12.0f + r * std::cos(a1);
            const float ey = 12.0f + r * std::sin(a1);
            g.arc(12.0f, 12.0f, r, 35.0f, 330.0f, true);
            const float head[] = { ex - 0.3f, ey - 4.4f, ex, ey, ex - 4.4f, ey + 0.4f };
            g.polyline(head, 3);
            break;
        }
        case LucideIcon::Share2: {
            g.circle(18, 5, 2.8f);
            g.circle(6, 12, 2.8f);
            g.circle(18, 19, 2.8f);
            g.line(8.6f, 10.6f, 15.4f, 6.4f);
            g.line(8.6f, 13.4f, 15.4f, 17.6f);
            break;
        }
        case LucideIcon::SkipBack: {
            const float tri[] = { 19.2f, 19.2f, 9.2f, 12.0f, 19.2f, 4.8f };
            g.rounded_polyline(tri, 3, 1.6f, true, true);
            g.rrect(4.2f, 4.8f, 2.6f, 14.4f, 1.3f, true);
            break;
        }
        case LucideIcon::SkipForward: {
            const float tri[] = { 4.8f, 4.8f, 14.8f, 12.0f, 4.8f, 19.2f };
            g.rounded_polyline(tri, 3, 1.6f, true, true);
            g.rrect(17.2f, 4.8f, 2.6f, 14.4f, 1.3f, true);
            break;
        }
        case LucideIcon::Play: {
            const float tri[] = { 6.2f, 4.4f, 19.8f, 12.0f, 6.2f, 19.6f };
            g.rounded_polyline(tri, 3, 1.8f, true, true);
            break;
        }
        case LucideIcon::Pause: {
            g.rrect(5.8f, 4.2f, 4.4f, 15.6f, 1.8f, true);
            g.rrect(13.8f, 4.2f, 4.4f, 15.6f, 1.8f, true);
            break;
        }
        case LucideIcon::PictureInPicture2: {
            g.rrect(2.5f, 4.5f, 19.0f, 15.0f, 2.4f);
            g.rrect(12.0f, 11.5f, 7.2f, 5.5f, 1.4f, true);
            break;
        }
        case LucideIcon::Volume2: {
            g.draw_speaker_cone();
            g.arc(12.2f, 12.0f, 3.8f, -40.0f, 40.0f, true);
            g.arc(12.2f, 12.0f, 7.2f, -45.0f, 45.0f, true);
            break;
        }
        case LucideIcon::Wifi: {
            g.arc(12, 19.5f, 12.5f, 228.0f, 312.0f, true);
            g.arc(12, 19.5f, 8.5f, 225.0f, 315.0f, true);
            g.arc(12, 19.5f, 4.6f, 222.0f, 318.0f, true);
            g.circle(12, 19.5f, 1.3f, true);
            break;
        }
        case LucideIcon::Bluetooth: {
            const float pts[] = { 7.5f, 7.5f, 16.5f, 16.5f, 12.0f, 21.0f, 12.0f, 3.0f, 16.5f, 7.5f, 7.5f, 16.5f };
            g.polyline(pts, 6);
            break;
        }
        case LucideIcon::Radio: {
            g.circle(12, 12, 2.0f);
            g.arc(12, 12, 5.5f, 138.0f, 222.0f, true);
            g.arc(12, 12, 5.5f, -42.0f, 42.0f, true);
            g.arc(12, 12, 9.2f, 138.0f, 222.0f, true);
            g.arc(12, 12, 9.2f, -42.0f, 42.0f, true);
            break;
        }
        case LucideIcon::BellOff: {
            g.draw_bell_body();
            g.line(3.2f, 3.2f, 20.8f, 20.8f);
            break;
        }
        case LucideIcon::Gamepad2: {
            // Contoured iOS gamecontroller silhouette
            if (g.factory) {
                winrt::com_ptr<ID2D1PathGeometry> geo;
                winrt::com_ptr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(g.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
                    sink->BeginFigure(g.p(7.0f, 6.8f), D2D1_FIGURE_BEGIN_HOLLOW);
                    sink->AddLine(g.p(17.0f, 6.8f));
                    sink->AddBezier(D2D1::BezierSegment(g.p(20.6f, 6.8f), g.p(22.2f, 10.6f), g.p(21.4f, 15.2f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(20.8f, 18.4f), g.p(18.0f, 18.8f), g.p(16.2f, 16.4f)));
                    sink->AddLine(g.p(15.2f, 15.2f));
                    sink->AddLine(g.p(8.8f, 15.2f));
                    sink->AddLine(g.p(7.8f, 16.4f));
                    sink->AddBezier(D2D1::BezierSegment(g.p(6.0f, 18.8f), g.p(3.2f, 18.4f), g.p(2.6f, 15.2f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(1.8f, 10.6f), g.p(3.4f, 6.8f), g.p(7.0f, 6.8f)));
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sink->Close();
                    g.dc->DrawGeometry(geo.get(), g.brush, g.sw, g.stroke);
                }
            }
            g.line(6.4f, 11.2f, 10.0f, 11.2f);
            g.line(8.2f, 9.4f, 8.2f, 13.0f);
            g.circle(15.2f, 12.2f, 0.95f, true);
            g.circle(17.4f, 10.2f, 0.95f, true);
            break;
        }
        case LucideIcon::BedDouble: {
            g.line(2.5f, 18.5f, 2.5f, 7.5f);
            g.line(21.5f, 18.5f, 21.5f, 11.5f);
            g.rrect(2.5f, 12.5f, 19.0f, 4.2f, 1.4f);
            g.rrect(4.8f, 8.8f, 6.2f, 3.7f, 1.3f);
            g.rrect(13.0f, 8.8f, 6.2f, 3.7f, 1.3f);
            break;
        }
        case LucideIcon::Lock: {
            g.rrect(4.5f, 11.0f, 15.0f, 10.0f, 2.4f);
            g.line(7.8f, 11.0f, 7.8f, 7.4f);
            g.line(16.2f, 11.0f, 16.2f, 7.4f);
            g.arc(12.0f, 7.4f, 4.2f, 180.0f, 360.0f, true);
            g.circle(12.0f, 15.8f, 1.15f, true);
            break;
        }
        case LucideIcon::Moon: {
            // Exact Lucide Moon: M12 3a6 6 0 0 0 9 9 9 9 0 1 1-9-9Z
            if (g.factory) {
                winrt::com_ptr<ID2D1PathGeometry> geo;
                winrt::com_ptr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(g.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
                    sink->BeginFigure(g.p(12.0f, 3.0f), D2D1_FIGURE_BEGIN_HOLLOW);
                    D2D1_ARC_SEGMENT inner_arc{};
                    inner_arc.point = g.p(21.0f, 12.0f);
                    inner_arc.size = D2D1::SizeF(6.4f * g.s, 6.4f * g.s);
                    inner_arc.sweepDirection = D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
                    inner_arc.arcSize = D2D1_ARC_SIZE_SMALL;
                    sink->AddArc(inner_arc);

                    D2D1_ARC_SEGMENT outer_arc{};
                    outer_arc.point = g.p(12.0f, 3.0f);
                    outer_arc.size = D2D1::SizeF(9.0f * g.s, 9.0f * g.s);
                    outer_arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                    outer_arc.arcSize = D2D1_ARC_SIZE_LARGE;
                    sink->AddArc(outer_arc);

                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sink->Close();
                    g.dc->DrawGeometry(geo.get(), g.brush, g.sw, g.stroke);
                }
            }
            break;
        }
        case LucideIcon::Power: {
            g.line(12, 2.8f, 12, 11.5f);
            g.arc(12, 12.5f, 7.6f, -55.0f, 235.0f, true);
            break;
        }
        case LucideIcon::Scissors: {
            g.circle(6.5f, 6.5f, 2.8f);
            g.circle(6.5f, 17.5f, 2.8f);
            g.line(8.8f, 8.5f, 19.5f, 18.0f);
            g.line(8.8f, 15.5f, 19.5f, 6.0f);
            break;
        }
        case LucideIcon::ClipboardList: {
            g.rrect(8.5f, 2.5f, 7.0f, 3.5f, 1.3f);
            const float board[] = { 8.5f, 4.2f, 5.0f, 4.2f, 5.0f, 21.0f, 19.0f, 21.0f, 19.0f, 4.2f, 15.5f, 4.2f };
            g.rounded_polyline(board, 6, 1.8f);
            g.circle(8.4f, 11.2f, 0.85f, true);
            g.circle(8.4f, 16.0f, 0.85f, true);
            g.line(11.6f, 11.2f, 16.0f, 11.2f);
            g.line(11.6f, 16.0f, 16.0f, 16.0f);
            break;
        }
        case LucideIcon::Folder: {
            const float f[] = { 3.0f, 5.8f, 3.0f, 19.0f, 21.0f, 19.0f, 21.0f, 8.4f, 12.0f, 8.4f, 9.8f, 5.8f };
            g.rounded_polyline(f, 6, 1.8f, true);
            break;
        }
        case LucideIcon::SlidersHorizontal: {
            g.line(3, 6, 8, 6); g.line(12, 6, 21, 6); g.circle(10, 6, 2.0f);
            g.line(3, 12, 14, 12); g.line(18, 12, 21, 12); g.circle(16, 12, 2.0f);
            g.line(3, 18, 6, 18); g.line(10, 18, 21, 18); g.circle(8, 18, 2.0f);
            break;
        }
        case LucideIcon::Check: {
            const float pts[] = { 20, 6, 9, 17, 4, 12 };
            g.polyline(pts, 3);
            break;
        }
        case LucideIcon::RotateCcw: {
            const float r = 7.8f;
            const float a1 = 210.0f * kPi / 180.0f;
            const float ex = 12.0f + r * std::cos(a1);
            const float ey = 12.0f + r * std::sin(a1);
            g.arc(12.0f, 12.0f, r, 145.0f, 210.0f, false);
            const float head[] = { ex + 0.3f, ey - 4.4f, ex, ey, ex + 4.4f, ey + 0.4f };
            g.polyline(head, 3);
            break;
        }
        case LucideIcon::ExternalLink: {
            const float box[] = { 18.0f, 13.0f, 18.0f, 19.2f, 4.8f, 19.2f, 4.8f, 6.0f, 11.0f, 6.0f };
            g.rounded_polyline(box, 5, 2.0f);
            const float arr[] = { 15, 3, 21, 3, 21, 9 };
            g.polyline(arr, 3);
            g.line(10, 14, 21, 3);
            break;
        }
        case LucideIcon::Plus: {
            g.line(5, 12, 19, 12);
            g.line(12, 5, 12, 19);
            break;
        }
        case LucideIcon::Trash2: {
            g.line(3, 6, 21, 6);
            const float lid[] = { 8, 6, 8, 4, 16, 4, 16, 6 };
            g.polyline(lid, 4);
            const float can[] = { 19, 6, 18, 20, 6, 20, 5, 6 };
            g.polyline(can, 4);
            g.line(10, 11, 10, 17);
            g.line(14, 11, 14, 17);
            break;
        }
        case LucideIcon::Clock: {
            g.circle(12, 12, 9.2f);
            const float hands[] = { 12, 6.5f, 12, 12, 16, 14 };
            g.polyline(hands, 3);
            break;
        }
        case LucideIcon::Repeat: {
            const float top_arr[] = { 17, 2.5f, 21, 6.5f, 17, 10.5f };
            g.polyline(top_arr, 3);
            const float top_path[] = { 3, 11, 3, 8.5f, 5, 6.5f, 21, 6.5f };
            g.polyline(top_path, 4);
            const float bot_arr[] = { 7, 21.5f, 3, 17.5f, 7, 13.5f };
            g.polyline(bot_arr, 3);
            const float bot_path[] = { 21, 13, 21, 15.5f, 19, 17.5f, 3, 17.5f };
            g.polyline(bot_path, 4);
            break;
        }
        case LucideIcon::CornerDownLeft: {
            const float arr[] = { 9, 10, 4, 15, 9, 20 };
            g.polyline(arr, 3);
            const float stem[] = { 20, 4, 20, 13, 18, 15, 4, 15 };
            g.polyline(stem, 4);
            break;
        }
        case LucideIcon::Pencil: {
            const float pen[] = { 17, 3, 21, 7, 8, 20, 3, 21, 4, 16 };
            g.polyline(pen, 5, true);
            g.line(15, 5, 19, 9);
            break;
        }
        case LucideIcon::Calendar: {
            g.rrect(3, 4.5f, 18, 16.5f, 2.2f);
            g.line(8, 2.5f, 8, 6.0f);
            g.line(16, 2.5f, 16, 6.0f);
            g.line(3, 10.0f, 21, 10.0f);
            break;
        }
        case LucideIcon::Upload: {
            const float tray[] = { 21, 15, 21, 19, 19, 21, 5, 21, 3, 19, 3, 15 };
            g.polyline(tray, 6);
            const float arr[] = { 7, 8, 12, 3, 17, 8 };
            g.polyline(arr, 3);
            g.line(12, 3, 12, 15);
            break;
        }
        case LucideIcon::X: {
            g.line(6, 6, 18, 18);
            g.line(18, 6, 6, 18);
            break;
        }
        case LucideIcon::Smartphone: {
            g.rrect(5.5f, 2.2f, 13.0f, 19.6f, 2.2f);
            g.circle(12.0f, 18.0f, 0.9f, true);
            break;
        }
        case LucideIcon::FileText: {
            const float doc[] = { 14.5f, 2.5f, 5.5f, 2.5f, 5.5f, 21.5f, 18.5f, 21.5f, 18.5f, 7.5f };
            g.rounded_polyline(doc, 5, 1.6f, true);
            const float fold[] = { 14.5f, 2.5f, 14.5f, 7.5f, 18.5f, 7.5f };
            g.polyline(fold, 3);
            g.line(8.5f, 9.5f, 10.5f, 9.5f);
            g.line(8.5f, 13.5f, 15.5f, 13.5f);
            g.line(8.5f, 17.5f, 15.5f, 17.5f);
            break;
        }
        case LucideIcon::Image: {
            g.rrect(3, 3, 18, 18, 2.4f);
            g.circle(9, 9, 1.8f);
            const float mtn[] = { 21, 15, 16, 10, 5, 21 };
            g.polyline(mtn, 3);
            break;
        }
        case LucideIcon::Film: {
            g.rrect(2.5f, 2.5f, 19, 19, 2.2f);
            g.line(7, 2.5f, 7, 21.5f);
            g.line(17, 2.5f, 17, 21.5f);
            g.line(2.5f, 12, 21.5f, 12);
            g.line(2.5f, 7.2f, 7, 7.2f);
            g.line(2.5f, 16.8f, 7, 16.8f);
            g.line(17, 7.2f, 21.5f, 7.2f);
            g.line(17, 16.8f, 21.5f, 16.8f);
            break;
        }
        case LucideIcon::Archive: {
            g.rrect(2, 3, 20, 5, 1.2f);
            const float box[] = { 4, 8, 4, 20, 20, 20, 20, 8 };
            g.polyline(box, 4);
            g.line(10, 12, 14, 12);
            break;
        }
        case LucideIcon::Code2: {
            const float left[] = { 9, 7, 4, 12, 9, 17 };
            g.polyline(left, 3);
            const float right[] = { 15, 7, 20, 12, 15, 17 };
            g.polyline(right, 3);
            break;
        }
        case LucideIcon::File: {
            const float doc[] = { 14, 2.5f, 6, 2.5f, 4.5f, 4.0f, 4.5f, 20.0f, 6, 21.5f, 18, 21.5f, 19.5f, 20.0f, 19.5f, 8 };
            g.polyline(doc, 8, true);
            const float fold[] = { 14, 2.5f, 14, 8, 19.5f, 8 };
            g.polyline(fold, 3);
            break;
        }
        case LucideIcon::FolderOpen: {
            const float back[] = { 3, 19, 3, 6, 10, 6, 12, 8.5f, 20, 8.5f, 20, 11 };
            g.polyline(back, 6);
            const float front[] = { 3, 19, 6, 11.5f, 21.5f, 11.5f, 19, 19 };
            g.polyline(front, 4, true);
            break;
        }
        case LucideIcon::Info: {
            g.circle(12, 12, 9.2f);
            g.line(12, 16, 12, 11.5f);
            g.circle(12, 8.2f, 0.9f, true);
            break;
        }
        case LucideIcon::GripHorizontal: {
            const float xs[3] = { 6.0f, 12.0f, 18.0f };
            for (float x : xs) {
                g.circle(x, 9.0f, 1.1f, true);
                g.circle(x, 15.0f, 1.1f, true);
            }
            break;
        }
        case LucideIcon::Cpu: {
            g.rrect(5.5f, 5.5f, 13.0f, 13.0f, 2.0f);
            g.rrect(9.0f, 9.0f, 6.0f, 6.0f, 1.0f);
            g.line(9.5f, 2.5f, 9.5f, 5.5f);   g.line(14.5f, 2.5f, 14.5f, 5.5f);
            g.line(9.5f, 18.5f, 9.5f, 21.5f); g.line(14.5f, 18.5f, 14.5f, 21.5f);
            g.line(2.5f, 9.5f, 5.5f, 9.5f);   g.line(2.5f, 14.5f, 5.5f, 14.5f);
            g.line(18.5f, 9.5f, 21.5f, 9.5f); g.line(18.5f, 14.5f, 21.5f, 14.5f);
            break;
        }
        case LucideIcon::Monitor: {
            g.rrect(2.5f, 3.5f, 19.0f, 13.0f, 2.0f);
            g.line(8.0f, 20.5f, 16.0f, 20.5f);
            g.line(12.0f, 16.5f, 12.0f, 20.5f);
            break;
        }
        case LucideIcon::HardDrive: {
            g.line(2.8f, 12.2f, 21.2f, 12.2f);
            const float body[] = { 5.2f, 4.8f, 18.8f, 4.8f, 21.4f, 12.2f, 21.4f, 19.2f, 2.6f, 19.2f, 2.6f, 12.2f };
            g.rounded_polyline(body, 6, 1.8f, true);
            g.circle(6.5f, 16.0f, 0.9f, true);
            g.circle(10.0f, 16.0f, 0.9f, true);
            break;
        }
        case LucideIcon::Speaker: {
            g.rrect(5.5f, 2.4f, 13.0f, 19.2f, 2.4f);
            g.circle(12.0f, 6.4f, 1.0f, true);
            g.circle(12.0f, 14.4f, 3.6f);
            g.circle(12.0f, 14.4f, 0.9f, true);
            break;
        }
        case LucideIcon::Mic: {
            g.rrect(9.0f, 2.5f, 6.0f, 11.0f, 3.0f);
            g.arc(12.0f, 11.0f, 6.5f, 0.0f, 180.0f, true);
            g.line(12.0f, 17.5f, 12.0f, 21.5f);
            g.line(8.5f, 21.5f, 15.5f, 21.5f);
            break;
        }
        case LucideIcon::MicOff: {
            g.rrect(9.0f, 2.5f, 6.0f, 11.0f, 3.0f);
            g.arc(12.0f, 11.0f, 6.5f, 0.0f, 180.0f, true);
            g.line(12.0f, 17.5f, 12.0f, 21.5f);
            g.line(8.5f, 21.5f, 15.5f, 21.5f);
            g.line(3.0f, 3.0f, 21.0f, 21.0f);
            break;
        }
        case LucideIcon::Headphones: {
            // Continuous headband down outer sides into rounded ear cushions
            g.arc(12.0f, 12.0f, 8.6f, 180.0f, 360.0f, true);
            g.line(3.4f, 12.0f, 3.4f, 17.4f);
            g.line(20.6f, 12.0f, 20.6f, 17.4f);
            g.rrect(3.4f, 13.0f, 3.8f, 6.6f, 1.7f);
            g.rrect(16.8f, 13.0f, 3.8f, 6.6f, 1.7f);
            break;
        }
        case LucideIcon::Tv: {
            g.rrect(2.5f, 7.0f, 19.0f, 14.0f, 2.4f);
            const float ant[] = { 8.0f, 2.5f, 12.0f, 7.0f, 16.0f, 2.5f };
            g.polyline(ant, 3);
            break;
        }
        case LucideIcon::CheckCheck: {
            const float c1[] = { 18.0f, 6.0f, 7.0f, 17.0f, 2.0f, 12.0f };
            g.polyline(c1, 3);
            const float c2[] = { 22.0f, 10.0f, 14.5f, 17.5f, 13.0f, 16.0f };
            g.polyline(c2, 3);
            break;
        }
        case LucideIcon::StickyNote: {
            const float body[] = { 3.2f, 3.2f, 20.8f, 3.2f, 20.8f, 15.0f, 15.0f, 20.8f, 3.2f, 20.8f };
            g.rounded_polyline(body, 5, 2.0f, true);
            const float fold[] = { 15.0f, 20.8f, 15.0f, 15.0f, 20.8f, 15.0f };
            g.rounded_polyline(fold, 3, 1.2f);
            break;
        }
        case LucideIcon::Pin: {
            // Classic 45-degree tilted SF Symbols pushpin
            g.line(4.0f, 20.0f, 9.2f, 14.8f);
            const float body[] = { 13.2f, 4.0f, 20.0f, 10.8f, 18.2f, 12.6f, 15.6f, 12.2f, 13.4f, 14.4f, 13.6f, 17.4f, 6.6f, 10.4f, 9.6f, 10.6f, 11.8f, 8.4f, 11.4f, 5.8f };
            g.rounded_polyline(body, 10, 1.0f, true);
            break;
        }
        case LucideIcon::Search: {
            g.circle(11.0f, 11.0f, 7.5f);
            g.line(16.6f, 16.6f, 21.0f, 21.0f);
            break;
        }
        case LucideIcon::Copy: {
            g.rrect(8.5f, 8.5f, 12.5f, 12.5f, 2.2f);
            const float back[] = { 5.2f, 15.5f, 3.5f, 15.5f, 3.5f, 3.5f, 15.5f, 3.5f, 15.5f, 5.2f };
            g.rounded_polyline(back, 5, 2.2f);
            break;
        }
        case LucideIcon::List: {
            g.line(8.0f, 6.0f, 21.0f, 6.0f);
            g.line(8.0f, 12.0f, 21.0f, 12.0f);
            g.line(8.0f, 18.0f, 21.0f, 18.0f);
            g.circle(3.8f, 6.0f, 1.0f, true);
            g.circle(3.8f, 12.0f, 1.0f, true);
            g.circle(3.8f, 18.0f, 1.0f, true);
            break;
        }
        case LucideIcon::Bold: {
            g.line(6.5f, 4.0f, 6.5f, 20.0f);
            g.line(6.5f, 4.0f, 13.2f, 4.0f);
            g.line(6.5f, 11.6f, 13.2f, 11.6f);
            g.arc(13.2f, 7.8f, 3.8f, -90.0f, 90.0f, true);
            g.line(6.5f, 11.6f, 14.2f, 11.6f);
            g.line(6.5f, 20.0f, 14.2f, 20.0f);
            g.arc(14.2f, 15.8f, 4.2f, -90.0f, 90.0f, true);
            break;
        }
        case LucideIcon::Link2: {
            g.line(7.2f, 7.5f, 9.2f, 7.5f);
            g.line(7.2f, 16.5f, 9.2f, 16.5f);
            g.arc(7.2f, 12.0f, 4.5f, 90.0f, 270.0f, true);
            g.line(14.8f, 7.5f, 16.8f, 7.5f);
            g.line(14.8f, 16.5f, 16.8f, 16.5f);
            g.arc(16.8f, 12.0f, 4.5f, -90.0f, 90.0f, true);
            g.line(8.0f, 12.0f, 16.0f, 12.0f);
            break;
        }
        case LucideIcon::Droplet: {
            // Smooth cubic-Bezier teardrop + true semicircular bottom arc
            if (g.factory) {
                winrt::com_ptr<ID2D1PathGeometry> geo;
                winrt::com_ptr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(g.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
                    sink->BeginFigure(g.p(12.0f, 2.8f), D2D1_FIGURE_BEGIN_HOLLOW);
                    sink->AddBezier(D2D1::BezierSegment(g.p(14.0f, 6.2f), g.p(18.4f, 10.6f), g.p(18.4f, 14.4f)));
                    D2D1_ARC_SEGMENT bot{};
                    bot.point = g.p(5.6f, 14.4f);
                    bot.size = D2D1::SizeF(6.4f * g.s, 6.4f * g.s);
                    bot.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                    bot.arcSize = D2D1_ARC_SIZE_SMALL;
                    sink->AddArc(bot);
                    sink->AddBezier(D2D1::BezierSegment(g.p(5.6f, 10.6f), g.p(10.0f, 6.2f), g.p(12.0f, 2.8f)));
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sink->Close();
                    g.dc->DrawGeometry(geo.get(), g.brush, g.sw, g.stroke);
                }
            }
            break;
        }
        case LucideIcon::Flame: {
            // Smooth cubic-Bezier iOS flame silhouette
            if (g.factory) {
                winrt::com_ptr<ID2D1PathGeometry> geo;
                winrt::com_ptr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(g.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
                    sink->BeginFigure(g.p(12.2f, 2.4f), D2D1_FIGURE_BEGIN_HOLLOW);
                    sink->AddBezier(D2D1::BezierSegment(g.p(15.6f, 6.2f), g.p(19.0f, 9.8f), g.p(19.0f, 14.4f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(19.0f, 18.4f), g.p(15.9f, 21.2f), g.p(12.0f, 21.2f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(8.1f, 21.2f), g.p(5.0f, 18.4f), g.p(5.0f, 14.6f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(5.0f, 11.4f), g.p(6.8f, 9.2f), g.p(8.2f, 7.8f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(8.0f, 10.0f), g.p(8.8f, 11.4f), g.p(10.0f, 11.4f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(9.6f, 8.2f), g.p(10.6f, 4.8f), g.p(12.2f, 2.4f)));
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sink->Close();
                    g.dc->DrawGeometry(geo.get(), g.brush, g.sw, g.stroke);
                }
            }
            break;
        }
        case LucideIcon::MapPin: {
            if (g.factory) {
                winrt::com_ptr<ID2D1PathGeometry> geo;
                winrt::com_ptr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(g.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
                    sink->BeginFigure(g.p(5.4f, 9.8f), D2D1_FIGURE_BEGIN_HOLLOW);
                    D2D1_ARC_SEGMENT top{};
                    top.point = g.p(18.6f, 9.8f);
                    top.size = D2D1::SizeF(6.6f * g.s, 6.6f * g.s);
                    top.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                    top.arcSize = D2D1_ARC_SIZE_SMALL;
                    sink->AddArc(top);
                    sink->AddBezier(D2D1::BezierSegment(g.p(18.6f, 14.4f), g.p(14.2f, 18.6f), g.p(12.0f, 21.2f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(9.8f, 18.6f), g.p(5.4f, 14.4f), g.p(5.4f, 9.8f)));
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sink->Close();
                    g.dc->DrawGeometry(geo.get(), g.brush, g.sw, g.stroke);
                }
            }
            g.circle(12.0f, 9.8f, 2.5f);
            break;
        }
        case LucideIcon::Navigation: {
            const float nav[] = { 3.0f, 11.0f, 21.0f, 3.0f, 13.0f, 21.0f, 11.0f, 13.0f };
            g.rounded_polyline(nav, 4, 0.9f, true);
            break;
        }
        case LucideIcon::Sunrise: {
            g.line(12.0f, 3.0f, 12.0f, 9.2f);
            const float up[] = { 8.8f, 6.2f, 12.0f, 3.0f, 15.2f, 6.2f };
            g.polyline(up, 3);
            g.line(4.8f, 10.6f, 6.4f, 12.2f);
            g.line(19.2f, 10.6f, 17.6f, 12.2f);
            g.line(2.2f, 17.6f, 21.8f, 17.6f);
            g.line(5.0f, 21.0f, 19.0f, 21.0f);
            g.arc(12.0f, 17.6f, 4.8f, 180.0f, 360.0f, true);
            break;
        }
        case LucideIcon::CloudSun: {
            // Smooth iOS SF Symbols cloud.sun: true circular sun arc + unified circular-lobe cloud
            g.line(14.4f, 2.8f, 14.4f, 4.6f);
            g.line(19.8f, 5.2f, 18.5f, 6.5f);
            g.line(21.4f, 10.4f, 19.6f, 10.4f);
            g.line(9.4f, 5.4f, 10.6f, 6.6f);
            g.arc(14.4f, 10.4f, 3.4f, 190.0f, 40.0f, true);
            if (g.factory) {
                winrt::com_ptr<ID2D1EllipseGeometry> e1, e2, e3;
                winrt::com_ptr<ID2D1RectangleGeometry> rb;
                g.factory->CreateEllipseGeometry(D2D1::Ellipse(g.p(6.4f, 17.6f), 3.0f * g.s, 3.0f * g.s), e1.put());
                g.factory->CreateEllipseGeometry(D2D1::Ellipse(g.p(10.6f, 15.6f), 4.1f * g.s, 4.1f * g.s), e2.put());
                g.factory->CreateEllipseGeometry(D2D1::Ellipse(g.p(15.2f, 17.8f), 2.8f * g.s, 2.8f * g.s), e3.put());
                g.factory->CreateRectangleGeometry(g.rc(6.4f, 15.6f, 8.8f, 5.0f), rb.put());
                winrt::com_ptr<ID2D1PathGeometry> acc, tmp1, tmp2;
                if (e1 && e2 && e3 && rb
                    && SUCCEEDED(g.factory->CreatePathGeometry(acc.put()))
                    && SUCCEEDED(g.factory->CreatePathGeometry(tmp1.put()))
                    && SUCCEEDED(g.factory->CreatePathGeometry(tmp2.put()))) {
                    winrt::com_ptr<ID2D1GeometrySink> s1, s2, s3;
                    if (SUCCEEDED(acc->Open(s1.put()))) {
                        e1->CombineWithGeometry(e2.get(), D2D1_COMBINE_MODE_UNION, nullptr, s1.get());
                        s1->Close();
                    }
                    if (SUCCEEDED(tmp1->Open(s2.put()))) {
                        acc->CombineWithGeometry(e3.get(), D2D1_COMBINE_MODE_UNION, nullptr, s2.get());
                        s2->Close();
                    }
                    if (SUCCEEDED(tmp2->Open(s3.put()))) {
                        tmp1->CombineWithGeometry(rb.get(), D2D1_COMBINE_MODE_UNION, nullptr, s3.get());
                        s3->Close();
                    }
                    g.dc->DrawGeometry(tmp2.get(), g.brush, g.sw, g.stroke);
                }
            }
            break;
        }
        case LucideIcon::Sunset: {
            g.line(12.0f, 3.0f, 12.0f, 9.2f);
            const float dn[] = { 8.8f, 6.2f, 12.0f, 9.2f, 15.2f, 6.2f };
            g.polyline(dn, 3);
            g.line(4.8f, 10.6f, 6.4f, 12.2f);
            g.line(19.2f, 10.6f, 17.6f, 12.2f);
            g.line(2.2f, 17.6f, 21.8f, 17.6f);
            g.line(5.0f, 21.0f, 19.0f, 21.0f);
            g.arc(12.0f, 17.6f, 4.8f, 180.0f, 360.0f, true);
            break;
        }
        case LucideIcon::Square: {
            g.rrect(5.5f, 5.5f, 13.0f, 13.0f, 2.4f);
            break;
        }
        case LucideIcon::LayoutGrid: {
            g.rrect(3.5f, 3.5f, 7.0f, 7.0f, 1.6f);
            g.rrect(13.5f, 3.5f, 7.0f, 7.0f, 1.6f);
            g.rrect(3.5f, 13.5f, 7.0f, 7.0f, 1.6f);
            g.rrect(13.5f, 13.5f, 7.0f, 7.0f, 1.6f);
            break;
        }
        case LucideIcon::Layers: {
            const float top[] = { 12.0f, 3.0f, 21.0f, 7.5f, 12.0f, 12.0f, 3.0f, 7.5f };
            g.rounded_polyline(top, 4, 1.0f, true);
            const float mid[] = { 3.0f, 12.0f, 12.0f, 16.5f, 21.0f, 12.0f };
            g.polyline(mid, 3);
            const float bot[] = { 3.0f, 16.5f, 12.0f, 21.0f, 21.0f, 16.5f };
            g.polyline(bot, 3);
            break;
        }
        case LucideIcon::Palette: {
            // Smooth cubic-Bezier artist palette contour
            if (g.factory) {
                winrt::com_ptr<ID2D1PathGeometry> geo;
                winrt::com_ptr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(g.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
                    sink->BeginFigure(g.p(12.0f, 2.6f), D2D1_FIGURE_BEGIN_HOLLOW);
                    sink->AddBezier(D2D1::BezierSegment(g.p(17.6f, 2.6f), g.p(21.4f, 6.6f), g.p(21.4f, 11.4f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(21.4f, 14.4f), g.p(19.2f, 15.6f), g.p(16.6f, 15.6f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(14.8f, 15.6f), g.p(14.2f, 16.8f), g.p(14.8f, 18.4f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(15.4f, 20.0f), g.p(14.2f, 21.4f), g.p(12.0f, 21.4f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(6.4f, 21.4f), g.p(2.6f, 17.2f), g.p(2.6f, 12.0f)));
                    sink->AddBezier(D2D1::BezierSegment(g.p(2.6f, 6.6f), g.p(6.4f, 2.6f), g.p(12.0f, 2.6f)));
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sink->Close();
                    g.dc->DrawGeometry(geo.get(), g.brush, g.sw, g.stroke);
                }
            }
            g.circle(8.4f, 9.2f, 1.15f, true);
            g.circle(12.4f, 7.2f, 1.15f, true);
            g.circle(16.4f, 9.4f, 1.15f, true);
            g.circle(7.8f, 14.0f, 1.15f, true);
            break;
        }
        case LucideIcon::Thermometer: {
            // Single unified continuous thermometer path (semicircle top + tangent stem + 290-deg bulb)
            if (g.factory) {
                winrt::com_ptr<ID2D1PathGeometry> geo;
                winrt::com_ptr<ID2D1GeometrySink> sink;
                if (SUCCEEDED(g.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
                    sink->BeginFigure(g.p(9.8f, 13.8f), D2D1_FIGURE_BEGIN_HOLLOW);
                    sink->AddLine(g.p(9.8f, 4.8f));
                    D2D1_ARC_SEGMENT cap{};
                    cap.point = g.p(14.2f, 4.8f);
                    cap.size = D2D1::SizeF(2.2f * g.s, 2.2f * g.s);
                    cap.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                    cap.arcSize = D2D1_ARC_SIZE_SMALL;
                    sink->AddArc(cap);
                    sink->AddLine(g.p(14.2f, 13.8f));
                    D2D1_ARC_SEGMENT bulb{};
                    bulb.point = g.p(9.8f, 13.8f);
                    bulb.size = D2D1::SizeF(4.0f * g.s, 4.0f * g.s);
                    bulb.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                    bulb.arcSize = D2D1_ARC_SIZE_LARGE;
                    sink->AddArc(bulb);
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sink->Close();
                    g.dc->DrawGeometry(geo.get(), g.brush, g.sw, g.stroke);
                }
            }
            g.circle(12.0f, 17.2f, 1.6f, true);
            g.line(12.0f, 10.2f, 12.0f, 16.4f);
            break;
        }
        case LucideIcon::VolumeX: {
            g.draw_speaker_cone();
            g.line(21.4f, 9.2f, 15.8f, 14.8f);
            g.line(15.8f, 9.2f, 21.4f, 14.8f);
            break;
        }
        case LucideIcon::Battery: {
            g.rrect(2.0f, 6.8f, 16.8f, 10.4f, 2.6f);
            g.rrect(20.2f, 9.8f, 1.8f, 4.4f, 0.9f, true);
            break;
        }
        case LucideIcon::BatteryCharging: {
            g.rrect(2.0f, 6.8f, 16.8f, 10.4f, 2.6f);
            g.rrect(20.2f, 9.8f, 1.8f, 4.4f, 0.9f, true);
            const float bolt[] = { 11.1f, 8.2f, 7.8f, 12.5f, 10.2f, 12.5f, 9.7f, 15.8f, 13.0f, 11.5f, 10.6f, 11.5f };
            g.polyline(bolt, 6, true, true);
            break;
        }
        case LucideIcon::House: {
            const float roof[] = { 3.0f, 10.6f, 12.0f, 3.2f, 21.0f, 10.6f };
            g.polyline(roof, 3);
            const float wall[] = { 5.0f, 9.4f, 5.0f, 20.2f, 19.0f, 20.2f, 19.0f, 9.4f };
            g.rounded_polyline(wall, 4, 1.6f);
            const float door[] = { 9.5f, 20.2f, 9.5f, 13.8f, 14.5f, 13.8f, 14.5f, 20.2f };
            g.rounded_polyline(door, 4, 1.2f);
            break;
        }
        case LucideIcon::ChevronUp: {
            const float pts[] = { 18.0f, 15.0f, 12.0f, 9.0f, 6.0f, 15.0f };
            g.polyline(pts, 3);
            break;
        }
        case LucideIcon::Zap: {
            const float pts[] = { 13.0f, 2.5f, 4.4f, 13.4f, 11.5f, 13.4f, 10.5f, 21.5f, 19.6f, 10.6f, 12.5f, 10.6f };
            g.rounded_polyline(pts, 6, 0.9f, true);
            break;
        }
        case LucideIcon::WifiOff: {
            // Matching concentric Wifi waves cleanly split around the diagonal slash
            g.arc(12.0f, 19.5f, 12.5f, 228.0f, 250.0f, true);
            g.arc(12.0f, 19.5f, 12.5f, 274.0f, 312.0f, true);
            g.arc(12.0f, 19.5f, 8.5f, 225.0f, 248.0f, true);
            g.arc(12.0f, 19.5f, 8.5f, 286.0f, 315.0f, true);
            g.arc(12.0f, 19.5f, 4.6f, 222.0f, 260.0f, true);
            g.circle(12.0f, 19.5f, 1.3f, true);
            g.line(2.8f, 2.8f, 21.2f, 21.2f);
            break;
        }
        case LucideIcon::MessageCircle: {
            // Lucide MessageCircle: circular speech bubble seamlessly joined to bottom-left tail
            g.arc(12.2f, 11.8f, 8.2f, 156.0f, 484.0f, true);
            const float tail[] = { 7.61f, 18.60f, 3.2f, 20.6f, 4.71f, 15.13f };
            g.rounded_polyline(tail, 3, 0.8f);
            break;
        }
        case LucideIcon::ArrowUp: {
            const float head[] = { 6.0f, 11.2f, 12.0f, 5.2f, 18.0f, 11.2f };
            g.polyline(head, 3);
            g.line(12.0f, 5.6f, 12.0f, 19.0f);
            break;
        }
        case LucideIcon::Bot: {
            g.line(12.0f, 4.0f, 12.0f, 8.0f);
            g.circle(12.0f, 3.2f, 0.9f, true);
            g.rrect(4.0f, 8.0f, 16.0f, 12.0f, 3.0f);
            g.line(2.0f, 14.0f, 4.0f, 14.0f);
            g.line(20.0f, 14.0f, 22.0f, 14.0f);
            g.circle(9.2f, 13.6f, 1.0f, true);
            g.circle(14.8f, 13.6f, 1.0f, true);
            g.line(9.5f, 17.0f, 14.5f, 17.0f);
            break;
        }
    }
}

void notch_clear_lucide_icon_cache() {
    auto& cache = notch_round_stroke_cache();
    cache.style = nullptr;
    cache.factory = nullptr;
}

} // namespace gili
