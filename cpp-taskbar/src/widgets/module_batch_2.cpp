#include "widgets/module_batch_2.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace gili {

namespace {

void draw_2x2_colorful_grid(ModuleDrawCtx& ctx, float x, float y, float tile_sz, float gap, float rad) {
    static constexpr uint32_t kCols[4] = { 0x60a5fa, 0xf472b6, 0xfbbf24, 0x34d399 };
    for (int i = 0; i < 4; ++i) {
        int col = i % 2;
        int row = i / 2;
        float tx = x + static_cast<float>(col) * (tile_sz + gap);
        float ty = y + static_cast<float>(row) * (tile_sz + gap);
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(mod_rgb(kCols[i]), br.put())) && br) {
            ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(tx, ty, tx + tile_sz, ty + tile_sz), rad, rad), br.get());
        }
    }
}

void draw_calc_keypad_2x2(ModuleDrawCtx& ctx, float x, float y, float key_sz, float gap) {
    static const char* kSyms[4] = { "+", "\xE2\x88\x92", "\xC3\x97", "=" };
    D2D1_COLOR_F key_bg = ctx.is_follow_light
        ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.12f)
        : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.17f);
    winrt::com_ptr<ID2D1SolidColorBrush> n_br, eq_br;
    ctx.dc->CreateSolidColorBrush(key_bg, n_br.put());
    ctx.dc->CreateSolidColorBrush(mod_rgb(0xff9500), eq_br.put());

    for (int i = 0; i < 4; ++i) {
        int col = i % 2;
        int row = i / 2;
        float kx = x + static_cast<float>(col) * (key_sz + gap);
        float ky = y + static_cast<float>(row) * (key_sz + gap);
        D2D1_RECT_F kr = D2D1::RectF(kx, ky, kx + key_sz, ky + key_sz);
        auto* bg = (i == 3) ? eq_br.get() : n_br.get();
        if (bg) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(kr, 3.0f, 3.0f), bg);
        D2D1_COLOR_F tc = (i == 3) ? mod_rgb(0xffffff) : ctx.ink_col;
        mod_draw_text(ctx, kSyms[i], kr, 9.0f, DWRITE_FONT_WEIGHT_BOLD, tc, DWRITE_TEXT_ALIGNMENT_CENTER);
    }
}

} // namespace

bool try_draw_module_batch_2(
    ModuleDrawCtx& ctx,
    const std::string& id,
    const ModuleSnapshot& snap
) {
    const D2D1_RECT_F& r = ctx.card_rect;
    const float cx = r.left + ctx.w * 0.5f;
    const float cy = r.top + ctx.h * 0.5f;
    const float pad_x = ctx.is_dense ? 8.0f : 11.0f;

    // 9. Tangkap layar (Viewfinder corners + camera)
    if (id == "tangkap_layar") {
        D2D1_COLOR_F vf_col = ctx.is_follow_light ? mod_rgb(0x1e293b, 0.72f) : mod_rgb(0xe2e8f0, 0.80f);
        draw_ios_viewfinder_corners(ctx, vf_col);
        D2D1_COLOR_F cam_col = ctx.is_follow_light ? ctx.ink_col : mod_rgb(0xf1f5f9);
        if (!ctx.is_pill) {
            draw_ios_camera(ctx, cx, cy, 15.0f, cam_col);
        } else {
            draw_ios_camera(ctx, r.left + pad_x + 9.0f, cy, 14.0f, cam_col);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x + 21.0f, r.top + 2.0f, r.right - pad_x, r.bottom - 2.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
        }
        return true;
    }

    // 10. Peluncur cepat (2x2 colorful mini-app grid + shortcut count badge)
    if (id == "peluncur_cepat") {
        if (!ctx.is_pill) {
            const float total = 8.0f * 2.0f + 2.5f;
            draw_2x2_colorful_grid(ctx, cx - total * 0.5f, cy - total * 0.5f, 8.0f, 2.5f, 2.5f);
        } else {
            const float box_sz = 22.0f;
            const float bx = r.left + pad_x;
            const float by = cy - box_sz * 0.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> bf, bb;
            D2D1_COLOR_F fill_c = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.08f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.12f);
            D2D1_COLOR_F bd_c = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.16f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.16f);
            ctx.dc->CreateSolidColorBrush(fill_c, bf.put());
            ctx.dc->CreateSolidColorBrush(bd_c, bb.put());
            D2D1_ROUNDED_RECT gr = D2D1::RoundedRect(D2D1::RectF(bx, by, bx + box_sz, by + box_sz), 7.0f, 7.0f);
            if (bf) ctx.dc->FillRoundedRectangle(gr, bf.get());
            if (bb) ctx.dc->DrawRoundedRectangle(gr, bb.get(), 1.0f);
            draw_2x2_colorful_grid(ctx, bx + 4.0f, by + 4.0f, 6.0f, 2.0f, 2.0f);

            const std::string sub = snap.secondary_text;
            float badge_w = std::clamp(static_cast<float>(sub.size()) * 5.2f + 12.0f, 28.0f, 54.0f);
            D2D1_RECT_F br = D2D1::RectF(r.right - pad_x - badge_w, cy - 8.5f, r.right - pad_x, cy + 8.5f);
            if (bf) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(br, 5.0f, 5.0f), bf.get());
            if (bb) ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(br, 5.0f, 5.0f), bb.get(), 1.0f);
            mod_draw_text(ctx, sub, br, 9.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.sub_col, DWRITE_TEXT_ALIGNMENT_CENTER);

            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(bx + box_sz + 8.0f, r.top + 2.0f, br.left - 6.0f, r.bottom - 2.0f), 12.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
        }
        return true;
    }

    // 11. Hitung mundur (bold indigo countdown + glowing white bead progress bar)
    if (id == "hitung_mundur") {
        const float pct = (std::isfinite(snap.progress) && snap.progress >= 0.0f) ? mod_safe_clamp(snap.progress, 0.05f, 1.0f, 0.62f) : 0.62f;
        D2D1_COLOR_F num_c = ctx.is_follow_light ? mod_rgb(0x4338ca) : mod_rgb(0xa5b4fc);
        if (!ctx.is_pill) {
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, r.top + (ctx.is_dense ? 2.5f : 5.0f), r.right - 2.0f, cy + (ctx.is_dense ? 2.5f : 4.0f)), 11.0f, DWRITE_FONT_WEIGHT_BLACK, ctx.is_follow_light ? num_c : mod_rgb(0xc7d2fe), DWRITE_TEXT_ALIGNMENT_CENTER);
            winrt::com_ptr<ID2D1SolidColorBrush> tr, fg;
            ctx.dc->CreateSolidColorBrush(ctx.track_col, tr.put());
            ctx.dc->CreateSolidColorBrush(num_c, fg.put());
            const float bw = 22.0f;
            const float bx = cx - bw * 0.5f;
            const float by = r.bottom - (ctx.is_dense ? 7.5f : 10.5f);
            if (tr) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx, by, bx + bw, by + 2.5f), 1.25f, 1.25f), tr.get());
            if (fg) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx, by, bx + bw * pct, by + 2.5f), 1.25f, 1.25f), fg.get());
        } else {
            const float lx = r.left + pad_x;
            const float rx = r.right - pad_x;
            const float num_w = std::clamp(static_cast<float>(snap.primary_text.size()) * 7.8f + 4.0f, 34.0f, 64.0f);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(lx, r.top + (ctx.is_dense ? 2.0f : 4.5f), lx + num_w, cy + (ctx.is_dense ? 1.5f : 3.0f)), ctx.is_dense ? 11.5f : 13.5f, DWRITE_FONT_WEIGHT_BLACK, num_c);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(lx + num_w + 4.0f, r.top + (ctx.is_dense ? 3.0f : 6.5f), rx, cy + (ctx.is_dense ? 1.5f : 3.0f)), 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.ink_col);

            const float by = r.bottom - (ctx.is_dense ? 7.5f : 10.0f);
            const float bh = 3.5f;
            const float bw = std::max(20.0f, rx - lx);
            winrt::com_ptr<ID2D1SolidColorBrush> tr, fg, dot;
            ctx.dc->CreateSolidColorBrush(ctx.track_col, tr.put());
            ctx.dc->CreateSolidColorBrush(ctx.is_follow_light ? mod_rgb(0x4f46e5) : mod_rgb(0x818cf8), fg.put());
            ctx.dc->CreateSolidColorBrush(ctx.is_follow_light ? mod_rgb(0x312e81) : mod_rgb(0xffffff), dot.put());
            if (tr) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(lx, by, rx, by + bh), 1.75f, 1.75f), tr.get());
            if (fg) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(lx, by, lx + bw * pct, by + bh), 1.75f, 1.75f), fg.get());
            if (dot) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx + bw * pct, by + bh * 0.5f), 3.0f, 3.0f), dot.get());
        }
        return true;
    }

    // 12. Kalkulator & konverter (15.5px display + 2x2 Apple orange keypad)
    if (id == "kalkulator_konverter") {
        if (!ctx.is_pill) {
            const float total = 12.0f * 2.0f + 2.0f;
            draw_calc_keypad_2x2(ctx, cx - total * 0.5f, cy - total * 0.5f, 12.0f, 2.0f);
        } else {
            const float key_sz = ctx.is_dense ? 11.0f : 12.5f;
            const float total = key_sz * 2.0f + 2.0f;
            const float kx = r.right - pad_x - total;
            draw_calc_keypad_2x2(ctx, kx, cy - total * 0.5f, key_sz, 2.0f);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x, r.top + 2.0f, kx - 10.0f, r.bottom - 2.0f), 15.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.ink_col);
        }
        return true;
    }

    // 13. Waktu layar (multi-color bar chart + segmented storage ring)
    if (id == "waktu_layar") {
        static const uint32_t kBarCols[7] = { 0x38bdf8, 0x818cf8, 0xfb923c, 0x34d399, 0x38bdf8, 0xf472b6, 0xfbbf24 };
        static const float kDefPcts[7] = { 38.0f, 64.0f, 88.0f, 72.0f, 55.0f, 82.0f, 70.0f };
        std::vector<std::pair<float, uint32_t>> bars;
        const size_t n = ctx.is_pill ? 7 : 5;
        bars.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            float p = (i < snap.bars.size()) ? (snap.bars[i] * 100.0f) : kDefPcts[i];
            bars.push_back({ p, kBarCols[i] });
        }

        if (!ctx.is_pill) {
            const float chart_w = 5.0f * 3.0f + 4.0f * 1.5f;
            draw_ios_multi_bar_chart(ctx, cx - chart_w * 0.5f, r.top + (ctx.is_dense ? 4.0f : 7.5f), ctx.is_dense ? 10.0f : 13.0f, 3.0f, 1.5f, bars);
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, r.top + (ctx.is_dense ? 15.5f : 22.0f), r.right - 2.0f, r.bottom - 1.5f), 8.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            const float ring_sz = ctx.is_dense ? 19.0f : 22.0f;
            const float rcx = r.right - pad_x - ring_sz * 0.5f;
            const float used_pct = (std::isfinite(snap.progress) && snap.progress >= 0.0f) ? (snap.progress * 100.0f) : 72.0f;
            draw_ios_segmented_storage_ring(ctx, rcx, cy, ring_sz, used_pct);

            const float lx = r.left + pad_x;
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(lx, r.top + (ctx.is_dense ? 1.0f : 4.5f), rcx - ring_sz * 0.5f - 8.0f, ctx.is_dense ? (r.top + 15.5f) : (cy + 1.0f)), ctx.is_dense ? 10.5f : 11.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
            draw_ios_multi_bar_chart(ctx, lx, r.bottom - (ctx.is_dense ? 11.5f : 15.5f), ctx.is_dense ? 8.5f : 11.0f, 3.8f, 2.0f, bars);
        }
        return true;
    }

    // 14. Jadwal kelas (left sky timeline line + glowing cyan node dot)
    if (id == "jadwal_kelas") {
        winrt::com_ptr<ID2D1SolidColorBrush> line_br, dot_br;
        ctx.dc->CreateSolidColorBrush(mod_rgb(0x7dd3fc, ctx.is_follow_light ? 0.35f : 0.25f), line_br.put());
        ctx.dc->CreateSolidColorBrush(mod_rgb(0x38bdf8), dot_br.put());
        if (line_br) {
            float tx = ctx.is_pill ? (r.left + 14.0f) : (r.left + 9.0f);
            ctx.dc->DrawLine(D2D1::Point2F(tx, r.top), D2D1::Point2F(tx, r.bottom), line_br.get(), 1.5f);
        }
        if (!ctx.is_pill) {
            D2D1_COLOR_F ic = ctx.is_follow_light ? mod_rgb(0x0284c7) : mod_rgb(0xbae6fd);
            draw_ios_book_open(ctx, cx + 1.5f, cy - 5.0f, 13.0f, ic);
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, cy + 3.0f, r.right - 2.0f, r.bottom - 2.0f), 7.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            const float node_x = r.left + 14.0f;
            draw_ios_radial_glow(ctx, node_x, cy, 8.5f, mod_rgb(0x38bdf8, 0.55f));
            if (dot_br) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(node_x, cy), 3.5f, 3.5f), dot_br.get());
            }
            const float tx0 = node_x + 11.0f;
            const float tx1 = r.right - pad_x;
            D2D1_COLOR_F sub_c = ctx.is_follow_light ? ctx.sub_col : mod_rgb(0xe0f2fe, 0.80f);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(tx0, r.top + (ctx.is_dense ? 1.5f : 4.0f), tx1, cy + (ctx.is_dense ? 0.5f : 1.5f)), ctx.is_dense ? 10.5f : 11.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
            mod_draw_text(ctx, snap.secondary_text, D2D1::RectF(tx0, cy + (ctx.is_dense ? 0.5f : 0.5f), tx1, r.bottom - (ctx.is_dense ? 1.5f : 3.5f)), ctx.is_dense ? 9.0f : 9.5f, DWRITE_FONT_WEIGHT_REGULAR, sub_c);
        }
        return true;
    }

    // 15. Text snippet (faint monospace code watermark + bold emerald </>)
    if (id == "text_snippet") {
        D2D1_COLOR_F em = ctx.is_follow_light ? mod_rgb(0x059669) : mod_rgb(0x34d399);
        if (!ctx.is_pill) {
            mod_draw_text(ctx, "</>", r, 12.0f, DWRITE_FONT_WEIGHT_BOLD, em, DWRITE_TEXT_ALIGNMENT_CENTER, true);
        } else {
            D2D1_COLOR_F wm = ctx.is_follow_light ? mod_rgb(0x059669, 0.22f) : mod_rgb(0x6ee7b7, 0.25f);
            mod_draw_text(ctx, "const key = \";\";", D2D1::RectF(r.left + 40.0f, r.top + 3.0f, r.right - 6.0f, cy - 1.0f), 6.5f, DWRITE_FONT_WEIGHT_REGULAR, wm, DWRITE_TEXT_ALIGNMENT_TRAILING, true);
            mod_draw_text(ctx, "return expand();", D2D1::RectF(r.left + 40.0f, cy - 2.0f, r.right - 6.0f, r.bottom - 4.0f), 6.5f, DWRITE_FONT_WEIGHT_REGULAR, wm, DWRITE_TEXT_ALIGNMENT_TRAILING, true);

            mod_draw_text(ctx, "</>", D2D1::RectF(r.left + pad_x, r.top + 2.0f, r.left + pad_x + 28.0f, r.bottom - 2.0f), 13.0f, DWRITE_FONT_WEIGHT_BOLD, em, DWRITE_TEXT_ALIGNMENT_LEADING, true);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x + 30.0f, r.top + 2.0f, r.right - pad_x, r.bottom - 2.0f), 12.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
        }
        return true;
    }

    // 16. Drop Zone mini (inset 3px dashed border + FolderDown + count badge)
    if (id == "drop_zone_mini") {
        winrt::com_ptr<ID2D1StrokeStyle> dash_style;
        float dashes[2] = { 3.2f, 2.6f };
        D2D1_STROKE_STYLE_PROPERTIES dp = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
            D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f
        );
        ctx.factory->CreateStrokeStyle(dp, dashes, 2, dash_style.put());
        winrt::com_ptr<ID2D1SolidColorBrush> dash_br;
        D2D1_COLOR_F dc = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.25f) : mod_rgb(0xbae6fd, 0.55f);
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(dc, dash_br.put())) && dash_br) {
            D2D1_ROUNDED_RECT dr = D2D1::RoundedRect(D2D1::RectF(r.left + 3.5f, r.top + 3.5f, r.right - 3.5f, r.bottom - 3.5f), 6.0f, 6.0f);
            ctx.dc->DrawRoundedRectangle(dr, dash_br.get(), 1.1f, dash_style.get());
        }

        D2D1_COLOR_F ic = ctx.is_follow_light ? mod_rgb(0x0284c7) : mod_rgb(0xe0f2fe);
        if (!ctx.is_pill) {
            draw_ios_folder_down(ctx, cx, cy - 4.5f, 13.5f, ic);
            mod_draw_text(ctx, snap.compact_text, D2D1::RectF(r.left + 2.0f, cy + 3.5f, r.right - 2.0f, r.bottom - 2.0f), 8.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            draw_ios_folder_down(ctx, r.left + pad_x + 7.5f, cy, 14.5f, ic);
            const std::string sub = snap.secondary_text;
            float badge_w = std::clamp(static_cast<float>(sub.size()) * 5.4f + 12.0f, 30.0f, 54.0f);
            D2D1_RECT_F br = D2D1::RectF(r.right - pad_x - badge_w, cy - 8.5f, r.right - pad_x, cy + 8.5f);
            winrt::com_ptr<ID2D1SolidColorBrush> bf;
            D2D1_COLOR_F bg_c = ctx.is_follow_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.11f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.18f);
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bg_c, bf.put())) && bf) {
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(br, 5.5f, 5.5f), bf.get());
            }
            mod_draw_text(ctx, sub, br, 9.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.ink_col, DWRITE_TEXT_ALIGNMENT_CENTER);
            mod_draw_text(ctx, snap.primary_text, D2D1::RectF(r.left + pad_x + 21.0f, r.top + 2.0f, br.left - 6.0f, r.bottom - 2.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.ink_col);
        }
        return true;
    }

    return false;
}

} // namespace gili
