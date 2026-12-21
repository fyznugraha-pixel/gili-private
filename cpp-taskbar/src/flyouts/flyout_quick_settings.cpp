#include "flyouts/flyout_quick_settings.h"
#include "flyouts/flyout_quick_settings_styles.h"
#include "core/i18n.h"
#include "widgets/module_visuals.h"
#include "widgets/module_visuals_media.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

float draw_submenu_view(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    const float pad = 14.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float header_y = pad;

    const RectF back_r{ x0, header_y + 1.0f, 32.0f, 32.0f };
    bool bhov = (ctx.hovered_id == "qs_sub_back");
    flyout_draw_chip(ctx, D2D1::RectF(back_r.x, back_r.y, back_r.x + 32.0f, back_r.y + 32.0f), 16.0f, bhov, false);
    flyout_draw_chevron_left(ctx, back_r.x + 16.0f, back_r.y + 16.0f, 15.0f, bhov ? ctx.pal.text : ctx.pal.text_2);
    out_controls.push_back({
        "qs_sub_back",
        back_r,
        false,
        false,
        [&state]() { state.submenu.clear(); },
        nullptr,
        nullptr,
    });

    std::string title = (state.submenu == "wifi")
        ? tr("Jaringan Wi-Fi", "Wi-Fi Networks")
        : (state.submenu == "bluetooth" ? tr("Perangkat Bluetooth", "Bluetooth Devices") : tr("Aksesibilitas", "Accessibility"));
    flyout_draw_text(ctx, title, D2D1::RectF(x0 + 42.0f, header_y, x1 - 44.0f, header_y + 34.0f), 14.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);

    if (state.submenu == "wifi" || state.submenu == "bluetooth") {
        bool is_wifi = (state.submenu == "wifi");
        bool on = is_wifi ? state.wifi_enabled : state.bt_enabled;
        RectF sw_r{ x1 - 40.0f, header_y + 7.0f, 40.0f, 20.0f };
        flyout_draw_toggle_switch(ctx, D2D1::RectF(sw_r.x, sw_r.y, sw_r.x + sw_r.width, sw_r.y + sw_r.height), on);
        out_controls.push_back({
            "qs_sub_toggle",
            sw_r,
            false,
            false,
            [&state, emit_action, is_wifi]() {
                if (is_wifi) {
                    state.wifi_enabled = !state.wifi_enabled;
                    emit_action({ "quickSettings", "toggle_wifi", "", "", 0.0, state.wifi_enabled, 0, 0 });
                } else {
                    state.bt_enabled = !state.bt_enabled;
                    emit_action({ "quickSettings", "toggle_bluetooth", "", "", 0.0, state.bt_enabled, 0, 0 });
                }
            },
            nullptr,
            nullptr,
        });
    }

    const float footer_h = 44.0f;
    const float footer_y = ctx.height - footer_h;
    flyout_draw_separator(ctx, 0.0f, ctx.width, footer_y);
    const RectF more_r{ x0, footer_y + 8.0f, 220.0f, 28.0f };
    flyout_draw_text(ctx, tr("Pengaturan Windows lainnya", "More Windows settings"), D2D1::RectF(more_r.x, more_r.y, more_r.x + 178.0f, more_r.y + 28.0f), 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.link);
    flyout_draw_chevron_right(ctx, more_r.x + 182.0f, more_r.y + 14.0f, 11.5f, ctx.pal.link);
    out_controls.push_back({
        "qs_sub_more",
        more_r,
        false,
        false,
        [&state, emit_action, close_flyout]() {
            emit_action({ "quickSettings", "open_submenu_settings", state.submenu, "", 0.0, false, 0, 0 });
            close_flyout();
        },
        nullptr,
        nullptr,
    });

    const float body_top = header_y + 42.0f;
    const float body_bottom = footer_y - 6.0f;
    const float body_h = std::max(40.0f, body_bottom - body_top);
    ctx.dc->PushAxisAlignedClip(D2D1::RectF(x0 - 2.0f, body_top, x1 + 2.0f, body_bottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    auto push_clipped_row = [&](const std::string& rid, const RectF& rr, auto on_click) {
        float top = std::max(rr.y, body_top);
        float bot = std::min(rr.y + rr.height, body_bottom);
        if (bot <= top) return;
        out_controls.push_back({
            rid,
            RectF{ rr.x, top, rr.width, bot - top },
            false,
            true,
            std::move(on_click),
            nullptr,
            nullptr,
        });
    };

    float y = body_top - ctx.scroll_y;
    if (state.submenu == "wifi") {
        for (size_t i = 0; i < state.wifi_nets.size(); ++i) {
            auto& net = state.wifi_nets[i];
            std::string rid = "qs_wifi_" + std::to_string(i);
            RectF rr{ x0, y, x1 - x0, 48.0f };
            if (rr.y + rr.height > body_top && rr.y < body_bottom) {
                bool hov = (ctx.hovered_id == rid);
                flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 12.0f, net.connected, hov);
                flyout_draw_wifi_icon(ctx, rr.x + 20.0f, rr.y + 24.0f, 16.0f, net.connected ? ctx.pal.accent : ctx.pal.text_2);
                flyout_draw_text(ctx, net.ssid, D2D1::RectF(rr.x + 42.0f, rr.y + 6.0f, rr.x + rr.width - 54.0f, rr.y + 25.0f), 13.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
                flyout_draw_text(ctx, net.connected ? tr("Tersambung", "Connected") : (net.secured ? tr("Tersedia (Aman)", "Available (Secured)") : tr("Terbuka", "Open")), D2D1::RectF(rr.x + 42.0f, rr.y + 24.0f, rr.x + rr.width - 54.0f, rr.y + 42.0f), 11.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
                push_clipped_row(rid, rr, [&state, emit_action, ssid = net.ssid]() {
                    for (auto& n : state.wifi_nets) n.connected = (n.ssid == ssid);
                    state.wifi_ssid = ssid;
                    state.wifi_enabled = true;
                    emit_action({ "quickSettings", "connect_wifi", ssid, "", 0.0, false, 0, 0 });
                });
            }
            y += 52.0f;
        }
    } else if (state.submenu == "bluetooth") {
        for (size_t i = 0; i < state.bt_devices.size(); ++i) {
            auto& dev = state.bt_devices[i];
            std::string rid = "qs_bt_" + std::to_string(i);
            RectF rr{ x0, y, x1 - x0, 48.0f };
            if (rr.y + rr.height > body_top && rr.y < body_bottom) {
                bool hov = (ctx.hovered_id == rid);
                flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 12.0f, dev.connected, hov);
                flyout_draw_device_icon(ctx, rr.x + 20.0f, rr.y + 24.0f, 16.0f, "bluetooth", dev.connected ? ctx.pal.accent : ctx.pal.text_2);
                flyout_draw_text(ctx, dev.name, D2D1::RectF(rr.x + 42.0f, rr.y + 6.0f, rr.x + rr.width - 54.0f, rr.y + 25.0f), 13.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
                std::string sub = dev.connected ? tr("Tersambung", "Connected") : tr("Dipasangkan", "Paired");
                if (dev.battery_pct >= 0) sub += " · " + std::to_string(dev.battery_pct) + "%";
                flyout_draw_text(ctx, sub, D2D1::RectF(rr.x + 42.0f, rr.y + 24.0f, rr.x + rr.width - 54.0f, rr.y + 42.0f), 11.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
                push_clipped_row(rid, rr, [emit_action, dev]() {
                    emit_action({ "quickSettings", "toggle_bt_device", dev.address, dev.name, 0.0, !dev.connected, 0, 0 });
                });
            }
            y += 52.0f;
        }
    } else {
        static const char* kA11yId[5] = { "Kaca Pembesar", "Filter Warna", "Teks Langsung", "Narator", "Audio Mono" };
        static const char* kA11yEn[5] = { "Magnifier", "Color Filters", "Live Captions", "Narrator", "Mono Audio" };
        const char** kA11y = is_id_ui() ? kA11yId : kA11yEn;
        static const char* kA11yKeys[5] = { "magnifier", "colorfilter", "livecaptions", "narrator", "monoaudio" };
        const bool a11y_states[5] = {
            state.a11y_magnifier,
            state.a11y_color_filter,
            state.a11y_live_captions,
            state.a11y_narrator,
            state.a11y_mono_audio,
        };
        for (int i = 0; i < 5; ++i) {
            std::string rid = std::string("qs_a11y_") + kA11yKeys[i];
            RectF rr{ x0, y, x1 - x0, 44.0f };
            if (rr.y + rr.height > body_top && rr.y < body_bottom) {
                bool hov = (ctx.hovered_id == rid);
                bool active = a11y_states[i];
                flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 12.0f, active, hov);
                flyout_draw_accessibility_icon(ctx, rr.x + 20.0f, rr.y + 22.0f, 15.0f, active ? ctx.pal.accent : ctx.pal.text_2);
                flyout_draw_text(ctx, kA11y[i], D2D1::RectF(rr.x + 42.0f, rr.y, rr.x + rr.width - 54.0f, rr.y + 44.0f), 13.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
                flyout_draw_text(ctx, active ? tr("Aktif", "On") : tr("Mati", "Off"), D2D1::RectF(rr.x + rr.width - 52.0f, rr.y, rr.x + rr.width - 12.0f, rr.y + 44.0f), 11.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, active ? ctx.pal.accent : ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_TRAILING);
                push_clipped_row(rid, rr, [emit_action, key = std::string(kA11yKeys[i])]() {
                    emit_action({ "quickSettings", "toggle_a11y", key, "", 0.0, false, 0, 0 });
                });
            }
            y += 48.0f;
        }
    }

    ctx.dc->PopAxisAlignedClip();
    return std::max(0.0f, (y + ctx.scroll_y) - body_top - body_h);
}

} // namespace

void compute_quick_settings_flyout_size(
    QuickSettingsStyle style,
    const QuickSettingsFlyoutState& state,
    float& out_w,
    float& out_h
) {
    if (!state.submenu.empty()) {
        out_w = 400.0f;
        out_h = 374.0f;
        return;
    }
    const bool show_media = state.has_media && !state.media_title.empty();
    switch (style) {
        case QuickSettingsStyle::Bento:
            out_w = 368.0f;
            out_h = show_media ? 438.0f : 354.0f;
            return;
        case QuickSettingsStyle::Compact:
            out_w = 344.0f;
            out_h = show_media ? 378.0f : 294.0f;
            return;
        case QuickSettingsStyle::Deck:
            out_w = 396.0f;
            out_h = show_media ? 370.0f : 286.0f;
            return;
        case QuickSettingsStyle::Classic:
        default:
            out_w = 400.0f;
            out_h = show_media ? 548.0f : 374.0f;
            return;
    }
}

void qs_draw_compact_media_card(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    float x0,
    float y,
    float width,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action
) {
    const float card_h = 74.0f;
    const float x1 = x0 + width;
    flyout_draw_card(ctx, D2D1::RectF(x0, y, x1, y + card_h), 16.0f);

    // Compact album tile on left
    D2D1_RECT_F cov = D2D1::RectF(x0 + 10.0f, y + 12.0f, x0 + 58.0f, y + 60.0f);
    D2D1_GRADIENT_STOP mstops[2] = { { 0.0f, flyout_rgb(0xfb7185) }, { 1.0f, flyout_rgb(0x9333ea) } };
    winrt::com_ptr<ID2D1GradientStopCollection> gsc;
    if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(mstops, 2, gsc.put())) && gsc) {
        winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
        if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(cov.left, cov.top), D2D1::Point2F(cov.right, cov.bottom)), gsc.get(), gbr.put())) && gbr) {
            ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(cov, 10.0f, 10.0f), gbr.get());
        }
    }

    const float ctrl_x = x1 - 108.0f;
    flyout_draw_text(ctx, state.media_title, D2D1::RectF(x0 + 66.0f, y + 14.0f, ctrl_x - 6.0f, y + 34.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    flyout_draw_text(ctx, state.media_artist.empty() ? tr("Artis tidak diketahui", "Unknown artist") : state.media_artist, D2D1::RectF(x0 + 66.0f, y + 34.0f, ctrl_x - 6.0f, y + 50.0f), 10.8f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);

    // Slim progress strip at bottom of card
    const float py = y + card_h - 9.0f;
    winrt::com_ptr<ID2D1SolidColorBrush> tr, fg;
    ctx.dc->CreateSolidColorBrush(ctx.pal.separator, tr.put());
    ctx.dc->CreateSolidColorBrush(ctx.pal.accent, fg.put());
    const float pw = std::max(40.0f, ctrl_x - (x0 + 66.0f) - 10.0f);
    if (tr) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0 + 66.0f, py, x0 + 66.0f + pw, py + 3.0f), 1.5f, 1.5f), tr.get());
    if (fg) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0 + 66.0f, py, x0 + 66.0f + pw * mod_safe_clamp(state.media_progress, 0.05f, 1.0f, 0.35f), py + 3.0f), 1.5f, 1.5f), fg.get());

    const float mcy = y + card_h * 0.5f;
    ModuleDrawCtx md{};
    md.dc = ctx.dc;
    md.factory = ctx.factory;
    md.round_stroke = ctx.round_stroke;

    RectF prev_r{ ctrl_x, mcy - 15.0f, 30.0f, 30.0f };
    RectF play_r{ ctrl_x + 33.0f, mcy - 17.0f, 34.0f, 34.0f };
    RectF next_r{ ctrl_x + 70.0f, mcy - 15.0f, 30.0f, 30.0f };

    if (ctx.hovered_id == "qs_media_prev") flyout_draw_chip(ctx, D2D1::RectF(prev_r.x, prev_r.y, prev_r.x + 30.0f, prev_r.y + 30.0f), 9.0f, true, false);
    draw_ios_skip_glyph(md, prev_r.x + 15.0f, mcy, 12.5f, false, ctx.pal.text);

    winrt::com_ptr<ID2D1SolidColorBrush> pbr;
    ctx.dc->CreateSolidColorBrush(ctx.pal.accent, pbr.put());
    if (pbr) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(play_r.x, play_r.y, play_r.x + 34.0f, play_r.y + 34.0f), 11.0f, 11.0f), pbr.get());
    draw_ios_play_pause_glyph(md, play_r.x + 17.0f + (state.media_playing ? 0.0f : 1.0f), mcy, 12.0f, state.media_playing, ctx.pal.accent_text);

    if (ctx.hovered_id == "qs_media_next") flyout_draw_chip(ctx, D2D1::RectF(next_r.x, next_r.y, next_r.x + 30.0f, next_r.y + 30.0f), 9.0f, true, false);
    draw_ios_skip_glyph(md, next_r.x + 15.0f, mcy, 12.5f, true, ctx.pal.text);

    out_controls.push_back({ "qs_media_prev", prev_r, false, false, [emit_action]() { emit_action({ "quickSettings", "media_action", "prev", "", 0.0, false, 0, 0 }); }, nullptr, nullptr });
    out_controls.push_back({ "qs_media_play", play_r, false, false, [&state, emit_action]() { state.media_playing = !state.media_playing; emit_action({ "quickSettings", "media_action", "play_pause", "", 0.0, state.media_playing, 0, 0 }); }, nullptr, nullptr });
    out_controls.push_back({ "qs_media_next", next_r, false, false, [emit_action]() { emit_action({ "quickSettings", "media_action", "next", "", 0.0, false, 0, 0 }); }, nullptr, nullptr });
}

void qs_draw_footer_bar(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    float x0,
    float x1,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    const float footer_h = 44.0f;
    const float footer_y = ctx.height - footer_h;
    const float fcy = footer_y + footer_h * 0.5f;
    flyout_draw_separator(ctx, 0.0f, ctx.width, footer_y);

    D2D1_COLOR_F bat_col = flyout_rgb(ctx.pal.is_light ? 0x16a34a : 0x4ade80);
    flyout_draw_battery_glyph(ctx, x0, fcy, state.battery_pct, state.battery_charging, bat_col);
    char bat_buf[12]{};
    std::snprintf(bat_buf, sizeof(bat_buf), "%d%%", state.battery_pct);
    flyout_draw_text(ctx, bat_buf, D2D1::RectF(x0 + (state.battery_charging ? 36.0f : 26.0f), footer_y, x0 + 90.0f, ctx.height), 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, bat_col);

    const float fcx = ctx.width * 0.5f;
    const float p0_w = (state.tile_page == 0) ? 16.0f : 8.0f;
    const float p1_w = (state.tile_page == 1) ? 16.0f : 8.0f;
    const float p_tot = p0_w + 6.0f + p1_w;
    const float p0_x = fcx - p_tot * 0.5f;
    const float p1_x = p0_x + p0_w + 6.0f;
    winrt::com_ptr<ID2D1SolidColorBrush> act_br, inact_br;
    ctx.dc->CreateSolidColorBrush(ctx.pal.accent, act_br.put());
    ctx.dc->CreateSolidColorBrush(ctx.pal.text_muted, inact_br.put());
    if (act_br && inact_br) {
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(p0_x, fcy - 4.0f, p0_x + p0_w, fcy + 4.0f), 4.0f, 4.0f), (state.tile_page == 0) ? act_br.get() : inact_br.get());
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(p1_x, fcy - 4.0f, p1_x + p1_w, fcy + 4.0f), 4.0f, 4.0f), (state.tile_page == 1) ? act_br.get() : inact_br.get());
    }
    out_controls.push_back({ "qs_page_0", RectF{ p0_x - 4.0f, fcy - 10.0f, p0_w + 8.0f, 20.0f }, false, false, [&state]() { state.tile_page = 0; }, nullptr, nullptr });
    out_controls.push_back({ "qs_page_1", RectF{ p1_x - 4.0f, fcy - 10.0f, p1_w + 8.0f, 20.0f }, false, false, [&state]() { state.tile_page = 1; }, nullptr, nullptr });

    const RectF set_r{ x1 - 34.0f, fcy - 17.0f, 34.0f, 34.0f };
    const RectF edit_r{ set_r.x - 6.0f - 34.0f, fcy - 17.0f, 34.0f, 34.0f };
    bool ehov = (ctx.hovered_id == "qs_edit");
    bool shov = (ctx.hovered_id == "qs_settings");
    flyout_draw_chip(ctx, D2D1::RectF(edit_r.x, edit_r.y, edit_r.x + 34.0f, edit_r.y + 34.0f), 11.0f, ehov, false);
    flyout_draw_pencil_icon(ctx, edit_r.x + 17.0f, fcy, 15.0f, ehov ? ctx.pal.text : ctx.pal.text_2);
    flyout_draw_chip(ctx, D2D1::RectF(set_r.x, set_r.y, set_r.x + 34.0f, set_r.y + 34.0f), 11.0f, shov, false);
    flyout_draw_settings_icon(ctx, set_r.x + 17.0f, fcy, 16.0f, shov ? ctx.pal.text : ctx.pal.text_2);

    out_controls.push_back({ "qs_edit", edit_r, false, false, [&state]() { state.tile_page = 1 - state.tile_page; }, nullptr, nullptr });
    out_controls.push_back({ "qs_settings", set_r, false, false, [emit_action, close_flyout]() { emit_action({ "quickSettings", "open_windows_settings", "", "", 0.0, false, 0, 0 }); close_flyout(); }, nullptr, nullptr });
}

float draw_quick_settings_flyout(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    QuickSettingsStyle style,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& on_switch_to_volume,
    const std::function<void()>& close_flyout
) {
    if (!state.submenu.empty()) {
        return draw_submenu_view(ctx, state, out_controls, emit_action, close_flyout);
    }
    if (style == QuickSettingsStyle::Bento) {
        return draw_qs_bento_layout(ctx, state, out_controls, emit_action, on_switch_to_volume, close_flyout);
    }
    if (style == QuickSettingsStyle::Compact) {
        return draw_qs_compact_layout(ctx, state, out_controls, emit_action, on_switch_to_volume, close_flyout);
    }
    if (style == QuickSettingsStyle::Deck) {
        return draw_qs_deck_layout(ctx, state, out_controls, emit_action, on_switch_to_volume, close_flyout);
    }

    const float pad = 14.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;
    float y = pad;

    // 1. Optional Media Card (when media is active)
    if (state.has_media && !state.media_title.empty()) {
        const float card_h = 148.0f;
        D2D1_RECT_F cr = D2D1::RectF(x0, y, x1, y + card_h);
        flyout_draw_card(ctx, cr, 16.0f);

        // Album cover gradient placeholder (50x50 rounded-12)
        D2D1_RECT_F cov = D2D1::RectF(x1 - 62.0f, y + 12.0f, x1 - 12.0f, y + 62.0f);
        D2D1_GRADIENT_STOP mstops[2] = { { 0.0f, flyout_rgb(0xfb7185) }, { 1.0f, flyout_rgb(0x9333ea) } };
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        if (SUCCEEDED(ctx.dc->CreateGradientStopCollection(mstops, 2, gsc.put())) && gsc) {
            winrt::com_ptr<ID2D1LinearGradientBrush> gbr;
            if (SUCCEEDED(ctx.dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(cov.left, cov.top), D2D1::Point2F(cov.right, cov.bottom)), gsc.get(), gbr.put())) && gbr) {
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(cov, 12.0f, 12.0f), gbr.get());
            }
        }
        flyout_draw_text(ctx, state.media_title, D2D1::RectF(x0 + 12.0f, y + 14.0f, cov.left - 10.0f, y + 36.0f), 14.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, state.media_artist.empty() ? tr("Artis tidak diketahui", "Unknown artist") : state.media_artist, D2D1::RectF(x0 + 12.0f, y + 36.0f, cov.left - 10.0f, y + 54.0f), 12.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_2);

        // Progress bar (4px)
        const float py = y + 74.0f;
        winrt::com_ptr<ID2D1SolidColorBrush> tr, fg;
        ctx.dc->CreateSolidColorBrush(ctx.pal.separator, tr.put());
        ctx.dc->CreateSolidColorBrush(ctx.pal.accent, fg.put());
        const float pw = w_inner - 24.0f;
        if (tr) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0 + 12.0f, py, x1 - 12.0f, py + 4.0f), 2.0f, 2.0f), tr.get());
        if (fg) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0 + 12.0f, py, x0 + 12.0f + pw * mod_safe_clamp(state.media_progress, 0.05f, 1.0f, 0.35f), py + 4.0f), 2.0f, 2.0f), fg.get());

        // Playback buttons: Prev (40x40), Play/Pause (44x44 accent), Next (40x40)
        const float mcx = x0 + w_inner * 0.5f;
        const float mcy = y + 112.0f;
        ModuleDrawCtx md{};
        md.dc = ctx.dc;
        md.factory = ctx.factory;
        md.round_stroke = ctx.round_stroke;

        RectF prev_r{ mcx - 72.0f, mcy - 20.0f, 40.0f, 40.0f };
        RectF play_r{ mcx - 22.0f, mcy - 22.0f, 44.0f, 44.0f };
        RectF next_r{ mcx + 32.0f, mcy - 20.0f, 40.0f, 40.0f };

        if (ctx.hovered_id == "qs_media_prev") flyout_draw_chip(ctx, D2D1::RectF(prev_r.x, prev_r.y, prev_r.x + 40.0f, prev_r.y + 40.0f), 12.0f, true, false);
        draw_ios_skip_glyph(md, prev_r.x + 20.0f, mcy, 15.0f, false, ctx.pal.text);

        winrt::com_ptr<ID2D1SolidColorBrush> pbr;
        ctx.dc->CreateSolidColorBrush(ctx.pal.accent, pbr.put());
        if (pbr) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(play_r.x, play_r.y, play_r.x + 44.0f, play_r.y + 44.0f), 15.0f, 15.0f), pbr.get());
        draw_ios_play_pause_glyph(md, mcx + (state.media_playing ? 0.0f : 1.0f), mcy, 14.5f, state.media_playing, ctx.pal.accent_text);

        if (ctx.hovered_id == "qs_media_next") flyout_draw_chip(ctx, D2D1::RectF(next_r.x, next_r.y, next_r.x + 40.0f, next_r.y + 40.0f), 12.0f, true, false);
        draw_ios_skip_glyph(md, next_r.x + 20.0f, mcy, 15.0f, true, ctx.pal.text);

        out_controls.push_back({ "qs_media_prev", prev_r, false, false, [emit_action]() { emit_action({ "quickSettings", "media_action", "prev", "", 0.0, false, 0, 0 }); }, nullptr, nullptr });
        out_controls.push_back({ "qs_media_play", play_r, false, false, [&state, emit_action]() { state.media_playing = !state.media_playing; emit_action({ "quickSettings", "media_action", "play_pause", "", 0.0, state.media_playing, 0, 0 }); }, nullptr, nullptr });
        out_controls.push_back({ "qs_media_next", next_r, false, false, [emit_action]() { emit_action({ "quickSettings", "media_action", "next", "", 0.0, false, 0, 0 }); }, nullptr, nullptr });

        y += card_h + 10.0f;
    }

    // 2. Quick Action Toggles Grid (2 cols x 3 rows, 60px height, 16px radius, 8px gap)
    const float tile_gap = 8.0f;
    const float tile_w = (w_inner - tile_gap) * 0.5f;
    const float tile_h = 60.0f;

    auto draw_tile = [&](
        int col, int row,
        const std::string& id,
        const std::string& label,
        const std::string& sub,
        bool active,
        bool has_chevron,
        auto&& draw_icon_fn,
        auto&& on_main_click,
        std::function<void()> on_chev_click
    ) {
        float tx = x0 + static_cast<float>(col) * (tile_w + tile_gap);
        float ty = y + static_cast<float>(row) * (tile_h + tile_gap);
        std::string chev_id = id + "_chev";
        bool hov_main = (ctx.hovered_id == id);
        bool hov_chev = (ctx.hovered_id == chev_id);
        flyout_draw_tile_bg(ctx, D2D1::RectF(tx, ty, tx + tile_w, ty + tile_h), 16.0f, active, hov_main || hov_chev);

        D2D1_COLOR_F ic_c = active ? ctx.pal.accent_text : ctx.pal.text_2;
        D2D1_COLOR_F title_c = active ? ctx.pal.accent_text : ctx.pal.text;
        D2D1_COLOR_F sub_c = active ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.80f) : ctx.pal.text_muted;

        draw_icon_fn(tx + 22.0f, ty + tile_h * 0.5f, ic_c);

        float text_r = has_chevron ? (tx + tile_w - 32.0f) : (tx + tile_w - 10.0f);
        flyout_draw_text(ctx, label, D2D1::RectF(tx + 38.0f, ty + 11.0f, text_r, ty + 31.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, title_c);
        flyout_draw_text(ctx, sub, D2D1::RectF(tx + 38.0f, ty + 30.0f, text_r, ty + 48.0f), 11.0f, DWRITE_FONT_WEIGHT_REGULAR, sub_c);

        if (has_chevron) {
            winrt::com_ptr<ID2D1SolidColorBrush> sep;
            ctx.dc->CreateSolidColorBrush(active ? D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.25f) : ctx.pal.separator, sep.put());
            if (sep) ctx.dc->DrawLine(D2D1::Point2F(tx + tile_w - 28.0f, ty + 19.0f), D2D1::Point2F(tx + tile_w - 28.0f, ty + 41.0f), sep.get(), 1.0f);
            flyout_draw_chevron_right(ctx, tx + tile_w - 14.0f, ty + tile_h * 0.5f, 13.0f, active ? ctx.pal.accent_text : (hov_chev ? ctx.pal.text : ctx.pal.text_2));

            out_controls.push_back({ chev_id, RectF{ tx + tile_w - 28.0f, ty, 28.0f, tile_h }, false, false, std::move(on_chev_click), nullptr, nullptr });
            out_controls.push_back({ id, RectF{ tx, ty, tile_w - 28.0f, tile_h }, false, false, on_main_click, nullptr, nullptr });
        } else {
            out_controls.push_back({ id, RectF{ tx, ty, tile_w, tile_h }, false, false, on_main_click, nullptr, nullptr });
        }
    };

    if (state.tile_page == 0) {
        draw_tile(
            0, 0, "qs_wifi", "Wi-Fi",
            state.wifi_enabled ? (state.wifi_ssid.empty() ? tr("Aktif", "On") : state.wifi_ssid) : tr("Mati", "Off"),
            state.wifi_enabled, true,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_wifi_icon(ctx, cx, cy, 18.0f, c, !state.wifi_enabled); },
            [&state, emit_action]() { state.wifi_enabled = !state.wifi_enabled; emit_action({ "quickSettings", "toggle_wifi", "", "", 0.0, state.wifi_enabled, 0, 0 }); },
            [&state]() { state.submenu = "wifi"; }
        );
        draw_tile(
            1, 0, "qs_bt", "Bluetooth",
            state.bt_enabled ? (state.bt_connected_name.empty() ? tr("Aktif", "On") : state.bt_connected_name) : tr("Mati", "Off"),
            state.bt_enabled, true,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_device_icon(ctx, cx, cy, 17.5f, "bluetooth", c); },
            [&state, emit_action]() { state.bt_enabled = !state.bt_enabled; emit_action({ "quickSettings", "toggle_bluetooth", "", "", 0.0, state.bt_enabled, 0, 0 }); },
            [&state]() { state.submenu = "bluetooth"; }
        );
        draw_tile(
            0, 1, "qs_plane", tr("Mode pesawat", "Airplane mode"), state.airplane_mode ? tr("Aktif", "On") : tr("Mati", "Off"),
            state.airplane_mode, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_plane_icon(ctx, cx, cy, 18.0f, c); },
            [&state, emit_action]() { state.airplane_mode = !state.airplane_mode; emit_action({ "quickSettings", "toggle_airplane", "", "", 0.0, state.airplane_mode, 0, 0 }); },
            nullptr
        );
        draw_tile(
            1, 1, "qs_a11y", tr("Aksesibilitas", "Accessibility"),
            state.accessibility_active_count > 0 ? (std::to_string(state.accessibility_active_count) + tr(" aktif", " active")) : tr("Atur", "Manage"),
            state.accessibility_active_count > 0, true,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_accessibility_icon(ctx, cx, cy, 17.5f, c); },
            [&state]() { state.submenu = "accessibility"; },
            [&state]() { state.submenu = "accessibility"; }
        );
        draw_tile(
            0, 2, "qs_saver", tr("Penghemat daya", "Battery saver"), state.battery_saver ? tr("Aktif", "On") : tr("Mati", "Off"),
            state.battery_saver, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_leaf_icon(ctx, cx, cy, 17.5f, c); },
            [&state, emit_action]() { state.battery_saver = !state.battery_saver; emit_action({ "quickSettings", "toggle_battery_saver", "", "", 0.0, state.battery_saver, 0, 0 }); },
            nullptr
        );
        draw_tile(
            1, 2, "qs_night", tr("Lampu malam", "Night light"), state.night_light ? tr("Aktif", "On") : tr("Mati", "Off"),
            state.night_light, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_moon_icon(ctx, cx, cy, 16.5f, c); },
            [&state, emit_action]() { state.night_light = !state.night_light; emit_action({ "quickSettings", "toggle_night_light", "", "", 0.0, state.night_light, 0, 0 }); },
            nullptr
        );
    } else {
        draw_tile(
            0, 0, "qs_hotspot", "Hotspot", state.hotspot_enabled ? tr("Aktif", "On") : tr("Mati", "Off"),
            state.hotspot_enabled, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_wifi_icon(ctx, cx, cy, 18.0f, c); },
            [&state, emit_action]() { state.hotspot_enabled = !state.hotspot_enabled; emit_action({ "quickSettings", "toggle_hotspot", "", "", 0.0, state.hotspot_enabled, 0, 0 }); },
            nullptr
        );
        draw_tile(
            1, 0, "qs_dnd", tr("Jangan Ganggu", "Do Not Disturb"), state.dnd_enabled ? tr("Aktif", "On") : tr("Mati", "Off"),
            state.dnd_enabled, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_bell_icon(ctx, cx, cy, 17.0f, true, c); },
            [&state, emit_action]() { state.dnd_enabled = !state.dnd_enabled; emit_action({ "quickSettings", "toggle_dnd", "", "", 0.0, state.dnd_enabled, 0, 0 }); },
            nullptr
        );
        draw_tile(
            0, 1, "qs_project", tr("Proyeksi", "Project"), tr("Layar eksternal", "External display"), false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_device_icon(ctx, cx, cy, 17.5f, "display", c); },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "power_action", "project", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr
        );
        draw_tile(
            1, 1, "qs_snip", tr("Cuplikan Layar", "Screenshot"), "Snipping Tool", false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) {
                ModuleDrawCtx md{}; md.dc = ctx.dc; md.factory = ctx.factory; md.round_stroke = ctx.round_stroke;
                draw_ios_camera(md, cx, cy, 17.0f, c);
            },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "power_action", "screenshot", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr
        );
        draw_tile(
            0, 2, "qs_display", tr("Layar", "Display"), tr("Resolusi & skala", "Resolution & scale"), false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_device_icon(ctx, cx, cy, 17.5f, "display", c); },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "open_display_settings", "", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr
        );
        draw_tile(
            1, 2, "qs_taskmgr", "Task Manager", tr("Monitor proses", "Process monitor"), false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_sliders_icon(ctx, cx, cy, 17.0f, c); },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "open_task_manager", "", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr
        );
    }

    y += 3.0f * tile_h + 2.0f * tile_gap + 12.0f;

    // 3. Sliders (Brightness 40px + Master Volume 40px + Mixer switch button 40x40)
    const float sl_h = 40.0f;
    const float sl_w = w_inner - 40.0f - 10.0f - 36.0f - 10.0f;

    // Brightness slider
    {
        float bnorm = std::clamp(static_cast<float>(state.brightness_pct) / 100.0f, 0.0f, 1.0f);
        RectF br_r{ x0, y, sl_w, sl_h };
        flyout_draw_pill_slider(ctx, D2D1::RectF(br_r.x, br_r.y, br_r.x + br_r.width, br_r.y + br_r.height), 13.0f, bnorm);
        flyout_draw_sun_icon(ctx, br_r.x + 20.0f, br_r.y + sl_h * 0.5f, 16.0f, (state.brightness_pct < 14) ? ctx.pal.text : ctx.pal.accent_text);
        char bbuf[12]{};
        std::snprintf(bbuf, sizeof(bbuf), "%d%%", state.brightness_pct);
        flyout_draw_text(ctx, bbuf, D2D1::RectF(br_r.x + br_r.width + 6.0f, y, br_r.x + br_r.width + 44.0f, y + sl_h), 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_TRAILING);

        out_controls.push_back({
            "qs_brightness",
            br_r,
            true,
            false,
            nullptr,
            nullptr,
            [&state, emit_action](float v) {
                state.brightness_pct = static_cast<int>(std::round(std::clamp(v, 0.0f, 1.0f) * 100.0f));
                emit_action({ "quickSettings", "set_brightness", "", "", static_cast<double>(state.brightness_pct), false, 0, 0 });
            },
        });
    }
    y += sl_h + 8.0f;

    // Master Volume slider + Mixer button
    {
        float eff = state.master_muted ? 0.0f : mod_safe_clamp(state.master_volume, 0.0f, 1.0f, 0.72f);
        int vpct = static_cast<int>(std::round(eff * 100.0f));
        RectF vr_r{ x0, y, sl_w, sl_h };
        flyout_draw_pill_slider(ctx, D2D1::RectF(vr_r.x, vr_r.y, vr_r.x + vr_r.width, vr_r.y + vr_r.height), 13.0f, eff);
        int spk_lv = (state.master_muted || vpct == 0) ? 0 : (vpct < 50 ? 1 : 2);
        flyout_draw_speaker_icon(ctx, vr_r.x + 20.0f, vr_r.y + sl_h * 0.5f, 16.0f, spk_lv, (vpct < 14) ? ctx.pal.text : ctx.pal.accent_text);
        char vbuf[12]{};
        std::snprintf(vbuf, sizeof(vbuf), "%d%%", vpct);
        flyout_draw_text(ctx, vbuf, D2D1::RectF(vr_r.x + vr_r.width + 6.0f, y, vr_r.x + vr_r.width + 44.0f, y + sl_h), 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_TRAILING);

        RectF mix_r{ x1 - 40.0f, y, 40.0f, 40.0f };
        bool mhov = (ctx.hovered_id == "qs_to_volume");
        flyout_draw_chip(ctx, D2D1::RectF(mix_r.x, mix_r.y, mix_r.x + 40.0f, mix_r.y + 40.0f), 12.0f, mhov, false);
        flyout_draw_sliders_icon(ctx, mix_r.x + 20.0f, mix_r.y + 20.0f, 16.0f, mhov ? ctx.pal.text : ctx.pal.text_2);

        RectF mute_r{ vr_r.x, vr_r.y, 34.0f, sl_h };
        RectF drag_r{ vr_r.x + 34.0f, vr_r.y, std::max(40.0f, vr_r.width - 34.0f), sl_h };
        out_controls.push_back({ "qs_to_volume", mix_r, false, false, on_switch_to_volume, nullptr, nullptr });
        out_controls.push_back({
            "qs_vol_mute",
            mute_r,
            false,
            false,
            [&state, emit_action]() {
                state.master_muted = !state.master_muted;
                emit_action({ "quickSettings", "set_master_mute", "", "", 0.0, state.master_muted, 0, 0 });
            },
            nullptr,
            nullptr,
        });
        out_controls.push_back({
            "qs_volume",
            drag_r,
            true,
            false,
            nullptr,
            nullptr,
            [&state, emit_action](float v) {
                state.master_volume = std::clamp(v, 0.0f, 1.0f);
                if (state.master_muted && state.master_volume > 0.0f) state.master_muted = false;
                emit_action({ "volume", "set_master_volume", "", "", static_cast<double>(state.master_volume), false, 0, 0 });
            },
        });
    }

    qs_draw_footer_bar(ctx, state, x0, x1, out_controls, emit_action, close_flyout);

    return 0.0f;
}

} // namespace gili
