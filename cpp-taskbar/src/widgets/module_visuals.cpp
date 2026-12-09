#include "widgets/module_visuals.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>

namespace gili {

D2D1_COLOR_F mod_rgb(uint32_t hex, float a) {
    return D2D1::ColorF(
        static_cast<float>((hex >> 16) & 0xFF) / 255.0f,
        static_cast<float>((hex >> 8) & 0xFF) / 255.0f,
        static_cast<float>(hex & 0xFF) / 255.0f,
        a
    );
}

std::wstring mod_utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

IDWriteTextFormat* mod_get_text_format(
    ModuleDrawCtx& ctx,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    DWRITE_TEXT_ALIGNMENT align,
    bool mono,
    bool italic_serif
) {
    if (!ctx.dwrite || !ctx.text_cache) return nullptr;
    float adj = std::max(6.8f, size_px);
    uint32_t sz_key = static_cast<uint32_t>(std::round(adj * 10.0f));
    uint64_t key = (static_cast<uint64_t>(sz_key) << 24)
        | (static_cast<uint64_t>(weight) << 8)
        | (static_cast<uint64_t>(align) << 3)
        | (mono ? 2ULL : 0ULL)
        | (italic_serif ? 1ULL : 0ULL);

    auto it = ctx.text_cache->find(key);
    if (it != ctx.text_cache->end() && it->second) {
        return it->second.get();
    }

    const wchar_t* family = mono
        ? L"Cascadia Mono"
        : (italic_serif ? L"Georgia" : L"Segoe UI Variable Text");
    DWRITE_FONT_STYLE style = italic_serif ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;

    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(ctx.dwrite->CreateTextFormat(family, nullptr, weight, style, DWRITE_FONT_STRETCH_NORMAL, adj, L"en-US", fmt.put())) || !fmt) {
        return nullptr;
    }
    fmt->SetTextAlignment(align);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    winrt::com_ptr<IDWriteInlineObject> ellipsis;
    if (SUCCEEDED(ctx.dwrite->CreateEllipsisTrimmingSign(fmt.get(), ellipsis.put())) && ellipsis) {
        DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
        fmt->SetTrimming(&trim, ellipsis.get());
    }
    auto* raw = fmt.get();
    ctx.text_cache->emplace(key, std::move(fmt));
    return raw;
}

void mod_draw_text(
    ModuleDrawCtx& ctx,
    const std::string& text,
    const D2D1_RECT_F& rect,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align,
    bool mono,
    bool italic_serif
) {
    if (!ctx.dc || text.empty() || rect.right <= rect.left + 1.0f) return;
    const bool is_micro = (size_px <= 8.5f);
    float target_px = is_micro
        ? (size_px * 1.06f)
        : std::max(ctx.is_dense ? 10.6f : 11.2f, size_px * (ctx.is_dense ? 1.24f : 1.18f));
    const float rect_w = rect.right - rect.left;
    const float rect_h = rect.bottom - rect.top;
    if (rect_h > 4.0f) {
        target_px = std::min(target_px, std::max(is_micro ? 7.0f : 8.5f, rect_h * 0.90f));
    }
    auto* fmt = mod_get_text_format(ctx, target_px, weight, align, mono, italic_serif);
    if (!fmt) return;
    std::wstring wt = mod_utf8_to_wide(text);

    // Auto-shrink short telemetry/metric strings (CPU, RAM, GPU, Mbps, %, badges) so they never get cut off with '...'
    if (ctx.dwrite && wt.size() <= 14 && rect_w > 6.0f) {
        winrt::com_ptr<IDWriteTextLayout> layout;
        if (SUCCEEDED(ctx.dwrite->CreateTextLayout(wt.c_str(), static_cast<UINT32>(wt.size()), fmt, 1000.0f, std::max(24.0f, rect_h), layout.put())) && layout) {
            DWRITE_TEXT_METRICS tm{};
            if (SUCCEEDED(layout->GetMetrics(&tm)) && tm.widthIncludingTrailingWhitespace > rect_w - 0.5f) {
                float ratio = (rect_w - 0.5f) / tm.widthIncludingTrailingWhitespace;
                float min_px = is_micro ? 6.8f : 7.8f;
                float fitted_px = std::clamp(target_px * ratio * 0.96f, min_px, target_px);
                if (auto* fit_fmt = mod_get_text_format(ctx, fitted_px, weight, align, mono, italic_serif)) {
                    fmt = fit_fmt;
                }
            }
        }
    }

    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    ctx.dc->DrawTextW(wt.c_str(), static_cast<UINT32>(wt.size()), fmt, rect, br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

void draw_ios_calendar_dot_matrix(ModuleDrawCtx& ctx, float x, float y, int active_index, float opacity) {
    if (!ctx.dc) return;
    D2D1_COLOR_F hot_col = ctx.is_follow_light ? mod_rgb(0x0284c7, opacity) : mod_rgb(0x38bdf8, opacity);
    D2D1_COLOR_F dim_col = ctx.is_follow_light
        ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.28f * opacity)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.30f * opacity);

    winrt::com_ptr<ID2D1SolidColorBrush> hot_br, dim_br;
    ctx.dc->CreateSolidColorBrush(hot_col, hot_br.put());
    ctx.dc->CreateSolidColorBrush(dim_col, dim_br.put());

    for (int idx = 0; idx < 12; ++idx) {
        int col = idx % 4;
        int row = idx / 4;
        bool is_hot = (idx == active_index);
        float cx = x + 3.0f + static_cast<float>(col) * 6.5f;
        float cy = y + 3.0f + static_cast<float>(row) * 6.5f;
        float r = is_hot ? 2.4f : 1.7f;
        auto* br = is_hot ? hot_br.get() : dim_br.get();
        if (br) {
            ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br);
        }
    }
}

void draw_ios_diagonal_stripes(ModuleDrawCtx& ctx, float angle_deg, float spacing_px, float stripe_w_px, D2D1_COLOR_F color) {
    if (!ctx.dc || spacing_px <= 1.0f) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;

    D2D1_MATRIX_3X2_F saved;
    ctx.dc->GetTransform(&saved);
    float cx = ctx.card_rect.left + ctx.w * 0.5f;
    float cy = ctx.card_rect.top + ctx.h * 0.5f;
    ctx.dc->SetTransform(D2D1::Matrix3x2F::Rotation(angle_deg, D2D1::Point2F(cx, cy)) * saved);

    float diag = std::hypot(ctx.w, ctx.h) * 0.75f;
    for (float x = cx - diag; x <= cx + diag; x += spacing_px) {
        ctx.dc->DrawLine(
            D2D1::Point2F(x, cy - diag),
            D2D1::Point2F(x, cy + diag),
            br.get(),
            stripe_w_px
        );
    }
    ctx.dc->SetTransform(saved);
}

void draw_ios_progress_ring(
    ModuleDrawCtx& ctx,
    float cx,
    float cy,
    float size,
    float stroke_w,
    float pct_0_100,
    D2D1_COLOR_F color,
    D2D1_COLOR_F track_color
) {
    if (!ctx.dc || !ctx.factory) return;
    float r = std::max(2.0f, (size - stroke_w) * 0.5f);
    winrt::com_ptr<ID2D1SolidColorBrush> tr_br, fg_br;
    ctx.dc->CreateSolidColorBrush(track_color, tr_br.put());
    ctx.dc->CreateSolidColorBrush(color, fg_br.put());

    if (tr_br) {
        ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), tr_br.get(), stroke_w);
    }
    float pct = mod_safe_clamp(pct_0_100, 0.0f, 100.0f, 0.0f) / 100.0f;
    if (!fg_br || pct <= 0.01f) return;
    if (pct >= 0.995f) {
        ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), fg_br.get(), stroke_w);
        return;
    }

    constexpr float kPi = 3.14159265f;
    float a0 = -kPi * 0.5f;
    float a1 = a0 + pct * 2.0f * kPi;
    D2D1_POINT_2F p0 = D2D1::Point2F(cx + std::cos(a0) * r, cy + std::sin(a0) * r);
    D2D1_POINT_2F p1 = D2D1::Point2F(cx + std::cos(a1) * r, cy + std::sin(a1) * r);

    winrt::com_ptr<ID2D1PathGeometry> geo;
    if (FAILED(ctx.factory->CreatePathGeometry(geo.put())) || !geo) return;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(sink.put())) || !sink) return;
    sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT arc{};
    arc.point = p1;
    arc.size = D2D1::SizeF(r, r);
    arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
    arc.arcSize = (pct > 0.5f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
    sink->AddArc(arc);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    ctx.dc->DrawGeometry(geo.get(), fg_br.get(), stroke_w, ctx.round_stroke);
}

void draw_ios_liquid_wave(ModuleDrawCtx& ctx, float fill_pct, float opacity) {
    if (!ctx.dc || !ctx.factory) return;
    const float clamped = mod_safe_clamp(fill_pct, 12.0f, 94.0f, 60.0f);
    const float sx = ctx.w / 120.0f;
    const float sy = ctx.h / 40.0f;
    const float y_base = 40.0f - (clamped / 100.0f) * 32.0f;
    const float ox = ctx.card_rect.left;
    const float oy = ctx.card_rect.top;

    auto draw_wave_layer = [&](float y0, float cy1, float ym, float cy2, float ye, D2D1_COLOR_F top_c, D2D1_COLOR_F bot_c) {
        winrt::com_ptr<ID2D1PathGeometry> geo;
        if (FAILED(ctx.factory->CreatePathGeometry(geo.put())) || !geo) return;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (FAILED(geo->Open(sink.put())) || !sink) return;

        sink->BeginFigure(D2D1::Point2F(ox, oy + y0 * sy), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(ox + 30.0f * sx, oy + cy1 * sy),
            D2D1::Point2F(ox + 60.0f * sx, oy + ym * sy)
        ));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(ox + 90.0f * sx, oy + cy2 * sy),
            D2D1::Point2F(ox + 120.0f * sx, oy + ye * sy)
        ));
        sink->AddLine(D2D1::Point2F(ctx.card_rect.right, ctx.card_rect.bottom));
        sink->AddLine(D2D1::Point2F(ctx.card_rect.left, ctx.card_rect.bottom));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();

        D2D1_GRADIENT_STOP stops[2] = { { 0.0f, top_c }, { 1.0f, bot_c } };
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
            winrt::com_ptr<ID2D1LinearGradientBrush> br;
            if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, oy + (y_base - 4.0f) * sy), D2D1::Point2F(0, ctx.card_rect.bottom)),
                    gsc.get(), br.put())) && br) {
                ctx.dc->FillGeometry(geo.get(), br.get());
            }
        }
    };

    // Back translucent cyan wave + front rich sky-blue wave (exact IosLiquidWave)
    draw_wave_layer(
        y_base + 1.5f, y_base - 3.0f, y_base + 1.0f, y_base + 5.0f, y_base + 0.5f,
        mod_rgb(0xa5f3fc, 0.45f * opacity), mod_rgb(0x0ea5e9, 0.62f * opacity)
    );
    draw_wave_layer(
        y_base, y_base + 3.0f, y_base - 1.5f, y_base - 6.0f, y_base + 1.0f,
        mod_rgb(0x38bdf8, 0.68f * opacity), mod_rgb(0x0284c7, 0.90f * opacity)
    );
}

void draw_ios_radial_glow(ModuleDrawCtx& ctx, float cx, float cy, float radius, D2D1_COLOR_F center_col) {
    if (!ctx.dc || radius <= 1.0f) return;
    D2D1_GRADIENT_STOP stops[2] = {
        { 0.0f, center_col },
        { 1.0f, D2D1::ColorF(center_col.r, center_col.g, center_col.b, 0.0f) },
    };
    winrt::com_ptr<ID2D1GradientStopCollection> gsc;
    if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
        winrt::com_ptr<ID2D1RadialGradientBrush> br;
        if (SUCCEEDED(ctx.dc->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties(D2D1::Point2F(cx, cy), D2D1::Point2F(0, 0), radius, radius),
                gsc.get(), br.put())) && br) {
            ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), br.get());
        }
    }
}

void draw_ios_checkmark(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color, float stroke_w) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.5f;
    D2D1_POINT_2F p0 = D2D1::Point2F(cx - r * 0.62f, cy + r * 0.02f);
    D2D1_POINT_2F p1 = D2D1::Point2F(cx - r * 0.14f, cy + r * 0.48f);
    D2D1_POINT_2F p2 = D2D1::Point2F(cx + r * 0.66f, cy - r * 0.46f);
    winrt::com_ptr<ID2D1Factory> fac;
    ID2D1Factory* f = ctx.factory;
    if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (f && SUCCEEDED(f->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(p1);
        sink->AddLine(p2);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), stroke_w, ctx.round_stroke);
    } else {
        ctx.dc->DrawLine(p0, p1, br.get(), stroke_w, ctx.round_stroke);
        ctx.dc->DrawLine(p1, p2, br.get(), stroke_w, ctx.round_stroke);
    }
}

void draw_ios_plus(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color, float stroke_w) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.42f;
    ctx.dc->DrawLine(D2D1::Point2F(cx - r, cy), D2D1::Point2F(cx + r, cy), br.get(), stroke_w, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx, cy - r), D2D1::Point2F(cx, cy + r), br.get(), stroke_w, ctx.round_stroke);
}

void draw_ios_droplet(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color, float stroke_w) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1Factory> fac;
    ID2D1Factory* f = ctx.factory;
    if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }
    if (!f) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.5f;
    float br_r = r * 0.60f;
    float bcy = cy + r * 0.24f;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(f->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
    sink->BeginFigure(D2D1::Point2F(cx, cy - r * 0.86f), D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddBezier(D2D1::BezierSegment(
        D2D1::Point2F(cx + r * 0.34f, cy - r * 0.38f),
        D2D1::Point2F(cx + br_r, bcy - br_r * 0.48f),
        D2D1::Point2F(cx + br_r, bcy)
    ));
    D2D1_ARC_SEGMENT arc{};
    arc.point = D2D1::Point2F(cx - br_r, bcy);
    arc.size = D2D1::SizeF(br_r, br_r);
    arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
    arc.arcSize = D2D1_ARC_SIZE_SMALL;
    sink->AddArc(arc);
    sink->AddBezier(D2D1::BezierSegment(
        D2D1::Point2F(cx - br_r, bcy - br_r * 0.48f),
        D2D1::Point2F(cx - r * 0.34f, cy - r * 0.38f),
        D2D1::Point2F(cx, cy - r * 0.86f)
    ));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    ctx.dc->DrawGeometry(geo.get(), br.get(), stroke_w, ctx.round_stroke);
}

void draw_ios_file_text(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.5f;
    float sw = std::max(1.2f, size * 0.11f);
    D2D1_ROUNDED_RECT doc = D2D1::RoundedRect(D2D1::RectF(cx - r * 0.64f, cy - r * 0.80f, cx + r * 0.64f, cy + r * 0.80f), 1.6f, 1.6f);
    ctx.dc->DrawRoundedRectangle(doc, br.get(), sw);
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.32f, cy - r * 0.20f), D2D1::Point2F(cx + r * 0.32f, cy - r * 0.20f), br.get(), sw, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.32f, cy + r * 0.18f), D2D1::Point2F(cx + r * 0.22f, cy + r * 0.18f), br.get(), sw, ctx.round_stroke);
}

void draw_ios_flame_filled(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.5f;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    if (FAILED(ctx.factory->CreatePathGeometry(geo.put())) || !geo) return;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(sink.put())) || !sink) return;
    sink->BeginFigure(D2D1::Point2F(cx + r * 0.05f, cy - r * 0.86f), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddBezier(D2D1::BezierSegment(
        D2D1::Point2F(cx + r * 0.55f, cy - r * 0.35f),
        D2D1::Point2F(cx + r * 0.72f, cy + r * 0.10f),
        D2D1::Point2F(cx + r * 0.52f, cy + r * 0.54f)
    ));
    sink->AddBezier(D2D1::BezierSegment(
        D2D1::Point2F(cx + r * 0.30f, cy + r * 0.88f),
        D2D1::Point2F(cx - r * 0.36f, cy + r * 0.88f),
        D2D1::Point2F(cx - r * 0.56f, cy + r * 0.48f)
    ));
    sink->AddBezier(D2D1::BezierSegment(
        D2D1::Point2F(cx - r * 0.74f, cy + r * 0.06f),
        D2D1::Point2F(cx - r * 0.35f, cy - r * 0.28f),
        D2D1::Point2F(cx - r * 0.18f, cy - r * 0.50f)
    ));
    sink->AddBezier(D2D1::BezierSegment(
        D2D1::Point2F(cx - r * 0.16f, cy - r * 0.22f),
        D2D1::Point2F(cx - r * 0.02f, cy - r * 0.52f),
        D2D1::Point2F(cx + r * 0.05f, cy - r * 0.86f)
    ));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    ctx.dc->FillGeometry(geo.get(), br.get());
}

void draw_ios_play_pause_glyph(ModuleDrawCtx& ctx, float cx, float cy, float size, bool is_playing, D2D1_COLOR_F color) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.5f;
    if (is_playing) {
        float bw = std::max(1.9f, r * 0.44f);
        float bh = r * 1.48f;
        float gap = std::max(1.6f, r * 0.34f);
        float rad = bw * 0.45f;
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - gap * 0.5f - bw, cy - bh * 0.5f, cx - gap * 0.5f, cy + bh * 0.5f), rad, rad), br.get());
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + gap * 0.5f, cy - bh * 0.5f, cx + gap * 0.5f + bw, cy + bh * 0.5f), rad, rad), br.get());
    } else {
        winrt::com_ptr<ID2D1Factory> fac;
        ID2D1Factory* f = ctx.factory;
        if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }
        if (!f) return;
        D2D1_POINT_2F p[3] = {
            D2D1::Point2F(cx - r * 0.46f, cy - r * 0.74f),
            D2D1::Point2F(cx + r * 0.78f, cy),
            D2D1::Point2F(cx - r * 0.46f, cy + r * 0.74f)
        };
        const float cr = std::clamp(size * 0.13f, 0.9f, 3.2f);
        auto inset_pt = [&](D2D1_POINT_2F a, D2D1_POINT_2F b) {
            float dx = b.x - a.x, dy = b.y - a.y;
            float len = std::hypot(dx, dy);
            float t = (len > 1e-4f) ? std::min(0.32f, cr / len) : 0.0f;
            return D2D1::Point2F(a.x + dx * t, a.y + dy * t);
        };
        winrt::com_ptr<ID2D1PathGeometry> geo;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (FAILED(f->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
        sink->BeginFigure(inset_pt(p[0], p[1]), D2D1_FIGURE_BEGIN_FILLED);
        for (int i = 0; i < 3; ++i) {
            int nxt = (i + 1) % 3;
            int nxt2 = (i + 2) % 3;
            sink->AddLine(inset_pt(p[nxt], p[i]));
            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(p[nxt], inset_pt(p[nxt], p[nxt2])));
        }
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ctx.dc->FillGeometry(geo.get(), br.get());
    }
}

void draw_ios_viewfinder_corners(ModuleDrawCtx& ctx, D2D1_COLOR_F color) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    const float inset = 5.0f;
    const float arm_x = ctx.is_pill ? 9.0f : 7.0f;
    const float arm_y = 7.0f;
    const float l = ctx.card_rect.left + inset;
    const float t = ctx.card_rect.top + inset;
    const float r = ctx.card_rect.right - inset;
    const float b = ctx.card_rect.bottom - inset;
    const float sw = 2.0f;
    winrt::com_ptr<ID2D1Factory> fac;
    ID2D1Factory* f = ctx.factory;
    if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }
    auto draw_corner = [&](D2D1_POINT_2F p0, D2D1_POINT_2F p1, D2D1_POINT_2F p2) {
        winrt::com_ptr<ID2D1PathGeometry> geo;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (f && SUCCEEDED(f->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
            sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddLine(p1);
            sink->AddLine(p2);
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
        } else {
            ctx.dc->DrawLine(p0, p1, br.get(), sw, ctx.round_stroke);
            ctx.dc->DrawLine(p1, p2, br.get(), sw, ctx.round_stroke);
        }
    };
    draw_corner(D2D1::Point2F(l, t + arm_y), D2D1::Point2F(l, t), D2D1::Point2F(l + arm_x, t));
    draw_corner(D2D1::Point2F(r - arm_x, t), D2D1::Point2F(r, t), D2D1::Point2F(r, t + arm_y));
    draw_corner(D2D1::Point2F(l, b - arm_y), D2D1::Point2F(l, b), D2D1::Point2F(l + arm_x, b));
    draw_corner(D2D1::Point2F(r - arm_x, b), D2D1::Point2F(r, b), D2D1::Point2F(r, b - arm_y));
}

void draw_ios_multi_bar_chart(
    ModuleDrawCtx& ctx,
    float x,
    float y,
    float height,
    float bar_w,
    float gap,
    const std::vector<std::pair<float, uint32_t>>& bars
) {
    if (!ctx.dc || bars.empty()) return;
    D2D1_COLOR_F tr_c = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.10f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.11f);
    winrt::com_ptr<ID2D1SolidColorBrush> tr_br;
    ctx.dc->CreateSolidColorBrush(tr_c, tr_br.put());
    const float rad = bar_w * 0.5f;

    for (size_t i = 0; i < bars.size(); ++i) {
        float bx = x + static_cast<float>(i) * (bar_w + gap);
        if (tr_br) {
            ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx, y, bx + bar_w, y + height), rad, rad), tr_br.get());
        }
        float pct = mod_safe_clamp(bars[i].first, 12.0f, 100.0f, 50.0f) / 100.0f;
        float bh = std::max(bar_w, pct * height);
        winrt::com_ptr<ID2D1SolidColorBrush> fg_br;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(mod_rgb(bars[i].second), fg_br.put())) && fg_br) {
            ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx, y + height - bh, bx + bar_w, y + height), rad, rad), fg_br.get());
        }
    }
}

void draw_ios_segmented_storage_ring(ModuleDrawCtx& ctx, float cx, float cy, float size, float used_pct) {
    if (!ctx.dc || !ctx.factory) return;
    const float sw = (size >= 26.0f) ? 3.5f : 3.0f;
    const float r = std::max(2.0f, (size - sw) * 0.5f);
    D2D1_COLOR_F tr_c = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.16f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f);
    winrt::com_ptr<ID2D1SolidColorBrush> tr_br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(tr_c, tr_br.put())) && tr_br) {
        ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), tr_br.get(), sw);
    }

    const float clamped = mod_safe_clamp(used_pct, 5.0f, 98.0f, 68.0f) / 100.0f;
    constexpr float kTwoPi = 6.2831853f;
    const float total_rad = clamped * kTwoPi;
    const float segs[3] = { total_rad * 0.45f, total_rad * 0.28f, std::max(0.0f, total_rad * 0.27f) };
    const uint32_t cols[3] = { 0x38bdf8, 0xfbbf24, 0xc084fc };

    float a0 = -3.14159265f * 0.5f;
    for (int i = 0; i < 3; ++i) {
        if (segs[i] <= 0.03f) continue;
        float a1 = a0 + segs[i];
        D2D1_POINT_2F p0 = D2D1::Point2F(cx + std::cos(a0) * r, cy + std::sin(a0) * r);
        D2D1_POINT_2F p1 = D2D1::Point2F(cx + std::cos(a1) * r, cy + std::sin(a1) * r);
        winrt::com_ptr<ID2D1PathGeometry> geo;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
            sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
            D2D1_ARC_SEGMENT arc{};
            arc.point = p1;
            arc.size = D2D1::SizeF(r, r);
            arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
            arc.arcSize = (segs[i] > 3.14159265f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
            sink->AddArc(arc);
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            winrt::com_ptr<ID2D1SolidColorBrush> br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(mod_rgb(cols[i]), br.put())) && br) {
                ctx.dc->DrawGeometry(geo.get(), br.get(), sw);
            }
        }
        a0 = a1;
    }
}

void draw_ios_camera(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    winrt::com_ptr<ID2D1Factory> fac;
    ID2D1Factory* f = ctx.factory;
    if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }

    float r = size * 0.5f;
    float sw = std::max(1.25f, size * 0.105f);
    float l = cx - r * 0.86f, ri = cx + r * 0.86f;
    float t = cy - r * 0.40f, b = cy + r * 0.72f;
    float cr = std::max(1.8f, r * 0.24f);

    // Single continuous camera outline (no double top border under viewfinder prism)
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (f && SUCCEEDED(f->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(l + cr, t), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(D2D1::Point2F(cx - r * 0.36f, t));
        sink->AddLine(D2D1::Point2F(cx - r * 0.22f, cy - r * 0.70f));
        sink->AddLine(D2D1::Point2F(cx + r * 0.22f, cy - r * 0.70f));
        sink->AddLine(D2D1::Point2F(cx + r * 0.36f, t));
        sink->AddLine(D2D1::Point2F(ri - cr, t));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(ri, t), D2D1::Point2F(ri, t + cr)));
        sink->AddLine(D2D1::Point2F(ri, b - cr));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(ri, b), D2D1::Point2F(ri - cr, b)));
        sink->AddLine(D2D1::Point2F(l + cr, b));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(l, b), D2D1::Point2F(l, b - cr)));
        sink->AddLine(D2D1::Point2F(l, t + cr));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(l, t), D2D1::Point2F(l + cr, t)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    } else {
        ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(l, t, ri, b), cr, cr), br.get(), sw);
    }
    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy + r * 0.16f), r * 0.30f, r * 0.30f), br.get(), sw);
}

void draw_ios_book_open(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    winrt::com_ptr<ID2D1Factory> fac;
    ID2D1Factory* f = ctx.factory;
    if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }

    float r = size * 0.5f;
    float sw = std::max(1.25f, size * 0.105f);
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (f && SUCCEEDED(f->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        // Left curved page
        sink->BeginFigure(D2D1::Point2F(cx, cy - r * 0.44f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx - r * 0.36f, cy - r * 0.68f), D2D1::Point2F(cx - r * 0.84f, cy - r * 0.60f)));
        sink->AddLine(D2D1::Point2F(cx - r * 0.84f, cy + r * 0.52f));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx - r * 0.36f, cy + r * 0.46f), D2D1::Point2F(cx, cy + r * 0.68f)));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);

        // Right curved page
        sink->BeginFigure(D2D1::Point2F(cx, cy - r * 0.44f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx + r * 0.36f, cy - r * 0.68f), D2D1::Point2F(cx + r * 0.84f, cy - r * 0.60f)));
        sink->AddLine(D2D1::Point2F(cx + r * 0.84f, cy + r * 0.52f));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx + r * 0.36f, cy + r * 0.46f), D2D1::Point2F(cx, cy + r * 0.68f)));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);

        // Center spine
        sink->BeginFigure(D2D1::Point2F(cx, cy - r * 0.44f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(D2D1::Point2F(cx, cy + r * 0.68f));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);

        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }
}

void draw_ios_folder_down(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    winrt::com_ptr<ID2D1Factory> fac;
    ID2D1Factory* f = ctx.factory;
    if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }

    float r = size * 0.5f;
    float sw = std::max(1.25f, size * 0.105f);
    float l = cx - r * 0.86f, ri = cx + r * 0.86f;
    float t_tab = cy - r * 0.72f, t_body = cy - r * 0.46f, b = cy + r * 0.72f;
    float cr = std::max(1.6f, r * 0.22f);

    // Single continuous folder outline (no double line under tab)
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (f && SUCCEEDED(f->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(l, t_tab + cr), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(l, t_tab), D2D1::Point2F(l + cr, t_tab)));
        sink->AddLine(D2D1::Point2F(cx - r * 0.20f, t_tab));
        sink->AddLine(D2D1::Point2F(cx - r * 0.02f, t_body));
        sink->AddLine(D2D1::Point2F(ri - cr, t_body));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(ri, t_body), D2D1::Point2F(ri, t_body + cr)));
        sink->AddLine(D2D1::Point2F(ri, b - cr));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(ri, b), D2D1::Point2F(ri - cr, b)));
        sink->AddLine(D2D1::Point2F(l + cr, b));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(l, b), D2D1::Point2F(l, b - cr)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }

    // Down arrow inside folder with joined chevron
    ctx.dc->DrawLine(D2D1::Point2F(cx, cy - r * 0.16f), D2D1::Point2F(cx, cy + r * 0.42f), br.get(), sw, ctx.round_stroke);
    winrt::com_ptr<ID2D1PathGeometry> arr;
    winrt::com_ptr<ID2D1GeometrySink> as;
    if (f && SUCCEEDED(f->CreatePathGeometry(arr.put())) && SUCCEEDED(arr->Open(as.put()))) {
        as->BeginFigure(D2D1::Point2F(cx - r * 0.26f, cy + r * 0.18f), D2D1_FIGURE_BEGIN_HOLLOW);
        as->AddLine(D2D1::Point2F(cx, cy + r * 0.44f));
        as->AddLine(D2D1::Point2F(cx + r * 0.26f, cy + r * 0.18f));
        as->EndFigure(D2D1_FIGURE_END_OPEN);
        as->Close();
        ctx.dc->DrawGeometry(arr.get(), br.get(), sw, ctx.round_stroke);
    }
}

void draw_ios_segmented_storage_bar(ModuleDrawCtx& ctx, const D2D1_RECT_F& bar_r, float used_pct) {
    if (!ctx.dc || !ctx.factory) return;
    const float bw = bar_r.right - bar_r.left;
    const float bh = bar_r.bottom - bar_r.top;
    if (bw <= 4.0f || bh <= 1.0f) return;

    const float rad = bh * 0.5f;
    D2D1_ROUNDED_RECT track_rr = D2D1::RoundedRect(bar_r, rad, rad);
    winrt::com_ptr<ID2D1SolidColorBrush> tr_br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.track_col, tr_br.put())) && tr_br) {
        ctx.dc->FillRoundedRectangle(track_rr, tr_br.get());
    }

    winrt::com_ptr<ID2D1RoundedRectangleGeometry> clip_geo;
    bool pushed = false;
    if (SUCCEEDED(ctx.factory->CreateRoundedRectangleGeometry(track_rr, clip_geo.put())) && clip_geo) {
        ctx.dc->PushLayer(D2D1::LayerParameters1(bar_r, clip_geo.get()), nullptr);
        pushed = true;
    }

    const float clamped = mod_safe_clamp(used_pct, 4.0f, 98.0f, 68.0f) / 100.0f;
    const float w_used = bw * clamped;
    const float segs[4] = { w_used * 0.45f, w_used * 0.25f, w_used * 0.18f, std::max(0.0f, w_used * 0.12f) };
    const uint32_t cols[4] = { 0x38bdf8, 0xfbbf24, 0xc084fc, 0x94a3b8 };
    float sx = bar_r.left;
    for (int i = 0; i < 4; ++i) {
        if (segs[i] <= 0.3f) continue;
        winrt::com_ptr<ID2D1SolidColorBrush> sbr;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(mod_rgb(cols[i]), sbr.put())) && sbr) {
            ctx.dc->FillRectangle(D2D1::RectF(sx, bar_r.top, sx + segs[i], bar_r.bottom), sbr.get());
        }
        sx += segs[i];
    }

    if (pushed) ctx.dc->PopLayer();
}

void draw_ios_area_sparkline(
    ModuleDrawCtx& ctx,
    const std::vector<float>& primary_0_1,
    D2D1_COLOR_F primary_col,
    const std::vector<float>* secondary_0_1,
    D2D1_COLOR_F secondary_col
) {
    if (!ctx.dc || !ctx.factory || primary_0_1.size() < 2) return;
    const D2D1_RECT_F& r = ctx.card_rect;
    const float pad_top = ctx.h * 0.24f;
    const float usable_h = std::max(4.0f, ctx.h - pad_top - 2.0f);

    auto build_curve = [&](const std::vector<float>& vals, winrt::com_ptr<ID2D1PathGeometry>& line_geo, winrt::com_ptr<ID2D1PathGeometry>* area_geo) {
        const size_t n = vals.size();
        const float step_x = ctx.w / static_cast<float>(n - 1);
        auto pt = [&](size_t i) -> D2D1_POINT_2F {
            float v = mod_safe_clamp(vals[i], 0.02f, 1.0f, 0.35f);
            return D2D1::Point2F(r.left + static_cast<float>(i) * step_x, r.top + pad_top + usable_h * (1.0f - v));
        };
        if (FAILED(ctx.factory->CreatePathGeometry(line_geo.put())) || !line_geo) return;
        winrt::com_ptr<ID2D1GeometrySink> ls;
        if (FAILED(line_geo->Open(ls.put())) || !ls) return;
        D2D1_POINT_2F p0 = pt(0);
        ls->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
        for (size_t i = 1; i < n; ++i) {
            D2D1_POINT_2F prev = pt(i - 1);
            D2D1_POINT_2F cur = pt(i);
            float mid_x = (prev.x + cur.x) * 0.5f;
            ls->AddBezier(D2D1::BezierSegment(D2D1::Point2F(mid_x, prev.y), D2D1::Point2F(mid_x, cur.y), cur));
        }
        ls->EndFigure(D2D1_FIGURE_END_OPEN);
        ls->Close();

        if (area_geo && SUCCEEDED(ctx.factory->CreatePathGeometry(area_geo->put())) && *area_geo) {
            winrt::com_ptr<ID2D1GeometrySink> as;
            if (SUCCEEDED((*area_geo)->Open(as.put())) && as) {
                as->BeginFigure(p0, D2D1_FIGURE_BEGIN_FILLED);
                for (size_t i = 1; i < n; ++i) {
                    D2D1_POINT_2F prev = pt(i - 1);
                    D2D1_POINT_2F cur = pt(i);
                    float mid_x = (prev.x + cur.x) * 0.5f;
                    as->AddBezier(D2D1::BezierSegment(D2D1::Point2F(mid_x, prev.y), D2D1::Point2F(mid_x, cur.y), cur));
                }
                as->AddLine(D2D1::Point2F(r.right, r.bottom));
                as->AddLine(D2D1::Point2F(r.left, r.bottom));
                as->EndFigure(D2D1_FIGURE_END_CLOSED);
                as->Close();
            }
        }
    };

    winrt::com_ptr<ID2D1PathGeometry> p_line, p_area;
    build_curve(primary_0_1, p_line, &p_area);
    if (p_area) {
        D2D1_GRADIENT_STOP stops[2] = {
            { 0.0f, D2D1::ColorF(primary_col.r, primary_col.g, primary_col.b, 0.46f) },
            { 1.0f, D2D1::ColorF(primary_col.r, primary_col.g, primary_col.b, 0.03f) },
        };
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
            winrt::com_ptr<ID2D1LinearGradientBrush> abr;
            if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, r.top), D2D1::Point2F(0, r.bottom)), gsc.get(), abr.put())) && abr) {
                ctx.dc->FillGeometry(p_area.get(), abr.get());
            }
        }
    }
    if (p_line) {
        winrt::com_ptr<ID2D1SolidColorBrush> glow_br, core_br;
        ctx.dc->CreateSolidColorBrush(D2D1::ColorF(primary_col.r, primary_col.g, primary_col.b, 0.28f), glow_br.put());
        ctx.dc->CreateSolidColorBrush(primary_col, core_br.put());
        if (glow_br) ctx.dc->DrawGeometry(p_line.get(), glow_br.get(), 2.5f, ctx.round_stroke);
        if (core_br) ctx.dc->DrawGeometry(p_line.get(), core_br.get(), 1.5f, ctx.round_stroke);
    }

    if (secondary_0_1 && secondary_0_1->size() >= 2) {
        winrt::com_ptr<ID2D1PathGeometry> s_line;
        build_curve(*secondary_0_1, s_line, nullptr);
        if (s_line) {
            winrt::com_ptr<ID2D1SolidColorBrush> sbr;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(secondary_col, sbr.put())) && sbr) {
                ctx.dc->DrawGeometry(s_line.get(), sbr.get(), 1.3f, ctx.round_stroke);
            }
        }
    }
}

void draw_ios_soundwave_arcs(ModuleDrawCtx& ctx, float x, float cy, D2D1_COLOR_F color, bool mirrored) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    const float dir = mirrored ? -1.0f : 1.0f;
    const float radii[3] = { 6.5f, 10.0f, 13.5f };
    const float offs[3] = { 0.0f, 3.8f, 7.6f };
    const float half_spans[3] = { 4.2f, 6.8f, 9.2f };
    for (int i = 0; i < 3; ++i) {
        float px = x + dir * offs[i];
        winrt::com_ptr<ID2D1PathGeometry> geo;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
            sink->BeginFigure(D2D1::Point2F(px, cy - half_spans[i]), D2D1_FIGURE_BEGIN_HOLLOW);
            D2D1_ARC_SEGMENT arc{};
            arc.point = D2D1::Point2F(px, cy + half_spans[i]);
            arc.size = D2D1::SizeF(radii[i], radii[i]);
            arc.sweepDirection = mirrored ? D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE : D2D1_SWEEP_DIRECTION_CLOCKWISE;
            arc.arcSize = D2D1_ARC_SIZE_SMALL;
            sink->AddArc(arc);
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            ctx.dc->DrawGeometry(geo.get(), br.get(), (i == 2) ? 1.35f : 1.5f, ctx.round_stroke);
        }
    }
}

void draw_ios_thermal_arc_gauge(ModuleDrawCtx& ctx, float cx, float base_y, float pct_0_100) {
    if (!ctx.dc || !ctx.factory) return;
    const float rad = ctx.is_dense ? 8.5f : 11.0f;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(ctx.factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
    sink->BeginFigure(D2D1::Point2F(cx - rad, base_y), D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT arc{};
    arc.point = D2D1::Point2F(cx + rad, base_y);
    arc.size = D2D1::SizeF(rad, rad);
    arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
    arc.arcSize = D2D1_ARC_SIZE_SMALL;
    sink->AddArc(arc);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();

    D2D1_GRADIENT_STOP stops[3] = {
        { 0.0f, mod_rgb(0xfde047) },
        { 0.55f, mod_rgb(0xf97316) },
        { 1.0f, mod_rgb(0xef4444) },
    };
    winrt::com_ptr<ID2D1GradientStopCollection> gsc;
    if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 3, gsc.put())) && gsc) {
        winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
        if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(cx - rad, base_y), D2D1::Point2F(cx + rad, base_y)), gsc.get(), gbr.put())) && gbr) {
            ctx.dc->DrawGeometry(geo.get(), gbr.get(), 2.8f, ctx.round_stroke);
        }
    }

    float clamped = mod_safe_clamp(pct_0_100, 0.0f, 100.0f, 65.0f);
    float ang = 3.14159265f * (1.0f - clamped / 100.0f);
    float dx = cx + rad * std::cos(ang);
    float dy = base_y - rad * std::sin(ang);
    winrt::com_ptr<ID2D1SolidColorBrush> dot_br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.is_follow_light ? mod_rgb(0x0f172a) : mod_rgb(0xffffff), dot_br.put())) && dot_br) {
        ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dx, dy), 2.3f, 2.3f), dot_br.get());
    }
}

void draw_ios_bottom_progress(ModuleDrawCtx& ctx, float pct_0_100, D2D1_COLOR_F fill_col, D2D1_COLOR_F track_col) {
    if (!ctx.dc) return;
    const D2D1_RECT_F& r = ctx.card_rect;
    const float h = 2.5f;
    winrt::com_ptr<ID2D1SolidColorBrush> tr, fg;
    ctx.dc->CreateSolidColorBrush(track_col, tr.put());
    ctx.dc->CreateSolidColorBrush(fill_col, fg.put());
    if (tr) ctx.dc->FillRectangle(D2D1::RectF(r.left, r.bottom - h, r.right, r.bottom), tr.get());
    float pct = mod_safe_clamp(pct_0_100, 0.0f, 100.0f, 50.0f) / 100.0f;
    if (fg) ctx.dc->FillRectangle(D2D1::RectF(r.left, r.bottom - h, r.left + ctx.w * pct, r.bottom), fg.get());
}

void draw_ios_zap_filled(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.5f;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(ctx.factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
    sink->BeginFigure(D2D1::Point2F(cx + r * 0.16f, cy - r * 0.88f), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLine(D2D1::Point2F(cx - r * 0.62f, cy + r * 0.08f));
    sink->AddLine(D2D1::Point2F(cx - r * 0.04f, cy + r * 0.08f));
    sink->AddLine(D2D1::Point2F(cx - r * 0.18f, cy + r * 0.88f));
    sink->AddLine(D2D1::Point2F(cx + r * 0.62f, cy - r * 0.08f));
    sink->AddLine(D2D1::Point2F(cx + r * 0.04f, cy - r * 0.08f));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    ctx.dc->FillGeometry(geo.get(), br.get());
}

void draw_ios_headphones(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1Factory> fac;
    ID2D1Factory* f = ctx.factory;
    if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }
    if (!f) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.5f;
    float sw = std::max(1.35f, size * 0.115f);
    // Continuous headband seamlessly wrapping down into both ear cushions
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(f->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - r * 0.76f, cy + r * 0.34f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(D2D1::Point2F(cx - r * 0.76f, cy - r * 0.02f));
        D2D1_ARC_SEGMENT arc{};
        arc.point = D2D1::Point2F(cx + r * 0.76f, cy - r * 0.02f);
        arc.size = D2D1::SizeF(r * 0.76f, r * 0.76f);
        arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
        arc.arcSize = D2D1_ARC_SIZE_SMALL;
        sink->AddArc(arc);
        sink->AddLine(D2D1::Point2F(cx + r * 0.76f, cy + r * 0.34f));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }
    // Rounded capsule ear cushions aligned flush with headband stems
    float cr = std::max(1.6f, r * 0.22f);
    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - r * 0.84f, cy + r * 0.04f, cx - r * 0.38f, cy + r * 0.76f), cr, cr), br.get());
    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx + r * 0.38f, cy + r * 0.04f, cx + r * 0.84f, cy + r * 0.76f), cr, cr), br.get());
}

void draw_ios_moon_filled(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1Factory> fac;
    ID2D1Factory* f = ctx.factory;
    if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }
    if (!f) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.5f;
    // Exact two-circle boolean-subtract crescent (SF Symbols moon.fill)
    winrt::com_ptr<ID2D1EllipseGeometry> outer, inner;
    winrt::com_ptr<ID2D1PathGeometry> crescent;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(f->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.82f, r * 0.82f), outer.put()))
        && SUCCEEDED(f->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.36f, cy - r * 0.26f), r * 0.68f, r * 0.68f), inner.put()))
        && SUCCEEDED(f->CreatePathGeometry(crescent.put()))
        && SUCCEEDED(crescent->Open(sink.put()))) {
        if (SUCCEEDED(outer->CombineWithGeometry(inner.get(), D2D1_COMBINE_MODE_EXCLUDE, nullptr, sink.get()))) {
            sink->Close();
            ctx.dc->FillGeometry(crescent.get(), br.get());
        }
    }
}

} // namespace gili
