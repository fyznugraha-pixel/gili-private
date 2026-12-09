#include "notch/notch_todo_calendar.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <winrt/base.h>

#include <algorithm>
#include <cstdio>

namespace gili {

namespace {

std::wstring utf8_to_wide_cal(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

bool pt_in_cal(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

int days_in_month(int year, int month) {
    static const int kDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int d = kDays[(month - 1) % 12];
    if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0))) d = 29;
    return d;
}

// Sakamoto algorithm: returns 0 = Mon .. 6 = Sun
int first_weekday_mon0(int y, int m) {
    static const int t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    int yy = (m < 3) ? (y - 1) : y;
    int sun0 = (yy + yy / 4 - yy / 100 + yy / 400 + t[m - 1] + 1) % 7;
    return (sun0 + 6) % 7;
}

const wchar_t* month_name_w(int m) {
    static const wchar_t* kMId[12] = {
        L"Jan", L"Feb", L"Mar", L"Apr", L"Mei", L"Jun",
        L"Jul", L"Agu", L"Sep", L"Okt", L"Nov", L"Des"
    };
    static const wchar_t* kMEn[12] = {
        L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun",
        L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec"
    };
    return (is_id_ui() ? kMId : kMEn)[(m - 1 + 12) % 12];
}

struct CalRects {
    D2D1_RECT_F btn_back{};
    D2D1_RECT_F summary_pill{};
    D2D1_RECT_F btn_remove{};
    D2D1_RECT_F btn_save{};
    D2D1_RECT_F cal_card{};
    D2D1_RECT_F btn_prev_m{};
    D2D1_RECT_F btn_next_m{};
    D2D1_RECT_F grid_area{};
    D2D1_RECT_F preset_today{};
    D2D1_RECT_F preset_tomorrow{};
    D2D1_RECT_F preset_weekend{};
    D2D1_RECT_F preset_nextweek{};
    D2D1_RECT_F time_pill{};
    D2D1_RECT_F btn_m15{};
    D2D1_RECT_F btn_p15{};
    D2D1_RECT_F rem_ontime{};
    D2D1_RECT_F rem_10m{};
    D2D1_RECT_F rem_1h{};
    D2D1_RECT_F btn_repeat{};
};

CalRects compute_cal_rects(const D2D1_RECT_F& rc) {
    CalRects r{};
    float left = rc.left + 12.0f;
    float right = rc.right - 12.0f;
    float top = rc.top + 2.0f;

    // Header Row (h = 26)
    r.btn_back = D2D1::RectF(left, top, left + 26.0f, top + 26.0f);
    r.btn_save = D2D1::RectF(right - 56.0f, top, right, top + 26.0f);
    r.btn_remove = D2D1::RectF(r.btn_save.left - 64.0f, top, r.btn_save.left - 6.0f, top + 26.0f);
    r.summary_pill = D2D1::RectF(r.btn_remove.left - 148.0f, top, r.btn_remove.left - 6.0f, top + 26.0f);

    // Body: Left Calendar (238px) + Right Options
    float body_top = top + 32.0f;
    float body_bot = rc.bottom - 2.0f;
    r.cal_card = D2D1::RectF(left, body_top, left + 238.0f, body_bot);
    r.btn_next_m = D2D1::RectF(r.cal_card.right - 26.0f, body_top + 6.0f, r.cal_card.right - 6.0f, body_top + 26.0f);
    r.btn_prev_m = D2D1::RectF(r.btn_next_m.left - 22.0f, body_top + 6.0f, r.btn_next_m.left - 2.0f, body_top + 26.0f);
    r.grid_area = D2D1::RectF(r.cal_card.left + 8.0f, body_top + 42.0f, r.cal_card.right - 8.0f, body_bot - 6.0f);

    float rx = r.cal_card.right + 14.0f;
    float rw = right - rx;
    float pw = (rw - 6.0f) * 0.5f;
    r.preset_today = D2D1::RectF(rx, body_top, rx + pw, body_top + 26.0f);
    r.preset_tomorrow = D2D1::RectF(rx + pw + 6.0f, body_top, right, body_top + 26.0f);
    r.preset_weekend = D2D1::RectF(rx, body_top + 31.0f, rx + pw, body_top + 57.0f);
    r.preset_nextweek = D2D1::RectF(rx + pw + 6.0f, body_top + 31.0f, right, body_top + 57.0f);

    float time_top = body_top + 68.0f;
    r.btn_p15 = D2D1::RectF(right - 46.0f, time_top, right, time_top + 30.0f);
    r.btn_m15 = D2D1::RectF(r.btn_p15.left - 50.0f, time_top, r.btn_p15.left - 4.0f, time_top + 30.0f);
    r.time_pill = D2D1::RectF(rx, time_top, r.btn_m15.left - 6.0f, time_top + 30.0f);

    float rem_top = time_top + 38.0f;
    r.rem_ontime = D2D1::RectF(rx, rem_top, rx + 62.0f, rem_top + 24.0f);
    r.rem_10m = D2D1::RectF(r.rem_ontime.right + 5.0f, rem_top, r.rem_ontime.right + 51.0f, rem_top + 24.0f);
    r.rem_1h = D2D1::RectF(r.rem_10m.right + 5.0f, rem_top, r.rem_10m.right + 45.0f, rem_top + 24.0f);
    r.btn_repeat = D2D1::RectF(r.rem_1h.right + 6.0f, rem_top, right, rem_top + 24.0f);

    return r;
}

} // namespace

void todo_calendar_step_minutes(NotchTodoCalendarState& cal, int delta_min) {
    int total = (cal.sel_hour * 60 + cal.sel_minute + delta_min + 1440) % 1440;
    cal.sel_hour = total / 60;
    cal.sel_minute = total % 60;
}

void todo_calendar_apply_preset(NotchTodoCalendarState& cal, int preset_idx) {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    int y = st.wYear, m = st.wMonth, d = st.wDay;
    int add = 0;
    if (preset_idx == 1) add = 1;
    else if (preset_idx == 2) add = (st.wDayOfWeek == 6) ? 7 : ((6 - st.wDayOfWeek + 7) % 7);
    else if (preset_idx == 3) add = ((1 - st.wDayOfWeek + 7) % 7) == 0 ? 7 : ((1 - st.wDayOfWeek + 7) % 7);
    d += add;
    while (d > days_in_month(y, m)) {
        d -= days_in_month(y, m);
        m++;
        if (m > 12) { m = 1; y++; }
    }
    cal.sel_year = y; cal.sel_month = m; cal.sel_day = d;
    cal.view_year = y; cal.view_month = m;
}

void draw_notch_todo_calendar_view(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchTodoState& st,
    const NotchTodoInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;
    CalRects r = compute_cal_rects(content_rect);
    const auto& cal = st.calendar;

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.32f, 0.36f, 0.44f, alpha) : D2D1::ColorF(0.631f, 0.631f, 0.667f, alpha);
    D2D1_COLOR_F card_c = is_light ? D2D1::ColorF(0, 0, 0, 0.055f * alpha) : D2D1::ColorF(0.063f, 0.063f, 0.082f, alpha);
    D2D1_COLOR_F brd_c = is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(0.118f, 0.118f, 0.145f, alpha);
    D2D1_COLOR_F btn_c = is_light ? D2D1::ColorF(0, 0, 0, 0.075f * alpha) : D2D1::ColorF(0.090f, 0.090f, 0.110f, alpha);
    D2D1_COLOR_F blue = D2D1::ColorF(0.22f, 0.51f, 0.96f, alpha);
    D2D1_COLOR_F blue_soft = D2D1::ColorF(0.22f, 0.51f, 0.96f, 0.16f * alpha);

    // Header Row: [ < ]  Title  [ Bell Summary ]  [ Remove ]  [ Save ]
    {
        winrt::com_ptr<ID2D1SolidColorBrush> bg;
        dc->CreateSolidColorBrush(btn_c, bg.put());
        float cx = (r.btn_back.left + r.btn_back.right) * 0.5f;
        float cy = (r.btn_back.top + r.btn_back.bottom) * 0.5f;
        if (bg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 13.0f, 13.0f), bg.get());
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, cx, cy, 14.0f, fg, 2.0f);
    }

    draw_notch_text(dc, dwrite, utf8_to_wide_cal(cal.title.empty() ? tr("Atur Tenggat", "Set Deadline") : cal.title),
        L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(r.btn_back.right + 8.0f, r.btn_back.top, r.summary_pill.left - 8.0f, r.btn_back.bottom),
        fg, DWRITE_TEXT_ALIGNMENT_LEADING);

    // Inline Summary Pill
    {
        winrt::com_ptr<ID2D1SolidColorBrush> bg, brd;
        dc->CreateSolidColorBrush(card_c, bg.put());
        dc->CreateSolidColorBrush(brd_c, brd.put());
        if (bg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.summary_pill, 13.0f, 13.0f), bg.get());
        if (brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(r.summary_pill, 13.0f, 13.0f), brd.get(), 1.0f);
        draw_lucide_icon(dc, LucideIcon::Bell, r.summary_pill.left + 13.0f, (r.summary_pill.top + r.summary_pill.bottom) * 0.5f, 11.0f,
            D2D1::ColorF(0.984f, 0.749f, 0.141f, alpha), 2.0f);
        wchar_t sbuf[48]{};
        std::swprintf(sbuf, 48, L"%d %s, %02d:%02d", cal.sel_day, month_name_w(cal.sel_month), cal.sel_hour, cal.sel_minute);
        draw_notch_text(dc, dwrite, sbuf, L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(r.summary_pill.left + 22.0f, r.summary_pill.top, r.summary_pill.right - 6.0f, r.summary_pill.bottom), fg);
    }

    // Remove & Save buttons
    {
        winrt::com_ptr<ID2D1SolidColorBrush> rbg, sbg;
        dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.42f, 0.353f, 0.14f * alpha), rbg.put());
        dc->CreateSolidColorBrush(blue, sbg.put());
        if (rbg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.btn_remove, 13.0f, 13.0f), rbg.get());
        draw_notch_text(dc, dwrite, trw(L"Hapus", L"Clear"), L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, r.btn_remove, D2D1::ColorF(1.0f, 0.608f, 0.561f, alpha));
        if (sbg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.btn_save, 13.0f, 13.0f), sbg.get());
        draw_notch_text(dc, dwrite, trw(L"Simpan", L"Save"), L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, r.btn_save, D2D1::ColorF(1, 1, 1, alpha));
    }

    // Left: Monthly Calendar Card
    {
        winrt::com_ptr<ID2D1SolidColorBrush> bg, brd;
        dc->CreateSolidColorBrush(card_c, bg.put());
        dc->CreateSolidColorBrush(brd_c, brd.put());
        if (bg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.cal_card, 16.0f, 16.0f), bg.get());
        if (brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(r.cal_card, 16.0f, 16.0f), brd.get(), 1.0f);

        wchar_t mbuf[32]{};
        std::swprintf(mbuf, 32, L"%s %d", month_name_w(cal.view_month), cal.view_year);
        draw_notch_text(dc, dwrite, mbuf, L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(r.cal_card.left + 10.0f, r.cal_card.top + 6.0f, r.btn_prev_m.left - 4.0f, r.cal_card.top + 26.0f),
            fg, DWRITE_TEXT_ALIGNMENT_LEADING);

        draw_lucide_icon(dc, LucideIcon::ChevronLeft, (r.btn_prev_m.left + r.btn_prev_m.right) * 0.5f, (r.btn_prev_m.top + r.btn_prev_m.bottom) * 0.5f, 12.0f, sub, 2.0f);
        draw_lucide_icon(dc, LucideIcon::ChevronRight, (r.btn_next_m.left + r.btn_next_m.right) * 0.5f, (r.btn_next_m.top + r.btn_next_m.bottom) * 0.5f, 12.0f, fg, 2.0f);

        static const wchar_t* kDowId[7] = { L"Sen", L"Sel", L"Rab", L"Kam", L"Jum", L"Sab", L"Min" };
        static const wchar_t* kDowEn[7] = { L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat", L"Sun" };
        const wchar_t* const* kDow = is_id_ui() ? kDowId : kDowEn;
        float cell_w = (r.grid_area.right - r.grid_area.left) / 7.0f;
        for (int c = 0; c < 7; ++c) {
            D2D1_RECT_F hr = D2D1::RectF(r.grid_area.left + c * cell_w, r.cal_card.top + 26.0f, r.grid_area.left + (c + 1) * cell_w, r.cal_card.top + 40.0f);
            draw_notch_text(dc, dwrite, kDow[c], L"Segoe UI", 9.0f, DWRITE_FONT_WEIGHT_MEDIUM, hr, sub);
        }

        int start_col = first_weekday_mon0(cal.view_year, cal.view_month);
        int total_days = days_in_month(cal.view_year, cal.view_month);
        int rows = (start_col + total_days + 6) / 7;
        float cell_h = (r.grid_area.bottom - r.grid_area.top) / static_cast<float>(std::max(5, rows));

        winrt::com_ptr<ID2D1SolidColorBrush> sel_br;
        dc->CreateSolidColorBrush(blue, sel_br.put());

        for (int d = 1; d <= total_days; ++d) {
            int idx = start_col + (d - 1);
            int col = idx % 7;
            int row = idx / 7;
            float cx = r.grid_area.left + (col + 0.5f) * cell_w;
            float cy = r.grid_area.top + (row + 0.5f) * cell_h;
            bool is_sel = (cal.view_year == cal.sel_year && cal.view_month == cal.sel_month && d == cal.sel_day);
            if (is_sel && sel_br) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - 11.0f, cy - 8.5f, cx + 11.0f, cy + 8.5f), 8.5f, 8.5f), sel_br.get());
            }
            draw_notch_text(dc, dwrite, std::to_wstring(d), L"Segoe UI", 10.5f,
                is_sel ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(cx - 12.0f, cy - 9.0f, cx + 12.0f, cy + 9.0f), is_sel ? D2D1::ColorF(1, 1, 1, alpha) : fg);
        }
    }

    // Right Column: 2x2 Quick Date Presets
    auto draw_btn = [&](const D2D1_RECT_F& brc, const std::wstring& txt, bool act, bool hov) {
        winrt::com_ptr<ID2D1SolidColorBrush> bg, brd;
        D2D1_COLOR_F hov_c = is_light ? D2D1::ColorF(0, 0, 0, 0.09f * alpha) : D2D1::ColorF(1, 1, 1, 0.06f * alpha);
        dc->CreateSolidColorBrush(act ? blue_soft : (hov ? hov_c : card_c), bg.put());
        dc->CreateSolidColorBrush(act ? blue : brd_c, brd.put());
        if (bg) dc->FillRoundedRectangle(D2D1::RoundedRect(brc, 10.0f, 10.0f), bg.get());
        if (brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(brc, 10.0f, 10.0f), brd.get(), 1.0f);
        draw_notch_text(dc, dwrite, txt, L"Segoe UI", 11.0f, act ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM,
            brc, act ? (is_light ? blue : D2D1::ColorF(0.553f, 0.722f, 1.0f, alpha)) : fg);
    };
    draw_btn(r.preset_today, trw(L"Hari Ini", L"Today"), false, inter.hovered == NotchTodoHitZone::CalPresetToday);
    draw_btn(r.preset_tomorrow, trw(L"Besok", L"Tomorrow"), false, inter.hovered == NotchTodoHitZone::CalPresetTomorrow);
    draw_btn(r.preset_weekend, trw(L"Akhir Pekan", L"Weekend"), false, inter.hovered == NotchTodoHitZone::CalPresetWeekend);
    draw_btn(r.preset_nextweek, trw(L"Pekan Depan", L"Next Week"), false, inter.hovered == NotchTodoHitZone::CalPresetNextWeek);

    // Time Row: [ Clock HH:MM ]  [-15m]  [+15m]
    {
        winrt::com_ptr<ID2D1SolidColorBrush> bg, brd;
        dc->CreateSolidColorBrush(D2D1::ColorF(0.063f, 0.063f, 0.082f, alpha), bg.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.165f, 0.165f, 0.192f, alpha), brd.put());
        if (bg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.time_pill, 10.0f, 10.0f), bg.get());
        if (brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(r.time_pill, 10.0f, 10.0f), brd.get(), 1.0f);
        float tcy = (r.time_pill.top + r.time_pill.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::Clock, r.time_pill.left + 16.0f, tcy, 13.0f, blue, 2.0f);
        wchar_t tbuf[16]{};
        std::swprintf(tbuf, 16, L"%02d : %02d", cal.sel_hour, cal.sel_minute);
        draw_notch_text(dc, dwrite, tbuf, L"Consolas", 13.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(r.time_pill.left + 26.0f, r.time_pill.top, r.time_pill.right - 8.0f, r.time_pill.bottom), fg);
    }
    draw_btn(r.btn_m15, L"-15m", false, inter.hovered == NotchTodoHitZone::CalStepMinus15);
    draw_btn(r.btn_p15, L"+15m", false, inter.hovered == NotchTodoHitZone::CalStepPlus15);

    // Reminder Chips + Repeat Cycle Pill
    draw_btn(r.rem_ontime, trw(L"Tepat", L"On time"), cal.remind_on_time, inter.hovered == NotchTodoHitZone::CalRemindOnTime);
    draw_btn(r.rem_10m, L"10m", cal.remind_10m, inter.hovered == NotchTodoHitZone::CalRemind10m);
    draw_btn(r.rem_1h, trw(L"1j", L"1h"), cal.remind_1h, inter.hovered == NotchTodoHitZone::CalRemind1h);
    static const wchar_t* kRepId[4] = { L"Tanpa Ulang", L"Harian", L"Hari Kerja", L"Mingguan" };
    static const wchar_t* kRepEn[4] = { L"No Repeat", L"Daily", L"Weekdays", L"Weekly" };
    draw_btn(r.btn_repeat, (is_id_ui() ? kRepId : kRepEn)[cal.repeat_idx % 4], cal.repeat_idx > 0, inter.hovered == NotchTodoHitZone::CalRepeatCycle);
}

NotchTodoHitResult hit_test_notch_todo_calendar_view(
    const D2D1_RECT_F& content_rect,
    const NotchTodoState& st,
    float x_dip,
    float y_dip
) {
    CalRects r = compute_cal_rects(content_rect);
    NotchTodoHitResult res{};
    if (pt_in_cal(r.btn_back, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalBack; return res; }
    if (pt_in_cal(r.btn_remove, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalRemove; return res; }
    if (pt_in_cal(r.btn_save, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalSave; return res; }
    if (pt_in_cal(r.btn_prev_m, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalPrevMonth; return res; }
    if (pt_in_cal(r.btn_next_m, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalNextMonth; return res; }
    if (pt_in_cal(r.preset_today, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalPresetToday; return res; }
    if (pt_in_cal(r.preset_tomorrow, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalPresetTomorrow; return res; }
    if (pt_in_cal(r.preset_weekend, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalPresetWeekend; return res; }
    if (pt_in_cal(r.preset_nextweek, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalPresetNextWeek; return res; }
    if (pt_in_cal(r.btn_m15, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalStepMinus15; return res; }
    if (pt_in_cal(r.btn_p15, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalStepPlus15; return res; }
    if (pt_in_cal(r.rem_ontime, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalRemindOnTime; return res; }
    if (pt_in_cal(r.rem_10m, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalRemind10m; return res; }
    if (pt_in_cal(r.rem_1h, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalRemind1h; return res; }
    if (pt_in_cal(r.btn_repeat, x_dip, y_dip)) { res.zone = NotchTodoHitZone::CalRepeatCycle; return res; }

    if (pt_in_cal(r.grid_area, x_dip, y_dip)) {
        const auto& cal = st.calendar;
        int start_col = first_weekday_mon0(cal.view_year, cal.view_month);
        int total_days = days_in_month(cal.view_year, cal.view_month);
        int rows = (start_col + total_days + 6) / 7;
        float cell_w = (r.grid_area.right - r.grid_area.left) / 7.0f;
        float cell_h = (r.grid_area.bottom - r.grid_area.top) / static_cast<float>(std::max(5, rows));
        int col = std::clamp(static_cast<int>((x_dip - r.grid_area.left) / cell_w), 0, 6);
        int row = std::clamp(static_cast<int>((y_dip - r.grid_area.top) / cell_h), 0, rows - 1);
        int d = row * 7 + col - start_col + 1;
        if (d >= 1 && d <= total_days) {
            res.zone = NotchTodoHitZone::CalDayCell;
            res.day_value = d;
            return res;
        }
    }
    return res;
}

} // namespace gili
