#include "widgets/module_batch_4.h"
#include "widgets/module_visuals_media.h"
#include "core/i18n.h"
#include "render/icon_cache.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace gili {

bool try_draw_module_batch_4(
    ModuleDrawCtx& ctx,
    const std::string& id,
    const ModuleSnapshot& snap,
    const AudioSpectrumState& spectrum
) {
    const D2D1_RECT_F& r = ctx.card_rect;
    const float cx = r.left + ctx.w * 0.5f;
    const float cy = r.top + ctx.h * 0.5f;
    const float pad_x = ctx.is_dense ? 8.0f : 11.0f;

    // 25. Privasi kamera & mic (metallic shield + Cam/Mic status pills)
    if (id == "privasi_kamera_mic") {
        const bool has_mask = (snap.active_index > 0);
        const bool cam_on = has_mask ? ((snap.active_index & 1) != 0) : snap.alert;
        const bool mic_on = has_mask ? ((snap.active_index & 2) != 0) : false;
        D2D1_COLOR_F cam_dot = cam_on ? mod_rgb(0xef4444) : mod_rgb(0x4ade80);
        D2D1_COLOR_F mic_dot = mic_on ? mod_rgb(0xf59e0b) : mod_rgb(0x4ade80);
        if (!ctx.is_pill) {
            draw_ios_privacy_shield(ctx, cx, cy - (ctx.is_dense ? 3.5f : 4.0f), ctx.is_dense ? 13.5f : 17.0f);
            winrt::com_ptr<ID2D1SolidColorBrush> c_br, m_br;
            ctx.dc->CreateSolidColorBrush(cam_dot, c_br.put());
            ctx.dc->CreateSolidColorBrush(mic_dot, m_br.put());
            float dot_r = ctx.is_dense ? 2.0f : 2.5f;
            float dot_y = r.bottom - (ctx.is_dense ? 5.5f : 8.0f);
            if (c_br) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx - 4.0f, dot_y), dot_r, dot_r), c_br.get());
            if (m_br) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx + 4.0f, dot_y), dot_r, dot_r), m_br.get());
        } else {
            auto draw_chip = [&](float x, float chip_w, const std::string& lbl, uint32_t bg_hex, uint32_t bd_hex, uint32_t txt_hex, D2D1_COLOR_F dot_c) {
                float ch_h = ctx.is_dense ? 8.0f : 9.0f;
                D2D1_RECT_F cr = D2D1::RectF(x, cy - ch_h, x + chip_w, cy + ch_h);
                D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(cr, ch_h, ch_h);
                winrt::com_ptr<ID2D1SolidColorBrush> bg, bd, dt;
                ctx.dc->CreateSolidColorBrush(mod_rgb(bg_hex, 0.22f), bg.put());
                ctx.dc->CreateSolidColorBrush(mod_rgb(bd_hex, 0.42f), bd.put());
                ctx.dc->CreateSolidColorBrush(dot_c, dt.put());
                if (bg) ctx.dc->FillRoundedRectangle(rr, bg.get());
                if (bd) ctx.dc->DrawRoundedRectangle(rr, bd.get(), 1.0f);
                if (dt) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + 7.5f, cy), 2.3f, 2.3f), dt.get());
                mod_draw_text(ctx, lbl, D2D1::RectF(x + 12.0f, cr.top, cr.right - 3.0f, cr.bottom), 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.is_follow_light ? ctx.ink_col : mod_rgb(txt_hex));
            };
            const std::string t1 = snap.primary_text.empty() ? "Cam" : snap.primary_text;
            const std::string t2 = snap.secondary_text.empty() ? "Mic" : snap.secondary_text;
            const float shield_sz = ctx.is_dense ? 13.0f : 15.0f;
            const float avail_w = std::max(56.0f, ctx.w - pad_x * 2.0f - shield_sz - 10.0f);
            const float w1 = std::min(42.0f, avail_w * 0.51f);
            const float w2 = std::min(40.0f, avail_w - w1 - 4.0f);
            draw_chip(r.left + pad_x, w1, t1, 0x10b981, 0x34d399, 0xa7f3d0, cam_dot);
            draw_chip(r.left + pad_x + w1 + 4.0f, w2, t2, 0xf59e0b, 0xfbbf24, 0xfde68a, mic_dot);
            draw_ios_privacy_shield(ctx, r.right - pad_x - shield_sz * 0.5f, cy, shield_sz);
        }
        return true;
    }

    // 26. Mixer suara (live 5-bar vertical fader indicator: bar 0 = master, bars 1..4 = active apps)
    if (id == "mixer_suara") {
        std::vector<VerticalSliderLevel> levels = {
            { 72.0f, 0x38bdf8, false },
            { 84.0f, 0x4ade80, false },
            { 68.0f, 0xfb7185, false },
            { 66.0f, 0xc084fc, false },
            { 78.0f, 0xfbbf24, false },
        };
        if (!snap.bars.empty()) {
            for (size_t i = 0; i < levels.size(); ++i) {
                if (i < snap.bars.size()) {
                    levels[i].pct = mod_safe_clamp(snap.bars[i] * 100.0f, 0.0f, 100.0f, levels[i].pct);
                    levels[i].muted = (levels[i].pct <= 0.5f);
                } else {
                    levels[i].pct = 0.0f;
                    levels[i].muted = true;
                }
            }
        }
        if (!ctx.is_pill) {
            const float sw = 4.0f * 3.2f + 3.0f * 3.0f;
            draw_ios_vertical_sliders(ctx, cx - sw * 0.5f, cy, levels, true);
        } else {
            const float sw = 5.0f * 3.2f + 4.0f * 3.0f;
            draw_ios_vertical_sliders(ctx, r.left + pad_x, cy, levels, false);
            const float tx0 = r.left + pad_x + sw + 9.0f;
            const float tx1 = r.right - pad_x;
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(tx0, r.top + 5.0f, tx1, cy + 1.0f), 11.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(tx0, cy + 0.5f, tx1, r.bottom - 4.0f), 9.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.sub_col);
        }
        return true;
    }

    // 27. Baterai perangkat (never show fake dummy rings when 0 Bluetooth devices are connected!)
    if (id == "baterai_perangkat") {
        const bool has_devices = !snap.bars.empty();
        if (!ctx.is_pill) {
            const float pct = has_devices ? (snap.bars[0] * 100.0f) : 0.0f;
            draw_ios_progress_ring(ctx, cx, cy, ctx.is_dense ? 24.0f : 28.0f, 2.4f, pct, has_devices ? mod_rgb(0x34d399) : ctx.track_col, ctx.track_col);
            draw_ios_headphones(ctx, cx, cy - 3.5f, 8.5f, has_devices ? (ctx.is_follow_light ? mod_rgb(0x059669) : mod_rgb(0xa7f3d0)) : ctx.sub_col);
            mod_draw_text(ctx, has_devices ? snap.compact_text : "--", D2D1::RectF(cx - 12.0f, cy + 0.5f, cx + 12.0f, cy + 11.5f), 7.0f, DWRITE_FONT_WEIGHT_BOLD, has_devices ? ctx.ink_col : ctx.sub_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else if (!has_devices) {
            // Honest disconnected state (zero fake 78%/92%/64% dummy rings)
            const float icon_cx = r.left + pad_x + 11.0f;
            draw_ios_progress_ring(ctx, icon_cx, cy, ctx.is_dense ? 19.0f : 22.0f, 2.0f, 0.0f, ctx.track_col, ctx.track_col);
            draw_ios_headphones(ctx, icon_cx, cy, ctx.is_dense ? 8.0f : 9.5f, ctx.sub_col);
            const float tx0 = icon_cx + 15.0f;
            const float tx1 = r.right - pad_x;
            mod_draw_text(ctx, "Bluetooth", D2D1::RectF(tx0, r.top + (ctx.is_dense ? 2.0f : 4.5f), tx1, cy + 1.0f), 10.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
            mod_draw_text(ctx, tr("0 perangkat", "0 devices"), D2D1::RectF(tx0, cy + 0.5f, tx1, r.bottom - (ctx.is_dense ? 2.0f : 3.5f)), 8.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.sub_col);
        } else {
            static constexpr uint32_t kCols[3] = { 0x34d399, 0x38bdf8, 0x4ade80 };
            const int cnt = static_cast<int>(std::min<size_t>(3, snap.bars.size()));
            const float step = (ctx.w - pad_x * 2.0f) / static_cast<float>(std::max(1, cnt));
            const float ring_sz = ctx.is_dense ? 14.5f : 20.0f;
            const float ring_cy = r.top + (ctx.is_dense ? 9.5f : 14.0f);
            const float hp_sz = ctx.is_dense ? 6.5f : 9.0f;
            const float txt_top = r.top + (ctx.is_dense ? 17.0f : 24.5f);
            for (int i = 0; i < cnt; ++i) {
                float pct = mod_safe_clamp(snap.bars[static_cast<size_t>(i)] * 100.0f, 0.0f, 100.0f, 80.0f);
                float dcx = r.left + pad_x + step * (static_cast<float>(i) + 0.5f);
                draw_ios_progress_ring(ctx, dcx, ring_cy, ring_sz, ctx.is_dense ? 1.8f : 2.1f, pct, mod_rgb(kCols[i]), ctx.track_col);
                draw_ios_headphones(ctx, dcx, ring_cy, hp_sz, ctx.ink_col);
                char buf[8]{};
                std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(std::round(pct)));
                mod_draw_text(ctx, buf, D2D1::RectF(dcx - 18.0f, txt_top, dcx + 18.0f, r.bottom - 0.5f), ctx.is_dense ? 7.5f : 8.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        }
        return true;
    }

    // 28. Hotspot & VPN (concentric radar circle + emerald pill badge + region)
    if (id == "hotspot_vpn") {
        winrt::com_ptr<ID2D1SolidColorBrush> rad_br;
        D2D1_COLOR_F rad_c = ctx.is_follow_light ? mod_rgb(0x0d9488, 0.22f) : mod_rgb(0x5eead4, 0.22f);
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(rad_c, rad_br.put())) && rad_br) {
            ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(r.right + 4.0f, cy), 24.0f, 24.0f), rad_br.get(), 1.0f);
        }
        if (!ctx.is_pill) {
            draw_ios_shield_check(ctx, cx, cy - (ctx.is_dense ? 5.5f : 5.0f), ctx.is_dense ? 12.0f : 14.0f, ctx.is_follow_light ? mod_rgb(0x059669) : mod_rgb(0x6ee7b7));
            winrt::com_ptr<ID2D1SolidColorBrush> bg;
            ctx.dc->CreateSolidColorBrush(mod_rgb(0x34d399), bg.put());
            float btop = std::min(cy + 2.0f, r.bottom - 12.5f);
            D2D1_RECT_F br = D2D1::RectF(cx - 12.5f, btop, cx + 12.5f, std::min(btop + 10.5f, r.bottom - 1.5f));
            if (bg) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(br, 5.0f, 5.0f), bg.get());
            mod_draw_text(ctx, snap.compact_text, br, 7.0f, DWRITE_FONT_WEIGHT_BOLD, mod_rgb(0x052e16), DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            const float bw = 38.0f;
            D2D1_RECT_F br = D2D1::RectF(r.left + pad_x, cy - 9.0f, r.left + pad_x + bw, cy + 9.0f);
            D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(br, 9.0f, 9.0f);
            winrt::com_ptr<ID2D1SolidColorBrush> bg, bd;
            ctx.dc->CreateSolidColorBrush(mod_rgb(0x34d399, snap.active ? 0.25f : 0.12f), bg.put());
            ctx.dc->CreateSolidColorBrush(mod_rgb(0x6ee7b7, snap.active ? 0.45f : 0.22f), bd.put());
            if (bg) ctx.dc->FillRoundedRectangle(rr, bg.get());
            if (bd) ctx.dc->DrawRoundedRectangle(rr, bd.get(), 1.0f);
            mod_draw_text(ctx, snap.primary_text, br, 9.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.is_follow_light ? mod_rgb(0x059669) : mod_rgb(0xa7f3d0), DWRITE_TEXT_ALIGNMENT_CENTER);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(br.right + 7.0f, r.top + 2.0f, r.right - pad_x, r.bottom - 2.0f), 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.ink_col);
        }
        return true;
    }

    // 29. Sedang diputar (full-height edge-to-edge album cover + glossy Play/Pause + white progress bar)
    if (id == "sedang_diputar") {
        const float pct = (snap.progress >= 0.0f) ? (snap.progress * 100.0f) : 0.0f;
        ID2D1Bitmap* cover_bmp = nullptr;
        if (ctx.icon_cache && !snap.thumbnail_data_url.empty()) {
            std::string art_key = "mod_art_" + snap.primary_text + "_" + snap.secondary_text;
            cover_bmp = ctx.icon_cache->get_or_decode_icon(ctx.dc, art_key, snap.thumbnail_data_url, "", 0);
        }

        auto fill_cover = [&](const D2D1_RECT_F& cr, float rad) {
            if (cover_bmp) {
                D2D1_SIZE_F bsz = cover_bmp->GetSize();
                D2D1_RECT_F src = D2D1::RectF(0.0f, 0.0f, bsz.width, bsz.height);
                if (bsz.width > 1.0f && bsz.height > 1.0f) {
                    float dst_aspect = (cr.right - cr.left) / std::max(1.0f, cr.bottom - cr.top);
                    float src_aspect = bsz.width / bsz.height;
                    if (src_aspect > dst_aspect) {
                        float cw = bsz.height * dst_aspect;
                        src.left = (bsz.width - cw) * 0.5f;
                        src.right = src.left + cw;
                    } else {
                        float ch = bsz.width / std::max(0.1f, dst_aspect);
                        src.top = (bsz.height - ch) * 0.5f;
                        src.bottom = src.top + ch;
                    }
                }
                if (rad > 0.1f && ctx.factory) {
                    winrt::com_ptr<ID2D1RoundedRectangleGeometry> clip_geo;
                    winrt::com_ptr<ID2D1Layer> layer;
                    if (SUCCEEDED(ctx.factory->CreateRoundedRectangleGeometry(D2D1::RoundedRect(cr, rad, rad), clip_geo.put()))
                        && SUCCEEDED(ctx.dc->CreateLayer(nullptr, layer.put()))) {
                        ctx.dc->PushLayer(D2D1::LayerParameters(cr, clip_geo.get()), layer.get());
                        ctx.dc->DrawBitmap(cover_bmp, cr, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &src);
                        ctx.dc->PopLayer();
                        return;
                    }
                }
                ctx.dc->DrawBitmap(cover_bmp, cr, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &src);
                return;
            }
            D2D1_GRADIENT_STOP stops[2] = { { 0.0f, mod_rgb(0xfb7185) }, { 1.0f, mod_rgb(0x9333ea) } };
            winrt::com_ptr<ID2D1GradientStopCollection> gsc;
            if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
                winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
                if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(cr.left, cr.top), D2D1::Point2F(cr.right, cr.bottom)), gsc.get(), gbr.put())) && gbr) {
                    if (rad > 0.1f) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(cr, rad, rad), gbr.get());
                    else ctx.dc->FillRectangle(cr, gbr.get());
                }
            }
        };

        if (!ctx.is_pill) {
            draw_ios_bottom_progress(ctx, pct, ctx.is_follow_light ? mod_rgb(0x0f172a) : mod_rgb(0xffffff), ctx.track_col);
            const float sz = ctx.is_dense ? 20.0f : 24.0f;
            fill_cover(D2D1::RectF(cx - sz * 0.5f, cy - sz * 0.5f, cx + sz * 0.5f, cy + sz * 0.5f), ctx.is_dense ? 5.0f : 6.0f);
            // Bottom-right white Play/Pause badge
            const float br_rad = ctx.is_dense ? 5.5f : 7.0f;
            float bcx = r.right - (ctx.is_dense ? 8.5f : 11.0f);
            float bcy = r.bottom - (ctx.is_dense ? 8.5f : 11.0f);
            winrt::com_ptr<ID2D1SolidColorBrush> wbr, bdr;
            ctx.dc->CreateSolidColorBrush(mod_rgb(0xffffff), wbr.put());
            ctx.dc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.18f), bdr.put());
            if (wbr) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bcx, bcy), br_rad, br_rad), wbr.get());
            if (bdr) ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(bcx, bcy), br_rad, br_rad), bdr.get(), 1.0f);
            draw_ios_play_pause_glyph(ctx, bcx + (snap.active ? 0.0f : 0.6f), bcy, ctx.is_dense ? 5.6f : 6.8f, snap.active, mod_rgb(0x18181b));
        } else {
            // Full-height square album cover flush against left edge
            const float cov_w = ctx.h;
            fill_cover(D2D1::RectF(r.left, r.top, r.left + cov_w, r.bottom), 0.0f);
            winrt::com_ptr<ID2D1SolidColorBrush> sep;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.14f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.14f), sep.put())) && sep) {
                ctx.dc->DrawLine(D2D1::Point2F(r.left + cov_w, r.top), D2D1::Point2F(r.left + cov_w, r.bottom), sep.get(), 1.0f);
            }

            // Right glossy Play/Pause circle
            const float btn_sz = ctx.is_dense ? 18.0f : 22.0f;
            const float btn_r = btn_sz * 0.5f;
            const float btn_cx = r.right - pad_x - btn_r;
            const float btn_cy = r.top + ctx.h * (ctx.is_dense ? 0.42f : 0.43f);
            D2D1_GRADIENT_STOP bstops[2] = {
                { 0.0f, ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.18f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.28f) },
                { 1.0f, ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.09f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f) },
            };
            winrt::com_ptr<ID2D1GradientStopCollection> bgsc;
            if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(bstops, 2, bgsc.put())) && bgsc) {
                winrt::com_ptr<ID2D1LinearGradientBrush> bbr;
                if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, btn_cy - btn_r), D2D1::Point2F(0, btn_cy + btn_r)), bgsc.get(), bbr.put())) && bbr) {
                    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(btn_cx, btn_cy), btn_r, btn_r), bbr.get());
                }
            }
            winrt::com_ptr<ID2D1SolidColorBrush> bbd;
            D2D1_COLOR_F bbc = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.24f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.28f);
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bbc, bbd.put())) && bbd) {
                ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(btn_cx, btn_cy), btn_r - 0.5f, btn_r - 0.5f), bbd.get(), 1.0f);
            }
            draw_ios_play_pause_glyph(ctx, btn_cx + (snap.active ? 0.0f : 0.7f), btn_cy, ctx.is_dense ? 7.2f : 8.5f, snap.active, ctx.ink_col);

            const float tx0 = r.left + cov_w + 9.0f;
            const float tx1 = btn_cx - btn_r - 4.0f;
            if (ctx.is_dense) {
                mod_draw_text(ctx, snap.primary_text, D2D1::RectF(tx0, r.top + 1.0f, tx1, r.top + 13.5f), 10.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
                mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(tx0, r.top + 13.5f, tx1, r.top + 25.0f), 8.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.sub_col);
            } else {
                mod_draw_text(ctx, snap.primary_text, D2D1::RectF(tx0, r.top + 3.5f, tx1, r.top + 18.0f), 11.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
                mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(tx0, r.top + 16.0f, tx1, r.top + 29.0f), 9.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.sub_col);
            }

            // Bottom rounded progress bar
            const float py = r.bottom - (ctx.is_dense ? 5.0f : 7.0f);
            const float ph = ctx.is_dense ? 2.0f : 2.5f;
            const float pr = r.right - pad_x;
            const float safe_pct = mod_safe_clamp(pct, 0.0f, 100.0f, 62.0f);
            winrt::com_ptr<ID2D1SolidColorBrush> ptr, pfg;
            ctx.dc->CreateSolidColorBrush(ctx.track_col, ptr.put());
            ctx.dc->CreateSolidColorBrush(ctx.ink_col, pfg.put());
            if (ptr) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(tx0, py, pr, py + ph), ph * 0.5f, ph * 0.5f), ptr.get());
            if (pfg) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(tx0, py, tx0 + (pr - tx0) * (safe_pct / 100.0f), py + ph), ph * 0.5f, ph * 0.5f), pfg.get());
        }
        return true;
    }

    // 30. Cuaca (volumetric IosWeatherScene + bold temperature)
    if (id == "cuaca") {
        const int w_kind = std::clamp(snap.active_index, 0, 2);
        if (!ctx.is_pill) {
            const float cw = ctx.is_dense ? 22.0f : 30.0f;
            const float ch = ctx.is_dense ? 17.0f : 23.0f;
            draw_ios_weather_scene(ctx, r.right - cw - 1.0f, r.top + 1.5f, cw, ch, w_kind);
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 4.0f, cy - 1.0f, r.right - 3.0f, r.bottom - 1.5f), ctx.is_dense ? 9.5f : 11.0f, DWRITE_FONT_WEIGHT_EXTRA_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_LEADING);
        } else {
            const float cw = ctx.is_dense ? 30.0f : 40.0f;
            const float ch = ctx.is_dense ? 23.0f : 31.0f;
            draw_ios_weather_scene(ctx, r.right - pad_x - cw + 1.0f, cy - ch * 0.5f, cw, ch, w_kind);
            const float tx0 = r.left + pad_x;
            const float tx1 = r.right - pad_x - cw - 2.0f;
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(tx0, r.top + (ctx.is_dense ? 1.5f : 4.0f), tx1, cy + (ctx.is_dense ? 2.0f : 4.0f)), ctx.is_dense ? 12.0f : 14.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(tx0, cy + (ctx.is_dense ? 0.5f : 1.5f), tx1, r.bottom - (ctx.is_dense ? 1.5f : 3.0f)), ctx.is_dense ? 8.5f : 9.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.is_follow_light ? ctx.sub_col : mod_rgb(0xe0f2fe, 0.95f));
        }
        return true;
    }

    // 31. Jam dunia (split day/night horizon + IosAnalogMiniClock w/ 12 ticks & orange minute hand)
    if (id == "jam_dunia") {
        SYSTEMTIME utc{};
        GetSystemTime(&utc);
        const int utc_off = (snap.active_index > 0) ? (snap.active_index - 12) : 9; // Tokyo (UTC+9) default
        int total_m = ((static_cast<int>(utc.wHour) * 60 + static_cast<int>(utc.wMinute)) + utc_off * 60 + 1440) % 1440;
        int hh = total_m / 60;
        int mm = total_m % 60;
        char live_hhmm[16]{};
        std::snprintf(live_hhmm, sizeof(live_hhmm), "%02d:%02d", hh, mm);
        std::string city_lbl = snap.secondary_text.empty() ? "Tokyo" : snap.secondary_text;

        if (!ctx.is_pill) {
            if (!ctx.is_follow_taskbar) {
                draw_ios_radial_glow(ctx, r.right - 2.0f, r.bottom - 2.0f, 18.0f, mod_rgb(0xfb923c, 0.55f));
            }
            draw_ios_analog_mini_clock(ctx, cx, cy, ctx.is_dense ? 26.0f : 30.0f, hh, mm);
        } else {
            if (!ctx.is_follow_taskbar) {
                // Split sky/night horizon backdrop
                D2D1_GRADIENT_STOP top_s[2] = { { 0.0f, mod_rgb(0x0b132b) }, { 1.0f, mod_rgb(0x1c315e) } };
                D2D1_GRADIENT_STOP bot_s[2] = { { 0.0f, mod_rgb(0x1f2937) }, { 1.0f, mod_rgb(0x111827) } };
                winrt::com_ptr<ID2D1GradientStopCollection> tg, bg;
                if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(top_s, 2, tg.put())) && tg) {
                    winrt::com_ptr<ID2D1LinearGradientBrush> tb;
                    if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, r.top), D2D1::Point2F(0, cy)), tg.get(), tb.put())) && tb) {
                        ctx.dc->FillRectangle(D2D1::RectF(r.left, r.top, r.right, cy), tb.get());
                    }
                }
                if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(bot_s, 2, bg.put())) && bg) {
                    winrt::com_ptr<ID2D1LinearGradientBrush> bb;
                    if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, cy), D2D1::Point2F(0, r.bottom)), bg.get(), bb.put())) && bb) {
                        ctx.dc->FillRectangle(D2D1::RectF(r.left, cy, r.right, r.bottom), bb.get());
                    }
                }
            }
            // Sunset gradient horizon line
            D2D1_GRADIENT_STOP hstops[3] = {
                { 0.0f, mod_rgb(0x94a3b8, ctx.is_follow_taskbar ? 0.35f : 0.65f) },
                { 0.65f, mod_rgb(0xfbbf24, ctx.is_follow_taskbar ? 0.35f : 0.65f) },
                { 1.0f, mod_rgb(0xfb923c, ctx.is_follow_taskbar ? 0.35f : 0.65f) },
            };
            winrt::com_ptr<ID2D1GradientStopCollection> hg;
            if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(hstops, 3, hg.put())) && hg) {
                winrt::com_ptr<ID2D1LinearGradientBrush> hb;
                if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.left, 0), D2D1::Point2F(r.right, 0)), hg.get(), hb.put())) && hb) {
                    ctx.dc->FillRectangle(D2D1::RectF(r.left, cy - 0.5f, r.right, cy + 0.5f), hb.get());
                }
            }

            const float c_sz = ctx.is_dense ? 23.0f : 27.0f;
            const float ccx = r.left + pad_x + c_sz * 0.5f;
            draw_ios_analog_mini_clock(ctx, ccx, cy, c_sz, hh, mm);

            const float tx0 = ccx + c_sz * 0.5f + 9.0f;
            const float tx1 = r.right - pad_x;
            mod_draw_text(ctx, live_hhmm, D2D1::RectF(tx0, r.top + (ctx.is_dense ? 2.0f : 4.5f), tx1, cy + (ctx.is_dense ? 1.5f : 2.5f)), ctx.is_dense ? 11.5f : 13.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
            mod_draw_text(ctx, city_lbl, D2D1::RectF(tx0, cy + (ctx.is_dense ? 0.5f : 1.0f), tx1, r.bottom - (ctx.is_dense ? 2.0f : 3.5f)), ctx.is_dense ? 8.5f : 9.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.is_follow_light ? ctx.sub_col : mod_rgb(0xfef3c7, 0.85f));
        }
        return true;
    }

    // 32. Visualizer (6 bars compact / 13 bars pill pink->violet->cyan gradient sitting flush at bottom)
    if (id == "visualizer") {
        static constexpr uint32_t kPal[9] = {
            0xec4899, 0xf43f5e, 0xe879f9, 0xc084fc, 0xa855f7, 0x818cf8, 0x60a5fa, 0x38bdf8, 0x22d3ee
        };
        static constexpr float kDefH[13] = { 0.36f, 0.64f, 0.82f, 0.50f, 0.90f, 0.68f, 1.0f, 0.72f, 0.86f, 0.59f, 0.45f, 0.62f, 0.40f };
        const int count = ctx.is_pill ? 13 : 6;
        const float bw = (ctx.is_dense && !ctx.is_pill) ? 2.6f : 3.2f;
        const float gap_b = (ctx.is_dense && !ctx.is_pill) ? 2.0f : 3.0f;
        const float total_w = static_cast<float>(count) * bw + static_cast<float>(count - 1) * gap_b;
        float bx = cx - total_w * 0.5f;
        const float base_y = r.bottom - 3.5f;
        const float max_h = std::max(8.0f, ctx.h - 11.0f);

        for (int i = 0; i < count; ++i) {
            float v = kDefH[i % 13];
            if (spectrum.has_live_data) {
                size_t si = std::min<size_t>(15, static_cast<size_t>((i * 16) / count));
                v = spectrum.is_playing ? mod_safe_clamp(spectrum.bands[si], 0.18f, 1.0f, kDefH[i % 13]) : 0.22f;
            }
            float bh = std::max(6.0f, v * max_h);
            float t = static_cast<float>(i) / static_cast<float>(std::max(1, count - 1));
            size_t idx0 = std::min<size_t>(8, static_cast<size_t>(std::floor(t * 8.0f)));
            size_t idx1 = std::min<size_t>(8, static_cast<size_t>(std::ceil(t * 8.0f)));

            D2D1_RECT_F br = D2D1::RectF(bx, base_y - bh, bx + bw, base_y);
            D2D1_GRADIENT_STOP stops[2] = { { 0.0f, mod_rgb(kPal[idx0]) }, { 1.0f, mod_rgb(kPal[idx1]) } };
            winrt::com_ptr<ID2D1GradientStopCollection> gsc;
            if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
                winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
                if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, br.top), D2D1::Point2F(0, br.bottom)), gsc.get(), gbr.put())) && gbr) {
                    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(br, bw * 0.5f, bw * 0.5f), gbr.get());
                }
            }
            bx += bw + gap_b;
        }
        return true;
    }

    return false;
}

} // namespace gili
