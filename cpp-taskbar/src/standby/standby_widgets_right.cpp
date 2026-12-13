#include "standby/standby_widgets_right.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

bool pt_in_rr(float x, float y, const D2D1_RECT_F& r) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

void draw_right_cycler_rail(
    ID2D1DeviceContext* dc,
    float cx,
    float cy,
    int count,
    int active_idx,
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
    bool hov_up = pt_in_rr(in.hover_x, in.hover_y, up_rc);
    sb_fill_circle(dc, cx, up_cy, btn_r, sb_with_alpha(pal.control_bg, alpha * (hov_up ? 1.0f : 0.78f)));
    sb_draw_icon(dc, StandbyIcon::ChevronUp, cx, up_cy, 13.0f, sb_with_alpha(pal.text_primary, alpha), 1.8f);
    hits.push_back(StandbyHitZone{ up_rc, StandbyHitKind::RightPrev, 0, "", 0.0 });

    float dy = cy - dots_total_h * 0.5f;
    for (int i = 0; i < count; ++i) {
        bool act = (i == active_idx);
        float dh = act ? 14.0f : 6.0f;
        D2D1_RECT_F dr = D2D1::RectF(cx - 3.0f, dy, cx + 3.0f, dy + dh);
        D2D1_COLOR_F col = act
            ? sb_with_alpha(pal.text_primary, 0.95f * alpha)
            : sb_with_alpha(pal.text_secondary, 0.32f * alpha);
        sb_fill_round_rect(dc, dr, 3.0f, col);
        hits.push_back(StandbyHitZone{ D2D1::RectF(cx - 10.0f, dy - 3.0f, cx + 10.0f, dy + dh + 3.0f), StandbyHitKind::RightSelectDot, i, "", 0.0 });
        dy += dh + 6.0f;
    }

    D2D1_RECT_F dn_rc = D2D1::RectF(cx - btn_r, dn_cy - btn_r, cx + btn_r, dn_cy + btn_r);
    bool hov_dn = pt_in_rr(in.hover_x, in.hover_y, dn_rc);
    sb_fill_circle(dc, cx, dn_cy, btn_r, sb_with_alpha(pal.control_bg, alpha * (hov_dn ? 1.0f : 0.78f)));
    sb_draw_icon(dc, StandbyIcon::ChevronDown, cx, dn_cy, 13.0f, sb_with_alpha(pal.text_primary, alpha), 1.8f);
    hits.push_back(StandbyHitZone{ dn_rc, StandbyHitKind::RightNext, 0, "", 0.0 });
}

int days_in_month(int year, int month) {
    static constexpr int kDays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    int m = std::clamp(month, 1, 12);
    int d = kDays[m - 1];
    if (m == 2 && ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0))) d = 29;
    return d;
}

int first_weekday_of_month(int cur_day, int cur_wday) {
    int diff = (cur_day - 1) % 7;
    return ((cur_wday - diff) % 7 + 7) % 7;
}

} // namespace

void draw_standby_right_slot(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& slot_rect,
    const StandbyConfig& cfg,
    const StandbyDataState& data,
    const NotchMediaState& media,
    ID2D1Bitmap1* cover_bmp,
    const StandbyPalette& pal,
    const StandbyFrameInput& in,
    bool show_rail,
    float slide_offset_y,
    std::vector<StandbyHitZone>& hits,
    float smooth_lyrics_line
) {
    if (!dc || !dwrite) return;
    float rail_cx = slot_rect.right - 16.0f;
    float rail_cy = (slot_rect.top + slot_rect.bottom) * 0.5f;
    if (show_rail) {
        draw_right_cycler_rail(dc, rail_cx, rail_cy, 5, static_cast<int>(cfg.right_widget),
            pal, in, in.alpha * in.hud_alpha, hits);
    }

    D2D1_RECT_F wr = D2D1::RectF(slot_rect.left, slot_rect.top, slot_rect.right - 44.0f, slot_rect.bottom);
    float w = wr.right - wr.left;
    float h = wr.bottom - wr.top;
    float a = in.alpha;
    bool is_id = data.is_id_lang;

    D2D1_MATRIX_3X2_F saved{};
    dc->GetTransform(&saved);
    if (std::abs(slide_offset_y) > 0.1f) {
        dc->SetTransform(D2D1::Matrix3x2F::Translation(0.0f, slide_offset_y) * saved);
    }

    switch (cfg.right_widget) {
        case StandbyRightWidget::WeatherPrayer: {
            float cy = (wr.top + wr.bottom) * 0.5f;
            float temp_fs = std::clamp(std::min(w * 0.21f, h * 0.23f), 62.0f, 134.0f);
            float block_est = 30.0f + temp_fs + 168.0f;
            float top_y = cy - block_est * 0.5f;
            float loc_fs = std::clamp(std::min(in.width * 0.014f, in.height * 0.024f), 14.0f, 20.0f);
            sb_draw_icon(dc, StandbyIcon::MapPin, wr.left + 20.0f, top_y + 13.0f, 17.0f, sb_with_alpha(pal.text_secondary, a), 1.7f);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(data.weather_city), L"Segoe UI", loc_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(wr.left + 36.0f, top_y, wr.right - 96.0f, top_y + 26.0f), sb_with_alpha(pal.text_secondary, a));

            sb_draw_text(dc, dwrite, sb_utf8_to_wide(data.weather_temp), L"Segoe UI", temp_fs, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(wr.left + 12.0f, top_y + 28.0f, wr.right - 96.0f, top_y + 34.0f + temp_fs),
                sb_with_alpha(pal.text_primary, a));

            float cond_fs = std::clamp(std::min(w * 0.044f, h * 0.046f), 17.0f, 28.0f);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(data.weather_cond), L"Segoe UI", cond_fs, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(wr.left + 14.0f, top_y + 40.0f + temp_fs, wr.right - 20.0f, top_y + 76.0f + temp_fs),
                sb_with_alpha(pal.text_secondary, a));

            bool is_night_hr = (in.local_hour >= 18 || in.local_hour < 6);
            float wx_sz = std::clamp(temp_fs * 0.72f, 58.0f, 92.0f);
            sb_draw_weather_icon(dc, data.weather_code, is_night_hr, wr.right - wx_sz * 0.5f - 18.0f, top_y + 34.0f + temp_fs * 0.48f, wx_sz,
                sb_with_alpha(pal.night ? pal.text_primary : pal.amber, a), pal.night);

            float div_y = top_y + 88.0f + temp_fs;
            winrt::com_ptr<ID2D1SolidColorBrush> br_div;
            if (SUCCEEDED(dc->CreateSolidColorBrush(sb_with_alpha(pal.card_border, a), br_div.put())) && br_div) {
                dc->DrawLine(D2D1::Point2F(wr.left + 12.0f, div_y), D2D1::Point2F(wr.right - 12.0f, div_y), br_div.get(), 1.0f);
            }

            int now_min = in.local_hour * 60 + in.local_min;
            int diff_min = 0;
            int next_p = sb_find_next_prayer(data, now_min, diff_min);
            float py = div_y + 24.0f;
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(is_id ? "SHALAT BERIKUTNYA" : "NEXT PRAYER"),
                L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(wr.left + 12.0f, py, wr.right - 150.0f, py + 20.0f),
                sb_with_alpha(pal.night ? pal.text_primary : pal.green, a));
            float pn_fs = std::clamp(std::min(w * 0.056f, h * 0.062f), 22.0f, 40.0f);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(sb_prayer_name(next_p, is_id)),
                L"Segoe UI", pn_fs, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(wr.left + 12.0f, py + 22.0f, wr.right - 170.0f, py + 28.0f + pn_fs),
                sb_with_alpha(pal.text_primary, a));

            float pt_fs = std::clamp(std::min(w * 0.064f, h * 0.07f), 26.0f, 46.0f);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(data.prayer_times[next_p]),
                L"Segoe UI", pt_fs, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(wr.right - 180.0f, py, wr.right - 12.0f, py + pt_fs + 6.0f),
                sb_with_alpha(pal.text_primary, a), DWRITE_TEXT_ALIGNMENT_TRAILING);
            std::string cd_lbl = (is_id ? "dalam " : "in ") + sb_format_countdown(diff_min, is_id);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(cd_lbl),
                L"Segoe UI", 14.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(wr.right - 190.0f, py + pt_fs + 6.0f, wr.right - 12.0f, py + pt_fs + 30.0f),
                sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_TRAILING);
            break;
        }
        case StandbyRightWidget::Media: {
            if (!media.has_media || media.title.empty()) {
                float cx = (wr.left + wr.right) * 0.5f;
                float cy = (wr.top + wr.bottom) * 0.5f;
                D2D1_RECT_F ibox = D2D1::RectF(cx - 28.0f, cy - 58.0f, cx + 28.0f, cy - 2.0f);
                sb_fill_round_rect(dc, ibox, 16.0f, sb_with_alpha(pal.muted_chip_bg, a));
                sb_draw_icon(dc, StandbyIcon::Music, cx, cy - 30.0f, 24.0f, sb_with_alpha(pal.text_secondary, a), 1.8f);
                sb_draw_text(dc, dwrite, sb_utf8_to_wide(is_id ? "Tidak ada media" : "Nothing playing"),
                    L"Segoe UI", 17.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(wr.left + 12.0f, cy + 10.0f, wr.right - 12.0f, cy + 36.0f),
                    sb_with_alpha(pal.text_primary, a), DWRITE_TEXT_ALIGNMENT_CENTER);
                sb_draw_text(dc, dwrite, sb_utf8_to_wide(is_id ? "Putar musik di Spotify atau browser" : "Play music in Spotify or browser"),
                    L"Segoe UI", 13.5f, DWRITE_FONT_WEIGHT_REGULAR,
                    D2D1::RectF(wr.left + 12.0f, cy + 38.0f, wr.right - 12.0f, cy + 62.0f),
                    sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_CENTER);
                break;
            }

            float art_sz = std::clamp(h * 0.145f, 68.0f, 112.0f);
            float hdr_y = wr.top + 20.0f;
            D2D1_RECT_F art_rc = D2D1::RectF(wr.left + 12.0f, hdr_y, wr.left + 12.0f + art_sz, hdr_y + art_sz);
            if (cover_bmp) {
                winrt::com_ptr<ID2D1Factory> f;
                dc->GetFactory(f.put());
                winrt::com_ptr<ID2D1RoundedRectangleGeometry> rg;
                if (f && SUCCEEDED(f->CreateRoundedRectangleGeometry(D2D1::RoundedRect(art_rc, 16.0f, 16.0f), rg.put())) && rg) {
                    D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(art_rc, rg.get());
                    dc->PushLayer(lp, nullptr);
                    dc->DrawBitmap(cover_bmp, art_rc, pal.night ? 0.55f * a : a, D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC);
                    if (pal.night) {
                        sb_fill_round_rect(dc, art_rc, 16.0f, D2D1::ColorF(0.65f, 0.08f, 0.06f, 0.42f * a));
                    }
                    dc->PopLayer();
                }
            } else {
                sb_fill_round_rect(dc, art_rc, 16.0f, sb_with_alpha(pal.muted_chip_bg, a));
                sb_draw_icon(dc, StandbyIcon::Music, (art_rc.left + art_rc.right) * 0.5f, (art_rc.top + art_rc.bottom) * 0.5f, 24.0f, sb_with_alpha(pal.text_secondary, a), 1.8f);
            }

            float tx = art_rc.right + 16.0f;
            sb_draw_eq_bars(dc, tx, hdr_y + 10.0f, 2.5f, 10.0f, in.anim_phase, media.is_playing && !in.deep_eco,
                sb_with_alpha(pal.accent, a));
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(media.is_playing ? (is_id ? "SEDANG DIPUTAR" : "NOW PLAYING") : (is_id ? "DIJEDA" : "PAUSED")),
                L"Segoe UI", 11.0f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(tx + 18.0f, hdr_y, wr.right - 12.0f, hdr_y + 18.0f),
                sb_with_alpha(pal.text_secondary, a));
            float title_fs = std::clamp(w * 0.044f, 20.0f, 30.0f);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(media.title), L"Segoe UI", title_fs, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(tx, hdr_y + 20.0f, wr.right - 12.0f, hdr_y + 26.0f + title_fs),
                sb_with_alpha(pal.text_primary, a));
            float art_fs = std::clamp(w * 0.026f, 14.0f, 19.0f);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(media.artist), L"Segoe UI", art_fs, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(tx, hdr_y + 28.0f + title_fs, wr.right - 12.0f, hdr_y + 52.0f + title_fs),
                sb_with_alpha(pal.text_secondary, a));

            // Middle lyrics preview
            float lyr_top = art_rc.bottom + 18.0f;
            float lyr_bot = wr.bottom - 110.0f;
            if (lyr_bot > lyr_top + 36.0f) {
                dc->PushAxisAlignedClip(D2D1::RectF(wr.left + 12.0f, lyr_top, wr.right - 12.0f, lyr_bot), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
                if (!media.lyrics.empty() && media.lyrics_synced) {
                    int active_idx = find_active_lyric_line_index(media.lyrics, media.position_sec + media.lyrics_offset_sec + 0.14);
                    if (active_idx < 0) active_idx = 0;
                    float cur_line = (smooth_lyrics_line >= 0.0f) ? smooth_lyrics_line : static_cast<float>(active_idx);
                    float mid_y = (lyr_top + lyr_bot) * 0.5f;
                    float pitch = std::clamp((lyr_bot - lyr_top) / 7.5f, 36.0f, 48.0f);
                    float fs_small = std::clamp(w * 0.03f, 15.0f, 22.0f);
                    float fs_large = std::clamp(w * 0.036f, 18.0f, 26.0f);
                    int center_i = static_cast<int>(std::round(cur_line));
                    for (int idx = center_i - 4; idx <= center_i + 4; ++idx) {
                        if (idx < 0 || idx >= static_cast<int>(media.lyrics.size())) continue;
                        float delta = static_cast<float>(idx) - cur_line;
                        float ry = mid_y + delta * pitch;
                        float abs_d = std::abs(delta);
                        float focus_t = std::clamp(1.0f - abs_d, 0.0f, 1.0f);
                        float fs = fs_small + (fs_large - fs_small) * focus_t;
                        float base_la = (delta < 0.0f) ? 0.34f : 0.56f;
                        float la = base_la + (1.0f - base_la) * focus_t;
                        D2D1_RECT_F lrc = D2D1::RectF(wr.left + 12.0f, ry - pitch * 0.5f, wr.right - 12.0f, ry + pitch * 0.5f);
                        sb_draw_text(dc, dwrite, sb_utf8_to_wide(media.lyrics[static_cast<size_t>(idx)].text),
                            L"Segoe UI", fs, focus_t > 0.5f ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_SEMI_BOLD,
                            lrc, sb_with_alpha(pal.text_primary, la * a),
                            DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, true, true);
                        float h_top = std::max(lrc.top, lyr_top);
                        float h_bot = std::min(lrc.bottom, lyr_bot);
                        if (h_bot > h_top) {
                            D2D1_RECT_F clipped_lrc = D2D1::RectF(lrc.left, h_top, lrc.right, h_bot);
                            hits.push_back(StandbyHitZone{ clipped_lrc, StandbyHitKind::MediaSeekLine, idx, "", media.lyrics[static_cast<size_t>(idx)].time_sec });
                        }
                    }
                } else {
                    sb_draw_text(dc, dwrite, sb_utf8_to_wide(media.album.empty() ? media.app_source : media.album),
                        L"Segoe UI", 15.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                        D2D1::RectF(wr.left + 12.0f, lyr_top, wr.right - 12.0f, lyr_bot),
                        sb_with_alpha(pal.text_secondary, 0.72f * a));
                }
                dc->PopAxisAlignedClip();
            }

            // Bottom seek bar + transport
            float bar_y = wr.bottom - 94.0f;
            D2D1_RECT_F seek_rc = D2D1::RectF(wr.left + 12.0f, bar_y, wr.right - 12.0f, bar_y + 5.0f);
            float ratio = (media.duration_sec > 0.5) ? static_cast<float>(std::clamp(media.position_sec / media.duration_sec, 0.0, 1.0)) : 0.0f;
            sb_fill_round_rect(dc, seek_rc, 2.5f, sb_with_alpha(pal.muted_chip_bg, a));
            D2D1_RECT_F fill_rc = D2D1::RectF(seek_rc.left, seek_rc.top, seek_rc.left + (seek_rc.right - seek_rc.left) * ratio, seek_rc.bottom);
            sb_fill_round_rect(dc, fill_rc, 2.5f, sb_with_alpha(pal.night ? pal.text_primary : D2D1::ColorF(0.96f, 0.96f, 0.97f, 1.0f), a));
            hits.push_back(StandbyHitZone{ D2D1::RectF(seek_rc.left, bar_y - 8.0f, seek_rc.right, bar_y + 13.0f), StandbyHitKind::MediaSeekBar, 0, "", 0.0 });

            sb_draw_text(dc, dwrite, sb_utf8_to_wide(format_media_mmss(media.position_sec)), L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(seek_rc.left, bar_y + 8.0f, seek_rc.left + 64.0f, bar_y + 24.0f), sb_with_alpha(pal.text_secondary, a));
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(format_media_mmss(media.duration_sec)), L"Segoe UI", 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(seek_rc.right - 64.0f, bar_y + 8.0f, seek_rc.right, bar_y + 24.0f), sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_TRAILING);

            float ctrl_cy = wr.bottom - 40.0f;
            float cx = (wr.left + wr.right) * 0.5f;
            D2D1_RECT_F prev_rc = D2D1::RectF(cx - 72.0f, ctrl_cy - 20.0f, cx - 32.0f, ctrl_cy + 20.0f);
            D2D1_RECT_F play_rc = D2D1::RectF(cx - 24.0f, ctrl_cy - 24.0f, cx + 24.0f, ctrl_cy + 24.0f);
            D2D1_RECT_F next_rc = D2D1::RectF(cx + 32.0f, ctrl_cy - 20.0f, cx + 72.0f, ctrl_cy + 20.0f);

            sb_draw_icon(dc, StandbyIcon::SkipBack, (prev_rc.left + prev_rc.right) * 0.5f, ctrl_cy, 20.0f, sb_with_alpha(pal.text_primary, a), 1.8f);
            sb_fill_circle(dc, cx, ctrl_cy, 24.0f, sb_with_alpha(pal.night ? pal.text_primary : D2D1::ColorF(0.96f, 0.96f, 0.97f, 1.0f), a));
            sb_draw_icon(dc, media.is_playing ? StandbyIcon::Pause : StandbyIcon::Play, cx, ctrl_cy, 20.0f, D2D1::ColorF(0.0f, 0.0f, 0.0f, a), 1.8f);
            sb_draw_icon(dc, StandbyIcon::SkipForward, (next_rc.left + next_rc.right) * 0.5f, ctrl_cy, 20.0f, sb_with_alpha(pal.text_primary, a), 1.8f);

            hits.push_back(StandbyHitZone{ prev_rc, StandbyHitKind::MediaPrev, 0, "", 0.0 });
            hits.push_back(StandbyHitZone{ play_rc, StandbyHitKind::MediaPlayPause, 0, "", 0.0 });
            hits.push_back(StandbyHitZone{ next_rc, StandbyHitKind::MediaNext, 0, "", 0.0 });
            break;
        }
        case StandbyRightWidget::Calendar: {
            static constexpr const char* kMonEn[12] = { "JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE", "JULY", "AUGUST", "SEPTEMBER", "OCTOBER", "NOVEMBER", "DECEMBER" };
            static constexpr const char* kMonId[12] = { "JANUARI", "FEBRUARI", "MARET", "APRIL", "MEI", "JUNI", "JULI", "AGUSTUS", "SEPTEMBER", "OKTOBER", "NOVEMBER", "DESEMBER" };
            static constexpr const char* kWkEn[7] = { "S", "M", "T", "W", "T", "F", "S" };
            static constexpr const char* kWkId[7] = { "M", "S", "S", "R", "K", "J", "S" };

            float top_y = wr.top + 36.0f;
            int mo = std::clamp(in.local_month - 1, 0, 11);
            char mbuf[48]{};
            std::snprintf(mbuf, sizeof(mbuf), "%s %d", is_id ? kMonId[mo] : kMonEn[mo], in.local_year);
            float hdr_fs = std::clamp(std::min(in.width * 0.013f, in.height * 0.022f), 13.0f, 18.0f);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(mbuf), L"Segoe UI", hdr_fs, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(wr.left + 12.0f, top_y, wr.right - 130.0f, top_y + 26.0f),
                sb_with_alpha(pal.night ? pal.text_primary : pal.red, a));

            int pending = std::max(0, data.todo_total_count - data.todo_done_count);
            char pbuf[32]{};
            if (pending > 0) std::snprintf(pbuf, sizeof(pbuf), is_id ? "%d tugas" : "%d pending", pending);
            else std::snprintf(pbuf, sizeof(pbuf), is_id ? "Semua beres" : "All clear");
            std::wstring wp = sb_utf8_to_wide(pbuf);
            float pw = 24.0f + sb_measure_text_width(dwrite, wp, L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
            D2D1_RECT_F prc = D2D1::RectF(wr.right - 12.0f - pw, top_y, wr.right - 12.0f, top_y + 26.0f);
            sb_fill_round_rect(dc, prc, 13.0f, sb_with_alpha(pal.muted_chip_bg, a));
            sb_draw_text(dc, dwrite, wp, L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, prc,
                sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_CENTER);

            float grid_l = wr.left + 12.0f;
            float grid_w = (wr.right - 12.0f) - grid_l;
            float cell_w = grid_w / 7.0f;
            float cell_h = std::clamp((h - 118.0f) / 6.2f, 32.0f, 64.0f);
            float gy = top_y + 44.0f;

            for (int c = 0; c < 7; ++c) {
                D2D1_COLOR_F wc = (c == 0 && !pal.night)
                    ? sb_with_alpha(D2D1::ColorF(1.0f, 90.0f / 255.0f, 95.0f / 255.0f, 1.0f), a)
                    : sb_with_alpha(pal.text_secondary, a);
                sb_draw_text(dc, dwrite, sb_utf8_to_wide(is_id ? kWkId[c] : kWkEn[c]), L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_BOLD,
                    D2D1::RectF(grid_l + c * cell_w, gy, grid_l + (c + 1) * cell_w, gy + 22.0f), wc, DWRITE_TEXT_ALIGNMENT_CENTER);
            }

            gy += 28.0f;
            int total_d = days_in_month(in.local_year, in.local_month);
            int first_wd = first_weekday_of_month(in.local_day, in.local_wday);
            float day_fs = std::clamp(std::min(cell_w * 0.30f, cell_h * 0.42f), 14.0f, 22.0f);
            float circ_r = std::clamp(std::min(cell_w, cell_h) * 0.38f, 15.0f, 24.0f);

            for (int d = 1; d <= total_d; ++d) {
                int slot = first_wd + (d - 1);
                int r_idx = slot / 7;
                int c_idx = slot % 7;
                float cx = grid_l + (c_idx + 0.5f) * cell_w;
                float cy = gy + (r_idx + 0.5f) * cell_h;
                bool today = (d == in.local_day);
                if (today) {
                    sb_fill_circle(dc, cx, cy, circ_r, sb_with_alpha(pal.night ? pal.text_primary : pal.red, a));
                }
                D2D1_COLOR_F dc_col = today
                    ? D2D1::ColorF(0.0f, 0.0f, 0.0f, a)
                    : sb_with_alpha(pal.text_primary, 0.88f * a);
                sb_draw_text(dc, dwrite, std::to_wstring(d), L"Segoe UI", day_fs,
                    today ? DWRITE_FONT_WEIGHT_EXTRA_BOLD : DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(cx - cell_w * 0.5f, cy - cell_h * 0.5f, cx + cell_w * 0.5f, cy + cell_h * 0.5f),
                    dc_col, DWRITE_TEXT_ALIGNMENT_CENTER);
            }
            break;
        }
        case StandbyRightWidget::Hydration: {
            float cy = (wr.top + wr.bottom) * 0.5f;
            float val_fs = std::clamp(std::min(w * 0.16f, h * 0.18f), 54.0f, 104.0f);
            float top_y = cy - std::max(108.0f, val_fs * 1.18f);
            D2D1_COLOR_F sky = sb_with_alpha(pal.night ? pal.text_primary : pal.sky, a);
            sb_draw_icon(dc, StandbyIcon::Droplets, wr.left + 20.0f, top_y + 12.0f, 15.0f, sky, 1.7f);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(is_id ? "HIDRASI HARIAN" : "DAILY HYDRATION"),
                L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(wr.left + 36.0f, top_y, wr.right - 80.0f, top_y + 24.0f), sky);
            int pct = std::min(100, static_cast<int>(std::round(static_cast<float>(data.water_ml) * 100.0f / static_cast<float>(std::max(250, data.water_goal_ml)))));
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(std::to_string(pct) + "%"), L"Segoe UI", 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(wr.right - 80.0f, top_y, wr.right - 12.0f, top_y + 24.0f),
                sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_TRAILING);

            char lbuf[32]{}, gbuf[32]{};
            std::snprintf(lbuf, sizeof(lbuf), "%.2f", static_cast<float>(data.water_ml) / 1000.0f);
            std::snprintf(gbuf, sizeof(gbuf), "/ %.1f L", static_cast<float>(data.water_goal_ml) / 1000.0f);
            std::wstring wv = sb_utf8_to_wide(lbuf);
            float vw = sb_measure_text_width(dwrite, wv, L"Segoe UI", val_fs, DWRITE_FONT_WEIGHT_BOLD);
            sb_draw_text(dc, dwrite, wv, L"Segoe UI", val_fs, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(wr.left + 12.0f, cy - val_fs * 0.55f, wr.left + 18.0f + vw, cy + val_fs * 0.55f),
                sb_with_alpha(pal.text_primary, a));
            float sub_fs = std::clamp(val_fs * 0.28f, 17.0f, 28.0f);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(gbuf), L"Segoe UI", sub_fs, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(wr.left + 22.0f + vw, cy - sub_fs * 0.3f, wr.right - 12.0f, cy + val_fs * 0.5f),
                sb_with_alpha(pal.text_secondary, a));

            float foot_y = cy + std::max(72.0f, val_fs * 0.80f);
            float bar_r = wr.right - 126.0f;
            D2D1_RECT_F bar_rc = D2D1::RectF(wr.left + 12.0f, foot_y + 13.0f, std::max(wr.left + 80.0f, bar_r), foot_y + 23.0f);
            float ratio = std::clamp(static_cast<float>(data.water_ml) / static_cast<float>(std::max(250, data.water_goal_ml)), 0.0f, 1.0f);
            sb_fill_round_rect(dc, bar_rc, 5.0f, sb_with_alpha(pal.muted_chip_bg, a));
            sb_fill_round_rect(dc, D2D1::RectF(bar_rc.left, bar_rc.top, bar_rc.left + (bar_rc.right - bar_rc.left) * ratio, bar_rc.bottom), 5.0f, sky);

            char cbuf[24]{};
            std::snprintf(cbuf, sizeof(cbuf), "+%dml", data.water_cup_ml);
            D2D1_RECT_F add_rc = D2D1::RectF(wr.right - 108.0f, foot_y, wr.right - 12.0f, foot_y + 36.0f);
            sb_fill_round_rect(dc, add_rc, 18.0f, sky);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(cbuf), L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                add_rc, D2D1::ColorF(0.0f, 0.0f, 0.0f, a), DWRITE_TEXT_ALIGNMENT_CENTER);
            hits.push_back(StandbyHitZone{ add_rc, StandbyHitKind::WaterAdd, 0, "", static_cast<double>(data.water_cup_ml) });
            break;
        }
        case StandbyRightWidget::System: {
            float cy = (wr.top + wr.bottom) * 0.5f;
            float top_y = cy - 92.0f;
            D2D1_COLOR_F grn = sb_with_alpha(pal.night ? pal.text_primary : pal.green, a);
            sb_draw_icon(dc, StandbyIcon::Cpu, wr.left + 20.0f, top_y + 12.0f, 15.0f, grn, 1.7f);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(is_id ? "TELEMETRI SISTEM" : "SYSTEM TELEMETRY"),
                L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(wr.left + 36.0f, top_y, wr.right - 96.0f, top_y + 24.0f), grn);
            char gbuf[24]{};
            std::snprintf(gbuf, sizeof(gbuf), "%.1f GHz", data.cpu_ghz);
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(gbuf), L"Segoe UI", 13.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(wr.right - 96.0f, top_y, wr.right - 12.0f, top_y + 24.0f),
                sb_with_alpha(pal.text_secondary, a), DWRITE_TEXT_ALIGNMENT_TRAILING);

            float mid_x = (wr.left + wr.right) * 0.5f;
            float big_fs = std::clamp(std::min(w * 0.14f, h * 0.16f), 48.0f, 92.0f);
            float col_y = top_y + 48.0f;

            sb_draw_text(dc, dwrite, L"CPU", L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(wr.left + 12.0f, col_y, mid_x - 12.0f, col_y + 20.0f), sb_with_alpha(pal.text_secondary, a));
            char cpub[16]{}, ramb[16]{}, gbb[32]{};
            std::snprintf(cpub, sizeof(cpub), "%d%%", static_cast<int>(std::round(data.cpu_usage)));
            std::snprintf(ramb, sizeof(ramb), "%d%%", static_cast<int>(std::round(data.mem_usage)));
            std::snprintf(gbb, sizeof(gbb), "%.1f / %.0f GB", data.mem_used_gb, data.mem_total_gb);

            sb_draw_text(dc, dwrite, sb_utf8_to_wide(cpub), L"Segoe UI", big_fs, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(wr.left + 12.0f, col_y + 20.0f, mid_x - 12.0f, col_y + 24.0f + big_fs), sb_with_alpha(pal.text_primary, a));

            sb_draw_text(dc, dwrite, L"RAM", L"Segoe UI", 12.5f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(mid_x + 12.0f, col_y, wr.right - 12.0f, col_y + 20.0f), sb_with_alpha(pal.text_secondary, a));
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(ramb), L"Segoe UI", big_fs, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(mid_x + 12.0f, col_y + 20.0f, wr.right - 12.0f, col_y + 24.0f + big_fs), sb_with_alpha(pal.text_primary, a));
            sb_draw_text(dc, dwrite, sb_utf8_to_wide(gbb), L"Segoe UI", 13.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(mid_x + 12.0f, col_y + 26.0f + big_fs, wr.right - 12.0f, col_y + 50.0f + big_fs), sb_with_alpha(pal.text_secondary, a));
            break;
        }
    }

    dc->SetTransform(saved);
}

} // namespace gili
