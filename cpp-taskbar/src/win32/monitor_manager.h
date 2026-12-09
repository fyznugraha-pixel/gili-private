#pragma once

#include "core/types.h"

#include <string>
#include <vector>

namespace gili {

std::vector<MonitorDescriptor> enumerate_monitors();
std::vector<MonitorDescriptor> select_target_monitors(
    const std::vector<MonitorDescriptor>& all_monitors,
    const std::string& monitor_id
);

} // namespace gili
