#include "widgets/clock_widget.h"
#include "core/i18n.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cwchar>

namespace gili {

namespace {

constexpr float kPiClock = 3.14159265358979323846f;

D2D1_COLOR_F srgba(float r, float g, float b, float a) {
    return D2D1::ColorF(r, g, b, a);
}

winrt::com_ptr<IDWriteTextFormat> create_fmt(
    IDWriteFactory* dw,
    const wchar_t* family,
    DWRITE_FONT_WEIGHT weight,
    float size,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_CENTER
) {
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (!dw) return fmt;
    if (SUCCEEDED(dw->CreateTextFormat(
            family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            size, L"en-US", fmt.put())) && fmt) {
        fmt->SetTextAlignment(align);
        fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    }
    return fmt;
}

void draw_analog_dial(
    ID2D1DeviceContext* dc,
    float dcx,
    float dcy,
    float dial_r,
    const SYSTEMTIME& st,
    ID2D1Brush* ink,
    ID2D1Brush* sub_ink,
    ID2D1Brush* accent,
    bool is_light,
    bool draw_ticks_and_seconds,
    ID2D1StrokeStyle* round_stroke
) {
    winrt::com_ptr<ID2D1SolidColorBrush> dfill;
    D2D1_COLOR_F fc = is_light
        ? srgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.085f)
        : srgba(1.0f, 1.0f, 1.0f, 0.095f);
    if (SUCCEEDED(dc->CreateSolidColorBrush(fc, dfill.put())) && dfill) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dcx, dcy), dial_r, dial_r), dfill.get());
    }
    if (ink) {
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(dcx, dcy), dial_r, dial_r), ink, 1.35f);
    }

    if (draw_ticks_and_seconds && sub_ink) {
        for (int i = 0; i < 4; ++i) {
            float a = static_cast<float>(i) * (kPiClock * 0.5f);
            float r0 = dial_r - 2.6f;
            float r1 = dial_r - 1.2f;
            dc->DrawLine(
                D2D1::Point2F(dcx + std::cos(a) * r0, dcy + std::sin(a) * r0),
                D2D1::Point2F(dcx + std::cos(a) * r1, dcy + std::sin(a) * r1),
                sub_ink, 1.15f, round_stroke
            );
        }
    }

    const float min_ang = (static_cast<float>(st.wMinute) / 60.0f) * 2.0f * kPiClock - kPiClock * 0.5f;
    const float hr_ang = ((static_cast<float>(st.wHour % 12) + static_cast<float>(st.wMinute) / 60.0f) / 12.0f) * 2.0f * kPiClock - kPiClock * 0.5f;

    if (ink) {
        dc->DrawLine(
            D2D1::Point2F(dcx, dcy),
            D2D1::Point2F(dcx + std::cos(hr_ang) * (dial_r * 0.48f), dcy + std::sin(hr_ang) * (dial_r * 0.48f)),
            ink, 1.6f, round_stroke
        );
    }

    ID2D1Brush* min_br = draw_ticks_and_seconds ? ink : (accent ? accent : ink);
    if (min_br) {
        dc->DrawLine(
            D2D1::Point2F(dcx, dcy),
            D2D1::Point2F(dcx + std::cos(min_ang) * (dial_r * 0.72f), dcy + std::sin(min_ang) * (dial_r * 0.72f)),
            min_br, 1.35f, round_stroke
        );
    }

    if (draw_ticks_and_seconds) {
        const float sec_ang = (static_cast<float>(st.wSecond) / 60.0f) * 2.0f * kPiClock - kPiClock * 0.5f;
        ID2D1Brush* sec_br = accent ? accent : ink;
        if (sec_br) {
            dc->DrawLine(
                D2D1::Point2F(dcx, dcy),
                D2D1::Point2F(dcx + std::cos(sec_ang) * (dial_r * 0.78f), dcy + std::sin(sec_ang) * (dial_r * 0.78f)),
                sec_br, 1.0f, round_stroke
            );
        }
    }

    ID2D1Brush* pin_br = accent ? accent : ink;
    if (pin_br) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dcx, dcy), 1.35f, 1.35f), pin_br);
    }
}

} // namespace

void ClockWidgetRenderer::init(IDWriteFactory* dw) {
    if (!dw || time_fmt_) return;
    time_fmt_ = create_fmt(dw, L"Segoe UI Variable Text", DWRITE_FONT_WEIGHT_SEMI_BOLD, 12.5f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    large_fmt_ = create_fmt(dw, L"Segoe UI Variable Text", DWRITE_FONT_WEIGHT_SEMI_BOLD, 14.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    date_fmt_ = create_fmt(dw, L"Segoe UI Variable Text", DWRITE_FONT_WEIGHT_REGULAR, 10.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    seconds_fmt_ = create_fmt(dw, L"Segoe UI Variable Text", DWRITE_FONT_WEIGHT_SEMI_BOLD, 9.6f, DWRITE_TEXT_ALIGNMENT_LEADING);
    badge_top_fmt_ = create_fmt(dw, L"Segoe UI Variable Text", DWRITE_FONT_WEIGHT_BOLD, 6.8f, DWRITE_TEXT_ALIGNMENT_CENTER);
    badge_num_fmt_ = create_fmt(dw, L"Segoe UI Variable Text", DWRITE_FONT_WEIGHT_BOLD, 10.5f, DWRITE_TEXT_ALIGNMENT_CENTER);
    flip_fmt_ = create_fmt(dw, L"Segoe UI Variable Text", DWRITE_FONT_WEIGHT_BOLD, 12.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    serif_fmt_ = create_fmt(dw, L"Georgia", DWRITE_FONT_WEIGHT_SEMI_BOLD, 13.8f, DWRITE_TEXT_ALIGNMENT_CENTER);
    mono_fmt_ = create_fmt(dw, L"Consolas", DWRITE_FONT_WEIGHT_SEMI_BOLD, 11.4f, DWRITE_TEXT_ALIGNMENT_CENTER);
}

void ClockWidgetRenderer::reset() {
    time_fmt_ = nullptr;
    large_fmt_ = nullptr;
    date_fmt_ = nullptr;
    seconds_fmt_ = nullptr;
    badge_top_fmt_ = nullptr;
    badge_num_fmt_ = nullptr;
    flip_fmt_ = nullptr;
    serif_fmt_ = nullptr;
    mono_fmt_ = nullptr;
}

void ClockWidgetRenderer::draw(
    ID2D1DeviceContext* dc,
    const RectF& r,
    ID2D1Brush* ink,
    ID2D1Brush* sub_ink,
    ID2D1Brush* accent,
    const NavbarConfig& cfg,
    bool hovered,
    bool is_light,
    ID2D1StrokeStyle* round_stroke
) {
    if (!dc || !time_fmt_ || !date_fmt_) return;
    dc->PushAxisAlignedClip(D2D1::RectF(r.x, r.y, r.x + r.width, r.y + r.height), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    struct ClipPop {
        ID2D1DeviceContext* dc;
        ~ClipPop() { if (dc) dc->PopAxisAlignedClip(); }
    } clip_guard{ dc };
    SYSTEMTIME st{};
    GetLocalTime(&st);

    const unsigned h12 = (st.wHour % 12 == 0) ? 12u : (st.wHour % 12);
    const unsigned disp_h = cfg.clock_24h ? st.wHour : h12;
    const wchar_t* ampm = st.wHour >= 12 ? L"PM" : L"AM";

    wchar_t time_buf[32]{};
    wchar_t hm_only_buf[16]{};
    std::swprintf(hm_only_buf, 16, cfg.clock_24h ? L"%02u:%02u" : L"%u:%02u", disp_h, st.wMinute);
    if (cfg.clock_24h) {
        std::swprintf(time_buf, 32, L"%02u:%02u", st.wHour, st.wMinute);
    } else {
        std::swprintf(time_buf, 32, L"%u:%02u %ls", h12, st.wMinute, ampm);
    }

    if (cfg.is_vertical()) {
        if (cfg.clock_style == ClockDisplayStyle::AnalogOnly) {
            const float dial_r = std::clamp(std::min(r.width, r.height) * 0.34f, 9.0f, 13.0f);
            draw_analog_dial(dc, r.x + r.width * 0.5f, r.y + r.height * 0.5f, dial_r, st, ink, sub_ink, accent, is_light, true, round_stroke);
            return;
        }
        time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        dc->DrawTextW(hm_only_buf, static_cast<UINT32>(wcslen(hm_only_buf)), time_fmt_.get(),
            D2D1::RectF(r.x, r.y, r.x + r.width, r.y + r.height), ink);
        time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
        return;
    }

    static const wchar_t* kDaysEn[7] = { L"Sun", L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat" };
    static const wchar_t* kDaysId[7] = { L"Min", L"Sen", L"Sel", L"Rab", L"Kam", L"Jum", L"Sab" };
    static const wchar_t* kDaysUpperEn[7] = { L"SUN", L"MON", L"TUE", L"WED", L"THU", L"FRI", L"SAT" };
    static const wchar_t* kDaysUpperId[7] = { L"MIN", L"SEN", L"SEL", L"RAB", L"KAM", L"JUM", L"SAB" };
    static const wchar_t* kMonthsEn[12] = { L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun", L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec" };
    static const wchar_t* kMonthsId[12] = { L"Jan", L"Feb", L"Mar", L"Apr", L"Mei", L"Jun", L"Jul", L"Agu", L"Sep", L"Okt", L"Nov", L"Des" };
    static const wchar_t* kMonthsUpperEn[12] = { L"JAN", L"FEB", L"MAR", L"APR", L"MAY", L"JUN", L"JUL", L"AUG", L"SEP", L"OCT", L"NOV", L"DEC" };
    static const wchar_t* kMonthsUpperId[12] = { L"JAN", L"FEB", L"MAR", L"APR", L"MEI", L"JUN", L"JUL", L"AGU", L"SEP", L"OKT", L"NOV", L"DES" };

    const bool id_ui = is_id_ui();
    const size_t dow = static_cast<size_t>(st.wDayOfWeek % 7);
    const size_t mon_i = static_cast<size_t>((st.wMonth >= 1 && st.wMonth <= 12) ? (st.wMonth - 1) : 0);
    const wchar_t* day_str = (id_ui ? kDaysId : kDaysEn)[dow];
    const wchar_t* day_up = (id_ui ? kDaysUpperId : kDaysUpperEn)[dow];
    const wchar_t* mon_str = (id_ui ? kMonthsId : kMonthsEn)[mon_i];
    const wchar_t* mon_up = (id_ui ? kMonthsUpperId : kMonthsUpperEn)[mon_i];

    wchar_t date_buf[32]{};
    std::swprintf(date_buf, 32, L"%ls, %u %ls", day_str, st.wDay, mon_str);
    wchar_t short_date_buf[24]{};
    std::swprintf(short_date_buf, 24, L"%ls %u", day_str, st.wDay);

    const float cy = r.y + r.height * 0.5f;

    switch (cfg.clock_style) {
        case ClockDisplayStyle::ClockOnly: {
            IDWriteTextFormat* fmt = large_fmt_ ? large_fmt_.get() : time_fmt_.get();
            dc->DrawTextW(time_buf, static_cast<UINT32>(wcslen(time_buf)), fmt,
                D2D1::RectF(r.x + 2.0f, r.y, r.x + r.width - 2.0f, r.y + r.height), ink);
            return;
        }

        case ClockDisplayStyle::Inline: {
            wchar_t combined[64]{};
            std::swprintf(combined, 64, L"%ls · %ls", time_buf, short_date_buf);
            time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            dc->DrawTextW(combined, static_cast<UINT32>(wcslen(combined)), time_fmt_.get(),
                D2D1::RectF(r.x + 3.0f, r.y, r.x + r.width - 3.0f, r.y + r.height), ink);
            time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            return;
        }

        case ClockDisplayStyle::Pill: {
            const float ph = std::clamp(r.height - 6.0f, 26.0f, 34.0f);
            const float py = cy - ph * 0.5f;
            const D2D1_RECT_F pr = D2D1::RectF(r.x + 2.0f, py, r.x + r.width - 2.0f, py + ph);
            const float rad = ph * 0.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> pbg, pbd;
            D2D1_COLOR_F bgc = is_light
                ? srgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, hovered ? 0.12f : 0.075f)
                : srgba(1.0f, 1.0f, 1.0f, hovered ? 0.15f : 0.095f);
            D2D1_COLOR_F bdc = is_light
                ? srgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, hovered ? 0.20f : 0.12f)
                : srgba(1.0f, 1.0f, 1.0f, hovered ? 0.24f : 0.14f);
            if (SUCCEEDED(dc->CreateSolidColorBrush(bgc, pbg.put())) && pbg) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(pr, rad, rad), pbg.get());
            }
            if (SUCCEEDED(dc->CreateSolidColorBrush(bdc, pbd.put())) && pbd) {
                dc->DrawRoundedRectangle(D2D1::RoundedRect(pr, rad, rad), pbd.get(), 1.0f);
            }
            time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            date_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            dc->DrawTextW(time_buf, static_cast<UINT32>(wcslen(time_buf)), time_fmt_.get(),
                D2D1::RectF(pr.left + 4.0f, cy - 13.5f, pr.right - 4.0f, cy + 1.0f), ink);
            dc->DrawTextW(short_date_buf, static_cast<UINT32>(wcslen(short_date_buf)), date_fmt_.get(),
                D2D1::RectF(pr.left + 4.0f, cy + 0.5f, pr.right - 4.0f, cy + 13.0f), sub_ink);
            time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            date_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            return;
        }

        case ClockDisplayStyle::AnalogDigital: {
            const float dial_r = std::clamp(r.height * 0.24f, 7.5f, 9.5f);
            const float dcx = r.x + dial_r + 5.0f;
            draw_analog_dial(dc, dcx, cy, dial_r, st, ink, sub_ink, accent, is_light, false, round_stroke);
            time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            dc->DrawTextW(time_buf, static_cast<UINT32>(wcslen(time_buf)), time_fmt_.get(),
                D2D1::RectF(dcx + dial_r + 6.0f, r.y, r.x + r.width - 3.0f, r.y + r.height), ink);
            time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            return;
        }

        case ClockDisplayStyle::WithSeconds: {
            wchar_t sec_buf[16]{};
            if (cfg.clock_24h) {
                std::swprintf(sec_buf, 16, L":%02u", st.wSecond);
            } else {
                std::swprintf(sec_buf, 16, L":%02u %ls", st.wSecond, ampm);
            }
            const float sec_w = cfg.clock_24h ? 21.0f : 38.0f;
            const float right_edge = r.x + r.width - 5.0f;
            dc->DrawTextW(hm_only_buf, static_cast<UINT32>(wcslen(hm_only_buf)), time_fmt_.get(),
                D2D1::RectF(r.x, cy - 15.5f, right_edge - sec_w, cy + 1.0f), ink);
            if (seconds_fmt_) {
                ID2D1Brush* sec_br = accent ? accent : sub_ink;
                dc->DrawTextW(sec_buf, static_cast<UINT32>(wcslen(sec_buf)), seconds_fmt_.get(),
                    D2D1::RectF(right_edge - sec_w + 1.0f, cy - 13.5f, right_edge + 2.0f, cy + 1.0f), sec_br);
            }
            dc->DrawTextW(date_buf, static_cast<UINT32>(wcslen(date_buf)), date_fmt_.get(),
                D2D1::RectF(r.x, cy + 0.5f, right_edge, cy + 14.5f), sub_ink);
            return;
        }

        case ClockDisplayStyle::SplitBadge: {
            const float bw = 24.0f;
            const float bh = 25.0f;
            const float bx = r.x + 5.0f;
            const float by = cy - bh * 0.5f;
            const D2D1_RECT_F brc = D2D1::RectF(bx, by, bx + bw, by + bh);
            const D2D1_ROUNDED_RECT brr = D2D1::RoundedRect(brc, 5.5f, 5.5f);

            winrt::com_ptr<ID2D1SolidColorBrush> card_bg, card_bd, white_br;
            D2D1_COLOR_F cbg = is_light
                ? srgba(1.0f, 1.0f, 1.0f, 0.85f)
                : srgba(1.0f, 1.0f, 1.0f, 0.09f);
            D2D1_COLOR_F cbd = is_light
                ? srgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.14f)
                : srgba(1.0f, 1.0f, 1.0f, 0.16f);
            dc->CreateSolidColorBrush(cbg, card_bg.put());
            dc->CreateSolidColorBrush(cbd, card_bd.put());
            dc->CreateSolidColorBrush(srgba(1.0f, 1.0f, 1.0f, 0.98f), white_br.put());

            if (card_bg) dc->FillRoundedRectangle(brr, card_bg.get());
            if (accent) {
                dc->PushAxisAlignedClip(D2D1::RectF(bx, by, bx + bw, by + 9.2f), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                dc->FillRoundedRectangle(brr, accent);
                dc->PopAxisAlignedClip();
            }
            if (card_bd) dc->DrawRoundedRectangle(brr, card_bd.get(), 0.95f);

            if (badge_top_fmt_ && white_br) {
                dc->DrawTextW(mon_up, static_cast<UINT32>(wcslen(mon_up)), badge_top_fmt_.get(),
                    D2D1::RectF(bx, by - 0.5f, bx + bw, by + 9.5f), white_br.get());
            }
            wchar_t day_num[8]{};
            std::swprintf(day_num, 8, L"%u", st.wDay);
            if (badge_num_fmt_) {
                dc->DrawTextW(day_num, static_cast<UINT32>(wcslen(day_num)), badge_num_fmt_.get(),
                    D2D1::RectF(bx, by + 8.5f, bx + bw, by + bh), ink);
            }

            const float tx = bx + bw + 6.5f;
            time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            date_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            dc->DrawTextW(time_buf, static_cast<UINT32>(wcslen(time_buf)), time_fmt_.get(),
                D2D1::RectF(tx, cy - 14.5f, r.x + r.width - 3.0f, cy + 1.0f), ink);
            dc->DrawTextW(day_up, static_cast<UINT32>(wcslen(day_up)), date_fmt_.get(),
                D2D1::RectF(tx, cy + 0.5f, r.x + r.width - 3.0f, cy + 14.0f), sub_ink);
            time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            date_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            return;
        }

        case ClockDisplayStyle::AnalogOnly: {
            const float dial_r = std::clamp(r.height * 0.31f, 10.5f, 13.5f);
            draw_analog_dial(dc, r.x + r.width * 0.5f, cy, dial_r, st, ink, sub_ink, accent, is_light, true, round_stroke);
            return;
        }

        case ClockDisplayStyle::FlipTiles: {
            wchar_t hh_buf[8]{};
            wchar_t mm_buf[8]{};
            std::swprintf(hh_buf, 8, L"%02u", disp_h);
            std::swprintf(mm_buf, 8, L"%02u", st.wMinute);

            const float tw = 24.0f;
            const float th = 24.0f;
            const float colon_w = 7.0f;
            const float ampm_w = cfg.clock_24h ? 0.0f : 18.0f;
            const float total_w = tw * 2.0f + colon_w + ampm_w;
            const float x0 = r.x + (r.width - total_w) * 0.5f;
            const float ty = cy - th * 0.5f;

            winrt::com_ptr<ID2D1SolidColorBrush> tbg, tbd, split_br;
            D2D1_COLOR_F bgc = is_light
                ? srgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, hovered ? 0.13f : 0.09f)
                : srgba(1.0f, 1.0f, 1.0f, hovered ? 0.15f : 0.11f);
            D2D1_COLOR_F bdc = is_light
                ? srgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.15f)
                : srgba(1.0f, 1.0f, 1.0f, 0.16f);
            D2D1_COLOR_F spc = is_light
                ? srgba(0.0f, 0.0f, 0.0f, 0.16f)
                : srgba(0.0f, 0.0f, 0.0f, 0.44f);
            dc->CreateSolidColorBrush(bgc, tbg.put());
            dc->CreateSolidColorBrush(bdc, tbd.put());
            dc->CreateSolidColorBrush(spc, split_br.put());

            auto draw_tile = [&](float tx, const wchar_t* digits) {
                D2D1_RECT_F trc = D2D1::RectF(tx, ty, tx + tw, ty + th);
                D2D1_ROUNDED_RECT trr = D2D1::RoundedRect(trc, 5.5f, 5.5f);
                if (tbg) dc->FillRoundedRectangle(trr, tbg.get());
                if (tbd) dc->DrawRoundedRectangle(trr, tbd.get(), 0.9f);
                if (flip_fmt_) {
                    dc->DrawTextW(digits, static_cast<UINT32>(wcslen(digits)), flip_fmt_.get(), trc, ink);
                }
                if (split_br) {
                    dc->DrawLine(D2D1::Point2F(tx + 1.0f, cy), D2D1::Point2F(tx + tw - 1.0f, cy), split_br.get(), 0.9f);
                }
            };

            draw_tile(x0, hh_buf);
            ID2D1Brush* col_br = accent ? accent : ink;
            if (col_br) {
                float cx_col = x0 + tw + colon_w * 0.5f;
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx_col, cy - 3.2f), 1.25f, 1.25f), col_br);
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx_col, cy + 3.2f), 1.25f, 1.25f), col_br);
            }
            draw_tile(x0 + tw + colon_w, mm_buf);

            if (!cfg.clock_24h && seconds_fmt_) {
                dc->DrawTextW(ampm, static_cast<UINT32>(wcslen(ampm)), seconds_fmt_.get(),
                    D2D1::RectF(x0 + tw * 2.0f + colon_w + 3.0f, ty, x0 + total_w + 4.0f, ty + th), sub_ink);
            }
            return;
        }

        case ClockDisplayStyle::DayPill: {
            const float pw = 29.0f;
            const float ph = 15.0f;
            const float px = r.x + 5.0f;
            const float py = cy - ph * 0.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> white_br;
            dc->CreateSolidColorBrush(srgba(1.0f, 1.0f, 1.0f, 0.98f), white_br.put());
            if (accent) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(px, py, px + pw, py + ph), 5.0f, 5.0f), accent);
            }
            if (badge_top_fmt_ && white_br) {
                dc->DrawTextW(day_up, static_cast<UINT32>(wcslen(day_up)), badge_top_fmt_.get(),
                    D2D1::RectF(px, py, px + pw, py + ph), white_br.get());
            }
            wchar_t dm_buf[16]{};
            std::swprintf(dm_buf, 16, L"%u %ls", st.wDay, mon_str);
            const float tx = px + pw + 6.5f;
            time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            date_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            dc->DrawTextW(time_buf, static_cast<UINT32>(wcslen(time_buf)), time_fmt_.get(),
                D2D1::RectF(tx, cy - 14.5f, r.x + r.width - 3.0f, cy + 1.0f), ink);
            dc->DrawTextW(dm_buf, static_cast<UINT32>(wcslen(dm_buf)), date_fmt_.get(),
                D2D1::RectF(tx, cy + 0.5f, r.x + r.width - 3.0f, cy + 14.0f), sub_ink);
            time_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            date_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            return;
        }

        case ClockDisplayStyle::Editorial: {
            wchar_t ed_date[32]{};
            std::swprintf(ed_date, 32, L"%ls · %u %ls", day_up, st.wDay, mon_up);
            IDWriteTextFormat* tf = serif_fmt_ ? serif_fmt_.get() : time_fmt_.get();
            dc->DrawTextW(time_buf, static_cast<UINT32>(wcslen(time_buf)), tf,
                D2D1::RectF(r.x + 2.0f, cy - 16.0f, r.x + r.width - 2.0f, cy + 2.0f), ink);
            if (badge_top_fmt_) {
                dc->DrawTextW(ed_date, static_cast<UINT32>(wcslen(ed_date)), badge_top_fmt_.get(),
                    D2D1::RectF(r.x + 2.0f, cy + 2.0f, r.x + r.width - 2.0f, cy + 15.0f), sub_ink);
            }
            return;
        }

        case ClockDisplayStyle::MonoCode: {
            wchar_t mono_buf[24]{};
            if (cfg.clock_24h) {
                std::swprintf(mono_buf, 24, L"%02u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
            } else {
                std::swprintf(mono_buf, 24, L"%02u:%02u:%02u %ls", h12, st.wMinute, st.wSecond, ampm);
            }
            const float ch = std::clamp(r.height - 10.0f, 22.0f, 28.0f);
            const D2D1_RECT_F crc = D2D1::RectF(r.x + 3.0f, cy - ch * 0.5f, r.x + r.width - 3.0f, cy + ch * 0.5f);
            const D2D1_ROUNDED_RECT crr = D2D1::RoundedRect(crc, 6.0f, 6.0f);
            winrt::com_ptr<ID2D1SolidColorBrush> cbg, cbd;
            D2D1_COLOR_F bgc = is_light
                ? srgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, hovered ? 0.11f : 0.065f)
                : srgba(1.0f, 1.0f, 1.0f, hovered ? 0.12f : 0.075f);
            D2D1_COLOR_F bdc = is_light
                ? srgba(15.0f / 255.0f, 23.0f / 255.0f, 42.0f / 255.0f, 0.16f)
                : srgba(1.0f, 1.0f, 1.0f, 0.16f);
            if (SUCCEEDED(dc->CreateSolidColorBrush(bgc, cbg.put())) && cbg) {
                dc->FillRoundedRectangle(crr, cbg.get());
            }
            if (SUCCEEDED(dc->CreateSolidColorBrush(bdc, cbd.put())) && cbd) {
                dc->DrawRoundedRectangle(crr, cbd.get(), 1.0f);
            }
            // Small live status indicator bar on left edge of mono readout
            if (accent) {
                dc->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(crc.left + 4.5f, cy - 5.0f, crc.left + 6.5f, cy + 5.0f), 1.0f, 1.0f),
                    accent
                );
            }
            IDWriteTextFormat* mf = mono_fmt_ ? mono_fmt_.get() : time_fmt_.get();
            dc->DrawTextW(mono_buf, static_cast<UINT32>(wcslen(mono_buf)), mf,
                D2D1::RectF(crc.left + 8.0f, crc.top, crc.right - 3.0f, crc.bottom), ink);
            return;
        }

        case ClockDisplayStyle::Stacked:
        default: {
            dc->DrawTextW(time_buf, static_cast<UINT32>(wcslen(time_buf)), time_fmt_.get(),
                D2D1::RectF(r.x, cy - 15.5f, r.x + r.width - 5.0f, cy + 1.0f), ink);
            dc->DrawTextW(date_buf, static_cast<UINT32>(wcslen(date_buf)), date_fmt_.get(),
                D2D1::RectF(r.x, cy + 0.5f, r.x + r.width - 5.0f, cy + 14.5f), sub_ink);
            return;
        }
    }
}

} // namespace gili
