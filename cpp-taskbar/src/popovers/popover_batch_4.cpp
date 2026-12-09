#include "popovers/popover_types.h"
#include "core/i18n.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

std::string format_utc_offset_hhmm(int utc_offset_hours) {
    SYSTEMTIME utc{};
    GetSystemTime(&utc);
    int total_min = (static_cast<int>(utc.wHour) * 60 + static_cast<int>(utc.wMinute)) + utc_offset_hours * 60;
    total_min = ((total_min % 1440) + 1440) % 1440;
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d", total_min / 60, total_min % 60);
    return std::string(buf);
}

} // namespace

float draw_popover_batch_4(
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

    // 25. privasi_kamera_mic — Sensor privacy + quick mute + mic volume + input device switcher
    if (mod_id == "privasi_kamera_mic") {
        D2D1_COLOR_F acc = flyout_rgb(0xEF4444);
        D2D1_COLOR_F blue = flyout_rgb(0x3B82F6);
        const auto* live = popover_find_live(st, "privasi_kamera_mic");
        bool active = (live && live->active);
        popover_draw_header(ctx, tr("Privasi Kam & Mic", "Cam & Mic Privacy"), active ? tr("Aktif", "Active") : tr("Aman", "Safe"), active ? acc : flyout_rgb(0x22C55E));

        // 1. Sensor Status Card
        flyout_draw_card(ctx, D2D1::RectF(x0, 54.0f, x1, 114.0f), 12.0f);
        std::string status_title = active ? tr("Sensor Sedang Diakses", "Sensor In Use") : tr("Kamera & Mic Aman", "Camera & Mic Idle");
        std::string status_sub = (live && !live->tooltip.empty())
            ? tr_live_text(live->tooltip)
            : (active ? tr("Aplikasi sedang memakai kamera atau mikrofon", "An app is using your camera or microphone") : tr("Tidak ada aplikasi mengakses sensor", "No apps are accessing camera or mic"));
        flyout_draw_text(ctx, status_title, D2D1::RectF(x0 + 12.0f, 62.0f, x1 - 12.0f, 84.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, status_sub, D2D1::RectF(x0 + 12.0f, 84.0f, x1 - 12.0f, 106.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);

        // 2. Quick Mute Toggle + Mic Volume Slider Card
        flyout_draw_card(ctx, D2D1::RectF(x0, 122.0f, x1, 214.0f), 12.0f);
        RectF mic_r{ x0, 122.0f, w, 42.0f };
        flyout_draw_text(ctx, tr("Bisukan Mikrofon Cepat", "Quick Mute Microphone"), D2D1::RectF(mic_r.x + 12.0f, mic_r.y, mic_r.x + mic_r.width - 54.0f, mic_r.y + mic_r.height), 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
        flyout_draw_toggle_switch(ctx, D2D1::RectF(mic_r.x + mic_r.width - 48.0f, mic_r.y + 11.0f, mic_r.x + mic_r.width - 12.0f, mic_r.y + 31.0f), st.mic_muted);
        ctrls.push_back({ "pop_prv_mic", mic_r, false, false, [&st, emit_act]() {
            st.mic_muted = !st.mic_muted;
            emit_act({ "module:privasi_kamera_mic", "toggle_mic_mute", "", "", 0.0, st.mic_muted, 0, 0 });
        }, nullptr, nullptr });

        flyout_draw_separator(ctx, x0 + 10.0f, x1 - 10.0f, 164.0f);

        const float eff_mic = st.mic_muted ? 0.0f : std::clamp(st.mic_volume, 0.0f, 1.0f);
        const int mic_pct = static_cast<int>(std::round(eff_mic * 100.0f));
        RectF sl_r{ x0 + 12.0f, 174.0f, w - 62.0f, 28.0f };
        RectF sl_mute_r{ sl_r.x + 2.0f, sl_r.y, 28.0f, 28.0f };
        flyout_draw_pill_slider(ctx, D2D1::RectF(sl_r.x, sl_r.y, sl_r.x + sl_r.width, sl_r.y + sl_r.height), 10.0f, eff_mic);
        D2D1_COLOR_F mic_ic_col = (mic_pct < 16) ? ctx.pal.text : ctx.pal.accent_text;
        flyout_draw_mic_icon(ctx, sl_mute_r.x + 14.0f, sl_mute_r.y + 14.0f, 14.0f, st.mic_muted || mic_pct == 0, mic_ic_col);
        flyout_draw_text(ctx, std::to_string(mic_pct) + "%", D2D1::RectF(sl_r.x + sl_r.width + 6.0f, sl_r.y, x1 - 10.0f, sl_r.y + sl_r.height), 11.5f, DWRITE_FONT_WEIGHT_BOLD, st.mic_muted ? acc : blue, DWRITE_TEXT_ALIGNMENT_TRAILING);

        ctrls.push_back({ "pop_prv_mic_ic", sl_mute_r, false, false, [&st, emit_act]() {
            st.mic_muted = !st.mic_muted;
            emit_act({ "module:privasi_kamera_mic", "toggle_mic_mute", "", "", 0.0, st.mic_muted, 0, 0 });
        }, nullptr, nullptr });
        ctrls.push_back({ "pop_prv_mic_sl", sl_r, true, false, nullptr, nullptr, [&st, emit_act](float v) {
            st.mic_volume = std::clamp(v, 0.0f, 1.0f);
            if (st.mic_muted && st.mic_volume > 0.0f) {
                st.mic_muted = false;
                emit_act({ "module:privasi_kamera_mic", "toggle_mic_mute", "", "", 0.0, false, 0, 0 });
            }
            emit_act({ "module:privasi_kamera_mic", "set_mic_volume", "", "", static_cast<double>(st.mic_volume), false, 0, 0 });
        } });

        // 3. Input Devices (Microphone Switcher)
        flyout_draw_text(
            ctx,
            tr("PERANGKAT MASUKAN", "INPUT DEVICES"),
            D2D1::RectF(x0 + 2.0f, 224.0f, x1, 240.0f),
            10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text_muted
        );

        const float list_top = 244.0f;
        const float list_bottom = ctx.height - 52.0f;
        const float view_h = std::max(40.0f, list_bottom - list_top);
        const float row_h = 38.0f;
        const float row_step = 42.0f;
        float max_scroll = 0.0f;

        if (st.input_endpoints.empty()) {
            flyout_draw_card(ctx, D2D1::RectF(x0, list_top, x1, list_top + 52.0f), 11.0f);
            flyout_draw_text(ctx, tr("Tidak ada mikrofon terdeteksi", "No microphone detected"), D2D1::RectF(x0 + 12.0f, list_top, x1 - 12.0f, list_top + 52.0f), 11.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            const float total_h = static_cast<float>(st.input_endpoints.size()) * row_step - 4.0f;
            max_scroll = std::max(0.0f, total_h - view_h);
            const float sy = std::clamp(ctx.scroll_y, 0.0f, max_scroll);
            ctx.dc->PushAxisAlignedClip(D2D1::RectF(x0 - 2.0f, list_top, x1 + 2.0f, list_bottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            float y = list_top - sy;
            for (size_t i = 0; i < st.input_endpoints.size(); ++i) {
                const auto& ep = st.input_endpoints[i];
                if (y + row_h >= list_top - 2.0f && y <= list_bottom + 2.0f) {
                    RectF er{ x0, y, w, row_h };
                    std::string cid = "pop_prv_ep_" + std::to_string(i);
                    flyout_draw_tile_bg(ctx, D2D1::RectF(er.x, er.y, er.x + er.width, er.y + er.height), 10.0f, ep.is_default, ctx.hovered_id == cid);
                    flyout_draw_radio(ctx, er.x + 15.0f, er.y + row_h * 0.5f, ep.is_default);
                    flyout_draw_device_icon(ctx, er.x + 34.0f, er.y + row_h * 0.5f, 13.5f, ep.device_type.empty() ? "microphone" : ep.device_type, ep.is_default ? ctx.pal.accent_text : ctx.pal.text_2);
                    flyout_draw_text(ctx, ep.name, D2D1::RectF(er.x + 48.0f, er.y, er.x + er.width - 10.0f, er.y + row_h), 11.5f, ep.is_default ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_REGULAR, ep.is_default ? ctx.pal.accent_text : ctx.pal.text);
                    std::string ep_id = ep.id;
                    ctrls.push_back({ cid, er, false, true, [&st, emit_act, ep_id]() {
                        for (auto& e : st.input_endpoints) e.is_default = (e.id == ep_id);
                        emit_act({ "module:privasi_kamera_mic", "set_input_endpoint", ep_id, "", 0.0, false, 0, 0 });
                    }, nullptr, nullptr });
                }
                y += row_step;
            }
            ctx.dc->PopAxisAlignedClip();
        }

        // 4. Footer button
        RectF set_r{ x0, ctx.height - 44.0f, w, 32.0f };
        popover_draw_accent_btn(ctx, set_r, tr("Izin Kamera & Mikrofon", "Camera & Mic Permissions"), blue, ctx.hovered_id == "pop_prv_set", ctx.pressed_id == "pop_prv_set");
        ctrls.push_back({ "pop_prv_set", set_r, false, false, [close_fn]() { popover_open_uri("ms-settings:privacy-microphone"); close_fn(); }, nullptr, nullptr });
        return max_scroll;
    }

    // 26. mixer_suara — Master volume + real per-app audio session sliders with app icons
    if (mod_id == "mixer_suara") {
        D2D1_COLOR_F acc = flyout_rgb(0x3882F6);
        if (const auto* aud = popover_find_live(st, "output_audio"); aud && aud->progress >= 0.0f && ctx.pressed_id != "pop_mix_m") {
            st.master_volume = std::clamp(aud->progress, 0.0f, 1.0f);
            st.master_muted = !aud->active && aud->progress <= 0.001f;
        }
        int vol_pct = static_cast<int>(std::round((st.master_muted ? 0.0f : st.master_volume) * 100.0f));
        popover_draw_header(ctx, tr("Mixer Suara", "Sound Mixer"), std::to_string(vol_pct) + "%", acc);

        flyout_draw_card(ctx, D2D1::RectF(x0, 54.0f, x1, 114.0f), 12.0f);
        flyout_draw_text(ctx, tr("Volume Utama", "Master Volume"), D2D1::RectF(x0 + 12.0f, 60.0f, x1 - 60.0f, 78.0f), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, std::to_string(vol_pct) + "%", D2D1::RectF(x1 - 56.0f, 60.0f, x1 - 12.0f, 78.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_TRAILING);

        RectF sl_r{ x0 + 12.0f, 84.0f, w - 24.0f, 20.0f };
        flyout_draw_pill_slider(ctx, D2D1::RectF(sl_r.x, sl_r.y, sl_r.x + sl_r.width, sl_r.y + sl_r.height), 10.0f, st.master_muted ? 0.0f : st.master_volume);
        ctrls.push_back({ "pop_mix_m", sl_r, true, false, nullptr, nullptr, [&st, emit_act, emit_snap](float v) {
            st.master_volume = std::clamp(v, 0.0f, 1.0f);
            st.master_muted = (st.master_volume <= 0.005f);
            if (auto it = st.live_snapshots.find("output_audio"); it != st.live_snapshots.end()) {
                it->second.progress = st.master_volume;
                it->second.active = !st.master_muted;
            }
            emit_act({ "volume", "set_master_volume", "", "", st.master_volume, false, 0, 0 });
            emit_snap(popover_build_mixer_snapshot(st.master_volume, st.master_muted, st.audio_sessions));
        } });

        flyout_draw_text(
            ctx,
            std::string(tr("APLIKASI AKTIF (", "ACTIVE APPS (")) + std::to_string(st.audio_sessions.size()) + ")",
            D2D1::RectF(x0 + 2.0f, 122.0f, x1, 138.0f),
            10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text_muted
        );

        const float list_top = 142.0f;
        const float list_bottom = ctx.height - 52.0f;
        const float view_h = std::max(40.0f, list_bottom - list_top);
        const float row_h = 42.0f;
        const float row_step = 47.0f;
        float max_scroll = 0.0f;

        if (st.audio_sessions.empty()) {
            flyout_draw_card(ctx, D2D1::RectF(x0, list_top, x1, list_top + 64.0f), 12.0f);
            flyout_draw_text(ctx, tr("Tidak ada aplikasi memutar audio", "No apps playing audio"), D2D1::RectF(x0 + 12.0f, list_top + 18.0f, x1 - 12.0f, list_top + 46.0f), 11.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            const float total_h = static_cast<float>(st.audio_sessions.size()) * row_step - 5.0f;
            max_scroll = std::max(0.0f, total_h - view_h);
            const float sy = std::clamp(ctx.scroll_y, 0.0f, max_scroll);
            const float right_pad = (max_scroll > 1.0f) ? 7.0f : 0.0f;

            ctx.dc->PushAxisAlignedClip(D2D1::RectF(x0 - 2.0f, list_top, x1 + 2.0f, list_bottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            for (size_t i = 0; i < st.audio_sessions.size(); ++i) {
                float y = list_top + static_cast<float>(i) * row_step - sy;
                if (y + row_h < list_top - 4.0f || y > list_bottom + 4.0f) continue;

                auto& sess = st.audio_sessions[i];
                D2D1_RECT_F cr = D2D1::RectF(x0, y, x1 - right_pad, y + row_h);
                flyout_draw_card(ctx, cr, 10.0f);
                const std::string& disp_name = !sess.display_name.empty() ? sess.display_name : sess.name;
                flyout_draw_real_app_icon(
                    ctx,
                    D2D1::RectF(cr.left + 8.0f, cr.top + 8.0f, cr.left + 34.0f, cr.top + 34.0f),
                    "mix_" + std::to_string(sess.pid) + "_" + sess.name,
                    "",
                    sess.exe_path,
                    0,
                    disp_name,
                    6.0f
                );
                int spct = static_cast<int>(std::round((sess.muted ? 0.0f : sess.volume) * 100.0f));
                flyout_draw_text(ctx, disp_name, D2D1::RectF(cr.left + 40.0f, cr.top + 4.0f, cr.right - 46.0f, cr.top + 20.0f), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
                flyout_draw_text(ctx, sess.muted ? "Mute" : (std::to_string(spct) + "%"), D2D1::RectF(cr.right - 44.0f, cr.top + 4.0f, cr.right - 10.0f, cr.top + 20.0f), 10.5f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_TRAILING);

                RectF asl{ cr.left + 40.0f, cr.top + 24.0f, (cr.right - cr.left) - 50.0f, 12.0f };
                flyout_draw_pill_slider(ctx, D2D1::RectF(asl.x, asl.y, asl.x + asl.width, asl.y + asl.height), 6.0f, sess.muted ? 0.0f : sess.volume);
                if (asl.y >= list_top - 4.0f && (asl.y + asl.height) <= list_bottom + 4.0f) {
                    size_t idx = i;
                    RectF mute_icon_r{ cr.left + 4.0f, cr.top + 4.0f, 34.0f, 34.0f };
                    ctrls.push_back({ "pop_mix_m_" + std::to_string(i), mute_icon_r, false, false, [&st, emit_act, emit_snap, idx]() {
                        if (idx < st.audio_sessions.size()) {
                            st.audio_sessions[idx].muted = !st.audio_sessions[idx].muted;
                            emit_act({ "volume", "set_app_mute", "", st.audio_sessions[idx].name, 0.0, st.audio_sessions[idx].muted, 0, st.audio_sessions[idx].pid });
                            emit_snap(popover_build_mixer_snapshot(st.master_volume, st.master_muted, st.audio_sessions));
                        }
                    }, nullptr, nullptr });
                    ctrls.push_back({ "pop_mix_s_" + std::to_string(i), asl, true, false, nullptr, nullptr, [&st, emit_act, emit_snap, idx](float v) {
                        if (idx < st.audio_sessions.size()) {
                            st.audio_sessions[idx].volume = std::clamp(v, 0.0f, 1.0f);
                            st.audio_sessions[idx].muted = (st.audio_sessions[idx].volume <= 0.005f);
                            emit_act({ "volume", "set_app_volume", "", st.audio_sessions[idx].name, static_cast<double>(st.audio_sessions[idx].volume), false, 0, st.audio_sessions[idx].pid });
                            emit_snap(popover_build_mixer_snapshot(st.master_volume, st.master_muted, st.audio_sessions));
                        }
                    } });
                }
            }
            ctx.dc->PopAxisAlignedClip();

            // Subtle iOS scrollbar thumb when list scrolls
            if (max_scroll > 1.0f) {
                float thumb_h = std::max(24.0f, view_h * (view_h / total_h));
                float thumb_y = list_top + (view_h - thumb_h) * (sy / max_scroll);
                winrt::com_ptr<ID2D1SolidColorBrush> sb_br;
                D2D1_COLOR_F sbc = ctx.pal.is_light ? D2D1::ColorF(0, 0, 0, 0.22f) : D2D1::ColorF(1, 1, 1, 0.26f);
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(sbc, sb_br.put())) && sb_br) {
                    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x1 - 3.5f, thumb_y, x1 - 0.5f, thumb_y + thumb_h), 1.5f, 1.5f), sb_br.get());
                }
            }
        }

        RectF mix_r{ x0, ctx.height - 44.0f, w, 30.0f };
        popover_draw_accent_btn(ctx, mix_r, tr("Buka Volume Mixer Lengkap", "Open Full Volume Mixer"), acc, ctx.hovered_id == "pop_mix_open", ctx.pressed_id == "pop_mix_open");
        ctrls.push_back({ "pop_mix_open", mix_r, false, false, [close_fn]() { popover_open_uri("ms-settings:apps-volume"); close_fn(); }, nullptr, nullptr });
        return max_scroll;
    }

    // 27. baterai_perangkat
    if (mod_id == "baterai_perangkat") {
        D2D1_COLOR_F acc = flyout_rgb(0x22C55E);
        const auto* live = popover_find_live(st, "baterai_perangkat");
        const size_t dev_cnt = (live && !live->bars.empty()) ? live->bars.size() : 0;
        popover_draw_header(ctx, tr("Baterai Perangkat", "Device Battery"), dev_cnt > 0 ? (std::to_string(dev_cnt) + tr(" aktif", " active")) : "Bluetooth", acc);
        float y = 58.0f;
        if (dev_cnt > 0) {
            for (size_t i = 0; i < dev_cnt && i < 3; ++i) {
                int pct = std::clamp(static_cast<int>(std::round(live->bars[i] * 100.0f)), 0, 100);
                std::string dname = (i < live->items.size() && !live->items[i].title.empty())
                    ? live->items[i].title
                    : (i == 0 && !live->primary_text.empty() ? live->primary_text : (std::string(tr("Perangkat Bluetooth #", "Bluetooth Device #")) + std::to_string(i + 1)));
                flyout_draw_card(ctx, D2D1::RectF(x0, y, x1, y + 54.0f), 11.0f);
                flyout_draw_text(ctx, dname, D2D1::RectF(x0 + 12.0f, y + 8.0f, x1 - 60.0f, y + 26.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
                flyout_draw_text(ctx, std::to_string(pct) + "%", D2D1::RectF(x1 - 56.0f, y + 8.0f, x1 - 12.0f, y + 26.0f), 11.5f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_TRAILING);
                popover_draw_progress_bar(ctx, D2D1::RectF(x0 + 12.0f, y + 34.0f, x1 - 12.0f, y + 42.0f), static_cast<float>(pct) / 100.0f, acc);
                y += 62.0f;
            }
        } else {
            flyout_draw_card(ctx, D2D1::RectF(x0, 58.0f, x1, 218.0f), 14.0f);
            float midx = (x0 + x1) * 0.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> cbg;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(flyout_rgb(0x3B82F6, 0.16f), cbg.put())) && cbg) {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(midx, 102.0f), 22.0f, 22.0f), cbg.get());
            }
            flyout_draw_device_icon(ctx, midx, 102.0f, 20.0f, "bluetooth", flyout_rgb(0x60A5FA));
            flyout_draw_text(ctx, tr("Tidak ada perangkat terhubung", "No devices connected"), D2D1::RectF(x0 + 14.0f, 134.0f, x1 - 14.0f, 156.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            flyout_draw_multiline_text(ctx, tr("Hubungkan headset, mouse, atau keyboard Bluetooth untuk memantau sisa baterainya di sini.", "Connect a Bluetooth headset, mouse, or keyboard to monitor its battery level here."), D2D1::RectF(x0 + 18.0f, 160.0f, x1 - 18.0f, 206.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        RectF bt_r{ x0, ctx.height - 46.0f, w, 32.0f };
        popover_draw_accent_btn(ctx, bt_r, tr("Kelola Perangkat Bluetooth", "Manage Bluetooth Devices"), flyout_rgb(0x3B82F6), ctx.hovered_id == "pop_bt_set", ctx.pressed_id == "pop_bt_set");
        ctrls.push_back({ "pop_bt_set", bt_r, false, false, [close_fn]() { popover_open_uri("ms-settings:bluetooth"); close_fn(); }, nullptr, nullptr });
        return 0.0f;
    }

    // 28. hotspot_vpn
    if (mod_id == "hotspot_vpn") {
        D2D1_COLOR_F acc = flyout_rgb(0x06B6D4);
        std::string vpn_label;
        if (const auto* live = popover_find_live(st, "hotspot_vpn")) {
            st.hotspot_on = live->active;
            st.vpn_on = (live->badge_text == "vpn");
            if (st.vpn_on) vpn_label = live->secondary_text;
        }
        popover_draw_header(ctx, "Hotspot & VPN", st.hotspot_on ? "Hotspot On" : (st.vpn_on ? "VPN On" : tr("Siaga", "Standby")), acc);

        RectF hs_r{ x0, 58.0f, w, 52.0f };
        flyout_draw_card(ctx, D2D1::RectF(hs_r.x, hs_r.y, hs_r.x + hs_r.width, hs_r.y + hs_r.height), 12.0f);
        flyout_draw_text(ctx, tr("Hotspot Seluler", "Mobile Hotspot"), D2D1::RectF(hs_r.x + 12.0f, hs_r.y + 8.0f, hs_r.x + hs_r.width - 56.0f, hs_r.y + 26.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, st.hotspot_on ? tr("Berbagi koneksi aktif", "Sharing connection") : tr("Ketuk untuk menyalakan", "Tap to turn on"), D2D1::RectF(hs_r.x + 12.0f, hs_r.y + 26.0f, hs_r.x + hs_r.width - 56.0f, hs_r.y + 44.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
        flyout_draw_toggle_switch(ctx, D2D1::RectF(hs_r.x + hs_r.width - 48.0f, hs_r.y + 16.0f, hs_r.x + hs_r.width - 12.0f, hs_r.y + 36.0f), st.hotspot_on);
        ctrls.push_back({ "pop_hs_tog", hs_r, false, false, [&st, emit_act, emit_snap]() {
            st.hotspot_on = !st.hotspot_on;
            ModuleSnapshot s = make_default_module_snapshot("hotspot_vpn");
            s.primary_text = st.hotspot_on ? "Hotspot" : "VPN";
            s.secondary_text = st.hotspot_on ? tr("Aktif", "Active") : tr("Siaga", "Standby");
            s.compact_text = st.hotspot_on ? "ON" : "VPN";
            s.active = st.hotspot_on;
            emit_snap(s);
            emit_act({ "quickSettings", "toggle_hotspot", "", "", 0.0, st.hotspot_on, 0, 0 });
        }, nullptr, nullptr });

        RectF vpn_r{ x0, 122.0f, w, 52.0f };
        flyout_draw_card(ctx, D2D1::RectF(vpn_r.x, vpn_r.y, vpn_r.x + vpn_r.width, vpn_r.y + vpn_r.height), 12.0f);
        if (ctx.hovered_id == "pop_vpn_open") flyout_draw_row_bg(ctx, D2D1::RectF(vpn_r.x, vpn_r.y, vpn_r.x + vpn_r.width, vpn_r.y + vpn_r.height), 12.0f, false, true);
        flyout_draw_text(ctx, tr("Profil VPN Windows", "Windows VPN Profiles"), D2D1::RectF(vpn_r.x + 12.0f, vpn_r.y + 8.0f, vpn_r.x + vpn_r.width - 24.0f, vpn_r.y + 26.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, st.vpn_on ? (vpn_label.empty() ? tr("VPN terhubung", "VPN connected") : vpn_label) : tr("Buka pengaturan VPN & Proxy", "Open VPN & Proxy settings"), D2D1::RectF(vpn_r.x + 12.0f, vpn_r.y + 26.0f, vpn_r.x + vpn_r.width - 24.0f, vpn_r.y + 44.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, st.vpn_on ? acc : ctx.pal.text_muted);
        ctrls.push_back({ "pop_vpn_open", vpn_r, false, false, [close_fn]() { popover_open_uri("ms-settings:network-vpn"); close_fn(); }, nullptr, nullptr });
        return 0.0f;
    }

    // 29. sedang_diputar — iOS 18 Control Center Now Playing card
    if (mod_id == "sedang_diputar") {
        D2D1_COLOR_F acc = flyout_rgb(0x1DB954);
        const auto* live = popover_find_live(st, "sedang_diputar");
        const bool playing = (live && live->active);
        const std::string title = (live && !live->primary_text.empty()) ? live->primary_text : tr("Tidak ada media aktif", "No active media");
        const std::string artist = (live && !live->secondary_text.empty()) ? live->secondary_text : tr("Putar lagu di Spotify / Browser", "Play music in Spotify or Browser");
        const std::string thumb = live ? live->thumbnail_data_url : "";
        const float ratio = (live && live->progress >= 0.0f) ? std::clamp(live->progress, 0.0f, 1.0f) : 0.0f;
        const int pos_s = live ? static_cast<int>(std::max(0.0f, live->position_sec)) : 0;
        const int dur_s = live ? static_cast<int>(std::max(0.0f, live->duration_sec)) : 0;

        popover_draw_header(
            ctx,
            tr("Sedang Diputar", "Now Playing"),
            playing ? tr("Aktif", "Playing") : tr("Jeda", "Paused"),
            acc
        );

        // Top section: Large iOS squircle album art (left) + status/title/artist (right)
        const float art_sz = 84.0f;
        D2D1_RECT_F art_r = D2D1::RectF(x0 + 2.0f, 58.0f, x0 + 2.0f + art_sz, 58.0f + art_sz);
        popover_draw_media_cover_art(ctx, art_r, 16.0f, "pop_art_" + title + "_" + artist, thumb);

        const float tx0 = art_r.right + 14.0f;
        const float tx1 = x1 - 4.0f;

        // Compact live status pill + mini 3-bar waveform
        winrt::com_ptr<ID2D1SolidColorBrush> pill_bg, dot_br;
        ctx.dc->CreateSolidColorBrush(
            ctx.pal.is_light ? D2D1::ColorF(0.06f, 0.09f, 0.16f, 0.07f) : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.09f),
            pill_bg.put()
        );
        ctx.dc->CreateSolidColorBrush(playing ? acc : ctx.pal.text_muted, dot_br.put());
        D2D1_RECT_F badge_r = D2D1::RectF(tx0, 62.0f, tx0 + (playing ? 102.0f : 74.0f), 82.0f);
        if (pill_bg) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(badge_r, 10.0f, 10.0f), pill_bg.get());
        if (dot_br) {
            if (playing) {
                const float bh[3] = { 6.0f, 10.0f, 7.5f };
                for (int b = 0; b < 3; ++b) {
                    float bx = badge_r.left + 8.0f + b * 3.8f;
                    float h_bar = bh[b];
                    ctx.dc->FillRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(bx, badge_r.top + 10.0f - h_bar * 0.5f, bx + 2.2f, badge_r.top + 10.0f + h_bar * 0.5f), 1.1f, 1.1f),
                        dot_br.get()
                    );
                }
            } else {
                ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(badge_r.left + 11.0f, badge_r.top + 10.0f), 3.2f, 3.2f), dot_br.get());
            }
        }
        flyout_draw_text(
            ctx,
            playing ? tr("Sedang Diputar", "Now Playing") : tr("Dijeda", "Paused"),
            D2D1::RectF(badge_r.left + (playing ? 22.0f : 19.0f), badge_r.top, badge_r.right - 6.0f, badge_r.bottom),
            10.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            playing ? acc : ctx.pal.text_muted
        );

        flyout_draw_text(ctx, title, D2D1::RectF(tx0, 88.0f, tx1, 112.0f), 15.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, artist, D2D1::RectF(tx0, 112.0f, tx1, 134.0f), 12.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);

        // Middle section: iOS glass scrubber progress bar + circular thumb + mm:ss timestamps
        const float bar_y = 166.0f;
        const float bar_h = 6.0f;
        D2D1_RECT_F track_r = D2D1::RectF(x0 + 2.0f, bar_y, x1 - 2.0f, bar_y + bar_h);
        D2D1_COLOR_F fill_col = ctx.pal.is_light
            ? D2D1::ColorF(0.08f, 0.11f, 0.18f, 0.88f)
            : D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.94f);
        popover_draw_progress_bar(ctx, track_r, ratio, fill_col);

        // Sleek circular scrubber knob
        const float knob_x = track_r.left + (track_r.right - track_r.left) * ratio;
        const float knob_y = bar_y + bar_h * 0.5f;
        winrt::com_ptr<ID2D1SolidColorBrush> knob_sh, knob_br;
        ctx.dc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.28f), knob_sh.put());
        ctx.dc->CreateSolidColorBrush(fill_col, knob_br.put());
        if (knob_sh) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knob_x, knob_y + 1.0f), 6.2f, 6.2f), knob_sh.get());
        if (knob_br) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(knob_x, knob_y), 5.6f, 5.6f), knob_br.get());
        if (dur_s > 0) {
            RectF seek_hit{ track_r.left, bar_y - 8.0f, track_r.right - track_r.left, bar_h + 16.0f };
            float total_sec_f = static_cast<float>(dur_s);
            ctrls.push_back({ "pop_np_seek", seek_hit, true, false, nullptr, nullptr, [emit_act, total_sec_f](float v) {
                float sec = std::clamp(v, 0.0f, 1.0f) * total_sec_f;
                emit_act({ "quickSettings", "media_seek", "", "", static_cast<double>(sec), false, 0, 0 });
            } });
        }

        std::string elapsed_str = (dur_s > 0) ? popover_format_mmss(pos_s) : "0:00";
        std::string dur_str = (dur_s > 0) ? popover_format_mmss(dur_s) : "--:--";
        flyout_draw_text(ctx, elapsed_str, D2D1::RectF(track_r.left, bar_y + 12.0f, track_r.left + 64.0f, bar_y + 30.0f), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted);
        flyout_draw_text(ctx, dur_str, D2D1::RectF(track_r.right - 64.0f, bar_y + 12.0f, track_r.right, bar_y + 30.0f), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_TRAILING);

        // Bottom section: Pure iOS circular vector media transport controls (Prev / Hero Play-Pause / Next)
        const float mid_x = (x0 + x1) * 0.5f;
        const float ctrl_cy = 250.0f;
        const float side_r = 24.0f;
        const float hero_r = 30.0f;
        const float spacing = 74.0f;

        struct TransportBtn { const char* id; const char* cmd; float cx; float rad; int glyph_kind; bool hero; };
        const TransportBtn btns[3] = {
            { "pop_np_prev", "prev", mid_x - spacing, side_r, 0, false },
            { "pop_np_play_pause", "play_pause", mid_x, hero_r, playing ? 2 : 1, true },
            { "pop_np_next", "next", mid_x + spacing, side_r, 3, false },
        };

        for (const auto& b : btns) {
            const bool hov = (ctx.hovered_id == b.id);
            const bool prs = (ctx.pressed_id == b.id);
            const float draw_r = prs ? (b.rad * 0.94f) : (hov ? (b.rad * 1.04f) : b.rad);

            if (b.hero) {
                winrt::com_ptr<ID2D1SolidColorBrush> sh, bg;
                ctx.dc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, ctx.pal.is_light ? 0.16f : 0.32f), sh.put());
                D2D1_COLOR_F hero_bg = ctx.pal.is_light
                    ? D2D1::ColorF(0.09f, 0.11f, 0.16f, prs ? 0.85f : 0.96f)
                    : D2D1::ColorF(1.0f, 1.0f, 1.0f, prs ? 0.84f : 0.96f);
                ctx.dc->CreateSolidColorBrush(hero_bg, bg.put());
                if (sh) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(b.cx, ctrl_cy + 3.0f), draw_r, draw_r), sh.get());
                if (bg) ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(b.cx, ctrl_cy), draw_r, draw_r), bg.get());
                D2D1_COLOR_F glyph_col = ctx.pal.is_light
                    ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.98f)
                    : D2D1::ColorF(0.08f, 0.09f, 0.12f, 0.96f);
                popover_draw_media_transport_glyph(ctx, b.cx, ctrl_cy, 22.0f, b.glyph_kind, glyph_col);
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
                popover_draw_media_transport_glyph(ctx, b.cx, ctrl_cy, 21.0f, b.glyph_kind, ctx.pal.text);
            }

            RectF hit_r{ b.cx - b.rad, ctrl_cy - b.rad, b.rad * 2.0f, b.rad * 2.0f };
            std::string cmd = b.cmd;
            ctrls.push_back({ b.id, hit_r, false, false, [emit_act, cmd]() {
                emit_act({ "quickSettings", "media_action", cmd, "", 0.0, false, 0, 0 });
            }, nullptr, nullptr });
        }
        return 0.0f;
    }

    // 30. cuaca — rich iOS Weather atmospheric sky card + volumetric weather art + hourly forecast icons
    if (mod_id == "cuaca") {
        D2D1_COLOR_F acc = flyout_rgb(0x38BDF8);
        const auto* live = popover_find_live(st, "cuaca");
        const std::string temp_s = (live && !live->primary_text.empty()) ? live->primary_text : "29\xC2\xB0";
        const std::string cond_s = (live && !live->secondary_text.empty()) ? tr_live_text(live->secondary_text) : tr("Cerah Berawan", "Partly Cloudy");
        int w_kind = live ? std::clamp(live->active_index, 0, 2) : 1;
        {
            std::string cl = cond_s;
            for (char& c : cl) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (cl.find("gerimis") != std::string::npos || cl.find("drizzle") != std::string::npos || cl.find("hujan") != std::string::npos || cl.find("rain") != std::string::npos || cl.find("badai") != std::string::npos || cl.find("storm") != std::string::npos) w_kind = 2;
            else if (cl.find("cerah") != std::string::npos || cl.find("clear") != std::string::npos || cl.find("sun") != std::string::npos) w_kind = (cl.find("berawan") != std::string::npos || cl.find("cloud") != std::string::npos) ? 1 : 0;
        }

        popover_draw_header(ctx, tr("Cuaca Lokal", "Local Weather"), live ? live->compact_text : "29\xC2\xB0", acc);

        // Atmospheric sky gradient hero card
        D2D1_RECT_F hero = D2D1::RectF(x0, 54.0f, x1, 174.0f);
        D2D1_GRADIENT_STOP sk_stops[2] = {
            { 0.0f, w_kind == 0 ? flyout_rgb(0x0284C7, 0.85f) : (w_kind == 2 ? flyout_rgb(0x1E3A5F, 0.90f) : flyout_rgb(0x1D4ED8, 0.72f)) },
            { 1.0f, w_kind == 0 ? flyout_rgb(0x38BDF8, 0.70f) : (w_kind == 2 ? flyout_rgb(0x0F172A, 0.88f) : flyout_rgb(0x1E293B, 0.82f)) }
        };
        winrt::com_ptr<ID2D1GradientStopCollection> skc;
        winrt::com_ptr<ID2D1LinearGradientBrush> skb;
        if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(sk_stops, 2, skc.put())) && skc
            && SUCCEEDED(ctx.dc->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(hero.left, hero.top), D2D1::Point2F(hero.right, hero.bottom)),
                skc.get(), skb.put())) && skb) {
            ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(hero, 16.0f, 16.0f), skb.get());
        }
        winrt::com_ptr<ID2D1SolidColorBrush> hbd;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.22f), hbd.put())) && hbd) {
            ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(hero, 16.0f, 16.0f), hbd.get(), 1.0f);
        }

        // Left: big white temperature + condition; Right: large volumetric sun/cloud/rain vector art
        flyout_draw_text(ctx, temp_s, D2D1::RectF(hero.left + 18.0f, hero.top + 14.0f, hero.left + 150.0f, hero.top + 66.0f), 42.0f, DWRITE_FONT_WEIGHT_BOLD, D2D1::ColorF(1, 1, 1, 0.98f));
        flyout_draw_text(ctx, cond_s, D2D1::RectF(hero.left + 20.0f, hero.top + 68.0f, hero.left + 168.0f, hero.top + 90.0f), 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, D2D1::ColorF(1, 1, 1, 0.92f));
        flyout_draw_text(ctx, w_kind == 2 ? tr("Bawa payung saat keluar", "Bring an umbrella outside") : (w_kind == 0 ? tr("Langit cerah hari ini", "Clear skies today") : tr("Berawan ringan hari ini", "Light clouds today")), D2D1::RectF(hero.left + 20.0f, hero.top + 90.0f, hero.left + 182.0f, hero.top + 108.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, D2D1::ColorF(1, 1, 1, 0.72f));
        popover_draw_weather_art(ctx, hero.right - 56.0f, hero.top + 56.0f, 76.0f, w_kind);

        // Hourly forecast cards with mini vector weather icons
        int base_t = 30;
        try { base_t = std::clamp(std::stoi(temp_s), 5, 48); } catch (...) {}
        struct Forecast { const char* hr; int delta; int kind; };
        const Forecast fc[4] = {
            { tr("+3j", "+3h"), 0, w_kind },
            { tr("+6j", "+6h"), 1, (w_kind == 2 ? 2 : 1) },
            { tr("+9j", "+9h"), -2, 1 },
            { tr("+12j", "+12h"), -4, 1 },
        };
        float fw = (w - 18.0f) / 4.0f;
        for (int i = 0; i < 4; ++i) {
            D2D1_RECT_F fr = D2D1::RectF(x0 + i * (fw + 6.0f), 188.0f, x0 + i * (fw + 6.0f) + fw, 294.0f);
            flyout_draw_card(ctx, fr, 12.0f);
            flyout_draw_text(ctx, fc[i].hr, D2D1::RectF(fr.left, fr.top + 10.0f, fr.right, fr.top + 28.0f), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
            popover_draw_weather_art(ctx, (fr.left + fr.right) * 0.5f, fr.top + 52.0f, 28.0f, fc[i].kind);
            flyout_draw_text(ctx, std::to_string(base_t + fc[i].delta) + "\xC2\xB0", D2D1::RectF(fr.left, fr.top + 74.0f, fr.right, fr.top + 96.0f), 13.5f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        return 0.0f;
    }

    // 31. jam_dunia
    if (mod_id == "jam_dunia") {
        D2D1_COLOR_F acc = flyout_rgb(0x6366F1);
        popover_draw_header(ctx, tr("Jam Dunia", "World Clock"), tr("Pilih Kota", "Pick City"), acc);
        struct City { const char* name; const char* tz; int offset; };
        const City cities[4] = {
            { "Jakarta", "WIB (UTC+7)", 7 },
            { "Tokyo", "JST (UTC+9)", 9 },
            { "London", "UTC+0", 0 },
            { "New York", "UTC-5", -5 },
        };
        float y = 58.0f;
        for (int i = 0; i < 4; ++i) {
            RectF rr{ x0, y, w, 48.0f };
            std::string cid = "pop_wc_" + std::to_string(i);
            flyout_draw_card(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 11.0f);
            if (ctx.hovered_id == cid) flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 11.0f, false, true);
            flyout_draw_text(ctx, cities[i].name, D2D1::RectF(x0 + 12.0f, y + 6.0f, x1 - 74.0f, y + 24.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
            flyout_draw_text(ctx, cities[i].tz, D2D1::RectF(x0 + 12.0f, y + 24.0f, x1 - 74.0f, y + 42.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
            std::string hhmm = format_utc_offset_hhmm(cities[i].offset);
            flyout_draw_text(ctx, hhmm, D2D1::RectF(x1 - 74.0f, y, x1 - 12.0f, y + 48.0f), 16.0f, DWRITE_FONT_WEIGHT_BOLD, acc, DWRITE_TEXT_ALIGNMENT_TRAILING);
            std::string cname = cities[i].name;
            int off = cities[i].offset;
            ctrls.push_back({ cid, rr, false, false, [emit_snap, cname, off]() {
                ModuleSnapshot s = make_default_module_snapshot("jam_dunia");
                std::string t = format_utc_offset_hhmm(off);
                s.primary_text = t;
                s.secondary_text = cname;
                s.compact_text = t;
                s.active_index = off + 12; // encode UTC offset + 12 so pill updates live every minute!
                emit_snap(s);
            }, nullptr, nullptr });
            y += 56.0f;
        }
        return 0.0f;
    }

    // 32. visualizer
    if (mod_id == "visualizer") {
        D2D1_COLOR_F acc = flyout_rgb(0xEC4899);
        popover_draw_header(ctx, "Audio Visualizer", st.spectrum.is_playing ? "Live 16B" : tr("Siaga", "Standby"), acc);
        D2D1_RECT_F box = D2D1::RectF(x0, 58.0f, x1, 206.0f);
        flyout_draw_card(ctx, box, 14.0f);

        const float bw = (w - 28.0f - 15.0f * 4.0f) / 16.0f;
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(acc, br.put())) && br) {
            for (int b = 0; b < 16; ++b) {
                float amp = st.spectrum.has_live_data
                    ? std::clamp(st.spectrum.bands[static_cast<size_t>(b)], 0.08f, 1.0f)
                    : (0.18f + 0.14f * std::sin(static_cast<float>(b) * 0.7f));
                float bh = std::max(8.0f, amp * 118.0f);
                float bx = x0 + 14.0f + static_cast<float>(b) * (bw + 4.0f);
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(bx, box.bottom - 14.0f - bh, bx + bw, box.bottom - 14.0f), 3.0f, 3.0f), br.get());
            }
        }

        RectF pp_r{ x0, ctx.height - 46.0f, w, 32.0f };
        popover_draw_accent_btn(ctx, pp_r, "Play / Pause Media", acc, ctx.hovered_id == "pop_viz_pp", ctx.pressed_id == "pop_viz_pp");
        ctrls.push_back({ "pop_viz_pp", pp_r, false, false, [emit_act]() {
            emit_act({ "quickSettings", "media_action", "play_pause", "", 0.0, false, 0, 0 });
        }, nullptr, nullptr });
        return 0.0f;
    }

    return 0.0f;
}

} // namespace gili
