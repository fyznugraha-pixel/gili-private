#include "notch/notch_prayer_types.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_prayer_celestial.h"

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

float measure_p_text_width(IDWriteFactory* dwrite, const std::wstring& text, float font_size, DWRITE_FONT_WEIGHT weight) {
    if (!dwrite || text.empty()) return 0.0f;
    float scaled_size = (font_size >= 9.0f) ? (font_size * notch_get_global_font_scale()) : font_size;
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, scaled_size, L"en-us", fmt.put()))) return 0.0f;
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    winrt::com_ptr<IDWriteTextLayout> layout;
    if (FAILED(dwrite->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), fmt.get(), 400.0f, 60.0f, layout.put()))) {
        return 0.0f;
    }
    DWRITE_TEXT_METRICS m{};
    if (FAILED(layout->GetMetrics(&m))) return 0.0f;
    return m.widthIncludingTrailingWhitespace;
}

static constexpr float kBalancedArcNodes[5] = { 0.08f, 0.29f, 0.50f, 0.71f, 0.92f };

float compute_balanced_orbit_t(const NotchPrayerState& st, int cur_mins) {
    if (cur_mins <= st.prayer_mins[0]) return 0.045f;
    if (cur_mins >= st.prayer_mins[4]) return 0.955f;
    for (int i = 0; i < 4; ++i) {
        int t0 = st.prayer_mins[static_cast<size_t>(i)];
        int t1 = st.prayer_mins[static_cast<size_t>(i + 1)];
        if (cur_mins <= t1) {
            float span = static_cast<float>(std::max(1, t1 - t0));
            float f = std::clamp(static_cast<float>(cur_mins - t0) / span, 0.0f, 1.0f);
            return kBalancedArcNodes[i] + (kBalancedArcNodes[i + 1] - kBalancedArcNodes[i]) * f;
        }
    }
    return 0.955f;
}

struct PrayerMainLayout {
    D2D1_RECT_F stage{};
    D2D1_RECT_F tiles[5]{};
    D2D1_RECT_F bell_rects[5]{};
};

PrayerMainLayout compute_prayer_main_layout(const D2D1_RECT_F& body) {
    PrayerMainLayout lay{};
    float avail_h = std::max(166.0f, body.bottom - body.top);
    float gap = 9.0f;
    float stage_h = std::clamp(avail_h * 0.525f, 84.0f, 94.0f);
    float tile_h = std::clamp(avail_h - stage_h - gap - 4.0f, 70.0f, 78.0f);

    lay.stage = D2D1::RectF(body.left, body.top, body.right, body.top + stage_h);

    float dock_top = lay.stage.bottom + gap;
    float dock_gap = 8.0f;
    float total_w = std::max(100.0f, body.right - body.left);
    float tile_w = (total_w - dock_gap * 4.0f) / 5.0f;
    for (int i = 0; i < 5; ++i) {
        float x0 = body.left + static_cast<float>(i) * (tile_w + dock_gap);
        D2D1_RECT_F tr = D2D1::RectF(x0, dock_top, x0 + tile_w, dock_top + tile_h);
        lay.tiles[i] = tr;
        lay.bell_rects[i] = D2D1::RectF(tr.right - 29.0f, tr.top + 4.0f, tr.right - 4.0f, tr.top + 28.0f);
    }
    return lay;
}

void draw_nav_circle(ID2D1DeviceContext* dc, const D2D1_RECT_F& rc, bool enabled, bool hov, bool is_light, float alpha) {
    float cx = (rc.left + rc.right) * 0.5f;
    float cy = (rc.top + rc.bottom) * 0.5f;
    D2D1_COLOR_F bg = !enabled
        ? (is_light ? D2D1::ColorF(0, 0, 0, 0.04f * alpha) : D2D1::ColorF(1, 1, 1, 0.05f * alpha))
        : (hov ? (is_light ? D2D1::ColorF(0, 0, 0, 0.14f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha))
               : (is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.09f * alpha)));
    D2D1_COLOR_F brd = is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, (enabled ? 0.14f : 0.07f) * alpha);
    winrt::com_ptr<ID2D1SolidColorBrush> b1, b2;
    if (SUCCEEDED(dc->CreateSolidColorBrush(bg, b1.put()))) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 16.0f, 16.0f), b1.get());
    }
    if (SUCCEEDED(dc->CreateSolidColorBrush(brd, b2.put()))) {
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 16.0f, 16.0f), b2.get(), 1.0f);
    }
}

void draw_ios_switch(ID2D1DeviceContext* dc, float x, float y, float w, float h, bool on, bool is_light, float alpha) {
    winrt::com_ptr<ID2D1SolidColorBrush> trk, knob;
    D2D1_COLOR_F off_col = is_light ? D2D1::ColorF(0, 0, 0, 0.16f * alpha) : D2D1::ColorF(1, 1, 1, 0.20f * alpha);
    dc->CreateSolidColorBrush(on ? D2D1::ColorF(0.188f, 0.820f, 0.345f, alpha) : off_col, trk.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), knob.put());
    float r = h * 0.5f;
    if (trk) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), r, r), trk.get());
    float kr = r - 2.0f;
    float kx = on ? (x + w - r) : (x + r);
    if (knob) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kx, y + r), kr, kr), knob.get());
}

void draw_progress_ring(
    ID2D1DeviceContext* dc,
    float cx,
    float cy,
    float r,
    float frac,
    D2D1_COLOR_F ring_col,
    bool is_light,
    float alpha
) {
    winrt::com_ptr<ID2D1SolidColorBrush> trk, glow, fg;
    dc->CreateSolidColorBrush(
        is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.10f * alpha)
                 : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.10f * alpha),
        trk.put());
    D2D1_COLOR_F glow_c = ring_col;
    glow_c.a = (is_light ? 0.18f : 0.24f) * alpha;
    dc->CreateSolidColorBrush(glow_c, glow.put());
    dc->CreateSolidColorBrush(ring_col, fg.put());
    if (trk) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), trk.get(), 3.2f);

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
    if (glow) dc->DrawGeometry(geo.get(), glow.get(), 6.8f, round_st.get());
    if (fg) dc->DrawGeometry(geo.get(), fg.get(), 3.2f, round_st.get());
}

int current_sky_prayer_index(const NotchPrayerState& st, const NotchPrayerComputedStatus& live) {
    if (live.is_night) return 4;
    SYSTEMTIME now{};
    GetLocalTime(&now);
    int cur = static_cast<int>(now.wHour) * 60 + static_cast<int>(now.wMinute);
    if (cur < st.sunrise_min + 45) return 0;
    if (cur < st.prayer_mins[2]) return 1;
    if (cur < st.prayer_mins[3]) return 2;
    return 3;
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

D2D1_COLOR_F prayer_color_for_idx(int idx, bool is_light, float alpha) {
    static const float kDarkRgb[5][3] = {
        { 0.984f, 0.573f, 0.235f }, // Fajr #FB923C
        { 0.980f, 0.800f, 0.082f }, // Dhuhr #FACC15
        { 0.961f, 0.620f, 0.043f }, // Asr #F59E0B
        { 0.976f, 0.451f, 0.086f }, // Maghrib #F97316
        { 0.576f, 0.773f, 0.992f }  // Isha #93C5FD
    };
    static const float kLightRgb[5][3] = {
        { 0.855f, 0.365f, 0.043f }, // Fajr deep dawn amber
        { 0.780f, 0.502f, 0.020f }, // Dhuhr burnished gold
        { 0.753f, 0.396f, 0.020f }, // Asr rich amber
        { 0.761f, 0.255f, 0.047f }, // Maghrib sunset rust
        { 0.231f, 0.420f, 0.890f }  // Isha deep lunar blue
    };
    int i = std::clamp(idx, 0, 4);
    const auto& rgb = is_light ? kLightRgb[i] : kDarkRgb[i];
    return D2D1::ColorF(rgb[0], rgb[1], rgb[2], alpha);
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
    h.loc_pill = D2D1::RectF(l + 80.0f, ty + 2.0f, l + 214.0f, ty + 30.0f);

    h.next_btn = D2D1::RectF(rt - 32.0f, ty, rt, ty + 32.0f);
    h.set_btn = D2D1::RectF(rt - 72.0f, ty, rt - 40.0f, ty + 32.0f);
    h.rem_pill = D2D1::RectF(rt - 186.0f, ty + 2.0f, rt - 80.0f, ty + 30.0f);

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
        // First 10 power the 5x2 quick-preset grid; full list powers instant search
        { "Jakarta", "DKI Jakarta", 0 },
        { "Bandung", "Jawa Barat", -3 },
        { "Surabaya", "Jawa Timur", -23 },
        { "Yogyakarta", "DI Yogyakarta", -14 },
        { "Semarang", "Jawa Tengah", -14 },
        { "Malang", "Jawa Timur", -22 },
        { "Medan", "Sumatera Utara", 33 },
        { "Makassar", "Sulawesi Selatan", 12 },
        { "Denpasar", "Bali", 25 },
        { "Balikpapan", "Kalimantan Timur", 18 },
        { "Pekalongan", "Jawa Tengah", -11 },
        { "Tegal", "Jawa Tengah", -9 },
        { "Solo", "Jawa Tengah", -16 },
        { "Surakarta", "Jawa Tengah", -16 },
        { "Purwokerto", "Jawa Tengah", -10 },
        { "Magelang", "Jawa Tengah", -14 },
        { "Kudus", "Jawa Tengah", -16 },
        { "Salatiga", "Jawa Tengah", -15 },
        { "Bogor", "Jawa Barat", 0 },
        { "Depok", "Jawa Barat", 0 },
        { "Bekasi", "Jawa Barat", -1 },
        { "Tangerang", "Banten", 1 },
        { "Serang", "Banten", 3 },
        { "Cilegon", "Banten", 3 },
        { "Cirebon", "Jawa Barat", -7 },
        { "Tasikmalaya", "Jawa Barat", -5 },
        { "Sukabumi", "Jawa Barat", 0 },
        { "Karawang", "Jawa Barat", -2 },
        { "Sidoarjo", "Jawa Timur", -23 },
        { "Gresik", "Jawa Timur", -22 },
        { "Kediri", "Jawa Timur", -21 },
        { "Madiun", "Jawa Timur", -19 },
        { "Jember", "Jawa Timur", -27 },
        { "Banyuwangi", "Jawa Timur", -30 },
        { "Palembang", "Sumatera Selatan", 8 },
        { "Bandar Lampung", "Lampung", 6 },
        { "Padang", "Sumatera Barat", 26 },
        { "Pekanbaru", "Riau", 22 },
        { "Batam", "Kepulauan Riau", 11 },
        { "Banda Aceh", "Aceh", 46 },
        { "Jambi", "Jambi", 13 },
        { "Bengkulu", "Bengkulu", 18 },
        { "Pangkalpinang", "Bangka Belitung", 3 },
        { "Pontianak", "Kalimantan Barat", -10 },
        { "Banjarmasin", "Kalimantan Selatan", 22 },
        { "Samarinda", "Kalimantan Timur", 17 },
        { "Palangkaraya", "Kalimantan Tengah", -28 },
        { "Tarakan", "Kalimantan Utara", 14 },
        { "Manado", "Sulawesi Utara", -12 },
        { "Palu", "Sulawesi Tengah", 10 },
        { "Kendari", "Sulawesi Tenggara", 3 },
        { "Gorontalo", "Gorontalo", -4 },
        { "Mataram", "Nusa Tenggara Barat", 21 },
        { "Kupang", "Nusa Tenggara Timur", -6 },
        { "Ambon", "Maluku", 29 },
        { "Ternate", "Maluku Utara", 34 },
        { "Jayapura", "Papua", -23 },
        { "Sorong", "Papua Barat Daya", 15 }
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
    float alpha,
    bool show_settings_button
) {
    if (!dc || !dwrite) return;
    PrayerHeaderRects h = compute_prayer_header(cr);

    // Unified WCAG AA editorial palette shared with the Adhan notification toast
    D2D1_COLOR_F fg = is_light
        ? D2D1::ColorF(0.059f, 0.090f, 0.165f, alpha)   // #0F172A
        : D2D1::ColorF(0.973f, 0.980f, 0.988f, alpha);  // #F8FAFC
    D2D1_COLOR_F ink_sec = is_light
        ? D2D1::ColorF(0.200f, 0.255f, 0.333f, alpha)   // #334155
        : D2D1::ColorF(0.796f, 0.835f, 0.882f, alpha);  // #CBD5E1
    D2D1_COLOR_F sub = is_light
        ? D2D1::ColorF(0.278f, 0.333f, 0.412f, alpha)   // #475569
        : D2D1::ColorF(0.580f, 0.639f, 0.722f, alpha);  // #94A3B8
    D2D1_COLOR_F accent = is_light
        ? D2D1::ColorF(0.016f, 0.471f, 0.341f, alpha)   // #047857
        : D2D1::ColorF(0.290f, 0.871f, 0.502f, alpha);  // #4ADE80
    D2D1_COLOR_F chk_ink = is_light
        ? D2D1::ColorF(0.973f, 0.980f, 0.988f, alpha)
        : D2D1::ColorF(0.020f, 0.110f, 0.055f, alpha);
    D2D1_COLOR_F dis_fg = is_light
        ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.24f * alpha)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.24f * alpha);

    winrt::com_ptr<ID2D1SolidColorBrush> pill_bg, pill_hov, pill_brd, accent_br, accent_tint, accent_brd, blue_dot, seg_bg, seg_act;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.045f * alpha) : D2D1::ColorF(1, 1, 1, 0.055f * alpha), pill_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.09f * alpha) : D2D1::ColorF(1, 1, 1, 0.105f * alpha), pill_hov.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.11f * alpha) : D2D1::ColorF(1, 1, 1, 0.105f * alpha), pill_brd.put());
    dc->CreateSolidColorBrush(accent, accent_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.016f, 0.471f, 0.341f, 0.11f * alpha) : D2D1::ColorF(0.290f, 0.871f, 0.502f, 0.13f * alpha), accent_tint.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.016f, 0.471f, 0.341f, 0.28f * alpha) : D2D1::ColorF(0.290f, 0.871f, 0.502f, 0.28f * alpha), accent_brd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.231f, 0.510f, 0.965f, alpha), blue_dot.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.07f * alpha) : D2D1::ColorF(1, 1, 1, 0.07f * alpha), seg_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.92f * alpha) : D2D1::ColorF(1, 1, 1, 0.16f * alpha), seg_act.put());

    // =========================================================================
    // CUSTOM 32px HEADER ROW (Symmetrical Refined Glass)
    // =========================================================================
    if (st.sub_view == NotchPrayerSubView::Main) {
        draw_nav_circle(dc, h.prev_btn, has_prev, inter.hovered == NotchPrayerHitZone::HeaderPrevBtn, is_light, alpha);
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, (h.prev_btn.left + h.prev_btn.right) * 0.5f, (h.prev_btn.top + h.prev_btn.bottom) * 0.5f,
            15.5f, has_prev ? fg : dis_fg, 2.0f);

        draw_nav_circle(dc, h.notif_btn, true, inter.hovered == NotchPrayerHitZone::HeaderNotifBtn, is_light, alpha);
        draw_lucide_icon(dc, LucideIcon::Bell, (h.notif_btn.left + h.notif_btn.right) * 0.5f, (h.notif_btn.top + h.notif_btn.bottom) * 0.5f, 15.0f, fg, 2.0f);
        if (unread_notifs > 0 && blue_dot) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(h.notif_btn.right - 6.0f, h.notif_btn.top + 6.0f), 3.4f, 3.4f), blue_dot.get());
        }

        // Left glass pill: Location
        bool loc_hov = (inter.hovered == NotchPrayerHitZone::HeaderLocationPill);
        if (auto* lb = loc_hov ? pill_hov.get() : pill_bg.get()) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(h.loc_pill, 14.0f, 14.0f), lb);
        }
        if (pill_brd) {
            dc->DrawRoundedRectangle(D2D1::RoundedRect(h.loc_pill, 14.0f, 14.0f), pill_brd.get(), 1.0f);
        }
        float lcy = (h.loc_pill.top + h.loc_pill.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::MapPin, h.loc_pill.left + 13.0f, lcy, 11.2f, accent, 2.1f);
        draw_p_text(dc, dwrite, to_wide(st.location_name), 11.4f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(h.loc_pill.left + 22.0f, h.loc_pill.top, h.loc_pill.right - 40.0f, h.loc_pill.bottom), fg);
        draw_p_text(dc, dwrite, st.is_custom_city ? trw(L"Kustom", L"Custom") : L"GPS", 9.6f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(h.loc_pill.right - 44.0f, h.loc_pill.top, h.loc_pill.right - 10.0f, h.loc_pill.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

        draw_p_text(dc, dwrite, trw(L"Sholat", L"Prayer"), 16.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, h.row, fg, DWRITE_TEXT_ALIGNMENT_CENTER);

        // Right glass pill: Reminders (harmonized dark/light glass matching Location pill)
        bool rem_hov = (inter.hovered == NotchPrayerHitZone::HeaderRemindersPill);
        bool rem_on = st.settings.reminder_enabled;
        if (auto* rb = rem_hov ? pill_hov.get() : pill_bg.get()) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(h.rem_pill, 14.0f, 14.0f), rb);
        }
        if (auto* rbrd = rem_on ? accent_brd.get() : pill_brd.get()) {
            dc->DrawRoundedRectangle(D2D1::RoundedRect(h.rem_pill, 14.0f, 14.0f), rbrd, 1.0f);
        }
        draw_lucide_icon(dc, rem_on ? LucideIcon::Bell : LucideIcon::BellOff, h.rem_pill.left + 14.0f, lcy, 11.2f, rem_on ? accent : sub, 2.0f);
        draw_p_text(dc, dwrite, trw(L"Pengingat", L"Reminders"), 11.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(h.rem_pill.left + 23.0f, h.rem_pill.top, h.rem_pill.right - 15.0f, h.rem_pill.bottom), rem_on ? fg : sub);
        if (rem_on && accent_br) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(h.rem_pill.right - 10.5f, lcy), 2.4f, 2.4f), accent_br.get());
        }

        if (show_settings_button) {
            draw_nav_circle(dc, h.set_btn, true, inter.hovered == NotchPrayerHitZone::HeaderSettingsBtn, is_light, alpha);
            draw_lucide_icon(dc, LucideIcon::Settings, (h.set_btn.left + h.set_btn.right) * 0.5f, (h.set_btn.top + h.set_btn.bottom) * 0.5f, 15.0f, fg, 2.0f);
        }

        draw_nav_circle(dc, h.next_btn, has_next, inter.hovered == NotchPrayerHitZone::HeaderNextBtn, is_light, alpha);
        draw_lucide_icon(dc, LucideIcon::ChevronRight, (h.next_btn.left + h.next_btn.right) * 0.5f, (h.next_btn.top + h.next_btn.bottom) * 0.5f,
            15.5f, has_next ? fg : dis_fg, 2.0f);
    } else if (st.sub_view == NotchPrayerSubView::Reminders) {
        draw_nav_circle(dc, h.sub_back, true, inter.hovered == NotchPrayerHitZone::HeaderSubBackBtn, is_light, alpha);
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, (h.sub_back.left + h.sub_back.right) * 0.5f, (h.sub_back.top + h.sub_back.bottom) * 0.5f, 15.5f, fg, 2.0f);
        draw_p_text(dc, dwrite, std::to_wstring(prayer_enabled_count(st)) + trw(L" dari 5 sholat aktif", L" of 5 prayers on"), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(h.sub_back.right + 10.0f, h.row.top, h.sub_back.right + 150.0f, h.row.bottom), sub);
        draw_p_text(dc, dwrite, trw(L"Pengingat", L"Reminders"), 16.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, h.row, fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_p_text(dc, dwrite, trw(L"Semua pengingat", L"All reminders"), 11.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(h.all_switch.left - 114.0f, h.row.top, h.all_switch.left - 10.0f, h.row.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
        draw_ios_switch(dc, h.all_switch.left, h.all_switch.top, 40.0f, 24.0f, st.settings.reminder_enabled, is_light, alpha);
        draw_notch_prayer_subview(dc, dwrite, h.body_rect, st, inter, is_light, alpha);
        return;
    } else {
        draw_nav_circle(dc, h.sub_back, true, inter.hovered == NotchPrayerHitZone::HeaderSubBackBtn, is_light, alpha);
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, (h.sub_back.left + h.sub_back.right) * 0.5f, (h.sub_back.top + h.sub_back.bottom) * 0.5f, 15.5f, fg, 2.0f);
        draw_p_text(dc, dwrite, to_wide(st.location_name) + (st.is_custom_city ? trw(L" (Kustom)", L" (Custom)") : L" (GPS)"), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(h.sub_back.right + 8.0f, h.row.top, h.sub_back.right + 148.0f, h.row.bottom), sub);
        draw_p_text(dc, dwrite, trw(L"Lokasi", L"Location"), 16.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, h.row, fg, DWRITE_TEXT_ALIGNMENT_CENTER);

        D2D1_RECT_F seg_outer = D2D1::RectF(h.calc_btns[0].left - 2.0f, h.row.top + 2.0f, h.calc_btns[2].right + 2.0f, h.row.bottom - 2.0f);
        if (seg_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(seg_outer, 10.0f, 10.0f), seg_bg.get());
        const wchar_t* mlbls[3] = { L"Kemenag RI", L"MWL", L"Makkah" };
        for (int i = 0; i < 3; ++i) {
            bool act = (st.settings.calc_method_idx == i);
            if (act && seg_act) dc->FillRoundedRectangle(D2D1::RoundedRect(h.calc_btns[i], 8.0f, 8.0f), seg_act.get());
            draw_p_text(dc, dwrite, mlbls[i], 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, h.calc_btns[i], act ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        bool gps_hov = (inter.hovered == NotchPrayerHitZone::HeaderAutoGpsBtn);
        if (auto* gb = gps_hov ? pill_hov.get() : pill_bg.get()) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(h.gps_btn, 14.0f, 14.0f), gb);
        }
        if (auto* gbrd = !st.is_custom_city ? accent_brd.get() : pill_brd.get()) {
            dc->DrawRoundedRectangle(D2D1::RoundedRect(h.gps_btn, 14.0f, 14.0f), gbrd, 1.0f);
        }
        float gcy = (h.gps_btn.top + h.gps_btn.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::Navigation, h.gps_btn.left + 15.0f, gcy, 10.5f, accent, 2.2f);
        draw_p_text(dc, dwrite, L"GPS", 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(h.gps_btn.left + 24.0f, h.gps_btn.top, h.gps_btn.right - 4.0f, h.gps_btn.bottom), fg);

        draw_notch_prayer_subview(dc, dwrite, h.body_rect, st, inter, is_light, alpha);
        return;
    }

    // =========================================================================
    // MAIN VIEW: Unified Celestial Sky Stage + 5-Tile Horizontal Prayer Dock
    // =========================================================================
    static const int kRakat[5] = { 2, 4, 4, 3, 4 };
    static const wchar_t* kMethodLabels[3] = { L"Kemenag RI", L"MWL", L"Makkah" };
    NotchPrayerComputedStatus live = prayer_compute_live_status(st);
    int sky_idx = current_sky_prayer_index(st, live);
    CelestialPalette sky_pal = celestial_palette_for_prayer(sky_idx, is_light, alpha);

    SYSTEMTIME now_st{};
    GetLocalTime(&now_st);
    int cur_mins = static_cast<int>(now_st.wHour) * 60 + static_cast<int>(now_st.wMinute);
    float orb_t = compute_balanced_orbit_t(st, cur_mins);

    PrayerMainLayout lay = compute_prayer_main_layout(h.body_rect);
    const D2D1_RECT_F& stage = lay.stage;
    D2D1_ROUNDED_RECT stage_rr = D2D1::RoundedRect(stage, 18.0f, 18.0f);

    winrt::com_ptr<ID2D1SolidColorBrush> card_bg, card_brd, stage_brd, next_tile_bg, next_tile_brd, tile_hov_bg, chk_brd, hov_br;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.030f * alpha) : D2D1::ColorF(1, 1, 1, 0.034f * alpha), card_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.088f * alpha) : D2D1::ColorF(1, 1, 1, 0.082f * alpha), card_brd.put());
    dc->CreateSolidColorBrush(
        D2D1::ColorF(sky_pal.trail.r, sky_pal.trail.g, sky_pal.trail.b, (is_light ? 0.24f : 0.22f) * alpha),
        stage_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.016f, 0.471f, 0.341f, 0.075f * alpha) : D2D1::ColorF(0.290f, 0.871f, 0.502f, 0.085f * alpha), next_tile_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.016f, 0.471f, 0.341f, 0.32f * alpha) : D2D1::ColorF(0.290f, 0.871f, 0.502f, 0.34f * alpha), next_tile_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.058f * alpha) : D2D1::ColorF(1, 1, 1, 0.064f * alpha), tile_hov_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.26f * alpha) : D2D1::ColorF(1, 1, 1, 0.22f * alpha), chk_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.059f, 0.090f, 0.165f, 0.085f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha), hov_br.put());

    // 1. Full-Width Celestial Sky Stage Card (1:1 visual family with Adhan Toast)
    if (card_bg) dc->FillRoundedRectangle(stage_rr, card_bg.get());
    draw_celestial_stage_orbit(dc, stage, 18.0f, orb_t, sky_idx, kBalancedArcNodes, st.completed, is_light, alpha);
    if (stage_brd) dc->DrawRoundedRectangle(stage_rr, stage_brd.get(), 1.0f);

    // Editorial Left Block inside Stage
    float info_top = stage.top + 29.5f;
    if (accent_br) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(stage.left + 18.5f, info_top + 6.0f), 2.5f, 2.5f), accent_br.get());
    std::wstring next_eyebrow = std::wstring(live.is_tomorrow ? trw(L"BESOK · ", L"TOMORROW · ") : trw(L"BERIKUTNYA · ", L"NEXT · "))
        + std::to_wstring(kRakat[std::clamp(live.next_idx, 0, 4)])
        + trw(L" RAKAAT", L" RAKAT");
    draw_p_text(dc, dwrite, next_eyebrow, 9.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(stage.left + 26.0f, info_top - 1.0f, stage.left + 190.0f, info_top + 13.0f), accent);

    if (!st.hijri_date.empty()) {
        float ew = measure_p_text_width(dwrite, next_eyebrow, 9.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
        std::wstring hijri_lbl = L"·  " + to_wide(st.hijri_date);
        draw_p_text(dc, dwrite, hijri_lbl, 9.6f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(stage.left + 32.0f + ew, info_top - 1.0f, stage.right - 220.0f, info_top + 13.0f), sub);
    }

    // Sculptural Prayer Name + Tabular Time side-by-side on the same crisp baseline
    std::wstring pname = prayer_display_name(live.next_idx);
    std::wstring ptime = to_wide(prayer_format_hhmm(st.prayer_mins[static_cast<size_t>(live.next_idx)]));
    float name_w = measure_p_text_width(dwrite, pname, 21.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    draw_p_text(dc, dwrite, pname, 21.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(stage.left + 16.0f, info_top + 11.0f, stage.left + 200.0f, info_top + 39.0f), fg);
    draw_p_text(dc, dwrite, ptime, 21.5f, DWRITE_FONT_WEIGHT_LIGHT,
        D2D1::RectF(stage.left + 26.0f + name_w, info_top + 11.0f, stage.left + 240.0f + name_w, info_top + 39.0f), ink_sec);

    // Compact bottom metadata line: Imsak · Sunrise · Notification mode
    std::wstring nsum = trw(L"Pengingat mati", L"Reminders off");
    if (st.settings.reminder_enabled) {
        if (st.settings.pre_reminder_enabled) {
            nsum = L"Notif -" + std::to_wstring(st.settings.pre_reminder_minutes) + (st.settings.also_at_adzan ? trw(L"m & adzan", L"m & adzan") : trw(L"m sebelum", L"m before"));
        } else {
            nsum = trw(L"Notif saat adzan", L"Notif at adzan");
        }
    }
    std::wstring meta_line = L"Imsak " + to_wide(prayer_format_hhmm(st.imsak_min))
        + L"  ·  " + std::wstring(trw(L"Terbit ", L"Sunrise ")) + to_wide(prayer_format_hhmm(st.sunrise_min))
        + L"  ·  " + nsum;
    draw_p_text(dc, dwrite, meta_line, 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(stage.left + 16.0f, stage.bottom - 19.5f, stage.right - 210.0f, stage.bottom - 5.5f), sub);

    // Editorial Right Block inside Stage: Progress chip + Method + Precision Countdown Ring
    int done_count = 0;
    for (bool c : st.completed) if (c) ++done_count;

    float rcx = stage.right - 40.0f;
    float rcy = stage.top + (stage.bottom - stage.top) * 0.61f;
    draw_progress_ring(dc, rcx, rcy, 22.5f, live.ring_fraction, accent, is_light, alpha);
    std::wstring cd_txt = to_wide(prayer_format_countdown(live.remaining_min));
    float cd_font = (cd_txt.size() >= 5) ? 9.6f : 11.0f;
    draw_p_text(dc, dwrite, cd_txt, cd_font, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(rcx - 21.0f, rcy - 11.5f, rcx + 21.0f, rcy + 1.0f), fg, DWRITE_TEXT_ALIGNMENT_CENTER);
    draw_p_text(dc, dwrite, trw(L"lagi", L"left"), 8.5f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(rcx - 20.0f, rcy + 1.0f, rcx + 20.0f, rcy + 12.5f), sub, DWRITE_TEXT_ALIGNMENT_CENTER);

    // Subtle daily progress pill + calculation method stacked neatly left of ring
    std::wstring prog_txt = std::to_wstring(done_count) + L"/5 " + trw(L"sholat", L"prayed");
    float chip_w = std::clamp(measure_p_text_width(dwrite, prog_txt, 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD) + 26.0f, 74.0f, 108.0f);
    D2D1_RECT_F prog_rc = D2D1::RectF(rcx - 32.0f - chip_w, rcy - 16.5f, rcx - 32.0f, rcy + 4.5f);
    if (auto* pb = (done_count > 0 && accent_tint) ? accent_tint.get() : pill_bg.get()) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(prog_rc, 10.5f, 10.5f), pb);
    }
    if (auto* pbd = (done_count > 0 && accent_brd) ? accent_brd.get() : pill_brd.get()) {
        dc->DrawRoundedRectangle(D2D1::RoundedRect(prog_rc, 10.5f, 10.5f), pbd, 1.0f);
    }
    float pcy = (prog_rc.top + prog_rc.bottom) * 0.5f;
    draw_lucide_icon(dc, LucideIcon::Check, prog_rc.left + 11.5f, pcy, 9.8f, done_count > 0 ? accent : sub, 2.4f);
    draw_p_text(dc, dwrite, prog_txt, 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(prog_rc.left + 19.0f, prog_rc.top, prog_rc.right - 7.0f, prog_rc.bottom), done_count > 0 ? accent : ink_sec);

    const wchar_t* method_lbl = kMethodLabels[std::clamp(st.settings.calc_method_idx, 0, 2)];
    draw_p_text(dc, dwrite, method_lbl, 9.3f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(prog_rc.left - 24.0f, prog_rc.bottom + 3.0f, prog_rc.right, prog_rc.bottom + 16.0f), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

    // 2. Bottom 5-Prayer Horizontal Glass Dock (5 Equal Sculpted Tiles)
    for (int i = 0; i < 5; ++i) {
        const D2D1_RECT_F& tr = lay.tiles[i];
        bool is_next = (live.next_idx == i);
        bool is_comp = st.completed[static_cast<size_t>(i)];
        bool is_past = (!is_next && !live.is_tomorrow && cur_mins >= st.prayer_mins[static_cast<size_t>(i)]);
        bool is_notif = st.settings.reminder_enabled && st.settings.enabled_prayers[static_cast<size_t>(i)];
        bool bell_hov = (inter.hovered == NotchPrayerHitZone::PrayerRowNotifBtn && inter.hovered_index == i);
        bool chk_hov = (inter.hovered == NotchPrayerHitZone::PrayerRowCompleteBtn && inter.hovered_index == i);

        float tile_a = is_next ? 1.0f : (is_past ? (is_comp ? 0.88f : 0.62f) : 0.96f);
        D2D1_ROUNDED_RECT tr_rr = D2D1::RoundedRect(tr, 15.0f, 15.0f);

        if (is_next && next_tile_bg && next_tile_brd) {
            dc->FillRoundedRectangle(tr_rr, next_tile_bg.get());
            dc->DrawRoundedRectangle(tr_rr, next_tile_brd.get(), 1.0f);
            // Signature top emerald indicator bar matching Adhan active prayer pill
            if (accent_br) {
                float tcx = (tr.left + tr.right) * 0.5f;
                dc->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(tcx - 11.0f, tr.top + 1.0f, tcx + 11.0f, tr.top + 3.4f), 1.2f, 1.2f),
                    accent_br.get());
            }
        } else {
            if (auto* tbg = chk_hov ? tile_hov_bg.get() : card_bg.get()) {
                dc->FillRoundedRectangle(tr_rr, tbg);
            }
            if (card_brd) {
                dc->DrawRoundedRectangle(tr_rr, card_brd.get(), 1.0f);
            }
        }

        // Top row inside tile: Prayer Icon + optional NEXT chip + Bell toggle
        float top_cy = tr.top + 16.5f;
        draw_lucide_icon(dc, prayer_icon_for_idx(i), tr.left + 16.5f, top_cy, 13.8f, prayer_color_for_idx(i, is_light, alpha * tile_a), 1.95f);

        if (is_next && accent_tint) {
            D2D1_RECT_F badge = D2D1::RectF(tr.left + 29.0f, top_cy - 6.8f, tr.left + (is_id_ui() ? 69.0f : 61.0f), top_cy + 6.8f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(badge, 6.8f, 6.8f), accent_tint.get());
            draw_p_text(dc, dwrite, trw(L"SEGERA", L"NEXT"), 7.8f, DWRITE_FONT_WEIGHT_BOLD, badge, accent, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        float bell_cx = tr.right - 16.0f;
        if (bell_hov && hov_br) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bell_cx, top_cy), 9.5f, 9.5f), hov_br.get());
        }
        D2D1_COLOR_F bell_c = is_notif ? (is_next ? accent : sub) : dis_fg;
        if (is_notif && !is_next) bell_c.a *= tile_a;
        draw_lucide_icon(dc, is_notif ? LucideIcon::Bell : LucideIcon::BellOff, bell_cx, top_cy, 11.5f, bell_c, 1.9f);

        // Middle row: Prayer Name
        D2D1_COLOR_F n_col = is_next ? fg : ink_sec;
        n_col.a *= tile_a;
        draw_p_text(dc, dwrite, prayer_display_name(i), 11.4f, is_next ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(tr.left + 11.0f, tr.top + 28.0f, tr.right - 10.0f, tr.top + 43.0f), n_col);

        // Bottom row: Bold Tabular Time + Interactive Checkmark Circle
        float bot_cy = tr.bottom - 17.0f;
        D2D1_COLOR_F t_col = is_next ? accent : fg;
        if (!is_next) t_col.a *= tile_a;
        draw_p_text(dc, dwrite, to_wide(prayer_format_hhmm(st.prayer_mins[static_cast<size_t>(i)])), 15.6f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(tr.left + 11.0f, bot_cy - 11.0f, tr.right - 30.0f, bot_cy + 11.0f), t_col);

        float chk_cx = tr.right - 16.5f;
        if (is_comp && accent_br) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(chk_cx, bot_cy), 8.6f, 8.6f), accent_br.get());
            draw_lucide_icon(dc, LucideIcon::Check, chk_cx, bot_cy, 10.2f, chk_ink, 2.7f);
        } else {
            if (chk_hov && hov_br) {
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(chk_cx, bot_cy), 8.6f, 8.6f), hov_br.get());
            }
            winrt::com_ptr<ID2D1SolidColorBrush> cbr = is_next ? accent_br : chk_brd;
            if (cbr) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(chk_cx, bot_cy), 8.2f, 8.2f), cbr.get(), 1.35f);
        }
    }
}

NotchPrayerHitResult hit_test_notch_prayer_panel(
    const D2D1_RECT_F& cr,
    const NotchPrayerState& st,
    float x,
    float y,
    bool show_settings_button
) {
    PrayerHeaderRects h = compute_prayer_header(cr);

    if (st.sub_view == NotchPrayerSubView::Main) {
        if (pt_in_rect(h.prev_btn, x, y)) return { NotchPrayerHitZone::HeaderPrevBtn, -1, 0.0f };
        if (pt_in_rect(h.notif_btn, x, y)) return { NotchPrayerHitZone::HeaderNotifBtn, -1, 0.0f };
        if (pt_in_rect(h.loc_pill, x, y)) return { NotchPrayerHitZone::HeaderLocationPill, -1, 0.0f };
        if (pt_in_rect(h.rem_pill, x, y)) return { NotchPrayerHitZone::HeaderRemindersPill, -1, 0.0f };
        if (show_settings_button && pt_in_rect(h.set_btn, x, y)) return { NotchPrayerHitZone::HeaderSettingsBtn, -1, 0.0f };
        if (pt_in_rect(h.next_btn, x, y)) return { NotchPrayerHitZone::HeaderNextBtn, -1, 0.0f };
        if (pt_in_rect(h.row, x, y)) return { NotchPrayerHitZone::HeaderTitleArea, -1, 0.0f };

        PrayerMainLayout lay = compute_prayer_main_layout(h.body_rect);
        for (int i = 0; i < 5; ++i) {
            if (pt_in_rect(lay.tiles[i], x, y)) {
                if (pt_in_rect(lay.bell_rects[i], x, y)) {
                    return { NotchPrayerHitZone::PrayerRowNotifBtn, i, 0.0f };
                }
                return { NotchPrayerHitZone::PrayerRowCompleteBtn, i, 0.0f };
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
