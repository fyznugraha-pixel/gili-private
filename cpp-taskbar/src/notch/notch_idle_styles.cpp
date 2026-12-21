#include "notch/notch_idle_styles.h"
#include "notch/notch_geometry.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_idle_item_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace gili {

namespace {

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

D2D1_COLOR_F parse_hex_color(const std::string& hex, float alpha, D2D1_COLOR_F fallback) {
    if (hex.size() < 7 || hex[0] != '#') return fallback;
    unsigned int rgb = 0;
    for (int i = 1; i <= 6; ++i) {
        char c = hex[static_cast<size_t>(i)];
        unsigned int v = 0;
        if (c >= '0' && c <= '9') v = static_cast<unsigned int>(c - '0');
        else if (c >= 'a' && c <= 'f') v = static_cast<unsigned int>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v = static_cast<unsigned int>(c - 'A' + 10);
        else return fallback;
        rgb = (rgb << 4) | v;
    }
    return D2D1::ColorF(
        static_cast<float>((rgb >> 16) & 0xFF) / 255.0f,
        static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
        static_cast<float>(rgb & 0xFF) / 255.0f,
        alpha
    );
}

void add_arc(ID2D1GeometrySink* sink, float ex, float ey, float r, bool clockwise) {
    if (r <= 0.01f) {
        sink->AddLine(D2D1::Point2F(ex, ey));
        return;
    }
    D2D1_ARC_SEGMENT arc{};
    arc.point = D2D1::Point2F(ex, ey);
    arc.size = D2D1::SizeF(r, r);
    arc.rotationAngle = 0.0f;
    arc.sweepDirection = clockwise ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
    arc.arcSize = D2D1_ARC_SIZE_SMALL;
    sink->AddArc(arc);
}

void draw_text_fit(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& text,
    const wchar_t* font_family,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rect,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_CENTER
) {
    draw_notch_text(dc, dwrite, text, font_family, font_size, weight, rect, color, align);
}

void draw_mini_spectrum(
    ID2D1DeviceContext* dc,
    float x,
    float cy,
    const std::array<float, 16>& spectrum,
    D2D1_COLOR_F color
) {
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (FAILED(dc->CreateSolidColorBrush(color, br.put()))) return;
    constexpr int kBars = 4;
    for (int i = 0; i < kBars; ++i) {
        float amp = std::clamp(spectrum[static_cast<size_t>(i * 4)], 0.18f, 1.0f);
        float bh = 4.0f + amp * 10.0f;
        float bx = x + static_cast<float>(i) * 3.8f;
        dc->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(bx, cy - bh * 0.5f, bx + 2.1f, cy + bh * 0.5f), 1.05f, 1.05f),
            br.get()
        );
    }
}

} // namespace

winrt::com_ptr<ID2D1PathGeometry> build_notch_fill_geometry(
    ID2D1Factory* factory,
    float body_x,
    float body_y,
    float body_w,
    float body_h,
    float ear_radius,
    float bottom_radius,
    float top_radius,
    NotchShape shape,
    NotchPosition position,
    float dpr
) {
    if (!factory || body_w <= 0.5f || body_h <= 0.5f) return nullptr;

    NotchSurfaceMetrics m = compute_notch_surface_metrics(
        body_w, body_h, ear_radius, bottom_radius, top_radius, shape, position, dpr
    );

    float w = std::max(0.0f, body_w);
    float h = std::max(0.0f, body_h);
    float re = (shape == NotchShape::Island) ? 0.0f : std::min({ std::max(0.0f, ear_radius), m.re });
    float rb = std::min({ std::max(0.0f, bottom_radius), h * 0.5f, w * 0.5f });
    float rt = (shape == NotchShape::Island) ? std::min({ top_radius >= 0.0f ? top_radius : rb, h * 0.5f, w * 0.5f }) : 0.0f;

    // Origin of the bounding surface box (including ears) in canvas space
    float ox = body_x - m.body_left;
    float oy = body_y - m.body_top;
    float total_w = (shape == NotchShape::Island) ? w : (w + m.body_left + ((position == NotchPosition::Top || position == NotchPosition::Bottom || position == NotchPosition::TopLeft || position == NotchPosition::BottomLeft) ? re : 0.0f));
    float total_h = (shape == NotchShape::Island) ? h : (h + (is_side_center_notch_position(position) ? 2.0f * re : 0.0f));
    float b_left = ox + m.body_left;
    float b_top = oy + m.body_top;
    float b_right = b_left + w;
    float b_bottom = b_top + h;

    winrt::com_ptr<ID2D1PathGeometry> geo;
    if (FAILED(factory->CreatePathGeometry(geo.put()))) return nullptr;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(sink.put()))) return nullptr;

    if (shape == NotchShape::Island) {
        sink->BeginFigure(D2D1::Point2F(b_left + rt, b_top), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(b_right - rt, b_top));
        add_arc(sink.get(), b_right, b_top + rt, rt, true);
        sink->AddLine(D2D1::Point2F(b_right, b_bottom - rb));
        add_arc(sink.get(), b_right - rb, b_bottom, rb, true);
        sink->AddLine(D2D1::Point2F(b_left + rb, b_bottom));
        add_arc(sink.get(), b_left, b_bottom - rb, rb, true);
        sink->AddLine(D2D1::Point2F(b_left, b_top + rt));
        add_arc(sink.get(), b_left + rt, b_top, rt, true);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        return geo;
    }

    if (position == NotchPosition::Left) {
        sink->BeginFigure(D2D1::Point2F(ox, oy), D2D1_FIGURE_BEGIN_FILLED);
        if (re > 0.0f) {
            add_arc(sink.get(), ox + re, b_top, re, false);
        }
        sink->AddLine(D2D1::Point2F(b_right - rb, b_top));
        add_arc(sink.get(), b_right, b_top + rb, rb, true);
        sink->AddLine(D2D1::Point2F(b_right, b_bottom - rb));
        add_arc(sink.get(), b_right - rb, b_bottom, rb, true);
        if (re > 0.0f) {
            sink->AddLine(D2D1::Point2F(ox + re, b_bottom));
            add_arc(sink.get(), ox, oy + total_h, re, false);
        } else {
            sink->AddLine(D2D1::Point2F(ox, b_bottom));
        }
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        return geo;
    }

    if (position == NotchPosition::Right) {
        float rx = ox + w;
        sink->BeginFigure(D2D1::Point2F(rx, oy), D2D1_FIGURE_BEGIN_FILLED);
        if (re > 0.0f) {
            add_arc(sink.get(), rx - re, b_top, re, true);
        }
        sink->AddLine(D2D1::Point2F(ox + rb, b_top));
        add_arc(sink.get(), ox, b_top + rb, rb, false);
        sink->AddLine(D2D1::Point2F(ox, b_bottom - rb));
        add_arc(sink.get(), ox + rb, b_bottom, rb, false);
        if (re > 0.0f) {
            sink->AddLine(D2D1::Point2F(rx - re, b_bottom));
            add_arc(sink.get(), rx, oy + total_h, re, true);
        } else {
            sink->AddLine(D2D1::Point2F(rx, b_bottom));
        }
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        return geo;
    }

    if (position == NotchPosition::TopLeft) {
        sink->BeginFigure(D2D1::Point2F(ox, oy), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(ox + total_w, oy));
        if (re > 0.0f) {
            add_arc(sink.get(), b_right, oy + re, re, false);
        }
        sink->AddLine(D2D1::Point2F(b_right, b_bottom - rb));
        add_arc(sink.get(), b_right - rb, b_bottom, rb, true);
        sink->AddLine(D2D1::Point2F(ox + rb, b_bottom));
        add_arc(sink.get(), ox, b_bottom - rb, rb, true);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        return geo;
    }

    if (position == NotchPosition::TopRight) {
        sink->BeginFigure(D2D1::Point2F(ox, oy), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(ox + total_w, oy));
        sink->AddLine(D2D1::Point2F(ox + total_w, b_bottom - rb));
        add_arc(sink.get(), ox + total_w - rb, b_bottom, rb, true);
        sink->AddLine(D2D1::Point2F(b_left + rb, b_bottom));
        add_arc(sink.get(), b_left, b_bottom - rb, rb, true);
        if (re > 0.0f) {
            sink->AddLine(D2D1::Point2F(b_left, oy + re));
            add_arc(sink.get(), ox, oy, re, false);
        }
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        return geo;
    }

    if (position == NotchPosition::BottomLeft) {
        sink->BeginFigure(D2D1::Point2F(ox, b_bottom), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(ox + total_w, b_bottom));
        if (re > 0.0f) {
            add_arc(sink.get(), b_right, b_bottom - re, re, true);
        }
        sink->AddLine(D2D1::Point2F(b_right, oy + rb));
        add_arc(sink.get(), b_right - rb, oy, rb, false);
        sink->AddLine(D2D1::Point2F(ox + rb, oy));
        add_arc(sink.get(), ox, oy + rb, rb, false);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        return geo;
    }

    if (position == NotchPosition::BottomRight) {
        sink->BeginFigure(D2D1::Point2F(ox, b_bottom), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(ox + total_w, b_bottom));
        sink->AddLine(D2D1::Point2F(ox + total_w, oy + rb));
        add_arc(sink.get(), ox + total_w - rb, oy, rb, false);
        sink->AddLine(D2D1::Point2F(b_left + rb, oy));
        add_arc(sink.get(), b_left, oy + rb, rb, false);
        if (re > 0.0f) {
            sink->AddLine(D2D1::Point2F(b_left, b_bottom - re));
            add_arc(sink.get(), ox, b_bottom, re, true);
        }
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        return geo;
    }

    if (position == NotchPosition::Bottom) {
        sink->BeginFigure(D2D1::Point2F(ox, b_bottom), D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLine(D2D1::Point2F(ox + total_w, b_bottom));
        if (re > 0.0f) {
            add_arc(sink.get(), b_right, b_bottom - re, re, true);
        }
        sink->AddLine(D2D1::Point2F(b_right, oy + rb));
        add_arc(sink.get(), b_right - rb, oy, rb, false);
        sink->AddLine(D2D1::Point2F(b_left + rb, oy));
        add_arc(sink.get(), b_left, oy + rb, rb, false);
        if (re > 0.0f) {
            sink->AddLine(D2D1::Point2F(b_left, b_bottom - re));
            add_arc(sink.get(), ox, b_bottom, re, true);
        }
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        return geo;
    }

    // Default: Top center (2 concave ears)
    sink->BeginFigure(D2D1::Point2F(ox, oy), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLine(D2D1::Point2F(ox + total_w, oy));
    if (re > 0.0f) {
        add_arc(sink.get(), b_right, oy + re, re, false);
    }
    sink->AddLine(D2D1::Point2F(b_right, b_bottom - rb));
    add_arc(sink.get(), b_right - rb, b_bottom, rb, true);
    sink->AddLine(D2D1::Point2F(b_left + rb, b_bottom));
    add_arc(sink.get(), b_left, b_bottom - rb, rb, true);
    if (re > 0.0f) {
        sink->AddLine(D2D1::Point2F(b_left, oy + re));
        add_arc(sink.get(), ox, oy, re, false);
    }
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    return geo;
}

winrt::com_ptr<ID2D1PathGeometry> build_notch_outline_geometry(
    ID2D1Factory* factory,
    float body_x,
    float body_y,
    float body_w,
    float body_h,
    float ear_radius,
    float bottom_radius,
    float top_radius,
    NotchShape shape,
    NotchPosition position,
    float dpr
) {
    // Island uses a closed border; attached Notch uses the same perimeter (clipped cleanly by D2D at bezel).
    return build_notch_fill_geometry(
        factory, body_x, body_y, body_w, body_h,
        ear_radius, bottom_radius, top_radius, shape, position, dpr
    );
}

void draw_notch_surface_backdrop(
    ID2D1DeviceContext* dc,
    ID2D1PathGeometry* fill_geo,
    ID2D1PathGeometry* outline_geo,
    const D2D1_RECT_F& body_rect,
    const NotchConfig& cfg,
    bool is_light,
    bool optical_shader_active,
    float expand_t
) {
    if (!dc || !fill_geo) return;

    float alpha = std::clamp(cfg.opacity, 0.15f, 1.0f);
    if (cfg.surface_mode == NotchSurfaceMode::Solid) {
        alpha = 1.0f;
    } else if (optical_shader_active) {
        // Map Transparency Level slider (85% Clear -> 0% Solid, opacity 0.15 -> 1.00)
        // smoothly across the full crystal-clear -> smoked-glass -> deep-dark range.
        float t = std::clamp((cfg.opacity - 0.15f) / 0.85f, 0.0f, 1.0f);
        float curve = std::pow(t, 1.80f);
        float idle_tint = 0.01f + curve * (is_light ? 0.80f : 0.84f);
        float exp_tint = std::clamp(idle_tint + (is_light ? 0.03f : 0.05f) * (1.0f - curve), 0.01f, 0.88f);
        alpha = idle_tint + (exp_tint - idle_tint) * std::clamp(expand_t, 0.0f, 1.0f);
    }

    D2D1_COLOR_F base_col = is_light
        ? D2D1::ColorF(0.95f, 0.96f, 0.98f, alpha)
        : D2D1::ColorF(0.035f, 0.038f, 0.052f, alpha);
    float idle_weight = 1.0f - std::clamp(expand_t, 0.0f, 1.0f);
    if (cfg.custom_color_enabled && idle_weight > 0.01f) {
        D2D1_COLOR_F custom = parse_hex_color(cfg.custom_color, alpha, base_col);
        base_col.r = base_col.r + (custom.r - base_col.r) * idle_weight;
        base_col.g = base_col.g + (custom.g - base_col.g) * idle_weight;
        base_col.b = base_col.b + (custom.b - base_col.b) * idle_weight;
    }

    if (alpha > 0.005f) {
        winrt::com_ptr<ID2D1SolidColorBrush> fill_br;
        if (SUCCEEDED(dc->CreateSolidColorBrush(base_col, fill_br.put()))) {
            dc->FillGeometry(fill_geo, fill_br.get());
        }
    }

    // 1px optical specular bevel border matching Taskbar Liquid Glass (surface_glass.cpp:233-297)
    if (outline_geo) {
        if (optical_shader_active) {
            const float bw = std::max(1.0f, body_rect.right - body_rect.left);
            const bool anchored_ears = (cfg.shape == NotchShape::Notch && cfg.ears_enabled
                && !is_side_center_notch_position(cfg.position));
            winrt::com_ptr<ID2D1GradientStopCollection> col;
            winrt::com_ptr<ID2D1LinearGradientBrush> bevel;
            if (anchored_ears && bw > 24.0f) {
                // Split iOS corner catchlight hairline: bright near left/right shoulders, whisper-thin in center, 0 on concave ear tips
                float ear_l = std::clamp(4.0f / bw, 0.02f, 0.20f);
                float corner_l = std::clamp(22.0f / bw, ear_l + 0.01f, 0.32f);
                float mid_l = std::clamp(0.30f, corner_l + 0.01f, 0.46f);
                float mid_r = std::clamp(0.70f, 0.54f, 0.88f);
                float corner_r = std::clamp((bw - 22.0f) / bw, mid_r + 0.01f, 0.96f);
                float ear_r = std::clamp((bw - 4.0f) / bw, corner_r + 0.01f, 0.98f);
                D2D1_COLOR_F hl0 = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.0f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.0f);
                D2D1_COLOR_F hl_l = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.18f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.34f);
                D2D1_COLOR_F hl_m = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.04f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.05f);
                D2D1_COLOR_F hl_r = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.14f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.24f);
                D2D1_GRADIENT_STOP s[8] = {
                    { 0.0f, hl0 },
                    { ear_l, hl0 },
                    { corner_l, hl_l },
                    { mid_l, hl_m },
                    { mid_r, hl_m },
                    { corner_r, hl_r },
                    { ear_r, hl0 },
                    { 1.0f, hl0 },
                };
                if (SUCCEEDED(dc->CreateGradientStopCollection(s, 8, col.put())) && col) {
                    dc->CreateLinearGradientBrush(
                        D2D1::LinearGradientBrushProperties(
                            D2D1::Point2F(body_rect.left, body_rect.top),
                            D2D1::Point2F(body_rect.right, body_rect.top)
                        ),
                        col.get(),
                        bevel.put()
                    );
                }
            } else {
                // 135deg liquid bevel gradient for Dynamic Island / non-ear Notch
                if (is_light) {
                    D2D1_GRADIENT_STOP s[4] = {
                        { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.85f) },
                        { 0.35f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.25f) },
                        { 0.70f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.40f) },
                        { 1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.80f) },
                    };
                    dc->CreateGradientStopCollection(s, 4, col.put());
                } else {
                    D2D1_GRADIENT_STOP s[5] = {
                        { 0.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.38f) },
                        { 0.25f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f) },
                        { 0.70f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.08f) },
                        { 0.90f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.18f) },
                        { 1.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.38f) },
                    };
                    dc->CreateGradientStopCollection(s, 5, col.put());
                }
                if (col) {
                    dc->CreateLinearGradientBrush(
                        D2D1::LinearGradientBrushProperties(
                            D2D1::Point2F(body_rect.left, body_rect.top),
                            D2D1::Point2F(body_rect.right, body_rect.bottom)
                        ),
                        col.get(),
                        bevel.put()
                    );
                }
            }
            if (bevel) {
                dc->DrawGeometry(outline_geo, bevel.get(), 1.0f);
            }
        } else {
            D2D1_COLOR_F stroke_col = is_light
                ? D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.14f)
                : D2D1::ColorF(1.0f, 1.0f, 1.0f, cfg.surface_mode == NotchSurfaceMode::Solid ? 0.10f : 0.16f);
            winrt::com_ptr<ID2D1SolidColorBrush> stroke_br;
            if (SUCCEEDED(dc->CreateSolidColorBrush(stroke_col, stroke_br.put()))) {
                dc->DrawGeometry(outline_geo, stroke_br.get(), 1.0f);
            }
        }
    }
}

namespace {

struct ResolvedIdleSlot {
    NotchIdleSlotKind kind = NotchIdleSlotKind::None;
    bool media_spectrum = false;
    bool is_custom = false;
    bool is_compact_badge_pill = false;
    bool dimmed = false;
    int focus_mode = 0;
    int compact_count = 0;
    D2D1_COLOR_F compact_bg = D2D1::ColorF(1, 1, 1, 1);
    D2D1_COLOR_F compact_fg = D2D1::ColorF(0, 0, 0, 1);
    std::wstring text1;
    std::wstring text2;
    D2D1_COLOR_F accent_col = D2D1::ColorF(1, 1, 1, 1);
    float glyph_w = 0.0f;
    float text1_w = 0.0f;
    float actual_text1_w = 0.0f;
    float text2_w = 0.0f;
    float inner_w = 0.0f;
};

ResolvedIdleSlot measure_idle_slot(
    IDWriteFactory* dwrite,
    NotchIdleSlotKind kind,
    bool is_left_slot,
    const NotchConfig& cfg,
    const NotchIdleState& state,
    bool is_light,
    float alpha,
    D2D1_COLOR_F stat_col,
    D2D1_COLOR_F muted,
    bool stable_floor
) {
    ResolvedIdleSlot r{};
    r.kind = kind;
    if (kind == NotchIdleSlotKind::None) return r;

    // Smart slot (1:1 IdleLayoutSetting.tsx): Focus mode -> pending Todo -> stashed Shelf files -> Date
    NotchIdleSlotKind eff_kind = kind;
    if (kind == NotchIdleSlotKind::Smart && state.focus_mode == 0) {
        eff_kind = (state.todo_pending_count > 0) ? NotchIdleSlotKind::Todo
            : (state.shelf_count > 0 ? NotchIdleSlotKind::Shelf : NotchIdleSlotKind::Date);
        r.kind = eff_kind;
    }

    const NotchIdleStyle st = cfg.idle_style;
    const bool is_pixel = (st == NotchIdleStyle::Pixel);
    const bool is_mono = (st == NotchIdleStyle::Swiss || st == NotchIdleStyle::DotMatrix);
    const bool is_wing = (st == NotchIdleStyle::SplitWing);
    const bool is_compact = (st == NotchIdleStyle::CompactBadge);
    const bool hide_pct_sym = (st == NotchIdleStyle::Swiss || is_pixel || st == NotchIdleStyle::DotMatrix);

    const wchar_t* stat_font = is_pixel ? L"Silkscreen" : (is_mono ? L"Consolas" : L"Segoe UI");
    const float stat_size = is_pixel ? 9.0f : 10.5f;
    const float muted_size = is_pixel ? 8.5f : 10.0f;
    const wchar_t* clk_font = is_pixel ? L"Silkscreen" : (is_mono ? L"Consolas" : L"Segoe UI");
    const float clk_size = is_pixel ? 10.5f : (st == NotchIdleStyle::SplitWing ? 12.5f : (st == NotchIdleStyle::Swiss ? 11.5f : 12.0f));
    const DWRITE_FONT_WEIGHT clk_weight = (is_pixel || st == NotchIdleStyle::DotMatrix) ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_SEMI_BOLD;

    auto measure_txt = [&](const std::wstring& txt, const std::wstring& ref, const wchar_t* font, float sz, DWRITE_FONT_WEIGHT wt) -> float {
        float w = measure_dwrite_text_width(dwrite, txt, font, sz, wt);
        if (stable_floor && !ref.empty()) {
            w = std::max(w, measure_dwrite_text_width(dwrite, ref, font, sz, wt));
        }
        return w;
    };

    if (is_left_slot && state.media_playing) {
        r.media_spectrum = true;
        r.inner_w = 20.0f;
        return r;
    }

    switch (eff_kind) {
        case NotchIdleSlotKind::Battery: {
            r.glyph_w = is_compact ? 25.0f
                : (st == NotchIdleStyle::Jewels ? 18.0f
                : (st == NotchIdleStyle::DotMatrix ? 17.0f
                : (is_pixel ? 16.0f : (st == NotchIdleStyle::Swiss ? 15.0f : 17.0f))));
            r.text1 = std::to_wstring(state.battery_percent);
            if (is_compact) {
                r.inner_w = r.glyph_w;
            } else {
                r.actual_text1_w = measure_dwrite_text_width(dwrite, r.text1, stat_font, stat_size, DWRITE_FONT_WEIGHT_SEMI_BOLD);
                r.text1_w = measure_txt(r.text1, L"100", stat_font, stat_size, DWRITE_FONT_WEIGHT_SEMI_BOLD);
                if (!hide_pct_sym) {
                    r.text2_w = measure_dwrite_text_width(dwrite, L"%", stat_font, is_pixel ? 7.5f : 8.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
                }
                r.inner_w = r.glyph_w + 5.0f + r.text1_w + r.text2_w;
            }
            return r;
        }
        case NotchIdleSlotKind::Clock: {
            r.text1 = utf8_to_wide(state.time_text);
            r.text1_w = measure_txt(r.text1, L"00:00", clk_font, clk_size, clk_weight);
            r.inner_w = r.text1_w;
            return r;
        }
        case NotchIdleSlotKind::Date: {
            std::wstring day_label_w = utf8_to_wide(state.date_label);
            if (st == NotchIdleStyle::Swiss || st == NotchIdleStyle::DotMatrix || is_compact) {
                for (wchar_t& ch : day_label_w) {
                    if (ch >= L'a' && ch <= L'z') ch = static_cast<wchar_t>(ch - L'a' + L'A');
                }
            }
            std::wstring day_num_w = utf8_to_wide(state.date_num);
            r.text1 = day_label_w;
            r.text2 = day_num_w;
            r.glyph_w = is_compact ? 19.0f
                : (st == NotchIdleStyle::Swiss ? 2.0f
                : (st == NotchIdleStyle::Jewels ? 15.5f
                : (is_wing ? 15.5f : (is_pixel || st == NotchIdleStyle::DotMatrix ? 13.0f : 15.0f))));
            if (is_compact) {
                r.inner_w = r.glyph_w;
            } else if (st == NotchIdleStyle::Swiss || st == NotchIdleStyle::DotMatrix) {
                r.text1_w = measure_txt(day_label_w, L"RAB", stat_font, 9.5f, DWRITE_FONT_WEIGHT_MEDIUM);
                r.text2_w = measure_txt(day_num_w, L"28", stat_font, stat_size, DWRITE_FONT_WEIGHT_SEMI_BOLD);
                r.inner_w = r.glyph_w + 4.5f + r.text1_w + 3.5f + r.text2_w;
            } else if (is_pixel) {
                r.text1_w = measure_txt(day_num_w, L"28", stat_font, muted_size, DWRITE_FONT_WEIGHT_MEDIUM);
                r.inner_w = r.glyph_w + 5.0f + r.text1_w;
            } else {
                r.text1_w = measure_txt(day_label_w, L"Rab", stat_font, muted_size, DWRITE_FONT_WEIGHT_MEDIUM);
                r.inner_w = r.glyph_w + 5.0f + r.text1_w;
            }
            return r;
        }
        default:
            break;
    }

    r.is_custom = true;
    r.accent_col = stat_col;
    std::wstring ref_txt;
    std::wstring ref_unit;
    const float unit_size = is_pixel ? 7.5f : 8.5f;
    const bool compact_net_unit = (st == NotchIdleStyle::Swiss || is_pixel
        || st == NotchIdleStyle::DotMatrix || is_compact);

    switch (eff_kind) {
        case NotchIdleSlotKind::Cpu:
            r.text1 = std::to_wstring(state.cpu_pct);
            r.text2 = is_compact ? L"" : L"%";
            ref_txt = L"99";
            ref_unit = r.text2;
            r.glyph_w = measure_idle_item_glyph_width(eff_kind, st);
            break;
        case NotchIdleSlotKind::Ram:
            r.text1 = std::to_wstring(state.ram_pct);
            r.text2 = is_compact ? L"" : L"%";
            ref_txt = L"99";
            ref_unit = r.text2;
            r.glyph_w = measure_idle_item_glyph_width(eff_kind, st);
            break;
        case NotchIdleSlotKind::NetSpeed: {
            const float mbps = std::max(0.0f, state.net_mbps);
            const float bytes_per_sec = (mbps * 1000000.0f) / 8.0f;
            char vbuf[16]{};
            if (bytes_per_sec >= 1024.0f * 1024.0f * 100.0f) {
                std::snprintf(vbuf, sizeof(vbuf), "%d", static_cast<int>(std::round(bytes_per_sec / (1024.0f * 1024.0f))));
                r.text1 = utf8_to_wide(vbuf);
                r.text2 = compact_net_unit ? L"M" : L"MB/s";
            } else if (bytes_per_sec >= 1024.0f * 1024.0f) {
                std::snprintf(vbuf, sizeof(vbuf), "%.1f", bytes_per_sec / (1024.0f * 1024.0f));
                r.text1 = utf8_to_wide(vbuf);
                r.text2 = compact_net_unit ? L"M" : L"MB/s";
            } else if (bytes_per_sec >= 1024.0f) {
                std::snprintf(vbuf, sizeof(vbuf), "%d", static_cast<int>(std::round(bytes_per_sec / 1024.0f)));
                r.text1 = utf8_to_wide(vbuf);
                r.text2 = compact_net_unit ? L"K" : L"KB/s";
            } else {
                r.text1 = L"0";
                r.text2 = compact_net_unit ? L"K" : L"KB/s";
            }
            ref_txt = L"999";
            ref_unit = compact_net_unit ? L"M" : L"MB/s";
            r.glyph_w = measure_idle_item_glyph_width(eff_kind, st);
            break;
        }
        case NotchIdleSlotKind::Smart:
            // Only reached while a focus mode (DND / Gaming / Sleep) is active
            r.focus_mode = state.focus_mode;
            r.text1 = state.focus_mode == 1 ? L"DND" : (state.focus_mode == 2 ? L"Game" : L"Sleep");
            ref_txt = r.text1;
            r.glyph_w = measure_idle_focus_glyph_width(st);
            break;
        case NotchIdleSlotKind::Ping:
            if (state.ping_ms > 0) {
                r.text1 = std::to_wstring(state.ping_ms);
                r.text2 = L"ms";
                ref_txt = L"999";
                ref_unit = L"ms";
            } else {
                r.text1 = L"Off";
                ref_txt = L"999";
                ref_unit = L"ms";
            }
            r.glyph_w = measure_idle_item_glyph_width(eff_kind, st);
            break;
        case NotchIdleSlotKind::Weather:
            r.text1 = utf8_to_wide(state.weather_temp.empty() ? "28\xC2\xB0" : state.weather_temp);
            ref_txt = L"28\u00B0";
            r.glyph_w = measure_idle_item_glyph_width(eff_kind, st);
            break;
        case NotchIdleSlotKind::Todo:
            r.dimmed = (state.todo_pending_count <= 0);
            if (is_compact && state.todo_pending_count > 0) {
                r.is_compact_badge_pill = true;
                r.compact_count = state.todo_pending_count;
                r.compact_bg = D2D1::ColorF(0.984f, 0.749f, 0.141f, 1.0f);
                r.compact_fg = D2D1::ColorF(0.035f, 0.039f, 0.055f, 1.0f);
                r.glyph_w = measure_idle_item_glyph_width(eff_kind, st, state.todo_pending_count);
                r.inner_w = r.glyph_w;
                return r;
            }
            r.text1 = state.todo_pending_count > 0 ? std::to_wstring(state.todo_pending_count) : L"";
            ref_txt = state.todo_pending_count > 0 ? L"9" : L"";
            r.glyph_w = measure_idle_item_glyph_width(eff_kind, st, state.todo_pending_count);
            break;
        case NotchIdleSlotKind::Prayer:
            r.text1 = utf8_to_wide(state.prayer_next_label.empty() ? "Ashar" : state.prayer_next_label);
            ref_txt = r.text1;
            r.glyph_w = measure_idle_item_glyph_width(eff_kind, st);
            break;
        case NotchIdleSlotKind::Fps:
            r.text1 = std::to_wstring(state.fps_val > 0 ? state.fps_val : 60);
            r.text2 = L"FPS";
            ref_txt = L"144";
            ref_unit = L"FPS";
            r.glyph_w = 0.0f;
            break;
        case NotchIdleSlotKind::Notifications:
            r.dimmed = (state.unread_notif_count <= 0);
            if (is_compact && state.unread_notif_count > 0) {
                r.is_compact_badge_pill = true;
                r.compact_count = state.unread_notif_count;
                r.compact_bg = is_light
                    ? D2D1::ColorF(0.388f, 0.400f, 0.945f, 1.0f)
                    : D2D1::ColorF(0.506f, 0.549f, 0.973f, 1.0f);
                r.compact_fg = D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f);
                r.glyph_w = measure_idle_item_glyph_width(eff_kind, st, state.unread_notif_count);
                r.inner_w = r.glyph_w;
                return r;
            }
            r.text1 = state.unread_notif_count > 0 ? std::to_wstring(state.unread_notif_count) : L"";
            ref_txt = state.unread_notif_count > 0 ? L"9" : L"";
            r.glyph_w = measure_idle_item_glyph_width(eff_kind, st, state.unread_notif_count);
            break;
        case NotchIdleSlotKind::Shelf:
            r.dimmed = (state.shelf_count <= 0);
            if (is_compact && state.shelf_count > 0) {
                r.is_compact_badge_pill = true;
                r.compact_count = state.shelf_count;
                r.compact_bg = D2D1::ColorF(0.220f, 0.741f, 0.973f, 1.0f);
                r.compact_fg = D2D1::ColorF(0.035f, 0.039f, 0.055f, 1.0f);
                r.glyph_w = measure_idle_item_glyph_width(eff_kind, st, state.shelf_count);
                r.inner_w = r.glyph_w;
                return r;
            }
            r.text1 = state.shelf_count > 0 ? std::to_wstring(state.shelf_count) : L"";
            ref_txt = state.shelf_count > 0 ? L"9" : L"";
            r.glyph_w = measure_idle_item_glyph_width(eff_kind, st, state.shelf_count);
            break;
        default:
            r.is_custom = false;
            return r;
    }

    (void)alpha;
    (void)muted;
    r.actual_text1_w = r.text1.empty() ? 0.0f : measure_dwrite_text_width(dwrite, r.text1, stat_font, stat_size, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    r.text1_w = r.text1.empty() ? 0.0f : measure_txt(r.text1, ref_txt, stat_font, stat_size, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    r.text2_w = r.text2.empty() ? 0.0f : measure_txt(r.text2, ref_unit, stat_font, unit_size, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    const float icon_gap = (r.glyph_w > 0.0f && r.text1_w > 0.0f) ? 4.5f : 0.0f;
    const float unit_gap = (r.text1_w > 0.0f && r.text2_w > 0.0f)
        ? ((eff_kind == NotchIdleSlotKind::Fps || (eff_kind == NotchIdleSlotKind::NetSpeed && !compact_net_unit)) ? 2.0f : 1.0f)
        : 0.0f;
    r.inner_w = r.glyph_w + icon_gap + r.text1_w + unit_gap + r.text2_w;
    return r;
}

} // namespace

void compute_notch_idle_dimensions_measured(
    IDWriteFactory* dwrite,
    const NotchConfig& cfg,
    const NotchIdleState& state,
    float& out_w,
    float& out_h,
    float& out_rb,
    float& out_re
) {
    if (!dwrite) {
        compute_notch_idle_dimensions(cfg, state, out_w, out_h, out_rb, out_re);
        return;
    }

    const NotchIdleSpacing sp = compute_notch_idle_spacing(cfg);
    const NotchIdleSlotKind kinds[3] = { cfg.left_slot, cfg.center_slot, cfg.right_slot };
    const D2D1_COLOR_F white = D2D1::ColorF(1, 1, 1, 1);

    int active_count = 0;
    for (int i = 0; i < 3; ++i) {
        if (kinds[i] != NotchIdleSlotKind::None) ++active_count;
    }

    float content_w = 0.0f;
    int drawn = 0;
    for (int i = 0; i < 3; ++i) {
        ResolvedIdleSlot slot = measure_idle_slot(dwrite, kinds[i], i == 0, cfg, state, false, 1.0f, white, white, true);
        if (slot.inner_w <= 0.0f) continue;
        float sw = slot.inner_w;
        if (cfg.idle_style == NotchIdleStyle::SplitWing && active_count > 1 && i != 1) {
            sw += sp.wing_pad_x * 2.0f;
        }
        if (drawn > 0) content_w += sp.slot_gap;
        content_w += sw;
        ++drawn;
    }

    if (state.pomodoro_active) content_w += 22.0f;
    if (state.ai_thinking) content_w += (drawn > 0 ? 20.0f : 14.0f);

    float total_w = sp.side_pad * 2.0f + content_w;
    out_w = std::round(std::max(sp.min_width, total_w));
    out_h = std::round(sp.height);

    float scale = (cfg.idle_size_preset == NotchSizePreset::Compact) ? 0.88f
        : (cfg.idle_size_preset == NotchSizePreset::Large ? 1.08f : 1.0f);
    if (cfg.shape == NotchShape::Island) {
        out_rb = out_h * 0.5f;
        out_re = 0.0f;
    } else {
        out_rb = std::round(13.0f * scale);
        out_re = cfg.ears_enabled ? std::round(12.0f * scale) : 0.0f;
    }
}

void draw_notch_idle_content(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchConfig& cfg,
    const NotchIdleState& state,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    float h = body_rect.bottom - body_rect.top;
    float cy = body_rect.top + h * 0.5f;

    D2D1_COLOR_F fg = is_light
        ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha)
        : D2D1::ColorF(0.98f, 0.98f, 1.0f, alpha);
    if (cfg.custom_text_color_enabled) {
        fg = parse_hex_color(cfg.custom_text_color, alpha, fg);
    }
    D2D1_COLOR_F muted = is_light
        ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.55f * alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.55f * alpha);

    const NotchIdleStyle st = cfg.idle_style;
    const bool is_pixel = (st == NotchIdleStyle::Pixel);
    const bool is_mono = (st == NotchIdleStyle::Swiss || st == NotchIdleStyle::DotMatrix);
    const bool is_wing = (st == NotchIdleStyle::SplitWing);
    const bool is_compact = (st == NotchIdleStyle::CompactBadge);
    const bool hide_pct_sym = (st == NotchIdleStyle::Swiss || is_pixel || st == NotchIdleStyle::DotMatrix);

    const wchar_t* stat_font = is_pixel ? L"Silkscreen" : (is_mono ? L"Consolas" : L"Segoe UI");
    const float stat_size = is_pixel ? 9.0f : 10.5f;
    const float muted_size = is_pixel ? 8.5f : 10.0f;
    D2D1_COLOR_F stat_col = (is_pixel && !is_light && !cfg.custom_text_color_enabled)
        ? D2D1::ColorF(1.0f, 0.96f, 0.84f, alpha) : fg;

    D2D1_COLOR_F bat_col = state.battery_charging
        ? (is_light ? D2D1::ColorF(0.02f, 0.59f, 0.41f, alpha) : D2D1::ColorF(0.20f, 0.83f, 0.60f, alpha))
        : (state.battery_percent <= 20
            ? (is_light ? D2D1::ColorF(0.86f, 0.15f, 0.15f, alpha) : D2D1::ColorF(0.97f, 0.44f, 0.44f, alpha))
            : stat_col);

    const NotchIdleSpacing sp = compute_notch_idle_spacing(cfg);
    const NotchIdleSlotKind kinds[3] = { cfg.left_slot, cfg.center_slot, cfg.right_slot };

    ResolvedIdleSlot slots[3]{};
    int active_count = 0;
    for (int i = 0; i < 3; ++i) {
        // Stable floor keeps neighboring slots (clock, date, battery) from shifting left/right as live digits fluctuate
        slots[i] = measure_idle_slot(dwrite, kinds[i], i == 0, cfg, state, is_light, alpha, stat_col, muted, true);
        if (slots[i].inner_w > 0.0f) ++active_count;
    }

    float slot_widths[3]{};
    float wing_pads[3]{};
    float sum_slot_w = 0.0f;
    for (int i = 0; i < 3; ++i) {
        if (slots[i].inner_w <= 0.0f) continue;
        wing_pads[i] = (is_wing && active_count > 1 && i != 1) ? sp.wing_pad_x : 0.0f;
        slot_widths[i] = slots[i].inner_w + wing_pads[i] * 2.0f;
        sum_slot_w += slot_widths[i];
    }

    float slot_gap = sp.slot_gap;
    const float body_w = body_rect.right - body_rect.left;
    const float safe_avail = std::max(24.0f, body_w - 16.0f);
    if (active_count > 1 && sum_slot_w + slot_gap * static_cast<float>(active_count - 1) > safe_avail) {
        slot_gap = std::clamp((safe_avail - sum_slot_w) / static_cast<float>(active_count - 1), 4.0f, sp.slot_gap);
    }

    float ai_extra_w = state.ai_thinking ? (active_count > 0 ? 20.0f : 14.0f) : 0.0f;
    float total_content_w = sum_slot_w + (active_count > 1 ? slot_gap * static_cast<float>(active_count - 1) : 0.0f) + ai_extra_w;
    float cur_x = std::round(body_rect.left + (body_w - total_content_w) * 0.5f);

    auto draw_wing_capsule = [&](float sx, float sw) {
        if (sw <= 0.0f) return;
        float cap_h = std::min(h - 6.0f, 22.0f);
        D2D1_ROUNDED_RECT cap{ D2D1::RectF(sx, cy - cap_h * 0.5f, sx + sw, cy + cap_h * 0.5f), cap_h * 0.5f, cap_h * 0.5f };
        winrt::com_ptr<ID2D1SolidColorBrush> bg, brd;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.055f * alpha) : D2D1::ColorF(1, 1, 1, 0.075f * alpha), bg.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.07f * alpha) : D2D1::ColorF(1, 1, 1, 0.065f * alpha), brd.put());
        if (bg) dc->FillRoundedRectangle(cap, bg.get());
        if (brd) dc->DrawRoundedRectangle(cap, brd.get(), 1.0f);
    };

    int drawn = 0;
    for (int i = 0; i < 3; ++i) {
        const auto& sl = slots[i];
        if (slot_widths[i] <= 0.0f) continue;
        if (drawn > 0) cur_x += slot_gap;

        if (wing_pads[i] > 0.0f) {
            draw_wing_capsule(cur_x, slot_widths[i]);
        }
        const float x = cur_x + wing_pads[i];

        if (sl.media_spectrum) {
            D2D1_COLOR_F spec_col = (st == NotchIdleStyle::DotMatrix)
                ? D2D1::ColorF(0.95f, 0.22f, 0.22f, alpha)
                : D2D1::ColorF(0.20f, 0.83f, 0.60f, alpha);
            draw_mini_spectrum(dc, x, cy, state.spectrum, spec_col);
        } else if (sl.is_custom) {
            const float slot_alpha = sl.dimmed ? (alpha * 0.45f) : alpha;
            if (sl.is_compact_badge_pill) {
                draw_idle_compact_count_badge(dc, dwrite, x, cy, sl.compact_count, sl.compact_bg, sl.compact_fg, slot_alpha);
            } else {
                D2D1_COLOR_F glyph_fg = (i == 1) ? fg : stat_col;
                if (!cfg.custom_text_color_enabled && (sl.kind == NotchIdleSlotKind::Cpu || sl.kind == NotchIdleSlotKind::Ram)) {
                    const int pct = (sl.kind == NotchIdleSlotKind::Cpu) ? state.cpu_pct : state.ram_pct;
                    const int crit_thr = (sl.kind == NotchIdleSlotKind::Cpu) ? 90 : 88;
                    if (pct >= crit_thr) {
                        glyph_fg = is_light ? D2D1::ColorF(0.863f, 0.149f, 0.149f, alpha) : D2D1::ColorF(0.973f, 0.443f, 0.443f, alpha);
                    } else if (pct >= 75) {
                        glyph_fg = is_light ? D2D1::ColorF(0.851f, 0.467f, 0.024f, alpha) : D2D1::ColorF(0.984f, 0.749f, 0.141f, alpha);
                    }
                }
                if (sl.dimmed) glyph_fg.a *= 0.45f;
                float gw = 0.0f;
                if (sl.glyph_w > 0.0f && sl.kind == NotchIdleSlotKind::Smart) {
                    gw = draw_idle_focus_glyph(dc, x, cy, st, sl.focus_mode, is_light, slot_alpha);
                } else if (sl.glyph_w > 0.0f) {
                    gw = draw_idle_item_glyph(
                        dc, dwrite, x, cy, sl.kind, st, state,
                        glyph_fg, cfg.custom_text_color_enabled, is_light, slot_alpha
                    );
                }
                const float icon_gap = (gw > 0.0f && sl.text1_w > 0.0f) ? 4.5f : 0.0f;
                const float tight_t1_w = sl.actual_text1_w > 0.0f ? sl.actual_text1_w : sl.text1_w;
                const float tx = x + gw + icon_gap;
                if (!sl.text1.empty()) {
                    draw_notch_text(
                        dc, dwrite, sl.text1, stat_font, stat_size, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                        D2D1::RectF(tx, body_rect.top, tx + sl.text1_w + 2.0f, body_rect.bottom),
                        glyph_fg, DWRITE_TEXT_ALIGNMENT_LEADING
                    );
                }
                if (!sl.text2.empty()) {
                    const bool compact_net_unit = (st == NotchIdleStyle::Swiss || is_pixel
                        || st == NotchIdleStyle::DotMatrix || is_compact);
                    const float unit_gap = (sl.kind == NotchIdleSlotKind::Fps
                        || (sl.kind == NotchIdleSlotKind::NetSpeed && !compact_net_unit)) ? 2.0f : 1.0f;
                    D2D1_COLOR_F unit_col = glyph_fg;
                    unit_col.a *= 0.65f;
                    const float ux = tx + tight_t1_w + unit_gap;
                    draw_notch_text(
                        dc, dwrite, sl.text2, stat_font, is_pixel ? 7.5f : 8.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                        D2D1::RectF(ux, body_rect.top + 0.5f, ux + sl.text2_w + 2.0f, body_rect.bottom),
                        unit_col, DWRITE_TEXT_ALIGNMENT_LEADING
                    );
                }
            }
        } else if (sl.kind == NotchIdleSlotKind::Battery) {
            float gw = draw_idle_battery_glyph(dc, dwrite, x, cy, st, state.battery_percent, state.battery_charging, is_light, alpha);
            if (!is_compact) {
                float tx = x + gw + 5.0f;
                float tight_t1_w = sl.actual_text1_w > 0.0f ? sl.actual_text1_w : sl.text1_w;
                draw_notch_text(
                    dc, dwrite, sl.text1, stat_font, stat_size, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(tx, body_rect.top, tx + sl.text1_w + 1.0f, body_rect.bottom),
                    bat_col, DWRITE_TEXT_ALIGNMENT_LEADING
                );
                if (!hide_pct_sym) {
                    D2D1_COLOR_F sym_col = bat_col;
                    sym_col.a *= 0.72f;
                    draw_notch_text(
                        dc, dwrite, L"%", stat_font, is_pixel ? 7.5f : 8.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                        D2D1::RectF(tx + tight_t1_w + 0.5f, body_rect.top + 0.5f, tx + tight_t1_w + sl.text2_w + 2.0f, body_rect.bottom),
                        sym_col, DWRITE_TEXT_ALIGNMENT_LEADING
                    );
                }
            }
        } else if (sl.kind == NotchIdleSlotKind::Clock) {
            draw_idle_clock_text(dc, dwrite, x, body_rect.top, body_rect.bottom, st, sl.text1, fg, is_light, alpha);
        } else if (sl.kind == NotchIdleSlotKind::Date) {
            float rw = draw_idle_calendar_glyph(dc, dwrite, x, cy, st, sl.text1, sl.text2, is_light, alpha);
            if (st == NotchIdleStyle::Swiss || st == NotchIdleStyle::DotMatrix) {
                float tx1 = x + rw + 4.5f;
                draw_notch_text(
                    dc, dwrite, sl.text1, stat_font, 9.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                    D2D1::RectF(tx1, body_rect.top, tx1 + sl.text1_w + 1.0f, body_rect.bottom),
                    muted, DWRITE_TEXT_ALIGNMENT_LEADING
                );
                float tx2 = tx1 + sl.text1_w + 3.5f;
                draw_notch_text(
                    dc, dwrite, sl.text2, stat_font, stat_size, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(tx2, body_rect.top, tx2 + sl.text2_w + 1.0f, body_rect.bottom),
                    stat_col, DWRITE_TEXT_ALIGNMENT_LEADING
                );
            } else if (is_pixel) {
                float tx1 = x + rw + 5.0f;
                draw_notch_text(
                    dc, dwrite, sl.text2, stat_font, muted_size, DWRITE_FONT_WEIGHT_MEDIUM,
                    D2D1::RectF(tx1, body_rect.top, tx1 + sl.text1_w + 1.0f, body_rect.bottom),
                    muted, DWRITE_TEXT_ALIGNMENT_LEADING
                );
            } else if (!is_compact) {
                float tx1 = x + rw + 5.0f;
                draw_notch_text(
                    dc, dwrite, sl.text1, stat_font, muted_size, DWRITE_FONT_WEIGHT_MEDIUM,
                    D2D1::RectF(tx1, body_rect.top, tx1 + sl.text1_w + 1.0f, body_rect.bottom),
                    muted, DWRITE_TEXT_ALIGNMENT_LEADING
                );
            }
        }

        cur_x += slot_widths[i];
        ++drawn;
    }

    if (state.ai_thinking) {
        float spin_cx = (drawn > 0) ? (cur_x + 13.0f) : (body_rect.left + body_w * 0.5f);
        draw_idle_ai_thinking_spinner(dc, spin_cx, cy, state.ai_thinking_phase, is_light, alpha);
    }
}

void draw_notch_hud_content(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchHudState& hud,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || hud.kind == NotchHudKind::None || alpha <= 0.02f) return;

    float cy = (body_rect.top + body_rect.bottom) * 0.5f;
    D2D1_COLOR_F fg = is_light
        ? D2D1::ColorF(0.08f, 0.09f, 0.12f, alpha)
        : D2D1::ColorF(0.98f, 0.98f, 1.0f, alpha);
    D2D1_COLOR_F accent = (hud.kind == NotchHudKind::Brightness)
        ? D2D1::ColorF(0.98f, 0.78f, 0.22f, alpha)
        : (hud.muted ? D2D1::ColorF(0.94f, 0.30f, 0.30f, alpha)
                     : D2D1::ColorF(0.18f, 0.62f, 1.0f, alpha));

    std::wstring label_w = utf8_to_wide(hud.label);
    std::wstring pct_w = hud.muted ? L"MUTE" : (std::to_wstring(std::clamp(hud.level, 0, 100)) + L"%");

    draw_text_fit(
        dc, dwrite, label_w, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(body_rect.left + 14.0f, body_rect.top, body_rect.left + 84.0f, body_rect.bottom),
        fg, DWRITE_TEXT_ALIGNMENT_LEADING
    );

    float bar_l = body_rect.left + 84.0f;
    float bar_r = body_rect.right - 46.0f;
    float bar_h = 5.0f;
    if (bar_r > bar_l + 24.0f) {
        winrt::com_ptr<ID2D1SolidColorBrush> track_br;
        winrt::com_ptr<ID2D1SolidColorBrush> fill_br;
        D2D1_COLOR_F track_col = is_light
            ? D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.14f * alpha)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.18f * alpha);
        if (SUCCEEDED(dc->CreateSolidColorBrush(track_col, track_br.put())) &&
            SUCCEEDED(dc->CreateSolidColorBrush(accent, fill_br.put()))) {
            dc->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(bar_l, cy - bar_h * 0.5f, bar_r, cy + bar_h * 0.5f), 2.5f, 2.5f),
                track_br.get()
            );
            float fill_w = (bar_r - bar_l) * std::clamp(hud.display_level / 100.0f, 0.0f, 1.0f);
            if (fill_w > 1.0f) {
                dc->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(bar_l, cy - bar_h * 0.5f, bar_l + fill_w, cy + bar_h * 0.5f), 2.5f, 2.5f),
                    fill_br.get()
                );
            }
        }
    }

    draw_text_fit(
        dc, dwrite, pct_w, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(body_rect.right - 44.0f, body_rect.top, body_rect.right - 12.0f, body_rect.bottom),
        fg, DWRITE_TEXT_ALIGNMENT_TRAILING
    );
}

void draw_notch_expanded_shell_skeleton(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchConfig& cfg,
    const NotchIdleState& state,
    bool is_light,
    float expand_t,
    bool demo_mode,
    int hovered_action_idx
) {
    if (!dc || !dwrite || expand_t <= 0.08f) return;

    float a = std::clamp((expand_t - 0.12f) / 0.88f, 0.0f, 1.0f);
    D2D1_COLOR_F fg = is_light
        ? D2D1::ColorF(0.08f, 0.09f, 0.12f, a)
        : D2D1::ColorF(0.96f, 0.97f, 1.0f, a);
    D2D1_COLOR_F sub = is_light
        ? D2D1::ColorF(0.32f, 0.35f, 0.42f, 0.85f * a)
        : D2D1::ColorF(0.68f, 0.72f, 0.80f, 0.88f * a);

    // Top tab header bar (Milestone 1 shell preview; individual tabs will be implemented 1-by-1)
    float pad = 16.0f;
    float header_y = body_rect.top + 12.0f;
    const wchar_t* tabs[4] = { L"Media", L"Control", L"System", L"Shelf" };
    float tab_x = body_rect.left + pad;
    for (int i = 0; i < 4; ++i) {
        D2D1_RECT_F pill = D2D1::RectF(tab_x, header_y, tab_x + 70.0f, header_y + 24.0f);
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        D2D1_COLOR_F pill_col = (i == 0)
            ? D2D1::ColorF(0.10f, 0.52f, 1.0f, 0.26f * a)
            : (is_light ? D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.06f * a)
                        : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.07f * a));
        if (SUCCEEDED(dc->CreateSolidColorBrush(pill_col, br.put()))) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(pill, 12.0f, 12.0f), br.get());
        }
        draw_text_fit(dc, dwrite, tabs[i], L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, pill, fg);
        tab_x += 76.0f;
    }

    // Status line on the right of the header
    std::wstring clock_w = utf8_to_wide(state.time_text);
    draw_text_fit(
        dc, dwrite, clock_w, L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(body_rect.right - 96.0f, header_y, body_rect.right - pad, header_y + 24.0f),
        sub, DWRITE_TEXT_ALIGNMENT_TRAILING
    );

    // Subtle divider
    winrt::com_ptr<ID2D1SolidColorBrush> div_br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(
            is_light ? D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.09f * a) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.10f * a),
            div_br.put()))) {
        dc->DrawLine(
            D2D1::Point2F(body_rect.left + pad, header_y + 32.0f),
            D2D1::Point2F(body_rect.right - pad, header_y + 32.0f),
            div_br.get(), 1.0f
        );
    }

    // Center info card showing live native geometry / style status
    std::wstring title = L"Gili Native Notch Shell (Milestone 1)";
    std::string meta_ascii = std::string("Style: ") + notch_idle_style_label(cfg.idle_style)
        + "  |  Pos: " + notch_position_name(cfg.position)
        + "  |  Shape: " + (cfg.shape == NotchShape::Island ? "Island" : "Notch");
    std::wstring meta_w = utf8_to_wide(meta_ascii);

    draw_text_fit(
        dc, dwrite, title, L"Segoe UI", 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(body_rect.left + pad, header_y + 44.0f, body_rect.right - pad, header_y + 68.0f),
        fg, DWRITE_TEXT_ALIGNMENT_LEADING
    );
    draw_text_fit(
        dc, dwrite, meta_w, L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(body_rect.left + pad, header_y + 70.0f, body_rect.right - pad, header_y + 92.0f),
        sub, DWRITE_TEXT_ALIGNMENT_LEADING
    );

    if (demo_mode) {
        const wchar_t* btns[4] = { L"Next Style (S)", L"Next Pos (P)", L"Notch/Island (I)", L"Test HUD (H)" };
        float bx = body_rect.left + pad;
        float by = body_rect.bottom - 44.0f;
        float bw = (body_rect.right - body_rect.left - pad * 2.0f - 24.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            D2D1_RECT_F rc = D2D1::RectF(bx, by, bx + bw, by + 28.0f);
            bool hov = (hovered_action_idx == i);
            winrt::com_ptr<ID2D1SolidColorBrush> br;
            D2D1_COLOR_F col = hov
                ? D2D1::ColorF(0.10f, 0.52f, 1.0f, 0.42f * a)
                : (is_light ? D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.08f * a)
                            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.11f * a));
            if (SUCCEEDED(dc->CreateSolidColorBrush(col, br.put()))) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), br.get());
            }
            draw_text_fit(dc, dwrite, btns[i], L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, rc, fg);
            bx += bw + 8.0f;
        }
    }
}

} // namespace gili
