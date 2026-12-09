#pragma once

#include "core/dock_items.h"
#include "core/dock_modules.h"
#include "core/json_lite.h"
#include "core/types.h"
#include "flyouts/flyout_types.h"

#include <optional>
#include <string>
#include <vector>

namespace gili {

enum class IncomingMsgType {
    Unknown,
    ConfigSync,
    AppsSync,
    TelemetrySync,
    ModulesSync,
    AudioSpectrum,
    WindowState,
    FlyoutData,
    FlyoutToggle,
    FlyoutClose,
    PopoverStoreSync,
    NotchConfigSync,
    NotchDataSync,
    NotchToastEvent,
    NotchControlCmd,
    StandbyOpen,
    StandbyClose,
    StandbyConfigSync,
    StandbyDataSync,
    StandbyDeepEco,
    Ping,
    Shutdown,
};

struct NotchActionEvent {
    std::string action;
    std::string id;
    std::string extra;
    double value = 0.0;
    bool flag = false;
    uint32_t pid = 0;
    JsonValue payload;
};

struct IncomingMessage {
    IncomingMsgType type = IncomingMsgType::Unknown;
    NavbarConfig config;
    std::vector<DockAppItem> apps;
    SystemTrayTelemetry telemetry;
    std::vector<ModuleSnapshot> modules;
    AudioSpectrumState audio_spectrum;
    std::string monitor_id;
    DockWindowRuntimeState window_state;
    std::string flyout_target;
    JsonValue flyout_data;
    JsonValue notch_payload;
    JsonValue standby_payload;
    int64_t ping_seq = 0;
};

struct PreviewSlotSpec {
    int64_t hwnd = 0;
    int32_t x = 0;
    int32_t y = 0;
    int32_t width = 0;
    int32_t height = 0;
};

NavbarConfig parse_navbar_config_json(const JsonValue& cfg_obj, const JsonValue* notch_obj = nullptr);
std::optional<IncomingMessage> parse_incoming_message(const std::string& line);

std::string build_hello_message(uint32_t pid, const std::vector<MonitorDescriptor>& monitors);
std::string build_pong_message(int64_t seq);
std::string build_bounds_sync_message(
    const MonitorDescriptor& mon,
    const std::string& label,
    const NavbarConfig& cfg,
    float dock_w_css,
    float dock_h_css
);
std::string build_flyout_trigger_message(
    const std::string& target,
    const std::string& monitor_id,
    const RectF& trigger_rect,
    DockPosition pos
);
std::string build_app_action_message(
    const std::string& action,
    const DockAppItem& app,
    int64_t hwnd,
    const RectF& anchor_rect,
    DockPosition pos
);
std::string build_reorder_apps_message(const std::vector<std::string>& ordered_ids);
std::string build_module_action_message(
    const std::string& module_id,
    const std::string& action,
    const std::string& monitor_id,
    const RectF& trigger_rect,
    DockPosition pos
);
std::string build_reorder_modules_message(const std::vector<ModuleSlotConfig>& modules);
std::string build_preview_sync_message(const std::vector<PreviewSlotSpec>& slots);
std::string build_preview_clear_message();
std::string build_flyout_request_data_message(const std::string& target);
std::string build_flyout_visibility_message(bool open, const std::string& target);
std::string build_flyout_action_message(const FlyoutActionEvent& ev);
std::string build_popover_store_save_message(const JsonValue& store_obj);
std::string build_notch_action_message(const NotchActionEvent& ev);

const char* dock_position_to_str(DockPosition pos);
const char* dock_shape_to_str(DockShape shape);

} // namespace gili
