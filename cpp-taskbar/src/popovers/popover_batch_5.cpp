#include "popovers/popover_types.h"
#include "core/i18n.h"
#include "render/icon_cache.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

float draw_popover_batch_5(
    const std::string& mod_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act,
    const PopoverSnapshotEmitFn& emit_snap,
    const PopoverCloseFn&
) {
    const float x0 = 16.0f;
    const float x1 = ctx.width - 16.0f;
    const float w = x1 - x0;

    // 33. kontrol_media — iOS vector transport controls + live volume slider
    if (mod_id == "kontrol_media") {
        D2D1_COLOR_F acc = flyout_rgb(0xEC4899);
        const auto* live = popover_find_live(st, "kontrol_media");
        const bool playing = (live && live->active);
        popover_draw_header(ctx, tr("Kontrol Media", "Media Controls"), playing ? "Play" : tr("Jeda", "Paused"), acc);

        const float mid_x = (x0 + x1) * 0.5f;
        const float ctrl_cy = 90.0f;
        const float spacing = 74.0f;
        struct KBtn { const char* id; const char* cmd; float cx; float rad; int glyph_kind; bool hero; };
        const KBtn btns[3] = {
            { "pop_km_prev", "prev", mid_x - spacing, 22.0f, 0, false },
            { "pop_km_play_pause", "play_pause", mid_x, 26.0f, playing ? 2 : 1, true },
            { "pop_km_next", "next", mid_x + spacing, 22.0f, 3, false },
        };
        for (const auto& b : btns) {
            const bool hov = (ctx.hovered_id == b.id);
            const bool prs = (ctx.pressed_id == b.id);
            const float draw_r = prs ? (b.rad * 0.94f) : (hov ? (b.rad * 1.04f) : b.rad);
            if (b.hero) {
                winrt::com_ptr<ID2D1SolidColorBrush> bg;
                D2D1_COLOR_F hero_bg = ctx.pal.is_light
                    ? D2D1::ColorF(0.09f, 0.11f, 0.16f, prs ? 0.85f : 0.96f)
                    : D2D1::ColorF(1.0f, 1.0f, 1.0f, prs ? 0.84f : 0.96f);
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(hero_bg, bg.put())) && bg) {
                    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(b.cx, ctrl_cy), draw_r, draw_r), bg.get());
                }
                D2D1_COLOR_F gcol = ctx.pal.is_light ? D2D1::ColorF(1, 1, 1, 0.98f) : D2D1::ColorF(0.08f, 0.09f, 0.12f, 0.96f);
                popover_draw_media_transport_glyph(ctx, b.cx, ctrl_cy, 19.0f, b.glyph_kind, gcol);
            } else {
                if (hov || prs) {
                    winrt::com_ptr<ID2D1SolidColorBrush> hbg;
                    D2D1_COLOR_F hc = ctx.pal.is_light
                        ? D2D1::ColorF(0.06f, 0.09f, 0.16f, prs ? 0.16f : 0.10f)
                        : D2D1::ColorF(1.0f, 1.0f, 1.0f, prs ? 0.20f : 0.12f);
                    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(hc, hbg.put())) && hbg) {
                        ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(b.cx, ctrl_cy), draw_r, draw_r), hbg.get());
                    }
                }
                popover_draw_media_transport_glyph(ctx, b.cx, ctrl_cy, 19.0f, b.glyph_kind, ctx.pal.text);
            }
            RectF hit_r{ b.cx - b.rad, ctrl_cy - b.rad, b.rad * 2.0f, b.rad * 2.0f };
            std::string cmd = b.cmd;
            ctrls.push_back({ b.id, hit_r, false, false, [emit_act, cmd]() {
                emit_act({ "quickSettings", "media_action", cmd, "", 0.0, false, 0, 0 });
            }, nullptr, nullptr });
        }

        if (const auto* aud = popover_find_live(st, "output_audio"); aud && aud->progress >= 0.0f && ctx.pressed_id != "pop_km_vol") {
            st.master_volume = std::clamp(aud->progress, 0.0f, 1.0f);
            st.master_muted = !aud->active && aud->progress <= 0.001f;
        }
        flyout_draw_card(ctx, D2D1::RectF(x0, 124.0f, x1, 200.0f), 12.0f);
        flyout_draw_text(ctx, tr("Volume Media", "Media Volume"), D2D1::RectF(x0 + 12.0f, 134.0f, x1 - 60.0f, 154.0f), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
        flyout_draw_text(ctx, std::to_string(static_cast<int>(std::round((st.master_muted ? 0.0f : st.master_volume) * 100.0f))) + "%", D2D1::RectF(x1 - 56.0f, 134.0f, x1 - 12.0f, 154.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_TRAILING);
        RectF sl_r{ x0 + 12.0f, 162.0f, w - 24.0f, 24.0f };
        flyout_draw_pill_slider(ctx, D2D1::RectF(sl_r.x, sl_r.y, sl_r.x + sl_r.width, sl_r.y + sl_r.height), 12.0f, st.master_muted ? 0.0f : st.master_volume);
        ctrls.push_back({ "pop_km_vol", sl_r, true, false, nullptr, nullptr, [&st, emit_act](float v) {
            st.master_volume = std::clamp(v, 0.0f, 1.0f);
            st.master_muted = (st.master_volume <= 0.005f);
            if (auto it = st.live_snapshots.find("output_audio"); it != st.live_snapshots.end()) {
                it->second.progress = st.master_volume;
                it->second.active = !st.master_muted;
            }
            emit_act({ "volume", "set_master_volume", "", "", st.master_volume, false, 0, 0 });
        } });
        return 0.0f;
    }

    // 34. kutipan_harian
    if (mod_id == "kutipan_harian") {
        D2D1_COLOR_F acc = flyout_rgb(0x8B5CF6);
        static const char* kQuotesId[5] = {
            "Fokus pada langkah kecil yang konsisten setiap hari.",
            "Sederhana bukan berarti kurang, melainkan tepat sasaran.",
            "Kualitas lahir dari perhatian pada detail terkecil.",
            "Mulai dulu dengan rapi, sempurnakan sambil berjalan.",
            "Ketenangan pikiran adalah alat kerja paling tajam.",
        };
        static const char* kQuotesEn[5] = {
            "Focus on small, consistent steps every single day.",
            "Simplicity is not less, it is getting straight to what matters.",
            "Quality comes from caring about the smallest details.",
            "Start clean, then refine as you move forward.",
            "A calm mind is your sharpest tool.",
        };
        const char* const* kQuotes = is_id_ui() ? kQuotesId : kQuotesEn;
        int idx = ((st.quote_index % 5) + 5) % 5;
        const auto* live_q = popover_find_live(st, "kutipan_harian");
        std::string shown_q = (st.quote_index == 0 && live_q && !live_q->primary_text.empty())
            ? live_q->primary_text
            : std::string(kQuotes[idx]);
        popover_draw_header(ctx, tr("Kutipan Harian", "Daily Quote"), "#" + std::to_string(idx + 1), acc);
        flyout_draw_card(ctx, D2D1::RectF(x0, 58.0f, x1, 206.0f), 14.0f);
        flyout_draw_multiline_text(ctx, shown_q, D2D1::RectF(x0 + 16.0f, 80.0f, x1 - 16.0f, 192.0f), 13.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);

        RectF nxt_r{ x0, ctx.height - 46.0f, (w - 8.0f) * 0.60f, 32.0f };
        popover_draw_accent_btn(ctx, nxt_r, tr("Ganti Kutipan", "Next Quote"), acc, ctx.hovered_id == "pop_qt_nxt", ctx.pressed_id == "pop_qt_nxt");
        ctrls.push_back({ "pop_qt_nxt", nxt_r, false, false, [&st, emit_snap, kQuotes]() {
            st.quote_index = (st.quote_index + 1) % 5;
            ModuleSnapshot s = make_default_module_snapshot("kutipan_harian");
            s.primary_text = kQuotes[st.quote_index];
            s.compact_text = "\xE2\x80\x9C";
            emit_snap(s);
        }, nullptr, nullptr });

        RectF cp_r{ nxt_r.x + nxt_r.width + 8.0f, ctx.height - 46.0f, w - nxt_r.width - 8.0f, 32.0f };
        flyout_draw_chip(ctx, D2D1::RectF(cp_r.x, cp_r.y, cp_r.x + cp_r.width, cp_r.y + cp_r.height), 9.0f, ctx.hovered_id == "pop_qt_cp", false);
        flyout_draw_text(ctx, tr("Salin", "Copy"), D2D1::RectF(cp_r.x, cp_r.y, cp_r.x + cp_r.width, cp_r.y + cp_r.height), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_qt_cp", cp_r, false, false, [shown_q]() { popover_copy_to_clipboard(shown_q); }, nullptr, nullptr });
        return 0.0f;
    }

    // 35. suara_ambient
    if (mod_id == "suara_ambient") {
        D2D1_COLOR_F acc = flyout_rgb(0x14B8A6);
        int active_cnt = 0;
        for (const auto& t : st.ambient_tracks) if (t.active) ++active_cnt;
        popover_draw_header(ctx, tr("Suara Ambient", "Ambient Sounds"), std::to_string(active_cnt) + tr(" aktif", " active"), acc);
        float y = 58.0f;
        for (size_t i = 0; i < st.ambient_tracks.size(); ++i) {
            auto& track = st.ambient_tracks[i];
            std::string t_lbl = track.label;
            if (!is_id_ui()) {
                if (track.id == "rain") t_lbl = "Heavy Rain";
                else if (track.id == "cafe") t_lbl = "Coffee Shop";
                else if (track.id == "waves") t_lbl = "Ocean Waves";
                else if (track.id == "forest") t_lbl = "Morning Forest";
            }
            RectF card_r{ x0, y, w, 52.0f };
            flyout_draw_card(ctx, D2D1::RectF(card_r.x, card_r.y, card_r.x + card_r.width, card_r.y + card_r.height), 11.0f);
            flyout_draw_text(ctx, t_lbl, D2D1::RectF(card_r.x + 12.0f, card_r.y + 6.0f, card_r.x + card_r.width - 54.0f, card_r.y + 24.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
            RectF tog_r{ card_r.x + card_r.width - 48.0f, card_r.y + 6.0f, 36.0f, 20.0f };
            flyout_draw_toggle_switch(ctx, D2D1::RectF(tog_r.x, tog_r.y, tog_r.x + tog_r.width, tog_r.y + tog_r.height), track.active);
            RectF sl_r{ card_r.x + 12.0f, card_r.y + 30.0f, card_r.width - 24.0f, 14.0f };
            flyout_draw_pill_slider(ctx, D2D1::RectF(sl_r.x, sl_r.y, sl_r.x + sl_r.width, sl_r.y + sl_r.height), 7.0f, track.active ? track.volume : 0.0f);

            size_t idx = i;
            ctrls.push_back({ "pop_amb_t_" + std::to_string(i), tog_r, false, false, [&st, emit_act, emit_snap, idx]() {
                st.ambient_tracks[idx].active = !st.ambient_tracks[idx].active;
                int cnt = 0;
                for (const auto& a : st.ambient_tracks) if (a.active) ++cnt;
                ModuleSnapshot s = make_default_module_snapshot("suara_ambient");
                s.active = (cnt > 0);
                s.primary_text = cnt > 0 ? (std::to_string(cnt) + tr(" suara", " sounds")) : "Ambient";
                emit_snap(s);
                emit_act({ "module:suara_ambient", "toggle_track", st.ambient_tracks[idx].id, "", st.ambient_tracks[idx].volume, st.ambient_tracks[idx].active, 0, 0 });
            }, nullptr, nullptr });
            ctrls.push_back({ "pop_amb_s_" + std::to_string(i), sl_r, true, false, nullptr, nullptr, [&st, emit_act, emit_snap, idx](float v) {
                st.ambient_tracks[idx].volume = std::clamp(v, 0.0f, 1.0f);
                st.ambient_tracks[idx].active = (v > 0.02f);
                int cnt = 0;
                for (const auto& a : st.ambient_tracks) if (a.active) ++cnt;
                ModuleSnapshot s = make_default_module_snapshot("suara_ambient");
                s.active = (cnt > 0);
                s.primary_text = cnt > 0 ? (std::to_string(cnt) + tr(" suara", " sounds")) : "Ambient";
                emit_snap(s);
                emit_act({ "module:suara_ambient", "set_track_volume", st.ambient_tracks[idx].id, "", st.ambient_tracks[idx].volume, st.ambient_tracks[idx].active, 0, 0 });
            } });
            y += 58.0f;
        }
        return 0.0f;
    }

    // 36. progres_hari
    if (mod_id == "progres_hari") {
        D2D1_COLOR_F acc = flyout_rgb(0xF59E0B);
        SYSTEMTIME now{};
        GetLocalTime(&now);
        float day_r = std::clamp((now.wHour * 60.0f + now.wMinute) / 1440.0f, 0.0f, 1.0f);
        float week_r = std::clamp((static_cast<float>(now.wDayOfWeek) + day_r) / 7.0f, 0.0f, 1.0f);
        static const int kDaysPerMonth[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
        int m_idx = std::clamp(static_cast<int>(now.wMonth) - 1, 0, 11);
        int dim = kDaysPerMonth[m_idx];
        if (m_idx == 1 && ((now.wYear % 4 == 0 && now.wYear % 100 != 0) || (now.wYear % 400 == 0))) dim = 29;
        float month_r = std::clamp((static_cast<float>(now.wDay - 1) + day_r) / static_cast<float>(dim), 0.0f, 1.0f);
        float year_r = std::clamp((static_cast<float>(now.wMonth - 1) * 30.4375f + static_cast<float>(now.wDay)) / 365.25f, 0.0f, 1.0f);
        popover_draw_header(ctx, tr("Progres Waktu", "Day Progress"), std::to_string(static_cast<int>(std::round(day_r * 100.0f))) + tr("% hari", "% day"), acc);

        struct Row { const char* lbl; float r; D2D1_COLOR_F col; };
        const Row rows[4] = {
            { tr("Hari Ini", "Today"), day_r, flyout_rgb(0xF59E0B) },
            { tr("Minggu Ini", "This Week"), week_r, flyout_rgb(0x3B82F6) },
            { tr("Bulan Ini", "This Month"), month_r, flyout_rgb(0x10B981) },
            { tr("Tahun Ini", "This Year"), year_r, flyout_rgb(0x8B5CF6) },
        };
        float y = 58.0f;
        for (int i = 0; i < 4; ++i) {
            flyout_draw_card(ctx, D2D1::RectF(x0, y, x1, y + 48.0f), 11.0f);
            flyout_draw_text(ctx, rows[i].lbl, D2D1::RectF(x0 + 12.0f, y + 6.0f, x1 - 60.0f, y + 24.0f), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
            flyout_draw_text(ctx, std::to_string(static_cast<int>(std::round(rows[i].r * 100.0f))) + "%", D2D1::RectF(x1 - 56.0f, y + 6.0f, x1 - 12.0f, y + 24.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, rows[i].col, DWRITE_TEXT_ALIGNMENT_TRAILING);
            popover_draw_progress_bar(ctx, D2D1::RectF(x0 + 12.0f, y + 30.0f, x1 - 12.0f, y + 38.0f), rows[i].r, rows[i].col);
            y += 56.0f;
        }
        return 0.0f;
    }

    // 37. waktu_sholat — Live prayer times with interactive completion checklist synced with Notch
    if (mod_id == "waktu_sholat") {
        D2D1_COLOR_F acc = flyout_rgb(0x10B981);
        SYSTEMTIME now{};
        GetLocalTime(&now);
        int cur_min = now.wHour * 60 + now.wMinute;
        struct PrayerRow { std::string id; std::string name; int min_of_day; std::string hhmm; bool done; };
        PrayerRow list[5] = {
            { "fajr", tr("Subuh", "Fajr"), 4 * 60 + 25, "04:25", false },
            { "dhuhr", tr("Dzuhur", "Dhuhr"), 11 * 60 + 52, "11:52", false },
            { "asr", tr("Ashar", "Asr"), 15 * 60 + 14, "15:14", false },
            { "maghrib", "Maghrib", 17 * 60 + 58, "17:58", false },
            { "isha", tr("Isya", "Isha"), 19 * 60 + 12, "19:12", false },
        };
        if (const auto* live = popover_find_live(st, "waktu_sholat"); live && live->items.size() >= 5) {
            for (int i = 0; i < 5; ++i) {
                if (!live->items[i].id.empty()) list[i].id = live->items[i].id;
                if (!live->items[i].title.empty()) list[i].name = live->items[i].title;
                list[i].done = live->items[i].done;
                if (!live->items[i].sub.empty()) {
                    list[i].hhmm = live->items[i].sub;
                    int hh = 0, mm = 0;
                    if (sscanf_s(list[i].hhmm.c_str(), "%d:%d", &hh, &mm) == 2) {
                        list[i].min_of_day = hh * 60 + mm;
                    }
                }
            }
        }
        int next_idx = 0;
        for (int i = 0; i < 5; ++i) {
            if (list[i].min_of_day > cur_min) { next_idx = i; break; }
        }
        popover_draw_header(ctx, tr("Waktu Sholat", "Prayer Times"), list[next_idx].name, acc);
        float y = 58.0f;
        for (int i = 0; i < 5; ++i) {
            bool is_next = (i == next_idx);
            RectF rr{ x0, y, w, 42.0f };
            std::string cid = "pop_pr_" + std::to_string(i);
            bool hov = (ctx.hovered_id == cid);
            if (is_next) flyout_draw_tile_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 10.0f, true, hov);
            else flyout_draw_tile_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 10.0f, false, hov);
            flyout_draw_radio(ctx, rr.x + 17.0f, rr.y + 21.0f, list[i].done);
            D2D1_COLOR_F name_col = is_next ? ctx.pal.accent_text : (list[i].done ? ctx.pal.text_muted : ctx.pal.text);
            flyout_draw_text(ctx, list[i].name, D2D1::RectF(rr.x + 34.0f, rr.y, rr.x + 152.0f, rr.y + rr.height), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, name_col);
            flyout_draw_text(ctx, list[i].hhmm, D2D1::RectF(rr.x + 152.0f, rr.y, rr.x + rr.width - 14.0f, rr.y + rr.height), 12.5f, DWRITE_FONT_WEIGHT_BOLD, is_next ? ctx.pal.accent_text : acc, DWRITE_TEXT_ALIGNMENT_TRAILING);
            bool next_done = !list[i].done;
            std::string pid = list[i].id;
            ctrls.push_back({ cid, rr, false, false, [&st, emit_act, i, pid, next_done]() {
                if (auto it = st.live_snapshots.find("waktu_sholat"); it != st.live_snapshots.end() && i < static_cast<int>(it->second.items.size())) {
                    it->second.items[static_cast<size_t>(i)].done = next_done;
                }
                emit_act({ "module:waktu_sholat", "toggle_prayer", pid, "", static_cast<double>(i), next_done, 0, 0 });
            }, nullptr, nullptr });
            y += 48.0f;
        }
        return 0.0f;
    }

    // 38. kualitas_udara — iOS Weather Air Quality multi-color spectrum bar + PM2.5/PM10 dual cards
    if (mod_id == "kualitas_udara") {
        const auto* live = popover_find_live(st, "kualitas_udara");
        int aqi_num = 42;
        if (live && !live->compact_text.empty()) {
            try { aqi_num = std::clamp(std::stoi(live->compact_text), 0, 500); } catch (...) {}
        }
        D2D1_COLOR_F acc = (aqi_num <= 50) ? flyout_rgb(0x22C55E) : ((aqi_num <= 100) ? flyout_rgb(0xF59E0B) : flyout_rgb(0xEF4444));
        std::string aqi_lbl = (live && !live->secondary_text.empty())
            ? live->secondary_text
            : (aqi_num <= 50 ? tr("Baik - Udara bersih & aman", "Good - Clean & fresh air") : (aqi_num <= 100 ? tr("Sedang - Udara cukup bersih", "Moderate - Acceptable air") : tr("Tidak Sehat - Kurangi aktivitas luar", "Unhealthy - Limit outdoor activity")));
        float aqi_ratio = (live && live->progress >= 0.0f) ? std::clamp(live->progress, 0.02f, 1.0f) : std::clamp(static_cast<float>(aqi_num) / 200.0f, 0.04f, 1.0f);
        popover_draw_header(ctx, tr("Kualitas Udara", "Air Quality"), "AQI " + std::to_string(aqi_num), acc);

        D2D1_RECT_F hero = D2D1::RectF(x0, 54.0f, x1, 166.0f);
        flyout_draw_card(ctx, hero, 15.0f);
        flyout_draw_text(ctx, std::to_string(aqi_num), D2D1::RectF(x0, 62.0f, x1, 108.0f), 38.0f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, aqi_lbl, D2D1::RectF(x0 + 12.0f, 108.0f, x1 - 12.0f, 128.0f), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);

        // iOS Weather 5-stop AQI spectrum bar + white marker dot
        D2D1_RECT_F sbar = D2D1::RectF(x0 + 18.0f, 140.0f, x1 - 18.0f, 148.0f);
        D2D1_GRADIENT_STOP stops[5] = {
            { 0.00f, flyout_rgb(0x22C55E) },
            { 0.25f, flyout_rgb(0xEAB308) },
            { 0.50f, flyout_rgb(0xF97316) },
            { 0.75f, flyout_rgb(0xEF4444) },
            { 1.00f, flyout_rgb(0xA855F7) }
        };
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
        if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 5, gsc.put())) && gsc
            && SUCCEEDED(ctx.dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(sbar.left, 0), D2D1::Point2F(sbar.right, 0)),
                gsc.get(), gbr.put())) && gbr) {
            ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(sbar, 4.0f, 4.0f), gbr.get());
        }
        float dot_x = sbar.left + (sbar.right - sbar.left) * aqi_ratio;
        winrt::com_ptr<ID2D1SolidColorBrush> dsh, dw;
        ctx.dc->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 0.35f), dsh.put());
        ctx.dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 0.98f), dw.put());
        if (dsh) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dot_x, 144.0f), 6.5f, 6.5f), dsh.get());
        if (dw) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dot_x, 144.0f), 5.0f, 5.0f), dw.get());

        // Dual PM2.5 / PM10 cards
        const float cw = (w - 8.0f) * 0.5f;
        D2D1_RECT_F c1 = D2D1::RectF(x0, 176.0f, x0 + cw, 244.0f);
        D2D1_RECT_F c2 = D2D1::RectF(x0 + cw + 8.0f, 176.0f, x1, 244.0f);
        flyout_draw_card(ctx, c1, 12.0f);
        flyout_draw_card(ctx, c2, 12.0f);
        std::string pm25_str, pm10_str;
        if (live && live->items.size() >= 2 && !live->items[0].sub.empty() && !live->items[1].sub.empty()) {
            pm25_str = live->items[0].sub + " \xC2\xB5g/m\xC2\xB3";
            pm10_str = live->items[1].sub + " \xC2\xB5g/m\xC2\xB3";
        } else {
            char pm25[32]{}, pm10[32]{};
            std::snprintf(pm25, sizeof(pm25), "%.1f \xC2\xB5g/m\xC2\xB3", aqi_num * 0.24f);
            std::snprintf(pm10, sizeof(pm10), "%.1f \xC2\xB5g/m\xC2\xB3", aqi_num * 0.44f);
            pm25_str = pm25;
            pm10_str = pm10;
        }
        flyout_draw_text(ctx, tr("Partikel PM2.5", "PM2.5 Particles"), D2D1::RectF(c1.left + 10.0f, c1.top + 10.0f, c1.right - 10.0f, c1.top + 26.0f), 10.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, pm25_str, D2D1::RectF(c1.left + 8.0f, c1.top + 30.0f, c1.right - 8.0f, c1.bottom - 10.0f), 15.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, tr("Partikel PM10", "PM10 Particles"), D2D1::RectF(c2.left + 10.0f, c2.top + 10.0f, c2.right - 10.0f, c2.top + 26.0f), 10.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, pm10_str, D2D1::RectF(c2.left + 8.0f, c2.top + 30.0f, c2.right - 8.0f, c2.bottom - 10.0f), 15.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        return 0.0f;
    }

    // 39. check_in_mood
    if (mod_id == "check_in_mood") {
        D2D1_COLOR_F acc = flyout_rgb(0xF59E0B);
        static const char* kMoodsId[5] = { "Sangat Baik", "Baik", "Biasa Saja", "Agak Lelah", "Stres" };
        static const char* kMoodsEn[5] = { "Great", "Good", "Okay", "Tired", "Stressed" };
        const char* const* kMoods = is_id_ui() ? kMoodsId : kMoodsEn;
        static const uint32_t kCols[5] = { 0x22C55E, 0x3B82F6, 0xF59E0B, 0xF97316, 0xEF4444 };
        popover_draw_header(ctx, tr("Check-in Mood", "Mood Check-in"), kMoods[std::clamp(st.mood_index, 0, 4)], flyout_rgb(kCols[std::clamp(st.mood_index, 0, 4)]));
        float y = 58.0f;
        for (int i = 0; i < 5; ++i) {
            RectF rr{ x0, y, w, 40.0f };
            std::string cid = "pop_mood_" + std::to_string(i);
            bool sel = (st.mood_index == i);
            flyout_draw_tile_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 10.0f, sel, ctx.hovered_id == cid);
            flyout_draw_text(ctx, kMoods[i], D2D1::RectF(rr.x + 14.0f, rr.y, rr.x + rr.width - 14.0f, rr.y + rr.height), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, sel ? ctx.pal.accent_text : ctx.pal.text);
            ctrls.push_back({ cid, rr, false, false, [&st, emit_snap, emit_act, i, kMoods]() {
                st.mood_index = i;
                SYSTEMTIME lt{};
                GetLocalTime(&lt);
                char dbuf[16]{};
                std::snprintf(dbuf, sizeof(dbuf), "%04u-%02u-%02u", lt.wYear, lt.wMonth, lt.wDay);
                st.mood_date = dbuf;
                ModuleSnapshot s = make_default_module_snapshot("check_in_mood");
                s.primary_text = kMoods[i];
                s.compact_text = kMoods[i];
                s.active_index = i;
                emit_snap(s);
                emit_act({ "module:check_in_mood", "set_mood", std::to_string(i), kMoods[i], static_cast<double>(i), false, 0, 0 });
            }, nullptr, nullptr });
            y += 46.0f;
        }
        return 0.0f;
    }

    // 40. istirahat_mata
    if (mod_id == "istirahat_mata") {
        D2D1_COLOR_F acc = st.eye_on_break ? flyout_rgb(0x22C55E) : flyout_rgb(0x0EA5E9);
        popover_draw_header(ctx, tr("Istirahat Mata", "Eye Rest"), st.eye_on_break ? tr("Lihat Jauh!", "Look Away!") : tr("Aturan 20-20", "20-20-20 Rule"), acc);
        flyout_draw_card(ctx, D2D1::RectF(x0, 58.0f, x1, 178.0f), 14.0f);
        flyout_draw_text(ctx, popover_format_mmss(st.eye_seconds_left), D2D1::RectF(x0, 72.0f, x1, 124.0f), 38.0f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, st.eye_on_break ? tr("Tatap objek 6 meter selama 20 detik", "Look 20 ft away for 20 seconds") : tr("Sesi kerja layar menuju jeda mata", "Screen session until next eye break"), D2D1::RectF(x0 + 12.0f, 128.0f, x1 - 12.0f, 150.0f), 11.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        float tot = st.eye_on_break ? 20.0f : 1200.0f;
        popover_draw_progress_bar(ctx, D2D1::RectF(x0 + 18.0f, 156.0f, x1 - 18.0f, 164.0f), 1.0f - static_cast<float>(st.eye_seconds_left) / tot, acc);

        RectF go_r{ x0, 194.0f, (w - 8.0f) * 0.55f, 34.0f };
        popover_draw_accent_btn(ctx, go_r, st.eye_running ? tr("Jeda", "Pause") : tr("Lanjutkan", "Resume"), acc, ctx.hovered_id == "pop_eye_go", ctx.pressed_id == "pop_eye_go");
        ctrls.push_back({ "pop_eye_go", go_r, false, false, [&st, emit_snap]() {
            st.eye_running = !st.eye_running;
            float tot_s = st.eye_on_break ? 20.0f : 1200.0f;
            ModuleSnapshot s = make_default_module_snapshot("istirahat_mata");
            s.primary_text = std::to_string(std::max(1, (st.eye_seconds_left + 59) / 60)) + tr("m lagi", "m left");
            s.compact_text = std::to_string(std::max(1, (st.eye_seconds_left + 59) / 60)) + "m";
            s.progress = std::clamp(static_cast<float>(st.eye_seconds_left) / tot_s, 0.04f, 1.0f);
            s.active = st.eye_running;
            emit_snap(s);
        }, nullptr, nullptr });

        RectF brk_r{ go_r.x + go_r.width + 8.0f, 194.0f, w - go_r.width - 8.0f, 34.0f };
        flyout_draw_chip(ctx, D2D1::RectF(brk_r.x, brk_r.y, brk_r.x + brk_r.width, brk_r.y + brk_r.height), 9.0f, ctx.hovered_id == "pop_eye_brk", false);
        flyout_draw_text(ctx, st.eye_on_break ? "Reset 20m" : tr("Jeda 20 dtk", "20s Break"), D2D1::RectF(brk_r.x, brk_r.y, brk_r.x + brk_r.width, brk_r.y + brk_r.height), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_eye_brk", brk_r, false, false, [&st, emit_snap]() {
            st.eye_on_break = !st.eye_on_break;
            st.eye_seconds_left = st.eye_on_break ? 20 : (20 * 60);
            st.eye_running = true;
            ModuleSnapshot s = make_default_module_snapshot("istirahat_mata");
            s.primary_text = st.eye_on_break ? tr("20 dtk jeda", "20s break") : tr("20m lagi", "20m left");
            s.compact_text = st.eye_on_break ? "20s" : "20m";
            s.progress = 1.0f;
            s.active = true;
            emit_snap(s);
        }, nullptr, nullptr });
        return 0.0f;
    }

    // 41. kuota_ai (Claude, Antigravity, Codex selector buttons + quota cards + 1-click StatusLine hook)
    if (mod_id == "kuota_ai") {
        D2D1_COLOR_F acc = flyout_rgb(0x38BDF8);
        popover_draw_header(ctx, tr("Kuota AI", "AI Quota"), st.ai_quota_summary, acc);

        auto format_tok = [](uint64_t tok) -> std::string {
            char buf[32]{};
            if (tok >= 1000000ULL) std::snprintf(buf, sizeof(buf), "%.1fM tok", static_cast<double>(tok) / 1000000.0);
            else if (tok >= 1000ULL) std::snprintf(buf, sizeof(buf), "%lluK tok", static_cast<unsigned long long>(tok / 1000ULL));
            else std::snprintf(buf, sizeof(buf), "%llu tok", static_cast<unsigned long long>(tok));
            return std::string(buf);
        };

        auto emit_ai_bar_snap = [&st, emit_snap, format_tok]() {
            ModuleSnapshot s = make_default_module_snapshot("kuota_ai");
            s.items.clear();
            s.bars.clear();
            s.has_items = true;
            int mask = 0;
            float sum_pct = 0.0f;
            int live_cnt = 0;
            bool any_alert = false;
            for (size_t idx = 0; idx < st.ai_quota_providers.size(); ++idx) {
                const auto& pr = st.ai_quota_providers[idx];
                if (!pr.enabled_in_bar) continue;
                mask |= (1 << static_cast<int>(idx));
                float pct = (pr.primary_remaining_pct >= 0.0f) ? pr.primary_remaining_pct : pr.secondary_remaining_pct;
                float ratio = 0.0f;
                std::string title = "--";
                bool is_low = false;
                if (pct >= 0.0f) {
                    ratio = std::clamp(pct / 100.0f, 0.02f, 1.0f);
                    title = std::to_string(static_cast<int>(std::round(pct))) + "%";
                    is_low = (pct < 20.0f);
                    if (pct <= 15.0f) any_alert = true;
                    sum_pct += pct;
                    ++live_cnt;
                } else if (pr.tokens_today > 0) {
                    ratio = 0.55f;
                    title = format_tok(pr.tokens_today);
                }
                char rbuf[16]{};
                std::snprintf(rbuf, sizeof(rbuf), "%.3f", ratio);
                s.bars.push_back(ratio);
                s.items.push_back({ pr.id, title, rbuf, is_low });
            }
            s.active_index = mask;
            s.total_count = static_cast<int>(s.items.size());
            s.alert = any_alert;
            if (live_cnt > 0) {
                float avg = sum_pct / static_cast<float>(live_cnt);
                s.progress = std::clamp(avg / 100.0f, 0.02f, 1.0f);
                s.compact_text = std::to_string(static_cast<int>(std::round(avg))) + "%";
                s.primary_text = "AI " + s.compact_text;
            } else {
                s.progress = 0.0f;
                s.compact_text = (s.items.size() == 1 && !st.ai_quota_providers.empty()) ? "AI" : "AI";
            }
            emit_snap(s);
        };

        // Top selector bar: pick which AI providers appear on the Taskbar pill
        flyout_draw_text(
            ctx,
            tr("Tampilkan di Taskbar", "Show on Taskbar"),
            D2D1::RectF(x0, 50.0f, x1 - 78.0f, 68.0f),
            10.0f,
            DWRITE_FONT_WEIGHT_SEMI_BOLD,
            ctx.pal.text_muted
        );
        RectF ref_r{ x1 - 72.0f, 48.0f, 72.0f, 21.0f };
        flyout_draw_chip(ctx, D2D1::RectF(ref_r.x, ref_r.y, ref_r.x + ref_r.width, ref_r.y + ref_r.height), 7.0f, ctx.hovered_id == "pop_aiq_ref", false);
        flyout_draw_text(ctx, tr("Segarkan", "Refresh"), D2D1::RectF(ref_r.x, ref_r.y, ref_r.x + ref_r.width, ref_r.y + ref_r.height), 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_aiq_ref", ref_r, false, false, [emit_act]() {
            emit_act({ "module:kuota_ai", "refresh", "", "", 0.0, false, 0, 0 });
        }, nullptr, nullptr });

        const float sel_y = 72.0f;
        const float sel_h = 28.0f;
        const float sel_gap = 6.0f;
        const size_t p_cnt = std::max<size_t>(1, st.ai_quota_providers.size());
        const float sel_w = (w - sel_gap * static_cast<float>(p_cnt - 1)) / static_cast<float>(p_cnt);

        for (size_t i = 0; i < st.ai_quota_providers.size(); ++i) {
            const auto& p = st.ai_quota_providers[i];
            D2D1_COLOR_F pcol = flyout_rgb(p.id == "claude" ? 0xD97757 : (p.id == "codex" ? 0x10B981 : 0x38BDF8));
            RectF sr{ x0 + static_cast<float>(i) * (sel_w + sel_gap), sel_y, sel_w, sel_h };
            std::string cid = "pop_aiq_vis_" + p.id;
            bool hov = (ctx.hovered_id == cid);
            flyout_draw_tile_bg(ctx, D2D1::RectF(sr.x, sr.y, sr.x + sr.width, sr.y + sr.height), 9.0f, p.enabled_in_bar, hov);

            // Official AI brand PNG logo left of provider name inside toggle button
            const float lsz = 13.0f;
            const float lcy = sr.y + sr.height * 0.5f;
            D2D1_RECT_F lr = D2D1::RectF(sr.x + 7.0f, lcy - lsz * 0.5f, sr.x + 7.0f + lsz, lcy + lsz * 0.5f);
            if (!draw_ai_brand_logo(ctx.dc, p.id, lr, !ctx.pal.is_light, p.enabled_in_bar ? 1.0f : 0.42f)) {
                winrt::com_ptr<ID2D1SolidColorBrush> db;
                D2D1_COLOR_F dc = p.enabled_in_bar ? pcol : D2D1::ColorF(pcol.r, pcol.g, pcol.b, 0.35f);
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(dc, db.put())) && db) {
                    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(sr.x + 12.0f, lcy), 3.5f, 3.5f), db.get());
                }
            }
            flyout_draw_text(
                ctx,
                p.name,
                D2D1::RectF(sr.x + 23.0f, sr.y, sr.x + sr.width - 4.0f, sr.y + sr.height),
                10.0f,
                DWRITE_FONT_WEIGHT_SEMI_BOLD,
                p.enabled_in_bar ? ctx.pal.accent_text : ctx.pal.text_muted,
                DWRITE_TEXT_ALIGNMENT_LEADING
            );

            std::string pid = p.id;
            ctrls.push_back({ cid, sr, false, false, [&st, emit_act, emit_ai_bar_snap, i, pid]() {
                if (i >= st.ai_quota_providers.size()) return;
                int enabled_cnt = 0;
                for (const auto& item : st.ai_quota_providers) {
                    if (item.enabled_in_bar) ++enabled_cnt;
                }
                bool cur = st.ai_quota_providers[i].enabled_in_bar;
                if (cur && enabled_cnt <= 1) return; // Always keep at least 1 active
                bool next_val = !cur;
                st.ai_quota_providers[i].enabled_in_bar = next_val;
                emit_ai_bar_snap();
                emit_act({ "module:kuota_ai", "toggle_provider", pid, "", 0.0, next_val, 0, 0 });
            }, nullptr, nullptr });
        }

        float y = 108.0f;
        const float card_h = 118.0f;
        for (size_t i = 0; i < st.ai_quota_providers.size(); ++i) {
            const auto& p = st.ai_quota_providers[i];
            D2D1_COLOR_F pcol = flyout_rgb(p.id == "claude" ? 0xD97757 : (p.id == "codex" ? 0x34D399 : 0x38BDF8));
            bool low_5h = (p.primary_remaining_pct >= 0.0f && p.primary_remaining_pct < 20.0f);
            bool low_wk = (p.secondary_remaining_pct >= 0.0f && p.secondary_remaining_pct < 20.0f);
            D2D1_COLOR_F bar_5h_col = low_5h ? flyout_rgb(0xF43F5E) : pcol;
            D2D1_COLOR_F bar_wk_col = low_wk
                ? flyout_rgb(0xF43F5E)
                : D2D1::ColorF(pcol.r, pcol.g, pcol.b, 0.78f);

            D2D1_RECT_F cr = D2D1::RectF(x0, y, x1, y + card_h);
            flyout_draw_card(ctx, cr, 12.0f);

            // Header row: Official AI brand PNG logo + Provider name & model
            const float c_lsz = 15.0f;
            D2D1_RECT_F clr = D2D1::RectF(x0 + 12.0f, y + 8.5f, x0 + 12.0f + c_lsz, y + 8.5f + c_lsz);
            if (!draw_ai_brand_logo(ctx.dc, p.id, clr, !ctx.pal.is_light, p.enabled_in_bar ? 1.0f : 0.45f)) {
                winrt::com_ptr<ID2D1SolidColorBrush> dot_br;
                D2D1_COLOR_F dot_c = p.enabled_in_bar ? pcol : D2D1::ColorF(pcol.r, pcol.g, pcol.b, 0.35f);
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(dot_c, dot_br.put())) && dot_br) {
                    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x0 + 18.0f, y + 16.0f), 4.0f, 4.0f), dot_br.get());
                }
            }

            std::string title_line = p.name;
            if (!p.model_name.empty()) {
                title_line += " · " + p.model_name;
            }
            flyout_draw_text(
                ctx,
                title_line,
                D2D1::RectF(x0 + 32.0f, y + 6.0f, x1 - 12.0f, y + 25.0f),
                11.5f,
                DWRITE_FONT_WEIGHT_SEMI_BOLD,
                p.enabled_in_bar ? ctx.pal.text : ctx.pal.text_muted
            );

            // Row 1: 5-Hour Limit (label + reset countdown on left, % on right, progress bar below)
            std::string lbl_5h = p.primary_label.empty() ? tr("5 Jam", "5h Window") : p.primary_label;
            if (!p.primary_reset_text.empty()) {
                lbl_5h += " · " + p.primary_reset_text;
            }
            std::string pct_5h = (p.primary_remaining_pct >= 0.0f)
                ? (std::to_string(static_cast<int>(std::round(p.primary_remaining_pct))) + "%")
                : "--";
            float ratio_5h = (p.primary_remaining_pct >= 0.0f)
                ? std::clamp(p.primary_remaining_pct / 100.0f, 0.02f, 1.0f)
                : 0.0f;

            flyout_draw_text(ctx, lbl_5h, D2D1::RectF(x0 + 12.0f, y + 27.0f, x1 - 56.0f, y + 41.0f), 9.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
            flyout_draw_text(ctx, pct_5h, D2D1::RectF(x1 - 54.0f, y + 26.0f, x1 - 12.0f, y + 41.0f), 10.5f, DWRITE_FONT_WEIGHT_BOLD, (p.primary_remaining_pct >= 0.0f) ? bar_5h_col : ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_TRAILING);
            popover_draw_progress_bar(ctx, D2D1::RectF(x0 + 12.0f, y + 43.0f, x1 - 12.0f, y + 48.5f), ratio_5h, bar_5h_col);

            // Row 2: Weekly Limit (label + reset countdown on left, % on right, progress bar below)
            std::string lbl_wk = p.secondary_label.empty() ? tr("Mingguan", "Weekly") : p.secondary_label;
            if (!p.secondary_reset_text.empty()) {
                lbl_wk += " · " + p.secondary_reset_text;
            }
            std::string pct_wk = (p.secondary_remaining_pct >= 0.0f)
                ? (std::to_string(static_cast<int>(std::round(p.secondary_remaining_pct))) + "%")
                : "--";
            float ratio_wk = (p.secondary_remaining_pct >= 0.0f)
                ? std::clamp(p.secondary_remaining_pct / 100.0f, 0.02f, 1.0f)
                : 0.0f;

            flyout_draw_text(ctx, lbl_wk, D2D1::RectF(x0 + 12.0f, y + 54.0f, x1 - 56.0f, y + 68.0f), 9.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
            flyout_draw_text(ctx, pct_wk, D2D1::RectF(x1 - 54.0f, y + 53.0f, x1 - 12.0f, y + 68.0f), 10.5f, DWRITE_FONT_WEIGHT_BOLD, (p.secondary_remaining_pct >= 0.0f) ? bar_wk_col : ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_TRAILING);
            popover_draw_progress_bar(ctx, D2D1::RectF(x0 + 12.0f, y + 70.0f, x1 - 12.0f, y + 75.5f), ratio_wk, bar_wk_col);

            // Bottom row: token stats / status detail on left + 1-click Hook toggle button on right
            std::string bottom_left;
            if (p.tokens_today > 0) {
                bottom_left = std::string(tr("Hari ini: ", "Today: ")) + format_tok(p.tokens_today);
                if (p.context_used_pct >= 0.0f) {
                    bottom_left += " · Ctx " + std::to_string(static_cast<int>(std::round(p.context_used_pct))) + "%";
                }
            } else if (p.context_used_pct >= 0.0f) {
                bottom_left = "Context " + std::to_string(static_cast<int>(std::round(p.context_used_pct))) + "%";
            } else if (!p.detail_text.empty() && p.primary_remaining_pct < 0.0f && p.secondary_remaining_pct < 0.0f) {
                bottom_left = p.detail_text;
            } else {
                bottom_left = (p.source == "statusline")
                    ? tr("Sumber: StatusLine", "Source: StatusLine")
                    : (p.source == "session_log" ? tr("Sumber: Log sesi", "Source: Session log") : tr("Menunggu data live", "Waiting for live data"));
            }
            flyout_draw_text(ctx, bottom_left, D2D1::RectF(x0 + 12.0f, y + 86.0f, x1 - 102.0f, y + 108.0f), 9.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);

            RectF hk_r{ x1 - 96.0f, y + 86.0f, 84.0f, 22.0f };
            if (p.hook_supported) {
                std::string cid = "pop_aiq_hk_" + p.id;
                bool hov = (ctx.hovered_id == cid);
                flyout_draw_chip(ctx, D2D1::RectF(hk_r.x, hk_r.y, hk_r.x + hk_r.width, hk_r.y + hk_r.height), 7.0f, hov, p.hook_installed);
                flyout_draw_text(
                    ctx,
                    p.hook_installed ? tr("Hook Aktif", "Hook Active") : tr("Pasang Hook", "Enable Hook"),
                    D2D1::RectF(hk_r.x, hk_r.y, hk_r.x + hk_r.width, hk_r.y + hk_r.height),
                    9.5f,
                    DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    p.hook_installed ? ctx.pal.accent_text : ctx.pal.text,
                    DWRITE_TEXT_ALIGNMENT_CENTER
                );
                std::string pid = p.id;
                bool next_flag = !p.hook_installed;
                ctrls.push_back({ cid, hk_r, false, false, [&st, emit_act, i, pid, next_flag]() {
                    if (i < st.ai_quota_providers.size()) {
                        st.ai_quota_providers[i].hook_installed = next_flag;
                    }
                    emit_act({ "module:kuota_ai", "toggle_hook", pid, "", 0.0, next_flag, 0, 0 });
                }, nullptr, nullptr });
            } else {
                flyout_draw_chip(ctx, D2D1::RectF(hk_r.x, hk_r.y, hk_r.x + hk_r.width, hk_r.y + hk_r.height), 7.0f, false, false);
                flyout_draw_text(ctx, tr("Auto Log", "Auto Log"), D2D1::RectF(hk_r.x, hk_r.y, hk_r.x + hk_r.width, hk_r.y + hk_r.height), 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
            }

            y += card_h + 8.0f;
        }
        return 0.0f;
    }

    return 0.0f;
}

} // namespace gili
