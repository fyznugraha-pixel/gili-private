#include "notch/notch_water_types.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <algorithm>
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

void draw_ws_text(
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

void draw_toggle_switch(ID2D1DeviceContext* dc, float x, float y, bool on, D2D1_COLOR_F accent, bool is_light, float alpha) {
    winrt::com_ptr<ID2D1SolidColorBrush> trk, wbr;
    D2D1_COLOR_F off_col = is_light ? D2D1::ColorF(0, 0, 0, 0.16f * alpha) : D2D1::ColorF(1, 1, 1, 0.20f * alpha);
    dc->CreateSolidColorBrush(on ? accent : off_col, trk.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), wbr.put());
    if (trk) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + 38.0f, y + 22.0f), 11.0f, 11.0f), trk.get());
    if (wbr) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(on ? (x + 27.0f) : (x + 11.0f), y + 11.0f), 8.5f, 8.5f), wbr.get());
}

void draw_arc_ring(ID2D1DeviceContext* dc, float cx, float cy, float r, float pct, D2D1_COLOR_F fg, D2D1_COLOR_F trk, float stroke_w) {
    winrt::com_ptr<ID2D1SolidColorBrush> tbr, fbr;
    dc->CreateSolidColorBrush(trk, tbr.put());
    dc->CreateSolidColorBrush(fg, fbr.put());
    if (tbr) dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), tbr.get(), stroke_w);
    float ratio = std::clamp(pct / 100.0f, 0.0f, 1.0f);
    if (ratio <= 0.01f || !fbr) return;
    if (ratio >= 0.995f) {
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), fbr.get(), stroke_w);
        return;
    }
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
    winrt::com_ptr<ID2D1StrokeStyle> round_cap;
    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    factory->CreateStrokeStyle(sp, nullptr, 0, round_cap.put());
    dc->DrawGeometry(geo.get(), fbr.get(), stroke_w, round_cap.get());
}

} // namespace

void draw_notch_water_subview(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& cr,
    const NotchWaterState& st,
    const NotchWaterInteraction& inter,
    bool is_light,
    float alpha
) {
    float l = cr.left + 26.0f;
    float rt = cr.right - 26.0f;
    float top = cr.top + 2.0f;
    float bot = cr.bottom - 3.0f;

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.32f, 0.36f, 0.44f, alpha) : D2D1::ColorF(0.65f, 0.67f, 0.72f, alpha);
    D2D1_COLOR_F accent = D2D1::ColorF(0.220f, 0.741f, 0.973f, alpha);
    D2D1_COLOR_F orange = D2D1::ColorF(0.984f, 0.573f, 0.235f, alpha);
    D2D1_COLOR_F emerald = D2D1::ColorF(0.204f, 0.827f, 0.600f, alpha);
    D2D1_COLOR_F coral = D2D1::ColorF(1.0f, 0.608f, 0.561f, alpha);

    winrt::com_ptr<ID2D1SolidColorBrush> btn_bg, card_bg, card_brd, tab_bg, tab_act, accent_br, orange_br,
        orange_tint, sky_tint, line_bg, red_bg, red_br;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha), btn_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), card_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.11f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), card_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(1, 1, 1, 0.07f * alpha), tab_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.18f * alpha), tab_act.put());
    dc->CreateSolidColorBrush(accent, accent_br.put());
    dc->CreateSolidColorBrush(orange, orange_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.984f, 0.573f, 0.235f, 0.16f * alpha), orange_tint.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.741f, 0.973f, 0.16f * alpha), sky_tint.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), line_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.42f, 0.35f, 0.12f * alpha), red_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.86f, 0.15f, 0.15f, alpha), red_br.put());

    // Common Back Circle
    D2D1_RECT_F back_rc = D2D1::RectF(l, top, l + 26.0f, top + 26.0f);
    if (btn_bg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(l + 13.0f, top + 13.0f), 13.0f, 13.0f), btn_bg.get());
    draw_lucide_icon(dc, LucideIcon::ChevronLeft, l + 13.0f, top + 13.0f, 14.0f, fg, 2.0f);

    // =========================================================================
    // SUB-VIEW 1: STREAK (1:1 WaterStreakView.tsx)
    // =========================================================================
    if (st.sub_view == NotchWaterSubView::Streak) {
        draw_ws_text(dc, dwrite, trw(L"Streak Hidrasi", L"Hydration Streak"), 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(l, top, rt, top + 26.0f), fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_ws_text(dc, dwrite, std::wstring(trw(L"Rekor ", L"Record ")) + std::to_wstring(st.best_streak) + trw(L"h  \u00B7  Jeda ", L"d  \u00B7  Freeze ") + std::to_wstring(st.freeze_count),
            10.2f, DWRITE_FONT_WEIGHT_MEDIUM, D2D1::RectF(rt - 140.0f, top, rt, top + 26.0f), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

        float cy = (top + 32.0f + bot) * 0.5f;
        // Left: Flame Aura + Big Streak Number
        float fcx = l + 42.0f;
        if (orange_tint) {
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fcx, cy), 34.0f, 34.0f), orange_tint.get());
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fcx, cy), 22.0f, 22.0f), orange_tint.get());
        }
        draw_lucide_icon(dc, LucideIcon::Flame, fcx, cy, 34.0f, orange, 2.2f);
        draw_ws_text(dc, dwrite, std::to_wstring(st.current_streak), 40.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(fcx + 40.0f, cy - 28.0f, l + 175.0f, cy + 12.0f), fg);
        draw_ws_text(dc, dwrite, trw(L"hari berturut", L"consecutive days"), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(fcx + 40.0f, cy + 12.0f, l + 175.0f, cy + 28.0f), sub);

        // Right: 7-Day Row + Scrollable Checkpoints
        float rl = l + 184.0f;
        float rtop = top + 38.0f;
        float col_w = (rt - rl) / 7.0f;
        float dot_y = rtop + 12.0f;
        winrt::com_ptr<ID2D1Factory> lfac;
        dc->GetFactory(lfac.put());
        winrt::com_ptr<ID2D1StrokeStyle> lcap;
        if (lfac) {
            D2D1_STROKE_STYLE_PROPERTIES lsp = D2D1::StrokeStyleProperties(
                D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
            lfac->CreateStrokeStyle(lsp, nullptr, 0, lcap.put());
        }
        if (line_bg) dc->DrawLine(D2D1::Point2F(rl + col_w * 0.5f, dot_y), D2D1::Point2F(rt - col_w * 0.5f, dot_y), line_bg.get(), 2.0f, lcap.get());
        if (orange_br) dc->DrawLine(D2D1::Point2F(rl + col_w * 0.5f, dot_y), D2D1::Point2F(rl + col_w * 5.5f, dot_y), orange_br.get(), 2.0f, lcap.get());

        const wchar_t* dlabels[7] = { trw(L"Sen", L"Mon"), trw(L"Sel", L"Tue"), trw(L"Rab", L"Wed"), trw(L"Kam", L"Thu"), trw(L"Jum", L"Fri"), trw(L"Sab", L"Sat"), trw(L"Hari ini", L"Today") };
        for (int i = 0; i < 7; ++i) {
            float dx = rl + col_w * (static_cast<float>(i) + 0.5f);
            if (i == 6) {
                D2D1_COLOR_F ring_trk = is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.18f * alpha);
                draw_arc_ring(dc, dx, dot_y, 10.0f, static_cast<float>(water_today_percent(st)), orange, ring_trk, 2.8f);
            } else {
                bool ach = (st.week_ml[static_cast<size_t>(i)] >= st.settings.daily_target_ml * st.settings.streak_threshold_pct / 100);
                dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dx, dot_y), 5.0f, 5.0f), ach ? orange_br.get() : tab_act.get());
            }
            draw_ws_text(dc, dwrite, dlabels[i], 9.2f, i == 6 ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(dx - 20.0f, dot_y + 13.0f, dx + 20.0f, dot_y + 27.0f), i == 6 ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        }

        // Checkpoints Box
        D2D1_RECT_F cp_box = D2D1::RectF(rl, bot - 54.0f, rt, bot);
        if (btn_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(cp_box, 12.0f, 12.0f), btn_bg.get());
        draw_lucide_icon(dc, LucideIcon::Flame, cp_box.left + 14.0f, cp_box.top + 11.0f, 10.5f, orange, 2.0f);
        draw_ws_text(dc, dwrite, trw(L"PENCAPAIAN", L"CHECKPOINTS"), 9.0f, DWRITE_FONT_WEIGHT_BOLD,
            D2D1::RectF(cp_box.left + 23.0f, cp_box.top + 4.0f, cp_box.left + 120.0f, cp_box.top + 18.0f), orange);
        int next_cp = 10;
        const int cps[10] = { 3, 10, 30, 50, 100, 150, 200, 250, 300, 365 };
        for (int v : cps) if (v > st.current_streak) { next_cp = v; break; }
        draw_ws_text(dc, dwrite, std::to_wstring(std::max(0, next_cp - st.current_streak)) + trw(L"h lagi ke ", L"d left to ") + std::to_wstring(next_cp),
            9.5f, DWRITE_FONT_WEIGHT_BOLD, D2D1::RectF(cp_box.right - 120.0f, cp_box.top + 4.0f, cp_box.right - 10.0f, cp_box.top + 18.0f), orange, DWRITE_TEXT_ALIGNMENT_TRAILING);

        D2D1_RECT_F sl_btn = D2D1::RectF(cp_box.left + 8.0f, cp_box.top + 23.0f, cp_box.left + 28.0f, cp_box.bottom - 7.0f);
        D2D1_RECT_F sr_btn = D2D1::RectF(cp_box.right - 28.0f, cp_box.top + 23.0f, cp_box.right - 8.0f, cp_box.bottom - 7.0f);
        if (orange_tint) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(sl_btn, 6.0f, 6.0f), orange_tint.get());
            dc->FillRoundedRectangle(D2D1::RoundedRect(sr_btn, 6.0f, 6.0f), orange_tint.get());
        }
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, (sl_btn.left + sl_btn.right) * 0.5f, (sl_btn.top + sl_btn.bottom) * 0.5f, 12.0f, orange, 2.2f);
        draw_lucide_icon(dc, LucideIcon::ChevronRight, (sr_btn.left + sr_btn.right) * 0.5f, (sr_btn.top + sr_btn.bottom) * 0.5f, 12.0f, orange, 2.2f);

        D2D1_RECT_F cp_clip = D2D1::RectF(sl_btn.right + 4.0f, cp_box.top + 22.0f, sr_btn.left - 4.0f, cp_box.bottom - 6.0f);
        dc->PushAxisAlignedClip(cp_clip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        float cx = cp_clip.left - st.streak_scroll_x;
        for (int v : cps) {
            bool ach = (st.current_streak >= v);
            bool nxt = (v == next_cp);
            D2D1_RECT_F pill = D2D1::RectF(cx, cp_clip.top + 1.0f, cx + 68.0f, cp_clip.bottom - 1.0f);
            if (nxt && orange_tint && orange_br) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(pill, 7.0f, 7.0f), orange_tint.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(pill, 7.0f, 7.0f), orange_br.get(), 1.0f);
            } else if (ach && orange_tint) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(pill, 7.0f, 7.0f), orange_tint.get());
            } else if (card_bg && card_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(pill, 7.0f, 7.0f), card_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(pill, 7.0f, 7.0f), card_brd.get(), 1.0f);
            }
            float pcy = (pill.top + pill.bottom) * 0.5f;
            draw_lucide_icon(dc, ach ? LucideIcon::Flame : (nxt ? LucideIcon::Clock : LucideIcon::Lock),
                pill.left + 11.0f, pcy, 9.5f, (ach || nxt) ? orange : sub, 2.0f);
            draw_ws_text(dc, dwrite, std::to_wstring(v) + trw(L"h", L"d") + (ach ? L" \u2713" : L""), 9.8f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(pill.left + 19.0f, pill.top, pill.right - 4.0f, pill.bottom), ach ? emerald : (nxt ? orange : sub));
            cx += 74.0f;
        }
        dc->PopAxisAlignedClip();
        return;
    }

    // =========================================================================
    // SUB-VIEW 2: HISTORY (1:1 WaterHistoryView.tsx — Weekly Chart + Daily Logs)
    // =========================================================================
    if (st.sub_view == NotchWaterSubView::History) {
        D2D1_RECT_F seg = D2D1::RectF(l + 34.0f, top + 1.0f, l + 168.0f, top + 25.0f);
        if (tab_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(seg, 8.0f, 8.0f), tab_bg.get());
        D2D1_RECT_F t_wk = D2D1::RectF(seg.left + 2.0f, seg.top + 2.0f, seg.left + 66.0f, seg.bottom - 2.0f);
        D2D1_RECT_F t_lg = D2D1::RectF(seg.left + 68.0f, seg.top + 2.0f, seg.right - 2.0f, seg.bottom - 2.0f);
        if (!st.history_show_logs && tab_act) dc->FillRoundedRectangle(D2D1::RoundedRect(t_wk, 6.0f, 6.0f), tab_act.get());
        if (st.history_show_logs && tab_act) dc->FillRoundedRectangle(D2D1::RoundedRect(t_lg, 6.0f, 6.0f), tab_act.get());
        draw_ws_text(dc, dwrite, trw(L"Minggu", L"Week"), 10.8f, DWRITE_FONT_WEIGHT_MEDIUM, t_wk, !st.history_show_logs ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_ws_text(dc, dwrite, trw(L"Catatan", L"Today Logs"), 10.8f, DWRITE_FONT_WEIGHT_MEDIUM, t_lg, st.history_show_logs ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);

        D2D1_RECT_F set_btn = D2D1::RectF(rt - 26.0f, top, rt, top + 26.0f);
        if (btn_bg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rt - 13.0f, top + 13.0f), 13.0f, 13.0f), btn_bg.get());
        draw_lucide_icon(dc, LucideIcon::SlidersHorizontal, rt - 13.0f, top + 13.0f, 13.0f, fg, 2.0f);

        float btop = top + 34.0f;
        // Left Column: 3 Metrics Cards
        float lw = 186.0f;
        int sum_wk = 0, met_cnt = 0;
        for (int v : st.week_ml) {
            sum_wk += v;
            if (v >= st.settings.daily_target_ml) ++met_cnt;
        }
        char avg_b[24]{}, tot_b[24]{};
        std::snprintf(avg_b, sizeof(avg_b), "%.1f L", (static_cast<double>(sum_wk) / 7.0) / 1000.0);
        std::snprintf(tot_b, sizeof(tot_b), "%.1f L", static_cast<double>(sum_wk) / 1000.0);

        const wchar_t* mkeys[3] = { trw(L"Rata Harian", L"Daily Avg"), trw(L"Target Capai", L"Target Met"), trw(L"Total Pekan", L"Weekly Total") };
        std::wstring mvals[3] = { to_wide(avg_b), std::to_wstring(met_cnt) + trw(L" / 7 hari", L" / 7 days"), to_wide(tot_b) };
        float mh = (bot - btop - 12.0f) / 3.0f;
        for (int i = 0; i < 3; ++i) {
            D2D1_RECT_F mc = D2D1::RectF(l, btop + static_cast<float>(i) * (mh + 6.0f), l + lw, btop + static_cast<float>(i) * (mh + 6.0f) + mh);
            if (card_bg && card_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(mc, 10.0f, 10.0f), card_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(mc, 10.0f, 10.0f), card_brd.get(), 1.0f);
            }
            draw_ws_text(dc, dwrite, mkeys[i], 10.2f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(mc.left + 10.0f, mc.top, mc.left + 94.0f, mc.bottom), sub);
            draw_ws_text(dc, dwrite, mvals[i], 12.5f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(mc.left + 90.0f, mc.top, mc.right - 10.0f, mc.bottom), fg, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }

        // Right Column: Weekly Bar Chart OR Today's Drink Logs
        D2D1_RECT_F rbox = D2D1::RectF(l + lw + 14.0f, btop, rt, bot);
        if (card_bg && card_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(rbox, 12.0f, 12.0f), card_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(rbox, 12.0f, 12.0f), card_brd.get(), 1.0f);
        }
        if (!st.history_show_logs) {
            float inner_l = rbox.left + 14.0f, inner_r = rbox.right - 14.0f;
            float inner_t = rbox.top + 12.0f, inner_b = rbox.bottom - 22.0f;
            int max_v = std::max(st.settings.daily_target_ml + 400, 3000);
            float tgt_y = inner_b - (static_cast<float>(st.settings.daily_target_ml) / static_cast<float>(max_v)) * (inner_b - inner_t);
            winrt::com_ptr<ID2D1StrokeStyle> dashed;
            winrt::com_ptr<ID2D1Factory> factory;
            dc->GetFactory(factory.put());
            if (factory) {
                D2D1_STROKE_STYLE_PROPERTIES dp = D2D1::StrokeStyleProperties();
                dp.dashStyle = D2D1_DASH_STYLE_DASH;
                factory->CreateStrokeStyle(dp, nullptr, 0, dashed.put());
            }
            if (card_brd) dc->DrawLine(D2D1::Point2F(inner_l, tgt_y), D2D1::Point2F(inner_r, tgt_y), card_brd.get(), 1.0f, dashed.get());

            float slot = (inner_r - inner_l) / 7.0f;
            const wchar_t* dls[7] = { trw(L"Sen", L"Mon"), trw(L"Sel", L"Tue"), trw(L"Rab", L"Wed"), trw(L"Kam", L"Thu"), trw(L"Jum", L"Fri"), trw(L"Sab", L"Sat"), trw(L"Min", L"Sun") };
            for (int i = 0; i < 7; ++i) {
                float cx = inner_l + slot * (static_cast<float>(i) + 0.5f);
                int v = st.week_ml[static_cast<size_t>(i)];
                float bh = std::clamp((static_cast<float>(v) / static_cast<float>(max_v)) * (inner_b - inner_t), 4.0f, inner_b - inner_t);
                bool met = (v >= st.settings.daily_target_ml);
                dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - 12.0f, inner_b - bh, cx + 12.0f, inner_b), 5.0f, 5.0f),
                    met ? accent_br.get() : sky_tint.get());
                draw_ws_text(dc, dwrite, dls[i], 9.5f, i == 6 ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                    D2D1::RectF(cx - 18.0f, inner_b + 3.0f, cx + 18.0f, rbox.bottom - 3.0f), i == 6 ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        } else {
            D2D1_RECT_F list_rc = D2D1::RectF(rbox.left + 8.0f, rbox.top + 6.0f, rbox.right - 8.0f, rbox.bottom - 32.0f);
            dc->PushAxisAlignedClip(list_rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            float y = list_rc.top - st.history_logs_scroll_y;
            for (const auto& rec : st.today_records) {
                char tb[16]{};
                std::snprintf(tb, sizeof(tb), "%02d:%02d", rec.hour, rec.minute);
                draw_ws_text(dc, dwrite, to_wide(tb), 10.5f, DWRITE_FONT_WEIGHT_NORMAL,
                    D2D1::RectF(list_rc.left + 4.0f, y, list_rc.left + 44.0f, y + 24.0f), sub);
                draw_lucide_icon(dc, LucideIcon::Droplet, list_rc.left + 54.0f, y + 12.0f, 11.0f, accent, 2.0f);
                draw_ws_text(dc, dwrite, std::to_wstring(rec.amount_ml) + L" ml", 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(list_rc.left + 66.0f, y, list_rc.right - 32.0f, y + 24.0f), fg);
                draw_lucide_icon(dc, LucideIcon::Trash2, list_rc.right - 14.0f, y + 12.0f, 11.0f, coral, 2.0f);
                y += 26.0f;
            }
            dc->PopAxisAlignedClip();
            D2D1_RECT_F add_rc = D2D1::RectF(rbox.left + 8.0f, rbox.bottom - 28.0f, rbox.right - 8.0f, rbox.bottom - 5.0f);
            if (card_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(add_rc, 8.0f, 8.0f), card_brd.get(), 1.0f);
            draw_ws_text(dc, dwrite, trw(L"+ Tambah manual (+250 ml)", L"+ Add manual (+250 ml)"), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, add_rc, sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        return;
    }

    // =========================================================================
    // SUB-VIEW 3: SETTINGS (1:1 WaterSettingsView.tsx — General | Reminders | Streak & Data)
    // =========================================================================
    draw_ws_text(dc, dwrite, trw(L"Setelan Air", L"Water Settings"), 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(l + 34.0f, top, l + 165.0f, top + 26.0f), fg);

    D2D1_RECT_F sbar = D2D1::RectF(rt - 268.0f, top + 1.0f, rt, top + 25.0f);
    if (tab_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(sbar, 8.0f, 8.0f), tab_bg.get());
    const wchar_t* slbls[3] = { trw(L"Umum", L"General"), trw(L"Pengingat", L"Reminders"), L"Streak & Data" };
    float sw_tab = (sbar.right - sbar.left - 4.0f) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        D2D1_RECT_F tr = D2D1::RectF(sbar.left + 2.0f + sw_tab * static_cast<float>(i), sbar.top + 2.0f, sbar.left + 2.0f + sw_tab * static_cast<float>(i + 1), sbar.bottom - 2.0f);
        bool act = (static_cast<int>(st.settings_tab) == i);
        if (act && tab_act) dc->FillRoundedRectangle(D2D1::RoundedRect(tr, 6.0f, 6.0f), tab_act.get());
        draw_ws_text(dc, dwrite, slbls[i], 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, tr, act ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    D2D1_RECT_F scard = D2D1::RectF(l, top + 34.0f, rt, bot);
    if (card_bg && card_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(scard, 14.0f, 14.0f), card_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(scard, 14.0f, 14.0f), card_brd.get(), 1.0f);
    }

    float rh = (scard.bottom - scard.top) / 3.0f;
    for (int i = 1; i < 3; ++i) {
        float ly = scard.top + rh * static_cast<float>(i);
        if (card_brd) dc->DrawLine(D2D1::Point2F(scard.left, ly), D2D1::Point2F(scard.right, ly), card_brd.get(), 1.0f);
    }

    auto draw_row_label = [&](int idx, const wchar_t* title, const wchar_t* desc) {
        float ry = scard.top + rh * static_cast<float>(idx);
        draw_ws_text(dc, dwrite, title, 12.2f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(scard.left + 14.0f, ry + 5.0f, scard.left + 290.0f, ry + 22.0f), fg);
        draw_ws_text(dc, dwrite, desc, 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(scard.left + 14.0f, ry + 22.0f, scard.left + 320.0f, ry + rh - 5.0f), sub);
    };

    if (st.settings_tab == NotchWaterSettingsTab::General) {
        draw_row_label(0, trw(L"Target Harian", L"Daily Target"), trw(L"Disarankan 2.0 - 3.0 L per hari", L"Recommended 2.0 - 3.0 L per day"));
        D2D1_RECT_F stp = D2D1::RectF(scard.right - 144.0f, scard.top + (rh - 30.0f) * 0.5f, scard.right - 14.0f, scard.top + (rh + 30.0f) * 0.5f);
        if (btn_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(stp, 15.0f, 15.0f), btn_bg.get());
        draw_ws_text(dc, dwrite, L"\u2212", 14.0f, DWRITE_FONT_WEIGHT_BOLD, D2D1::RectF(stp.left, stp.top, stp.left + 30.0f, stp.bottom), fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_ws_text(dc, dwrite, L"+", 14.0f, DWRITE_FONT_WEIGHT_BOLD, D2D1::RectF(stp.right - 30.0f, stp.top, stp.right, stp.bottom), fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        char tb[24]{}; std::snprintf(tb, sizeof(tb), "%.1f L", static_cast<double>(st.settings.daily_target_ml) / 1000.0);
        draw_ws_text(dc, dwrite, to_wide(tb), 12.5f, DWRITE_FONT_WEIGHT_BOLD, stp, fg, DWRITE_TEXT_ALIGNMENT_CENTER);

        draw_row_label(1, trw(L"Ukuran Gelas", L"Default Cup Size"), trw(L"Takaran cepat setiap klik Minum", L"Quick amount added on each Drink click"));
        const int cups[4] = { 150, 250, 350, 500 };
        float r1y = scard.top + rh + (rh - 26.0f) * 0.5f;
        float cx = scard.right - 14.0f;
        for (int i = 3; i >= 0; --i) {
            float pw = (i == 3) ? 58.0f : 44.0f;
            D2D1_RECT_F pr = D2D1::RectF(cx - pw, r1y, cx, r1y + 26.0f);
            bool sel = (st.settings.default_cup_ml == cups[i]);
            if (sel && sky_tint) dc->FillRoundedRectangle(D2D1::RoundedRect(pr, 13.0f, 13.0f), sky_tint.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(pr, 13.0f, 13.0f), sel ? accent_br.get() : card_brd.get(), 1.0f);
            draw_ws_text(dc, dwrite, std::to_wstring(cups[i]) + (i == 3 ? L" ml" : L""), 10.8f, DWRITE_FONT_WEIGHT_MEDIUM, pr, sel ? accent : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
            cx -= (pw + 6.0f);
        }

        draw_row_label(2, trw(L"Satuan Volume", L"Measurement Unit"), trw(L"Tampilkan volume dalam mililiter atau ons", L"Display volume in milliliters or ounces"));
        float r2y = scard.top + rh * 2.0f + (rh - 26.0f) * 0.5f;
        D2D1_RECT_F ubox = D2D1::RectF(scard.right - 98.0f, r2y, scard.right - 14.0f, r2y + 26.0f);
        if (tab_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(ubox, 8.0f, 8.0f), tab_bg.get());
        D2D1_RECT_F uml = D2D1::RectF(ubox.left + 2.0f, ubox.top + 2.0f, ubox.left + 41.0f, ubox.bottom - 2.0f);
        D2D1_RECT_F uoz = D2D1::RectF(ubox.left + 43.0f, ubox.top + 2.0f, ubox.right - 2.0f, ubox.bottom - 2.0f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(st.settings.unit_oz ? uoz : uml, 6.0f, 6.0f), tab_act.get());
        draw_ws_text(dc, dwrite, L"ml", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, uml, !st.settings.unit_oz ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_ws_text(dc, dwrite, L"oz", 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, uoz, st.settings.unit_oz ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else if (st.settings_tab == NotchWaterSettingsTab::Reminders) {
        draw_row_label(0, trw(L"Pengingat Minum", L"Drink Reminder"), trw(L"Tampilkan pengingat halus di Notch saat waktunya", L"Show gentle Notch reminder when due"));
        draw_toggle_switch(dc, scard.right - 52.0f, scard.top + (rh - 22.0f) * 0.5f, st.settings.reminder_enabled, accent, is_light, alpha);

        draw_row_label(1, trw(L"Interval Pengingat", L"Reminder Interval"), trw(L"Seberapa sering mengingatkan untuk minum", L"How often to remind you to hydrate"));
        const wchar_t* ivs[4] = { trw(L"1j", L"1h"), trw(L"1.5j", L"1.5h"), trw(L"2j", L"2h"), trw(L"3j", L"3h") };
        float r1y = scard.top + rh + (rh - 26.0f) * 0.5f;
        float cx = scard.right - 14.0f;
        for (int i = 3; i >= 0; --i) {
            D2D1_RECT_F pr = D2D1::RectF(cx - 42.0f, r1y, cx, r1y + 26.0f);
            bool sel = (st.settings.interval_idx == i);
            if (sel && sky_tint) dc->FillRoundedRectangle(D2D1::RoundedRect(pr, 13.0f, 13.0f), sky_tint.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(pr, 13.0f, 13.0f), sel ? accent_br.get() : card_brd.get(), 1.0f);
            draw_ws_text(dc, dwrite, ivs[i], 10.8f, DWRITE_FONT_WEIGHT_MEDIUM, pr, sel ? accent : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
            cx -= 48.0f;
        }

        draw_row_label(2, trw(L"Jangan Ganggu saat Fokus", L"Do Not Disturb on Focus"), trw(L"Jeda pengingat minum saat Pomodoro Fokus", L"Pause water reminders during Pomodoro Focus"));
        draw_toggle_switch(dc, scard.right - 52.0f, scard.top + rh * 2.0f + (rh - 22.0f) * 0.5f, st.settings.dnd_focus, accent, is_light, alpha);
    } else {
        draw_row_label(0, trw(L"Batas Streak", L"Streak Threshold"), trw(L"Target harian minimum untuk jaga streak", L"Minimum daily target required to keep streak"));
        int thr_ml = st.settings.daily_target_ml * st.settings.streak_threshold_pct / 100;
        D2D1_RECT_F badge = D2D1::RectF(scard.right - 122.0f, scard.top + (rh - 24.0f) * 0.5f, scard.right - 14.0f, scard.top + (rh + 24.0f) * 0.5f);
        if (orange_tint) dc->FillRoundedRectangle(D2D1::RoundedRect(badge, 12.0f, 12.0f), orange_tint.get());
        draw_ws_text(dc, dwrite, std::to_wstring(st.settings.streak_threshold_pct) + L"% \u00B7 " + std::to_wstring(thr_ml) + L" ml",
            10.8f, DWRITE_FONT_WEIGHT_BOLD, badge, orange, DWRITE_TEXT_ALIGNMENT_CENTER);

        draw_row_label(1, trw(L"Pakai Jeda Streak Otomatis", L"Auto-use Streak Freeze"), trw(L"Lindungi streak otomatis saat hari terlewat", L"Protect streak automatically on missed days"));
        draw_toggle_switch(dc, scard.right - 52.0f, scard.top + rh + (rh - 22.0f) * 0.5f, st.settings.auto_use_freeze, accent, is_light, alpha);

        draw_row_label(2, trw(L"Hapus Semua Riwayat", L"Clear All History"), trw(L"Reset seluruh catatan minum dan hitungan streak", L"Reset all hydration records and streak count"));
        float r2y = scard.top + rh * 2.0f + (rh - 28.0f) * 0.5f;
        if (st.confirm_reset) {
            D2D1_RECT_F b_ok = D2D1::RectF(scard.right - 110.0f, r2y, scard.right - 14.0f, r2y + 28.0f);
            D2D1_RECT_F b_no = D2D1::RectF(b_ok.left - 58.0f, r2y, b_ok.left - 6.0f, r2y + 28.0f);
            if (red_br) dc->FillRoundedRectangle(D2D1::RoundedRect(b_ok, 14.0f, 14.0f), red_br.get());
            draw_ws_text(dc, dwrite, trw(L"Ya, Hapus", L"Confirm Delete"), 10.5f, DWRITE_FONT_WEIGHT_BOLD, b_ok, D2D1::ColorF(1, 1, 1, alpha), DWRITE_TEXT_ALIGNMENT_CENTER);
            draw_ws_text(dc, dwrite, trw(L"Batal", L"Cancel"), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, b_no, sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            D2D1_RECT_F b_del = D2D1::RectF(scard.right - 98.0f, r2y, scard.right - 14.0f, r2y + 28.0f);
            if (red_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(b_del, 14.0f, 14.0f), red_bg.get());
            draw_lucide_icon(dc, LucideIcon::Trash2, b_del.left + 16.0f, r2y + 14.0f, 12.0f, coral, 2.0f);
            draw_ws_text(dc, dwrite, trw(L"Hapus...", L"Delete..."), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(b_del.left + 26.0f, b_del.top, b_del.right - 6.0f, b_del.bottom), coral);
        }
    }
    (void)inter;
}

NotchWaterHitResult hit_test_notch_water_subview(
    const D2D1_RECT_F& cr,
    const NotchWaterState& st,
    float x,
    float y
) {
    float l = cr.left + 26.0f;
    float rt = cr.right - 26.0f;
    float top = cr.top + 2.0f;
    float bot = cr.bottom - 3.0f;

    if (pt_in_rect(D2D1::RectF(l, top, l + 26.0f, top + 26.0f), x, y)) {
        return { NotchWaterHitZone::SubBackBtn, -1, 0.0f };
    }

    if (st.sub_view == NotchWaterSubView::Streak) {
        float rl = l + 184.0f;
        D2D1_RECT_F cp_box = D2D1::RectF(rl, bot - 54.0f, rt, bot);
        if (pt_in_rect(D2D1::RectF(cp_box.left + 8.0f, cp_box.top + 23.0f, cp_box.left + 28.0f, cp_box.bottom - 7.0f), x, y)) {
            return { NotchWaterHitZone::StreakScrollLeft, -1, 0.0f };
        }
        if (pt_in_rect(D2D1::RectF(cp_box.right - 28.0f, cp_box.top + 23.0f, cp_box.right - 8.0f, cp_box.bottom - 7.0f), x, y)) {
            return { NotchWaterHitZone::StreakScrollRight, -1, 0.0f };
        }
        return {};
    }

    if (st.sub_view == NotchWaterSubView::History) {
        D2D1_RECT_F seg = D2D1::RectF(l + 34.0f, top + 1.0f, l + 168.0f, top + 25.0f);
        if (pt_in_rect(D2D1::RectF(seg.left + 2.0f, seg.top + 2.0f, seg.left + 66.0f, seg.bottom - 2.0f), x, y)) {
            return { NotchWaterHitZone::HistoryTabWeek, 0, 0.0f };
        }
        if (pt_in_rect(D2D1::RectF(seg.left + 68.0f, seg.top + 2.0f, seg.right - 2.0f, seg.bottom - 2.0f), x, y)) {
            return { NotchWaterHitZone::HistoryTabMonth, 1, 0.0f };
        }
        if (pt_in_rect(D2D1::RectF(rt - 26.0f, top, rt, top + 26.0f), x, y)) {
            return { NotchWaterHitZone::HistoryOpenSettingsBtn, -1, 0.0f };
        }
        D2D1_RECT_F rbox = D2D1::RectF(l + 200.0f, top + 34.0f, rt, bot);
        if (st.history_show_logs) {
            if (pt_in_rect(D2D1::RectF(rbox.left + 8.0f, rbox.bottom - 28.0f, rbox.right - 8.0f, rbox.bottom - 5.0f), x, y)) {
                return { NotchWaterHitZone::HistoryAddManualBtn, -1, 0.0f };
            }
            D2D1_RECT_F list_rc = D2D1::RectF(rbox.left + 8.0f, rbox.top + 6.0f, rbox.right - 8.0f, rbox.bottom - 32.0f);
            if (pt_in_rect(list_rc, x, y)) {
                float ry = list_rc.top - st.history_logs_scroll_y;
                for (const auto& rec : st.today_records) {
                    if (y >= ry && y <= ry + 24.0f && x >= list_rc.right - 28.0f) {
                        return { NotchWaterHitZone::HistoryDeleteRecordBtn, rec.id, 0.0f };
                    }
                    ry += 26.0f;
                }
            }
        } else if (pt_in_rect(rbox, x, y)) {
            return { NotchWaterHitZone::HistoryDayBar, 6, 0.0f };
        }
        return {};
    }

    // Settings Sub-View
    D2D1_RECT_F sbar = D2D1::RectF(rt - 268.0f, top + 1.0f, rt, top + 25.0f);
    float sw_tab = (sbar.right - sbar.left - 4.0f) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        D2D1_RECT_F tr = D2D1::RectF(sbar.left + 2.0f + sw_tab * static_cast<float>(i), sbar.top + 2.0f, sbar.left + 2.0f + sw_tab * static_cast<float>(i + 1), sbar.bottom - 2.0f);
        if (pt_in_rect(tr, x, y)) {
            if (i == 0) return { NotchWaterHitZone::SettingsTabGeneral, 0, 0.0f };
            if (i == 1) return { NotchWaterHitZone::SettingsTabReminders, 1, 0.0f };
            return { NotchWaterHitZone::SettingsTabStreak, 2, 0.0f };
        }
    }

    D2D1_RECT_F scard = D2D1::RectF(l, top + 34.0f, rt, bot);
    float rh = (scard.bottom - scard.top) / 3.0f;
    if (st.settings_tab == NotchWaterSettingsTab::General) {
        D2D1_RECT_F stp = D2D1::RectF(scard.right - 144.0f, scard.top + (rh - 30.0f) * 0.5f, scard.right - 14.0f, scard.top + (rh + 30.0f) * 0.5f);
        if (pt_in_rect(D2D1::RectF(stp.left, stp.top, stp.left + 34.0f, stp.bottom), x, y)) return { NotchWaterHitZone::SetTargetMinus, -1, 0.0f };
        if (pt_in_rect(D2D1::RectF(stp.right - 34.0f, stp.top, stp.right, stp.bottom), x, y)) return { NotchWaterHitZone::SetTargetPlus, 1, 0.0f };

        float r1y = scard.top + rh + (rh - 26.0f) * 0.5f;
        float cx = scard.right - 14.0f;
        for (int i = 3; i >= 0; --i) {
            float pw = (i == 3) ? 58.0f : 44.0f;
            if (pt_in_rect(D2D1::RectF(cx - pw, r1y, cx, r1y + 26.0f), x, y)) return { NotchWaterHitZone::SetCupPreset, i, 0.0f };
            cx -= (pw + 6.0f);
        }
        float r2y = scard.top + rh * 2.0f + (rh - 26.0f) * 0.5f;
        D2D1_RECT_F ubox = D2D1::RectF(scard.right - 98.0f, r2y, scard.right - 14.0f, r2y + 26.0f);
        if (pt_in_rect(D2D1::RectF(ubox.left, ubox.top, ubox.left + 42.0f, ubox.bottom), x, y)) return { NotchWaterHitZone::SetUnitMl, 0, 0.0f };
        if (pt_in_rect(D2D1::RectF(ubox.left + 42.0f, ubox.top, ubox.right, ubox.bottom), x, y)) return { NotchWaterHitZone::SetUnitOz, 1, 0.0f };
    } else if (st.settings_tab == NotchWaterSettingsTab::Reminders) {
        if (pt_in_rect(D2D1::RectF(scard.right - 60.0f, scard.top, scard.right, scard.top + rh), x, y)) return { NotchWaterHitZone::SetReminderSwitch, 0, 0.0f };
        float r1y = scard.top + rh + (rh - 26.0f) * 0.5f;
        float cx = scard.right - 14.0f;
        for (int i = 3; i >= 0; --i) {
            if (pt_in_rect(D2D1::RectF(cx - 42.0f, r1y, cx, r1y + 26.0f), x, y)) return { NotchWaterHitZone::SetIntervalPreset, i, 0.0f };
            cx -= 48.0f;
        }
        if (pt_in_rect(D2D1::RectF(scard.right - 60.0f, scard.top + rh * 2.0f, scard.right, scard.bottom), x, y)) return { NotchWaterHitZone::SetDndFocusSwitch, 0, 0.0f };
    } else {
        if (pt_in_rect(D2D1::RectF(scard.right - 130.0f, scard.top, scard.right, scard.top + rh), x, y)) return { NotchWaterHitZone::SetThresholdSlider, 0, 0.0f };
        if (pt_in_rect(D2D1::RectF(scard.right - 60.0f, scard.top + rh, scard.right, scard.top + rh * 2.0f), x, y)) return { NotchWaterHitZone::SetFreezeSwitch, 0, 0.0f };
        float r2y = scard.top + rh * 2.0f + (rh - 28.0f) * 0.5f;
        if (st.confirm_reset) {
            D2D1_RECT_F b_ok = D2D1::RectF(scard.right - 110.0f, r2y, scard.right - 14.0f, r2y + 28.0f);
            D2D1_RECT_F b_no = D2D1::RectF(b_ok.left - 58.0f, r2y, b_ok.left - 6.0f, r2y + 28.0f);
            if (pt_in_rect(b_ok, x, y)) return { NotchWaterHitZone::SetClearConfirmBtn, 0, 0.0f };
            if (pt_in_rect(b_no, x, y)) return { NotchWaterHitZone::SetClearCancelBtn, 0, 0.0f };
        } else if (pt_in_rect(D2D1::RectF(scard.right - 98.0f, r2y, scard.right - 14.0f, r2y + 28.0f), x, y)) {
            return { NotchWaterHitZone::SetClearHistoryBtn, 0, 0.0f };
        }
    }
    return {};
}

} // namespace gili
