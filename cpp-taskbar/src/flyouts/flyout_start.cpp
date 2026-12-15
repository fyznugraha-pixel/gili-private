#include "flyouts/flyout_start.h"
#include "core/i18n.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>

namespace gili {

namespace {

D2D1_COLOR_F recent_kind_color(const FlyoutPalette& pal, const std::string& kind) {
    if (kind == "folder") return flyout_rgb(0xF59E0B, 0.95f);
    if (kind == "image") return flyout_rgb(0x22C55E, 0.95f);
    return pal.link;
}

} // namespace

float draw_start_flyout(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void(const std::string&, const std::string&)>& open_search,
    const std::function<void()>& close_flyout
) {
    const float pad = 18.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;

    // 1. Top Search Pill Trigger
    const D2D1_RECT_F search_r = D2D1::RectF(x0, 16.0f, x1, 52.0f);
    flyout_draw_text_input(
        ctx,
        search_r,
        "",
        tr("Cari aplikasi, file, atau pengaturan Windows...", "Search apps, files, or Windows settings..."),
        false,
        false,
        ctx.hovered_id == "start_search_pill",
        false,
        false
    );
    out_controls.push_back({
        "start_search_pill",
        RectF{ search_r.left, search_r.top, w_inner, search_r.bottom - search_r.top },
        false,
        false,
        [&state, open_search]() {
            state.show_power_menu = false;
            state.confirm_power.clear();
            open_search("all", "");
        },
        nullptr,
        nullptr,
    });

    // 2. Pinned Apps Section (6 columns x up to 3 rows = 18 apps)
    float y = 66.0f;
    flyout_draw_text(ctx, tr("Disematkan", "Pinned"), D2D1::RectF(x0 + 2.0f, y, x0 + 160.0f, y + 24.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);

    RectF all_apps_r{ x1 - 114.0f, y, 114.0f, 24.0f };
    flyout_draw_chip(
        ctx,
        D2D1::RectF(all_apps_r.x, all_apps_r.y, all_apps_r.x + all_apps_r.width, all_apps_r.y + all_apps_r.height),
        7.0f,
        ctx.hovered_id == "start_all_apps",
        ctx.pressed_id == "start_all_apps"
    );
    flyout_draw_text(
        ctx,
        tr("Semua aplikasi", "All apps"),
        D2D1::RectF(all_apps_r.x + 8.0f, all_apps_r.y, all_apps_r.x + all_apps_r.width - 18.0f, all_apps_r.y + all_apps_r.height),
        11.0f,
        DWRITE_FONT_WEIGHT_MEDIUM,
        ctx.hovered_id == "start_all_apps" ? ctx.pal.text : ctx.pal.text_2
    );
    flyout_draw_chevron_right(ctx, all_apps_r.x + all_apps_r.width - 11.0f, all_apps_r.y + 12.0f, 10.0f, ctx.pal.text_2);
    out_controls.push_back({
        "start_all_apps",
        all_apps_r,
        false,
        false,
        [&state, open_search]() {
            state.show_power_menu = false;
            state.confirm_power.clear();
            open_search("apps", "");
        },
        nullptr,
        nullptr,
    });

    y += 32.0f;
    const int cols = 6;
    const float col_gap = 6.0f;
    const float cell_w = (w_inner - col_gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
    const float cell_h = 74.0f;
    const size_t max_pinned = std::min<size_t>(state.pinned_apps.size(), 18);

    if (max_pinned == 0) {
        flyout_draw_text(
            ctx,
            tr("Belum ada aplikasi disematkan.", "No pinned apps yet."),
            D2D1::RectF(x0, y + 20.0f, x1, y + 48.0f),
            12.0f,
            DWRITE_FONT_WEIGHT_REGULAR,
            ctx.pal.text_muted,
            DWRITE_TEXT_ALIGNMENT_CENTER
        );
        y += 90.0f;
    } else {
        for (size_t i = 0; i < max_pinned; ++i) {
            const auto& app = state.pinned_apps[i];
            int row = static_cast<int>(i / cols);
            int col = static_cast<int>(i % cols);
            float cx = x0 + static_cast<float>(col) * (cell_w + col_gap);
            float cy = y + static_cast<float>(row) * (cell_h + 4.0f);
            RectF cr{ cx, cy, cell_w, cell_h };
            std::string cid = "start_pin_" + std::to_string(i);
            bool hov = (ctx.hovered_id == cid);
            if (hov) {
                flyout_draw_row_bg(ctx, D2D1::RectF(cr.x, cr.y, cr.x + cr.width, cr.y + cr.height), 12.0f, false, true);
            }
            const float icon_sz = 34.0f;
            const float ix = cx + (cell_w - icon_sz) * 0.5f;
            const float iy = cy + 10.0f;
            const bool is_shell_uwp = (app.lnk_path.size() >= 17)
                && (_strnicmp(app.lnk_path.c_str(), "shell:AppsFolder\\", 17) == 0);
            const std::string icon_path = (is_shell_uwp || app.target_path.empty()) ? app.lnk_path : app.target_path;
            flyout_draw_real_app_icon(
                ctx,
                D2D1::RectF(ix, iy, ix + icon_sz, iy + icon_sz),
                app.id,
                app.icon_data_url,
                icon_path,
                0,
                app.name,
                9.0f
            );
            flyout_draw_text(
                ctx,
                app.name,
                D2D1::RectF(cx + 3.0f, iy + icon_sz + 5.0f, cx + cell_w - 3.0f, cy + cell_h - 4.0f),
                11.0f,
                DWRITE_FONT_WEIGHT_REGULAR,
                ctx.pal.text,
                DWRITE_TEXT_ALIGNMENT_CENTER
            );
            out_controls.push_back({
                cid,
                cr,
                false,
                false,
                [&state, emit_action, close_flyout, app]() {
                    state.show_power_menu = false;
                    state.ctx_menu.visible = false;
                    emit_action({ "start", "launch_app", app.id, !app.lnk_path.empty() ? app.lnk_path : app.target_path, 0.0, false, 0, 0 });
                    close_flyout();
                },
                [&state, cr, app]() {
                    state.show_power_menu = false;
                    state.confirm_power.clear();
                    state.ctx_menu.visible = true;
                    state.ctx_menu.anchor_x = cr.x + cr.width * 0.55f;
                    state.ctx_menu.anchor_y = cr.y + cr.height * 0.72f;
                    state.ctx_menu.kind = "app";
                    state.ctx_menu.id = app.id;
                    state.ctx_menu.title = app.name;
                    state.ctx_menu.launch_path = !app.lnk_path.empty() ? app.lnk_path : app.target_path;
                    state.ctx_menu.target_path = !app.target_path.empty() ? app.target_path : app.lnk_path;
                },
                nullptr,
            });
        }
        int rows_used = static_cast<int>((max_pinned + cols - 1) / cols);
        y += static_cast<float>(rows_used) * (cell_h + 4.0f) + 12.0f;
    }

    // 3. Recommended / Recent Files Section (2 columns x up to 3 rows = 6 items)
    const float footer_sep_y = ctx.height - 60.0f;
    if (y < footer_sep_y - 72.0f) {
        flyout_draw_text(ctx, tr("Direkomendasikan", "Recommended"), D2D1::RectF(x0 + 2.0f, y, x0 + 180.0f, y + 24.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);

        RectF more_r{ x1 - 78.0f, y, 78.0f, 24.0f };
        flyout_draw_chip(
            ctx,
            D2D1::RectF(more_r.x, more_r.y, more_r.x + more_r.width, more_r.y + more_r.height),
            7.0f,
            ctx.hovered_id == "start_more_recent",
            ctx.pressed_id == "start_more_recent"
        );
        flyout_draw_text(
            ctx,
            tr("Lainnya", "More"),
            D2D1::RectF(more_r.x + 10.0f, more_r.y, more_r.x + more_r.width - 18.0f, more_r.y + more_r.height),
            11.0f,
            DWRITE_FONT_WEIGHT_MEDIUM,
            ctx.hovered_id == "start_more_recent" ? ctx.pal.text : ctx.pal.text_2
        );
        flyout_draw_chevron_right(ctx, more_r.x + more_r.width - 11.0f, more_r.y + 12.0f, 10.0f, ctx.pal.text_2);
        out_controls.push_back({
            "start_more_recent",
            more_r,
            false,
            false,
            [&state, open_search]() {
                state.show_power_menu = false;
                open_search("docs", "");
            },
            nullptr,
            nullptr,
        });

        y += 30.0f;
        const float rec_gap = 10.0f;
        const float rec_w = (w_inner - rec_gap) * 0.5f;
        const float rec_h = 48.0f;
        const size_t max_rec = std::min<size_t>(state.recent_files.size(), 6);
        if (max_rec == 0) {
            flyout_draw_text(
                ctx,
                tr("Belum ada berkas terbaru.", "No recent files yet."),
                D2D1::RectF(x0, y + 12.0f, x1, y + 36.0f),
                11.5f,
                DWRITE_FONT_WEIGHT_REGULAR,
                ctx.pal.text_muted,
                DWRITE_TEXT_ALIGNMENT_CENTER
            );
        } else {
            for (size_t i = 0; i < max_rec; ++i) {
                const auto& file = state.recent_files[i];
                int row = static_cast<int>(i / 2);
                int col = static_cast<int>(i % 2);
                float rx = x0 + static_cast<float>(col) * (rec_w + rec_gap);
                float ry = y + static_cast<float>(row) * (rec_h + 6.0f);
                if (ry + rec_h > footer_sep_y - 6.0f) break;
                RectF rr{ rx, ry, rec_w, rec_h };
                std::string cid = "start_rec_" + std::to_string(i);
                bool hov = (ctx.hovered_id == cid);
                if (hov) {
                    flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 10.0f, false, true);
                }
                D2D1_RECT_F chip_r = D2D1::RectF(rx + 8.0f, ry + 8.0f, rx + 40.0f, ry + 40.0f);
                flyout_draw_chip(ctx, chip_r, 8.0f, false, false);
                flyout_draw_file_icon(ctx, rx + 24.0f, ry + 24.0f, 16.0f, file.kind, recent_kind_color(ctx.pal, file.kind));

                flyout_draw_text(ctx, file.name, D2D1::RectF(rx + 48.0f, ry + 7.0f, rx + rec_w - 8.0f, ry + 24.0f), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
                std::string sub = file.relative_time;
                if (!file.folder.empty()) {
                    if (!sub.empty()) sub += " · ";
                    sub += file.folder;
                }
                flyout_draw_text(ctx, sub, D2D1::RectF(rx + 48.0f, ry + 24.0f, rx + rec_w - 8.0f, ry + 40.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);

                out_controls.push_back({
                    cid,
                    rr,
                    false,
                    false,
                    [&state, emit_action, close_flyout, file]() {
                        state.show_power_menu = false;
                        state.ctx_menu.visible = false;
                        emit_action({ "start", "open_file", file.name, file.path, 0.0, false, 0, 0 });
                        close_flyout();
                    },
                    [&state, rr, file]() {
                        state.show_power_menu = false;
                        state.confirm_power.clear();
                        state.ctx_menu.visible = true;
                        state.ctx_menu.anchor_x = rr.x + rr.width * 0.55f;
                        state.ctx_menu.anchor_y = rr.y + rr.height * 0.72f;
                        state.ctx_menu.kind = "file";
                        state.ctx_menu.id = file.name;
                        state.ctx_menu.title = file.name;
                        state.ctx_menu.launch_path = file.path;
                        state.ctx_menu.target_path = file.path;
                    },
                    nullptr,
                });
            }
        }
    }

    // 4. Footer: User Profile + Power Button
    flyout_draw_separator(ctx, x0, x1, footer_sep_y);
    const float fy = footer_sep_y + 10.0f;

    RectF user_r{ x0, fy, 230.0f, 40.0f };
    if (ctx.hovered_id == "start_user") {
        flyout_draw_row_bg(ctx, D2D1::RectF(user_r.x, user_r.y, user_r.x + user_r.width, user_r.y + user_r.height), 10.0f, false, true);
    }
    D2D1_RECT_F av_r = D2D1::RectF(user_r.x + 6.0f, user_r.y + 6.0f, user_r.x + 34.0f, user_r.y + 34.0f);
    flyout_draw_chip(ctx, av_r, 14.0f, false, false);
    flyout_draw_user_icon(ctx, av_r.left + 14.0f, av_r.top + 14.0f, 15.0f, ctx.pal.text);
    flyout_draw_text(ctx, state.username.empty() ? tr("Pengguna Windows", "Windows User") : state.username, D2D1::RectF(user_r.x + 44.0f, user_r.y + 4.0f, user_r.x + user_r.width - 8.0f, user_r.y + 21.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    flyout_draw_text(ctx, tr("Akun Windows", "Windows Account"), D2D1::RectF(user_r.x + 44.0f, user_r.y + 21.0f, user_r.x + user_r.width - 8.0f, user_r.y + 36.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
    out_controls.push_back({
        "start_user",
        user_r,
        false,
        false,
        [&state, emit_action, close_flyout]() {
            state.show_power_menu = false;
            emit_action({ "start", "open_account", "", "ms-settings:yourinfo", 0.0, false, 0, 0 });
            close_flyout();
        },
        nullptr,
        nullptr,
    });

    RectF pwr_r{ x1 - 36.0f, fy + 3.0f, 36.0f, 34.0f };
    flyout_draw_chip(
        ctx,
        D2D1::RectF(pwr_r.x, pwr_r.y, pwr_r.x + pwr_r.width, pwr_r.y + pwr_r.height),
        9.0f,
        ctx.hovered_id == "start_power_btn" || state.show_power_menu,
        ctx.pressed_id == "start_power_btn"
    );
    flyout_draw_power_icon(ctx, pwr_r.x + 18.0f, pwr_r.y + 17.0f, 16.0f, state.show_power_menu ? ctx.pal.accent : ctx.pal.text);
    out_controls.push_back({
        "start_power_btn",
        pwr_r,
        false,
        false,
        [&state]() {
            state.show_power_menu = !state.show_power_menu;
            if (!state.show_power_menu) state.confirm_power.clear();
        },
        nullptr,
        nullptr,
    });

    // 5. Floating Power Popover Menu (drawn on top, hit controls inserted at front!)
    if (state.show_power_menu) {
        const float mw = 196.0f;
        const float item_h = 34.0f;
        const float mh = 12.0f + item_h * 4.0f;
        const float mx = x1 - mw;
        const float my = footer_sep_y - mh - 8.0f;
        const D2D1_RECT_F mr = D2D1::RectF(mx, my, mx + mw, my + mh);

        D2D1_COLOR_F pop_bg = ctx.pal.is_light
            ? D2D1::ColorF(0.97f, 0.97f, 0.99f, 0.96f)
            : D2D1::ColorF(0.11f, 0.12f, 0.15f, 0.96f);
        winrt::com_ptr<ID2D1SolidColorBrush> br_bg, br_bd;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(pop_bg, br_bg.put())) && br_bg) {
            ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(mr, 14.0f, 14.0f), br_bg.get());
        }
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.card_border, br_bd.put())) && br_bd) {
            ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(mr, 14.0f, 14.0f), br_bd.get(), 1.0f);
        }

        struct PowerEntry {
            const char* id;
            const char* label;
            const char* confirm_label;
            bool danger;
        };
        const PowerEntry entries[4] = {
            { "lock", tr("Kunci", "Lock"), tr("Kunci", "Lock"), false },
            { "sleep", tr("Tidur", "Sleep"), tr("Tidur", "Sleep"), false },
            { "restart", tr("Mulai ulang", "Restart"), tr("Klik lagi: Mulai ulang", "Click again: Restart"), false },
            { "shutdown", tr("Matikan", "Shut down"), tr("Klik lagi: Matikan", "Click again: Shut down"), true },
        };

        std::vector<FlyoutHitControl> pop_ctrls;
        for (int i = 0; i < 4; ++i) {
            const auto& e = entries[i];
            float iy = my + 6.0f + static_cast<float>(i) * item_h;
            RectF ir{ mx + 6.0f, iy, mw - 12.0f, item_h };
            std::string cid = std::string("start_pwr_") + e.id;
            bool hov = (ctx.hovered_id == cid);
            bool confirming = (state.confirm_power == e.id);

            if (confirming) {
                winrt::com_ptr<ID2D1SolidColorBrush> cbg;
                D2D1_COLOR_F cc = e.danger ? ctx.pal.danger_bg : flyout_rgb(0xF59E0B, 0.22f);
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(cc, cbg.put())) && cbg) {
                    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(ir.x, ir.y, ir.x + ir.width, ir.y + ir.height), 9.0f, 9.0f), cbg.get());
                }
            } else if (hov) {
                flyout_draw_row_bg(ctx, D2D1::RectF(ir.x, ir.y, ir.x + ir.width, ir.y + ir.height), 9.0f, false, true);
            }

            D2D1_COLOR_F col = e.danger ? ctx.pal.danger_text : (confirming ? flyout_rgb(0xF59E0B, 0.98f) : ctx.pal.text);
            float icx = ir.x + 18.0f;
            float icy = ir.y + item_h * 0.5f;
            if (i == 0) flyout_draw_lock_icon(ctx, icx, icy, 14.0f, col);
            else if (i == 1) flyout_draw_moon_icon(ctx, icx, icy, 14.0f, col);
            else if (i == 2) flyout_draw_rotate_ccw_icon(ctx, icx, icy, 14.0f, col);
            else flyout_draw_power_icon(ctx, icx, icy, 14.0f, col);

            flyout_draw_text(
                ctx,
                confirming ? e.confirm_label : e.label,
                D2D1::RectF(ir.x + 36.0f, ir.y, ir.x + ir.width - 8.0f, ir.y + item_h),
                11.5f,
                confirming ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM,
                col
            );

            std::string act_id = e.id;
            pop_ctrls.push_back({
                cid,
                ir,
                false,
                false,
                [&state, emit_action, close_flyout, act_id]() {
                    if ((act_id == "restart" || act_id == "shutdown") && state.confirm_power != act_id) {
                        state.confirm_power = act_id;
                        return;
                    }
                    state.show_power_menu = false;
                    state.confirm_power.clear();
                    emit_action({ "start", "power_action", act_id, "", 0.0, false, 0, 0 });
                    close_flyout();
                },
                nullptr,
                nullptr,
            });
        }
        // Prepend popover controls so they intercept clicks before underlying grid cells
        out_controls.insert(out_controls.begin(), pop_ctrls.begin(), pop_ctrls.end());
    }

    draw_flyout_item_context_menu(ctx, state.ctx_menu, "start", out_controls, emit_action, close_flyout);

    return 0.0f;
}

void draw_flyout_item_context_menu(
    FlyoutDrawCtx& ctx,
    FlyoutItemContextMenu& menu,
    const std::string& action_target,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    if (!menu.visible || !ctx.dc) return;

    auto copy_utf8_to_clipboard = [](const std::string& text) {
        if (text.empty()) return;
        int wlen = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
        if (wlen <= 1) return;
        if (!OpenClipboard(nullptr)) return;
        EmptyClipboard();
        HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, static_cast<size_t>(wlen) * sizeof(wchar_t));
        if (hmem) {
            auto* dst = static_cast<wchar_t*>(GlobalLock(hmem));
            if (dst) {
                MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, dst, wlen);
                GlobalUnlock(hmem);
                SetClipboardData(CF_UNICODETEXT, hmem);
            } else {
                GlobalFree(hmem);
            }
        }
        CloseClipboard();
    };

    struct CtxRow {
        std::string id;
        const char* label;
        int icon_kind; // 0=open, 1=admin, 2=folder, 3=copy, 4=uninstall
        bool danger;
        bool sep_before;
    };

    std::vector<CtxRow> rows;
    if (menu.kind == "app") {
        rows = {
            { "ctx_open", tr("Buka", "Open"), 0, false, false },
            { "ctx_admin", tr("Jalankan sebagai administrator", "Run as administrator"), 1, false, false },
            { "ctx_loc", tr("Buka lokasi file", "Open file location"), 2, false, false },
            { "ctx_copy", tr("Salin jalur", "Copy path"), 3, false, true },
            { "ctx_uninst", tr("Hapus instalasi", "Uninstall"), 4, true, false },
        };
    } else {
        rows = {
            { "ctx_open", tr("Buka", "Open"), 0, false, false },
            { "ctx_loc", tr("Buka lokasi file", "Open file location"), 2, false, false },
            { "ctx_copy", tr("Salin jalur", "Copy path"), 3, false, true },
        };
    }

    const float menu_w = 232.0f;
    const float row_h = 34.0f;
    const float sep_h = 9.0f;
    float menu_h = 12.0f;
    for (const auto& r : rows) {
        if (r.sep_before) menu_h += sep_h;
        menu_h += row_h;
    }

    const float mx = std::clamp(menu.anchor_x, 10.0f, std::max(10.0f, ctx.width - menu_w - 10.0f));
    const float my = std::clamp(menu.anchor_y, 10.0f, std::max(10.0f, ctx.height - menu_h - 10.0f));
    const D2D1_RECT_F card = D2D1::RectF(mx, my, mx + menu_w, my + menu_h);

    // Elevation shadow
    winrt::com_ptr<ID2D1SolidColorBrush> sh_br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f, ctx.pal.is_light ? 0.16f : 0.44f), sh_br.put())) && sh_br) {
        ctx.dc->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(card.left + 2.0f, card.top + 6.0f, card.right + 2.0f, card.bottom + 8.0f), 13.0f, 13.0f),
            sh_br.get()
        );
    }

    // Crisp opaque-frosted menu surface so text is always readable over icons underneath
    D2D1_COLOR_F bg_col = ctx.pal.is_light ? D2D1::ColorF(0.97f, 0.97f, 0.99f, 0.97f) : D2D1::ColorF(0.11f, 0.12f, 0.15f, 0.97f);
    winrt::com_ptr<ID2D1SolidColorBrush> bg_br, bd_br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(bg_col, bg_br.put())) && bg_br) {
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(card, 12.0f, 12.0f), bg_br.get());
    }
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.card_border, bd_br.put())) && bd_br) {
        ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(card, 12.0f, 12.0f), bd_br.get(), 1.0f);
    }

    std::vector<FlyoutHitControl> menu_ctrls;
    float ry = my + 6.0f;
    for (const auto& r : rows) {
        if (r.sep_before) {
            flyout_draw_separator(ctx, mx + 10.0f, mx + menu_w - 10.0f, ry + sep_h * 0.5f);
            ry += sep_h;
        }
        RectF rr{ mx + 6.0f, ry, menu_w - 12.0f, row_h };
        bool hov = (ctx.hovered_id == r.id);
        if (hov) {
            if (r.danger) {
                winrt::com_ptr<ID2D1SolidColorBrush> dbr;
                if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(flyout_rgb(0xEF4444, 0.18f), dbr.put())) && dbr) {
                    ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 8.0f, 8.0f), dbr.get());
                }
            } else {
                flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 8.0f, false, true);
            }
        }

        D2D1_COLOR_F col = r.danger ? ctx.pal.danger_text : ctx.pal.text;
        float icx = rr.x + 16.0f;
        float icy = rr.y + row_h * 0.5f;
        if (r.icon_kind == 0) flyout_draw_external_link_icon(ctx, icx, icy, 13.0f, col);
        else if (r.icon_kind == 1) flyout_draw_shield_icon(ctx, icx, icy, 15.0f, col);
        else if (r.icon_kind == 2) flyout_draw_file_icon(ctx, icx, icy, 14.0f, "folder", col);
        else if (r.icon_kind == 3) flyout_draw_copy_icon(ctx, icx, icy, 13.5f, col);
        else flyout_draw_trash_icon(ctx, icx, icy, 14.0f, col);

        flyout_draw_text(
            ctx,
            r.label,
            D2D1::RectF(rr.x + 34.0f, rr.y, rr.x + rr.width - 8.0f, rr.y + row_h),
            12.0f,
            DWRITE_FONT_WEIGHT_MEDIUM,
            col
        );

        std::string row_id = r.id;
        std::string kind = menu.kind;
        std::string item_id = menu.id;
        std::string launch_p = menu.launch_path;
        std::string target_p = menu.target_path;
        menu_ctrls.push_back({
            row_id,
            rr,
            false,
            false,
            [&menu, emit_action, close_flyout, copy_utf8_to_clipboard, action_target, row_id, kind, item_id, launch_p, target_p]() {
                menu.visible = false;
                if (row_id == "ctx_open") {
                    emit_action({ action_target, kind == "app" ? "launch_app" : "open_file", item_id, launch_p, 0.0, false, 0, 0 });
                    close_flyout();
                } else if (row_id == "ctx_admin") {
                    emit_action({ action_target, "run_as_admin", item_id, !target_p.empty() ? target_p : launch_p, 0.0, false, 0, 0 });
                    close_flyout();
                } else if (row_id == "ctx_loc") {
                    emit_action({ action_target, "open_file_location", item_id, !target_p.empty() ? target_p : launch_p, 0.0, false, 0, 0 });
                    close_flyout();
                } else if (row_id == "ctx_copy") {
                    copy_utf8_to_clipboard(!target_p.empty() ? target_p : launch_p);
                } else if (row_id == "ctx_uninst") {
                    emit_action({ action_target, "uninstall_app", item_id, "", 0.0, false, 0, 0 });
                    close_flyout();
                }
            },
            nullptr,
            nullptr,
        });
        ry += row_h;
    }

    // Full-flyout dismiss backdrop placed right after menu items so clicking outside closes only the menu
    menu_ctrls.push_back({
        "ctx_dismiss_bg",
        RectF{ 0.0f, 0.0f, ctx.width, ctx.height },
        false,
        false,
        [&menu]() { menu.visible = false; },
        [&menu]() { menu.visible = false; },
        nullptr,
    });
    out_controls.insert(out_controls.begin(), menu_ctrls.begin(), menu_ctrls.end());
}

} // namespace gili
