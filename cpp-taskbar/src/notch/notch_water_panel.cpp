#include "notch/notch_water_types.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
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

void draw_w_text(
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

struct CapsuleRects {
    D2D1_RECT_F capsule{};
    D2D1_RECT_F streak_pill{};
    D2D1_RECT_F reminder_pill{};
    D2D1_RECT_F dist_area{};
    D2D1_RECT_F stepper{};
    D2D1_RECT_F cup_minus{};
    D2D1_RECT_F cup_plus{};
    D2D1_RECT_F drink_btn{};
    D2D1_RECT_F history_btn{};
    D2D1_RECT_F settings_btn{};
};

CapsuleRects compute_capsule_rects(const D2D1_RECT_F& cr) {
    CapsuleRects r{};
    float l = cr.left + 26.0f;
    float rt = cr.right - 26.0f;
    float mid_y = (cr.top + cr.bottom) * 0.5f;
    float h = 136.0f;
    float top = mid_y - h * 0.5f;

    r.capsule = D2D1::RectF(l, top, l + 68.0f, top + h);

    float rw = 188.0f;
    float rl = rt - rw;
    float col_top = mid_y - 57.0f;
    r.stepper = D2D1::RectF(rl, col_top, rt, col_top + 34.0f);
    r.cup_minus = D2D1::RectF(rl + 4.0f, col_top + 3.0f, rl + 32.0f, col_top + 31.0f);
    r.cup_plus = D2D1::RectF(rt - 32.0f, col_top + 3.0f, rt - 4.0f, col_top + 31.0f);
    r.drink_btn = D2D1::RectF(rl, r.stepper.bottom + 8.0f, rt, r.stepper.bottom + 8.0f + 38.0f);
    float btop = r.drink_btn.bottom + 8.0f;
    float bw = (rw - 6.0f) * 0.5f;
    r.history_btn = D2D1::RectF(rl, btop, rl + bw, btop + 30.0f);
    r.settings_btn = D2D1::RectF(rl + bw + 6.0f, btop, rt, btop + 30.0f);

    float cl = r.capsule.right + 16.0f;
    float crt = rl - 16.0f;
    r.streak_pill = D2D1::RectF(cl + (is_id_ui() ? 60.0f : 56.0f), top, cl + (is_id_ui() ? 100.0f : 96.0f), top + 19.0f);
    r.reminder_pill = D2D1::RectF(cl, top + 24.0f, cl + (is_id_ui() ? 136.0f : 128.0f), top + 45.0f);
    r.dist_area = D2D1::RectF(cl, top + h - 38.0f, crt, top + h);
    return r;
}

void draw_wave_fill(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& cap,
    float water_y,
    float phase,
    float amp,
    ID2D1Brush* brush
) {
    if (!dc || !brush) return;
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;

    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;

    const int steps = 28;
    float w = cap.right - cap.left;
    float y0 = water_y + std::sin(phase) * amp;
    sink->BeginFigure(D2D1::Point2F(cap.left, y0), D2D1_FIGURE_BEGIN_FILLED);
    for (int i = 1; i <= steps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(steps);
        float x = cap.left + t * w;
        float y = water_y + std::sin(phase + t * 6.28318f * 1.15f) * amp;
        sink->AddLine(D2D1::Point2F(x, y));
    }
    sink->AddLine(D2D1::Point2F(cap.right, cap.bottom + 4.0f));
    sink->AddLine(D2D1::Point2F(cap.left, cap.bottom + 4.0f));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    dc->FillGeometry(geo.get(), brush);
}

} // namespace

void populate_demo_water_state(NotchWaterState& st) {
    st.sub_view = NotchWaterSubView::Capsule;
    st.settings_tab = NotchWaterSettingsTab::General;
    st.settings = NotchWaterSettings{};
    st.current_streak = 6;
    st.best_streak = 14;
    st.freeze_count = 2;
    st.today_records = {
        { 1, 7, 15, 300, false },
        { 2, 9, 5, 250, false },
        { 3, 11, 20, 350, false },
        { 4, 13, 45, 250, false },
        { 5, 16, 10, 350, false },
        { 6, 18, 30, 250, false }
    };
    st.next_record_id = 20;
    st.week_ml = { 2600, 2500, 2100, 2750, 2500, 2800, water_today_total_ml(st) };
    st.anim_percent = static_cast<float>(water_today_percent(st));
    st.wave_phase = 0.0f;
    st.slosh_energy = 0.0f;
}

int water_today_percent(const NotchWaterState& st) {
    if (st.settings.daily_target_ml <= 0) return 0;
    return std::clamp(static_cast<int>(std::round(static_cast<double>(water_today_total_ml(st)) * 100.0 /
        static_cast<double>(st.settings.daily_target_ml))), 0, 100);
}

void water_log_drink(NotchWaterState& st, int amount_ml, bool manual) {
    if (amount_ml <= 0) return;
    SYSTEMTIME lt{};
    GetLocalTime(&lt);
    st.today_records.insert(st.today_records.begin(), { st.next_record_id++, lt.wHour, lt.wMinute, amount_ml, manual });
    st.week_ml[6] = water_today_total_ml(st);
    st.slosh_energy = 1.0f;
}

void water_adjust_cup(NotchWaterState& st, int delta_ml) {
    st.settings.default_cup_ml = std::clamp(st.settings.default_cup_ml + delta_ml, 50, 1000);
}

void water_adjust_target(NotchWaterState& st, int delta_ml) {
    st.settings.daily_target_ml = std::clamp(st.settings.daily_target_ml + delta_ml, 500, 8000);
}

void water_delete_record(NotchWaterState& st, int rec_id) {
    st.today_records.erase(std::remove_if(st.today_records.begin(), st.today_records.end(),
        [rec_id](const NotchWaterRecord& r) { return r.id == rec_id; }), st.today_records.end());
    st.week_ml[6] = water_today_total_ml(st);
}

void water_reset_all(NotchWaterState& st) {
    st.today_records.clear();
    st.week_ml = { 0, 0, 0, 0, 0, 0, 0 };
    st.current_streak = 0;
    st.confirm_reset = false;
}

bool water_step_animation(NotchWaterState& st, float dt) {
    st.wave_phase += dt * (2.2f + st.slosh_energy * 2.8f);
    if (st.wave_phase > 62.8318f) st.wave_phase -= 62.8318f;
    if (st.slosh_energy > 0.005f) {
        st.slosh_energy = std::max(0.0f, st.slosh_energy - dt * 0.65f);
    } else {
        st.slosh_energy = 0.0f;
    }
    float target_pct = static_cast<float>(water_today_percent(st));
    st.anim_percent += (target_pct - st.anim_percent) * std::min(1.0f, dt * 8.0f);
    st.streak_scroll_x += (st.streak_scroll_target_x - st.streak_scroll_x) * std::min(1.0f, dt * 14.0f);
    return true;
}

void draw_notch_water_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchWaterState& st,
    const NotchWaterInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;
    if (st.sub_view != NotchWaterSubView::Capsule) {
        draw_notch_water_subview(dc, dwrite, content_rect, st, inter, is_light, alpha);
        return;
    }

    CapsuleRects rc = compute_capsule_rects(content_rect);
    D2D1_COLOR_F accent = D2D1::ColorF(0.220f, 0.741f, 0.973f, alpha);     // #38BDF8
    D2D1_COLOR_F accent_deep = D2D1::ColorF(0.008f, 0.518f, 0.780f, alpha); // #0284C7
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.32f, 0.36f, 0.44f, alpha) : D2D1::ColorF(1, 1, 1, 0.72f * alpha);
    D2D1_COLOR_F dim = is_light ? D2D1::ColorF(0.45f, 0.49f, 0.56f, alpha) : D2D1::ColorF(1, 1, 1, 0.56f * alpha);
    D2D1_COLOR_F orange = D2D1::ColorF(0.984f, 0.573f, 0.235f, alpha);     // #FB923C
    D2D1_COLOR_F emerald = D2D1::ColorF(0.204f, 0.827f, 0.600f, alpha);    // #34D399

    int pct = water_today_percent(st);
    bool goal_achieved = (pct >= 100);

    winrt::com_ptr<ID2D1SolidColorBrush> stroke_br, card_bg, back_wave_br, sky_tint, orange_tint, em_tint,
        white_br, subtle_bg, accent_br, dash_br;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha), stroke_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), card_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.35f * alpha), back_wave_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.15f * alpha), sky_tint.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.984f, 0.573f, 0.235f, 0.16f * alpha), orange_tint.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.204f, 0.827f, 0.600f, 0.18f * alpha), em_tint.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), white_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha), subtle_bg.put());
    dc->CreateSolidColorBrush(accent, accent_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.18f * alpha) : D2D1::ColorF(1, 1, 1, 0.22f * alpha), dash_br.put());

    // 1. Left: Animated Liquid Water Capsule (68x136, rx=34)
    D2D1_ROUNDED_RECT cap_rr = D2D1::RoundedRect(rc.capsule, 34.0f, 34.0f);
    if (card_bg) dc->FillRoundedRectangle(cap_rr, card_bg.get());

    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1RoundedRectangleGeometry> cap_geo;
    if (factory && SUCCEEDED(factory->CreateRoundedRectangleGeometry(
            D2D1::RoundedRect(D2D1::RectF(rc.capsule.left + 1.5f, rc.capsule.top + 1.5f, rc.capsule.right - 1.5f, rc.capsule.bottom - 1.5f), 32.5f, 32.5f),
            cap_geo.put()))) {
        dc->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), cap_geo.get()), nullptr);

        float clamped_pct = std::clamp(st.anim_percent, 0.0f, 100.0f);
        float cap_h = rc.capsule.bottom - rc.capsule.top;
        float water_y = (clamped_pct > 0.5f) ? std::max(rc.capsule.top + 10.0f, rc.capsule.bottom - (clamped_pct / 100.0f) * (cap_h - 8.0f)) : (rc.capsule.bottom + 8.0f);
        float amp = 3.8f + st.slosh_energy * 4.2f;

        // Back wave
        draw_wave_fill(dc, rc.capsule, water_y - 3.5f, -st.wave_phase * 0.85f + 1.4f, amp * 0.85f, back_wave_br.get());

        // Front gradient wave
        D2D1_GRADIENT_STOP stops[2] = { { 0.0f, accent }, { 1.0f, accent_deep } };
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        winrt::com_ptr<ID2D1LinearGradientBrush> grad_br;
        if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 2, gsc.put()))) {
            dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, water_y), D2D1::Point2F(0, rc.capsule.bottom)),
                gsc.get(), grad_br.put());
        }
        draw_wave_fill(dc, rc.capsule, water_y, st.wave_phase, amp, grad_br ? static_cast<ID2D1Brush*>(grad_br.get()) : static_cast<ID2D1Brush*>(accent_br.get()));

        // Ascending bubbles inside water
        if (clamped_pct > 15.0f && white_br) {
            winrt::com_ptr<ID2D1SolidColorBrush> bub;
            dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.45f * alpha), bub.put());
            if (bub) {
                float span = std::max(14.0f, rc.capsule.bottom - water_y - 10.0f);
                for (int b = 0; b < 3; ++b) {
                    float t = std::fmod(st.wave_phase * 0.12f + static_cast<float>(b) * 0.37f, 1.0f);
                    float bx = rc.capsule.left + 20.0f + static_cast<float>(b) * 14.0f + std::sin(t * 6.0f + b) * 3.0f;
                    float by = rc.capsule.bottom - 8.0f - t * span;
                    float rad = (b == 1) ? 2.6f : 1.9f;
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bx, by), rad, rad), bub.get());
                }
            }
        }
        dc->PopLayer();
    }
    if (stroke_br) dc->DrawRoundedRectangle(cap_rr, goal_achieved ? accent_br.get() : stroke_br.get(), 1.8f);

    // Glossy glass curvature highlight
    winrt::com_ptr<ID2D1SolidColorBrush> gloss_br;
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.22f * alpha), gloss_br.put());
    if (gloss_br) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rc.capsule.left + 7.0f, rc.capsule.top + 26.0f,
            rc.capsule.left + 9.0f, rc.capsule.bottom - 26.0f), 1.0f, 1.0f), gloss_br.get());
    }

    D2D1_COLOR_F pct_ink = (pct >= 50) ? D2D1::ColorF(0.016f, 0.125f, 0.180f, alpha) : fg;
    draw_w_text(dc, dwrite, std::to_wstring(pct) + L"%", 16.5f, DWRITE_FONT_WEIGHT_BOLD, rc.capsule, pct_ink, DWRITE_TEXT_ALIGNMENT_CENTER);

    // 2. Center Column: Today + Streak Pill + Goal Badge | Reminder Switch Pill | Giant Liters | 2h Bar Chart
    float cl = rc.capsule.right + 16.0f;
    float top = rc.capsule.top;
    draw_lucide_icon(dc, LucideIcon::Droplet, cl + 6.0f, top + 9.5f, 12.0f, accent, 2.2f);
    draw_w_text(dc, dwrite, trw(L"Hari ini", L"Today"), 11.2f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(cl + 16.0f, top, rc.streak_pill.left - 2.0f, top + 19.0f), sub);

    if (orange_tint) dc->FillRoundedRectangle(D2D1::RoundedRect(rc.streak_pill, 9.5f, 9.5f), orange_tint.get());
    draw_lucide_icon(dc, LucideIcon::Flame, rc.streak_pill.left + 12.0f, (rc.streak_pill.top + rc.streak_pill.bottom) * 0.5f, 11.0f, orange, 2.0f);
    draw_w_text(dc, dwrite, std::to_wstring(st.current_streak), 11.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(rc.streak_pill.left + 21.0f, rc.streak_pill.top, rc.streak_pill.right - 4.0f, rc.streak_pill.bottom), orange);

    if (goal_achieved && em_tint) {
        D2D1_RECT_F grc = D2D1::RectF(rc.streak_pill.right + 6.0f, top, rc.streak_pill.right + (is_id_ui() ? 68.0f : 60.0f), top + 19.0f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(grc, 9.5f, 9.5f), em_tint.get());
        draw_lucide_icon(dc, LucideIcon::Check, grc.left + 11.0f, top + 9.5f, 10.0f, emerald, 2.5f);
        draw_w_text(dc, dwrite, trw(L"Target!", L"Goal!"), 9.8f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(grc.left + 19.0f, grc.top, grc.right - 4.0f, grc.bottom), emerald);
    }

    // Reminder Toggle Pill with mini iOS switch
    bool rem_on = st.settings.reminder_enabled;
    dc->FillRoundedRectangle(D2D1::RoundedRect(rc.reminder_pill, 10.5f, 10.5f), rem_on ? sky_tint.get() : subtle_bg.get());
    winrt::com_ptr<ID2D1SolidColorBrush> rem_brd;
    dc->CreateSolidColorBrush(rem_on ? D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.35f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha), rem_brd.put());
    if (rem_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.reminder_pill, 10.5f, 10.5f), rem_brd.get(), 1.0f);
    float rcy = (rc.reminder_pill.top + rc.reminder_pill.bottom) * 0.5f;
    draw_lucide_icon(dc, rem_on ? LucideIcon::Bell : LucideIcon::BellOff, rc.reminder_pill.left + 12.0f, rcy, 10.5f, rem_on ? accent : sub, 2.2f);
    draw_w_text(dc, dwrite, rem_on ? trw(L"Aktif \u00B7 12:00", L"On \u00B7 12:00") : trw(L"Pengingat Mati", L"Reminder Off"), 10.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(rc.reminder_pill.left + 22.0f, rc.reminder_pill.top, rc.reminder_pill.right - 26.0f, rc.reminder_pill.bottom), rem_on ? accent : sub);
    D2D1_RECT_F msw = D2D1::RectF(rc.reminder_pill.right - 23.0f, rcy - 5.5f, rc.reminder_pill.right - 5.0f, rcy + 5.5f);
    dc->FillRoundedRectangle(D2D1::RoundedRect(msw, 5.5f, 5.5f), rem_on ? accent_br.get() : stroke_br.get());
    if (white_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rem_on ? (msw.right - 5.5f) : (msw.left + 5.5f), rcy), 3.8f, 3.8f), white_br.get());

    // Giant Numbers: 1.8 / 2.5 L
    int total_ml = water_today_total_ml(st);
    char cur_buf[24]{}, tgt_buf[24]{};
    if (st.settings.unit_oz) {
        std::snprintf(cur_buf, sizeof(cur_buf), "%.1f", static_cast<double>(total_ml) / 29.5735);
        std::snprintf(tgt_buf, sizeof(tgt_buf), "/ %.1f oz", static_cast<double>(st.settings.daily_target_ml) / 29.5735);
    } else {
        std::snprintf(cur_buf, sizeof(cur_buf), "%.1f", static_cast<double>(total_ml) / 1000.0);
        std::snprintf(tgt_buf, sizeof(tgt_buf), "/ %.1f L", static_cast<double>(st.settings.daily_target_ml) / 1000.0);
    }
    draw_w_text(dc, dwrite, to_wide(cur_buf), 40.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(cl, top + 48.0f, cl + 96.0f, top + 92.0f), goal_achieved ? emerald : fg);
    float tx = cl + static_cast<float>(std::strlen(cur_buf)) * 22.5f + 4.0f;
    draw_w_text(dc, dwrite, to_wide(tgt_buf), 14.5f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(tx, top + 64.0f, rc.dist_area.right, top + 88.0f), dim);

    // 2-Hour Intake Distribution Bar Chart (9 buckets: 06, 08, 10, 12, 14, 16, 18, 20, 22)
    int buckets[9]{};
    for (const auto& rec : st.today_records) {
        int b = std::clamp((rec.hour - 6) / 2, 0, 8);
        buckets[b] += rec.amount_ml;
    }
    int max_b = 400;
    for (int v : buckets) max_b = std::max(max_b, v);
    float bw_slot = (rc.dist_area.right - rc.dist_area.left - 8.0f * 5.0f) / 9.0f;
    const wchar_t* hrs[9] = { L"06", L"08", L"10", L"12", L"14", L"16", L"18", L"20", L"22" };
    for (int i = 0; i < 9; ++i) {
        float x0 = rc.dist_area.left + static_cast<float>(i) * (bw_slot + 5.0f);
        float bar_bot = rc.dist_area.bottom - 12.0f;
        if (buckets[i] > 0) {
            float bh = std::clamp((static_cast<float>(buckets[i]) / static_cast<float>(max_b)) * 24.0f, 6.0f, 24.0f);
            D2D1_COLOR_F bc = accent; bc.a = (0.45f + 0.55f * (bh / 24.0f)) * alpha;
            winrt::com_ptr<ID2D1SolidColorBrush> bbr;
            dc->CreateSolidColorBrush(bc, bbr.put());
            if (bbr) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0, bar_bot - bh, x0 + bw_slot, bar_bot), 3.5f, 3.5f), bbr.get());
        } else if (dash_br) {
            dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0, bar_bot - 4.0f, x0 + bw_slot, bar_bot), 2.0f, 2.0f), dash_br.get(), 1.0f);
        }
        draw_w_text(dc, dwrite, hrs[i], 9.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(x0 - 2.0f, bar_bot + 1.0f, x0 + bw_slot + 2.0f, rc.dist_area.bottom), dim, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    // 3. Right Side Controls: Stepper (- 250 ml +) | Big Drink Button | History & Settings
    if (card_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(rc.stepper, 17.0f, 17.0f), card_bg.get());
    float scy = (rc.stepper.top + rc.stepper.bottom) * 0.5f;
    if (inter.hovered == NotchWaterHitZone::CupMinusBtn && subtle_bg) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F((rc.cup_minus.left + rc.cup_minus.right) * 0.5f, scy), 13.0f, 13.0f), subtle_bg.get());
    }
    if (inter.hovered == NotchWaterHitZone::CupPlusBtn && subtle_bg) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F((rc.cup_plus.left + rc.cup_plus.right) * 0.5f, scy), 13.0f, 13.0f), subtle_bg.get());
    }
    draw_w_text(dc, dwrite, L"\u2212", 15.0f, DWRITE_FONT_WEIGHT_BOLD, rc.cup_minus, fg, DWRITE_TEXT_ALIGNMENT_CENTER);
    draw_w_text(dc, dwrite, L"+", 15.0f, DWRITE_FONT_WEIGHT_BOLD, rc.cup_plus, fg, DWRITE_TEXT_ALIGNMENT_CENTER);
    std::wstring cup_lbl = st.settings.unit_oz
        ? (std::to_wstring(static_cast<int>(std::round(st.settings.default_cup_ml / 29.5735))) + L" oz")
        : (std::to_wstring(st.settings.default_cup_ml) + L" ml");
    draw_w_text(dc, dwrite, cup_lbl, 12.8f, DWRITE_FONT_WEIGHT_BOLD, rc.stepper, fg, DWRITE_TEXT_ALIGNMENT_CENTER);

    // Big Drink Button
    if (accent_br) dc->FillRoundedRectangle(D2D1::RoundedRect(rc.drink_btn, 19.0f, 19.0f), accent_br.get());
    D2D1_COLOR_F dark_ink = D2D1::ColorF(0.016f, 0.125f, 0.180f, alpha);
    float dcx = (rc.drink_btn.left + rc.drink_btn.right) * 0.5f;
    float dcy = (rc.drink_btn.top + rc.drink_btn.bottom) * 0.5f;
    draw_lucide_icon(dc, LucideIcon::Droplet, dcx - 26.0f, dcy, 15.0f, dark_ink, 2.3f);
    draw_w_text(dc, dwrite, trw(L"Minum", L"Drink"), 13.8f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(dcx - 14.0f, rc.drink_btn.top, rc.drink_btn.right - 10.0f, rc.drink_btn.bottom), dark_ink);

    // Bottom Dual Buttons: History & Settings
    auto draw_outline_btn = [&](const D2D1_RECT_F& br, LucideIcon ic, const wchar_t* lbl, bool hov) {
        if (hov && subtle_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(br, 15.0f, 15.0f), subtle_bg.get());
        if (stroke_br) dc->DrawRoundedRectangle(D2D1::RoundedRect(br, 15.0f, 15.0f), stroke_br.get(), 1.0f);
        float cx = (br.left + br.right) * 0.5f;
        float cy = (br.top + br.bottom) * 0.5f;
        float text_w = static_cast<float>(std::wcslen(lbl)) * 6.0f;
        float total_w = 12.0f + 5.0f + text_w;
        float start_x = cx - total_w * 0.5f;
        draw_lucide_icon(dc, ic, start_x + 6.0f, cy, 12.0f, fg, 2.0f);
        draw_w_text(dc, dwrite, lbl, 11.2f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(start_x + 17.0f, br.top, br.right - 4.0f, br.bottom), fg);
    };
    draw_outline_btn(rc.history_btn, LucideIcon::Clock, trw(L"Riwayat", L"History"), inter.hovered == NotchWaterHitZone::OpenHistoryBtn);
    draw_outline_btn(rc.settings_btn, LucideIcon::SlidersHorizontal, trw(L"Setelan", L"Settings"), inter.hovered == NotchWaterHitZone::OpenSettingsBtn);
}

NotchWaterHitResult hit_test_notch_water_panel(
    const D2D1_RECT_F& content_rect,
    const NotchWaterState& st,
    float x_dip,
    float y_dip
) {
    if (st.sub_view != NotchWaterSubView::Capsule) {
        return hit_test_notch_water_subview(content_rect, st, x_dip, y_dip);
    }
    CapsuleRects rc = compute_capsule_rects(content_rect);
    if (pt_in_rect(rc.capsule, x_dip, y_dip)) return { NotchWaterHitZone::WaterCapsule, -1, 0.0f };
    if (pt_in_rect(rc.streak_pill, x_dip, y_dip)) return { NotchWaterHitZone::StreakPill, -1, 0.0f };
    if (pt_in_rect(rc.reminder_pill, x_dip, y_dip)) return { NotchWaterHitZone::ReminderTogglePill, -1, 0.0f };
    if (pt_in_rect(rc.cup_minus, x_dip, y_dip)) return { NotchWaterHitZone::CupMinusBtn, -1, 0.0f };
    if (pt_in_rect(rc.cup_plus, x_dip, y_dip)) return { NotchWaterHitZone::CupPlusBtn, -1, 0.0f };
    if (pt_in_rect(rc.drink_btn, x_dip, y_dip)) return { NotchWaterHitZone::DrinkBtn, -1, 0.0f };
    if (pt_in_rect(rc.history_btn, x_dip, y_dip)) return { NotchWaterHitZone::OpenHistoryBtn, -1, 0.0f };
    if (pt_in_rect(rc.settings_btn, x_dip, y_dip)) return { NotchWaterHitZone::OpenSettingsBtn, -1, 0.0f };
    return {};
}

} // namespace gili
