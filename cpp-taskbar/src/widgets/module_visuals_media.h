#pragma once

#include "widgets/module_visuals.h"

#include <cstdint>
#include <vector>

namespace gili {

struct VerticalSliderLevel {
    float pct = 50.0f;
    uint32_t rgb = 0x38bdf8;
    bool muted = false;
};

void draw_ios_privacy_shield(ModuleDrawCtx& ctx, float cx, float cy, float size);
void draw_ios_shield_check(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);
void draw_ios_vertical_sliders(ModuleDrawCtx& ctx, float x, float cy, const std::vector<VerticalSliderLevel>& levels, bool compact);
void draw_ios_analog_mini_clock(ModuleDrawCtx& ctx, float cx, float cy, float size, int hours, int minutes);
void draw_ios_weather_scene(ModuleDrawCtx& ctx, float x, float y, float w, float h, int weather_kind = 1);
void draw_ios_aqi_spectrum_bar(ModuleDrawCtx& ctx, const D2D1_RECT_F& bar_r, float aqi_value);
void draw_ios_symmetric_waveform(ModuleDrawCtx& ctx, float x, float cy, bool active, bool compact);
void draw_ios_horizon_curve(ModuleDrawCtx& ctx, D2D1_COLOR_F color);
void draw_ios_skip_glyph(ModuleDrawCtx& ctx, float cx, float cy, float size, bool forward, D2D1_COLOR_F color);
void draw_ios_cloud_rain(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);
void draw_ios_smile(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);
void draw_ios_eye(ModuleDrawCtx& ctx, float cx, float cy, float size, D2D1_COLOR_F color);

} // namespace gili
