#include "notch/notch_prayer_types.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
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

void draw_ps_text(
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

void draw_ps_switch(ID2D1DeviceContext* dc, float x, float y, float w, float h, bool on, bool is_light, float alpha) {
    winrt::com_ptr<ID2D1SolidColorBrush> trk, knob;
    D2D1_COLOR_F on_col = is_light ? D2D1::ColorF(0.016f, 0.471f, 0.341f, alpha) : D2D1::ColorF(0.290f, 0.871f, 0.502f, alpha);
    D2D1_COLOR_F off_col = is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.16f * alpha) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f * alpha);
    dc->CreateSolidColorBrush(on ? on_col : off_col, trk.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), knob.put());
    float r = h * 0.5f;
    if (trk) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), r, r), trk.get());
    float kr = r - 2.0f;
    float kx = on ? (x + w - r) : (x + r);
    if (knob) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kx, y + r), kr, kr), knob.get());
}

LucideIcon ps_icon_for_idx(int idx) {
    static const LucideIcon kIcons[5] = {
        LucideIcon::Sunrise, LucideIcon::Sun, LucideIcon::CloudSun, LucideIcon::Sunset, LucideIcon::Moon
    };
    return kIcons[std::clamp(idx, 0, 4)];
}

D2D1_COLOR_F ps_color_for_idx(int idx, bool is_light, float alpha) {
    static const float kDarkRgb[5][3] = {
        { 0.984f, 0.573f, 0.235f },
        { 0.980f, 0.800f, 0.082f },
        { 0.961f, 0.620f, 0.043f },
        { 0.976f, 0.451f, 0.086f },
        { 0.576f, 0.773f, 0.992f }
    };
    static const float kLightRgb[5][3] = {
        { 0.855f, 0.365f, 0.043f },
        { 0.780f, 0.502f, 0.020f },
        { 0.753f, 0.396f, 0.020f },
        { 0.761f, 0.255f, 0.047f },
        { 0.231f, 0.420f, 0.890f }
    };
    int i = std::clamp(idx, 0, 4);
    const auto& rgb = is_light ? kLightRgb[i] : kDarkRgb[i];
    return D2D1::ColorF(rgb[0], rgb[1], rgb[2], alpha);
}

D2D1_RECT_F compute_vol_track_rect(const D2D1_RECT_F& body) {
    float rcard_r = body.right;
    float c2_top = body.top + 86.0f;
    float row2_y = c2_top + 29.0f + 14.0f;
    return D2D1::RectF(rcard_r - 13.0f - 146.0f, row2_y - 2.5f, rcard_r - 13.0f, row2_y + 2.5f);
}

} // namespace

float compute_prayer_volume_ratio(const D2D1_RECT_F& content_rect, float x_dip) {
    D2D1_RECT_F body = D2D1::RectF(content_rect.left + 12.0f, content_rect.top + 40.0f, content_rect.right - 12.0f, content_rect.bottom);
    D2D1_RECT_F trk = compute_vol_track_rect(body);
    return std::clamp((x_dip - trk.left) / std::max(1.0f, trk.right - trk.left), 0.0f, 1.0f);
}

void draw_notch_prayer_subview(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body,
    const NotchPrayerState& st,
    const NotchPrayerInteraction& inter,
    bool is_light,
    float alpha
) {
    D2D1_COLOR_F fg = is_light
        ? D2D1::ColorF(0.059f, 0.090f, 0.165f, alpha)
        : D2D1::ColorF(0.973f, 0.980f, 0.988f, alpha);
    D2D1_COLOR_F sub = is_light
        ? D2D1::ColorF(0.278f, 0.333f, 0.412f, alpha)
        : D2D1::ColorF(0.580f, 0.639f, 0.722f, alpha);
    D2D1_COLOR_F accent = is_light
        ? D2D1::ColorF(0.016f, 0.471f, 0.341f, alpha)
        : D2D1::ColorF(0.290f, 0.871f, 0.502f, alpha);
    D2D1_COLOR_F dark_ink = is_light
        ? D2D1::ColorF(0.973f, 0.980f, 0.988f, alpha)
        : D2D1::ColorF(0.020f, 0.110f, 0.055f, alpha);

    winrt::com_ptr<ID2D1SolidColorBrush> card_bg, card_brd, row_div, seg_bg, seg_act, accent_br, accent_tint, accent_brd,
        white_br, btn_sub, track_bg;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.032f * alpha) : D2D1::ColorF(1, 1, 1, 0.038f * alpha), card_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.095f * alpha) : D2D1::ColorF(1, 1, 1, 0.085f * alpha), card_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.06f * alpha), row_div.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.065f * alpha) : D2D1::ColorF(1, 1, 1, 0.07f * alpha), seg_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.92f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha), seg_act.put());
    dc->CreateSolidColorBrush(accent, accent_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.016f, 0.471f, 0.341f, 0.11f * alpha) : D2D1::ColorF(0.290f, 0.871f, 0.502f, 0.12f * alpha), accent_tint.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.016f, 0.471f, 0.341f, 0.32f * alpha) : D2D1::ColorF(0.290f, 0.871f, 0.502f, 0.34f * alpha), accent_brd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), white_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.065f * alpha) : D2D1::ColorF(1, 1, 1, 0.085f * alpha), btn_sub.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.13f * alpha), track_bg.put());

    // =========================================================================
    // SUB-VIEW 1: REMINDERS (1:1 PrayerRemindersView.tsx)
    // =========================================================================
    if (st.sub_view == NotchPrayerSubView::Reminders) {
        float card_h = std::min(176.0f, body.bottom - body.top - 2.0f);
        D2D1_RECT_F lcard = D2D1::RectF(body.left, body.top, body.left + 290.0f, body.top + card_h);
        if (card_bg && card_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(lcard, 20.0f, 20.0f), card_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(lcard, 20.0f, 20.0f), card_brd.get(), 1.0f);
        }

        float rh = card_h / 5.0f;
        for (int i = 0; i < 5; ++i) {
            float ry = lcard.top + rh * static_cast<float>(i);
            float cy = ry + rh * 0.5f;
            if (i > 0 && row_div) {
                dc->DrawLine(D2D1::Point2F(lcard.left + 14.0f, ry), D2D1::Point2F(lcard.right - 14.0f, ry), row_div.get(), 1.0f);
            }
            draw_lucide_icon(dc, ps_icon_for_idx(i), lcard.left + 25.0f, cy, 15.5f, ps_color_for_idx(i, is_light, alpha), 1.95f);
            draw_ps_text(dc, dwrite, prayer_display_name(i), 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(lcard.left + 44.0f, ry, lcard.left + 150.0f, ry + rh), fg);
            draw_ps_text(dc, dwrite, to_wide(prayer_format_hhmm(st.prayer_mins[static_cast<size_t>(i)])), 12.8f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(lcard.right - 110.0f, ry, lcard.right - 64.0f, ry + rh), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
            bool on = st.settings.reminder_enabled && st.settings.enabled_prayers[static_cast<size_t>(i)];
            draw_ps_switch(dc, lcard.right - 54.0f, cy - 11.5f, 40.0f, 23.0f, on, is_light, alpha);
        }

        // Right Column: Card 1 (Pre-reminder) + Card 2 (Adzan, Volume, Method)
        float rl = lcard.right + 14.0f;
        float rr = body.right;

        D2D1_RECT_F c1 = D2D1::RectF(rl, body.top, rr, body.top + 80.0f);
        if (card_bg && card_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(c1, 18.0f, 18.0f), card_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(c1, 18.0f, 18.0f), card_brd.get(), 1.0f);
        }
        draw_ps_text(dc, dwrite, trw(L"Ingatkan sebelum", L"Remind me before"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(c1.left + 13.0f, c1.top + 4.0f, c1.right - 13.0f, c1.top + 20.0f), fg);

        D2D1_RECT_F pseg = D2D1::RectF(c1.left + 13.0f, c1.top + 22.0f, c1.right - 13.0f, c1.top + 48.0f);
        if (seg_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(pseg, 9.0f, 9.0f), seg_bg.get());
        const wchar_t* plbls[4] = { trw(L"Saat adzan", L"At adzan"), trw(L"5 mnt", L"5 min"), trw(L"10 mnt", L"10 min"), trw(L"15 mnt", L"15 min") };
        const int pmins[4] = { 0, 5, 10, 15 };
        float pw = (pseg.right - pseg.left - 4.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            D2D1_RECT_F br = D2D1::RectF(pseg.left + 2.0f + pw * static_cast<float>(i), pseg.top + 2.0f,
                pseg.left + 2.0f + pw * static_cast<float>(i + 1), pseg.bottom - 2.0f);
            bool act = (i == 0) ? !st.settings.pre_reminder_enabled : (st.settings.pre_reminder_enabled && st.settings.pre_reminder_minutes == pmins[i]);
            if (act && seg_act) dc->FillRoundedRectangle(D2D1::RoundedRect(br, 7.0f, 7.0f), seg_act.get());
            draw_ps_text(dc, dwrite, plbls[i], 10.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, br, act ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        if (row_div) dc->DrawLine(D2D1::Point2F(c1.left + 13.0f, c1.top + 52.0f), D2D1::Point2F(c1.right - 13.0f, c1.top + 52.0f), row_div.get(), 1.0f);
        float a_alpha = st.settings.pre_reminder_enabled ? 1.0f : 0.65f;
        D2D1_COLOR_F afg = fg; afg.a *= a_alpha;
        draw_ps_text(dc, dwrite, trw(L"Juga saat waktu adzan", L"Also at adzan time"), 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(c1.left + 13.0f, c1.top + 53.0f, c1.right - 58.0f, c1.bottom), afg);
        bool eff_also = !st.settings.pre_reminder_enabled || st.settings.also_at_adzan;
        draw_ps_switch(dc, c1.right - 51.0f, c1.top + 55.5f, 38.0f, 21.0f, eff_also, is_light, alpha * a_alpha);

        // Card 2: Adzan + Volume + Method
        D2D1_RECT_F c2 = D2D1::RectF(rl, c1.bottom + 6.0f, rr, body.top + card_h);
        if (card_bg && card_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(c2, 18.0f, 18.0f), card_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(c2, 18.0f, 18.0f), card_brd.get(), 1.0f);
        }
        float r2h = (c2.bottom - c2.top) / 3.0f;

        // Row 1: Cohesive emerald-tinted Speaker Badge + Adzan + Test Alert + Play/Stop
        float r1cy = c2.top + r2h * 0.5f;
        D2D1_RECT_F spk_b = D2D1::RectF(c2.left + 13.0f, r1cy - 10.5f, c2.left + 34.0f, r1cy + 10.5f);
        if (accent_tint) dc->FillRoundedRectangle(D2D1::RoundedRect(spk_b, 6.5f, 6.5f), accent_tint.get());
        draw_lucide_icon(dc, LucideIcon::Volume2, (spk_b.left + spk_b.right) * 0.5f, r1cy, 12.0f, accent, 2.0f);
        draw_ps_text(dc, dwrite, L"Adzan", 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(spk_b.right + 8.0f, c2.top, c2.left + 130.0f, c2.top + r2h), fg);

        D2D1_RECT_F play_b = D2D1::RectF(c2.right - 36.0f, r1cy - 11.0f, c2.right - 14.0f, r1cy + 11.0f);
        if (st.audio_preview_playing ? accent_br : accent_tint) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F((play_b.left + play_b.right) * 0.5f, r1cy), 11.0f, 11.0f),
                st.audio_preview_playing ? accent_br.get() : accent_tint.get());
        }
        draw_lucide_icon(dc, st.audio_preview_playing ? LucideIcon::Square : LucideIcon::Play,
            (play_b.left + play_b.right) * 0.5f + (st.audio_preview_playing ? 0.0f : 0.8f), r1cy, 10.5f,
            st.audio_preview_playing ? dark_ink : accent, 2.2f);

        D2D1_RECT_F test_b = D2D1::RectF(play_b.left - 70.0f, r1cy - 10.0f, play_b.left - 8.0f, r1cy + 10.0f);
        if (btn_sub) dc->FillRoundedRectangle(D2D1::RoundedRect(test_b, 10.0f, 10.0f), btn_sub.get());
        draw_ps_text(dc, dwrite, trw(L"Tes Notif", L"Test Alert"), 10.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, test_b, fg, DWRITE_TEXT_ALIGNMENT_CENTER);

        // Row 2: Volume Slider
        float r2top = c2.top + r2h;
        if (row_div) dc->DrawLine(D2D1::Point2F(c2.left + 13.0f, r2top), D2D1::Point2F(c2.right - 13.0f, r2top), row_div.get(), 1.0f);
        draw_ps_text(dc, dwrite, L"Volume", 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(c2.left + 13.0f, r2top, c2.left + 90.0f, r2top + r2h), fg);
        D2D1_RECT_F vtrk = compute_vol_track_rect(body);
        float vcy = r2top + r2h * 0.5f;
        vtrk.top = vcy - 2.5f; vtrk.bottom = vcy + 2.5f;
        if (track_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(vtrk, 2.5f, 2.5f), track_bg.get());
        float vx = vtrk.left + (vtrk.right - vtrk.left) * (static_cast<float>(st.settings.adzan_volume) / 100.0f);
        if (accent_br && vx > vtrk.left + 1.0f) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(vtrk.left, vtrk.top, vx, vtrk.bottom), 2.5f, 2.5f), accent_br.get());
        }
        if (white_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(vx, vcy), 8.5f, 8.5f), white_br.get());

        // Row 3: Calculation Method
        float r3top = c2.top + r2h * 2.0f;
        if (row_div) dc->DrawLine(D2D1::Point2F(c2.left + 13.0f, r3top), D2D1::Point2F(c2.right - 13.0f, r3top), row_div.get(), 1.0f);
        draw_ps_text(dc, dwrite, trw(L"Metode", L"Method"), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(c2.left + 13.0f, r3top, c2.left + 84.0f, c2.bottom), fg);
        float mcy = r3top + r2h * 0.5f;
        D2D1_RECT_F mseg = D2D1::RectF(c2.right - 188.0f, mcy - 11.5f, c2.right - 13.0f, mcy + 11.5f);
        if (seg_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(mseg, 8.0f, 8.0f), seg_bg.get());
        const wchar_t* mlbls[3] = { L"Kemenag RI", L"MWL", L"Makkah" };
        float mw[3] = { 74.0f, 44.0f, 51.0f };
        float mx = mseg.left + 2.0f;
        for (int i = 0; i < 3; ++i) {
            D2D1_RECT_F mr = D2D1::RectF(mx, mseg.top + 2.0f, mx + mw[i], mseg.bottom - 2.0f);
            bool act = (st.settings.calc_method_idx == i);
            if (act && seg_act) dc->FillRoundedRectangle(D2D1::RoundedRect(mr, 6.0f, 6.0f), seg_act.get());
            draw_ps_text(dc, dwrite, mlbls[i], 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, mr, act ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
            mx += mw[i] + 1.0f;
        }
        return;
    }

    // =========================================================================
    // SUB-VIEW 2: LOCATION (1:1 PrayerLocationView.tsx — Search + 5x2 Preset Grid)
    // =========================================================================
    D2D1_RECT_F sbox = D2D1::RectF(body.left, body.top + 4.0f, body.right, body.top + 36.0f);
    if (card_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(sbox, 14.0f, 14.0f), card_bg.get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(sbox, 14.0f, 14.0f), st.search_focused ? accent_br.get() : card_brd.get(), 1.0f);
    float scy = (sbox.top + sbox.bottom) * 0.5f;
    draw_lucide_icon(dc, LucideIcon::Search, sbox.left + 17.0f, scy, 13.5f, sub, 2.0f);
    std::wstring qtxt = st.city_query.empty() ? std::wstring(trw(L"Cari nama kota (mis. Bandung, Surabaya, Medan)...", L"Search city name (e.g. Bandung, Surabaya, Medan)...")) : (to_wide(st.city_query) + (st.search_focused ? L"|" : L""));
    if (st.city_query.empty() && st.search_focused && accent_br) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(sbox.left + 32.0f, scy - 7.5f, sbox.left + 33.6f, scy + 7.5f), 0.8f, 0.8f), accent_br.get());
    }
    draw_ps_text(dc, dwrite, qtxt, 12.0f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(sbox.left + (st.city_query.empty() && st.search_focused ? 36.0f : 32.0f), sbox.top, sbox.right - 30.0f, sbox.bottom), st.city_query.empty() ? sub : fg);
    if (!st.city_query.empty()) {
        draw_lucide_icon(dc, LucideIcon::X, sbox.right - 16.0f, scy, 12.5f, sub, 2.0f);
    }

    D2D1_RECT_F area = D2D1::RectF(body.left, sbox.bottom + 10.0f, body.right, body.bottom - 2.0f);
    const auto& cities = prayer_preset_cities();

    if (st.city_query.size() < 2) {
        // 5x2 Preset Indonesian City Grid
        float gap = 8.0f;
        float cw = (area.right - area.left - gap * 4.0f) / 5.0f;
        float ch = 44.0f;
        for (int i = 0; i < static_cast<int>(cities.size()) && i < 10; ++i) {
            int col = i % 5;
            int row = i / 5;
            D2D1_RECT_F cr = D2D1::RectF(area.left + static_cast<float>(col) * (cw + gap), area.top + static_cast<float>(row) * (ch + gap),
                area.left + static_cast<float>(col) * (cw + gap) + cw, area.top + static_cast<float>(row) * (ch + gap) + ch);
            bool sel = (cities[static_cast<size_t>(i)].name == st.location_name);
            bool hov = (inter.hovered == NotchPrayerHitZone::LocCityItem && inter.hovered_index == i);
            if (sel && accent_tint && accent_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(cr, 12.0f, 12.0f), accent_tint.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(cr, 12.0f, 12.0f), accent_brd.get(), 1.0f);
                if (accent_br) {
                    float ccx = (cr.left + cr.right) * 0.5f;
                    dc->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(ccx - 10.0f, cr.top + 1.0f, ccx + 10.0f, cr.top + 3.2f), 1.1f, 1.1f),
                        accent_br.get());
                }
            } else {
                if (hov ? btn_sub : card_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(cr, 12.0f, 12.0f), (hov ? btn_sub : card_bg).get());
                if (card_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(cr, 12.0f, 12.0f), card_brd.get(), 1.0f);
            }
            draw_ps_text(dc, dwrite, to_wide(cities[static_cast<size_t>(i)].name), 12.0f,
                sel ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM, cr, sel ? accent : fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    } else {
        auto idxs = prayer_filtered_city_indices(st.city_query);
        if (idxs.empty()) {
            D2D1_RECT_F rr = D2D1::RectF(area.left, area.top, area.right, area.top + 36.0f);
            bool hov = (inter.hovered == NotchPrayerHitZone::LocCityItem && inter.hovered_index == -2);
            if (hov ? btn_sub : card_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(rr, 12.0f, 12.0f), (hov ? btn_sub : card_bg).get());
            if (accent_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(rr, 12.0f, 12.0f), accent_brd.get(), 1.0f);
            float rcy = (rr.top + rr.bottom) * 0.5f;
            draw_lucide_icon(dc, LucideIcon::MapPin, rr.left + 16.0f, rcy, 13.0f, accent, 2.0f);
            std::wstring lbl = std::wstring(trw(L"Gunakan lokasi: ", L"Use location: ")) + to_wide(st.city_query);
            draw_ps_text(dc, dwrite, lbl, 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(rr.left + 30.0f, rr.top, rr.right - 68.0f, rr.bottom), fg);
            draw_ps_text(dc, dwrite, trw(L"Enter", L"Enter"), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(rr.right - 64.0f, rr.top, rr.right - 12.0f, rr.bottom), accent, DWRITE_TEXT_ALIGNMENT_TRAILING);
        } else {
            dc->PushAxisAlignedClip(area, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            float y = area.top - st.search_scroll_y;
            for (int ci : idxs) {
                D2D1_RECT_F rr = D2D1::RectF(area.left, y, area.right, y + 34.0f);
                bool hov = (inter.hovered == NotchPrayerHitZone::LocCityItem && inter.hovered_index == ci);
                if (hov && btn_sub) dc->FillRoundedRectangle(D2D1::RoundedRect(rr, 12.0f, 12.0f), btn_sub.get());
                float rcy = (rr.top + rr.bottom) * 0.5f;
                draw_lucide_icon(dc, LucideIcon::MapPin, rr.left + 16.0f, rcy, 13.0f, accent, 2.0f);
                draw_ps_text(dc, dwrite, to_wide(cities[static_cast<size_t>(ci)].name), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(rr.left + 30.0f, rr.top, rr.left + 160.0f, rr.bottom), fg);
                draw_ps_text(dc, dwrite, to_wide(cities[static_cast<size_t>(ci)].admin + ", Indonesia"), 11.0f, DWRITE_FONT_WEIGHT_NORMAL,
                    D2D1::RectF(rr.left + 160.0f, rr.top, rr.right - 12.0f, rr.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
                y += 38.0f;
            }
            dc->PopAxisAlignedClip();
        }
    }
}

NotchPrayerHitResult hit_test_notch_prayer_subview(
    const D2D1_RECT_F& body,
    const NotchPrayerState& st,
    float x,
    float y
) {
    if (st.sub_view == NotchPrayerSubView::Reminders) {
        float card_h = std::min(176.0f, body.bottom - body.top - 2.0f);
        D2D1_RECT_F lcard = D2D1::RectF(body.left, body.top, body.left + 290.0f, body.top + card_h);
        if (pt_in_rect(lcard, x, y)) {
            float rh = card_h / 5.0f;
            int idx = std::clamp(static_cast<int>((y - lcard.top) / rh), 0, 4);
            if (x >= lcard.right - 64.0f) return { NotchPrayerHitZone::RemPrayerSwitch, idx, 0.0f };
        }

        float rl = lcard.right + 14.0f;
        float rr = body.right;
        D2D1_RECT_F c1 = D2D1::RectF(rl, body.top, rr, body.top + 80.0f);
        D2D1_RECT_F pseg = D2D1::RectF(c1.left + 13.0f, c1.top + 22.0f, c1.right - 13.0f, c1.top + 48.0f);
        if (pt_in_rect(pseg, x, y)) {
            float pw = (pseg.right - pseg.left - 4.0f) / 4.0f;
            int idx = std::clamp(static_cast<int>((x - pseg.left - 2.0f) / pw), 0, 3);
            return { NotchPrayerHitZone::RemPreBeforeBtn, idx, 0.0f };
        }
        if (pt_in_rect(D2D1::RectF(c1.right - 60.0f, c1.top + 50.0f, c1.right, c1.bottom), x, y)) {
            return { NotchPrayerHitZone::RemAlsoAtAdzanSwitch, -1, 0.0f };
        }

        D2D1_RECT_F c2 = D2D1::RectF(rl, c1.bottom + 6.0f, rr, body.top + card_h);
        float r2h = (c2.bottom - c2.top) / 3.0f;
        float r1cy = c2.top + r2h * 0.5f;
        D2D1_RECT_F play_b = D2D1::RectF(c2.right - 36.0f, r1cy - 11.0f, c2.right - 14.0f, r1cy + 11.0f);
        D2D1_RECT_F test_b = D2D1::RectF(play_b.left - 70.0f, r1cy - 10.0f, play_b.left - 8.0f, r1cy + 10.0f);
        if (pt_in_rect(play_b, x, y)) return { NotchPrayerHitZone::RemPlayAudioBtn, -1, 0.0f };
        if (pt_in_rect(test_b, x, y)) return { NotchPrayerHitZone::RemTestAlertBtn, -1, 0.0f };

        float r2top = c2.top + r2h;
        D2D1_RECT_F vtrk = compute_vol_track_rect(body);
        if (x >= vtrk.left - 10.0f && x <= vtrk.right + 10.0f && y >= r2top && y <= r2top + r2h) {
            float ratio = std::clamp((x - vtrk.left) / std::max(1.0f, vtrk.right - vtrk.left), 0.0f, 1.0f);
            return { NotchPrayerHitZone::RemVolumeSlider, -1, ratio };
        }

        float r3top = c2.top + r2h * 2.0f;
        float mcy = r3top + r2h * 0.5f;
        D2D1_RECT_F mseg = D2D1::RectF(c2.right - 188.0f, mcy - 11.5f, c2.right - 13.0f, mcy + 11.5f);
        if (pt_in_rect(mseg, x, y)) {
            float mw[3] = { 74.0f, 44.0f, 51.0f };
            float mx = mseg.left + 2.0f;
            for (int i = 0; i < 3; ++i) {
                if (x >= mx && x <= mx + mw[i]) return { NotchPrayerHitZone::RemCalcMethodBtn, i, 0.0f };
                mx += mw[i] + 1.0f;
            }
        }
        return {};
    }

    // Location Sub-View
    D2D1_RECT_F sbox = D2D1::RectF(body.left, body.top + 4.0f, body.right, body.top + 36.0f);
    if (pt_in_rect(sbox, x, y)) {
        if (!st.city_query.empty() && x >= sbox.right - 28.0f) return { NotchPrayerHitZone::LocSearchClearBtn, -1, 0.0f };
        return { NotchPrayerHitZone::LocSearchBox, -1, 0.0f };
    }
    D2D1_RECT_F area = D2D1::RectF(body.left, sbox.bottom + 10.0f, body.right, body.bottom - 2.0f);
    if (!pt_in_rect(area, x, y)) return {};

    if (st.city_query.size() < 2) {
        float gap = 8.0f;
        float cw = (area.right - area.left - gap * 4.0f) / 5.0f;
        float ch = 44.0f;
        for (int i = 0; i < static_cast<int>(prayer_preset_cities().size()) && i < 10; ++i) {
            int col = i % 5;
            int row = i / 5;
            D2D1_RECT_F cr = D2D1::RectF(area.left + static_cast<float>(col) * (cw + gap), area.top + static_cast<float>(row) * (ch + gap),
                area.left + static_cast<float>(col) * (cw + gap) + cw, area.top + static_cast<float>(row) * (ch + gap) + ch);
            if (pt_in_rect(cr, x, y)) return { NotchPrayerHitZone::LocCityItem, i, 0.0f };
        }
    } else {
        auto idxs = prayer_filtered_city_indices(st.city_query);
        if (idxs.empty()) {
            if (y >= area.top && y <= area.top + 36.0f) return { NotchPrayerHitZone::LocCityItem, -2, 0.0f };
        } else {
            float ry = area.top - st.search_scroll_y;
            for (int ci : idxs) {
                if (y >= ry && y <= ry + 34.0f) return { NotchPrayerHitZone::LocCityItem, ci, 0.0f };
                ry += 38.0f;
            }
        }
    }
    return {};
}

} // namespace gili
