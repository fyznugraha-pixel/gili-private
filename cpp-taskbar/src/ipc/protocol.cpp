#include "ipc/protocol.h"
#include "core/i18n.h"

#include <algorithm>

namespace gili {

namespace {

DockShape parse_shape(const std::string& s) {
    if (s == "anchored") return DockShape::Anchored;
    if (s == "fullWidth") return DockShape::FullWidth;
    return DockShape::Floating;
}

DockPosition parse_position(const std::string& s) {
    if (s == "top") return DockPosition::Top;
    if (s == "left") return DockPosition::Left;
    if (s == "right") return DockPosition::Right;
    return DockPosition::Bottom;
}

FullWidthAlign parse_fw_align(const std::string& s) {
    if (s == "left") return FullWidthAlign::Left;
    if (s == "right") return FullWidthAlign::Right;
    return FullWidthAlign::Center;
}

DockStyle parse_style(const std::string& s) {
    if (s == "solid") return DockStyle::Solid;
    if (s == "followNotch") return DockStyle::FollowNotch;
    return DockStyle::Liquid;
}

DockBackground parse_background(const std::string& s) {
    if (s == "followNotch") return DockBackground::FollowNotch;
    if (s == "custom") return DockBackground::Custom;
    return DockBackground::Black;
}

IconSpacing parse_icon_spacing(const std::string& s) {
    if (s == "roomy") return IconSpacing::Roomy;
    if (s == "normal") return IconSpacing::Normal;
    return IconSpacing::Tight;
}

std::vector<DockAppItem> parse_apps_array(const JsonValue* arr_val) {
    std::vector<DockAppItem> out;
    if (!arr_val || !arr_val->is_array()) return out;
    for (const auto& item : arr_val->as_array()) {
        if (!item.is_object()) continue;
        DockAppItem app{};
        app.id = item.get_string("id", "");
        if (app.id.empty()) continue;
        app.name = item.get_string("name", app.id);
        app.exe_name = item.get_string("exe", item.get_string("exeName", item.get_string("exe_name", "")));
        app.lnk_path = item.get_string("lnkPath", item.get_string("lnk_path", ""));
        app.target_path = item.get_string("targetPath", item.get_string("target_path", ""));
        app.arguments = item.get_string("arguments", "");
        app.icon_data_url = item.get_string("iconDataUrl", item.get_string("iconPng", item.get_string("icon_base64", item.get_string("icon", ""))));
        app.is_curated_icon = item.get_bool("isCuratedIcon", false);
        app.is_pinned = item.get_bool("isPinned", false);
        app.is_running = item.get_bool("isRunning", false);
        app.is_active = item.get_bool("isActive", false);

        if (const auto* wins = item.get("windows"); wins && wins->is_array()) {
            for (const auto& w : wins->as_array()) {
                if (!w.is_object()) continue;
                DockAppWindow dw{};
                dw.hwnd = static_cast<int64_t>(w.get_number("hwnd", 0.0));
                dw.title = w.get_string("title", app.name);
                dw.is_active = w.get_bool("isActive", false);
                dw.is_minimized = w.get_bool("isMinimized", false);
                if (dw.hwnd != 0) app.windows.push_back(std::move(dw));
            }
        }
        out.push_back(std::move(app));
    }
    return out;
}

} // namespace

const char* dock_position_to_str(DockPosition pos) {
    switch (pos) {
        case DockPosition::Top: return "top";
        case DockPosition::Left: return "left";
        case DockPosition::Right: return "right";
        case DockPosition::Bottom:
        default: return "bottom";
    }
}

const char* dock_shape_to_str(DockShape shape) {
    switch (shape) {
        case DockShape::Anchored: return "anchored";
        case DockShape::FullWidth: return "fullWidth";
        case DockShape::Floating:
        default: return "floating";
    }
}

NavbarConfig parse_navbar_config_json(const JsonValue& cfg_obj, const JsonValue* notch_obj) {
    NavbarConfig cfg{};
    cfg.enabled = cfg_obj.get_bool("enabled", cfg.enabled);
    cfg.hide_windows_taskbar = cfg_obj.get_bool("hideWindowsTaskbar", cfg.hide_windows_taskbar);
    cfg.shape = parse_shape(cfg_obj.get_string("shape", "floating"));
    cfg.full_width_align = parse_fw_align(cfg_obj.get_string("fullWidthAlign", "center"));
    cfg.position = parse_position(cfg_obj.get_string("position", "bottom"));
    cfg.monitor_id = cfg_obj.get_string("monitorId", "all");

    cfg.corner_radius = std::clamp(static_cast<float>(cfg_obj.get_number("cornerRadius", 15.0)), 0.0f, 30.0f);
    cfg.distance_from_edge = std::clamp(static_cast<float>(cfg_obj.get_number("distanceFromEdge", 14.0)), 0.0f, 40.0f);
    cfg.taskbar_height = std::clamp(static_cast<float>(cfg_obj.get_number("taskbarHeight", 48.0)), 36.0f, 64.0f);
    cfg.icon_size = std::clamp(static_cast<float>(cfg_obj.get_number("iconSize", 40.0)), 24.0f, cfg.taskbar_height - 4.0f);

    cfg.icon_spacing = parse_icon_spacing(cfg_obj.get_string("iconSpacing", "tight"));
    cfg.module_gap = std::clamp(static_cast<float>(cfg_obj.get_number("moduleGap", 4.0)), 0.0f, 24.0f);
    cfg.module_apps_gap = std::clamp(static_cast<float>(cfg_obj.get_number("moduleAppsGap", 8.0)), 0.0f, 32.0f);

    cfg.style = parse_style(cfg_obj.get_string("style", "solid"));
    cfg.background = parse_background(cfg_obj.get_string("background", "black"));
    cfg.custom_color = cfg_obj.get_string("customColor", "");
    cfg.accent = cfg_obj.get_string("accent", "#3882F6");
    cfg.opacity = std::clamp(static_cast<float>(cfg_obj.get_number("opacity", 100.0)), 20.0f, 100.0f);
    cfg.blur = std::clamp(static_cast<float>(cfg_obj.get_number("blur", 68.0)), 0.0f, 100.0f);

    cfg.module_style = cfg_obj.get_string("moduleStyle", "colorful");
    cfg.module_custom_color = cfg_obj.get_string("moduleCustomColor", "#1d4ed8");
    cfg.icon_theme = cfg_obj.get_string("iconTheme", "fluent");

    cfg.auto_hide = cfg_obj.get_bool("autoHide", false);
    cfg.auto_hide_mode = (cfg_obj.get_string("autoHideMode", "normal") == "maxsize")
        ? AutoHideMode::MaxSize
        : AutoHideMode::Normal;
    cfg.genie_animation = cfg_obj.get_string("windowAnimation", "genie") != "normal";
    cfg.use_gili_start = cfg_obj.get_bool("useGiliStart", false);
    {
        const std::string sm = cfg_obj.get_string("startMenuStyle", "classic");
        if (sm == "launchpad") cfg.start_menu_style = StartMenuStyle::Launchpad;
        else if (sm == "dual_pane") cfg.start_menu_style = StartMenuStyle::DualPane;
        else if (sm == "compact") cfg.start_menu_style = StartMenuStyle::Compact;
        else cfg.start_menu_style = StartMenuStyle::Classic;
    }
    {
        const std::string si = cfg_obj.get_string("startIconStyle", "windows11");
        if (si == "monochrome") cfg.start_icon_style = StartIconStyle::Monochrome;
        else if (si == "classic") cfg.start_icon_style = StartIconStyle::Classic;
        else if (si == "win7_orb" || si == "orb") cfg.start_icon_style = StartIconStyle::Win7Orb;
        else if (si == "win_retro" || si == "gili") cfg.start_icon_style = StartIconStyle::WinRetro;
        else if (si == "win_accent" || si == "ribbon") cfg.start_icon_style = StartIconStyle::WinAccent;
        else if (si == "win_outline" || si == "compass") cfg.start_icon_style = StartIconStyle::WinOutline;
        else if (si == "aurora_tile") cfg.start_icon_style = StartIconStyle::AuroraTile;
        else if (si == "win_bloom" || si == "prism") cfg.start_icon_style = StartIconStyle::WinBloom;
        else if (si == "win_pearl" || si == "rings") cfg.start_icon_style = StartIconStyle::WinPearl;
        else if (si == "win_metro" || si == "hex_core") cfg.start_icon_style = StartIconStyle::WinMetro;
        else if (si == "grid") cfg.start_icon_style = StartIconStyle::Grid;
        else cfg.start_icon_style = StartIconStyle::Windows11;
    }
    {
        const std::string sb = cfg_obj.get_string("searchButtonStyle", "icon");
        if (sb == "pill") cfg.search_button_style = SearchButtonStyle::Pill;
        else if (sb == "spotlight") cfg.search_button_style = SearchButtonStyle::Spotlight;
        else if (sb == "circle") cfg.search_button_style = SearchButtonStyle::Circle;
        else cfg.search_button_style = SearchButtonStyle::Icon;
    }
    cfg.use_gili_search = cfg_obj.get_bool("useGiliSearch", false);
    {
        const std::string sf = cfg_obj.get_string("searchFlyoutStyle", "panel");
        if (sf == "spotlight") cfg.search_flyout_style = SearchFlyoutStyle::Spotlight;
        else if (sf == "spotlight_split") cfg.search_flyout_style = SearchFlyoutStyle::SpotlightSplit;
        else if (sf == "compact") cfg.search_flyout_style = SearchFlyoutStyle::Compact;
        else cfg.search_flyout_style = SearchFlyoutStyle::Panel;
    }
    cfg.use_gili_quick_settings = cfg_obj.get_bool("useGiliQuickSettings", false);
    {
        const std::string qs = cfg_obj.get_string("quickSettingsStyle", "classic");
        if (qs == "bento") cfg.quick_settings_style = QuickSettingsStyle::Bento;
        else if (qs == "compact") cfg.quick_settings_style = QuickSettingsStyle::Compact;
        else if (qs == "deck") cfg.quick_settings_style = QuickSettingsStyle::Deck;
        else cfg.quick_settings_style = QuickSettingsStyle::Classic;
    }
    cfg.use_gili_volume_output = cfg_obj.get_bool("useGiliVolumeOutput", false);
    cfg.use_gili_notifications_calendar = cfg_obj.get_bool("useGiliNotificationsCalendar", false);
    cfg.use_gili_tray = cfg_obj.get_bool("useGiliTray", false);
    cfg.window_previews = cfg_obj.get_bool("windowPreviews", true);
    cfg.magnify = cfg_obj.get_bool("magnify", true);
    cfg.app_labels = cfg_obj.get_bool("appLabels", false);
    cfg.clock_24h = cfg_obj.get_bool("clock24h", true);
    {
        const std::string cs = cfg_obj.get_string("clockStyle", "stacked");
        if (cs == "inline") cfg.clock_style = ClockDisplayStyle::Inline;
        else if (cs == "clock_only") cfg.clock_style = ClockDisplayStyle::ClockOnly;
        else if (cs == "pill") cfg.clock_style = ClockDisplayStyle::Pill;
        else if (cs == "analog_digital") cfg.clock_style = ClockDisplayStyle::AnalogDigital;
        else if (cs == "with_seconds") cfg.clock_style = ClockDisplayStyle::WithSeconds;
        else if (cs == "split_badge") cfg.clock_style = ClockDisplayStyle::SplitBadge;
        else if (cs == "analog_only") cfg.clock_style = ClockDisplayStyle::AnalogOnly;
        else if (cs == "flip_tiles") cfg.clock_style = ClockDisplayStyle::FlipTiles;
        else if (cs == "day_pill") cfg.clock_style = ClockDisplayStyle::DayPill;
        else if (cs == "editorial") cfg.clock_style = ClockDisplayStyle::Editorial;
        else if (cs == "mono_code") cfg.clock_style = ClockDisplayStyle::MonoCode;
        else cfg.clock_style = ClockDisplayStyle::Stacked;
    }
    {
        const std::string ai = cfg_obj.get_string("appIndicatorStyle", "pill");
        if (ai == "dot") cfg.app_indicator_style = AppIndicatorStyle::Dot;
        else if (ai == "glow_bar") cfg.app_indicator_style = AppIndicatorStyle::GlowBar;
        else if (ai == "frame") cfg.app_indicator_style = AppIndicatorStyle::Frame;
        else cfg.app_indicator_style = AppIndicatorStyle::Pill;
    }
    {
        const std::string gs = cfg_obj.get_string("groupSeparatorStyle", "none");
        if (gs == "hairline") cfg.group_separator_style = GroupSeparatorStyle::Hairline;
        else if (gs == "dot") cfg.group_separator_style = GroupSeparatorStyle::Dot;
        else if (gs == "accent_pill") cfg.group_separator_style = GroupSeparatorStyle::AccentPill;
        else cfg.group_separator_style = GroupSeparatorStyle::None;
    }
    cfg.optical_refraction = cfg_obj.get_bool("opticalRefraction", true);
    cfg.language = cfg_obj.get_string("language", "en");
    set_ui_language(cfg.language);

    if (const auto* mods = cfg_obj.get("modules"); mods && mods->is_array()) {
        for (const auto& item : mods->as_array()) {
            if (!item.is_object()) continue;
            ModuleSlotConfig m{};
            m.id = item.get_string("id", "");
            if (m.id.empty()) continue;
            m.group = static_cast<int>(item.get_number("group", 2));
            m.enabled = item.get_bool("enabled", true);
            m.view = item.get_string("view", "compact");
            m.fw_zone = item.get_string("fwZone", "");
            cfg.modules.push_back(std::move(m));
        }
    }

    if (notch_obj && notch_obj->is_object()) {
        cfg.notch_theme.is_light = notch_obj->get_bool("isLight", false);
        cfg.notch_theme.opacity = static_cast<float>(notch_obj->get_number("opacity", 0.78));
        cfg.notch_theme.blur = static_cast<float>(notch_obj->get_number("blur", 68.0));
        cfg.notch_theme.is_translucent = notch_obj->get_bool("isTranslucent", true);
    }

    return cfg;
}

std::optional<IncomingMessage> parse_incoming_message(const std::string& line) {
    auto parsed = parse_json(line);
    if (!parsed || !parsed->is_object()) return std::nullopt;

    IncomingMessage msg{};
    const std::string type_str = parsed->get_string("type", "");
    if (type_str == "config_sync") {
        msg.type = IncomingMsgType::ConfigSync;
        const auto* cfg_val = parsed->get("config");
        const auto* notch_val = parsed->get("notchTheme");
        if (!cfg_val || !cfg_val->is_object()) return std::nullopt;
        msg.config = parse_navbar_config_json(*cfg_val, notch_val);
        return msg;
    }
    if (type_str == "apps_sync") {
        msg.type = IncomingMsgType::AppsSync;
        msg.apps = parse_apps_array(parsed->get("apps"));
        return msg;
    }
    if (type_str == "telemetry_sync") {
        msg.type = IncomingMsgType::TelemetrySync;
        const auto* nested = parsed->get("telemetry");
        const JsonValue& src = (nested && nested->is_object()) ? *nested : *parsed;
        msg.telemetry.volume = std::clamp(static_cast<float>(src.get_number("volume", 0.75)), 0.0f, 1.0f);
        msg.telemetry.muted = src.get_bool("muted", false);
        msg.telemetry.wifi_connected = src.get_bool("wifiConnected", true);
        msg.telemetry.battery_present = src.get_bool("batteryPresent", false);
        msg.telemetry.battery_percent = std::clamp(static_cast<int>(src.get_number("batteryPercent", 100.0)), 0, 100);
        msg.telemetry.battery_charging = src.get_bool("batteryCharging", false);
        msg.telemetry.unread_notifs = std::max(0, static_cast<int>(src.get_number("unreadNotifs", 0.0)));
        return msg;
    }
    if (type_str == "modules_sync") {
        msg.type = IncomingMsgType::ModulesSync;
        if (const auto* arr = parsed->get("modules"); arr && arr->is_array()) {
            for (const auto& item : arr->as_array()) {
                if (!item.is_object()) continue;
                std::string raw_id = item.get_string("id", "");
                if (raw_id.empty()) continue;
                ModuleSnapshot s{};
                s.id = canonicalize_catalog_module_id(raw_id);
                s.primary_text = tr_live_text(item.get_string("primaryText", ""));
                s.secondary_text = tr_live_text(item.get_string("secondaryText", ""));
                s.compact_text = tr_live_text(item.get_string("compactText", ""));
                s.badge_text = tr_live_text(item.get_string("badgeText", ""));
                s.badge_color = item.get_string("badgeColor", "");
                s.tooltip = tr_live_text(item.get_string("tooltip", ""));
                s.thumbnail_data_url = item.get_string("thumbnail", "");
                s.progress = static_cast<float>(item.get_number("progress", -1.0));
                s.position_sec = static_cast<float>(item.get_number("positionSec", 0.0));
                s.duration_sec = static_cast<float>(item.get_number("durationSec", 0.0));
                s.active = item.get_bool("active", false);
                s.alert = item.get_bool("alert", false);
                s.active_index = static_cast<int>(item.get_number("activeIndex", 0.0));
                s.total_count = static_cast<int>(item.get_number("totalCount", 0.0));
                if (const auto* bars = item.get("bars"); bars && bars->is_array()) {
                    for (const auto& b : bars->as_array()) {
                        if (b.is_number()) {
                            s.bars.push_back(std::clamp(static_cast<float>(b.as_number()), 0.0f, 1.0f));
                            if (s.bars.size() >= 16) break;
                        }
                    }
                }
                if (const auto* items_arr = item.get("items"); items_arr && items_arr->is_array()) {
                    s.has_items = true;
                    for (const auto& it_obj : items_arr->as_array()) {
                        if (!it_obj.is_object()) continue;
                        ModuleItemEntry e{};
                        e.id = it_obj.get_string("id", "");
                        e.title = it_obj.get_string("title", "");
                        e.sub = it_obj.get_string("sub", "");
                        e.done = it_obj.get_bool("done", false);
                        s.items.push_back(std::move(e));
                        if (s.items.size() >= 16) break;
                    }
                }
                msg.modules.push_back(std::move(s));
            }
        }
        return msg;
    }
    if (type_str == "audio_spectrum") {
        msg.type = IncomingMsgType::AudioSpectrum;
        msg.audio_spectrum.is_playing = parsed->get_bool("isPlaying", false);
        msg.audio_spectrum.has_live_data = true;
        if (const auto* bands = parsed->get("bands"); bands && bands->is_array()) {
            const auto& arr = bands->as_array();
            for (size_t i = 0; i < arr.size() && i < 16; ++i) {
                if (arr[i].is_number()) {
                    msg.audio_spectrum.bands[i] = std::clamp(static_cast<float>(arr[i].as_number()), 0.0f, 1.0f);
                }
            }
        }
        return msg;
    }
    if (type_str == "window_state") {
        msg.type = IncomingMsgType::WindowState;
        msg.monitor_id = parsed->get_string("monitorId", "all");
        msg.window_state.is_fullscreen = parsed->get_bool("fullscreen", false);
        msg.window_state.is_window_overlapping = parsed->get_bool("windowOverlap", false);
        msg.window_state.is_cursor_hitting = parsed->get_bool("cursorHit", false);
        msg.window_state.has_open_flyout = parsed->get_bool("hasOpenFlyout", false);
        msg.window_state.active_flyout_target = parsed->get_string("activeFlyoutTarget", "");
        return msg;
    }
    if (type_str == "flyout_data") {
        msg.type = IncomingMsgType::FlyoutData;
        msg.flyout_target = parsed->get_string("target", "");
        if (const auto* d = parsed->get("data")) {
            msg.flyout_data = *d;
        }
        return msg;
    }
    if (type_str == "flyout_toggle") {
        msg.type = IncomingMsgType::FlyoutToggle;
        msg.flyout_target = parsed->get_string("target", "");
        return msg;
    }
    if (type_str == "flyout_close") {
        msg.type = IncomingMsgType::FlyoutClose;
        return msg;
    }
    if (type_str == "popover_store_sync") {
        msg.type = IncomingMsgType::PopoverStoreSync;
        if (const auto* d = parsed->get("store")) {
            msg.flyout_data = *d;
        }
        return msg;
    }
    if (type_str == "notch_config_sync") {
        msg.type = IncomingMsgType::NotchConfigSync;
        msg.notch_payload = *parsed;
        return msg;
    }
    if (type_str == "notch_data_sync") {
        msg.type = IncomingMsgType::NotchDataSync;
        if (const auto* d = parsed->get("data")) {
            msg.notch_payload = *d;
        } else {
            msg.notch_payload = *parsed;
        }
        return msg;
    }
    if (type_str == "notch_toast_event") {
        msg.type = IncomingMsgType::NotchToastEvent;
        if (const auto* d = parsed->get("toast")) {
            msg.notch_payload = *d;
        } else {
            msg.notch_payload = *parsed;
        }
        return msg;
    }
    if (type_str == "notch_cmd") {
        msg.type = IncomingMsgType::NotchControlCmd;
        msg.notch_payload = *parsed;
        return msg;
    }
    if (type_str == "standby_open") {
        msg.type = IncomingMsgType::StandbyOpen;
        msg.standby_payload = *parsed;
        return msg;
    }
    if (type_str == "standby_close") {
        msg.type = IncomingMsgType::StandbyClose;
        msg.standby_payload = *parsed;
        return msg;
    }
    if (type_str == "standby_config_sync") {
        msg.type = IncomingMsgType::StandbyConfigSync;
        msg.standby_payload = *parsed;
        return msg;
    }
    if (type_str == "standby_data_sync") {
        msg.type = IncomingMsgType::StandbyDataSync;
        if (const auto* d = parsed->get("data")) {
            msg.standby_payload = *d;
        } else {
            msg.standby_payload = *parsed;
        }
        return msg;
    }
    if (type_str == "standby_deep_eco") {
        msg.type = IncomingMsgType::StandbyDeepEco;
        msg.standby_payload = *parsed;
        return msg;
    }
    if (type_str == "ping") {
        msg.type = IncomingMsgType::Ping;
        msg.ping_seq = static_cast<int64_t>(parsed->get_number("seq", 0.0));
        return msg;
    }
    if (type_str == "shutdown") {
        msg.type = IncomingMsgType::Shutdown;
        return msg;
    }
    return msg;
}

std::string build_hello_message(uint32_t pid, const std::vector<MonitorDescriptor>& monitors) {
    JsonArray mon_arr;
    for (const auto& m : monitors) {
        JsonObject mo;
        mo["id"] = m.id;
        mo["index"] = m.index;
        mo["isPrimary"] = m.is_primary;
        mo["dpiScale"] = static_cast<double>(m.dpi_scale);
        mo["bounds"] = JsonArray{ m.bounds.left, m.bounds.top, m.bounds.right, m.bounds.bottom };
        mon_arr.push_back(JsonValue(std::move(mo)));
    }
    JsonObject root;
    root["type"] = "hello";
    root["version"] = 1;
    root["pid"] = static_cast<int64_t>(pid);
    root["monitors"] = JsonValue(std::move(mon_arr));
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_pong_message(int64_t seq) {
    JsonObject root;
    root["type"] = "pong";
    root["seq"] = seq;
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_bounds_sync_message(
    const MonitorDescriptor& mon,
    const std::string& label,
    const NavbarConfig& cfg,
    float dock_w_css,
    float dock_h_css
) {
    JsonObject root;
    root["type"] = "bounds_sync";
    root["label"] = label;
    root["monitorId"] = mon.id;
    root["width"] = static_cast<double>(dock_w_css);
    root["height"] = static_cast<double>(dock_h_css);
    root["position"] = dock_position_to_str(cfg.position);
    root["shape"] = dock_shape_to_str(cfg.shape);
    root["isFullWidth"] = (cfg.shape == DockShape::FullWidth);
    root["isAnchored"] = (cfg.shape == DockShape::Anchored);
    root["autoHideEnabled"] = cfg.auto_hide;
    root["scaleFactor"] = static_cast<double>(mon.dpi_scale);
    root["monRect"] = JsonArray{ mon.bounds.left, mon.bounds.top, mon.bounds.right, mon.bounds.bottom };
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_flyout_trigger_message(
    const std::string& target,
    const std::string& monitor_id,
    const RectF& trigger_rect,
    DockPosition pos
) {
    JsonObject rect;
    rect["x"] = static_cast<double>(trigger_rect.x);
    rect["y"] = static_cast<double>(trigger_rect.y);
    rect["width"] = static_cast<double>(trigger_rect.width);
    rect["height"] = static_cast<double>(trigger_rect.height);

    JsonObject root;
    root["type"] = "flyout_trigger";
    root["target"] = target;
    root["monitorId"] = monitor_id;
    root["position"] = dock_position_to_str(pos);
    root["triggerRect"] = JsonValue(std::move(rect));
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_app_action_message(
    const std::string& action,
    const DockAppItem& app,
    int64_t hwnd,
    const RectF& anchor_rect,
    DockPosition pos
) {
    JsonObject rect;
    rect["x"] = static_cast<double>(anchor_rect.x);
    rect["y"] = static_cast<double>(anchor_rect.y);
    rect["width"] = static_cast<double>(anchor_rect.width);
    rect["height"] = static_cast<double>(anchor_rect.height);
    rect["position"] = dock_position_to_str(pos);

    JsonObject root;
    root["type"] = "app_action";
    root["action"] = action;
    root["id"] = app.id;
    root["name"] = app.name;
    root["hwnd"] = hwnd;
    root["lnkPath"] = app.lnk_path;
    root["targetPath"] = app.target_path;
    root["arguments"] = app.arguments;
    root["anchorRect"] = JsonValue(std::move(rect));
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_reorder_apps_message(const std::vector<std::string>& ordered_ids) {
    JsonArray arr;
    for (const auto& id : ordered_ids) {
        arr.push_back(JsonValue(id));
    }
    JsonObject root;
    root["type"] = "reorder_apps";
    root["orderedIds"] = JsonValue(std::move(arr));
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_module_action_message(
    const std::string& module_id,
    const std::string& action,
    const std::string& monitor_id,
    const RectF& trigger_rect,
    DockPosition pos
) {
    JsonObject rect;
    rect["x"] = static_cast<double>(trigger_rect.x);
    rect["y"] = static_cast<double>(trigger_rect.y);
    rect["width"] = static_cast<double>(trigger_rect.width);
    rect["height"] = static_cast<double>(trigger_rect.height);
    rect["position"] = dock_position_to_str(pos);

    JsonObject root;
    root["type"] = "module_action";
    root["moduleId"] = module_id;
    root["id"] = module_id;
    root["action"] = action;
    root["monitorId"] = monitor_id;
    root["position"] = dock_position_to_str(pos);
    root["triggerRect"] = JsonValue(std::move(rect));
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_reorder_modules_message(const std::vector<ModuleSlotConfig>& modules) {
    JsonArray arr;
    for (const auto& m : modules) {
        JsonObject o;
        o["id"] = m.id;
        o["group"] = m.group;
        o["enabled"] = m.enabled;
        o["view"] = m.view.empty() ? std::string("compact") : m.view;
        if (!m.fw_zone.empty()) {
            o["fwZone"] = m.fw_zone;
        }
        arr.push_back(JsonValue(std::move(o)));
    }
    JsonObject root;
    root["type"] = "reorder_modules";
    root["modules"] = JsonValue(std::move(arr));
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_preview_sync_message(const std::vector<PreviewSlotSpec>& slots) {
    JsonArray arr;
    for (const auto& s : slots) {
        JsonObject o;
        o["hwnd"] = s.hwnd;
        o["x"] = s.x;
        o["y"] = s.y;
        o["width"] = s.width;
        o["height"] = s.height;
        arr.push_back(JsonValue(std::move(o)));
    }
    JsonObject root;
    root["type"] = "preview_request";
    root["action"] = "sync";
    root["slots"] = JsonValue(std::move(arr));
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_preview_clear_message() {
    JsonObject root;
    root["type"] = "preview_request";
    root["action"] = "clear";
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_flyout_request_data_message(const std::string& target) {
    JsonObject root;
    root["type"] = "flyout_request_data";
    root["target"] = target;
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_flyout_visibility_message(bool open, const std::string& target) {
    JsonObject root;
    root["type"] = "flyout_visibility";
    root["open"] = open;
    root["target"] = target;
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_flyout_action_message(const FlyoutActionEvent& ev) {
    JsonObject root;
    root["type"] = "flyout_action";
    root["target"] = ev.target;
    root["action"] = ev.action;
    root["id"] = ev.id;
    root["extra"] = ev.extra;
    root["value"] = ev.value;
    root["flag"] = ev.flag;
    root["hwnd"] = ev.hwnd;
    root["pid"] = static_cast<int64_t>(ev.pid);
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_popover_store_save_message(const JsonValue& store_obj) {
    JsonObject root;
    root["type"] = "popover_store_save";
    root["store"] = store_obj;
    return stringify_json(JsonValue(std::move(root)));
}

std::string build_notch_action_message(const NotchActionEvent& ev) {
    JsonObject root;
    root["type"] = "notch_action";
    root["action"] = ev.action;
    if (!ev.id.empty()) root["id"] = ev.id;
    if (!ev.extra.empty()) root["extra"] = ev.extra;
    root["value"] = ev.value;
    root["flag"] = ev.flag;
    if (ev.pid != 0) root["pid"] = static_cast<int64_t>(ev.pid);
    if (!ev.payload.is_null()) root["payload"] = ev.payload;
    return stringify_json(JsonValue(std::move(root)));
}

} // namespace gili
