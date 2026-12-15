#include "standby/standby_render_common.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>

namespace gili {

namespace {

constexpr float kPi = 3.14159265358979323846f;

struct BrushHolder {
    ID2D1DeviceContext* dc = nullptr;
    winrt::com_ptr<ID2D1SolidColorBrush> brush;
    ID2D1Factory* factory = nullptr;
    winrt::com_ptr<ID2D1StrokeStyle> round_stroke;
};

BrushHolder& shared_sb_brush() {
    thread_local BrushHolder h;
    return h;
}

ID2D1SolidColorBrush* get_sb_brush(ID2D1DeviceContext* dc, D2D1_COLOR_F color) {
    auto& h = shared_sb_brush();
    if (h.dc != dc || !h.brush) {
        h.brush = nullptr;
        h.dc = dc;
        if (FAILED(dc->CreateSolidColorBrush(color, h.brush.put()))) return nullptr;
    } else {
        h.brush->SetColor(color);
    }
    return h.brush.get();
}

void draw_sb_rounded_triangle(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    ID2D1Brush* br,
    D2D1_POINT_2F p0,
    D2D1_POINT_2F p1,
    D2D1_POINT_2F p2,
    float corner_r
) {
    if (!dc || !factory || !br) return;
    winrt::com_ptr<ID2D1PathGeometry> g;
    if (FAILED(factory->CreatePathGeometry(g.put())) || !g) return;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(g->Open(sink.put())) || !sink) return;

    const D2D1_POINT_2F pts[3] = { p0, p1, p2 };
    auto lerp_from = [](D2D1_POINT_2F a, D2D1_POINT_2F b, float dist) -> D2D1_POINT_2F {
        float dx = b.x - a.x;
        float dy = b.y - a.y;
        float len = std::hypot(dx, dy);
        float t = (len > 0.001f) ? std::min(0.40f, dist / len) : 0.0f;
        return D2D1::Point2F(a.x + dx * t, a.y + dy * t);
    };

    D2D1_POINT_2F s0 = lerp_from(pts[0], pts[1], corner_r);
    sink->BeginFigure(s0, D2D1_FIGURE_BEGIN_FILLED);
    for (int i = 0; i < 3; ++i) {
        const D2D1_POINT_2F& curr = pts[(i + 1) % 3];
        const D2D1_POINT_2F& prev = pts[i];
        const D2D1_POINT_2F& next = pts[(i + 2) % 3];
        D2D1_POINT_2F before = lerp_from(curr, prev, corner_r);
        D2D1_POINT_2F after = lerp_from(curr, next, corner_r);
        sink->AddLine(before);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(curr, after));
    }
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    dc->FillGeometry(g.get(), br);
}

void draw_sb_open_polyline(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    ID2D1Brush* br,
    ID2D1StrokeStyle* style,
    const D2D1_POINT_2F* pts,
    size_t count,
    float stroke_w
) {
    if (!dc || !factory || !br || count < 2) return;
    winrt::com_ptr<ID2D1PathGeometry> g;
    if (FAILED(factory->CreatePathGeometry(g.put())) || !g) return;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(g->Open(sink.put())) || !sink) return;
    sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddLines(&pts[1], static_cast<UINT32>(count - 1));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    dc->DrawGeometry(g.get(), br, stroke_w, style);
}

struct FmtKey {
    IDWriteFactory* factory = nullptr;
    std::wstring family;
    int size_q = 0;
    int weight = 400;
    int halign = 0;
    int valign = 0;
    bool no_wrap = true;

    bool operator==(const FmtKey& o) const {
        return factory == o.factory && size_q == o.size_q && weight == o.weight &&
               halign == o.halign && valign == o.valign && no_wrap == o.no_wrap && family == o.family;
    }
};

struct FmtHash {
    size_t operator()(const FmtKey& k) const {
        size_t h = std::hash<void*>()(k.factory) ^ (std::hash<std::wstring>()(k.family) << 1);
        h ^= (static_cast<size_t>(k.size_q) * 2654435761u);
        h ^= (static_cast<size_t>(k.weight) << 3) ^ (static_cast<size_t>(k.halign) << 7) ^
             (static_cast<size_t>(k.valign) << 9) ^ (k.no_wrap ? 131u : 0u);
        return h;
    }
};

IDWriteTextFormat* get_sb_format(
    IDWriteFactory* dwrite,
    const wchar_t* family,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    DWRITE_TEXT_ALIGNMENT halign,
    DWRITE_PARAGRAPH_ALIGNMENT valign,
    bool no_wrap
);

std::unordered_map<FmtKey, winrt::com_ptr<IDWriteTextFormat>, FmtHash>& sb_fmt_cache() {
    thread_local std::unordered_map<FmtKey, winrt::com_ptr<IDWriteTextFormat>, FmtHash> cache;
    return cache;
}

IDWriteTextFormat* get_sb_format(
    IDWriteFactory* dwrite,
    const wchar_t* family,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    DWRITE_TEXT_ALIGNMENT halign,
    DWRITE_PARAGRAPH_ALIGNMENT valign,
    bool no_wrap
) {
    auto& cache = sb_fmt_cache();
    if (cache.size() > 256) cache.clear();
    int sq = std::max(8, static_cast<int>(std::round(size_px * 2.0f)));
    FmtKey key{ dwrite, family ? std::wstring(family) : L"Segoe UI", sq, static_cast<int>(weight),
                static_cast<int>(halign), static_cast<int>(valign), no_wrap };
    auto it = cache.find(key);
    if (it != cache.end()) return it->second.get();

    winrt::com_ptr<IDWriteTextFormat> fmt;
    HRESULT hr = dwrite->CreateTextFormat(
        key.family.c_str(),
        nullptr,
        weight,
        DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        static_cast<float>(sq) * 0.5f,
        L"en-US",
        fmt.put()
    );
    if (FAILED(hr) || !fmt) return nullptr;
    fmt->SetTextAlignment(halign);
    fmt->SetParagraphAlignment(valign);
    fmt->SetWordWrapping(no_wrap ? DWRITE_WORD_WRAPPING_NO_WRAP : DWRITE_WORD_WRAPPING_WRAP);
    if (no_wrap) {
        DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
        winrt::com_ptr<IDWriteInlineObject> ellipsis;
        if (SUCCEEDED(dwrite->CreateEllipsisTrimmingSign(fmt.get(), ellipsis.put()))) {
            fmt->SetTrimming(&trim, ellipsis.get());
        }
    }
    auto* raw = fmt.get();
    cache.emplace(std::move(key), std::move(fmt));
    return raw;
}

int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return 0;
}

bool pt_in_rect(float x, float y, const D2D1_RECT_F& r) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

} // namespace

void sb_release_dc_brush() {
    auto& h = shared_sb_brush();
    h.brush = nullptr;
    h.dc = nullptr;
}

ID2D1StrokeStyle* sb_get_round_stroke(ID2D1DeviceContext* dc) {
    if (!dc) return nullptr;
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return nullptr;
    auto& h = shared_sb_brush();
    if (h.factory != factory.get() || !h.round_stroke) {
        h.round_stroke = nullptr;
        h.factory = factory.get();
        D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
            D2D1_LINE_JOIN_ROUND, 4.0f, D2D1_DASH_STYLE_SOLID, 0.0f
        );
        factory->CreateStrokeStyle(props, nullptr, 0, h.round_stroke.put());
    }
    return h.round_stroke.get();
}

void sb_clear_render_caches() {
    sb_release_dc_brush();
    auto& h = shared_sb_brush();
    h.round_stroke = nullptr;
    h.factory = nullptr;
    sb_fmt_cache().clear();
}

D2D1_COLOR_F parse_standby_hex(const std::string& hex, float alpha) {
    std::string s = hex;
    if (!s.empty() && s[0] == '#') s.erase(s.begin());
    if (s.size() == 3) {
        s = { s[0], s[0], s[1], s[1], s[2], s[2] };
    }
    if (s.size() < 6) {
        return D2D1::ColorF(0.96f, 0.96f, 0.97f, alpha);
    }
    int r = hex_nibble(s[0]) * 16 + hex_nibble(s[1]);
    int g = hex_nibble(s[2]) * 16 + hex_nibble(s[3]);
    int b = hex_nibble(s[4]) * 16 + hex_nibble(s[5]);
    return D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, alpha);
}

D2D1_COLOR_F sb_with_alpha(D2D1_COLOR_F c, float alpha) {
    c.a *= std::clamp(alpha, 0.0f, 1.0f);
    return c;
}

float sb_color_luma(D2D1_COLOR_F c) {
    return std::clamp(0.299f * c.r + 0.587f * c.g + 0.114f * c.b, 0.0f, 1.0f);
}

StandbyPalette resolve_standby_palette(const StandbyConfig& cfg, bool night) {
    StandbyPalette p{};
    p.night = night;
    p.bg = D2D1::ColorF(0.0f, 0.0f, 0.0f, 1.0f);
    if (night) {
        p.card_bg = D2D1::ColorF(0x12 / 255.0f, 0x06 / 255.0f, 0x07 / 255.0f, 1.0f);
        p.card_border = D2D1::ColorF(1.0f, 69.0f / 255.0f, 58.0f / 255.0f, 0.26f);
        p.hud_bg = D2D1::ColorF(18.0f / 255.0f, 6.0f / 255.0f, 7.0f / 255.0f, 0.88f);
        p.text_primary = D2D1::ColorF(1.0f, 69.0f / 255.0f, 58.0f / 255.0f, 1.0f);   // #ff453a
        p.text_secondary = D2D1::ColorF(1.0f, 105.0f / 255.0f, 97.0f / 255.0f, 1.0f); // #ff6961
        p.accent = p.text_primary;
        p.muted_chip_bg = D2D1::ColorF(1.0f, 69.0f / 255.0f, 58.0f / 255.0f, 0.14f);
        p.control_bg = D2D1::ColorF(1.0f, 69.0f / 255.0f, 58.0f / 255.0f, 0.18f);
        p.amber = p.text_primary;
        p.green = p.text_primary;
        p.blue = p.text_primary;
        p.sky = p.text_primary;
        p.red = p.text_primary;
    } else {
        p.card_bg = D2D1::ColorF(22.0f / 255.0f, 22.0f / 255.0f, 27.0f / 255.0f, 0.88f);
        p.card_border = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f);
        p.hud_bg = D2D1::ColorF(18.0f / 255.0f, 18.0f / 255.0f, 22.0f / 255.0f, 0.78f);
        p.text_primary = D2D1::ColorF(245.0f / 255.0f, 245.0f / 255.0f, 247.0f / 255.0f, 1.0f); // #f5f5f7
        p.text_secondary = D2D1::ColorF(168.0f / 255.0f, 168.0f / 255.0f, 179.0f / 255.0f, 1.0f); // #a8a8b3
        p.accent = parse_standby_hex(cfg.clock_accent.empty() ? "#f5f5f7" : cfg.clock_accent, 1.0f);
        p.muted_chip_bg = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.08f);
        p.control_bg = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f);
        p.amber = D2D1::ColorF(1.0f, 159.0f / 255.0f, 10.0f / 255.0f, 1.0f);       // #ff9f0a
        p.green = D2D1::ColorF(48.0f / 255.0f, 209.0f / 255.0f, 88.0f / 255.0f, 1.0f); // #30d158
        p.blue = D2D1::ColorF(10.0f / 255.0f, 132.0f / 255.0f, 1.0f, 1.0f);        // #0a84ff
        p.sky = D2D1::ColorF(50.0f / 255.0f, 173.0f / 255.0f, 230.0f / 255.0f, 1.0f); // #32ade6
        p.red = D2D1::ColorF(1.0f, 69.0f / 255.0f, 58.0f / 255.0f, 1.0f);          // #ff453a
    }
    return p;
}

std::wstring sb_utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

void sb_draw_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& text,
    const wchar_t* family,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rect,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT halign,
    DWRITE_PARAGRAPH_ALIGNMENT valign,
    bool no_wrap,
    bool no_snap
) {
    if (!dc || !dwrite || text.empty() || color.a <= 0.002f) return;
    auto* fmt = get_sb_format(dwrite, family, size_px, weight, halign, valign, no_wrap);
    if (!fmt) return;
    auto* br = get_sb_brush(dc, color);
    if (!br) return;
    D2D1_DRAW_TEXT_OPTIONS opts = D2D1_DRAW_TEXT_OPTIONS_CLIP;
    if (no_snap) opts |= D2D1_DRAW_TEXT_OPTIONS_NO_SNAP;
    dc->DrawTextW(text.c_str(), static_cast<UINT32>(text.size()), fmt, rect, br, opts);
}

float sb_measure_text_width(
    IDWriteFactory* dwrite,
    const std::wstring& text,
    const wchar_t* family,
    float size_px,
    DWRITE_FONT_WEIGHT weight
) {
    if (!dwrite || text.empty()) return 0.0f;
    auto* fmt = get_sb_format(dwrite, family, size_px, weight, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true);
    if (!fmt) return 0.0f;
    winrt::com_ptr<IDWriteTextLayout> layout;
    if (FAILED(dwrite->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), fmt, 4000.0f, 400.0f, layout.put())) || !layout) {
        return 0.0f;
    }
    DWRITE_TEXT_METRICS m{};
    if (FAILED(layout->GetMetrics(&m))) return 0.0f;
    return m.widthIncludingTrailingWhitespace;
}

void sb_fill_round_rect(ID2D1DeviceContext* dc, const D2D1_RECT_F& r, float radius, D2D1_COLOR_F color) {
    if (!dc || color.a <= 0.002f) return;
    if (auto* br = get_sb_brush(dc, color)) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(r, radius, radius), br);
    }
}

void sb_stroke_round_rect(ID2D1DeviceContext* dc, const D2D1_RECT_F& r, float radius, D2D1_COLOR_F color, float stroke_w) {
    if (!dc || color.a <= 0.002f) return;
    if (auto* br = get_sb_brush(dc, color)) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(r, radius, radius), br, stroke_w);
    }
}

void sb_fill_circle(ID2D1DeviceContext* dc, float cx, float cy, float r, D2D1_COLOR_F color) {
    if (!dc || color.a <= 0.002f) return;
    if (auto* br = get_sb_brush(dc, color)) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br);
    }
}

void sb_stroke_circle(ID2D1DeviceContext* dc, float cx, float cy, float r, D2D1_COLOR_F color, float stroke_w) {
    if (!dc || color.a <= 0.002f) return;
    if (auto* br = get_sb_brush(dc, color)) {
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br, stroke_w);
    }
}

void sb_draw_icon(ID2D1DeviceContext* dc, StandbyIcon icon, float cx, float cy, float size, D2D1_COLOR_F color, float stroke_w) {
    if (!dc || color.a <= 0.002f) return;
    auto* br = get_sb_brush(dc, color);
    if (!br) return;
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    auto* rs = sb_get_round_stroke(dc);
    const float s = size * 0.5f;
    const float sw = std::max(stroke_w, size * 0.085f);

    switch (icon) {
        case StandbyIcon::LayoutGrid: {
            const float outer = s * 0.88f;
            const float g = s * 0.16f;
            const float cell = outer - g;
            const float r = std::max(1.2f, cell * 0.28f);
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - outer, cy - outer, cx - g, cy - g), r, r), br, stroke_w, rs);
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + g, cy - outer, cx + outer, cy - g), r, r), br, stroke_w, rs);
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - outer, cy + g, cx - g, cy + outer), r, r), br, stroke_w, rs);
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + g, cy + g, cx + outer, cy + outer), r, r), br, stroke_w, rs);
            break;
        }
        case StandbyIcon::Clock: {
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), s * 0.88f, s * 0.88f), br, stroke_w, rs);
            const D2D1_POINT_2F hands[3] = {
                D2D1::Point2F(cx, cy - s * 0.48f),
                D2D1::Point2F(cx, cy),
                D2D1::Point2F(cx + s * 0.36f, cy + s * 0.20f),
            };
            draw_sb_open_polyline(dc, factory.get(), br, rs, hands, 3, stroke_w);
            break;
        }
        case StandbyIcon::Timer: {
            const float dy = cy + s * 0.12f;
            const float dr = s * 0.72f;
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, dy), dr, dr), br, stroke_w, rs);
            // Top crown + connecting neck + angled side pusher (SF Symbols stopwatch)
            dc->DrawLine(D2D1::Point2F(cx - s * 0.26f, dy - dr - s * 0.26f), D2D1::Point2F(cx + s * 0.26f, dy - dr - s * 0.26f), br, stroke_w, rs);
            dc->DrawLine(D2D1::Point2F(cx, dy - dr - s * 0.24f), D2D1::Point2F(cx, dy - dr), br, stroke_w * 0.9f, rs);
            dc->DrawLine(D2D1::Point2F(cx + dr * 0.72f, dy - dr * 0.72f), D2D1::Point2F(cx + dr * 0.96f, dy - dr * 0.96f), br, stroke_w, rs);
            dc->DrawLine(D2D1::Point2F(cx, dy), D2D1::Point2F(cx + dr * 0.40f, dy - dr * 0.34f), br, stroke_w, rs);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, dy), std::max(1.1f, s * 0.12f), std::max(1.1f, s * 0.12f)), br);
            break;
        }
        case StandbyIcon::Music: {
            const float stem_w = std::max(1.5f, sw * 0.95f);
            const float lx = cx - s * 0.24f;
            const float rx = cx + s * 0.62f;
            const float ly_bot = cy + s * 0.54f;
            const float ry_bot = cy + s * 0.34f;
            const float ly_top = cy - s * 0.54f;
            const float ry_top = cy - s * 0.76f;
            const float beam_h = std::max(2.2f, s * 0.24f);

            // Filled angled parallelogram top beam (SF Symbols music.notes)
            if (factory) {
                winrt::com_ptr<ID2D1PathGeometry> beam;
                if (SUCCEEDED(factory->CreatePathGeometry(beam.put())) && beam) {
                    winrt::com_ptr<ID2D1GeometrySink> sink;
                    if (SUCCEEDED(beam->Open(sink.put())) && sink) {
                        const D2D1_POINT_2F bpts[4] = {
                            D2D1::Point2F(lx - stem_w * 0.5f, ly_top),
                            D2D1::Point2F(rx + stem_w * 0.5f, ry_top),
                            D2D1::Point2F(rx + stem_w * 0.5f, ry_top + beam_h),
                            D2D1::Point2F(lx - stem_w * 0.5f, ly_top + beam_h),
                        };
                        sink->BeginFigure(bpts[0], D2D1_FIGURE_BEGIN_FILLED);
                        sink->AddLines(&bpts[1], 3);
                        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        sink->Close();
                        dc->FillGeometry(beam.get(), br);
                    }
                }
            }
            dc->DrawLine(D2D1::Point2F(lx, ly_bot), D2D1::Point2F(lx, ly_top + beam_h * 0.35f), br, stem_w, rs);
            dc->DrawLine(D2D1::Point2F(rx, ry_bot), D2D1::Point2F(rx, ry_top + beam_h * 0.35f), br, stem_w, rs);

            D2D1_MATRIX_3X2_F saved{};
            dc->GetTransform(&saved);
            auto draw_head = [&](float hx, float hy) {
                dc->SetTransform(D2D1::Matrix3x2F::Rotation(-18.0f, D2D1::Point2F(hx, hy)) * saved);
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(hx, hy), s * 0.29f, s * 0.21f), br);
            };
            draw_head(lx - s * 0.22f, ly_bot + s * 0.04f);
            draw_head(rx - s * 0.22f, ry_bot + s * 0.04f);
            dc->SetTransform(saved);
            break;
        }
        case StandbyIcon::CloudSun: {
            sb_draw_weather_icon(dc, 2, false, cx, cy, size, color, true);
            break;
        }
        case StandbyIcon::Moon: {
            if (factory) {
                const float r = s * 0.80f;
                winrt::com_ptr<ID2D1EllipseGeometry> outer, cut;
                factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(cx - s * 0.04f, cy), r, r), outer.put());
                factory->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.40f, cy - r * 0.28f), r * 0.84f, r * 0.84f), cut.put());
                winrt::com_ptr<ID2D1PathGeometry> crescent;
                if (outer && cut && SUCCEEDED(factory->CreatePathGeometry(crescent.put())) && crescent) {
                    winrt::com_ptr<ID2D1GeometrySink> sink;
                    if (SUCCEEDED(crescent->Open(sink.put())) && sink) {
                        HRESULT hr = outer->CombineWithGeometry(cut.get(), D2D1_COMBINE_MODE_EXCLUDE, nullptr, sink.get());
                        sink->Close();
                        if (SUCCEEDED(hr)) {
                            dc->FillGeometry(crescent.get(), br);
                        }
                    }
                }
            }
            break;
        }
        case StandbyIcon::Sun: {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), s * 0.42f, s * 0.42f), br);
            for (int k = 0; k < 8; ++k) {
                float a = static_cast<float>(k) * (kPi / 4.0f);
                dc->DrawLine(
                    D2D1::Point2F(cx + std::cos(a) * s * 0.66f, cy + std::sin(a) * s * 0.66f),
                    D2D1::Point2F(cx + std::cos(a) * s * 0.94f, cy + std::sin(a) * s * 0.94f),
                    br, stroke_w, rs
                );
            }
            break;
        }
        case StandbyIcon::Settings: {
            // Continuous 8-tooth SF Symbols gearshape silhouette
            if (factory) {
                winrt::com_ptr<ID2D1PathGeometry> gear;
                if (SUCCEEDED(factory->CreatePathGeometry(gear.put())) && gear) {
                    winrt::com_ptr<ID2D1GeometrySink> sink;
                    if (SUCCEEDED(gear->Open(sink.put())) && sink) {
                        constexpr int kTeeth = 8;
                        const float r_in = s * 0.66f;
                        const float r_out = s * 0.94f;
                        const float step = (2.0f * kPi) / static_cast<float>(kTeeth);
                        auto pt_at = [&](float ang, float rad) {
                            return D2D1::Point2F(cx + std::cos(ang) * rad, cy + std::sin(ang) * rad);
                        };
                        for (int i = 0; i < kTeeth; ++i) {
                            float a0 = static_cast<float>(i) * step;
                            D2D1_POINT_2F p0 = pt_at(a0 - step * 0.18f, r_out);
                            D2D1_POINT_2F p1 = pt_at(a0 + step * 0.18f, r_out);
                            D2D1_POINT_2F p2 = pt_at(a0 + step * 0.32f, r_in);
                            D2D1_POINT_2F p3 = pt_at(a0 + step * 0.68f, r_in);
                            if (i == 0) sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
                            else sink->AddLine(p0);
                            sink->AddLine(p1);
                            sink->AddLine(p2);
                            sink->AddLine(p3);
                        }
                        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        sink->Close();
                        dc->DrawGeometry(gear.get(), br, stroke_w * 0.92f, rs);
                    }
                }
            }
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), s * 0.30f, s * 0.30f), br, stroke_w * 0.95f, rs);
            break;
        }
        case StandbyIcon::CloseX: {
            const float d = s * 0.60f;
            dc->DrawLine(D2D1::Point2F(cx - d, cy - d), D2D1::Point2F(cx + d, cy + d), br, stroke_w, rs);
            dc->DrawLine(D2D1::Point2F(cx + d, cy - d), D2D1::Point2F(cx - d, cy + d), br, stroke_w, rs);
            break;
        }
        case StandbyIcon::ChevronUp: {
            const D2D1_POINT_2F pts[3] = {
                D2D1::Point2F(cx - s * 0.54f, cy + s * 0.20f),
                D2D1::Point2F(cx, cy - s * 0.30f),
                D2D1::Point2F(cx + s * 0.54f, cy + s * 0.20f),
            };
            draw_sb_open_polyline(dc, factory.get(), br, rs, pts, 3, stroke_w);
            break;
        }
        case StandbyIcon::ChevronDown: {
            const D2D1_POINT_2F pts[3] = {
                D2D1::Point2F(cx - s * 0.54f, cy - s * 0.20f),
                D2D1::Point2F(cx, cy + s * 0.30f),
                D2D1::Point2F(cx + s * 0.54f, cy - s * 0.20f),
            };
            draw_sb_open_polyline(dc, factory.get(), br, rs, pts, 3, stroke_w);
            break;
        }
        case StandbyIcon::Play: {
            draw_sb_rounded_triangle(
                dc, factory.get(), br,
                D2D1::Point2F(cx - s * 0.38f, cy - s * 0.64f),
                D2D1::Point2F(cx + s * 0.70f, cy),
                D2D1::Point2F(cx - s * 0.38f, cy + s * 0.64f),
                std::max(1.6f, s * 0.22f)
            );
            break;
        }
        case StandbyIcon::Pause: {
            const float bw = s * 0.35f;
            const float bh = s * 1.24f;
            const float rad = bw * 0.44f;
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - s * 0.52f, cy - bh * 0.5f, cx - s * 0.52f + bw, cy + bh * 0.5f), rad, rad), br);
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + s * 0.17f, cy - bh * 0.5f, cx + s * 0.17f + bw, cy + bh * 0.5f), rad, rad), br);
            break;
        }
        case StandbyIcon::SkipBack: {
            const float bw = s * 0.22f;
            const float bh = s * 1.12f;
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - s * 0.74f, cy - bh * 0.5f, cx - s * 0.74f + bw, cy + bh * 0.5f), bw * 0.45f, bw * 0.45f), br);
            draw_sb_rounded_triangle(
                dc, factory.get(), br,
                D2D1::Point2F(cx + s * 0.68f, cy - s * 0.58f),
                D2D1::Point2F(cx - s * 0.38f, cy),
                D2D1::Point2F(cx + s * 0.68f, cy + s * 0.58f),
                std::max(1.4f, s * 0.18f)
            );
            break;
        }
        case StandbyIcon::SkipForward: {
            const float bw = s * 0.22f;
            const float bh = s * 1.12f;
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + s * 0.52f, cy - bh * 0.5f, cx + s * 0.52f + bw, cy + bh * 0.5f), bw * 0.45f, bw * 0.45f), br);
            draw_sb_rounded_triangle(
                dc, factory.get(), br,
                D2D1::Point2F(cx - s * 0.68f, cy - s * 0.58f),
                D2D1::Point2F(cx + s * 0.38f, cy),
                D2D1::Point2F(cx - s * 0.68f, cy + s * 0.58f),
                std::max(1.4f, s * 0.18f)
            );
            break;
        }
        case StandbyIcon::RotateCcw: {
            if (factory) {
                const float r = s * 0.72f;
                // Crisp SF Symbols arrow.counterclockwise: 300-deg arc + tucked upper-left chevron
                const float a_start = -150.0f * (kPi / 180.0f);
                const float a_end = 150.0f * (kPi / 180.0f);
                const D2D1_POINT_2F p_start = D2D1::Point2F(cx + std::cos(a_start) * r, cy + std::sin(a_start) * r);
                const D2D1_POINT_2F p_end = D2D1::Point2F(cx + std::cos(a_end) * r, cy + std::sin(a_end) * r);

                winrt::com_ptr<ID2D1PathGeometry> arc_geo;
                if (SUCCEEDED(factory->CreatePathGeometry(arc_geo.put())) && arc_geo) {
                    winrt::com_ptr<ID2D1GeometrySink> sink;
                    if (SUCCEEDED(arc_geo->Open(sink.put())) && sink) {
                        sink->BeginFigure(p_start, D2D1_FIGURE_BEGIN_HOLLOW);
                        D2D1_ARC_SEGMENT seg{};
                        seg.point = p_end;
                        seg.size = D2D1::SizeF(r, r);
                        seg.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                        seg.arcSize = D2D1_ARC_SIZE_LARGE;
                        sink->AddArc(seg);
                        sink->EndFigure(D2D1_FIGURE_END_OPEN);
                        sink->Close();
                        dc->DrawGeometry(arc_geo.get(), br, stroke_w, rs);
                    }
                }
                const float ah = s * 0.36f;
                const D2D1_POINT_2F arrow[3] = {
                    D2D1::Point2F(p_start.x - ah * 0.08f, p_start.y - ah * 0.96f),
                    p_start,
                    D2D1::Point2F(p_start.x + ah * 0.94f, p_start.y - ah * 0.04f),
                };
                draw_sb_open_polyline(dc, factory.get(), br, rs, arrow, 3, stroke_w);
            }
            break;
        }
        case StandbyIcon::MapPin: {
            // Unified SF Symbols teardrop map pin with smooth tangent curves + center hole
            if (factory) {
                winrt::com_ptr<ID2D1PathGeometry> pin;
                if (SUCCEEDED(factory->CreatePathGeometry(pin.put())) && pin) {
                    winrt::com_ptr<ID2D1GeometrySink> sink;
                    if (SUCCEEDED(pin->Open(sink.put())) && sink) {
                        const float pr = s * 0.56f;
                        const float py = cy - s * 0.22f;
                        const D2D1_POINT_2F p_l = D2D1::Point2F(cx - pr, py);
                        const D2D1_POINT_2F p_r = D2D1::Point2F(cx + pr, py);
                        const D2D1_POINT_2F p_tip = D2D1::Point2F(cx, cy + s * 0.88f);
                        sink->BeginFigure(p_l, D2D1_FIGURE_BEGIN_HOLLOW);
                        D2D1_ARC_SEGMENT top_arc{};
                        top_arc.point = p_r;
                        top_arc.size = D2D1::SizeF(pr, pr);
                        top_arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                        top_arc.arcSize = D2D1_ARC_SIZE_SMALL;
                        sink->AddArc(top_arc);
                        sink->AddBezier(D2D1::BezierSegment(
                            D2D1::Point2F(cx + pr, py + s * 0.44f),
                            D2D1::Point2F(cx + s * 0.22f, cy + s * 0.66f),
                            p_tip));
                        sink->AddBezier(D2D1::BezierSegment(
                            D2D1::Point2F(cx - s * 0.22f, cy + s * 0.66f),
                            D2D1::Point2F(cx - pr, py + s * 0.44f),
                            p_l));
                        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        sink->Close();
                        dc->DrawGeometry(pin.get(), br, stroke_w, rs);
                    }
                }
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy - s * 0.22f), s * 0.20f, s * 0.20f), br);
            }
            break;
        }
        case StandbyIcon::Droplets: {
            // Single seamless SF Symbols drop.fill teardrop path (zero overlapping circle seam)
            if (factory) {
                winrt::com_ptr<ID2D1PathGeometry> drop;
                if (SUCCEEDED(factory->CreatePathGeometry(drop.put())) && drop) {
                    winrt::com_ptr<ID2D1GeometrySink> sink;
                    if (SUCCEEDED(drop->Open(sink.put())) && sink) {
                        const float r = s * 0.56f;
                        const float by = cy + s * 0.26f;
                        const D2D1_POINT_2F tip = D2D1::Point2F(cx, cy - s * 0.86f);
                        const D2D1_POINT_2F p_r = D2D1::Point2F(cx + r, by);
                        const D2D1_POINT_2F p_l = D2D1::Point2F(cx - r, by);
                        sink->BeginFigure(tip, D2D1_FIGURE_BEGIN_FILLED);
                        sink->AddBezier(D2D1::BezierSegment(
                            D2D1::Point2F(cx + s * 0.14f, cy - s * 0.46f),
                            D2D1::Point2F(cx + r, by - s * 0.34f),
                            p_r));
                        D2D1_ARC_SEGMENT bot{};
                        bot.point = p_l;
                        bot.size = D2D1::SizeF(r, r);
                        bot.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                        bot.arcSize = D2D1_ARC_SIZE_SMALL;
                        sink->AddArc(bot);
                        sink->AddBezier(D2D1::BezierSegment(
                            D2D1::Point2F(cx - r, by - s * 0.34f),
                            D2D1::Point2F(cx - s * 0.14f, cy - s * 0.46f),
                            tip));
                        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        sink->Close();
                        dc->FillGeometry(drop.get(), br);
                    }
                }
            }
            break;
        }
        case StandbyIcon::Cpu: {
            const float outer_r = std::max(1.8f, s * 0.26f);
            const float inner_r = std::max(1.0f, s * 0.14f);
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - s * 0.58f, cy - s * 0.58f, cx + s * 0.58f, cy + s * 0.58f), outer_r, outer_r), br, stroke_w, rs);
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - s * 0.24f, cy - s * 0.24f, cx + s * 0.24f, cy + s * 0.24f), inner_r, inner_r), br);
            for (float off : { -0.26f, 0.26f }) {
                dc->DrawLine(D2D1::Point2F(cx + s * off, cy - s * 0.58f), D2D1::Point2F(cx + s * off, cy - s * 0.90f), br, stroke_w * 0.85f, rs);
                dc->DrawLine(D2D1::Point2F(cx + s * off, cy + s * 0.58f), D2D1::Point2F(cx + s * off, cy + s * 0.90f), br, stroke_w * 0.85f, rs);
                dc->DrawLine(D2D1::Point2F(cx - s * 0.58f, cy + s * off), D2D1::Point2F(cx - s * 0.90f, cy + s * off), br, stroke_w * 0.85f, rs);
                dc->DrawLine(D2D1::Point2F(cx + s * 0.58f, cy + s * off), D2D1::Point2F(cx + s * 0.90f, cy + s * off), br, stroke_w * 0.85f, rs);
            }
            break;
        }
        case StandbyIcon::Battery:
        case StandbyIcon::BatteryCharging: {
            sb_draw_battery_icon(dc, 100, icon == StandbyIcon::BatteryCharging, cx, cy, size * 1.45f, color, true);
            break;
        }
        case StandbyIcon::Check: {
            const D2D1_POINT_2F pts[3] = {
                D2D1::Point2F(cx - s * 0.54f, cy + s * 0.04f),
                D2D1::Point2F(cx - s * 0.14f, cy + s * 0.46f),
                D2D1::Point2F(cx + s * 0.58f, cy - s * 0.42f),
            };
            draw_sb_open_polyline(dc, factory.get(), br, rs, pts, 3, stroke_w);
            break;
        }
    }
}

void sb_draw_eq_bars(ID2D1DeviceContext* dc, float x, float cy, float bar_w, float max_h, float phase, bool animate, D2D1_COLOR_F color) {
    if (!dc || color.a <= 0.002f) return;
    static constexpr float kPhaseOff[3] = { 0.0f, 1.4f, 2.8f };
    for (int i = 0; i < 3; ++i) {
        float h_frac = animate
            ? (0.28f + 0.72f * (0.5f + 0.5f * std::sin(phase * 7.8f + kPhaseOff[i])))
            : (i == 1 ? 0.65f : 0.36f);
        float bh = std::max(2.5f, max_h * h_frac);
        float bx = x + static_cast<float>(i) * (bar_w + 2.2f);
        sb_fill_round_rect(dc, D2D1::RectF(bx, cy - bh * 0.5f, bx + bar_w, cy + bh * 0.5f), bar_w * 0.5f, color);
    }
}

std::string sb_format_date_long(const StandbyFrameInput& in, bool is_id, bool short_month) {
    static constexpr const char* kDaysEn[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    static constexpr const char* kDaysId[7] = { "Minggu", "Senin", "Selasa", "Rabu", "Kamis", "Jumat", "Sabtu" };
    static constexpr const char* kMonLongEn[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    static constexpr const char* kMonShortEn[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    static constexpr const char* kMonLongId[12] = { "Januari", "Februari", "Maret", "April", "Mei", "Juni", "Juli", "Agustus", "September", "Oktober", "November", "Desember" };
    static constexpr const char* kMonShortId[12] = { "Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des" };

    int wd = std::clamp(in.local_wday, 0, 6);
    int mo = std::clamp(in.local_month - 1, 0, 11);
    const char* dname = is_id ? kDaysId[wd] : kDaysEn[wd];
    const char* mname = is_id ? (short_month ? kMonShortId[mo] : kMonLongId[mo])
                              : (short_month ? kMonShortEn[mo] : kMonLongEn[mo]);
    char buf[96]{};
    std::snprintf(buf, sizeof(buf), "%s, %d %s", dname, in.local_day, mname);
    return buf;
}

std::string sb_format_mmss(int total_sec) {
    int s = std::max(0, total_sec);
    char buf[24]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d", s / 60, s % 60);
    return buf;
}

std::string sb_prayer_name(int index, bool is_id) {
    static constexpr const char* kEn[5] = { "Fajr", "Dhuhr", "Asr", "Maghrib", "Isha" };
    static constexpr const char* kId[5] = { "Subuh", "Dzuhur", "Ashar", "Maghrib", "Isya" };
    int i = std::clamp(index, 0, 4);
    return is_id ? kId[i] : kEn[i];
}

int sb_find_next_prayer(const StandbyDataState& data, int now_min, int& out_diff_min) {
    for (int i = 0; i < 5; ++i) {
        if (data.prayer_mins[i] > now_min) {
            out_diff_min = data.prayer_mins[i] - now_min;
            return i;
        }
    }
    out_diff_min = (1440 - now_min) + data.prayer_mins[0];
    return 0;
}

std::string sb_format_countdown(int diff_min, bool is_id) {
    int m = std::max(0, diff_min);
    int h = m / 60;
    int r = m % 60;
    char buf[48]{};
    if (h > 0 && r > 0) {
        std::snprintf(buf, sizeof(buf), is_id ? "%dj %dm" : "%dh %dm", h, r);
    } else if (h > 0) {
        std::snprintf(buf, sizeof(buf), is_id ? "%d jam" : "%dh", h);
    } else {
        std::snprintf(buf, sizeof(buf), is_id ? "%d mnt" : "%dm", r);
    }
    return buf;
}

namespace {

void draw_sb_liquid_glass_pill(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& r,
    float radius,
    bool night,
    bool light_bg,
    bool hovered,
    float alpha
) {
    if (!dc || alpha <= 0.004f) return;
    const float w = r.right - r.left;
    const float h = r.bottom - r.top;
    if (w <= 2.0f || h <= 2.0f) return;

    // 1. Subtle ambient shadow halo so clear glass floats cleanly off the StandBy canvas
    D2D1_RECT_F sh_rc = D2D1::RectF(r.left, r.top + 2.0f, r.right, r.bottom + 3.5f);
    float sh_a = night ? 0.22f : (light_bg ? 0.08f : 0.16f);
    sb_fill_round_rect(dc, sh_rc, radius + 1.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, sh_a * alpha));

    // 2. Ultra-clear transparent glass body (adapts automatically between dark and light/white backdrops)
    D2D1_GRADIENT_STOP body_stops[3]{};
    if (night) {
        float lift = hovered ? 0.05f : 0.0f;
        body_stops[0] = { 0.0f,  D2D1::ColorF(1.0f, 0.36f, 0.32f, (0.11f + lift) * alpha) };
        body_stops[1] = { 0.50f, D2D1::ColorF(0.28f, 0.05f, 0.06f, (0.14f + lift * 0.6f) * alpha) };
        body_stops[2] = { 1.0f,  D2D1::ColorF(0.14f, 0.03f, 0.04f, (0.18f + lift * 0.6f) * alpha) };
    } else if (light_bg) {
        float lift = hovered ? 0.08f : 0.0f;
        body_stops[0] = { 0.0f,  D2D1::ColorF(1.0f, 1.0f, 1.0f, (0.44f + lift) * alpha) };
        body_stops[1] = { 0.50f, D2D1::ColorF(0.94f, 0.96f, 1.0f, (0.24f + lift * 0.5f) * alpha) };
        body_stops[2] = { 1.0f,  D2D1::ColorF(0.88f, 0.92f, 0.98f, (0.30f + lift * 0.5f) * alpha) };
    } else {
        float lift = hovered ? 0.06f : 0.0f;
        body_stops[0] = { 0.0f,  D2D1::ColorF(1.0f, 1.0f, 1.0f, (0.11f + lift) * alpha) };
        body_stops[1] = { 0.50f, D2D1::ColorF(0.85f, 0.90f, 1.0f, (0.055f + lift * 0.5f) * alpha) };
        body_stops[2] = { 1.0f,  D2D1::ColorF(1.0f, 1.0f, 1.0f, (0.085f + lift * 0.5f) * alpha) };
    }
    winrt::com_ptr<ID2D1GradientStopCollection> body_col;
    winrt::com_ptr<ID2D1LinearGradientBrush> body_br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(body_stops, 3, body_col.put())) && body_col &&
        SUCCEEDED(dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.left, r.top), D2D1::Point2F(r.left, r.bottom)),
            body_col.get(), body_br.put())) && body_br) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(r, radius, radius), body_br.get());
    }

    // 3. Thin inner refractive edge highlight
    D2D1_RECT_F inner_rc = D2D1::RectF(r.left + 1.0f, r.top + 1.0f, r.right - 1.0f, r.bottom - 1.0f);
    float inner_r = std::max(2.0f, radius - 1.0f);
    D2D1_GRADIENT_STOP inner_stops[3]{};
    if (night) {
        inner_stops[0] = { 0.0f,  D2D1::ColorF(1.0f, 0.52f, 0.48f, 0.20f * alpha) };
        inner_stops[1] = { 0.35f, D2D1::ColorF(1.0f, 0.42f, 0.38f, 0.0f) };
        inner_stops[2] = { 1.0f,  D2D1::ColorF(1.0f, 0.45f, 0.40f, 0.09f * alpha) };
    } else if (light_bg) {
        inner_stops[0] = { 0.0f,  D2D1::ColorF(1.0f, 1.0f, 1.0f, (hovered ? 0.80f : 0.68f) * alpha) };
        inner_stops[1] = { 0.40f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) };
        inner_stops[2] = { 1.0f,  D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.34f * alpha) };
    } else {
        inner_stops[0] = { 0.0f,  D2D1::ColorF(1.0f, 1.0f, 1.0f, (hovered ? 0.28f : 0.22f) * alpha) };
        inner_stops[1] = { 0.35f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) };
        inner_stops[2] = { 1.0f,  D2D1::ColorF(0.88f, 0.94f, 1.0f, 0.10f * alpha) };
    }
    winrt::com_ptr<ID2D1GradientStopCollection> inner_col;
    winrt::com_ptr<ID2D1LinearGradientBrush> inner_br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(inner_stops, 3, inner_col.put())) && inner_col &&
        SUCCEEDED(dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(inner_rc.left, inner_rc.top), D2D1::Point2F(inner_rc.left, inner_rc.bottom)),
            inner_col.get(), inner_br.put())) && inner_br) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(inner_rc, inner_r, inner_r), inner_br.get(), 1.0f);
    }

    // 4. Outer prismatic refractive glass rim (dark hairline on light/white backdrops so pill stays sharp)
    D2D1_GRADIENT_STOP rim_stops[3]{};
    if (night) {
        rim_stops[0] = { 0.0f, D2D1::ColorF(1.0f, 0.48f, 0.43f, 0.44f * alpha) };
        rim_stops[1] = { 0.5f, D2D1::ColorF(1.0f, 0.28f, 0.24f, 0.14f * alpha) };
        rim_stops[2] = { 1.0f, D2D1::ColorF(1.0f, 0.48f, 0.43f, 0.28f * alpha) };
    } else if (light_bg) {
        rim_stops[0] = { 0.0f, D2D1::ColorF(0.06f, 0.08f, 0.14f, (hovered ? 0.26f : 0.19f) * alpha) };
        rim_stops[1] = { 0.5f, D2D1::ColorF(0.06f, 0.08f, 0.14f, 0.10f * alpha) };
        rim_stops[2] = { 1.0f, D2D1::ColorF(0.06f, 0.08f, 0.14f, 0.20f * alpha) };
    } else {
        rim_stops[0] = { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, (hovered ? 0.54f : 0.42f) * alpha) };
        rim_stops[1] = { 0.5f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f * alpha) };
        rim_stops[2] = { 1.0f, D2D1::ColorF(0.86f, 0.94f, 1.0f, 0.28f * alpha) };
    }
    winrt::com_ptr<ID2D1GradientStopCollection> rim_col;
    winrt::com_ptr<ID2D1LinearGradientBrush> rim_br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(rim_stops, 3, rim_col.put())) && rim_col &&
        SUCCEEDED(dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.left, r.top), D2D1::Point2F(r.right, r.bottom)),
            rim_col.get(), rim_br.put())) && rim_br) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(r, radius, radius), rim_br.get(), 1.05f);
    }
}

void draw_sb_active_glass_tab(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& r,
    float radius,
    bool night,
    bool light_bg,
    float alpha
) {
    if (!dc || alpha <= 0.004f) return;
    // Translucent frosted liquid-glass active capsule (never solid opaque white)
    D2D1_GRADIENT_STOP stops[2]{};
    if (night) {
        stops[0] = { 0.0f, D2D1::ColorF(1.0f, 0.36f, 0.31f, 0.30f * alpha) };
        stops[1] = { 1.0f, D2D1::ColorF(0.88f, 0.20f, 0.18f, 0.18f * alpha) };
    } else if (light_bg) {
        stops[0] = { 0.0f, D2D1::ColorF(0.06f, 0.08f, 0.14f, 0.14f * alpha) };
        stops[1] = { 1.0f, D2D1::ColorF(0.06f, 0.08f, 0.14f, 0.08f * alpha) };
    } else {
        stops[0] = { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.24f * alpha) };
        stops[1] = { 1.0f, D2D1::ColorF(0.90f, 0.95f, 1.0f, 0.13f * alpha) };
    }
    winrt::com_ptr<ID2D1GradientStopCollection> col;
    winrt::com_ptr<ID2D1LinearGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 2, col.put())) && col &&
        SUCCEEDED(dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.left, r.top), D2D1::Point2F(r.left, r.bottom)),
            col.get(), br.put())) && br) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(r, radius, radius), br.get());
    }
    D2D1_GRADIENT_STOP rim_stops[2]{};
    if (night) {
        rim_stops[0] = { 0.0f, D2D1::ColorF(1.0f, 0.58f, 0.54f, 0.52f * alpha) };
        rim_stops[1] = { 1.0f, D2D1::ColorF(1.0f, 0.38f, 0.34f, 0.22f * alpha) };
    } else if (light_bg) {
        rim_stops[0] = { 0.0f, D2D1::ColorF(0.06f, 0.08f, 0.14f, 0.24f * alpha) };
        rim_stops[1] = { 1.0f, D2D1::ColorF(0.06f, 0.08f, 0.14f, 0.10f * alpha) };
    } else {
        rim_stops[0] = { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.50f * alpha) };
        rim_stops[1] = { 1.0f, D2D1::ColorF(0.88f, 0.94f, 1.0f, 0.20f * alpha) };
    }
    winrt::com_ptr<ID2D1GradientStopCollection> rcol;
    winrt::com_ptr<ID2D1LinearGradientBrush> rbr;
    if (SUCCEEDED(dc->CreateGradientStopCollection(rim_stops, 2, rcol.put())) && rcol &&
        SUCCEEDED(dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.left, r.top), D2D1::Point2F(r.right, r.bottom)),
            rcol.get(), rbr.put())) && rbr) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(r, radius, radius), rbr.get(), 1.0f);
    }
}

} // namespace

void draw_standby_hud(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const StandbyConfig& cfg,
    const StandbyLaunchContext& ctx,
    const StandbyDataState& data,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    std::vector<StandbyHitZone>& hits
) {
    float base_a = in.alpha * (ctx.close_on_activity ? 0.90f : in.hud_alpha);
    if (base_a <= 0.01f) return;

    const bool light_hud = !pal.night && (in.hud_bg_luma >= 0.52f);
    const bool light_dots = !pal.night && (in.dots_bg_luma >= 0.52f);
    const D2D1_COLOR_F hud_primary = light_hud ? D2D1::ColorF(0.05f, 0.06f, 0.09f, 1.0f) : pal.text_primary;
    const D2D1_COLOR_F hud_secondary = light_hud ? D2D1::ColorF(0.14f, 0.16f, 0.22f, 1.0f) : pal.text_secondary;
    const D2D1_COLOR_F status_dot_col = pal.night
        ? pal.red
        : (light_hud ? D2D1::ColorF(0.09f, 0.64f, 0.29f, 1.0f) : pal.green);

    float y_off = ctx.close_on_activity ? 0.0f : (1.0f - in.hud_alpha) * -8.0f;
    float top_y = 20.0f + y_off;
    float pad_x = (in.width < 760.0f) ? 14.0f : 24.0f;
    bool is_id = data.is_id_lang;

    // 1. Measure Left Status Pill, Center Switcher, and Right Actions first for collision-free auto-layout
    std::string status_txt;
    if (ctx.close_on_activity) {
        status_txt = in.deep_eco ? (is_id ? "StandBy · Hemat Daya" : "StandBy · Deep Eco")
                                 : (is_id ? "StandBy · Gerak untuk keluar" : "StandBy · Move to wake");
    } else if (ctx.is_secondary_monitor) {
        status_txt = in.deep_eco ? (is_id ? "Monitor Kedua · Hemat Daya" : "Secondary · Deep Eco")
                                 : (is_id ? "Monitor Kedua" : "Secondary Display");
    } else {
        status_txt = in.deep_eco ? (is_id ? "StandBy · Hemat Daya" : "StandBy · Deep Eco")
                                 : "StandBy";
    }
    std::wstring w_status = sb_utf8_to_wide(status_txt);
    float sw = sb_measure_text_width(dwrite, w_status, L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    float pill_h = 34.0f;

    if (ctx.close_on_activity || in.hud_alpha <= 0.02f) {
        float max_left_w = std::max(pill_h, in.width - pad_x * 2.0f);
        float left_w = std::min(44.0f + sw, max_left_w);
        D2D1_RECT_F left_pill = D2D1::RectF(pad_x, top_y - 1.0f, pad_x + left_w, top_y - 1.0f + pill_h);
        draw_sb_liquid_glass_pill(dc, left_pill, pill_h * 0.5f, pal.night, light_hud, false, base_a);
        sb_fill_circle(dc, left_pill.left + 16.0f, (left_pill.top + left_pill.bottom) * 0.5f, 4.0f, sb_with_alpha(status_dot_col, base_a));
        if (left_w > pill_h + 12.0f) {
            sb_draw_text(dc, dwrite, w_status, L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(left_pill.left + 26.0f, left_pill.top, left_pill.right - 10.0f, left_pill.bottom),
                sb_with_alpha(hud_primary, base_a));
        }
        return;
    }

    struct TabSpec { StandbyScreen scr; StandbyIcon icon; const char* en; const char* id; };
    static constexpr TabSpec kTabs[4] = {
        { StandbyScreen::Widgets, StandbyIcon::LayoutGrid, "Widgets", "Widget" },
        { StandbyScreen::Clock,   StandbyIcon::Clock,      "Clock",   "Jam" },
        { StandbyScreen::Media,   StandbyIcon::Music,      "Media",   "Media" },
        { StandbyScreen::Weather, StandbyIcon::CloudSun,   "Weather", "Cuaca" },
    };

    float full_tab_w[4]{};
    float full_tabs_w = 8.0f;
    for (int i = 0; i < 4; ++i) {
        std::wstring lbl = sb_utf8_to_wide(is_id ? kTabs[i].id : kTabs[i].en);
        full_tab_w[i] = 44.0f + sb_measure_text_width(dwrite, lbl, L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
        full_tabs_w += full_tab_w[i] + (i < 3 ? 4.0f : 0.0f);
    }

    float btn_h = 38.0f;
    float btn_y = top_y - 3.0f;
    std::wstring w_exit = sb_utf8_to_wide(is_id ? "Keluar" : "Exit");
    float full_exit_w = 46.0f + sb_measure_text_width(dwrite, w_exit, L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    float full_left_w = 44.0f + sw;
    float full_right_w = btn_h + 8.0f + btn_h + 8.0f + full_exit_w;

    const float full_nav_l = (in.width - full_tabs_w) * 0.5f;
    const float full_nav_r = full_nav_l + full_tabs_w;
    bool compact_edges = (pad_x + full_left_w + 12.0f > full_nav_l)
        || (full_nav_r + 12.0f > in.width - pad_x - full_right_w);

    float left_w = compact_edges ? pill_h : full_left_w;
    float exit_w = compact_edges ? btn_h : full_exit_w;
    float right_w = btn_h + 8.0f + btn_h + 8.0f + exit_w;

    bool compact_tabs = compact_edges
        && ((pad_x + left_w + 10.0f > full_nav_l) || (full_nav_r + 10.0f > in.width - pad_x - right_w));

    float avail_slot_w = std::max(96.0f, (in.width - pad_x - right_w - 10.0f) - (pad_x + left_w + 10.0f));
    float compact_tab_each = std::min(40.0f, std::max(26.0f, (avail_slot_w - 20.0f) * 0.25f));
    float tab_w[4]{};
    float total_tabs_w = 8.0f;
    for (int i = 0; i < 4; ++i) {
        tab_w[i] = compact_tabs ? compact_tab_each : full_tab_w[i];
        total_tabs_w += tab_w[i] + (i < 3 ? 4.0f : 0.0f);
    }

    // Draw Left Status Pill (compact dot pill on narrow screens)
    D2D1_RECT_F left_pill = D2D1::RectF(pad_x, top_y - 1.0f, pad_x + left_w, top_y - 1.0f + pill_h);
    draw_sb_liquid_glass_pill(dc, left_pill, pill_h * 0.5f, pal.night, light_hud, false, base_a);
    float dot_cx = compact_edges ? ((left_pill.left + left_pill.right) * 0.5f) : (left_pill.left + 16.0f);
    sb_fill_circle(dc, dot_cx, (left_pill.top + left_pill.bottom) * 0.5f, 4.0f, sb_with_alpha(status_dot_col, base_a));
    if (!compact_edges) {
        sb_draw_text(dc, dwrite, w_status, L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(left_pill.left + 26.0f, left_pill.top, left_pill.right - 10.0f, left_pill.bottom),
            sb_with_alpha(hud_primary, base_a));
    }

    // 2. Center Screen Switcher Pill (auto-centered inside available slot without collision)
    float nav_h = 38.0f;
    float slot_min = left_pill.right + 10.0f;
    float slot_max = in.width - pad_x - right_w - 10.0f;
    float nav_l = (in.width - total_tabs_w) * 0.5f;
    if (nav_l < slot_min || nav_l + total_tabs_w > slot_max) {
        nav_l = slot_min + std::max(0.0f, (slot_max - slot_min - total_tabs_w) * 0.5f);
    }
    D2D1_RECT_F nav_rc = D2D1::RectF(nav_l, top_y - 3.0f, nav_l + total_tabs_w, top_y - 3.0f + nav_h);
    draw_sb_liquid_glass_pill(dc, nav_rc, nav_h * 0.5f, pal.night, light_hud, false, base_a);

    float tx = nav_rc.left + 4.0f;
    for (int i = 0; i < 4; ++i) {
        D2D1_RECT_F brc = D2D1::RectF(tx, nav_rc.top + 4.0f, tx + tab_w[i], nav_rc.bottom - 4.0f);
        bool active = (cfg.active_screen == kTabs[i].scr);
        bool hov = pt_in_rect(in.hover_x, in.hover_y, brc);
        if (active) {
            draw_sb_active_glass_tab(dc, brc, (brc.bottom - brc.top) * 0.5f, pal.night, light_hud, base_a);
        } else if (hov) {
            D2D1_COLOR_F hov_bg = pal.night
                ? D2D1::ColorF(1.0f, 0.35f, 0.30f, 0.22f * base_a)
                : (light_hud ? D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.08f * base_a)
                             : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f * base_a));
            sb_fill_round_rect(dc, brc, (brc.bottom - brc.top) * 0.5f, hov_bg);
        }
        D2D1_COLOR_F fg = active
            ? (pal.night ? D2D1::ColorF(1.0f, 0.58f, 0.54f, base_a)
                         : (light_hud ? D2D1::ColorF(0.05f, 0.06f, 0.09f, base_a)
                                      : D2D1::ColorF(1.0f, 1.0f, 1.0f, base_a)))
            : sb_with_alpha(hov ? hud_primary : hud_secondary, (hov ? 0.95f : (light_hud ? 0.78f : 0.72f)) * base_a);
        if (compact_tabs) {
            sb_draw_icon(dc, kTabs[i].icon, (brc.left + brc.right) * 0.5f, (brc.top + brc.bottom) * 0.5f, 14.5f, fg, 1.65f);
        } else {
            sb_draw_icon(dc, kTabs[i].icon, brc.left + 17.0f, (brc.top + brc.bottom) * 0.5f, 13.5f, fg, 1.6f);
            std::wstring lbl = sb_utf8_to_wide(is_id ? kTabs[i].id : kTabs[i].en);
            sb_draw_text(dc, dwrite, lbl, L"Segoe UI", 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(brc.left + 29.0f, brc.top, brc.right - 8.0f, brc.bottom), fg);
        }
        hits.push_back(StandbyHitZone{ brc, StandbyHitKind::SwitchScreen, i, "", 0.0 });
        tx += tab_w[i] + 4.0f;
    }

    // 3. Right Action Buttons (Night Toggle, Settings, Exit — Liquid Glass)
    D2D1_RECT_F exit_rc = D2D1::RectF(in.width - pad_x - exit_w, btn_y, in.width - pad_x, btn_y + btn_h);
    D2D1_RECT_F set_rc = D2D1::RectF(exit_rc.left - 8.0f - btn_h, btn_y, exit_rc.left - 8.0f, btn_y + btn_h);
    D2D1_RECT_F night_rc = D2D1::RectF(set_rc.left - 8.0f - btn_h, btn_y, set_rc.left - 8.0f, btn_y + btn_h);

    auto draw_hud_btn = [&](const D2D1_RECT_F& r) {
        bool hov = pt_in_rect(in.hover_x, in.hover_y, r);
        draw_sb_liquid_glass_pill(dc, r, (r.bottom - r.top) * 0.5f, pal.night, light_hud, hov, base_a);
    };

    draw_hud_btn(night_rc);
    sb_draw_icon(dc, pal.night ? StandbyIcon::Sun : StandbyIcon::Moon,
        (night_rc.left + night_rc.right) * 0.5f, (night_rc.top + night_rc.bottom) * 0.5f, 15.0f,
        sb_with_alpha(hud_primary, base_a), 1.6f);
    hits.push_back(StandbyHitZone{ night_rc, StandbyHitKind::ToggleNight, 0, "", 0.0 });

    draw_hud_btn(set_rc);
    sb_draw_icon(dc, StandbyIcon::Settings,
        (set_rc.left + set_rc.right) * 0.5f, (set_rc.top + set_rc.bottom) * 0.5f, 15.0f,
        sb_with_alpha(hud_primary, base_a), 1.6f);
    hits.push_back(StandbyHitZone{ set_rc, StandbyHitKind::OpenSettings, 0, "", 0.0 });

    draw_hud_btn(exit_rc);
    if (compact_edges) {
        sb_draw_icon(dc, StandbyIcon::CloseX, (exit_rc.left + exit_rc.right) * 0.5f, (exit_rc.top + exit_rc.bottom) * 0.5f, 14.0f,
            sb_with_alpha(hud_primary, base_a), 1.75f);
    } else {
        sb_draw_icon(dc, StandbyIcon::CloseX, exit_rc.left + 17.0f, (exit_rc.top + exit_rc.bottom) * 0.5f, 13.0f,
            sb_with_alpha(hud_primary, base_a), 1.7f);
        sb_draw_text(dc, dwrite, w_exit, L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(exit_rc.left + 29.0f, exit_rc.top, exit_rc.right - 10.0f, exit_rc.bottom),
            sb_with_alpha(hud_primary, base_a));
    }
    hits.push_back(StandbyHitZone{ exit_rc, StandbyHitKind::Dismiss, 0, "", 0.0 });

    // 4. Bottom Page Dots Indicator (Liquid Glass)
    const D2D1_COLOR_F dots_primary = light_dots ? D2D1::ColorF(0.05f, 0.06f, 0.09f, 1.0f) : pal.text_primary;
    const D2D1_COLOR_F dots_secondary = light_dots ? D2D1::ColorF(0.14f, 0.16f, 0.22f, 1.0f) : pal.text_secondary;
    float dots_w = 24.0f + 22.0f + 6.0f * 3.0f + 8.0f * 3.0f;
    float dots_h = 24.0f;
    float dots_y = in.height - 20.0f - dots_h + (1.0f - in.hud_alpha) * 6.0f;
    D2D1_RECT_F dots_rc = D2D1::RectF((in.width - dots_w) * 0.5f, dots_y, (in.width + dots_w) * 0.5f, dots_y + dots_h);
    draw_sb_liquid_glass_pill(dc, dots_rc, dots_h * 0.5f, pal.night, light_dots, false, base_a);

    float dx = dots_rc.left + 12.0f;
    float dcy = (dots_rc.top + dots_rc.bottom) * 0.5f;
    for (int i = 0; i < 4; ++i) {
        bool active = (static_cast<int>(cfg.active_screen) == i);
        float dw = active ? 22.0f : 6.0f;
        D2D1_RECT_F dr = D2D1::RectF(dx, dcy - 3.0f, dx + dw, dcy + 3.0f);
        D2D1_COLOR_F dc_col = active ? sb_with_alpha(dots_primary, 0.95f * base_a)
                                     : sb_with_alpha(dots_secondary, 0.36f * base_a);
        sb_fill_round_rect(dc, dr, 3.0f, dc_col);
        hits.push_back(StandbyHitZone{
            D2D1::RectF(dx - 3.0f, dots_rc.top, dx + dw + 3.0f, dots_rc.bottom),
            StandbyHitKind::SwitchScreen, i, "", 0.0
        });
        dx += dw + 8.0f;
    }
}

} // namespace gili
