#include "widgets/module_batch_3.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace gili {

bool try_draw_module_batch_3(
    ModuleDrawCtx& ctx,
    const std::string& id,
    const ModuleSnapshot& snap
) {
    const D2D1_RECT_F& r = ctx.card_rect;
    const float cx = r.left + ctx.w * 0.5f;
    const float cy = r.top + ctx.h * 0.5f;
    const float pad_x = ctx.is_dense ? 8.0f : 11.0f;

    // 17. Pantau sistem (smooth cubic Bezier emerald sparkline + top-split CPU/RAM)
    if (id == "pantau_sistem") {
        static const std::vector<float> kDefCpu = { 0.22f, 0.28f, 0.25f, 0.36f, 0.31f, 0.44f, 0.38f, 0.34f, 0.41f, 0.35f, 0.33f, 0.34f };
        const auto& vals = (snap.bars.size() >= 2) ? snap.bars : kDefCpu;
        draw_ios_area_sparkline(ctx, vals, ctx.is_follow_light ? mod_rgb(0x059669) : mod_rgb(0x34d399));

        if (!ctx.is_pill) {
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, r.top + 2.0f, r.right - 2.0f, r.bottom - 6.0f), 10.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            D2D1_COLOR_F em_txt = ctx.is_follow_light ? ctx.ink_col : mod_rgb(0xd1fae5);
            D2D1_COLOR_F em_sub = ctx.is_follow_light ? ctx.sub_col : mod_rgb(0xd1fae5, 0.90f);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x, r.top + 3.5f, cx - 1.0f, r.top + 19.5f), 9.2f, DWRITE_FONT_WEIGHT_BOLD, em_txt, DWRITE_TEXT_ALIGNMENT_LEADING);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(cx + 1.0f, r.top + 3.5f, r.right - pad_x, r.top + 19.5f), 9.2f, DWRITE_FONT_WEIGHT_BOLD, em_sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }
        return true;
    }

    // 18. Jaringan (dual-curve cyan download + purple upload Bezier sparkline + top-split)
    if (id == "jaringan") {
        static const std::vector<float> kDefDown = { 0.28f, 0.37f, 0.65f, 0.46f, 0.86f, 0.74f, 0.60f, 0.78f, 0.68f, 0.75f, 0.71f, 0.74f };
        static const std::vector<float> kDefUp = { 0.12f, 0.17f, 0.22f, 0.15f, 0.28f, 0.23f, 0.20f, 0.26f, 0.22f, 0.25f, 0.23f, 0.25f };
        const auto& down_vals = (snap.bars.size() >= 2) ? snap.bars : kDefDown;
        draw_ios_area_sparkline(
            ctx,
            down_vals,
            ctx.is_follow_light ? mod_rgb(0x0284c7) : mod_rgb(0x38bdf8),
            &kDefUp,
            ctx.is_follow_light ? mod_rgb(0x7c3aed, 0.85f) : mod_rgb(0xa78bfa, 0.88f)
        );

        if (!ctx.is_pill) {
            D2D1_COLOR_F sc = ctx.is_follow_light ? ctx.ink_col : mod_rgb(0xe0f2fe);
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, r.top + 2.0f, r.right - 2.0f, r.bottom - 6.0f), 9.5f, DWRITE_FONT_WEIGHT_BOLD, sc, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            D2D1_COLOR_F sc = ctx.is_follow_light ? mod_rgb(0x0284c7) : mod_rgb(0xbae6fd);
            D2D1_COLOR_F subc = ctx.is_follow_light ? ctx.sub_col : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.86f);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x, r.top + 3.5f, cx - 1.0f, r.top + 19.5f), 9.2f, DWRITE_FONT_WEIGHT_BOLD, sc, DWRITE_TEXT_ALIGNMENT_LEADING);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(cx + 1.0f, r.top + 3.5f, r.right - pad_x, r.top + 19.5f), 9.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, subc, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }
        return true;
    }

    // 19. Baterai & daya (full-bleed emerald liquid charge fill + Zap)
    if (id == "baterai_daya") {
        const float pct = (std::isfinite(snap.progress) && snap.progress >= 0.0f) ? mod_safe_clamp(snap.progress, 0.05f, 1.0f, 0.87f) : 0.87f;
        const float fill_alpha_scale = ctx.is_follow_taskbar ? 0.55f : 1.0f;

        if (!ctx.is_pill) {
            // Vertical fill from bottom
            const float fh = ctx.h * pct;
            D2D1_RECT_F fr = D2D1::RectF(r.left, r.bottom - fh, r.right, r.bottom);
            D2D1_GRADIENT_STOP stops[2] = {
                { 0.0f, mod_rgb(0x22c55e, 0.73f * fill_alpha_scale) },
                { 1.0f, mod_rgb(0x10b981, 0.87f * fill_alpha_scale) },
            };
            winrt::com_ptr<ID2D1GradientStopCollection> gsc;
            if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
                winrt::com_ptr<ID2D1LinearGradientBrush> br;
                if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, fr.top), D2D1::Point2F(0, fr.bottom)), gsc.get(), br.put())) && br) {
                    ctx.dc->FillRectangle(fr, br.get());
                }
            }
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, r.top + (ctx.is_dense ? 2.5f : 6.0f), r.right - 2.0f, cy + (ctx.is_dense ? 1.5f : 4.0f)), ctx.is_dense ? 9.5f : 10.5f, DWRITE_FONT_WEIGHT_EXTRA_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
            draw_ios_zap_filled(ctx, cx, r.bottom - (ctx.is_dense ? 7.5f : 10.5f), ctx.is_dense ? 8.0f : 9.5f, ctx.ink_col);
        } else {
            // Horizontal fill from left
            const float fw = ctx.w * pct;
            D2D1_RECT_F fr = D2D1::RectF(r.left, r.top, r.left + fw, r.bottom);
            D2D1_GRADIENT_STOP stops[2] = {
                { 0.0f, mod_rgb(0x22c55e, 0.80f * fill_alpha_scale) },
                { 1.0f, mod_rgb(0x10b981, 0.46f * fill_alpha_scale) },
            };
            winrt::com_ptr<ID2D1GradientStopCollection> gsc;
            if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
                winrt::com_ptr<ID2D1LinearGradientBrush> br;
                if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(fr.left, 0), D2D1::Point2F(fr.right, 0)), gsc.get(), br.put())) && br) {
                    ctx.dc->FillRectangle(fr, br.get());
                }
            }
            const float tx0 = r.left + pad_x;
            const float tx1 = r.right - pad_x - 20.0f;
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(tx0, r.top + (ctx.is_dense ? 1.5f : 4.0f), tx1, cy + (ctx.is_dense ? 1.0f : 2.5f)), ctx.is_dense ? 11.5f : 13.5f, DWRITE_FONT_WEIGHT_EXTRA_BOLD, ctx.ink_col);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(tx0, cy + (ctx.is_dense ? 0.0f : 0.5f), tx1, r.bottom - (ctx.is_dense ? 2.0f : 3.5f)), ctx.is_dense ? 8.5f : 9.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.is_follow_light ? ctx.sub_col : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.90f));
            draw_ios_zap_filled(ctx, r.right - pad_x - 7.5f, cy, 15.0f, ctx.is_follow_light ? mod_rgb(0x059669) : mod_rgb(0x6ee7b7));
        }
        return true;
    }

    // 20. Output audio (light silver card + soundwave arcs + headphones + bottom volume strip)
    if (id == "output_audio") {
        const bool is_light = ctx.is_light_card;
        const float vol_pct = (snap.progress >= 0.0f) ? (snap.progress * 100.0f) : 74.0f;
        D2D1_COLOR_F fg = is_light ? mod_rgb(0x0f172a) : mod_rgb(0xffffff);
        D2D1_COLOR_F tr = is_light ? mod_rgb(0x0f172a, 0.14f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.20f);
        draw_ios_bottom_progress(ctx, vol_pct, fg, tr);

        D2D1_COLOR_F arc_c = is_light ? mod_rgb(0x0f172a, 0.40f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.48f);
        if (!ctx.is_pill) {
            draw_ios_soundwave_arcs(ctx, cx - 9.0f, cy - 1.0f, arc_c, true);
            draw_ios_headphones(ctx, cx, cy - 1.0f, 15.0f, fg);
            draw_ios_soundwave_arcs(ctx, cx + 9.0f, cy - 1.0f, arc_c, false);
        } else {
            const float c_sz = 23.0f;
            const float ccx = r.left + pad_x + c_sz * 0.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> cbr;
            D2D1_COLOR_F cc = is_light ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.60f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.15f);
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(cc, cbr.put())) && cbr) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ccx, cy - 1.0f), c_sz * 0.5f, c_sz * 0.5f), cbr.get());
            }
            draw_ios_headphones(ctx, ccx, cy - 1.0f, 13.0f, fg);
            draw_ios_soundwave_arcs(ctx, r.right - pad_x - 11.0f, cy - 1.0f, arc_c, false);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(ccx + c_sz * 0.5f + 8.0f, r.top + 2.0f, r.right - pad_x - 16.0f, r.bottom - 3.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, fg);
        }
        return true;
    }

    // 21. Desktop virtual (overlapping mini screens + cyan badge / 3 desktop thumbnails)
    if (id == "desktop_virtual") {
        const int total = std::clamp(snap.total_count > 0 ? snap.total_count : 3, 2, 4);
        const int active = std::clamp(snap.active_index, 0, total - 1);

        if (!ctx.is_pill) {
            const float bx = cx - 10.0f;
            const float by = cy - 8.0f;
            winrt::com_ptr<ID2D1SolidColorBrush> b1, bd1, b2, bd2, bdg;
            D2D1_COLOR_F f1 = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.14f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.28f);
            D2D1_COLOR_F s1 = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.34f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.50f);
            D2D1_COLOR_F f2 = ctx.is_follow_light ? mod_rgb(0x0284c7, 0.32f) : mod_rgb(0x7dd3fc, 0.45f);
            D2D1_COLOR_F s2 = ctx.is_follow_light ? mod_rgb(0x0369a1, 0.78f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.82f);
            ctx.dc->CreateSolidColorBrush(f1, b1.put());
            ctx.dc->CreateSolidColorBrush(s1, bd1.put());
            ctx.dc->CreateSolidColorBrush(f2, b2.put());
            ctx.dc->CreateSolidColorBrush(s2, bd2.put());
            ctx.dc->CreateSolidColorBrush(mod_rgb(0x38bdf8), bdg.put());

            D2D1_ROUNDED_RECT r1 = D2D1::RoundedRect(D2D1::RectF(bx, by, bx + 13.0f, by + 10.0f), 3.0f, 3.0f);
            if (b1) ctx.dc->FillRoundedRectangle(r1, b1.get());
            if (bd1) ctx.dc->DrawRoundedRectangle(r1, bd1.get(), 1.0f);

            D2D1_ROUNDED_RECT r2 = D2D1::RoundedRect(D2D1::RectF(bx + 6.0f, by + 5.0f, bx + 20.0f, by + 16.0f), 3.0f, 3.0f);
            if (b2) ctx.dc->FillRoundedRectangle(r2, b2.get());
            if (bd2) ctx.dc->DrawRoundedRectangle(r2, bd2.get(), 1.0f);

            D2D1_RECT_F cr = D2D1::RectF(r.right - 15.0f, r.top + 2.5f, r.right - 2.0f, r.top + 15.5f);
            if (bdg) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F((cr.left + cr.right) * 0.5f, (cr.top + cr.bottom) * 0.5f), 6.5f, 6.5f), bdg.get());
            mod_draw_text(ctx, std::to_string(active + 1), cr, 8.0f, DWRITE_FONT_WEIGHT_EXTRA_BOLD, mod_rgb(0x082f49), DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            const float thumb_h = ctx.is_dense ? 9.5f : 13.0f;
            const float gap_t = 4.0f;
            float total_tw = 0.0f;
            for (int i = 0; i < total; ++i) total_tw += (i == active ? 22.0f : 16.0f) + (i > 0 ? gap_t : 0.0f);
            float tx = cx - total_tw * 0.5f;
            const float ty = r.top + (ctx.is_dense ? 3.5f : 6.5f);

            for (int i = 0; i < total; ++i) {
                float tw = (i == active) ? 22.0f : 16.0f;
                D2D1_RECT_F tr = D2D1::RectF(tx, ty, tx + tw, ty + thumb_h);
                D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(tr, 3.5f, 3.5f);
                D2D1_GRADIENT_STOP stops[2] = {
                    { 0.0f, (i == active) ? mod_rgb(0x38bdf8) : mod_rgb(0x334155, 0.72f) },
                    { 1.0f, (i == active) ? mod_rgb(0x6366f1) : mod_rgb(0x1e293b, 0.72f) },
                };
                winrt::com_ptr<ID2D1GradientStopCollection> gsc;
                if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 2, gsc.put())) && gsc) {
                    winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
                    if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(tr.left, tr.top), D2D1::Point2F(tr.right, tr.bottom)), gsc.get(), gbr.put())) && gbr) {
                        ctx.dc->FillRoundedRectangle(rr, gbr.get());
                    }
                }
                winrt::com_ptr<ID2D1SolidColorBrush> bdr;
                D2D1_COLOR_F bc = (i == active)
                    ? mod_rgb(0xbae6fd)
                    : (ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.30f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.25f));
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bc, bdr.put())) && bdr) {
                    ctx.dc->DrawRoundedRectangle(rr, bdr.get(), 1.0f);
                }
                tx += tw + gap_t;
            }
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + 4.0f, ty + thumb_h + (ctx.is_dense ? 1.0f : 2.0f), r.right - 4.0f, r.bottom - 1.5f), ctx.is_dense ? 8.5f : 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        return true;
    }

    // 22. Mode fokus (violet circular Moon badge + #7c5cff iOS pill toggle)
    if (id == "mode_fokus") {
        if (!ctx.is_pill) {
            winrt::com_ptr<ID2D1SolidColorBrush> cbr;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(mod_rgb(0x6d4aff, snap.active ? 0.42f : 0.22f), cbr.put())) && cbr) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 12.5f, 12.5f), cbr.get());
            }
            draw_ios_moon_filled(ctx, cx, cy, 13.5f, ctx.ink_col);
        } else {
            const float c_sz = 21.0f;
            const float ccx = r.left + pad_x + c_sz * 0.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> cbr;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(mod_rgb(0x6d4aff, snap.active ? 1.0f : 0.45f), cbr.put())) && cbr) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(ccx, cy), c_sz * 0.5f, c_sz * 0.5f), cbr.get());
            }
            draw_ios_moon_filled(ctx, ccx, cy, 11.0f, mod_rgb(0xffffff));

            // Right iOS toggle switch (26x15)
            const float sw_w = 26.0f;
            const float sw_h = 15.0f;
            const float sw_x = r.right - pad_x - sw_w;
            const float sw_y = cy - sw_h * 0.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> pill_br, knob_br;
            ctx.dc->CreateSolidColorBrush(snap.active ? mod_rgb(0x7c5cff) : ctx.track_col, pill_br.put());
            ctx.dc->CreateSolidColorBrush(mod_rgb(0xffffff), knob_br.put());
            if (pill_br) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(sw_x, sw_y, sw_x + sw_w, sw_y + sw_h), sw_h * 0.5f, sw_h * 0.5f), pill_br.get());
            if (knob_br) {
                float kx = snap.active ? (sw_x + sw_w - 7.5f) : (sw_x + 7.5f);
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kx, cy), 5.5f, 5.5f), knob_br.get());
                if (ctx.is_follow_light && !snap.active) {
                    winrt::com_ptr<ID2D1SolidColorBrush> kbd;
                    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.24f), kbd.put())) && kbd) {
                        ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(kx, cy), 5.5f, 5.5f), kbd.get(), 0.9f);
                    }
                }
            }

            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(ccx + c_sz * 0.5f + 8.0f, r.top + 2.0f, sw_x - 8.0f, r.bottom - 2.0f), 12.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
        }
        return true;
    }

    // 23. GPU & suhu (thermal arc gauge in compact + gradient bar in pill)
    if (id == "gpu_suhu") {
        const float pct = (std::isfinite(snap.progress) && snap.progress >= 0.0f) ? mod_safe_clamp(snap.progress * 100.0f, 8.0f, 100.0f, 65.0f) : 65.0f;
        D2D1_COLOR_F temp_c = ctx.is_follow_light ? mod_rgb(0xb45309) : mod_rgb(0xfcd34d);
        if (!ctx.is_pill) {
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, r.top + (ctx.is_dense ? 2.0f : 4.0f), r.right - 2.0f, cy + (ctx.is_dense ? 0.0f : 2.0f)), ctx.is_dense ? 9.5f : 11.0f, DWRITE_FONT_WEIGHT_EXTRA_BOLD, ctx.is_follow_light ? temp_c : mod_rgb(0xfde68a), DWRITE_TEXT_ALIGNMENT_CENTER);
            draw_ios_thermal_arc_gauge(ctx, cx, r.bottom - (ctx.is_dense ? 4.5f : 5.5f), pct);
        } else {
            const float lx = r.left + pad_x;
            const float rx = r.right - pad_x;
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(lx, r.top + (ctx.is_dense ? 1.5f : 4.0f), cx - 1.0f, cy + (ctx.is_dense ? 2.0f : 3.0f)), ctx.is_dense ? 9.5f : 11.0f, DWRITE_FONT_WEIGHT_EXTRA_BOLD, temp_c, DWRITE_TEXT_ALIGNMENT_LEADING);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(cx + 1.0f, r.top + (ctx.is_dense ? 2.5f : 5.5f), rx, cy + (ctx.is_dense ? 2.0f : 3.0f)), 9.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.sub_col, DWRITE_TEXT_ALIGNMENT_TRAILING);

            const float by = r.bottom - (ctx.is_dense ? 8.0f : 10.5f);
            const float bh = ctx.is_dense ? 4.0f : 5.0f;
            winrt::com_ptr<ID2D1SolidColorBrush> tr;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.track_col, tr.put())) && tr) {
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(lx, by, rx, by + bh), 2.5f, 2.5f), tr.get());
            }
            const float fw = std::max(8.0f, (rx - lx) * (pct / 100.0f));
            D2D1_GRADIENT_STOP stops[3] = {
                { 0.0f, mod_rgb(0xfde047) },
                { 0.55f, mod_rgb(0xfb923c) },
                { 1.0f, mod_rgb(0xef4444) },
            };
            winrt::com_ptr<ID2D1GradientStopCollection> gsc;
            if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(stops, 3, gsc.put())) && gsc) {
                winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
                if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(lx, 0), D2D1::Point2F(lx + fw, 0)), gsc.get(), gbr.put())) && gbr) {
                    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(lx, by, lx + fw, by + bh), 2.5f, 2.5f), gbr.get());
                }
            }
        }
        return true;
    }

    // 24. Penyimpanan (macOS multi-color segmented ring + 4-color bar)
    if (id == "penyimpanan") {
        const float used_pct = (snap.progress >= 0.0f) ? (snap.progress * 100.0f) : 68.0f;
        if (!ctx.is_pill) {
            draw_ios_segmented_storage_ring(ctx, cx, cy, ctx.is_dense ? 25.0f : 29.0f, used_pct);
            mod_draw_text(ctx, snap.compact_text, r, 7.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            const float lx = r.left + pad_x;
            const float rx = r.right - pad_x;
            D2D1_COLOR_F drv_c = ctx.is_follow_light ? ctx.sub_col : mod_rgb(0xa1a1aa);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(lx, r.top + (ctx.is_dense ? 2.0f : 4.5f), cx - 1.0f, cy + 1.5f), 8.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, drv_c, DWRITE_TEXT_ALIGNMENT_LEADING);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(cx + 1.0f, r.top + (ctx.is_dense ? 1.5f : 4.0f), rx, cy + 1.5f), 9.2f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_TRAILING);
            draw_ios_segmented_storage_bar(ctx, D2D1::RectF(lx, r.bottom - (ctx.is_dense ? 10.5f : 13.0f), rx, r.bottom - (ctx.is_dense ? 4.5f : 6.0f)), used_pct);
        }
        return true;
    }

    return false;
}

} // namespace gili
