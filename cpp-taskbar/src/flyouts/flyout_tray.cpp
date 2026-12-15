#include "flyouts/flyout_tray.h"
#include "core/i18n.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace gili {

void compute_tray_flyout_size(const TrayFlyoutState& state, float& out_w, float& out_h) {
    out_w = 260.0f;
    const float chrome_h = 104.0f + (state.feedback_text.empty() ? 0.0f : 30.0f);
    float body_h = 92.0f;
    if (state.is_loading && state.items.empty()) {
        body_h = 96.0f;
    } else if (state.items.empty()) {
        body_h = 92.0f;
    } else {
        const size_t n = std::min<size_t>(state.items.size(), 48);
        const int rows = static_cast<int>((n + 3) / 4);
        const float grid_h = static_cast<float>(rows) * 48.0f - 8.0f + 4.0f;
        body_h = std::clamp(grid_h, 44.0f, 236.0f);
    }
    out_h = chrome_h + body_h;
}

float draw_tray_flyout(
    FlyoutDrawCtx& ctx,
    const TrayFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    const float pad = 14.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float header_y = pad;
    const float header_h = 28.0f;

    // 1. Header ("Tray Sistem" + [ ^ Windows ] [ Refresh ] [ Settings ])
    const float btn_sz = 24.0f;
    const float btn_y = header_y + (header_h - btn_sz) * 0.5f;
    const float settings_x = x1 - btn_sz;
    const float refresh_x = settings_x - 4.0f - btn_sz;
    const float win_w = 64.0f;
    const float win_x = refresh_x - 4.0f - win_w;

    flyout_draw_text(
        ctx,
        tr("Tray Sistem", "System Tray"),
        D2D1::RectF(x0 + 2.0f, header_y, win_x - 6.0f, header_y + header_h),
        12.0f,
        DWRITE_FONT_WEIGHT_SEMI_BOLD,
        ctx.pal.text
    );

    auto draw_header_btn = [&](const std::string& id, const RectF& rr, auto&& draw_glyph, auto&& on_clk) {
        bool hov = (ctx.hovered_id == id);
        bool prs = (ctx.pressed_id == id);
        if (hov || prs) {
            flyout_draw_chip(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 6.0f, hov, prs);
        }
        draw_glyph(hov ? ctx.pal.text : ctx.pal.text_2);
        out_controls.push_back({ id, rr, false, false, on_clk, nullptr, nullptr });
    };

    draw_header_btn(
        "tray_win_overflow",
        RectF{ win_x, btn_y, win_w, btn_sz },
        [&](D2D1_COLOR_F c) {
            flyout_draw_chevron_up(ctx, win_x + 10.0f, btn_y + btn_sz * 0.5f, 10.0f, c);
            flyout_draw_text(ctx, "Windows", D2D1::RectF(win_x + 18.0f, btn_y, win_x + win_w - 4.0f, btn_y + btn_sz), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, c);
        },
        [emit_action, close_flyout]() {
            emit_action({ "tray", "open_windows_overflow", "", "", 0.0, false, 0, 0 });
            close_flyout();
        }
    );

    draw_header_btn(
        "tray_refresh",
        RectF{ refresh_x, btn_y, btn_sz, btn_sz },
        [&](D2D1_COLOR_F c) {
            flyout_draw_refresh_icon(ctx, refresh_x + btn_sz * 0.5f, btn_y + btn_sz * 0.5f, 13.0f, c);
        },
        [emit_action]() {
            emit_action({ "tray", "refresh", "", "", 0.0, false, 0, 0 });
        }
    );

    draw_header_btn(
        "tray_settings",
        RectF{ settings_x, btn_y, btn_sz, btn_sz },
        [&](D2D1_COLOR_F c) {
            flyout_draw_settings_icon(ctx, settings_x + btn_sz * 0.5f, btn_y + btn_sz * 0.5f, 13.5f, c);
        },
        [emit_action, close_flyout]() {
            emit_action({ "tray", "open_settings", "", "", 0.0, false, 0, 0 });
            close_flyout();
        }
    );

    const float sep_top_y = header_y + header_h + 4.0f;
    flyout_draw_separator(ctx, x0, x1, sep_top_y);

    // 2. Footer ("Pengaturan taskbar Windows" + external link icon)
    const float footer_h = 30.0f;
    const float footer_y = ctx.height - pad - footer_h;
    flyout_draw_separator(ctx, x0, x1, footer_y);

    const RectF footer_r{ x0 + 6.0f, footer_y + 4.0f, (x1 - x0) - 12.0f, footer_h - 4.0f };
    bool foot_hov = (ctx.hovered_id == "tray_footer_settings");
    D2D1_COLOR_F foot_c = foot_hov ? ctx.pal.text : ctx.pal.text_2;
    flyout_draw_text(
        ctx,
        tr("Pengaturan taskbar Windows", "Windows taskbar settings"),
        D2D1::RectF(footer_r.x, footer_r.y, footer_r.x + footer_r.width - 14.0f, footer_r.y + footer_r.height),
        11.0f,
        DWRITE_FONT_WEIGHT_REGULAR,
        foot_c,
        DWRITE_TEXT_ALIGNMENT_CENTER
    );
    flyout_draw_external_link_icon(ctx, footer_r.x + footer_r.width - 10.0f, footer_r.y + footer_r.height * 0.5f, 10.5f, foot_c);
    out_controls.push_back({
        "tray_footer_settings",
        footer_r,
        false,
        false,
        [emit_action, close_flyout]() {
            emit_action({ "tray", "open_settings", "", "", 0.0, false, 0, 0 });
            close_flyout();
        },
        nullptr,
        nullptr,
    });

    // Optional feedback toast strip above footer
    float body_bottom = footer_y - 6.0f;
    if (!state.feedback_text.empty()) {
        const float fb_h = 24.0f;
        const float fb_y = body_bottom - fb_h;
        D2D1_RECT_F fbr = D2D1::RectF(x0, fb_y, x1, fb_y + fb_h);
        winrt::com_ptr<ID2D1SolidColorBrush> fb_bg;
        ctx.dc->CreateSolidColorBrush(state.feedback_is_error ? ctx.pal.danger_bg : ctx.pal.chip_bg, fb_bg.put());
        if (fb_bg) ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(fbr, 8.0f, 8.0f), fb_bg.get());
        flyout_draw_text(ctx, state.feedback_text, fbr, 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, state.feedback_is_error ? ctx.pal.danger_text : ctx.pal.text_2, DWRITE_TEXT_ALIGNMENT_CENTER);
        body_bottom = fb_y - 6.0f;
    }

    // 3. Scrollable 4-column grid of 40x40 rounded-xl tray tiles
    const float body_top = sep_top_y + 8.0f;
    const float body_h = std::max(40.0f, body_bottom - body_top);
    const D2D1_RECT_F clip_r = D2D1::RectF(x0 - 2.0f, body_top, x1 + 2.0f, body_bottom);
    ctx.dc->PushAxisAlignedClip(clip_r, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    float content_h = body_h;
    if (state.is_loading && state.items.empty()) {
        const float tile = 40.0f;
        const float avail = (x1 - x0) - 8.0f;
        const float gap = std::max(6.0f, (avail - tile * 4.0f) / 3.0f);
        for (int i = 0; i < 8; ++i) {
            float tx = x0 + 4.0f + static_cast<float>(i % 4) * (tile + gap);
            float ty = body_top + static_cast<float>(i / 4) * (tile + 8.0f);
            flyout_draw_chip(ctx, D2D1::RectF(tx, ty, tx + tile, ty + tile), 12.0f, false, false);
        }
    } else if (state.items.empty()) {
        flyout_draw_text(
            ctx,
            state.load_error ? tr("Gagal membaca aplikasi tray.", "Failed to read tray apps.") : tr("Tidak ada ikon tray terdeteksi", "No tray icons detected"),
            D2D1::RectF(x0 + 8.0f, body_top + 16.0f, x1 - 8.0f, body_top + 44.0f),
            11.0f,
            DWRITE_FONT_WEIGHT_REGULAR,
            ctx.pal.text_2,
            DWRITE_TEXT_ALIGNMENT_CENTER
        );
        const RectF act_r{ x0 + (x1 - x0 - 140.0f) * 0.5f, body_top + 52.0f, 140.0f, 26.0f };
        bool hov = (ctx.hovered_id == "tray_empty_action");
        flyout_draw_chip(ctx, D2D1::RectF(act_r.x, act_r.y, act_r.x + act_r.width, act_r.y + act_r.height), 7.0f, hov, false);
        flyout_draw_text(ctx, state.load_error ? tr("Coba lagi", "Try again") : tr("Buka Tray Windows (^)", "Open Windows Tray (^)"), D2D1::RectF(act_r.x, act_r.y, act_r.x + act_r.width, act_r.y + act_r.height), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        out_controls.push_back({
            "tray_empty_action",
            act_r,
            false,
            false,
            [emit_action, close_flyout, err = state.load_error]() {
                emit_action({ "tray", err ? "refresh" : "open_windows_overflow", "", "", 0.0, false, 0, 0 });
                if (!err) close_flyout();
            },
            nullptr,
            nullptr,
        });
    } else {
        const float tile = 40.0f;
        const float avail = (x1 - x0) - 8.0f;
        const float gap_x = std::max(6.0f, (avail - tile * 4.0f) / 3.0f);
        const float gap_y = 8.0f;
        const size_t n = std::min<size_t>(state.items.size(), 48);

        for (size_t i = 0; i < n; ++i) {
            const auto& item = state.items[i];
            int col = static_cast<int>(i % 4);
            int row = static_cast<int>(i / 4);
            float tx = x0 + 4.0f + static_cast<float>(col) * (tile + gap_x);
            float ty = body_top + 4.0f + static_cast<float>(row) * (tile + gap_y) - ctx.scroll_y;
            if (ty + tile < body_top - 10.0f || ty > body_bottom + 10.0f) continue;

            std::string tid = "tray_item_" + std::to_string(i);
            std::string cid = "tray_close_" + std::to_string(i);
            bool hov = (ctx.hovered_id == tid || ctx.hovered_id == cid);
            bool prs = (ctx.pressed_id == tid);

            D2D1_RECT_F tr = D2D1::RectF(tx, ty, tx + tile, ty + tile);
            flyout_draw_chip(ctx, tr, 12.0f, hov, prs);

            std::string disp = !item.tooltip.empty() ? item.tooltip : item.name;
            const float pad_ic = 8.0f;
            D2D1_RECT_F ic_r = D2D1::RectF(tx + pad_ic, ty + pad_ic, tx + tile - pad_ic, ty + tile - pad_ic);
            const std::string key = !item.tray_item_id.empty() ? item.tray_item_id : (!item.exe_path.empty() ? item.exe_path : disp);
            flyout_draw_real_app_icon(ctx, ic_r, key, item.icon_base64, item.exe_path, item.hwnd, disp, 7.0f);

            if (item.is_system_tray || item.is_background_tray) {
                winrt::com_ptr<ID2D1SolidColorBrush> dot_br;
                ctx.dc->CreateSolidColorBrush(item.is_system_tray ? ctx.pal.accent : ctx.pal.text_muted, dot_br.put());
                if (dot_br) {
                    ctx.dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(tx + tile - 6.0f, ty + tile - 6.0f), 3.0f, 3.0f), dot_br.get());
                }
            }

            // Register close badge FIRST (top z-order) when hovered & closable
            if (item.can_close && hov) {
                RectF cr{ tx + tile - 13.0f, ty - 3.0f, 16.0f, 16.0f };
                bool chov = (ctx.hovered_id == cid);
                winrt::com_ptr<ID2D1SolidColorBrush> cbg, cbd;
                ctx.dc->CreateSolidColorBrush(chov ? flyout_rgb(0xf43f5e) : ctx.pal.card_bg, cbg.put());
                ctx.dc->CreateSolidColorBrush(chov ? flyout_rgb(0xf43f5e) : ctx.pal.card_border, cbd.put());
                D2D1_ELLIPSE ce = D2D1::Ellipse(D2D1::Point2F(cr.x + 8.0f, cr.y + 8.0f), 7.5f, 7.5f);
                if (cbg) ctx.dc->FillEllipse(ce, cbg.get());
                if (cbd) ctx.dc->DrawEllipse(ce, cbd.get(), 1.0f);
                flyout_draw_close_x(ctx, cr.x + 8.0f, cr.y + 8.0f, 7.5f, chov ? flyout_rgb(0xffffff) : ctx.pal.text_2, 1.6f);

                out_controls.push_back({
                    cid,
                    cr,
                    false,
                    true,
                    [emit_action, item]() {
                        emit_action({ "tray", "close_item", item.process_name, item.exe_path, 0.0, false, item.hwnd, item.pid });
                    },
                    nullptr,
                    nullptr,
                });
            }

            out_controls.push_back({
                tid,
                RectF{ tx, ty, tile, tile },
                false,
                true,
                [emit_action, close_flyout, item]() {
                    emit_action({ "tray", "invoke_item", item.tray_item_id, item.exe_path, 0.0, item.is_system_tray, item.hwnd, item.pid });
                    if (!item.is_system_tray) close_flyout();
                },
                [emit_action, item]() {
                    emit_action({ "tray", "context_menu", item.tray_item_id, item.exe_path, 0.0, item.is_system_tray, item.hwnd, item.pid });
                },
                nullptr,
            });
        }
        int rows = static_cast<int>((n + 3) / 4);
        content_h = std::max(0.0f, 4.0f + static_cast<float>(rows) * (tile + gap_y) - gap_y);
    }

    ctx.dc->PopAxisAlignedClip();
    return std::max(0.0f, content_h - body_h);
}

} // namespace gili
