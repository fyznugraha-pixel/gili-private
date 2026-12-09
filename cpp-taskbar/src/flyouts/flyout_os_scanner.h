#pragma once

#include "flyouts/flyout_start.h"
#include "flyouts/flyout_types.h"

#include <string>
#include <vector>

namespace gili {

std::string query_windows_username();
std::vector<StartAppItem> scan_windows_start_apps(size_t max_count = 64);
std::vector<RecentFileData> scan_windows_recent_files(size_t max_count = 10);
bool execute_native_flyout_os_action(const FlyoutActionEvent& ev);

} // namespace gili
