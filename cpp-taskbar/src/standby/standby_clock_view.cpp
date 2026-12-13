#include "standby/standby_clock_view.h"
#include "standby/standby_widgets_left.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

bool is_default_mist_accent(const std::string& hex) {
    if (hex.empty()) return true;
    std::string lo = hex;
    for (char& c : lo) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return lo == "#f5f5f7" || lo == "#ffffff" || lo == "#fff";
}

void draw_gradient_or_solid_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& text,
    const wchar_t* family,
    float fs,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rect,
    D2D1_COLOR_F solid_col,
    bool use_mist_gradient,
    float alpha
) {
    if (!use_mist_gradient) {
        sb_draw_text(dc, dwrite, text, family, fs, weight, rect, sb_with_alpha(solid_col, alpha),
            DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true, false);
        return;
    }
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, fs, L"en-US", fmt.put())) || !fmt) {
        return;
    }
    fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

    D2D1_GRADIENT_STOP stops[2]{};
    stops[0].position = 0.28f;
    stops[0].color = D2D1::ColorF(1.0f, 1.0f, 1.0f, alpha);
    stops[1].position = 1.0f;
    stops[1].color = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.72f * alpha);
    winrt::com_ptr<ID2D1GradientStopCollection> gsc;
    winrt::com_ptr<ID2D1LinearGradientBrush> lbr;
    if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
        D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES lgp = D2D1::LinearGradientBrushProperties(
            D2D1::Point2F(0.0f, rect.top), D2D1::Point2F(0.0f, rect.bottom));
        if (SUCCEEDED(dc->CreateLinearGradientBrush(lgp, gsc.get(), lbr.put())) && lbr) {
            dc->DrawTextW(text.c_str(), static_cast<UINT32>(text.size()), fmt.get(), rect, lbr.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        }
    }
}

} // namespace

void draw_standby_clock_screen(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const StandbyConfig& cfg,
    const StandbyDataState& data,
    const NotchMediaState& media,
    ID2D1Bitmap1* cover_bmp,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    std::vector<StandbyHitZone>& hits
) {
    if (!dc || !dwrite) return;
    float cx = in.width * 0.5f;
    float cy = in.height * 0.5f;
    float a = in.alpha;
    bool is_id = data.is_id_lang;

    // 1. Precompute Clock Geometry so Top Meta & Bottom Pill frame it cleanly with balanced margins
    D2D1_RECT_F clk_hit{};
    float analog_d = std::clamp(std::min(in.width * 0.50f, in.height * 0.58f), 260.0f, 560.0f);
    float fs = std::clamp(std::min(in.width * 0.195f, in.height * 0.35f), 102.0f, 355.0f);
    const wchar_t* fam = L"Segoe UI";
    DWRITE_FONT_WEIGHT wt = DWRITE_FONT_WEIGHT_BLACK;
    if (cfg.clock_style == StandbyClockStyle::EditorialSerif) {
        fam = L"Georgia";
        wt = DWRITE_FONT_WEIGHT_BOLD;
        fs = std::clamp(std::min(in.width * 0.18f, in.height * 0.335f), 96.0f, 330.0f);
    } else if (cfg.clock_style == StandbyClockStyle::MinimalMono) {
        fam = L"Consolas";
        wt = DWRITE_FONT_WEIGHT_LIGHT;
        fs = std::clamp(std::min(in.width * 0.165f, in.height * 0.31f), 88.0f, 295.0f);
    }
    float digital_top_y = cy - fs * 0.56f;
    float digital_bot_y = cy + fs * 0.56f;

    // 2. Top Metadata Strip (Date · Weather · Battery)
    float meta_fs = std::clamp(std::min(in.width * 0.015f, in.height * 0.026f), 15.0f, 22.0f);
    std::wstring w_date = sb_utf8_to_wide(sb_format_date_long(in, is_id, false));
    std::wstring w_wx = sb_utf8_to_wide(data.weather_temp + "  " + data.weather_cond);
    char bbuf[16]{};
    std::snprintf(bbuf, sizeof(bbuf), "%d%%", data.battery_percent);
    std::wstring w_bat = sb_utf8_to_wide(bbuf);

    float w_date_px = sb_measure_text_width(dwrite, w_date, L"Segoe UI", meta_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    float w_wx_px = data.has_weather ? (28.0f + sb_measure_text_width(dwrite, w_wx, L"Segoe UI", meta_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD)) : 0.0f;
    float w_bat_px = data.battery_present ? (34.0f + sb_measure_text_width(dwrite, w_bat, L"Segoe UI", meta_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD)) : 0.0f;
    float sep_w = 26.0f;
    float total_meta = w_date_px + (data.has_weather ? sep_w + w_wx_px : 0.0f) + (data.battery_present ? sep_w + w_bat_px : 0.0f);

    float meta_y = (cfg.clock_style == StandbyClockStyle::AnalogRail)
        ? std::max(72.0f, cy - analog_d * 0.5f - 46.0f)
        : std::max(72.0f, digital_top_y - 44.0f);
    float mx = cx - total_meta * 0.5f;
    sb_draw_text(dc, dwrite, w_date, L"Segoe UI", meta_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(mx, meta_y, mx + w_date_px + 4.0f, meta_y + 30.0f), sb_with_alpha(pal.text_secondary, a));
    mx += w_date_px;

    if (data.has_weather) {
        sb_draw_text(dc, dwrite, L"\x00B7", L"Segoe UI", meta_fs, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(mx, meta_y, mx + sep_w, meta_y + 30.0f), sb_with_alpha(pal.text_secondary, 0.5f * a), DWRITE_TEXT_ALIGNMENT_CENTER);
        mx += sep_w;
        bool is_night_hr = (in.local_hour >= 18 || in.local_hour < 6);
        sb_draw_weather_icon(dc, data.weather_code, is_night_hr, mx + 11.0f, meta_y + 15.0f, 22.0f,
            sb_with_alpha(pal.night ? pal.text_primary : pal.amber, a), pal.night);
        sb_draw_text(dc, dwrite, w_wx, L"Segoe UI", meta_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(mx + 26.0f, meta_y, mx + w_wx_px + 6.0f, meta_y + 30.0f), sb_with_alpha(pal.text_primary, a));
        mx += w_wx_px;
    }

    if (data.battery_present) {
        sb_draw_text(dc, dwrite, L"\x00B7", L"Segoe UI", meta_fs, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(mx, meta_y, mx + sep_w, meta_y + 30.0f), sb_with_alpha(pal.text_secondary, 0.5f * a), DWRITE_TEXT_ALIGNMENT_CENTER);
        mx += sep_w;
        D2D1_COLOR_F bcol = (data.battery_charging && !pal.night)
            ? sb_with_alpha(pal.green, a) : sb_with_alpha(pal.text_primary, a);
        sb_draw_battery_icon(dc, data.battery_percent, data.battery_charging, mx + 13.0f, meta_y + 15.5f, 26.0f, bcol, pal.night);
        sb_draw_text(dc, dwrite, w_bat, L"Segoe UI", meta_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(mx + 32.0f, meta_y, mx + w_bat_px + 6.0f, meta_y + 30.0f), bcol);
    }

    // 3. Center Clock Face (clickable to cycle styles)
    if (cfg.clock_style == StandbyClockStyle::AnalogRail) {
        clk_hit = D2D1::RectF(cx - analog_d * 0.5f, cy - analog_d * 0.5f, cx + analog_d * 0.5f, cy + analog_d * 0.5f);
        draw_standby_analog_clock(dc, dwrite, clk_hit, cfg.show_seconds, pal, in, is_id);
    } else {
        int disp_h = cfg.use_24h ? in.local_hour : ((in.local_hour % 12 == 0) ? 12 : (in.local_hour % 12));
        char hh[8]{}, mm[8]{}, ss[8]{};
        std::snprintf(hh, sizeof(hh), "%02d", disp_h);
        std::snprintf(mm, sizeof(mm), "%02d", in.local_min);
        std::snprintf(ss, sizeof(ss), "%02d", in.local_sec);
        std::wstring whh = sb_utf8_to_wide(hh);
        std::wstring wmm = sb_utf8_to_wide(mm);
        std::wstring wss = sb_utf8_to_wide(ss);
        std::wstring wap = (in.local_hour >= 12) ? L"PM" : L"AM";

        float w_hh = sb_measure_text_width(dwrite, whh, fam, fs, wt);
        float w_co = sb_measure_text_width(dwrite, L":", fam, fs, wt);
        float w_mm = sb_measure_text_width(dwrite, wmm, fam, fs, wt);
        float sec_fs = std::clamp(std::min(in.width * 0.048f, in.height * 0.088f), 28.0f, 88.0f);
        float side_w = cfg.show_seconds ? (20.0f + sb_measure_text_width(dwrite, wss, fam, sec_fs, DWRITE_FONT_WEIGHT_BOLD)) : 0.0f;
        if (!cfg.use_24h && cfg.clock_style != StandbyClockStyle::MinimalMono) {
            side_w = std::max(side_w, 68.0f);
        }
        float total_w = w_hh + w_co + w_mm + side_w;
        float x0 = cx - total_w * 0.5f;
        float top_y = digital_top_y;
        float bot_y = digital_bot_y;

        bool mist_grad = (!pal.night && is_default_mist_accent(cfg.clock_accent));
        D2D1_COLOR_F num_col = pal.night ? pal.text_primary : pal.accent;
        bool step_colon = cfg.show_seconds && !in.deep_eco;
        float colon_a = (step_colon && (in.local_sec % 2 == 1)) ? 0.42f : 0.92f;

        draw_gradient_or_solid_text(dc, dwrite, whh, fam, fs, wt,
            D2D1::RectF(x0, top_y, x0 + w_hh + 14.0f, bot_y), num_col, mist_grad, a);
        draw_gradient_or_solid_text(dc, dwrite, L":", fam, fs, wt,
            D2D1::RectF(x0 + w_hh, top_y - fs * 0.04f, x0 + w_hh + w_co + 14.0f, bot_y), num_col, mist_grad, a * colon_a);
        draw_gradient_or_solid_text(dc, dwrite, wmm, fam, fs, wt,
            D2D1::RectF(x0 + w_hh + w_co, top_y, x0 + w_hh + w_co + w_mm + 14.0f, bot_y), num_col, mist_grad, a);

        float sx = x0 + w_hh + w_co + w_mm + 20.0f;
        if (cfg.show_seconds) {
            float sec_y = (cfg.clock_style == StandbyClockStyle::BoldDuo) ? (cy - sec_fs * 0.95f) : (bot_y - sec_fs * 1.45f);
            sb_draw_text(dc, dwrite, wss, fam, sec_fs,
                cfg.clock_style == StandbyClockStyle::MinimalMono ? DWRITE_FONT_WEIGHT_REGULAR : DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(sx, sec_y, sx + side_w + 24.0f, sec_y + sec_fs * 1.25f),
                sb_with_alpha(pal.text_secondary, a));
        }
        if (!cfg.use_24h) {
            if (cfg.clock_style == StandbyClockStyle::MinimalMono) {
                float ap_fs = std::clamp(std::min(in.width * 0.02f, in.height * 0.036f), 16.0f, 28.0f);
                sb_draw_text(dc, dwrite, wap, fam, ap_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(cx - 90.0f, bot_y + 4.0f, cx + 90.0f, bot_y + 4.0f + ap_fs * 1.4f),
                    sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_CENTER);
            } else {
                float ap_fs = (cfg.clock_style == StandbyClockStyle::EditorialSerif)
                    ? std::clamp(std::min(in.width * 0.032f, in.height * 0.056f), 24.0f, 52.0f)
                    : std::clamp(std::min(in.width * 0.022f, in.height * 0.04f), 16.0f, 32.0f);
                float ap_y = (cfg.clock_style == StandbyClockStyle::BoldDuo) ? (cy + 8.0f) : (top_y + fs * 0.16f);
                D2D1_COLOR_F ap_col = (cfg.clock_style == StandbyClockStyle::EditorialSerif) ? pal.accent : pal.text_secondary;
                sb_draw_text(dc, dwrite, wap, fam, ap_fs, DWRITE_FONT_WEIGHT_BOLD,
                    D2D1::RectF(sx, ap_y, sx + 110.0f, ap_y + ap_fs * 1.3f), sb_with_alpha(ap_col, a));
            }
        }
        clk_hit = D2D1::RectF(x0 - 24.0f, top_y - 12.0f, x0 + total_w + 24.0f, bot_y + 12.0f);
    }
    hits.push_back(StandbyHitZone{ clk_hit, StandbyHitKind::ClockCycleStyle, 0, "", 0.0 });

    // 4. Bottom Now Playing Pill (clickable -> switch to Screen 3 Media)
    if (media.has_media && !media.title.empty()) {
        float np_fs = std::clamp(std::min(in.width * 0.014f, in.height * 0.024f), 14.0f, 19.0f);
        std::string txt = media.title;
        if (!media.artist.empty()) txt += "  \xC2\xB7  " + media.artist;
        std::wstring w_np = sb_utf8_to_wide(txt);
        float tw = std::min(in.width * 0.56f, sb_measure_text_width(dwrite, w_np, L"Segoe UI", np_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD));
        float pill_w = 76.0f + tw;
        float pill_h = 46.0f;
        float pill_y = (cfg.clock_style == StandbyClockStyle::AnalogRail)
            ? std::min(in.height - 98.0f, cy + analog_d * 0.5f + 20.0f)
            : std::min(in.height - 98.0f, digital_bot_y + 24.0f);
        D2D1_RECT_F prc = D2D1::RectF(cx - pill_w * 0.5f, pill_y, cx + pill_w * 0.5f, pill_y + pill_h);
        sb_fill_round_rect(dc, prc, pill_h * 0.5f, sb_with_alpha(pal.muted_chip_bg, 0.72f * a));

        D2D1_RECT_F art_rc = D2D1::RectF(prc.left + 8.0f, prc.top + 6.0f, prc.left + 40.0f, prc.top + 38.0f);
        if (cover_bmp) {
            winrt::com_ptr<ID2D1Factory> f;
            dc->GetFactory(f.put());
            winrt::com_ptr<ID2D1EllipseGeometry> eg;
            if (f && SUCCEEDED(f->CreateEllipseGeometry(D2D1::Ellipse(D2D1::Point2F(prc.left + 24.0f, pill_y + 22.0f), 16.0f, 16.0f), eg.put())) && eg) {
                dc->PushLayer(D2D1::LayerParameters1(art_rc, eg.get()), nullptr);
                dc->DrawBitmap(cover_bmp, art_rc, pal.night ? 0.55f * a : a, D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC);
                dc->PopLayer();
            }
        } else {
            sb_fill_circle(dc, prc.left + 24.0f, pill_y + 22.0f, 16.0f, sb_with_alpha(pal.muted_chip_bg, a));
            sb_draw_icon(dc, StandbyIcon::Music, prc.left + 24.0f, pill_y + 22.0f, 15.0f,
                sb_with_alpha(pal.night ? pal.red : pal.amber, a), 1.6f);
        }

        sb_draw_text(dc, dwrite, w_np, L"Segoe UI", np_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(prc.left + 48.0f, prc.top, prc.right - 12.0f, prc.bottom),
            sb_with_alpha(pal.text_primary, 0.92f * a));
        hits.push_back(StandbyHitZone{ prc, StandbyHitKind::ClockOpenMedia, 0, "", 0.0 });
    }
}

} // namespace gili
