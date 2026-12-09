#include "notch/notch_prayer_types.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <algorithm>
#include <cctype>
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

void draw_p_text(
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

void draw_nav_circle(ID2D1DeviceContext* dc, const D2D1_RECT_F& rc, bool enabled, bool hov, bool is_light, float alpha) {
    float cx = (rc.left + rc.right) * 0.5f;
    float cy = (rc.top + rc.bottom) * 0.5f;
    D2D1_COLOR_F bg = !enabled
        ? (is_light ? D2D1::ColorF(0, 0, 0, 0.04f * alpha) : D2D1::ColorF(0.09f, 0.09f, 0.11f, 0.5f * alpha))
        : (hov ? (is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(0.14f, 0.14f, 0.17f, alpha))
               : (is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(0.09f, 0.09f, 0.11f, alpha)));
    D2D1_COLOR_F brd = is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, (enabled ? 0.14f : 0.07f) * alpha);
    winrt::com_ptr<ID2D1SolidColorBrush> b1, b2;
    if (SUCCEEDED(dc->CreateSolidColorBrush(bg, b1.put()))) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 16.0f, 16.0f), b1.get());
    }
    if (SUCCEEDED(dc->CreateSolidColorBrush(brd, b2.put()))) {
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 16.0f, 16.0f), b2.get(), 1.0f);
    }
}

void draw_ios_switch(ID2D1DeviceContext* dc, float x, float y, float w, float h, bool on, float alpha) {
    winrt::com_ptr<ID2D1SolidColorBrush> trk, knob;
    dc->CreateSolidColorBrush(on ? D2D1::ColorF(0.188f, 0.820f, 0.345f, alpha) : D2D1::ColorF(0.224f, 0.224f, 0.239f, alpha), trk.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), knob.put());
    float r = h * 0.5f;
    if (trk) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), r, r), trk.get());
    float kr = r - 2.0f;
    float kx = on ? (x + w - r) : (x + r);
    if (knob) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kx, y + r), kr, kr), knob.get());
}

void draw_progress_ring(ID2D1DeviceContext* dc, float cx, float cy, float r, float frac, float alpha) {
    winrt::com_ptr<ID2D1SolidColorBrush> trk, glow, fg;
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.10f * alpha), trk.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.188f, 0.820f, 0.345f, 0.25f * alpha), glow.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.188f, 0.820f, 0.345f, alpha), fg.put());
    if (trk) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), trk.get(), 6.5f);

    float ratio = std::clamp(frac, 0.05f, 0.99f);
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;
    winrt::com_ptr<ID2D1PathGeometry> geo;
    winrt::com_ptr<ID2D1GeometrySink> sink;
    if (FAILED(factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))) return;
    float a0 = -1.5707963f;
    float a1 = a0 + ratio * 6.2831853f;
    sink->BeginFigure(D2D1::Point2F(cx + r * std::cos(a0), cy + r * std::sin(a0)), D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddArc(D2D1::ArcSegment(
        D2D1::Point2F(cx + r * std::cos(a1), cy + r * std::sin(a1)),
        D2D1::SizeF(r, r), 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE,
        (ratio > 0.5f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();

    winrt::com_ptr<ID2D1StrokeStyle> round_st;
    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND);
    factory->CreateStrokeStyle(sp, nullptr, 0, round_st.put());
    if (glow) dc->DrawGeometry(geo.get(), glow.get(), 10.5f, round_st.get());
    if (fg) dc->DrawGeometry(geo.get(), fg.get(), 6.5f, round_st.get());
}

LucideIcon prayer_icon_for_idx(int idx) {
    static const LucideIcon kIcons[5] = {
        LucideIcon::Sunrise,
        LucideIcon::Sun,
        LucideIcon::CloudSun,
        LucideIcon::Sunset,
        LucideIcon::Moon
    };
    return kIcons[std::clamp(idx, 0, 4)];
}

D2D1_COLOR_F prayer_color_for_idx(int idx, float alpha) {
    static const float kRgb[5][3] = {
        { 0.984f, 0.573f, 0.235f }, // Fajr #FB923C
        { 0.980f, 0.800f, 0.082f }, // Dhuhr #FACC15
        { 0.961f, 0.620f, 0.043f }, // Asr #F59E0B
        { 0.976f, 0.451f, 0.086f }, // Maghrib #F97316
        { 0.506f, 0.549f, 0.973f }  // Isha #818CF8
    };
    int i = std::clamp(idx, 0, 4);
    return D2D1::ColorF(kRgb[i][0], kRgb[i][1], kRgb[i][2], alpha);
}

struct PrayerHeaderRects {
    D2D1_RECT_F row{};
    D2D1_RECT_F prev_btn{};
    D2D1_RECT_F notif_btn{};
    D2D1_RECT_F loc_pill{};
    D2D1_RECT_F rem_pill{};
    D2D1_RECT_F set_btn{};
    D2D1_RECT_F next_btn{};
    D2D1_RECT_F body_rect{};
    // Sub-view header controls
    D2D1_RECT_F sub_back{};
    D2D1_RECT_F all_switch{};
    D2D1_RECT_F gps_btn{};
    D2D1_RECT_F calc_btns[3]{};
};

PrayerHeaderRects compute_prayer_header(const D2D1_RECT_F& cr) {
    PrayerHeaderRects h{};
    float l = cr.left + 12.0f;
    float rt = cr.right - 12.0f;
    float ty = cr.top + 2.0f;
    h.row = D2D1::RectF(l, ty, rt, ty + 32.0f);
    h.prev_btn = D2D1::RectF(l, ty, l + 32.0f, ty + 32.0f);
    h.notif_btn = D2D1::RectF(l + 40.0f, ty, l + 72.0f, ty + 32.0f);
    h.loc_pill = D2D1::RectF(l + 80.0f, ty + 2.0f, l + 218.0f, ty + 30.0f);

    h.next_btn = D2D1::RectF(rt - 32.0f, ty, rt, ty + 32.0f);
    h.set_btn = D2D1::RectF(rt - 72.0f, ty, rt - 40.0f, ty + 32.0f);
    h.rem_pill = D2D1::RectF(rt - 178.0f, ty + 2.0f, rt - 80.0f, ty + 30.0f);

    h.sub_back = h.prev_btn;
    h.all_switch = D2D1::RectF(rt - 40.0f, ty + 4.0f, rt, ty + 28.0f);

    h.gps_btn = D2D1::RectF(rt - 56.0f, ty + 2.0f, rt, ty + 30.0f);
    float seg_r = h.gps_btn.left - 8.0f;
    float seg_w[3] = { 76.0f, 44.0f, 56.0f };
    float cx = seg_r;
    for (int i = 2; i >= 0; --i) {
        h.calc_btns[i] = D2D1::RectF(cx - seg_w[i], ty + 4.0f, cx, ty + 28.0f);
        cx -= (seg_w[i] + 2.0f);
    }

    h.body_rect = D2D1::RectF(l, ty + 38.0f, rt, cr.bottom);
    return h;
}

} // namespace

const std::vector<NotchPrayerCity>& prayer_preset_cities() {
    static const std::vector<NotchPrayerCity> kCities = {
        { "Jakarta", "DKI Jakarta", 0 },
        { "Bandung", "Jawa Barat", -3 },
        { "Surabaya", "Jawa Timur", -23 },
        { "Yogyakarta", "DI Yogyakarta", -14 },
        { "Semarang", "Jawa Tengah", -14 },
        { "Malang", "Jawa Timur", -22 },
        { "Medan", "Sumatera Utara", 33 },
        { "Makassar", "Sulawesi Selatan", 12 },
        { "Denpasar", "Bali", 25 },
        { "Balikpapan", "Kalimantan Timur", 18 }
    };
    return kCities;
}

void prayer_recompute_timings(NotchPrayerState& st, int city_offset_min) {
    int meth_fajr = (st.settings.calc_method_idx == 1) ? 4 : (st.settings.calc_method_idx == 2 ? 2 : 0);
    int meth_isha = (st.settings.calc_method_idx == 2) ? 10 : (st.settings.calc_method_idx == 1 ? -4 : 0);
    auto clamp_m = [](int m) { return std::clamp(m, 0, 1439); };
    st.imsak_min = clamp_m(4 * 60 + 1 + city_offset_min + meth_fajr);
    st.sunrise_min = clamp_m(5 * 60 + 31 + city_offset_min);
    st.prayer_mins[0] = clamp_m(4 * 60 + 11 + city_offset_min + meth_fajr);
    st.prayer_mins[1] = clamp_m(11 * 60 + 51 + city_offset_min);
    st.prayer_mins[2] = clamp_m(15 * 60 + 14 + city_offset_min);
    st.prayer_mins[3] = clamp_m(17 * 60 + 58 + city_offset_min);
    st.prayer_mins[4] = clamp_m(19 * 60 + 13 + city_offset_min + meth_isha);
}

void populate_demo_prayer_state(NotchPrayerState& st) {
    st = NotchPrayerState{};
    prayer_recompute_timings(st, 0);
}

std::string prayer_format_hhmm(int minutes_from_midnight) {
    int m = ((minutes_from_midnight % 1440) + 1440) % 1440;
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d", m / 60, m % 60);
    return buf;
}

std::string prayer_format_countdown(int remaining_minutes) {
    int r = std::max(1, remaining_minutes);
    int h = r / 60;
    int m = r % 60;
    const char* hu = tr("j", "h");
    char buf[24]{};
    if (h > 0 && m > 0) std::snprintf(buf, sizeof(buf), "%d%s %dm", h, hu, m);
    else if (h > 0) std::snprintf(buf, sizeof(buf), "%d%s", h, hu);
    else std::snprintf(buf, sizeof(buf), "%dm", m);
    return buf;
}

const wchar_t* prayer_display_name(int idx) {
    static const wchar_t* kNamesId[5] = { L"Subuh", L"Dzuhur", L"Ashar", L"Maghrib", L"Isya" };
    static const wchar_t* kNamesEn[5] = { L"Fajr", L"Dhuhr", L"Asr", L"Maghrib", L"Isha" };
    int i = std::clamp(idx, 0, 4);
    return is_id_ui() ? kNamesId[i] : kNamesEn[i];
}

int prayer_enabled_count(const NotchPrayerState& st) {
    if (!st.settings.reminder_enabled) return 0;
    int c = 0;
    for (bool b : st.settings.enabled_prayers) if (b) ++c;
    return c;
}

NotchPrayerComputedStatus prayer_compute_live_status(const NotchPrayerState& st) {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    int cur = static_cast<int>(now.wHour) * 60 + static_cast<int>(now.wMinute);

    NotchPrayerComputedStatus out{};
    int fajr = st.prayer_mins[0];
    int isha = st.prayer_mins[4];

    bool found = false;
    int prev_m = fajr, next_m = isha;
    for (int i = 0; i < 5; ++i) {
        if (cur < st.prayer_mins[static_cast<size_t>(i)]) {
            out.next_idx = i;
            out.is_tomorrow = false;
            next_m = st.prayer_mins[static_cast<size_t>(i)];
            prev_m = (i == 0) ? (next_m - (1440 - isha + fajr)) : st.prayer_mins[static_cast<size_t>(i - 1)];
            out.remaining_min = std::max(1, next_m - cur);
            found = true;
            break;
        }
    }
    if (!found) {
        out.next_idx = 0;
        out.is_tomorrow = true;
        prev_m = isha;
        next_m = 1440 + fajr;
        out.remaining_min = std::max(1, next_m - cur);
    }

    int span = std::max(1, next_m - prev_m);
    int elapsed = std::clamp(cur - prev_m, 0, span);
    out.ring_fraction = std::clamp(static_cast<float>(elapsed) / static_cast<float>(span), 0.06f, 0.98f);

    float day_span = static_cast<float>(std::max(1, isha - fajr));
    for (int i = 0; i < 5; ++i) {
        out.milestone_pcts[static_cast<size_t>(i)] =
            std::clamp(static_cast<float>(st.prayer_mins[static_cast<size_t>(i)] - fajr) / day_span * 100.0f, 0.0f, 100.0f);
    }
    out.day_progress_pct = std::clamp(static_cast<float>(cur - fajr) / day_span * 100.0f, 0.0f, 100.0f);

    if (cur < fajr || cur >= isha) {
        out.is_night = true;
        out.celestial_color = D2D1::ColorF(0.647f, 0.706f, 0.988f, 1.0f);
        out.celestial_glow = D2D1::ColorF(0.506f, 0.549f, 0.973f, 0.45f);
    } else if (cur < st.sunrise_min + 45) {
        out.celestial_color = D2D1::ColorF(0.984f, 0.573f, 0.235f, 1.0f);
        out.celestial_glow = D2D1::ColorF(0.984f, 0.573f, 0.235f, 0.45f);
    } else if (cur < st.prayer_mins[1]) {
        out.celestial_color = D2D1::ColorF(0.984f, 0.749f, 0.141f, 1.0f);
        out.celestial_glow = D2D1::ColorF(0.984f, 0.749f, 0.141f, 0.45f);
    } else if (cur < st.prayer_mins[2]) {
        out.celestial_color = D2D1::ColorF(0.992f, 0.878f, 0.278f, 1.0f);
        out.celestial_glow = D2D1::ColorF(0.980f, 0.800f, 0.082f, 0.45f);
    } else if (cur < st.prayer_mins[3]) {
        out.celestial_color = D2D1::ColorF(0.961f, 0.620f, 0.043f, 1.0f);
        out.celestial_glow = D2D1::ColorF(0.961f, 0.620f, 0.043f, 0.45f);
    } else {
        out.celestial_color = D2D1::ColorF(0.976f, 0.451f, 0.086f, 1.0f);
        out.celestial_glow = D2D1::ColorF(0.976f, 0.451f, 0.086f, 0.45f);
    }
    return out;
}

void prayer_select_city(NotchPrayerState& st, const std::string& name, int offset_min, bool custom) {
    st.location_name = name;
    st.is_custom_city = custom;
    st.city_query.clear();
    st.search_focused = false;
    st.sub_view = NotchPrayerSubView::Main;
    prayer_recompute_timings(st, offset_min);
}

void prayer_toggle_completed(NotchPrayerState& st, int idx) {
    if (idx < 0 || idx >= 5) return;
    st.completed[static_cast<size_t>(idx)] = !st.completed[static_cast<size_t>(idx)];
}

void prayer_toggle_single_notif(NotchPrayerState& st, int idx) {
    if (idx < 0 || idx >= 5) return;
    if (!st.settings.reminder_enabled) {
        st.settings.reminder_enabled = true;
        st.settings.enabled_prayers[static_cast<size_t>(idx)] = true;
        return;
    }
    st.settings.enabled_prayers[static_cast<size_t>(idx)] = !st.settings.enabled_prayers[static_cast<size_t>(idx)];
    bool any_on = false;
    for (bool b : st.settings.enabled_prayers) if (b) any_on = true;
    st.settings.reminder_enabled = any_on;
}

void prayer_toggle_all_reminders(NotchPrayerState& st) {
    bool next = !st.settings.reminder_enabled;
    if (next) {
        bool any_on = false;
        for (bool b : st.settings.enabled_prayers) if (b) any_on = true;
        if (!any_on) st.settings.enabled_prayers = { true, true, true, true, true };
    }
    st.settings.reminder_enabled = next;
}

void prayer_set_calc_method(NotchPrayerState& st, int method_idx) {
    st.settings.calc_method_idx = std::clamp(method_idx, 0, 2);
    int off = 0;
    for (const auto& c : prayer_preset_cities()) {
        if (c.name == st.location_name) { off = c.offset_min; break; }
    }
    prayer_recompute_timings(st, off);
}

std::vector<int> prayer_filtered_city_indices(const std::string& query) {
    const auto& cities = prayer_preset_cities();
    std::string q;
    for (char ch : query) q.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    std::vector<int> out;
    for (int i = 0; i < static_cast<int>(cities.size()); ++i) {
        std::string hay = cities[static_cast<size_t>(i)].name + " " + cities[static_cast<size_t>(i)].admin;
        for (char& ch : hay) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (q.empty() || hay.find(q) != std::string::npos) out.push_back(i);
    }
    return out;
}

void draw_notch_prayer_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& cr,
    const NotchPrayerState& st,
    const NotchPrayerInteraction& inter,
    bool has_prev,
    bool has_next,
    int unread_notifs,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite) return;
    PrayerHeaderRects h = compute_prayer_header(cr);

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.063f, 0.094f, 0.157f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = D2D1::ColorF(0.557f, 0.557f, 0.576f, alpha);
    D2D1_COLOR_F accent = D2D1::ColorF(0.188f, 0.820f, 0.345f, alpha); // #30D158
    D2D1_COLOR_F dark_ink = D2D1::ColorF(0.016f, 0.129f, 0.059f, alpha); // #04210F

    winrt::com_ptr<ID2D1SolidColorBrush> pill_bg, pill_brd, accent_br, blue_dot, seg_bg, seg_act;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.07f * alpha), pill_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.07f * alpha) : D2D1::ColorF(1, 1, 1, 0.08f * alpha), pill_brd.put());
    dc->CreateSolidColorBrush(accent, accent_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.231f, 0.510f, 0.965f, alpha), blue_dot.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.463f, 0.463f, 0.502f, 0.24f * alpha), seg_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.388f, 0.388f, 0.400f, alpha), seg_act.put());

    // Green pill gradient (#3BE07A -> #22C55E)
    D2D1_GRADIENT_STOP gstops[2] = {
        { 0.0f, D2D1::ColorF(0.231f, 0.878f, 0.478f, alpha) },
        { 1.0f, D2D1::ColorF(0.133f, 0.773f, 0.369f, alpha) }
    };
    winrt::com_ptr<ID2D1GradientStopCollection> ggsc;
    winrt::com_ptr<ID2D1LinearGradientBrush> green_grad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gstops, 2, ggsc.put()))) {
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, h.row.top), D2D1::Point2F(0, h.row.bottom)), ggsc.get(), green_grad.put());
    }

    // =========================================================================
    // CUSTOM 32px HEADER ROW (1:1 PrayerReminderPanel.tsx)
    // =========================================================================
    if (st.sub_view == NotchPrayerSubView::Main) {
        // Left: Prev, Notif Bell, Location Pill
        draw_nav_circle(dc, h.prev_btn, has_prev, inter.hovered == NotchPrayerHitZone::HeaderPrevBtn, is_light, alpha);
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, (h.prev_btn.left + h.prev_btn.right) * 0.5f, (h.prev_btn.top + h.prev_btn.bottom) * 0.5f,
            15.5f, has_prev ? fg : D2D1::ColorF(1, 1, 1, 0.28f * alpha), 2.1f);

        draw_nav_circle(dc, h.notif_btn, true, inter.hovered == NotchPrayerHitZone::HeaderNotifBtn, is_light, alpha);
        draw_lucide_icon(dc, LucideIcon::Bell, (h.notif_btn.left + h.notif_btn.right) * 0.5f, (h.notif_btn.top + h.notif_btn.bottom) * 0.5f, 15.0f, fg, 2.0f);
        if (unread_notifs > 0 && blue_dot) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(h.notif_btn.right - 6.0f, h.notif_btn.top + 6.0f), 3.6f, 3.6f), blue_dot.get());
        }

        if (pill_bg && pill_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(h.loc_pill, 14.0f, 14.0f), pill_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(h.loc_pill, 14.0f, 14.0f), pill_brd.get(), 1.0f);
        }
        float lcy = (h.loc_pill.top + h.loc_pill.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::MapPin, h.loc_pill.left + 13.0f, lcy, 11.5f, accent, 2.2f);
        draw_p_text(dc, dwrite, to_wide(st.location_name), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(h.loc_pill.left + 22.0f, h.loc_pill.top, h.loc_pill.right - 42.0f, h.loc_pill.bottom), fg);
        draw_p_text(dc, dwrite, st.is_custom_city ? trw(L"Kustom", L"Custom") : L"GPS", 10.2f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(h.loc_pill.right - 46.0f, h.loc_pill.top, h.loc_pill.right - 9.0f, h.loc_pill.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

        // Centered Title
        draw_p_text(dc, dwrite, trw(L"Sholat", L"Prayer"), 18.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, h.row, fg, DWRITE_TEXT_ALIGNMENT_CENTER);

        // Right: Reminders Green Pill, Settings, Next
        if (green_grad) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(h.rem_pill, 14.0f, 14.0f), green_grad.get());
        }
        float rcx_p = (h.rem_pill.left + h.rem_pill.right) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::Bell, rcx_p - 31.0f, lcy, 12.0f, dark_ink, 2.3f);
        draw_p_text(dc, dwrite, trw(L"Pengingat", L"Reminders"), 11.5f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(rcx_p - 21.0f, h.rem_pill.top, h.rem_pill.right - 4.0f, h.rem_pill.bottom), dark_ink);

        draw_nav_circle(dc, h.set_btn, true, inter.hovered == NotchPrayerHitZone::HeaderSettingsBtn, is_light, alpha);
        draw_lucide_icon(dc, LucideIcon::Settings, (h.set_btn.left + h.set_btn.right) * 0.5f, (h.set_btn.top + h.set_btn.bottom) * 0.5f, 15.0f, fg, 2.0f);

        draw_nav_circle(dc, h.next_btn, has_next, inter.hovered == NotchPrayerHitZone::HeaderNextBtn, is_light, alpha);
        draw_lucide_icon(dc, LucideIcon::ChevronRight, (h.next_btn.left + h.next_btn.right) * 0.5f, (h.next_btn.top + h.next_btn.bottom) * 0.5f,
            15.5f, has_next ? fg : D2D1::ColorF(1, 1, 1, 0.28f * alpha), 2.1f);
    } else if (st.sub_view == NotchPrayerSubView::Reminders) {
        draw_nav_circle(dc, h.sub_back, true, inter.hovered == NotchPrayerHitZone::HeaderSubBackBtn, is_light, alpha);
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, (h.sub_back.left + h.sub_back.right) * 0.5f, (h.sub_back.top + h.sub_back.bottom) * 0.5f, 15.5f, fg, 2.1f);
        draw_p_text(dc, dwrite, std::to_wstring(prayer_enabled_count(st)) + trw(L" dari 5 sholat aktif", L" of 5 prayers on"), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(h.sub_back.right + 10.0f, h.row.top, h.sub_back.right + 150.0f, h.row.bottom), sub);
        draw_p_text(dc, dwrite, trw(L"Pengingat", L"Reminders"), 18.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, h.row, fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_p_text(dc, dwrite, trw(L"Semua pengingat", L"All reminders"), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(h.all_switch.left - 110.0f, h.row.top, h.all_switch.left - 10.0f, h.row.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
        draw_ios_switch(dc, h.all_switch.left, h.all_switch.top, 40.0f, 24.0f, st.settings.reminder_enabled, alpha);
        draw_notch_prayer_subview(dc, dwrite, h.body_rect, st, inter, is_light, alpha);
        return;
    } else {
        draw_nav_circle(dc, h.sub_back, true, inter.hovered == NotchPrayerHitZone::HeaderSubBackBtn, is_light, alpha);
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, (h.sub_back.left + h.sub_back.right) * 0.5f, (h.sub_back.top + h.sub_back.bottom) * 0.5f, 15.5f, fg, 2.1f);
        draw_p_text(dc, dwrite, to_wide(st.location_name) + (st.is_custom_city ? trw(L" (Kustom)", L" (Custom)") : L" (GPS)"), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(h.sub_back.right + 8.0f, h.row.top, h.sub_back.right + 148.0f, h.row.bottom), sub);
        draw_p_text(dc, dwrite, trw(L"Lokasi", L"Location"), 18.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, h.row, fg, DWRITE_TEXT_ALIGNMENT_CENTER);

        D2D1_RECT_F seg_outer = D2D1::RectF(h.calc_btns[0].left - 2.0f, h.row.top + 2.0f, h.calc_btns[2].right + 2.0f, h.row.bottom - 2.0f);
        if (seg_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(seg_outer, 10.0f, 10.0f), seg_bg.get());
        const wchar_t* mlbls[3] = { L"Kemenag RI", L"MWL", L"Makkah" };
        for (int i = 0; i < 3; ++i) {
            bool act = (st.settings.calc_method_idx == i);
            if (act && seg_act) dc->FillRoundedRectangle(D2D1::RoundedRect(h.calc_btns[i], 8.0f, 8.0f), seg_act.get());
            draw_p_text(dc, dwrite, mlbls[i], 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, h.calc_btns[i], act ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        if (green_grad) dc->FillRoundedRectangle(D2D1::RoundedRect(h.gps_btn, 14.0f, 14.0f), green_grad.get());
        float gcy = (h.gps_btn.top + h.gps_btn.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::Navigation, h.gps_btn.left + 15.0f, gcy, 10.5f, dark_ink, 2.2f);
        draw_p_text(dc, dwrite, L"GPS", 11.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(h.gps_btn.left + 24.0f, h.gps_btn.top, h.gps_btn.right - 4.0f, h.gps_btn.bottom), dark_ink);

        draw_notch_prayer_subview(dc, dwrite, h.body_rect, st, inter, is_light, alpha);
        return;
    }

    // =========================================================================
    // MAIN VIEW (1:1 PrayerMainView.tsx)
    // =========================================================================
    NotchPrayerComputedStatus live = prayer_compute_live_status(st);
    float btop = h.body_rect.top;
    float card_h = 144.0f;

    // 1. Left Column: Emerald Hero Card (232x144, r=22)
    D2D1_RECT_F hero = D2D1::RectF(h.body_rect.left, btop, h.body_rect.left + 232.0f, btop + card_h);
    D2D1_ROUNDED_RECT hero_rr = D2D1::RoundedRect(hero, 22.0f, 22.0f);
    D2D1_GRADIENT_STOP hstops[3] = {
        { 0.0f, D2D1::ColorF(0.055f, 0.231f, 0.173f, alpha) },
        { 0.52f, D2D1::ColorF(0.039f, 0.129f, 0.098f, alpha) },
        { 1.0f, D2D1::ColorF(0.024f, 0.043f, 0.035f, alpha) }
    };
    winrt::com_ptr<ID2D1GradientStopCollection> hgsc;
    winrt::com_ptr<ID2D1LinearGradientBrush> hgrad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(hstops, 3, hgsc.put()))) {
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(hero.left, hero.top), D2D1::Point2F(hero.right, hero.bottom)), hgsc.get(), hgrad.put());
    }
    if (hgrad) dc->FillRoundedRectangle(hero_rr, hgrad.get());

    // Subtle radial emerald aura in top-right of Hero Card
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    winrt::com_ptr<ID2D1RoundedRectangleGeometry> hero_geo;
    if (factory && SUCCEEDED(factory->CreateRoundedRectangleGeometry(hero_rr, hero_geo.put()))) {
        dc->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), hero_geo.get()), nullptr);
        D2D1_GRADIENT_STOP rstops[2] = {
            { 0.0f, D2D1::ColorF(0.188f, 0.820f, 0.345f, 0.28f * alpha) },
            { 1.0f, D2D1::ColorF(0.188f, 0.820f, 0.345f, 0.0f) }
        };
        winrt::com_ptr<ID2D1GradientStopCollection> rgsc;
        winrt::com_ptr<ID2D1RadialGradientBrush> rbr;
        if (SUCCEEDED(dc->CreateGradientStopCollection(rstops, 2, rgsc.put()))) {
            dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(
                D2D1::Point2F(hero.right - 22.0f, hero.top + 18.0f), D2D1::Point2F(0, 0), 92.0f, 92.0f), rgsc.get(), rbr.put());
            if (rbr) dc->FillRectangle(hero, rbr.get());
        }
        dc->PopLayer();
    }

    winrt::com_ptr<ID2D1SolidColorBrush> hero_brd, div_br;
    dc->CreateSolidColorBrush(D2D1::ColorF(0.188f, 0.820f, 0.345f, 0.30f * alpha), hero_brd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.10f * alpha), div_br.put());
    if (hero_brd) dc->DrawRoundedRectangle(hero_rr, hero_brd.get(), 1.0f);

    D2D1_COLOR_F w_fg = D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F mint = D2D1::ColorF(0.914f, 1.0f, 0.945f, alpha);
    D2D1_COLOR_F meta_c = D2D1::ColorF(0.624f, 0.722f, 0.671f, alpha);
    D2D1_COLOR_F meta_b = D2D1::ColorF(0.839f, 0.961f, 0.890f, alpha);

    // Pulsing dot + NEXT PRAYER
    if (accent_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(hero.left + 17.0f, hero.top + 18.0f), 3.0f, 3.0f), accent_br.get());
    draw_p_text(dc, dwrite, trw(L"SHOLAT BERIKUTNYA", L"NEXT PRAYER"), 9.5f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(hero.left + 25.0f, hero.top + 11.0f, hero.left + 150.0f, hero.top + 25.0f), accent);
    draw_p_text(dc, dwrite, prayer_display_name(live.next_idx), 24.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(hero.left + 14.0f, hero.top + 26.0f, hero.left + 142.0f, hero.top + 56.0f), w_fg);
    draw_p_text(dc, dwrite, to_wide(prayer_format_hhmm(st.prayer_mins[static_cast<size_t>(live.next_idx)])), 28.0f, DWRITE_FONT_WEIGHT_LIGHT,
        D2D1::RectF(hero.left + 14.0f, hero.top + 55.0f, hero.left + 142.0f, hero.top + 88.0f), mint);

    // 70x70 Circular Progress Ring
    float rcx = hero.right - 46.0f;
    float rcy = hero.top + 48.0f;
    draw_progress_ring(dc, rcx, rcy, 28.0f, live.ring_fraction, alpha);
    draw_p_text(dc, dwrite, to_wide(prayer_format_countdown(live.remaining_min)), 12.8f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(rcx - 26.0f, rcy - 14.0f, rcx + 26.0f, rcy + 2.0f), w_fg, DWRITE_TEXT_ALIGNMENT_CENTER);
    draw_p_text(dc, dwrite, trw(L"lagi", L"left"), 9.8f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(rcx - 24.0f, rcy + 2.0f, rcx + 24.0f, rcy + 16.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER);

    // Hero Bottom Metadata (Imsak / Sunrise + Notif Summary)
    float div_y = hero.top + 96.0f;
    if (div_br) dc->DrawLine(D2D1::Point2F(hero.left + 14.0f, div_y), D2D1::Point2F(hero.right - 14.0f, div_y), div_br.get(), 1.0f);
    draw_p_text(dc, dwrite, L"Imsak " + to_wide(prayer_format_hhmm(st.imsak_min)), 10.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(hero.left + 14.0f, div_y + 4.0f, hero.left + 116.0f, div_y + 20.0f), meta_b);
    draw_p_text(dc, dwrite, std::wstring(trw(L"Terbit ", L"Sunrise ")) + to_wide(prayer_format_hhmm(st.sunrise_min)), 10.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(hero.left + 116.0f, div_y + 4.0f, hero.right - 14.0f, div_y + 20.0f), meta_b, DWRITE_TEXT_ALIGNMENT_TRAILING);

    std::wstring nsum = trw(L"Pengingat mati", L"Reminders off");
    if (st.settings.reminder_enabled) {
        if (st.settings.pre_reminder_enabled) {
            nsum = L"Notif -" + std::to_wstring(st.settings.pre_reminder_minutes) + (st.settings.also_at_adzan ? trw(L"m & saat adzan", L"m & at adzan") : trw(L"m sebelum adzan", L"m before adzan"));
        } else {
            nsum = trw(L"Notif saat adzan", L"Notif at adzan");
        }
    }
    draw_lucide_icon(dc, LucideIcon::Bell, hero.left + 19.0f, div_y + 30.0f, 11.0f, meta_c, 2.0f);
    draw_p_text(dc, dwrite, nsum, 10.8f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(hero.left + 29.0f, div_y + 22.0f, hero.right - 14.0f, div_y + 38.0f), meta_c);

    // 2. Right Column: 5-Prayer Vertical List Card
    D2D1_RECT_F list_card = D2D1::RectF(hero.right + 12.0f, btop, h.body_rect.right, btop + card_h);
    winrt::com_ptr<ID2D1SolidColorBrush> lbg, lbrd, next_bg, next_brd, row_div, chk_brd;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.045f * alpha) : D2D1::ColorF(1, 1, 1, 0.055f * alpha), lbg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.07f * alpha) : D2D1::ColorF(1, 1, 1, 0.07f * alpha), lbrd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.188f, 0.820f, 0.345f, 0.14f * alpha), next_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.188f, 0.820f, 0.345f, 0.42f * alpha), next_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(1, 1, 1, 0.06f * alpha), row_div.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.24f * alpha) : D2D1::ColorF(1, 1, 1, 0.24f * alpha), chk_brd.put());
    if (lbg && lbrd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(list_card, 22.0f, 22.0f), lbg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(list_card, 22.0f, 22.0f), lbrd.get(), 1.0f);
    }

    SYSTEMTIME now_st{};
    GetLocalTime(&now_st);
    int cur_mins = static_cast<int>(now_st.wHour) * 60 + static_cast<int>(now_st.wMinute);

    float ry = list_card.top + 4.5f;
    float row_h = (card_h - 9.0f) / 5.0f;
    for (int i = 0; i < 5; ++i) {
        D2D1_RECT_F rr = D2D1::RectF(list_card.left + 6.0f, ry, list_card.right - 6.0f, ry + row_h);
        bool is_next = (live.next_idx == i && !live.is_tomorrow);
        bool is_comp = st.completed[static_cast<size_t>(i)];
        bool is_past = (!is_next && cur_mins >= st.prayer_mins[static_cast<size_t>(i)] && !live.is_tomorrow);
        bool is_notif = st.settings.reminder_enabled && st.settings.enabled_prayers[static_cast<size_t>(i)];
        float row_a = is_next ? 1.0f : (is_past ? (is_comp ? 0.85f : 0.52f) : 1.0f);

        if (is_next && next_bg && next_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(rr, 13.0f, 13.0f), next_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(rr, 13.0f, 13.0f), next_brd.get(), 1.0f);
        } else if (i < 4 && row_div) {
            dc->DrawLine(D2D1::Point2F(rr.left + 8.0f, rr.bottom), D2D1::Point2F(rr.right - 8.0f, rr.bottom), row_div.get(), 1.0f);
        }

        float cy = (rr.top + rr.bottom) * 0.5f;
        draw_lucide_icon(dc, prayer_icon_for_idx(i), rr.left + 19.0f, cy, 16.5f, prayer_color_for_idx(i, alpha * row_a), 1.9f);

        D2D1_COLOR_F rfg = fg; rfg.a *= row_a;
        draw_p_text(dc, dwrite, prayer_display_name(i), 13.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(rr.left + 35.0f, rr.top, rr.left + 106.0f, rr.bottom), rfg);

        if (is_next && accent_br) {
            D2D1_RECT_F badge = D2D1::RectF(rr.left + 94.0f, cy - 8.0f, rr.left + (is_id_ui() ? 138.0f : 132.0f), cy + 8.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(badge, 6.0f, 6.0f), accent_br.get());
            draw_p_text(dc, dwrite, trw(L"SEGERA", L"NEXT"), 8.8f, DWRITE_FONT_WEIGHT_BOLD, badge, dark_ink, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        // Right controls: Time, Bell toggle, 22x22 Complete Circle
        D2D1_COLOR_F tcol = is_next ? accent : rfg;
        draw_p_text(dc, dwrite, to_wide(prayer_format_hhmm(st.prayer_mins[static_cast<size_t>(i)])), 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(rr.right - 114.0f, rr.top, rr.right - 64.0f, rr.bottom), tcol, DWRITE_TEXT_ALIGNMENT_TRAILING);

        D2D1_COLOR_F bell_c = is_notif
            ? (is_next ? D2D1::ColorF(0.631f, 0.941f, 0.741f, alpha) : D2D1::ColorF(0.557f, 0.557f, 0.576f, alpha * row_a))
            : D2D1::ColorF(0.388f, 0.388f, 0.400f, alpha * row_a);
        draw_lucide_icon(dc, is_notif ? LucideIcon::Bell : LucideIcon::BellOff, rr.right - 46.0f, cy, 13.5f, bell_c, 1.9f);

        float chk_cx = rr.right - 15.0f;
        if (is_comp && accent_br) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(chk_cx, cy), 10.5f, 10.5f), accent_br.get());
            draw_lucide_icon(dc, LucideIcon::Check, chk_cx, cy, 12.5f, dark_ink, 2.8f);
        } else {
            winrt::com_ptr<ID2D1SolidColorBrush> cbr = is_next ? accent_br : chk_brd;
            if (cbr) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(chk_cx, cy), 10.0f, 10.0f), cbr.get(), 1.6f);
        }
        ry += row_h;
    }

    // 3. Bottom Day Progress Timeline Bar (1:1 PrayerMainView.tsx:436-570)
    float tl_l = h.body_rect.left + 8.0f;
    float tl_r = h.body_rect.right - 8.0f;
    float tl_w = std::max(10.0f, tl_r - tl_l);
    float tl_y = hero.bottom + 11.0f;

    winrt::com_ptr<ID2D1SolidColorBrush> trk_br, bg_mask, ring_un;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha), trk_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, alpha) : D2D1::ColorF(0.02f, 0.02f, 0.03f, alpha), bg_mask.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.30f * alpha) : D2D1::ColorF(1, 1, 1, 0.30f * alpha), ring_un.put());
    if (trk_br) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(tl_l, tl_y - 3.0f, tl_r, tl_y + 3.0f), 3.0f, 3.0f), trk_br.get());

    float cur_x = tl_l + tl_w * (live.day_progress_pct / 100.0f);
    D2D1_GRADIENT_STOP pstops[2] = {
        { 0.0f, D2D1::ColorF(0.110f, 0.561f, 0.275f, alpha) },
        { 1.0f, accent }
    };
    winrt::com_ptr<ID2D1GradientStopCollection> pgsc;
    winrt::com_ptr<ID2D1LinearGradientBrush> pgrad;
    if (SUCCEEDED(dc->CreateGradientStopCollection(pstops, 2, pgsc.put()))) {
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(tl_l, tl_y), D2D1::Point2F(std::max(tl_l + 4.0f, cur_x), tl_y)), pgsc.get(), pgrad.put());
    }
    if (pgrad && cur_x > tl_l + 1.0f) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(tl_l, tl_y - 3.0f, cur_x, tl_y + 3.0f), 3.0f, 3.0f), pgrad.get());
    }

    // 5 Milestones + Labels
    for (int i = 0; i < 5; ++i) {
        float pct = live.milestone_pcts[static_cast<size_t>(i)];
        float mx = tl_l + tl_w * (pct / 100.0f);
        if (std::abs(pct - live.day_progress_pct) >= 2.8f) {
            if (st.completed[static_cast<size_t>(i)]) {
                if (bg_mask) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(mx, tl_y), 7.5f, 7.5f), bg_mask.get());
                if (accent_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(mx, tl_y), 5.5f, 5.5f), accent_br.get());
            } else {
                if (bg_mask) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(mx, tl_y), 5.5f, 5.5f), bg_mask.get());
                if (ring_un) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(mx, tl_y), 5.0f, 5.0f), ring_un.get(), 1.8f);
            }
        }
        DWRITE_TEXT_ALIGNMENT al = (i == 0) ? DWRITE_TEXT_ALIGNMENT_LEADING : (i == 4 ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_CENTER);
        float lx0 = (i == 0) ? (tl_l - 4.0f) : (i == 4 ? (tl_r - 44.0f) : (mx - (i == 3 ? 32.0f : 22.0f)));
        float lx1 = (i == 0) ? (tl_l + 44.0f) : (i == 4 ? (tl_r + 4.0f) : (lx0 + 44.0f));
        draw_p_text(dc, dwrite, prayer_display_name(i), 9.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(lx0, tl_y + 7.0f, lx1, tl_y + 20.0f), sub, al);
    }

    // Real-time Celestial Sun/Moon Indicator at tip of progress bar
    winrt::com_ptr<ID2D1SolidColorBrush> cglow;
    D2D1_COLOR_F gc = live.celestial_glow; gc.a *= alpha;
    if (SUCCEEDED(dc->CreateSolidColorBrush(gc, cglow.put()))) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cur_x, tl_y), 11.0f, 11.0f), cglow.get());
    }
    if (bg_mask) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cur_x, tl_y), 7.5f, 7.5f), bg_mask.get());
    D2D1_COLOR_F cc = live.celestial_color; cc.a *= alpha;
    draw_lucide_icon(dc, live.is_night ? LucideIcon::Moon : LucideIcon::Sun, cur_x, tl_y, 15.0f, cc, 2.2f);
}

NotchPrayerHitResult hit_test_notch_prayer_panel(
    const D2D1_RECT_F& cr,
    const NotchPrayerState& st,
    float x,
    float y
) {
    PrayerHeaderRects h = compute_prayer_header(cr);

    if (st.sub_view == NotchPrayerSubView::Main) {
        if (pt_in_rect(h.prev_btn, x, y)) return { NotchPrayerHitZone::HeaderPrevBtn, -1, 0.0f };
        if (pt_in_rect(h.notif_btn, x, y)) return { NotchPrayerHitZone::HeaderNotifBtn, -1, 0.0f };
        if (pt_in_rect(h.loc_pill, x, y)) return { NotchPrayerHitZone::HeaderLocationPill, -1, 0.0f };
        if (pt_in_rect(h.rem_pill, x, y)) return { NotchPrayerHitZone::HeaderRemindersPill, -1, 0.0f };
        if (pt_in_rect(h.set_btn, x, y)) return { NotchPrayerHitZone::HeaderSettingsBtn, -1, 0.0f };
        if (pt_in_rect(h.next_btn, x, y)) return { NotchPrayerHitZone::HeaderNextBtn, -1, 0.0f };
        if (pt_in_rect(h.row, x, y)) return { NotchPrayerHitZone::HeaderTitleArea, -1, 0.0f };

        float btop = h.body_rect.top;
        float card_h = 144.0f;
        D2D1_RECT_F list_card = D2D1::RectF(h.body_rect.left + 244.0f, btop, h.body_rect.right, btop + card_h);
        if (pt_in_rect(list_card, x, y)) {
            float ry = list_card.top + 4.5f;
            float row_h = (card_h - 9.0f) / 5.0f;
            for (int i = 0; i < 5; ++i) {
                D2D1_RECT_F rr = D2D1::RectF(list_card.left + 6.0f, ry, list_card.right - 6.0f, ry + row_h);
                if (y >= rr.top && y <= rr.bottom) {
                    if (x >= rr.right - 30.0f) return { NotchPrayerHitZone::PrayerRowCompleteBtn, i, 0.0f };
                    if (x >= rr.right - 58.0f) return { NotchPrayerHitZone::PrayerRowNotifBtn, i, 0.0f };
                }
                ry += row_h;
            }
        }
        return {};
    }

    if (pt_in_rect(h.sub_back, x, y)) return { NotchPrayerHitZone::HeaderSubBackBtn, -1, 0.0f };
    if (st.sub_view == NotchPrayerSubView::Reminders) {
        if (pt_in_rect(h.all_switch, x, y)) return { NotchPrayerHitZone::HeaderAllRemindersSwitch, -1, 0.0f };
    } else {
        if (pt_in_rect(h.gps_btn, x, y)) return { NotchPrayerHitZone::HeaderAutoGpsBtn, -1, 0.0f };
        for (int i = 0; i < 3; ++i) {
            if (pt_in_rect(h.calc_btns[i], x, y)) return { NotchPrayerHitZone::HeaderCalcMethodBtn, i, 0.0f };
        }
    }
    return hit_test_notch_prayer_subview(h.body_rect, st, x, y);
}

} // namespace gili
