#include "flyouts/flyout_search_styles.h"
#include "core/i18n.h"

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

const char* search_kind_badge_label(const std::string& kind) {
    if (kind == "app") return tr("Aplikasi", "App");
    if (kind == "file") return tr("Berkas", "File");
    if (kind == "setting") return tr("Pengaturan", "Setting");
    return "Web";
}

void draw_keycap_pill(
    FlyoutDrawCtx& ctx,
    const D2D1_RECT_F& r,
    const std::string& label,
    bool accent_tint = false
) {
    winrt::com_ptr<ID2D1SolidColorBrush> bg;
    winrt::com_ptr<ID2D1SolidColorBrush> border;
    D2D1_COLOR_F fill_col = accent_tint
        ? D2D1::ColorF(ctx.pal.accent.r, ctx.pal.accent.g, ctx.pal.accent.b, 0.22f)
        : ctx.pal.chip_bg;
    D2D1_COLOR_F brd_col = accent_tint
        ? D2D1::ColorF(ctx.pal.accent.r, ctx.pal.accent.g, ctx.pal.accent.b, 0.45f)
        : ctx.pal.card_border;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(fill_col, bg.put())) && bg) {
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(r, 6.0f, 6.0f), bg.get());
    }
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(brd_col, border.put())) && border) {
        ctx.dc->DrawRoundedRectangle(D2D1::RoundedRect(r, 6.0f, 6.0f), border.get(), 1.0f);
    }
    flyout_draw_text(
        ctx,
        label,
        r,
        9.5f,
        DWRITE_FONT_WEIGHT_SEMI_BOLD,
        accent_tint ? ctx.pal.link : ctx.pal.text_muted,
        DWRITE_TEXT_ALIGNMENT_CENTER
    );
}

void draw_spotlight_command_header(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    float x0,
    float x1,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void()>& close_flyout
) {
    const float bar_top = 16.0f;
    const float bar_bot = 60.0f;
    const float bar_cy = (bar_top + bar_bot) * 0.5f;

    // Magnifying glass aligned cleanly with the tabs and list edge
    flyout_draw_search_icon(ctx, x0 + 12.0f, bar_cy, 18.0f, ctx.pal.accent);

    // Right controls: ESC pill + optional Clear button
    const float esc_w = 40.0f;
    const float esc_h = 24.0f;
    RectF esc_r{ x1 - esc_w, bar_cy - esc_h * 0.5f, esc_w, esc_h };
    draw_keycap_pill(ctx, D2D1::RectF(esc_r.x, esc_r.y, esc_r.x + esc_r.width, esc_r.y + esc_r.height), "ESC", ctx.hovered_id == "spot_esc");
    out_controls.push_back({
        "spot_esc",
        esc_r,
        false,
        false,
        [close_flyout]() { close_flyout(); },
        nullptr,
        nullptr,
    });

    float text_right = esc_r.x - 10.0f;
    if (!state.query.empty()) {
        RectF clr_r{ esc_r.x - 34.0f, bar_cy - 12.0f, 24.0f, 24.0f };
        bool clr_hov = (ctx.hovered_id == "search_clear");
        if (clr_hov) {
            flyout_draw_chip(ctx, D2D1::RectF(clr_r.x, clr_r.y, clr_r.x + clr_r.width, clr_r.y + clr_r.height), 12.0f, true, ctx.pressed_id == "search_clear");
        }
        flyout_draw_close_x(ctx, clr_r.x + 12.0f, clr_r.y + 12.0f, 9.0f, clr_hov ? ctx.pal.text : ctx.pal.text_muted, 1.6f);
        out_controls.push_back({
            "search_clear",
            clr_r,
            false,
            false,
            [&state]() {
                state.query.clear();
                state.selected_index = 0;
            },
            nullptr,
            nullptr,
        });
        text_right = clr_r.x - 8.0f;
    }

    const D2D1_RECT_F text_r = D2D1::RectF(x0 + 36.0f, bar_top, text_right, bar_bot);
    if (state.query.empty()) {
        std::string ph = state.caret_visible
            ? std::string("| ") + tr("Cari aplikasi, berkas, pengaturan, atau web...", "Search apps, files, settings, or the web...")
            : std::string("  ") + tr("Cari aplikasi, berkas, pengaturan, atau web...", "Search apps, files, settings, or the web...");
        flyout_draw_text(ctx, ph, text_r, 15.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
    } else {
        std::string shown = state.query + (state.caret_visible ? "|" : "");
        flyout_draw_text(ctx, shown, text_r, 15.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
    }

    // Category filter chips with generous breathing room
    struct TabDef { const char* id; const char* label; float w; };
    const TabDef tabs[5] = {
        { "all", tr("Semua", "All"), 64.0f },
        { "apps", tr("Aplikasi", "Apps"), 74.0f },
        { "docs", tr("Dokumen", "Docs"), 80.0f },
        { "settings", tr("Pengaturan", "Settings"), 90.0f },
        { "web", "Web", 54.0f },
    };
    float tx = x0;
    const float ty = 70.0f;
    const float th = 26.0f;
    for (int i = 0; i < 5; ++i) {
        const auto& tb = tabs[i];
        RectF tr{ tx, ty, tb.w, th };
        std::string cid = std::string("search_tab_") + tb.id;
        bool active = (state.active_tab == tb.id);
        bool hov = (ctx.hovered_id == cid);
        if (active) {
            winrt::com_ptr<ID2D1SolidColorBrush> br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.accent, br.put())) && br) {
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 13.0f, 13.0f), br.get());
            }
        } else {
            flyout_draw_chip(ctx, D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 13.0f, hov, ctx.pressed_id == cid);
        }
        flyout_draw_text(
            ctx,
            tb.label,
            D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height),
            11.0f,
            active ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM,
            active ? ctx.pal.accent_text : (hov ? ctx.pal.text : ctx.pal.text_2),
            DWRITE_TEXT_ALIGNMENT_CENTER
        );
        std::string tab_id = tb.id;
        out_controls.push_back({
            cid,
            tr,
            false,
            false,
            [&state, tab_id]() {
                state.active_tab = tab_id;
                state.selected_index = 0;
            },
            nullptr,
            nullptr,
        });
        tx += tb.w + 8.0f;
    }

    flyout_draw_separator(ctx, x0, x1, 108.0f);
}

void draw_compact_tabs(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    float x0,
    float y,
    std::vector<FlyoutHitControl>& out_controls
) {
    struct TabDef { const char* id; const char* label; float w; };
    const TabDef tabs[5] = {
        { "all", tr("Semua", "All"), 62.0f },
        { "apps", tr("Aplikasi", "Apps"), 72.0f },
        { "docs", tr("Dokumen", "Docs"), 78.0f },
        { "settings", tr("Pengaturan", "Settings"), 88.0f },
        { "web", "Web", 52.0f },
    };
    float tx = x0;
    const float th = 26.0f;
    for (int i = 0; i < 5; ++i) {
        const auto& tb = tabs[i];
        RectF tr{ tx, y, tb.w, th };
        std::string cid = std::string("search_tab_") + tb.id;
        bool active = (state.active_tab == tb.id);
        bool hov = (ctx.hovered_id == cid);
        if (active) {
            winrt::com_ptr<ID2D1SolidColorBrush> br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.accent, br.put())) && br) {
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 13.0f, 13.0f), br.get());
            }
        } else {
            flyout_draw_chip(ctx, D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 13.0f, hov, ctx.pressed_id == cid);
        }
        flyout_draw_text(
            ctx,
            tb.label,
            D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height),
            11.0f,
            active ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_MEDIUM,
            active ? ctx.pal.accent_text : (hov ? ctx.pal.text : ctx.pal.text_2),
            DWRITE_TEXT_ALIGNMENT_CENTER
        );
        std::string tab_id = tb.id;
        out_controls.push_back({
            cid,
            tr,
            false,
            false,
            [&state, tab_id]() {
                state.active_tab = tab_id;
                state.selected_index = 0;
            },
            nullptr,
            nullptr,
        });
        tx += tb.w + 7.0f;
    }
}

void draw_quick_app_strip(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    float x0,
    float y,
    float width,
    size_t count,
    float tile_h,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    auto featured = search_collect_featured_apps(state, count);
    if (featured.empty()) return;
    const float gap = 10.0f;
    const float tile_w = (width - gap * static_cast<float>(count - 1)) / static_cast<float>(count);
    for (size_t i = 0; i < featured.size(); ++i) {
        const auto& app = *featured[i];
        float tx0 = x0 + static_cast<float>(i) * (tile_w + gap);
        RectF tr{ tx0, y, tile_w, tile_h };
        std::string cid = "search_top_" + std::to_string(i);
        flyout_draw_card(ctx, D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 13.0f);
        if (ctx.hovered_id == cid) {
            flyout_draw_row_bg(ctx, D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 13.0f, false, true);
        }
        const float isz = 32.0f;
        const float ix = tx0 + (tile_w - isz) * 0.5f;
        const float iy = y + 12.0f;
        const bool is_shell_uwp = (app.lnk_path.size() >= 17)
            && (_strnicmp(app.lnk_path.c_str(), "shell:AppsFolder\\", 17) == 0);
        const std::string icon_path = (is_shell_uwp || app.target_path.empty()) ? app.lnk_path : app.target_path;
        const std::string icon_key = !icon_path.empty() ? icon_path : app.id;
        flyout_draw_real_app_icon(ctx, D2D1::RectF(ix, iy, ix + isz, iy + isz), icon_key, app.icon_data_url, icon_path, 0, app.name, 8.5f);
        flyout_draw_text(
            ctx,
            app.name,
            D2D1::RectF(tx0 + 5.0f, iy + isz + 7.0f, tx0 + tile_w - 5.0f, y + tile_h - 6.0f),
            10.5f,
            DWRITE_FONT_WEIGHT_MEDIUM,
            ctx.pal.text,
            DWRITE_TEXT_ALIGNMENT_CENTER
        );
        out_controls.push_back({
            cid,
            tr,
            false,
            false,
            [&state, emit_action, close_flyout, app]() {
                state.ctx_menu.visible = false;
                emit_action({ "search", "launch_app", app.id, !app.lnk_path.empty() ? app.lnk_path : app.target_path, 0.0, false, 0, 0 });
                close_flyout();
            },
            [&state, tr, app]() {
                state.ctx_menu.visible = true;
                state.ctx_menu.anchor_x = tr.x + tr.width * 0.55f;
                state.ctx_menu.anchor_y = tr.y + tr.height * 0.70f;
                state.ctx_menu.kind = "app";
                state.ctx_menu.id = app.id;
                state.ctx_menu.title = app.name;
                state.ctx_menu.launch_path = !app.lnk_path.empty() ? app.lnk_path : app.target_path;
                state.ctx_menu.target_path = !app.target_path.empty() ? app.target_path : app.lnk_path;
            },
            nullptr,
        });
    }
}

float draw_command_result_list(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    const std::vector<SearchResultEntry>& results,
    float x0,
    float list_w,
    float body_top,
    float body_bottom,
    float row_h,
    bool show_right_badge,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    const float list_h = std::max(60.0f, body_bottom - body_top);
    ctx.dc->PushAxisAlignedClip(D2D1::RectF(x0 - 2.0f, body_top, x0 + list_w + 2.0f, body_bottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float max_scroll = 0.0f;
    if (results.empty()) {
        flyout_draw_text(
            ctx,
            tr("Tidak ada hasil yang cocok.", "No matching results."),
            D2D1::RectF(x0, body_top + 48.0f, x0 + list_w, body_top + 78.0f),
            12.0f,
            DWRITE_FONT_WEIGHT_REGULAR,
            ctx.pal.text_muted,
            DWRITE_TEXT_ALIGNMENT_CENTER
        );
    } else {
        const float row_gap = 6.0f;
        const bool show_sections = (state.active_tab == "all");
        std::string prev_kind;
        float cy = body_top + 4.0f - ctx.scroll_y;
        for (size_t i = 0; i < results.size(); ++i) {
            const auto& e = results[i];
            if (show_sections && e.kind != prev_kind) {
                if (!prev_kind.empty()) cy += 10.0f;
                if (cy + 18.0f >= body_top && cy <= body_bottom) {
                    flyout_draw_text(
                        ctx,
                        search_kind_section_label(e.kind),
                        D2D1::RectF(x0 + 4.0f, cy, x0 + list_w - 4.0f, cy + 18.0f),
                        9.8f,
                        DWRITE_FONT_WEIGHT_BOLD,
                        ctx.pal.text_muted
                    );
                }
                cy += 24.0f;
                prev_kind = e.kind;
            }
            if (cy + row_h >= body_top && cy <= body_bottom) {
                RectF rr{ x0, cy, list_w, row_h };
                std::string cid = "search_res_" + std::to_string(i);
                bool sel = (static_cast<int>(i) == state.selected_index);
                bool hov = (ctx.hovered_id == cid);
                if (sel || hov) {
                    flyout_draw_row_bg(ctx, D2D1::RectF(rr.x, rr.y, rr.x + rr.width, rr.y + rr.height), 11.0f, sel, hov);
                }
                if (sel) {
                    winrt::com_ptr<ID2D1SolidColorBrush> bar;
                    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.accent, bar.put())) && bar) {
                        ctx.dc->FillRoundedRectangle(
                            D2D1::RoundedRect(D2D1::RectF(rr.x + 3.0f, rr.y + 10.0f, rr.x + 6.0f, rr.y + rr.height - 10.0f), 1.5f, 1.5f),
                            bar.get()
                        );
                    }
                }
                const float rcy = rr.y + row_h * 0.5f;
                const float isz = 28.0f;
                search_draw_result_icon(ctx, e, D2D1::RectF(rr.x + 14.0f, rcy - isz * 0.5f, rr.x + 14.0f + isz, rcy + isz * 0.5f));

                float text_right = rr.x + rr.width - 12.0f;
                if (show_right_badge) {
                    const float bw = sel ? 56.0f : 62.0f;
                    const float bh = 22.0f;
                    D2D1_RECT_F badge_r = D2D1::RectF(
                        rr.x + rr.width - bw - 10.0f,
                        rcy - bh * 0.5f,
                        rr.x + rr.width - 10.0f,
                        rcy + bh * 0.5f
                    );
                    draw_keycap_pill(ctx, badge_r, sel ? tr("Enter", "Enter") : search_kind_badge_label(e.kind), sel);
                    text_right = badge_r.left - 10.0f;
                }

                flyout_draw_text(ctx, e.title, D2D1::RectF(rr.x + 52.0f, rcy - 16.5f, text_right, rcy + 1.0f), 12.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
                flyout_draw_text(ctx, e.subtitle, D2D1::RectF(rr.x + 52.0f, rcy + 1.0f, text_right, rcy + 15.5f), 10.4f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);

                float hit_top = std::max(rr.y, body_top);
                float hit_bot = std::min(rr.y + rr.height, body_bottom);
                if (hit_bot > hit_top) {
                    int idx_copy = static_cast<int>(i);
                    out_controls.push_back({
                        cid,
                        RectF{ rr.x, hit_top, rr.width, hit_bot - hit_top },
                        false,
                        true,
                        [&state, emit_action, close_flyout, e, idx_copy]() {
                            state.ctx_menu.visible = false;
                            state.selected_index = idx_copy;
                            search_record_history_and_execute(state, e, emit_action, close_flyout);
                        },
                        [&state, rr, e, idx_copy]() {
                            if (e.kind != "app" && e.kind != "file") return;
                            state.selected_index = idx_copy;
                            state.ctx_menu.visible = true;
                            state.ctx_menu.anchor_x = rr.x + rr.width * 0.45f;
                            state.ctx_menu.anchor_y = rr.y + rr.height * 0.80f;
                            state.ctx_menu.kind = e.kind;
                            state.ctx_menu.id = e.id;
                            state.ctx_menu.title = e.title;
                            state.ctx_menu.launch_path = e.target;
                            state.ctx_menu.target_path = !e.location_path.empty() ? e.location_path : e.target;
                        },
                        nullptr,
                    });
                }
            }
            cy += row_h + row_gap;
        }
        max_scroll = std::max(0.0f, (cy + ctx.scroll_y) - body_top - list_h);
    }
    ctx.dc->PopAxisAlignedClip();
    return max_scroll;
}

void draw_command_action_footer(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    const std::vector<SearchResultEntry>* results,
    float x0,
    float x1,
    float footer_top,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    flyout_draw_separator(ctx, x0, x1, footer_top);
    const float fcy = footer_top + (ctx.height - footer_top) * 0.5f;
    const float btn_h = 26.0f;
    const float y0 = fcy - btn_h * 0.5f;

    float buttons_left = x1;
    if (results && !results->empty()) {
        const auto& sel = (*results)[static_cast<size_t>(state.selected_index)];
        buttons_left -= 66.0f;
        if (sel.kind == "app" || sel.kind == "file") buttons_left -= (8.0f + 68.0f);
        if (sel.kind == "app") buttons_left -= (8.0f + 64.0f);
    }
    const float hint_right = std::max(x0 + 60.0f, std::min(x0 + 280.0f, buttons_left - 8.0f));
    const char* hint_txt = (hint_right - x0 < 235.0f)
        ? tr("↑↓ Navigasi • Enter Buka", "↑↓ Navigate • Enter Open")
        : tr("↑↓ Navigasi  •  Enter Buka  •  Klik kanan opsi", "↑↓ Navigate  •  Enter Open  •  Right-click options");
    flyout_draw_text(
        ctx,
        hint_txt,
        D2D1::RectF(x0 + 2.0f, y0, hint_right, y0 + btn_h),
        10.2f,
        DWRITE_FONT_WEIGHT_REGULAR,
        ctx.pal.text_muted
    );

    if (!results || results->empty()) return;
    const auto& sel = (*results)[static_cast<size_t>(state.selected_index)];
    float rx = x1;

    const float open_w = 66.0f;
    RectF open_r{ rx - open_w, y0, open_w, btn_h };
    winrt::com_ptr<ID2D1SolidColorBrush> br_open;
    D2D1_COLOR_F open_col = ctx.pal.accent;
    if (ctx.hovered_id == "spot_act_open") open_col.a = 0.88f;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(open_col, br_open.put())) && br_open) {
        ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(open_r.x, open_r.y, open_r.x + open_r.width, open_r.y + open_r.height), 8.0f, 8.0f), br_open.get());
    }
    flyout_draw_text(ctx, tr("Buka", "Open"), D2D1::RectF(open_r.x, open_r.y, open_r.x + open_r.width, open_r.y + open_r.height), 10.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.accent_text, DWRITE_TEXT_ALIGNMENT_CENTER);
    out_controls.push_back({
        "spot_act_open",
        open_r,
        false,
        false,
        [&state, emit_action, close_flyout, sel]() {
            search_record_history_and_execute(state, sel, emit_action, close_flyout);
        },
        nullptr,
        nullptr,
    });
    rx = open_r.x - 8.0f;

    const bool is_app = (sel.kind == "app");
    const bool is_file = (sel.kind == "file");
    if (is_app || is_file) {
        std::string loc_p = !sel.location_path.empty() ? sel.location_path : sel.target;
        const float loc_w = 68.0f;
        RectF loc_r{ rx - loc_w, y0, loc_w, btn_h };
        flyout_draw_chip(ctx, D2D1::RectF(loc_r.x, loc_r.y, loc_r.x + loc_r.width, loc_r.y + loc_r.height), 8.0f, ctx.hovered_id == "spot_act_loc", ctx.pressed_id == "spot_act_loc");
        flyout_draw_text(ctx, tr("Lokasi", "Folder"), D2D1::RectF(loc_r.x, loc_r.y, loc_r.x + loc_r.width, loc_r.y + loc_r.height), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        out_controls.push_back({
            "spot_act_loc",
            loc_r,
            false,
            false,
            [emit_action, close_flyout, sel, loc_p]() {
                emit_action({ "search", "open_file_location", sel.id, loc_p, 0.0, false, 0, 0 });
                close_flyout();
            },
            nullptr,
            nullptr,
        });
        rx = loc_r.x - 8.0f;

        if (is_app) {
            const float adm_w = 64.0f;
            RectF adm_r{ rx - adm_w, y0, adm_w, btn_h };
            flyout_draw_chip(ctx, D2D1::RectF(adm_r.x, adm_r.y, adm_r.x + adm_r.width, adm_r.y + adm_r.height), 8.0f, ctx.hovered_id == "spot_act_admin", ctx.pressed_id == "spot_act_admin");
            flyout_draw_text(ctx, "Admin", D2D1::RectF(adm_r.x, adm_r.y, adm_r.x + adm_r.width, adm_r.y + adm_r.height), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            out_controls.push_back({
                "spot_act_admin",
                adm_r,
                false,
                false,
                [emit_action, close_flyout, sel, loc_p]() {
                    emit_action({ "search", "run_as_admin", sel.id, loc_p, 0.0, false, 0, 0 });
                    close_flyout();
                },
                nullptr,
                nullptr,
            });
        }
    }
}

} // namespace

float draw_search_spotlight_layout(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    const float pad = 20.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;

    draw_spotlight_command_header(ctx, state, x0, x1, out_controls, close_flyout);

    const float body_top = 118.0f;
    const float footer_top = ctx.height - 48.0f;

    if (state.query.empty() && state.active_tab == "all") {
        float cy = body_top + 2.0f;
        flyout_draw_text(ctx, tr("APLIKASI CEPAT", "QUICK APPS"), D2D1::RectF(x0 + 2.0f, cy, x1, cy + 16.0f), 9.8f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
        cy += 22.0f;
        draw_quick_app_strip(ctx, state, x0, cy, w_inner, 6, 76.0f, out_controls, emit_action, close_flyout);
        cy += 92.0f;

        flyout_draw_text(ctx, tr("TERBARU & RIWAYAT", "RECENT & HISTORY"), D2D1::RectF(x0 + 2.0f, cy, x1, cy + 16.0f), 9.8f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
        cy += 22.0f;

        int rows_drawn = 0;
        for (size_t i = 0; i < state.recent_files.size() && rows_drawn < 2; ++i) {
            if (cy + 34.0f > footer_top - 8.0f) break;
            const auto& f = state.recent_files[i];
            RectF fr{ x0, cy, w_inner, 34.0f };
            std::string cid = "search_rec_" + std::to_string(i);
            if (ctx.hovered_id == cid) {
                flyout_draw_row_bg(ctx, D2D1::RectF(fr.x, fr.y, fr.x + fr.width, fr.y + fr.height), 9.0f, false, true);
            }
            flyout_draw_file_icon(ctx, fr.x + 16.0f, fr.y + 17.0f, 14.0f, f.kind, search_file_kind_color(ctx.pal, f.kind));
            flyout_draw_text(ctx, f.name, D2D1::RectF(fr.x + 36.0f, fr.y, fr.x + fr.width - 130.0f, fr.y + fr.height), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
            flyout_draw_text(ctx, f.folder.empty() ? f.relative_time : f.folder, D2D1::RectF(fr.x + fr.width - 126.0f, fr.y, fr.x + fr.width - 10.0f, fr.y + fr.height), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_TRAILING);
            out_controls.push_back({
                cid,
                fr,
                false,
                false,
                [emit_action, close_flyout, f]() {
                    emit_action({ "search", "open_file", f.name, f.path, 0.0, false, 0, 0 });
                    close_flyout();
                },
                nullptr,
                nullptr,
            });
            cy += 38.0f;
            ++rows_drawn;
        }
        for (size_t i = 0; i < state.history.size() && rows_drawn < 3; ++i) {
            if (cy + 32.0f > footer_top - 8.0f) break;
            const std::string& hq = state.history[i];
            RectF hr{ x0, cy, w_inner, 32.0f };
            std::string cid = "search_hist_" + std::to_string(i);
            if (ctx.hovered_id == cid) {
                flyout_draw_row_bg(ctx, D2D1::RectF(hr.x, hr.y, hr.x + hr.width, hr.y + hr.height), 9.0f, false, true);
            }
            flyout_draw_clock_icon(ctx, hr.x + 16.0f, hr.y + 16.0f, 13.0f, ctx.pal.text_muted);
            flyout_draw_text(ctx, hq, D2D1::RectF(hr.x + 36.0f, hr.y, hr.x + hr.width - 86.0f, hr.y + hr.height), 11.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text);
            flyout_draw_text(ctx, tr("Riwayat", "History"), D2D1::RectF(hr.x + hr.width - 82.0f, hr.y, hr.x + hr.width - 10.0f, hr.y + hr.height), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_TRAILING);
            out_controls.push_back({
                cid,
                hr,
                false,
                false,
                [&state, hq]() {
                    state.query = hq;
                    state.selected_index = 0;
                },
                nullptr,
                nullptr,
            });
            cy += 36.0f;
            ++rows_drawn;
        }

        draw_command_action_footer(ctx, state, nullptr, x0, x1, footer_top, out_controls, emit_action, close_flyout);
        draw_flyout_item_context_menu(ctx, state.ctx_menu, "search", out_controls, emit_action, close_flyout);
        return 0.0f;
    }

    auto results = build_search_results(state);
    if (!results.empty()) {
        state.selected_index = std::clamp(state.selected_index, 0, static_cast<int>(results.size()) - 1);
    } else {
        state.selected_index = 0;
    }

    float max_scroll = draw_command_result_list(
        ctx, state, results, x0, w_inner, body_top, footer_top - 8.0f, 48.0f, true,
        out_controls, emit_action, close_flyout
    );
    draw_command_action_footer(ctx, state, &results, x0, x1, footer_top, out_controls, emit_action, close_flyout);
    draw_flyout_item_context_menu(ctx, state.ctx_menu, "search", out_controls, emit_action, close_flyout);
    return max_scroll;
}

float draw_search_spotlight_split_layout(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    const float pad = 20.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;

    draw_spotlight_command_header(ctx, state, x0, x1, out_controls, close_flyout);

    const float body_top = 118.0f;
    const float body_bottom = ctx.height - 20.0f;
    const float left_w = std::floor(w_inner * 0.55f);
    const float sep_x = x0 + left_w + 14.0f;
    const float right_x = sep_x + 14.0f;
    const float right_w = x1 - right_x;

    winrt::com_ptr<ID2D1SolidColorBrush> sep_br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.separator, sep_br.put())) && sep_br) {
        ctx.dc->DrawLine(D2D1::Point2F(sep_x, body_top + 4.0f), D2D1::Point2F(sep_x, body_bottom - 4.0f), sep_br.get(), 1.0f);
    }

    if (state.query.empty() && state.active_tab == "all") {
        // Left: 3x2 Featured apps
        float ay = body_top + 2.0f;
        flyout_draw_text(ctx, tr("APLIKASI UTAMA", "TOP APPS"), D2D1::RectF(x0 + 2.0f, ay, x0 + left_w, ay + 16.0f), 9.8f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
        ay += 24.0f;
        auto featured = search_collect_featured_apps(state, 6);
        const float gap = 12.0f;
        const float tile_w = (left_w - gap * 2.0f) / 3.0f;
        const float tile_h = 96.0f;
        for (size_t i = 0; i < featured.size(); ++i) {
            const auto& app = *featured[i];
            int row = static_cast<int>(i / 3);
            int col = static_cast<int>(i % 3);
            float tx0 = x0 + static_cast<float>(col) * (tile_w + gap);
            float ty0 = ay + static_cast<float>(row) * (tile_h + gap);
            RectF tr{ tx0, ty0, tile_w, tile_h };
            std::string cid = "search_top_" + std::to_string(i);
            flyout_draw_card(ctx, D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 13.0f);
            if (ctx.hovered_id == cid) {
                flyout_draw_row_bg(ctx, D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 13.0f, false, true);
            }
            const float isz = 34.0f;
            const float ix = tx0 + (tile_w - isz) * 0.5f;
            const float iy = ty0 + 18.0f;
            const bool is_shell_uwp = (app.lnk_path.size() >= 17)
                && (_strnicmp(app.lnk_path.c_str(), "shell:AppsFolder\\", 17) == 0);
            const std::string icon_path = (is_shell_uwp || app.target_path.empty()) ? app.lnk_path : app.target_path;
            const std::string icon_key = !icon_path.empty() ? icon_path : app.id;
            flyout_draw_real_app_icon(ctx, D2D1::RectF(ix, iy, ix + isz, iy + isz), icon_key, app.icon_data_url, icon_path, 0, app.name, 9.0f);
            flyout_draw_text(ctx, app.name, D2D1::RectF(tx0 + 6.0f, iy + isz + 8.0f, tx0 + tile_w - 6.0f, ty0 + tile_h - 8.0f), 11.0f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
            out_controls.push_back({
                cid,
                tr,
                false,
                false,
                [&state, emit_action, close_flyout, app]() {
                    state.ctx_menu.visible = false;
                    emit_action({ "search", "launch_app", app.id, !app.lnk_path.empty() ? app.lnk_path : app.target_path, 0.0, false, 0, 0 });
                    close_flyout();
                },
                [&state, tr, app]() {
                    state.ctx_menu.visible = true;
                    state.ctx_menu.anchor_x = tr.x + tr.width * 0.55f;
                    state.ctx_menu.anchor_y = tr.y + tr.height * 0.70f;
                    state.ctx_menu.kind = "app";
                    state.ctx_menu.id = app.id;
                    state.ctx_menu.title = app.name;
                    state.ctx_menu.launch_path = !app.lnk_path.empty() ? app.lnk_path : app.target_path;
                    state.ctx_menu.target_path = !app.target_path.empty() ? app.target_path : app.lnk_path;
                },
                nullptr,
            });
        }

        // Right: Recent Files & History
        float ry = body_top + 2.0f;
        flyout_draw_text(ctx, tr("BERKAS TERBARU", "RECENT FILES"), D2D1::RectF(right_x + 2.0f, ry, x1, ry + 16.0f), 9.8f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
        ry += 22.0f;
        size_t rlim = std::min<size_t>(state.recent_files.size(), 3);
        for (size_t i = 0; i < rlim; ++i) {
            if (ry + 42.0f > body_bottom - 84.0f) break;
            const auto& f = state.recent_files[i];
            RectF fr{ right_x, ry, right_w, 42.0f };
            std::string cid = "search_rec_" + std::to_string(i);
            if (ctx.hovered_id == cid) {
                flyout_draw_row_bg(ctx, D2D1::RectF(fr.x, fr.y, fr.x + fr.width, fr.y + fr.height), 10.0f, false, true);
            }
            const float fcy = fr.y + fr.height * 0.5f;
            flyout_draw_chip(ctx, D2D1::RectF(fr.x + 6.0f, fcy - 13.0f, fr.x + 32.0f, fcy + 13.0f), 7.0f, false, false);
            flyout_draw_file_icon(ctx, fr.x + 19.0f, fcy, 13.5f, f.kind, search_file_kind_color(ctx.pal, f.kind));
            flyout_draw_text(ctx, f.name, D2D1::RectF(fr.x + 40.0f, fcy - 14.5f, fr.x + fr.width - 8.0f, fcy + 1.0f), 11.4f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
            flyout_draw_text(ctx, f.folder.empty() ? f.relative_time : f.folder, D2D1::RectF(fr.x + 40.0f, fcy + 1.0f, fr.x + fr.width - 8.0f, fcy + 14.5f), 9.8f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
            out_controls.push_back({
                cid,
                fr,
                false,
                false,
                [emit_action, close_flyout, f]() {
                    emit_action({ "search", "open_file", f.name, f.path, 0.0, false, 0, 0 });
                    close_flyout();
                },
                nullptr,
                nullptr,
            });
            ry += 45.0f;
        }
        ry += 12.0f;
        if (ry + 48.0f <= body_bottom) {
            flyout_draw_text(ctx, tr("RIWAYAT", "HISTORY"), D2D1::RectF(right_x + 2.0f, ry, x1, ry + 16.0f), 9.8f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
            ry += 22.0f;
            size_t hlim = std::min<size_t>(state.history.size(), 2);
            for (size_t i = 0; i < hlim; ++i) {
                if (ry + 30.0f > body_bottom) break;
                const std::string& hq = state.history[i];
                RectF hr{ right_x, ry, right_w, 30.0f };
                std::string cid = "search_hist_" + std::to_string(i);
                if (ctx.hovered_id == cid) {
                    flyout_draw_row_bg(ctx, D2D1::RectF(hr.x, hr.y, hr.x + hr.width, hr.y + hr.height), 9.0f, false, true);
                }
                flyout_draw_clock_icon(ctx, hr.x + 15.0f, hr.y + 15.0f, 12.5f, ctx.pal.text_muted);
                flyout_draw_text(ctx, hq, D2D1::RectF(hr.x + 33.0f, hr.y, hr.x + hr.width - 8.0f, hr.y + hr.height), 11.2f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text);
                out_controls.push_back({
                    cid,
                    hr,
                    false,
                    false,
                    [&state, hq]() {
                        state.query = hq;
                        state.selected_index = 0;
                    },
                    nullptr,
                    nullptr,
                });
                ry += 33.0f;
            }
        }
        draw_flyout_item_context_menu(ctx, state.ctx_menu, "search", out_controls, emit_action, close_flyout);
        return 0.0f;
    }

    auto results = build_search_results(state);
    if (!results.empty()) {
        state.selected_index = std::clamp(state.selected_index, 0, static_cast<int>(results.size()) - 1);
    } else {
        state.selected_index = 0;
    }

    const float list_h = std::max(80.0f, body_bottom - body_top);
    float max_scroll = draw_command_result_list(
        ctx, state, results, x0, left_w, body_top, body_bottom, 48.0f, false,
        out_controls, emit_action, close_flyout
    );
    search_draw_preview_pane(ctx, state, results, right_x, body_top, right_w, list_h, out_controls, emit_action, close_flyout);
    draw_flyout_item_context_menu(ctx, state.ctx_menu, "search", out_controls, emit_action, close_flyout);
    return max_scroll;
}

float draw_search_compact_layout(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    const float pad = 18.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;

    // 1. Compact search pill
    const D2D1_RECT_F input_r = D2D1::RectF(x0, 18.0f, x1, 56.0f);
    const bool has_clear = !state.query.empty();
    flyout_draw_text_input(
        ctx,
        input_r,
        state.query,
        tr("Cari aplikasi, file, atau web...", "Search apps, files, or web..."),
        true,
        state.caret_visible,
        ctx.hovered_id == "search_input",
        has_clear,
        ctx.hovered_id == "search_clear"
    );
    if (has_clear) {
        out_controls.push_back({
            "search_clear",
            RectF{ input_r.right - 30.0f, input_r.top + 6.0f, 26.0f, 26.0f },
            false,
            false,
            [&state]() {
                state.query.clear();
                state.selected_index = 0;
            },
            nullptr,
            nullptr,
        });
    }

    // 2. Compact tabs
    draw_compact_tabs(ctx, state, x0, 66.0f, out_controls);
    flyout_draw_separator(ctx, x0, x1, 104.0f);

    const float body_top = 114.0f;
    const float footer_top = ctx.height - 48.0f;

    if (state.query.empty() && state.active_tab == "all") {
        float cy = body_top + 2.0f;
        flyout_draw_text(ctx, tr("APLIKASI", "APPS"), D2D1::RectF(x0 + 2.0f, cy, x1, cy + 16.0f), 9.8f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
        cy += 22.0f;
        draw_quick_app_strip(ctx, state, x0, cy, w_inner, 5, 78.0f, out_controls, emit_action, close_flyout);
        cy += 94.0f;

        flyout_draw_text(ctx, tr("BERKAS TERBARU", "RECENT FILES"), D2D1::RectF(x0 + 2.0f, cy, x1, cy + 16.0f), 9.8f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
        cy += 22.0f;
        size_t rlim = std::min<size_t>(state.recent_files.size(), 4);
        for (size_t i = 0; i < rlim; ++i) {
            if (cy + 42.0f > ctx.height - 96.0f) break;
            const auto& f = state.recent_files[i];
            RectF fr{ x0, cy, w_inner, 42.0f };
            std::string cid = "search_rec_" + std::to_string(i);
            if (ctx.hovered_id == cid) {
                flyout_draw_row_bg(ctx, D2D1::RectF(fr.x, fr.y, fr.x + fr.width, fr.y + fr.height), 10.0f, false, true);
            }
            const float fcy = fr.y + fr.height * 0.5f;
            flyout_draw_chip(ctx, D2D1::RectF(fr.x + 6.0f, fcy - 13.0f, fr.x + 32.0f, fcy + 13.0f), 7.0f, false, false);
            flyout_draw_file_icon(ctx, fr.x + 19.0f, fcy, 13.5f, f.kind, search_file_kind_color(ctx.pal, f.kind));
            flyout_draw_text(ctx, f.name, D2D1::RectF(fr.x + 42.0f, fcy - 14.5f, fr.x + fr.width - 10.0f, fcy + 1.0f), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
            flyout_draw_text(ctx, f.folder.empty() ? f.relative_time : f.folder, D2D1::RectF(fr.x + 42.0f, fcy + 1.0f, fr.x + fr.width - 10.0f, fcy + 14.5f), 9.8f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
            out_controls.push_back({
                cid,
                fr,
                false,
                false,
                [emit_action, close_flyout, f]() {
                    emit_action({ "search", "open_file", f.name, f.path, 0.0, false, 0, 0 });
                    close_flyout();
                },
                nullptr,
                nullptr,
            });
            cy += 45.0f;
        }

        cy += 12.0f;
        if (cy + 48.0f <= ctx.height - 16.0f) {
            flyout_draw_text(ctx, tr("RIWAYAT PENCARIAN", "SEARCH HISTORY"), D2D1::RectF(x0 + 2.0f, cy, x1, cy + 16.0f), 9.8f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
            cy += 22.0f;
            size_t hlim = std::min<size_t>(state.history.size(), 2);
            for (size_t i = 0; i < hlim; ++i) {
                if (cy + 30.0f > ctx.height - 16.0f) break;
                const std::string& hq = state.history[i];
                RectF hr{ x0, cy, w_inner, 30.0f };
                std::string cid = "search_hist_" + std::to_string(i);
                if (ctx.hovered_id == cid) {
                    flyout_draw_row_bg(ctx, D2D1::RectF(hr.x, hr.y, hr.x + hr.width, hr.y + hr.height), 9.0f, false, true);
                }
                flyout_draw_clock_icon(ctx, hr.x + 15.0f, hr.y + 15.0f, 12.5f, ctx.pal.text_muted);
                flyout_draw_text(ctx, hq, D2D1::RectF(hr.x + 34.0f, hr.y, hr.x + hr.width - 10.0f, hr.y + hr.height), 11.2f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text);
                out_controls.push_back({
                    cid,
                    hr,
                    false,
                    false,
                    [&state, hq]() {
                        state.query = hq;
                        state.selected_index = 0;
                    },
                    nullptr,
                    nullptr,
                });
                cy += 33.0f;
            }
        }
        draw_flyout_item_context_menu(ctx, state.ctx_menu, "search", out_controls, emit_action, close_flyout);
        return 0.0f;
    }

    auto results = build_search_results(state);
    if (!results.empty()) {
        state.selected_index = std::clamp(state.selected_index, 0, static_cast<int>(results.size()) - 1);
    } else {
        state.selected_index = 0;
    }

    float max_scroll = draw_command_result_list(
        ctx, state, results, x0, w_inner, body_top, footer_top - 8.0f, 48.0f, true,
        out_controls, emit_action, close_flyout
    );
    draw_command_action_footer(ctx, state, &results, x0, x1, footer_top, out_controls, emit_action, close_flyout);
    draw_flyout_item_context_menu(ctx, state.ctx_menu, "search", out_controls, emit_action, close_flyout);
    return max_scroll;
}

} // namespace gili
