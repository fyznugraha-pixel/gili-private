#pragma once

#include "core/dock_items.h"

#include <cstdint>
#include <vector>

namespace gili {

// Standalone Win32 enumerators used only in --standalone preview mode when Rust IPC is absent.
std::vector<DockAppItem> enumerate_standalone_dock_apps();
SystemTrayTelemetry query_standalone_telemetry();

void standalone_launch_app(const DockAppItem& app);
void standalone_activate_or_toggle_window(int64_t hwnd);
void standalone_close_window(int64_t hwnd);

} // namespace gili
