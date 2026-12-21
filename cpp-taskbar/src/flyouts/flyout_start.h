#pragma once

#include "flyouts/flyout_types.h"
#include "flyouts/flyout_ui.h"

#include <functional>
#include <string>
#include <vector>

namespace gili {

struct StartAppItem {
    std::string id;
    std::string name;
    std::string lnk_path;
    std::string target_path;
    std::string arguments;
    std::string icon_data_url;
};

struct RecentFileData {
    std::string name;
    std::string path;
    std::string folder;
    std::string kind; // "folder" | "code" | "image" | "doc"
    std::string relative_time;
};

struct FlyoutItemContextMenu {
    bool visible = false;
    float anchor_x = 0.0f;
    float anchor_y = 0.0f;
    std::string kind; // "app" | "file"
    std::string id;
    std::string title;
    std::string launch_path; // .lnk or .exe or file path
    std::string target_path; // resolved target path for Open file location / Copy path
};

struct StartFlyoutState {
    std::string username = "Pengguna Windows";
    std::vector<StartAppItem> pinned_apps;
    std::vector<RecentFileData> recent_files;
    bool show_power_menu = false;
    std::string confirm_power; // "" | "restart" | "shutdown"
    FlyoutItemContextMenu ctx_menu;
};

void draw_flyout_item_context_menu(
    FlyoutDrawCtx& ctx,
    FlyoutItemContextMenu& menu,
    const std::string& action_target,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
);

void compute_start_flyout_size(StartMenuStyle style, float& out_w, float& out_h);

float draw_start_flyout(
    FlyoutDrawCtx& ctx,
    StartFlyoutState& state,
    StartMenuStyle style,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void(const std::string& initial_tab, const std::string& initial_query)>& open_search,
    const std::function<void()>& close_flyout
);

} // namespace gili
