#include "flyouts/flyout_quick_settings_styles.h"
#include "core/i18n.h"
#include "widgets/module_visuals.h"
#include "widgets/module_visuals_media.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace {

void draw_circle_icon_badge(
    FlyoutDrawCtx& ctx,
    float cx,
    float cy,
    float radius,
    bool active,
    bool hovered
) {
    D2D1_COLOR_F fill = active ? ctx.pal.accent : (hovered ? ctx.pal.chip_hover : ctx.pal.chip_bg);
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(fill, br.put())) && br) {
        ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), radius, radius), br.get());
    }
}

void draw_vertical_fader_capsule(
    FlyoutDrawCtx& ctx,
    const D2D1_RECT_F& r,
    float rad,
    float ratio_0_1
) {
    const float w = r.right - r.left;
    const float h = r.bottom - r.top;
    const float clamped = std::clamp(ratio_0_1, 0.0f, 1.0f);

    winrt::com_ptr<ID2D1SolidColorBrush> tr;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.slider_track, tr.put())) && tr) {
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), tr.get());
    }

    winrt::com_ptr<ID2D1SolidColorBrush> brd;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.card_border, brd.put())) && brd) {
        ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(r, rad, rad), brd.get(), 1.0f);
    }

    if (clamped > 0.005f && ctx.factory) {
        winrt::com_ptr<ID2D1RoundedRectangleGeometry> clip_geo;
        if (SUCCEEDED(ctx.factory->CreateRoundedRectangleGeometry(D2D1::RoundedRect(r, rad, rad), clip_geo.put())) && clip_geo) {
            winrt::com_ptr<ID2D1Layer> layer;
            ctx.dc->CreateLayer(nullptr, layer.put());
            ctx.dc->PushLayer(D2D1::LayerParameters(r, clip_geo.get()), layer.get());
            const float fill_h = std::max(0.0f, h * clamped);
            D2D1_RECT_F fr = D2D1::RectF(r.left, r.bottom - fill_h, r.right, r.bottom);
            winrt::com_ptr<ID2D1SolidColorBrush> fill_br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.slider_fill, fill_br.put())) && fill_br) {
                ctx.dc->FillRectangle(fr, fill_br.get());
            }
            // Subtle top meniscus highlight inside fader
            winrt::com_ptr<ID2D1SolidColorBrush> hi_br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.35f), hi_br.put())) && hi_br) {
                ctx.dc->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(r.left + w * 0.28f, fr.top + 4.0f, r.right - w * 0.28f, fr.top + 6.5f), 1.25f, 1.25f),
                    hi_br.get()
                );
            }
            ctx.dc->PopLayer();
        }
    }
}

void draw_bento_slider_card(
    FlyoutDrawCtx& ctx,
    float x0,
    float y,
    float width,
    const std::string& label,
    const std::string& pct_text,
    float ratio_0_1,
    const std::string& slider_id,
    auto&& draw_icon_fn,
    std::function<void(float)> on_drag,
    std::vector<FlyoutHitControl>& out_controls,
    bool has_extra_btn = false,
    const std::string& extra_id = "",
    std::function<void()> on_extra_click = nullptr,
    std::function<void()> on_icon_click = nullptr
) {
    const float card_h = 62.0f;
    flyout_draw_card(ctx, D2D1::RectF(x0, y, x0 + width, y + card_h), 16.0f);

    flyout_draw_text(ctx, label, D2D1::RectF(x0 + 12.0f, y + 7.0f, x0 + width - 78.0f, y + 23.0f), 11.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    const float pct_right = has_extra_btn ? (x0 + width - 44.0f) : (x0 + width - 12.0f);
    flyout_draw_text(ctx, pct_text, D2D1::RectF(pct_right - 44.0f, y + 7.0f, pct_right, y + 23.0f), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_TRAILING);

    const float sl_y = y + 28.0f;
    const float sl_h = 24.0f;
    const float sl_w = has_extra_btn ? (width - 24.0f - 34.0f) : (width - 24.0f);
    RectF sl_r{ x0 + 12.0f, sl_y, sl_w, sl_h };
    flyout_draw_pill_slider(ctx, D2D1::RectF(sl_r.x, sl_r.y, sl_r.x + sl_r.width, sl_r.y + sl_r.height), 12.0f, ratio_0_1);
    draw_icon_fn(sl_r.x + 14.0f, sl_r.y + sl_h * 0.5f, (ratio_0_1 < 0.14f) ? ctx.pal.text : ctx.pal.accent_text);

    if (on_icon_click) {
        RectF icon_r{ sl_r.x, sl_r.y, 28.0f, sl_h };
        RectF drag_r{ sl_r.x + 28.0f, sl_r.y, std::max(36.0f, sl_r.width - 28.0f), sl_h };
        out_controls.push_back({ slider_id + "_icon", icon_r, false, false, std::move(on_icon_click), nullptr, nullptr });
        out_controls.push_back({ slider_id, drag_r, true, false, nullptr, nullptr, std::move(on_drag) });
    } else {
        out_controls.push_back({ slider_id, sl_r, true, false, nullptr, nullptr, std::move(on_drag) });
    }

    if (has_extra_btn && on_extra_click) {
        RectF mix_r{ x0 + width - 40.0f, sl_y - 2.0f, 28.0f, 28.0f };
        bool mhov = (ctx.hovered_id == extra_id);
        flyout_draw_chip(ctx, D2D1::RectF(mix_r.x, mix_r.y, mix_r.x + 28.0f, mix_r.y + 28.0f), 9.0f, mhov, false);
        flyout_draw_sliders_icon(ctx, mix_r.x + 14.0f, mix_r.y + 14.0f, 13.5f, mhov ? ctx.pal.text : ctx.pal.text_2);
        out_controls.push_back({ extra_id, mix_r, false, false, std::move(on_extra_click), nullptr, nullptr });
    }
}

} // namespace

float draw_qs_bento_layout(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& on_switch_to_volume,
    const std::function<void()>& close_flyout
) {
    const float pad = 14.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;
    float y = pad;

    if (state.has_media && !state.media_title.empty()) {
        qs_draw_compact_media_card(ctx, state, x0, y, w_inner, out_controls, emit_action);
        y += 84.0f;
    }

    // Top Bento Block (138px tall): Left Connectivity Stack Card (174w) | Right Pill + 2 Mini Squares (158w)
    const float gap = 8.0f;
    const float left_w = std::floor(w_inner * 0.51f);
    const float right_x = x0 + left_w + gap;
    const float right_w = x1 - right_x;
    const float block_h = 138.0f;

    // Left unified Bento card with 3 rows
    flyout_draw_card(ctx, D2D1::RectF(x0, y, x0 + left_w, y + block_h), 18.0f);
    auto draw_stack_row = [&](
        int idx,
        const std::string& id,
        const std::string& title,
        const std::string& sub,
        bool active,
        bool has_chev,
        auto&& icon_fn,
        std::function<void()> on_click,
        std::function<void()> on_chev
    ) {
        const float ry = y + 6.0f + static_cast<float>(idx) * 42.0f;
        const float rh = 40.0f;
        std::string chev_id = id + "_chev";
        bool hov = (ctx.hovered_id == id || ctx.hovered_id == chev_id);
        if (hov) {
            flyout_draw_row_bg(ctx, D2D1::RectF(x0 + 5.0f, ry, x0 + left_w - 5.0f, ry + rh), 11.0f, false, true);
        }
        draw_circle_icon_badge(ctx, x0 + 23.0f, ry + rh * 0.5f, 13.5f, active, hov);
        icon_fn(x0 + 23.0f, ry + rh * 0.5f, active ? ctx.pal.accent_text : ctx.pal.text_2);
        const float text_r = has_chev ? (x0 + left_w - 26.0f) : (x0 + left_w - 10.0f);
        flyout_draw_text(ctx, title, D2D1::RectF(x0 + 42.0f, ry + 4.0f, text_r, ry + 20.0f), 11.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, sub, D2D1::RectF(x0 + 42.0f, ry + 19.0f, text_r, ry + 35.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);

        if (has_chev && on_chev) {
            flyout_draw_chevron_right(ctx, x0 + left_w - 15.0f, ry + rh * 0.5f, 11.5f, ctx.hovered_id == chev_id ? ctx.pal.text : ctx.pal.text_muted);
            out_controls.push_back({ chev_id, RectF{ x0 + left_w - 26.0f, ry, 24.0f, rh }, false, false, std::move(on_chev), nullptr, nullptr });
            out_controls.push_back({ id, RectF{ x0 + 4.0f, ry, left_w - 30.0f, rh }, false, false, std::move(on_click), nullptr, nullptr });
        } else {
            out_controls.push_back({ id, RectF{ x0 + 4.0f, ry, left_w - 8.0f, rh }, false, false, std::move(on_click), nullptr, nullptr });
        }
    };

    if (state.tile_page == 0) {
        draw_stack_row(
            0, "qs_wifi", "Wi-Fi",
            state.wifi_enabled ? (state.wifi_ssid.empty() ? tr("Aktif", "On") : state.wifi_ssid) : tr("Mati", "Off"),
            state.wifi_enabled, true,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_wifi_icon(ctx, cx, cy, 14.0f, c, !state.wifi_enabled); },
            [&state, emit_action]() { state.wifi_enabled = !state.wifi_enabled; emit_action({ "quickSettings", "toggle_wifi", "", "", 0.0, state.wifi_enabled, 0, 0 }); },
            [&state]() { state.submenu = "wifi"; }
        );
        draw_stack_row(
            1, "qs_bt", "Bluetooth",
            state.bt_enabled ? (state.bt_connected_name.empty() ? tr("Aktif", "On") : state.bt_connected_name) : tr("Mati", "Off"),
            state.bt_enabled, true,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_device_icon(ctx, cx, cy, 13.5f, "bluetooth", c); },
            [&state, emit_action]() { state.bt_enabled = !state.bt_enabled; emit_action({ "quickSettings", "toggle_bluetooth", "", "", 0.0, state.bt_enabled, 0, 0 }); },
            [&state]() { state.submenu = "bluetooth"; }
        );
        draw_stack_row(
            2, "qs_plane", tr("Mode Pesawat", "Airplane"),
            state.airplane_mode ? tr("Aktif", "On") : tr("Mati", "Off"),
            state.airplane_mode, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_plane_icon(ctx, cx, cy, 13.5f, c); },
            [&state, emit_action]() { state.airplane_mode = !state.airplane_mode; emit_action({ "quickSettings", "toggle_airplane", "", "", 0.0, state.airplane_mode, 0, 0 }); },
            nullptr
        );
    } else {
        draw_stack_row(
            0, "qs_hotspot", "Hotspot", state.hotspot_enabled ? tr("Aktif", "On") : tr("Mati", "Off"),
            state.hotspot_enabled, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_wifi_icon(ctx, cx, cy, 14.0f, c); },
            [&state, emit_action]() { state.hotspot_enabled = !state.hotspot_enabled; emit_action({ "quickSettings", "toggle_hotspot", "", "", 0.0, state.hotspot_enabled, 0, 0 }); },
            nullptr
        );
        draw_stack_row(
            1, "qs_dnd", tr("Jangan Ganggu", "Do Not Disturb"), state.dnd_enabled ? tr("Aktif", "On") : tr("Mati", "Off"),
            state.dnd_enabled, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_bell_icon(ctx, cx, cy, 13.5f, true, c); },
            [&state, emit_action]() { state.dnd_enabled = !state.dnd_enabled; emit_action({ "quickSettings", "toggle_dnd", "", "", 0.0, state.dnd_enabled, 0, 0 }); },
            nullptr
        );
        draw_stack_row(
            2, "qs_display", tr("Layar", "Display"), tr("Resolusi", "Settings"),
            false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_device_icon(ctx, cx, cy, 13.5f, "display", c); },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "open_display_settings", "", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr
        );
    }

    // Right Column: Upper Pill Card (65px) + 2 Lower Square Tiles (65px)
    const float upper_h = 65.0f;
    const float lower_y = y + upper_h + gap;
    const float lower_h = block_h - upper_h - gap;
    const float sq_w = (right_w - gap) * 0.5f;

    if (state.tile_page == 0) {
        // Upper Pill: Night Light
        bool nl_hov = (ctx.hovered_id == "qs_night");
        flyout_draw_tile_bg(ctx, D2D1::RectF(right_x, y, x1, y + upper_h), 18.0f, state.night_light, nl_hov);
        draw_circle_icon_badge(ctx, right_x + 24.0f, y + upper_h * 0.5f, 14.5f, !state.night_light ? false : true, nl_hov);
        flyout_draw_moon_icon(ctx, right_x + 24.0f, y + upper_h * 0.5f, 14.5f, state.night_light ? ctx.pal.accent_text : ctx.pal.text_2);
        flyout_draw_text(ctx, tr("Lampu Malam", "Night Light"), D2D1::RectF(right_x + 44.0f, y + 14.0f, x1 - 8.0f, y + 32.0f), 11.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, state.night_light ? ctx.pal.accent_text : ctx.pal.text);
        flyout_draw_text(ctx, state.night_light ? tr("Aktif", "On") : tr("Mati", "Off"), D2D1::RectF(right_x + 44.0f, y + 32.0f, x1 - 8.0f, y + 48.0f), 10.2f, DWRITE_FONT_WEIGHT_REGULAR, state.night_light ? D2D1::ColorF(1, 1, 1, 0.80f) : ctx.pal.text_muted);
        out_controls.push_back({
            "qs_night",
            RectF{ right_x, y, right_w, upper_h },
            false,
            false,
            [&state, emit_action]() { state.night_light = !state.night_light; emit_action({ "quickSettings", "toggle_night_light", "", "", 0.0, state.night_light, 0, 0 }); },
            nullptr,
            nullptr,
        });

        // Lower Left Square: Battery Saver
        RectF sv_r{ right_x, lower_y, sq_w, lower_h };
        flyout_draw_tile_bg(ctx, D2D1::RectF(sv_r.x, sv_r.y, sv_r.x + sv_r.width, sv_r.y + sv_r.height), 16.0f, state.battery_saver, ctx.hovered_id == "qs_saver");
        flyout_draw_leaf_icon(ctx, sv_r.x + sq_w * 0.5f, sv_r.y + 23.0f, 16.5f, state.battery_saver ? ctx.pal.accent_text : ctx.pal.text_2);
        flyout_draw_text(ctx, tr("Hemat", "Saver"), D2D1::RectF(sv_r.x + 4.0f, sv_r.y + 39.0f, sv_r.x + sq_w - 4.0f, sv_r.y + lower_h - 6.0f), 10.2f, DWRITE_FONT_WEIGHT_MEDIUM, state.battery_saver ? ctx.pal.accent_text : ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        out_controls.push_back({
            "qs_saver",
            sv_r,
            false,
            false,
            [&state, emit_action]() { state.battery_saver = !state.battery_saver; emit_action({ "quickSettings", "toggle_battery_saver", "", "", 0.0, state.battery_saver, 0, 0 }); },
            nullptr,
            nullptr,
        });

        // Lower Right Square: Accessibility
        RectF a11_r{ right_x + sq_w + gap, lower_y, sq_w, lower_h };
        bool a11_on = state.accessibility_active_count > 0;
        flyout_draw_tile_bg(ctx, D2D1::RectF(a11_r.x, a11_r.y, a11_r.x + a11_r.width, a11_r.y + a11_r.height), 16.0f, a11_on, ctx.hovered_id == "qs_a11y");
        flyout_draw_accessibility_icon(ctx, a11_r.x + sq_w * 0.5f, a11_r.y + 23.0f, 16.5f, a11_on ? ctx.pal.accent_text : ctx.pal.text_2);
        flyout_draw_text(ctx, tr("Akses", "Access"), D2D1::RectF(a11_r.x + 4.0f, a11_r.y + 39.0f, a11_r.x + sq_w - 4.0f, a11_r.y + lower_h - 6.0f), 10.2f, DWRITE_FONT_WEIGHT_MEDIUM, a11_on ? ctx.pal.accent_text : ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        out_controls.push_back({
            "qs_a11y",
            a11_r,
            false,
            false,
            [&state]() { state.submenu = "accessibility"; },
            nullptr,
            nullptr,
        });
    } else {
        // Page 1 Upper Pill: Screenshot
        bool sn_hov = (ctx.hovered_id == "qs_snip");
        flyout_draw_tile_bg(ctx, D2D1::RectF(right_x, y, x1, y + upper_h), 18.0f, false, sn_hov);
        ModuleDrawCtx md{}; md.dc = ctx.dc; md.factory = ctx.factory; md.round_stroke = ctx.round_stroke;
        draw_ios_camera(md, right_x + 24.0f, y + upper_h * 0.5f, 16.0f, ctx.pal.text_2);
        flyout_draw_text(ctx, tr("Cuplikan", "Screenshot"), D2D1::RectF(right_x + 44.0f, y + 14.0f, x1 - 8.0f, y + 32.0f), 11.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
        flyout_draw_text(ctx, "Snipping Tool", D2D1::RectF(right_x + 44.0f, y + 32.0f, x1 - 8.0f, y + 48.0f), 10.2f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
        out_controls.push_back({
            "qs_snip",
            RectF{ right_x, y, right_w, upper_h },
            false,
            false,
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "power_action", "screenshot", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr,
            nullptr,
        });

        // Lower Left Square: Project
        RectF pr_r{ right_x, lower_y, sq_w, lower_h };
        flyout_draw_tile_bg(ctx, D2D1::RectF(pr_r.x, pr_r.y, pr_r.x + pr_r.width, pr_r.y + pr_r.height), 16.0f, false, ctx.hovered_id == "qs_project");
        flyout_draw_device_icon(ctx, pr_r.x + sq_w * 0.5f, pr_r.y + 23.0f, 16.0f, "display", ctx.pal.text_2);
        flyout_draw_text(ctx, tr("Proyeksi", "Project"), D2D1::RectF(pr_r.x + 4.0f, pr_r.y + 39.0f, pr_r.x + sq_w - 4.0f, pr_r.y + lower_h - 6.0f), 10.2f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        out_controls.push_back({
            "qs_project",
            pr_r,
            false,
            false,
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "power_action", "project", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr,
            nullptr,
        });

        // Lower Right Square: Task Manager
        RectF tm_r{ right_x + sq_w + gap, lower_y, sq_w, lower_h };
        flyout_draw_tile_bg(ctx, D2D1::RectF(tm_r.x, tm_r.y, tm_r.x + tm_r.width, tm_r.y + tm_r.height), 16.0f, false, ctx.hovered_id == "qs_taskmgr");
        flyout_draw_sliders_icon(ctx, tm_r.x + sq_w * 0.5f, tm_r.y + 23.0f, 15.5f, ctx.pal.text_2);
        flyout_draw_text(ctx, "Tasks", D2D1::RectF(tm_r.x + 4.0f, tm_r.y + 39.0f, tm_r.x + sq_w - 4.0f, tm_r.y + lower_h - 6.0f), 10.2f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        out_controls.push_back({
            "qs_taskmgr",
            tm_r,
            false,
            false,
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "open_task_manager", "", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr,
            nullptr,
        });
    }

    y += block_h + 10.0f;

    // Brightness Bento Card
    {
        float bnorm = std::clamp(static_cast<float>(state.brightness_pct) / 100.0f, 0.0f, 1.0f);
        char bbuf[12]{};
        std::snprintf(bbuf, sizeof(bbuf), "%d%%", state.brightness_pct);
        draw_bento_slider_card(
            ctx, x0, y, w_inner, tr("Kecerahan", "Display"), bbuf, bnorm, "qs_brightness",
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_sun_icon(ctx, cx, cy, 13.5f, c); },
            [&state, emit_action](float v) {
                state.brightness_pct = static_cast<int>(std::round(std::clamp(v, 0.0f, 1.0f) * 100.0f));
                emit_action({ "quickSettings", "set_brightness", "", "", static_cast<double>(state.brightness_pct), false, 0, 0 });
            },
            out_controls
        );
    }
    y += 62.0f + 8.0f;

    // Sound Bento Card
    {
        float eff = state.master_muted ? 0.0f : mod_safe_clamp(state.master_volume, 0.0f, 1.0f, 0.72f);
        int vpct = static_cast<int>(std::round(eff * 100.0f));
        int spk_lv = (state.master_muted || vpct == 0) ? 0 : (vpct < 50 ? 1 : 2);
        char vbuf[12]{};
        std::snprintf(vbuf, sizeof(vbuf), "%d%%", vpct);
        draw_bento_slider_card(
            ctx, x0, y, w_inner, tr("Suara", "Sound"), vbuf, eff, "qs_volume",
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_speaker_icon(ctx, cx, cy, 13.5f, spk_lv, c); },
            [&state, emit_action](float v) {
                state.master_volume = std::clamp(v, 0.0f, 1.0f);
                if (state.master_muted && state.master_volume > 0.0f) state.master_muted = false;
                emit_action({ "volume", "set_master_volume", "", "", static_cast<double>(state.master_volume), false, 0, 0 });
            },
            out_controls,
            true,
            "qs_to_volume",
            on_switch_to_volume,
            [&state, emit_action]() {
                state.master_muted = !state.master_muted;
                emit_action({ "quickSettings", "set_master_mute", "", "", 0.0, state.master_muted, 0, 0 });
            }
        );
    }

    qs_draw_footer_bar(ctx, state, x0, x1, out_controls, emit_action, close_flyout);
    return 0.0f;
}

float draw_qs_compact_layout(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& on_switch_to_volume,
    const std::function<void()>& close_flyout
) {
    const float pad = 14.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;
    float y = pad;

    if (state.has_media && !state.media_title.empty()) {
        qs_draw_compact_media_card(ctx, state, x0, y, w_inner, out_controls, emit_action);
        y += 84.0f;
    }

    // 3 cols x 2 rows compact icon pills (62px tall)
    const float gap = 8.0f;
    const float tile_w = (w_inner - gap * 2.0f) / 3.0f;
    const float tile_h = 62.0f;

    auto draw_pill_tile = [&](
        int col, int row,
        const std::string& id,
        const std::string& label,
        bool active,
        bool has_sub,
        auto&& icon_fn,
        std::function<void()> on_click,
        std::function<void()> on_sub
    ) {
        float tx = x0 + static_cast<float>(col) * (tile_w + gap);
        float ty = y + static_cast<float>(row) * (tile_h + gap);
        std::string sub_id = id + "_chev";
        bool hov = (ctx.hovered_id == id || ctx.hovered_id == sub_id);
        flyout_draw_tile_bg(ctx, D2D1::RectF(tx, ty, tx + tile_w, ty + tile_h), 15.0f, active, hov);

        D2D1_COLOR_F ic = active ? ctx.pal.accent_text : ctx.pal.text_2;
        D2D1_COLOR_F tc = active ? ctx.pal.accent_text : ctx.pal.text;
        icon_fn(tx + tile_w * 0.5f, ty + 23.0f, ic);
        flyout_draw_text(ctx, label, D2D1::RectF(tx + 4.0f, ty + 38.0f, tx + tile_w - 4.0f, ty + tile_h - 6.0f), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, tc, DWRITE_TEXT_ALIGNMENT_CENTER);

        if (has_sub && on_sub) {
            flyout_draw_chevron_right(ctx, tx + tile_w - 11.0f, ty + 13.0f, 9.5f, active ? D2D1::ColorF(1, 1, 1, 0.85f) : ctx.pal.text_muted);
            out_controls.push_back({ sub_id, RectF{ tx + tile_w - 22.0f, ty, 22.0f, 24.0f }, false, false, std::move(on_sub), nullptr, nullptr });
        }
        out_controls.push_back({ id, RectF{ tx, ty, tile_w, tile_h }, false, false, std::move(on_click), nullptr, nullptr });
    };

    if (state.tile_page == 0) {
        draw_pill_tile(0, 0, "qs_wifi", "Wi-Fi", state.wifi_enabled, true,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_wifi_icon(ctx, cx, cy, 17.0f, c, !state.wifi_enabled); },
            [&state, emit_action]() { state.wifi_enabled = !state.wifi_enabled; emit_action({ "quickSettings", "toggle_wifi", "", "", 0.0, state.wifi_enabled, 0, 0 }); },
            [&state]() { state.submenu = "wifi"; });
        draw_pill_tile(1, 0, "qs_bt", "Bluetooth", state.bt_enabled, true,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_device_icon(ctx, cx, cy, 16.5f, "bluetooth", c); },
            [&state, emit_action]() { state.bt_enabled = !state.bt_enabled; emit_action({ "quickSettings", "toggle_bluetooth", "", "", 0.0, state.bt_enabled, 0, 0 }); },
            [&state]() { state.submenu = "bluetooth"; });
        draw_pill_tile(2, 0, "qs_plane", tr("Pesawat", "Airplane"), state.airplane_mode, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_plane_icon(ctx, cx, cy, 16.5f, c); },
            [&state, emit_action]() { state.airplane_mode = !state.airplane_mode; emit_action({ "quickSettings", "toggle_airplane", "", "", 0.0, state.airplane_mode, 0, 0 }); },
            nullptr);
        draw_pill_tile(0, 1, "qs_saver", tr("Hemat", "Saver"), state.battery_saver, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_leaf_icon(ctx, cx, cy, 16.5f, c); },
            [&state, emit_action]() { state.battery_saver = !state.battery_saver; emit_action({ "quickSettings", "toggle_battery_saver", "", "", 0.0, state.battery_saver, 0, 0 }); },
            nullptr);
        draw_pill_tile(1, 1, "qs_night", tr("Malam", "Night"), state.night_light, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_moon_icon(ctx, cx, cy, 15.5f, c); },
            [&state, emit_action]() { state.night_light = !state.night_light; emit_action({ "quickSettings", "toggle_night_light", "", "", 0.0, state.night_light, 0, 0 }); },
            nullptr);
        draw_pill_tile(2, 1, "qs_a11y", tr("Akses", "Access"), state.accessibility_active_count > 0, true,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_accessibility_icon(ctx, cx, cy, 16.5f, c); },
            [&state]() { state.submenu = "accessibility"; },
            [&state]() { state.submenu = "accessibility"; });
    } else {
        draw_pill_tile(0, 0, "qs_hotspot", "Hotspot", state.hotspot_enabled, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_wifi_icon(ctx, cx, cy, 17.0f, c); },
            [&state, emit_action]() { state.hotspot_enabled = !state.hotspot_enabled; emit_action({ "quickSettings", "toggle_hotspot", "", "", 0.0, state.hotspot_enabled, 0, 0 }); },
            nullptr);
        draw_pill_tile(1, 0, "qs_dnd", "DND", state.dnd_enabled, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_bell_icon(ctx, cx, cy, 16.0f, true, c); },
            [&state, emit_action]() { state.dnd_enabled = !state.dnd_enabled; emit_action({ "quickSettings", "toggle_dnd", "", "", 0.0, state.dnd_enabled, 0, 0 }); },
            nullptr);
        draw_pill_tile(2, 0, "qs_project", tr("Proyeksi", "Project"), false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_device_icon(ctx, cx, cy, 16.5f, "display", c); },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "power_action", "project", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr);
        draw_pill_tile(0, 1, "qs_snip", tr("Cuplikan", "Snip"), false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) {
                ModuleDrawCtx md{}; md.dc = ctx.dc; md.factory = ctx.factory; md.round_stroke = ctx.round_stroke;
                draw_ios_camera(md, cx, cy, 16.0f, c);
            },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "power_action", "screenshot", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr);
        draw_pill_tile(1, 1, "qs_display", tr("Layar", "Display"), false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_device_icon(ctx, cx, cy, 16.5f, "display", c); },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "open_display_settings", "", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr);
        draw_pill_tile(2, 1, "qs_taskmgr", "Tasks", false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_sliders_icon(ctx, cx, cy, 16.0f, c); },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "open_task_manager", "", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr);
    }

    y += 2.0f * tile_h + gap + 10.0f;

    // Slim horizontal sliders (34px tall)
    const float sl_h = 34.0f;
    const float sl_w = w_inner - 36.0f - 8.0f - 34.0f - 8.0f;
    {
        float bnorm = std::clamp(static_cast<float>(state.brightness_pct) / 100.0f, 0.0f, 1.0f);
        RectF br_r{ x0, y, sl_w, sl_h };
        flyout_draw_pill_slider(ctx, D2D1::RectF(br_r.x, br_r.y, br_r.x + br_r.width, br_r.y + br_r.height), 11.0f, bnorm);
        flyout_draw_sun_icon(ctx, br_r.x + 17.0f, br_r.y + sl_h * 0.5f, 14.5f, (state.brightness_pct < 14) ? ctx.pal.text : ctx.pal.accent_text);
        char bbuf[12]{};
        std::snprintf(bbuf, sizeof(bbuf), "%d%%", state.brightness_pct);
        flyout_draw_text(ctx, bbuf, D2D1::RectF(br_r.x + br_r.width + 4.0f, y, br_r.x + br_r.width + 40.0f, y + sl_h), 11.2f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_TRAILING);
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

    {
        float eff = state.master_muted ? 0.0f : mod_safe_clamp(state.master_volume, 0.0f, 1.0f, 0.72f);
        int vpct = static_cast<int>(std::round(eff * 100.0f));
        int spk_lv = (state.master_muted || vpct == 0) ? 0 : (vpct < 50 ? 1 : 2);
        RectF vr_r{ x0, y, sl_w, sl_h };
        flyout_draw_pill_slider(ctx, D2D1::RectF(vr_r.x, vr_r.y, vr_r.x + vr_r.width, vr_r.y + vr_r.height), 11.0f, eff);
        flyout_draw_speaker_icon(ctx, vr_r.x + 17.0f, vr_r.y + sl_h * 0.5f, 14.5f, spk_lv, (vpct < 14) ? ctx.pal.text : ctx.pal.accent_text);
        char vbuf[12]{};
        std::snprintf(vbuf, sizeof(vbuf), "%d%%", vpct);
        flyout_draw_text(ctx, vbuf, D2D1::RectF(vr_r.x + vr_r.width + 4.0f, y, vr_r.x + vr_r.width + 40.0f, y + sl_h), 11.2f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_TRAILING);

        RectF mix_r{ x1 - 34.0f, y, 34.0f, sl_h };
        bool mhov = (ctx.hovered_id == "qs_to_volume");
        flyout_draw_chip(ctx, D2D1::RectF(mix_r.x, mix_r.y, mix_r.x + 34.0f, mix_r.y + sl_h), 10.0f, mhov, false);
        flyout_draw_sliders_icon(ctx, mix_r.x + 17.0f, mix_r.y + sl_h * 0.5f, 14.5f, mhov ? ctx.pal.text : ctx.pal.text_2);
        out_controls.push_back({ "qs_to_volume", mix_r, false, false, on_switch_to_volume, nullptr, nullptr });

        RectF mute_r{ vr_r.x, vr_r.y, 30.0f, sl_h };
        RectF drag_r{ vr_r.x + 30.0f, vr_r.y, std::max(36.0f, vr_r.width - 30.0f), sl_h };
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

float draw_qs_deck_layout(
    FlyoutDrawCtx& ctx,
    QuickSettingsFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& on_switch_to_volume,
    const std::function<void()>& close_flyout
) {
    const float pad = 14.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;
    float y = pad;

    if (state.has_media && !state.media_title.empty()) {
        qs_draw_compact_media_card(ctx, state, x0, y, w_inner, out_controls, emit_action);
        y += 84.0f;
    }

    // Left 2x3 compact toggle tiles (222w x 210h) | Right 2 vertical faders + bottom Mute/Mixer bar (136w x 210h)
    const float deck_gap = 10.0f;
    const float left_w = 222.0f;
    const float right_x = x0 + left_w + deck_gap;
    const float right_w = x1 - right_x;

    const float tgap = 9.0f;
    const float tw = (left_w - tgap) * 0.5f;
    const float th = 64.0f;

    auto draw_deck_tile = [&](
        int col, int row,
        const std::string& id,
        const std::string& label,
        bool active,
        bool has_sub,
        auto&& icon_fn,
        std::function<void()> on_click,
        std::function<void()> on_sub
    ) {
        float tx = x0 + static_cast<float>(col) * (tw + tgap);
        float ty = y + static_cast<float>(row) * (th + tgap);
        std::string sub_id = id + "_chev";
        bool hov = (ctx.hovered_id == id || ctx.hovered_id == sub_id);
        flyout_draw_tile_bg(ctx, D2D1::RectF(tx, ty, tx + tw, ty + th), 16.0f, active, hov);

        D2D1_COLOR_F ic = active ? ctx.pal.accent_text : ctx.pal.text_2;
        D2D1_COLOR_F tc = active ? ctx.pal.accent_text : ctx.pal.text;
        icon_fn(tx + tw * 0.5f, ty + 23.0f, ic);
        flyout_draw_text(ctx, label, D2D1::RectF(tx + 5.0f, ty + 39.0f, tx + tw - 5.0f, ty + th - 6.0f), 10.6f, DWRITE_FONT_WEIGHT_MEDIUM, tc, DWRITE_TEXT_ALIGNMENT_CENTER);

        if (has_sub && on_sub) {
            flyout_draw_chevron_right(ctx, tx + tw - 11.0f, ty + 13.0f, 9.5f, active ? D2D1::ColorF(1, 1, 1, 0.85f) : ctx.pal.text_muted);
            out_controls.push_back({ sub_id, RectF{ tx + tw - 22.0f, ty, 22.0f, 24.0f }, false, false, std::move(on_sub), nullptr, nullptr });
        }
        out_controls.push_back({ id, RectF{ tx, ty, tw, th }, false, false, std::move(on_click), nullptr, nullptr });
    };

    if (state.tile_page == 0) {
        draw_deck_tile(0, 0, "qs_wifi", "Wi-Fi", state.wifi_enabled, true,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_wifi_icon(ctx, cx, cy, 17.0f, c, !state.wifi_enabled); },
            [&state, emit_action]() { state.wifi_enabled = !state.wifi_enabled; emit_action({ "quickSettings", "toggle_wifi", "", "", 0.0, state.wifi_enabled, 0, 0 }); },
            [&state]() { state.submenu = "wifi"; });
        draw_deck_tile(1, 0, "qs_bt", "Bluetooth", state.bt_enabled, true,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_device_icon(ctx, cx, cy, 16.5f, "bluetooth", c); },
            [&state, emit_action]() { state.bt_enabled = !state.bt_enabled; emit_action({ "quickSettings", "toggle_bluetooth", "", "", 0.0, state.bt_enabled, 0, 0 }); },
            [&state]() { state.submenu = "bluetooth"; });
        draw_deck_tile(0, 1, "qs_plane", tr("Pesawat", "Airplane"), state.airplane_mode, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_plane_icon(ctx, cx, cy, 16.5f, c); },
            [&state, emit_action]() { state.airplane_mode = !state.airplane_mode; emit_action({ "quickSettings", "toggle_airplane", "", "", 0.0, state.airplane_mode, 0, 0 }); },
            nullptr);
        draw_deck_tile(1, 1, "qs_a11y", tr("Akses", "Access"), state.accessibility_active_count > 0, true,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_accessibility_icon(ctx, cx, cy, 16.5f, c); },
            [&state]() { state.submenu = "accessibility"; },
            [&state]() { state.submenu = "accessibility"; });
        draw_deck_tile(0, 2, "qs_saver", tr("Hemat", "Saver"), state.battery_saver, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_leaf_icon(ctx, cx, cy, 16.5f, c); },
            [&state, emit_action]() { state.battery_saver = !state.battery_saver; emit_action({ "quickSettings", "toggle_battery_saver", "", "", 0.0, state.battery_saver, 0, 0 }); },
            nullptr);
        draw_deck_tile(1, 2, "qs_night", tr("Malam", "Night"), state.night_light, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_moon_icon(ctx, cx, cy, 15.5f, c); },
            [&state, emit_action]() { state.night_light = !state.night_light; emit_action({ "quickSettings", "toggle_night_light", "", "", 0.0, state.night_light, 0, 0 }); },
            nullptr);
    } else {
        draw_deck_tile(0, 0, "qs_hotspot", "Hotspot", state.hotspot_enabled, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_wifi_icon(ctx, cx, cy, 17.0f, c); },
            [&state, emit_action]() { state.hotspot_enabled = !state.hotspot_enabled; emit_action({ "quickSettings", "toggle_hotspot", "", "", 0.0, state.hotspot_enabled, 0, 0 }); },
            nullptr);
        draw_deck_tile(1, 0, "qs_dnd", "DND", state.dnd_enabled, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_bell_icon(ctx, cx, cy, 16.0f, true, c); },
            [&state, emit_action]() { state.dnd_enabled = !state.dnd_enabled; emit_action({ "quickSettings", "toggle_dnd", "", "", 0.0, state.dnd_enabled, 0, 0 }); },
            nullptr);
        draw_deck_tile(0, 1, "qs_project", tr("Proyeksi", "Project"), false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_device_icon(ctx, cx, cy, 16.5f, "display", c); },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "power_action", "project", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr);
        draw_deck_tile(1, 1, "qs_snip", tr("Cuplikan", "Snip"), false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) {
                ModuleDrawCtx md{}; md.dc = ctx.dc; md.factory = ctx.factory; md.round_stroke = ctx.round_stroke;
                draw_ios_camera(md, cx, cy, 16.0f, c);
            },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "power_action", "screenshot", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr);
        draw_deck_tile(0, 2, "qs_display", tr("Layar", "Display"), false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_device_icon(ctx, cx, cy, 16.5f, "display", c); },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "open_display_settings", "", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr);
        draw_deck_tile(1, 2, "qs_taskmgr", "Tasks", false, false,
            [&](float cx, float cy, D2D1_COLOR_F c) { flyout_draw_sliders_icon(ctx, cx, cy, 16.0f, c); },
            [emit_action, close_flyout]() { emit_action({ "quickSettings", "open_task_manager", "", "", 0.0, false, 0, 0 }); close_flyout(); },
            nullptr);
    }

    // Right: Two tall vertical tactile faders (Brightness & Volume) + Mute/Mixer buttons underneath
    const float fader_gap = 10.0f;
    const float fader_w = (right_w - fader_gap) * 0.5f;
    const float fader_h = 170.0f;

    // Brightness vertical fader
    {
        float bnorm = std::clamp(static_cast<float>(state.brightness_pct) / 100.0f, 0.0f, 1.0f);
        RectF br_r{ right_x, y, fader_w, fader_h };
        draw_vertical_fader_capsule(ctx, D2D1::RectF(br_r.x, br_r.y, br_r.x + br_r.width, br_r.y + br_r.height), 18.0f, bnorm);
        char bbuf[12]{};
        std::snprintf(bbuf, sizeof(bbuf), "%d%%", state.brightness_pct);
        flyout_draw_text(ctx, bbuf, D2D1::RectF(br_r.x, br_r.y + 10.0f, br_r.x + br_r.width, br_r.y + 26.0f), 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, (bnorm > 0.86f) ? ctx.pal.accent_text : ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_sun_icon(ctx, br_r.x + fader_w * 0.5f, br_r.y + fader_h - 22.0f, 16.5f, (bnorm < 0.16f) ? ctx.pal.text : ctx.pal.accent_text);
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
            true,
        });
    }

    // Volume vertical fader
    {
        float eff = state.master_muted ? 0.0f : mod_safe_clamp(state.master_volume, 0.0f, 1.0f, 0.72f);
        int vpct = static_cast<int>(std::round(eff * 100.0f));
        int spk_lv = (state.master_muted || vpct == 0) ? 0 : (vpct < 50 ? 1 : 2);
        RectF vr_r{ right_x + fader_w + fader_gap, y, fader_w, fader_h };
        draw_vertical_fader_capsule(ctx, D2D1::RectF(vr_r.x, vr_r.y, vr_r.x + vr_r.width, vr_r.y + vr_r.height), 18.0f, eff);
        char vbuf[12]{};
        std::snprintf(vbuf, sizeof(vbuf), "%d%%", vpct);
        flyout_draw_text(ctx, vbuf, D2D1::RectF(vr_r.x, vr_r.y + 10.0f, vr_r.x + vr_r.width, vr_r.y + 26.0f), 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, (eff > 0.86f) ? ctx.pal.accent_text : ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_speaker_icon(ctx, vr_r.x + fader_w * 0.5f, vr_r.y + fader_h - 22.0f, 16.5f, spk_lv, (eff < 0.16f) ? ctx.pal.text : ctx.pal.accent_text);
        out_controls.push_back({
            "qs_volume",
            vr_r,
            true,
            false,
            nullptr,
            nullptr,
            [&state, emit_action](float v) {
                state.master_volume = std::clamp(v, 0.0f, 1.0f);
                if (state.master_muted && state.master_volume > 0.0f) state.master_muted = false;
                emit_action({ "volume", "set_master_volume", "", "", static_cast<double>(state.master_volume), false, 0, 0 });
            },
            true,
        });
    }

    // Bottom Mute & Mixer pills under the 2 vertical faders
    const float btn_y = y + fader_h + 8.0f;
    const float btn_h = 32.0f;
    {
        RectF mute_r{ right_x, btn_y, fader_w, btn_h };
        bool mhov = (ctx.hovered_id == "qs_vol_mute");
        flyout_draw_tile_bg(ctx, D2D1::RectF(mute_r.x, mute_r.y, mute_r.x + mute_r.width, mute_r.y + btn_h), 11.0f, state.master_muted, mhov);
        flyout_draw_speaker_icon(ctx, mute_r.x + fader_w * 0.5f, btn_y + btn_h * 0.5f, 14.0f, state.master_muted ? 0 : 2, state.master_muted ? ctx.pal.accent_text : ctx.pal.text_2);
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

        RectF mix_r{ right_x + fader_w + fader_gap, btn_y, fader_w, btn_h };
        bool xhov = (ctx.hovered_id == "qs_to_volume");
        flyout_draw_chip(ctx, D2D1::RectF(mix_r.x, mix_r.y, mix_r.x + mix_r.width, mix_r.y + btn_h), 11.0f, xhov, false);
        flyout_draw_sliders_icon(ctx, mix_r.x + fader_w * 0.5f, btn_y + btn_h * 0.5f, 14.5f, xhov ? ctx.pal.text : ctx.pal.text_2);
        out_controls.push_back({ "qs_to_volume", mix_r, false, false, on_switch_to_volume, nullptr, nullptr });
    }

    qs_draw_footer_bar(ctx, state, x0, x1, out_controls, emit_action, close_flyout);
    return 0.0f;
}

} // namespace gili
