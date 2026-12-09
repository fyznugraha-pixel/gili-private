#include "widgets/module_widgets.h"
#include "widgets/module_batch_1.h"
#include "widgets/module_batch_2.h"
#include "widgets/module_batch_3.h"
#include "widgets/module_batch_4.h"
#include "widgets/module_batch_5.h"
#include "widgets/module_visuals.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace gili {

namespace {

D2D1_COLOR_F darken_color(D2D1_COLOR_F c, float factor) {
    return D2D1::ColorF(c.r * factor, c.g * factor, c.b * factor, c.a);
}

bool parse_hex_rgb(const std::string& s, D2D1_COLOR_F& out, float alpha = 1.0f) {
    std::string t = s;
    if (!t.empty() && t[0] == '#') t.erase(t.begin());
    if (t.size() == 3) {
        std::string exp;
        for (char c : t) { exp.push_back(c); exp.push_back(c); }
        t = exp;
    }
    if (t.size() != 6) return false;
    try {
        uint32_t val = static_cast<uint32_t>(std::stoul(t, nullptr, 16));
        out = mod_rgb(val, alpha);
        return true;
    } catch (...) {
        return false;
    }
}

float color_luma_255(D2D1_COLOR_F c) {
    return (c.r * 299.0f + c.g * 587.0f + c.b * 114.0f) * 0.255f;
}

D2D1_COLOR_F lerp_rgba(D2D1_COLOR_F a, D2D1_COLOR_F b, float t) {
    float k = std::clamp(t, 0.0f, 1.0f);
    return D2D1::ColorF(
        a.r + (b.r - a.r) * k,
        a.g + (b.g - a.g) * k,
        a.b + (b.b - a.b) * k,
        a.a + (b.a - a.a) * k
    );
}

} // namespace

void ModuleWidgetRenderer::init(IDWriteFactory* dw) {
    reset();
    dwrite_ = dw;
}

void ModuleWidgetRenderer::reset() {
    dwrite_ = nullptr;
    text_cache_.clear();
}

void ModuleWidgetRenderer::draw_catalog_module(
    ID2D1DeviceContext* dc,
    ID2D1Factory* d2d_factory,
    const DockHitItem& item,
    const ModuleSnapshot* snapshot,
    const AudioSpectrumState& spectrum,
    const NavbarConfig& cfg,
    const GlassSurfacePalette& dock_pal,
    bool hovered,
    bool dragging,
    float drag_dx,
    float drag_dy,
    ID2D1StrokeStyle* round_stroke,
    IconCache* icon_cache
) {
    if (!dc || !d2d_factory) return;

    const auto* theme = find_catalog_module_theme(item.id);
    ModuleSnapshot snap = snapshot ? *snapshot : make_default_module_snapshot(item.id);
    if (snapshot) {
        const auto def = make_default_module_snapshot(item.id);
        if (snap.primary_text.empty()) snap.primary_text = def.primary_text;
        if (snap.secondary_text.empty()) snap.secondary_text = def.secondary_text;
        if (snap.compact_text.empty()) snap.compact_text = def.compact_text;
        if (snap.bars.empty()) snap.bars = def.bars;
    }

    D2D1_MATRIX_3X2_F saved_xf;
    dc->GetTransform(&saved_xf);

    const float cx = item.rect_css.x + item.rect_css.width * 0.5f;
    const float cy = item.rect_css.y + item.rect_css.height * 0.5f;
    if (dragging) {
        dc->SetTransform(
            D2D1::Matrix3x2F::Scale(1.05f, 1.05f, D2D1::Point2F(cx, cy))
            * D2D1::Matrix3x2F::Translation(drag_dx, drag_dy)
            * saved_xf
        );
    }

    const D2D1_RECT_F r = D2D1::RectF(
        item.rect_css.x,
        item.rect_css.y,
        item.rect_css.x + item.rect_css.width,
        item.rect_css.y + item.rect_css.height
    );
    const float w = r.right - r.left;
    const float h = r.bottom - r.top;
    const bool is_dense = h < 40.0f;
    const bool is_pill = item.module_is_pill && (w > h + 8.0f);
    const float card_rad = 8.0f;
    const D2D1_ROUNDED_RECT card_rr = D2D1::RoundedRect(r, card_rad, card_rad);

    // Resolve IosFancyTrigger surface: colorful | followTaskbar | custom
    const bool is_follow = (cfg.module_style == "followTaskbar");
    const bool is_custom = (cfg.module_style == "custom");
    bool is_light_card = theme ? theme->light_surface : false;
    D2D1_COLOR_F g0 = theme ? mod_rgb(theme->grad_start_rgb, 0.96f) : D2D1::ColorF(0.14f, 0.16f, 0.22f, 0.94f);
    D2D1_COLOR_F g1 = theme ? mod_rgb(theme->grad_mid_rgb, 0.96f) : g0;
    D2D1_COLOR_F g2 = theme ? mod_rgb(theme->grad_end_rgb, 0.96f) : D2D1::ColorF(0.08f, 0.09f, 0.14f, 0.94f);
    D2D1_COLOR_F border_col = is_light_card ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.36f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f);
    D2D1_COLOR_F accent_col = theme ? mod_rgb(theme->accent_rgb, 1.0f) : mod_rgb(0x3882f6);
    bool vert_grad = theme ? theme->vertical_grad : false;

    float follow_light_t = is_light_card ? 1.0f : 0.0f;
    if (is_custom) {
        D2D1_COLOR_F custom_c = mod_rgb(0x1d4ed8, 0.94f);
        parse_hex_rgb(cfg.module_custom_color, custom_c, dock_pal.use_native_blur ? 0.90f : 1.0f);
        float lum = color_luma_255(custom_c);
        is_light_card = (lum > 165.0f);
        follow_light_t = is_light_card ? 1.0f : 0.0f;
        g0 = custom_c;
        g1 = darken_color(custom_c, lum > 225.0f ? 0.95f : 0.90f);
        g2 = darken_color(custom_c, lum > 225.0f ? 0.90f : 0.82f);
        border_col = is_light_card ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.16f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.22f);
        vert_grad = false;
    } else if (is_follow) {
        follow_light_t = (dock_pal.light_blend >= 0.0f)
            ? std::clamp(dock_pal.light_blend, 0.0f, 1.0f)
            : (dock_pal.is_light ? 1.0f : 0.0f);
        is_light_card = (follow_light_t >= 0.5f);
        D2D1_COLOR_F dark_g0 = D2D1::ColorF(1.0f, 1.0f, 1.0f, dock_pal.use_native_blur ? 0.15f : 0.10f);
        D2D1_COLOR_F dark_g1 = D2D1::ColorF(1.0f, 1.0f, 1.0f, dock_pal.use_native_blur ? 0.06f : 0.06f);
        D2D1_COLOR_F dark_g2 = D2D1::ColorF(1.0f, 1.0f, 1.0f, dock_pal.use_native_blur ? 0.10f : 0.05f);
        D2D1_COLOR_F dark_bd = D2D1::ColorF(1.0f, 1.0f, 1.0f, dock_pal.use_native_blur ? 0.20f : 0.14f);

        D2D1_COLOR_F light_g0 = D2D1::ColorF(1.0f, 1.0f, 1.0f, dock_pal.use_native_blur ? 0.34f : 0.38f);
        D2D1_COLOR_F light_g1 = D2D1::ColorF(0.95f, 0.97f, 1.0f, dock_pal.use_native_blur ? 0.20f : 0.24f);
        D2D1_COLOR_F light_g2 = D2D1::ColorF(1.0f, 1.0f, 1.0f, dock_pal.use_native_blur ? 0.26f : 0.22f);
        D2D1_COLOR_F light_bd = D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.14f);

        g0 = lerp_rgba(dark_g0, light_g0, follow_light_t);
        g1 = lerp_rgba(dark_g1, light_g1, follow_light_t);
        g2 = lerp_rgba(dark_g2, light_g2, follow_light_t);
        border_col = lerp_rgba(dark_bd, light_bd, follow_light_t);
        vert_grad = true;
    }

    // Card base gradient
    {
        D2D1_GRADIENT_STOP stops[3] = { { 0.0f, g0 }, { 0.55f, g1 }, { 1.0f, g2 } };
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 3, gsc.put())) && gsc) {
            D2D1_POINT_2F p_start = D2D1::Point2F(r.left, r.top);
            D2D1_POINT_2F p_end = vert_grad ? D2D1::Point2F(r.left, r.bottom) : D2D1::Point2F(r.right, r.bottom);
            winrt::com_ptr<ID2D1LinearGradientBrush> bg_br;
            if (SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(p_start, p_end), gsc.get(), bg_br.put())) && bg_br) {
                dc->FillRoundedRectangle(card_rr, bg_br.get());
            }
        }
    }

    // Subtle hover brightness lift (.gili-ios-card:hover)
    if (hovered) {
        winrt::com_ptr<ID2D1SolidColorBrush> hov_br;
        D2D1_COLOR_F hc = is_light_card ? D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.05f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.08f);
        if (SUCCEEDED(dc->CreateSolidColorBrush(hc, hov_br.put())) && hov_br) {
            dc->FillRoundedRectangle(card_rr, hov_br.get());
        }
    }

    winrt::com_ptr<ID2D1RoundedRectangleGeometry> clip_geo;
    bool pushed_clip = false;
    if (SUCCEEDED(d2d_factory->CreateRoundedRectangleGeometry(card_rr, clip_geo.put())) && clip_geo) {
        dc->PushLayer(D2D1::LayerParameters1(r, clip_geo.get()), nullptr);
        pushed_clip = true;
    }

    ModuleDrawCtx dctx{};
    dctx.dc = dc;
    dctx.factory = d2d_factory;
    dctx.dwrite = dwrite_;
    dctx.round_stroke = round_stroke;
    dctx.icon_cache = icon_cache;
    dctx.card_rect = r;
    dctx.w = w;
    dctx.h = h;
    dctx.is_pill = is_pill;
    dctx.is_dense = is_dense;
    dctx.is_follow_taskbar = (is_follow || is_custom);
    dctx.is_light_card = is_light_card;
    dctx.is_follow_light = (is_follow || is_custom) && is_light_card;
    dctx.hovered = hovered;
    const float ink_t = is_follow ? follow_light_t : (is_light_card ? 1.0f : 0.0f);
    dctx.ink_col = lerp_rgba(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.96f), D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.95f), ink_t);
    dctx.sub_col = lerp_rgba(D2D1::ColorF(0.84f, 0.88f, 0.95f, 0.78f), D2D1::ColorF(0.18f, 0.22f, 0.30f, 0.72f), ink_t);
    dctx.accent_col = accent_col;
    dctx.track_col = lerp_rgba(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.18f), D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.16f), ink_t);
    dctx.text_cache = &text_cache_;

    const bool handled = try_draw_module_batch_1(dctx, item.id, snap)
        || try_draw_module_batch_2(dctx, item.id, snap)
        || try_draw_module_batch_3(dctx, item.id, snap)
        || try_draw_module_batch_4(dctx, item.id, snap, spectrum)
        || try_draw_module_batch_5(dctx, item.id, snap);

    if (!handled) {
        mod_draw_text(dctx, is_pill ? snap.primary_text : snap.compact_text, r, 11.0f, DWRITE_FONT_WEIGHT_BOLD, dctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    // Subtle specular top edge sheen (matches .gili-ios-card inset 0 1px 0 rgba(255,255,255,0.22))
    {
        winrt::com_ptr<ID2D1SolidColorBrush> sheen_br;
        float sheen_a = 0.22f + (0.42f - 0.22f) * ink_t;
        if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, sheen_a), sheen_br.put())) && sheen_br) {
            dc->DrawLine(D2D1::Point2F(r.left + 6.0f, r.top + 0.75f), D2D1::Point2F(r.right - 6.0f, r.top + 0.75f), sheen_br.get(), 1.0f);
        }
    }

    if (pushed_clip) {
        dc->PopLayer();
    }

    // Crisp 1px card border
    {
        winrt::com_ptr<ID2D1SolidColorBrush> bd_br;
        D2D1_COLOR_F bc = hovered
            ? (is_light_card ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.28f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.28f))
            : border_col;
        if (SUCCEEDED(dc->CreateSolidColorBrush(bc, bd_br.put())) && bd_br) {
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.left + 0.5f, r.top + 0.5f, r.right - 0.5f, r.bottom - 0.5f), card_rad, card_rad), bd_br.get(), 1.0f);
        }
    }

    if (dragging) {
        dc->SetTransform(saved_xf);
    }
}

} // namespace gili
