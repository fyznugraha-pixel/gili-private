#include "notch/notch_idle_glyphs.h"

#include <dwrite_3.h>
#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <unordered_map>
#include <vector>

namespace gili {

namespace {

constexpr float kPi = 3.14159265358979323846f;

float g_notch_font_scale = 1.0f;

struct CustomFontsState {
    IDWriteFactory* owner = nullptr;
    bool attempted = false;
    winrt::com_ptr<IDWriteFontCollection1> collection;
};

CustomFontsState& custom_fonts_state() {
    static CustomFontsState st;
    return st;
}

IDWriteFontCollection* get_custom_font_collection(IDWriteFactory* dwrite) {
    auto& st = custom_fonts_state();
    if (st.attempted && st.owner == dwrite) {
        return st.collection.get();
    }
    st.owner = dwrite;
    st.attempted = true;
    st.collection = nullptr;
    if (!dwrite) return nullptr;

    winrt::com_ptr<IDWriteFactory5> f5;
    if (FAILED(dwrite->QueryInterface(IID_PPV_ARGS(f5.put()))) || !f5) return nullptr;

    // Locate public/fonts directory walking up from executable or CWD
    std::filesystem::path fonts_dir;
    wchar_t exe_buf[MAX_PATH]{};
    if (GetModuleFileNameW(nullptr, exe_buf, MAX_PATH) > 0) {
        std::filesystem::path cur = std::filesystem::path(exe_buf).parent_path();
        for (int i = 0; i < 6 && !cur.empty(); ++i) {
            if (std::filesystem::exists(cur / "public" / "fonts")) { fonts_dir = cur / "public" / "fonts"; break; }
            if (std::filesystem::exists(cur / "fonts")) { fonts_dir = cur / "fonts"; break; }
            auto p = cur.parent_path();
            if (p == cur) break;
            cur = p;
        }
    }
    if (fonts_dir.empty()) {
        std::error_code ec;
        auto cwd = std::filesystem::current_path(ec);
        if (!ec && std::filesystem::exists(cwd / "public" / "fonts")) {
            fonts_dir = cwd / "public" / "fonts";
        }
    }
    if (fonts_dir.empty()) return nullptr;

    winrt::com_ptr<IDWriteFontSetBuilder1> builder;
    if (FAILED(f5->CreateFontSetBuilder(builder.put())) || !builder) return nullptr;

    static constexpr const wchar_t* kFiles[4] = {
        L"Silkscreen-Regular.ttf",
        L"Silkscreen-Bold.ttf",
        L"PixelifySans-Regular.ttf",
        L"PixelifySans-Bold.ttf"
    };
    int added = 0;
    for (const wchar_t* fn : kFiles) {
        std::filesystem::path fp = fonts_dir / fn;
        std::error_code ec;
        if (!std::filesystem::exists(fp, ec)) continue;
        winrt::com_ptr<IDWriteFontFile> ffile;
        if (SUCCEEDED(f5->CreateFontFileReference(fp.c_str(), nullptr, ffile.put())) && ffile) {
            if (SUCCEEDED(builder->AddFontFile(ffile.get()))) {
                ++added;
            }
        }
    }
    if (added == 0) return nullptr;

    winrt::com_ptr<IDWriteFontSet> fset;
    if (SUCCEEDED(builder->CreateFontSet(fset.put())) && fset) {
        f5->CreateFontCollectionFromFontSet(fset.get(), st.collection.put());
    }
    return st.collection.get();
}

bool is_bundled_custom_family(const wchar_t* fam) {
    if (!fam) return false;
    return wcscmp(fam, L"Silkscreen") == 0 || wcscmp(fam, L"Pixelify Sans") == 0;
}

struct CachedTextFmtEntry {
    IDWriteFactory* dwrite = nullptr;
    std::wstring family;
    int size_q = 0;
    DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_NORMAL;
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING;
    winrt::com_ptr<IDWriteTextFormat> fmt;
};

std::vector<CachedTextFmtEntry>& text_fmt_cache() {
    static std::vector<CachedTextFmtEntry> cache;
    return cache;
}

IDWriteTextFormat* make_text_format(
    IDWriteFactory* dwrite,
    const wchar_t* font_family,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    DWRITE_TEXT_ALIGNMENT align
) {
    if (!dwrite || !font_family) return nullptr;
    // Apply global Settings Font Size scale to UI text (>= 9px), keeping tiny fixed icon badges exact
    float scaled_size = (font_size >= 9.0f) ? (font_size * g_notch_font_scale) : font_size;
    int size_q = static_cast<int>(std::round(scaled_size * 4.0f));
    auto& cache = text_fmt_cache();
    if (!cache.empty() && cache[0].dwrite != dwrite) {
        cache.clear();
    }
    for (const auto& e : cache) {
        if (e.size_q == size_q && e.weight == weight && e.align == align && e.family == font_family) {
            return e.fmt.get();
        }
    }

    IDWriteFontCollection* col = nullptr;
    const wchar_t* resolved_family = font_family;
    if (is_bundled_custom_family(font_family)) {
        col = get_custom_font_collection(dwrite);
        if (!col) resolved_family = L"Consolas";
    }

    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(
            resolved_family, col, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            scaled_size, L"en-US", fmt.put()))) {
        if (col != nullptr) {
            // Fallback to Consolas if custom font creation fails
            if (FAILED(dwrite->CreateTextFormat(
                    L"Consolas", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                    scaled_size, L"en-US", fmt.put()))) {
                return nullptr;
            }
        } else {
            return nullptr;
        }
    }
    fmt->SetTextAlignment(align);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    IDWriteTextFormat* raw = fmt.get();
    if (cache.size() >= 192) {
        cache.erase(cache.begin());
    }
    cache.push_back(CachedTextFmtEntry{ dwrite, font_family, size_q, weight, align, std::move(fmt) });
    return raw;
}

void draw_lightning_bolt(ID2D1DeviceContext* dc, float ox, float oy, float scale, D2D1_COLOR_F col) {
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;
    winrt::com_ptr<ID2D1PathGeometry> bolt;
    if (FAILED(factory->CreatePathGeometry(bolt.put()))) return;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(bolt->Open(sink.put()))) return;

    // Matches SVG path: M9.8 4.8 L6.8 9.2 H8.9 L8.1 13.2 L11.2 8.8 H9.1 Z (centered at 9,9)
    auto pt = [&](float px, float py) {
        return D2D1::Point2F(ox + (px - 9.0f) * scale, oy + (py - 9.0f) * scale);
    };
    sink->BeginFigure(pt(9.8f, 4.8f), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLine(pt(6.8f, 9.2f));
    sink->AddLine(pt(8.9f, 9.2f));
    sink->AddLine(pt(8.1f, 13.2f));
    sink->AddLine(pt(11.2f, 8.8f));
    sink->AddLine(pt(9.1f, 8.8f));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();

    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(col, br.put()))) {
        dc->FillGeometry(bolt.get(), br.get());
    }
}

struct CachedWidthEntry {
    IDWriteFactory* dwrite = nullptr;
    const wchar_t* family = nullptr;
    int size_q = 0;
    DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_NORMAL;
    std::wstring text;
    float width = 0.0f;
};

std::vector<CachedWidthEntry>& text_width_cache() {
    static std::vector<CachedWidthEntry> cache;
    return cache;
}

std::unordered_map<ID2D1DeviceContext*, winrt::com_ptr<ID2D1SolidColorBrush>>& text_brush_cache() {
    static std::unordered_map<ID2D1DeviceContext*, winrt::com_ptr<ID2D1SolidColorBrush>> cache;
    return cache;
}

} // namespace

void notch_clear_text_format_cache() {
    text_fmt_cache().clear();
    text_width_cache().clear();
    text_brush_cache().clear();
    auto& st = custom_fonts_state();
    st.collection = nullptr;
    st.owner = nullptr;
    st.attempted = false;
}

void notch_clear_text_brush_for_dc(ID2D1DeviceContext* dc) {
    if (!dc) return;
    text_brush_cache().erase(dc);
}

void notch_set_global_font_scale(float scale) {
    float clamped = std::clamp(scale, 0.85f, 1.15f);
    if (std::abs(clamped - g_notch_font_scale) > 0.001f) {
        g_notch_font_scale = clamped;
        text_width_cache().clear();
    }
}

float notch_get_global_font_scale() {
    return g_notch_font_scale;
}

float measure_dwrite_text_width(
    IDWriteFactory* dwrite,
    const std::wstring& text,
    const wchar_t* font_family,
    float font_size,
    DWRITE_FONT_WEIGHT weight
) {
    if (!dwrite || text.empty()) return 0.0f;
    float scaled_size = (font_size >= 9.0f) ? (font_size * g_notch_font_scale) : font_size;
    int size_q = static_cast<int>(std::round(scaled_size * 4.0f));
    auto& cache = text_width_cache();
    if (!cache.empty() && cache[0].dwrite != dwrite) {
        cache.clear();
    }
    for (const auto& e : cache) {
        if (e.size_q == size_q && e.weight == weight && e.family == font_family && e.text == text) {
            return e.width;
        }
    }
    auto* fmt = make_text_format(dwrite, font_family, font_size, weight, DWRITE_TEXT_ALIGNMENT_LEADING);
    if (!fmt) return 0.0f;
    winrt::com_ptr<IDWriteTextLayout> layout;
    if (FAILED(dwrite->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), fmt, 4096.0f, 40.0f, layout.put()))) {
        return 0.0f;
    }
    DWRITE_TEXT_METRICS m{};
    if (FAILED(layout->GetMetrics(&m))) return 0.0f;
    float w = std::ceil(m.widthIncludingTrailingWhitespace);
    if (cache.size() >= 256) {
        cache.erase(cache.begin(), cache.begin() + 64);
    }
    cache.push_back(CachedWidthEntry{ dwrite, font_family, size_q, weight, text, w });
    return w;
}

void draw_notch_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& text,
    const wchar_t* font_family,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rect,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align,
    bool no_snap
) {
    if (!dc || !dwrite || text.empty()) return;
    auto* fmt = make_text_format(dwrite, font_family, font_size, weight, align);
    if (!fmt) return;
    auto& brush = text_brush_cache()[dc];
    if (!brush) {
        if (FAILED(dc->CreateSolidColorBrush(color, brush.put())) || !brush) return;
    } else {
        brush->SetColor(color);
    }
    D2D1_DRAW_TEXT_OPTIONS opts = D2D1_DRAW_TEXT_OPTIONS_CLIP;
    if (no_snap) {
        opts |= D2D1_DRAW_TEXT_OPTIONS_NO_SNAP;
    } else {
        D2D1_MATRIX_3X2_F cur_xf{};
        dc->GetTransform(&cur_xf);
        if (std::abs(cur_xf.m11 - 1.0f) > 0.001f || std::abs(cur_xf.m22 - 1.0f) > 0.001f ||
            std::abs(cur_xf.dx) > 0.001f || std::abs(cur_xf.dy) > 0.001f) {
            opts |= D2D1_DRAW_TEXT_OPTIONS_NO_SNAP;
        }
    }
    dc->DrawTextW(text.c_str(), static_cast<UINT32>(text.size()), fmt, rect, brush.get(), opts);
}

float draw_idle_battery_glyph(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    float x,
    float cy,
    NotchIdleStyle style,
    int percent,
    bool charging,
    bool is_light,
    float alpha
) {
    int pct = std::clamp(percent, 0, 100);
    bool is_low = (!charging && pct <= 20);

    D2D1_COLOR_F neutral_fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha);
    D2D1_COLOR_F neutral_track = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.16f * alpha) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.20f * alpha);
    D2D1_COLOR_F accent = charging
        ? (is_light ? D2D1::ColorF(0.02f, 0.59f, 0.41f, alpha) : D2D1::ColorF(0.20f, 0.83f, 0.60f, alpha))
        : (is_low ? (is_light ? D2D1::ColorF(0.86f, 0.15f, 0.15f, alpha) : D2D1::ColorF(0.97f, 0.44f, 0.44f, alpha)) : neutral_fg);
    D2D1_COLOR_F track = charging
        ? D2D1::ColorF(0.20f, 0.83f, 0.60f, 0.24f * alpha)
        : (is_low ? D2D1::ColorF(0.97f, 0.44f, 0.44f, 0.26f * alpha) : neutral_track);

    if (style == NotchIdleStyle::Swiss) {
        // 4 vertical rounded pips (width=15, height=8)
        int active_pips = pct >= 85 ? 4 : pct >= 55 ? 3 : pct >= 25 ? 2 : 1;
        winrt::com_ptr<ID2D1SolidColorBrush> act_br, trk_br;
        if (SUCCEEDED(dc->CreateSolidColorBrush(accent, act_br.put())) &&
            SUCCEEDED(dc->CreateSolidColorBrush(neutral_track, trk_br.put()))) {
            const float xs[4] = { 0.4f, 4.1f, 7.9f, 11.6f };
            for (int i = 0; i < 4; ++i) {
                D2D1_RECT_F r = D2D1::RectF(x + xs[i], cy - 3.0f, x + xs[i] + 2.6f, cy + 3.0f);
                dc->FillRoundedRectangle(D2D1::RoundedRect(r, 1.3f, 1.3f), i < active_pips ? act_br.get() : trk_br.get());
            }
        }
        return 15.0f;
    }

    if (style == NotchIdleStyle::Jewels) {
        // 18x10.5 glossy pill battery with linear gradient + top white specular bar
        float bw = 15.5f, bh = 9.2f;
        float top = cy - bh * 0.5f;
        winrt::com_ptr<ID2D1SolidColorBrush> bg_br, stroke_br, sheen_br;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.08f * alpha), bg_br.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.30f * alpha) : D2D1::ColorF(1, 1, 1, 0.30f * alpha), stroke_br.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, (is_light ? 0.32f : 0.44f) * alpha), sheen_br.put());

        D2D1_ROUNDED_RECT body{ D2D1::RectF(x + 0.5f, top, x + 0.5f + bw, top + bh), 3.0f, 3.0f };
        if (bg_br) dc->FillRoundedRectangle(body, bg_br.get());
        if (stroke_br) dc->DrawRoundedRectangle(body, stroke_br.get(), 1.0f);

        float fill_w = std::max(2.2f, (static_cast<float>(pct) / 100.0f) * (bw - 3.2f));
        D2D1_GRADIENT_STOP stops[2] = {
            { 0.0f, charging ? D2D1::ColorF(0.43f, 0.91f, 0.72f, alpha) : accent },
            { 1.0f, charging ? D2D1::ColorF(0.06f, 0.73f, 0.51f, alpha) : accent }
        };
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        winrt::com_ptr<ID2D1LinearGradientBrush> grad;
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 2, gsc.put())) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(x, top), D2D1::Point2F(x + bw, top + bh)),
                gsc.get(), grad.put()))) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + 2.1f, top + 1.5f, x + 2.1f + fill_w, top + bh - 1.5f), 1.8f, 1.8f), grad.get());
        }
        if (sheen_br && fill_w > 2.0f) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + 2.5f, top + 1.8f, x + 2.5f + std::max(1.2f, fill_w - 0.8f), top + 3.3f), 0.75f, 0.75f), sheen_br.get());
        }
        if (charging) {
            draw_lightning_bolt(dc, x + 8.2f, cy, 0.65f, is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.03f, 0.04f, 0.06f, alpha));
        }
        if (stroke_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + bw + 1.3f, cy - 1.9f, x + bw + 2.8f, cy + 1.9f), 0.75f, 0.75f), stroke_br.get());
        }
        return 18.0f;
    }

    if (style == NotchIdleStyle::Pixel) {
        // 16x10 crisp 8-bit stepped pixel battery
        D2D1_COLOR_F p_accent = charging ? D2D1::ColorF(0.29f, 0.87f, 0.50f, alpha) : accent;
        winrt::com_ptr<ID2D1SolidColorBrush> br, bg;
        dc->CreateSolidColorBrush(p_accent, br.put());
        D2D1_COLOR_F bg_col = p_accent;
        bg_col.a *= 0.18f;
        dc->CreateSolidColorBrush(bg_col, bg.put());
        float top = std::round(cy - 5.0f);
        if (bg) dc->FillRectangle(D2D1::RectF(x, top + 1, x + 14, top + 9), bg.get());
        if (br) {
            dc->FillRectangle(D2D1::RectF(x + 1, top, x + 13, top + 1), br.get());
            dc->FillRectangle(D2D1::RectF(x + 1, top + 9, x + 13, top + 10), br.get());
            dc->FillRectangle(D2D1::RectF(x, top + 1, x + 1, top + 9), br.get());
            dc->FillRectangle(D2D1::RectF(x + 13, top + 1, x + 14, top + 9), br.get());
            dc->FillRectangle(D2D1::RectF(x + 14, top + 3, x + 16, top + 7), br.get());
            int blocks = pct >= 80 ? 3 : pct >= 45 ? 2 : 1;
            dc->FillRectangle(D2D1::RectF(x + 2, top + 2, x + 4, top + 8), br.get());
            if (blocks >= 2) dc->FillRectangle(D2D1::RectF(x + 5, top + 2, x + 7, top + 8), br.get());
            if (blocks >= 3) dc->FillRectangle(D2D1::RectF(x + 8, top + 2, x + 10, top + 8), br.get());
            if (pct >= 96) dc->FillRectangle(D2D1::RectF(x + 11, top + 2, x + 12, top + 8), br.get());
        }
        return 16.0f;
    }

    if (style == NotchIdleStyle::DotMatrix) {
        // 5x2 LED dot matrix (17x7)
        D2D1_COLOR_F led_col = charging ? D2D1::ColorF(0.29f, 0.87f, 0.50f, alpha) : accent;
        winrt::com_ptr<ID2D1SolidColorBrush> act_br, trk_br;
        dc->CreateSolidColorBrush(led_col, act_br.put());
        dc->CreateSolidColorBrush(neutral_track, trk_br.put());
        int active_cols = pct >= 85 ? 5 : pct >= 65 ? 4 : pct >= 45 ? 3 : pct >= 22 ? 2 : 1;
        const float cols[5] = { 1.5f, 5.0f, 8.5f, 12.0f, 15.5f };
        for (int i = 0; i < 5; ++i) {
            auto* b = (i < active_cols) ? act_br.get() : trk_br.get();
            if (!b) continue;
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + cols[i], cy - 2.0f), 1.2f, 1.2f), b);
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + cols[i], cy + 2.0f), 1.2f, 1.2f), b);
        }
        return 17.0f;
    }

    if (style == NotchIdleStyle::CompactBadge) {
        // iOS 16+ capsule with percentage INSIDE (25x13.5)
        float bw = 22.0f, bh = 12.0f;
        float top = cy - bh * 0.5f;
        winrt::com_ptr<ID2D1SolidColorBrush> bg_br, stroke_br, fill_br;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha), bg_br.put());
        dc->CreateSolidColorBrush(charging ? D2D1::ColorF(0.20f, 0.83f, 0.60f, 0.55f * alpha) : (is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.28f * alpha) : D2D1::ColorF(1, 1, 1, 0.34f * alpha)), stroke_br.put());
        dc->CreateSolidColorBrush(charging ? D2D1::ColorF(0.20f, 0.83f, 0.60f, alpha) : accent, fill_br.put());

        D2D1_ROUNDED_RECT body{ D2D1::RectF(x + 0.5f, top, x + 0.5f + bw, top + bh), 3.6f, 3.6f };
        if (bg_br) dc->FillRoundedRectangle(body, bg_br.get());
        if (stroke_br) dc->DrawRoundedRectangle(body, stroke_br.get(), 1.0f);

        float fill_w = pct > 0 ? std::max(2.5f, (static_cast<float>(pct) / 100.0f) * (bw - 2.0f)) : 0.0f;
        if (fill_br && fill_w > 0.0f) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + 1.5f, top + 1.0f, x + 1.5f + fill_w, top + bh - 1.0f), 2.8f, 2.8f), fill_br.get());
        }
        if (stroke_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + bw + 1.3f, cy - 2.2f, x + bw + 2.9f, cy + 2.2f), 0.8f, 0.8f), stroke_br.get());
        }
        std::wstring num = std::to_wstring(pct);
        D2D1_COLOR_F txt_col = charging
            ? D2D1::ColorF(0.02f, 0.13f, 0.08f, alpha)
            : (pct >= 55 ? (is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.03f, 0.04f, 0.06f, alpha)) : neutral_fg);
        draw_notch_text(dc, dwrite, num, L"Segoe UI", pct >= 100 ? 7.2f : 8.2f, DWRITE_FONT_WEIGHT_EXTRA_BOLD,
            D2D1::RectF(x + 0.5f, top, x + 0.5f + bw, top + bh), txt_col);
        return 25.0f;
    }

    // Default (Duotone & SplitWing): 17x17 Apple Watch circular ring + lightning bolt
    float r = 7.0f;
    float cx = x + 8.5f;
    winrt::com_ptr<ID2D1SolidColorBrush> trk_br, act_br;
    dc->CreateSolidColorBrush(track, trk_br.put());
    dc->CreateSolidColorBrush(accent, act_br.put());
    if (trk_br) {
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), trk_br.get(), 2.35f);
    }
    if (act_br && pct > 0) {
        if (pct >= 99) {
            dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), act_br.get(), 2.35f);
        } else {
            winrt::com_ptr<ID2D1Factory> factory;
            dc->GetFactory(factory.put());
            winrt::com_ptr<ID2D1PathGeometry> arc_geo;
            winrt::com_ptr<ID2D1GeometrySink> sink;
            if (factory && SUCCEEDED(factory->CreatePathGeometry(arc_geo.put())) && SUCCEEDED(arc_geo->Open(sink.put()))) {
                float sweep = (static_cast<float>(pct) / 100.0f) * 2.0f * kPi;
                float start_a = -kPi * 0.5f;
                float end_a = start_a + sweep;
                sink->BeginFigure(D2D1::Point2F(cx + r * std::cos(start_a), cy + r * std::sin(start_a)), D2D1_FIGURE_BEGIN_HOLLOW);
                D2D1_ARC_SEGMENT seg{};
                seg.point = D2D1::Point2F(cx + r * std::cos(end_a), cy + r * std::sin(end_a));
                seg.size = D2D1::SizeF(r, r);
                seg.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                seg.arcSize = sweep > kPi ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
                sink->AddArc(seg);
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();

                winrt::com_ptr<ID2D1StrokeStyle> cap_style;
                D2D1_STROKE_STYLE_PROPERTIES ssp = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND);
                factory->CreateStrokeStyle(ssp, nullptr, 0, cap_style.put());
                dc->DrawGeometry(arc_geo.get(), act_br.get(), 2.35f, cap_style.get());
            }
        }
    }
    if (charging) {
        draw_lightning_bolt(dc, cx, cy, 0.85f, accent);
    }
    return 17.0f;
}

float draw_idle_calendar_glyph(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    float x,
    float cy,
    NotchIdleStyle style,
    const std::wstring& day_label,
    const std::wstring& day_num,
    bool is_light,
    float alpha
) {
    if (style == NotchIdleStyle::Swiss) {
        // 1.5x10px hairline vertical accent bar (no box)
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        D2D1_COLOR_F c = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.38f * alpha) : D2D1::ColorF(1, 1, 1, 0.42f * alpha);
        if (SUCCEEDED(dc->CreateSolidColorBrush(c, br.put()))) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, cy - 5.0f, x + 1.5f, cy + 5.0f), 0.75f, 0.75f), br.get());
        }
        return 2.0f;
    }

    if (style == NotchIdleStyle::Jewels) {
        // 15.5x16 3D metallic flip-calendar jewel with twin top binder pins + gold numeral
        float w = 15.5f, h = 14.0f;
        float top = cy - 6.0f;
        winrt::com_ptr<ID2D1SolidColorBrush> pin_br, border_br, crease_br;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.39f, 0.45f, 0.55f, alpha) : D2D1::ColorF(0.80f, 0.84f, 0.88f, alpha), pin_br.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.18f * alpha) : D2D1::ColorF(1, 1, 1, 0.22f * alpha), border_br.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.10f * alpha) : D2D1::ColorF(0, 0, 0, 0.45f * alpha), crease_br.put());

        if (pin_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + 3.5f, top - 2.0f, x + 5.5f, top + 1.5f), 1.0f, 1.0f), pin_br.get());
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + w - 5.5f, top - 2.0f, x + w - 3.5f, top + 1.5f), 1.0f, 1.0f), pin_br.get());
        }

        D2D1_GRADIENT_STOP stops[2] = {
            { 0.0f, is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.18f, 0.20f, 0.28f, alpha) },
            { 1.0f, is_light ? D2D1::ColorF(0.89f, 0.91f, 0.94f, alpha) : D2D1::ColorF(0.07f, 0.08f, 0.12f, alpha) }
        };
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        winrt::com_ptr<ID2D1LinearGradientBrush> grad;
        D2D1_ROUNDED_RECT tile{ D2D1::RectF(x, top, x + w, top + h), 4.0f, 4.0f };
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 2, gsc.put())) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(x, top), D2D1::Point2F(x, top + h)),
                gsc.get(), grad.put()))) {
            dc->FillRoundedRectangle(tile, grad.get());
        }
        if (border_br) dc->DrawRoundedRectangle(tile, border_br.get(), 1.0f);
        if (crease_br) dc->DrawLine(D2D1::Point2F(x + 1, top + h * 0.5f), D2D1::Point2F(x + w - 1, top + h * 0.5f), crease_br.get(), 1.0f);

        draw_notch_text(dc, dwrite, day_num, L"Segoe UI", 8.5f, DWRITE_FONT_WEIGHT_EXTRA_BOLD,
            D2D1::RectF(x, top, x + w, top + h),
            is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1.0f, 0.94f, 0.54f, alpha));
        return w;
    }

    if (style == NotchIdleStyle::SplitWing) {
        // 15.5x15.5 frosted sky-blue circular date orb
        float d = 15.5f;
        float cx = x + d * 0.5f;
        winrt::com_ptr<ID2D1SolidColorBrush> bg, stroke;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.01f, 0.52f, 0.78f, 0.14f * alpha) : D2D1::ColorF(0.22f, 0.74f, 0.97f, 0.22f * alpha), bg.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.01f, 0.52f, 0.78f, 0.28f * alpha) : D2D1::ColorF(0.49f, 0.83f, 0.99f, 0.34f * alpha), stroke.put());
        D2D1_ELLIPSE ell = D2D1::Ellipse(D2D1::Point2F(cx, cy), d * 0.5f, d * 0.5f);
        if (bg) dc->FillEllipse(ell, bg.get());
        if (stroke) dc->DrawEllipse(ell, stroke.get(), 1.0f);
        draw_notch_text(dc, dwrite, day_num, L"Segoe UI", 8.2f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(x, cy - d * 0.5f, x + d, cy + d * 0.5f),
            is_light ? D2D1::ColorF(0.01f, 0.41f, 0.63f, alpha) : D2D1::ColorF(0.88f, 0.95f, 1.0f, alpha));
        return d;
    }

    if (style == NotchIdleStyle::Pixel) {
        // 13x13 crisp 8-bit pixel calendar icon
        float top = std::round(cy - 6.5f);
        D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1.0f, 0.96f, 0.84f, alpha);
        D2D1_COLOR_F hdr = D2D1::ColorF(1.0f, 0.35f, 0.47f, alpha);
        winrt::com_ptr<ID2D1SolidColorBrush> fg_br, hdr_br, body_br;
        dc->CreateSolidColorBrush(fg, fg_br.put());
        dc->CreateSolidColorBrush(hdr, hdr_br.put());
        D2D1_COLOR_F bcol = fg; bcol.a *= 0.20f;
        dc->CreateSolidColorBrush(bcol, body_br.put());
        if (fg_br && hdr_br && body_br) {
            dc->FillRectangle(D2D1::RectF(x + 3, top, x + 5, top + 2), fg_br.get());
            dc->FillRectangle(D2D1::RectF(x + 8, top, x + 10, top + 2), fg_br.get());
            dc->FillRectangle(D2D1::RectF(x + 1, top + 2, x + 12, top + 5), hdr_br.get());
            dc->FillRectangle(D2D1::RectF(x + 1, top + 5, x + 12, top + 12), body_br.get());
            dc->FillRectangle(D2D1::RectF(x + 3, top + 7, x + 5, top + 9), fg_br.get());
            dc->FillRectangle(D2D1::RectF(x + 6, top + 7, x + 8, top + 9), fg_br.get());
        }
        return 13.0f;
    }

    if (style == NotchIdleStyle::DotMatrix) {
        // 4x3 LED matrix calendar glyph (13x10.5)
        D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.90f * alpha) : D2D1::ColorF(1, 1, 1, 0.90f * alpha);
        D2D1_COLOR_F red = D2D1::ColorF(0.94f, 0.27f, 0.27f, alpha);
        winrt::com_ptr<ID2D1SolidColorBrush> fg_br, red_br;
        dc->CreateSolidColorBrush(fg, fg_br.put());
        dc->CreateSolidColorBrush(red, red_br.put());
        const float cols[4] = { 1.8f, 5.0f, 8.2f, 11.4f };
        float top = cy - 5.2f;
        for (int i = 0; i < 4; ++i) {
            if (red_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + cols[i], top + 1.8f), 1.15f, 1.15f), red_br.get());
            if (fg_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + cols[i], top + 5.3f), 1.1f, 1.1f), fg_br.get());
            auto* b3 = (i == 1) ? red_br.get() : fg_br.get();
            if (b3) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + cols[i], top + 8.8f), 1.1f, 1.1f), b3);
        }
        return 13.0f;
    }

    if (style == NotchIdleStyle::CompactBadge) {
        // 19x17 Apple Watch complication micro-stamp (solid white stamp, red weekday, bold black day)
        float w = 19.0f, h = 17.0f;
        float top = cy - h * 0.5f;
        winrt::com_ptr<ID2D1SolidColorBrush> bg;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, 0.96f * alpha), bg.put());
        if (bg) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, top, x + w, top + h), 4.8f, 4.8f), bg.get());
        }
        draw_notch_text(dc, dwrite, day_label, L"Segoe UI", 5.8f, DWRITE_FONT_WEIGHT_EXTRA_BOLD,
            D2D1::RectF(x, top + 0.5f, x + w, top + 7.5f),
            is_light ? D2D1::ColorF(0.97f, 0.44f, 0.44f, alpha) : D2D1::ColorF(0.86f, 0.15f, 0.15f, alpha));
        draw_notch_text(dc, dwrite, day_num, L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_EXTRA_BOLD,
            D2D1::RectF(x, top + 6.5f, x + w, top + h - 0.5f),
            is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.03f, 0.04f, 0.06f, alpha));
        return w;
    }

    // Default (Duotone): 15x15 Apple SF sculpted crimson-header calendar tile
    float w = 15.0f, h = 15.0f;
    float top = cy - h * 0.5f;
    winrt::com_ptr<ID2D1SolidColorBrush> bg, border, red;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.12f * alpha), bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.15f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha), border.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.94f, 0.27f, 0.27f, alpha), red.put());

    D2D1_ROUNDED_RECT tile{ D2D1::RectF(x, top, x + w, top + h), 3.8f, 3.8f };
    if (bg) dc->FillRoundedRectangle(tile, bg.get());
    // Clip crimson top header cleanly to tile bounds
    dc->PushAxisAlignedClip(D2D1::RectF(x, top, x + w, top + 4.0f), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    if (red) dc->FillRoundedRectangle(tile, red.get());
    dc->PopAxisAlignedClip();
    if (border) dc->DrawRoundedRectangle(tile, border.get(), 1.0f);

    draw_notch_text(dc, dwrite, day_num, L"Segoe UI", 8.2f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(x, top + 3.8f, x + w, top + h),
        is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, alpha));
    return w;
}

float draw_idle_clock_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    float x,
    float top,
    float bottom,
    NotchIdleStyle style,
    const std::wstring& time_text,
    D2D1_COLOR_F fg,
    bool is_light,
    float alpha
) {
    const wchar_t* font = (style == NotchIdleStyle::Pixel)
        ? L"Silkscreen"
        : ((style == NotchIdleStyle::Swiss || style == NotchIdleStyle::DotMatrix) ? L"Consolas" : L"Segoe UI");
    float fsize = 12.0f;
    DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_SEMI_BOLD;
    if (style == NotchIdleStyle::Pixel) { fsize = 10.5f; weight = DWRITE_FONT_WEIGHT_BOLD; }
    else if (style == NotchIdleStyle::DotMatrix) { fsize = 12.0f; weight = DWRITE_FONT_WEIGHT_BOLD; }
    else if (style == NotchIdleStyle::SplitWing) { fsize = 12.5f; }
    else if (style == NotchIdleStyle::Swiss) { fsize = 11.5f; }

    D2D1_COLOR_F txt_col = fg;
    if (style == NotchIdleStyle::Pixel && !is_light) {
        txt_col = D2D1::ColorF(1.0f, 0.96f, 0.84f, alpha);
    }

    size_t colon = time_text.find(L':');
    if (colon == std::wstring::npos) {
        float w = measure_dwrite_text_width(dwrite, time_text, font, fsize, weight);
        draw_notch_text(dc, dwrite, time_text, font, fsize, weight, D2D1::RectF(x, top, x + w + 2.0f, bottom), txt_col, DWRITE_TEXT_ALIGNMENT_LEADING);
        return w;
    }

    std::wstring hh = time_text.substr(0, colon);
    std::wstring mm = time_text.substr(colon + 1);
    float w_hh = measure_dwrite_text_width(dwrite, hh, font, fsize, weight);
    float w_col = measure_dwrite_text_width(dwrite, L":", font, fsize, weight);
    float w_mm = measure_dwrite_text_width(dwrite, mm, font, fsize, weight);

    D2D1_COLOR_F colon_col = txt_col;
    if (style == NotchIdleStyle::DotMatrix) {
        colon_col = is_light ? D2D1::ColorF(0.86f, 0.15f, 0.15f, alpha) : D2D1::ColorF(0.94f, 0.27f, 0.27f, alpha);
    } else {
        colon_col.a *= (style == NotchIdleStyle::Pixel ? 0.72f : 0.42f);
    }

    draw_notch_text(dc, dwrite, hh, font, fsize, weight, D2D1::RectF(x, top, x + w_hh + 1.0f, bottom), txt_col, DWRITE_TEXT_ALIGNMENT_LEADING);
    draw_notch_text(dc, dwrite, L":", font, fsize, weight, D2D1::RectF(x + w_hh, top, x + w_hh + w_col + 1.0f, bottom), colon_col, DWRITE_TEXT_ALIGNMENT_LEADING);
    draw_notch_text(dc, dwrite, mm, font, fsize, weight, D2D1::RectF(x + w_hh + w_col, top, x + w_hh + w_col + w_mm + 2.0f, bottom), txt_col, DWRITE_TEXT_ALIGNMENT_LEADING);
    return w_hh + w_col + w_mm;
}

void draw_idle_ai_thinking_spinner(
    ID2D1DeviceContext* dc,
    float cx,
    float cy,
    float phase_rad,
    bool is_light,
    float alpha
) {
    if (!dc || alpha <= 0.02f) return;
    const float rad = 5.2f;
    D2D1_COLOR_F track_col = is_light
        ? D2D1::ColorF(0.04f, 0.52f, 1.0f, 0.22f * alpha)
        : D2D1::ColorF(0.22f, 0.74f, 0.97f, 0.22f * alpha);
    D2D1_COLOR_F arc_col = is_light
        ? D2D1::ColorF(0.04f, 0.52f, 1.0f, 0.95f * alpha)
        : D2D1::ColorF(0.22f, 0.74f, 0.97f, 0.98f * alpha);

    winrt::com_ptr<ID2D1SolidColorBrush> trk_br, arc_br;
    dc->CreateSolidColorBrush(track_col, trk_br.put());
    dc->CreateSolidColorBrush(arc_col, arc_br.put());
    if (trk_br) {
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad, rad), trk_br.get(), 1.7f);
    }
    if (!arc_br) return;

    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;

    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        constexpr float kSweep = 3.9f; // ~225 deg smooth arc
        float a0 = phase_rad;
        float a1 = a0 + kSweep;
        sink->BeginFigure(D2D1::Point2F(cx + rad * std::cos(a0), cy + rad * std::sin(a0)), D2D1_FIGURE_BEGIN_HOLLOW);
        D2D1_ARC_SEGMENT seg{};
        seg.point = D2D1::Point2F(cx + rad * std::cos(a1), cy + rad * std::sin(a1));
        seg.size = D2D1::SizeF(rad, rad);
        seg.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
        seg.arcSize = D2D1_ARC_SIZE_LARGE;
        sink->AddArc(seg);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();

        winrt::com_ptr<ID2D1StrokeStyle> ss;
        factory->CreateStrokeStyle(
            D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND),
            nullptr, 0, ss.put()
        );
        dc->DrawGeometry(geo.get(), arc_br.get(), 1.85f, ss.get());
    }
}

} // namespace gili
