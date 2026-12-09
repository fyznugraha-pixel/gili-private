#pragma once

#include <d2d1_3.h>
#include <dwrite.h>
#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace gili {

class IconCache;

inline float mod_safe_clamp(float v, float lo, float hi, float fallback) {
    if (!std::isfinite(v)) return fallback;
    return std::clamp(v, lo, hi);
}

struct ModuleDrawCtx {
    ID2D1DeviceContext* dc = nullptr;
    ID2D1Factory* factory = nullptr;
    IDWriteFactory* dwrite = nullptr;
    ID2D1StrokeStyle* round_stroke = nullptr;
    IconCache* icon_cache = nullptr;
    D2D1_RECT_F card_rect{};
    float w = 0.0f;
    float h = 0.0f;
    bool is_pill = false;
    bool is_dense = false;
    bool is_follow_taskbar = false;
    bool is_light_card = false;
    bool is_follow_light = false;
    bool hovered = false;
    D2D1_COLOR_F ink_col{};
    D2D1_COLOR_F sub_col{};
    D2D1_COLOR_F accent_col{};
    D2D1_COLOR_F track_col{};
    std::unordered_map<uint64_t, winrt::com_ptr<IDWriteTextFormat>>* text_cache = nullptr;
};

D2D1_COLOR_F mod_rgb(uint32_t hex, float a = 1.0f);
std::wstring mod_utf8_to_wide(const std::string& s);

IDWriteTextFormat* mod_get_text_format(
    ModuleDrawCtx& ctx,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING,
    bool mono = false,
    bool italic_serif = false
);

void mod_draw_text(
    ModuleDrawCtx& ctx,
    const std::string& text,
    const D2D1_RECT_F& rect,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING,
    bool mono = false,
    bool italic_serif = false
);

void draw_ios_calendar_dot_matrix(ModuleDrawCtx& ctx, float x, float y, int active_index, float opacity = 0.85f);
void draw_ios_diagonal_stripes(ModuleDrawCtx& ctx, float angle_deg, float spacing_px, float stripe_w_px, D2D1_COLOR_F color);
void draw_ios_progress_ring(ModuleDrawCtx& ctx, float cx, float cy, float size, float stroke_w, float pct_0_100, D2D1_COLOR_F color, D2D1_COLOR_F track_color);
void draw_ios_liquid_wave(ModuleDrawCtx& ctx, float fill_pct, float opacity = 1.0f);
void draw_ios_radial_glow(ModuleDrawCtx& ctx, float cx, float cy, float radius, D2D1_COLOR_F center_col);
void draw_ios_viewfinder_corners(ModuleDrawCtx& ctx, D2D1_COLOR_F color);
void draw_ios_multi_bar_chart(ModuleDrawCtx& ctx, float x, float y, float height, float bar_w, float gap, const std::vector<std::pair<float, uint32_t>>& bars);
void draw_ios_segmented_storage_ring(ModuleDrawCtx& ctx, float cx, float cy, float size, float used_pct);
void draw_ios_segmented_storage_bar(ModuleDrawCtx& ctx, const D2D1_RECT_F& bar_r, float used_pct);
void draw_ios_area_sparkline(
    ModuleDrawCtx& ctx,
    const std::vector<float>& primary_0_1,
    D2D1_COLOR_F primary_col,
    const std::vector<float>* secondary_0_1 = nullptr,
    D2D1_COLOR_F secondary_col = D2D1::ColorF(0.65f, 0.55f, 0.98f, 0.88f)
);
void draw_ios_soundwave_arcs(ModuleDrawCtx& ctx, float x, float cy, D2D1_COLOR_F color, bool mirrored);
void draw_ios_thermal_arc_gauge(ModuleDrawCtx& ctx, float cx, float base_y, float pct_0_100);
void draw_ios_bottom_progress(ModuleDrawCtx& ctx, float pct_0_100, D2D1_COLOR_F fill_col, D2D1_COLOR_F track_col);

// Crisp Lucide-matched micro glyphs
void draw_ios_checkmark(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color, float stroke_w = 2.2f);
void draw_ios_plus(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color, float stroke_w = 1.7f);
void draw_ios_droplet(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color, float stroke_w = 1.55f);
void draw_ios_file_text(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);
void draw_ios_flame_filled(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);
void draw_ios_play_pause_glyph(ModuleDrawCtx& ctx, float cx, float cy, float size, bool is_playing, D2D1_COLOR_F color);
void draw_ios_camera(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);
void draw_ios_book_open(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);
void draw_ios_folder_down(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);
void draw_ios_zap_filled(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);
void draw_ios_headphones(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);
void draw_ios_moon_filled(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);

} // namespace gili
