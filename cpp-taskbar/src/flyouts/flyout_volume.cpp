#include "flyouts/flyout_volume.h"
#include "core/i18n.h"
#include "widgets/module_visuals.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace gili {

void compute_volume_flyout_size(const VolumeFlyoutState& state, float& out_w, float& out_h) {
    out_w = 400.0f;
    float content_h = 0.0f;
    // Output devices section
    content_h += 28.0f + (state.endpoints.empty() ? 48.0f : static_cast<float>(state.endpoints.size()) * 54.0f) + 8.0f;
    // Input devices + mic volume slider
    content_h += 28.0f + (state.input_endpoints.empty() ? 38.0f : static_cast<float>(state.input_endpoints.size()) * 52.0f) + 42.0f + 6.0f;
    // Spatial sound (2 rows)
    content_h += 28.0f + 92.0f + 8.0f;
    // Volume mixer header + master volume slider
    content_h += 34.0f + 44.0f;
    // Per-app audio sessions
    if (!state.sessions.empty()) {
        content_h += 10.0f + static_cast<float>(state.sessions.size()) * 46.0f;
    }
    out_h = std::clamp(108.0f + content_h + 4.0f, 340.0f, 560.0f);
}

float draw_volume_flyout(
    FlyoutDrawCtx& ctx,
    VolumeFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& on_back
) {
    const float pad = 14.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float header_y = pad;
    const float header_h = 34.0f;

    // 1. Header: circular 32x32 Back button + "Output suara" + "Win + Ctrl + V" badge
    const RectF back_r{ x0, header_y + 1.0f, 32.0f, 32.0f };
    bool back_hov = (ctx.hovered_id == "vol_back");
    bool back_prs = (ctx.pressed_id == "vol_back");
    flyout_draw_chip(ctx, D2D1::RectF(back_r.x, back_r.y, back_r.x + back_r.width, back_r.y + back_r.height), 16.0f, back_hov, back_prs);
    flyout_draw_chevron_left(ctx, back_r.x + 16.0f, back_r.y + 16.0f, 15.0f, back_hov ? ctx.pal.text : ctx.pal.text_2);
    out_controls.push_back({ "vol_back", back_r, false, false, on_back, nullptr, nullptr });

    const float badge_w = 88.0f;
    const float badge_h = 20.0f;
    D2D1_RECT_F badge_r = D2D1::RectF(x1 - badge_w, header_y + (header_h - badge_h) * 0.5f, x1, header_y + (header_h + badge_h) * 0.5f);
    winrt::com_ptr<ID2D1SolidColorBrush> sep_br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.separator, sep_br.put())) && sep_br) {
        ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(badge_r, 7.0f, 7.0f), sep_br.get(), 1.0f);
    }
    flyout_draw_text(ctx, "Win + Ctrl + V", badge_r, 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);

    flyout_draw_text(
        ctx,
        tr("Suara & Mikrofon", "Sound & Microphone"),
        D2D1::RectF(back_r.x + back_r.width + 10.0f, header_y, badge_r.left - 8.0f, header_y + header_h),
        15.0f,
        DWRITE_FONT_WEIGHT_SEMI_BOLD,
        ctx.pal.text
    );

    // 2. Footer ("Pengaturan volume lainnya >")
    const float footer_h = 44.0f;
    const float footer_y = ctx.height - footer_h;
    flyout_draw_separator(ctx, 0.0f, ctx.width, footer_y);

    const RectF more_r{ x0, footer_y + 8.0f, 195.0f, 28.0f };
    flyout_draw_text(ctx, tr("Pengaturan volume lainnya", "More volume settings"), D2D1::RectF(more_r.x, more_r.y, more_r.x + 168.0f, more_r.y + more_r.height), 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.link);
    flyout_draw_chevron_right(ctx, more_r.x + 172.0f, more_r.y + more_r.height * 0.5f, 11.5f, ctx.pal.link);
    out_controls.push_back({
        "vol_more_settings",
        more_r,
        false,
        false,
        [emit_action]() { emit_action({ "volume", "open_mixer_settings", "", "", 0.0, false, 0, 0 }); },
        nullptr,
        nullptr,
    });

    // 3. Scrollable main body
    const float body_top = header_y + header_h + 10.0f;
    const float body_bottom = footer_y - 6.0f;
    const float body_h = std::max(60.0f, body_bottom - body_top);
    ctx.dc->PushAxisAlignedClip(D2D1::RectF(x0 - 2.0f, body_top, x1 + 2.0f, body_bottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    float y = body_top - ctx.scroll_y;

    // --- Section 1: Output devices ---
    flyout_draw_text(ctx, tr("Perangkat keluaran", "Output devices"), D2D1::RectF(x0, y, x1, y + 24.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    y += 28.0f;

    if (state.endpoints.empty()) {
        flyout_draw_text(ctx, tr("Mencari perangkat audio...", "Searching for audio devices..."), D2D1::RectF(x0, y, x1, y + 44.0f), 12.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        y += 48.0f;
    } else {
        for (size_t i = 0; i < state.endpoints.size(); ++i) {
            const auto& ep = state.endpoints[i];
            std::string rid = "vol_ep_" + std::to_string(i);
            RectF rr{ x0, y, x1 - x0, 50.0f };
            bool hov = (ctx.hovered_id == rid);
            if (y + 50.0f >= body_top - 4.0f && y <= body_bottom + 4.0f) {
                flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 13.0f, ep.is_default, hov);
                D2D1_RECT_F icon_card = D2D1::RectF(rr.x + 10.0f, rr.y + 8.0f, rr.x + 44.0f, rr.y + 42.0f);
                flyout_draw_card(ctx, icon_card, 10.0f);
                flyout_draw_device_icon(ctx, icon_card.left + 17.0f, icon_card.top + 17.0f, 16.5f, ep.device_type, ep.is_default ? ctx.pal.text : ctx.pal.text_2);

                const float tx0 = icon_card.right + 12.0f;
                const float tx1 = rr.x + rr.width - 34.0f;
                flyout_draw_text(ctx, ep.name, D2D1::RectF(tx0, rr.y + 7.0f, tx1, rr.y + 26.0f), 13.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
                flyout_draw_text(ctx, ep.desc.empty() ? tr("Perangkat Audio", "Audio Device") : ep.desc, D2D1::RectF(tx0, rr.y + 25.0f, tx1, rr.y + 42.0f), 11.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
                flyout_draw_radio(ctx, rr.x + rr.width - 19.0f, rr.y + 25.0f, ep.is_default);

                out_controls.push_back({
                    rid,
                    rr,
                    false,
                    true,
                    [&state, emit_action, ep_id = ep.id]() {
                        for (auto& d : state.endpoints) d.is_default = (d.id == ep_id);
                        emit_action({ "volume", "set_endpoint", ep_id, "", 0.0, false, 0, 0 });
                    },
                    nullptr,
                    nullptr,
                });
            }
            y += 54.0f;
        }
    }

    y += 8.0f;

    // --- Section 2: Input devices (Microphone) + Mic Volume slider ---
    flyout_draw_text(ctx, tr("Perangkat masukan (Mikrofon)", "Input devices (Microphone)"), D2D1::RectF(x0, y, x1, y + 24.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    y += 28.0f;

    if (state.input_endpoints.empty()) {
        flyout_draw_text(ctx, tr("Tidak ada mikrofon terdeteksi", "No microphone detected"), D2D1::RectF(x0, y, x1, y + 34.0f), 12.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        y += 38.0f;
    } else {
        for (size_t i = 0; i < state.input_endpoints.size(); ++i) {
            const auto& ep = state.input_endpoints[i];
            std::string rid = "vol_in_ep_" + std::to_string(i);
            RectF rr{ x0, y, x1 - x0, 48.0f };
            bool hov = (ctx.hovered_id == rid);
            if (y + 48.0f >= body_top - 4.0f && y <= body_bottom + 4.0f) {
                flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 13.0f, ep.is_default, hov);
                D2D1_RECT_F icon_card = D2D1::RectF(rr.x + 10.0f, rr.y + 7.0f, rr.x + 44.0f, rr.y + 41.0f);
                flyout_draw_card(ctx, icon_card, 10.0f);
                flyout_draw_device_icon(ctx, icon_card.left + 17.0f, icon_card.top + 17.0f, 16.5f, ep.device_type.empty() ? "microphone" : ep.device_type, ep.is_default ? ctx.pal.text : ctx.pal.text_2);

                const float tx0 = icon_card.right + 12.0f;
                const float tx1 = rr.x + rr.width - 34.0f;
                flyout_draw_text(ctx, ep.name, D2D1::RectF(tx0, rr.y + 6.0f, tx1, rr.y + 25.0f), 13.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
                flyout_draw_text(ctx, ep.desc.empty() ? tr("Perangkat Input", "Input Device") : ep.desc, D2D1::RectF(tx0, rr.y + 24.0f, tx1, rr.y + 41.0f), 11.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
                flyout_draw_radio(ctx, rr.x + rr.width - 19.0f, rr.y + 24.0f, ep.is_default);

                out_controls.push_back({
                    rid,
                    rr,
                    false,
                    true,
                    [&state, emit_action, ep_id = ep.id]() {
                        for (auto& d : state.input_endpoints) d.is_default = (d.id == ep_id);
                        emit_action({ "volume", "set_input_endpoint", ep_id, "", 0.0, false, 0, 0 });
                    },
                    nullptr,
                    nullptr,
                });
            }
            y += 52.0f;
        }
    }

    // Mic Volume thick 34px pill slider + embedded click-to-mute mic icon + %
    {
        const float eff_mic = state.mic_muted ? 0.0f : mod_safe_clamp(state.mic_volume, 0.0f, 1.0f, 0.80f);
        const int pct = static_cast<int>(std::round(eff_mic * 100.0f));
        const RectF sl_r{ x0, y, (x1 - x0) - 48.0f, 34.0f };
        const RectF mute_r{ x0 + 4.0f, y, 32.0f, 34.0f };
        if (y + 34.0f >= body_top - 4.0f && y <= body_bottom + 4.0f) {
            flyout_draw_pill_slider(ctx, D2D1::RectF(sl_r.x, sl_r.y, sl_r.x + sl_r.width, sl_r.y + sl_r.height), 12.0f, eff_mic);
            D2D1_COLOR_F ic_col = (pct < 14) ? ctx.pal.text : ctx.pal.accent_text;
            flyout_draw_mic_icon(ctx, mute_r.x + 16.0f, mute_r.y + 17.0f, 15.5f, state.mic_muted || pct == 0, ic_col);

            char pbuf[12]{};
            std::snprintf(pbuf, sizeof(pbuf), "%d%%", pct);
            flyout_draw_text(ctx, pbuf, D2D1::RectF(sl_r.x + sl_r.width + 8.0f, y, x1, y + 34.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_TRAILING);

            out_controls.push_back({
                "vol_mic_mute",
                mute_r,
                false,
                true,
                [&state, emit_action]() {
                    state.mic_muted = !state.mic_muted;
                    emit_action({ "volume", "set_mic_mute", "", "", 0.0, state.mic_muted, 0, 0 });
                },
                nullptr,
                nullptr,
            });
            out_controls.push_back({
                "vol_mic_slider",
                sl_r,
                true,
                true,
                nullptr,
                nullptr,
                [&state, emit_action](float v) {
                    state.mic_volume = std::clamp(v, 0.0f, 1.0f);
                    if (state.mic_muted && state.mic_volume > 0.0f) {
                        state.mic_muted = false;
                        emit_action({ "volume", "set_mic_mute", "", "", 0.0, false, 0, 0 });
                    }
                    emit_action({ "volume", "set_mic_volume", "", "", static_cast<double>(state.mic_volume), false, 0, 0 });
                },
            });
        }
        y += 42.0f;
    }

    y += 6.0f;

    // --- Section 3: Spatial sound ---
    flyout_draw_text(ctx, tr("Suara spasial", "Spatial sound"), D2D1::RectF(x0, y, x1, y + 24.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    y += 28.0f;

    auto draw_spatial_row = [&](const std::string& rid, const std::string& label, bool selected) {
        RectF rr{ x0, y, x1 - x0, 42.0f };
        bool hov = (ctx.hovered_id == rid);
        if (y + 42.0f >= body_top - 4.0f && y <= body_bottom + 4.0f) {
            flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 12.0f, selected, hov);
            flyout_draw_text(ctx, label, D2D1::RectF(rr.x + 10.0f, rr.y, rr.x + rr.width - 34.0f, rr.y + rr.height), 13.0f, DWRITE_FONT_WEIGHT_MEDIUM, selected ? ctx.pal.text : ctx.pal.text_2);
            flyout_draw_radio(ctx, rr.x + rr.width - 19.0f, rr.y + 21.0f, selected);
            out_controls.push_back({
                rid,
                rr,
                false,
                true,
                [emit_action]() { emit_action({ "volume", "open_sound_settings", "", "", 0.0, false, 0, 0 }); },
                nullptr,
                nullptr,
            });
        }
        y += 46.0f;
    };
    draw_spatial_row("vol_spatial_off", tr("Mati", "Off"), !state.spatial.is_enabled);
    draw_spatial_row(
        "vol_spatial_on",
        state.spatial.format_name.empty() ? tr("Windows Sonic untuk Headphone", "Windows Sonic for Headphones") : state.spatial.format_name,
        state.spatial.is_enabled
    );

    y += 8.0f;

    // --- Section 3: Volume mixer ---
    flyout_draw_text(ctx, tr("Mixer volume", "Volume mixer"), D2D1::RectF(x0, y, x1 - 34.0f, y + 28.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    {
        RectF sbtn{ x1 - 28.0f, y, 28.0f, 28.0f };
        bool shov = (ctx.hovered_id == "vol_mixer_settings");
        flyout_draw_chip(ctx, D2D1::RectF(sbtn.x, sbtn.y, sbtn.x + sbtn.width, sbtn.y + sbtn.height), 9.0f, shov, false);
        flyout_draw_settings_icon(ctx, sbtn.x + 14.0f, sbtn.y + 14.0f, 13.5f, shov ? ctx.pal.text : ctx.pal.text_2);
        if (y + 28.0f >= body_top && y <= body_bottom) {
            out_controls.push_back({
                "vol_mixer_settings",
                sbtn,
                false,
                true,
                [emit_action]() { emit_action({ "volume", "open_mixer_settings", "", "", 0.0, false, 0, 0 }); },
                nullptr,
                nullptr,
            });
        }
    }
    y += 34.0f;

    // Master Volume thick 36px pill slider + embedded mute button + %
    {
        const float eff_vol = state.master_muted ? 0.0f : mod_safe_clamp(state.master_volume, 0.0f, 1.0f, 0.72f);
        const int pct = static_cast<int>(std::round(eff_vol * 100.0f));
        const RectF sl_r{ x0, y, (x1 - x0) - 48.0f, 36.0f };
        const RectF mute_r{ x0 + 4.0f, y, 32.0f, 36.0f };
        if (y + 36.0f >= body_top - 4.0f && y <= body_bottom + 4.0f) {
            flyout_draw_pill_slider(ctx, D2D1::RectF(sl_r.x, sl_r.y, sl_r.x + sl_r.width, sl_r.y + sl_r.height), 12.0f, eff_vol);
            D2D1_COLOR_F ic_col = (pct < 14) ? ctx.pal.text : ctx.pal.accent_text;
            int spk_lv = (state.master_muted || pct == 0) ? 0 : (pct < 45 ? 1 : 2);
            flyout_draw_speaker_icon(ctx, mute_r.x + 16.0f, mute_r.y + 18.0f, 16.0f, spk_lv, ic_col);

            char pbuf[12]{};
            std::snprintf(pbuf, sizeof(pbuf), "%d%%", pct);
            flyout_draw_text(ctx, pbuf, D2D1::RectF(sl_r.x + sl_r.width + 8.0f, y, x1, y + 36.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_TRAILING);

            // Mute click zone on left side of master slider (top hit priority)
            out_controls.push_back({
                "vol_master_mute",
                mute_r,
                false,
                true,
                [&state, emit_action]() {
                    state.master_muted = !state.master_muted;
                    emit_action({ "volume", "set_master_mute", "", "", 0.0, state.master_muted, 0, 0 });
                },
                nullptr,
                nullptr,
            });
            // Full draggable slider track
            out_controls.push_back({
                "vol_master_slider",
                sl_r,
                true,
                true,
                nullptr,
                nullptr,
                [&state, emit_action](float v) {
                    state.master_volume = std::clamp(v, 0.0f, 1.0f);
                    if (state.master_muted && state.master_volume > 0.0f) state.master_muted = false;
                    emit_action({ "volume", "set_master_volume", "", "", static_cast<double>(state.master_volume), false, 0, 0 });
                },
            });
        }
        y += 44.0f;
    }

    // Per-App Audio Sessions
    if (!state.sessions.empty()) {
        flyout_draw_separator(ctx, x0, x1, y + 2.0f);
        y += 10.0f;

        for (size_t i = 0; i < state.sessions.size(); ++i) {
            auto& sess = state.sessions[i];
            const float eff = sess.muted ? 0.0f : mod_safe_clamp(sess.volume, 0.0f, 1.0f, 0.8f);
            const int pct = static_cast<int>(std::round(eff * 100.0f));
            if (y + 42.0f >= body_top - 4.0f && y <= body_bottom + 4.0f) {
                RectF icon_r{ x0, y + 6.0f, 30.0f, 30.0f };
                flyout_draw_card(ctx, D2D1::RectF(icon_r.x, icon_r.y, icon_r.x + 30.0f, icon_r.y + 30.0f), 9.0f);
                std::string disp = !sess.display_name.empty() ? sess.display_name : sess.name;
                D2D1_RECT_F app_ic_r = D2D1::RectF(icon_r.x + 5.0f, icon_r.y + 5.0f, icon_r.x + 25.0f, icon_r.y + 25.0f);
                flyout_draw_real_app_icon(
                    ctx,
                    app_ic_r,
                    !sess.exe_path.empty() ? sess.exe_path : sess.name,
                    "",
                    sess.exe_path,
                    0,
                    disp,
                    6.0f,
                    sess.muted ? 0.40f : 1.0f
                );

                const float name_x = icon_r.x + 38.0f;
                const float name_w = 74.0f;
                flyout_draw_text(ctx, disp, D2D1::RectF(name_x, y, name_x + name_w, y + 42.0f), 12.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_2);

                const float sl_x = name_x + name_w + 8.0f;
                const float sl_w = std::max(60.0f, x1 - 40.0f - sl_x);
                RectF sl_r{ sl_x, y + 6.0f, sl_w, 30.0f };
                flyout_draw_pill_slider(ctx, D2D1::RectF(sl_r.x, sl_r.y, sl_r.x + sl_r.width, sl_r.y + sl_r.height), 12.0f, eff);
                D2D1_COLOR_F sic = (pct < 14) ? ctx.pal.text : ctx.pal.accent_text;
                flyout_draw_speaker_icon(ctx, sl_r.x + 15.0f, sl_r.y + 15.0f, 14.0f, (sess.muted || pct == 0) ? 0 : 2, sic);

                char pbuf[12]{};
                std::snprintf(pbuf, sizeof(pbuf), "%d%%", pct);
                flyout_draw_text(ctx, pbuf, D2D1::RectF(sl_r.x + sl_r.width + 6.0f, y, x1, y + 42.0f), 11.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_TRAILING);

                out_controls.push_back({
                    "vol_app_mute_" + std::to_string(i),
                    icon_r,
                    false,
                    true,
                    [&state, emit_action, i]() {
                        if (i >= state.sessions.size()) return;
                        state.sessions[i].muted = !state.sessions[i].muted;
                        emit_action({ "volume", "set_app_mute", "", state.sessions[i].name, 0.0, state.sessions[i].muted, 0, state.sessions[i].pid });
                    },
                    nullptr,
                    nullptr,
                });
                out_controls.push_back({
                    "vol_app_slider_" + std::to_string(i),
                    sl_r,
                    true,
                    true,
                    nullptr,
                    nullptr,
                    [&state, emit_action, i](float v) {
                        if (i >= state.sessions.size()) return;
                        state.sessions[i].volume = std::clamp(v, 0.0f, 1.0f);
                        if (state.sessions[i].muted && state.sessions[i].volume > 0.0f) state.sessions[i].muted = false;
                        emit_action({ "volume", "set_app_volume", "", state.sessions[i].name, static_cast<double>(state.sessions[i].volume), false, 0, state.sessions[i].pid });
                    },
                });
            }
            y += 46.0f;
        }
    }

    ctx.dc->PopAxisAlignedClip();
    const float total_content_h = (y + ctx.scroll_y) - body_top;
    return std::max(0.0f, total_content_h - body_h);
}

} // namespace gili
