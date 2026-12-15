#include "anim/easing.h"
#include "core/crash_guard.h"
#include "core/dock_modules.h"
#include "core/glass_math.h"
#include "core/json_lite.h"
#include "flyouts/flyout_types.h"
#include "ipc/protocol.h"
#include "layout/dock_layout.h"
#include "notch/notch_geometry.h"
#include "notch/notch_ipc.h"
#include "notch/notch_ai_markdown.h"
#include "notch/notch_tab_order.h"
#include "standby/standby_ipc.h"
#include "standby/standby_wheel_gesture.h"
#include "notch/notch_media_types.h"
#include "notch/notch_lyrics_inflate.h"
#include "notch/notch_lyrics_parsers.h"
#include "notch/notch_quick_capture.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace {

int g_failures = 0;

void expect_true(bool cond, const char* expr, int line) {
    if (!cond) {
        std::fprintf(stderr, "FAIL [line %d]: %s\n", line, expr);
        ++g_failures;
    }
}

void expect_near(float a, float b, float eps, const char* expr, int line) {
    if (std::abs(a - b) > eps) {
        std::fprintf(stderr, "FAIL [line %d]: %s (got %.4f, expected %.4f)\n", line, expr, a, b);
        ++g_failures;
    }
}

#define EXPECT_TRUE(x) expect_true((x), #x, __LINE__)
#define EXPECT_NEAR(a, b, eps) expect_near((a), (b), (eps), #a " ~= " #b, __LINE__)

void test_json_roundtrip() {
    std::string raw = R"({"type":"config_sync","config":{"enabled":true,"shape":"anchored","cornerRadius":15,"taskbarHeight":48,"blur":68,"opacity":78,"style":"liquid","customColor":"#ffffff"}})";
    auto parsed = gili::parse_json(raw);
    EXPECT_TRUE(parsed.has_value());
    EXPECT_TRUE(parsed->is_object());
    EXPECT_TRUE(parsed->get_string("type") == "config_sync");
    const auto* cfg = parsed->get("config");
    EXPECT_TRUE(cfg != nullptr && cfg->is_object());
    EXPECT_TRUE(cfg->get_bool("enabled") == true);
    EXPECT_NEAR(static_cast<float>(cfg->get_number("blur")), 68.0f, 0.001f);

    std::string serialized = gili::stringify_json(*parsed);
    auto reparsed = gili::parse_json(serialized);
    EXPECT_TRUE(reparsed.has_value());
    EXPECT_TRUE(reparsed->get_string("type") == "config_sync");
}

void test_glass_math_parity() {
    // Liquid Glass dark default: opacity=78, blur=68
    gili::NavbarConfig cfg{};
    cfg.style = gili::DockStyle::Liquid;
    cfg.background = gili::DockBackground::Black;
    cfg.opacity = 78.0f;
    cfg.blur = 68.0f;
    cfg.shape = gili::DockShape::Anchored;
    cfg.taskbar_height = 48.0f;
    cfg.corner_radius = 15.0f;

    auto pal = gili::compute_dock_glass_palette(cfg);
    EXPECT_TRUE(pal.is_translucent);
    EXPECT_TRUE(!pal.is_light);
    EXPECT_TRUE(pal.use_native_blur);
    EXPECT_NEAR(pal.blur_sigma, 23.8f, 0.01f);
    EXPECT_NEAR(pal.bg_stop0.a, 0.78f * 0.56f, 0.01f);
    EXPECT_NEAR(pal.bg_stop1.a, 0.78f * 0.62f, 0.01f);
    EXPECT_NEAR(pal.bg_stop2.a, 0.78f * 0.68f, 0.01f);
    EXPECT_NEAR(pal.rim_opacity, 0.50f, 0.001f);
    EXPECT_NEAR(pal.reflection_opacity, 0.75f, 0.001f);

    // Ear radius parity: clamp(round(48 * 0.58 + (15 - 10) * 0.4), 28, 40) = round(29.84) = 30
    EXPECT_NEAR(gili::compute_ear_radius(cfg), 30.0f, 0.001f);

    // Surface metrics parity for anchored bottom: total_w = w + 2*re
    auto m = gili::compute_dock_surface_metrics(560.0f, 48.0f, 30.0f, 15.0f, gili::DockShape::Anchored, gili::DockPosition::Bottom, 1.5f);
    EXPECT_NEAR(m.re, 30.0f, 0.01f);
    EXPECT_NEAR(m.total_w, 620.0f, 0.01f);
    EXPECT_NEAR(m.body_left, 30.0f, 0.01f);

    // Grain bitmap determinism: 64*64*4 bytes with non-zero alpha <= 22
    auto grain = gili::generate_frosted_grain_bgra64();
    EXPECT_TRUE(grain.size() == 64 * 64 * 4);
    uint8_t max_a = 0;
    for (size_t i = 3; i < grain.size(); i += 4) {
        if (grain[i] > max_a) max_a = grain[i];
    }
    EXPECT_TRUE(max_a > 0 && max_a <= 22);

    // Light luminance threshold > 165
    EXPECT_TRUE(gili::is_hex_light("#ffffff"));
    EXPECT_TRUE(!gili::is_hex_light("#0f172a"));
}

void test_protocol_and_animations() {
    auto msg = gili::parse_incoming_message(
        R"({"type":"config_sync","config":{"shape":"fullWidth","position":"top","style":"solid","opacity":100,"autoHide":true,"autoHideMode":"maxsize"}})"
    );
    EXPECT_TRUE(msg.has_value());
    EXPECT_TRUE(msg->type == gili::IncomingMsgType::ConfigSync);
    EXPECT_TRUE(msg->config.shape == gili::DockShape::FullWidth);
    EXPECT_TRUE(msg->config.position == gili::DockPosition::Top);
    EXPECT_TRUE(msg->config.auto_hide == true);
    EXPECT_TRUE(msg->config.auto_hide_mode == gili::AutoHideMode::MaxSize);

    // Cubic bezier endpoints & monotonicity
    EXPECT_NEAR(gili::ease_dock_out(0.0f), 0.0f, 0.0001f);
    EXPECT_NEAR(gili::ease_dock_out(1.0f), 1.0f, 0.0001f);
    EXPECT_TRUE(gili::ease_dock_out(0.5f) > 0.75f);

    // Spring converges cleanly to target
    gili::SpringValue sp{};
    sp.target = 120.0f;
    for (int i = 0; i < 200; ++i) {
        if (!sp.step(0.008f, gili::kHoverPillSpring)) break;
    }
    EXPECT_NEAR(sp.position, 120.0f, 0.05f);
}

void test_m2_protocol_sync_and_actions() {
    auto apps_msg = gili::parse_incoming_message(
        R"({"type":"apps_sync","apps":[{"id":"pinned_code","name":"VS Code","exeName":"Code.exe","lnkPath":"C:\\code.lnk","targetPath":"C:\\Code.exe","isPinned":true,"isRunning":true,"isActive":true,"windows":[{"hwnd":4242,"title":"island - VS Code","isActive":true,"isMinimized":false}]}]})"
    );
    EXPECT_TRUE(apps_msg.has_value());
    EXPECT_TRUE(apps_msg->type == gili::IncomingMsgType::AppsSync);
    EXPECT_TRUE(apps_msg->apps.size() == 1);
    EXPECT_TRUE(apps_msg->apps[0].id == "pinned_code");
    EXPECT_TRUE(apps_msg->apps[0].is_pinned && apps_msg->apps[0].is_running && apps_msg->apps[0].is_active);
    EXPECT_TRUE(apps_msg->apps[0].windows.size() == 1 && apps_msg->apps[0].windows[0].hwnd == 4242);

    auto tel_msg = gili::parse_incoming_message(
        R"({"type":"telemetry_sync","telemetry":{"volume":0.55,"muted":true,"wifiConnected":false,"batteryPresent":true,"batteryPercent":64,"batteryCharging":true,"unreadNotifs":3}})"
    );
    EXPECT_TRUE(tel_msg.has_value());
    EXPECT_TRUE(tel_msg->type == gili::IncomingMsgType::TelemetrySync);
    EXPECT_NEAR(tel_msg->telemetry.volume, 0.55f, 0.001f);
    EXPECT_TRUE(tel_msg->telemetry.muted);
    EXPECT_TRUE(!tel_msg->telemetry.wifi_connected);
    EXPECT_TRUE(tel_msg->telemetry.battery_present && tel_msg->telemetry.battery_percent == 64 && tel_msg->telemetry.battery_charging);
    EXPECT_TRUE(tel_msg->telemetry.unread_notifs == 3);

    // Outgoing M2 builders produce valid NDJSON
    std::string act_line = gili::build_app_action_message(
        "activate_or_toggle", apps_msg->apps[0], 4242, gili::RectF{ 100.0f, 1020.0f, 40.0f, 40.0f }, gili::DockPosition::Bottom
    );
    auto act_json = gili::parse_json(act_line);
    EXPECT_TRUE(act_json.has_value() && act_json->get_string("type") == "app_action");
    EXPECT_TRUE(act_json->get_string("action") == "activate_or_toggle");

    std::string reord_line = gili::build_reorder_apps_message({ "a", "b", "c" });
    auto reord_json = gili::parse_json(reord_line);
    EXPECT_TRUE(reord_json.has_value() && reord_json->get_string("type") == "reorder_apps");

    std::string prev_line = gili::build_preview_sync_message({ gili::PreviewSlotSpec{ 4242, 100, 200, 180, 100 } });
    auto prev_json = gili::parse_json(prev_line);
    EXPECT_TRUE(prev_json.has_value() && prev_json->get_string("type") == "preview_request" && prev_json->get_string("action") == "sync");
}

void test_m2_dock_layout_and_magnification() {
    gili::NavbarConfig cfg{};
    cfg.shape = gili::DockShape::Anchored;
    cfg.position = gili::DockPosition::Bottom;
    cfg.taskbar_height = 48.0f;
    cfg.icon_size = 40.0f;

    std::vector<gili::DockAppItem> apps(4);
    for (int i = 0; i < 4; ++i) {
        apps[static_cast<size_t>(i)].id = "app_" + std::to_string(i);
        apps[static_cast<size_t>(i)].name = "App " + std::to_string(i);
        apps[static_cast<size_t>(i)].is_pinned = true;
    }
    gili::SystemTrayTelemetry tel{};
    tel.battery_present = true;

    auto lay = gili::compute_dock_layout(cfg, apps, tel, 1920.0f, 1080.0f);
    EXPECT_TRUE(lay.body_w_css >= 260.0f && lay.body_w_css < 1920.0f);
    EXPECT_NEAR(lay.body_h_css, 48.0f, 0.01f);
    EXPECT_TRUE(!lay.items.empty());
    // Hit test finds first item (StartButton) and every built-in item carries a valid draggable module_slot_index
    const auto& first = lay.items[0];
    EXPECT_TRUE(first.kind == gili::DockElementKind::StartButton);
    EXPECT_TRUE(first.module_slot_index == 0);
    for (const auto& item : lay.items) {
        EXPECT_TRUE(item.module_slot_index >= 0);
    }
    int hit = gili::hit_test_dock_items(lay.items, first.rect_css.x + first.rect_css.width * 0.5f, first.rect_css.y + first.rect_css.height * 0.5f);
    EXPECT_TRUE(hit == 0);

    // FullWidth spans entire monitor width
    cfg.shape = gili::DockShape::FullWidth;
    auto fw = gili::compute_dock_layout(cfg, apps, tel, 1920.0f, 1080.0f);
    EXPECT_NEAR(fw.body_w_css, 1920.0f, 0.01f);

    // Vertical left edge swaps width/height
    cfg.position = gili::DockPosition::Left;
    cfg.shape = gili::DockShape::Floating;
    auto vert = gili::compute_dock_layout(cfg, apps, tel, 1920.0f, 1080.0f);
    EXPECT_NEAR(vert.body_w_css, 48.0f, 0.01f);
    EXPECT_TRUE(vert.body_h_css >= 220.0f);

    // Smooth macOS magnification wave (dist 0/1/2/3 without jarring lateral kick)
    auto m0 = gili::compute_app_magnification(2, 2, true, gili::DockPosition::Bottom);
    auto m1 = gili::compute_app_magnification(1, 2, true, gili::DockPosition::Bottom);
    auto m2 = gili::compute_app_magnification(0, 2, true, gili::DockPosition::Bottom);
    auto m3 = gili::compute_app_magnification(5, 2, true, gili::DockPosition::Bottom);
    EXPECT_NEAR(m0.scale, 1.42f, 0.001f);
    EXPECT_NEAR(m0.offset_y, -6.5f, 0.001f);
    EXPECT_NEAR(m1.scale, 1.20f, 0.001f);
    EXPECT_NEAR(m1.offset_x, 0.0f, 0.001f);
    EXPECT_NEAR(m2.scale, 1.07f, 0.001f);
    EXPECT_NEAR(m3.scale, 1.0f, 0.001f);

    // Transparent magnification headroom preserves bar geometry while giving upward pop-out room
    auto hm = gili::compute_dock_surface_metrics(400.0f, 48.0f, 0.0f, 14.0f, gili::DockShape::Floating, gili::DockPosition::Bottom, 1.25f, 24.0f);
    EXPECT_NEAR(hm.body_top, 24.0f, 0.01f);
    EXPECT_NEAR(hm.total_h, 72.0f, 0.01f);

    // Continuous cursor magnification peaks cleanly at slot center & tapers smoothly
    auto mc0 = gili::compute_app_magnification_continuous(gili::RectF{ 100.0f, 4.0f, 40.0f, 40.0f }, 120.0f, true, gili::DockPosition::Bottom);
    auto mc1 = gili::compute_app_magnification_continuous(gili::RectF{ 100.0f, 4.0f, 40.0f, 40.0f }, 164.0f, true, gili::DockPosition::Bottom);
    auto mc_far = gili::compute_app_magnification_continuous(gili::RectF{ 100.0f, 4.0f, 40.0f, 40.0f }, 300.0f, true, gili::DockPosition::Bottom);
    EXPECT_NEAR(mc0.scale, 1.42f, 0.001f);
    EXPECT_TRUE(mc1.scale > 1.15f && mc1.scale < 1.28f);
    EXPECT_NEAR(mc1.offset_x, 0.0f, 0.001f);
    EXPECT_NEAR(mc_far.scale, 1.0f, 0.001f);
}

} // namespace

void test_m3_40_catalog_modules_layout_and_ipc() {
    using namespace gili;
    // 1. Verify all 41 catalog modules exist with valid defaults & aliases
    const auto& all = all_catalog_module_themes();
    EXPECT_TRUE(all.size() == 41);
    EXPECT_TRUE(canonicalize_catalog_module_id("system") == "pantau_sistem");
    EXPECT_TRUE(canonicalize_catalog_module_id("media") == "sedang_diputar");
    EXPECT_TRUE(canonicalize_catalog_module_id("prayer") == "waktu_sholat");
    for (const auto& t : all) {
        EXPECT_TRUE(find_catalog_module_theme(t.id) != nullptr);
        auto def = make_default_module_snapshot(t.id);
        EXPECT_TRUE(!def.primary_text.empty());
        EXPECT_TRUE(!def.compact_text.empty());
    }

    // 2. Verify modules_sync and audio_spectrum IPC parsing + module_action / reorder_modules builders
    auto ms = parse_incoming_message(R"({
        "type":"modules_sync",
        "modules":[
            {"id":"pomodoro","primaryText":"18:20","secondaryText":"Fokus 1/4","progress":0.72,"active":true},
            {"id":"system","primaryText":"CPU 41%","secondaryText":"RAM 58%","compactText":"41%","bars":[0.2,0.4,0.6,0.41]}
        ]
    })");
    EXPECT_TRUE(ms.has_value());
    EXPECT_TRUE(ms->type == IncomingMsgType::ModulesSync);
    EXPECT_TRUE(ms->modules.size() == 2);
    EXPECT_TRUE(ms->modules[0].id == "pomodoro");
    EXPECT_TRUE(ms->modules[1].id == "pantau_sistem");
    EXPECT_TRUE(ms->modules[1].bars.size() == 4);

    auto sp = parse_incoming_message(R"({
        "type":"audio_spectrum",
        "isPlaying":true,
        "bands":[0.1,0.2,0.3,0.4,0.5,0.6,0.7,0.8,0.9,0.8,0.7,0.6,0.5,0.4,0.3,0.2]
    })");
    EXPECT_TRUE(sp.has_value());
    EXPECT_TRUE(sp->type == IncomingMsgType::AudioSpectrum);
    EXPECT_TRUE(sp->audio_spectrum.is_playing);
    EXPECT_NEAR(sp->audio_spectrum.bands[8], 0.9f, 0.01f);

    std::string act_json = build_module_action_message("kontrol_media", "media_play_pause", "mon0", RectF{ 10, 20, 96, 42 }, DockPosition::Bottom);
    auto act_p = parse_json(act_json);
    EXPECT_TRUE(act_p.has_value());
    EXPECT_TRUE(act_p->get_string("type") == "module_action");
    EXPECT_TRUE(act_p->get_string("moduleId") == "kontrol_media");
    EXPECT_TRUE(act_p->get_string("action") == "media_play_pause");

    std::vector<ModuleSlotConfig> slots = {
        { "startSearch", 1, true, "compact", "center" },
        { "pomodoro", 2, true, "full", "left" },
        { "visualizer", 2, true, "compact", "left" },
        { "pinnedApps", 2, true, "compact", "center" },
        { "pantau_sistem", 3, true, "full", "right" },
        { "clockDate", 3, true, "compact", "right" },
    };
    std::string reord_json = build_reorder_modules_message(slots);
    auto reord_p = parse_json(reord_json);
    EXPECT_TRUE(reord_p.has_value());
    EXPECT_TRUE(reord_p->get_string("type") == "reorder_modules");
    EXPECT_TRUE(reord_p->get("modules")->as_array().size() == 6);

    // 3. Verify 3-Zone FullWidth layout with compact + full catalog modules & dense mode
    NavbarConfig cfg{};
    cfg.shape = DockShape::FullWidth;
    cfg.position = DockPosition::Bottom;
    cfg.taskbar_height = 48.0f;
    cfg.module_gap = 6.0f;
    cfg.module_apps_gap = 10.0f;
    cfg.modules = slots;

    std::vector<DockAppItem> apps(2);
    apps[0].id = "a1"; apps[0].is_pinned = true;
    apps[1].id = "a2"; apps[1].is_pinned = true;
    SystemTrayTelemetry tel{};

    auto lay = compute_dock_layout(cfg, apps, tel, 1920.0f, 1080.0f);
    int mod_hits = 0;
    bool saw_left_pill = false;
    bool saw_left_compact = false;
    bool saw_right_pill = false;
    for (const auto& it : lay.items) {
        if (it.kind == DockElementKind::CatalogModule) {
            ++mod_hits;
            if (it.id == "pomodoro") {
                EXPECT_TRUE(it.zone == 0);
                EXPECT_TRUE(it.module_is_pill);
                EXPECT_TRUE(it.rect_css.width > 90.0f);
                saw_left_pill = true;
            }
            if (it.id == "visualizer") {
                EXPECT_TRUE(it.zone == 0);
                EXPECT_TRUE(!it.module_is_pill);
                EXPECT_NEAR(it.rect_css.width, 42.0f, 1.0f);
                saw_left_compact = true;
            }
            if (it.id == "pantau_sistem") {
                EXPECT_TRUE(it.zone == 2);
                EXPECT_TRUE(it.module_is_pill);
                saw_right_pill = true;
            }
        }
    }
    EXPECT_TRUE(mod_hits == 3);
    EXPECT_TRUE(saw_left_pill && saw_left_compact && saw_right_pill);
}

void test_m4_native_flyout_placement_and_genie() {
    using namespace gili;
    std::string mod_id;
    EXPECT_TRUE(parse_flyout_target("tray") == FlyoutTarget::Tray);
    EXPECT_TRUE(parse_flyout_target("volume") == FlyoutTarget::Volume);
    EXPECT_TRUE(parse_flyout_target("quickSettings") == FlyoutTarget::QuickSettings);
    EXPECT_TRUE(parse_flyout_target("notificationsCalendar") == FlyoutTarget::NotificationsCalendar);
    EXPECT_TRUE(parse_flyout_target("module:pomodoro", &mod_id) == FlyoutTarget::CatalogModule && mod_id == "pomodoro");

    float w = 0.0f, h = 0.0f;
    get_flyout_default_size(FlyoutTarget::Tray, "", false, w, h);
    EXPECT_NEAR(w, 260.0f, 0.1f);
    EXPECT_NEAR(h, 300.0f, 0.1f);
    get_flyout_default_size(FlyoutTarget::Volume, "", false, w, h);
    EXPECT_NEAR(w, 400.0f, 0.1f);
    EXPECT_NEAR(h, 540.0f, 0.1f);

    // Bottom dock anchored near right edge clamps safely inside work area
    RectF work{ 0.0f, 0.0f, 1920.0f, 1080.0f };
    RectF trig{ 1840.0f, 1020.0f, 36.0f, 48.0f };
    auto pl = compute_flyout_placement(DockPosition::Bottom, 400.0f, 540.0f, work, &trig, 1.25f);
    EXPECT_TRUE(pl.log_x >= 12.0f && pl.log_x + pl.log_w <= 1908.0f);
    EXPECT_TRUE(pl.log_y >= 12.0f && pl.log_y + pl.log_h <= trig.y - 11.0f);
    EXPECT_NEAR(pl.origin_y, pl.log_h, 0.5f);
    EXPECT_TRUE(pl.origin_x >= 24.0f && pl.origin_x <= pl.log_w - 24.0f);

    // Genie enter keyframes: pinch at 0ms -> throat bulge mid -> full at 240ms
    bool done = false;
    auto g0 = evaluate_flyout_animation(0.0f, false, true, DockPosition::Bottom, &done);
    EXPECT_TRUE(!done && g0.opacity < 0.05f && g0.scale_x < 0.2f && g0.scale_y < 0.15f);
    auto g_end = evaluate_flyout_animation(240.0f, false, true, DockPosition::Bottom, &done);
    EXPECT_TRUE(done && g_end.opacity > 0.99f && std::fabs(g_end.scale_x - 1.0f) < 0.01f && std::fabs(g_end.scale_y - 1.0f) < 0.01f);

    // Genie exit finishes at 170ms
    auto e_end = evaluate_flyout_animation(170.0f, true, true, DockPosition::Bottom, &done);
    EXPECT_TRUE(done && e_end.opacity < 0.01f);

    // Phase 4B-3: Start + Search sizing & flyout IPC round-trip
    get_flyout_default_size(FlyoutTarget::Start, "", false, w, h);
    EXPECT_NEAR(w, 600.0f, 0.1f);
    EXPECT_NEAR(h, 640.0f, 0.1f);
    get_flyout_default_size(FlyoutTarget::Search, "", false, w, h);
    EXPECT_NEAR(w, 740.0f, 0.1f);
    EXPECT_NEAR(h, 700.0f, 0.1f);

    std::string req_json = build_flyout_request_data_message("start");
    auto req_p = parse_json(req_json);
    EXPECT_TRUE(req_p.has_value() && req_p->get_string("type") == "flyout_request_data" && req_p->get_string("target") == "start");

    FlyoutActionEvent ev{ "search", "launch_app", "vscode", "C:\\code.exe", 0.5, true, 123, 456 };
    std::string fa_json = build_flyout_action_message(ev);
    auto fa_p = parse_json(fa_json);
    EXPECT_TRUE(fa_p.has_value() && fa_p->get_string("type") == "flyout_action" && fa_p->get_string("action") == "launch_app");

    auto fd = parse_incoming_message(R"({"type":"flyout_data","target":"start","data":{"username":"Faiz"}})");
    EXPECT_TRUE(fd.has_value() && fd->type == IncomingMsgType::FlyoutData && fd->flyout_target == "start");
    EXPECT_TRUE(fd->flyout_data.is_object() && fd->flyout_data.get_string("username") == "Faiz");

    // M5: Native Popover JSON store round-trip
    JsonObject st_obj;
    st_obj["waterMl"] = 1500;
    std::string ps_json = build_popover_store_save_message(JsonValue(std::move(st_obj)));
    auto ps_p = parse_json(ps_json);
    EXPECT_TRUE(ps_p.has_value() && ps_p->get_string("type") == "popover_store_save");

    auto sync_p = parse_incoming_message(R"({"type":"popover_store_sync","store":{"waterMl":1750,"moodIndex":2}})");
    EXPECT_TRUE(sync_p.has_value() && sync_p->type == IncomingMsgType::PopoverStoreSync);
    EXPECT_TRUE(sync_p->flyout_data.is_object() && static_cast<int>(sync_p->flyout_data.get_number("waterMl", 0.0)) == 1750);
}

void test_notch_geometry_styles_and_spring() {
    using namespace gili;
    // All 8 positions cycle cleanly back to Top
    NotchPosition pos = NotchPosition::Top;
    for (int i = 0; i < 8; ++i) {
        EXPECT_TRUE(parse_notch_position(notch_position_name(pos)) == pos);
        pos = next_notch_position(pos);
    }
    EXPECT_TRUE(pos == NotchPosition::Top);

    // All 7 Idle Content Styles cycle cleanly back to Duotone
    NotchIdleStyle st = NotchIdleStyle::Duotone;
    for (int i = 0; i < 7; ++i) {
        EXPECT_TRUE(parse_notch_idle_style(notch_idle_style_name(st)) == st);
        st = next_notch_idle_style(st);
    }
    EXPECT_TRUE(st == NotchIdleStyle::Duotone);

    // Centered edges have 2 ears, corners have 1 inner ear, Island has 0 ears
    auto m_top = compute_notch_surface_metrics(220.0f, 34.0f, 12.0f, 14.0f, 14.0f, NotchShape::Notch, NotchPosition::Top, 1.0f);
    EXPECT_NEAR(m_top.total_w, 244.0f, 0.01f);
    EXPECT_NEAR(m_top.body_left, 12.0f, 0.01f);

    auto m_tl = compute_notch_surface_metrics(220.0f, 34.0f, 12.0f, 14.0f, 14.0f, NotchShape::Notch, NotchPosition::TopLeft, 1.0f);
    EXPECT_NEAR(m_tl.total_w, 232.0f, 0.01f);
    EXPECT_NEAR(m_tl.body_left, 0.0f, 0.01f);

    auto m_tr = compute_notch_surface_metrics(220.0f, 34.0f, 12.0f, 14.0f, 14.0f, NotchShape::Notch, NotchPosition::TopRight, 1.0f);
    EXPECT_NEAR(m_tr.total_w, 232.0f, 0.01f);
    EXPECT_NEAR(m_tr.body_left, 12.0f, 0.01f);

    auto m_left = compute_notch_surface_metrics(42.0f, 180.0f, 12.0f, 14.0f, 14.0f, NotchShape::Notch, NotchPosition::Left, 1.25f);
    EXPECT_NEAR(m_left.total_w, 42.0f, 0.5f);
    EXPECT_TRUE(m_left.total_h > 180.0f && m_left.body_top == m_left.re);

    auto m_island = compute_notch_surface_metrics(220.0f, 34.0f, 12.0f, 17.0f, 17.0f, NotchShape::Island, NotchPosition::Top, 1.5f);
    EXPECT_NEAR(m_island.re, 0.0f, 0.001f);
    EXPECT_NEAR(m_island.total_w, snap_notch_physical_pixel(220.0f, 1.5f), 0.01f);

    // 144Hz spring morphing converges across all 3 speed presets
    for (NotchAnimSpeed spd : { NotchAnimSpeed::Smooth, NotchAnimSpeed::Normal, NotchAnimSpeed::Bouncy }) {
        SpringValue w;
        w.snap(220.0f);
        w.target = 500.0f;
        SpringParams p = notch_spring_params_for_speed(spd);
        bool moving = true;
        for (int frame = 0; frame < 360 && moving; ++frame) {
            moving = w.step(1.0f / 144.0f, p);
        }
        EXPECT_TRUE(!moving);
        EXPECT_NEAR(w.position, 500.0f, 0.05f);
    }
}

int main() {
    test_json_roundtrip();
    test_glass_math_parity();
    test_protocol_and_animations();
    test_m2_protocol_sync_and_actions();
    test_m2_dock_layout_and_magnification();
    test_m3_40_catalog_modules_layout_and_ipc();
    test_m4_native_flyout_placement_and_genie();
    test_notch_geometry_styles_and_spring();

    // Suite 9: Tab 1 Media & Syllable Word-Fill timing math
    {
        using namespace gili;
        NotchMediaState m{};
        populate_demo_media_with_syllable_lyrics(m);
        EXPECT_TRUE(m.has_media && m.lyrics.size() >= 5);
        EXPECT_TRUE(find_active_lyric_line_index(m.lyrics, 0.5) == 0);
        EXPECT_TRUE(find_active_lyric_line_index(m.lyrics, 6.5) == 1);
        EXPECT_TRUE(find_active_lyric_line_index(m.lyrics, 13.0) == 2);

        NotchLyricWord w{ 10.0, 12.0, "neon" };
        EXPECT_NEAR(compute_syllable_word_progress(w, 12.0, 9.5), 0.0f, 0.001f);
        EXPECT_NEAR(compute_syllable_word_progress(w, 12.0, 11.0), 0.5f, 0.001f);
        EXPECT_NEAR(compute_syllable_word_progress(w, 12.0, 12.5), 1.0f, 0.001f);
        EXPECT_TRUE(compute_word_glow_phase(w, 12.0, 9.5) == NotchWordGlowPhase::Future);
        EXPECT_TRUE(compute_word_glow_phase(w, 12.0, 11.0) == NotchWordGlowPhase::Active);
        EXPECT_TRUE(compute_word_glow_phase(w, 12.0, 12.5) == NotchWordGlowPhase::Past);

        // 1:1 WordFillLyricsLine.tsx 180ms color ease + 240ms halo glow curves
        auto a_fut = compute_word_visual_anim(w, 12.0, 9.5);
        EXPECT_NEAR(a_fut.color_t, 0.0f, 0.001f);
        EXPECT_NEAR(a_fut.glow_t, 0.0f, 0.001f);
        auto a_mid = compute_word_visual_anim(w, 12.0, 10.09); // halfway through 180ms color ease
        EXPECT_TRUE(a_mid.color_t > 0.7f && a_mid.color_t < 0.99f && a_mid.glow_t > 0.5f);
        auto a_act = compute_word_visual_anim(w, 12.0, 10.60);
        EXPECT_NEAR(a_act.color_t, 1.0f, 0.001f);
        EXPECT_NEAR(a_act.glow_t, 1.0f, 0.001f);
        auto a_past = compute_word_visual_anim(w, 12.0, 12.60); // settled past glow (~0.24)
        EXPECT_NEAR(a_past.color_t, 1.0f, 0.001f);
        EXPECT_NEAR(a_past.glow_t, 0.24f, 0.01f);
        auto a_line = compute_line_glow_anim(5.0, 5.5);
        EXPECT_NEAR(a_line.color_t, 1.0f, 0.001f);
        EXPECT_NEAR(a_line.glow_t, 0.60f, 0.01f);

        EXPECT_TRUE(format_media_mmss(0.0) == "0:00");
        EXPECT_TRUE(format_media_mmss(84.9) == "1:24");
        EXPECT_TRUE(format_lyrics_provider_badge(m) == "Auto: Better Lyrics");
        m.selected_lyrics_provider = "kugou";
        EXPECT_TRUE(format_lyrics_provider_badge(m) == "KuGou");

        // React lyrics parsers parity: clean title/artist, honest LRC (no fake word timing), TTML, YRC, KRC
        EXPECT_TRUE(clean_lyrics_title("Midnight City (Official Music Video) | M83") == "Midnight City");
        EXPECT_TRUE(clean_lyrics_artist("M83 - Topic") == "M83");
        EXPECT_TRUE(clean_lyrics_artist("Google Chrome").empty());

        auto lrc_lines = parse_lrc_synced_lines("[00:01.00]Hello world\n[00:04.50]Second line");
        EXPECT_TRUE(lrc_lines.size() == 2 && !lrc_lines[0].is_real_word_timing && lrc_lines[0].words.empty());

        auto ttml_lines = parse_ttml_synced_lines(
            "<p begin=\"1.0s\" end=\"3.0s\"><span begin=\"1.0s\" end=\"1.8s\">Hello</span> <span begin=\"1.9s\" end=\"2.8s\">world</span></p>"
            "<p begin=\"4.0s\" end=\"6.0s\"><span begin=\"4.0s\" end=\"5.0s\">Next</span> <span begin=\"5.1s\" end=\"5.9s\">line</span></p>"
        );
        EXPECT_TRUE(ttml_lines.size() == 2 && ttml_lines[0].is_real_word_timing && ttml_lines[0].words.size() == 2);
        EXPECT_TRUE(ttml_lines[0].words[0].text == "Hello" && ttml_lines[0].words[1].text == "world");

        auto yrc_lines = parse_yrc_synced_lines(
            "[1000,2000](1000,600,0)Hel(1600,400,0)lo (2100,800,0)world\n"
            "[3500,1500](3500,700,0)Sec(4200,800,0)ond"
        );
        EXPECT_TRUE(yrc_lines.size() == 2 && yrc_lines[0].is_real_word_timing && yrc_lines[0].words.size() == 2);
        EXPECT_TRUE(yrc_lines[0].words[0].text == "Hello" && yrc_lines[0].words[1].text == "world");

        auto krc_lines = parse_krc_synced_lines(
            "[1000,2000]<0,500,0>Good <600,700,0>night\n"
            "[3500,1500]<0,500,0>Sweet <600,800,0>dreams"
        );
        EXPECT_TRUE(krc_lines.size() == 2 && krc_lines[0].is_real_word_timing && krc_lines[0].words.size() == 2);

        // RFC 1950 zlib stored-block inflate test ("hello")
        const uint8_t z_hello[] = { 0x78, 0x01, 0x01, 0x05, 0x00, 0xFA, 0xFF, 'h', 'e', 'l', 'l', 'o', 0x06, 0x2C, 0x02, 0x15 };
        std::vector<uint8_t> z_out;
        EXPECT_TRUE(inflate_zlib_bytes(z_hello, sizeof(z_hello), z_out) && z_out.size() == 5 &&
                    std::string(reinterpret_cast<const char*>(z_out.data()), z_out.size()) == "hello");
    }

    // 10. Notch IPC NDJSON protocol & store roundtrip tests
    {
        using namespace gili;
        auto msg_cfg = parse_incoming_message(
            R"({"type":"notch_config_sync","config":{"position":"bottom","shape":"island","idleStyle":"pixel","themeMode":"light","surfaceMode":"glass","animSpeed":"bouncy","fontSize":"large","leftSlot":"weather","centerSlot":"clock","rightSlot":"prayer","opacity":80,"blur":64},"stores":{"todos":[{"id":7,"text":"Ship Tahap 2","completed":false}],"water":{"dailyTargetMl":3000,"todayMl":1250,"currentStreak":9}}})"
        );
        EXPECT_TRUE(msg_cfg.has_value() && msg_cfg->type == IncomingMsgType::NotchConfigSync);
        NotchConfig nc{};
        NotchSettingsState ns{};
        EXPECT_TRUE(parse_notch_config_json(*msg_cfg->notch_payload.get("config"), nc, ns));
        EXPECT_TRUE(nc.position == NotchPosition::Bottom && nc.shape == NotchShape::Island);
        EXPECT_TRUE(nc.idle_style == NotchIdleStyle::Pixel && nc.theme_mode == NotchThemeMode::Light);
        EXPECT_TRUE(nc.surface_mode == NotchSurfaceMode::Glass && nc.anim_speed == NotchAnimSpeed::Bouncy);
        EXPECT_TRUE(ns.font_size_idx == 2 && nc.left_slot == NotchIdleSlotKind::Weather && nc.right_slot == NotchIdleSlotKind::Prayer);
        EXPECT_NEAR(nc.opacity, 0.80f, 0.01f);

        NotchTodoState todo{};
        NotchPomoState pomo{};
        NotchWaterState water{};
        NotchNotesState notes{};
        NotchClipboardState clip{};
        NotchDropShelfState shelf{};
        apply_notch_stores_json(*msg_cfg->notch_payload.get("stores"), todo, pomo, water, notes, clip, shelf);
        EXPECT_TRUE(todo.items.size() == 1 && todo.items[0].id == 7 && todo.items[0].text == "Ship Tahap 2");
        EXPECT_TRUE(water.settings.daily_target_ml == 3000 && water.week_ml[6] == 1250 && water.current_streak == 9);

        auto exported_cfg = export_notch_config_json(nc, ns);
        EXPECT_TRUE(exported_cfg.get_string("position") == "bottom" && exported_cfg.get_string("idleStyle") == "pixel");

        auto msg_data = parse_incoming_message(
            R"({"type":"notch_data_sync","data":{"control":{"wifiEnabled":true,"wifiSsid":"Studio5G","brightness":64,"masterVolume":0.55},"mixer":{"masterVolume":0.55,"endpoints":[{"id":"ep1","name":"AirPods Pro","isDefault":true}],"sessions":[{"pid":4242,"name":"Spotify","volume":0.72,"muted":false}]},"weather":{"temp":"29"}}})"
        );
        EXPECT_TRUE(msg_data.has_value() && msg_data->type == IncomingMsgType::NotchDataSync);
        NotchControlState ctrl{};
        NotchVolumeMixerState mx{};
        NotchNotifState nf{};
        NotchPrayerState pr{};
        NotchSysMonState sm{};
        NotchIdleState idl{};
        apply_notch_data_json(msg_data->notch_payload, ctrl, mx, nf, pr, sm, idl);
        EXPECT_TRUE(ctrl.wifi_name == "Studio5G" && ctrl.brightness_pct == 64 && ctrl.volume_pct == 55);
        EXPECT_TRUE(mx.endpoints.size() == 1 && mx.endpoints[0].type == NotchAudioDeviceType::Bluetooth);
        EXPECT_TRUE(mx.sessions.size() == 1 && mx.sessions[0].id == 4242 && mx.sessions[0].volume_pct == 72);
        EXPECT_TRUE(idl.weather_temp == "29\xC2\xB0");

        NotchActionEvent act{};
        act.action = "set_app_volume";
        act.extra = "Spotify";
        act.value = 0.65;
        act.pid = 4242;
        std::string raw_act = build_notch_action_message(act);
        auto reparsed = parse_json(raw_act);
        EXPECT_TRUE(reparsed.has_value() && reparsed->get_string("type") == "notch_action");
        EXPECT_TRUE(reparsed->get_string("action") == "set_app_volume" && static_cast<int>(reparsed->get_number("pid", 0.0)) == 4242);
    }

    // 11. StandBy IPC, Night Schedule (21:00-06:00), Burn-In Shift & Wheel Gesture Inertia tests
    {
        using namespace gili;
        EXPECT_TRUE(is_standby_night_active(StandbyNightMode::Auto, 21, -1));
        EXPECT_TRUE(is_standby_night_active(StandbyNightMode::Auto, 5, -1));
        EXPECT_TRUE(!is_standby_night_active(StandbyNightMode::Auto, 6, -1));
        EXPECT_TRUE(!is_standby_night_active(StandbyNightMode::Auto, 14, -1));
        EXPECT_TRUE(is_standby_night_active(StandbyNightMode::Off, 14, 1));
        EXPECT_TRUE(!is_standby_night_active(StandbyNightMode::Always, 23, 0));

        float dx = 0.0f, dy = 0.0f;
        compute_standby_burn_in_offset(2, false, dx, dy);
        EXPECT_NEAR(dx, 2.0f, 0.01f);
        EXPECT_NEAR(dy, 2.0f, 0.01f);
        compute_standby_burn_in_offset(2, true, dx, dy);
        EXPECT_NEAR(dx, 3.0f, 0.01f);
        EXPECT_NEAR(dy, 3.0f, 0.01f);

        auto msg_open = parse_incoming_message(
            R"({"type":"standby_open","monitor":{"id":"DISPLAY2","isPrimary":false,"left":1920,"top":0,"width":1920,"height":1080},"topMost":true,"shouldFocus":false,"animate":true,"config":{"active_screen":"clock","left_widget":"pomodoro","right_widget":"hydration","clock_style":"editorial_serif","night_mode":"always","use_24h":false,"show_seconds":false},"context":{"trigger":"secondary_permanent","close_on_activity":false,"is_secondary_monitor":true},"data":{"language":"id","weather":{"locationName":"Bandung","temp":"24°","condition":"Berawan","code":2},"water":{"intakeMl":1250,"goalMl":2500,"cupMl":250}}})"
        );
        EXPECT_TRUE(msg_open.has_value() && msg_open->type == IncomingMsgType::StandbyOpen);
        StandbyOpenRequest req = parse_standby_open_json(msg_open->standby_payload);
        EXPECT_TRUE(req.monitor.left == 1920 && req.monitor.width == 1920 && !req.monitor.is_primary);
        EXPECT_TRUE(req.config.active_screen == StandbyScreen::Clock && req.config.clock_style == StandbyClockStyle::EditorialSerif);
        EXPECT_TRUE(req.config.left_widget == StandbyLeftWidget::Pomodoro && req.config.right_widget == StandbyRightWidget::Hydration);
        EXPECT_TRUE(req.context.is_secondary_monitor && !req.context.close_on_activity);
        StandbyDataState sd{};
        apply_standby_data_json(req.initial_data, sd);
        EXPECT_TRUE(sd.is_id_lang && sd.weather_city == "Bandung" && sd.water_ml == 1250 && sd.water_goal_ml == 2500);

        StandbyActionEvent sev{};
        sev.action = "water_add";
        sev.value = 250.0;
        auto rep = parse_json(build_standby_action_message(sev));
        EXPECT_TRUE(rep.has_value() && rep->get_string("type") == "standby_action" && rep->get_string("action") == "water_add");

        // Touchpad inertia suppression: first 80px emits +1, trailing 50px/40px within cooldown/tail are suppressed, after 200ms idle next 80px emits +1
        StandbyWheelGesture wg;
        EXPECT_TRUE(wg.consume(0.0f, 80.0f, 1000) == 1);
        EXPECT_TRUE(wg.consume(0.0f, 50.0f, 1040) == 0);
        EXPECT_TRUE(wg.consume(0.0f, 40.0f, 1100) == 0);
        EXPECT_TRUE(wg.consume(0.0f, 80.0f, 1450) == 1);
    }

    // 12. C++ crash guard formatting & WndProc exception containment tests
    {
        using namespace gili;
        std::string entry = crash_guard_format_entry("unit_test", "synthetic fault");
        EXPECT_TRUE(entry.find("[unit_test]") != std::string::npos);
        EXPECT_TRUE(entry.find("synthetic fault") != std::string::npos);
        EXPECT_TRUE(entry.find("pid=") != std::string::npos);

        LRESULT ok_res = crash_guard_wndproc("TestWin", nullptr, WM_USER, 0, 0, []() -> LRESULT {
            return 77;
        });
        EXPECT_TRUE(ok_res == 77);

        LRESULT caught_res = crash_guard_wndproc("TestWin", nullptr, WM_USER, 0, 0, []() -> LRESULT {
            throw std::runtime_error("simulated wndproc exception");
        });
        EXPECT_TRUE(caught_res == 0);
    }

    // 13. Native flyout visibility sync & Win-key start toggle protocol tests
    {
        using namespace gili;
        auto cfg_on = parse_incoming_message(R"({"type":"config_sync","config":{"useGiliStart":true}})");
        EXPECT_TRUE(cfg_on.has_value() && cfg_on->type == IncomingMsgType::ConfigSync && cfg_on->config.use_gili_start);

        auto cfg_off = parse_incoming_message(R"({"type":"config_sync","config":{"useGiliStart":false}})");
        EXPECT_TRUE(cfg_off.has_value() && cfg_off->type == IncomingMsgType::ConfigSync && !cfg_off->config.use_gili_start);

        auto close_msg = parse_incoming_message(R"({"type":"flyout_close"})");
        EXPECT_TRUE(close_msg.has_value() && close_msg->type == IncomingMsgType::FlyoutClose);

        auto vis_open = parse_json(build_flyout_visibility_message(true, "start"));
        EXPECT_TRUE(vis_open.has_value()
            && vis_open->get_string("type") == "flyout_visibility"
            && vis_open->get_bool("open", false)
            && vis_open->get_string("target") == "start");

        auto vis_closed = parse_json(build_flyout_visibility_message(false, ""));
        EXPECT_TRUE(vis_closed.has_value()
            && vis_closed->get_string("type") == "flyout_visibility"
            && !vis_closed->get_bool("open", true)
            && vis_closed->get_string("target").empty());
    }

    // 14. Quick Todo NLP parser & presets
    {
        using namespace gili;
        SYSTEMTIME ref{};
        ref.wYear = 2026;
        ref.wMonth = 12;
        ref.wDay = 9;       // Wednesday
        ref.wDayOfWeek = 3; // Wed
        ref.wHour = 10;
        ref.wMinute = 0;

        auto r1 = parse_quick_todo_nlp("Meeting tim besok 14:00", true, &ref);
        EXPECT_TRUE(r1.has_date && r1.has_time);
        EXPECT_TRUE(r1.clean_text == "Meeting tim");
        EXPECT_TRUE(r1.due_badge == "Tomorrow");
        EXPECT_TRUE(r1.due_time == "14:00");
        EXPECT_TRUE(r1.is_upcoming);

        auto r2 = parse_quick_todo_nlp("Call mom at 3pm", false, &ref);
        EXPECT_TRUE(r2.has_date && r2.has_time);
        EXPECT_TRUE(r2.clean_text == "Call mom");
        EXPECT_TRUE(r2.due_badge == "Today");
        EXPECT_TRUE(r2.due_time == "15:00");
        EXPECT_TRUE(!r2.is_upcoming);

        auto r3 = parse_quick_todo_nlp("Bayar kosan jumat", true, &ref);
        EXPECT_TRUE(r3.has_date && !r3.has_time);
        EXPECT_TRUE(r3.clean_text == "Bayar kosan");
        EXPECT_TRUE(r3.due_badge == "Fri");
        EXPECT_TRUE(r3.is_upcoming);

        // Bare number should NOT false-positive as a time
        auto r4 = parse_quick_todo_nlp("Beli 2 kopi susu", true, &ref);
        EXPECT_TRUE(!r4.has_date && !r4.has_time);
        EXPECT_TRUE(r4.clean_text == "Beli 2 kopi susu");

        // Manual preset toggle on/off
        NotchQuickCaptureState qc{};
        quick_todo_toggle_preset(qc, 1, true, &ref);
        EXPECT_TRUE(qc.manual_preset == 1 && qc.has_effective_due() && qc.effective_due_badge() == "Tomorrow");
        quick_todo_toggle_preset(qc, 1, true, &ref);
        EXPECT_TRUE(qc.manual_preset == -1 && !qc.has_effective_due());

        // Custom date/time picker toggle + 15m step + midnight wrap
        quick_todo_toggle_custom_picker(qc, true, &ref);
        EXPECT_TRUE(qc.custom_picker_open && qc.manual_preset == 3 && qc.manual_has_time);
        EXPECT_TRUE(qc.custom_hour == 10 && qc.custom_minute == 15);
        quick_todo_step_custom_picker(qc, 0, -15, true, &ref);
        EXPECT_TRUE(qc.custom_hour == 10 && qc.custom_minute == 0);
        quick_todo_step_custom_picker(qc, 1, 0, true, &ref);
        EXPECT_TRUE(qc.custom_day_offset == 1 && qc.effective_due_badge() == "Tomorrow");
    }
    // Suite 15: Notch Compact / Default / Large expanded tab sizing
    {
        using namespace gili;
        EXPECT_NEAR(notch_expanded_content_scale(NotchSizePreset::Compact), 0.80f, 0.001f);
        EXPECT_NEAR(notch_expanded_content_scale(NotchSizePreset::Default), 1.0f, 0.001f);
        EXPECT_NEAR(notch_expanded_content_scale(NotchSizePreset::Large), 1.0f, 0.001f);

        NotchConfig cfg{};
        cfg.shape = NotchShape::Notch;
        cfg.position = NotchPosition::Top;
        cfg.ears_enabled = true;
        cfg.tab_size_preset = NotchSizePreset::Compact;
        float w = 0, h = 0, rb = 0, re = 0;
        compute_notch_expanded_dimensions(cfg, w, h, rb, re);
        EXPECT_NEAR(w, 544.0f, 0.01f);
        EXPECT_NEAR(h, 221.0f, 0.01f);
        EXPECT_NEAR(rb, 26.0f, 0.01f);
        EXPECT_NEAR(re, 18.0f, 0.01f);

        cfg.position = NotchPosition::Bottom;
        compute_notch_expanded_dimensions(cfg, w, h, rb, re);
        EXPECT_NEAR(w, 544.0f, 0.01f);
        EXPECT_NEAR(h, 251.0f, 0.01f);

        cfg.position = NotchPosition::Top;
        cfg.tab_size_preset = NotchSizePreset::Default;
        compute_notch_expanded_dimensions(cfg, w, h, rb, re);
        EXPECT_NEAR(w, 680.0f, 0.01f);
        EXPECT_NEAR(h, 276.0f, 0.01f);
    }

    // Suite 16: Native AI Chat tab registration & IPC parsing
    {
        using namespace gili;
        EXPECT_TRUE(notch_tab_id_from_name("ai_chat") == kNotchAiChatTabId);
        auto def_order = notch_default_tab_order();
        EXPECT_TRUE(notch_tab_position(def_order, kNotchAiChatTabId) >= 0);

        auto parsed = parse_json(
            R"({"activeProvider":"openai","activeModelId":"gpt-4o-mini","activeModelLabel":"GPT-4o Mini","hasApiKey":true,"giliFreeAvailable":false,"usingGiliFree":false,"isStreaming":true,"availableModels":[{"provider":"openai","modelId":"gpt-4o-mini","label":"GPT-4o Mini","isFree":false}],"messages":[{"id":"u1","role":"user","content":"Hi"},{"id":"a1","role":"assistant","content":"Hello!","modelName":"GPT-4o Mini","isStreaming":true}]})"
        );
        EXPECT_TRUE(parsed.has_value());
        NotchAiChatState ai{};
        ai.input_text = "keep local draft";
        apply_notch_ai_chat_json(*parsed, ai);
        EXPECT_TRUE(ai.has_api_key && ai.is_streaming);
        EXPECT_TRUE(ai.active_provider == "openai" && ai.active_model_id == "gpt-4o-mini");
        EXPECT_TRUE(ai.available_models.size() == 1);
        EXPECT_TRUE(ai.messages.size() == 2 && ai.messages[1].content == "Hello!");
        EXPECT_TRUE(ai.input_text == "keep local draft");
    }

    // Suite 17: Native AI Block Markdown parser (headings, lists, code blocks, links, gili_action strip)
    {
        using namespace gili;
        const std::string md =
            "## Ringkasan\n"
            "\n"
            "Halo **dunia** dan *miring* serta `kode()` di [Gili](https://example.com).\n"
            "\n"
            "- Item pertama\n"
            "  - Sub item\n"
            "1. Langkah satu\n"
            "\n"
            "> Kutipan penting\n"
            "\n"
            "---\n"
            "\n"
            "```rust\n"
            "let x = 42;\n"
            "```\n"
            "\n"
            "```gili_action\n"
            "{\"action\":\"add_todo\"}\n"
            "```\n";
        auto blocks = parse_ai_markdown_blocks(md);
        EXPECT_TRUE(blocks.size() == 8);
        EXPECT_TRUE(blocks[0].kind == AiMdBlockKind::Heading && blocks[0].heading_level == 2 && blocks[0].display_text == L"Ringkasan");
        EXPECT_TRUE(blocks[1].kind == AiMdBlockKind::Paragraph && blocks[1].display_text.find(L"**") == std::wstring::npos);
        bool saw_bold = false, saw_italic = false, saw_code = false, saw_link = false;
        for (const auto& sp : blocks[1].spans) {
            if (sp.bold) saw_bold = true;
            if (sp.italic) saw_italic = true;
            if (sp.code) saw_code = true;
            if (sp.is_link && sp.href == "https://example.com") saw_link = true;
        }
        EXPECT_TRUE(saw_bold && saw_italic && saw_code && saw_link);
        EXPECT_TRUE(blocks[2].kind == AiMdBlockKind::ListItem && blocks[2].list_indent == 0 && blocks[2].list_marker == L"\u2022");
        EXPECT_TRUE(blocks[3].kind == AiMdBlockKind::ListItem && blocks[3].list_indent == 1);
        EXPECT_TRUE(blocks[4].kind == AiMdBlockKind::ListItem && blocks[4].list_marker == L"1.");
        EXPECT_TRUE(blocks[5].kind == AiMdBlockKind::Blockquote);
        EXPECT_TRUE(blocks[6].kind == AiMdBlockKind::HorizontalRule);
        EXPECT_TRUE(blocks[7].kind == AiMdBlockKind::CodeBlock && blocks[7].code_language == "rust" && blocks[7].raw_code_utf8 == "let x = 42;");
    }

    if (g_failures == 0) {
        std::printf("ALL C++ TASKBAR UNIT TESTS PASSED (17 suites)\n");
        return 0;
    }
    std::fprintf(stderr, "FAILED %d assertions\n", g_failures);
    return 1;
}
