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

float draw_search_flyout(
    FlyoutDrawCtx& ctx,
    SearchFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
);

} // namespace gili
