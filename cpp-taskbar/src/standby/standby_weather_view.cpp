#include "standby/standby_weather_view.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

void draw_standby_weather_screen(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const StandbyDataState& data,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    std::vector<StandbyHitZone>& hits
) {
    if (!dc || !dwrite) return;
    float a = in.alpha;
    bool is_id = data.is_id_lang;

    float pad_x = std::clamp(in.width * 0.065f, 48.0f, 108.0f);
    float left = pad_x;
    float right = std::max(left + 480.0f, in.width - pad_x);
    float inner_w = right - left;
    float safe_top = std::max(92.0f, in.height * 0.135f);
    float safe_bot = in.height - std::max(78.0f, in.height * 0.115f);
    float safe_h = std::max(340.0f, safe_bot - safe_top);

    float hero_top = safe_top + safe_h * 0.04f;
    float split_x = left + inner_w * (2.0f / 3.0f);

    // 1. Top Left (2/3): Weather Hero
    float loc_fs = std::clamp(std::min(in.width * 0.014f, in.height * 0.024f), 14.0f, 19.5f);
    sb_draw_icon(dc, StandbyIcon::MapPin, left + 10.0f, hero_top + 13.0f, 17.0f, sb_with_alpha(pal.text_secondary, a), 1.7f);
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(data.weather_city), L"Segoe UI", loc_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(left + 28.0f, hero_top, split_x - 32.0f, hero_top + 28.0f), sb_with_alpha(pal.text_secondary, a));

    float temp_fs = std::clamp(std::min(in.width * 0.09f, safe_h * 0.25f), 72.0f, 148.0f);
    std::wstring w_temp = sb_utf8_to_wide(data.weather_temp);
    float temp_w = sb_measure_text_width(dwrite, w_temp, L"Segoe UI", temp_fs, DWRITE_FONT_WEIGHT_BOLD);
    float temp_y = hero_top + 36.0f;
    sb_draw_text(dc, dwrite, w_temp, L"Segoe UI", temp_fs, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(left, temp_y, left + temp_w + 16.0f, temp_y + temp_fs * 1.08f), sb_with_alpha(pal.text_primary, a));

    float wx_ico_sz = std::clamp(temp_fs * 0.72f, 78.0f, 124.0f);
    float cond_x = left + temp_w + 30.0f;
    float cond_fs = std::clamp(std::min(in.width * 0.028f, in.height * 0.048f), 24.0f, 44.0f);
    float hij_fs = std::clamp(std::min(in.width * 0.0135f, in.height * 0.024f), 14.0f, 20.0f);
    float cond_right = split_x - wx_ico_sz - 42.0f;
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(data.weather_cond), L"Segoe UI", cond_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(cond_x, temp_y + temp_fs * 0.20f, cond_right, temp_y + temp_fs * 0.20f + cond_fs * 1.25f),
        sb_with_alpha(pal.text_primary, a));
    std::string sub_str = !data.hijri_date.empty() ? data.hijri_date : (is_id ? "Cuaca langsung" : "Live weather");
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(sub_str), L"Segoe UI", hij_fs, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(cond_x, temp_y + temp_fs * 0.26f + cond_fs * 1.25f, cond_right, temp_y + temp_fs * 0.96f),
        sb_with_alpha(pal.text_secondary, a));

    bool is_night_hr = (in.local_hour >= 18 || in.local_hour < 6);
    sb_draw_weather_icon(dc, data.weather_code, is_night_hr, split_x - wx_ico_sz * 0.5f - 28.0f, temp_y + temp_fs * 0.50f, wx_ico_sz,
        sb_with_alpha(pal.night ? pal.text_primary : pal.amber, a), pal.night);

    // 2. Top Right (1/3): Hydration & Tasks Summary with vertical divider
    float div_h = std::max(190.0f, temp_fs * 1.15f + 26.0f);
    winrt::com_ptr<ID2D1SolidColorBrush> br_div;
    if (SUCCEEDED(dc->CreateSolidColorBrush(sb_with_alpha(pal.card_border, a), br_div.put())) && br_div) {
        dc->DrawLine(D2D1::Point2F(split_x, hero_top + 6.0f), D2D1::Point2F(split_x, hero_top + div_h), br_div.get(), 1.0f);
    }

    float rx = split_x + 40.0f;
    D2D1_COLOR_F sky = sb_with_alpha(pal.night ? pal.text_primary : pal.sky, a);
    sb_draw_icon(dc, StandbyIcon::Droplets, rx + 8.0f, hero_top + 14.0f, 17.0f, sky, 1.8f);
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(is_id ? "HIDRASI & TUGAS" : "HYDRATION & TASKS"),
        L"Segoe UI", 13.5f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(rx + 26.0f, hero_top + 2.0f, right - 68.0f, hero_top + 28.0f), sky);
    int pct = std::min(100, static_cast<int>(std::round(static_cast<float>(data.water_ml) * 100.0f / static_cast<float>(std::max(250, data.water_goal_ml)))));
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(std::to_string(pct) + "%"), L"Segoe UI", 15.0f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(right - 68.0f, hero_top + 2.0f, right, hero_top + 28.0f),
        sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_TRAILING);

    char wval[32]{}, wsub[96]{};
    std::snprintf(wval, sizeof(wval), "%.2f L", static_cast<float>(data.water_ml) / 1000.0f);
    int pending = std::max(0, data.todo_total_count - data.todo_done_count);
    if (is_id) {
        std::snprintf(wsub, sizeof(wsub), "Target %.1f L \xC2\xB7 %d tugas tersisa", static_cast<float>(data.water_goal_ml) / 1000.0f, pending);
    } else {
        std::snprintf(wsub, sizeof(wsub), "Goal %.1f L \xC2\xB7 %d tasks remaining", static_cast<float>(data.water_goal_ml) / 1000.0f, pending);
    }
    float big_w_fs = std::clamp(std::min(in.width * 0.048f, safe_h * 0.125f), 42.0f, 74.0f);
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(wval), L"Segoe UI", big_w_fs, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(rx, hero_top + 52.0f, right, hero_top + 58.0f + big_w_fs), sb_with_alpha(pal.text_primary, a));
    float sub_w_fs = std::clamp(std::min(in.width * 0.0135f, in.height * 0.024f), 14.0f, 18.5f);
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(wsub), L"Segoe UI", sub_w_fs, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(rx, hero_top + 68.0f + big_w_fs, right, hero_top + 100.0f + big_w_fs), sb_with_alpha(pal.text_secondary, a));

    // 3. Bottom Strip: 5-Prayer Interactive Daily Schedule
    float strip_y = std::max(hero_top + div_h + 36.0f, safe_top + safe_h * 0.54f);
    if (br_div) {
        dc->DrawLine(D2D1::Point2F(left, strip_y), D2D1::Point2F(right, strip_y), br_div.get(), 1.0f);
    }

    int now_min = in.local_hour * 60 + in.local_min;
    int diff_min = 0;
    int next_p = sb_find_next_prayer(data, now_min, diff_min);
    int completed = 0;
    for (int i = 0; i < 5; ++i) {
        if ((data.prayer_completed_mask & (1u << i)) != 0) ++completed;
    }

    std::string hdr_p = (is_id ? "JADWAL SHALAT \xC2\xB7 BERIKUTNYA " : "PRAYER TIMES \xC2\xB7 NEXT ")
        + sb_prayer_name(next_p, is_id)
        + (is_id ? " DALAM " : " IN ")
        + sb_format_countdown(diff_min, is_id);
    for (char& c : hdr_p) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');

    D2D1_COLOR_F active_hl = sb_with_alpha(pal.night ? pal.text_primary : pal.green, a);
    float hdr_p_fs = std::clamp(std::min(in.width * 0.012f, in.height * 0.021f), 13.5f, 17.0f);
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(hdr_p), L"Segoe UI", hdr_p_fs, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(left, strip_y + 26.0f, right - 180.0f, strip_y + 52.0f), active_hl);

    char comp_buf[32]{};
    std::snprintf(comp_buf, sizeof(comp_buf), is_id ? "%d/5 selesai" : "%d/5 completed", completed);
    sb_draw_text(dc, dwrite, sb_utf8_to_wide(comp_buf), L"Segoe UI", hdr_p_fs, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(right - 180.0f, strip_y + 26.0f, right, strip_y + 52.0f),
        sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_TRAILING);

    float col_gap = std::clamp(inner_w * 0.018f, 16.0f, 28.0f);
    float col_w = (inner_w - col_gap * 4.0f) / 5.0f;
    float row_y = strip_y + 68.0f;
    float tile_h = std::clamp(safe_bot - row_y, 108.0f, 168.0f);
    float name_fs = std::clamp(std::min(in.width * 0.0145f, in.height * 0.025f), 15.0f, 21.0f);
    float time_fs = std::clamp(std::min(in.width * 0.034f, in.height * 0.062f), 30.0f, 54.0f);

    int isha_min = 19 * 60 + 30;
    {
        int ih = 0, im = 0;
        if (sscanf_s(data.prayer_times[4].c_str(), "%d:%d", &ih, &im) == 2) {
            isha_min = ih * 60 + im;
        }
    }
    bool next_is_tomorrow = (next_p == 0 && now_min >= isha_min);

    for (int i = 0; i < 5; ++i) {
        float x0 = left + static_cast<float>(i) * (col_w + col_gap);
        bool is_next = (i == next_p) && !next_is_tomorrow;
        bool is_done = (data.prayer_completed_mask & (1u << i)) != 0;
        float op = is_next ? 1.0f : (is_done ? 0.58f : 0.84f);
        D2D1_RECT_F prc = D2D1::RectF(x0, row_y, x0 + col_w, row_y + tile_h);

        D2D1_COLOR_F tile_bg = is_next
            ? (pal.night ? D2D1::ColorF(1.0f, 0.27f, 0.23f, 0.14f * a) : D2D1::ColorF(0.19f, 0.82f, 0.35f, 0.12f * a))
            : sb_with_alpha(pal.muted_chip_bg, (is_done ? 0.28f : 0.42f) * a);
        sb_fill_round_rect(dc, prc, 20.0f, tile_bg);
        sb_stroke_round_rect(dc, prc, 20.0f,
            is_next ? sb_with_alpha(active_hl, 0.45f) : sb_with_alpha(pal.card_border, 0.72f * a), 1.0f);

        float pad_in = 20.0f;
        float content_h = 28.0f + time_fs * 1.12f;
        float cy_top = row_y + (tile_h - content_h) * 0.5f;
        float name_x = x0 + pad_in;
        if (is_done) {
            sb_fill_circle(dc, name_x + 8.0f, cy_top + 13.0f, 8.5f, sb_with_alpha(active_hl, op));
            sb_draw_icon(dc, StandbyIcon::Check, name_x + 8.0f, cy_top + 13.0f, 10.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, a * op), 2.2f);
            name_x += 24.0f;
        }
        D2D1_COLOR_F ncol = is_next ? sb_with_alpha(active_hl, op) : sb_with_alpha(pal.text_secondary, a * op);
        D2D1_COLOR_F tcol = is_next ? sb_with_alpha(active_hl, op) : sb_with_alpha(pal.text_primary, a * op);

        sb_draw_text(dc, dwrite, sb_utf8_to_wide(sb_prayer_name(i, is_id)), L"Segoe UI", name_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(name_x, cy_top, prc.right - pad_in, cy_top + 26.0f), ncol);
        sb_draw_text(dc, dwrite, sb_utf8_to_wide(data.prayer_times[i]), L"Segoe UI", time_fs, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(x0 + pad_in, cy_top + 28.0f, prc.right - pad_in, cy_top + 34.0f + time_fs), tcol);

        hits.push_back(StandbyHitZone{ prc, StandbyHitKind::PrayerToggle, i, "", 0.0 });
    }
}

} // namespace gili
