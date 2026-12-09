#pragma once

#include "flyouts/flyout_types.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <winrt/base.h>

#include <cstdint>
#include <string>
#include <unordered_map>

namespace gili {

class IconCache;

struct FlyoutDrawCtx {
    ID2D1DeviceContext* dc = nullptr;
    ID2D1Factory* factory = nullptr;
    IDWriteFactory* dwrite = nullptr;
    ID2D1StrokeStyle* round_stroke = nullptr;
    IconCache* icon_cache = nullptr;
    FlyoutPalette pal{};
    float width = 0.0f;
    float height = 0.0f;
    float scroll_y = 0.0f;
    std::string hovered_id;
    std::string pressed_id;
    std::unordered_map<uint64_t, winrt::com_ptr<IDWriteTextFormat>>* text_cache = nullptr;
};

FlyoutPalette build_flyout_palette(const NavbarConfig& cfg, const GlassSurfacePalette& glass_pal);
D2D1_COLOR_F flyout_rgb(uint32_t hex, float a = 1.0f);

void flyout_draw_shell_surface(
    ID2D1DeviceContext* dc,
    ID2D1Factory* factory,
    float w,
    float h,
    float corner_rad,
    const NavbarConfig& cfg,
    const GlassSurfacePalette& glass_pal,
    const FlyoutPalette& fpal
);

void flyout_draw_text(
    FlyoutDrawCtx& ctx,
    const std::string& text,
    const D2D1_RECT_F& rect,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING
);
void flyout_draw_multiline_text(
    FlyoutDrawCtx& ctx,
    const std::string& text,
    const D2D1_RECT_F& rect,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING
);

void flyout_draw_card(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, float rad);
void flyout_draw_chip(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, float rad, bool hovered, bool pressed);
void flyout_draw_row_bg(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, float rad, bool selected, bool hovered);
void flyout_draw_separator(FlyoutDrawCtx& ctx, float x0, float x1, float y);
void flyout_draw_radio(FlyoutDrawCtx& ctx, float cx, float cy, bool selected);
void flyout_draw_pill_slider(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, float rad, float ratio_0_1);
void flyout_draw_toggle_switch(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, bool active);

// Crisp vector icons matching Lucide glyphs in TaskbarFlyout views
void flyout_draw_chevron_left(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_chevron_right(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_chevron_up(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_refresh_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_settings_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_external_link_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_close_x(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col, float sw = 1.8f);
void flyout_draw_speaker_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, int level, D2D1_COLOR_F col); // 0=mute,1=low,2=high
void flyout_draw_mic_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, bool muted, D2D1_COLOR_F col);
void flyout_draw_device_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, const std::string& device_type, D2D1_COLOR_F col);
void flyout_draw_wifi_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col, bool slashed = false);
void flyout_draw_sun_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_moon_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_plane_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_leaf_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_accessibility_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_sliders_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_pencil_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_bell_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, bool muted, D2D1_COLOR_F col);
void flyout_draw_trash_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_plus_minus(FlyoutDrawCtx& ctx, float cx, float cy, float sz, bool is_plus, D2D1_COLOR_F col);
void flyout_draw_battery_glyph(FlyoutDrawCtx& ctx, float x, float cy, int pct, bool charging, D2D1_COLOR_F col);
void flyout_draw_chevron_down(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_tile_bg(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, float rad, bool active, bool hovered);

// Start & Search primitives and icons
void flyout_draw_search_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_user_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_power_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_lock_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_rotate_ccw_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_file_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, const std::string& kind, D2D1_COLOR_F col);
void flyout_draw_clock_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_globe_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_shield_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_copy_icon(FlyoutDrawCtx& ctx, float cx, float cy, float sz, D2D1_COLOR_F col);
void flyout_draw_app_badge(FlyoutDrawCtx& ctx, const D2D1_RECT_F& r, const std::string& name, float rad = 8.0f);
void flyout_draw_real_app_icon(
    FlyoutDrawCtx& ctx,
    const D2D1_RECT_F& r,
    const std::string& cache_key,
    const std::string& icon_data_url,
    const std::string& path_or_aumid,
    int64_t hwnd,
    const std::string& fallback_name,
    float rad = 8.0f,
    float opacity = 1.0f
);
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
);

} // namespace gili
