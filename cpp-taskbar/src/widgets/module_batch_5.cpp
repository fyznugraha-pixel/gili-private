#include "widgets/module_batch_5.h"
#include "widgets/module_visuals_media.h"
#include "render/icon_cache.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace gili {

bool try_draw_module_batch_5(
    ModuleDrawCtx& ctx,
    const std::string& id,
    const ModuleSnapshot& snap
) {
    const D2D1_RECT_F& r = ctx.card_rect;
    const float cx = r.left + ctx.w * 0.5f;
    const float cy = r.top + ctx.h * 0.5f;
    const float pad_x = ctx.is_dense ? 8.0f : 11.0f;

    // 33. Kontrol media (compact prev+20px circle+next; pill 18px prev + 24px white play/pause + 18px next + bottom progress)
    if (id == "kontrol_media") {
        const float pct = (snap.progress >= 0.0f) ? (snap.progress * 100.0f) : 60.0f;
        D2D1_COLOR_F pfg = ctx.is_follow_light ? mod_rgb(0x0f172a, 0.75f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.75f);
        draw_ios_bottom_progress(ctx, pct, pfg, ctx.track_col);

        if (!ctx.is_pill) {
            D2D1_COLOR_F side_c = ctx.is_follow_light ? mod_rgb(0x0f172a, 0.55f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.55f);
            const float skip_off = ctx.is_dense ? 10.5f : 14.5f;
            const float skip_sz = ctx.is_dense ? 5.6f : 7.5f;
            const float c_rad = ctx.is_dense ? 7.5f : 10.0f;
            draw_ios_skip_glyph(ctx, cx - skip_off, cy - 1.0f, skip_sz, false, side_c);
            draw_ios_skip_glyph(ctx, cx + skip_off, cy - 1.0f, skip_sz, true, side_c);

            winrt::com_ptr<ID2D1SolidColorBrush> cbg, cbd;
            ctx.dc->CreateSolidColorBrush(ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.14f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.25f), cbg.put());
            ctx.dc->CreateSolidColorBrush(ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.24f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.35f), cbd.put());
            if (cbg) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy - 1.0f), c_rad, c_rad), cbg.get());
            if (cbd) ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy - 1.0f), c_rad - 0.5f, c_rad - 0.5f), cbd.get(), 1.0f);
            draw_ios_play_pause_glyph(ctx, cx + (snap.active ? 0.0f : 0.5f), cy - 1.0f, ctx.is_dense ? 6.8f : 8.8f, snap.active, ctx.ink_col);
        } else {
            winrt::com_ptr<ID2D1SolidColorBrush> sbg, pbg;
            ctx.dc->CreateSolidColorBrush(ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.10f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f), sbg.put());
            ctx.dc->CreateSolidColorBrush(ctx.is_follow_light ? mod_rgb(0x18181b) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.92f), pbg.put());
            const float x_prev = cx - 26.0f;
            const float x_next = cx + 26.0f;
            if (sbg) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x_prev, cy - 1.0f), 9.0f, 9.0f), sbg.get());
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x_next, cy - 1.0f), 9.0f, 9.0f), sbg.get());
            }
            if (pbg) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy - 1.0f), 12.0f, 12.0f), pbg.get());
            }
            D2D1_COLOR_F side_c = ctx.is_follow_light ? mod_rgb(0x0f172a, 0.85f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.86f);
            draw_ios_skip_glyph(ctx, x_prev, cy - 1.0f, 9.5f, false, side_c);
            draw_ios_skip_glyph(ctx, x_next, cy - 1.0f, 9.5f, true, side_c);
            draw_ios_play_pause_glyph(ctx, cx + (snap.active ? 0.0f : 0.7f), cy - 1.0f, 9.5f, snap.active, ctx.is_follow_light ? mod_rgb(0xffffff) : mod_rgb(0x171717));
        }
        return true;
    }

    // 34. Kutipan harian (oversized serif opening quote + italic Georgia quote)
    if (id == "kutipan_harian") {
        if (!ctx.is_pill) {
            D2D1_COLOR_F qc = ctx.is_follow_light ? mod_rgb(0xb45309, 0.85f) : mod_rgb(0xfef3c7, 0.85f);
            mod_draw_text(ctx, "\xE2\x80\x9C", D2D1::RectF(r.left, r.top + 5.0f, r.right, r.bottom + 2.0f), 25.0f, DWRITE_FONT_WEIGHT_REGULAR, qc, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
        } else {
            D2D1_COLOR_F wm = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.12f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.15f);
            mod_draw_text(ctx, "\xE2\x80\x9C", D2D1::RectF(r.left + 4.0f, r.top - 5.0f, r.left + 32.0f, r.bottom), 32.0f, DWRITE_FONT_WEIGHT_REGULAR, wm, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            D2D1_COLOR_F tc = ctx.is_follow_light ? ctx.ink_col : mod_rgb(0xfffbeb);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x + 4.0f, r.top + 2.0f, r.right - pad_x, r.bottom - 2.0f), 11.0f, DWRITE_FONT_WEIGHT_REGULAR, tc, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        }
        return true;
    }

    // 35. Suara ambient (125deg rain streaks + circular rain icon + symmetric waveform)
    if (id == "suara_ambient") {
        draw_ios_diagonal_stripes(ctx, 125.0f, 8.0f, 1.0f, mod_rgb(0xbae6fd, ctx.is_follow_light ? 0.14f : 0.10f));
        D2D1_COLOR_F ic = ctx.is_follow_light ? mod_rgb(0x0369a1) : mod_rgb(0xbae6fd);
        if (!ctx.is_pill) {
            draw_ios_cloud_rain(ctx, cx, r.top + (ctx.is_dense ? 9.0f : 13.0f), ctx.is_dense ? 10.5f : 13.0f, ic);
            draw_ios_symmetric_waveform(ctx, cx - 12.5f, r.bottom - (ctx.is_dense ? 7.0f : 10.5f), snap.active, true);
        } else {
            const float c_sz = ctx.is_dense ? 18.0f : 22.0f;
            const float ccx = r.left + pad_x + c_sz * 0.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> cbr;
            D2D1_COLOR_F cc = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.10f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.15f);
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(cc, cbr.put())) && cbr) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ccx, cy), c_sz * 0.5f, c_sz * 0.5f), cbr.get());
            }
            draw_ios_cloud_rain(ctx, ccx, cy, ctx.is_dense ? 10.5f : 12.0f, ctx.is_follow_light ? ic : mod_rgb(0xe0f2fe));

            const float wf_w = 54.0f;
            const float wx = r.right - pad_x - wf_w;
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(ccx + c_sz * 0.5f + 6.0f, r.top + (ctx.is_dense ? 1.5f : 4.0f), r.right - pad_x, ctx.is_dense ? (r.top + 12.5f) : (cy - 1.0f)), ctx.is_dense ? 9.0f : 10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_TRAILING);
            draw_ios_symmetric_waveform(ctx, wx, r.bottom - (ctx.is_dense ? 8.0f : 11.5f), snap.active, false);
        }
        return true;
    }

    // 36. Progres hari (compact amber ring; pill sky->amber gradient bar + #fde047 sun bead)
    if (id == "progres_hari") {
        const float pct = (std::isfinite(snap.progress) && snap.progress >= 0.0f) ? mod_safe_clamp(snap.progress * 100.0f, 4.0f, 100.0f, 64.0f) : 64.0f;
        if (!ctx.is_pill) {
            draw_ios_progress_ring(ctx, cx, cy, ctx.is_dense ? 24.0f : 27.0f, 2.4f, pct, mod_rgb(0xfbbf24), ctx.track_col);
            mod_draw_text(ctx, snap.compact_text, r, 8.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            const float lx = r.left + pad_x;
            const float rx = r.right - pad_x;
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(lx, r.top + (ctx.is_dense ? 1.5f : 4.5f), cx - 1.0f, cy + 2.0f), ctx.is_dense ? 10.5f : 11.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_LEADING);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(cx + 1.0f, r.top + (ctx.is_dense ? 2.0f : 5.5f), rx, cy + 2.0f), 9.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.is_follow_light ? ctx.sub_col : mod_rgb(0xfef3c7, 0.85f), DWRITE_TEXT_ALIGNMENT_TRAILING);

            const float by = r.bottom - (ctx.is_dense ? 7.5f : 10.5f);
            const float bh = 3.5f;
            const float bw = std::max(20.0f, rx - lx);
            const float fw = bw * (pct / 100.0f);
            winrt::com_ptr<ID2D1SolidColorBrush> tr, sun_br;
            ctx.dc->CreateSolidColorBrush(ctx.track_col, tr.put());
            ctx.dc->CreateSolidColorBrush(mod_rgb(0xfde047), sun_br.put());
            if (tr) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(lx, by, rx, by + bh), 1.75f, 1.75f), tr.get());

            D2D1_GRADIENT_STOP stops[2] = { { 0.0f, mod_rgb(0x93c5fd) }, { 1.0f, mod_rgb(0xfbbf24) } };
            winrt::com_ptr<ID2D1GradientStopCollection> gsc;
            if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
                winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
                if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(lx, 0), D2D1::Point2F(lx + fw, 0)), gsc.get(), gbr.put())) && gbr) {
                    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(lx, by, lx + fw, by + bh), 1.75f, 1.75f), gbr.get());
                }
            }
            if (sun_br) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx + fw, by + bh * 0.5f), 3.25f, 3.25f), sun_br.get());
                if (ctx.is_follow_light) {
                    winrt::com_ptr<ID2D1SolidColorBrush> ring_br;
                    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(mod_rgb(0xd97706, 0.85f), ring_br.put())) && ring_br) {
                        ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(lx + fw, by + bh * 0.5f), 3.25f, 3.25f), ring_br.get(), 0.9f);
                    }
                }
            }
        }
        return true;
    }

    // 37. Waktu sholat (teal horizon curve + filled moon + time + countdown pill)
    if (id == "waktu_sholat") {
        draw_ios_horizon_curve(ctx, ctx.is_follow_light ? mod_rgb(0x0d9488) : mod_rgb(0x5eead4));
        D2D1_COLOR_F mc = ctx.is_follow_light ? mod_rgb(0x047857) : mod_rgb(0xa7f3d0);
        if (!ctx.is_pill) {
            draw_ios_moon_filled(ctx, cx, cy - (ctx.is_dense ? 5.0f : 5.5f), ctx.is_dense ? 10.0f : 12.0f, mc);
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, cy + (ctx.is_dense ? 1.5f : 2.5f), r.right - 2.0f, r.bottom - 1.5f), ctx.is_dense ? 7.5f : 8.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            draw_ios_moon_filled(ctx, r.left + pad_x + 6.0f, cy, 12.0f, mc);
            const std::string sub = snap.secondary_text;
            float bw = std::clamp(static_cast<float>(sub.size()) * 5.2f + 12.0f, 30.0f, 52.0f);
            D2D1_RECT_F br = D2D1::RectF(r.right - pad_x - bw, cy - 8.5f, r.right - pad_x, cy + 8.5f);
            winrt::com_ptr<ID2D1SolidColorBrush> bf;
            D2D1_COLOR_F bg_c = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.10f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f);
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bg_c, bf.put())) && bf) {
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(br, 8.5f, 8.5f), bf.get());
            }
            mod_draw_text(ctx, sub, br, 9.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.is_follow_light ? ctx.ink_col : mod_rgb(0xd1fae5), DWRITE_TEXT_ALIGNMENT_CENTER);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x + 17.0f, r.top + 2.0f, br.left - 6.0f, r.bottom - 2.0f), 11.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
        }
        return true;
    }

    // 38. Kualitas udara (bold AQI + 5-stop rainbow IosAqiSpectrumBar w/ glowing dot)
    if (id == "kualitas_udara") {
        float aqi = 42.0f;
        if (!snap.compact_text.empty()) {
            int parsed = std::atoi(snap.compact_text.c_str());
            if (parsed > 0) aqi = static_cast<float>(parsed);
        }
        if (!ctx.is_pill) {
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, r.top + (ctx.is_dense ? 2.5f : 6.0f), r.right - 2.0f, cy + (ctx.is_dense ? 1.0f : 3.0f)), ctx.is_dense ? 9.5f : 10.0f, DWRITE_FONT_WEIGHT_EXTRA_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
            draw_ios_aqi_spectrum_bar(ctx, D2D1::RectF(r.left + 6.0f, r.bottom - (ctx.is_dense ? 9.0f : 12.5f), r.right - 6.0f, r.bottom - (ctx.is_dense ? 5.0f : 8.0f)), aqi);
        } else {
            const float lx = r.left + pad_x;
            const float rx = r.right - pad_x;
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(lx, r.top + (ctx.is_dense ? 2.0f : 5.0f), rx, cy + (ctx.is_dense ? 1.0f : 2.0f)), ctx.is_dense ? 10.0f : 11.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
            draw_ios_aqi_spectrum_bar(ctx, D2D1::RectF(lx, r.bottom - (ctx.is_dense ? 9.0f : 12.0f), rx, r.bottom - (ctx.is_dense ? 5.0f : 7.5f)), aqi);
        }
        return true;
    }

    // 39. Check-in mood (pastel card + concentric radial aura rings + #2e1f3a Smile & label)
    if (id == "check_in_mood") {
        const bool is_light = ctx.is_light_card;
        if (!ctx.is_follow_taskbar) {
            draw_ios_radial_glow(ctx, r.right - 4.0f, cy, 28.0f, mod_rgb(0xffffff, 0.55f));
            winrt::com_ptr<ID2D1SolidColorBrush> r1, r2;
            ctx.dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.25f), r1.put());
            ctx.dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.20f), r2.put());
            if (r1) ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(r.right - 22.0f, cy), 24.0f, 24.0f), r1.get(), 1.0f);
            if (r2) ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(r.right - 22.0f, cy), 16.0f, 16.0f), r2.get(), 1.0f);
        }
        D2D1_COLOR_F fg = is_light ? mod_rgb(0x2e1f3a) : mod_rgb(0xffffff);
        if (!ctx.is_pill) {
            draw_ios_smile(ctx, cx, cy, 17.0f, fg);
        } else {
            draw_ios_smile(ctx, r.left + pad_x + 7.5f, cy, 15.0f, fg);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x + 21.0f, r.top + 2.0f, r.right - pad_x, r.bottom - 2.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, fg);
        }
        return true;
    }

    // 40. Istirahat mata (sage card + eye icon + crisp white progress ring)
    if (id == "istirahat_mata") {
        const float pct = (snap.progress >= 0.0f) ? (snap.progress * 100.0f) : 72.0f;
        D2D1_COLOR_F ring_c = ctx.is_follow_light ? mod_rgb(0x0f172a) : mod_rgb(0xffffff);
        if (!ctx.is_pill) {
            draw_ios_progress_ring(ctx, cx, cy, ctx.is_dense ? 24.0f : 27.0f, 2.4f, pct, ring_c, ctx.track_col);
            draw_ios_eye(ctx, cx, cy, 11.5f, ctx.ink_col);
        } else {
            const float ring_sz = ctx.is_dense ? 18.0f : 21.0f;
            const float rcx = r.right - pad_x - ring_sz * 0.5f;
            draw_ios_eye(ctx, r.left + pad_x + 7.0f, cy, 14.0f, ctx.ink_col);
            draw_ios_progress_ring(ctx, rcx, cy, ring_sz, 2.2f, pct, ring_c, ctx.track_col);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x + 19.0f, r.top + 2.0f, rcx - ring_sz * 0.5f - 7.0f, r.bottom - 2.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
        }
        return true;
    }

    // 41. Kuota AI (Official PNG logo left + horizontal progress bar right, 1-column stacked 1..3 rows)
    if (id == "kuota_ai") {
        auto bar_rgb = [](const std::string& pid) -> uint32_t {
            if (pid == "claude") return 0xd97757;
            if (pid == "codex") return 0x34d399;
            return 0x38bdf8;
        };
        const bool is_dark_bg = !ctx.is_follow_light;

        auto draw_logo_or_fallback = [&](const std::string& pid, float lcx, float lcy, float sz) {
            const float rad = sz * 0.5f;
            D2D1_RECT_F lr = D2D1::RectF(lcx - rad, lcy - rad, lcx + rad, lcy + rad);
            if (draw_ai_brand_logo(ctx.dc, pid, lr, is_dark_bg)) {
                return;
            }
            winrt::com_ptr<ID2D1SolidColorBrush> fb;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(mod_rgb(bar_rgb(pid), 0.92f), fb.put())) && fb) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lcx, lcy), rad, rad), fb.get());
            }
        };

        std::vector<ModuleItemEntry> slots;
        if (snap.has_items && !snap.items.empty()) {
            for (size_t i = 0; i < snap.items.size() && i < 3; ++i) {
                slots.push_back(snap.items[i]);
            }
        } else {
            static const char* kIds[3] = { "claude", "antigravity", "codex" };
            static const float kDefs[3] = { 0.78f, 0.92f, 0.82f };
            for (int i = 0; i < 3; ++i) {
                float rval = (static_cast<size_t>(i) < snap.bars.size() && std::isfinite(snap.bars[static_cast<size_t>(i)]))
                    ? std::clamp(snap.bars[static_cast<size_t>(i)], 0.0f, 1.0f)
                    : kDefs[i];
                char pbuf[16]{};
                std::snprintf(pbuf, sizeof(pbuf), "%d%%", static_cast<int>(std::round(rval * 100.0f)));
                char rbuf[16]{};
                std::snprintf(rbuf, sizeof(rbuf), "%.3f", rval);
                slots.push_back({ kIds[i], pbuf, rbuf, rval < 0.20f });
            }
        }

        if (!ctx.is_pill) {
            if (slots.size() == 1) {
                const auto& it = slots[0];
                float ratio = std::clamp(static_cast<float>(std::atof(it.sub.c_str())), 0.0f, 1.0f);
                D2D1_COLOR_F rc = it.done ? mod_rgb(0xf43f5e) : mod_rgb(bar_rgb(it.id));
                draw_ios_progress_ring(ctx, cx, cy, ctx.is_dense ? 24.0f : 28.0f, 2.5f, std::max(6.0f, ratio * 100.0f), rc, ctx.track_col);
                draw_logo_or_fallback(it.id, cx, cy, ctx.is_dense ? 13.0f : 15.0f);
            } else {
                const float pct = (std::isfinite(snap.progress) && snap.progress >= 0.0f)
                    ? mod_safe_clamp(snap.progress * 100.0f, 0.0f, 100.0f, 84.0f)
                    : 84.0f;
                const D2D1_COLOR_F ring_col = snap.alert || pct < 20.0f
                    ? mod_rgb(0xf43f5e)
                    : (pct < 45.0f ? mod_rgb(0xf59e0b) : (ctx.is_follow_light ? mod_rgb(0x0284c7) : mod_rgb(0x38bdf8)));
                draw_ios_progress_ring(ctx, cx, cy, ctx.is_dense ? 24.0f : 27.0f, 2.5f, std::max(6.0f, pct), ring_col, ctx.track_col);
                std::string lbl = snap.compact_text.empty() ? "AI" : snap.compact_text;
                mod_draw_text(ctx, lbl, r, ctx.is_dense ? 7.5f : 8.2f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        } else {
            const int n = static_cast<int>(slots.size());
            const float pad_inner = ctx.is_dense ? 6.5f : 8.0f;
            const float pad_y = (n == 1) ? 4.0f : (n == 2 ? (ctx.is_dense ? 3.5f : 5.0f) : (ctx.is_dense ? 2.0f : 3.0f));
            const float inner_h = std::max(16.0f, (r.bottom - r.top) - pad_y * 2.0f);
            const float row_h = inner_h / static_cast<float>(n);

            const float logo_sz = (n == 1)
                ? (ctx.is_dense ? 14.5f : 17.0f)
                : (n == 2 ? (ctx.is_dense ? 10.5f : 12.5f) : (ctx.is_dense ? 8.5f : 10.0f));
            const float bar_h = (n == 1)
                ? (ctx.is_dense ? 4.8f : 5.5f)
                : (n == 2 ? (ctx.is_dense ? 3.5f : 4.2f) : (ctx.is_dense ? 2.6f : 3.2f));
            const float font_sz = (n == 1)
                ? (ctx.is_dense ? 9.5f : 10.5f)
                : (n == 2 ? (ctx.is_dense ? 8.0f : 8.8f) : (ctx.is_dense ? 7.0f : 7.6f));
            const float pct_w = (n == 1) ? 26.0f : 23.0f;

            const float lx = r.left + pad_inner;
            const float rx = r.right - pad_inner;
            const float bx0 = lx + logo_sz + (ctx.is_dense ? 4.5f : 5.5f);
            const float bx1 = std::max(bx0 + 18.0f, rx - pct_w - 3.0f);
            const float bw = bx1 - bx0;

            winrt::com_ptr<ID2D1SolidColorBrush> tr_br;
            ctx.dc->CreateSolidColorBrush(ctx.track_col, tr_br.put());

            for (int i = 0; i < n; ++i) {
                const auto& it = slots[static_cast<size_t>(i)];
                const float ry0 = r.top + pad_y + static_cast<float>(i) * row_h;
                const float rcy = ry0 + row_h * 0.5f;

                // Left: authentic AI brand PNG logo
                draw_logo_or_fallback(it.id, lx + logo_sz * 0.5f, rcy, logo_sz);

                // Middle-right: horizontal progress bar right next to the logo
                const float by0 = rcy - bar_h * 0.5f;
                const float by1 = by0 + bar_h;
                if (tr_br) {
                    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx0, by0, bx1, by1), bar_h * 0.5f, bar_h * 0.5f), tr_br.get());
                }
                float ratio = std::clamp(static_cast<float>(std::atof(it.sub.c_str())), 0.0f, 1.0f);
                if (ratio > 0.005f) {
                    D2D1_COLOR_F fc = it.done ? mod_rgb(0xf43f5e) : mod_rgb(bar_rgb(it.id));
                    winrt::com_ptr<ID2D1SolidColorBrush> fg_br;
                    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(fc, fg_br.put())) && fg_br) {
                        float fw = std::max(bar_h, bw * ratio);
                        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx0, by0, bx0 + fw, by1), bar_h * 0.5f, bar_h * 0.5f), fg_br.get());
                    }
                }

                // Far right: compact percentage label
                mod_draw_text(
                    ctx,
                    it.title.empty() ? "--" : it.title,
                    D2D1::RectF(bx1 + 2.0f, ry0, rx, ry0 + row_h),
                    font_sz,
                    DWRITE_FONT_WEIGHT_BOLD,
                    ctx.ink_col,
                    DWRITE_TEXT_ALIGNMENT_TRAILING
                );
            }
        }
        return true;
    }

    return false;
}

} // namespace gili
