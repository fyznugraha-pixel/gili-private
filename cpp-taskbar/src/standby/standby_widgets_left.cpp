#include "standby/standby_widgets_left.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

constexpr float kPi = 3.14159265358979323846f;

bool pt_in_r(float x, float y, const D2D1_RECT_F& r) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

void draw_cycler_rail(
    ID2D1DeviceContext* dc,
    float cx,
    float cy,
    int count,
    int active_idx,
    StandbyHitKind prev_k,
    StandbyHitKind next_k,
    StandbyHitKind dot_k,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    float alpha,
    std::vector<StandbyHitZone>& hits
) {
    if (alpha <= 0.02f) return;
    float dots_total_h = 0.0f;
    for (int i = 0; i < count; ++i) {
        dots_total_h += (i == active_idx ? 14.0f : 6.0f) + (i + 1 < count ? 6.0f : 0.0f);
    }
    float btn_r = 14.0f;
    float up_cy = cy - dots_total_h * 0.5f - 10.0f - btn_r;
    float dn_cy = cy + dots_total_h * 0.5f + 10.0f + btn_r;

    D2D1_RECT_F up_rc = D2D1::RectF(cx - btn_r, up_cy - btn_r, cx + btn_r, up_cy + btn_r);
    bool hov_up = pt_in_r(in.hover_x, in.hover_y, up_rc);
    sb_fill_circle(dc, cx, up_cy, btn_r, sb_with_alpha(pal.control_bg, alpha * (hov_up ? 1.0f : 0.78f)));
    sb_draw_icon(dc, StandbyIcon::ChevronUp, cx, up_cy, 13.0f, sb_with_alpha(pal.text_primary, alpha), 1.8f);
    hits.push_back(StandbyHitZone{ up_rc, prev_k, 0, "", 0.0 });

    float dy = cy - dots_total_h * 0.5f;
    for (int i = 0; i < count; ++i) {
        bool act = (i == active_idx);
        float dh = act ? 14.0f : 6.0f;
        D2D1_RECT_F dr = D2D1::RectF(cx - 3.0f, dy, cx + 3.0f, dy + dh);
        D2D1_COLOR_F col = act
            ? sb_with_alpha(pal.text_primary, 0.95f * alpha)
            : sb_with_alpha(pal.text_secondary, 0.32f * alpha);
        sb_fill_round_rect(dc, dr, 3.0f, col);
        hits.push_back(StandbyHitZone{ D2D1::RectF(cx - 10.0f, dy - 3.0f, cx + 10.0f, dy + dh + 3.0f), dot_k, i, "", 0.0 });
        dy += dh + 6.0f;
    }

    D2D1_RECT_F dn_rc = D2D1::RectF(cx - btn_r, dn_cy - btn_r, cx + btn_r, dn_cy + btn_r);
    bool hov_dn = pt_in_r(in.hover_x, in.hover_y, dn_rc);
    sb_fill_circle(dc, cx, dn_cy, btn_r, sb_with_alpha(pal.control_bg, alpha * (hov_dn ? 1.0f : 0.78f)));
    sb_draw_icon(dc, StandbyIcon::ChevronDown, cx, dn_cy, 13.0f, sb_with_alpha(pal.text_primary, alpha), 1.8f);
    hits.push_back(StandbyHitZone{ dn_rc, next_k, 0, "", 0.0 });
}

void draw_pomodoro_arc(
    ID2D1DeviceContext* dc,
    float cx,
    float cy,
    float r,
    float stroke_w,
    float progress,
    D2D1_COLOR_F color
) {
    if (!dc || progress <= 0.002f) return;
    float p = std::clamp(progress, 0.0f, 0.9995f);
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1PathGeometry> geo;
    if (!factory || FAILED(factory->CreatePathGeometry(geo.put())) || !geo) return;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(sink.put())) || !sink) return;

    float start_a = -kPi * 0.5f;
    float end_a = start_a + p * 2.0f * kPi;
    D2D1_POINT_2F p0 = D2D1::Point2F(cx + std::cos(start_a) * r, cy + std::sin(start_a) * r);
    D2D1_POINT_2F p1 = D2D1::Point2F(cx + std::cos(end_a) * r, cy + std::sin(end_a) * r);
    sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT arc{};
    arc.point = p1;
    arc.size = D2D1::SizeF(r, r);
    arc.rotationAngle = 0.0f;
    arc.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
    arc.arcSize = (p > 0.5f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
    sink->AddArc(arc);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();

    winrt::com_ptr<ID2D1SolidColorBrush> br;
    winrt::com_ptr<ID2D1StrokeStyle> ss;
    D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND);
    factory->CreateStrokeStyle(props, nullptr, 0, ss.put());
    if (SUCCEEDED(dc->CreateSolidColorBrush(color, br.put())) && br) {
        dc->DrawGeometry(geo.get(), br.get(), stroke_w, ss.get());
    }
}

} // namespace

void draw_standby_analog_clock(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& bounds,
    bool show_seconds,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    bool is_id
) {
    if (!dc || !dwrite) return;
    float bw = bounds.right - bounds.left;
    float bh = bounds.bottom - bounds.top;
    float dial_sz = std::max(140.0f, std::min(bw, bh));
    float cx = (bounds.left + bounds.right) * 0.5f;
    float cy = (bounds.top + bounds.bottom) * 0.5f;
    float s = dial_sz / 220.0f;
    float a = in.alpha;

    // Radial dial fill (#15161b -> #070709 day, #120406 -> #000000 night)
    D2D1_GRADIENT_STOP stops[2]{};
    stops[0].position = 0.0f;
    stops[0].color = pal.night
        ? D2D1::ColorF(0x12 / 255.0f, 0x04 / 255.0f, 0x06 / 255.0f, a)
        : D2D1::ColorF(0x15 / 255.0f, 0x16 / 255.0f, 0x1B / 255.0f, a);
    stops[1].position = 1.0f;
    stops[1].color = pal.night
        ? D2D1::ColorF(0.0f, 0.0f, 0.0f, a)
        : D2D1::ColorF(0x07 / 255.0f, 0x07 / 255.0f, 0x09 / 255.0f, a);
    winrt::com_ptr<ID2D1GradientStopCollection> gsc;
    winrt::com_ptr<ID2D1RadialGradientBrush> rbr;
    if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
        D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES rgp = D2D1::RadialGradientBrushProperties(
            D2D1::Point2F(cx, cy - 57.0f * s),
            D2D1::Point2F(0.0f, 0.0f),
            167.0f * s, 167.0f * s
        );
        if (SUCCEEDED(dc->CreateRadialGradientBrush(rgp, gsc.get(), rbr.put())) && rbr) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 105.0f * s, 105.0f * s), rbr.get());
        }
    }
    sb_stroke_circle(dc, cx, cy, 105.0f * s, sb_with_alpha(pal.card_border, a), 1.2f * s);

    winrt::com_ptr<ID2D1SolidColorBrush> br_pri, br_sec, br_acc;
    D2D1_COLOR_F accent_col = sb_with_alpha(pal.night ? pal.red : pal.amber, a);
    dc->CreateSolidColorBrush(sb_with_alpha(pal.text_primary, 0.92f * a), br_pri.put());
    dc->CreateSolidColorBrush(sb_with_alpha(pal.text_secondary, 0.34f * a), br_sec.put());
    dc->CreateSolidColorBrush(accent_col, br_acc.put());

    auto* rs = sb_get_round_stroke(dc);
    // 60 railway ticks
    for (int i = 0; i < 60; ++i) {
        bool is_hr = (i % 5 == 0);
        float ang = (static_cast<float>(i) * 6.0f - 90.0f) * (kPi / 180.0f);
        float r_out = 98.0f * s;
        float r_in = (is_hr ? 89.0f : 93.0f) * s;
        auto* br = is_hr ? br_pri.get() : br_sec.get();
        if (br) {
            dc->DrawLine(
                D2D1::Point2F(cx + std::cos(ang) * r_in, cy + std::sin(ang) * r_in),
                D2D1::Point2F(cx + std::cos(ang) * r_out, cy + std::sin(ang) * r_out),
                br, (is_hr ? 2.1f : 1.0f) * s, rs
            );
        }
    }

    // 12 numerals
    for (int n = 1; n <= 12; ++n) {
        bool cardinal = (n % 3 == 0);
        float ang = (static_cast<float>(n) * 30.0f - 90.0f) * (kPi / 180.0f);
        float nx = cx + std::cos(ang) * 74.0f * s;
        float ny = cy + std::sin(ang) * 74.0f * s;
        float fs = (cardinal ? 15.5f : 13.0f) * s;
        D2D1_RECT_F nr = D2D1::RectF(nx - 22.0f * s, ny - 14.0f * s, nx + 22.0f * s, ny + 14.0f * s);
        sb_draw_text(dc, dwrite, std::to_wstring(n), L"Segoe UI", fs,
            cardinal ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_SEMI_BOLD,
            nr, sb_with_alpha(pal.text_primary, (cardinal ? 0.98f : 0.78f) * a),
            DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    // Date label at (110, 148)
    static constexpr const char* kShortEn[7] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
    static constexpr const char* kShortId[7] = { "MIN", "SEN", "SEL", "RAB", "KAM", "JUM", "SAB" };
    int wd = std::clamp(in.local_wday, 0, 6);
    char dbuf[24]{};
    std::snprintf(dbuf, sizeof(dbuf), "%s %d", is_id ? kShortId[wd] : kShortEn[wd], in.local_day);
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(dbuf), L"Segoe UI", 10.5f * s, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(cx - 48.0f * s, cy + 28.0f * s, cx + 48.0f * s, cy + 48.0f * s),
        accent_col, DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    D2D1_MATRIX_3X2_F saved{};
    dc->GetTransform(&saved);

    // Hour hand
    float hr_deg = static_cast<float>(in.local_hour % 12) * 30.0f + static_cast<float>(in.local_min) * 0.5f;
    dc->SetTransform(D2D1::Matrix3x2F::Rotation(hr_deg, D2D1::Point2F(cx, cy)) * saved);
    if (br_pri) {
        dc->DrawLine(D2D1::Point2F(cx, cy), D2D1::Point2F(cx, cy - 18.0f * s), br_pri.get(), 2.4f * s);
        dc->FillRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(cx - 3.3f * s, cy - 51.0f * s, cx + 3.3f * s, cy - 15.0f * s),
            3.3f * s, 3.3f * s), br_pri.get());
    }

    // Minute hand
    float min_deg = static_cast<float>(in.local_min) * 6.0f;
    dc->SetTransform(D2D1::Matrix3x2F::Rotation(min_deg, D2D1::Point2F(cx, cy)) * saved);
    if (br_pri) {
        dc->DrawLine(D2D1::Point2F(cx, cy), D2D1::Point2F(cx, cy - 20.0f * s), br_pri.get(), 2.2f * s);
        dc->FillRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(cx - 2.6f * s, cy - 76.0f * s, cx + 2.6f * s, cy - 18.0f * s),
            2.6f * s, 2.6f * s), br_pri.get());
    }

    // Second hand
    if (show_seconds && br_acc) {
        float sec_deg = static_cast<float>(in.local_sec) * 6.0f;
        dc->SetTransform(D2D1::Matrix3x2F::Rotation(sec_deg, D2D1::Point2F(cx, cy)) * saved);
        dc->DrawLine(D2D1::Point2F(cx, cy + 17.0f * s), D2D1::Point2F(cx, cy - 85.0f * s), br_acc.get(), 1.6f * s, rs);
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy + 17.0f * s), 2.2f * s, 2.2f * s), br_acc.get());
    }

    dc->SetTransform(saved);
    sb_fill_circle(dc, cx, cy, 4.6f * s, accent_col);
    sb_fill_circle(dc, cx, cy, 1.9f * s, D2D1::ColorF(0.0f, 0.0f, 0.0f, a));
}

void draw_standby_left_slot(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& slot_rect,
    const StandbyConfig& cfg,
    const StandbyDataState& data,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    bool show_rail,
    float slide_offset_y,
    std::vector<StandbyHitZone>& hits
) {
    if (!dc || !dwrite) return;
    float rail_cx = slot_rect.left + 16.0f;
    float rail_cy = (slot_rect.top + slot_rect.bottom) * 0.5f;
    if (show_rail) {
        draw_cycler_rail(dc, rail_cx, rail_cy, 4, static_cast<int>(cfg.left_widget),
            StandbyHitKind::LeftPrev, StandbyHitKind::LeftNext, StandbyHitKind::LeftSelectDot,
            pal, in, in.alpha * in.hud_alpha, hits);
    }

    D2D1_RECT_F wr = D2D1::RectF(slot_rect.left + 44.0f, slot_rect.top, slot_rect.right, slot_rect.bottom);
    float w = wr.right - wr.left;
    float h = wr.bottom - wr.top;
    float a = in.alpha;
    bool is_id = data.is_id_lang;

    D2D1_MATRIX_3X2_F saved{};
    dc->GetTransform(&saved);
    if (std::abs(slide_offset_y) > 0.1f) {
        dc->SetTransform(D2D1::Matrix3x2F::Translation(0.0f, slide_offset_y) * saved);
    }

    switch (cfg.left_widget) {
        case StandbyLeftWidget::ClockAnalog: {
            float max_d = std::min({ w, h, 680.0f });
            float cx = (wr.left + wr.right) * 0.5f;
            float cy = (wr.top + wr.bottom) * 0.5f;
            D2D1_RECT_F dr = D2D1::RectF(cx - max_d * 0.5f, cy - max_d * 0.5f, cx + max_d * 0.5f, cy + max_d * 0.5f);
            draw_standby_analog_clock(dc, dwrite, dr, cfg.show_seconds, pal, in, is_id);
            break;
        }
        case StandbyLeftWidget::ClockDigital: {
            float cy = (wr.top + wr.bottom) * 0.5f;
            float digit_fs = std::clamp(std::min(w * 0.28f, h * 0.30f), 68.0f, 176.0f);
            float date_fs = std::clamp(std::min(in.width * 0.015f, in.height * 0.025f), 14.5f, 21.0f);
            std::string dstr = sb_format_date_long(in, is_id, true);
            float top_row_y = cy - digit_fs * 0.78f;
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(dstr), L"Segoe UI", date_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(wr.left + 12.0f, top_row_y, wr.right - 96.0f, top_row_y + 30.0f),
                sb_with_alpha(pal.text_secondary, a));

            if (data.battery_present) {
                D2D1_COLOR_F bcol = (data.battery_charging && !pal.night)
                    ? sb_with_alpha(pal.green, a)
                    : sb_with_alpha(pal.text_secondary, a);
                sb_draw_battery_icon(dc, data.battery_percent, data.battery_charging,
                    wr.right - 72.0f, top_row_y + 15.0f, 25.0f, bcol, pal.night);
                char bbuf[16]{};
                std::snprintf(bbuf, sizeof(bbuf), "%d%%", data.battery_percent);
                sb_draw_text(dc, dwrite, sb_utf8_to_wide(bbuf), L"Segoe UI", 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(wr.right - 52.0f, top_row_y, wr.right - 8.0f, top_row_y + 30.0f), bcol);
            }

            int disp_h = cfg.use_24h ? in.local_hour : ((in.local_hour % 12 == 0) ? 12 : (in.local_hour % 12));
            char hh[8]{}, mm[8]{}, ss[8]{};
            std::snprintf(hh, sizeof(hh), "%02d", disp_h);
            std::snprintf(mm, sizeof(mm), "%02d", in.local_min);
            std::snprintf(ss, sizeof(ss), "%02d", in.local_sec);
            D2D1_COLOR_F num_col = sb_with_alpha(pal.night ? pal.text_primary : pal.accent, a);

            std::wstring whh = sb_utf8_to_wide(hh);
            std::wstring wmm = sb_utf8_to_wide(mm);
            float w_hh = sb_measure_text_width(dwrite, whh, L"Segoe UI", digit_fs, DWRITE_FONT_WEIGHT_BLACK);
            float w_co = sb_measure_text_width(dwrite, L":", L"Segoe UI", digit_fs, DWRITE_FONT_WEIGHT_BLACK);
            float w_mm = sb_measure_text_width(dwrite, wmm, L"Segoe UI", digit_fs, DWRITE_FONT_WEIGHT_BLACK);
            float x0 = wr.left + 12.0f;
            float num_top = cy - digit_fs * 0.55f;
            float num_bot = cy + digit_fs * 0.62f;

            sb_draw_text(dc, dwrite, whh, L"Segoe UI", digit_fs, DWRITE_FONT_WEIGHT_BLACK,
                D2D1::RectF(x0, num_top, x0 + w_hh + 10.0f, num_bot), num_col);
            bool step_colon = cfg.show_seconds && !in.deep_eco;
            float colon_a = (step_colon && (in.local_sec % 2 == 1)) ? 0.42f : 0.92f;
            sb_draw_text(dc, dwrite, L":", L"Segoe UI", digit_fs, DWRITE_FONT_WEIGHT_BLACK,
                D2D1::RectF(x0 + w_hh, num_top - 4.0f, x0 + w_hh + w_co + 10.0f, num_bot),
                sb_with_alpha(num_col, colon_a));
            sb_draw_text(dc, dwrite, wmm, L"Segoe UI", digit_fs, DWRITE_FONT_WEIGHT_BLACK,
                D2D1::RectF(x0 + w_hh + w_co, num_top, x0 + w_hh + w_co + w_mm + 10.0f, num_bot), num_col);

            float side_x = x0 + w_hh + w_co + w_mm + 16.0f;
            if (cfg.show_seconds) {
                float sec_fs = std::clamp(digit_fs * 0.28f, 22.0f, 46.0f);
                sb_draw_text(dc, dwrite, sb_utf8_to_wide(ss), L"Segoe UI", sec_fs, DWRITE_FONT_WEIGHT_BOLD,
                    D2D1::RectF(side_x, cy - sec_fs * 1.05f, wr.right, cy + 4.0f),
                    sb_with_alpha(pal.text_secondary, a));
            }
            if (!cfg.use_24h) {
                float ap_fs = std::clamp(digit_fs * 0.145f, 14.0f, 22.0f);
                sb_draw_text(dc, dwrite, (in.local_hour >= 12) ? L"PM" : L"AM", L"Segoe UI", ap_fs, DWRITE_FONT_WEIGHT_BOLD,
                    D2D1::RectF(side_x, cy + 6.0f, wr.right, cy + ap_fs * 1.8f),
                    sb_with_alpha(pal.text_secondary, a));
            }
            break;
        }
        case StandbyLeftWidget::Pomodoro: {
            float cx = (wr.left + wr.right) * 0.5f;
            float cy = (wr.top + wr.bottom) * 0.5f;
            std::string mode_lbl = "FOCUS";
            if (data.pomo_mode == "short_break") mode_lbl = is_id ? "ISTIRAHAT SINGKAT" : "SHORT BREAK";
            else if (data.pomo_mode == "long_break") mode_lbl = is_id ? "ISTIRAHAT PANJANG" : "LONG BREAK";
            else if (is_id) mode_lbl = "FOKUS";

            float ring_sz = std::clamp(std::min(w * 0.58f, h * 0.56f), 180.0f, 350.0f);
            float header_y = cy - ring_sz * 0.5f - 46.0f;
            std::wstring w_mode = sb_utf8_to_wide(mode_lbl);
            float mw = sb_measure_text_width(dwrite, w_mode, L"Segoe UI", 13.5f, DWRITE_FONT_WEIGHT_BOLD);
            float hx = cx - (mw + 24.0f) * 0.5f;
            sb_draw_icon(dc, StandbyIcon::Timer, hx + 8.0f, header_y + 12.0f, 16.0f, sb_with_alpha(pal.accent, a), 1.8f);
            sb_draw_text(dc, dwrite, w_mode, L"Segoe UI", 13.5f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(hx + 24.0f, header_y, hx + 28.0f + mw, header_y + 24.0f),
                sb_with_alpha(pal.text_secondary, a));

            float r = ring_sz * 0.4125f;
            float sw = ring_sz * 0.05f;
            sb_stroke_circle(dc, cx, cy, r, sb_with_alpha(pal.muted_chip_bg, a), sw);
            float prog = 1.0f - (static_cast<float>(data.pomo_remaining_sec) / static_cast<float>(std::max(1, data.pomo_total_sec)));
            prog = std::clamp(prog, 0.0f, 1.0f);
            draw_pomodoro_arc(dc, cx, cy, r, sw, prog, sb_with_alpha(pal.night ? pal.text_primary : pal.amber, a));

            float t_fs = std::clamp(ring_sz * 0.20f, 30.0f, 64.0f);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(sb_format_mmss(data.pomo_remaining_sec)), L"Segoe UI", t_fs,
                DWRITE_FONT_WEIGHT_BOLD, D2D1::RectF(cx - r, cy - t_fs * 0.65f, cx + r, cy + t_fs * 0.65f),
                sb_with_alpha(pal.text_primary, a), DWRITE_TEXT_ALIGNMENT_CENTER);

            float btn_y = cy + ring_sz * 0.5f + 22.0f;
            std::wstring w_btn = sb_utf8_to_wide(data.pomo_running ? (is_id ? "Jeda" : "Pause") : (is_id ? "Mulai" : "Start"));
            float bw = 54.0f + sb_measure_text_width(dwrite, w_btn, L"Segoe UI", 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
            float total_bw = bw + 12.0f + 36.0f;
            D2D1_RECT_F play_rc = D2D1::RectF(cx - total_bw * 0.5f, btn_y, cx - total_bw * 0.5f + bw, btn_y + 38.0f);
            D2D1_RECT_F rst_rc = D2D1::RectF(play_rc.right + 12.0f, btn_y + 1.0f, play_rc.right + 48.0f, btn_y + 37.0f);

            sb_fill_round_rect(dc, play_rc, 19.0f, sb_with_alpha(pal.night ? pal.text_primary : pal.amber, a));
            sb_draw_icon(dc, data.pomo_running ? StandbyIcon::Pause : StandbyIcon::Play,
                play_rc.left + 22.0f, (play_rc.top + play_rc.bottom) * 0.5f, 14.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, a), 1.8f);
            sb_draw_text(dc, dwrite, w_btn, L"Segoe UI", 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(play_rc.left + 34.0f, play_rc.top, play_rc.right - 12.0f, play_rc.bottom),
                D2D1::ColorF(0.0f, 0.0f, 0.0f, a));
            hits.push_back(StandbyHitZone{ play_rc, StandbyHitKind::PomoToggle, 0, "", 0.0 });

            sb_fill_circle(dc, (rst_rc.left + rst_rc.right) * 0.5f, (rst_rc.top + rst_rc.bottom) * 0.5f, 18.0f,
                sb_with_alpha(pal.control_bg, a));
            sb_draw_icon(dc, StandbyIcon::RotateCcw, (rst_rc.left + rst_rc.right) * 0.5f,
                (rst_rc.top + rst_rc.bottom) * 0.5f, 14.5f, sb_with_alpha(pal.text_primary, a), 1.7f);
            hits.push_back(StandbyHitZone{ rst_rc, StandbyHitKind::PomoReset, 0, "", 0.0 });
            break;
        }
        case StandbyLeftWidget::Todo: {
            float top_y = wr.top + 36.0f;
            std::wstring w_hdr = sb_utf8_to_wide(is_id ? "DAFTAR TUGAS" : "REMINDERS");
            sb_draw_text(dc, dwrite, w_hdr, L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(wr.left + 12.0f, top_y, wr.right - 80.0f, top_y + 24.0f),
                sb_with_alpha(pal.night ? pal.text_primary : pal.blue, a));
            char cbuf[24]{};
            std::snprintf(cbuf, sizeof(cbuf), "%d/%d", data.todo_done_count, data.todo_total_count);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(cbuf), L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(wr.right - 80.0f, top_y, wr.right - 12.0f, top_y + 24.0f),
                sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_TRAILING);

            if (data.todos.empty()) {
                float cy = (wr.top + wr.bottom) * 0.5f;
                sb_draw_text(dc, dwrite, sb_utf8_to_wide(is_id ? "Semua tugas selesai" : "All caught up"),
                    L"Segoe UI", 18.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(wr.left + 12.0f, cy - 26.0f, wr.right - 12.0f, cy),
                    sb_with_alpha(pal.text_primary, a), DWRITE_TEXT_ALIGNMENT_CENTER);
                sb_draw_text(dc, dwrite, sb_utf8_to_wide(is_id ? "Tambah tugas dari Notch atau Ctrl+Alt+T" : "Add tasks from Notch or Ctrl+Alt+T"),
                    L"Segoe UI", 13.5f, DWRITE_FONT_WEIGHT_REGULAR,
                    D2D1::RectF(wr.left + 12.0f, cy + 2.0f, wr.right - 12.0f, cy + 28.0f),
                    sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_CENTER);
            } else {
                float item_fs = std::clamp(std::min(in.width * 0.0155f, in.height * 0.026f), 15.5f, 22.0f);
                float row_y = top_y + 44.0f;
                float avail_h = std::max(240.0f, wr.bottom - row_y - 16.0f);
                float row_h = std::clamp(avail_h / 7.0f, 52.0f, 68.0f);
                size_t max_rows = std::clamp<size_t>(static_cast<size_t>(avail_h / row_h), 5, 8);
                size_t limit = std::min<size_t>(max_rows, data.todos.size());
                winrt::com_ptr<ID2D1SolidColorBrush> br_div;
                dc->CreateSolidColorBrush(sb_with_alpha(pal.card_border, a), br_div.put());
                for (size_t i = 0; i < limit; ++i) {
                    const auto& item = data.todos[i];
                    D2D1_RECT_F rrc = D2D1::RectF(wr.left + 12.0f, row_y, wr.right - 12.0f, row_y + row_h);
                    bool hov = pt_in_r(in.hover_x, in.hover_y, rrc);
                    float ra = a * (hov ? 1.0f : 0.90f);
                    sb_stroke_circle(dc, rrc.left + 10.0f, row_y + row_h * 0.5f, 9.5f, sb_with_alpha(pal.text_secondary, ra), 1.6f);
                    sb_draw_text(dc, dwrite, sb_utf8_to_wide(item.text), L"Segoe UI", item_fs, DWRITE_FONT_WEIGHT_MEDIUM,
                        D2D1::RectF(rrc.left + 32.0f, row_y, rrc.right, row_y + row_h),
                        sb_with_alpha(pal.text_primary, ra));
                    if (br_div) {
                        dc->DrawLine(D2D1::Point2F(rrc.left, row_y + row_h), D2D1::Point2F(rrc.right, row_y + row_h), br_div.get(), 1.0f);
                    }
                    hits.push_back(StandbyHitZone{ rrc, StandbyHitKind::TodoToggle, static_cast<int>(i), item.id, 0.0 });
                    row_y += row_h;
                }
            }
            break;
        }
    }

    dc->SetTransform(saved);
}

} // namespace gili
