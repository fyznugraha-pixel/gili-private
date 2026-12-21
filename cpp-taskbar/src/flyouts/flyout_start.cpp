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

std::string resolve_user_folder(const char* subfolder) {
    wchar_t wbuf[MAX_PATH]{};
    DWORD n = GetEnvironmentVariableW(L"USERPROFILE", wbuf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return "explorer.exe";
    int u8_len = WideCharToMultiByte(CP_UTF8, 0, wbuf, static_cast<int>(n), nullptr, 0, nullptr, nullptr);
    if (u8_len <= 0) return "explorer.exe";
    std::string path(static_cast<size_t>(u8_len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wbuf, static_cast<int>(n), path.data(), u8_len, nullptr, nullptr);
    if (subfolder && *subfolder) {
        path += "\\";
        path += subfolder;
    }
    return path;
}

void draw_start_search_pill(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    const D2D1_RECT_F& r,
    const std::string& placeholder,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const std::string&, const std::string&)>& open_search
) {
    flyout_draw_text_input(
        ctx,
        r,
        "",
        placeholder,
        false,
        false,
        ctx.hovered_id == "start_search_pill",
        false,
        false
    );
    out_controls.push_back({
        "start_search_pill",
        RectF{ r.left, r.top, r.right - r.left, r.bottom - r.top },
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
}

void draw_start_all_apps_chip(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    const RectF& r,
    const std::string& label,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const std::string&, const std::string&)>& open_search
) {
    flyout_draw_chip(
        ctx,
        D2D1::RectF(r.x, r.y, r.x + r.width, r.y + r.height),
        7.0f,
        ctx.hovered_id == "start_all_apps",
        ctx.pressed_id == "start_all_apps"
    );
    flyout_draw_text(
        ctx,
        label,
        D2D1::RectF(r.x + 8.0f, r.y, r.x + r.width - 18.0f, r.y + r.height),
        11.0f,
        DWRITE_FONT_WEIGHT_MEDIUM,
        ctx.hovered_id == "start_all_apps" ? ctx.pal.text : ctx.pal.text_2
    );
    flyout_draw_chevron_right(ctx, r.x + r.width - 11.0f, r.y + r.height * 0.5f, 10.0f, ctx.pal.text_2);
    out_controls.push_back({
        "start_all_apps",
        r,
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
}

void draw_start_app_tile(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    const StartAppItem& app,
    size_t idx,
    const RectF& cr,
    float icon_sz,
    float icon_top_pad,
    float font_sz,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    std::string cid = "start_pin_" + std::to_string(idx);
    if (ctx.hovered_id == cid) {
        flyout_draw_row_bg(ctx, D2D1::RectF(cr.x, cr.y, cr.x + cr.width, cr.y + cr.height), 12.0f, false, true);
    }
    const float ix = cr.x + (cr.width - icon_sz) * 0.5f;
    const float iy = cr.y + icon_top_pad;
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
        icon_sz >= 36.0f ? 10.0f : 9.0f
    );
    flyout_draw_text(
        ctx,
        app.name,
        D2D1::RectF(cr.x + 3.0f, iy + icon_sz + 5.0f, cr.x + cr.width - 3.0f, cr.y + cr.height - 4.0f),
        font_sz,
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

void draw_start_recent_row(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    const RecentFileData& file,
    size_t idx,
    const RectF& rr,
    bool compact_row,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    std::string cid = "start_rec_" + std::to_string(idx);
    if (ctx.hovered_id == cid) {
        flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), compact_row ? 9.0f : 10.0f, false, true);
    }
    const float chip_sz = compact_row ? 26.0f : 32.0f;
    const float chip_pad = (rr.height - chip_sz) * 0.5f;
    D2D1_RECT_F chip_r = D2D1::RectF(rr.x + 6.0f, rr.y + chip_pad, rr.x + 6.0f + chip_sz, rr.y + chip_pad + chip_sz);
    flyout_draw_chip(ctx, chip_r, compact_row ? 7.0f : 8.0f, false, false);
    flyout_draw_file_icon(ctx, (chip_r.left + chip_r.right) * 0.5f, (chip_r.top + chip_r.bottom) * 0.5f, compact_row ? 13.0f : 16.0f, file.kind, recent_kind_color(ctx.pal, file.kind));

    const float tx = chip_r.right + 8.0f;
    flyout_draw_text(
        ctx,
        file.name,
        D2D1::RectF(tx, rr.y + (compact_row ? 4.0f : 7.0f), rr.x + rr.width - 6.0f, rr.y + (compact_row ? 19.0f : 24.0f)),
        compact_row ? 11.0f : 11.5f,
        DWRITE_FONT_WEIGHT_MEDIUM,
        ctx.pal.text
    );
    std::string sub = file.relative_time;
    if (!compact_row && !file.folder.empty()) {
        if (!sub.empty()) sub += " · ";
        sub += file.folder;
    }
    flyout_draw_text(
        ctx,
        sub,
        D2D1::RectF(tx, rr.y + (compact_row ? 19.0f : 24.0f), rr.x + rr.width - 6.0f, rr.y + rr.height - 4.0f),
        compact_row ? 9.5f : 10.0f,
        DWRITE_FONT_WEIGHT_REGULAR,
        ctx.pal.text_muted
    );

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

void draw_start_power_popover(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    float anchor_right_x,
    float anchor_bottom_y,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    if (!state.show_power_menu) return;

    const float mw = 196.0f;
    const float item_h = 34.0f;
    const float mh = 12.0f + item_h * 4.0f;
    const float mx = std::clamp(anchor_right_x - mw, 12.0f, std::max(12.0f, ctx.width - mw - 12.0f));
    const float my = std::clamp(anchor_bottom_y - mh - 8.0f, 12.0f, std::max(12.0f, ctx.height - mh - 12.0f));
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
    // Block clicks on popover outer padding from passing through to apps underneath, and dismiss on outside click
    pop_ctrls.push_back({
        "start_pwr_card_blocker",
        RectF{ mx, my, mw, mh },
        false,
        false,
        []() {},
        nullptr,
        nullptr,
    });
    pop_ctrls.push_back({
        "start_pwr_backdrop",
        RectF{ 0.0f, 0.0f, ctx.width, ctx.height },
        false,
        false,
        [&state]() {
            state.show_power_menu = false;
            state.confirm_power.clear();
        },
        nullptr,
        nullptr,
    });
    out_controls.insert(out_controls.begin(), pop_ctrls.begin(), pop_ctrls.end());
}

void draw_start_user_and_power_footer(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    float x0,
    float x1,
    float footer_sep_y,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    flyout_draw_separator(ctx, x0, x1, footer_sep_y);
    const float fy = footer_sep_y + 10.0f;
    const float user_w = std::min(230.0f, std::max(140.0f, (x1 - x0) - 52.0f));

    RectF user_r{ x0, fy, user_w, 40.0f };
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
}

void draw_start_classic(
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

    draw_start_search_pill(
        ctx, state, D2D1::RectF(x0, 16.0f, x1, 52.0f),
        tr("Cari aplikasi, file, atau pengaturan Windows...", "Search apps, files, or Windows settings..."),
        out_controls, open_search
    );

    float y = 66.0f;
    flyout_draw_text(ctx, tr("Disematkan", "Pinned"), D2D1::RectF(x0 + 2.0f, y, x0 + 160.0f, y + 24.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    draw_start_all_apps_chip(ctx, state, RectF{ x1 - 114.0f, y, 114.0f, 24.0f }, tr("Semua aplikasi", "All apps"), out_controls, open_search);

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
            int row = static_cast<int>(i / cols);
            int col = static_cast<int>(i % cols);
            RectF cr{ x0 + static_cast<float>(col) * (cell_w + col_gap), y + static_cast<float>(row) * (cell_h + 4.0f), cell_w, cell_h };
            draw_start_app_tile(ctx, state, state.pinned_apps[i], i, cr, 34.0f, 10.0f, 11.0f, out_controls, emit_action, close_flyout);
        }
        int rows_used = static_cast<int>((max_pinned + cols - 1) / cols);
        y += static_cast<float>(rows_used) * (cell_h + 4.0f) + 12.0f;
    }

    const float footer_sep_y = ctx.height - 60.0f;
    if (y < footer_sep_y - 72.0f) {
        flyout_draw_text(ctx, tr("Direkomendasikan", "Recommended"), D2D1::RectF(x0 + 2.0f, y, x0 + 180.0f, y + 24.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
        RectF more_r{ x1 - 78.0f, y, 78.0f, 24.0f };
        flyout_draw_chip(ctx, D2D1::RectF(more_r.x, more_r.y, more_r.x + more_r.width, more_r.y + more_r.height), 7.0f, ctx.hovered_id == "start_more_recent", ctx.pressed_id == "start_more_recent");
        flyout_draw_text(ctx, tr("Lainnya", "More"), D2D1::RectF(more_r.x + 10.0f, more_r.y, more_r.x + more_r.width - 18.0f, more_r.y + more_r.height), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.hovered_id == "start_more_recent" ? ctx.pal.text : ctx.pal.text_2);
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
            flyout_draw_text(ctx, tr("Belum ada berkas terbaru.", "No recent files yet."), D2D1::RectF(x0, y + 12.0f, x1, y + 36.0f), 11.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        } else {
            for (size_t i = 0; i < max_rec; ++i) {
                int row = static_cast<int>(i / 2);
                int col = static_cast<int>(i % 2);
                float ry = y + static_cast<float>(row) * (rec_h + 6.0f);
                if (ry + rec_h > footer_sep_y - 6.0f) break;
                RectF rr{ x0 + static_cast<float>(col) * (rec_w + rec_gap), ry, rec_w, rec_h };
                draw_start_recent_row(ctx, state, state.recent_files[i], i, rr, false, out_controls, emit_action, close_flyout);
            }
        }
    }

    draw_start_user_and_power_footer(ctx, state, x0, x1, footer_sep_y, out_controls, emit_action, close_flyout);
    draw_start_power_popover(ctx, state, x1, footer_sep_y, out_controls, emit_action, close_flyout);
}

void draw_start_launchpad(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void(const std::string&, const std::string&)>& open_search,
    const std::function<void()>& close_flyout
) {
    const float pad = 20.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;

    // Centered search capsule
    const float sw = std::min(360.0f, w_inner);
    const float sx = (ctx.width - sw) * 0.5f;
    draw_start_search_pill(
        ctx, state, D2D1::RectF(sx, 16.0f, sx + sw, 50.0f),
        tr("Cari aplikasi...", "Search apps..."),
        out_controls, open_search
    );

    float y = 66.0f;
    flyout_draw_text(ctx, tr("Aplikasi", "Applications"), D2D1::RectF(x0 + 2.0f, y, x0 + 180.0f, y + 24.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    draw_start_all_apps_chip(ctx, state, RectF{ x1 - 114.0f, y, 114.0f, 24.0f }, tr("Semua aplikasi", "All apps"), out_controls, open_search);

    y += 32.0f;
    const float footer_sep_y = ctx.height - 60.0f;
    const int cols = 6;
    const float col_gap = 8.0f;
    const float cell_w = (w_inner - col_gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
    const float cell_h = 84.0f;
    const size_t max_apps = std::min<size_t>(state.pinned_apps.size(), 24);

    if (max_apps == 0) {
        flyout_draw_text(
            ctx,
            tr("Belum ada aplikasi ditemukan.", "No apps found yet."),
            D2D1::RectF(x0, y + 60.0f, x1, y + 90.0f),
            12.0f,
            DWRITE_FONT_WEIGHT_REGULAR,
            ctx.pal.text_muted,
            DWRITE_TEXT_ALIGNMENT_CENTER
        );
    } else {
        for (size_t i = 0; i < max_apps; ++i) {
            int row = static_cast<int>(i / cols);
            int col = static_cast<int>(i % cols);
            float cy = y + static_cast<float>(row) * (cell_h + 6.0f);
            if (cy + cell_h > footer_sep_y - 8.0f) break;
            RectF cr{ x0 + static_cast<float>(col) * (cell_w + col_gap), cy, cell_w, cell_h };
            draw_start_app_tile(ctx, state, state.pinned_apps[i], i, cr, 40.0f, 10.0f, 11.0f, out_controls, emit_action, close_flyout);
        }
    }

    draw_start_user_and_power_footer(ctx, state, x0, x1, footer_sep_y, out_controls, emit_action, close_flyout);
    draw_start_power_popover(ctx, state, x1, footer_sep_y, out_controls, emit_action, close_flyout);
}

void draw_start_dual_pane(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void(const std::string&, const std::string&)>& open_search,
    const std::function<void()>& close_flyout
) {
    const float pad = 16.0f;
    const float rail_w = 208.0f;
    const D2D1_RECT_F rail_r = D2D1::RectF(pad, pad, pad + rail_w, ctx.height - pad);
    flyout_draw_card(ctx, rail_r, 14.0f);

    // Left Rail: User Profile
    const float rx0 = rail_r.left + 10.0f;
    const float rx1 = rail_r.right - 10.0f;
    const float rw = rx1 - rx0;
    RectF user_r{ rx0, rail_r.top + 10.0f, rw, 42.0f };
    if (ctx.hovered_id == "start_user") {
        flyout_draw_row_bg(ctx, D2D1::RectF(user_r.x, user_r.y, user_r.x + user_r.width, user_r.y + user_r.height), 10.0f, false, true);
    }
    D2D1_RECT_F av_r = D2D1::RectF(user_r.x + 5.0f, user_r.y + 7.0f, user_r.x + 33.0f, user_r.y + 35.0f);
    flyout_draw_chip(ctx, av_r, 14.0f, false, false);
    flyout_draw_user_icon(ctx, av_r.left + 14.0f, av_r.top + 14.0f, 15.0f, ctx.pal.text);
    flyout_draw_text(ctx, state.username.empty() ? tr("Pengguna Windows", "Windows User") : state.username, D2D1::RectF(user_r.x + 41.0f, user_r.y + 5.0f, user_r.x + user_r.width - 4.0f, user_r.y + 22.0f), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    flyout_draw_text(ctx, tr("Akun Windows", "Windows Account"), D2D1::RectF(user_r.x + 41.0f, user_r.y + 22.0f, user_r.x + user_r.width - 4.0f, user_r.y + 37.0f), 9.8f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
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

    float ly = user_r.y + user_r.height + 8.0f;
    flyout_draw_separator(ctx, rx0, rx1, ly);
    ly += 10.0f;

    // Quick Places
    flyout_draw_text(ctx, tr("Pintasan", "Places"), D2D1::RectF(rx0 + 4.0f, ly, rx1, ly + 18.0f), 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text_muted);
    ly += 22.0f;

    struct PlaceEntry {
        const char* id;
        const char* label;
        std::string target;
        int icon_kind; // 0=folder, 1=settings
    };
    const PlaceEntry places[4] = {
        { "start_place_explorer", "File Explorer", "explorer.exe", 0 },
        { "start_place_docs", tr("Dokumen", "Documents"), resolve_user_folder("Documents"), 0 },
        { "start_place_downloads", tr("Unduhan", "Downloads"), resolve_user_folder("Downloads"), 0 },
        { "start_place_settings", tr("Pengaturan", "Settings"), "ms-settings:", 1 },
    };
    for (int i = 0; i < 4; ++i) {
        RectF pr{ rx0, ly, rw, 32.0f };
        bool hov = (ctx.hovered_id == places[i].id);
        if (hov) {
            flyout_draw_row_bg(ctx, D2D1::RectF(pr.x, pr.y, pr.x + pr.width, pr.y + pr.height), 9.0f, false, true);
        }
        if (places[i].icon_kind == 1) {
            flyout_draw_settings_icon(ctx, pr.x + 16.0f, pr.y + 16.0f, 14.0f, hov ? ctx.pal.text : ctx.pal.text_2);
        } else {
            flyout_draw_file_icon(ctx, pr.x + 16.0f, pr.y + 16.0f, 14.0f, "folder", hov ? ctx.pal.accent : flyout_rgb(0xF59E0B, 0.92f));
        }
        flyout_draw_text(ctx, places[i].label, D2D1::RectF(pr.x + 34.0f, pr.y, pr.x + pr.width - 6.0f, pr.y + pr.height), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, hov ? ctx.pal.text : ctx.pal.text_2);
        std::string tgt = places[i].target;
        out_controls.push_back({
            places[i].id,
            pr,
            false,
            false,
            [&state, emit_action, close_flyout, tgt]() {
                state.show_power_menu = false;
                emit_action({ "start", "open_file", "", tgt, 0.0, false, 0, 0 });
                close_flyout();
            },
            nullptr,
            nullptr,
        });
        ly += 34.0f;
    }

    // Recent files in rail
    const float rail_footer_y = rail_r.bottom - 48.0f;
    if (ly + 64.0f < rail_footer_y) {
        ly += 6.0f;
        flyout_draw_separator(ctx, rx0, rx1, ly);
        ly += 10.0f;
        flyout_draw_text(ctx, tr("Terbaru", "Recent"), D2D1::RectF(rx0 + 4.0f, ly, rx1, ly + 18.0f), 10.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text_muted);
        ly += 22.0f;
        const size_t max_rec = std::min<size_t>(state.recent_files.size(), 3);
        for (size_t i = 0; i < max_rec; ++i) {
            if (ly + 38.0f > rail_footer_y - 6.0f) break;
            RectF rr{ rx0, ly, rw, 38.0f };
            draw_start_recent_row(ctx, state, state.recent_files[i], i, rr, true, out_controls, emit_action, close_flyout);
            ly += 40.0f;
        }
    }

    // Left Rail bottom actions: Lock + Power
    flyout_draw_separator(ctx, rx0, rx1, rail_footer_y);
    const float by = rail_footer_y + 8.0f;
    RectF lock_r{ rx0, by, (rw - 8.0f) * 0.5f, 32.0f };
    flyout_draw_chip(ctx, D2D1::RectF(lock_r.x, lock_r.y, lock_r.x + lock_r.width, lock_r.y + lock_r.height), 9.0f, ctx.hovered_id == "start_quick_lock", ctx.pressed_id == "start_quick_lock");
    flyout_draw_lock_icon(ctx, lock_r.x + 16.0f, lock_r.y + 16.0f, 13.0f, ctx.pal.text);
    flyout_draw_text(ctx, tr("Kunci", "Lock"), D2D1::RectF(lock_r.x + 28.0f, lock_r.y, lock_r.x + lock_r.width - 4.0f, lock_r.y + lock_r.height), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
    out_controls.push_back({
        "start_quick_lock",
        lock_r,
        false,
        false,
        [&state, emit_action, close_flyout]() {
            state.show_power_menu = false;
            emit_action({ "start", "power_action", "lock", "", 0.0, false, 0, 0 });
            close_flyout();
        },
        nullptr,
        nullptr,
    });

    RectF pwr_r{ lock_r.x + lock_r.width + 8.0f, by, (rw - 8.0f) * 0.5f, 32.0f };
    flyout_draw_chip(ctx, D2D1::RectF(pwr_r.x, pwr_r.y, pwr_r.x + pwr_r.width, pwr_r.y + pwr_r.height), 9.0f, ctx.hovered_id == "start_power_btn" || state.show_power_menu, ctx.pressed_id == "start_power_btn");
    flyout_draw_power_icon(ctx, pwr_r.x + 16.0f, pwr_r.y + 16.0f, 14.0f, state.show_power_menu ? ctx.pal.accent : ctx.pal.text);
    flyout_draw_text(ctx, tr("Daya", "Power"), D2D1::RectF(pwr_r.x + 28.0f, pwr_r.y, pwr_r.x + pwr_r.width - 4.0f, pwr_r.y + pwr_r.height), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, state.show_power_menu ? ctx.pal.accent : ctx.pal.text);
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

    // Right Pane: Search + 4x4 Pinned Apps
    const float px0 = rail_r.right + 16.0f;
    const float px1 = ctx.width - pad;
    const float pw = px1 - px0;
    draw_start_search_pill(
        ctx, state, D2D1::RectF(px0, pad, px1, pad + 36.0f),
        tr("Cari aplikasi atau file...", "Search apps or files..."),
        out_controls, open_search
    );

    float py = pad + 50.0f;
    flyout_draw_text(ctx, tr("Disematkan", "Pinned"), D2D1::RectF(px0 + 2.0f, py, px0 + 160.0f, py + 24.0f), 12.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    draw_start_all_apps_chip(ctx, state, RectF{ px1 - 114.0f, py, 114.0f, 24.0f }, tr("Semua aplikasi", "All apps"), out_controls, open_search);

    py += 32.0f;
    const int cols = 4;
    const float col_gap = 8.0f;
    const float cell_w = (pw - col_gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
    const float cell_h = 84.0f;
    const size_t max_apps = std::min<size_t>(state.pinned_apps.size(), 16);

    if (max_apps == 0) {
        flyout_draw_text(ctx, tr("Belum ada aplikasi disematkan.", "No pinned apps yet."), D2D1::RectF(px0, py + 60.0f, px1, py + 88.0f), 12.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else {
        for (size_t i = 0; i < max_apps; ++i) {
            int row = static_cast<int>(i / cols);
            int col = static_cast<int>(i % cols);
            float cy = py + static_cast<float>(row) * (cell_h + 8.0f);
            if (cy + cell_h > ctx.height - pad) break;
            RectF cr{ px0 + static_cast<float>(col) * (cell_w + col_gap), cy, cell_w, cell_h };
            draw_start_app_tile(ctx, state, state.pinned_apps[i], i, cr, 36.0f, 12.0f, 11.0f, out_controls, emit_action, close_flyout);
        }
    }

    draw_start_power_popover(ctx, state, rail_r.right - 6.0f, rail_footer_y, out_controls, emit_action, close_flyout);
}

void draw_start_compact(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void(const std::string&, const std::string&)>& open_search,
    const std::function<void()>& close_flyout
) {
    const float pad = 16.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;

    draw_start_search_pill(
        ctx, state, D2D1::RectF(x0, 14.0f, x1, 48.0f),
        tr("Cari aplikasi atau file...", "Search apps or files..."),
        out_controls, open_search
    );

    float y = 60.0f;
    flyout_draw_text(ctx, tr("Disematkan", "Pinned"), D2D1::RectF(x0 + 2.0f, y, x0 + 140.0f, y + 22.0f), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text);
    draw_start_all_apps_chip(ctx, state, RectF{ x1 - 92.0f, y, 92.0f, 22.0f }, tr("Semua", "All apps"), out_controls, open_search);

    y += 28.0f;
    const int cols = 4;
    const float col_gap = 6.0f;
    const float cell_w = (w_inner - col_gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
    const float cell_h = 68.0f;
    const size_t max_apps = std::min<size_t>(state.pinned_apps.size(), 12);

    if (max_apps == 0) {
        flyout_draw_text(ctx, tr("Belum ada aplikasi disematkan.", "No pinned apps yet."), D2D1::RectF(x0, y + 30.0f, x1, y + 58.0f), 11.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);
        y += 96.0f;
    } else {
        for (size_t i = 0; i < max_apps; ++i) {
            int row = static_cast<int>(i / cols);
            int col = static_cast<int>(i % cols);
            RectF cr{ x0 + static_cast<float>(col) * (cell_w + col_gap), y + static_cast<float>(row) * (cell_h + 4.0f), cell_w, cell_h };
            draw_start_app_tile(ctx, state, state.pinned_apps[i], i, cr, 30.0f, 9.0f, 10.5f, out_controls, emit_action, close_flyout);
        }
        int rows_used = static_cast<int>((max_apps + cols - 1) / cols);
        y += static_cast<float>(rows_used) * (cell_h + 4.0f) + 8.0f;
    }

    const float footer_sep_y = ctx.height - 58.0f;
    if (!state.recent_files.empty() && y + 46.0f <= footer_sep_y) {
        const float rec_gap = 8.0f;
        const float rec_w = (w_inner - rec_gap) * 0.5f;
        const size_t max_rec = std::min<size_t>(state.recent_files.size(), 2);
        for (size_t i = 0; i < max_rec; ++i) {
            RectF rr{ x0 + static_cast<float>(i) * (rec_w + rec_gap), y, rec_w, 40.0f };
            draw_start_recent_row(ctx, state, state.recent_files[i], i, rr, true, out_controls, emit_action, close_flyout);
        }
    }

    draw_start_user_and_power_footer(ctx, state, x0, x1, footer_sep_y, out_controls, emit_action, close_flyout);
    draw_start_power_popover(ctx, state, x1, footer_sep_y, out_controls, emit_action, close_flyout);
}

} // namespace

void compute_start_flyout_size(StartMenuStyle style, float& out_w, float& out_h) {
    switch (style) {
        case StartMenuStyle::Launchpad:
            out_w = 624.0f;
            out_h = 536.0f;
            return;
        case StartMenuStyle::DualPane:
            out_w = 640.0f;
            out_h = 520.0f;
            return;
        case StartMenuStyle::Compact:
            out_w = 420.0f;
            out_h = 436.0f;
            return;
        case StartMenuStyle::Classic:
        default:
            out_w = 600.0f;
            out_h = 640.0f;
            return;
    }
}

float draw_start_flyout(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    StartMenuStyle style,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void(const std::string&, const std::string&)>& open_search,
    const std::function<void()>& close_flyout
) {
    switch (style) {
        case StartMenuStyle::Launchpad:
            draw_start_launchpad(ctx, state, out_controls, emit_action, open_search, close_flyout);
            break;
        case StartMenuStyle::DualPane:
            draw_start_dual_pane(ctx, state, out_controls, emit_action, open_search, close_flyout);
            break;
        case StartMenuStyle::Compact:
            draw_start_compact(ctx, state, out_controls, emit_action, open_search, close_flyout);
            break;
        case StartMenuStyle::Classic:
        default:
            draw_start_classic(ctx, state, out_controls, emit_action, open_search, close_flyout);
            break;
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
