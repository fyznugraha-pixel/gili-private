#pragma once

#include "notch/notch_types.h"

#include <d2d1_3.h>
#include <dwrite.h>
#include <string>

namespace gili {

// Releases cached IDWriteTextFormat objects and custom font collections cleanly on shutdown.
void notch_clear_text_format_cache();
void notch_clear_text_brush_for_dc(ID2D1DeviceContext* dc);

// Sets the global UI font scale (Small=0.92, Default=1.00, Large=1.09) matching Settings optFontSize.
void notch_set_global_font_scale(float scale);
float notch_get_global_font_scale();

// Measures the exact width of a string in DIPs using DirectWrite.
float measure_dwrite_text_width(
    IDWriteFactory* dwrite,
    const std::wstring& text,
    const wchar_t* font_family,
    float font_size,
    DWRITE_FONT_WEIGHT weight
);

// Draws text centered vertically inside rect.
void draw_notch_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& text,
    const wchar_t* font_family,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rect,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_CENTER,
    bool no_snap = false
);

// 1:1 Direct2D port of IdleBatteryGlyph + ExtraBatteryGlyph (all 7 styles).
// Returns exact drawn width in DIPs.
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
);

// 1:1 Direct2D port of IdleCalendarTile + ExtraCalendarTile (all 7 styles).
// Returns exact drawn width in DIPs.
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
);

// 1:1 Direct2D port of the Idle Clock with dimmed or Nothing-red colon ':'.
// Returns exact drawn width in DIPs.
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
);

// Subtle cyan-blue rotating arc spinner shown in Idle Notch while AI Chat streams in the background.
void draw_idle_ai_thinking_spinner(
    ID2D1DeviceContext* dc,
    float cx,
    float cy,
    float phase_rad,
    bool is_light,
    float alpha
);

} // namespace gili
