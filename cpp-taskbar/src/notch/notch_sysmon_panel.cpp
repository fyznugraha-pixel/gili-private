#include "notch/notch_sysmon_panel.h"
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

void draw_sys_text(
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
    DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
    winrt::com_ptr<IDWriteInlineObject> ell;
    if (SUCCEEDED(dwrite->CreateEllipsisTrimmingSign(fmt.get(), ell.put()))) {
        fmt->SetTrimming(&trim, ell.get());
    }
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(color, br.put()))) {
        dc->DrawText(text.c_str(), static_cast<UINT32>(text.size()), fmt.get(), rect, br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
}

void draw_sparkline(
    ID2D1DeviceContext* dc,
    const D2D1_RECT_F& area,
    const std::array<float, 20>& hist,
    D2D1_COLOR_F color,
    float stroke_w,
    float alpha
) {
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (!factory) return;

    float w = std::max(1.0f, area.right - area.left);
    float top_y = area.top + 3.0f;
    float bot_y = area.bottom - 2.0f;
    float range_y = std::max(1.0f, bot_y - top_y);

    winrt::com_ptr<ID2D1PathGeometry> line_geo, fill_geo;
    winrt::com_ptr<ID2D1GeometrySink> line_sink, fill_sink;
    if (FAILED(factory->CreatePathGeometry(line_geo.put())) || FAILED(line_geo->Open(line_sink.put()))) return;
    if (FAILED(factory->CreatePathGeometry(fill_geo.put())) || FAILED(fill_geo->Open(fill_sink.put()))) return;

    D2D1_POINT_2F pts[20]{};
    for (size_t i = 0; i < 20; ++i) {
        float x = area.left + (static_cast<float>(i) / 19.0f) * w;
        float v = std::clamp(hist[i], 0.0f, 100.0f);
        float y = bot_y - (v / 100.0f) * range_y;
        pts[i] = D2D1::Point2F(x, y);
    }

    line_sink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_HOLLOW);
    for (size_t i = 1; i < 20; ++i) line_sink->AddLine(pts[i]);
    line_sink->EndFigure(D2D1_FIGURE_END_OPEN);
    line_sink->Close();

    fill_sink->BeginFigure(D2D1::Point2F(area.left, bot_y), D2D1_FIGURE_BEGIN_FILLED);
    for (size_t i = 0; i < 20; ++i) fill_sink->AddLine(pts[i]);
    fill_sink->AddLine(D2D1::Point2F(area.right, bot_y));
    fill_sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    fill_sink->Close();

    D2D1_COLOR_F fill_col = color;
    fill_col.a = 0.16f * alpha;
    winrt::com_ptr<ID2D1SolidColorBrush> fill_br, line_br;
    dc->CreateSolidColorBrush(fill_col, fill_br.put());
    dc->CreateSolidColorBrush(color, line_br.put());

    winrt::com_ptr<ID2D1StrokeStyle> round_st;
    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    factory->CreateStrokeStyle(sp, nullptr, 0, round_st.put());

    if (fill_br) dc->FillGeometry(fill_geo.get(), fill_br.get());
    if (line_br) dc->DrawGeometry(line_geo.get(), line_br.get(), stroke_w, round_st.get());
}

struct SysMonRects {
    D2D1_RECT_F tab_bar{};
    D2D1_RECT_F tab_btns[5]{};
    D2D1_RECT_F cards[4]{}; // 0:CPU, 1:GPU, 2:Wi-Fi, 3:Memory
    D2D1_RECT_F detail_chart{};
    D2D1_RECT_F detail_stats{};
    D2D1_RECT_F detail_bottom{};
};

SysMonRects compute_sysmon_rects(const D2D1_RECT_F& cr) {
    SysMonRects r{};
    float l = cr.left + 22.0f;
    float rt = cr.right - 22.0f;
    float ty = cr.top + 3.0f;
    r.tab_bar = D2D1::RectF(l, ty, rt, ty + 26.0f);
    float tw = (rt - l - 4.0f) / 5.0f;
    for (int i = 0; i < 5; ++i) {
        r.tab_btns[i] = D2D1::RectF(l + 2.0f + tw * static_cast<float>(i), ty + 2.0f, l + 2.0f + tw * static_cast<float>(i + 1), ty + 24.0f);
    }

    float body_top = r.tab_bar.bottom + 7.0f;
    float body_bot = cr.bottom - 4.0f;
    float mid_x = (l + rt) * 0.5f;
    float mid_y = (body_top + body_bot) * 0.5f;
    float gap = 7.0f;
    r.cards[0] = D2D1::RectF(l, body_top, mid_x - gap * 0.5f, mid_y - gap * 0.5f);
    r.cards[1] = D2D1::RectF(mid_x + gap * 0.5f, body_top, rt, mid_y - gap * 0.5f);
    r.cards[2] = D2D1::RectF(l, mid_y + gap * 0.5f, mid_x - gap * 0.5f, body_bot);
    r.cards[3] = D2D1::RectF(mid_x + gap * 0.5f, mid_y + gap * 0.5f, rt, body_bot);

    float bot_h = 34.0f;
    float top_bot = body_bot - bot_h - 6.0f;
    float split_x = l + (rt - l) * 0.615f;
    r.detail_chart = D2D1::RectF(l, body_top, split_x - 4.0f, top_bot);
    r.detail_stats = D2D1::RectF(split_x + 4.0f, body_top, rt, top_bot);
    r.detail_bottom = D2D1::RectF(l, top_bot + 6.0f, rt, body_bot);
    return r;
}

uint64_t ft_to_u64(const FILETIME& ft) {
    return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) | static_cast<uint64_t>(ft.dwLowDateTime);
}

void push_hist(std::array<float, 20>& h, float val) {
    for (size_t i = 0; i + 1 < h.size(); ++i) h[i] = h[i + 1];
    h.back() = std::clamp(val, 0.0f, 100.0f);
}

} // namespace

void sysmon_sample_live_tick(NotchSysMonState& st) {
    ++st.tick_counter;

    // Live Windows Memory telemetry
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms) && ms.ullTotalPhys > 0) {
        double total_gb = static_cast<double>(ms.ullTotalPhys) / (1024.0 * 1024.0 * 1024.0);
        double avail_gb = static_cast<double>(ms.ullAvailPhys) / (1024.0 * 1024.0 * 1024.0);
        st.mem_total_gb = static_cast<float>(std::round(total_gb * 10.0) / 10.0);
        st.mem_used_gb = static_cast<float>(std::round((total_gb - avail_gb) * 10.0) / 10.0);
        st.mem_usage = static_cast<int>(ms.dwMemoryLoad);
    }

    // Live Windows CPU usage via GetSystemTimes delta
    FILETIME ft_idle{}, ft_kernel{}, ft_user{};
    if (GetSystemTimes(&ft_idle, &ft_kernel, &ft_user)) {
        uint64_t idle = ft_to_u64(ft_idle);
        uint64_t kernel = ft_to_u64(ft_kernel);
        uint64_t user = ft_to_u64(ft_user);
        if (st.has_prev_cpu_sample) {
            uint64_t d_idle = idle - st.prev_idle_time;
            uint64_t d_total = (kernel - st.prev_kernel_time) + (user - st.prev_user_time);
            if (d_total > 0) {
                double pct = (1.0 - static_cast<double>(d_idle) / static_cast<double>(d_total)) * 100.0;
                st.cpu_usage = std::clamp(static_cast<int>(std::round(pct)), 1, 100);
            }
        }
        st.prev_idle_time = idle;
        st.prev_kernel_time = kernel;
        st.prev_user_time = user;
        st.has_prev_cpu_sample = true;
    }

    if (!st.has_live_rust_metrics) {
        for (size_t i = 0; i < st.cpu_cores.size(); ++i) {
            st.cpu_cores[i] = st.cpu_usage;
        }
    }

    push_hist(st.cpu_hist, static_cast<float>(st.cpu_usage));
    push_hist(st.gpu_hist, static_cast<float>(st.gpu_usage));
    push_hist(st.wifi_hist, static_cast<float>(st.wifi_usage));
    push_hist(st.mem_hist, static_cast<float>(st.mem_usage));
}

void draw_notch_sysmon_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchSysMonState& st,
    const NotchSysInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    SysMonRects rc = compute_sysmon_rects(content_rect);
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.08f, 0.10f, 0.14f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.32f, 0.36f, 0.44f, alpha) : D2D1::ColorF(0.631f, 0.631f, 0.667f, alpha);
    D2D1_COLOR_F c_cpu = D2D1::ColorF(0.220f, 0.510f, 0.965f, alpha);   // #3882F6
    D2D1_COLOR_F c_gpu = D2D1::ColorF(0.655f, 0.545f, 0.980f, alpha);   // #A78BFA
    D2D1_COLOR_F c_wifi = D2D1::ColorF(0.204f, 0.765f, 0.627f, alpha);  // #34C3A0
    D2D1_COLOR_F c_mem = D2D1::ColorF(0.961f, 0.710f, 0.192f, alpha);   // #F5B531

    winrt::com_ptr<ID2D1SolidColorBrush> bar_bg, bar_brd, active_tab_br, card_bg, card_hov, card_brd, track_br;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(0.071f, 0.071f, 0.086f, alpha), bar_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.06f * alpha), bar_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(1, 1, 1, 0.88f * alpha) : D2D1::ColorF(0.165f, 0.165f, 0.192f, alpha), active_tab_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.045f * alpha) : D2D1::ColorF(0.063f, 0.063f, 0.082f, alpha), card_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.085f * alpha) : D2D1::ColorF(0.082f, 0.082f, 0.108f, alpha), card_hov.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.11f * alpha) : D2D1::ColorF(0.118f, 0.118f, 0.145f, alpha), card_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(0.114f, 0.114f, 0.145f, alpha), track_br.put());

    // 1. Sub-tab Selector Bar (Summary | CPU | GPU | Wi-Fi | Memory)
    if (bar_bg && bar_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.tab_bar, 10.0f, 10.0f), bar_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.tab_bar, 10.0f, 10.0f), bar_brd.get(), 1.0f);
    }
    const wchar_t* tab_labels[5] = { trw(L"Ringkas", L"Summary"), L"CPU", L"GPU", L"Wi-Fi", trw(L"Memori", L"Memory") };
    const D2D1_COLOR_F tab_dots[5] = { D2D1::ColorF(0, 0, 0, 0), c_cpu, c_gpu, c_wifi, c_mem };
    for (int i = 0; i < 5; ++i) {
        bool active = (static_cast<int>(st.sub_tab) == i);
        if (active && active_tab_br) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(rc.tab_btns[i], 8.0f, 8.0f), active_tab_br.get());
        }
        float cx = (rc.tab_btns[i].left + rc.tab_btns[i].right) * 0.5f;
        float cy = (rc.tab_btns[i].top + rc.tab_btns[i].bottom) * 0.5f;
        if (i > 0) {
            winrt::com_ptr<ID2D1SolidColorBrush> db;
            dc->CreateSolidColorBrush(tab_dots[i], db.put());
            float dot_x = cx - (i == 4 ? 26.0f : 18.0f);
            if (db) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dot_x, cy), 3.0f, 3.0f), db.get());
            draw_sys_text(dc, dwrite, tab_labels[i], 10.8f, active ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(dot_x + 7.0f, rc.tab_btns[i].top, rc.tab_btns[i].right, rc.tab_btns[i].bottom),
                active ? fg : sub, DWRITE_TEXT_ALIGNMENT_LEADING);
        } else {
            draw_sys_text(dc, dwrite, tab_labels[i], 10.8f, active ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM,
                rc.tab_btns[i], active ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    }

    // 2. Summary View (2x2 Grid)
    if (st.sub_tab == NotchSysSubTab::Summary) {
        char b0[64]{}, b1[64]{}, b2[64]{}, b3[64]{};
        std::snprintf(b0, sizeof(b0), "%.1f GHz \u00B7 %d\u00B0C", st.cpu_speed_ghz, st.cpu_temp_c);
        std::snprintf(b1, sizeof(b1), "%d\u00B0C \u00B7 %.1f GB VRAM", st.gpu_temp_c, st.gpu_vram_gb);
        std::snprintf(b2, sizeof(b2), "\u2191 %.1f \u00B7 %d ms", st.wifi_up_mbps, st.ping_ms);
        std::snprintf(b3, sizeof(b3), "%.1f / %.1f GB", st.mem_used_gb, st.mem_total_gb);

        char v2[32]{};
        std::snprintf(v2, sizeof(v2), "%.1f", st.wifi_down_mbps);

        auto draw_card = [&](int idx, LucideIcon icon, const wchar_t* title, const std::string& right_sub,
                             const std::wstring& big_val, const wchar_t* unit, int bar_pct,
                             const std::array<float, 20>& hist, D2D1_COLOR_F accent, bool hovered) {
            const D2D1_RECT_F& c = rc.cards[idx];
            if (card_bg && card_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(c, 15.0f, 15.0f), (hovered && card_hov) ? card_hov.get() : card_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(c, 15.0f, 15.0f), card_brd.get(), 1.0f);
            }
            // Top header row
            D2D1_COLOR_F tint = accent; tint.a = 0.16f * alpha;
            winrt::com_ptr<ID2D1SolidColorBrush> tbr, abr;
            dc->CreateSolidColorBrush(tint, tbr.put());
            dc->CreateSolidColorBrush(accent, abr.put());
            float icx = c.left + 19.0f;
            float icy = c.top + 15.0f;
            if (tbr) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(icx, icy), 9.0f, 9.0f), tbr.get());
            draw_lucide_icon(dc, icon, icx, icy, 11.0f, accent, 2.0f);
            draw_sys_text(dc, dwrite, title, 11.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(c.left + 33.0f, c.top + 6.0f, c.left + 100.0f, c.top + 24.0f), fg);
            draw_sys_text(dc, dwrite, to_wide(right_sub), 9.8f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(c.left + 96.0f, c.top + 6.0f, c.right - 11.0f, c.top + 24.0f), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

            // Middle row: big value + sparkline
            float mid_top = c.top + 24.0f;
            float mid_bot = c.bottom - 12.0f;
            draw_sys_text(dc, dwrite, big_val, 18.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(c.left + 12.0f, mid_top, c.left + 64.0f, mid_bot), fg);
            float unit_x = c.left + 12.0f + static_cast<float>(big_val.size()) * 11.5f + 2.0f;
            draw_sys_text(dc, dwrite, unit, 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(unit_x, mid_top + 4.0f, c.right - 120.0f, mid_bot), sub);

            D2D1_RECT_F sp_rc = D2D1::RectF(c.right - 118.0f, mid_top + 1.0f, c.right - 11.0f, mid_bot - 1.0f);
            draw_sparkline(dc, sp_rc, hist, accent, 1.8f, alpha);

            // Bottom progress bar
            D2D1_RECT_F trk = D2D1::RectF(c.left + 12.0f, c.bottom - 8.5f, c.right - 12.0f, c.bottom - 4.5f);
            if (track_br) dc->FillRoundedRectangle(D2D1::RoundedRect(trk, 2.0f, 2.0f), track_br.get());
            float fill_w = std::clamp(static_cast<float>(bar_pct) / 100.0f, 0.02f, 1.0f) * (trk.right - trk.left);
            if (abr) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(trk.left, trk.top, trk.left + fill_w, trk.bottom), 2.0f, 2.0f), abr.get());
        };

        draw_card(0, LucideIcon::Cpu, L"CPU", b0, std::to_wstring(st.cpu_usage), L"%", st.cpu_usage, st.cpu_hist, c_cpu, inter.hovered == NotchSysHitZone::SummaryCardCpu);
        draw_card(1, LucideIcon::Monitor, L"GPU", b1, std::to_wstring(st.gpu_usage), L"%", st.gpu_usage, st.gpu_hist, c_gpu, inter.hovered == NotchSysHitZone::SummaryCardGpu);
        draw_card(2, LucideIcon::Wifi, L"Wi-Fi", b2, to_wide(v2), L"Mbps \u2193", st.wifi_usage, st.wifi_hist, c_wifi, inter.hovered == NotchSysHitZone::SummaryCardWifi);
        draw_card(3, LucideIcon::HardDrive, trw(L"Memori", L"Memory"), b3, std::to_wstring(st.mem_usage), L"%", st.mem_usage, st.mem_hist, c_mem, inter.hovered == NotchSysHitZone::SummaryCardMemory);
        return;
    }

    // 3. Detailed View (CPU / GPU / Wi-Fi / Memory)
    const std::array<float, 20>* hist = &st.cpu_hist;
    D2D1_COLOR_F accent = c_cpu;
    std::wstring headline_val = std::to_wstring(st.cpu_usage);
    std::wstring headline_unit = L"%";
    std::pair<std::wstring, std::wstring> rows[4];

    auto fmt_temp = [&](int temp_c) -> std::wstring {
        if (st.temp_fahrenheit) {
            int f = static_cast<int>(std::round(static_cast<float>(temp_c) * 9.0f / 5.0f + 32.0f));
            return std::to_wstring(f) + L"\u00B0F";
        }
        return std::to_wstring(temp_c) + L"\u00B0C";
    };

    if (st.sub_tab == NotchSysSubTab::Cpu) {
        char spd[24]{}; std::snprintf(spd, sizeof(spd), "%.1f GHz", st.cpu_speed_ghz);
        rows[0] = { trw(L"Kecepatan", L"Speed"), to_wide(spd) };
        rows[1] = { trw(L"Suhu", L"Temp"), fmt_temp(st.cpu_temp_c) };
        rows[2] = { trw(L"Proses", L"Processes"), std::to_wstring(st.process_count) };
        rows[3] = { trw(L"Terberat", L"Heaviest"), to_wide(st.top_process) + L" \u00B7 " + std::to_wstring(st.top_process_cpu) + L"%" };
    } else if (st.sub_tab == NotchSysSubTab::Gpu) {
        hist = &st.gpu_hist; accent = c_gpu; headline_val = std::to_wstring(st.gpu_usage);
        char vram[24]{}; std::snprintf(vram, sizeof(vram), "%.1f GB", st.gpu_vram_gb);
        rows[0] = { trw(L"Suhu", L"Temp"), fmt_temp(st.gpu_temp_c) };
        rows[1] = { L"VRAM", to_wide(vram) };
        rows[2] = { trw(L"Mesin", L"Engine"), L"3D / Compositor" };
        rows[3] = { L"Status", L"Optimal" };
    } else if (st.sub_tab == NotchSysSubTab::Wifi) {
        hist = &st.wifi_hist; accent = c_wifi;
        char dn[24]{}, up[24]{};
        std::snprintf(dn, sizeof(dn), "%.1f", st.wifi_down_mbps);
        std::snprintf(up, sizeof(up), "%.1f Mbps", st.wifi_up_mbps);
        headline_val = to_wide(dn); headline_unit = L"Mbps \u2193";
        rows[0] = { L"SSID", to_wide(st.wifi_ssid) };
        rows[1] = { trw(L"Unduh", L"Download"), to_wide(dn) + L" Mbps" };
        rows[2] = { trw(L"Unggah", L"Upload"), to_wide(up) };
        rows[3] = { L"Ping", std::to_wstring(st.ping_ms) + L" ms" };
    } else {
        hist = &st.mem_hist; accent = c_mem; headline_val = std::to_wstring(st.mem_usage);
        char u[24]{}, t[24]{}, av[24]{};
        std::snprintf(u, sizeof(u), "%.1f GB", st.mem_used_gb);
        std::snprintf(t, sizeof(t), "%.1f GB", st.mem_total_gb);
        std::snprintf(av, sizeof(av), "%.1f GB", std::max(0.0f, st.mem_total_gb - st.mem_used_gb));
        rows[0] = { trw(L"Terpakai", L"Used"), to_wide(u) };
        rows[1] = { L"Total", to_wide(t) };
        rows[2] = { trw(L"Tersedia", L"Available"), to_wide(av) };
        rows[3] = { trw(L"Proses", L"Processes"), std::to_wstring(st.process_count) };
    }

    if (card_bg && card_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.detail_chart, 15.0f, 15.0f), card_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.detail_chart, 15.0f, 15.0f), card_brd.get(), 1.0f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.detail_stats, 15.0f, 15.0f), card_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.detail_stats, 15.0f, 15.0f), card_brd.get(), 1.0f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.detail_bottom, 15.0f, 15.0f), card_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.detail_bottom, 15.0f, 15.0f), card_brd.get(), 1.0f);
    }

    // Area Chart Card
    draw_sys_text(dc, dwrite, headline_val, 19.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(rc.detail_chart.left + 12.0f, rc.detail_chart.top + 5.0f, rc.detail_chart.left + 68.0f, rc.detail_chart.top + 28.0f), fg);
    float ux = rc.detail_chart.left + 12.0f + static_cast<float>(headline_val.size()) * 11.5f + 3.0f;
    draw_sys_text(dc, dwrite, headline_unit, 10.5f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(ux, rc.detail_chart.top + 8.0f, ux + 56.0f, rc.detail_chart.top + 27.0f), sub);
    draw_sys_text(dc, dwrite, trw(L"60 dtk", L"Last 60s"), 9.5f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(rc.detail_chart.right - 72.0f, rc.detail_chart.top + 8.0f, rc.detail_chart.right - 12.0f, rc.detail_chart.top + 26.0f), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);

    D2D1_RECT_F plot = D2D1::RectF(rc.detail_chart.left + 38.0f, rc.detail_chart.top + 30.0f, rc.detail_chart.right - 12.0f, rc.detail_chart.bottom - 8.0f);
    winrt::com_ptr<ID2D1StrokeStyle> dashed;
    winrt::com_ptr<ID2D1Factory> factory;
    dc->GetFactory(factory.put());
    if (factory) {
        D2D1_STROKE_STYLE_PROPERTIES dp = D2D1::StrokeStyleProperties();
        dp.dashStyle = D2D1_DASH_STYLE_DASH;
        factory->CreateStrokeStyle(dp, nullptr, 0, dashed.put());
    }
    const wchar_t* ylbls[3] = { L"100%", L"50%", L"0%" };
    for (int g = 0; g < 3; ++g) {
        float gy = plot.top + 3.0f + (plot.bottom - plot.top - 5.0f) * (static_cast<float>(g) * 0.5f);
        if (card_brd) dc->DrawLine(D2D1::Point2F(plot.left, gy), D2D1::Point2F(plot.right, gy), card_brd.get(), 1.0f, dashed.get());
        draw_sys_text(dc, dwrite, ylbls[g], 8.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(rc.detail_chart.left + 10.0f, gy - 6.0f, plot.left - 4.0f, gy + 6.0f), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }
    draw_sparkline(dc, plot, *hist, accent, 2.0f, alpha);

    // Stats Card (4 rows)
    float srow_h = (rc.detail_stats.bottom - rc.detail_stats.top - 12.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        float ry = rc.detail_stats.top + 6.0f + srow_h * static_cast<float>(i);
        draw_sys_text(dc, dwrite, rows[i].first, 10.2f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(rc.detail_stats.left + 12.0f, ry, rc.detail_stats.left + 84.0f, ry + srow_h), sub);
        draw_sys_text(dc, dwrite, rows[i].second, 10.2f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(rc.detail_stats.left + 80.0f, ry, rc.detail_stats.right - 12.0f, ry + srow_h), fg, DWRITE_TEXT_ALIGNMENT_TRAILING);
    }

    // Bottom Contextual Bar
    winrt::com_ptr<ID2D1SolidColorBrush> abr;
    dc->CreateSolidColorBrush(accent, abr.put());
    if (st.sub_tab == NotchSysSubTab::Cpu) {
        draw_sys_text(dc, dwrite, trw(L"Per Inti", L"Per Core"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(rc.detail_bottom.left + 12.0f, rc.detail_bottom.top, rc.detail_bottom.left + 64.0f, rc.detail_bottom.bottom), sub);
        float area_l = rc.detail_bottom.left + 68.0f;
        float area_w = rc.detail_bottom.right - 12.0f - area_l;
        float slot_w = area_w / 8.0f;
        for (int i = 0; i < 8; ++i) {
            float cx = area_l + slot_w * (static_cast<float>(i) + 0.5f);
            D2D1_RECT_F trk = D2D1::RectF(cx - 8.0f, rc.detail_bottom.top + 4.0f, cx + 8.0f, rc.detail_bottom.top + 18.0f);
            if (track_br) dc->FillRoundedRectangle(D2D1::RoundedRect(trk, 3.0f, 3.0f), track_br.get());
            float fh = std::clamp(static_cast<float>(st.cpu_cores[static_cast<size_t>(i)]) / 100.0f, 0.14f, 1.0f) * (trk.bottom - trk.top);
            if (abr) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(trk.left, trk.bottom - fh, trk.right, trk.bottom), 3.0f, 3.0f), abr.get());
            draw_sys_text(dc, dwrite, L"C" + std::to_wstring(i + 1), 8.2f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(cx - 12.0f, rc.detail_bottom.top + 19.0f, cx + 12.0f, rc.detail_bottom.bottom - 2.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
    } else {
        float cy = (rc.detail_bottom.top + rc.detail_bottom.bottom) * 0.5f;
        if (abr) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rc.detail_bottom.left + 18.0f, cy), 4.0f, 4.0f), abr.get());
        char bbuf[96]{};
        int bar_pct = 0;
        if (st.sub_tab == NotchSysSubTab::Gpu) {
            std::snprintf(bbuf, sizeof(bbuf), "GPU VRAM: %.1f GB \u00B7 %d\u00B0C", st.gpu_vram_gb, st.gpu_temp_c);
            bar_pct = st.gpu_usage;
        } else if (st.sub_tab == NotchSysSubTab::Memory) {
            std::snprintf(bbuf, sizeof(bbuf), "%s: %.1f GB / %.1f GB", tr("Memori", "Memory"), st.mem_used_gb, st.mem_total_gb);
            bar_pct = st.mem_usage;
        } else {
            std::snprintf(bbuf, sizeof(bbuf), "%s \u00B7 %d ms ping", st.wifi_ssid.c_str(), st.ping_ms);
        }
        draw_sys_text(dc, dwrite, to_wide(bbuf), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(rc.detail_bottom.left + 30.0f, rc.detail_bottom.top, rc.detail_bottom.right - 140.0f, rc.detail_bottom.bottom), fg);
        if (st.sub_tab == NotchSysSubTab::Wifi) {
            char rbuf[64]{};
            std::snprintf(rbuf, sizeof(rbuf), "\u2191 %.1f Mbps \u00B7 \u2193 %.1f Mbps", st.wifi_up_mbps, st.wifi_down_mbps);
            draw_sys_text(dc, dwrite, to_wide(rbuf), 10.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(rc.detail_bottom.right - 180.0f, rc.detail_bottom.top, rc.detail_bottom.right - 14.0f, rc.detail_bottom.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
        } else {
            D2D1_RECT_F trk = D2D1::RectF(rc.detail_bottom.right - 126.0f, cy - 3.0f, rc.detail_bottom.right - 14.0f, cy + 3.0f);
            if (track_br) dc->FillRoundedRectangle(D2D1::RoundedRect(trk, 3.0f, 3.0f), track_br.get());
            float fw = std::clamp(static_cast<float>(bar_pct) / 100.0f, 0.04f, 1.0f) * (trk.right - trk.left);
            if (abr) dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(trk.left, trk.top, trk.left + fw, trk.bottom), 3.0f, 3.0f), abr.get());
        }
    }
}

NotchSysHitResult hit_test_notch_sysmon_panel(
    const D2D1_RECT_F& content_rect,
    const NotchSysMonState& st,
    float x_dip,
    float y_dip
) {
    SysMonRects rc = compute_sysmon_rects(content_rect);
    for (int i = 0; i < 5; ++i) {
        if (pt_in_rect(rc.tab_btns[i], x_dip, y_dip)) {
            return { NotchSysHitZone::SubTabBtn, i };
        }
    }
    if (st.sub_tab == NotchSysSubTab::Summary) {
        if (pt_in_rect(rc.cards[0], x_dip, y_dip)) return { NotchSysHitZone::SummaryCardCpu, 1 };
        if (pt_in_rect(rc.cards[1], x_dip, y_dip)) return { NotchSysHitZone::SummaryCardGpu, 2 };
        if (pt_in_rect(rc.cards[2], x_dip, y_dip)) return { NotchSysHitZone::SummaryCardWifi, 3 };
        if (pt_in_rect(rc.cards[3], x_dip, y_dip)) return { NotchSysHitZone::SummaryCardMemory, 4 };
    }
    return {};
}

} // namespace gili
