#pragma once

#include "standby/standby_types.h"

#include <d2d1_1.h>
#include <dwrite.h>

#include <string>
#include <vector>

namespace gili {

struct StandbyPalette {
    bool night = false;
    D2D1_COLOR_F bg{};
    D2D1_COLOR_F card_bg{};
    D2D1_COLOR_F card_border{};
    D2D1_COLOR_F hud_bg{};
    D2D1_COLOR_F text_primary{};
    D2D1_COLOR_F text_secondary{};
    D2D1_COLOR_F accent{};
    D2D1_COLOR_F muted_chip_bg{};
    D2D1_COLOR_F control_bg{};
    D2D1_COLOR_F amber{};
    D2D1_COLOR_F green{};
    D2D1_COLOR_F blue{};
    D2D1_COLOR_F sky{};
    D2D1_COLOR_F red{};
};

enum class StandbyHitKind {
    None,
    SwitchScreen,
    ToggleNight,
    OpenSettings,
    Dismiss,
    LeftPrev,
    LeftNext,
    LeftSelectDot,
    RightPrev,
    RightNext,
    RightSelectDot,
    ClockCycleStyle,
    ClockOpenMedia,
    PomoToggle,
    PomoReset,
    TodoToggle,
    WaterAdd,
    PrayerToggle,
    MediaPrev,
    MediaPlayPause,
    MediaNext,
    MediaSeekBar,
    MediaSeekLine,
};

struct StandbyHitZone {
    D2D1_RECT_F rect{};
    StandbyHitKind kind = StandbyHitKind::None;
    int index = 0;
    std::string id;
    double value = 0.0;
};

struct StandbyFrameInput {
    float width = 1920.0f;
    float height = 1080.0f;
    float alpha = 1.0f;
    bool deep_eco = false;
    bool screensaver_dim = false;
    bool hud_visible = true;
    float hud_alpha = 1.0f;
    float anim_phase = 0.0f;
    int local_year = 2026;
    int local_month = 12;
    int local_day = 6;
    int local_wday = 0; // 0 = Sun
    int local_hour = 12;
    int local_min = 0;
    int local_sec = 0;
    float hover_x = -1.0f;
    float hover_y = -1.0f;
    float hud_bg_luma = 0.0f;
    float dots_bg_luma = 0.0f;
};

D2D1_COLOR_F parse_standby_hex(const std::string& hex, float alpha = 1.0f);
D2D1_COLOR_F sb_with_alpha(D2D1_COLOR_F c, float alpha);
float sb_color_luma(D2D1_COLOR_F c);
StandbyPalette resolve_standby_palette(const StandbyConfig& cfg, bool night);

std::wstring sb_utf8_to_wide(const std::string& s);
void sb_draw_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& text,
    const wchar_t* family,
    float size_px,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rect,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT halign = DWRITE_TEXT_ALIGNMENT_LEADING,
    DWRITE_PARAGRAPH_ALIGNMENT valign = DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
    bool no_wrap = true,
    bool no_snap = false
);
float sb_measure_text_width(
    IDWriteFactory* dwrite,
    const std::wstring& text,
    const wchar_t* family,
    float size_px,
    DWRITE_FONT_WEIGHT weight
);

void sb_fill_round_rect(ID2D1DeviceContext* dc, const D2D1_RECT_F& r, float radius, D2D1_COLOR_F color);
void sb_stroke_round_rect(ID2D1DeviceContext* dc, const D2D1_RECT_F& r, float radius, D2D1_COLOR_F color, float stroke_w = 1.0f);
void sb_fill_circle(ID2D1DeviceContext* dc, float cx, float cy, float r, D2D1_COLOR_F color);
void sb_stroke_circle(ID2D1DeviceContext* dc, float cx, float cy, float r, D2D1_COLOR_F color, float stroke_w = 1.5f);

enum class StandbyIcon {
    LayoutGrid,
    Clock,
    Music,
    CloudSun,
    Moon,
    Sun,
    Settings,
    CloseX,
    ChevronUp,
    ChevronDown,
    Play,
    Pause,
    SkipBack,
    SkipForward,
    RotateCcw,
    MapPin,
    Droplets,
    Cpu,
    Battery,
    BatteryCharging,
    Check,
    Timer,
};

void sb_draw_icon(ID2D1DeviceContext* dc, StandbyIcon icon, float cx, float cy, float size, D2D1_COLOR_F color, float stroke_w = 1.8f);
ID2D1StrokeStyle* sb_get_round_stroke(ID2D1DeviceContext* dc);
void sb_draw_weather_icon(ID2D1DeviceContext* dc, int wmo_code, bool is_night_hour, float cx, float cy, float size, D2D1_COLOR_F color, bool monochrome = false);
void sb_draw_battery_icon(ID2D1DeviceContext* dc, int percent, bool charging, float cx, float cy, float width, D2D1_COLOR_F tint, bool monochrome = false);
void sb_draw_eq_bars(ID2D1DeviceContext* dc, float x, float cy, float bar_w, float max_h, float phase, bool animate, D2D1_COLOR_F color);

std::string sb_format_date_long(const StandbyFrameInput& in, bool is_id, bool short_month);
std::string sb_format_mmss(int total_sec);
std::string sb_prayer_name(int index, bool is_id);
int sb_find_next_prayer(const StandbyDataState& data, int now_min, int& out_diff_min);
std::string sb_format_countdown(int diff_min, bool is_id);

void sb_release_dc_brush();
void sb_clear_render_caches();

void draw_standby_hud(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const StandbyConfig& cfg,
    const StandbyLaunchContext& ctx,
    const StandbyDataState& data,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    std::vector<StandbyHitZone>& hits
);

} // namespace gili
