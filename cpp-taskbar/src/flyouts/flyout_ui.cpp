#include "flyouts/flyout_ui.h"
#include "render/icon_cache.h"
#include "widgets/module_visuals.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>

namespace gili {

D2D1_COLOR_F flyout_rgb(uint32_t hex, float a) {
    return D2D1::ColorF(
        static_cast<float>((hex >> 16) & 0xFF) / 255.0f,
        static_cast<float>((hex >> 8) & 0xFF) / 255.0f,
        static_cast<float>(hex & 0xFF) / 255.0f,
        a
    );
}

FlyoutPalette build_flyout_palette(const NavbarConfig& cfg, const GlassSurfacePalette& glass_pal) {
    FlyoutPalette p{};
    p.is_light = glass_pal.is_custom_light;
    p.is_liquid = glass_pal.is_translucent;

    auto parsed_accent = parse_hex_color(cfg.accent);
    D2D1_COLOR_F accent_col = parsed_accent
        ? D2D1::ColorF(parsed_accent->r, parsed_accent->g, parsed_accent->b, 1.0f)
        : (p.is_light ? flyout_rgb(0x2563eb, 1.0f) : flyout_rgb(0x3882f6, 1.0f));
    const bool accent_is_light = parsed_accent ? (perceived_luminance(*parsed_accent) >= 0.65f) : false;

    if (p.is_light) {
        p.text = flyout_rgb(0x0f172a, 0.96f);
        p.text_2 = flyout_rgb(0x334155, 0.88f);
        p.text_muted = flyout_rgb(0x64748b, 0.85f);
        p.accent = accent_col;
        p.accent_text = accent_is_light ? flyout_rgb(0x0f172a, 1.0f) : flyout_rgb(0xffffff, 1.0f);
        p.link = parsed_accent ? accent_col : flyout_rgb(0x2563eb, 1.0f);
        p.card_bg = flyout_rgb(0x0f172a, 0.055f);
        p.card_border = flyout_rgb(0x0f172a, 0.11f);
        p.chip_bg = flyout_rgb(0x0f172a, 0.065f);
        p.chip_hover = flyout_rgb(0x0f172a, 0.13f);
        p.item_hover = flyout_rgb(0x0f172a, 0.06f);
        p.item_selected = D2D1::ColorF(accent_col.r, accent_col.g, accent_col.b, 0.14f);
        p.separator = flyout_rgb(0x0f172a, 0.10f);
        p.slider_track = flyout_rgb(0x0f172a, 0.10f);
        p.slider_fill = D2D1::ColorF(accent_col.r, accent_col.g, accent_col.b, 0.92f);
        p.danger_bg = flyout_rgb(0xef4444, 0.14f);
        p.danger_text = flyout_rgb(0xb91c1c, 1.0f);
    } else {
        p.text = flyout_rgb(0xf8fafc, 0.96f);
        p.text_2 = flyout_rgb(0xcbd5e1, 0.84f);
        p.text_muted = flyout_rgb(0x94a3b8, 0.78f);
        p.accent = accent_col;
        p.accent_text = accent_is_light ? flyout_rgb(0x0f172a, 1.0f) : flyout_rgb(0xffffff, 1.0f);
        p.link = parsed_accent
            ? D2D1::ColorF(std::min(1.0f, accent_col.r + 0.16f), std::min(1.0f, accent_col.g + 0.16f), std::min(1.0f, accent_col.b + 0.16f), 1.0f)
            : flyout_rgb(0x60a5fa, 1.0f);
        p.card_bg = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.065f);
        p.card_border = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.11f);
        p.chip_bg = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.085f);
        p.chip_hover = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.155f);
        p.item_hover = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.075f);
        p.item_selected = D2D1::ColorF(accent_col.r, accent_col.g, accent_col.b, 0.22f);
        p.separator = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.10f);
        p.slider_track = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.11f);
        p.slider_fill = D2D1::ColorF(accent_col.r, accent_col.g, accent_col.b, 0.95f);
        p.danger_bg = flyout_rgb(0xef4444, 0.20f);
        p.danger_text = flyout_rgb(0xfca5a5, 1.0f);
    }
    return p;
}

void flyout_draw_shell_surface(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    float w,
    float h,
    float corner_rad,
    const NavbarConfig& cfg,
    const GlassSurfacePalette& glass_pal,
    const FlyoutPalette& fpal
) {
    if (!dc || !factory) return;
    const D2D1_RECT_F r = D2D1::RectF(0.5f, 0.5f, w - 0.5f, h - 0.5f);
    const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, corner_rad, corner_rad);

    auto to_d2d = [](const ColorF& c, float a_override = -1.0f) {
        return D2D1::ColorF(c.r, c.g, c.b, a_override >= 0.0f ? a_override : c.a);
    };

    if (glass_pal.is_translucent) {
        // 144Hz zero-capture Liquid Glass: airy crystal-clear wash over light WinRT blur + vibrant saturation
        const float op = std::clamp(glass_pal.effective_opacity, 0.20f, 1.0f);
        const bool has_custom_color = (cfg.style != DockStyle::FollowNotch && cfg.background == DockBackground::Custom && !cfg.custom_color.empty());

        D2D1_GRADIENT_STOP base_stops[3]{};
        if (has_custom_color && glass_pal.use_native_blur) {
            const float a0 = std::clamp(op * 0.30f, 0.14f, 0.48f);
            const float a1 = std::clamp(op * 0.34f, 0.16f, 0.52f);
            const float a2 = std::clamp(op * 0.40f, 0.20f, 0.58f);
            if (!fpal.is_light && perceived_luminance(glass_pal.bg_stop0) >= 0.55f) {
                base_stops[0] = { 0.0f, D2D1::ColorF(0.08f, 0.10f, 0.15f, a0) };
                base_stops[1] = { 0.48f, D2D1::ColorF(0.06f, 0.07f, 0.11f, a1) };
                base_stops[2] = { 1.0f, D2D1::ColorF(0.04f, 0.05f, 0.09f, a2) };
            } else {
                base_stops[0] = { 0.0f, to_d2d(glass_pal.bg_stop0, a0) };
                base_stops[1] = { 0.48f, to_d2d(glass_pal.bg_stop1, a1) };
                base_stops[2] = { 1.0f, to_d2d(glass_pal.bg_stop2, a2) };
            }
        } else if (fpal.is_light) {
            // Luminous crystal-clear light Liquid Glass (airy white tint so background colors shine through softly)
            const float a0 = std::clamp(op * 0.34f, 0.16f, 0.50f);
            const float a1 = std::clamp(op * 0.26f, 0.12f, 0.42f);
            const float a2 = std::clamp(op * 0.32f, 0.15f, 0.48f);
            base_stops[0] = { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, a0) };
            base_stops[1] = { 0.48f, D2D1::ColorF(0.97f, 0.98f, 1.0f, a1) };
            base_stops[2] = { 1.0f, D2D1::ColorF(0.94f, 0.96f, 0.99f, a2) };
        } else {
            // Luminous dark Liquid Glass matching TaskbarFlyoutApp.tsx (clear obsidian glass + white specular veil)
            const float a0 = std::clamp(op * 0.30f, 0.14f, 0.46f);
            const float a1 = std::clamp(op * 0.36f, 0.18f, 0.52f);
            const float a2 = std::clamp(op * 0.42f, 0.22f, 0.58f);
            base_stops[0] = { 0.0f, D2D1::ColorF(0.10f, 0.12f, 0.18f, a0) };
            base_stops[1] = { 0.48f, D2D1::ColorF(0.06f, 0.08f, 0.12f, a1) };
            base_stops[2] = { 1.0f, D2D1::ColorF(0.04f, 0.05f, 0.09f, a2) };
        }

        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        if (SUCCEEDED(dc->CreateGradientStopCollection(base_stops, 3, gsc.put())) && gsc) {
            winrt::com_ptr<ID2D1LinearGradientBrush> br;
            if (SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(0, h)), gsc.get(), br.put())) && br) {
                dc->FillRoundedRectangle(rr, br.get());
            }
        }

        // Specular diagonal glass lustre veil (TaskbarFlyoutApp.tsx parity)
        const float top_sheen = fpal.is_light ? 0.30f : 0.22f;
        const float mid_sheen = fpal.is_light ? 0.04f : 0.05f;
        const float bot_sheen = fpal.is_light ? 0.16f : 0.11f;
        D2D1_GRADIENT_STOP spec_stops[3] = {
            { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, top_sheen) },
            { 0.40f, D2D1::ColorF(1.0f, 1.0f, 1.0f, mid_sheen) },
            { 1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, bot_sheen) },
        };
        winrt::com_ptr<ID2D1GradientStopCollection> sgsc;
        if (SUCCEEDED(dc->CreateGradientStopCollection(spec_stops, 3, sgsc.put())) && sgsc) {
            winrt::com_ptr<ID2D1LinearGradientBrush> sbr;
            if (SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(w * 0.55f, h)), sgsc.get(), sbr.put())) && sbr) {
                dc->FillRoundedRectangle(rr, sbr.get());
            }
        }

        // Top radial specular studio catchlight (FrostedGlassOverlay.tsx parity)
        D2D1_GRADIENT_STOP rad_stops[3] = {
            { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, fpal.is_light ? 0.24f : 0.16f) },
            { 0.38f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.03f) },
            { 1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f) },
        };
        winrt::com_ptr<ID2D1GradientStopCollection> rgsc;
        if (SUCCEEDED(dc->CreateGradientStopCollection(rad_stops, 3, rgsc.put())) && rgsc) {
            winrt::com_ptr<ID2D1RadialGradientBrush> rbr;
            if (SUCCEEDED(dc->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties(D2D1::Point2F(w * 0.5f, 0.0f), D2D1::Point2F(0, 0), w * 0.78f, h * 0.42f),
                rgsc.get(), rbr.put()
            )) && rbr) {
                dc->FillRoundedRectangle(rr, rbr.get());
            }
        }

        // Signature 135-deg Liquid Glass prismatic bevel stroke (bright glowing corners + subtle mid rim)
        D2D1_GRADIENT_STOP bev_stops[4] = {
            { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, fpal.is_light ? 0.92f : 0.54f) },
            { 0.35f, D2D1::ColorF(1.0f, 1.0f, 1.0f, fpal.is_light ? 0.30f : 0.14f) },
            { 0.70f, D2D1::ColorF(1.0f, 1.0f, 1.0f, fpal.is_light ? 0.42f : 0.18f) },
            { 1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, fpal.is_light ? 0.88f : 0.48f) },
        };
        winrt::com_ptr<ID2D1GradientStopCollection> bgsc;
        if (SUCCEEDED(dc->CreateGradientStopCollection(bev_stops, 4, bgsc.put())) && bgsc) {
            winrt::com_ptr<ID2D1LinearGradientBrush> bev_br;
            if (SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(w, h)), bgsc.get(), bev_br.put())) && bev_br) {
                dc->DrawRoundedRectangle(rr, bev_br.get(), 1.5f);
            }
        }

        // Subtle outer contrast hairline so light glass edge stays crisp over bright white browser pages
        winrt::com_ptr<ID2D1SolidColorBrush> outer_br, glint_br;
        dc->CreateSolidColorBrush(fpal.is_light ? flyout_rgb(0x0f172a, 0.12f) : D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.28f), outer_br.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, fpal.is_light ? 0.85f : 0.46f), glint_br.put());
        if (outer_br) {
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(0.25f, 0.25f, w - 0.25f, h - 0.25f), corner_rad, corner_rad), outer_br.get(), 0.75f);
        }
        if (glint_br) {
            dc->DrawLine(D2D1::Point2F(corner_rad, 1.25f), D2D1::Point2F(w - corner_rad, 1.25f), glint_br.get(), 1.0f);
        }
    } else {
        // Exact taskbar Solid surface (Black, White, or Custom Solid Hex — crisp opaque, zero blur/haze)
        winrt::com_ptr<ID2D1SolidColorBrush> bg, bd_br;
        D2D1_COLOR_F solid_col = to_d2d(glass_pal.bg_stop0, std::clamp(glass_pal.bg_stop0.a, 0.96f, 1.0f));
        if (SUCCEEDED(dc->CreateSolidColorBrush(solid_col, bg.put())) && bg) {
            dc->FillRoundedRectangle(rr, bg.get());
        }
        D2D1_COLOR_F border_col = fpal.is_light
            ? flyout_rgb(0x0f172a, 0.14f)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f);
        if (SUCCEEDED(dc->CreateSolidColorBrush(border_col, bd_br.put())) && bd_br) {
            dc->DrawRoundedRectangle(rr, bd_br.get(), 1.0f);
        }
    }
}

void flyout_draw_text(
    FlyoutDrawCtx& ctx,
    const std::string& text,
    const D2D1_RECT_F& rect,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align
) {
    if (!ctx.dc || !ctx.dwrite || !ctx.text_cache || text.empty() || rect.right <= rect.left + 1.0f) return;
    uint32_t sz_key = static_cast<uint32_t>(std::round(size_px * 10.0f));
    uint64_t key = (static_cast<uint64_t>(sz_key) << 20)
        | (static_cast<uint64_t>(weight) << 4)
        | static_cast<uint64_t>(align);

    IDWriteTextFormat* fmt = nullptr;
    auto it = ctx.text_cache->find(key);
    if (it != ctx.text_cache->end() && it->second) {
        fmt = it->second.get();
    } else {
        winrt::com_ptr<IDWriteTextFormat> created;
        if (FAILED(ctx.dwrite->CreateTextFormat(L"Segoe UI Variable Text", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size_px, L"en-US", created.put())) || !created) {
            return;
        }
        created->SetTextAlignment(align);
        created->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        created->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        winrt::com_ptr<IDWriteInlineObject> ellipsis;
        if (SUCCEEDED(ctx.dwrite->CreateEllipsisTrimmingSign(created.get(), ellipsis.put())) && ellipsis) {
            DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            created->SetTrimming(&trim, ellipsis.get());
        }
        fmt = created.get();
        ctx.text_cache->emplace(key, std::move(created));
    }

    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    std::wstring wt = mod_utf8_to_wide(text);
    ctx.dc->DrawTextW(wt.c_str(), static_cast<UINT32>(wt.size()), fmt, rect, br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

void flyout_draw_multiline_text(
    FlyoutDrawCtx& ctx,
    const std::string& text,
    const D2D1_RECT_F& rect,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align
) {
    if (!ctx.dc || !ctx.dwrite || !ctx.text_cache || text.empty() || rect.right <= rect.left + 1.0f) return;
    uint32_t sz_key = static_cast<uint32_t>(std::round(size_px * 10.0f));
    uint64_t key = (1ULL << 62)
        | (static_cast<uint64_t>(sz_key) << 20)
        | (static_cast<uint64_t>(weight) << 4)
        | static_cast<uint64_t>(align);

    IDWriteTextFormat* fmt = nullptr;
    auto it = ctx.text_cache->find(key);
    if (it != ctx.text_cache->end() && it->second) {
        fmt = it->second.get();
    } else {
        winrt::com_ptr<IDWriteTextFormat> created;
        if (FAILED(ctx.dwrite->CreateTextFormat(L"Segoe UI Variable Text", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size_px, L"en-US", created.put())) || !created) {
            return;
        }
        created->SetTextAlignment(align);
        created->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
        created->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
        fmt = created.get();
        ctx.text_cache->emplace(key, std::move(created));
    }

    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(color, br.put())) || !br) return;
    std::wstring wt = mod_utf8_to_wide(text);
    ctx.dc->DrawTextW(wt.c_str(), static_cast<UINT32>(wt.size()), fmt, rect, br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

void flyout_draw_card(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, float rad) {
    if (!ctx.dc) return;
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, rad, rad);
    winrt::com_ptr<ID2D1SolidColorBrush> bg, bd;
    ctx.dc->CreateSolidColorBrush(ctx.pal.card_bg, bg.put());
    ctx.dc->CreateSolidColorBrush(ctx.pal.card_border, bd.put());
    if (bg) ctx.dc->FillRoundedRectangle(rr, bg.get());
    if (bd) ctx.dc->DrawRoundedRectangle(rr, bd.get(), 1.0f);
}

void flyout_draw_chip(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, float rad, bool hovered, bool pressed) {
    if (!ctx.dc) return;
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, rad, rad);
    D2D1_COLOR_F c = hovered ? ctx.pal.chip_hover : ctx.pal.chip_bg;
    if (pressed) c.a = std::min(1.0f, c.a * 1.25f);
    winrt::com_ptr<ID2D1SolidColorBrush> bg;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(c, bg.put())) && bg) {
        ctx.dc->FillRoundedRectangle(rr, bg.get());
    }
}

void flyout_draw_row_bg(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, float rad, bool selected, bool hovered) {
    if (!ctx.dc || (!selected && !hovered)) return;
    D2D1_COLOR_F c = selected ? ctx.pal.item_selected : ctx.pal.item_hover;
    winrt::com_ptr<ID2D1SolidColorBrush> bg;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(c, bg.put())) && bg) {
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), bg.get());
    }
}

void flyout_draw_separator(FlyoutDrawCtx& ctx, float x0, float x1, float y) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.separator, br.put())) && br) {
        ctx.dc->DrawLine(D2D1::Point2F(x0, y), D2D1::Point2F(x1, y), br.get(), 1.0f);
    }
}

void flyout_draw_radio(FlyoutDrawCtx& ctx, float cx, float cy, bool selected) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> ring_br, dot_br;
    ctx.dc->CreateSolidColorBrush(selected ? ctx.pal.accent : ctx.pal.text_muted, ring_br.put());
    if (ring_br) {
        ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 8.2f, 8.2f), ring_br.get(), 1.5f);
    }
    if (selected) {
        ctx.dc->CreateSolidColorBrush(ctx.pal.accent, dot_br.put());
        if (dot_br) {
            ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 4.0f, 4.0f), dot_br.get());
        }
    }
}

void flyout_draw_pill_slider(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, float rad, float ratio_0_1) {
    if (!ctx.dc || !ctx.factory) return;
    const float clamped = mod_safe_clamp(ratio_0_1, 0.0f, 1.0f, 0.5f);
    const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, rad, rad);

    winrt::com_ptr<ID2D1SolidColorBrush> tr_br, fg_br, bd_br;
    ctx.dc->CreateSolidColorBrush(ctx.pal.slider_track, tr_br.put());
    ctx.dc->CreateSolidColorBrush(ctx.pal.slider_fill, fg_br.put());
    ctx.dc->CreateSolidColorBrush(ctx.pal.card_border, bd_br.put());

    if (tr_br) ctx.dc->FillRoundedRectangle(rr, tr_br.get());

    if (fg_br && clamped > 0.005f) {
        winrt::com_ptr<ID2D1RoundedRectangleGeometry> clip_geo;
        bool pushed = false;
        if (SUCCEEDED(ctx.factory->CreateRoundedRectangleGeometry(rr, clip_geo.put())) && clip_geo) {
            ctx.dc->PushLayer(D2D1::LayerParameters1(r, clip_geo.get()), nullptr);
            pushed = true;
        }
        float fill_w = (r.right - r.left) * clamped;
        ctx.dc->FillRectangle(D2D1::RectF(r.left, r.top, r.left + fill_w, r.bottom), fg_br.get());
        if (pushed) ctx.dc->PopLayer();
    }

    if (bd_br) ctx.dc->DrawRoundedRectangle(rr, bd_br.get(), 1.0f);
}

void flyout_draw_toggle_switch(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, bool active) {
    if (!ctx.dc) return;
    const float h = r.bottom - r.top;
    const float rad = h * 0.5f;
    winrt::com_ptr<ID2D1SolidColorBrush> bg, knob;
    ctx.dc->CreateSolidColorBrush(active ? ctx.pal.accent : ctx.pal.slider_track, bg.put());
    ctx.dc->CreateSolidColorBrush(flyout_rgb(0xffffff), knob.put());
    if (bg) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), bg.get());
    if (knob) {
        float kr = std::max(3.0f, rad - 2.5f);
        float kx = active ? (r.right - rad) : (r.left + rad);
        ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kx, r.top + rad), kr, kr), knob.get());
    }
}

void flyout_draw_chevron_left(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.34f;
    ctx.dc->DrawLine(D2D1::Point2F(cx + r * 0.5f, cy - r), D2D1::Point2F(cx - r * 0.6f, cy), br.get(), 1.9f, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.6f, cy), D2D1::Point2F(cx + r * 0.5f, cy + r), br.get(), 1.9f, ctx.round_stroke);
}

void flyout_draw_chevron_right(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.34f;
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.5f, cy - r), D2D1::Point2F(cx + r * 0.6f, cy), br.get(), 1.8f, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx + r * 0.6f, cy), D2D1::Point2F(cx - r * 0.5f, cy + r), br.get(), 1.8f, ctx.round_stroke);
}

void flyout_draw_chevron_up(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.34f;
    ctx.dc->DrawLine(D2D1::Point2F(cx - r, cy + r * 0.45f), D2D1::Point2F(cx, cy - r * 0.55f), br.get(), 1.6f, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx, cy - r * 0.55f), D2D1::Point2F(cx + r, cy + r * 0.45f), br.get(), 1.6f, ctx.round_stroke);
}

void flyout_draw_refresh_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    constexpr float kDeg = 3.14159265f / 180.0f;
    float r = sz * 0.37f;
    float sw = std::max(1.45f, sz * 0.095f);
    float a0 = 32.0f * kDeg;
    float a1 = -34.0f * kDeg;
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
        arc.arcSize = D2D1_ARC_SIZE_LARGE;
        sink->AddArc(arc);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }
    winrt::com_ptr<ID2D1PathGeometry> ah;
    winrt::com_ptr<ID2D1GeometrySink> ahs;
    float hl = r * 0.50f;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(ah.put())) && SUCCEEDED(ah->Open(ahs.put()))) {
        ahs->BeginFigure(D2D1::Point2F(p1.x - hl * 0.06f, p1.y - hl * 0.96f), D2D1_FIGURE_BEGIN_HOLLOW);
        ahs->AddLine(p1);
        ahs->AddLine(D2D1::Point2F(p1.x - hl * 0.98f, p1.y + hl * 0.12f));
        ahs->EndFigure(D2D1_FIGURE_END_OPEN);
        ahs->Close();
        ctx.dc->DrawGeometry(ah.get(), br.get(), sw, ctx.round_stroke);
    }
}

void flyout_draw_settings_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    constexpr float kTwoPi = 6.2831853f;
    constexpr int kTeeth = 8;
    float r_in = sz * 0.30f;
    float r_out = sz * 0.44f;
    float sw = std::max(1.35f, sz * 0.088f);
    winrt::com_ptr<ID2D1PathGeometry> gear;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(gear.put())) && SUCCEEDED(gear->Open(sink.put()))) {
        float step = kTwoPi / static_cast<float>(kTeeth);
        auto pt = [&](float ang, float rad) {
            return D2D1::Point2F(cx + std::cos(ang) * rad, cy + std::sin(ang) * rad);
        };
        for (int i = 0; i < kTeeth; ++i) {
            float a0 = static_cast<float>(i) * step;
            D2D1_POINT_2F p0 = pt(a0 - step * 0.17f, r_out);
            D2D1_POINT_2F p1 = pt(a0 + step * 0.17f, r_out);
            D2D1_POINT_2F p2 = pt(a0 + step * 0.31f, r_in);
            D2D1_POINT_2F p3 = pt(a0 + step * 0.69f, r_in);
            if (i == 0) sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
            else sink->AddLine(p0);
            sink->AddLine(p1);
            sink->AddLine(p2);
            sink->AddLine(p3);
        }
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ctx.dc->DrawGeometry(gear.get(), br.get(), sw, ctx.round_stroke);
    }
    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), sz * 0.15f, sz * 0.15f), br.get(), sw, ctx.round_stroke);
}

void flyout_draw_external_link_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.40f;
    float cr = std::max(1.5f, r * 0.32f);
    float sw = std::max(1.35f, sz * 0.09f);
    // Smooth rounded box with top-right cutout
    winrt::com_ptr<ID2D1PathGeometry> box;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(box.put())) && SUCCEEDED(box->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - r * 0.05f, cy - r * 0.78f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(D2D1::Point2F(cx - r + cr, cy - r * 0.78f));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx - r, cy - r * 0.78f), D2D1::Point2F(cx - r, cy - r * 0.78f + cr)));
        sink->AddLine(D2D1::Point2F(cx - r, cy + r - cr));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx - r, cy + r), D2D1::Point2F(cx - r + cr, cy + r)));
        sink->AddLine(D2D1::Point2F(cx + r * 0.78f - cr, cy + r));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx + r * 0.78f, cy + r), D2D1::Point2F(cx + r * 0.78f, cy + r - cr)));
        sink->AddLine(D2D1::Point2F(cx + r * 0.78f, cy + r * 0.05f));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(box.get(), br.get(), sw, ctx.round_stroke);
    }
    winrt::com_ptr<ID2D1PathGeometry> arr;
    winrt::com_ptr<ID2D1GeometrySink> as;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(arr.put())) && SUCCEEDED(arr->Open(as.put()))) {
        as->BeginFigure(D2D1::Point2F(cx + r * 0.28f, cy - r), D2D1_FIGURE_BEGIN_HOLLOW);
        as->AddLine(D2D1::Point2F(cx + r, cy - r));
        as->AddLine(D2D1::Point2F(cx + r, cy - r * 0.28f));
        as->EndFigure(D2D1_FIGURE_END_OPEN);
        as->Close();
        ctx.dc->DrawGeometry(arr.get(), br.get(), sw, ctx.round_stroke);
    }
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.12f, cy + r * 0.12f), D2D1::Point2F(cx + r, cy - r), br.get(), sw, ctx.round_stroke);
}

void flyout_draw_close_x(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col, float sw) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.36f;
    ctx.dc->DrawLine(D2D1::Point2F(cx - r, cy - r), D2D1::Point2F(cx + r, cy + r), br.get(), sw, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx + r, cy - r), D2D1::Point2F(cx - r, cy + r), br.get(), sw, ctx.round_stroke);
}

void flyout_draw_speaker_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, int level, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.44f;
    float sw = std::max(1.45f, sz * 0.09f);
    // Solid iOS-style rounded speaker cone
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        float cr = std::max(1.0f, r * 0.18f);
        sink->BeginFigure(D2D1::Point2F(cx - r * 0.88f + cr, cy - r * 0.34f), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(cx - r * 0.44f, cy - r * 0.34f));
        sink->AddLine(D2D1::Point2F(cx - r * 0.04f, cy - r * 0.72f));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx + r * 0.08f, cy - r * 0.82f), D2D1::Point2F(cx + r * 0.08f, cy - r * 0.64f)));
        sink->AddLine(D2D1::Point2F(cx + r * 0.08f, cy + r * 0.64f));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx + r * 0.08f, cy + r * 0.82f), D2D1::Point2F(cx - r * 0.04f, cy + r * 0.72f)));
        sink->AddLine(D2D1::Point2F(cx - r * 0.44f, cy + r * 0.34f));
        sink->AddLine(D2D1::Point2F(cx - r * 0.88f + cr, cy + r * 0.34f));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx - r * 0.88f, cy + r * 0.34f), D2D1::Point2F(cx - r * 0.88f, cy + r * 0.34f - cr)));
        sink->AddLine(D2D1::Point2F(cx - r * 0.88f, cy - r * 0.34f + cr));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx - r * 0.88f, cy - r * 0.34f), D2D1::Point2F(cx - r * 0.88f + cr, cy - r * 0.34f)));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ctx.dc->FillGeometry(geo.get(), br.get());
    }
    if (level <= 0) {
        float xm = cx + r * 0.60f;
        float xr = r * 0.32f;
        ctx.dc->DrawLine(D2D1::Point2F(xm - xr, cy - xr), D2D1::Point2F(xm + xr, cy + xr), br.get(), sw, ctx.round_stroke);
        ctx.dc->DrawLine(D2D1::Point2F(xm + xr, cy - xr), D2D1::Point2F(xm - xr, cy + xr), br.get(), sw, ctx.round_stroke);
    } else {
        // True concentric radial sound wave arcs centered at the speaker mouth
        constexpr float kSin42 = 0.66913f;
        constexpr float kCos42 = 0.74314f;
        float ox = cx + r * 0.08f;
        auto draw_wave = [&](float wr) {
            winrt::com_ptr<ID2D1PathGeometry> ag;
            winrt::com_ptr<ID2D1GeometrySink> as;
            if (SUCCEEDED(ctx.factory->CreatePathGeometry(ag.put())) && SUCCEEDED(ag->Open(as.put()))) {
                as->BeginFigure(D2D1::Point2F(ox + wr * kCos42, cy - wr * kSin42), D2D1_FIGURE_BEGIN_HOLLOW);
                D2D1_ARC_SEGMENT arc{};
                arc.point = D2D1::Point2F(ox + wr * kCos42, cy + wr * kSin42);
                arc.size = D2D1::SizeF(wr, wr);
                arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
                arc.arcSize = D2D1_ARC_SIZE_SMALL;
                as->AddArc(arc);
                as->EndFigure(D2D1_FIGURE_END_OPEN);
                as->Close();
                ctx.dc->DrawGeometry(ag.get(), br.get(), sw, ctx.round_stroke);
            }
        };
        draw_wave(r * 0.44f);
        if (level >= 2) {
            draw_wave(r * 0.80f);
        }
    }
}

void flyout_draw_mic_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, bool muted, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    const float r = sz * 0.46f;
    const float sw = std::max(1.4f, sz * 0.095f);

    // Capsule head
    const float cap_w = r * 0.62f;
    const float cap_top = cy - r * 0.88f;
    const float cap_bot = cy + r * 0.14f;
    ctx.dc->DrawRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(cx - cap_w * 0.5f, cap_top, cx + cap_w * 0.5f, cap_bot), cap_w * 0.5f, cap_w * 0.5f),
        br.get(), sw
    );

    // U-shaped cradle arc
    const float arc_r = r * 0.58f;
    const float arc_y = cy - r * 0.08f;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - arc_r, arc_y), D2D1_FIGURE_BEGIN_HOLLOW);
        D2D1_ARC_SEGMENT arc{};
        arc.point = D2D1::Point2F(cx + arc_r, arc_y);
        arc.size = D2D1::SizeF(arc_r, arc_r);
        arc.sweepDirection = D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
        arc.arcSize = D2D1_ARC_SIZE_SMALL;
        sink->AddArc(arc);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }

    // Stem + base
    const float stem_top = arc_y + arc_r;
    const float base_y = cy + r * 0.88f;
    ctx.dc->DrawLine(D2D1::Point2F(cx, stem_top), D2D1::Point2F(cx, base_y), br.get(), sw, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.42f, base_y), D2D1::Point2F(cx + r * 0.42f, base_y), br.get(), sw, ctx.round_stroke);

    if (muted) {
        ctx.dc->DrawLine(
            D2D1::Point2F(cx - r * 0.84f, cy - r * 0.84f),
            D2D1::Point2F(cx + r * 0.84f, cy + r * 0.84f),
            br.get(), sw * 1.1f, ctx.round_stroke
        );
    }
}

void flyout_draw_device_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, const std::string& device_type, D2D1_COLOR_F col) {
    if (device_type == "microphone") {
        flyout_draw_mic_icon(ctx, cx, cy, sz, false, col);
        return;
    }
    if (device_type == "headphones") {
        ModuleDrawCtx m{};
        m.dc = ctx.dc;
        m.factory = ctx.factory;
        m.round_stroke = ctx.round_stroke;
        draw_ios_headphones(m, cx, cy, sz, col);
        return;
    }
    if (device_type == "display") {
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
        float r = sz * 0.44f;
        ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - r, cy - r * 0.72f, cx + r, cy + r * 0.42f), 2.2f, 2.2f), br.get(), 1.5f);
        ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.45f, cy + r * 0.78f), D2D1::Point2F(cx + r * 0.45f, cy + r * 0.78f), br.get(), 1.5f, ctx.round_stroke);
        ctx.dc->DrawLine(D2D1::Point2F(cx, cy + r * 0.42f), D2D1::Point2F(cx, cy + r * 0.78f), br.get(), 1.5f, ctx.round_stroke);
        return;
    }
    if (device_type == "bluetooth") {
        if (!ctx.dc || !ctx.factory) return;
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
        float r = sz * 0.44f;
        float sw = std::max(1.45f, sz * 0.09f);
        // Single symmetric 6-vertex continuous Bluetooth rune path
        winrt::com_ptr<ID2D1PathGeometry> bt;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(ctx.factory->CreatePathGeometry(bt.put())) && SUCCEEDED(bt->Open(sink.put()))) {
            sink->BeginFigure(D2D1::Point2F(cx - r * 0.48f, cy - r * 0.42f), D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddLine(D2D1::Point2F(cx + r * 0.50f, cy + r * 0.44f));
            sink->AddLine(D2D1::Point2F(cx, cy + r * 0.90f));
            sink->AddLine(D2D1::Point2F(cx, cy - r * 0.90f));
            sink->AddLine(D2D1::Point2F(cx + r * 0.50f, cy - r * 0.44f));
            sink->AddLine(D2D1::Point2F(cx - r * 0.48f, cy + r * 0.42f));
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            ctx.dc->DrawGeometry(bt.get(), br.get(), sw, ctx.round_stroke);
        }
        return;
    }
    flyout_draw_speaker_icon(ctx, cx, cy, sz, 2, col);
}

void flyout_draw_tile_bg(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, float rad, bool active, bool hovered) {
    if (!ctx.dc) return;
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, rad, rad);
    D2D1_COLOR_F bg_c{};
    D2D1_COLOR_F bd_c{};
    if (active) {
        bg_c = hovered ? flyout_rgb(0x2563eb, 0.96f) : ctx.pal.accent;
        bd_c = flyout_rgb(0x93c5fd, 0.45f);
    } else {
        bg_c = hovered ? ctx.pal.chip_hover : ctx.pal.card_bg;
        bd_c = ctx.pal.card_border;
    }
    winrt::com_ptr<ID2D1SolidColorBrush> bg, bd;
    ctx.dc->CreateSolidColorBrush(bg_c, bg.put());
    ctx.dc->CreateSolidColorBrush(bd_c, bd.put());
    if (bg) ctx.dc->FillRoundedRectangle(rr, bg.get());
    if (bd) ctx.dc->DrawRoundedRectangle(rr, bd.get(), 1.0f);
}

void flyout_draw_wifi_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col, bool slashed) {
    if (!ctx.dc || !ctx.factory) return;
    D2D1_COLOR_F arc_col = slashed ? D2D1::ColorF(col.r, col.g, col.b, col.a * 0.36f) : col;
    winrt::com_ptr<ID2D1SolidColorBrush> arc_br, slash_br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(arc_col, arc_br.put())) || !arc_br) return;
    constexpr float kSin42 = 0.66913f;
    constexpr float kCos42 = 0.74314f;
    float r = sz * 0.46f;
    float base_y = cy + r * 0.64f;
    float sw = std::max(1.45f, sz * 0.095f);
    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, base_y), std::max(1.25f, sz * 0.085f), std::max(1.25f, sz * 0.085f)), arc_br.get());
    const float rads[3] = { r * 0.46f, r * 0.84f, r * 1.22f };
    for (int i = 0; i < 3; ++i) {
        float ar = rads[i];
        float dx = ar * kSin42;
        float dy = ar * kCos42;
        winrt::com_ptr<ID2D1PathGeometry> geo;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
            sink->BeginFigure(D2D1::Point2F(cx - dx, base_y - dy), D2D1_FIGURE_BEGIN_HOLLOW);
            D2D1_ARC_SEGMENT arc{};
            arc.point = D2D1::Point2F(cx + dx, base_y - dy);
            arc.size = D2D1::SizeF(ar, ar);
            arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
            arc.arcSize = D2D1_ARC_SIZE_SMALL;
            sink->AddArc(arc);
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            ctx.dc->DrawGeometry(geo.get(), arc_br.get(), sw, ctx.round_stroke);
        }
    }
    if (slashed && SUCCEEDED(ctx.dc->CreateSolidColorBrush(col, slash_br.put())) && slash_br) {
        // SF Symbols wifi.slash diagonal strike
        ctx.dc->DrawLine(
            D2D1::Point2F(cx - r * 0.78f, cy - r * 0.72f),
            D2D1::Point2F(cx + r * 0.78f, cy + r * 0.74f),
            slash_br.get(),
            sw,
            ctx.round_stroke
        );
    }
}

void flyout_draw_sun_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    // iOS brightness sun: filled central disk + 8 crisp rounded rays
    float r = sz * 0.22f;
    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br.get());
    float sw = std::max(1.45f, sz * 0.095f);
    for (int i = 0; i < 8; ++i) {
        float a = static_cast<float>(i) * 0.78539816f;
        float r0 = sz * 0.34f;
        float r1 = sz * 0.48f;
        ctx.dc->DrawLine(
            D2D1::Point2F(cx + std::cos(a) * r0, cy + std::sin(a) * r0),
            D2D1::Point2F(cx + std::cos(a) * r1, cy + std::sin(a) * r1),
            br.get(), sw, ctx.round_stroke
        );
    }
}

void flyout_draw_moon_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    ModuleDrawCtx m{};
    m.dc = ctx.dc;
    m.factory = ctx.factory;
    m.round_stroke = ctx.round_stroke;
    draw_ios_moon_filled(m, cx, cy, sz, col);
}

void flyout_draw_plane_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    // Filled SF Symbols airplane silhouette rotated -45 deg (pointing top-right)
    float s = sz * 0.50f;
    winrt::com_ptr<ID2D1PathGeometry> plane;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(plane.put())) && SUCCEEDED(plane->Open(sink.put()))) {
        const D2D1_POINT_2F pts[16] = {
            D2D1::Point2F(cx + s * 0.90f, cy),
            D2D1::Point2F(cx + s * 0.70f, cy - s * 0.14f),
            D2D1::Point2F(cx + s * 0.24f, cy - s * 0.14f),
            D2D1::Point2F(cx - s * 0.24f, cy - s * 0.86f),
            D2D1::Point2F(cx - s * 0.42f, cy - s * 0.86f),
            D2D1::Point2F(cx - s * 0.16f, cy - s * 0.14f),
            D2D1::Point2F(cx - s * 0.62f, cy - s * 0.12f),
            D2D1::Point2F(cx - s * 0.84f, cy - s * 0.42f),
            D2D1::Point2F(cx - s * 0.96f, cy - s * 0.42f),
            D2D1::Point2F(cx - s * 0.84f, cy),
            D2D1::Point2F(cx - s * 0.96f, cy + s * 0.42f),
            D2D1::Point2F(cx - s * 0.84f, cy + s * 0.42f),
            D2D1::Point2F(cx - s * 0.62f, cy + s * 0.12f),
            D2D1::Point2F(cx - s * 0.16f, cy + s * 0.14f),
            D2D1::Point2F(cx - s * 0.42f, cy + s * 0.86f),
            D2D1::Point2F(cx - s * 0.24f, cy + s * 0.86f),
        };
        sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLines(&pts[1], 15);
        sink->AddLine(D2D1::Point2F(cx + s * 0.24f, cy + s * 0.14f));
        sink->AddLine(D2D1::Point2F(cx + s * 0.70f, cy + s * 0.14f));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();

        D2D1_MATRIX_3X2_F saved{};
        ctx.dc->GetTransform(&saved);
        ctx.dc->SetTransform(D2D1::Matrix3x2F::Rotation(-45.0f, D2D1::Point2F(cx, cy)) * saved);
        ctx.dc->FillGeometry(plane.get(), br.get());
        ctx.dc->SetTransform(saved);
    }
}

void flyout_draw_leaf_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.44f;
    float sw = std::max(1.45f, sz * 0.09f);
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - r * 0.62f, cy + r * 0.62f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx - r * 0.86f, cy - r * 0.18f),
            D2D1::Point2F(cx - r * 0.16f, cy - r * 0.86f),
            D2D1::Point2F(cx + r * 0.78f, cy - r * 0.78f)
        ));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx + r * 0.86f, cy + r * 0.16f),
            D2D1::Point2F(cx + r * 0.18f, cy + r * 0.86f),
            D2D1::Point2F(cx - r * 0.62f, cy + r * 0.62f)
        ));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.76f, cy + r * 0.76f), D2D1::Point2F(cx + r * 0.22f, cy - r * 0.22f), br.get(), sw * 0.92f, ctx.round_stroke);
}

void flyout_draw_accessibility_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.45f;
    float sw = std::max(1.4f, sz * 0.088f);
    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br.get(), sw);
    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy - r * 0.42f), r * 0.18f, r * 0.18f), br.get());
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.50f, cy - r * 0.10f), D2D1::Point2F(cx + r * 0.50f, cy - r * 0.10f), br.get(), sw, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx, cy - r * 0.10f), D2D1::Point2F(cx, cy + r * 0.24f), br.get(), sw, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx, cy + r * 0.24f), D2D1::Point2F(cx - r * 0.28f, cy + r * 0.62f), br.get(), sw, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx, cy + r * 0.24f), D2D1::Point2F(cx + r * 0.28f, cy + r * 0.62f), br.get(), sw, ctx.round_stroke);
}

void flyout_draw_sliders_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.44f;
    float kr = std::max(1.6f, sz * 0.115f);
    float sw = std::max(1.35f, sz * 0.085f);
    const float ys[3] = { cy - r * 0.58f, cy, cy + r * 0.58f };
    const float ks[3] = { cx - r * 0.28f, cx + r * 0.30f, cx - r * 0.12f };
    for (int i = 0; i < 3; ++i) {
        if (ks[i] - kr > cx - r) {
            ctx.dc->DrawLine(D2D1::Point2F(cx - r, ys[i]), D2D1::Point2F(ks[i] - kr, ys[i]), br.get(), sw, ctx.round_stroke);
        }
        if (ks[i] + kr < cx + r) {
            ctx.dc->DrawLine(D2D1::Point2F(ks[i] + kr, ys[i]), D2D1::Point2F(cx + r, ys[i]), br.get(), sw, ctx.round_stroke);
        }
        ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(ks[i], ys[i]), kr, kr), br.get(), sw);
    }
}

void flyout_draw_pencil_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.44f;
    float sw = std::max(1.4f, sz * 0.088f);
    // Clean tilted pencil silhouette with tapered nib + eraser collar
    winrt::com_ptr<ID2D1PathGeometry> pen;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(pen.put())) && SUCCEEDED(pen->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - r * 0.82f, cy + r * 0.82f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(D2D1::Point2F(cx - r * 0.64f, cy + r * 0.24f));
        sink->AddLine(D2D1::Point2F(cx + r * 0.36f, cy - r * 0.76f));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx + r * 0.60f, cy - r * 0.96f), D2D1::Point2F(cx + r * 0.78f, cy - r * 0.78f)));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx + r * 0.96f, cy - r * 0.60f), D2D1::Point2F(cx + r * 0.76f, cy - r * 0.36f)));
        sink->AddLine(D2D1::Point2F(cx - r * 0.24f, cy + r * 0.64f));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ctx.dc->DrawGeometry(pen.get(), br.get(), sw, ctx.round_stroke);
    }
    ctx.dc->DrawLine(D2D1::Point2F(cx + r * 0.18f, cy - r * 0.56f), D2D1::Point2F(cx + r * 0.56f, cy - r * 0.18f), br.get(), sw * 0.9f, ctx.round_stroke);
}

void flyout_draw_bell_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, bool muted, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.45f;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - r * 0.80f, cy + r * 0.42f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx - r * 0.58f, cy + r * 0.22f),
            D2D1::Point2F(cx - r * 0.60f, cy - r * 0.16f),
            D2D1::Point2F(cx - r * 0.54f, cy - r * 0.36f)
        ));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx - r * 0.46f, cy - r * 0.68f),
            D2D1::Point2F(cx - r * 0.24f, cy - r * 0.82f),
            D2D1::Point2F(cx, cy - r * 0.82f)
        ));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx + r * 0.24f, cy - r * 0.82f),
            D2D1::Point2F(cx + r * 0.46f, cy - r * 0.68f),
            D2D1::Point2F(cx + r * 0.54f, cy - r * 0.36f)
        ));
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(cx + r * 0.60f, cy - r * 0.16f),
            D2D1::Point2F(cx + r * 0.58f, cy + r * 0.22f),
            D2D1::Point2F(cx + r * 0.80f, cy + r * 0.42f)
        ));
        sink->AddLine(D2D1::Point2F(cx - r * 0.80f, cy + r * 0.42f));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), 1.5f, ctx.round_stroke);
    }
    ctx.dc->DrawLine(D2D1::Point2F(cx, cy - r * 0.96f), D2D1::Point2F(cx, cy - r * 0.82f), br.get(), 1.5f, ctx.round_stroke);
    winrt::com_ptr<ID2D1PathGeometry> clap;
    winrt::com_ptr<ID2D1GeometrySink> csink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(clap.put())) && SUCCEEDED(clap->Open(csink.put()))) {
        csink->BeginFigure(D2D1::Point2F(cx - r * 0.26f, cy + r * 0.66f), D2D1_FIGURE_BEGIN_HOLLOW);
        csink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx, cy + r * 0.94f),
            D2D1::Point2F(cx + r * 0.26f, cy + r * 0.66f)
        ));
        csink->EndFigure(D2D1_FIGURE_END_OPEN);
        csink->Close();
        ctx.dc->DrawGeometry(clap.get(), br.get(), 1.5f, ctx.round_stroke);
    }
    if (muted) {
        ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.85f, cy - r * 0.85f), D2D1::Point2F(cx + r * 0.85f, cy + r * 0.85f), br.get(), 1.6f, ctx.round_stroke);
    }
}

void flyout_draw_trash_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.44f;
    float sw = std::max(1.35f, sz * 0.088f);
    // Lid bar + connected rounded U-handle arch
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.78f, cy - r * 0.44f), D2D1::Point2F(cx + r * 0.78f, cy - r * 0.44f), br.get(), sw, ctx.round_stroke);
    winrt::com_ptr<ID2D1PathGeometry> hdl, bin;
    winrt::com_ptr<ID2D1GeometrySink> hs, bs;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(hdl.put())) && SUCCEEDED(hdl->Open(hs.put()))) {
        hs->BeginFigure(D2D1::Point2F(cx - r * 0.32f, cy - r * 0.44f), D2D1_FIGURE_BEGIN_HOLLOW);
        hs->AddLine(D2D1::Point2F(cx - r * 0.32f, cy - r * 0.68f));
        hs->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx - r * 0.32f, cy - r * 0.82f), D2D1::Point2F(cx - r * 0.16f, cy - r * 0.82f)));
        hs->AddLine(D2D1::Point2F(cx + r * 0.16f, cy - r * 0.82f));
        hs->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx + r * 0.32f, cy - r * 0.82f), D2D1::Point2F(cx + r * 0.32f, cy - r * 0.68f)));
        hs->AddLine(D2D1::Point2F(cx + r * 0.32f, cy - r * 0.44f));
        hs->EndFigure(D2D1_FIGURE_END_OPEN);
        hs->Close();
        ctx.dc->DrawGeometry(hdl.get(), br.get(), sw, ctx.round_stroke);
    }
    // Tapered rounded-bottom bin + inner vertical ribs
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(bin.put())) && SUCCEEDED(bin->Open(bs.put()))) {
        bs->BeginFigure(D2D1::Point2F(cx - r * 0.60f, cy - r * 0.44f), D2D1_FIGURE_BEGIN_HOLLOW);
        bs->AddLine(D2D1::Point2F(cx - r * 0.50f, cy + r * 0.66f));
        bs->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx - r * 0.48f, cy + r * 0.82f), D2D1::Point2F(cx - r * 0.30f, cy + r * 0.82f)));
        bs->AddLine(D2D1::Point2F(cx + r * 0.30f, cy + r * 0.82f));
        bs->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx + r * 0.48f, cy + r * 0.82f), D2D1::Point2F(cx + r * 0.50f, cy + r * 0.66f)));
        bs->AddLine(D2D1::Point2F(cx + r * 0.60f, cy - r * 0.44f));
        bs->EndFigure(D2D1_FIGURE_END_OPEN);
        bs->Close();
        ctx.dc->DrawGeometry(bin.get(), br.get(), sw, ctx.round_stroke);
    }
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.20f, cy - r * 0.10f), D2D1::Point2F(cx - r * 0.18f, cy + r * 0.48f), br.get(), sw * 0.85f, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx + r * 0.20f, cy - r * 0.10f), D2D1::Point2F(cx + r * 0.18f, cy + r * 0.48f), br.get(), sw * 0.85f, ctx.round_stroke);
}

void flyout_draw_plus_minus(FlyoutDrawCtx& ctx, float cx, float cy, float sz, bool is_plus, D2D1_COLOR_F col) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.38f;
    ctx.dc->DrawLine(D2D1::Point2F(cx - r, cy), D2D1::Point2F(cx + r, cy), br.get(), 1.6f, ctx.round_stroke);
    if (is_plus) {
        ctx.dc->DrawLine(D2D1::Point2F(cx, cy - r), D2D1::Point2F(cx, cy + r), br.get(), 1.6f, ctx.round_stroke);
    }
}

void flyout_draw_battery_glyph(FlyoutDrawCtx& ctx, float x, float cy, int pct, bool charging, D2D1_COLOR_F col) {
    if (!ctx.dc) return;
    // iOS capsule battery with subtle translucent shell, D-cap terminal, proportional fill, and integrated bolt
    D2D1_COLOR_F shell_c = col;
    shell_c.a *= 0.46f;
    D2D1_COLOR_F track_c = col;
    track_c.a *= 0.14f;
    D2D1_COLOR_F fill_c = charging
        ? D2D1::ColorF(0.188f, 0.820f, 0.345f, col.a)
        : (pct <= 20 ? D2D1::ColorF(1.0f, 0.271f, 0.227f, col.a) : col);
    winrt::com_ptr<ID2D1SolidColorBrush> fill_br, shell_br, track_br;
    ctx.dc->CreateSolidColorBrush(fill_c, fill_br.put());
    ctx.dc->CreateSolidColorBrush(shell_c, shell_br.put());
    ctx.dc->CreateSolidColorBrush(track_c, track_br.put());
    if (!fill_br || !shell_br) return;

    float bw = 20.0f;
    float bh = 11.0f;
    float top = cy - bh * 0.5f;
    if (track_br) {
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, top, x + bw, top + bh), 3.1f, 3.1f), track_br.get());
    }
    ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + 0.55f, top + 0.55f, x + bw - 0.55f, top + bh - 0.55f), 2.75f, 2.75f), shell_br.get(), 1.15f);
    if (pct > 0) {
        float inner_w = bw - 3.8f;
        float fill_w = std::clamp(static_cast<float>(pct) / 100.0f * inner_w, 2.2f, inner_w);
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + 1.9f, top + 1.9f, x + 1.9f + fill_w, top + bh - 1.9f), 1.6f, 1.6f), fill_br.get());
    }
    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x + bw + 1.2f, cy - 2.1f, x + bw + 2.9f, cy + 2.1f), 0.85f, 0.85f), shell_br.get());
    if (charging && ctx.factory) {
        float bx = x + bw * 0.5f;
        winrt::com_ptr<ID2D1PathGeometry> bolt;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(ctx.factory->CreatePathGeometry(bolt.put())) && SUCCEEDED(bolt->Open(sink.put()))) {
            const D2D1_POINT_2F pts[6] = {
                D2D1::Point2F(bx + 0.8f, cy - 4.8f),
                D2D1::Point2F(bx - 2.6f, cy + 0.5f),
                D2D1::Point2F(bx - 0.2f, cy + 0.5f),
                D2D1::Point2F(bx - 0.9f, cy + 4.8f),
                D2D1::Point2F(bx + 2.6f, cy - 0.7f),
                D2D1::Point2F(bx + 0.3f, cy - 0.7f),
            };
            sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLines(&pts[1], 5);
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            winrt::com_ptr<ID2D1SolidColorBrush> ko_br, w_br;
            ctx.dc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.82f * col.a), ko_br.put());
            ctx.dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, col.a), w_br.put());
            if (ko_br) ctx.dc->DrawGeometry(bolt.get(), ko_br.get(), 1.6f, ctx.round_stroke);
            if (w_br) ctx.dc->FillGeometry(bolt.get(), w_br.get());
        }
    }
}

void flyout_draw_chevron_down(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.34f;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - r, cy - r * 0.45f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(D2D1::Point2F(cx, cy + r * 0.55f));
        sink->AddLine(D2D1::Point2F(cx + r, cy - r * 0.45f));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), 1.7f, ctx.round_stroke);
    }
}

void flyout_draw_search_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.31f;
    float ox = cx - sz * 0.08f;
    float oy = cy - sz * 0.08f;
    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(ox, oy), r, r), br.get(), 1.65f);
    ctx.dc->DrawLine(
        D2D1::Point2F(ox + r * 0.72f, oy + r * 0.72f),
        D2D1::Point2F(cx + sz * 0.40f, cy + sz * 0.40f),
        br.get(), 1.75f, ctx.round_stroke
    );
}

void flyout_draw_user_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.45f;
    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy - r * 0.34f), r * 0.36f, r * 0.36f), br.get(), 1.5f);
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx - r * 0.76f, cy + r * 0.74f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx - r * 0.65f, cy + r * 0.16f),
            D2D1::Point2F(cx, cy + r * 0.16f)
        ));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx + r * 0.65f, cy + r * 0.16f),
            D2D1::Point2F(cx + r * 0.76f, cy + r * 0.74f)
        ));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), 1.5f, ctx.round_stroke);
    }
}

void flyout_draw_power_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.38f;
    float sw = std::max(1.55f, sz * 0.10f);
    // Exact trig endpoints on radius r (38 deg from top vertical) so arc stays perfectly centered
    constexpr float kSin38 = 0.61566f;
    constexpr float kCos38 = 0.78801f;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx + r * kSin38, cy - r * kCos38), D2D1_FIGURE_BEGIN_HOLLOW);
        D2D1_ARC_SEGMENT arc{};
        arc.point = D2D1::Point2F(cx - r * kSin38, cy - r * kCos38);
        arc.size = D2D1::SizeF(r, r);
        arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
        arc.arcSize = D2D1_ARC_SIZE_LARGE;
        sink->AddArc(arc);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }
    ctx.dc->DrawLine(D2D1::Point2F(cx, cy - r * 1.04f), D2D1::Point2F(cx, cy - r * 0.08f), br.get(), sw, ctx.round_stroke);
}

void flyout_draw_lock_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.42f;
    float sw = std::max(1.4f, sz * 0.09f);
    ctx.dc->DrawRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(cx - r * 0.72f, cy - r * 0.08f, cx + r * 0.72f, cy + r * 0.86f), 2.4f, 2.4f),
        br.get(), sw
    );
    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy + r * 0.36f), r * 0.14f, r * 0.14f), br.get());
    ctx.dc->DrawLine(D2D1::Point2F(cx, cy + r * 0.36f), D2D1::Point2F(cx, cy + r * 0.58f), br.get(), sw * 0.9f, ctx.round_stroke);
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        float sr = r * 0.42f;
        sink->BeginFigure(D2D1::Point2F(cx - sr, cy - r * 0.08f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(D2D1::Point2F(cx - sr, cy - r * 0.48f));
        D2D1_ARC_SEGMENT arc{};
        arc.point = D2D1::Point2F(cx + sr, cy - r * 0.48f);
        arc.size = D2D1::SizeF(sr, sr);
        arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
        arc.arcSize = D2D1_ARC_SIZE_SMALL;
        sink->AddArc(arc);
        sink->AddLine(D2D1::Point2F(cx + sr, cy - r * 0.08f));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }
}

void flyout_draw_rotate_ccw_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    constexpr float kDeg = 3.14159265f / 180.0f;
    float r = sz * 0.37f;
    float sw = std::max(1.45f, sz * 0.095f);
    float a0 = -142.0f * kDeg;
    float a1 = 146.0f * kDeg;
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
        arc.arcSize = D2D1_ARC_SIZE_LARGE;
        sink->AddArc(arc);
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }
    winrt::com_ptr<ID2D1PathGeometry> ah;
    winrt::com_ptr<ID2D1GeometrySink> ahs;
    float hl = r * 0.50f;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(ah.put())) && SUCCEEDED(ah->Open(ahs.put()))) {
        ahs->BeginFigure(D2D1::Point2F(p0.x + hl * 0.06f, p0.y - hl * 0.96f), D2D1_FIGURE_BEGIN_HOLLOW);
        ahs->AddLine(p0);
        ahs->AddLine(D2D1::Point2F(p0.x + hl * 0.98f, p0.y + hl * 0.12f));
        ahs->EndFigure(D2D1_FIGURE_END_OPEN);
        ahs->Close();
        ctx.dc->DrawGeometry(ah.get(), br.get(), sw, ctx.round_stroke);
    }
}

void flyout_draw_file_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, const std::string& kind, D2D1_COLOR_F col) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.42f;
    float sw = std::max(1.4f, sz * 0.09f);
    if (kind == "folder" && ctx.factory) {
        // Single continuous rounded folder silhouette (no internal slashing line)
        winrt::com_ptr<ID2D1PathGeometry> fld;
        winrt::com_ptr<ID2D1GeometrySink> sink;
        if (SUCCEEDED(ctx.factory->CreatePathGeometry(fld.put())) && SUCCEEDED(fld->Open(sink.put()))) {
            float cr = std::max(1.6f, r * 0.24f);
            sink->BeginFigure(D2D1::Point2F(cx - r * 0.90f, cy - r * 0.56f + cr), D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx - r * 0.90f, cy - r * 0.74f), D2D1::Point2F(cx - r * 0.90f + cr, cy - r * 0.74f)));
            sink->AddLine(D2D1::Point2F(cx - r * 0.22f, cy - r * 0.74f));
            sink->AddLine(D2D1::Point2F(cx + r * 0.02f, cy - r * 0.44f));
            sink->AddLine(D2D1::Point2F(cx + r * 0.90f - cr, cy - r * 0.44f));
            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx + r * 0.90f, cy - r * 0.44f), D2D1::Point2F(cx + r * 0.90f, cy - r * 0.44f + cr)));
            sink->AddLine(D2D1::Point2F(cx + r * 0.90f, cy + r * 0.74f - cr));
            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx + r * 0.90f, cy + r * 0.74f), D2D1::Point2F(cx + r * 0.90f - cr, cy + r * 0.74f)));
            sink->AddLine(D2D1::Point2F(cx - r * 0.90f + cr, cy + r * 0.74f));
            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx - r * 0.90f, cy + r * 0.74f), D2D1::Point2F(cx - r * 0.90f, cy + r * 0.74f - cr)));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            ctx.dc->DrawGeometry(fld.get(), br.get(), sw, ctx.round_stroke);
        }
        return;
    }
    if (kind == "code" && ctx.factory) {
        auto draw_chev = [&](float x_tip, float x_open) {
            winrt::com_ptr<ID2D1PathGeometry> g;
            winrt::com_ptr<ID2D1GeometrySink> s;
            if (SUCCEEDED(ctx.factory->CreatePathGeometry(g.put())) && SUCCEEDED(g->Open(s.put()))) {
                s->BeginFigure(D2D1::Point2F(x_open, cy - r * 0.48f), D2D1_FIGURE_BEGIN_HOLLOW);
                s->AddLine(D2D1::Point2F(x_tip, cy));
                s->AddLine(D2D1::Point2F(x_open, cy + r * 0.48f));
                s->EndFigure(D2D1_FIGURE_END_OPEN);
                s->Close();
                ctx.dc->DrawGeometry(g.get(), br.get(), sw, ctx.round_stroke);
            }
        };
        draw_chev(cx - r * 0.85f, cx - r * 0.38f);
        draw_chev(cx + r * 0.85f, cx + r * 0.38f);
        ctx.dc->DrawLine(D2D1::Point2F(cx + r * 0.14f, cy - r * 0.62f), D2D1::Point2F(cx - r * 0.14f, cy + r * 0.62f), br.get(), sw * 0.92f, ctx.round_stroke);
        return;
    }
    if (kind == "image") {
        ctx.dc->DrawRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(cx - r * 0.86f, cy - r * 0.72f, cx + r * 0.86f, cy + r * 0.72f), 2.4f, 2.4f),
            br.get(), sw
        );
        ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - r * 0.34f, cy - r * 0.24f), r * 0.16f, r * 0.16f), br.get());
        if (ctx.factory) {
            winrt::com_ptr<ID2D1PathGeometry> mtn;
            winrt::com_ptr<ID2D1GeometrySink> ms;
            if (SUCCEEDED(ctx.factory->CreatePathGeometry(mtn.put())) && SUCCEEDED(mtn->Open(ms.put()))) {
                ms->BeginFigure(D2D1::Point2F(cx - r * 0.78f, cy + r * 0.66f), D2D1_FIGURE_BEGIN_HOLLOW);
                ms->AddLine(D2D1::Point2F(cx - r * 0.14f, cy + r * 0.04f));
                ms->AddLine(D2D1::Point2F(cx + r * 0.20f, cy + r * 0.36f));
                ms->AddLine(D2D1::Point2F(cx + r * 0.44f, cy + r * 0.12f));
                ms->AddLine(D2D1::Point2F(cx + r * 0.80f, cy + r * 0.66f));
                ms->EndFigure(D2D1_FIGURE_END_OPEN);
                ms->Close();
                ctx.dc->DrawGeometry(mtn.get(), br.get(), sw * 0.9f, ctx.round_stroke);
            }
        }
        return;
    }
    // Document with folded top-right dog-ear corner
    if (ctx.factory) {
        winrt::com_ptr<ID2D1PathGeometry> doc;
        winrt::com_ptr<ID2D1GeometrySink> ds;
        if (SUCCEEDED(ctx.factory->CreatePathGeometry(doc.put())) && SUCCEEDED(doc->Open(ds.put()))) {
            float cr = std::max(1.4f, r * 0.20f);
            ds->BeginFigure(D2D1::Point2F(cx - r * 0.68f + cr, cy - r * 0.86f), D2D1_FIGURE_BEGIN_HOLLOW);
            ds->AddLine(D2D1::Point2F(cx + r * 0.22f, cy - r * 0.86f));
            ds->AddLine(D2D1::Point2F(cx + r * 0.68f, cy - r * 0.40f));
            ds->AddLine(D2D1::Point2F(cx + r * 0.68f, cy + r * 0.86f - cr));
            ds->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx + r * 0.68f, cy + r * 0.86f), D2D1::Point2F(cx + r * 0.68f - cr, cy + r * 0.86f)));
            ds->AddLine(D2D1::Point2F(cx - r * 0.68f + cr, cy + r * 0.86f));
            ds->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx - r * 0.68f, cy + r * 0.86f), D2D1::Point2F(cx - r * 0.68f, cy + r * 0.86f - cr)));
            ds->AddLine(D2D1::Point2F(cx - r * 0.68f, cy - r * 0.86f + cr));
            ds->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx - r * 0.68f, cy - r * 0.86f), D2D1::Point2F(cx - r * 0.68f + cr, cy - r * 0.86f)));
            ds->EndFigure(D2D1_FIGURE_END_CLOSED);
            ds->Close();
            ctx.dc->DrawGeometry(doc.get(), br.get(), sw, ctx.round_stroke);
        }
        winrt::com_ptr<ID2D1PathGeometry> fold;
        winrt::com_ptr<ID2D1GeometrySink> fs;
        if (SUCCEEDED(ctx.factory->CreatePathGeometry(fold.put())) && SUCCEEDED(fold->Open(fs.put()))) {
            fs->BeginFigure(D2D1::Point2F(cx + r * 0.20f, cy - r * 0.84f), D2D1_FIGURE_BEGIN_HOLLOW);
            fs->AddLine(D2D1::Point2F(cx + r * 0.20f, cy - r * 0.40f));
            fs->AddLine(D2D1::Point2F(cx + r * 0.66f, cy - r * 0.40f));
            fs->EndFigure(D2D1_FIGURE_END_OPEN);
            fs->Close();
            ctx.dc->DrawGeometry(fold.get(), br.get(), sw * 0.85f, ctx.round_stroke);
        }
    }
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.34f, cy + r * 0.04f), D2D1::Point2F(cx + r * 0.34f, cy + r * 0.04f), br.get(), sw * 0.82f, ctx.round_stroke);
    ctx.dc->DrawLine(D2D1::Point2F(cx - r * 0.34f, cy + r * 0.42f), D2D1::Point2F(cx + r * 0.14f, cy + r * 0.42f), br.get(), sw * 0.82f, ctx.round_stroke);
}

void flyout_draw_clock_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.42f;
    float sw = std::max(1.4f, sz * 0.09f);
    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br.get(), sw);
    winrt::com_ptr<ID2D1PathGeometry> hands;
    winrt::com_ptr<ID2D1GeometrySink> hs;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(hands.put())) && SUCCEEDED(hands->Open(hs.put()))) {
        hs->BeginFigure(D2D1::Point2F(cx, cy - r * 0.54f), D2D1_FIGURE_BEGIN_HOLLOW);
        hs->AddLine(D2D1::Point2F(cx, cy));
        hs->AddLine(D2D1::Point2F(cx + r * 0.42f, cy + r * 0.24f));
        hs->EndFigure(D2D1_FIGURE_END_OPEN);
        hs->Close();
        ctx.dc->DrawGeometry(hands.get(), br.get(), sw, ctx.round_stroke);
    }
}

void flyout_draw_globe_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.42f;
    float sw = std::max(1.4f, sz * 0.088f);
    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), br.get(), sw);
    ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r * 0.48f, r), br.get(), sw * 0.86f);
    ctx.dc->DrawLine(D2D1::Point2F(cx - r, cy), D2D1::Point2F(cx + r, cy), br.get(), sw * 0.86f, ctx.round_stroke);
}

void flyout_draw_shield_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.44f;
    float sw = std::max(1.4f, sz * 0.09f);
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))) {
        sink->BeginFigure(D2D1::Point2F(cx, cy - r * 0.92f), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLine(D2D1::Point2F(cx + r * 0.78f, cy - r * 0.56f));
        sink->AddLine(D2D1::Point2F(cx + r * 0.78f, cy + r * 0.08f));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx + r * 0.72f, cy + r * 0.68f),
            D2D1::Point2F(cx, cy + r * 0.95f)
        ));
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(
            D2D1::Point2F(cx - r * 0.72f, cy + r * 0.68f),
            D2D1::Point2F(cx - r * 0.78f, cy + r * 0.08f)
        ));
        sink->AddLine(D2D1::Point2F(cx - r * 0.78f, cy - r * 0.56f));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        ctx.dc->DrawGeometry(geo.get(), br.get(), sw, ctx.round_stroke);
    }
    // Crisp joined checkmark inside shield (SF Symbols checkmark.shield)
    winrt::com_ptr<ID2D1PathGeometry> chk;
    winrt::com_ptr<ID2D1GeometrySink> cs;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(chk.put())) && SUCCEEDED(chk->Open(cs.put()))) {
        cs->BeginFigure(D2D1::Point2F(cx - r * 0.34f, cy + r * 0.02f), D2D1_FIGURE_BEGIN_HOLLOW);
        cs->AddLine(D2D1::Point2F(cx - r * 0.08f, cy + r * 0.28f));
        cs->AddLine(D2D1::Point2F(cx + r * 0.36f, cy - r * 0.22f));
        cs->EndFigure(D2D1_FIGURE_END_OPEN);
        cs->Close();
        ctx.dc->DrawGeometry(chk.get(), br.get(), sw * 0.95f, ctx.round_stroke);
    }
}

void flyout_draw_copy_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col) {
    if (!ctx.dc || !ctx.factory) return;
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
    float r = sz * 0.42f;
    float sw = std::max(1.35f, sz * 0.088f);
    ctx.dc->DrawRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(cx - r * 0.32f, cy - r * 0.32f, cx + r * 0.80f, cy + r * 0.80f), 2.2f, 2.2f),
        br.get(), sw
    );
    // Matching rounded TL corner for back page
    winrt::com_ptr<ID2D1PathGeometry> back;
    winrt::com_ptr<ID2D1GeometrySink> bs;
    if (SUCCEEDED(ctx.factory->CreatePathGeometry(back.put())) && SUCCEEDED(back->Open(bs.put()))) {
        float cr = 2.2f;
        bs->BeginFigure(D2D1::Point2F(cx - r * 0.78f, cy + r * 0.32f), D2D1_FIGURE_BEGIN_HOLLOW);
        bs->AddLine(D2D1::Point2F(cx - r * 0.78f, cy - r * 0.76f + cr));
        bs->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cx - r * 0.78f, cy - r * 0.76f), D2D1::Point2F(cx - r * 0.78f + cr, cy - r * 0.76f)));
        bs->AddLine(D2D1::Point2F(cx + r * 0.32f, cy - r * 0.76f));
        bs->EndFigure(D2D1_FIGURE_END_OPEN);
        bs->Close();
        ctx.dc->DrawGeometry(back.get(), br.get(), sw, ctx.round_stroke);
    }
}

void flyout_draw_app_badge(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, const std::string& name, float rad) {
    if (!ctx.dc) return;
    static const uint32_t kPalette[] = {
        0x2563EB, 0x7C3AED, 0x059669, 0xD97706, 0xDC2626, 0x0891B2, 0x4F46E5, 0xDB2777
    };
    uint32_t h = 2166136261u;
    for (unsigned char c : name) {
        h ^= c;
        h *= 16777619u;
    }
    D2D1_COLOR_F bg = flyout_rgb(kPalette[h % 8], 0.88f);
    D2D1_COLOR_F rim = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.22f);
    winrt::com_ptr<ID2D1SolidColorBrush> br_bg, br_rim;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bg, br_bg.put())) && br_bg) {
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), br_bg.get());
    }
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(rim, br_rim.put())) && br_rim) {
        ctx.dc->DrawRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), rad, rad),
            br_rim.get(), 1.0f
        );
    }
    std::string init;
    for (size_t i = 0; i < name.size() && init.size() < 2; ++i) {
        unsigned char c = static_cast<unsigned char>(name[i]);
        if (std::isalnum(c)) {
            init.push_back(static_cast<char>(std::toupper(c)));
        }
    }
    if (init.empty()) init = "AP";
    float fsz = std::clamp((r.bottom - r.top) * 0.40f, 10.0f, 18.0f);
    flyout_draw_text(ctx, init, r, fsz, DWRITE_FONT_WEIGHT_BOLD, D2D1::ColorF(1, 1, 1, 0.96f), DWRITE_TEXT_ALIGNMENT_CENTER);
}

void flyout_draw_real_app_icon(
    FlyoutDrawCtx& ctx,
    const D2D1_RECT_F& r,
    const std::string& cache_key,
    const std::string& icon_data_url,
    const std::string& path_or_aumid,
    int64_t hwnd,
    const std::string& fallback_name,
    float rad,
    float opacity
) {
    if (!ctx.dc) return;
    ID2D1Bitmap* bmp = nullptr;
    if (ctx.icon_cache && (!icon_data_url.empty() || !path_or_aumid.empty() || hwnd != 0)) {
        const std::string key = !cache_key.empty() ? cache_key : (!path_or_aumid.empty() ? path_or_aumid : fallback_name);
        bmp = ctx.icon_cache->get_or_decode_icon(ctx.dc, key, icon_data_url, path_or_aumid, hwnd);
    }
    if (bmp) {
        ctx.dc->DrawBitmap(bmp, r, std::clamp(opacity, 0.0f, 1.0f), D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        return;
    }
    flyout_draw_app_badge(ctx, r, fallback_name, rad);
}

void flyout_draw_text_input(
    FlyoutDrawCtx& ctx,
    const D2D1_RECT_F& r,
    const std::string& value,
    const std::string& placeholder,
    bool focused,
    bool show_caret,
    bool hovered,
    bool has_clear_btn,
    bool clear_hovered
) {
    if (!ctx.dc) return;
    const float h = r.bottom - r.top;
    const float rad = h * 0.5f;
    D2D1_COLOR_F fill = ctx.pal.is_light
        ? D2D1::ColorF(1.0f, 1.0f, 1.0f, focused ? 0.85f : 0.65f)
        : D2D1::ColorF(0.08f, 0.09f, 0.12f, focused ? 0.68f : 0.48f);
    D2D1_COLOR_F border = focused
        ? ctx.pal.accent
        : (hovered ? D2D1::ColorF(ctx.pal.accent.r, ctx.pal.accent.g, ctx.pal.accent.b, 0.60f) : ctx.pal.separator);

    winrt::com_ptr<ID2D1SolidColorBrush> br_bg, br_bd;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(fill, br_bg.put())) && br_bg) {
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), br_bg.get());
    }
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(border, br_bd.put())) && br_bd) {
        ctx.dc->DrawRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), rad, rad),
            br_bd.get(), focused ? 1.5f : 1.0f
        );
    }

    const float cy = (r.top + r.bottom) * 0.5f;
    flyout_draw_search_icon(ctx, r.left + 18.0f, cy, 15.0f, focused ? ctx.pal.accent : ctx.pal.text_2);

    const float text_left = r.left + 36.0f;
    const float text_right = has_clear_btn ? (r.right - 34.0f) : (r.right - 14.0f);
    const D2D1_RECT_F tr = D2D1::RectF(text_left, r.top, text_right, r.bottom);

    if (value.empty()) {
        flyout_draw_text(ctx, placeholder, tr, 12.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
        if (focused && show_caret) {
            winrt::com_ptr<ID2D1SolidColorBrush> cb;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.accent, cb.put())) && cb) {
                ctx.dc->DrawLine(D2D1::Point2F(text_left + 1.0f, cy - 8.0f), D2D1::Point2F(text_left + 1.0f, cy + 8.0f), cb.get(), 1.5f);
            }
        }
    } else {
        std::string display = value;
        if (focused && show_caret) {
            display.push_back('|');
        }
        flyout_draw_text(ctx, display, tr, 12.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text);
    }

    if (has_clear_btn) {
        D2D1_RECT_F cr = D2D1::RectF(r.right - 28.0f, cy - 10.0f, r.right - 8.0f, cy + 10.0f);
        if (clear_hovered) {
            flyout_draw_chip(ctx, cr, 10.0f, true, false);
        }
        flyout_draw_close_x(ctx, (cr.left + cr.right) * 0.5f, cy, 9.5f, clear_hovered ? ctx.pal.text : ctx.pal.text_2, 1.6f);
    }
}

} // namespace gili
