#include "popovers/popover_types.h"
#include "core/i18n.h"

#include <Windows.h>
#include <algorithm>
#include <cstdio>

namespace gili {

namespace {

void send_win_ctrl_chord(BYTE vk) {
    keybd_event(VK_LWIN, 0, 0, 0);
    keybd_event(VK_LCONTROL, 0, 0, 0);
    keybd_event(vk, 0, 0, 0);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
    keybd_event(VK_LCONTROL, 0, KEYEVENTF_KEYUP, 0);
    keybd_event(VK_LWIN, 0, KEYEVENTF_KEYUP, 0);
}

void refresh_local_drives(std::vector<PopoverDriveInfo>& drives) {
    drives.clear();
    DWORD mask = GetLogicalDrives();
    for (int i = 0; i < 26 && drives.size() < 4; ++i) {
        if ((mask & (1u << i)) == 0) continue;
        wchar_t root[4] = { static_cast<wchar_t>(L'A' + i), L':', L'\\', 0 };
        if (GetDriveTypeW(root) != DRIVE_FIXED) continue;
        ULARGE_INTEGER avail{}, total{}, free_b{};
        if (GetDiskFreeSpaceExW(root, &avail, &total, &free_b) && total.QuadPart > 0) {
            uint64_t tot_gb = total.QuadPart / (1024ULL * 1024ULL * 1024ULL);
            uint64_t used_gb = (total.QuadPart - free_b.QuadPart) / (1024ULL * 1024ULL * 1024ULL);
            std::string let(1, static_cast<char>('A' + i));
            drives.push_back({ let + ":", used_gb, std::max<uint64_t>(1, tot_gb) });
        }
    }
}

} // namespace

float draw_popover_batch_3(
    const std::string& mod_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act,
    const PopoverSnapshotEmitFn& emit_snap,
    const PopoverCloseFn& close_fn
) {
    const float x0 = 16.0f;
    const float x1 = ctx.width - 16.0f;
    const float w = x1 - x0;

    // 17. pantau_sistem — Dual side-by-side iOS Activity Ring cards (CPU + RAM GB)
    if (mod_id == "pantau_sistem") {
        D2D1_COLOR_F acc = flyout_rgb(0x3B82F6);
        D2D1_COLOR_F ram_col = flyout_rgb(0x10B981);
        const auto* live = popover_find_live(st, "pantau_sistem");
        popover_draw_header(ctx, tr("Pantau Sistem", "System Monitor"), "Live", acc);

        MEMORYSTATUSEX ms{};
        ms.dwLength = sizeof(ms);
        GlobalMemoryStatusEx(&ms);
        float ram_pct = static_cast<float>(ms.dwMemoryLoad) / 100.0f;
        float cpu_pct = (live && live->progress >= 0.0f) ? std::clamp(live->progress, 0.0f, 1.0f) : 0.22f;
        double total_gb = static_cast<double>(ms.ullTotalPhys) / (1024.0 * 1024.0 * 1024.0);
        double used_gb = static_cast<double>(ms.ullTotalPhys - ms.ullAvailPhys) / (1024.0 * 1024.0 * 1024.0);
        char ram_sub[48]{};
        std::snprintf(ram_sub, sizeof(ram_sub), "%.1f / %.0f GB", used_gb, total_gb);

        const float cw = (w - 10.0f) * 0.5f;
        D2D1_RECT_F c1 = D2D1::RectF(x0, 56.0f, x0 + cw, 232.0f);
        D2D1_RECT_F c2 = D2D1::RectF(x0 + cw + 10.0f, 56.0f, x1, 232.0f);
        flyout_draw_card(ctx, c1, 15.0f);
        flyout_draw_card(ctx, c2, 15.0f);

        float cx1 = (c1.left + c1.right) * 0.5f;
        float cx2 = (c2.left + c2.right) * 0.5f;
        float rcy = 122.0f;
        popover_draw_ring_gauge(ctx, cx1, rcy, 36.0f, 7.0f, cpu_pct, acc);
        flyout_draw_text(ctx, std::to_string(static_cast<int>(std::round(cpu_pct * 100.0f))) + "%", D2D1::RectF(c1.left + 8.0f, rcy - 14.0f, c1.right - 8.0f, rcy + 14.0f), 18.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, tr("Prosesor CPU", "CPU Processor"), D2D1::RectF(c1.left + 8.0f, 174.0f, c1.right - 8.0f, 194.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, cpu_pct > 0.75f ? tr("Beban tinggi", "High load") : "Normal", D2D1::RectF(c1.left + 8.0f, 196.0f, c1.right - 8.0f, 214.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, acc, DWRITE_TEXT_ALIGNMENT_CENTER);

        popover_draw_ring_gauge(ctx, cx2, rcy, 36.0f, 7.0f, ram_pct, ram_col);
        flyout_draw_text(ctx, std::to_string(ms.dwMemoryLoad) + "%", D2D1::RectF(c2.left + 8.0f, rcy - 14.0f, c2.right - 8.0f, rcy + 14.0f), 18.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, tr("Memori RAM", "RAM Memory"), D2D1::RectF(c2.left + 8.0f, 174.0f, c2.right - 8.0f, 194.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, ram_sub, D2D1::RectF(c2.left + 8.0f, 196.0f, c2.right - 8.0f, 214.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ram_col, DWRITE_TEXT_ALIGNMENT_CENTER);

        const bool cleaned_now = (st.temp_cleaned_until_ms > 0 && GetTickCount64() < st.temp_cleaned_until_ms);
        const float btn_gap = 8.0f;
        const float half_w = (w - btn_gap) * 0.5f;
        RectF cl_r{ x0, ctx.height - 46.0f, half_w, 32.0f };
        flyout_draw_chip(ctx, D2D1::RectF(cl_r.x, cl_r.y, cl_r.x + cl_r.width, cl_r.y + cl_r.height), 10.0f, ctx.hovered_id == "pop_sys_clr", cleaned_now);
        flyout_draw_text(ctx, cleaned_now ? tr("Dibersihkan!", "Cleaned!") : tr("Bersihkan Temp", "Clear Temp"), D2D1::RectF(cl_r.x, cl_r.y, cl_r.x + cl_r.width, cl_r.y + cl_r.height), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, cleaned_now ? ram_col : ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_sys_clr", cl_r, false, false, [&st, emit_act]() {
            st.temp_cleaned_until_ms = GetTickCount64() + 2500;
            emit_act({ "module:pantau_sistem", "clear_temp", "", "", 0.0, false, 0, 0 });
        }, nullptr, nullptr });

        RectF tm_r{ x0 + half_w + btn_gap, ctx.height - 46.0f, half_w, 32.0f };
        popover_draw_accent_btn(ctx, tm_r, "Task Manager", acc, ctx.hovered_id == "pop_sys_tm", ctx.pressed_id == "pop_sys_tm");
        ctrls.push_back({ "pop_sys_tm", tm_r, false, false, [close_fn]() { popover_open_uri("taskmgr.exe"); close_fn(); }, nullptr, nullptr });
        return 0.0f;
    }

    // 18. jaringan — Dual side-by-side Download/Upload cards + live throughput sparkline
    if (mod_id == "jaringan") {
        D2D1_COLOR_F acc = flyout_rgb(0x06B6D4);
        D2D1_COLOR_F up_col = flyout_rgb(0xA855F7);
        const auto* live = popover_find_live(st, "jaringan");
        popover_draw_header(ctx, tr("Jaringan", "Network"), "Online", acc);

        const float cw = (w - 10.0f) * 0.5f;
        D2D1_RECT_F c1 = D2D1::RectF(x0, 56.0f, x0 + cw, 134.0f);
        D2D1_RECT_F c2 = D2D1::RectF(x0 + cw + 10.0f, 56.0f, x1, 134.0f);
        flyout_draw_card(ctx, c1, 13.0f);
        flyout_draw_card(ctx, c2, 13.0f);

        flyout_draw_text(ctx, tr("\xE2\x86\x93 Unduh", "\xE2\x86\x93 Download"), D2D1::RectF(c1.left + 12.0f, c1.top + 10.0f, c1.right - 10.0f, c1.top + 28.0f), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, acc);
        flyout_draw_text(ctx, live ? live->primary_text : "0.0 Mbps", D2D1::RectF(c1.left + 12.0f, c1.top + 32.0f, c1.right - 10.0f, c1.top + 66.0f), 17.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, tr("\xE2\x86\x91 Unggah", "\xE2\x86\x91 Upload"), D2D1::RectF(c2.left + 12.0f, c2.top + 10.0f, c2.right - 10.0f, c2.top + 28.0f), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, up_col);
        flyout_draw_text(ctx, live ? live->secondary_text : "0.0 Mbps", D2D1::RectF(c2.left + 12.0f, c2.top + 32.0f, c2.right - 10.0f, c2.top + 66.0f), 17.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text);

        // Live throughput sparkline card
        D2D1_RECT_F sp_card = D2D1::RectF(x0, 144.0f, x1, 232.0f);
        flyout_draw_card(ctx, sp_card, 13.0f);
        flyout_draw_text(ctx, tr("Aktivitas Trafik Live", "Live Traffic Activity"), D2D1::RectF(sp_card.left + 12.0f, sp_card.top + 8.0f, sp_card.right - 12.0f, sp_card.top + 24.0f), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted);
        if (ctx.factory) {
            std::vector<float> bars = (live && live->bars.size() >= 2)
                ? live->bars
                : std::vector<float>{ 0.14f, 0.28f, 0.22f, 0.45f, 0.36f, 0.52f, 0.31f, 0.26f };
            winrt::com_ptr<ID2D1PathGeometry> geo;
            winrt::com_ptr<ID2D1GeometrySink> sink;
            winrt::com_ptr<ID2D1SolidColorBrush> lbr;
            if (SUCCEEDED(ctx.factory->CreatePathGeometry(geo.put())) && SUCCEEDED(geo->Open(sink.put()))
                && SUCCEEDED(ctx.dc->CreateSolidColorBrush(acc, lbr.put())) && lbr) {
                float sx = (sp_card.right - sp_card.left - 24.0f) / static_cast<float>(bars.size() - 1);
                for (size_t i = 0; i < bars.size(); ++i) {
                    float px = sp_card.left + 12.0f + static_cast<float>(i) * sx;
                    float py = sp_card.bottom - 10.0f - std::clamp(bars[i], 0.05f, 1.0f) * 44.0f;
                    if (i == 0) sink->BeginFigure(D2D1::Point2F(px, py), D2D1_FIGURE_BEGIN_HOLLOW);
                    else sink->AddLine(D2D1::Point2F(px, py));
                }
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
                ctx.dc->DrawGeometry(geo.get(), lbr.get(), 2.2f, ctx.round_stroke);
            }
        }

        RectF net_r{ x0, ctx.height - 46.0f, w, 32.0f };
        popover_draw_accent_btn(ctx, net_r, tr("Pengaturan Jaringan", "Network Settings"), acc, ctx.hovered_id == "pop_net_set", ctx.pressed_id == "pop_net_set");
        ctrls.push_back({ "pop_net_set", net_r, false, false, [close_fn]() { popover_open_uri("ms-settings:network-status"); close_fn(); }, nullptr, nullptr });
        return 0.0f;
    }

    // 19. baterai_daya — Sleek iOS Battery Ring + power details
    if (mod_id == "baterai_daya") {
        SYSTEM_POWER_STATUS sps{};
        int pct = 100;
        bool charging = true;
        bool saver_on = false;
        DWORD rem_secs = static_cast<DWORD>(-1);
        if (GetSystemPowerStatus(&sps) && sps.BatteryLifePercent <= 100) {
            pct = sps.BatteryLifePercent;
            charging = (sps.ACLineStatus == 1);
            saver_on = (sps.SystemStatusFlag != 0);
            rem_secs = sps.BatteryLifeTime;
        }
        D2D1_COLOR_F acc = (pct <= 20 && !charging) ? flyout_rgb(0xEF4444) : (saver_on ? flyout_rgb(0xF59E0B) : flyout_rgb(0x22C55E));
        popover_draw_header(ctx, tr("Baterai & Daya", "Battery & Power"), charging ? tr("Mengisi", "Charging") : (saver_on ? tr("Hemat Daya", "Power Saver") : tr("Baterai", "Battery")), acc);

        std::string bat_sub;
        if (charging) {
            bat_sub = (pct >= 99) ? tr("Baterai penuh (AC)", "Fully charged (AC)") : tr("Mengisi daya stabil", "Plugged in & charging");
        } else if (rem_secs != static_cast<DWORD>(-1) && rem_secs >= 60) {
            unsigned mins = rem_secs / 60;
            unsigned hrs = mins / 60;
            unsigned rem_m = mins % 60;
            char tbuf[64]{};
            if (hrs > 0) std::snprintf(tbuf, sizeof(tbuf), is_id_ui() ? "%uj %um tersisa" : "%uh %um remaining", hrs, rem_m);
            else std::snprintf(tbuf, sizeof(tbuf), is_id_ui() ? "%um tersisa" : "%um remaining", rem_m);
            bat_sub = tbuf;
            if (saver_on) bat_sub += is_id_ui() ? " \xC2\xB7 Hemat Daya" : " \xC2\xB7 Saver On";
        } else {
            bat_sub = saver_on ? tr("Mode Hemat Daya aktif", "Battery Saver active") : tr("Menghitung estimasi sisa...", "Estimating time left...");
        }

        D2D1_RECT_F hero = D2D1::RectF(x0, 56.0f, x1, 174.0f);
        flyout_draw_card(ctx, hero, 15.0f);
        popover_draw_ring_gauge(ctx, x0 + 58.0f, 115.0f, 36.0f, 7.0f, static_cast<float>(pct) / 100.0f, acc);
        flyout_draw_text(ctx, std::to_string(pct) + "%", D2D1::RectF(x0 + 22.0f, 100.0f, x0 + 94.0f, 130.0f), 17.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, charging ? tr("Pengisi Daya AC", "AC Power") : tr("Mode Baterai", "Battery Mode"), D2D1::RectF(x0 + 108.0f, 76.0f, x1 - 14.0f, 100.0f), 14.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, bat_sub, D2D1::RectF(x0 + 108.0f, 102.0f, x1 - 14.0f, 126.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
        popover_draw_progress_bar(ctx, D2D1::RectF(x0 + 108.0f, 136.0f, x1 - 16.0f, 143.0f), static_cast<float>(pct) / 100.0f, acc);

        RectF pwr_r{ x0, ctx.height - 46.0f, w, 32.0f };
        popover_draw_accent_btn(ctx, pwr_r, tr("Pengaturan Daya & Baterai", "Power & Battery Settings"), acc, ctx.hovered_id == "pop_bat_set", ctx.pressed_id == "pop_bat_set");
        ctrls.push_back({ "pop_bat_set", pwr_r, false, false, [close_fn]() { popover_open_uri("ms-settings:powersleep"); close_fn(); }, nullptr, nullptr });
        return 0.0f;
    }

    // 20. output_audio — Selectable real Windows output devices + live volume slider
    if (mod_id == "output_audio") {
        D2D1_COLOR_F acc = flyout_rgb(0x3882F6);
        const auto* live = popover_find_live(st, "output_audio");
        if (live && live->progress >= 0.0f && ctx.pressed_id != "pop_aud_sl") {
            st.master_volume = std::clamp(live->progress, 0.0f, 1.0f);
            st.master_muted = !live->active && live->progress <= 0.001f;
        }
        popover_draw_header(ctx, tr("Output Audio", "Audio Output"), std::to_string(static_cast<int>(std::round((st.master_muted ? 0.0f : st.master_volume) * 100.0f))) + "%", acc);

        float y = 54.0f;
        if (!st.audio_endpoints.empty()) {
            for (size_t i = 0; i < st.audio_endpoints.size() && i < 3; ++i) {
                const auto& ep = st.audio_endpoints[i];
                RectF er{ x0, y, w, 38.0f };
                std::string cid = "pop_aud_ep_" + std::to_string(i);
                flyout_draw_tile_bg(ctx, D2D1::RectF(er.x, er.y, er.x + er.width, er.y + er.height), 10.0f, ep.is_default, ctx.hovered_id == cid);
                flyout_draw_radio(ctx, er.x + 15.0f, er.y + 19.0f, ep.is_default);
                flyout_draw_text(ctx, ep.name, D2D1::RectF(er.x + 30.0f, er.y, er.x + er.width - 10.0f, er.y + er.height), 11.5f, ep.is_default ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_REGULAR, ep.is_default ? ctx.pal.accent_text : ctx.pal.text);
                std::string ep_id = ep.id;
                std::string ep_name = ep.name;
                ctrls.push_back({ cid, er, false, false, [&st, emit_act, emit_snap, ep_id, ep_name]() {
                    for (auto& e : st.audio_endpoints) e.is_default = (e.id == ep_id);
                    ModuleSnapshot s = make_default_module_snapshot("output_audio");
                    s.primary_text = ep_name;
                    s.progress = st.master_muted ? 0.0f : st.master_volume;
                    s.active = !st.master_muted;
                    emit_snap(s);
                    emit_act({ "volume", "set_endpoint", ep_id, "", 0.0, false, 0, 0 });
                }, nullptr, nullptr });
                y += 43.0f;
            }
        } else {
            flyout_draw_card(ctx, D2D1::RectF(x0, y, x1, y + 58.0f), 12.0f);
            flyout_draw_text(ctx, tr("Perangkat Aktif", "Active Device"), D2D1::RectF(x0 + 12.0f, y + 8.0f, x1 - 12.0f, y + 26.0f), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted);
            flyout_draw_text(ctx, live ? live->primary_text : "Speakers (Default)", D2D1::RectF(x0 + 12.0f, y + 26.0f, x1 - 12.0f, y + 50.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
            y += 68.0f;
        }

        RectF sl_r{ x0, ctx.height - 88.0f, w, 24.0f };
        flyout_draw_pill_slider(ctx, D2D1::RectF(sl_r.x, sl_r.y, sl_r.x + sl_r.width, sl_r.y + sl_r.height), 12.0f, st.master_muted ? 0.0f : st.master_volume);
        std::string dev_name = live ? live->primary_text : "Speakers";
        ctrls.push_back({ "pop_aud_sl", sl_r, true, false, nullptr, nullptr, [&st, emit_act, emit_snap, dev_name](float v) {
            st.master_volume = std::clamp(v, 0.0f, 1.0f);
            st.master_muted = false;
            ModuleSnapshot s = make_default_module_snapshot("output_audio");
            s.primary_text = dev_name;
            s.compact_text = std::to_string(static_cast<int>(std::round(st.master_volume * 100.0f))) + "%";
            s.progress = st.master_volume;
            s.active = true;
            emit_snap(s);
            emit_act({ "volume", "set_master_volume", "", "", st.master_volume, false, 0, 0 });
        } });

        RectF mute_r{ x0, ctx.height - 48.0f, (w - 8.0f) * 0.48f, 32.0f };
        flyout_draw_tile_bg(ctx, D2D1::RectF(mute_r.x, mute_r.y, mute_r.x + mute_r.width, mute_r.y + mute_r.height), 9.0f, st.master_muted, ctx.hovered_id == "pop_aud_m");
        flyout_draw_text(ctx, st.master_muted ? tr("Buka Suara", "Unmute") : tr("Bisukan", "Mute"), D2D1::RectF(mute_r.x, mute_r.y, mute_r.x + mute_r.width, mute_r.y + mute_r.height), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, st.master_muted ? ctx.pal.accent_text : ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        ctrls.push_back({ "pop_aud_m", mute_r, false, false, [&st, emit_act, emit_snap, dev_name]() {
            st.master_muted = !st.master_muted;
            ModuleSnapshot s = make_default_module_snapshot("output_audio");
            s.primary_text = dev_name;
            s.compact_text = st.master_muted ? "0%" : (std::to_string(static_cast<int>(std::round(st.master_volume * 100.0f))) + "%");
            s.progress = st.master_muted ? 0.0f : st.master_volume;
            s.active = !st.master_muted;
            emit_snap(s);
            emit_act({ "volume", "set_master_mute", "", "", 0.0, st.master_muted, 0, 0 });
        }, nullptr, nullptr });

        RectF snd_r{ mute_r.x + mute_r.width + 8.0f, ctx.height - 48.0f, w - mute_r.width - 8.0f, 32.0f };
        popover_draw_accent_btn(ctx, snd_r, tr("Setelan Suara", "Sound Settings"), acc, ctx.hovered_id == "pop_aud_s", ctx.pressed_id == "pop_aud_s");
        ctrls.push_back({ "pop_aud_s", snd_r, false, false, [close_fn]() { popover_open_uri("ms-settings:sound"); close_fn(); }, nullptr, nullptr });
        return 0.0f;
    }

    // 21. desktop_virtual
    if (mod_id == "desktop_virtual") {
        D2D1_COLOR_F acc = flyout_rgb(0x8B5CF6);
        if (const auto* live = popover_find_live(st, "desktop_virtual")) {
            if (live->total_count > 0) st.total_desktops = std::clamp(live->total_count, 1, 4);
            st.active_desktop = std::clamp(live->active_index, 0, std::max(0, st.total_desktops - 1));
        }
        popover_draw_header(ctx, tr("Desktop Virtual", "Virtual Desktops"), "D" + std::to_string(st.active_desktop + 1) + "/" + std::to_string(st.total_desktops), acc);
        float bw = (w - 10.0f) * 0.5f;
        for (int i = 0; i < st.total_desktops && i < 4; ++i) {
            int row = i / 2, col = i % 2;
            RectF dr{ x0 + col * (bw + 10.0f), 58.0f + row * 62.0f, bw, 52.0f };
            std::string cid = "pop_vd_" + std::to_string(i);
            bool act = (st.active_desktop == i);
            flyout_draw_tile_bg(ctx, D2D1::RectF(dr.x, dr.y, dr.x + dr.width, dr.y + dr.height), 12.0f, act, ctx.hovered_id == cid);
            flyout_draw_text(ctx, "Desktop " + std::to_string(i + 1), D2D1::RectF(dr.x, dr.y, dr.x + dr.width, dr.y + dr.height), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, act ? ctx.pal.accent_text : ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            ctrls.push_back({ cid, dr, false, false, [&st, emit_act, emit_snap, i]() {
                st.active_desktop = i;
                emit_act({ "module:desktop_virtual", "switch_desktop", "", "", static_cast<double>(i), false, 0, 0 });
                ModuleSnapshot s = make_default_module_snapshot("desktop_virtual");
                s.active_index = i;
                s.total_count = st.total_desktops;
                s.primary_text = "Desktop " + std::to_string(i + 1);
                emit_snap(s);
            }, nullptr, nullptr });
        }

        RectF new_r{ x0, ctx.height - 46.0f, w, 32.0f };
        popover_draw_accent_btn(ctx, new_r, tr("+ Desktop Baru (Win+Ctrl+D)", "+ New Desktop (Win+Ctrl+D)"), acc, ctx.hovered_id == "pop_vd_new", ctx.pressed_id == "pop_vd_new");
        ctrls.push_back({ "pop_vd_new", new_r, false, false, [&st, close_fn]() {
            if (st.total_desktops < 4) ++st.total_desktops;
            send_win_ctrl_chord('D');
            close_fn();
        }, nullptr, nullptr });
        return 0.0f;
    }

    // 22. mode_fokus
    if (mod_id == "mode_fokus") {
        D2D1_COLOR_F acc = flyout_rgb(0x6366F1);
        if (const auto* live = popover_find_live(st, "mode_fokus")) {
            st.focus_dnd = live->active;
        }
        popover_draw_header(ctx, tr("Mode Fokus", "Focus Mode"), st.focus_dnd ? tr("DND Aktif", "DND On") : tr("Mati", "Off"), acc);

        RectF dnd_r{ x0, 58.0f, w, 46.0f };
        flyout_draw_card(ctx, D2D1::RectF(dnd_r.x, dnd_r.y, dnd_r.x + dnd_r.width, dnd_r.y + dnd_r.height), 12.0f);
        flyout_draw_text(ctx, tr("Jangan Ganggu (DND)", "Do Not Disturb"), D2D1::RectF(dnd_r.x + 12.0f, dnd_r.y, dnd_r.x + dnd_r.width - 56.0f, dnd_r.y + dnd_r.height), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
        flyout_draw_toggle_switch(ctx, D2D1::RectF(dnd_r.x + dnd_r.width - 48.0f, dnd_r.y + 13.0f, dnd_r.x + dnd_r.width - 12.0f, dnd_r.y + 33.0f), st.focus_dnd);
        ctrls.push_back({ "pop_fok_dnd", dnd_r, false, false, [&st, emit_act, emit_snap]() {
            st.focus_dnd = !st.focus_dnd;
            emit_act({ "notificationsCalendar", "toggle_dnd", "", "", 0.0, st.focus_dnd, 0, 0 });
            ModuleSnapshot s = make_default_module_snapshot("mode_fokus");
            s.active = st.focus_dnd;
            s.primary_text = st.focus_dnd ? tr("Fokus Aktif", "Focus On") : tr("Mode Fokus", "Focus Mode");
            emit_snap(s);
        }, nullptr, nullptr });

        flyout_draw_card(ctx, D2D1::RectF(x0, 116.0f, x1, 212.0f), 14.0f);
        flyout_draw_text(ctx, popover_format_mmss(st.focus_seconds_left), D2D1::RectF(x0, 130.0f, x1, 182.0f), 36.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);

        RectF go_r{ x0, 226.0f, w, 34.0f };
        popover_draw_accent_btn(ctx, go_r, st.focus_running ? tr("Hentikan Sesi", "Stop Session") : tr("Mulai Sesi Fokus", "Start Focus Session"), acc, ctx.hovered_id == "pop_fok_go", ctx.pressed_id == "pop_fok_go");
        ctrls.push_back({ "pop_fok_go", go_r, false, false, [&st, emit_act, emit_snap]() {
            st.focus_running = !st.focus_running;
            if (st.focus_running && !st.focus_dnd) {
                st.focus_dnd = true;
                emit_act({ "notificationsCalendar", "toggle_dnd", "", "", 0.0, true, 0, 0 });
            } else if (!st.focus_running && st.focus_dnd) {
                st.focus_dnd = false;
                emit_act({ "notificationsCalendar", "toggle_dnd", "", "", 0.0, false, 0, 0 });
            }
            ModuleSnapshot s = make_default_module_snapshot("mode_fokus");
            s.active = st.focus_dnd || st.focus_running;
            s.primary_text = s.active ? tr("Fokus Aktif", "Focus On") : tr("Mode Fokus", "Focus Mode");
            emit_snap(s);
        }, nullptr, nullptr });
        return 0.0f;
    }

    // 23. gpu_suhu — rich circular thermal arc gauge + live GPU load sparkline + telemetry cards
    if (mod_id == "gpu_suhu") {
        const auto* live = popover_find_live(st, "gpu_suhu");
        const float load = (live && live->progress >= 0.0f) ? std::clamp(live->progress, 0.0f, 1.0f) : 0.24f;
        int temp_c = 0;
        bool has_temp = false;
        if (live && !live->compact_text.empty() && live->compact_text.find('%') == std::string::npos) {
            try {
                temp_c = std::clamp(std::stoi(live->compact_text), 20, 105);
                has_temp = true;
            } catch (...) {}
        }
        const int gauge_temp = has_temp ? temp_c : 45;
        const bool is_hot = has_temp && (temp_c >= 78);
        const bool is_warm = has_temp && (temp_c >= 64);
        D2D1_COLOR_F acc = is_hot ? flyout_rgb(0xEF4444) : (is_warm ? flyout_rgb(0xF97316) : flyout_rgb(0x22C55E));
        D2D1_COLOR_F brand_orange = flyout_rgb(0xF97316);
        std::string temp_str = has_temp ? (std::to_string(temp_c) + "\xC2\xB0" "C") : "N/A";
        popover_draw_header(ctx, tr("GPU & Suhu", "GPU & Temp"), temp_str, brand_orange);

        // Hero card: 240-deg circular thermal gauge (left) + live GPU load sparkline (right)
        D2D1_RECT_F hero = D2D1::RectF(x0, 54.0f, x1, 166.0f);
        flyout_draw_card(ctx, hero, 15.0f);

        // Circular thermal gauge centered at (x0 + 58, 112)
        const float gcx = x0 + 58.0f;
        const float gcy = 112.0f;
        const float grad = 36.0f;
        const float start_deg = 140.0f;
        const float sweep_deg = 260.0f;
        const float temp_ratio = has_temp
            ? std::clamp((static_cast<float>(gauge_temp) - 25.0f) / 70.0f, 0.06f, 1.0f)
            : std::clamp(load, 0.06f, 1.0f);

        auto draw_arc_seg = [&](float a0_deg, float a1_deg, D2D1_COLOR_F col, float stroke_w) {
            if (!ctx.factory || a1_deg <= a0_deg + 0.5f) return;
            winrt::com_ptr<ID2D1PathGeometry> geo;
            winrt::com_ptr<ID2D1GeometrySink> sink;
            winrt::com_ptr<ID2D1SolidColorBrush> br;
            if (FAILED(ctx.factory->CreatePathGeometry(geo.put())) || FAILED(geo->Open(sink.put()))
                || FAILED(ctx.dc->CreateSolidColorBrush(col, br.put())) || !br) return;
            constexpr float kD2R = 3.14159265f / 180.0f;
            float r0 = a0_deg * kD2R;
            float r1 = a1_deg * kD2R;
            sink->BeginFigure(D2D1::Point2F(gcx + std::cos(r0) * grad, gcy + std::sin(r0) * grad), D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddArc(D2D1::ArcSegment(
                D2D1::Point2F(gcx + std::cos(r1) * grad, gcy + std::sin(r1) * grad),
                D2D1::SizeF(grad, grad), 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE,
                ((a1_deg - a0_deg) > 180.0f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL
            ));
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            ctx.dc->DrawGeometry(geo.get(), br.get(), stroke_w, ctx.round_stroke);
        };
        draw_arc_seg(start_deg, start_deg + sweep_deg, ctx.pal.slider_track, 6.5f);
        draw_arc_seg(start_deg, start_deg + sweep_deg * temp_ratio, acc, 6.5f);
        flyout_draw_text(ctx, temp_str, D2D1::RectF(gcx - 32.0f, gcy - 14.0f, gcx + 32.0f, gcy + 10.0f), 19.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_text(ctx, is_hot ? tr("Panas", "Hot") : (is_warm ? tr("Hangat", "Warm") : "Optimal"), D2D1::RectF(gcx - 32.0f, gcy + 10.0f, gcx + 32.0f, gcy + 26.0f), 9.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, acc, DWRITE_TEXT_ALIGNMENT_CENTER);

        // Right side of hero card: GPU Load + live sparkline
        const float rx0 = x0 + 112.0f;
        const float rx1 = x1 - 14.0f;
        int load_pct = static_cast<int>(std::round(load * 100.0f));
        flyout_draw_text(ctx, tr("Beban GPU", "GPU Load"), D2D1::RectF(rx0, 64.0f, rx1 - 46.0f, 82.0f), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted);
        flyout_draw_text(ctx, std::to_string(load_pct) + "%", D2D1::RectF(rx1 - 50.0f, 62.0f, rx1, 84.0f), 14.0f, DWRITE_FONT_WEIGHT_BOLD, brand_orange, DWRITE_TEXT_ALIGNMENT_TRAILING);

        // Live GPU history mini sparkline
        D2D1_RECT_F sp_r = D2D1::RectF(rx0, 90.0f, rx1, 148.0f);
        winrt::com_ptr<ID2D1SolidColorBrush> sp_bg;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.is_light ? D2D1::ColorF(0, 0, 0, 0.04f) : D2D1::ColorF(1, 1, 1, 0.05f), sp_bg.put())) && sp_bg) {
            ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(sp_r, 8.0f, 8.0f), sp_bg.get());
        }
        std::vector<float> hist = st.gpu_history;
        if (hist.size() < 4) {
            hist = { std::max(0.06f, load * 0.75f), std::max(0.08f, load * 0.90f), std::max(0.07f, load * 0.85f), std::max(0.06f, load) };
        }
        if (ctx.factory && hist.size() >= 2) {
            winrt::com_ptr<ID2D1PathGeometry> line_geo;
            winrt::com_ptr<ID2D1GeometrySink> sink;
            winrt::com_ptr<ID2D1SolidColorBrush> lbr;
            if (SUCCEEDED(ctx.factory->CreatePathGeometry(line_geo.put())) && SUCCEEDED(line_geo->Open(sink.put()))
                && SUCCEEDED(ctx.dc->CreateSolidColorBrush(brand_orange, lbr.put())) && lbr) {
                float step_x = (sp_r.right - sp_r.left - 12.0f) / static_cast<float>(hist.size() - 1);
                for (size_t i = 0; i < hist.size(); ++i) {
                    float px = sp_r.left + 6.0f + static_cast<float>(i) * step_x;
                    float py = sp_r.bottom - 6.0f - std::clamp(hist[i], 0.04f, 1.0f) * (sp_r.bottom - sp_r.top - 12.0f);
                    if (i == 0) sink->BeginFigure(D2D1::Point2F(px, py), D2D1_FIGURE_BEGIN_HOLLOW);
                    else sink->AddLine(D2D1::Point2F(px, py));
                }
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
                ctx.dc->DrawGeometry(line_geo.get(), lbr.get(), 2.0f, ctx.round_stroke);
            }
        }

        // Middle 2-column telemetry cards (zero empty void!)
        const float cw = (w - 8.0f) * 0.5f;
        D2D1_RECT_F c1 = D2D1::RectF(x0, 176.0f, x0 + cw, 246.0f);
        D2D1_RECT_F c2 = D2D1::RectF(x0 + cw + 8.0f, 176.0f, x1, 246.0f);
        flyout_draw_card(ctx, c1, 12.0f);
        flyout_draw_text(ctx, tr("Utilisasi", "Utilization"), D2D1::RectF(c1.left + 12.0f, c1.top + 8.0f, c1.right - 10.0f, c1.top + 24.0f), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted);
        flyout_draw_text(ctx, std::to_string(load_pct) + "%", D2D1::RectF(c1.left + 12.0f, c1.top + 24.0f, c1.right - 10.0f, c1.top + 48.0f), 16.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text);
        popover_draw_progress_bar(ctx, D2D1::RectF(c1.left + 12.0f, c1.bottom - 14.0f, c1.right - 12.0f, c1.bottom - 9.0f), load, brand_orange);

        flyout_draw_card(ctx, c2, 12.0f);
        flyout_draw_text(ctx, tr("Status Termal", "Thermal State"), D2D1::RectF(c2.left + 12.0f, c2.top + 8.0f, c2.right - 10.0f, c2.top + 24.0f), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted);
        flyout_draw_text(ctx, is_hot ? tr("Tinggi", "High") : (is_warm ? tr("Hangat", "Warm") : tr("Dingin", "Cool")), D2D1::RectF(c2.left + 12.0f, c2.top + 24.0f, c2.right - 10.0f, c2.top + 48.0f), 15.0f, DWRITE_FONT_WEIGHT_BOLD, acc);
        popover_draw_progress_bar(ctx, D2D1::RectF(c2.left + 12.0f, c2.bottom - 14.0f, c2.right - 12.0f, c2.bottom - 9.0f), temp_ratio, acc);

        RectF tm_r{ x0, ctx.height - 46.0f, w, 32.0f };
        popover_draw_accent_btn(ctx, tm_r, tr("Buka Performa GPU", "Open GPU Performance"), brand_orange, ctx.hovered_id == "pop_gpu_tm", ctx.pressed_id == "pop_gpu_tm");
        ctrls.push_back({ "pop_gpu_tm", tm_r, false, false, [close_fn]() { popover_open_uri("taskmgr.exe"); close_fn(); }, nullptr, nullptr });
        return 0.0f;
    }

    // 24. penyimpanan
    if (mod_id == "penyimpanan") {
        D2D1_COLOR_F acc = flyout_rgb(0x6366F1);
        static ULONGLONG last_drive_refresh_ms = 0;
        ULONGLONG now_ms = GetTickCount64();
        if (st.drives.empty() || (now_ms - last_drive_refresh_ms) > 15000) {
            refresh_local_drives(st.drives);
            last_drive_refresh_ms = now_ms;
        }
        popover_draw_header(ctx, tr("Penyimpanan", "Storage"), std::to_string(st.drives.size()) + tr(" drive", " drives"), acc);
        float y = 58.0f;
        for (const auto& d : st.drives) {
            if (y + 54.0f > ctx.height - 52.0f) break;
            float ratio = static_cast<float>(d.used_gb) / static_cast<float>(d.total_gb);
            flyout_draw_card(ctx, D2D1::RectF(x0, y, x1, y + 54.0f), 11.0f);
            flyout_draw_text(ctx, "Drive " + d.letter, D2D1::RectF(x0 + 12.0f, y + 8.0f, x0 + 100.0f, y + 26.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
            flyout_draw_text(ctx, std::to_string(d.used_gb) + " / " + std::to_string(d.total_gb) + " GB", D2D1::RectF(x0 + 100.0f, y + 8.0f, x1 - 12.0f, y + 26.0f), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_TRAILING);
            popover_draw_progress_bar(ctx, D2D1::RectF(x0 + 12.0f, y + 34.0f, x1 - 12.0f, y + 42.0f), ratio, ratio > 0.85f ? flyout_rgb(0xEF4444) : acc);
            y += 62.0f;
        }
        RectF stg_r{ x0, ctx.height - 46.0f, w, 32.0f };
        popover_draw_accent_btn(ctx, stg_r, tr("Kelola Penyimpanan", "Manage Storage"), acc, ctx.hovered_id == "pop_stg_s", ctx.pressed_id == "pop_stg_s");
        ctrls.push_back({ "pop_stg_s", stg_r, false, false, [close_fn]() { popover_open_uri("ms-settings:storagesense"); close_fn(); }, nullptr, nullptr });
        return 0.0f;
    }

    return 0.0f;
}

} // namespace gili
