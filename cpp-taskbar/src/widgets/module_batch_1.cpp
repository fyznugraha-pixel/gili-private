#include "widgets/module_batch_1.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

void draw_mini_calendar_tile(
    ModuleDrawCtx& ctx,
    const D2D1_RECT_F& tile_r,
    const std::string& month_lbl,
    const std::string& day_lbl,
    float day_font_px,
    float corner_rad = 0.0f
) {
    const float th = tile_r.bottom - tile_r.top;
    const float head_h = std::round(th * 0.35f);

    winrt::com_ptr<ID2D1RoundedRectangleGeometry> clip_geo;
    bool pushed_layer = false;
    if (corner_rad > 0.5f && ctx.factory) {
        if (SUCCEEDED(ctx.factory->CreateRoundedRectangleGeometry(
                D2D1::RoundedRect(tile_r, corner_rad, corner_rad), clip_geo.put())) && clip_geo) {
            ctx.dc->PushLayer(D2D1::LayerParameters1(tile_r, clip_geo.get()), nullptr);
            pushed_layer = true;
        }
    }

    // Top crimson-coral gradient header strip (#f43f5e -> #dc2626)
    D2D1_RECT_F head_r = D2D1::RectF(tile_r.left, tile_r.top, tile_r.right, tile_r.top + head_h);
    D2D1_GRADIENT_STOP rstops[2] = { { 0.0f, mod_rgb(0xf43f5e) }, { 1.0f, mod_rgb(0xdc2626) } };
    winrt::com_ptr<ID2D1GradientStopCollection> rgsc;
    if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(rstops, 2, rgsc.put())) && rgsc) {
        winrt::com_ptr<ID2D1LinearGradientBrush> rbr;
        if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, head_r.top), D2D1::Point2F(0, head_r.bottom)),
                rgsc.get(), rbr.put())) && rbr) {
            ctx.dc->FillRectangle(head_r, rbr.get());
        }
    }
    const float mon_fs = (corner_rad > 0.5f) ? 6.5f : 7.5f;
    mod_draw_text(ctx, month_lbl, head_r, mon_fs, DWRITE_FONT_WEIGHT_EXTRA_BOLD, mod_rgb(0xffffff), DWRITE_TEXT_ALIGNMENT_CENTER);

    // Bottom crisp frosted paper body + sharp dark day numeral
    D2D1_RECT_F body_r = D2D1::RectF(tile_r.left, tile_r.top + head_h, tile_r.right, tile_r.bottom);
    D2D1_GRADIENT_STOP bstops[2] = { { 0.0f, mod_rgb(0xffffff, 0.96f) }, { 1.0f, mod_rgb(0xe2e8f0, 0.94f) } };
    winrt::com_ptr<ID2D1GradientStopCollection> bgsc;
    if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(bstops, 2, bgsc.put())) && bgsc) {
        winrt::com_ptr<ID2D1LinearGradientBrush> bbr;
        if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, body_r.top), D2D1::Point2F(0, body_r.bottom)),
                bgsc.get(), bbr.put())) && bbr) {
            ctx.dc->FillRectangle(body_r, bbr.get());
        }
    }
    mod_draw_text(ctx, day_lbl, body_r, day_font_px, DWRITE_FONT_WEIGHT_BLACK, mod_rgb(0x18181b), DWRITE_TEXT_ALIGNMENT_CENTER);

    if (pushed_layer) {
        ctx.dc->PopLayer();
        winrt::com_ptr<ID2D1SolidColorBrush> bd_br;
        D2D1_COLOR_F bd_col = ctx.is_follow_light
            ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.16f)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.24f);
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bd_col, bd_br.put())) && bd_br) {
            ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(tile_r, corner_rad, corner_rad), bd_br.get(), 0.9f);
        }
    }
}

void draw_stacked_clipboard_cards(ModuleDrawCtx& ctx, float x, float y, float box_w, float box_h, const std::string& count_lbl, float font_px) {
    winrt::com_ptr<ID2D1SolidColorBrush> back_fill, back_bd, front_fill, front_bd;
    D2D1_COLOR_F bf = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.09f) : mod_rgb(0xc7d2fe, 0.20f);
    D2D1_COLOR_F bb = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.18f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.22f);
    D2D1_COLOR_F ff = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.14f) : mod_rgb(0xa5b4fc, 0.36f);
    D2D1_COLOR_F fb = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.26f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.34f);

    ctx.dc->CreateSolidColorBrush(bf, back_fill.put());
    ctx.dc->CreateSolidColorBrush(bb, back_bd.put());
    ctx.dc->CreateSolidColorBrush(ff, front_fill.put());
    ctx.dc->CreateSolidColorBrush(fb, front_bd.put());

    D2D1_ROUNDED_RECT r_back = D2D1::RoundedRect(D2D1::RectF(x, y, x + 16.0f, y + 16.0f), 4.0f, 4.0f);
    if (back_fill) ctx.dc->FillRoundedRectangle(r_back, back_fill.get());
    if (back_bd) ctx.dc->DrawRoundedRectangle(r_back, back_bd.get(), 1.0f);

    D2D1_RECT_F fr = D2D1::RectF(x + box_w - 17.0f, y + box_h - 17.0f, x + box_w, y + box_h);
    D2D1_ROUNDED_RECT r_front = D2D1::RoundedRect(fr, 4.0f, 4.0f);
    if (front_fill) ctx.dc->FillRoundedRectangle(r_front, front_fill.get());
    if (front_bd) ctx.dc->DrawRoundedRectangle(r_front, front_bd.get(), 1.0f);

    mod_draw_text(ctx, count_lbl, fr, font_px, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
}

} // namespace

bool try_draw_module_batch_1(
    ModuleDrawCtx& ctx,
    const std::string& id,
    const ModuleSnapshot& snap
) {
    const D2D1_RECT_F& r = ctx.card_rect;
    const float cx = r.left + ctx.w * 0.5f;
    const float cy = r.top + ctx.h * 0.5f;
    const float pad_x = ctx.is_dense ? 8.0f : 11.0f;

    // 1. Acara berikutnya
    if (id == "acara_berikutnya") {
        const int active_dot = (snap.active_index > 0) ? (snap.active_index % 12) : 5;
        if (!ctx.is_pill) {
            draw_ios_calendar_dot_matrix(ctx, cx - 13.0f, cy - 10.0f, active_dot, 0.35f);
            mod_draw_text(ctx, snap.compact_text, r, 10.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            winrt::com_ptr<ID2D1SolidColorBrush> bar_br;
            D2D1_COLOR_F bar_c = ctx.is_follow_light ? mod_rgb(0x0284c7) : mod_rgb(0x38bdf8);
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bar_c, bar_br.put())) && bar_br) {
                ctx.dc->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(r.left + pad_x, cy - 11.0f, r.left + pad_x + 3.5f, cy + 11.0f), 1.75f, 1.75f),
                    bar_br.get()
                );
            }
            const float mat_w = 26.0f;
            const float mat_x = r.right - pad_x - mat_w;
            draw_ios_calendar_dot_matrix(ctx, mat_x, cy - 10.0f, active_dot, 0.85f);

            const float tx0 = r.left + pad_x + 11.0f;
            const float tx1 = mat_x - 8.0f;
            const float top_p = ctx.is_dense ? 2.0f : 4.5f;
            const float bot_p = ctx.is_dense ? 2.0f : 3.5f;
            D2D1_COLOR_F sub_c = ctx.is_follow_light ? ctx.sub_col : mod_rgb(0xe0f2fe, 0.86f);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(tx0, r.top + top_p, tx1, cy + 1.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(tx0, cy - 0.5f, tx1, r.bottom - bot_p), 9.5f, DWRITE_FONT_WEIGHT_MEDIUM, sub_c);
        }
        return true;
    }

    // 2. To-Do fokus
    if (id == "to_do_fokus") {
        // Subtle -45deg diagonal stripe backdrop (opacity-20 * rgba(255,255,255,0.22))
        D2D1_COLOR_F stripe_c = ctx.is_follow_light
            ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.045f)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.055f);
        draw_ios_diagonal_stripes(ctx, -45.0f, 10.0f, 4.0f, stripe_c);

        const std::string cnt = !snap.badge_text.empty() ? snap.badge_text : snap.compact_text;
        const bool all_done = (cnt.empty() || cnt == "0");
        winrt::com_ptr<ID2D1SolidColorBrush> badge_br;
        ctx.dc->CreateSolidColorBrush(all_done ? mod_rgb(0x10b981) : mod_rgb(0xff5a5f), badge_br.put());

        if (!ctx.is_pill) {
            draw_ios_checkmark(ctx, cx, cy - (ctx.is_dense ? 5.0f : 5.5f), ctx.is_dense ? 10.5f : 13.0f, all_done ? mod_rgb(0x34d399) : ctx.ink_col, ctx.is_dense ? 2.0f : 2.4f);
            std::string badge_lbl = all_done ? "\xE2\x9C\x93" : cnt;
            float bw = std::max(14.0f, static_cast<float>(badge_lbl.size()) * 5.5f + 8.0f);
            D2D1_RECT_F br = D2D1::RectF(cx - bw * 0.5f, cy + (ctx.is_dense ? 2.0f : 3.0f), cx + bw * 0.5f, cy + (ctx.is_dense ? 12.5f : 14.5f));
            if (badge_br) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(br, 4.0f, 4.0f), badge_br.get());
            mod_draw_text(ctx, badge_lbl, br, 8.0f, DWRITE_FONT_WEIGHT_BOLD, mod_rgb(0xffffff), DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            // Left rose/emerald check circle (18x18)
            float cr = 9.0f;
            float ccx = r.left + pad_x + cr;
            D2D1_COLOR_F ring_c = all_done
                ? mod_rgb(0x10b981, 0.85f)
                : (ctx.is_follow_light ? mod_rgb(0xbe123c, 0.65f) : mod_rgb(0xfecdd3, 0.80f));
            winrt::com_ptr<ID2D1SolidColorBrush> ring_br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ring_c, ring_br.put())) && ring_br) {
                ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(ccx, cy), cr - 0.9f, cr - 0.9f), ring_br.get(), 1.8f);
            }
            draw_ios_checkmark(ctx, ccx, cy, 9.5f, all_done ? mod_rgb(0x34d399) : (ctx.is_follow_light ? mod_rgb(0xbe123c) : mod_rgb(0xffe4e6)), 2.3f);

            float text_right = r.right - pad_x;
            if (!all_done) {
                float bw = std::max(18.0f, static_cast<float>(cnt.size()) * 6.0f + 8.0f);
                D2D1_RECT_F br = D2D1::RectF(r.right - pad_x - bw, cy - 9.0f, r.right - pad_x, cy + 9.0f);
                if (badge_br) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(br, 6.0f, 6.0f), badge_br.get());
                mod_draw_text(ctx, cnt, br, 10.0f, DWRITE_FONT_WEIGHT_BOLD, mod_rgb(0xffffff), DWRITE_TEXT_ALIGNMENT_CENTER);
                text_right = br.left - 8.0f;
            }

            // Center bold title
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(ccx + cr + 8.0f, r.top + 2.0f, text_right, r.bottom - 2.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
        }
        return true;
    }

    // 3. Pomodoro
    if (id == "pomodoro") {
        const float pct = (std::isfinite(snap.progress) && snap.progress >= 0.0f) ? mod_safe_clamp(snap.progress * 100.0f, 5.0f, 100.0f, 65.0f) : 65.0f;
        const D2D1_COLOR_F accent = ctx.is_follow_light ? mod_rgb(0xe11d48) : mod_rgb(0xff7b72);

        if (!ctx.is_pill) {
            draw_ios_progress_ring(ctx, cx, cy, ctx.is_dense ? 24.0f : 27.0f, 2.5f, pct, accent, ctx.track_col);
            mod_draw_text(ctx, snap.compact_text, r, 8.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            // Right circular Play/Pause button (23x23)
            const float btn_sz = ctx.is_dense ? 20.0f : 23.0f;
            const float btn_cx = r.right - pad_x - btn_sz * 0.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> btn_br;
            D2D1_COLOR_F bc = ctx.is_follow_light
                ? D2D1::ColorF(0.06f, 0.09f, 0.16f, ctx.hovered ? 0.16f : 0.10f)
                : D2D1::ColorF(1.0f, 1.0f, 1.0f, ctx.hovered ? 0.26f : 0.18f);
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bc, btn_br.put())) && btn_br) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(btn_cx, cy), btn_sz * 0.5f, btn_sz * 0.5f), btn_br.get());
            }
            draw_ios_play_pause_glyph(ctx, btn_cx + (snap.active ? 0.0f : 0.8f), cy, 9.5f, snap.active, ctx.ink_col);

            // Left column: giant 14.5px bold countdown + 5px progress bar + %
            const float lx = r.left + pad_x;
            const float rx = btn_cx - btn_sz * 0.5f - 9.0f;
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(lx, r.top + (ctx.is_dense ? 1.5f : 4.0f), rx, cy + (ctx.is_dense ? 1.5f : 3.0f)), ctx.is_dense ? 12.5f : 14.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);

            char pct_buf[12]{};
            std::snprintf(pct_buf, sizeof(pct_buf), "%d%%", static_cast<int>(std::round(pct)));
            const float pct_w = 24.0f;
            const float bar_y = r.bottom - (ctx.is_dense ? 8.0f : 12.0f);
            const float bar_h = ctx.is_dense ? 4.0f : 5.0f;
            const float bar_r = std::max(lx + 16.0f, rx - pct_w - 4.0f);

            winrt::com_ptr<ID2D1SolidColorBrush> tr_br, fg_br;
            D2D1_COLOR_F tr_c = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.15f) : D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.30f);
            ctx.dc->CreateSolidColorBrush(tr_c, tr_br.put());
            ctx.dc->CreateSolidColorBrush(accent, fg_br.put());
            if (tr_br) {
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(lx, bar_y, bar_r, bar_y + bar_h), 2.5f, 2.5f), tr_br.get());
            }
            if (fg_br) {
                float fill_w = std::max(5.0f, (bar_r - lx) * (pct / 100.0f));
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(lx, bar_y, lx + fill_w, bar_y + bar_h), 2.5f, 2.5f), fg_br.get());
            }
            mod_draw_text(ctx, pct_buf, D2D1::RectF(bar_r + 3.0f, bar_y - 3.5f, rx + 2.0f, bar_y + bar_h + 3.5f), 7.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.sub_col, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }
        return true;
    }

    // 4. Catat cepat (Apple Notes yellow header + ruled pad)
    if (id == "catat_cepat") {
        // Yellow top strip (6.5px) + margin line + horizontal ruled lines
        const float strip_h = ctx.is_dense ? 4.5f : 6.5f;
        D2D1_GRADIENT_STOP ystops[2] = { { 0.0f, mod_rgb(0xfacc15, ctx.is_follow_taskbar ? 0.72f : 1.0f) }, { 1.0f, mod_rgb(0xeab308, ctx.is_follow_taskbar ? 0.72f : 1.0f) } };
        winrt::com_ptr<ID2D1GradientStopCollection> ygsc;
        if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(ystops, 2, ygsc.put())) && ygsc) {
            winrt::com_ptr<ID2D1LinearGradientBrush> ybr;
            if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(r.left, 0), D2D1::Point2F(r.right, 0)), ygsc.get(), ybr.put())) && ybr) {
                ctx.dc->FillRectangle(D2D1::RectF(r.left, r.top, r.right, r.top + strip_h), ybr.get());
            }
        }
        winrt::com_ptr<ID2D1SolidColorBrush> rule_br, margin_br;
        ctx.dc->CreateSolidColorBrush(mod_rgb(0xfacc15, ctx.is_follow_light ? 0.18f : 0.09f), rule_br.put());
        ctx.dc->CreateSolidColorBrush(mod_rgb(0xfcd34d, ctx.is_follow_light ? 0.22f : 0.15f), margin_br.put());
        if (margin_br && ctx.is_pill) {
            ctx.dc->DrawLine(D2D1::Point2F(r.left + 20.0f, r.top + strip_h), D2D1::Point2F(r.left + 20.0f, r.bottom), margin_br.get(), 1.0f);
        }
        if (rule_br) {
            for (float ly = r.top + 13.0f; ly < r.bottom - 3.0f; ly += 7.0f) {
                ctx.dc->DrawLine(D2D1::Point2F(r.left, ly), D2D1::Point2F(r.right, ly), rule_br.get(), 1.0f);
            }
        }

        D2D1_COLOR_F amber_icon = ctx.is_follow_light ? mod_rgb(0xb45309) : mod_rgb(0xfcd34d);
        D2D1_COLOR_F amber_txt = ctx.is_follow_light ? ctx.ink_col : mod_rgb(0xfef3c7, 0.92f);
        if (!ctx.is_pill) {
            draw_ios_file_text(ctx, cx, cy - (ctx.is_dense ? 2.5f : 2.0f), ctx.is_dense ? 10.5f : 13.0f, amber_icon);
            std::string cnt = (snap.compact_text == "Note" || snap.compact_text.empty()) ? "0" : snap.compact_text;
            mod_draw_text(ctx, cnt, D2D1::RectF(r.left + 2.0f, cy + (ctx.is_dense ? 2.5f : 5.0f), r.right - 2.0f, r.bottom - 1.0f), 8.5f, DWRITE_FONT_WEIGHT_BOLD, amber_icon, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            const float btn_sz = 18.0f;
            const float btn_cx = r.right - pad_x - btn_sz * 0.5f;
            const float btn_cy = cy + 2.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> bf, bb;
            ctx.dc->CreateSolidColorBrush(mod_rgb(0xfbbf24, ctx.is_follow_light ? 0.20f : 0.25f), bf.put());
            ctx.dc->CreateSolidColorBrush(mod_rgb(0xfcd34d, ctx.is_follow_light ? 0.45f : 0.35f), bb.put());
            if (bf) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(btn_cx, btn_cy), btn_sz * 0.5f, btn_sz * 0.5f), bf.get());
            if (bb) ctx.dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(btn_cx, btn_cy), btn_sz * 0.5f, btn_sz * 0.5f), bb.get(), 1.0f);
            draw_ios_plus(ctx, btn_cx, btn_cy, 10.0f, amber_icon, 1.6f);

            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + 15.0f, r.top + strip_h + 1.0f, btn_cx - btn_sz * 0.5f - 8.0f, r.bottom - 2.0f), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, amber_txt);
        }
        return true;
    }

    // 5. Clipboard (overlapping 2-card stack)
    if (id == "clipboard") {
        const std::string cnt = !snap.badge_text.empty() ? snap.badge_text : snap.compact_text;
        if (!ctx.is_pill) {
            draw_stacked_clipboard_cards(ctx, cx - 11.0f, cy - 11.0f, 22.0f, 22.0f, cnt, 8.5f);
        } else {
            const float st_w = 22.0f;
            const float st_h = 20.0f;
            const float st_x = r.right - pad_x - st_w;
            draw_stacked_clipboard_cards(ctx, st_x, cy - st_h * 0.5f, st_w, st_h, cnt, 9.0f);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x, r.top + 2.0f, st_x - 10.0f, r.bottom - 2.0f), 12.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
        }
        return true;
    }

    // 6. Water tracker (full-bleed dual-layer IosLiquidWave)
    if (id == "water_tracker") {
        const float fill_pct = (snap.progress >= 0.0f) ? (snap.progress * 100.0f) : 60.0f;
        draw_ios_liquid_wave(ctx, fill_pct, ctx.is_follow_taskbar ? 0.40f : 1.0f);
        D2D1_COLOR_F drop_c = ctx.is_follow_light ? mod_rgb(0x0284c7) : mod_rgb(0xe0f2fe);

        if (!ctx.is_pill) {
            draw_ios_droplet(ctx, cx, cy - 5.0f, 13.0f, drop_c, 1.55f);
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, cy + 2.5f, r.right - 2.0f, r.bottom - 2.0f), 8.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            draw_ios_droplet(ctx, r.right - pad_x - 7.5f, cy, 15.0f, drop_c, 1.65f);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x, r.top + 2.0f, r.right - pad_x - 22.0f, r.bottom - 2.0f), 13.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
        }
        return true;
    }

    // 7. Kalender mini (iOS inset squircle calendar badge + clean day & event countdown)
    if (id == "kalender_mini") {
        const auto cal = current_local_calendar_labels();
        if (!ctx.is_pill) {
            draw_mini_calendar_tile(ctx, r, cal.month_short, cal.day_num, ctx.is_dense ? 13.0f : 15.5f, 0.0f);
        } else {
            const float inset_y = ctx.is_dense ? 3.5f : 4.5f;
            const float inset_l = ctx.is_dense ? 5.0f : 6.0f;
            const float tile_h = std::max(20.0f, ctx.h - inset_y * 2.0f);
            const float tile_w = std::round(tile_h * 1.04f);
            const float tile_rad = ctx.is_dense ? 5.5f : 7.0f;
            D2D1_RECT_F tile_r = D2D1::RectF(r.left + inset_l, r.top + inset_y, r.left + inset_l + tile_w, r.top + inset_y + tile_h);

            // Subtle elevation shadow under the inset calendar squircle
            winrt::com_ptr<ID2D1SolidColorBrush> sh_br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, ctx.is_follow_light ? 0.14f : 0.28f), sh_br.put())) && sh_br) {
                ctx.dc->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(tile_r.left, tile_r.top + 1.0f, tile_r.right, tile_r.bottom + 1.5f), tile_rad, tile_rad),
                    sh_br.get()
                );
            }
            draw_mini_calendar_tile(ctx, tile_r, cal.month_short, cal.day_num, ctx.is_dense ? 11.0f : 13.0f, tile_rad);

            const float tx0 = tile_r.right + 8.5f;
            const float tx1 = r.right - pad_x;
            const float top_p = ctx.is_dense ? 2.5f : 5.0f;
            const float bot_p = ctx.is_dense ? 2.0f : 4.5f;
            const bool has_live_agenda = !snap.secondary_text.empty()
                && snap.secondary_text.rfind("Week ", 0) != 0
                && snap.secondary_text.rfind("Minggu ", 0) != 0;
            const std::string& sub_label = has_live_agenda ? snap.secondary_text : cal.secondary_text;

            mod_draw_text(ctx, cal.primary_text, D2D1::RectF(tx0, r.top + top_p, tx1, cy + 0.5f), ctx.is_dense ? 10.8f : 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.ink_col);

            // Small color-coded indicator dot before countdown/event text
            const bool is_empty_sub = (sub_label == "No events" || sub_label == "Tidak ada acara");
            const bool has_clock_time = (sub_label.find(':') != std::string::npos);
            D2D1_COLOR_F dot_c = is_empty_sub
                ? ctx.sub_col
                : (has_clock_time ? (ctx.is_follow_light ? mod_rgb(0x2563eb) : mod_rgb(0x60a5fa))
                                  : (ctx.is_follow_light ? mod_rgb(0xe11d48) : mod_rgb(0xfb7185)));
            if (is_empty_sub) dot_c.a *= 0.55f;
            const float sub_cy = (cy + r.bottom - bot_p) * 0.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> dot_br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(dot_c, dot_br.put())) && dot_br) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(tx0 + 2.4f, sub_cy), 2.1f, 2.1f), dot_br.get());
            }
            mod_draw_text(ctx, sub_label, D2D1::RectF(tx0 + 8.0f, cy - 0.5f, tx1, r.bottom - bot_p), ctx.is_dense ? 9.0f : 9.6f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.sub_col);
        }
        return true;
    }

    // 8. Streak kebiasaan (warm glow + filled flame + 7 weekly habit dots)
    if (id == "streak_kebiasaan") {
        if (!ctx.is_follow_taskbar) {
            draw_ios_radial_glow(ctx, r.right - 2.0f, r.top + 2.0f, 26.0f, mod_rgb(0xfb923c, 0.34f));
        }
        D2D1_COLOR_F flame_c = ctx.is_follow_light ? mod_rgb(0xd97706) : mod_rgb(0xfcd34d);
        if (!ctx.is_pill) {
            draw_ios_flame_filled(ctx, cx, cy - 5.0f, 14.0f, flame_c);
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, cy + 3.0f, r.right - 2.0f, r.bottom - 2.0f), 8.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            const float lx = r.left + pad_x;
            const float rx = r.right - pad_x;
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(lx, r.top + (ctx.is_dense ? 2.0f : 4.5f), rx - 18.0f, cy + (ctx.is_dense ? 1.0f : 2.0f)), ctx.is_dense ? 11.5f : 13.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
            draw_ios_flame_filled(ctx, rx - 7.0f, r.top + (ctx.is_dense ? 9.5f : 13.0f), ctx.is_dense ? 11.5f : 14.0f, flame_c);

            // 7 weekly habit dots along bottom row
            int done_days = (snap.active_index > 0) ? std::clamp(snap.active_index, 0, 7) : 5;
            winrt::com_ptr<ID2D1SolidColorBrush> done_br, todo_br;
            ctx.dc->CreateSolidColorBrush(mod_rgb(0xfb923c), done_br.put());
            ctx.dc->CreateSolidColorBrush(ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.18f) : mod_rgb(0xfed7aa, 0.25f), todo_br.put());
            const float dot_y = r.bottom - (ctx.is_dense ? 6.5f : 9.5f);
            for (int i = 0; i < 7; ++i) {
                float dx = lx + 2.5f + static_cast<float>(i) * 9.0f;
                auto* br = (i < done_days) ? done_br.get() : todo_br.get();
                if (br) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dx, dot_y), 2.5f, 2.5f), br);
            }
        }
        return true;
    }

    return false;
}

} // namespace gili
