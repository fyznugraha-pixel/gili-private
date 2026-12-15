#include "notch/notch_pomodoro_panel.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

constexpr float kPiPomo = 3.14159265358979323846f;

std::wstring utf8_to_wide_pm(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

bool pt_in_pm(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

D2D1_COLOR_F pomo_mode_color(NotchPomoMode mode, float alpha) {
    if (mode == NotchPomoMode::ShortBreak) return D2D1::ColorF(0.369f, 0.918f, 0.831f, alpha); // #5eead4
    if (mode == NotchPomoMode::LongBreak) return D2D1::ColorF(0.220f, 0.510f, 0.965f, alpha);  // #3882F6
    return D2D1::ColorF(1.0f, 0.541f, 0.478f, alpha);                                          // #ff8a7a
}

const wchar_t* pomo_mode_label_w(NotchPomoMode mode) {
    if (mode == NotchPomoMode::ShortBreak) return trw(L"Istirahat Pendek", L"Short Break");
    if (mode == NotchPomoMode::LongBreak) return trw(L"Istirahat Panjang", L"Long Break");
    return trw(L"Fokus", L"Focus");
}

struct PomoMainRects {
    D2D1_RECT_F ring_box{};
    D2D1_RECT_F mode_bar{};
    D2D1_RECT_F tab_focus{};
    D2D1_RECT_F tab_short{};
    D2D1_RECT_F tab_long{};
    D2D1_RECT_F btn_settings{};
    D2D1_RECT_F task_btn{};
    D2D1_RECT_F task_dropdown{};
    D2D1_RECT_F cycle_bar{};
    D2D1_RECT_F btn_reset{};
    D2D1_RECT_F btn_play{};
    D2D1_RECT_F btn_skip{};
};

PomoMainRects compute_pomo_main_rects(const D2D1_RECT_F& rc) {
    PomoMainRects r{};
    float left = rc.left + 12.0f;
    float right = rc.right - 12.0f;
    float cy = (rc.top + rc.bottom) * 0.5f;

    r.ring_box = D2D1::RectF(left + 4.0f, cy - 76.0f, left + 156.0f, cy + 76.0f);

    float rx = r.ring_box.right + 20.0f;
    float rtop = cy - 72.0f;

    // Row 1: Mode Switcher + Settings button (h=28)
    r.btn_settings = D2D1::RectF(right - 28.0f, rtop, right, rtop + 28.0f);
    r.mode_bar = D2D1::RectF(rx, rtop, r.btn_settings.left - 8.0f, rtop + 28.0f);
    float sw = (r.mode_bar.right - r.mode_bar.left - 6.0f) / 3.0f;
    r.tab_focus = D2D1::RectF(r.mode_bar.left + 2.0f, rtop + 2.0f, r.mode_bar.left + 2.0f + sw, rtop + 26.0f);
    r.tab_short = D2D1::RectF(r.tab_focus.right + 1.0f, rtop + 2.0f, r.tab_focus.right + 1.0f + sw, rtop + 26.0f);
    r.tab_long = D2D1::RectF(r.tab_short.right + 1.0f, rtop + 2.0f, r.mode_bar.right - 2.0f, rtop + 26.0f);

    // Row 2: Task Selector (h=38)
    float ttop = r.mode_bar.bottom + 8.0f;
    r.task_btn = D2D1::RectF(rx, ttop, right, ttop + 38.0f);
    r.task_dropdown = D2D1::RectF(rx, r.task_btn.bottom + 4.0f, right, std::min(rc.bottom + 20.0f, r.task_btn.bottom + 112.0f));

    // Row 3: Cycle Session Progress Bar
    float ctop = r.task_btn.bottom + 10.0f;
    r.cycle_bar = D2D1::RectF(rx, ctop, right, ctop + 22.0f);

    // Row 4: Transport Controls (Reset / Play-Pause / Skip)
    float ctrl_cy = r.cycle_bar.bottom + 24.0f;
    float ctrl_cx = (rx + right) * 0.5f;
    r.btn_play = D2D1::RectF(ctrl_cx - 20.0f, ctrl_cy - 20.0f, ctrl_cx + 20.0f, ctrl_cy + 20.0f);
    r.btn_reset = D2D1::RectF(r.btn_play.left - 46.0f, ctrl_cy - 16.0f, r.btn_play.left - 14.0f, ctrl_cy + 16.0f);
    r.btn_skip = D2D1::RectF(r.btn_play.right + 14.0f, ctrl_cy - 16.0f, r.btn_play.right + 46.0f, ctrl_cy + 16.0f);
    return r;
}

struct PomoSettingsRects {
    D2D1_RECT_F btn_back{};
    D2D1_RECT_F btn_reset_def{};
    D2D1_RECT_F dur_card{};
    D2D1_RECT_F beh_card{};
    D2D1_RECT_F dur_minus[4]{};
    D2D1_RECT_F dur_plus[4]{};
    D2D1_RECT_F beh_sw[4]{};
};

PomoSettingsRects compute_pomo_settings_rects(const D2D1_RECT_F& rc) {
    PomoSettingsRects r{};
    float left = rc.left + 12.0f;
    float right = rc.right - 12.0f;
    float top = rc.top + 2.0f;

    r.btn_back = D2D1::RectF(left, top, left + 24.0f, top + 24.0f);
    r.btn_reset_def = D2D1::RectF(right - 90.0f, top, right, top + 24.0f);

    float col_top = top + 40.0f;
    float col_bot = rc.bottom - 2.0f;
    float col_w = (right - left - 12.0f) * 0.5f;
    r.dur_card = D2D1::RectF(left, col_top, left + col_w, col_bot);
    r.beh_card = D2D1::RectF(r.dur_card.right + 12.0f, col_top, right, col_bot);

    float row_h = (col_bot - col_top - 8.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        float ry = col_top + 4.0f + i * row_h;
        float rcy = ry + row_h * 0.5f;
        r.dur_plus[i] = D2D1::RectF(r.dur_card.right - 30.0f, rcy - 10.0f, r.dur_card.right - 10.0f, rcy + 10.0f);
        r.dur_minus[i] = D2D1::RectF(r.dur_plus[i].left - 66.0f, rcy - 10.0f, r.dur_plus[i].left - 46.0f, rcy + 10.0f);
        r.beh_sw[i] = D2D1::RectF(r.beh_card.right - 44.0f, rcy - 9.0f, r.beh_card.right - 12.0f, rcy + 9.0f);
    }
    return r;
}

void draw_countdown_ring(ID2D1DeviceContext* dc, float cx, float cy, float radius, float ratio, D2D1_COLOR_F accent, bool is_light, float alpha) {
    winrt::com_ptr<ID2D1SolidColorBrush> trk, act;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), trk.put());
    dc->CreateSolidColorBrush(accent, act.put());
    if (trk) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), trk.get(), 9.0f);
    if (!act || ratio <= 0.004f) return;
    if (ratio >= 0.996f) {
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), act.get(), 9.0f);
        return;
    }
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (!factory || FAILED(factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
    float a0 = -kPiPomo * 0.5f;
    float sweep = std::clamp(ratio, 0.0f, 1.0f) * 2.0f * kPiPomo;
    float a1 = a0 + sweep;
    sink->BeginFigure(D2D1::Point2F(cx + radius * std::cos(a0), cy + radius * std::sin(a0)), D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT seg{};
    seg.point = D2D1::Point2F(cx + radius * std::cos(a1), cy + radius * std::sin(a1));
    seg.size = D2D1::SizeF(radius, radius);
    seg.sweepDirection = D2D1_SWEEP_DIRECTION_CLOCKWISE;
    seg.arcSize = sweep > kPiPomo ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
    sink->AddArc(seg);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    winrt::com_ptr<ID2D1StrokeStyle> cap;
    factory->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND), nullptr, 0, cap.put());
    dc->DrawGeometry(geo.get(), act.get(), 9.0f, cap.get());
}

} // namespace

std::string pomo_format_mmss(int seconds) {
    int s = std::max(0, seconds);
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d", s / 60, s % 60);
    return std::string(buf);
}

void pomo_select_mode(NotchPomoState& st, NotchPomoMode mode) {
    st.mode = mode;
    st.is_running = false;
    int mins = (mode == NotchPomoMode::Focus) ? st.settings.focus_min
        : (mode == NotchPomoMode::ShortBreak ? st.settings.short_break_min : st.settings.long_break_min);
    st.total_sec = std::max(60, mins * 60);
    st.remaining_sec = st.total_sec;
}

void pomo_reset_session(NotchPomoState& st) {
    pomo_select_mode(st, st.mode);
}

void pomo_skip_session(NotchPomoState& st, bool count_as_completed) {
    if (st.mode == NotchPomoMode::Focus) {
        int elapsed = std::max(0, st.total_sec - st.remaining_sec);
        bool credit = count_as_completed || (st.total_sec > 0 && elapsed * 2 >= st.total_sec);
        if (credit) {
            st.completed_sessions_today++;
            st.focus_minutes_today += std::max(1, count_as_completed ? st.settings.focus_min : (elapsed / 60));
        }
        if (st.current_cycle_session >= st.settings.sessions_per_cycle) {
            pomo_select_mode(st, NotchPomoMode::LongBreak);
        } else {
            pomo_select_mode(st, NotchPomoMode::ShortBreak);
        }
    } else {
        if (st.mode == NotchPomoMode::LongBreak) {
            st.current_cycle_session = 1;
        } else {
            st.current_cycle_session = std::min(st.settings.sessions_per_cycle, st.current_cycle_session + 1);
        }
        pomo_select_mode(st, NotchPomoMode::Focus);
    }
    if (st.settings.auto_start_next) st.is_running = true;
}

bool pomo_tick_one_second(NotchPomoState& st) {
    if (!st.is_running) return false;
    if (st.remaining_sec > 0) {
        --st.remaining_sec;
    }
    if (st.remaining_sec <= 0) {
        pomo_skip_session(st, true);
        return true;
    }
    return false;
}

void pomo_adjust_duration(NotchPomoState& st, int row_idx, int sign) {
    if (row_idx == 0) {
        st.settings.focus_min = std::clamp(st.settings.focus_min + sign * 5, 5, 90);
        if (st.mode == NotchPomoMode::Focus && !st.is_running) pomo_select_mode(st, NotchPomoMode::Focus);
    } else if (row_idx == 1) {
        st.settings.short_break_min = std::clamp(st.settings.short_break_min + sign * 1, 1, 30);
        if (st.mode == NotchPomoMode::ShortBreak && !st.is_running) pomo_select_mode(st, NotchPomoMode::ShortBreak);
    } else if (row_idx == 2) {
        st.settings.long_break_min = std::clamp(st.settings.long_break_min + sign * 5, 5, 60);
        if (st.mode == NotchPomoMode::LongBreak && !st.is_running) pomo_select_mode(st, NotchPomoMode::LongBreak);
    } else if (row_idx == 3) {
        st.settings.sessions_per_cycle = std::clamp(st.settings.sessions_per_cycle + sign * 1, 2, 8);
        st.current_cycle_session = std::clamp(st.current_cycle_session, 1, st.settings.sessions_per_cycle);
    }
}

void pomo_toggle_behavior(NotchPomoState& st, int row_idx) {
    if (row_idx == 0) st.settings.auto_start_next = !st.settings.auto_start_next;
    else if (row_idx == 1) st.settings.sound_on_complete = !st.settings.sound_on_complete;
    else if (row_idx == 2) st.settings.show_idle_timer = !st.settings.show_idle_timer;
    else if (row_idx == 3) st.settings.mute_notifs_on_focus = !st.settings.mute_notifs_on_focus;
}

void draw_notch_pomodoro_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchPomoState& st,
    const NotchTodoState& todo_st,
    const NotchPomoInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.32f, 0.36f, 0.44f, alpha) : D2D1::ColorF(1, 1, 1, 0.72f * alpha);
    D2D1_COLOR_F blue = D2D1::ColorF(0.22f, 0.51f, 0.96f, alpha);

    // Settings Sub-View (1:1 PomodoroPanel.tsx:125-260)
    if (st.show_settings) {
        PomoSettingsRects sr = compute_pomo_settings_rects(content_rect);
        winrt::com_ptr<ID2D1SolidColorBrush> cbg, cbrd, div_br, btn_br, sw_on, sw_off, white_br;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), cbg.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.11f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), cbrd.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha), div_br.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.12f * alpha), btn_br.put());
        dc->CreateSolidColorBrush(blue, sw_on.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.16f * alpha) : D2D1::ColorF(1, 1, 1, 0.20f * alpha), sw_off.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), white_br.put());

        float bcx = (sr.btn_back.left + sr.btn_back.right) * 0.5f;
        float bcy = (sr.btn_back.top + sr.btn_back.bottom) * 0.5f;
        winrt::com_ptr<ID2D1SolidColorBrush> hov_br;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.20f * alpha), hov_br.put());
        ID2D1SolidColorBrush* back_fill = (inter.hovered == NotchPomoHitZone::SettingsBackBtn && hov_br) ? hov_br.get() : btn_br.get();
        if (back_fill) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bcx, bcy), 12.0f, 12.0f), back_fill);
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, bcx, bcy, 14.0f, fg, 2.0f);
        draw_notch_text(dc, dwrite, trw(L"Pengaturan Pomodoro", L"Pomodoro Settings"), L"Segoe UI", 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(sr.btn_back.right + 8.0f, sr.btn_back.top, sr.btn_reset_def.left - 8.0f, sr.btn_back.bottom),
            fg, DWRITE_TEXT_ALIGNMENT_LEADING);
        D2D1_COLOR_F reset_col = (inter.hovered == NotchPomoHitZone::SettingsResetDefaultBtn) ? fg : sub;
        draw_notch_text(dc, dwrite, trw(L"Reset Bawaan", L"Reset Default"), L"Segoe UI", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, sr.btn_reset_def, reset_col, DWRITE_TEXT_ALIGNMENT_TRAILING);

        draw_notch_text(dc, dwrite, trw(L"DURASI", L"DURATIONS"), L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(sr.dur_card.left + 4.0f, sr.dur_card.top - 15.0f, sr.dur_card.right, sr.dur_card.top - 2.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
        draw_notch_text(dc, dwrite, trw(L"PERILAKU", L"BEHAVIOR"), L"Segoe UI", 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(sr.beh_card.left + 4.0f, sr.beh_card.top - 15.0f, sr.beh_card.right, sr.beh_card.top - 2.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);

        if (cbg && cbrd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(sr.dur_card, 16.0f, 16.0f), cbg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(sr.dur_card, 16.0f, 16.0f), cbrd.get(), 1.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(sr.beh_card, 16.0f, 16.0f), cbg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(sr.beh_card, 16.0f, 16.0f), cbrd.get(), 1.0f);
        }

        const wchar_t* dlabels[4] = {
            trw(L"Fokus", L"Focus"),
            trw(L"Istirahat Pendek", L"Short Break"),
            trw(L"Istirahat Panjang", L"Long Break"),
            trw(L"Sesi / Siklus", L"Sessions / Cycle")
        };
        std::wstring dvals[4] = {
            std::to_wstring(st.settings.focus_min) + trw(L" mnt", L" min"),
            std::to_wstring(st.settings.short_break_min) + trw(L" mnt", L" min"),
            std::to_wstring(st.settings.long_break_min) + trw(L" mnt", L" min"),
            std::to_wstring(st.settings.sessions_per_cycle) + trw(L" sesi", L" ses")
        };
        const wchar_t* blabels[4] = {
            trw(L"Mulai sesi otomatis", L"Auto-start next session"),
            trw(L"Suara saat selesai", L"Sound on complete"),
            trw(L"Timer di pil idle", L"Show timer in idle pill"),
            trw(L"Bisukan notif saat fokus", L"Mute alerts on focus")
        };
        bool bvals[4] = {
            st.settings.auto_start_next, st.settings.sound_on_complete, st.settings.show_idle_timer, st.settings.mute_notifs_on_focus
        };

        float row_h = (sr.dur_card.bottom - sr.dur_card.top - 8.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            float ry = sr.dur_card.top + 4.0f + i * row_h;
            draw_notch_text(dc, dwrite, dlabels[i], L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(sr.dur_card.left + 12.0f, ry, sr.dur_minus[i].left - 6.0f, ry + row_h), fg, DWRITE_TEXT_ALIGNMENT_LEADING);

            float mcx = (sr.dur_minus[i].left + sr.dur_minus[i].right) * 0.5f;
            float mcy = (sr.dur_minus[i].top + sr.dur_minus[i].bottom) * 0.5f;
            float pcx = (sr.dur_plus[i].left + sr.dur_plus[i].right) * 0.5f;
            if (btn_br) {
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(mcx, mcy), 10.0f, 10.0f), btn_br.get());
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pcx, mcy), 10.0f, 10.0f), btn_br.get());
            }
            draw_notch_text(dc, dwrite, L"-", L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD, sr.dur_minus[i], fg);
            draw_notch_text(dc, dwrite, dvals[i], L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(sr.dur_minus[i].right, ry, sr.dur_plus[i].left, ry + row_h), fg);
            draw_notch_text(dc, dwrite, L"+", L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_BOLD, sr.dur_plus[i], fg);

            draw_notch_text(dc, dwrite, blabels[i], L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(sr.beh_card.left + 12.0f, ry, sr.beh_sw[i].left - 8.0f, ry + row_h), fg, DWRITE_TEXT_ALIGNMENT_LEADING);

            auto* sbr = bvals[i] ? sw_on.get() : sw_off.get();
            if (sbr) dc->FillRoundedRectangle(D2D1::RoundedRect(sr.beh_sw[i], 9.0f, 9.0f), sbr);
            float kx = bvals[i] ? (sr.beh_sw[i].right - 9.0f) : (sr.beh_sw[i].left + 9.0f);
            if (white_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kx, mcy), 7.0f, 7.0f), white_br.get());

            if (i < 3 && div_br) {
                float dy = ry + row_h;
                dc->DrawLine(D2D1::Point2F(sr.dur_card.left + 12.0f, dy), D2D1::Point2F(sr.dur_card.right - 12.0f, dy), div_br.get(), 1.0f);
                dc->DrawLine(D2D1::Point2F(sr.beh_card.left + 12.0f, dy), D2D1::Point2F(sr.beh_card.right - 12.0f, dy), div_br.get(), 1.0f);
            }
        }
        return;
    }

    // Main Pomodoro View (1:1 PomodoroPanel.tsx:263-485)
    PomoMainRects r = compute_pomo_main_rects(content_rect);
    D2D1_COLOR_F mode_col = pomo_mode_color(st.mode, alpha);
    float progress = (st.total_sec > 0) ? std::clamp(static_cast<float>(st.remaining_sec) / static_cast<float>(st.total_sec), 0.0f, 1.0f) : 1.0f;
    float elapsed = 1.0f - progress;

    // 1) Left: 152x152 Circular Countdown Ring
    float rcx = (r.ring_box.left + r.ring_box.right) * 0.5f;
    float rcy = (r.ring_box.top + r.ring_box.bottom) * 0.5f;
    draw_countdown_ring(dc, rcx, rcy, 64.0f, progress, mode_col, is_light, alpha);

    std::wstring time_w = utf8_to_wide_pm(pomo_format_mmss(st.remaining_sec));
    draw_notch_text(dc, dwrite, time_w, L"Segoe UI", 32.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(r.ring_box.left + 14.0f, rcy - 26.0f, r.ring_box.right - 14.0f, rcy + 12.0f), fg);
    draw_notch_text(dc, dwrite, pomo_mode_label_w(st.mode), L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(r.ring_box.left + 16.0f, rcy + 12.0f, r.ring_box.right - 16.0f, rcy + 30.0f), mode_col);

    // 2) Top Row: Mode Switcher + Settings Circle
    winrt::com_ptr<ID2D1SolidColorBrush> bar_bg, bar_brd, tab_act, btn_bg;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), bar_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), bar_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, 0.88f * alpha) : D2D1::ColorF(1, 1, 1, 0.18f * alpha), tab_act.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.07f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.36f * alpha), btn_bg.put());

    if (bar_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.mode_bar, 11.0f, 11.0f), bar_bg.get());
    if (bar_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(r.mode_bar, 11.0f, 11.0f), bar_brd.get(), 1.0f);

    const D2D1_RECT_F tabs[3] = { r.tab_focus, r.tab_short, r.tab_long };
    const wchar_t* tlabels[3] = { trw(L"Fokus", L"Focus"), trw(L"Istirahat Pendek", L"Short Break"), trw(L"Istirahat Panjang", L"Long Break") };
    const NotchPomoMode tmodes[3] = { NotchPomoMode::Focus, NotchPomoMode::ShortBreak, NotchPomoMode::LongBreak };
    for (int i = 0; i < 3; ++i) {
        bool act = (st.mode == tmodes[i]);
        if (act && tab_act) dc->FillRoundedRectangle(D2D1::RoundedRect(tabs[i], 9.0f, 9.0f), tab_act.get());
        draw_notch_text(dc, dwrite, tlabels[i], L"Segoe UI", 11.0f, act ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM, tabs[i], act ? fg : sub);
    }

    float scx = (r.btn_settings.left + r.btn_settings.right) * 0.5f;
    float scy = (r.btn_settings.top + r.btn_settings.bottom) * 0.5f;
    if (btn_bg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(scx, scy), 14.0f, 14.0f), btn_bg.get());
    draw_lucide_icon(dc, LucideIcon::SlidersHorizontal, scx, scy, 13.0f, fg, 2.0f);

    // 3) Task Selector ("FOCUS ON")
    {
        winrt::com_ptr<ID2D1SolidColorBrush> tbg, tbrd, ic_bg;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), tbg.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.11f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), tbrd.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.12f * alpha), ic_bg.put());
        if (tbg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.task_btn, 12.0f, 12.0f), tbg.get());
        if (tbrd) dc->DrawRoundedRectangle(D2D1::RoundedRect(r.task_btn, 12.0f, 12.0f), tbrd.get(), 1.0f);

        float tcy = (r.task_btn.top + r.task_btn.bottom) * 0.5f;
        if (ic_bg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(r.task_btn.left + 20.0f, tcy), 12.0f, 12.0f), ic_bg.get());
        draw_lucide_icon(dc, LucideIcon::ListTodo, r.task_btn.left + 20.0f, tcy, 13.0f, D2D1::ColorF(0.83f, 0.83f, 0.85f, alpha), 2.0f);

        std::string linked = tr("Tanpa tugas terkait", "No linked task");
        for (const auto& it : todo_st.items) {
            if (!it.completed && it.id == st.focused_task_id) { linked = it.text; break; }
        }
        draw_notch_text(dc, dwrite, trw(L"FOKUS PADA", L"FOCUS ON"), L"Segoe UI", 8.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(r.task_btn.left + 38.0f, r.task_btn.top + 4.0f, r.task_btn.right - 26.0f, r.task_btn.top + 16.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
        draw_notch_text(dc, dwrite, utf8_to_wide_pm(linked), L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(r.task_btn.left + 38.0f, r.task_btn.top + 15.0f, r.task_btn.right - 26.0f, r.task_btn.bottom - 3.0f), fg, DWRITE_TEXT_ALIGNMENT_LEADING);
        draw_lucide_icon(dc, LucideIcon::ChevronDown, r.task_btn.right - 14.0f, tcy, 13.5f, sub, 2.0f);
    }

    // 4) Cycle Session Progress Bar
    {
        int n = std::max(2, st.settings.sessions_per_cycle);
        float gap = 6.0f;
        float seg_w = (r.cycle_bar.right - r.cycle_bar.left - gap * (n - 1)) / static_cast<float>(n);
        winrt::com_ptr<ID2D1SolidColorBrush> trk, fill;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha), trk.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.541f, 0.478f, alpha), fill.put());
        for (int i = 0; i < n; ++i) {
            float sx = r.cycle_bar.left + i * (seg_w + gap);
            D2D1_RECT_F s_rc = D2D1::RectF(sx, r.cycle_bar.top, sx + seg_w, r.cycle_bar.top + 6.0f);
            if (trk) dc->FillRoundedRectangle(D2D1::RoundedRect(s_rc, 3.0f, 3.0f), trk.get());
            int snum = i + 1;
            float pct = (snum < st.current_cycle_session) ? 1.0f
                : ((snum == st.current_cycle_session && st.mode == NotchPomoMode::Focus) ? elapsed : 0.0f);
            if (fill && pct > 0.01f) {
                float fw = std::max(6.0f, seg_w * pct);
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(sx, s_rc.top, sx + fw, s_rc.bottom), 3.0f, 3.0f), fill.get());
            }
        }
        std::wstring s_left = std::wstring(trw(L"Sesi ", L"Session ")) + std::to_wstring(st.current_cycle_session) + trw(L" dari ", L" of ") + std::to_wstring(n);
        std::wstring s_right = std::wstring(trw(L"Hari ini: ", L"Today: ")) + std::to_wstring(st.completed_sessions_today) + trw(L" sesi · ", L" sessions · ") + std::to_wstring(st.focus_minutes_today) + L"m";
        draw_notch_text(dc, dwrite, s_left, L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(r.cycle_bar.left, r.cycle_bar.top + 9.0f, r.cycle_bar.left + 120.0f, r.cycle_bar.bottom + 2.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING);
        draw_notch_text(dc, dwrite, s_right, L"Segoe UI", 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(r.cycle_bar.right - 160.0f, r.cycle_bar.top + 9.0f, r.cycle_bar.right, r.cycle_bar.bottom + 2.0f), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    // 5) Transport Controls: Reset / Play-Pause / Skip
    {
        winrt::com_ptr<ID2D1SolidColorBrush> play_br;
        dc->CreateSolidColorBrush(mode_col, play_br.put());
        float r1x = (r.btn_reset.left + r.btn_reset.right) * 0.5f;
        float r1y = (r.btn_reset.top + r.btn_reset.bottom) * 0.5f;
        float px = (r.btn_play.left + r.btn_play.right) * 0.5f;
        float py = (r.btn_play.top + r.btn_play.bottom) * 0.5f;
        float s1x = (r.btn_skip.left + r.btn_skip.right) * 0.5f;

        if (btn_bg) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(r1x, r1y), 16.0f, 16.0f), btn_bg.get());
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(s1x, r1y), 16.0f, 16.0f), btn_bg.get());
        }
        if (play_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(px, py), 20.0f, 20.0f), play_br.get());

        draw_lucide_icon(dc, LucideIcon::RotateCcw, r1x, r1y, 14.0f, fg, 2.0f);
        draw_lucide_icon(dc, st.is_running ? LucideIcon::Pause : LucideIcon::Play, st.is_running ? px : px + 1.0f, py, 18.0f, D2D1::ColorF(0.043f, 0.043f, 0.051f, alpha), 2.0f);
        draw_lucide_icon(dc, LucideIcon::SkipForward, s1x, r1y, 14.0f, fg, 2.0f);
    }

    // 6) Task Selector Floating Dropdown Overlay
    if (st.task_dropdown_open) {
        winrt::com_ptr<ID2D1SolidColorBrush> dbg, dbrd, sel_bg;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, 0.90f * alpha) : D2D1::ColorF(0.07f, 0.08f, 0.11f, 0.84f * alpha), dbg.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.18f * alpha), dbrd.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), sel_bg.put());
        if (dbg) dc->FillRoundedRectangle(D2D1::RoundedRect(r.task_dropdown, 12.0f, 12.0f), dbg.get());
        if (dbrd) dc->DrawRoundedRectangle(D2D1::RoundedRect(r.task_dropdown, 12.0f, 12.0f), dbrd.get(), 1.0f);

        float dy = r.task_dropdown.top + 4.0f;
        auto draw_opt = [&](int tid, const std::wstring& lbl) {
            if (dy + 26.0f > r.task_dropdown.bottom) return;
            D2D1_RECT_F orow = D2D1::RectF(r.task_dropdown.left + 4.0f, dy, r.task_dropdown.right - 4.0f, dy + 24.0f);
            bool sel = (st.focused_task_id == tid);
            if (sel && sel_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(orow, 8.0f, 8.0f), sel_bg.get());
            draw_notch_text(dc, dwrite, lbl, L"Segoe UI", 11.5f, sel ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(orow.left + 8.0f, orow.top, orow.right - 22.0f, orow.bottom), sel ? fg : sub, DWRITE_TEXT_ALIGNMENT_LEADING);
            if (sel) draw_lucide_icon(dc, LucideIcon::Check, orow.right - 12.0f, (orow.top + orow.bottom) * 0.5f, 11.5f, blue, 2.4f);
            dy += 26.0f;
        };
        draw_opt(-1, trw(L"Tanpa tugas terkait", L"No linked task"));
        for (const auto& it : todo_st.items) {
            if (!it.completed) draw_opt(it.id, utf8_to_wide_pm(it.text));
        }
    }
}

NotchPomoHitResult hit_test_notch_pomodoro_panel(
    const D2D1_RECT_F& content_rect,
    const NotchPomoState& st,
    const NotchTodoState& todo_st,
    float x_dip,
    float y_dip
) {
    NotchPomoHitResult res{};
    if (st.show_settings) {
        PomoSettingsRects sr = compute_pomo_settings_rects(content_rect);
        if (pt_in_pm(sr.btn_back, x_dip, y_dip)) { res.zone = NotchPomoHitZone::SettingsBackBtn; return res; }
        if (pt_in_pm(sr.btn_reset_def, x_dip, y_dip)) { res.zone = NotchPomoHitZone::SettingsResetDefaultBtn; return res; }
        for (int i = 0; i < 4; ++i) {
            if (pt_in_pm(sr.dur_minus[i], x_dip, y_dip)) { res.zone = NotchPomoHitZone::DurationMinus; res.index = i; return res; }
            if (pt_in_pm(sr.dur_plus[i], x_dip, y_dip)) { res.zone = NotchPomoHitZone::DurationPlus; res.index = i; return res; }
            if (pt_in_pm(sr.beh_sw[i], x_dip, y_dip)) { res.zone = NotchPomoHitZone::BehaviorToggle; res.index = i; return res; }
        }
        return res;
    }

    PomoMainRects r = compute_pomo_main_rects(content_rect);
    if (st.task_dropdown_open) {
        if (!pt_in_pm(r.task_dropdown, x_dip, y_dip)) {
            res.zone = NotchPomoHitZone::OverlayBackdrop;
            return res;
        }
        float dy = r.task_dropdown.top + 4.0f;
        if (y_dip >= dy && y_dip <= dy + 24.0f) { res.zone = NotchPomoHitZone::TaskDropdownItem; res.index = -1; return res; }
        dy += 26.0f;
        for (const auto& it : todo_st.items) {
            if (it.completed) continue;
            if (y_dip >= dy && y_dip <= dy + 24.0f) { res.zone = NotchPomoHitZone::TaskDropdownItem; res.index = it.id; return res; }
            dy += 26.0f;
        }
        return res;
    }

    if (pt_in_pm(r.tab_focus, x_dip, y_dip)) { res.zone = NotchPomoHitZone::ModeFocus; return res; }
    if (pt_in_pm(r.tab_short, x_dip, y_dip)) { res.zone = NotchPomoHitZone::ModeShortBreak; return res; }
    if (pt_in_pm(r.tab_long, x_dip, y_dip)) { res.zone = NotchPomoHitZone::ModeLongBreak; return res; }
    if (pt_in_pm(r.btn_settings, x_dip, y_dip)) { res.zone = NotchPomoHitZone::OpenSettingsBtn; return res; }
    if (pt_in_pm(r.task_btn, x_dip, y_dip)) { res.zone = NotchPomoHitZone::TaskSelectorBtn; return res; }
    if (pt_in_pm(r.btn_reset, x_dip, y_dip)) { res.zone = NotchPomoHitZone::ResetBtn; return res; }
    if (pt_in_pm(r.btn_play, x_dip, y_dip)) { res.zone = NotchPomoHitZone::PlayPauseBtn; return res; }
    if (pt_in_pm(r.btn_skip, x_dip, y_dip)) { res.zone = NotchPomoHitZone::SkipBtn; return res; }
    return res;
}

} // namespace gili
