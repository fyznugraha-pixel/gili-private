#pragma once

#include "flyouts/flyout_types.h"
#include "flyouts/flyout_ui.h"

#include <functional>
#include <string>
#include <vector>

namespace gili {

struct NotificationCardData {
    std::string id;
    std::string app_name;
    std::string aumid;
    std::string title;
    std::string body;
    std::string time_str;
};

struct NotifCalendarFlyoutState {
    std::vector<NotificationCardData> notifications;
    bool dnd_active = false;
    bool confirm_clear_all = false;
    bool calendar_collapsed = false;
    int view_month_offset = 0;

    // Built-in Focus Session Bar
    int focus_minutes = 30;
    bool focus_running = false;
    int focus_seconds_left = 1800;
};

float draw_notif_calendar_flyout(
    FlyoutDrawCtx& ctx,
    NotifCalendarFlyoutState& state,
    std::vector<FlyoutHitControl>& out_controls,
    const std::function<void(const FlyoutActionEvent&)>& emit_action,
    const std::function<void()>& close_flyout
);

} // namespace gili
