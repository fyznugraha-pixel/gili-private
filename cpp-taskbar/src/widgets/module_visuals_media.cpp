#include "widgets/module_visuals_media.h"

#include <algorithm>
#include <cmath>

namespace gili {

void draw_ios_privacy_shield(ModuleDrawCtx& ctx, float cx, float cy, float size) {
    if (!ctx.dc || !ctx.factory) return;
    const float sc = size / 24.0f;
    const float ox = cx - 12.0f * sc;
    const float oy = cy - 12.0f * sc;
    auto pt = [&](float px, float py) { return D2D1::Point2F(ox + px * sc, oy + py * sc); };

    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(ctx.factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
    sink->BeginFigure(pt(12.0f, 2.5f), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLine(pt(4.5f, 5.6f));
    sink->AddLine(pt(4.5f, 11.4f));
    sink->AddBezier(D2D1::BezierSegment(pt(4.5f, 16.3f), pt(7.7f, 20.6f), pt(12.0f, 22.0f)));
    sink->AddBezier(D2D1::BezierSegment(pt(16.3f, 20.6f), pt(19.5f, 16.3f), pt(19.5f, 11.4f)));
    sink->AddLine(pt(19.5f, 5.6f));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();

    D2D1_GRADIENT_STOP stops[2] = {
        { 0.0f, ctx.is_follow_light ? mod_rgb(0x475569, 0.88f) : mod_rgb(0xe2e8f0, 0.88f) },
        { 1.0f, ctx.is_follow_light ? mod_rgb(0x1e293b, 0.74f) : mod_rgb(0x64748b, 0.74f) },
    };
    winrt::com_ptr<ID2D1GradientStopCollection> gsc;
    if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
        winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
        if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(pt(4, 2), pt(20, 22)), gsc.get(), gbr.put())) && gbr) {
            ctx.dc->FillGeometry(geo.get(), gbr.get());
        }
    }

    // Right half subtle metallic shadow
    winrt::com_ptr<ID2D1PathGeometry> rgeo;
    winrt::com_ptr<ID2D1GeometrySink> rs;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(rgeo.put())) && SUCCEEDED(rgeo->Open(rs.put()))) {
        rs->BeginFigure(pt(12.0f, 3.2f), D2D1_FIGURE_BEGIN_FILLED);
        rs->AddLine(pt(12.0f, 21.2f));
        rs->AddBezier(D2D1::BezierSegment(pt(15.8f, 19.9f), pt(18.8f, 16.0f), pt(18.8f, 11.4f)));
        rs->AddLine(pt(18.8f, 6.0f));
        rs->EndFigure(D2D1_FIGURE_END_CLOSED);
        rs->Close();
        winrt::com_ptr<ID2D1SolidColorBrush> sh_br;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.22f), sh_br.put())) && sh_br) {
            ctx.dc->FillGeometry(rgeo.get(), sh_br.get());
        }
    }

    winrt::com_ptr<ID2D1SolidColorBrush> bd_br;
    D2D1_COLOR_F bc = ctx.is_follow_light ? mod_rgb(0x0f172a, 0.28f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.28f);
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bc, bd_br.put())) && bd_br) {
        ctx.dc->DrawGeometry(geo.get(), bd_br.get(), 1.0f, ctx.round_stroke);
    }
}

void draw_ios_shield_check(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc || !ctx.factory) return;
    const float sc = size / 24.0f;
    const float ox = cx - 12.0f * sc;
    const float oy = cy - 12.0f * sc;
    auto pt = [&](float px, float py) { return D2D1::Point2F(ox + px * sc, oy + py * sc); };

    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(pt(12.0f, 2.5f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(pt(4.5f, 5.6f));
        sink->AddLine(pt(4.5f, 11.4f));
        sink->AddBezier(D2D1::BezierSegment(pt(4.5f, 16.3f), pt(7.7f, 20.6f), pt(12.0f, 22.0f)));
        sink->AddBezier(D2D1::BezierSegment(pt(16.3f, 20.6f), pt(19.5f, 16.3f), pt(19.5f, 11.4f)));
        sink->AddLine(pt(19.5f, 5.6f));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(color, br.put())) && br) {
            ctx.dc->DrawGeometry(geo.get(), br.get(), 1.45f, ctx.round_stroke);
        }
    }
    draw_ios_checkmark(ctx, cx, cy + size * 0.02f, size * 0.42f, color, 1.55f);
}

void draw_ios_vertical_sliders(
    ModuleDrawCtx& ctx,
    float x,
    float cy,
    const std::vector<VerticalSliderLevel>& levels,
    bool compact
) {
    if (!ctx.dc || levels.empty()) return;
    const float bar_w = 3.2f;
    const float bar_h = compact ? (ctx.is_dense ? 15.0f : 18.0f) : (ctx.is_dense ? 16.0f : 20.0f);
    const float gap = 3.0f;
    const size_t count = std::min<size_t>(levels.size(), compact ? 4 : 5);
    const float top_y = cy - bar_h * 0.5f;

    winrt::com_ptr<ID2D1SolidColorBrush> tr_br, muted_br;
    D2D1_COLOR_F tc = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.18f) : D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.52f);
    D2D1_COLOR_F mc = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.34f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.24f);
    ctx.dc->CreateSolidColorBrush(tc, tr_br.put());
    ctx.dc->CreateSolidColorBrush(mc, muted_br.put());

    for (size_t i = 0; i < count; ++i) {
        float bx = x + static_cast<float>(i) * (bar_w + gap);
        D2D1_ROUNDED_RECT slot = D2D1::RoundedRect(D2D1::RectF(bx, top_y, bx + bar_w, top_y + bar_h), bar_w * 0.5f, bar_w * 0.5f);
        if (tr_br) ctx.dc->FillRoundedRectangle(slot, tr_br.get());

        const auto& lv = levels[i];
        if (lv.muted || lv.pct <= 0.5f) {
            D2D1_RECT_F dot_r = D2D1::RectF(bx, top_y + bar_h - bar_w, bx + bar_w, top_y + bar_h);
            if (muted_br) {
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(dot_r, bar_w * 0.5f, bar_w * 0.5f), muted_br.get());
            }
        } else {
            float pct = mod_safe_clamp(lv.pct, 0.0f, 100.0f, 50.0f);
            float fh = std::max(bar_w, bar_h * (pct / 100.0f));
            D2D1_RECT_F fr = D2D1::RectF(bx, top_y + bar_h - fh, bx + bar_w, top_y + bar_h);
            D2D1_ROUNDED_RECT frr = D2D1::RoundedRect(fr, bar_w * 0.5f, bar_w * 0.5f);
            D2D1_GRADIENT_STOP stops[3] = {
                { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.58f) },
                { 0.25f, mod_rgb(lv.rgb) },
                { 1.0f, mod_rgb(lv.rgb) },
            };
            winrt::com_ptr<ID2D1GradientStopCollection> gsc;
            if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 3, gsc.put())) && gsc) {
                winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
                if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, fr.top), D2D1::Point2F(0, fr.bottom)), gsc.get(), gbr.put())) && gbr) {
                    ctx.dc->FillRoundedRectangle(frr, gbr.get());
                }
            }
        }
    }
}

void draw_ios_analog_mini_clock(ModuleDrawCtx& ctx, float cx, float cy, float size, int hours, int minutes) {
    if (!ctx.dc) return;
    const float r_outer = size * 0.5f - 1.2f;
    winrt::com_ptr<ID2D1SolidColorBrush> dial_br, ring_br, tick_hi, tick_lo, hr_br, min_br;
    ctx.dc->CreateSolidColorBrush(mod_rgb(0x090c16), dial_br.put());
    ctx.dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.34f), ring_br.put());
    ctx.dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.72f), tick_hi.put());
    ctx.dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.34f), tick_lo.put());
    ctx.dc->CreateSolidColorBrush(mod_rgb(0xffffff), hr_br.put());
    ctx.dc->CreateSolidColorBrush(mod_rgb(0xfb923c), min_br.put());

    if (dial_br) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r_outer, r_outer), dial_br.get());
    if (ring_br) ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r_outer, r_outer), ring_br.get(), 1.0f);

    constexpr float kDegToRad = 3.14159265f / 180.0f;
    for (int i = 0; i < 12; ++i) {
        float a = static_cast<float>(i * 30) * kDegToRad;
        float r1 = r_outer - 2.4f;
        float r2 = r_outer - 0.8f;
        auto* tb = (i % 3 == 0) ? tick_hi.get() : tick_lo.get();
        if (tb) {
            ctx.dc->DrawLine(
                D2D1::Point2F(cx + r1 * std::sin(a), cy - r1 * std::cos(a)),
                D2D1::Point2F(cx + r2 * std::sin(a), cy - r2 * std::cos(a)),
                tb, (i % 3 == 0) ? 1.0f : 0.7f, ctx.round_stroke
            );
        }
    }

    float min_ang = static_cast<float>((minutes % 60) * 6) * kDegToRad;
    float hr_ang = (static_cast<float>(hours % 12) + static_cast<float>(minutes % 60) / 60.0f) * 30.0f * kDegToRad;
    if (hr_br) {
        float hl = size * 0.24f;
        ctx.dc->DrawLine(D2D1::Point2F(cx, cy), D2D1::Point2F(cx + hl * std::sin(hr_ang), cy - hl * std::cos(hr_ang)), hr_br.get(), 1.6f, ctx.round_stroke);
    }
    if (min_br) {
        float ml = size * 0.34f;
        ctx.dc->DrawLine(D2D1::Point2F(cx, cy), D2D1::Point2F(cx + ml * std::sin(min_ang), cy - ml * std::cos(min_ang)), min_br.get(), 1.2f, ctx.round_stroke);
        ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 1.3f, 1.3f), min_br.get());
    }
}

void draw_ios_weather_scene(ModuleDrawCtx& ctx, float x, float y, float w, float h, int weather_kind) {
    if (!ctx.dc || !ctx.factory) return;
    // Scale from exact viewBox 0 0 44 34 of iosFancyWeatherVisual.tsx
    const float sx = w / 44.0f;
    const float sy = h / 34.0f;
    const float sc = std::min(sx, sy);
    const float ox = x + (w - 44.0f * sc) * 0.5f;
    const float oy = y + (h - 34.0f * sc) * 0.5f;
    auto pt = [&](float px, float py) { return D2D1::Point2F(ox + px * sc, oy + py * sc); };

    // 0=sunny, 1=partly, 2=cloudy, 3=rain, 4=night
    if (weather_kind == 0 || weather_kind == 1) {
        float sun_x = (weather_kind == 0) ? 22.0f : 29.5f;
        float sun_y = (weather_kind == 0) ? 17.0f : 10.8f;
        float halo_r = ((weather_kind == 0) ? 13.0f : 10.5f) * sc;
        float sun_r = ((weather_kind == 0) ? 8.2f : 6.4f) * sc;
        draw_ios_radial_glow(ctx, ox + sun_x * sc, oy + sun_y * sc, halo_r, mod_rgb(0xfde047, 0.52f));

        D2D1_GRADIENT_STOP sstops[4] = {
            { 0.0f, mod_rgb(0xfff8c5) },
            { 0.45f, mod_rgb(0xfacc15) },
            { 0.82f, mod_rgb(0xf59e0b) },
            { 1.0f, mod_rgb(0xea580c) },
        };
        winrt::com_ptr<ID2D1GradientStopCollection> sgsc;
        if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(sstops, 4, sgsc.put())) && sgsc) {
            winrt::com_ptr<ID2D1RadialGradientBrush> sbr;
            D2D1_POINT_2F c = pt(sun_x, sun_y);
            if (SUCCEEDED(ctx.dc->CreateRadialGradientBrush(
                    D2D1::RadialGradientBrushProperties(c, D2D1::Point2F(-sun_r * 0.25f, -sun_r * 0.28f), sun_r * 1.15f, sun_r * 1.15f),
                    sgsc.get(), sbr.put())) && sbr) {
                ctx.dc->FillEllipse(D2D1::Ellipse(c, sun_r, sun_r), sbr.get());
            }
        }
    } else if (weather_kind == 4) {
        // Glowing iOS night crescent moon peeking cleanly from upper-right
        float mx = ox + 30.8f * sc;
        float my = oy + 9.4f * sc;
        draw_ios_radial_glow(ctx, mx, my, 10.5f * sc, mod_rgb(0x93c5fd, 0.38f));
        draw_ios_moon_filled(ctx, mx, my, 15.5f * sc, mod_rgb(0xfef08a, 0.98f));
    }

    if (weather_kind != 0) {
        const float cy_off = (weather_kind == 3) ? -2.2f : 0.0f;
        auto cpt = [&](float px, float py) { return pt(px, py + cy_off); };

        // Soft cloud drop shadow ellipse
        winrt::com_ptr<ID2D1SolidColorBrush> sh_br;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(mod_rgb(0x0f172a, 0.18f), sh_br.put())) && sh_br) {
            ctx.dc->FillEllipse(D2D1::Ellipse(cpt(19.8f, 24.6f), 11.5f * sc, 1.8f * sc), sh_br.get());
        }

        // Exact volumetric cloud path from MAIN_CLOUD_PATH
        winrt::com_ptr<ID2D1PathGeometry> cloud_geo;
        winrt::com_ptr<ID2D1GeometrySink> cs;
        if (SUCCEEDED(ctx.factory->CreatePathGeometry(cloud_geo.put())) && SUCCEEDED(cloud_geo->Open(cs.put()))) {
            cs->BeginFigure(cpt(10.5f, 24.0f), D2D1_FIGURE_BEGIN_FILLED);
            cs->AddBezier(D2D1::BezierSegment(cpt(7.2f, 24.0f), cpt(5.0f, 21.6f), cpt(5.0f, 18.6f)));
            cs->AddBezier(D2D1::BezierSegment(cpt(5.0f, 15.8f), cpt(7.0f, 13.5f), cpt(9.8f, 13.1f)));
            cs->AddBezier(D2D1::BezierSegment(cpt(11.2f, 8.9f), cpt(15.1f, 6.5f), cpt(19.6f, 6.8f)));
            cs->AddBezier(D2D1::BezierSegment(cpt(23.8f, 7.1f), cpt(27.1f, 9.8f), cpt(28.1f, 13.5f)));
            cs->AddBezier(D2D1::BezierSegment(cpt(31.6f, 13.6f), cpt(34.4f, 16.2f), cpt(34.4f, 19.3f)));
            cs->AddBezier(D2D1::BezierSegment(cpt(34.4f, 22.1f), cpt(32.1f, 24.0f), cpt(29.1f, 24.0f)));
            cs->EndFigure(D2D1_FIGURE_END_CLOSED);
            cs->Close();

            D2D1_GRADIENT_STOP cstops[3] = {
                { 0.0f, weather_kind == 4 ? mod_rgb(0xdbeafe) : (weather_kind == 3 ? mod_rgb(0xf1f5f9) : mod_rgb(0xffffff)) },
                { 0.56f, weather_kind == 4 ? mod_rgb(0x94a3b8) : (weather_kind == 3 ? mod_rgb(0xcbd5e1) : mod_rgb(0xeef4fc)) },
                { 1.0f, weather_kind == 4 ? mod_rgb(0x64748b) : (weather_kind == 3 ? mod_rgb(0x94a3b8) : mod_rgb(0xbed2e8)) },
            };
            winrt::com_ptr<ID2D1GradientStopCollection> cgsc;
            if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(cstops, 3, cgsc.put())) && cgsc) {
                winrt::com_ptr<ID2D1LinearGradientBrush> cbr;
                if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(cpt(0, 6.5f), cpt(0, 24.0f)), cgsc.get(), cbr.put())) && cbr) {
                    ctx.dc->FillGeometry(cloud_geo.get(), cbr.get());
                }
            }

            // Internal volumetric white puffs & warm sunlight / cool moonlight spill clipped to cloud silhouette
            ctx.dc->PushLayer(D2D1::LayerParameters1(D2D1::RectF(x, y, x + w, y + h), cloud_geo.get()), nullptr);
            float puff_a = (weather_kind == 4) ? 0.45f : 0.88f;
            draw_ios_radial_glow(ctx, ox + 19.4f * sc, oy + (11.6f + cy_off) * sc, 8.2f * sc, mod_rgb(0xffffff, puff_a));
            draw_ios_radial_glow(ctx, ox + 11.2f * sc, oy + (16.5f + cy_off) * sc, 5.6f * sc, mod_rgb(0xffffff, puff_a * 0.88f));
            draw_ios_radial_glow(ctx, ox + 28.2f * sc, oy + (16.4f + cy_off) * sc, 6.0f * sc, mod_rgb(0xffffff, puff_a * 0.84f));
            if (weather_kind == 1) {
                draw_ios_radial_glow(ctx, ox + 28.5f * sc, oy + (13.5f + cy_off) * sc, 11.0f * sc, mod_rgb(0xfef3c7, 0.50f));
            } else if (weather_kind == 4) {
                draw_ios_radial_glow(ctx, ox + 28.0f * sc, oy + (13.5f + cy_off) * sc, 10.0f * sc, mod_rgb(0x93c5fd, 0.36f));
            }
            ctx.dc->PopLayer();
        }

        // Apple Weather sky-blue rain streaks for rain state
        if (weather_kind == 3) {
            winrt::com_ptr<ID2D1SolidColorBrush> drop_br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(mod_rgb(0x38bdf8, 0.96f), drop_br.put())) && drop_br) {
                const float rxs[3] = { 13.0f, 19.8f, 26.6f };
                const float rys[3] = { 24.4f, 25.8f, 24.4f };
                for (int i = 0; i < 3; ++i) {
                    ctx.dc->DrawLine(
                        pt(rxs[i], rys[i]),
                        pt(rxs[i] - 1.6f, rys[i] + 4.4f),
                        drop_br.get(),
                        std::max(1.5f, 2.0f * sc),
                        ctx.round_stroke
                    );
                }
            }
        }
    }
}

void draw_ios_aqi_spectrum_bar(ModuleDrawCtx& ctx, const D2D1_RECT_F& bar_r, float aqi_value) {
    if (!ctx.dc) return;
    const float bw = bar_r.right - bar_r.left;
    const float bh = bar_r.bottom - bar_r.top;
    if (bw <= 6.0f) return;

    D2D1_GRADIENT_STOP stops[5] = {
        { 0.00f, mod_rgb(0x22c55e) },
        { 0.35f, mod_rgb(0xeab308) },
        { 0.62f, mod_rgb(0xf97316) },
        { 0.82f, mod_rgb(0xef4444) },
        { 1.00f, mod_rgb(0xa855f7) },
    };
    winrt::com_ptr<ID2D1GradientStopCollection> gsc;
    if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 5, gsc.put())) && gsc) {
        winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
        if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(bar_r.left, 0), D2D1::Point2F(bar_r.right, 0)), gsc.get(), gbr.put())) && gbr) {
            ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(bar_r, bh * 0.5f, bh * 0.5f), gbr.get());
        }
    }

    float safe_aqi = mod_safe_clamp(aqi_value, 0.0f, 250.0f, 42.0f);
    float pct = std::clamp(safe_aqi / 250.0f, 0.04f, 0.96f);
    float mx = bar_r.left + bw * pct;
    float my = (bar_r.top + bar_r.bottom) * 0.5f;
    draw_ios_radial_glow(ctx, mx, my, 6.5f, mod_rgb(0xffffff, 0.70f));
    winrt::com_ptr<ID2D1SolidColorBrush> dot_br, ring_br;
    ctx.dc->CreateSolidColorBrush(mod_rgb(0xffffff), dot_br.put());
    ctx.dc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.22f), ring_br.put());
    if (dot_br) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(mx, my), 3.5f, 3.5f), dot_br.get());
    if (ring_br) ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(mx, my), 3.5f, 3.5f), ring_br.get(), 0.9f);
}

void draw_ios_symmetric_waveform(ModuleDrawCtx& ctx, float x, float cy, bool active, bool compact) {
    if (!ctx.dc) return;
    static constexpr float kCompH[7] = { 3, 6, 9, 10, 8, 5, 3 };
    static constexpr float kFullH[13] = { 4, 7, 12, 8, 15, 11, 16, 9, 13, 7, 10, 6, 4 };
    const int n = compact ? 7 : 13;
    const float step = compact ? 3.8f : 4.2f;
    const float bar_w = compact ? 2.0f : 2.2f;
    D2D1_COLOR_F col = ctx.is_follow_light
        ? (active ? mod_rgb(0x0369a1, 0.85f) : mod_rgb(0x0f172a, 0.34f))
        : (active ? mod_rgb(0xbae6fd, 0.90f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.38f));
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;

    const float h_scale = ctx.is_dense ? 0.62f : 1.0f;
    for (int i = 0; i < n; ++i) {
        float base_h = (compact ? kCompH[i] : kFullH[i]) * h_scale;
        float bh = active ? std::max(2.0f, base_h) : std::max(2.0f, base_h * 0.45f);
        float bx = x + static_cast<float>(i) * step;
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx, cy - bh * 0.5f, bx + bar_w, cy + bh * 0.5f), bar_w * 0.5f, bar_w * 0.5f), br.get());
    }
}

void draw_ios_horizon_curve(ModuleDrawCtx& ctx, D2D1_COLOR_F color) {
    if (!ctx.dc || !ctx.factory) return;
    const D2D1_RECT_F& r = ctx.card_rect;
    const float sx = ctx.w / 120.0f;
    const float sy = ctx.h / 40.0f;
    auto pt = [&](float px, float py) { return D2D1::Point2F(r.left + px * sx, r.top + py * sy); };

    winrt::com_ptr<ID2D1PathGeometry> line_geo, fill_geo;
    winrt::com_ptr<ID2D1GeometrySink> ls, fs;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(fill_geo.put())) && SUCCEEDED(fill_geo->Open(fs.put()))) {
        fs->BeginFigure(pt(0, 39), D2D1_FIGURE_BEGIN_FILLED);
        fs->AddQuadraticBezier(D2D1::QuadraticBezierSegment(pt(60, 24), pt(120, 39)));
        fs->AddLine(pt(120, 40));
        fs->AddLine(pt(0, 40));
        fs->EndFigure(D2D1_FIGURE_END_CLOSED);
        fs->Close();
        winrt::com_ptr<ID2D1SolidColorBrush> fbr;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(D2D1::ColorF(color.r, color.g, color.b, 0.16f), fbr.put())) && fbr) {
            ctx.dc->FillGeometry(fill_geo.get(), fbr.get());
        }
    }
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(line_geo.put())) && SUCCEEDED(line_geo->Open(ls.put()))) {
        ls->BeginFigure(pt(0, 39), D2D1_FIGURE_BEGIN_HOLLOW);
        ls->AddQuadraticBezier(D2D1::QuadraticBezierSegment(pt(60, 22), pt(120, 39)));
        ls->EndFigure(D2D1_FIGURE_END_OPEN);
        ls->Close();
        winrt::com_ptr<ID2D1SolidColorBrush> lbr;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(D2D1::ColorF(color.r, color.g, color.b, 0.45f), lbr.put())) && lbr) {
            ctx.dc->DrawGeometry(line_geo.get(), lbr.get(), 1.4f, ctx.round_stroke);
        }
    }
}

void draw_ios_skip_glyph(ModuleDrawCtx& ctx, float cx, float cy, float size, bool forward, D2D1_COLOR_F color) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1Factory> fac;
    ID2D1Factory* f = ctx.factory;
    if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }
    if (!f) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.5f;
    float dir = forward ? 1.0f : -1.0f;

    // Rounded-corner solid triangle + rounded pill bar (SF Symbols forward.end.fill)
    D2D1_POINT_2F p[3] = {
        D2D1::Point2F(cx - dir * r * 0.72f, cy - r * 0.68f),
        D2D1::Point2F(cx + dir * r * 0.44f, cy),
        D2D1::Point2F(cx - dir * r * 0.72f, cy + r * 0.68f)
    };
    const float cr = std::clamp(size * 0.12f, 0.8f, 2.8f);
    auto inset_pt = [&](D2D1_POINT_2F a, D2D1_POINT_2F b) {
        float dx = b.x - a.x, dy = b.y - a.y;
        float len = std::hypot(dx, dy);
        float t = (len > 1e-4f) ? std::min(0.32f, cr / len) : 0.0f;
        return D2D1::Point2F(a.x + dx * t, a.y + dy * t);
    };
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(f->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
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
    float bar_w = std::max(1.4f, size * 0.15f);
    float bar_x = cx + dir * r * 0.62f;
    ctx.dc->FillRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(bar_x - bar_w * 0.5f, cy - r * 0.68f, bar_x + bar_w * 0.5f, cy + r * 0.68f), bar_w * 0.5f, bar_w * 0.5f),
        br.get()
    );
}

void draw_ios_cloud_rain(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    winrt::com_ptr<ID2D1Factory> fac;
    ID2D1Factory* f = ctx.factory;
    if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }

    float r = size * 0.5f;
    float sw = std::max(1.25f, size * 0.105f);
    // True SF Symbols 3-puff cloud contour instead of a pill rectangle
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (f && SUCCEEDED(f->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - r * 0.52f, cy + r * 0.16f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx - r * 0.88f, cy + r * 0.16f),
            D2D1::Point2F(cx - r * 0.90f, cy - r * 0.36f),
            D2D1::Point2F(cx - r * 0.50f, cy - r * 0.38f)
        ));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx - r * 0.38f, cy - r * 0.84f),
            D2D1::Point2F(cx + r * 0.34f, cy - r * 0.86f),
            D2D1::Point2F(cx + r * 0.44f, cy - r * 0.36f)
        ));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx + r * 0.88f, cy - r * 0.34f),
            D2D1::Point2F(cx + r * 0.88f, cy + r * 0.16f),
            D2D1::Point2F(cx + r * 0.52f, cy + r * 0.16f)
        ));
        sink->AddLine(D2D1::Point2F(cx - r * 0.52f, cy + r * 0.16f));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }
    // 3 slanted iOS rain streaks
    const float oxs[3] = { -0.38f, 0.04f, 0.46f };
    const float oys[3] = { 0.38f, 0.46f, 0.38f };
    for (int i = 0; i < 3; ++i) {
        ctx.dc->DrawLine(
            D2D1::Point2F(cx + r * oxs[i], cy + r * oys[i]),
            D2D1::Point2F(cx + r * (oxs[i] - 0.15f), cy + r * (oys[i] + 0.38f)),
            br.get(), sw, ctx.round_stroke
        );
    }
}

void draw_ios_smile(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.5f;
    float sw = std::max(1.4f, size * 0.115f);
    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.82f, r * 0.82f), br.get(), sw);
    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - r * 0.28f, cy - r * 0.18f), sw * 0.65f, sw * 0.65f), br.get());
    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + r * 0.28f, cy - r * 0.18f), sw * 0.65f, sw * 0.65f), br.get());
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - r * 0.38f, cy + r * 0.18f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx, cy + r * 0.54f), D2D1::Point2F(cx + r * 0.38f, cy + r * 0.18f)));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }
}

void draw_ios_eye(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1Factory> fac;
    ID2D1Factory* f = ctx.factory;
    if (!f) { ctx.dc->GetFactory(fac.put()); f = fac.get(); }
    if (!f) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    float r = size * 0.5f;
    float sw = std::max(1.25f, size * 0.105f);
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(f->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - r * 0.88f, cy), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx - r * 0.48f, cy - r * 0.62f),
            D2D1::Point2F(cx + r * 0.48f, cy - r * 0.62f),
            D2D1::Point2F(cx + r * 0.88f, cy)
        ));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx + r * 0.48f, cy + r * 0.62f),
            D2D1::Point2F(cx - r * 0.48f, cy + r * 0.62f),
            D2D1::Point2F(cx - r * 0.88f, cy)
        ));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }
    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.28f, r * 0.28f), br.get(), sw);
    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.11f, r * 0.11f), br.get());
}

} // namespace gili
