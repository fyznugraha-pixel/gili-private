#include "widgets/core_widgets.h"
#include "widgets/start_icon_glyphs.h"
#include "core/i18n.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace gili {

namespace {

D2D1_COLOR_F rgba(float r, float g, float b, float a) {
    return D2D1::ColorF(r, g, b, a);
}

D2D1_COLOR_F to_d2d(const ColorF& c, float a = -1.0f) {
    return D2D1::ColorF(c.r, c.g, c.b, a >= 0.0f ? a : c.a);
}

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

D2D1_MATRIX_3X2_F make_button_transform(const RectF& r, float scale, float ox, float oy) {
    float cx = r.x + r.width * 0.5f;
    float cy = r.y + r.height * 0.5f;
    return D2D1::Matrix3x2F::Scale(scale, scale, D2D1::Point2F(cx, cy))
        * D2D1::Matrix3x2F::Translation(ox, oy);
}

void draw_arc_stroke(
    ID2D1DeviceContext* dc,
    D2D1_POINT_2F start_pt,
    D2D1_POINT_2F end_pt,
    float radius,
    ID2D1Brush* brush,
    float stroke_w,
    ID2D1StrokeStyle* style = nullptr
) {
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;
    winrt::com_ptr<ID2D1PathGeometry> path;
    if (FAILED(factory->CreatePathGeometry(path.put())) || !path) return;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(path->Open(sink.put())) || !sink) return;
    sink->BeginFigure(start_pt, D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT seg{};
    seg.point = end_pt;
    seg.size = D2D1::SizeF(radius, radius);
    seg.rotationAngle = 0.0f;
    seg.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
    seg.arcSize = D2D1_ARC_SIZE_SMALL;
    sink->AddArc(seg);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    dc->DrawGeometry(path.get(), brush, stroke_w, style);
}

} // namespace

void CoreWidgetsRenderer::shutdown() {
    icon_cache_.shutdown();
    module_renderer_.reset();
    clock_renderer_.reset();
    label_fmt_ = nullptr;
    bat_pct_fmt_ = nullptr;
    search_hint_fmt_ = nullptr;
}

void CoreWidgetsRenderer::ensure_formats(IDWriteFactory* dw) {
    if (!dw) return;
    clock_renderer_.init(dw);
    if (!label_fmt_) {
        module_renderer_.init(dw);
        dw->CreateTextFormat(L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_MEDIUM,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.0f, L"en-US", label_fmt_.put());
        if (label_fmt_) {
            label_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            label_fmt_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            label_fmt_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            winrt::com_ptr<IDWriteInlineObject> ellipsis;
            dw->CreateEllipsisTrimmingSign(label_fmt_.get(), ellipsis.put());
            DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            label_fmt_->SetTrimming(&trim, ellipsis.get());
        }
    }
    if (!bat_pct_fmt_) {
        // Exact SystemTrayGroup.tsx: text-[11px] font-semibold font-mono
        dw->CreateTextFormat(L"Cascadia Mono", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 10.8f, L"en-US", bat_pct_fmt_.put());
        if (bat_pct_fmt_) {
            bat_pct_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            bat_pct_fmt_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
    }
    if (!search_hint_fmt_) {
        dw->CreateTextFormat(L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 9.2f, L"en-US", search_hint_fmt_.put());
        if (search_hint_fmt_) {
            search_hint_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            search_hint_fmt_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            search_hint_fmt_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
    }
}

void CoreWidgetsRenderer::draw_search_glyph(
    ID2D1DeviceContext* dc,
    const RectF& r,
    ID2D1Brush* ink,
    ID2D1Brush* sub_ink,
    ID2D1Brush* accent,
    SearchButtonStyle btn_style,
    bool hovered,
    bool pressed,
    DockPosition pos,
    bool is_light,
    ID2D1StrokeStyle* round_stroke
) {
    auto draw_lens = [&](float cx, float cy, float rad, float stroke_w, float handle_len) {
        winrt::com_ptr<ID2D1SolidColorBrush> duo_fill;
        D2D1_COLOR_F df = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.12f)
                                   : rgba(1.0f, 1.0f, 1.0f, 0.15f);
        if (SUCCEEDED(dc->CreateSolidColorBrush(df, duo_fill.put())) && duo_fill) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), duo_fill.get());
        }
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), ink, stroke_w);
        const float d0 = rad * 0.71f;
        dc->DrawLine(
            D2D1::Point2F(cx + d0, cy + d0),
            D2D1::Point2F(cx + d0 + handle_len, cy + d0 + handle_len),
            ink,
            stroke_w + 0.2f,
            round_stroke
        );
    };

    const bool can_pill = (pos == DockPosition::Bottom || pos == DockPosition::Top) && (r.width >= 54.0f);
    if (can_pill && (btn_style == SearchButtonStyle::Pill || btn_style == SearchButtonStyle::Spotlight)) {
        float scale = pressed ? 0.98f : 1.0f;
        D2D1_MATRIX_3X2_F prev;
        dc->GetTransform(&prev);
        if (pressed) {
            dc->SetTransform(make_button_transform(r, scale, 0.0f, 0.0f) * prev);
        }

        const float pill_h = std::clamp(r.height - 6.0f, 24.0f, 34.0f);
        const float py = r.y + (r.height - pill_h) * 0.5f;
        const D2D1_RECT_F pr = D2D1::RectF(r.x + 1.0f, py, r.x + r.width - 1.0f, py + pill_h);
        const float rad = pill_h * 0.5f;

        winrt::com_ptr<ID2D1SolidColorBrush> bg_br, bd_br;
        D2D1_COLOR_F bg_col = is_light
            ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, hovered ? 0.12f : 0.075f)
            : rgba(1.0f, 1.0f, 1.0f, hovered ? 0.15f : 0.095f);
        D2D1_COLOR_F bd_col = is_light
            ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, hovered ? 0.20f : 0.12f)
            : rgba(1.0f, 1.0f, 1.0f, hovered ? 0.24f : 0.14f);
        if (SUCCEEDED(dc->CreateSolidColorBrush(bg_col, bg_br.put())) && bg_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(pr, rad, rad), bg_br.get());
        }
        if (SUCCEEDED(dc->CreateSolidColorBrush(bd_col, bd_br.put())) && bd_br) {
            dc->DrawRoundedRectangle(D2D1::RoundedRect(pr, rad, rad), bd_br.get(), 1.0f);
        }

        dc->PushAxisAlignedClip(pr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

        const float cy = py + pill_h * 0.5f;
        draw_lens(pr.left + 15.0f, cy - 1.0f, 4.35f, 1.45f, 2.7f);

        float text_right = pr.right - 10.0f;
        if (btn_style == SearchButtonStyle::Spotlight && pr.right - pr.left >= 124.0f) {
            const float kw = 40.0f;
            const float kh = std::min(18.0f, pill_h - 8.0f);
            const D2D1_RECT_F kr = D2D1::RectF(pr.right - kw - 6.0f, cy - kh * 0.5f, pr.right - 6.0f, cy + kh * 0.5f);
            winrt::com_ptr<ID2D1SolidColorBrush> kbg, kbd;
            D2D1_COLOR_F kc = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.08f) : rgba(1.0f, 1.0f, 1.0f, 0.10f);
            D2D1_COLOR_F kbc = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.14f) : rgba(1.0f, 1.0f, 1.0f, 0.14f);
            if (SUCCEEDED(dc->CreateSolidColorBrush(kc, kbg.put())) && kbg) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(kr, 5.0f, 5.0f), kbg.get());
            }
            if (SUCCEEDED(dc->CreateSolidColorBrush(kbc, kbd.put())) && kbd) {
                dc->DrawRoundedRectangle(D2D1::RoundedRect(kr, 5.0f, 5.0f), kbd.get(), 0.85f);
            }
            if (search_hint_fmt_ && sub_ink) {
                const wchar_t* ktxt = L"Win+S";
                dc->DrawTextW(ktxt, 5, search_hint_fmt_.get(), kr, sub_ink);
            }
            text_right = kr.left - 6.0f;
        }

        if (label_fmt_ && text_right > pr.left + 32.0f) {
            const wchar_t* txt = (btn_style == SearchButtonStyle::Pill)
                ? trw(L"Cari...", L"Search...")
                : trw(L"Cari", L"Search");
            ID2D1Brush* tbr = hovered ? ink : (sub_ink ? sub_ink : ink);
            dc->DrawTextW(
                txt,
                static_cast<UINT32>(std::wcslen(txt)),
                label_fmt_.get(),
                D2D1::RectF(pr.left + 28.0f, pr.top, text_right, pr.bottom),
                tbr
            );
        }

        dc->PopAxisAlignedClip();
        dc->SetTransform(prev);
        return;
    }

    // Icon Only or Glass Circle
    float scale = pressed ? 0.95f : (hovered ? 1.07f : 1.0f);
    float oy = hovered ? (pos == DockPosition::Bottom ? -2.0f : (pos == DockPosition::Top ? 2.0f : 0.0f)) : 0.0f;
    float ox = hovered ? (pos == DockPosition::Left ? 2.0f : (pos == DockPosition::Right ? -2.0f : 0.0f)) : 0.0f;

    D2D1_MATRIX_3X2_F prev;
    dc->GetTransform(&prev);
    dc->SetTransform(make_button_transform(r, scale, ox, oy) * prev);

    if (btn_style == SearchButtonStyle::Circle) {
        const float cx = r.x + r.width * 0.5f;
        const float cy = r.y + r.height * 0.5f;
        const float badge_r = std::clamp(std::min(r.width, r.height) * 0.39f, 11.0f, 18.0f);
        winrt::com_ptr<ID2D1SolidColorBrush> cbg;
        D2D1_COLOR_F fc = is_light
            ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, hovered ? 0.12f : 0.07f)
            : rgba(1.0f, 1.0f, 1.0f, hovered ? 0.16f : 0.09f);
        if (SUCCEEDED(dc->CreateSolidColorBrush(fc, cbg.put())) && cbg) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), badge_r, badge_r), cbg.get());
        }
        if (accent) {
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), badge_r, badge_r), accent, hovered ? 1.55f : 1.25f);
        }
        draw_lens(cx - 1.25f, cy - 1.25f, 4.6f, 1.55f, 2.9f);
        dc->SetTransform(prev);
        return;
    }

    float cx = r.x + r.width * 0.5f - 1.45f;
    float cy = r.y + r.height * 0.5f - 1.45f;
    draw_lens(cx, cy, 5.25f, 1.6f, 3.35f);

    dc->SetTransform(prev);
}

void CoreWidgetsRenderer::draw_chevron_glyph(
    ID2D1DeviceContext* dc, const RectF& r, ID2D1Brush* ink, DockPosition pos, bool is_light, ID2D1StrokeStyle* round_stroke
) {
    // Duotone hidden tray chevron: circular backing + single continuous joined chevron
    float cx = r.x + r.width * 0.5f;
    float cy = r.y + r.height * 0.5f;

    winrt::com_ptr<ID2D1SolidColorBrush> duo_bg;
    D2D1_COLOR_F bg = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.10f)
                               : rgba(1.0f, 1.0f, 1.0f, 0.11f);
    if (SUCCEEDED(dc->CreateSolidColorBrush(bg, duo_bg.put())) && duo_bg) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 8.2f, 8.2f), duo_bg.get());
    }

    float s = 3.55f;
    D2D1_POINT_2F p0, p1, p2;
    if (pos == DockPosition::Bottom) {
        p0 = D2D1::Point2F(cx - s, cy + s * 0.36f);
        p1 = D2D1::Point2F(cx, cy - s * 0.50f);
        p2 = D2D1::Point2F(cx + s, cy + s * 0.36f);
    } else if (pos == DockPosition::Top) {
        p0 = D2D1::Point2F(cx - s, cy - s * 0.36f);
        p1 = D2D1::Point2F(cx, cy + s * 0.50f);
        p2 = D2D1::Point2F(cx + s, cy - s * 0.36f);
    } else if (pos == DockPosition::Left) {
        p0 = D2D1::Point2F(cx - s * 0.36f, cy - s);
        p1 = D2D1::Point2F(cx + s * 0.50f, cy);
        p2 = D2D1::Point2F(cx - s * 0.36f, cy + s);
    } else {
        p0 = D2D1::Point2F(cx + s * 0.36f, cy - s);
        p1 = D2D1::Point2F(cx - s * 0.50f, cy);
        p2 = D2D1::Point2F(cx + s * 0.36f, cy + s);
    }

    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (factory && SUCCEEDED(factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(p1);
        sink->AddLine(p2);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        dc->DrawGeometry(geo.get(), ink, 1.7f, round_stroke);
    } else {
        dc->DrawLine(p0, p1, ink, 1.7f, round_stroke);
        dc->DrawLine(p1, p2, ink, 1.7f, round_stroke);
    }
}

void CoreWidgetsRenderer::draw_wifi_glyph(
    ID2D1DeviceContext* dc, const RectF& r, ID2D1Brush* ink, bool connected, bool is_light, ID2D1StrokeStyle* round_stroke
) {
    // SF Symbols Wi-Fi: exact trig-anchored concentric arcs + clean wifi.slash when disconnected
    float cx = r.x + r.width * 0.5f;
    float cy = r.y + r.height * 0.5f + 4.4f;

    winrt::com_ptr<ID2D1SolidColorBrush> duo_track;
    D2D1_COLOR_F tr = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.34f)
                               : rgba(1.0f, 1.0f, 1.0f, 0.34f);
    dc->CreateSolidColorBrush(tr, duo_track.put());

    ID2D1Brush* arc_br = connected ? ink : (duo_track ? duo_track.get() : ink);
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 1.35f, 1.35f), arc_br);

    constexpr float kSin43 = 0.6820f;
    constexpr float kCos43 = 0.7314f;
    const float radii[3] = { 3.65f, 6.25f, 8.85f };
    for (int i = 0; i < 3; ++i) {
        float rad = radii[i];
        float dx = rad * kSin43;
        float dy = rad * kCos43;
        draw_arc_stroke(
            dc,
            D2D1::Point2F(cx - dx, cy - dy),
            D2D1::Point2F(cx + dx, cy - dy),
            rad,
            arc_br,
            1.55f,
            round_stroke
        );
    }

    if (!connected) {
        // SF Symbols wifi.slash diagonal strike optically centered on arcs + dot
        dc->DrawLine(
            D2D1::Point2F(cx - 6.2f, cy - 9.4f),
            D2D1::Point2F(cx + 6.2f, cy + 0.8f),
            ink,
            1.55f,
            round_stroke
        );
    }
}

void CoreWidgetsRenderer::draw_volume_glyph(
    ID2D1DeviceContext* dc, const RectF& r, ID2D1Brush* ink, float volume, bool muted, bool is_light, ID2D1StrokeStyle* round_stroke
) {
    // SF Symbols speaker: soft rounded-corner body + true concentric radial sound waves
    float cx = r.x + r.width * 0.5f - 1.4f;
    float cy = r.y + r.height * 0.5f;

    winrt::com_ptr<ID2D1SolidColorBrush> duo_fill, duo_track, mute_br;
    D2D1_COLOR_F df = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.20f)
                               : rgba(1.0f, 1.0f, 1.0f, 0.24f);
    D2D1_COLOR_F tr = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.26f)
                               : rgba(1.0f, 1.0f, 1.0f, 0.26f);
    dc->CreateSolidColorBrush(df, duo_fill.put());
    dc->CreateSolidColorBrush(tr, duo_track.put());
    dc->CreateSolidColorBrush(rgba(255.0f / 255.0f, 69.0f / 255.0f, 58.0f / 255.0f, 0.96f), mute_br.put());

    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (factory) {
        winrt::com_ptr<ID2D1PathGeometry> spk;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(factory->CreatePathGeometry(spk.put())) && SUCCEEDED(spk->Open(sink.put()))) {
            // Softened iOS speaker silhouette with rounded back and cone corners
            sink->BeginFigure(D2D1::Point2F(cx - 4.7f, cy - 1.1f), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
                D2D1::Point2F(cx - 4.7f, cy - 2.15f), D2D1::Point2F(cx - 3.65f, cy - 2.15f)));
            sink->AddLine(D2D1::Point2F(cx - 2.0f, cy - 2.15f));
            sink->AddLine(D2D1::Point2F(cx + 0.55f, cy - 4.55f));
            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
                D2D1::Point2F(cx + 1.35f, cy - 5.15f), D2D1::Point2F(cx + 1.35f, cy - 4.05f)));
            sink->AddLine(D2D1::Point2F(cx + 1.35f, cy + 4.05f));
            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
                D2D1::Point2F(cx + 1.35f, cy + 5.15f), D2D1::Point2F(cx + 0.55f, cy + 4.55f)));
            sink->AddLine(D2D1::Point2F(cx - 2.0f, cy + 2.15f));
            sink->AddLine(D2D1::Point2F(cx - 3.65f, cy + 2.15f));
            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
                D2D1::Point2F(cx - 4.7f, cy + 2.15f), D2D1::Point2F(cx - 4.7f, cy + 1.1f)));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            if (duo_fill) dc->FillGeometry(spk.get(), duo_fill.get());
            dc->DrawGeometry(spk.get(), ink, 1.45f, round_stroke);
        }
    }

    if (muted || volume <= 0.005f) {
        ID2D1Brush* xbr = mute_br ? mute_br.get() : ink;
        dc->DrawLine(D2D1::Point2F(cx + 3.6f, cy - 2.1f), D2D1::Point2F(cx + 7.6f, cy + 2.1f), xbr, 1.55f, round_stroke);
        dc->DrawLine(D2D1::Point2F(cx + 7.6f, cy - 2.1f), D2D1::Point2F(cx + 3.6f, cy + 2.1f), xbr, 1.55f, round_stroke);
    } else {
        // True concentric radial wave arcs centered at the speaker mouth
        const float ox = cx + 0.9f;
        constexpr float kCos38 = 0.7880f;
        constexpr float kSin38 = 0.6157f;
        const float r1 = 3.55f;
        const float r2 = 6.25f;
        draw_arc_stroke(
            dc,
            D2D1::Point2F(ox + r1 * kCos38, cy - r1 * kSin38),
            D2D1::Point2F(ox + r1 * kCos38, cy + r1 * kSin38),
            r1, ink, 1.5f, round_stroke
        );
        ID2D1Brush* outer_br = (volume > 0.45f) ? ink : (duo_track ? duo_track.get() : ink);
        draw_arc_stroke(
            dc,
            D2D1::Point2F(ox + r2 * kCos38, cy - r2 * kSin38),
            D2D1::Point2F(ox + r2 * kCos38, cy + r2 * kSin38),
            r2, outer_br, 1.5f, round_stroke
        );
    }
}

void CoreWidgetsRenderer::draw_battery_glyph(
    ID2D1DeviceContext* dc, const RectF& r, ID2D1Brush* ink, ID2D1Brush* /*accent*/, const SystemTrayTelemetry& tel, bool is_vert, bool is_light
) {
    // Modern iOS battery capsule: translucent shell + flush D-cap terminal + crisp knockout charging bolt
    const float pct = tel.battery_present ? std::clamp(static_cast<float>(tel.battery_percent) / 100.0f, 0.0f, 1.0f) : 1.0f;
    const bool is_charging = tel.battery_charging;
    const bool is_low = tel.battery_present && !is_charging && (tel.battery_percent <= 20);

    D2D1_COLOR_F shell_fill{};
    D2D1_COLOR_F shell_stroke{};
    D2D1_COLOR_F cap_col{};
    D2D1_COLOR_F fill_top{};
    D2D1_COLOR_F fill_bot{};
    D2D1_COLOR_F text_col{};

    if (is_charging) {
        shell_fill = is_light ? rgba(48.0f / 255.0f, 209.0f / 255.0f, 88.0f / 255.0f, 0.18f)
                              : rgba(48.0f / 255.0f, 209.0f / 255.0f, 88.0f / 255.0f, 0.18f);
        shell_stroke = is_light ? rgba(36.0f / 255.0f, 138.0f / 255.0f, 61.0f / 255.0f, 0.56f)
                                : rgba(48.0f / 255.0f, 209.0f / 255.0f, 88.0f / 255.0f, 0.60f);
        cap_col = is_light ? rgba(36.0f / 255.0f, 138.0f / 255.0f, 61.0f / 255.0f, 0.54f)
                           : rgba(94.0f / 255.0f, 224.0f / 255.0f, 128.0f / 255.0f, 0.62f);
        fill_top = rgba(74.0f / 255.0f, 222.0f / 255.0f, 128.0f / 255.0f, 0.98f);
        fill_bot = rgba(48.0f / 255.0f, 209.0f / 255.0f, 88.0f / 255.0f, 0.98f);
        text_col = is_light ? rgba(36.0f / 255.0f, 138.0f / 255.0f, 61.0f / 255.0f, 0.96f)
                            : rgba(110.0f / 255.0f, 231.0f / 255.0f, 146.0f / 255.0f, 0.96f);
    } else if (is_low) {
        shell_fill = rgba(255.0f / 255.0f, 69.0f / 255.0f, 58.0f / 255.0f, 0.18f);
        shell_stroke = rgba(255.0f / 255.0f, 69.0f / 255.0f, 58.0f / 255.0f, 0.62f);
        cap_col = rgba(255.0f / 255.0f, 105.0f / 255.0f, 97.0f / 255.0f, 0.56f);
        fill_top = rgba(255.0f / 255.0f, 105.0f / 255.0f, 97.0f / 255.0f, 0.96f);
        fill_bot = rgba(255.0f / 255.0f, 59.0f / 255.0f, 48.0f / 255.0f, 0.96f);
        text_col = is_light ? rgba(215.0f / 255.0f, 0.0f / 255.0f, 21.0f / 255.0f, 0.96f)
                            : rgba(255.0f / 255.0f, 138.0f / 255.0f, 130.0f / 255.0f, 0.96f);
    } else {
        shell_fill = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.12f)
                              : rgba(1.0f, 1.0f, 1.0f, 0.14f);
        shell_stroke = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.36f)
                                : rgba(1.0f, 1.0f, 1.0f, 0.40f);
        cap_col = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.44f)
                           : rgba(1.0f, 1.0f, 1.0f, 0.48f);
        fill_top = is_light ? rgba(30.0f / 255.0f, 41.0f / 255.0f, 59.0f / 255.0f, 0.94f)
                            : rgba(1.0f, 1.0f, 1.0f, 0.96f);
        fill_bot = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.84f)
                            : rgba(226.0f / 255.0f, 232.0f / 255.0f, 240.0f / 255.0f, 0.86f);
        text_col = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.90f)
                            : rgba(1.0f, 1.0f, 1.0f, 0.90f);
    }

    winrt::com_ptr<ID2D1SolidColorBrush> shell_fill_br, shell_stroke_br, cap_br, text_br, bolt_br, bolt_halo_br;
    dc->CreateSolidColorBrush(shell_fill, shell_fill_br.put());
    dc->CreateSolidColorBrush(shell_stroke, shell_stroke_br.put());
    dc->CreateSolidColorBrush(cap_col, cap_br.put());
    dc->CreateSolidColorBrush(text_col, text_br.put());
    dc->CreateSolidColorBrush(rgba(1.0f, 1.0f, 1.0f, 0.98f), bolt_br.put());
    dc->CreateSolidColorBrush(rgba(6.0f / 255.0f, 58.0f / 255.0f, 32.0f / 255.0f, 0.72f), bolt_halo_br.put());

    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());

    const float cy = r.y + r.height * 0.5f;
    const float bw = 20.5f;
    const float bh = 11.4f;
    const float bx = is_vert ? (r.x + (r.width - bw - 2.4f) * 0.5f) : (r.x + 2.0f);
    const float top = cy - bh * 0.5f;
    const float bot = cy + bh * 0.5f;

    // 1. Translucent shell + refined outline + flush iOS D-shaped terminal cap
    D2D1_ROUNDED_RECT body = D2D1::RoundedRect(D2D1::RectF(bx, top, bx + bw, bot), 3.3f, 3.3f);
    if (shell_fill_br) dc->FillRoundedRectangle(body, shell_fill_br.get());
    if (shell_stroke_br) dc->DrawRoundedRectangle(body, shell_stroke_br.get(), 1.05f);
    if (cap_br) {
        const float cx0 = bx + bw + 0.85f;
        const float cw = 1.65f;
        const float ch = 2.05f;
        winrt::com_ptr<ID2D1PathGeometry> cap_geo;
        winrt::com_ptr<ID2D1GeometrySink> cap_sink;
        if (factory && SUCCEEDED(factory->CreatePathGeometry(cap_geo.put())) && SUCCEEDED(cap_geo->Open(cap_sink.put()))) {
            cap_sink->BeginFigure(D2D1::Point2F(cx0, cy - ch), D2D1_FIGURE_BEGIN_FILLED);
            D2D1_ARC_SEGMENT arc{};
            arc.point = D2D1::Point2F(cx0, cy + ch);
            arc.size = D2D1::SizeF(cw, ch);
            arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
            arc.arcSize = D2D1_ARC_SIZE_SMALL;
            cap_sink->AddArc(arc);
            cap_sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            cap_sink->Close();
            dc->FillGeometry(cap_geo.get(), cap_br.get());
        } else {
            dc->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(cx0, cy - ch, cx0 + cw, cy + ch), 0.85f, 0.85f),
                cap_br.get()
            );
        }
    }

    // 2. Smooth charge bar inside the capsule (omitted cleanly at 0%)
    const float inset = 1.75f;
    const float max_fill_w = bw - inset * 2.0f;
    if (pct > 0.01f) {
        const float fill_w = std::max(2.2f, max_fill_w * pct);
        const float fill_rad = std::min(1.9f, fill_w * 0.5f);
        D2D1_ROUNDED_RECT fill_rr = D2D1::RoundedRect(
            D2D1::RectF(bx + inset, top + inset, bx + inset + fill_w, bot - inset),
            fill_rad, fill_rad
        );
        D2D1_GRADIENT_STOP fstops[2] = { { 0.0f, fill_top }, { 1.0f, fill_bot } };
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        winrt::com_ptr<ID2D1LinearGradientBrush> fill_grad;
        if (SUCCEEDED(dc->CreateGradientStopCollection(fstops, 2, gsc.put())) && gsc) {
            dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(bx, top + inset), D2D1::Point2F(bx, bot - inset)),
                gsc.get(),
                fill_grad.put()
            );
        }
        if (fill_grad) {
            dc->FillRoundedRectangle(fill_rr, fill_grad.get());
        }
    }

    // 3. Crisp charging lightning bolt with subtle knockout contrast halo
    if (is_charging && bolt_br && factory) {
        const float zcx = bx + bw * 0.5f;
        winrt::com_ptr<ID2D1PathGeometry> bolt_geo;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(factory->CreatePathGeometry(bolt_geo.put())) && SUCCEEDED(bolt_geo->Open(sink.put()))) {
            sink->BeginFigure(D2D1::Point2F(zcx + 0.75f, cy - 4.1f), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLine(D2D1::Point2F(zcx - 2.65f, cy + 0.35f));
            sink->AddLine(D2D1::Point2F(zcx - 0.15f, cy + 0.35f));
            sink->AddLine(D2D1::Point2F(zcx - 0.75f, cy + 4.1f));
            sink->AddLine(D2D1::Point2F(zcx + 2.65f, cy - 0.35f));
            sink->AddLine(D2D1::Point2F(zcx + 0.15f, cy - 0.35f));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            if (bolt_halo_br) {
                dc->DrawGeometry(bolt_geo.get(), bolt_halo_br.get(), 1.35f);
            }
            dc->FillGeometry(bolt_geo.get(), bolt_br.get());
        }
    }

    if (!is_vert && bat_pct_fmt_) {
        wchar_t buf[16]{};
        if (tel.battery_present) {
            std::swprintf(buf, 16, L"%d%%", tel.battery_percent);
        } else {
            std::swprintf(buf, 16, L"AC");
        }
        ID2D1Brush* label_br = text_br ? text_br.get() : ink;
        dc->DrawTextW(buf, static_cast<UINT32>(wcslen(buf)), bat_pct_fmt_.get(),
            D2D1::RectF(bx + bw + 5.5f, r.y, r.x + r.width, r.y + r.height), label_br);
    }
}

void CoreWidgetsRenderer::draw_bell_glyph(
    ID2D1DeviceContext* dc, const RectF& r, ID2D1Brush* ink, ID2D1Brush* accent, int unread, bool is_light, ID2D1StrokeStyle* round_stroke
) {
    float cx = r.x + r.width * 0.5f;
    float cy = r.y + r.height * 0.5f;

    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;

    winrt::com_ptr<ID2D1SolidColorBrush> duo_fill, knockout_br;
    D2D1_COLOR_F df = is_light ? rgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.17f)
                               : rgba(1.0f, 1.0f, 1.0f, 0.21f);
    D2D1_COLOR_F ko = is_light ? rgba(244.0f / 255.0f, 246.0f / 255.0f, 250.0f / 255.0f, 0.92f)
                               : rgba(15.0f / 255.0f, 20.0f / 255.0f, 30.0f / 255.0f, 0.88f);
    dc->CreateSolidColorBrush(df, duo_fill.put());
    dc->CreateSolidColorBrush(ko, knockout_br.put());

    // Smooth SF Symbols bell dome with softly rounded bottom lip
    winrt::com_ptr<ID2D1PathGeometry> bell_geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(factory->CreatePathGeometry(bell_geo.put())) && SUCCEEDED(bell_geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - 5.2f, cy + 3.0f), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx - 6.1f, cy + 3.0f), D2D1::Point2F(cx - 5.5f, cy + 2.0f)));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx - 4.4f, cy + 0.7f),
            D2D1::Point2F(cx - 4.5f, cy - 1.3f),
            D2D1::Point2F(cx - 4.1f, cy - 2.6f)
        ));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx - 3.5f, cy - 5.1f),
            D2D1::Point2F(cx - 1.8f, cy - 6.1f),
            D2D1::Point2F(cx, cy - 6.1f)
        ));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx + 1.8f, cy - 6.1f),
            D2D1::Point2F(cx + 3.5f, cy - 5.1f),
            D2D1::Point2F(cx + 4.1f, cy - 2.6f)
        ));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx + 4.5f, cy - 1.3f),
            D2D1::Point2F(cx + 4.4f, cy + 0.7f),
            D2D1::Point2F(cx + 5.5f, cy + 2.0f)
        ));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx + 6.1f, cy + 3.0f), D2D1::Point2F(cx + 5.2f, cy + 3.0f)));
        sink->AddLine(D2D1::Point2F(cx - 5.2f, cy + 3.0f));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        if (duo_fill) dc->FillGeometry(bell_geo.get(), duo_fill.get());
        dc->DrawGeometry(bell_geo.get(), ink, 1.5f, round_stroke);
    }

    // Soft dome top crown (iOS bell knob)
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy - 6.6f), 1.15f, 1.0f), ink);

    // Curved bottom clapper arc
    winrt::com_ptr<ID2D1PathGeometry> clap_geo;
    winrt::com_ptr<ID2D1GeometrySink> clap_sink;
    if (SUCCEEDED(factory->CreatePathGeometry(clap_geo.put())) && SUCCEEDED(clap_geo->Open(clap_sink.put()))) {
        clap_sink->BeginFigure(D2D1::Point2F(cx - 1.85f, cy + 4.85f), D2D1_FIGURE_BEGIN_HOLLOW);
        clap_sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx, cy + 6.75f),
            D2D1::Point2F(cx + 1.85f, cy + 4.85f)
        ));
        clap_sink->EndFigure(D2D1_FIGURE_END_OPEN);
        clap_sink->Close();
        dc->DrawGeometry(clap_geo.get(), ink, 1.55f, round_stroke);
    }

    if (unread > 0 && accent) {
        if (knockout_br) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + 4.7f, cy - 4.7f), 3.7f, 3.7f), knockout_br.get());
        }
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + 4.7f, cy - 4.7f), 2.6f, 2.6f), accent);
    }
}

void CoreWidgetsRenderer::render(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite_factory,
    const NavbarConfig& cfg,
    const GlassSurfacePalette& pal,
    const DockSurfaceMetrics& metrics,
    const DockLayoutResult& layout,
    const std::vector<DockAppItem>& apps,
    const SystemTrayTelemetry& telemetry,
    const DockInteractionRenderState& interaction
) {
    if (!dc) return;
    ensure_formats(dwrite_factory);

    auto accent = parse_hex_color(cfg.accent).value_or(ColorF{ 0.22f, 0.51f, 0.96f, 1.0f });
    const float lb = (pal.light_blend >= 0.0f) ? std::clamp(pal.light_blend, 0.0f, 1.0f) : (pal.is_light ? 1.0f : 0.0f);
    auto lerp_c = [&](D2D1_COLOR_F dark_c, D2D1_COLOR_F light_c) {
        return D2D1::ColorF(
            dark_c.r + (light_c.r - dark_c.r) * lb,
            dark_c.g + (light_c.g - dark_c.g) * lb,
            dark_c.b + (light_c.b - dark_c.b) * lb,
            dark_c.a + (light_c.a - dark_c.a) * lb
        );
    };
    D2D1_COLOR_F ink_col = lerp_c(rgba(1.0f, 1.0f, 1.0f, 0.94f), rgba(0.09f, 0.09f, 0.11f, 0.94f));
    D2D1_COLOR_F muted_ink_col = lerp_c(rgba(1.0f, 1.0f, 1.0f, 0.65f), rgba(0.14f, 0.14f, 0.18f, 0.72f));
    D2D1_COLOR_F sub_col = lerp_c(rgba(1.0f, 1.0f, 1.0f, 0.55f), rgba(0.28f, 0.28f, 0.34f, 0.75f));
    D2D1_COLOR_F hover_col = lerp_c(rgba(1.0f, 1.0f, 1.0f, 0.09f), rgba(0.0f, 0.0f, 0.0f, 0.09f));
    D2D1_COLOR_F cc_hover_col = lerp_c(rgba(1.0f, 1.0f, 1.0f, 0.06f), rgba(0.0f, 0.0f, 0.0f, 0.06f));
    D2D1_COLOR_F sub_hover_col = lerp_c(rgba(1.0f, 1.0f, 1.0f, 0.11f), rgba(0.0f, 0.0f, 0.0f, 0.09f));

    winrt::com_ptr<ID2D1SolidColorBrush> ink_br, muted_ink_br, sub_br, hover_br, cc_hover_br, sub_hover_br, accent_br, accent_glow_br, running_dot_br;
    dc->CreateSolidColorBrush(ink_col, ink_br.put());
    dc->CreateSolidColorBrush(muted_ink_col, muted_ink_br.put());
    dc->CreateSolidColorBrush(sub_col, sub_br.put());
    dc->CreateSolidColorBrush(hover_col, hover_br.put());
    dc->CreateSolidColorBrush(cc_hover_col, cc_hover_br.put());
    dc->CreateSolidColorBrush(sub_hover_col, sub_hover_br.put());
    dc->CreateSolidColorBrush(to_d2d(accent, 1.0f), accent_br.put());
    dc->CreateSolidColorBrush(to_d2d(accent, 0.34f), accent_glow_br.put());
    dc->CreateSolidColorBrush(to_d2d(accent, 0.75f), running_dot_br.put());
    if (!ink_br || !muted_ink_br || !sub_br || !hover_br || !cc_hover_br || !sub_hover_br || !accent_br || !accent_glow_br || !running_dot_br) return;

    D2D1_MATRIX_3X2_F base_xform;
    dc->GetTransform(&base_xform);
    dc->SetTransform(D2D1::Matrix3x2F::Translation(metrics.body_left, metrics.body_top) * base_xform);

    const bool is_dragging_any = (interaction.dragging_app_index >= 0 || interaction.dragging_module_slot >= 0);

    // 1. Control Center grouped pill backdrop: bg-transparent by default, bg-white/[0.06] ONLY on hover (SystemTrayGroup.tsx:380)
    bool cc_hovered = false;
    if (!is_dragging_any && interaction.hovered_item_index >= 0 && interaction.hovered_item_index < static_cast<int>(layout.items.size())) {
        auto k = layout.items[static_cast<size_t>(interaction.hovered_item_index)].kind;
        cc_hovered = (k == DockElementKind::WifiButton || k == DockElementKind::VolumeButton || k == DockElementKind::BatteryButton);
    }
    if (cc_hovered && layout.control_center_pill_rect.width > 1.0f) {
        const auto& cc = layout.control_center_pill_rect;
        dc->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(cc.x, cc.y, cc.x + cc.width, cc.y + cc.height), 12.0f, 12.0f),
            cc_hover_br.get()
        );
    }

    // 2. Shared spring-animated hover highlight pill (rounded-[12px], bg-white/[0.09])
    if (!is_dragging_any && interaction.hover_pill_visible && interaction.hover_pill_rect.width > 1.0f) {
        const auto& hr = interaction.hover_pill_rect;
        float rad = cc_hovered ? 8.0f : 12.0f;
        ID2D1Brush* hbr = cc_hovered ? sub_hover_br.get() : hover_br.get();
        dc->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(hr.x, hr.y, hr.x + hr.width, hr.y + hr.height), rad, rad),
            hbr
        );
    }

    const bool is_vert = cfg.is_vertical();
    const bool is_unboxed = (cfg.icon_theme == "fluent" || cfg.icon_theme == "windows");

    // 2b. Optional Group Separators (Hairline / Minimal Dot / Accent Dash)
    if (cfg.group_separator_style != GroupSeparatorStyle::None && !layout.group_separator_positions.empty()) {
        D2D1_COLOR_F line_col = lerp_c(rgba(1.0f, 1.0f, 1.0f, 0.18f), rgba(0.06f, 0.09f, 0.16f, 0.16f));
        D2D1_COLOR_F dot_col = lerp_c(rgba(1.0f, 1.0f, 1.0f, 0.28f), rgba(0.06f, 0.09f, 0.16f, 0.24f));
        winrt::com_ptr<ID2D1SolidColorBrush> sep_line_br, sep_dot_br, sep_acc_br;
        dc->CreateSolidColorBrush(line_col, sep_line_br.put());
        dc->CreateSolidColorBrush(dot_col, sep_dot_br.put());
        dc->CreateSolidColorBrush(to_d2d(accent, 0.68f), sep_acc_br.put());

        for (float pos_main : layout.group_separator_positions) {
            if (!is_vert) {
                const float cy = layout.body_h_css * 0.5f;
                if (cfg.group_separator_style == GroupSeparatorStyle::Hairline && sep_line_br) {
                    const float half_h = std::clamp(layout.body_h_css * 0.22f, 7.5f, 12.0f);
                    dc->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(pos_main - 0.65f, cy - half_h, pos_main + 0.65f, cy + half_h), 0.65f, 0.65f),
                        sep_line_br.get()
                    );
                } else if (cfg.group_separator_style == GroupSeparatorStyle::Dot && sep_dot_br) {
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pos_main, cy), 2.1f, 2.1f), sep_dot_br.get());
                } else if (cfg.group_separator_style == GroupSeparatorStyle::AccentPill && sep_acc_br) {
                    const float half_h = std::clamp(layout.body_h_css * 0.17f, 6.0f, 9.0f);
                    dc->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(pos_main - 2.6f, cy - half_h - 1.5f, pos_main + 2.6f, cy + half_h + 1.5f), 2.6f, 2.6f),
                        accent_glow_br.get()
                    );
                    dc->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(pos_main - 1.15f, cy - half_h, pos_main + 1.15f, cy + half_h), 1.15f, 1.15f),
                        sep_acc_br.get()
                    );
                }
            } else {
                const float cx = layout.body_w_css * 0.5f;
                if (cfg.group_separator_style == GroupSeparatorStyle::Hairline && sep_line_br) {
                    const float half_w = std::clamp(layout.body_w_css * 0.22f, 7.5f, 12.0f);
                    dc->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(cx - half_w, pos_main - 0.65f, cx + half_w, pos_main + 0.65f), 0.65f, 0.65f),
                        sep_line_br.get()
                    );
                } else if (cfg.group_separator_style == GroupSeparatorStyle::Dot && sep_dot_br) {
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, pos_main), 2.1f, 2.1f), sep_dot_br.get());
                } else if (cfg.group_separator_style == GroupSeparatorStyle::AccentPill && sep_acc_br) {
                    const float half_w = std::clamp(layout.body_w_css * 0.17f, 6.0f, 9.0f);
                    dc->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(cx - half_w - 1.5f, pos_main - 2.6f, cx + half_w + 1.5f, pos_main + 2.6f), 2.6f, 2.6f),
                        accent_glow_br.get()
                    );
                    dc->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(cx - half_w, pos_main - 1.15f, cx + half_w, pos_main + 1.15f), 1.15f, 1.15f),
                        sep_acc_br.get()
                    );
                }
            }
        }
    }
    const float max_icon_px = std::max(40.0f, (cfg.taskbar_height - 4.0f) * layout.content_scale);
    const float icon_px = std::clamp(cfg.icon_size * layout.content_scale, 18.0f, max_icon_px);

    int deferred_drag_item = -1;

    auto draw_app_slot = [&](int item_idx, bool is_drag_overlay) {
        const auto& item = layout.items[static_cast<size_t>(item_idx)];
        if (item.app_index < 0 || item.app_index >= static_cast<int>(apps.size())) return;
        const auto& app = apps[static_cast<size_t>(item.app_index)];

        // Exact PinnedAppsGroup.tsx:1158: active app slot gets subtle bg-white/[0.09] rounded-[12px]
        if (app.is_active && !is_drag_overlay) {
            dc->FillRoundedRectangle(
                D2D1::RoundedRect(
                    D2D1::RectF(item.rect_css.x, item.rect_css.y, item.rect_css.x + item.rect_css.width, item.rect_css.y + item.rect_css.height),
                    12.0f, 12.0f
                ),
                hover_br.get()
            );
        }

        const bool pressed = (interaction.pressed_item_index == item_idx);
        AppMagnifyTransform mag{};
        if (is_drag_overlay) {
            mag.scale = 1.08f;
            mag.offset_x = interaction.drag_offset_x;
            mag.offset_y = interaction.drag_offset_y;
        } else {
            if (item.app_index >= 0 && static_cast<size_t>(item.app_index) < interaction.app_mag_anim.size()) {
                mag = interaction.app_mag_anim[static_cast<size_t>(item.app_index)];
            } else {
                mag = compute_app_magnification(item.app_index, interaction.hovered_app_index, cfg.magnify, cfg.position);
            }
            if (pressed) mag.scale *= 0.95f;
        }

        D2D1_MATRIX_3X2_F prev;
        dc->GetTransform(&prev);
        dc->SetTransform(make_button_transform(item.rect_css, mag.scale, mag.offset_x, mag.offset_y) * prev);

        // Scale visual icon proportionally to both icon_size slider and taskbar height while keeping clean clearance for the bottom active indicator
        const float slot_min = std::min(item.rect_css.width, item.rect_css.height);
        float max_visual_sz = is_unboxed ? std::max(22.0f, slot_min - 6.0f) : std::max(24.0f, slot_min - 5.0f);
        float raw_visual_sz = is_unboxed ? (icon_px * 0.88f) : (icon_px * 0.92f);
        float tile_sz = std::clamp(std::min(raw_visual_sz, max_visual_sz), 18.0f, max_visual_sz);

        float tile_x = (!is_vert && cfg.app_labels)
            ? (item.rect_css.x + 8.0f)
            : (item.rect_css.x + (item.rect_css.width - tile_sz) * 0.5f);
        float tile_y = item.rect_css.y + (item.rect_css.height - tile_sz) * 0.5f - (is_vert ? 0.0f : 1.5f);

        int64_t icon_hwnd = (!app.windows.empty()) ? app.windows[0].hwnd : 0;
        uint32_t data_fp = 2166136261u;
        const size_t url_len = app.icon_data_url.size();
        const size_t step = std::max<size_t>(1, url_len / 48);
        for (size_t k = 0; k < url_len; k += step) {
            data_fp ^= static_cast<uint8_t>(app.icon_data_url[k]);
            data_fp *= 16777619u;
        }
        std::string icon_cache_key = cfg.icon_theme + ":" + app.id + ":" + std::to_string(url_len) + ":" + std::to_string(data_fp);
        ID2D1Bitmap* bmp = nullptr;
        bool is_curated = app.is_curated_icon;
        const bool is_shell_appsfolder = (app.lnk_path.size() >= 17)
            && (_strnicmp(app.lnk_path.c_str(), "shell:AppsFolder\\", 17) == 0);
        const std::string& fallback_icon_path = (is_shell_appsfolder || app.target_path.empty())
            ? app.lnk_path
            : app.target_path;
        if (cfg.icon_theme == "ios" && !is_curated) {
            bmp = icon_cache_.get_or_load_macos_curated_icon(
                dc, app.id, app.name, fallback_icon_path
            );
            if (bmp) {
                is_curated = true;
            }
        }
        if (!bmp) {
            bmp = icon_cache_.get_or_decode_icon(
                dc, icon_cache_key, app.icon_data_url, fallback_icon_path, icon_hwnd
            );
        }
        icon_cache_.draw_themed_app_icon(
            dc, bmp, app.name, RectF{ tile_x, tile_y, tile_sz, tile_sz }, cfg.icon_theme, accent, pal.is_light, is_curated
        );

        if (!is_vert && cfg.app_labels && label_fmt_) {
            std::wstring wname = utf8_to_wide(app.name);
            dc->DrawTextW(wname.c_str(), static_cast<UINT32>(wname.size()), label_fmt_.get(),
                D2D1::RectF(tile_x + tile_sz + 6.0f, item.rect_css.y, item.rect_css.x + item.rect_css.width - 6.0f, item.rect_css.y + item.rect_css.height),
                ink_br.get());
        }

        // Restore unscaled transform so the active bar / running dot stays crisp and anchored to the dock edge
        dc->SetTransform(prev);

        // Running / Active indicator styles: Pill (Win11), Dot (macOS), GlowBar, Frame
        const float ind_dx = is_vert ? 0.0f : mag.offset_x;
        const float ind_dy = is_vert ? mag.offset_y : 0.0f;
        if (cfg.app_indicator_style == AppIndicatorStyle::Frame) {
            if (app.is_active && !is_drag_overlay) {
                D2D1_RECT_F fr = D2D1::RectF(
                    item.rect_css.x + ind_dx + 1.5f,
                    item.rect_css.y + ind_dy + 1.5f,
                    item.rect_css.x + ind_dx + item.rect_css.width - 1.5f,
                    item.rect_css.y + ind_dy + item.rect_css.height - 1.5f
                );
                winrt::com_ptr<ID2D1SolidColorBrush> frame_fill;
                if (SUCCEEDED(dc->CreateSolidColorBrush(to_d2d(accent, 0.14f), frame_fill.put())) && frame_fill) {
                    dc->FillRoundedRectangle(D2D1::RoundedRect(fr, 11.0f, 11.0f), frame_fill.get());
                }
                dc->DrawRoundedRectangle(D2D1::RoundedRect(fr, 11.0f, 11.0f), accent_br.get(), 1.35f);
            } else if (app.is_running) {
                if (!is_vert) {
                    float ix = item.rect_css.x + ind_dx + (item.rect_css.width - 6.0f) * 0.5f;
                    float iy = (cfg.position == DockPosition::Top)
                        ? (item.rect_css.y + 2.5f)
                        : (item.rect_css.y + item.rect_css.height - 4.5f);
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix, iy, ix + 6.0f, iy + 2.0f), 1.0f, 1.0f), accent_br.get());
                } else {
                    float ix = (cfg.position == DockPosition::Right)
                        ? (item.rect_css.x + item.rect_css.width - 4.5f)
                        : (item.rect_css.x + 2.5f);
                    float iy = item.rect_css.y + ind_dy + (item.rect_css.height - 6.0f) * 0.5f;
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix, iy, ix + 2.0f, iy + 6.0f), 1.0f, 1.0f), accent_br.get());
                }
            }
        } else if (cfg.app_indicator_style == AppIndicatorStyle::Dot) {
            if (app.is_active) {
                if (!is_vert) {
                    float ix = item.rect_css.x + ind_dx + item.rect_css.width * 0.5f;
                    float iy = (cfg.position == DockPosition::Top)
                        ? (item.rect_css.y + 4.0f)
                        : (item.rect_css.y + item.rect_css.height - 4.0f);
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ix, iy), 4.2f, 4.2f), accent_glow_br.get());
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ix, iy), 2.7f, 2.7f), accent_br.get());
                } else {
                    float ix = (cfg.position == DockPosition::Right)
                        ? (item.rect_css.x + item.rect_css.width - 4.0f)
                        : (item.rect_css.x + 4.0f);
                    float iy = item.rect_css.y + ind_dy + item.rect_css.height * 0.5f;
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ix, iy), 4.2f, 4.2f), accent_glow_br.get());
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ix, iy), 2.7f, 2.7f), accent_br.get());
                }
            } else if (app.is_running) {
                if (!is_vert) {
                    float ix = item.rect_css.x + ind_dx + item.rect_css.width * 0.5f;
                    float iy = (cfg.position == DockPosition::Top)
                        ? (item.rect_css.y + 4.5f)
                        : (item.rect_css.y + item.rect_css.height - 4.5f);
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ix, iy), 2.0f, 2.0f), running_dot_br.get());
                } else {
                    float ix = (cfg.position == DockPosition::Right)
                        ? (item.rect_css.x + item.rect_css.width - 4.5f)
                        : (item.rect_css.x + 4.5f);
                    float iy = item.rect_css.y + ind_dy + item.rect_css.height * 0.5f;
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ix, iy), 2.0f, 2.0f), running_dot_br.get());
                }
            }
        } else if (cfg.app_indicator_style == AppIndicatorStyle::GlowBar) {
            if (app.is_active) {
                const float bar_len = std::min(22.0f, std::max(14.0f, (is_vert ? item.rect_css.height : item.rect_css.width) * 0.58f));
                if (!is_vert) {
                    float ix = item.rect_css.x + ind_dx + (item.rect_css.width - bar_len) * 0.5f;
                    float iy = (cfg.position == DockPosition::Top)
                        ? (item.rect_css.y + 1.5f)
                        : (item.rect_css.y + item.rect_css.height - 4.2f);
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix - 3.5f, iy - 2.0f, ix + bar_len + 3.5f, iy + 4.8f), 3.4f, 3.4f), accent_glow_br.get());
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix, iy, ix + bar_len, iy + 2.6f), 1.3f, 1.3f), accent_br.get());
                } else {
                    float ix = (cfg.position == DockPosition::Right)
                        ? (item.rect_css.x + item.rect_css.width - 4.2f)
                        : (item.rect_css.x + 1.5f);
                    float iy = item.rect_css.y + ind_dy + (item.rect_css.height - bar_len) * 0.5f;
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix - 2.0f, iy - 3.5f, ix + 4.8f, iy + bar_len + 3.5f), 3.4f, 3.4f), accent_glow_br.get());
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix, iy, ix + 2.6f, iy + bar_len), 1.3f, 1.3f), accent_br.get());
                }
            } else if (app.is_running) {
                if (!is_vert) {
                    float ix = item.rect_css.x + ind_dx + (item.rect_css.width - 9.0f) * 0.5f;
                    float iy = (cfg.position == DockPosition::Top)
                        ? (item.rect_css.y + 2.0f)
                        : (item.rect_css.y + item.rect_css.height - 4.2f);
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix, iy, ix + 9.0f, iy + 2.2f), 1.1f, 1.1f), running_dot_br.get());
                } else {
                    float ix = (cfg.position == DockPosition::Right)
                        ? (item.rect_css.x + item.rect_css.width - 4.2f)
                        : (item.rect_css.x + 2.0f);
                    float iy = item.rect_css.y + ind_dy + (item.rect_css.height - 9.0f) * 0.5f;
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix, iy, ix + 2.2f, iy + 9.0f), 1.1f, 1.1f), running_dot_br.get());
                }
            }
        } else {
            // Default: Win11 Pill
            if (app.is_active) {
                if (!is_vert) {
                    float ix = item.rect_css.x + ind_dx + (item.rect_css.width - 14.0f) * 0.5f;
                    float iy = (cfg.position == DockPosition::Top)
                        ? (item.rect_css.y + 2.0f)
                        : (item.rect_css.y + item.rect_css.height - 5.0f);
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix - 2.0f, iy - 1.5f, ix + 16.0f, iy + 4.5f), 3.0f, 3.0f), accent_glow_br.get());
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix, iy, ix + 14.0f, iy + 3.0f), 1.5f, 1.5f), accent_br.get());
                } else {
                    float ix = (cfg.position == DockPosition::Right)
                        ? (item.rect_css.x + item.rect_css.width - 5.0f)
                        : (item.rect_css.x + 2.0f);
                    float iy = item.rect_css.y + ind_dy + (item.rect_css.height - 14.0f) * 0.5f;
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix - 1.5f, iy - 2.0f, ix + 4.5f, iy + 16.0f), 3.0f, 3.0f), accent_glow_br.get());
                    dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ix, iy, ix + 3.0f, iy + 14.0f), 1.5f, 1.5f), accent_br.get());
                }
            } else if (app.is_running) {
                if (!is_vert) {
                    float ix = item.rect_css.x + ind_dx + item.rect_css.width * 0.5f;
                    float iy = (cfg.position == DockPosition::Top)
                        ? (item.rect_css.y + 5.0f)
                        : (item.rect_css.y + item.rect_css.height - 5.0f);
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ix, iy), 2.0f, 2.0f), running_dot_br.get());
                } else {
                    float ix = (cfg.position == DockPosition::Right)
                        ? (item.rect_css.x + item.rect_css.width - 5.0f)
                        : (item.rect_css.x + 5.0f);
                    float iy = item.rect_css.y + ind_dy + item.rect_css.height * 0.5f;
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ix, iy), 2.0f, 2.0f), running_dot_br.get());
                }
            }
        }
    };

    winrt::com_ptr<ID2D1Factory> d2d_factory;
    dc->GetFactory(d2d_factory.put());
    winrt::com_ptr<ID2D1StrokeStyle> round_stroke;
    if (d2d_factory) {
        D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND
        );
        d2d_factory->CreateStrokeStyle(sp, nullptr, 0, round_stroke.put());
    }

    int deferred_drag_mod = -1;
    std::vector<int> deferred_drag_builtins;
    int deferred_hovered_app = -1;
    auto draw_catalog_mod = [&](int item_idx, bool is_dragging) {
        const auto& item = layout.items[static_cast<size_t>(item_idx)];
        const bool hovered = (interaction.hovered_item_index == item_idx) && !is_dragging;
        const ModuleSnapshot* snap = nullptr;
        if (interaction.module_snapshots) {
            auto it = interaction.module_snapshots->find(item.id);
            if (it != interaction.module_snapshots->end()) snap = &it->second;
        }
        module_renderer_.draw_catalog_module(
            dc,
            d2d_factory.get(),
            item,
            snap,
            interaction.audio_spectrum,
            cfg,
            pal,
            hovered,
            is_dragging,
            interaction.drag_offset_x,
            interaction.drag_offset_y,
            round_stroke.get(),
            &icon_cache_
        );
    };

    auto draw_builtin_item = [&](const DockHitItem& item, bool hovered, bool pressed) {
        ID2D1Brush* icon_br = hovered ? ink_br.get() : muted_ink_br.get();
        switch (item.kind) {
            case DockElementKind::StartButton:
                draw_start_icon_glyph(dc, item.rect_css, icon_px, cfg.accent, accent_br.get(), ink_br.get(), muted_ink_br.get(), cfg.start_icon_style, hovered, pressed, cfg.position, pal.is_light, round_stroke.get());
                break;
            case DockElementKind::SearchButton:
                draw_search_glyph(dc, item.rect_css, icon_br, sub_br.get(), accent_br.get(), cfg.search_button_style, hovered, pressed, cfg.position, pal.is_light, round_stroke.get());
                break;
            case DockElementKind::HiddenTrayButton:
                draw_chevron_glyph(dc, item.rect_css, icon_br, cfg.position, pal.is_light, round_stroke.get());
                break;
            case DockElementKind::WifiButton:
                draw_wifi_glyph(dc, item.rect_css, icon_br, telemetry.wifi_connected, pal.is_light, round_stroke.get());
                break;
            case DockElementKind::VolumeButton:
                draw_volume_glyph(dc, item.rect_css, icon_br, telemetry.volume, telemetry.muted, pal.is_light, round_stroke.get());
                break;
            case DockElementKind::BatteryButton:
                draw_battery_glyph(dc, item.rect_css, hovered ? ink_br.get() : muted_ink_br.get(), accent_br.get(), telemetry, is_vert, pal.is_light);
                break;
            case DockElementKind::NotificationsButton:
                draw_bell_glyph(dc, item.rect_css, icon_br, accent_br.get(), telemetry.unread_notifs, pal.is_light, round_stroke.get());
                break;
            case DockElementKind::ClockDateButton:
                clock_renderer_.draw(dc, item.rect_css, ink_br.get(), sub_br.get(), accent_br.get(), cfg, hovered, pal.is_light, round_stroke.get());
                break;
            default:
                break;
        }
    };

    // 3. Draw all non-dragged dock elements
    for (int i = 0; i < static_cast<int>(layout.items.size()); ++i) {
        const auto& item = layout.items[static_cast<size_t>(i)];
        const bool hovered = !is_dragging_any && (interaction.hovered_item_index == i);
        const bool pressed = !is_dragging_any && (interaction.pressed_item_index == i);

        if (item.kind == DockElementKind::AppSlot) {
            if (item.app_index == interaction.dragging_app_index && interaction.dragging_app_index >= 0) {
                deferred_drag_item = i;
                continue;
            }
            if (!is_dragging_any && item.app_index == interaction.hovered_app_index && interaction.hovered_app_index >= 0) {
                deferred_hovered_app = i;
                continue;
            }
            draw_app_slot(i, false);
            continue;
        }

        if (item.kind == DockElementKind::CatalogModule) {
            if (item.module_slot_index == interaction.dragging_module_slot && interaction.dragging_module_slot >= 0) {
                deferred_drag_mod = i;
                continue;
            }
            draw_catalog_mod(i, false);
            continue;
        }

        if (interaction.dragging_module_slot >= 0 && item.module_slot_index == interaction.dragging_module_slot) {
            deferred_drag_builtins.push_back(i);
            continue;
        }

        draw_builtin_item(item, hovered, pressed);
    }

    // 4. Draw hovered & dragged app icon or module card on top of all siblings
    if (deferred_hovered_app >= 0) {
        draw_app_slot(deferred_hovered_app, false);
    }
    if (deferred_drag_item >= 0) {
        draw_app_slot(deferred_drag_item, true);
    }
    if (deferred_drag_mod >= 0) {
        draw_catalog_mod(deferred_drag_mod, true);
    }
    if (!deferred_drag_builtins.empty()) {
        float ul = 1e9f, ut = 1e9f, ur = -1e9f, ub = -1e9f;
        for (int idx : deferred_drag_builtins) {
            const auto& r = layout.items[static_cast<size_t>(idx)].rect_css;
            ul = std::min(ul, r.x);
            ut = std::min(ut, r.y);
            ur = std::max(ur, r.x + r.width);
            ub = std::max(ub, r.y + r.height);
        }
        RectF group_rect{ ul - 3.0f, ut, (ur - ul) + 6.0f, std::max(20.0f, ub - ut) };
        D2D1_MATRIX_3X2_F prev;
        dc->GetTransform(&prev);
        dc->SetTransform(make_button_transform(group_rect, 1.05f, interaction.drag_offset_x, interaction.drag_offset_y) * prev);
        dc->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(group_rect.x, group_rect.y, group_rect.x + group_rect.width, group_rect.y + group_rect.height), 12.0f, 12.0f),
            hover_br.get()
        );
        for (int idx : deferred_drag_builtins) {
            draw_builtin_item(layout.items[static_cast<size_t>(idx)], true, false);
        }
        dc->SetTransform(prev);
    }

    dc->SetTransform(base_xform);
}

} // namespace gili
