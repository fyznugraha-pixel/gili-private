#include "win32/monitor_manager.h"

#include <Windows.h>
#include <ShellScalingApi.h>
#include <algorithm>

namespace gili {

namespace {

std::string wide_to_utf8(const wchar_t* ws) {
    if (!ws || !*ws) return {};
    int wlen = static_cast<int>(std::wcslen(ws));
    int len = WideCharToMultiByte(CP_UTF8, 0, ws, wlen, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    int written = WideCharToMultiByte(CP_UTF8, 0, ws, wlen, out.data(), len, nullptr, nullptr);
    if (written <= 0) return {};
    out.resize(static_cast<size_t>(written));
    return out;
}

struct EnumContext {
    std::vector<MonitorDescriptor> monitors;
};

BOOL CALLBACK monitor_enum_proc(HMONITOR hmon, HDC, LPRECT, LPARAM lparam) {
    auto* ctx = reinterpret_cast<EnumContext*>(lparam);
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hmon, &mi)) return TRUE;

    UINT dpi_x = 96;
    UINT dpi_y = 96;
    if (FAILED(GetDpiForMonitor(hmon, MDT_EFFECTIVE_DPI, &dpi_x, &dpi_y))) {
        dpi_x = 96;
    }

    MonitorDescriptor d{};
    d.device_name = wide_to_utf8(mi.szDevice);
    d.is_primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
    d.bounds = RectI{ mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right, mi.rcMonitor.bottom };
    d.work_area = RectI{ mi.rcWork.left, mi.rcWork.top, mi.rcWork.right, mi.rcWork.bottom };
    d.dpi_scale = std::max(1.0f, static_cast<float>(dpi_x) / 96.0f);
    ctx->monitors.push_back(std::move(d));
    return TRUE;
}

} // namespace

std::vector<MonitorDescriptor> enumerate_monitors() {
    EnumContext ctx{};
    EnumDisplayMonitors(nullptr, nullptr, monitor_enum_proc, reinterpret_cast<LPARAM>(&ctx));

    // Keep primary monitor at index 0, then deterministic left-to-right order
    std::stable_sort(ctx.monitors.begin(), ctx.monitors.end(), [](const MonitorDescriptor& a, const MonitorDescriptor& b) {
        if (a.is_primary != b.is_primary) return a.is_primary;
        if (a.bounds.left != b.bounds.left) return a.bounds.left < b.bounds.left;
        return a.bounds.top < b.bounds.top;
    });

    for (size_t i = 0; i < ctx.monitors.size(); ++i) {
        ctx.monitors[i].index = static_cast<int>(i);
        ctx.monitors[i].id = ctx.monitors[i].is_primary
            ? "primary"
            : ("monitor-" + std::to_string(i));
    }
    return ctx.monitors;
}

std::vector<MonitorDescriptor> select_target_monitors(
    const std::vector<MonitorDescriptor>& all_monitors,
    const std::string& monitor_id
) {
    if (all_monitors.empty()) return {};
    if (monitor_id.empty() || monitor_id == "all") {
        return all_monitors;
    }
    if (monitor_id == "primary") {
        for (const auto& m : all_monitors) {
            if (m.is_primary) return { m };
        }
        return { all_monitors.front() };
    }
    for (const auto& m : all_monitors) {
        if (m.id == monitor_id || m.device_name == monitor_id) {
            return { m };
        }
    }
    return { all_monitors.front() };
}

} // namespace gili
