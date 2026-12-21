#include "flyouts/flyout_search.h"
#include "flyouts/flyout_search_styles.h"
#include "core/i18n.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace gili {

namespace {

std::string to_lower_ascii(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

bool contains_ci(const std::string& haystack, const std::string& needle_lower) {
    if (needle_lower.empty()) return true;
    return to_lower_ascii(haystack).find(needle_lower) != std::string::npos;
}

int score_app_match(const StartAppItem& app, const std::string& ql) {
    if (ql.empty()) return 1;
    const std::string name_low = to_lower_ascii(app.name);
    if (name_low == ql) return 0;
    if (name_low.rfind(ql, 0) == 0) return 1;
    size_t pos = name_low.find(ql);
    if (pos != std::string::npos) {
        char prev = name_low[pos - 1];
        bool word_boundary = (prev == ' ' || prev == '-' || prev == '_' || prev == '.' || prev == '(');
        return word_boundary ? 2 : 3;
    }
    if (contains_ci(app.target_path, ql) || contains_ci(app.lnk_path, ql)) {
        return 4;
    }
    return -1;
}

D2D1_COLOR_F file_kind_color(const FlyoutPalette& pal, const std::string& kind) {
    if (kind == "folder") return flyout_rgb(0xF59E0B, 0.95f);
    if (kind == "image") return flyout_rgb(0x22C55E, 0.95f);
    return pal.link;
}

bool is_featured_search_app(const std::string& name_low) {
    static const char* kPopular[] = {
        "whatsapp", "visual studio code", "antigravity", "chrome", "edge", "firefox", "brave",
        "file explorer", "settings", "terminal", "powershell", "spotify", "discord", "telegram",
        "steam", "calculator", "notepad", "paint", "photos", "microsoft store",
        "snipping tool", "task manager", "obsidian", "notion", "figma", "vlc", "obs", "postman"
    };
    for (const char* p : kPopular) {
        if (name_low.find(p) != std::string::npos) return true;
    }
    return false;
}

const char* search_kind_section_label_local(const std::string& kind) {
    if (kind == "app") return tr("APLIKASI", "APPS");
    if (kind == "file") return tr("BERKAS", "FILES");
    if (kind == "setting") return tr("PENGATURAN", "SETTINGS");
    return tr("WEB", "WEB");
}

struct SettingShortcut {
    const char* title;
    const char* keywords;
    const char* uri;
};

constexpr SettingShortcut kWindowsSettings[] = {
    { "Pengaturan Wi-Fi", "wifi network internet jaringan", "ms-settings:network-wifi" },
    { "Bluetooth & Perangkat", "bluetooth devices mouse headset audio", "ms-settings:bluetooth" },
    { "Tampilan & Layar", "display monitor brightness screen resolusi layar", "ms-settings:display" },
    { "Suara & Volume", "sound audio speaker mic volume mixer", "ms-settings:sound" },
    { "Personalisasi & Tema", "personalization theme wallpaper dark light warna", "ms-settings:personalization" },
    { "Aplikasi Terpasang", "apps installed uninstall program", "ms-settings:appsfeatures" },
    { "Daya & Baterai", "battery power sleep energy saver hemat", "ms-settings:powersleep" },
    { "Windows Update", "update patch upgrade keamanan", "ms-settings:windowsupdate" },
    { "Penyimpanan & Disk", "storage disk space cleanup drive", "ms-settings:storagesense" },
    { "Privasi & Keamanan", "privacy security camera mic izin", "ms-settings:privacy" },
    { "Waktu & Bahasa", "time language keyboard clock tanggal", "ms-settings:dateandtime" },
    { "Pengaturan Sistem", "system about info spesifikasi", "ms-settings:about" },
};

void draw_result_icon(FlyoutDrawCtx& ctx, const SearchResultEntry& e, const D2D1_RECT_F& r) {
    float cx = (r.left + r.right) * 0.5f;
    float cy = (r.top + r.bottom) * 0.5f;
    float sz = (r.bottom - r.top);
    if (e.kind == "app") {
        const std::string icon_key = !e.target.empty() ? e.target : e.id;
        flyout_draw_real_app_icon(ctx, r, icon_key, e.icon_data_url, e.target, 0, e.title, sz >= 40.0f ? 12.0f : 7.0f);
    } else if (e.kind == "file") {
        flyout_draw_chip(ctx, r, sz >= 40.0f ? 12.0f : 7.0f, false, false);
        flyout_draw_file_icon(ctx, cx, cy, sz * 0.55f, e.file_kind, file_kind_color(ctx.pal, e.file_kind));
    } else if (e.kind == "setting") {
        flyout_draw_chip(ctx, r, sz >= 40.0f ? 12.0f : 7.0f, false, false);
        flyout_draw_settings_icon(ctx, cx, cy, sz * 0.55f, ctx.pal.link);
    } else {
        flyout_draw_chip(ctx, r, sz >= 40.0f ? 12.0f : 7.0f, false, false);
        flyout_draw_globe_icon(ctx, cx, cy, sz * 0.55f, ctx.pal.link);
    }
}

} // namespace

bool is_search_flyout_floating_spotlight(SearchFlyoutStyle style) {
    return style == SearchFlyoutStyle::Spotlight || style == SearchFlyoutStyle::SpotlightSplit;
}

void compute_search_flyout_size(
    SearchFlyoutStyle style,
    const SearchFlyoutState& state,
    float& out_w,
    float& out_h
) {
    const bool idle = state.query.empty() && state.active_tab == "all";
    switch (style) {
        case SearchFlyoutStyle::Spotlight:
            out_w = 640.0f;
            out_h = idle ? 424.0f : 476.0f;
            return;
        case SearchFlyoutStyle::SpotlightSplit:
            out_w = 740.0f;
            out_h = idle ? 404.0f : 496.0f;
            return;
        case SearchFlyoutStyle::Compact:
            out_w = 500.0f;
            out_h = 540.0f;
            return;
        case SearchFlyoutStyle::Panel:
        default:
            out_w = 740.0f;
            out_h = 700.0f;
            return;
    }
}

void search_draw_result_icon(FlyoutDrawCtx& ctx, const SearchResultEntry& e, const D2D1_RECT_F& r) {
    draw_result_icon(ctx, e, r);
}

const char* search_kind_section_label(const std::string& kind) {
    return search_kind_section_label_local(kind);
}

D2D1_COLOR_F search_file_kind_color(const FlyoutPalette& pal, const std::string& kind) {
    return file_kind_color(pal, kind);
}

std::vector<const StartAppItem*> search_collect_featured_apps(const SearchFlyoutState& state, size_t max_count) {
    std::vector<const StartAppItem*> featured;
    featured.reserve(max_count);
    std::vector<std::string> seen_feat;
    seen_feat.reserve(max_count);
    auto try_add_feat = [&](const StartAppItem& cand) {
        std::string low = to_lower_ascii(cand.name);
        if (low.empty() || std::find(seen_feat.begin(), seen_feat.end(), low) != seen_feat.end()) return;
        seen_feat.push_back(low);
        featured.push_back(&cand);
    };
    for (const auto& app : state.all_apps) {
        if (featured.size() >= max_count) break;
        if (is_featured_search_app(to_lower_ascii(app.name))) {
            try_add_feat(app);
        }
    }
    for (const auto& app : state.all_apps) {
        if (featured.size() >= max_count) break;
        try_add_feat(app);
    }
    return featured;
}

void search_record_history_and_execute(
    SearchFlyoutState& state,
    const SearchResultEntry& e,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    if (!state.query.empty()) {
        state.history.erase(std::remove(state.history.begin(), state.history.end(), state.query), state.history.end());
        state.history.insert(state.history.begin(), state.query);
        if (state.history.size() > 6) state.history.resize(6);
    }
    if (e.kind == "app") {
        emit_action({ "search", "launch_app", e.id, e.target, 0.0, false, 0, 0 });
    } else if (e.kind == "file") {
        emit_action({ "search", "open_file", e.id, e.target, 0.0, false, 0, 0 });
    } else if (e.kind == "setting") {
        emit_action({ "search", "open_setting", e.id, e.target, 0.0, false, 0, 0 });
    } else {
        emit_action({ "search", "open_web", e.id, e.target, 0.0, false, 0, 0 });
    }
    close_flyout();
}

void search_draw_preview_pane(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    const std::vector<SearchResultEntry>& results,
    float prev_x,
    float body_top,
    float prev_w,
    float list_h,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    if (!results.empty()) {
        const auto& sel = results[static_cast<size_t>(state.selected_index)];
        const bool is_app = (sel.kind == "app");
        const bool is_file = (sel.kind == "file");
        const float card_h = is_app ? 290.0f : (is_file ? 250.0f : 194.0f);
        const float card_y = body_top + std::max(8.0f, (list_h - card_h) * 0.35f);
        const D2D1_RECT_F card_r = D2D1::RectF(prev_x, card_y, prev_x + prev_w, card_y + card_h);
        flyout_draw_card(ctx, card_r, 16.0f);

        const float isz = 52.0f;
        const float ix = prev_x + (prev_w - isz) * 0.5f;
        const float iy = card_y + 22.0f;
        draw_result_icon(ctx, sel, D2D1::RectF(ix, iy, ix + isz, iy + isz));

        flyout_draw_text(ctx, sel.title, D2D1::RectF(prev_x + 16.0f, iy + isz + 12.0f, prev_x + prev_w - 16.0f, iy + isz + 32.0f), 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
        std::string detail = sel.subtitle.empty() ? sel.target : sel.subtitle;
        flyout_draw_text(ctx, detail, D2D1::RectF(prev_x + 16.0f, iy + isz + 32.0f, prev_x + prev_w - 16.0f, iy + isz + 48.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted, DWRITE_TEXT_ALIGNMENT_CENTER);

        const float open_y = iy + isz + 64.0f;
        RectF open_r{ prev_x + 18.0f, open_y, prev_w - 36.0f, 36.0f };
        bool open_hov = (ctx.hovered_id == "search_preview_open");
        D2D1_COLOR_F btn_bg = ctx.pal.accent;
        if (open_hov) btn_bg.a = 0.90f;
        winrt::com_ptr<ID2D1SolidColorBrush> br_btn;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(btn_bg, br_btn.put())) && br_btn) {
            ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(open_r.x, open_r.y, open_r.x + open_r.width, open_r.y + open_r.height), 10.0f, 10.0f), br_btn.get());
        }
        flyout_draw_text(ctx, tr("Buka", "Open"), D2D1::RectF(open_r.x, open_r.y, open_r.x + open_r.width - 14.0f, open_r.y + open_r.height), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, ctx.pal.accent_text, DWRITE_TEXT_ALIGNMENT_CENTER);
        flyout_draw_external_link_icon(ctx, open_r.x + open_r.width * 0.5f + 22.0f, open_r.y + open_r.height * 0.5f, 11.0f, ctx.pal.accent_text);

        out_controls.push_back({
            "search_preview_open",
            open_r,
            false,
            false,
            [&state, emit_action, close_flyout, sel]() {
                search_record_history_and_execute(state, sel, emit_action, close_flyout);
            },
            nullptr,
            nullptr,
        });

        if (is_app || is_file) {
            const float sep_y = open_y + 50.0f;
            flyout_draw_separator(ctx, prev_x + 16.0f, prev_x + prev_w - 16.0f, sep_y);
            float ay = sep_y + 10.0f;
            std::string loc_p = !sel.location_path.empty() ? sel.location_path : sel.target;

            if (is_app) {
                RectF adm_r{ prev_x + 12.0f, ay, prev_w - 24.0f, 36.0f };
                if (ctx.hovered_id == "search_prev_admin") {
                    flyout_draw_row_bg(ctx, D2D1::RectF(adm_r.x, adm_r.y, adm_r.x + adm_r.width, adm_r.y + adm_r.height), 9.0f, false, true);
                }
                flyout_draw_shield_icon(ctx, adm_r.x + 16.0f, adm_r.y + 18.0f, 15.0f, ctx.pal.text);
                flyout_draw_text(ctx, tr("Jalankan sebagai admin", "Run as administrator"), D2D1::RectF(adm_r.x + 36.0f, adm_r.y, adm_r.x + adm_r.width - 8.0f, adm_r.y + 36.0f), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
                out_controls.push_back({
                    "search_prev_admin",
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
                ay += 40.0f;
            }

            RectF loc_r{ prev_x + 12.0f, ay, prev_w - 24.0f, 36.0f };
            if (ctx.hovered_id == "search_prev_loc") {
                flyout_draw_row_bg(ctx, D2D1::RectF(loc_r.x, loc_r.y, loc_r.x + loc_r.width, loc_r.y + loc_r.height), 9.0f, false, true);
            }
            flyout_draw_file_icon(ctx, loc_r.x + 16.0f, loc_r.y + 18.0f, 14.0f, "folder", ctx.pal.text);
            flyout_draw_text(ctx, tr("Buka lokasi file", "Open file location"), D2D1::RectF(loc_r.x + 36.0f, loc_r.y, loc_r.x + loc_r.width - 8.0f, loc_r.y + 36.0f), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
            out_controls.push_back({
                "search_prev_loc",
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
        }
    } else {
        flyout_draw_text(
            ctx,
            tr("Pilih item untuk melihat detailnya.", "Select an item to view details."),
            D2D1::RectF(prev_x, body_top + list_h * 0.45f, prev_x + prev_w, body_top + list_h * 0.45f + 24.0f),
            11.0f,
            DWRITE_FONT_WEIGHT_REGULAR,
            ctx.pal.text_muted,
            DWRITE_TEXT_ALIGNMENT_CENTER
        );
    }
}

std::vector<SearchResultEntry> build_search_results(const SearchFlyoutState& state) {
    std::vector<SearchResultEntry> results;
    std::string q = state.query;
    while (!q.empty() && std::isspace(static_cast<unsigned char>(q.front()))) q.erase(q.begin());
    while (!q.empty() && std::isspace(static_cast<unsigned char>(q.back()))) q.pop_back();
    const std::string ql = to_lower_ascii(q);

    const bool want_apps = (state.active_tab == "all" || state.active_tab == "apps");
    const bool want_docs = (state.active_tab == "all" || state.active_tab == "docs");
    const bool want_settings = (state.active_tab == "all" || state.active_tab == "settings");
    const bool want_web = (state.active_tab == "all" || state.active_tab == "web");

    if (want_apps) {
        size_t limit = (state.active_tab == "apps") ? 250 : 12;
        struct RankedApp {
            int score;
            std::string name_low;
            const StartAppItem* app;
        };
        std::vector<RankedApp> matches;
        matches.reserve(state.all_apps.size());
        for (const auto& app : state.all_apps) {
            int score = score_app_match(app, ql);
            if (score >= 0) {
                matches.push_back({ score, to_lower_ascii(app.name), &app });
            }
        }
        if (!ql.empty()) {
            std::stable_sort(matches.begin(), matches.end(), [](const RankedApp& a, const RankedApp& b) {
                if (a.score != b.score) return a.score < b.score;
                return a.name_low < b.name_low;
            });
        }
        size_t count = std::min(matches.size(), limit);
        for (size_t i = 0; i < count; ++i) {
            const auto& app = *matches[i].app;
            const bool is_shell_uwp = (app.lnk_path.size() >= 17)
                && (_strnicmp(app.lnk_path.c_str(), "shell:AppsFolder\\", 17) == 0);
            results.push_back({
                "app",
                app.id,
                app.name,
                tr("Aplikasi", "App"),
                !app.lnk_path.empty() ? app.lnk_path : app.target_path,
                "",
                app.icon_data_url,
                (is_shell_uwp || app.target_path.empty()) ? app.lnk_path : app.target_path,
            });
        }
    }

    if (want_docs) {
        size_t added = 0;
        for (const auto& f : state.recent_files) {
            if (contains_ci(f.name, ql) || contains_ci(f.folder, ql) || contains_ci(f.path, ql)) {
                std::string sub = f.folder.empty() ? f.path : (f.folder + " · " + f.relative_time);
                results.push_back({ "file", f.name, f.name, sub, f.path, f.kind, "", f.path });
                if (++added >= 12) break;
            }
        }
    }

    if (want_settings) {
        for (const auto& s : kWindowsSettings) {
            if (ql.empty() || contains_ci(s.title, ql) || contains_ci(s.keywords, ql)) {
                results.push_back({ "setting", s.uri, s.title, "Pengaturan Windows", s.uri, "" });
            }
        }
    }

    if (want_web && !q.empty()) {
        results.push_back({
            "web",
            "google_search",
            "Cari \"" + q + "\" di Google",
            "Pencarian Web",
            q,
            "",
        });
    } else if (state.active_tab == "web" && q.empty()) {
        results.push_back({
            "web",
            "google_home",
            "Buka Google di Browser",
            "Ketik kata kunci di atas untuk mencari di web",
            "",
            "",
        });
    }

    return results;
}

float draw_search_flyout(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    SearchFlyoutStyle style,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
) {
    if (style == SearchFlyoutStyle::Spotlight) {
        return draw_search_spotlight_layout(ctx, state, out_controls, emit_action, close_flyout);
    }
    if (style == SearchFlyoutStyle::SpotlightSplit) {
        return draw_search_spotlight_split_layout(ctx, state, out_controls, emit_action, close_flyout);
    }
    if (style == SearchFlyoutStyle::Compact) {
        return draw_search_compact_layout(ctx, state, out_controls, emit_action, close_flyout);
    }
    const float pad = 22.0f;
    const float x0 = pad;
    const float x1 = ctx.width - pad;
    const float w_inner = x1 - x0;

    // 1. Focused Search Input Pill
    const D2D1_RECT_F input_r = D2D1::RectF(x0, 20.0f, x1, 60.0f);
    const bool has_clear = !state.query.empty();
    flyout_draw_text_input(
        ctx,
        input_r,
        state.query,
        tr("Ketik untuk mencari aplikasi, berkas, pengaturan, atau web...", "Type to search apps, files, settings, or the web..."),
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

    // 2. Category Filter Tabs
    struct TabDef {
        const char* id;
        const char* label;
        float w;
    };
    const TabDef tabs[5] = {
        { "all", tr("Semua", "All"), 68.0f },
        { "apps", tr("Aplikasi", "Apps"), 76.0f },
        { "docs", tr("Dokumen", "Docs"), 84.0f },
        { "settings", tr("Pengaturan", "Settings"), 96.0f },
        { "web", "Web", 58.0f },
    };
    float tx = x0;
    const float ty = 72.0f;
    const float th = 28.0f;
    for (int i = 0; i < 5; ++i) {
        const auto& tb = tabs[i];
        RectF tr{ tx, ty, tb.w, th };
        std::string cid = std::string("search_tab_") + tb.id;
        bool active = (state.active_tab == tb.id);
        bool hov = (ctx.hovered_id == cid);
        if (active) {
            winrt::com_ptr<ID2D1SolidColorBrush> br;
            if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.accent, br.put())) && br) {
                ctx.dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 14.0f, 14.0f), br.get());
            }
        } else {
            flyout_draw_chip(ctx, D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 14.0f, hov, ctx.pressed_id == cid);
        }
        flyout_draw_text(
            ctx,
            tb.label,
            D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height),
            11.5f,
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

    const float body_top = 122.0f;
    const float body_bottom = ctx.height - 20.0f;
    flyout_draw_separator(ctx, x0, x1, 112.0f);

    // 3. Mode A: Default Overview (empty query + "all" tab)
    if (state.query.empty() && state.active_tab == "all") {
        const float left_w = std::floor(w_inner * 0.56f);
        const float sep_x = x0 + left_w + 14.0f;
        const float right_x = sep_x + 14.0f;
        const float right_w = x1 - right_x;

        // Vertical divider
        winrt::com_ptr<ID2D1SolidColorBrush> sep_br;
        if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.separator, sep_br.put())) && sep_br) {
            ctx.dc->DrawLine(D2D1::Point2F(sep_x, body_top + 4.0f), D2D1::Point2F(sep_x, body_bottom - 4.0f), sep_br.get(), 1.0f);
        }

        // Left (Primary): Featured Apps 3x3 Grid
        float ay = body_top + 2.0f;
        flyout_draw_text(ctx, tr("APLIKASI", "APPS"), D2D1::RectF(x0 + 2.0f, ay, x0 + left_w, ay + 18.0f), 10.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
        ay += 26.0f;

        auto featured = search_collect_featured_apps(state, 9);

        const float gap = 12.0f;
        const float tile_w = (left_w - gap * 2.0f) / 3.0f;
        const float tile_h = 98.0f;
        for (size_t i = 0; i < featured.size(); ++i) {
            const auto& app = *featured[i];
            int row = static_cast<int>(i / 3);
            int col = static_cast<int>(i % 3);
            float tx0 = x0 + static_cast<float>(col) * (tile_w + gap);
            float ty0 = ay + static_cast<float>(row) * (tile_h + gap);
            RectF tr{ tx0, ty0, tile_w, tile_h };
            std::string cid = "search_top_" + std::to_string(i);
            flyout_draw_card(ctx, D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 14.0f);
            if (ctx.hovered_id == cid) {
                flyout_draw_row_bg(ctx, D2D1::RectF(tr.x, tr.y, tr.x + tr.width, tr.y + tr.height), 14.0f, false, true);
            }
            const float isz = 36.0f;
            const float ix = tx0 + (tile_w - isz) * 0.5f;
            const float iy = ty0 + 18.0f;
            const bool is_shell_uwp = (app.lnk_path.size() >= 17)
                && (_strnicmp(app.lnk_path.c_str(), "shell:AppsFolder\\", 17) == 0);
            const std::string icon_path = (is_shell_uwp || app.target_path.empty()) ? app.lnk_path : app.target_path;
            const std::string icon_key = !icon_path.empty() ? icon_path : app.id;
            flyout_draw_real_app_icon(ctx, D2D1::RectF(ix, iy, ix + isz, iy + isz), icon_key, app.icon_data_url, icon_path, 0, app.name, 9.5f);
            flyout_draw_text(
                ctx,
                app.name,
                D2D1::RectF(tx0 + 6.0f, iy + isz + 8.0f, tx0 + tile_w - 6.0f, ty0 + tile_h - 8.0f),
                11.5f,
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

        // Right (Secondary): Recent Files first, then Search History
        float ry = body_top + 2.0f;
        flyout_draw_text(ctx, tr("BERKAS TERBARU", "RECENT FILES"), D2D1::RectF(right_x + 2.0f, ry, x1, ry + 18.0f), 10.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
        ry += 24.0f;
        size_t rlim = std::min<size_t>(state.recent_files.size(), 5);
        for (size_t i = 0; i < rlim; ++i) {
            if (ry + 44.0f > body_bottom - 104.0f) break;
            const auto& f = state.recent_files[i];
            RectF fr{ right_x, ry, right_w, 44.0f };
            std::string cid = "search_rec_" + std::to_string(i);
            if (ctx.hovered_id == cid) {
                flyout_draw_row_bg(ctx, D2D1::RectF(fr.x, fr.y, fr.x + fr.width, fr.y + fr.height), 10.0f, false, true);
            }
            const float fcy = fr.y + fr.height * 0.5f;
            flyout_draw_chip(ctx, D2D1::RectF(fr.x + 7.0f, fcy - 14.0f, fr.x + 35.0f, fcy + 14.0f), 7.0f, false, false);
            flyout_draw_file_icon(ctx, fr.x + 21.0f, fcy, 14.5f, f.kind, file_kind_color(ctx.pal, f.kind));
            flyout_draw_text(ctx, f.name, D2D1::RectF(fr.x + 44.0f, fcy - 15.0f, fr.x + fr.width - 8.0f, fcy + 1.0f), 11.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
            flyout_draw_text(ctx, f.folder.empty() ? f.relative_time : f.folder, D2D1::RectF(fr.x + 44.0f, fcy + 1.0f, fr.x + fr.width - 8.0f, fcy + 15.0f), 10.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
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
            ry += 48.0f;
        }

        ry += 14.0f;
        if (ry + 54.0f <= body_bottom) {
            flyout_draw_text(ctx, tr("RIWAYAT PENCARIAN", "SEARCH HISTORY"), D2D1::RectF(right_x + 2.0f, ry, x1, ry + 18.0f), 10.0f, DWRITE_FONT_WEIGHT_BOLD, ctx.pal.text_muted);
            ry += 24.0f;
            if (state.history.empty()) {
                flyout_draw_text(ctx, tr("Belum ada riwayat pencarian.", "No search history yet."), D2D1::RectF(right_x + 2.0f, ry, x1, ry + 22.0f), 11.0f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);
            } else {
                size_t hlim = std::min<size_t>(state.history.size(), 3);
                for (size_t i = 0; i < hlim; ++i) {
                    if (ry + 32.0f > body_bottom) break;
                    const std::string& hq = state.history[i];
                    RectF hr{ right_x, ry, right_w, 32.0f };
                    std::string cid = "search_hist_" + std::to_string(i);
                    if (ctx.hovered_id == cid) {
                        flyout_draw_row_bg(ctx, D2D1::RectF(hr.x, hr.y, hr.x + hr.width, hr.y + hr.height), 9.0f, false, true);
                    }
                    flyout_draw_clock_icon(ctx, hr.x + 16.0f, hr.y + 16.0f, 13.0f, ctx.pal.text_muted);
                    flyout_draw_text(ctx, hq, D2D1::RectF(hr.x + 36.0f, hr.y, hr.x + hr.width - 8.0f, hr.y + hr.height), 11.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text);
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
                    ry += 35.0f;
                }
            }
        }
        draw_flyout_item_context_menu(ctx, state.ctx_menu, "search", out_controls, emit_action, close_flyout);
        return 0.0f;
    }

    // 4. Mode B: Filtered / Query Results (7 cols list | 5 cols preview card)
    auto results = build_search_results(state);
    if (!results.empty()) {
        state.selected_index = std::clamp(state.selected_index, 0, static_cast<int>(results.size()) - 1);
    } else {
        state.selected_index = 0;
    }

    const float list_w = std::floor(w_inner * 0.56f);
    const float sep_x = x0 + list_w + 14.0f;
    const float prev_x = sep_x + 14.0f;
    const float prev_w = x1 - prev_x;

    winrt::com_ptr<ID2D1SolidColorBrush> sep_br;
    if (SUCCEEDED(ctx.dc->CreateSolidColorBrush(ctx.pal.separator, sep_br.put())) && sep_br) {
        ctx.dc->DrawLine(D2D1::Point2F(sep_x, body_top + 4.0f), D2D1::Point2F(sep_x, body_bottom - 4.0f), sep_br.get(), 1.0f);
    }

    auto execute_entry = [&state, emit_action, close_flyout](const SearchResultEntry& e) {
        search_record_history_and_execute(state, e, emit_action, close_flyout);
    };

    // Left scrollable list
    const float list_h = std::max(80.0f, body_bottom - body_top);
    ctx.dc->PushAxisAlignedClip(D2D1::RectF(x0 - 2.0f, body_top, x0 + list_w + 2.0f, body_bottom), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float max_scroll = 0.0f;
    if (results.empty()) {
        flyout_draw_text(
            ctx,
            tr("Tidak ada hasil yang cocok.", "No matching results."),
            D2D1::RectF(x0, body_top + 60.0f, x0 + list_w, body_top + 90.0f),
            12.0f,
            DWRITE_FONT_WEIGHT_REGULAR,
            ctx.pal.text_muted,
            DWRITE_TEXT_ALIGNMENT_CENTER
        );
    } else {
        const float row_h = 50.0f;
        const float row_gap = 6.0f;
        const bool show_sections = (state.active_tab == "all");
        std::string prev_kind;
        float cy = body_top + 4.0f - ctx.scroll_y;
        for (size_t i = 0; i < results.size(); ++i) {
            const auto& e = results[i];
            if (show_sections && e.kind != prev_kind) {
                if (!prev_kind.empty()) {
                    cy += 10.0f;
                }
                if (cy + 18.0f >= body_top && cy <= body_bottom) {
                    flyout_draw_text(
                        ctx,
                        search_kind_section_label(e.kind),
                        D2D1::RectF(x0 + 4.0f, cy, x0 + list_w - 4.0f, cy + 18.0f),
                        10.0f,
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
                const float rcy = rr.y + row_h * 0.5f;
                draw_result_icon(ctx, e, D2D1::RectF(rr.x + 12.0f, rcy - 14.0f, rr.x + 40.0f, rcy + 14.0f));
                flyout_draw_text(ctx, e.title, D2D1::RectF(rr.x + 52.0f, rcy - 17.0f, rr.x + rr.width - 12.0f, rcy + 1.0f), 12.5f, DWRITE_FONT_WEIGHT_MEDIUM, ctx.pal.text);
                flyout_draw_text(ctx, e.subtitle, D2D1::RectF(rr.x + 52.0f, rcy + 1.0f, rr.x + rr.width - 12.0f, rcy + 16.0f), 10.5f, DWRITE_FONT_WEIGHT_REGULAR, ctx.pal.text_muted);

                float hit_top = std::max(rr.y, body_top);
                float hit_bot = std::min(rr.y + rr.height, body_bottom);
                if (hit_bot > hit_top) {
                    int idx_copy = static_cast<int>(i);
                    out_controls.push_back({
                        cid,
                        RectF{ rr.x, hit_top, rr.width, hit_bot - hit_top },
                        false,
                        true,
                        [&state, execute_entry, e, idx_copy]() {
                            state.ctx_menu.visible = false;
                            state.selected_index = idx_copy;
                            execute_entry(e);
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

    search_draw_preview_pane(ctx, state, results, prev_x, body_top, prev_w, list_h, out_controls, emit_action, close_flyout);

    draw_flyout_item_context_menu(ctx, state.ctx_menu, "search", out_controls, emit_action, close_flyout);

    return max_scroll;
}

} // namespace gili
