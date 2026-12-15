#include "notch/notch_settings_types.h"
#include "core/i18n.h"
#include "notch/notch_settings_color_picker.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_prayer_types.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include <winrt/base.h>

namespace gili {
namespace {

bool pt_in_rect(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

std::wstring to_wide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

void draw_st_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& text,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rect,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING
) {
    if (!dc || !dwrite || text.empty()) return;
    float scaled_size = (font_size >= 9.0f) ? (font_size * notch_get_global_font_scale()) : font_size;
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, scaled_size, L"en-us", fmt.put()))) return;
    fmt->SetTextAlignment(align);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(color, br.put()))) {
        dc->DrawText(text.c_str(), static_cast<UINT32>(text.size()), fmt.get(), rect, br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
}

void draw_st_switch(ID2D1DeviceContext* dc, const D2D1_RECT_F& rc, bool on, bool disabled, bool is_light, float alpha) {
    float a = disabled ? (alpha * 0.40f) : alpha;
    winrt::com_ptr<ID2D1SolidColorBrush> trk, knob;
    D2D1_COLOR_F off_col = is_light ? D2D1::ColorF(0, 0, 0, 0.16f * a) : D2D1::ColorF(1, 1, 1, 0.20f * a);
    dc->CreateSolidColorBrush(on ? D2D1::ColorF(0.220f, 0.510f, 0.965f, a) : off_col, trk.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, a), knob.put());
    float h = rc.bottom - rc.top;
    float r = h * 0.5f;
    if (trk) dc->FillRoundedRectangle(D2D1::RoundedRect(rc, r, r), trk.get());
    float kx = on ? (rc.right - r) : (rc.left + r);
    if (knob) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kx, rc.top + r), r - 2.2f, r - 2.2f), knob.get());
}

void draw_st_segmented(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& rc,
    const wchar_t* const* labels,
    int count,
    int active_idx,
    bool is_light,
    float alpha
) {
    winrt::com_ptr<ID2D1SolidColorBrush> bg, act;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.07f * alpha), bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.220f, 0.510f, 0.965f, alpha), act.put());
    if (bg) dc->FillRoundedRectangle(D2D1::RoundedRect(rc, 8.0f, 8.0f), bg.get());
    float sw = (rc.right - rc.left - 4.0f) / static_cast<float>(count);
    for (int i = 0; i < count; ++i) {
        D2D1_RECT_F cell = D2D1::RectF(rc.left + 2.0f + sw * static_cast<float>(i), rc.top + 2.0f,
            rc.left + 2.0f + sw * static_cast<float>(i + 1), rc.bottom - 2.0f);
        bool is_act = (i == active_idx);
        if (is_act && act) dc->FillRoundedRectangle(D2D1::RoundedRect(cell, 6.0f, 6.0f), act.get());
        D2D1_COLOR_F tc = is_act
            ? (is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, alpha))
            : (is_light ? D2D1::ColorF(0.35f, 0.37f, 0.42f, alpha) : D2D1::ColorF(0.66f, 0.66f, 0.71f, alpha));
        draw_st_text(dc, dwrite, labels[i], 10.4f, is_act ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM, cell, tc, DWRITE_TEXT_ALIGNMENT_CENTER);
    }
}

void draw_st_icon_badge(ID2D1DeviceContext* dc, float x, float cy, LucideIcon icon, D2D1_COLOR_F bg_c, D2D1_COLOR_F fg_c) {
    D2D1_RECT_F r = D2D1::RectF(x, cy - 13.0f, x + 26.0f, cy + 13.0f);
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(bg_c, br.put()))) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(r, 8.0f, 8.0f), br.get());
    }
    draw_lucide_icon(dc, icon, x + 13.0f, cy, 14.0f, fg_c, 2.0f);
}

void draw_st_slider(ID2D1DeviceContext* dc, const D2D1_RECT_F& trk, float ratio, D2D1_COLOR_F accent, bool is_light, float alpha) {
    float cy = (trk.top + trk.bottom) * 0.5f;
    D2D1_RECT_F bar = D2D1::RectF(trk.left, cy - 2.5f, trk.right, cy + 2.5f);
    winrt::com_ptr<ID2D1SolidColorBrush> bg, fg, knob;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.18f * alpha), bg.put());
    dc->CreateSolidColorBrush(accent, fg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), knob.put());
    if (bg) dc->FillRoundedRectangle(D2D1::RoundedRect(bar, 2.5f, 2.5f), bg.get());
    float vx = bar.left + (bar.right - bar.left) * std::clamp(ratio, 0.0f, 1.0f);
    if (fg && vx > bar.left + 1.0f) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bar.left, bar.top, vx, bar.bottom), 2.5f, 2.5f), fg.get());
    }
    if (knob) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(vx, cy), 6.5f, 6.5f), knob.get());
}

void draw_notch_ear_diagram(ID2D1DeviceContext* dc, float cx, float top_y, bool sel, D2D1_COLOR_F stroke_c, D2D1_COLOR_F fill_c) {
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
    // Matches AppearanceTab.tsx curved notch ears SVG path
    sink->BeginFigure(D2D1::Point2F(cx - 26.0f, top_y), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(cx - 20.0f, top_y), D2D1::Point2F(cx - 18.0f, top_y + 2.0f), D2D1::Point2F(cx - 17.0f, top_y + 6.0f)));
    sink->AddLine(D2D1::Point2F(cx - 17.0f, top_y + 13.0f));
    sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(cx - 17.0f, top_y + 20.0f), D2D1::Point2F(cx - 12.0f, top_y + 23.0f), D2D1::Point2F(cx - 6.0f, top_y + 23.0f)));
    sink->AddLine(D2D1::Point2F(cx + 6.0f, top_y + 23.0f));
    sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(cx + 12.0f, top_y + 23.0f), D2D1::Point2F(cx + 17.0f, top_y + 20.0f), D2D1::Point2F(cx + 17.0f, top_y + 13.0f)));
    sink->AddLine(D2D1::Point2F(cx + 17.0f, top_y + 6.0f));
    sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(cx + 18.0f, top_y + 2.0f), D2D1::Point2F(cx + 20.0f, top_y), D2D1::Point2F(cx + 26.0f, top_y)));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    winrt::com_ptr<ID2D1StrokeStyle> round_st;
    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    factory->CreateStrokeStyle(sp, nullptr, 0, round_st.put());
    winrt::com_ptr<ID2D1SolidColorBrush> fbr, sbr;
    if (sel && SUCCEEDED(dc->CreateSolidColorBrush(fill_c, fbr.put()))) dc->FillGeometry(geo.get(), fbr.get());
    if (SUCCEEDED(dc->CreateSolidColorBrush(stroke_c, sbr.put()))) dc->DrawGeometry(geo.get(), sbr.get(), 1.8f, round_st.get());
}

struct SettingsLayout {
    float l = 0.0f;
    float r = 0.0f;
    float total_h = 0.0f;

    D2D1_RECT_F banner{};
    // Card 1: Shape & Screen Position
    D2D1_RECT_F sec1_lbl{};
    D2D1_RECT_F card1{};
    D2D1_RECT_F shape_notch{};
    D2D1_RECT_F shape_island{};
    bool has_top_offset = false;
    D2D1_RECT_F top_offset_row{};
    D2D1_RECT_F top_offset_slider{};
    D2D1_RECT_F pos_grid_btns[8]{};
    D2D1_RECT_F pos_center_box{};
    D2D1_RECT_F ears_row{};
    D2D1_RECT_F ears_switch{};
    // Card 2: Theme & Surface Material
    D2D1_RECT_F sec2_lbl{};
    D2D1_RECT_F card2{};
    D2D1_RECT_F theme_row{};
    D2D1_RECT_F theme_seg{};
    D2D1_RECT_F surface_row{};
    D2D1_RECT_F surface_seg{};
    D2D1_RECT_F sliders_box{};
    D2D1_RECT_F transp_slider{};
    D2D1_RECT_F blur_slider{};
    D2D1_RECT_F preview_btns[3]{};
    // Card 3: Sizing & Typography
    D2D1_RECT_F sec3_lbl{};
    D2D1_RECT_F card3{};
    D2D1_RECT_F idle_size_row{};
    D2D1_RECT_F idle_size_seg{};
    D2D1_RECT_F tab_size_row{};
    D2D1_RECT_F tab_size_seg{};
    D2D1_RECT_F font_size_row{};
    D2D1_RECT_F font_size_seg{};
    D2D1_RECT_F follow_scale_row{};
    D2D1_RECT_F follow_scale_switch{};
    // Card 4: Custom Colors & Motion
    D2D1_RECT_F sec4_lbl{};
    D2D1_RECT_F card4{};
    D2D1_RECT_F idle_col_row{};
    D2D1_RECT_F idle_col_switch{};
    bool has_surface_picker = false;
    D2D1_RECT_F surface_picker_box{};
    D2D1_RECT_F idle_txt_row{};
    D2D1_RECT_F idle_txt_switch{};
    bool has_text_picker = false;
    D2D1_RECT_F text_picker_box{};
    D2D1_RECT_F anim_row{};
    D2D1_RECT_F anim_seg{};
    // Card 5: Quick Core Behavior (Close Delay, Auto-Compact, Sound FX, Weather Location, Weather & System Temp Units)
    D2D1_RECT_F sec5_lbl{};
    D2D1_RECT_F card5{};
    D2D1_RECT_F delay_row{};
    D2D1_RECT_F delay_seg{};
    D2D1_RECT_F compact_row{};
    D2D1_RECT_F compact_switch{};
    bool has_compact_mode = false;
    D2D1_RECT_F compact_mode_row{};
    D2D1_RECT_F compact_mode_seg{};
    D2D1_RECT_F sound_row{};
    D2D1_RECT_F sound_switch{};
    D2D1_RECT_F weather_row{};
    bool has_weather_expanded = false;
    D2D1_RECT_F weather_search_box{};
    D2D1_RECT_F weather_reset_btn{};
    D2D1_RECT_F weather_onboard_btn{};
    std::vector<int> weather_city_idxs;
    std::vector<D2D1_RECT_F> weather_city_rects;
    D2D1_RECT_F w_temp_row{};
    D2D1_RECT_F w_temp_seg{};
    D2D1_RECT_F s_temp_row{};
    D2D1_RECT_F s_temp_seg{};
};

constexpr int kGridToPos[9] = { 1, 0, 2, 3, -1, 4, 5, 6, 7 };

SettingsLayout build_settings_layout(const D2D1_RECT_F& cr, const NotchConfig& cfg, const NotchSettingsState& st) {
    SettingsLayout lay{};
    lay.l = cr.left + 14.0f;
    lay.r = cr.right - 20.0f;
    float y = 2.0f;

    // 0. Top Action Banner
    lay.banner = D2D1::RectF(lay.l, y, lay.r, y + 48.0f);
    y += 58.0f;

    // 1. Shape & Screen Position
    lay.sec1_lbl = D2D1::RectF(lay.l + 4.0f, y, lay.r, y + 14.0f);
    y += 18.0f;
    float c1_top = y;
    y += 10.0f;
    float half_w = (lay.r - lay.l - 20.0f - 10.0f) * 0.5f;
    lay.shape_notch = D2D1::RectF(lay.l + 10.0f, y, lay.l + 10.0f + half_w, y + 66.0f);
    lay.shape_island = D2D1::RectF(lay.shape_notch.right + 10.0f, y, lay.r - 10.0f, y + 66.0f);
    y += 74.0f;

    lay.has_top_offset = (cfg.shape == NotchShape::Island);
    if (lay.has_top_offset) {
        lay.top_offset_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 36.0f);
        lay.top_offset_slider = D2D1::RectF(lay.r - 178.0f, y + 8.0f, lay.r - 58.0f, y + 28.0f);
        y += 42.0f;
    }

    float cell_gap = 6.0f;
    float cell_w = (lay.r - lay.l - 20.0f - cell_gap * 2.0f) / 3.0f;
    float cell_h = 26.0f;
    for (int g = 0; g < 9; ++g) {
        int col = g % 3;
        int row = g / 3;
        D2D1_RECT_F rc = D2D1::RectF(lay.l + 10.0f + static_cast<float>(col) * (cell_w + cell_gap),
            y + static_cast<float>(row) * (cell_h + cell_gap),
            lay.l + 10.0f + static_cast<float>(col) * (cell_w + cell_gap) + cell_w,
            y + static_cast<float>(row) * (cell_h + cell_gap) + cell_h);
        if (kGridToPos[g] < 0) lay.pos_center_box = rc;
        else lay.pos_grid_btns[kGridToPos[g]] = rc;
    }
    y += cell_h * 3.0f + cell_gap * 2.0f + 10.0f;

    lay.ears_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 38.0f);
    lay.ears_switch = D2D1::RectF(lay.r - 50.0f, y + 8.0f, lay.r - 12.0f, y + 30.0f);
    y += 44.0f;
    lay.card1 = D2D1::RectF(lay.l, c1_top, lay.r, y);
    y += 14.0f;

    // 2. Theme & Surface Material (with Live Preview Tab Buttons 1:1 TransparencyControlSection.tsx)
    lay.sec2_lbl = D2D1::RectF(lay.l + 4.0f, y, lay.r, y + 14.0f);
    y += 18.0f;
    float c2_top = y;
    y += 8.0f;
    lay.theme_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 38.0f);
    lay.theme_seg = D2D1::RectF(lay.r - 210.0f, y + 6.0f, lay.r - 12.0f, y + 32.0f);
    y += 42.0f;
    lay.surface_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 38.0f);
    lay.surface_seg = D2D1::RectF(lay.r - 246.0f, y + 6.0f, lay.r - 12.0f, y + 32.0f);
    y += 42.0f;

    lay.sliders_box = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 120.0f);
    lay.transp_slider = D2D1::RectF(lay.l + 68.0f, y + 20.0f, lay.r - 68.0f, y + 38.0f);
    lay.blur_slider = D2D1::RectF(lay.l + 68.0f, y + 60.0f, lay.r - 68.0f, y + 78.0f);
    float py = y + 89.0f;
    lay.preview_btns[2] = D2D1::RectF(lay.r - 82.0f, py, lay.r - 20.0f, py + 23.0f);
    lay.preview_btns[1] = D2D1::RectF(lay.preview_btns[2].left - 96.0f, py, lay.preview_btns[2].left - 6.0f, py + 23.0f);
    lay.preview_btns[0] = D2D1::RectF(lay.preview_btns[1].left - 114.0f, py, lay.preview_btns[1].left - 6.0f, py + 23.0f);
    y += 128.0f;
    lay.card2 = D2D1::RectF(lay.l, c2_top, lay.r, y);
    y += 14.0f;

    // 3. Sizing & Typography (Idle Size, Tab Size, Font Size, Follow Windows Text Scale)
    lay.sec3_lbl = D2D1::RectF(lay.l + 4.0f, y, lay.r, y + 14.0f);
    y += 18.0f;
    float c3_top = y;
    y += 8.0f;
    lay.idle_size_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 36.0f);
    lay.idle_size_seg = D2D1::RectF(lay.r - 216.0f, y + 5.0f, lay.r - 12.0f, y + 31.0f);
    y += 40.0f;
    lay.tab_size_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 36.0f);
    lay.tab_size_seg = D2D1::RectF(lay.r - 216.0f, y + 5.0f, lay.r - 12.0f, y + 31.0f);
    y += 40.0f;
    lay.font_size_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 36.0f);
    lay.font_size_seg = D2D1::RectF(lay.r - 216.0f, y + 5.0f, lay.r - 12.0f, y + 31.0f);
    y += 40.0f;
    lay.follow_scale_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 38.0f);
    lay.follow_scale_switch = D2D1::RectF(lay.r - 50.0f, y + 8.0f, lay.r - 12.0f, y + 30.0f);
    y += 44.0f;
    lay.card3 = D2D1::RectF(lay.l, c3_top, lay.r, y);
    y += 14.0f;

    // 4. Custom Colors & Motion (Full CustomColorPicker for Surface & Text + Animation Speed)
    lay.sec4_lbl = D2D1::RectF(lay.l + 4.0f, y, lay.r, y + 14.0f);
    y += 18.0f;
    float c4_top = y;
    y += 8.0f;
    lay.idle_col_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 38.0f);
    lay.idle_col_switch = D2D1::RectF(lay.r - 50.0f, y + 8.0f, lay.r - 12.0f, y + 30.0f);
    y += 42.0f;
    lay.has_surface_picker = cfg.custom_color_enabled;
    if (lay.has_surface_picker) {
        lay.surface_picker_box = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + kNotchColorPickerHeight);
        y += kNotchColorPickerHeight + 10.0f;
    }
    lay.idle_txt_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 38.0f);
    lay.idle_txt_switch = D2D1::RectF(lay.r - 50.0f, y + 8.0f, lay.r - 12.0f, y + 30.0f);
    y += 42.0f;
    lay.has_text_picker = cfg.custom_text_color_enabled;
    if (lay.has_text_picker) {
        lay.text_picker_box = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + kNotchColorPickerHeight);
        y += kNotchColorPickerHeight + 10.0f;
    }
    lay.anim_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 36.0f);
    lay.anim_seg = D2D1::RectF(lay.r - 216.0f, y + 5.0f, lay.r - 12.0f, y + 31.0f);
    y += 44.0f;
    lay.card4 = D2D1::RectF(lay.l, c4_top, lay.r, y);
    y += 14.0f;

    // 5. Quick Core Behavior (Close Delay, Auto-Compact, Sound FX, Weather Location, Weather & System Temp Units)
    lay.sec5_lbl = D2D1::RectF(lay.l + 4.0f, y, lay.r, y + 14.0f);
    y += 18.0f;
    float c5_top = y;
    y += 8.0f;
    lay.delay_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 38.0f);
    lay.delay_seg = D2D1::RectF(lay.r - 236.0f, y + 6.0f, lay.r - 12.0f, y + 32.0f);
    y += 42.0f;
    lay.compact_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 38.0f);
    lay.compact_switch = D2D1::RectF(lay.r - 50.0f, y + 8.0f, lay.r - 12.0f, y + 30.0f);
    y += 40.0f;
    lay.has_compact_mode = st.auto_compact;
    if (lay.has_compact_mode) {
        lay.compact_mode_row = D2D1::RectF(lay.l + 14.0f, y, lay.r - 14.0f, y + 30.0f);
        lay.compact_mode_seg = D2D1::RectF(lay.r - 190.0f, y + 3.0f, lay.r - 18.0f, y + 27.0f);
        y += 36.0f;
    }
    lay.sound_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 38.0f);
    lay.sound_switch = D2D1::RectF(lay.r - 50.0f, y + 8.0f, lay.r - 12.0f, y + 30.0f);
    y += 42.0f;

    // Weather Location Accordion (1:1 WeatherLocationSetting.tsx)
    lay.weather_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 40.0f);
    y += 44.0f;
    lay.has_weather_expanded = st.weather_expanded;
    if (lay.has_weather_expanded) {
        lay.weather_search_box = D2D1::RectF(lay.l + 14.0f, y, lay.r - 14.0f, y + 30.0f);
        y += 36.0f;
        float bx = lay.l + 14.0f;
        if (!st.weather_custom_city.empty()) {
            lay.weather_reset_btn = D2D1::RectF(bx, y, bx + 108.0f, y + 26.0f);
            bx += 116.0f;
        }
        lay.weather_onboard_btn = D2D1::RectF(bx, y, bx + 138.0f, y + 26.0f);
        y += 32.0f;
        if (st.weather_search_query.size() >= 2) {
            lay.weather_city_idxs = prayer_filtered_city_indices(st.weather_search_query);
            for (size_t i = 0; i < lay.weather_city_idxs.size() && i < 5; ++i) {
                lay.weather_city_rects.push_back(D2D1::RectF(lay.l + 14.0f, y, lay.r - 14.0f, y + 28.0f));
                y += 31.0f;
            }
            if (lay.weather_city_idxs.empty()) y += 22.0f;
        }
        y += 4.0f;
    }

    // Dual Temperature Units (1:1 TemperatureUnitSetting.tsx: Weather + System CPU/GPU)
    lay.w_temp_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 38.0f);
    lay.w_temp_seg = D2D1::RectF(lay.r - 126.0f, y + 6.0f, lay.r - 12.0f, y + 32.0f);
    y += 42.0f;
    lay.s_temp_row = D2D1::RectF(lay.l + 10.0f, y, lay.r - 10.0f, y + 38.0f);
    lay.s_temp_seg = D2D1::RectF(lay.r - 126.0f, y + 6.0f, lay.r - 12.0f, y + 32.0f);
    y += 44.0f;
    lay.card5 = D2D1::RectF(lay.l, c5_top, lay.r, y);
    y += 10.0f;

    lay.total_h = y;
    return lay;
}

D2D1_RECT_F off_y(const D2D1_RECT_F& r, float dy) {
    return D2D1::RectF(r.left, r.top + dy, r.right, r.bottom + dy);
}

} // namespace

float settings_compute_max_scroll_y(const D2D1_RECT_F& cr, const NotchConfig& cfg, const NotchSettingsState& st) {
    SettingsLayout lay = build_settings_layout(cr, cfg, st);
    float view_h = std::max(1.0f, cr.bottom - cr.top);
    return std::max(0.0f, lay.total_h - view_h);
}

float settings_compute_slider_ratio(const D2D1_RECT_F& cr, NotchSettingsSlider slider, float x_dip) {
    float l = cr.left + 14.0f;
    float r = cr.right - 20.0f;
    float sl = l + 68.0f;
    float sr = r - 68.0f;
    if (slider == NotchSettingsSlider::TopOffset) {
        sl = r - 178.0f;
        sr = r - 58.0f;
    } else if (slider >= NotchSettingsSlider::SurfaceHue) {
        sl = l + 22.0f;
        sr = r - 22.0f;
    }
    return std::clamp((x_dip - sl) / std::max(1.0f, sr - sl), 0.0f, 1.0f);
}

void draw_notch_settings_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& cr,
    const NotchConfig& cfg,
    const NotchSettingsState& st,
    const NotchSettingsInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite) return;
    SettingsLayout lay = build_settings_layout(cr, cfg, st);
    float dy = cr.top - st.scroll_y;

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(0.96f, 0.96f, 0.98f, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.36f, 0.40f, 0.46f, alpha) : D2D1::ColorF(1, 1, 1, 0.70f * alpha);
    D2D1_COLOR_F blue = D2D1::ColorF(0.220f, 0.510f, 0.965f, alpha);
    D2D1_COLOR_F green = D2D1::ColorF(0.188f, 0.820f, 0.345f, alpha);
    D2D1_COLOR_F sky = D2D1::ColorF(0.220f, 0.741f, 0.973f, alpha);
    D2D1_COLOR_F amber = D2D1::ColorF(1.0f, 0.624f, 0.039f, alpha);

    winrt::com_ptr<ID2D1SolidColorBrush> banner_bg, banner_brd, blue_br, blue_tint, green_tint, sky_tint,
        card_bg, card_brd, inner_bg, pill_bg, scroll_br;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.039f, 0.518f, 1.0f, 0.10f * alpha) : D2D1::ColorF(0.08f, 0.11f, 0.18f, 0.42f * alpha), banner_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.510f, 0.965f, 0.35f * alpha), banner_brd.put());
    dc->CreateSolidColorBrush(blue, blue_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.510f, 0.965f, 0.14f * alpha), blue_tint.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.188f, 0.820f, 0.345f, 0.16f * alpha), green_tint.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.16f * alpha), sky_tint.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, 0.56f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), card_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), card_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.04f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.26f * alpha), inner_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.055f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha), pill_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.22f * alpha) : D2D1::ColorF(1, 1, 1, 0.22f * alpha), scroll_br.put());

    dc->PushAxisAlignedClip(cr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    // 0. Top Action Banner
    D2D1_RECT_F ban = off_y(lay.banner, dy);
    if (banner_bg && banner_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(ban, 15.0f, 15.0f), banner_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(ban, 15.0f, 15.0f), banner_brd.get(), 1.0f);
    }
    float bcy = (ban.top + ban.bottom) * 0.5f;
    draw_st_icon_badge(dc, ban.left + 12.0f, bcy, LucideIcon::LayoutGrid, blue, D2D1::ColorF(1, 1, 1, alpha));
    draw_st_text(dc, dwrite, trw(L"Pengaturan Lengkap & Kelola Tab", L"Full Settings & Manage Tabs"), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(ban.left + 48.0f, ban.top + 6.0f, ban.right - 122.0f, ban.top + 24.0f), fg);
    draw_st_text(dc, dwrite, trw(L"Atur urutan tab, tata letak idle, pintasan, notifikasi & sistem", L"Reorder tabs, idle layout, shortcuts, notifications & system"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(ban.left + 48.0f, ban.top + 24.0f, ban.right - 122.0f, ban.bottom - 5.0f), sub);
    D2D1_RECT_F open_btn = D2D1::RectF(ban.right - 114.0f, bcy - 13.0f, ban.right - 10.0f, bcy + 13.0f);
    if (blue_br) dc->FillRoundedRectangle(D2D1::RoundedRect(open_btn, 13.0f, 13.0f), blue_br.get());
    draw_st_text(dc, dwrite, trw(L"Buka Jendela", L"Open Window"), 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(open_btn.left + 8.0f, open_btn.top, open_btn.right - 22.0f, open_btn.bottom), D2D1::ColorF(1, 1, 1, alpha));
    draw_lucide_icon(dc, LucideIcon::ExternalLink, open_btn.right - 14.0f, bcy, 11.0f, D2D1::ColorF(1, 1, 1, alpha), 2.2f);

    // 1. Shape & Screen Position
    draw_st_text(dc, dwrite, trw(L"BENTUK & POSISI LAYAR", L"SHAPE & SCREEN POSITION"), 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, off_y(lay.sec1_lbl, dy), sub);
    D2D1_RECT_F c1 = off_y(lay.card1, dy);
    if (card_bg && card_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(c1, 18.0f, 18.0f), card_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(c1, 18.0f, 18.0f), card_brd.get(), 1.0f);
    }

    auto draw_shape_card = [&](const D2D1_RECT_F& rc, bool sel, bool is_island, const wchar_t* lbl) {
        D2D1_RECT_F r = off_y(rc, dy);
        if (sel && blue_tint && blue_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(r, 13.0f, 13.0f), blue_tint.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(r, 13.0f, 13.0f), blue_br.get(), 1.4f);
        } else if (pill_bg && card_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(r, 13.0f, 13.0f), pill_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(r, 13.0f, 13.0f), card_brd.get(), 1.0f);
        }
        float cx = (r.left + r.right) * 0.5f;
        float top_y = r.top + 11.0f;
        winrt::com_ptr<ID2D1SolidColorBrush> bezel_br, diag_stroke;
        dc->CreateSolidColorBrush(is_light
            ? (sel ? D2D1::ColorF(0, 0, 0, 0.32f * alpha) : D2D1::ColorF(0, 0, 0, 0.16f * alpha))
            : (sel ? D2D1::ColorF(1, 1, 1, 0.35f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha)), bezel_br.put());
        dc->CreateSolidColorBrush(sel ? blue : sub, diag_stroke.put());
        if (bezel_br) dc->DrawLine(D2D1::Point2F(cx - 42.0f, top_y), D2D1::Point2F(cx + 42.0f, top_y), bezel_br.get(), 1.5f);
        if (is_island) {
            D2D1_RECT_F isl = D2D1::RectF(cx - 21.0f, top_y + 8.0f, cx + 21.0f, top_y + 24.0f);
            if (blue_tint && sel) dc->FillRoundedRectangle(D2D1::RoundedRect(isl, 8.0f, 8.0f), blue_tint.get());
            if (diag_stroke) dc->DrawRoundedRectangle(D2D1::RoundedRect(isl, 8.0f, 8.0f), diag_stroke.get(), 1.8f);
        } else {
            draw_notch_ear_diagram(dc, cx, top_y, sel, sel ? blue : sub, D2D1::ColorF(0.220f, 0.510f, 0.965f, 0.22f * alpha));
        }
        draw_st_text(dc, dwrite, lbl, 11.5f, sel ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(r.left, r.bottom - 22.0f, r.right, r.bottom - 4.0f), sel ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
    };
    draw_shape_card(lay.shape_notch, cfg.shape == NotchShape::Notch, false, trw(L"Notch (Menempel)", L"Notch (Attached)"));
    draw_shape_card(lay.shape_island, cfg.shape == NotchShape::Island, true, trw(L"Dynamic Island (Mengambang)", L"Dynamic Island (Floating)"));

    if (lay.has_top_offset) {
        D2D1_RECT_F tr = off_y(lay.top_offset_row, dy);
        draw_st_icon_badge(dc, tr.left, (tr.top + tr.bottom) * 0.5f, LucideIcon::Sliders, D2D1::ColorF(0.08f, 0.14f, 0.22f, alpha), blue);
        draw_st_text(dc, dwrite, trw(L"Jarak Atas Island", L"Island Top Offset"), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(tr.left + 36.0f, tr.top, tr.left + 210.0f, tr.bottom), fg);
        float ratio = std::clamp((cfg.island_top_offset - 6.0f) / 10.0f, 0.0f, 1.0f);
        draw_st_slider(dc, off_y(lay.top_offset_slider, dy), ratio, blue, is_light, alpha);
        draw_st_text(dc, dwrite, std::to_wstring(static_cast<int>(std::round(cfg.island_top_offset))) + L"px", 11.2f,
            DWRITE_FONT_WEIGHT_SEMI_BOLD, D2D1::RectF(tr.right - 46.0f, tr.top, tr.right, tr.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    const wchar_t* pos_lbls[8] = {
        trw(L"Atas", L"Top"), trw(L"Kiri Atas", L"Top Left"), trw(L"Kanan Atas", L"Top Right"),
        trw(L"Kiri", L"Left"), trw(L"Kanan", L"Right"),
        trw(L"Kiri Bawah", L"Bottom Left"), trw(L"Bawah", L"Bottom"), trw(L"Kanan Bawah", L"Bottom Right")
    };
    for (int i = 0; i < 8; ++i) {
        D2D1_RECT_F pr = off_y(lay.pos_grid_btns[i], dy);
        bool sel = (static_cast<int>(cfg.position) == i);
        if (sel && blue_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(pr, 8.0f, 8.0f), blue_br.get());
        } else if (pill_bg && card_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(pr, 8.0f, 8.0f), pill_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(pr, 8.0f, 8.0f), card_brd.get(), 1.0f);
        }
        draw_st_text(dc, dwrite, pos_lbls[i], 10.6f, sel ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM,
            pr, sel ? D2D1::ColorF(1, 1, 1, alpha) : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
    }
    D2D1_RECT_F pc = off_y(lay.pos_center_box, dy);
    if (card_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(pc, 8.0f, 8.0f), card_brd.get(), 1.0f);
    draw_st_text(dc, dwrite, trw(L"Layar", L"Screen"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL, pc, sub, DWRITE_TEXT_ALIGNMENT_CENTER);

    {
        D2D1_RECT_F er = off_y(lay.ears_row, dy);
        bool dis = (cfg.shape == NotchShape::Island);
        draw_st_icon_badge(dc, er.left, (er.top + er.bottom) * 0.5f, LucideIcon::SlidersHorizontal, D2D1::ColorF(0.15f, 0.09f, 0.18f, alpha), D2D1::ColorF(0.69f, 0.32f, 0.87f, alpha));
        draw_st_text(dc, dwrite, trw(L"Lekukan Telinga Notch", L"Concave Notch Ears"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(er.left + 36.0f, er.top + 2.0f, er.right - 64.0f, er.top + 20.0f), fg);
        draw_st_text(dc, dwrite, dis ? trw(L"Nonaktif pada mode Dynamic Island", L"Disabled in Dynamic Island mode") : trw(L"Kurva halus menyatu dengan tepi layar", L"Smooth bezel curves connecting to screen edge"), 10.2f,
            DWRITE_FONT_WEIGHT_NORMAL, D2D1::RectF(er.left + 36.0f, er.top + 19.0f, er.right - 64.0f, er.bottom), sub);
        draw_st_switch(dc, off_y(lay.ears_switch, dy), !dis && cfg.ears_enabled, dis, is_light, alpha);
    }

    // 2. Theme & Surface Material
    draw_st_text(dc, dwrite, trw(L"TEMA & MATERIAL PERMUKAAN", L"THEME & SURFACE MATERIAL"), 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, off_y(lay.sec2_lbl, dy), sub);
    D2D1_RECT_F c2 = off_y(lay.card2, dy);
    if (card_bg && card_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(c2, 18.0f, 18.0f), card_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(c2, 18.0f, 18.0f), card_brd.get(), 1.0f);
    }
    {
        D2D1_RECT_F tr = off_y(lay.theme_row, dy);
        draw_st_icon_badge(dc, tr.left, (tr.top + tr.bottom) * 0.5f, LucideIcon::Moon, D2D1::ColorF(0.09f, 0.11f, 0.20f, alpha), D2D1::ColorF(0.37f, 0.36f, 0.90f, alpha));
        draw_st_text(dc, dwrite, trw(L"Mode Tampilan", L"Appearance Mode"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(tr.left + 36.0f, tr.top, tr.left + 210.0f, tr.bottom), fg);
        const wchar_t* ths[3] = { trw(L"Gelap", L"Dark"), trw(L"Terang", L"Light"), trw(L"Otomatis", L"Auto") };
        int th_i = (cfg.theme_mode == NotchThemeMode::Light) ? 1 : (cfg.theme_mode == NotchThemeMode::Auto ? 2 : 0);
        draw_st_segmented(dc, dwrite, off_y(lay.theme_seg, dy), ths, 3, th_i, is_light, alpha);
    }
    {
        D2D1_RECT_F sr = off_y(lay.surface_row, dy);
        draw_st_icon_badge(dc, sr.left, (sr.top + sr.bottom) * 0.5f, LucideIcon::Layers, D2D1::ColorF(0.08f, 0.18f, 0.12f, alpha), green);
        draw_st_text(dc, dwrite, trw(L"Material Permukaan", L"Surface Material"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(sr.left + 36.0f, sr.top, sr.left + 150.0f, sr.bottom), fg);
        bool is_custom_surf = !((std::abs(cfg.opacity - 1.0f) <= 0.03f && cfg.blur <= 4.0f) ||
                                (std::abs(cfg.opacity - 0.78f) <= 0.04f && std::abs(cfg.blur - 68.0f) <= 8.0f) ||
                                (std::abs(cfg.opacity - 0.54f) <= 0.05f && std::abs(cfg.blur - 45.0f) <= 8.0f));
        if (is_custom_surf && blue_tint) {
            float scy = (sr.top + sr.bottom) * 0.5f;
            D2D1_RECT_F cb = D2D1::RectF(sr.left + 140.0f, scy - 8.5f, sr.left + 188.0f, scy + 8.5f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(cb, 5.0f, 5.0f), blue_tint.get());
            draw_st_text(dc, dwrite, trw(L"Kustom", L"Custom"), 9.0f, DWRITE_FONT_WEIGHT_BOLD, cb, blue, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        const wchar_t* surfs[3] = { L"Solid", L"Liquid Glass", trw(L"Bening", L"Clear") };
        int sf_i = (cfg.surface_mode == NotchSurfaceMode::Glass) ? 1 : (cfg.surface_mode == NotchSurfaceMode::Clear ? 2 : 0);
        draw_st_segmented(dc, dwrite, off_y(lay.surface_seg, dy), surfs, 3, sf_i, is_light, alpha);
    }
    {
        D2D1_RECT_F sb = off_y(lay.sliders_box, dy);
        if (inner_bg && card_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(sb, 12.0f, 12.0f), inner_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(sb, 12.0f, 12.0f), card_brd.get(), 1.0f);
        }
        int transp_pct = std::clamp(static_cast<int>(std::round((1.0f - cfg.opacity) * 100.0f)), 0, 85);
        int blur_pct = std::clamp(static_cast<int>(std::round(cfg.blur)), 0, 100);
        draw_st_text(dc, dwrite, trw(L"Transparansi", L"Transparency"), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, D2D1::RectF(sb.left + 10.0f, sb.top + 4.0f, sb.left + 160.0f, sb.top + 20.0f), fg);
        draw_st_text(dc, dwrite, std::to_wstring(transp_pct) + L"%", 11.0f, DWRITE_FONT_WEIGHT_BOLD, D2D1::RectF(sb.right - 56.0f, sb.top + 4.0f, sb.right - 10.0f, sb.top + 20.0f), fg, DWRITE_TEXT_ALIGNMENT_TRAILING);
        draw_st_text(dc, dwrite, L"Solid", 9.5f, DWRITE_FONT_WEIGHT_NORMAL, D2D1::RectF(sb.left + 10.0f, sb.top + 20.0f, sb.left + 54.0f, sb.top + 38.0f), sub);
        draw_st_slider(dc, off_y(lay.transp_slider, dy), static_cast<float>(transp_pct) / 85.0f, green, is_light, alpha);
        draw_st_text(dc, dwrite, trw(L"Bening", L"Clear"), 9.5f, DWRITE_FONT_WEIGHT_NORMAL, D2D1::RectF(sb.right - 54.0f, sb.top + 20.0f, sb.right - 10.0f, sb.top + 38.0f), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

        draw_st_text(dc, dwrite, trw(L"Blur Latar", L"Backdrop Blur"), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, D2D1::RectF(sb.left + 10.0f, sb.top + 44.0f, sb.left + 160.0f, sb.top + 60.0f), fg);
        draw_st_text(dc, dwrite, std::to_wstring(blur_pct) + L"%", 11.0f, DWRITE_FONT_WEIGHT_BOLD, D2D1::RectF(sb.right - 56.0f, sb.top + 44.0f, sb.right - 10.0f, sb.top + 60.0f), fg, DWRITE_TEXT_ALIGNMENT_TRAILING);
        draw_st_text(dc, dwrite, L"0%", 9.5f, DWRITE_FONT_WEIGHT_NORMAL, D2D1::RectF(sb.left + 10.0f, sb.top + 60.0f, sb.left + 54.0f, sb.top + 78.0f), sub);
        draw_st_slider(dc, off_y(lay.blur_slider, dy), static_cast<float>(blur_pct) / 100.0f, blue, is_light, alpha);
        draw_st_text(dc, dwrite, L"100%", 9.5f, DWRITE_FONT_WEIGHT_NORMAL, D2D1::RectF(sb.right - 54.0f, sb.top + 60.0f, sb.right - 10.0f, sb.top + 78.0f), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

        // Row 3: Live Preview Notch Tab Buttons (1:1 TransparencyControlSection.tsx:353-418)
        if (card_brd) dc->DrawLine(D2D1::Point2F(sb.left + 10.0f, sb.top + 83.0f), D2D1::Point2F(sb.right - 10.0f, sb.top + 83.0f), card_brd.get(), 1.0f);
        draw_st_text(dc, dwrite, trw(L"Pratinjau Tab Notch", L"Preview Notch Tab"), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(sb.left + 10.0f, sb.top + 88.0f, sb.left + 160.0f, sb.bottom - 6.0f), sub);
        const wchar_t* pv_lbls[3] = { trw(L"Pusat Kontrol", L"Control Center"), L"Monitor", trw(L"Musik", L"Music") };
        const LucideIcon pv_ics[3] = { LucideIcon::SlidersHorizontal, LucideIcon::Activity, LucideIcon::Music2 };
        const D2D1_COLOR_F pv_cols[3] = { blue, amber, D2D1::ColorF(0.988f, 0.235f, 0.267f, alpha) };
        for (int i = 0; i < 3; ++i) {
            D2D1_RECT_F pb = off_y(lay.preview_btns[i], dy);
            if (pill_bg && card_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(pb, 7.0f, 7.0f), pill_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(pb, 7.0f, 7.0f), card_brd.get(), 1.0f);
            }
            float pcy = (pb.top + pb.bottom) * 0.5f;
            draw_lucide_icon(dc, pv_ics[i], pb.left + 12.0f, pcy, 10.5f, pv_cols[i], 2.0f);
            draw_st_text(dc, dwrite, pv_lbls[i], 10.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(pb.left + 21.0f, pb.top, pb.right - 4.0f, pb.bottom), fg);
        }
    }

    // 3. Sizing & Typography
    draw_st_text(dc, dwrite, trw(L"UKURAN & TIPOGRAFI", L"SIZING & TYPOGRAPHY"), 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, off_y(lay.sec3_lbl, dy), sub);
    D2D1_RECT_F c3 = off_y(lay.card3, dy);
    if (card_bg && card_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(c3, 18.0f, 18.0f), card_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(c3, 18.0f, 18.0f), card_brd.get(), 1.0f);
    }
    const wchar_t* szs[3] = { trw(L"Ringkas", L"Compact"), trw(L"Standar", L"Default"), trw(L"Besar", L"Large") };
    const wchar_t* fszs[3] = { trw(L"Kecil", L"Small"), trw(L"Standar", L"Default"), trw(L"Besar", L"Large") };
    {
        D2D1_RECT_F r1 = off_y(lay.idle_size_row, dy);
        draw_st_icon_badge(dc, r1.left, (r1.top + r1.bottom) * 0.5f, LucideIcon::Monitor, D2D1::ColorF(0.08f, 0.16f, 0.11f, alpha), green);
        draw_st_text(dc, dwrite, trw(L"Ukuran Notch Idle", L"Idle Notch Size"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, D2D1::RectF(r1.left + 36.0f, r1.top, r1.left + 210.0f, r1.bottom), fg);
        draw_st_segmented(dc, dwrite, off_y(lay.idle_size_seg, dy), szs, 3, st.idle_size_idx, is_light, alpha);

        D2D1_RECT_F r2 = off_y(lay.tab_size_row, dy);
        draw_st_icon_badge(dc, r2.left, (r2.top + r2.bottom) * 0.5f, LucideIcon::LayoutGrid, D2D1::ColorF(0.07f, 0.15f, 0.18f, alpha), sky);
        draw_st_text(dc, dwrite, trw(L"Ukuran Panel Terbuka", L"Expanded Panel Size"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, D2D1::RectF(r2.left + 36.0f, r2.top, r2.left + 210.0f, r2.bottom), fg);
        draw_st_segmented(dc, dwrite, off_y(lay.tab_size_seg, dy), szs, 3, st.tab_size_idx, is_light, alpha);

        D2D1_RECT_F r3 = off_y(lay.font_size_row, dy);
        draw_st_icon_badge(dc, r3.left, (r3.top + r3.bottom) * 0.5f, LucideIcon::Bold, D2D1::ColorF(0.17f, 0.09f, 0.15f, alpha), D2D1::ColorF(0.75f, 0.35f, 0.95f, alpha));
        draw_st_text(dc, dwrite, trw(L"Ukuran Huruf", L"Font Size"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, D2D1::RectF(r3.left + 36.0f, r3.top, r3.left + 210.0f, r3.bottom), fg);
        draw_st_segmented(dc, dwrite, off_y(lay.font_size_seg, dy), fszs, 3, st.font_size_idx, is_light, alpha);

        D2D1_RECT_F r4 = off_y(lay.follow_scale_row, dy);
        draw_st_icon_badge(dc, r4.left, (r4.top + r4.bottom) * 0.5f, LucideIcon::Monitor, D2D1::ColorF(0.14f, 0.11f, 0.19f, alpha), D2D1::ColorF(0.82f, 0.74f, 1.0f, alpha));
        draw_st_text(dc, dwrite, trw(L"Ikuti Skala Teks Windows", L"Follow Windows Text Scale"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(r4.left + 36.0f, r4.top + 2.0f, r4.right - 64.0f, r4.top + 20.0f), fg);
        draw_st_text(dc, dwrite, trw(L"Sesuaikan ukuran teks UI otomatis dengan aksesibilitas OS", L"Adapt UI typography automatically to OS accessibility scaling"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(r4.left + 36.0f, r4.top + 19.0f, r4.right - 64.0f, r4.bottom), sub);
        draw_st_switch(dc, off_y(lay.follow_scale_switch, dy), st.follow_system_text_scale, false, is_light, alpha);
    }

    // 4. Custom Colors & Motion (with full embedded CustomColorPicker!)
    draw_st_text(dc, dwrite, trw(L"WARNA KUSTOM & ANIMASI", L"CUSTOM COLORS & MOTION"), 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, off_y(lay.sec4_lbl, dy), sub);
    D2D1_RECT_F c4 = off_y(lay.card4, dy);
    if (card_bg && card_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(c4, 18.0f, 18.0f), card_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(c4, 18.0f, 18.0f), card_brd.get(), 1.0f);
    }
    {
        D2D1_RECT_F r1 = off_y(lay.idle_col_row, dy);
        draw_st_icon_badge(dc, r1.left, (r1.top + r1.bottom) * 0.5f, LucideIcon::Palette, D2D1::ColorF(0.14f, 0.08f, 0.22f, alpha), D2D1::ColorF(0.75f, 0.52f, 0.99f, alpha));
        draw_st_text(dc, dwrite, trw(L"Warna Latar Idle Kustom", L"Custom Idle Background Color"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(r1.left + 36.0f, r1.top + 2.0f, r1.right - 64.0f, r1.top + 20.0f), fg);
        draw_st_text(dc, dwrite, trw(L"Pilih warna permukaan kustom, slider HSL, atau 32 templat", L"Pick custom surface color, HSL sliders, or 32 templates"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(r1.left + 36.0f, r1.top + 19.0f, r1.right - 64.0f, r1.bottom), sub);
        draw_st_switch(dc, off_y(lay.idle_col_switch, dy), cfg.custom_color_enabled, false, is_light, alpha);
        if (lay.has_surface_picker) {
            draw_notch_color_picker(dc, dwrite, off_y(lay.surface_picker_box, dy), cfg.custom_color, st.surface_picker,
                false, cfg.custom_text_color_enabled ? cfg.custom_text_color : "", is_light, alpha);
        }

        D2D1_RECT_F r2 = off_y(lay.idle_txt_row, dy);
        draw_st_icon_badge(dc, r2.left, (r2.top + r2.bottom) * 0.5f, LucideIcon::Bold, D2D1::ColorF(0.07f, 0.16f, 0.23f, alpha), sky);
        draw_st_text(dc, dwrite, trw(L"Warna Teks Idle Kustom", L"Custom Idle Text Color"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(r2.left + 36.0f, r2.top + 2.0f, r2.right - 64.0f, r2.top + 20.0f), fg);
        draw_st_text(dc, dwrite, trw(L"Ubah warna jam, tanggal & baterai pada pil idle", L"Override clock, date & battery text color in idle pill"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(r2.left + 36.0f, r2.top + 19.0f, r2.right - 64.0f, r2.bottom), sub);
        draw_st_switch(dc, off_y(lay.idle_txt_switch, dy), cfg.custom_text_color_enabled, false, is_light, alpha);
        if (lay.has_text_picker) {
            draw_notch_color_picker(dc, dwrite, off_y(lay.text_picker_box, dy), cfg.custom_text_color, st.text_picker,
                true, cfg.custom_color_enabled ? cfg.custom_color : "#0f172a", is_light, alpha);
        }

        D2D1_RECT_F r3 = off_y(lay.anim_row, dy);
        draw_st_icon_badge(dc, r3.left, (r3.top + r3.bottom) * 0.5f, LucideIcon::Activity, D2D1::ColorF(0.17f, 0.13f, 0.06f, alpha), amber);
        draw_st_text(dc, dwrite, trw(L"Animasi Pegas", L"Spring Animation"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, D2D1::RectF(r3.left + 36.0f, r3.top, r3.left + 210.0f, r3.bottom), fg);
        const wchar_t* spds[3] = { trw(L"Halus", L"Smooth"), L"Normal", trw(L"Membal", L"Bouncy") };
        int sp_i = (cfg.anim_speed == NotchAnimSpeed::Smooth) ? 0 : (cfg.anim_speed == NotchAnimSpeed::Bouncy ? 2 : 1);
        draw_st_segmented(dc, dwrite, off_y(lay.anim_seg, dy), spds, 3, sp_i, is_light, alpha);
    }

    // 5. Quick Core Behavior + Weather Location + Dual Temperature Units
    draw_st_text(dc, dwrite, trw(L"PERILAKU, CUACA & SUHU", L"BEHAVIOR, WEATHER & TEMPERATURE"), 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, off_y(lay.sec5_lbl, dy), sub);
    D2D1_RECT_F c5 = off_y(lay.card5, dy);
    if (card_bg && card_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(c5, 18.0f, 18.0f), card_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(c5, 18.0f, 18.0f), card_brd.get(), 1.0f);
    }
    {
        D2D1_RECT_F d1 = off_y(lay.delay_row, dy);
        draw_st_icon_badge(dc, d1.left, (d1.top + d1.bottom) * 0.5f, LucideIcon::Timer, D2D1::ColorF(0.12f, 0.11f, 0.20f, alpha), D2D1::ColorF(0.49f, 0.49f, 1.0f, alpha));
        draw_st_text(dc, dwrite, trw(L"Jeda Tutup Otomatis", L"Auto-Close Delay"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, D2D1::RectF(d1.left + 36.0f, d1.top + 2.0f, d1.left + 210.0f, d1.top + 20.0f), fg);
        draw_st_text(dc, dwrite, trw(L"Jeda sebelum Notch menutup saat kursor menjauh", L"Delay before Notch collapses on pointer leave"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL, D2D1::RectF(d1.left + 36.0f, d1.top + 19.0f, d1.left + 260.0f, d1.bottom), sub);
        const wchar_t* dlys[4] = { trw(L"Instan", L"Instant"), trw(L"1dtk", L"1s"), trw(L"3dtk", L"3s"), L"Manual" };
        draw_st_segmented(dc, dwrite, off_y(lay.delay_seg, dy), dlys, 4, st.close_delay_idx, is_light, alpha);

        D2D1_RECT_F d2 = off_y(lay.compact_row, dy);
        draw_st_icon_badge(dc, d2.left, (d2.top + d2.bottom) * 0.5f, LucideIcon::Monitor, D2D1::ColorF(0.08f, 0.14f, 0.20f, alpha), blue);
        draw_st_text(dc, dwrite, trw(L"Otomatis Ringkas", L"Auto-Compact"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, D2D1::RectF(d2.left + 36.0f, d2.top + 2.0f, d2.right - 64.0f, d2.top + 20.0f), fg);
        draw_st_text(dc, dwrite, st.auto_compact ? (st.auto_compact_maximized ? trw(L"Ringkas saat jendela apa pun dimaksimalkan", L"Compact when any window is maximized") : trw(L"Ringkas saat peramban dimaksimalkan", L"Compact when browser is maximized")) : trw(L"Pertahankan ukuran pil idle tetap sama", L"Keep idle pill size unchanged"),
            10.0f, DWRITE_FONT_WEIGHT_NORMAL, D2D1::RectF(d2.left + 36.0f, d2.top + 19.0f, d2.right - 64.0f, d2.bottom), sub);
        draw_st_switch(dc, off_y(lay.compact_switch, dy), st.auto_compact, false, is_light, alpha);

        if (lay.has_compact_mode) {
            D2D1_RECT_F cm = off_y(lay.compact_mode_row, dy);
            if (inner_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(cm, 10.0f, 10.0f), inner_bg.get());
            draw_st_text(dc, dwrite, trw(L"Target Ringkas", L"Compact Target"), 11.2f, DWRITE_FONT_WEIGHT_MEDIUM, D2D1::RectF(cm.left + 10.0f, cm.top, cm.left + 200.0f, cm.bottom), sub);
            const wchar_t* cmodes[2] = { trw(L"Peramban", L"Browser"), trw(L"Maksimal", L"Maximized") };
            draw_st_segmented(dc, dwrite, off_y(lay.compact_mode_seg, dy), cmodes, 2, st.auto_compact_maximized ? 1 : 0, is_light, alpha);
        }

        D2D1_RECT_F d3 = off_y(lay.sound_row, dy);
        draw_st_icon_badge(dc, d3.left, (d3.top + d3.bottom) * 0.5f, LucideIcon::Volume2, D2D1::ColorF(0.14f, 0.11f, 0.19f, alpha), D2D1::ColorF(0.75f, 0.35f, 0.95f, alpha));
        draw_st_text(dc, dwrite, trw(L"Efek Suara", L"Sound Effects"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, D2D1::RectF(d3.left + 36.0f, d3.top + 2.0f, d3.right - 64.0f, d3.top + 20.0f), fg);
        draw_st_text(dc, dwrite, trw(L"Suara halus saat berinteraksi dan selesai tugas", L"Subtle audio chimes for actions and completions"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL, D2D1::RectF(d3.left + 36.0f, d3.top + 19.0f, d3.right - 64.0f, d3.bottom), sub);
        draw_st_switch(dc, off_y(lay.sound_switch, dy), st.sound_fx, false, is_light, alpha);

        // Weather Location Accordion (1:1 WeatherLocationSetting.tsx)
        D2D1_RECT_F wr = off_y(lay.weather_row, dy);
        float wcy = (wr.top + wr.bottom) * 0.5f;
        draw_st_icon_badge(dc, wr.left, wcy, LucideIcon::MapPin, D2D1::ColorF(0.07f, 0.15f, 0.18f, alpha), sky);
        draw_st_text(dc, dwrite, trw(L"Lokasi Cuaca", L"Weather Location"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(wr.left + 36.0f, wr.top + 2.0f, wr.right - 110.0f, wr.top + 20.0f), fg);
        std::wstring loc_sub = st.weather_custom_city.empty()
            ? std::wstring(trw(L"Deteksi otomatis via GPS / IP", L"Auto-detect via GPS / IP"))
            : to_wide(st.weather_custom_city + (st.weather_custom_admin.empty() ? "" : (", " + st.weather_custom_admin)));
        draw_st_text(dc, dwrite, loc_sub, 10.2f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(wr.left + 36.0f, wr.top + 20.0f, wr.right - 110.0f, wr.bottom), sub);

        D2D1_RECT_F wbadge = D2D1::RectF(wr.right - 76.0f, wcy - 9.5f, wr.right - 26.0f, wcy + 9.5f);
        bool is_cust = !st.weather_custom_city.empty();
        if (is_cust ? sky_tint : green_tint) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(wbadge, 9.5f, 9.5f), (is_cust ? sky_tint : green_tint).get());
        }
        draw_st_text(dc, dwrite, is_cust ? trw(L"Kustom", L"Custom") : trw(L"Otomatis", L"Auto"), 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, wbadge, is_cust ? sky : green, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_lucide_icon(dc, st.weather_expanded ? LucideIcon::ChevronDown : LucideIcon::ChevronRight, wr.right - 12.0f, wcy, 13.0f, sub, 2.0f);

        if (lay.has_weather_expanded) {
            D2D1_RECT_F sbox = off_y(lay.weather_search_box, dy);
            if (inner_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(sbox, 9.0f, 9.0f), inner_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(sbox, 9.0f, 9.0f), st.weather_search_focused ? blue_br.get() : card_brd.get(), 1.0f);
            float scy = (sbox.top + sbox.bottom) * 0.5f;
            draw_lucide_icon(dc, LucideIcon::Search, sbox.left + 14.0f, scy, 12.0f, sub, 2.0f);
            std::wstring qtxt = st.weather_search_query.empty() ? std::wstring(trw(L"Cari kota (mis. Bandung, Bali, Surabaya)...", L"Search city (e.g. Bandung, Bali, Surabaya)...")) : (to_wide(st.weather_search_query) + (st.weather_search_focused ? L"|" : L""));
            draw_st_text(dc, dwrite, qtxt, 11.0f, DWRITE_FONT_WEIGHT_NORMAL, D2D1::RectF(sbox.left + 26.0f, sbox.top, sbox.right - 24.0f, sbox.bottom),
                st.weather_search_query.empty() ? sub : fg);
            if (!st.weather_search_query.empty()) draw_lucide_icon(dc, LucideIcon::X, sbox.right - 14.0f, scy, 11.5f, sub, 2.0f);

            if (!st.weather_custom_city.empty()) {
                D2D1_RECT_F rb = off_y(lay.weather_reset_btn, dy);
                if (pill_bg && card_brd) {
                    dc->FillRoundedRectangle(D2D1::RoundedRect(rb, 8.0f, 8.0f), pill_bg.get());
                    dc->DrawRoundedRectangle(D2D1::RoundedRect(rb, 8.0f, 8.0f), card_brd.get(), 1.0f);
                }
                draw_lucide_icon(dc, LucideIcon::RotateCcw, rb.left + 13.0f, (rb.top + rb.bottom) * 0.5f, 11.0f, sub, 2.0f);
                draw_st_text(dc, dwrite, trw(L"Reset Otomatis", L"Reset to Auto"), 10.2f, DWRITE_FONT_WEIGHT_MEDIUM, D2D1::RectF(rb.left + 23.0f, rb.top, rb.right - 4.0f, rb.bottom), fg);
            }
            D2D1_RECT_F ob = off_y(lay.weather_onboard_btn, dy);
            if (pill_bg && card_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(ob, 8.0f, 8.0f), pill_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(ob, 8.0f, 8.0f), card_brd.get(), 1.0f);
            }
            draw_lucide_icon(dc, LucideIcon::Navigation, ob.left + 13.0f, (ob.top + ob.bottom) * 0.5f, 11.0f, sky, 2.0f);
            draw_st_text(dc, dwrite, trw(L"Ulangi Panduan", L"Restart Onboarding"), 10.2f, DWRITE_FONT_WEIGHT_MEDIUM, D2D1::RectF(ob.left + 23.0f, ob.top, ob.right - 4.0f, ob.bottom), fg);

            const auto& cities = prayer_preset_cities();
            for (size_t i = 0; i < lay.weather_city_rects.size(); ++i) {
                D2D1_RECT_F cr_it = off_y(lay.weather_city_rects[i], dy);
                int ci = lay.weather_city_idxs[i];
                if (inner_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(cr_it, 8.0f, 8.0f), inner_bg.get());
                draw_st_text(dc, dwrite, to_wide(cities[static_cast<size_t>(ci)].name), 11.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(cr_it.left + 10.0f, cr_it.top, cr_it.left + 150.0f, cr_it.bottom), fg);
                draw_st_text(dc, dwrite, to_wide(cities[static_cast<size_t>(ci)].admin + ", Indonesia"), 9.8f, DWRITE_FONT_WEIGHT_NORMAL,
                    D2D1::RectF(cr_it.left + 150.0f, cr_it.top, cr_it.right - 10.0f, cr_it.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
            }
        }

        // Dual Temperature Units (1:1 TemperatureUnitSetting.tsx)
        const wchar_t* tunits[2] = { L"\u00B0C", L"\u00B0F" };
        D2D1_RECT_F wt = off_y(lay.w_temp_row, dy);
        draw_st_icon_badge(dc, wt.left, (wt.top + wt.bottom) * 0.5f, LucideIcon::Thermometer, D2D1::ColorF(0.17f, 0.14f, 0.06f, alpha), amber);
        draw_st_text(dc, dwrite, trw(L"Satuan Suhu Cuaca", L"Weather Temperature Unit"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, D2D1::RectF(wt.left + 36.0f, wt.top + 2.0f, wt.left + 260.0f, wt.top + 20.0f), fg);
        draw_st_text(dc, dwrite, trw(L"Satuan suhu cuaca di Notch & mode Siaga", L"Unit for weather readout in Notch & Standby"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL, D2D1::RectF(wt.left + 36.0f, wt.top + 19.0f, wt.left + 280.0f, wt.bottom), sub);
        draw_st_segmented(dc, dwrite, off_y(lay.w_temp_seg, dy), tunits, 2, st.weather_temp_fahrenheit ? 1 : 0, is_light, alpha);

        D2D1_RECT_F stp = off_y(lay.s_temp_row, dy);
        draw_st_icon_badge(dc, stp.left, (stp.top + stp.bottom) * 0.5f, LucideIcon::Cpu, D2D1::ColorF(0.07f, 0.14f, 0.19f, alpha), sky);
        draw_st_text(dc, dwrite, trw(L"Satuan Suhu Sistem", L"System Temperature Unit"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, D2D1::RectF(stp.left + 36.0f, stp.top + 2.0f, stp.left + 260.0f, stp.top + 20.0f), fg);
        draw_st_text(dc, dwrite, trw(L"Satuan sensor CPU & GPU di Monitor Sistem", L"Unit for CPU & GPU sensors in System Monitor"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL, D2D1::RectF(stp.left + 36.0f, stp.top + 19.0f, stp.left + 280.0f, stp.bottom), sub);
        draw_st_segmented(dc, dwrite, off_y(lay.s_temp_seg, dy), tunits, 2, st.system_temp_fahrenheit ? 1 : 0, is_light, alpha);
    }

    dc->PopAxisAlignedClip();

    // Sleek vertical scrollbar thumb
    float view_h = std::max(1.0f, cr.bottom - cr.top);
    if (lay.total_h > view_h + 2.0f && scroll_br) {
        float thumb_h = std::clamp((view_h / lay.total_h) * view_h, 24.0f, view_h - 12.0f);
        float frac = std::clamp(st.scroll_y / std::max(1.0f, lay.total_h - view_h), 0.0f, 1.0f);
        float ty = cr.top + 4.0f + frac * (view_h - thumb_h - 8.0f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cr.right - 13.0f, ty, cr.right - 9.0f, ty + thumb_h), 2.0f, 2.0f), scroll_br.get());
    }
    (void)inter;
}

NotchSettingsHitResult hit_test_notch_settings_panel(
    const D2D1_RECT_F& cr,
    const NotchConfig& cfg,
    const NotchSettingsState& st,
    float x,
    float y
) {
    if (!pt_in_rect(cr, x, y)) return {};
    SettingsLayout lay = build_settings_layout(cr, cfg, st);
    float ly = y - cr.top + st.scroll_y;

    if (pt_in_rect(lay.banner, x, ly)) return { NotchSettingsHitZone::OpenFullWindowBanner, -1, false, 0.0f };
    if (pt_in_rect(lay.shape_notch, x, ly)) return { NotchSettingsHitZone::ShapeNotchCard, 0, false, 0.0f };
    if (pt_in_rect(lay.shape_island, x, ly)) return { NotchSettingsHitZone::ShapeIslandCard, 1, false, 0.0f };

    if (lay.has_top_offset && pt_in_rect(lay.top_offset_slider, x, ly)) {
        float r = std::clamp((x - lay.top_offset_slider.left) / std::max(1.0f, lay.top_offset_slider.right - lay.top_offset_slider.left), 0.0f, 1.0f);
        return { NotchSettingsHitZone::TopOffsetSlider, -1, false, r };
    }
    for (int i = 0; i < 8; ++i) {
        if (pt_in_rect(lay.pos_grid_btns[i], x, ly)) return { NotchSettingsHitZone::PositionBtn, i, false, 0.0f };
    }
    if (cfg.shape != NotchShape::Island && pt_in_rect(lay.ears_switch, x, ly)) {
        return { NotchSettingsHitZone::EarsSwitch, -1, false, 0.0f };
    }

    auto hit_seg = [&](const D2D1_RECT_F& rc, int count, NotchSettingsHitZone zone) -> NotchSettingsHitResult {
        if (!pt_in_rect(rc, x, ly)) return {};
        int idx = std::clamp(static_cast<int>((x - rc.left) / std::max(1.0f, rc.right - rc.left) * static_cast<float>(count)), 0, count - 1);
        return { zone, idx, false, 0.0f };
    };
    if (auto h = hit_seg(lay.theme_seg, 3, NotchSettingsHitZone::ThemeSegBtn); h.zone != NotchSettingsHitZone::None) return h;
    if (auto h = hit_seg(lay.surface_seg, 3, NotchSettingsHitZone::SurfacePresetBtn); h.zone != NotchSettingsHitZone::None) return h;

    if (pt_in_rect(lay.transp_slider, x, ly)) {
        float r = std::clamp((x - lay.transp_slider.left) / std::max(1.0f, lay.transp_slider.right - lay.transp_slider.left), 0.0f, 1.0f);
        return { NotchSettingsHitZone::TransparencySlider, -1, false, r };
    }
    if (pt_in_rect(lay.blur_slider, x, ly)) {
        float r = std::clamp((x - lay.blur_slider.left) / std::max(1.0f, lay.blur_slider.right - lay.blur_slider.left), 0.0f, 1.0f);
        return { NotchSettingsHitZone::BlurSlider, -1, false, r };
    }
    for (int i = 0; i < 3; ++i) {
        if (pt_in_rect(lay.preview_btns[i], x, ly)) return { NotchSettingsHitZone::PreviewTabBtn, i, false, 0.0f };
    }

    if (auto h = hit_seg(lay.idle_size_seg, 3, NotchSettingsHitZone::IdleSizeSegBtn); h.zone != NotchSettingsHitZone::None) return h;
    if (auto h = hit_seg(lay.tab_size_seg, 3, NotchSettingsHitZone::TabSizeSegBtn); h.zone != NotchSettingsHitZone::None) return h;
    if (auto h = hit_seg(lay.font_size_seg, 3, NotchSettingsHitZone::FontSizeSegBtn); h.zone != NotchSettingsHitZone::None) return h;
    if (pt_in_rect(lay.follow_scale_switch, x, ly)) return { NotchSettingsHitZone::FollowTextScaleSwitch, -1, false, 0.0f };

    if (pt_in_rect(lay.idle_col_switch, x, ly)) return { NotchSettingsHitZone::IdleColorSwitch, -1, false, 0.0f };
    if (lay.has_surface_picker) {
        if (auto h = hit_test_notch_color_picker(lay.surface_picker_box, false, x, ly); h.zone != NotchSettingsHitZone::None) return h;
    }
    if (pt_in_rect(lay.idle_txt_switch, x, ly)) return { NotchSettingsHitZone::IdleTextColorSwitch, -1, false, 0.0f };
    if (lay.has_text_picker) {
        if (auto h = hit_test_notch_color_picker(lay.text_picker_box, true, x, ly); h.zone != NotchSettingsHitZone::None) return h;
    }
    if (auto h = hit_seg(lay.anim_seg, 3, NotchSettingsHitZone::AnimSpeedSegBtn); h.zone != NotchSettingsHitZone::None) return h;
    if (auto h = hit_seg(lay.delay_seg, 4, NotchSettingsHitZone::CloseDelaySegBtn); h.zone != NotchSettingsHitZone::None) return h;

    if (pt_in_rect(lay.compact_switch, x, ly)) return { NotchSettingsHitZone::AutoCompactSwitch, -1, false, 0.0f };
    if (lay.has_compact_mode) {
        if (auto h = hit_seg(lay.compact_mode_seg, 2, NotchSettingsHitZone::AutoCompactModeBtn); h.zone != NotchSettingsHitZone::None) return h;
    }
    if (pt_in_rect(lay.sound_switch, x, ly)) return { NotchSettingsHitZone::SoundFxSwitch, -1, false, 0.0f };

    if (pt_in_rect(lay.weather_row, x, ly)) return { NotchSettingsHitZone::WeatherAccordionRow, -1, false, 0.0f };
    if (lay.has_weather_expanded) {
        if (pt_in_rect(lay.weather_search_box, x, ly)) {
            if (!st.weather_search_query.empty() && x >= lay.weather_search_box.right - 26.0f) {
                return { NotchSettingsHitZone::WeatherSearchClearBtn, -1, false, 0.0f };
            }
            return { NotchSettingsHitZone::WeatherSearchBox, -1, false, 0.0f };
        }
        if (!st.weather_custom_city.empty() && pt_in_rect(lay.weather_reset_btn, x, ly)) {
            return { NotchSettingsHitZone::WeatherResetAutoBtn, -1, false, 0.0f };
        }
        if (pt_in_rect(lay.weather_onboard_btn, x, ly)) {
            return { NotchSettingsHitZone::WeatherRestartOnboardingBtn, -1, false, 0.0f };
        }
        for (size_t i = 0; i < lay.weather_city_rects.size(); ++i) {
            if (pt_in_rect(lay.weather_city_rects[i], x, ly)) {
                return { NotchSettingsHitZone::WeatherCityResultItem, lay.weather_city_idxs[i], false, 0.0f };
            }
        }
    }

    if (auto h = hit_seg(lay.w_temp_seg, 2, NotchSettingsHitZone::WeatherTempUnitBtn); h.zone != NotchSettingsHitZone::None) return h;
    if (auto h = hit_seg(lay.s_temp_seg, 2, NotchSettingsHitZone::SystemTempUnitBtn); h.zone != NotchSettingsHitZone::None) return h;

    return {};
}

} // namespace gili
