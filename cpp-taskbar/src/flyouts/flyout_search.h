#pragma once

#include "flyouts/flyout_start.h"
#include "flyouts/flyout_types.h"
#include "flyouts/flyout_ui.h"

#include <functional>
#include <string>
#include <vector>

namespace gili {

struct SearchResultEntry {
    std::string kind; // "app" | "file" | "setting" | "web"
    std::string id;
    std::string title;
    std::string subtitle;
    std::string target;
    std::string file_kind;
    std::string icon_data_url;
    std::string location_path; // resolved .exe / .lnk / file path for Open file location
};

struct SearchFlyoutState {
    std::string query;
    std::string active_tab = "all"; // "all" | "apps" | "docs" | "settings" | "web"
    int selected_index = 0;
    bool caret_visible = true;
    std::vector<StartAppItem> all_apps;
    std::vector<RecentFileData> recent_files;
    std::vector<std::string> history;
    FlyoutItemContextMenu ctx_menu;
};

std::vector<SearchResultEntry> build_search_results(const SearchFlyoutState& state);

bool is_search_flyout_floating_spotlight(SearchFlyoutStyle style);

void compute_search_flyout_size(
    SearchFlyoutStyle style,
    const SearchFlyoutState& state,
    float& out_w,
    float& out_h
);

// Shared helpers for modular search layout renderers
void search_draw_result_icon(FlyoutDrawCtx& ctx, const SearchResultEntry& e, const D2D1_RECT_F& r);
const char* search_kind_section_label(const std::string& kind);
D2D1_COLOR_F search_file_kind_color(const FlyoutPalette& pal, const std::string& kind);
std::vector<const StartAppItem*> search_collect_featured_apps(const SearchFlyoutState& state, size_t max_count);
void search_record_history_and_execute(
    SearchFlyoutState& state,
    const SearchResultEntry& e,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
);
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
);

float draw_search_flyout(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    SearchFlyoutStyle style,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
);

} // namespace gili
