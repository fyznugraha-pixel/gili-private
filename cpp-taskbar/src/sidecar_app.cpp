#include "sidecar_app.h"
#include "core/dock_items.h"
#include "core/dock_modules.h"
#include "core/i18n.h"
#include "core/types.h"
#include "flyouts/flyout_os_scanner.h"
#include "flyouts/flyout_window.h"
#include "ipc/pipe_client.h"
#include "ipc/protocol.h"
#include "notch/notch_app_logos.h"
#include "notch/notch_geometry.h"
#include "notch/notch_lucide_icons.h"
#include "notch/notch_window.h"
#include "render/dcomp_host.h"
#include "standby/standby_ipc.h"
#include "standby/standby_render_common.h"
#include "standby/standby_window.h"
#include "win32/dock_window.h"
#include "win32/monitor_manager.h"
#include "win32/standalone_apps.h"

#include <Windows.h>
#include <shellapi.h>
#include <timeapi.h>
#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace gili {

namespace {

constexpr wchar_t kControllerClass[] = L"GiliCppTaskbarControllerClass";
constexpr UINT_PTR kStandaloneQuitTimer = 100;
constexpr UINT_PTR kParentCheckTimer = 101;
constexpr UINT_PTR kDailyModuleRolloverTimer = 106;
constexpr UINT_PTR kStandaloneRefreshTimer = 102;
constexpr UINT_PTR kStandaloneSpectrumTimer = 103;
constexpr UINT_PTR kPrewarmFlyoutsTimer = 104;
constexpr UINT_PTR kDisplayChangeTimer = 107;
constexpr UINT kWmStandbyCleanup = WM_APP + 25;

std::string ascii_lower_basename(const std::string& raw) {
    size_t pos = raw.find_last_of("\\/");
    std::string base = (pos == std::string::npos) ? raw : raw.substr(pos + 1);
    for (char& ch : base) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    }
    return base;
}

bool is_generic_host_exe_name(const std::string& exe_lower) {
    return exe_lower == "applicationframehost.exe"
        || exe_lower == "cmd.exe"
        || exe_lower == "powershell.exe"
        || exe_lower == "pwsh.exe"
        || exe_lower == "rundll32.exe"
        || exe_lower == "svchost.exe"
        || exe_lower == "wwahost.exe";
}

bool is_shell_desktop_or_tray_window(HWND hwnd) {
    wchar_t cls[64]{};
    if (!hwnd || GetClassNameW(hwnd, cls, 64) <= 0) return false;
    return wcscmp(cls, L"Progman") == 0
        || wcscmp(cls, L"WorkerW") == 0
        || wcscmp(cls, L"Shell_TrayWnd") == 0
        || wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0
        || wcscmp(cls, L"NotifyIconOverflowWindow") == 0;
}

std::string query_window_exe_lower(HWND hwnd) {
    DWORD pid = 0;
    if (!hwnd || GetWindowThreadProcessId(hwnd, &pid) == 0 || pid == 0) return {};
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return {};
    wchar_t buf[MAX_PATH * 2]{};
    DWORD len = static_cast<DWORD>(std::size(buf));
    std::string out;
    if (QueryFullProcessImageNameW(proc, 0, buf, &len) && len > 0) {
        std::wstring ws(buf, len);
        size_t pos = ws.find_last_of(L"\\/");
        std::wstring wbase = (pos == std::wstring::npos) ? ws : ws.substr(pos + 1);
        int utf8_len = WideCharToMultiByte(CP_UTF8, 0, wbase.c_str(), static_cast<int>(wbase.size()), nullptr, 0, nullptr, nullptr);
        if (utf8_len > 0) {
            out.resize(static_cast<size_t>(utf8_len));
            WideCharToMultiByte(CP_UTF8, 0, wbase.c_str(), static_cast<int>(wbase.size()), out.data(), utf8_len, nullptr, nullptr);
            for (char& ch : out) {
                if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
            }
        }
    }
    CloseHandle(proc);
    return out;
}

struct CliOptions {
    std::wstring pipe_name;
    DWORD parent_pid = 0;
    bool standalone = false;
    bool enable_notch = false;
    bool demo_notch = false;
    bool demo_notch_expanded = false;
    int demo_notch_tab = 0;
    std::string demo_notch_overlay;
    std::wstring screenshot_notch_path;
    NotchConfig initial_notch_cfg;
    bool demo_standby = false;
    bool demo_standby_night = false;
    std::string demo_standby_screen = "widgets";
    std::wstring screenshot_standby_path;
    bool diag = false;
    bool demo_modules = false;
    std::string demo_module_view = "full";
    std::string demo_flyout;
    std::vector<std::string> requested_modules;
    DWORD standalone_duration_ms = 0;
    NavbarConfig initial_cfg;
    bool in_process = false;
    PipeClient::InprocOutgoingCb inproc_cb = nullptr;
    std::function<void(PipeClient*)> on_pipe_ready;
    std::function<void()> on_pipe_teardown;
};

std::string narrow_ascii(const std::wstring& ws) {
    std::string out;
    out.reserve(ws.size());
    for (wchar_t ch : ws) {
        out.push_back(static_cast<char>(ch & 0x7F));
    }
    return out;
}

CliOptions parse_cli_args() {
    CliOptions opts{};
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return opts;

    bool explicit_theme = false;
    bool explicit_refract = false;
    for (int i = 1; i < argc; ++i) {
        std::wstring arg = argv[i];
        if (arg == L"--pipe" && i + 1 < argc) {
            opts.pipe_name = argv[++i];
        } else if (arg == L"--parent-pid" && i + 1 < argc) {
            opts.parent_pid = static_cast<DWORD>(_wtoi(argv[++i]));
        } else if (arg == L"--standalone") {
            opts.standalone = true;
        } else if (arg == L"--enable-notch") {
            opts.enable_notch = true;
        } else if (arg == L"--demo-notch") {
            opts.demo_notch = true;
        } else if (arg == L"--expanded") {
            opts.demo_notch_expanded = true;
        } else if (arg == L"--notch-tab" && i + 1 < argc) {
            opts.demo_notch_tab = _wtoi(argv[++i]);
        } else if (arg == L"--notch-overlay" && i + 1 < argc) {
            opts.demo_notch_overlay = narrow_ascii(argv[++i]);
        } else if (arg == L"--screenshot-notch" && i + 1 < argc) {
            opts.screenshot_notch_path = argv[++i];
            opts.demo_notch = true;
        } else if (arg == L"--demo-standby") {
            opts.demo_standby = true;
        } else if (arg == L"--standby-night") {
            opts.demo_standby_night = true;
        } else if (arg == L"--standby-screen" && i + 1 < argc) {
            opts.demo_standby_screen = narrow_ascii(argv[++i]);
        } else if (arg == L"--screenshot-standby" && i + 1 < argc) {
            opts.screenshot_standby_path = argv[++i];
            opts.demo_standby = true;
        } else if (arg == L"--notch-pos" && i + 1 < argc) {
            opts.initial_notch_cfg.position = parse_notch_position(narrow_ascii(argv[++i]));
        } else if (arg == L"--notch-shape" && i + 1 < argc) {
            std::string sh = narrow_ascii(argv[++i]);
            opts.initial_notch_cfg.shape = (sh == "island") ? NotchShape::Island : NotchShape::Notch;
        } else if (arg == L"--notch-style" && i + 1 < argc) {
            opts.initial_notch_cfg.idle_style = parse_notch_idle_style(narrow_ascii(argv[++i]));
        } else if (arg == L"--notch-theme" && i + 1 < argc) {
            std::string th = narrow_ascii(argv[++i]);
            opts.initial_notch_cfg.theme_mode = (th == "light") ? NotchThemeMode::Light : NotchThemeMode::Dark;
        } else if (arg == L"--notch-surface" && i + 1 < argc) {
            std::string sm = narrow_ascii(argv[++i]);
            if (sm == "solid") {
                opts.initial_notch_cfg.surface_mode = NotchSurfaceMode::Solid;
                opts.initial_notch_cfg.opacity = 1.0f;
                opts.initial_notch_cfg.blur = 0.0f;
            } else if (sm == "clear") {
                opts.initial_notch_cfg.surface_mode = NotchSurfaceMode::Clear;
                opts.initial_notch_cfg.opacity = 0.54f;
                opts.initial_notch_cfg.blur = 45.0f;
            } else {
                opts.initial_notch_cfg.surface_mode = NotchSurfaceMode::Glass;
                opts.initial_notch_cfg.opacity = 0.78f;
                opts.initial_notch_cfg.blur = 68.0f;
            }
        } else if (arg == L"--optical-refract") {
            opts.initial_cfg.optical_refraction = true;
            explicit_refract = true;
        } else if (arg == L"--no-optical-refract") {
            opts.initial_cfg.optical_refraction = false;
            explicit_refract = true;
        } else if (arg == L"--diag") {
            opts.diag = true;
        } else if (arg == L"--demo-flyout" && i + 1 < argc) {
            opts.demo_flyout = narrow_ascii(argv[++i]);
        } else if (arg == L"--duration-ms" && i + 1 < argc) {
            opts.standalone_duration_ms = static_cast<DWORD>(_wtoi(argv[++i]));
        } else if (arg == L"--shape" && i + 1 < argc) {
            std::string s = narrow_ascii(argv[++i]);
            if (s == "anchored") opts.initial_cfg.shape = DockShape::Anchored;
            else if (s == "fullWidth") opts.initial_cfg.shape = DockShape::FullWidth;
            else opts.initial_cfg.shape = DockShape::Floating;
        } else if (arg == L"--position" && i + 1 < argc) {
            std::string p = narrow_ascii(argv[++i]);
            if (p == "top") opts.initial_cfg.position = DockPosition::Top;
            else if (p == "left") opts.initial_cfg.position = DockPosition::Left;
            else if (p == "right") opts.initial_cfg.position = DockPosition::Right;
            else opts.initial_cfg.position = DockPosition::Bottom;
        } else if (arg == L"--style" && i + 1 < argc) {
            std::string st = narrow_ascii(argv[++i]);
            if (st == "solid") {
                opts.initial_cfg.style = DockStyle::Solid;
                opts.initial_cfg.opacity = 100.0f;
            } else {
                opts.initial_cfg.style = DockStyle::Liquid;
                opts.initial_cfg.opacity = 72.0f;
                opts.initial_cfg.blur = 60.0f;
            }
        } else if (arg == L"--icon-theme" && i + 1 < argc) {
            opts.initial_cfg.icon_theme = narrow_ascii(argv[++i]);
        } else if (arg == L"--icon-size" && i + 1 < argc) {
            opts.initial_cfg.icon_size = std::clamp(static_cast<float>(_wtoi(argv[++i])), 20.0f, 44.0f);
        } else if (arg == L"--demo-modules") {
            opts.demo_modules = true;
        } else if (arg == L"--demo-batch1") {
            opts.demo_modules = true;
            opts.requested_modules = {
                "acara_berikutnya", "to_do_fokus", "pomodoro", "catat_cepat",
                "clipboard", "water_tracker", "kalender_mini", "streak_kebiasaan"
            };
        } else if (arg == L"--demo-batch2") {
            opts.demo_modules = true;
            opts.requested_modules = {
                "tangkap_layar", "peluncur_cepat", "hitung_mundur", "kalkulator_konverter",
                "waktu_layar", "jadwal_kelas", "text_snippet", "drop_zone_mini"
            };
        } else if (arg == L"--demo-batch3") {
            opts.demo_modules = true;
            opts.requested_modules = {
                "pantau_sistem", "jaringan", "baterai_daya", "output_audio",
                "desktop_virtual", "mode_fokus", "gpu_suhu", "penyimpanan"
            };
        } else if (arg == L"--demo-batch4") {
            opts.demo_modules = true;
            opts.requested_modules = {
                "privasi_kamera_mic", "mixer_suara", "baterai_perangkat", "hotspot_vpn",
                "sedang_diputar", "cuaca", "jam_dunia", "visualizer"
            };
        } else if (arg == L"--demo-batch5") {
            opts.demo_modules = true;
            opts.requested_modules = {
                "kontrol_media", "kutipan_harian", "suara_ambient", "progres_hari",
                "waktu_sholat", "kualitas_udara", "check_in_mood", "istirahat_mata"
            };
        } else if (arg == L"--module-style" && i + 1 < argc) {
            opts.initial_cfg.module_style = narrow_ascii(argv[++i]);
        } else if (arg == L"--module-color" && i + 1 < argc) {
            opts.initial_cfg.module_custom_color = narrow_ascii(argv[++i]);
            opts.initial_cfg.module_style = "custom";
        } else if (arg == L"--module-view" && i + 1 < argc) {
            opts.demo_module_view = narrow_ascii(argv[++i]);
        } else if (arg == L"--modules" && i + 1 < argc) {
            std::string list = narrow_ascii(argv[++i]);
            std::stringstream ss(list);
            std::string tok;
            while (std::getline(ss, tok, ',')) {
                if (!tok.empty()) opts.requested_modules.push_back(tok);
            }
            if (!opts.requested_modules.empty()) opts.demo_modules = true;
        } else if (arg == L"--color" && i + 1 < argc) {
            opts.initial_cfg.background = DockBackground::Custom;
            opts.initial_cfg.custom_color = narrow_ascii(argv[++i]);
            explicit_theme = true;
        } else if (arg == L"--theme" && i + 1 < argc) {
            std::string th = narrow_ascii(argv[++i]);
            explicit_theme = true;
            if (th == "light" || th == "white") {
                opts.initial_cfg.background = DockBackground::Custom;
                opts.initial_cfg.custom_color = "#ffffff";
                opts.initial_cfg.opacity = 72.0f;
                opts.initial_cfg.blur = 60.0f;
            } else {
                opts.initial_cfg.background = DockBackground::Black;
                opts.initial_cfg.custom_color.clear();
            }
        }
    }
    if (opts.standalone && opts.initial_cfg.style == DockStyle::Liquid) {
        // Default standalone Liquid Glass preview to crystal-clear glass + optical rim refraction
        if (!explicit_theme) {
            opts.initial_cfg.background = DockBackground::Black;
            opts.initial_cfg.custom_color.clear();
            opts.initial_cfg.opacity = 72.0f;
            opts.initial_cfg.blur = 60.0f;
        }
        if (!explicit_refract) {
            opts.initial_cfg.optical_refraction = true;
        }
    }
    LocalFree(argv);
    return opts;
}

class SidecarApp {
public:
    SidecarApp(HINSTANCE hinst, CliOptions opts)
        : hinst_(hinst), opts_(std::move(opts)), current_cfg_(opts_.initial_cfg) {}

    ~SidecarApp() {
        shutdown();
    }

    int run() {
        if (!dcomp_.initialize()) {
            return 2;
        }
        if (!create_controller_window()) {
            return 3;
        }
        install_win_event_hooks();
        flyout_.create(
            hinst_,
            dcomp_,
            [this](const FlyoutActionEvent& ev) {
                if (ev.action == "set_master_volume") {
                    current_telemetry_.volume = std::clamp(static_cast<float>(ev.value), 0.0f, 1.0f);
                    if (current_telemetry_.volume > 0.005f) current_telemetry_.muted = false;
                    for (auto& d : docks_) d->apply_telemetry(current_telemetry_);
                    for (auto& n : notches_) if (n) n->apply_telemetry(current_telemetry_);
                } else if (ev.action == "set_master_mute") {
                    current_telemetry_.muted = ev.flag;
                    for (auto& d : docks_) d->apply_telemetry(current_telemetry_);
                    for (auto& n : notches_) if (n) n->apply_telemetry(current_telemetry_);
                } else if (ev.action == "set_brightness") {
                    JsonObject ctrl;
                    ctrl["brightness"] = ev.value;
                    JsonObject delta;
                    delta["control"] = JsonValue(std::move(ctrl));
                    JsonValue msg(std::move(delta));
                    for (auto& n : notches_) if (n) n->apply_notch_data_json(msg);
                } else if (ev.action == "toggle_dnd" || ev.action == "toggle_focus_session") {
                    JsonObject ctrl;
                    ctrl["dndActive"] = ev.flag;
                    JsonObject notifs;
                    notifs["dndActive"] = ev.flag;
                    JsonObject delta;
                    delta["control"] = JsonValue(std::move(ctrl));
                    delta["notifications"] = JsonValue(std::move(notifs));
                    JsonValue msg(std::move(delta));
                    for (auto& n : notches_) if (n) n->apply_notch_data_json(msg);
                } else if (ev.action == "set_app_volume" || ev.action == "set_app_mute") {
                    JsonObject ad;
                    ad["pid"] = static_cast<double>(ev.pid);
                    ad["name"] = ev.extra;
                    if (ev.action == "set_app_volume") ad["volume"] = ev.value;
                    if (ev.action == "set_app_mute") ad["muted"] = ev.flag;
                    JsonObject mx;
                    mx["appDelta"] = JsonValue(std::move(ad));
                    JsonObject delta;
                    delta["mixer"] = JsonValue(std::move(mx));
                    JsonValue msg(std::move(delta));
                    for (auto& n : notches_) if (n) n->apply_notch_data_json(msg);
                } else if (ev.action == "set_mic_volume" || ev.action == "set_mic_mute"
                    || (ev.target == "module:privasi_kamera_mic" && ev.action == "toggle_mic_mute")) {
                    JsonObject mx;
                    if (ev.action == "set_mic_volume") mx["micVolume"] = ev.value;
                    else mx["micMuted"] = ev.flag;
                    JsonObject delta;
                    delta["mixer"] = JsonValue(std::move(mx));
                    JsonValue msg(std::move(delta));
                    for (auto& n : notches_) if (n) n->apply_notch_data_json(msg);
                } else if (ev.target == "module:clipboard" && ev.action == "select_clip") {
                    if (!notches_.empty() && notches_[0]) {
                        notches_[0]->ignore_next_clipboard_event();
                    }
                } else if (ev.action == "set_module_view" && !ev.id.empty()) {
                    const std::string cid = canonicalize_catalog_module_id(ev.id);
                    const std::string next_view = (ev.extra == "full") ? "full" : "compact";
                    for (auto& m : current_cfg_.modules) {
                        if (canonicalize_catalog_module_id(m.id) == cid) {
                            m.view = next_view;
                        }
                    }
                    for (auto& d : docks_) {
                        d->apply_config(current_cfg_);
                    }
                }
                if (pipe_.is_connected()) {
                    pipe_.send_line(build_flyout_action_message(ev));
                    return;
                }
                if (execute_native_flyout_os_action(ev)) {
                    return;
                }
                if (ev.target == "tray" && ev.action == "open_settings") {
                    ShellExecuteW(nullptr, L"open", L"ms-settings:taskbar", nullptr, nullptr, SW_SHOWNORMAL);
                } else if (ev.target == "volume" && (ev.action == "open_mixer_settings" || ev.action == "open_sound_settings")) {
                    ShellExecuteW(nullptr, L"open", ev.action == "open_mixer_settings" ? L"ms-settings:apps-volume" : L"ms-settings:sound", nullptr, nullptr, SW_SHOWNORMAL);
                } else if (ev.target == "quickSettings") {
                    if (ev.action == "open_windows_settings") {
                        ShellExecuteW(nullptr, L"open", L"ms-settings:", nullptr, nullptr, SW_SHOWNORMAL);
                    } else if (ev.action == "open_display_settings") {
                        ShellExecuteW(nullptr, L"open", L"ms-settings:display", nullptr, nullptr, SW_SHOWNORMAL);
                    } else if (ev.action == "open_task_manager") {
                        ShellExecuteW(nullptr, L"open", L"taskmgr.exe", nullptr, nullptr, SW_SHOWNORMAL);
                    } else if (ev.action == "power_action" && ev.id == "screenshot") {
                        ShellExecuteW(nullptr, L"open", L"ms-screenclip:", nullptr, nullptr, SW_SHOWNORMAL);
                    } else if (ev.action == "power_action" && ev.id == "project") {
                        ShellExecuteW(nullptr, L"open", L"DisplaySwitch.exe", nullptr, nullptr, SW_SHOWNORMAL);
                    } else if (ev.action == "open_submenu_settings") {
                        const wchar_t* uri = (ev.id == "wifi") ? L"ms-settings:network-wifi"
                            : (ev.id == "bluetooth" ? L"ms-settings:bluetooth" : L"ms-settings:easeofaccess");
                        ShellExecuteW(nullptr, L"open", uri, nullptr, nullptr, SW_SHOWNORMAL);
                    }
                }
            },
            [this]() {
                if (pipe_.is_connected()) {
                    pipe_.send_line(build_popover_store_save_message(flyout_.export_popover_store_json()));
                }
            },
            [this](const ModuleSnapshot& snap) {
                const std::string cid = canonicalize_catalog_module_id(snap.id);
                bool updated = false;
                for (auto& existing : current_modules_) {
                    if (canonicalize_catalog_module_id(existing.id) == cid) {
                        existing = snap;
                        existing.id = cid;
                        updated = true;
                        break;
                    }
                }
                if (!updated) {
                    ModuleSnapshot copy = snap;
                    copy.id = cid;
                    current_modules_.push_back(std::move(copy));
                }
                for (auto& d : docks_) {
                    d->apply_modules(current_modules_);
                }
            }
        );
        flyout_.set_visibility_callback([this](bool open, const std::string& target) {
            if (pipe_.is_connected()) {
                pipe_.send_line(build_flyout_visibility_message(open, target));
            }
        });
        flyout_.set_request_data_callback([this](const std::string& target) {
            if (pipe_.is_connected() && !target.empty()) {
                pipe_.send_line(build_flyout_request_data_message(target));
            }
        });

        SetTimer(controller_hwnd_, kDailyModuleRolloverTimer, 30000, nullptr);
        if (opts_.parent_pid != 0) {
            parent_handle_ = OpenProcess(SYNCHRONIZE, FALSE, opts_.parent_pid);
            SetTimer(controller_hwnd_, kParentCheckTimer, 1000, nullptr);
        }

        if (opts_.in_process && opts_.inproc_cb) {
            if (!pipe_.connect_inproc(controller_hwnd_, opts_.inproc_cb)) {
                return 4;
            }
            if (opts_.on_pipe_ready) {
                opts_.on_pipe_ready(&pipe_);
            }
            flyout_.set_piped_mode(true);
            auto mons = enumerate_monitors();
            pipe_.send_line(build_hello_message(GetCurrentProcessId(), mons));
            SetTimer(controller_hwnd_, kPrewarmFlyoutsTimer, 700, nullptr);
        } else if (!opts_.standalone && !opts_.pipe_name.empty()) {
            if (!pipe_.connect(opts_.pipe_name, controller_hwnd_)) {
                return 4;
            }
            flyout_.set_piped_mode(true);
            auto mons = enumerate_monitors();
            pipe_.send_line(build_hello_message(GetCurrentProcessId(), mons));
            SetTimer(controller_hwnd_, kPrewarmFlyoutsTimer, 700, nullptr);
        }

        if (opts_.enable_notch && !opts_.demo_notch) {
            ensure_production_notch_created();
        }

        if (opts_.demo_standby) {
            RegisterHotKey(controller_hwnd_, 1, MOD_CONTROL | MOD_SHIFT, 'Q');
            StandbyOpenRequest req{};
            req.monitor.width = 1280;
            req.monitor.height = 720;
            req.animate = false;
            req.top_most = false;
            req.should_focus = opts_.screenshot_standby_path.empty();
            req.config.active_screen = parse_standby_screen(opts_.demo_standby_screen);
            req.config.night_mode = opts_.demo_standby_night ? StandbyNightMode::Always : StandbyNightMode::Off;
            req.config.left_widget = StandbyLeftWidget::ClockAnalog;
            req.config.right_widget = StandbyRightWidget::WeatherPrayer;
            standby_ = std::make_unique<StandbyWindow>();
            standby_->populate_demo_data(opts_.demo_standby_night);
            if (standby_->create_or_update(hinst_, dcomp_, req, false, true)) {
                if (!opts_.screenshot_standby_path.empty()) {
                    standby_->save_snapshot_png(opts_.screenshot_standby_path);
                    return 0;
                }
            }
            if (opts_.standalone_duration_ms > 0) {
                SetTimer(controller_hwnd_, kStandaloneQuitTimer, opts_.standalone_duration_ms, nullptr);
            }
        }

        if (opts_.demo_notch) {
            RegisterHotKey(controller_hwnd_, 1, MOD_CONTROL | MOD_SHIFT, 'Q');
            auto mons = enumerate_monitors();
            if (!mons.empty()) {
                MonitorDescriptor primary = mons[0];
                for (const auto& m : mons) {
                    if (m.is_primary) { primary = m; break; }
                }
                auto demo_n = std::make_unique<NotchWindow>();
                demo_n->create(hinst_, dcomp_, primary, opts_.initial_notch_cfg, true, false);
                if (opts_.demo_notch_tab > 0) {
                    demo_n->set_active_tab(opts_.demo_notch_tab);
                }
                if (!opts_.demo_notch_overlay.empty()) {
                    demo_n->set_control_preview_overlay(opts_.demo_notch_overlay);
                }
                if (opts_.demo_notch_expanded) {
                    demo_n->set_expanded(true);
                }
                if (!opts_.screenshot_notch_path.empty()) {
                    if (opts_.demo_notch_expanded) {
                        for (int k = 0; k < 240; ++k) {
                            SendMessageW(demo_n->hwnd(), WM_TIMER, 410, 0);
                            Sleep(2);
                        }
                    }
                    demo_n->save_snapshot_png(opts_.screenshot_notch_path);
                    demo_n->destroy();
                    return 0;
                }
                demo_n->start_live_media();
                notches_.push_back(std::move(demo_n));
            }
            if (opts_.standalone_duration_ms > 0) {
                SetTimer(controller_hwnd_, kStandaloneQuitTimer, opts_.standalone_duration_ms, nullptr);
            }
        }

        if (opts_.standalone) {
            // Standalone preview exit shortcut: Ctrl+Shift+Q
            RegisterHotKey(controller_hwnd_, 1, MOD_CONTROL | MOD_SHIFT, 'Q');
            if (opts_.demo_modules) {
                populate_standalone_demo_modules();
            }
            current_apps_ = enumerate_standalone_dock_apps();
            current_telemetry_ = query_standalone_telemetry();
            rebuild_dock_windows();
            if (!opts_.demo_flyout.empty() && !docks_.empty()) {
                std::string mod_id;
                FlyoutTarget ft = parse_flyout_target(opts_.demo_flyout, &mod_id);
                if (ft != FlyoutTarget::None) {
                    flyout_.populate_standalone_demo_data(ft);
                    auto pal = docks_[0]->effective_palette();
                    flyout_.open(ft, mod_id, nullptr, docks_[0]->monitor(), current_cfg_, pal);
                }
            }
            SetTimer(controller_hwnd_, kStandaloneRefreshTimer, 2000, nullptr);
            if (opts_.demo_modules) {
                SetTimer(controller_hwnd_, kStandaloneSpectrumTimer, 50, nullptr);
            }
            if (opts_.diag && !docks_.empty()) {
                write_diag_snapshot();
            }
        }

        if (opts_.standalone && opts_.standalone_duration_ms > 0) {
            SetTimer(controller_hwnd_, kStandaloneQuitTimer, opts_.standalone_duration_ms, nullptr);
        }

        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (opts_.diag && !docks_.empty()) {
            write_diag_snapshot();
        }
        return static_cast<int>(msg.wParam);
    }

private:
    HINSTANCE hinst_ = nullptr;
    CliOptions opts_;
    NavbarConfig current_cfg_;
    std::vector<DockAppItem> current_apps_;
    SystemTrayTelemetry current_telemetry_;
    std::vector<ModuleSnapshot> current_modules_;
    AudioSpectrumState current_spectrum_{};
    float demo_phase_ = 0.0f;
    DCompSharedDevice dcomp_;
    PipeClient pipe_;
    HWND controller_hwnd_ = nullptr;
    HANDLE parent_handle_ = nullptr;
    NativeFlyoutWindow flyout_;
    std::vector<std::unique_ptr<DockWindow>> docks_;
    std::vector<std::unique_ptr<NotchWindow>> notches_;
    JsonValue last_notch_config_payload_;
    JsonValue last_notch_data_payload_;
    std::string active_notch_target_mon_ = "primary";
    std::string last_dock_media_key_;
    std::unique_ptr<StandbyWindow> standby_;
    HWINEVENTHOOK hook_fg_ = nullptr;
    HWINEVENTHOOK hook_min_ = nullptr;
    HWINEVENTHOOK hook_destroy_ = nullptr;
    ULONGLONG last_apps_refresh_ping_ms_ = 0;

    static inline SidecarApp* g_win_event_app_ = nullptr;

    void install_win_event_hooks() {
        if (opts_.demo_standby || opts_.demo_notch) return;
        g_win_event_app_ = this;
        const DWORD flags = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS;
        if (!hook_fg_) {
            hook_fg_ = SetWinEventHook(
                EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
                nullptr, &SidecarApp::win_event_proc, 0, 0, flags
            );
        }
        if (!hook_min_) {
            hook_min_ = SetWinEventHook(
                EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND,
                nullptr, &SidecarApp::win_event_proc, 0, 0, flags
            );
        }
        if (!hook_destroy_) {
            hook_destroy_ = SetWinEventHook(
                EVENT_OBJECT_DESTROY, EVENT_OBJECT_DESTROY,
                nullptr, &SidecarApp::win_event_proc, 0, 0, flags
            );
        }
    }

    void remove_win_event_hooks() {
        if (hook_fg_) { UnhookWinEvent(hook_fg_); hook_fg_ = nullptr; }
        if (hook_min_) { UnhookWinEvent(hook_min_); hook_min_ = nullptr; }
        if (hook_destroy_) { UnhookWinEvent(hook_destroy_); hook_destroy_ = nullptr; }
        if (g_win_event_app_ == this) g_win_event_app_ = nullptr;
    }

    void request_rust_apps_refresh_debounced() {
        if (!pipe_.is_connected()) return;
        ULONGLONG now = GetTickCount64();
        if (now - last_apps_refresh_ping_ms_ < 100) return;
        last_apps_refresh_ping_ms_ = now;
        pipe_.send_line("{\"type\":\"apps_refresh_request\"}");
    }

    // Reconciles current_apps_ active state directly from live GetForegroundWindow() (<1ms).
    // Returns true if any visual active/running/minimized state changed; sets *out_matched_by_hwnd if known HWND matched.
    bool reconcile_active_app_from_foreground(DWORD event, HWND ev_hwnd, bool* out_matched_by_hwnd = nullptr) {
        if (out_matched_by_hwnd) *out_matched_by_hwnd = false;
        if (current_apps_.empty()) return false;

        HWND fg = GetForegroundWindow();
        if (!fg && event == EVENT_SYSTEM_FOREGROUND && ev_hwnd && IsWindow(ev_hwnd)) {
            fg = ev_hwnd;
        }
        if (fg) {
            DWORD fg_pid = 0;
            GetWindowThreadProcessId(fg, &fg_pid);
            // Clicking our own Gili dock/flyout/notch should never flicker the active indicator off.
            if (fg_pid == GetCurrentProcessId()) {
                if (out_matched_by_hwnd) *out_matched_by_hwnd = true;
                return false;
            }
            if (is_shell_desktop_or_tray_window(fg) || IsIconic(fg)) {
                fg = nullptr;
            }
        }

        HWND root = fg ? GetAncestor(fg, GA_ROOTOWNER) : nullptr;
        const int64_t fg_i64 = reinterpret_cast<int64_t>(fg);
        const int64_t root_i64 = reinterpret_cast<int64_t>(root);
        const int64_t ev_i64 = reinterpret_cast<int64_t>(ev_hwnd);

        int matched_idx = -1;
        bool matched_by_hwnd = false;

        if (fg != nullptr) {
            for (size_t i = 0; i < current_apps_.size(); ++i) {
                for (const auto& w : current_apps_[i].windows) {
                    if (w.hwnd == fg_i64 || (root_i64 != 0 && w.hwnd == root_i64)) {
                        matched_idx = static_cast<int>(i);
                        matched_by_hwnd = true;
                        break;
                    }
                }
                if (matched_by_hwnd) break;
            }
            if (matched_idx < 0) {
                std::string fg_exe = query_window_exe_lower(fg);
                if (!fg_exe.empty() && !is_generic_host_exe_name(fg_exe)) {
                    int exe_matches = 0;
                    int first_match = -1;
                    for (size_t i = 0; i < current_apps_.size(); ++i) {
                        std::string app_exe = ascii_lower_basename(current_apps_[i].exe_name);
                        if (app_exe.empty()) app_exe = ascii_lower_basename(current_apps_[i].target_path);
                        if (!app_exe.empty() && app_exe == fg_exe) {
                            ++exe_matches;
                            if (first_match < 0) first_match = static_cast<int>(i);
                        }
                    }
                    // When multiple apps share a browser exe (e.g. Edge + Edge PWAs), wait for HWND/Rust sync
                    // instead of falsely lighting up the base browser slot.
                    const bool is_shared_browser = (fg_exe == "msedge.exe" || fg_exe == "chrome.exe"
                        || fg_exe == "brave.exe" || fg_exe == "vivaldi.exe" || fg_exe == "opera.exe");
                    if (exe_matches == 1 && !is_shared_browser) {
                        matched_idx = first_match;
                    }
                }
            }
        }

        if (out_matched_by_hwnd) *out_matched_by_hwnd = matched_by_hwnd;

        bool changed = false;
        for (size_t i = 0; i < current_apps_.size(); ++i) {
            auto& app = current_apps_[i];
            const bool want_active = (static_cast<int>(i) == matched_idx);
            if (app.is_active != want_active) {
                app.is_active = want_active;
                changed = true;
            }
            if (want_active && !app.is_running) {
                app.is_running = true;
                changed = true;
            }
            for (auto& w : app.windows) {
                bool w_act = want_active && (
                    w.hwnd == fg_i64
                    || (root_i64 != 0 && w.hwnd == root_i64)
                    || (!matched_by_hwnd && app.windows.size() == 1)
                );
                if (w.is_active != w_act) {
                    w.is_active = w_act;
                    changed = true;
                }
                if (ev_i64 != 0 && w.hwnd == ev_i64) {
                    if (event == EVENT_SYSTEM_MINIMIZESTART && !w.is_minimized) {
                        w.is_minimized = true;
                        changed = true;
                    } else if (event == EVENT_SYSTEM_MINIMIZEEND && w.is_minimized) {
                        w.is_minimized = false;
                        changed = true;
                    }
                }
            }
        }
        return changed;
    }

    void handle_win_event(DWORD event, HWND hwnd, LONG idObject, LONG idChild) {
        if (docks_.empty()) return;

        if (event == EVENT_OBJECT_DESTROY) {
            if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF || !hwnd) return;
            const int64_t target = reinterpret_cast<int64_t>(hwnd);
            bool removed = false;
            for (auto it = current_apps_.begin(); it != current_apps_.end(); ) {
                auto& wins = it->windows;
                auto w_it = std::remove_if(wins.begin(), wins.end(), [&](const DockAppWindow& w) {
                    return w.hwnd == target;
                });
                if (w_it != wins.end()) {
                    wins.erase(w_it, wins.end());
                    removed = true;
                    if (wins.empty()) {
                        it->is_running = false;
                        it->is_active = false;
                        if (!it->is_pinned) {
                            it = current_apps_.erase(it);
                            continue;
                        }
                    }
                }
                ++it;
            }
            if (removed) {
                reconcile_active_app_from_foreground(EVENT_SYSTEM_FOREGROUND, nullptr, nullptr);
                for (auto& d : docks_) d->apply_apps(current_apps_);
                request_rust_apps_refresh_debounced();
            }
            return;
        }

        bool matched_by_hwnd = false;
        bool changed = reconcile_active_app_from_foreground(event, hwnd, &matched_by_hwnd);
        if (changed) {
            for (auto& d : docks_) d->apply_apps(current_apps_);
        }
        if (event == EVENT_SYSTEM_FOREGROUND) {
            for (auto& d : docks_) d->refresh_visibility_now();
        }
        if (!matched_by_hwnd || event == EVENT_SYSTEM_MINIMIZESTART || event == EVENT_SYSTEM_MINIMIZEEND) {
            request_rust_apps_refresh_debounced();
        }
    }

    static void CALLBACK win_event_proc(
        HWINEVENTHOOK, DWORD event, HWND hwnd, LONG idObject, LONG idChild, DWORD, DWORD
    ) {
        if (g_win_event_app_) {
            g_win_event_app_->handle_win_event(event, hwnd, idObject, idChild);
        }
    }

    void write_diag_snapshot() {
        wchar_t tmp[MAX_PATH]{};
        GetTempPathW(MAX_PATH, tmp);
        std::wstring path = std::wstring(tmp) + L"gili_taskbar_diag.txt";
        HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f != INVALID_HANDLE_VALUE) {
            char buf[160]{};
            int n = std::snprintf(buf, sizeof(buf), "shader_refract=%d opt_stage=%d dxgi_capture=%d dxgi_hr=0x%08X docks=%zu apps=%zu\n",
                docks_[0]->is_optical_shader_active() ? 1 : 0,
                docks_[0]->optical_stage(),
                docks_[0]->is_dxgi_capture_ready() ? 1 : 0,
                static_cast<unsigned int>(docks_[0]->dxgi_last_hr()),
                docks_.size(),
                current_apps_.size());
            DWORD written = 0;
            WriteFile(f, buf, static_cast<DWORD>(n), &written, nullptr);
            CloseHandle(f);
        }
    }

    static std::vector<MonitorDescriptor> resolve_notch_monitors(const std::string& target_id) {
        auto mons = enumerate_monitors();
        if (mons.empty()) return {};
        std::string low = target_id;
        for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (low == "all") {
            std::stable_sort(mons.begin(), mons.end(), [](const MonitorDescriptor& a, const MonitorDescriptor& b) {
                return a.is_primary && !b.is_primary;
            });
            return mons;
        }
        if (!target_id.empty() && low != "primary") {
            auto matched = select_target_monitors(mons, target_id);
            if (!matched.empty()) return { matched[0] };
        }
        for (const auto& m : mons) {
            if (m.is_primary) return { m };
        }
        return { mons[0] };
    }

    NotchWindow* find_notch_for_cursor() const {
        if (notches_.empty()) return nullptr;
        POINT pt{};
        if (GetCursorPos(&pt)) {
            for (const auto& n : notches_) {
                if (!n) continue;
                const auto& b = n->monitor().bounds;
                if (pt.x >= b.left && pt.x < b.right && pt.y >= b.top && pt.y < b.bottom) {
                    return n.get();
                }
            }
        }
        return notches_[0].get();
    }

    NotchWindow* find_notch_for_foreground_window() const {
        if (notches_.empty()) return nullptr;
        HWND fg = GetForegroundWindow();
        if (fg) {
            HMONITOR hm = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            if (hm && GetMonitorInfoW(hm, &mi)) {
                for (const auto& n : notches_) {
                    if (!n) continue;
                    const auto& b = n->monitor().bounds;
                    if (b.left == mi.rcMonitor.left && b.top == mi.rcMonitor.top) {
                        return n.get();
                    }
                }
            }
        }
        return notches_[0].get();
    }

    void attach_notch_callbacks(NotchWindow* target, bool is_leader) {
        target->set_action_callback([this, target](const NotchActionEvent& ev) {
            if (pipe_.is_connected()) {
                pipe_.send_line(build_notch_action_message(ev));
            }
            // Keep cached snapshots updated even in single-monitor mode so hot-plugged/all-monitor siblings start fresh
            auto merge_cached_data = [&](const std::string& key, const JsonValue& val) {
                JsonObject merged = last_notch_data_payload_.is_object()
                    ? last_notch_data_payload_.as_object()
                    : JsonObject{};
                merged[key] = val;
                last_notch_data_payload_ = JsonValue(std::move(merged));
            };

            // Cross-monitor live state integration WITHOUT mirroring expand/collapse or active tab
            if (ev.action == "sync_store_section" && !ev.id.empty() && !ev.payload.is_null()) {
                if (ev.id == "notch_config") {
                    JsonObject wrap;
                    wrap["config"] = ev.payload;
                    wrap["includeStores"] = false;
                    JsonValue msg(std::move(wrap));
                    if (last_notch_config_payload_.is_object()) {
                        JsonObject updated_cfg = last_notch_config_payload_.as_object();
                        updated_cfg["config"] = ev.payload;
                        last_notch_config_payload_ = JsonValue(std::move(updated_cfg));
                    } else {
                        last_notch_config_payload_ = msg;
                    }
                    if (notches_.size() > 1) {
                        for (auto& sibling : notches_) {
                            if (sibling && sibling.get() != target) {
                                sibling->apply_notch_config_json(msg);
                            }
                        }
                    }
                    sync_notch_dock_edge_offsets();
                } else {
                    merge_cached_data(ev.id, ev.payload);
                    if (notches_.size() > 1) {
                        JsonObject delta;
                        delta[ev.id] = ev.payload;
                        JsonValue msg(std::move(delta));
                        for (auto& sibling : notches_) {
                            if (sibling && sibling.get() != target) {
                                sibling->apply_notch_data_json(msg);
                            }
                        }
                    }
                }
            } else if (ev.action == "set_master_volume" || ev.action == "set_master_mute"
                || ev.action == "set_brightness" || ev.action == "toggle_dnd") {
                // Mirror immediately to Taskbar docks & open flyouts in-process (0ms lag)
                if (ev.action == "set_master_volume") {
                    current_telemetry_.volume = std::clamp(static_cast<float>(ev.value), 0.0f, 1.0f);
                    if (current_telemetry_.volume > 0.005f) current_telemetry_.muted = false;
                    for (auto& d : docks_) d->apply_telemetry(current_telemetry_);
                    JsonObject fd;
                    fd["masterVolume"] = static_cast<double>(current_telemetry_.volume);
                    fd["masterMuted"] = current_telemetry_.muted;
                    JsonValue fmsg(std::move(fd));
                    flyout_.apply_flyout_data_json("volume", fmsg);
                    flyout_.apply_flyout_data_json("quickSettings", fmsg);
                } else if (ev.action == "set_master_mute") {
                    current_telemetry_.muted = ev.flag;
                    for (auto& d : docks_) d->apply_telemetry(current_telemetry_);
                    JsonObject fd;
                    fd["masterMuted"] = ev.flag;
                    JsonValue fmsg(std::move(fd));
                    flyout_.apply_flyout_data_json("volume", fmsg);
                    flyout_.apply_flyout_data_json("quickSettings", fmsg);
                } else if (ev.action == "set_brightness") {
                    JsonObject fd;
                    fd["brightness"] = ev.value;
                    flyout_.apply_flyout_data_json("quickSettings", JsonValue(std::move(fd)));
                } else if (ev.action == "toggle_dnd") {
                    JsonObject fd;
                    fd["dndEnabled"] = ev.flag;
                    fd["dndActive"] = ev.flag;
                    JsonValue fmsg(std::move(fd));
                    flyout_.apply_flyout_data_json("quickSettings", fmsg);
                    flyout_.apply_flyout_data_json("notificationsCalendar", fmsg);
                }
                JsonObject delta;
                JsonObject ctrl;
                if (ev.action == "set_master_volume") ctrl["masterVolume"] = ev.value;
                if (ev.action == "set_brightness") ctrl["brightness"] = ev.value;
                if (ev.action == "toggle_dnd") ctrl["dndActive"] = ev.flag;
                if (!ctrl.empty()) {
                    JsonObject merged_ctrl;
                    if (last_notch_data_payload_.is_object()) {
                        if (const auto* prev_c = last_notch_data_payload_.get("control"); prev_c && prev_c->is_object()) {
                            merged_ctrl = prev_c->as_object();
                        }
                    }
                    for (const auto& kv : ctrl) merged_ctrl[kv.first] = kv.second;
                    merge_cached_data("control", JsonValue(std::move(merged_ctrl)));
                    delta["control"] = JsonValue(std::move(ctrl));
                }
                if (ev.action == "set_master_mute") {
                    JsonObject mx;
                    mx["masterMuted"] = ev.flag;
                    JsonObject merged_mx;
                    if (last_notch_data_payload_.is_object()) {
                        if (const auto* prev_m = last_notch_data_payload_.get("mixer"); prev_m && prev_m->is_object()) {
                            merged_mx = prev_m->as_object();
                        }
                    }
                    merged_mx["masterMuted"] = ev.flag;
                    merge_cached_data("mixer", JsonValue(std::move(merged_mx)));
                    delta["mixer"] = JsonValue(std::move(mx));
                }
                if (notches_.size() > 1) {
                    JsonValue msg(std::move(delta));
                    for (auto& sibling : notches_) {
                        if (sibling && sibling.get() != target) {
                            sibling->apply_notch_data_json(msg);
                        }
                    }
                }
            } else if (ev.action == "set_app_volume" || ev.action == "set_app_mute") {
                flyout_.apply_app_audio_delta(
                    ev.pid,
                    ev.extra,
                    ev.value,
                    ev.action == "set_app_volume",
                    ev.flag,
                    ev.action == "set_app_mute"
                );
                if (notches_.size() > 1) {
                    JsonObject ad;
                    ad["pid"] = static_cast<double>(ev.pid);
                    ad["name"] = ev.extra;
                    if (ev.action == "set_app_volume") ad["volume"] = ev.value;
                    if (ev.action == "set_app_mute") ad["muted"] = ev.flag;
                    JsonObject mx;
                    mx["appDelta"] = JsonValue(std::move(ad));
                    JsonObject delta;
                    delta["mixer"] = JsonValue(std::move(mx));
                    JsonValue msg(std::move(delta));
                    for (auto& sibling : notches_) {
                        if (sibling && sibling.get() != target) {
                            sibling->apply_notch_data_json(msg);
                        }
                    }
                }
            } else if (ev.action == "set_mic_volume" || ev.action == "set_mic_mute") {
                JsonObject fd;
                if (ev.action == "set_mic_volume") fd["micVolume"] = ev.value;
                else fd["micMuted"] = ev.flag;
                JsonValue fmsg(std::move(fd));
                flyout_.apply_flyout_data_json("volume", fmsg);
                flyout_.apply_flyout_data_json("module:privasi_kamera_mic", fmsg);
                if (notches_.size() > 1) {
                    JsonObject mx;
                    if (ev.action == "set_mic_volume") mx["micVolume"] = ev.value;
                    else mx["micMuted"] = ev.flag;
                    JsonObject delta;
                    delta["mixer"] = JsonValue(std::move(mx));
                    JsonValue msg(std::move(delta));
                    for (auto& sibling : notches_) {
                        if (sibling && sibling.get() != target) {
                            sibling->apply_notch_data_json(msg);
                        }
                    }
                }
            }
        });

        if (is_leader) {
            target->set_media_update_callback([this](const NotchMediaState& m) {
                if (standby_ && standby_->is_open()) {
                    standby_->apply_external_media(m);
                }
                for (size_t i = 1; i < notches_.size(); ++i) {
                    if (notches_[i]) {
                        notches_[i]->apply_external_media(m);
                    }
                }
                // Live 0ms media push to Quick Settings media card
                JsonObject qs_media;
                qs_media["hasMedia"] = m.has_media && !m.title.empty();
                qs_media["mediaPlaying"] = m.is_playing;
                qs_media["mediaTitle"] = m.title;
                qs_media["mediaArtist"] = m.artist;
                qs_media["mediaProgress"] = (m.duration_sec > 0.5)
                    ? std::clamp(m.position_sec / m.duration_sec, 0.0, 1.0)
                    : 0.0;
                flyout_.apply_flyout_data_json("quickSettings", JsonValue(std::move(qs_media)));

                // Instant Dock media pill refresh when track or play/pause changes
                std::string mkey = std::string(m.has_media ? "1|" : "0|") + (m.is_playing ? "1|" : "0|") + m.title + "|" + m.artist;
                if (mkey != last_dock_media_key_) {
                    last_dock_media_key_ = std::move(mkey);
                    bool any_mod = false;
                    for (auto& mod : current_modules_) {
                        std::string cid = canonicalize_catalog_module_id(mod.id);
                        if (cid == "sedang_diputar" || cid == "kontrol_media") {
                            mod.primary_text = m.has_media && !m.title.empty() ? m.title : tr("Tidak ada media", "No media");
                            mod.secondary_text = m.has_media ? m.artist : "";
                            mod.active = m.has_media && m.is_playing;
                            any_mod = true;
                        }
                    }
                    if (any_mod) {
                        for (auto& d : docks_) d->apply_modules(current_modules_);
                        flyout_.sync_module_snapshots(current_modules_);
                    }
                }
            });
        } else {
            target->set_media_control_callback([this](SmtcControlKind kind, double seek_sec) {
                if (!notches_.empty() && notches_[0]) {
                    notches_[0]->send_media_control(kind, seek_sec);
                }
            });
            target->set_lyrics_request_callback([this](const std::string& provider, bool force_refresh) {
                if (!notches_.empty() && notches_[0]) {
                    notches_[0]->request_lyrics_refresh(provider, force_refresh);
                }
            });
            target->set_queue_replay_callback([this](int display_idx) {
                if (!notches_.empty() && notches_[0]) {
                    notches_[0]->replay_queue_index(display_idx);
                }
            });
        }
    }

    void sync_notch_windows(const std::string& target_id) {
        active_notch_target_mon_ = target_id.empty() ? "primary" : target_id;
        auto mons = resolve_notch_monitors(active_notch_target_mon_);
        if (mons.empty()) return;

        // 1. Ensure primary/leader Notch (index 0) exists and sits on mons[0]
        if (notches_.empty()) {
            auto leader = std::make_unique<NotchWindow>();
            if (!leader->create(hinst_, dcomp_, mons[0], opts_.initial_notch_cfg, false, false)) {
                return;
            }
            attach_notch_callbacks(leader.get(), true);
            leader->start_live_media();
            notches_.push_back(std::move(leader));
        } else if (notches_[0]) {
            notches_[0]->update_monitor(mons[0]);
        }

        // 2. Trim extra secondary Notches if monitor count shrank or user switched off "all"
        while (notches_.size() > mons.size()) {
            if (notches_.back()) notches_.back()->destroy();
            notches_.pop_back();
        }

        // 3. Update existing secondary Notches & create new ones for additional monitors
        for (size_t i = 1; i < mons.size(); ++i) {
            if (i < notches_.size() && notches_[i]) {
                notches_[i]->update_monitor(mons[i]);
            } else {
                auto sec = std::make_unique<NotchWindow>();
                if (sec->create(hinst_, dcomp_, mons[i], opts_.initial_notch_cfg, false, true)) {
                    attach_notch_callbacks(sec.get(), false);
                    if (last_notch_config_payload_.is_object()) {
                        sec->apply_notch_config_json(last_notch_config_payload_);
                    }
                    if (last_notch_data_payload_.is_object()) {
                        sec->apply_notch_data_json(last_notch_data_payload_);
                    }
                    sec->apply_telemetry(current_telemetry_);
                    sec->apply_audio_spectrum(current_spectrum_);
                    if (!notches_.empty() && notches_[0]) {
                        sec->apply_external_media(notches_[0]->media_state());
                    }
                    notches_.push_back(std::move(sec));
                }
            }
        }
        sync_notch_dock_edge_offsets();
    }

    void sync_notch_dock_edge_offsets() {
        for (auto& n : notches_) {
            if (!n) continue;
            int inset_px = 0;
            if (current_cfg_.enabled && !current_cfg_.auto_hide) {
                const auto& nb = n->monitor().bounds;
                const NotchPosition npos = n->position();
                bool same_edge = false;
                if (current_cfg_.position == DockPosition::Top &&
                    (npos == NotchPosition::Top || npos == NotchPosition::TopLeft || npos == NotchPosition::TopRight)) {
                    same_edge = true;
                } else if (current_cfg_.position == DockPosition::Bottom &&
                    (npos == NotchPosition::Bottom || npos == NotchPosition::BottomLeft || npos == NotchPosition::BottomRight)) {
                    same_edge = true;
                } else if (current_cfg_.position == DockPosition::Left && npos == NotchPosition::Left) {
                    same_edge = true;
                } else if (current_cfg_.position == DockPosition::Right && npos == NotchPosition::Right) {
                    same_edge = true;
                }
                if (same_edge) {
                    for (const auto& d : docks_) {
                        if (!d) continue;
                        const auto& db = d->monitor().bounds;
                        if (db.left == nb.left && db.top == nb.top) {
                            float dpr = std::max(1.0f, d->monitor().dpi_scale);
                            float dock_css = (current_cfg_.position == DockPosition::Left || current_cfg_.position == DockPosition::Right)
                                ? d->dock_width_css()
                                : d->dock_height_css();
                            float margin_css = (current_cfg_.shape == DockShape::FullWidth) ? 2.0f : 12.0f;
                            inset_px = std::max(0, static_cast<int>(std::round((dock_css + margin_css) * dpr)));
                            break;
                        }
                    }
                }
            }
            n->set_dock_edge_inset_px(inset_px);
        }
    }

    void ensure_production_notch_created() {
        if (!notches_.empty()) return;
        sync_notch_windows(opts_.initial_notch_cfg.target_monitor_id);
    }

    void shutdown() {
        remove_win_event_hooks();
        if (opts_.on_pipe_teardown) {
            opts_.on_pipe_teardown();
        }
        if (standby_) {
            standby_->destroy();
            standby_.reset();
        }
        for (auto& n : notches_) {
            if (n) n->destroy();
        }
        notches_.clear();
        flyout_.destroy();
        docks_.clear();
        notch_clear_app_logo_cache();
        notch_clear_lucide_icon_cache();
        sb_clear_render_caches();
        pipe_.disconnect();
        if (parent_handle_) {
            CloseHandle(parent_handle_);
            parent_handle_ = nullptr;
        }
        if (controller_hwnd_) {
            if (opts_.standalone) UnregisterHotKey(controller_hwnd_, 1);
            DestroyWindow(controller_hwnd_);
            controller_hwnd_ = nullptr;
        }
        dcomp_.shutdown();
    }

    bool create_controller_window() {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &SidecarApp::controller_wnd_proc;
        wc.hInstance = hinst_;
        wc.lpszClassName = kControllerClass;
        RegisterClassExW(&wc);

        controller_hwnd_ = CreateWindowExW(
            0,
            kControllerClass,
            L"GiliTaskbarController",
            WS_OVERLAPPED,
            0, 0, 0, 0,
            nullptr, nullptr, hinst_, this
        );
        return controller_hwnd_ != nullptr;
    }

    bool should_use_gili_flyout(FlyoutTarget ft) const {
        if (!pipe_.is_connected()) return is_core_native_flyout(ft);
        switch (ft) {
            case FlyoutTarget::Start: return current_cfg_.use_gili_start;
            case FlyoutTarget::Search: return current_cfg_.use_gili_search;
            case FlyoutTarget::QuickSettings: return current_cfg_.use_gili_quick_settings;
            case FlyoutTarget::Volume: return current_cfg_.use_gili_volume_output;
            case FlyoutTarget::NotificationsCalendar: return current_cfg_.use_gili_notifications_calendar;
            case FlyoutTarget::Tray: return current_cfg_.use_gili_tray;
            default: return false;
        }
    }

    static bool is_core_native_flyout(FlyoutTarget ft) {
        return ft == FlyoutTarget::Start
            || ft == FlyoutTarget::Search
            || ft == FlyoutTarget::QuickSettings
            || ft == FlyoutTarget::Volume
            || ft == FlyoutTarget::NotificationsCalendar
            || ft == FlyoutTarget::Tray;
    }

    void populate_standalone_demo_modules() {
        current_cfg_.modules.clear();
        current_cfg_.modules.push_back({ "startSearch", 1, true, "compact", "" });
        current_cfg_.modules.push_back({ "pinnedApps", 2, true, "compact", "" });
        current_cfg_.modules.push_back({ "runningApps", 2, true, "compact", "" });

        std::vector<std::string> ids = opts_.requested_modules;
        if (ids.empty()) {
            ids = { "pomodoro", "pantau_sistem", "visualizer", "cuaca" };
        }
        current_modules_.clear();
        for (const auto& raw_id : ids) {
            std::string cid = canonicalize_catalog_module_id(raw_id);
            const auto* theme = find_catalog_module_theme(cid);
            int grp = theme ? theme->default_group : 2;
            std::string fwz = (grp == 3) ? "right" : "left";
            current_cfg_.modules.push_back({ cid, grp, true, opts_.demo_module_view, fwz });
            current_modules_.push_back(make_default_module_snapshot(cid));
        }

        current_cfg_.modules.push_back({ "hiddenTray", 3, true, "compact", "right" });
        current_cfg_.modules.push_back({ "systemIcons", 3, true, "compact", "right" });
        current_cfg_.modules.push_back({ "notifications", 3, true, "compact", "right" });
        current_cfg_.modules.push_back({ "clockDate", 3, true, "compact", "right" });
    }

    void handle_standalone_module_action(const std::string& module_id, const std::string& action) {
        if (action == "context") {
            for (auto& m : current_cfg_.modules) {
                if (canonicalize_catalog_module_id(m.id) == module_id) {
                    m.view = (m.view == "full") ? "compact" : "full";
                    break;
                }
            }
            for (auto& d : docks_) {
                d->apply_config(current_cfg_);
            }
            return;
        }
        for (auto& s : current_modules_) {
            if (s.id == module_id) {
                s.active = !s.active;
                if (module_id == "desktop_virtual" && s.total_count > 0) {
                    s.active_index = (s.active_index + 1) % s.total_count;
                    s.primary_text = "Desktop " + std::to_string(s.active_index + 1);
                }
                break;
            }
        }
        for (auto& d : docks_) {
            d->apply_modules(current_modules_);
        }
    }

    void handle_standalone_app_action(const std::string& action, const DockAppItem& app, int64_t hwnd) {
        if (action == "launch" || action == "new_instance") {
            standalone_launch_app(app);
        } else if (action == "activate_or_toggle") {
            standalone_activate_or_toggle_window(hwnd);
        } else if (action == "close_hwnd") {
            standalone_close_window(hwnd);
        } else if (action == "close_all") {
            for (const auto& w : app.windows) {
                standalone_close_window(w.hwnd);
            }
        }
        // Fast follow-up refresh so active indicator updates immediately
        if (controller_hwnd_) {
            SetTimer(controller_hwnd_, kStandaloneRefreshTimer, 220, nullptr);
        }
    }

    void rebuild_dock_windows() {
        docks_.clear();
        if (!current_cfg_.enabled) return;

        auto all_mons = enumerate_monitors();
        auto targets = select_target_monitors(all_mons, current_cfg_.monitor_id);

        auto find_live_monitor = [this](const std::string& mid, const MonitorDescriptor& fallback) -> MonitorDescriptor {
            for (const auto& d : docks_) {
                if (d->monitor().id == mid) return d->monitor();
            }
            return fallback;
        };

        for (size_t i = 0; i < targets.size(); ++i) {
            const auto& mon = targets[i];
            std::string label = mon.is_primary ? "navbar" : ("navbar_secondary_" + std::to_string(i));
            std::string mon_id = mon.id;
            MonitorDescriptor mon_copy = mon;

            DockCallbacks cbs{};
            cbs.on_flyout_trigger = [this, mon_id, mon_copy, find_live_monitor](const std::string& target, const RectF& trigger_rect) {
                std::string mod_id;
                FlyoutTarget ft = parse_flyout_target(target, &mod_id);
                const MonitorDescriptor live_mon = find_live_monitor(mon_id, mon_copy);
                if (should_use_gili_flyout(ft)) {
                    if (!pipe_.is_connected()) {
                        flyout_.populate_standalone_demo_data(ft);
                    } else if (ft == FlyoutTarget::Start) {
                        flyout_.seed_start_pinned_from_dock(current_apps_);
                    }
                    GlassSurfacePalette pal = compute_dock_glass_palette(current_cfg_);
                    for (const auto& d : docks_) {
                        if (d->monitor().id == mon_id) {
                            pal = d->effective_palette();
                            break;
                        }
                    }
                    flyout_.open(ft, mod_id, &trigger_rect, live_mon, current_cfg_, pal);
                    if (pipe_.is_connected() && flyout_.is_visible()) {
                        pipe_.send_line(build_flyout_request_data_message(target));
                    }
                } else if (pipe_.is_connected()) {
                    if (flyout_.is_visible()) flyout_.close(false);
                    pipe_.send_line(build_flyout_trigger_message(target, mon_id, trigger_rect, current_cfg_.position));
                }
            };
            cbs.on_app_action = [this](const std::string& action, const DockAppItem& app, int64_t hwnd, const RectF& anchor) {
                if (pipe_.is_connected()) {
                    pipe_.send_line(build_app_action_message(action, app, hwnd, anchor, current_cfg_.position));
                } else if (opts_.standalone) {
                    handle_standalone_app_action(action, app, hwnd);
                }
            };
            cbs.on_reorder_apps = [this](const std::vector<std::string>& ordered_ids) {
                if (pipe_.is_connected()) {
                    pipe_.send_line(build_reorder_apps_message(ordered_ids));
                }
            };
            cbs.on_module_action = [this, mon_id, mon_copy, find_live_monitor](const std::string& module_id, const std::string& action, const RectF& trigger_rect) {
                const MonitorDescriptor live_mon = find_live_monitor(mon_id, mon_copy);
                if (action == "click" || action == "open") {
                    GlassSurfacePalette pal = compute_dock_glass_palette(current_cfg_);
                    for (const auto& d : docks_) {
                        if (d->monitor().id == mon_id) {
                            pal = d->effective_palette();
                            break;
                        }
                    }
                    flyout_.sync_module_snapshots(current_modules_);
                    flyout_.sync_audio_spectrum(current_spectrum_);
                    flyout_.open(FlyoutTarget::CatalogModule, module_id, &trigger_rect, live_mon, current_cfg_, pal);
                    if (pipe_.is_connected() && flyout_.is_visible()) {
                        const std::string cid = canonicalize_catalog_module_id(module_id);
                        if (cid == "mixer_suara" || cid == "output_audio" || cid == "kontrol_media") {
                            pipe_.send_line(build_flyout_request_data_message("volume"));
                        } else if (cid == "kuota_ai") {
                            pipe_.send_line(build_flyout_request_data_message("module:kuota_ai"));
                        } else if (cid == "privasi_kamera_mic") {
                            pipe_.send_line(build_flyout_request_data_message("module:privasi_kamera_mic"));
                        } else if (cid == "kalender_mini") {
                            pipe_.send_line(build_flyout_request_data_message("module:kalender_mini"));
                        }
                    }
                    return;
                }
                if (action == "context") {
                    const std::string cid = canonicalize_catalog_module_id(module_id);
                    for (auto& m : current_cfg_.modules) {
                        if (canonicalize_catalog_module_id(m.id) == cid) {
                            m.view = (m.view == "full") ? "compact" : "full";
                            break;
                        }
                    }
                    for (auto& d : docks_) {
                        d->apply_config(current_cfg_);
                    }
                    if (pipe_.is_connected()) {
                        pipe_.send_line(build_module_action_message(module_id, action, mon_id, trigger_rect, current_cfg_.position));
                    }
                    return;
                }
                if (pipe_.is_connected()) {
                    pipe_.send_line(build_module_action_message(module_id, action, mon_id, trigger_rect, current_cfg_.position));
                } else if (opts_.standalone) {
                    handle_standalone_module_action(module_id, action);
                }
            };
            cbs.on_reorder_modules = [this](const std::vector<ModuleSlotConfig>& modules) {
                current_cfg_.modules = modules;
                for (auto& d : docks_) {
                    d->apply_config(current_cfg_);
                }
                if (pipe_.is_connected()) {
                    pipe_.send_line(build_reorder_modules_message(modules));
                }
            };
            cbs.on_preview_sync = [this](const std::vector<PreviewSlotSpec>& slots) {
                if (pipe_.is_connected()) {
                    pipe_.send_line(build_preview_sync_message(slots));
                }
            };
            cbs.on_preview_clear = [this]() {
                if (pipe_.is_connected()) {
                    pipe_.send_line(build_preview_clear_message());
                }
            };
            cbs.on_bounds_changed = [this, mon_id, mon_copy, label, find_live_monitor](float w_css, float h_css) {
                if (pipe_.is_connected()) {
                    const MonitorDescriptor live_mon = find_live_monitor(mon_id, mon_copy);
                    pipe_.send_line(build_bounds_sync_message(live_mon, label, current_cfg_, w_css, h_css));
                }
            };

            auto dock = std::make_unique<DockWindow>(dcomp_, mon, label, std::move(cbs));
            if (dock->create(hinst_)) {
                dock->apply_telemetry(current_telemetry_);
                dock->apply_apps(current_apps_);
                if (!current_modules_.empty()) {
                    dock->apply_modules(current_modules_);
                }
                if (current_spectrum_.has_live_data) {
                    dock->apply_audio_spectrum(current_spectrum_);
                }
                dock->apply_config(current_cfg_);
                if (pipe_.is_connected()) {
                    pipe_.send_line(build_bounds_sync_message(
                        dock->monitor(),
                        dock->label(),
                        current_cfg_,
                        dock->dock_width_css(),
                        dock->dock_height_css()
                    ));
                }
                docks_.push_back(std::move(dock));
            }
        }
    }

    void process_ipc_messages() {
        std::string line;
        while (pipe_.pop_message(line)) {
            auto parsed = parse_incoming_message(line);
            if (!parsed) continue;
            switch (parsed->type) {
                case IncomingMsgType::ConfigSync: {
                    bool monitor_changed = (parsed->config.monitor_id != current_cfg_.monitor_id)
                        || (parsed->config.enabled != current_cfg_.enabled);
                    current_cfg_ = parsed->config;
                    if (monitor_changed || docks_.empty()) {
                        rebuild_dock_windows();
                    } else {
                        for (auto& d : docks_) {
                            d->apply_config(current_cfg_);
                            pipe_.send_line(build_bounds_sync_message(
                                d->monitor(),
                                d->label(),
                                current_cfg_,
                                d->dock_width_css(),
                                d->dock_height_css()
                            ));
                        }
                    }
                    GlassSurfacePalette fly_pal = docks_.empty()
                        ? compute_dock_glass_palette(current_cfg_)
                        : docks_[0]->effective_palette();
                    flyout_.apply_config(current_cfg_, fly_pal);
                    sync_notch_dock_edge_offsets();
                    break;
                }
                case IncomingMsgType::AppsSync:
                    current_apps_ = std::move(parsed->apps);
                    // Prevent an older in-flight Rust snapshot from reverting the instant foreground indicator.
                    reconcile_active_app_from_foreground(EVENT_SYSTEM_FOREGROUND, nullptr, nullptr);
                    for (auto& d : docks_) {
                        d->apply_apps(current_apps_);
                    }
                    break;
                case IncomingMsgType::TelemetrySync:
                    current_telemetry_ = parsed->telemetry;
                    for (auto& d : docks_) {
                        d->apply_telemetry(current_telemetry_);
                    }
                    for (auto& n : notches_) {
                        if (n) n->apply_telemetry(current_telemetry_);
                    }
                    if (standby_ && standby_->is_open()) {
                        standby_->apply_telemetry(current_telemetry_);
                    }
                    break;
                case IncomingMsgType::ModulesSync:
                    for (auto& incoming : parsed->modules) {
                        const std::string cid = canonicalize_catalog_module_id(incoming.id);
                        // In native C++ mode, sidecar_modules_store.json owns Countdown and Class Schedule so stale WebView snapshots never overwrite them
                        if (cid == "hitung_mundur" && flyout_.has_live_countdown_snapshot()) {
                            continue;
                        }
                        if (cid == "jadwal_kelas" && flyout_.has_live_class_schedule_snapshot()) {
                            continue;
                        }
                        incoming.id = cid;
                        bool updated = false;
                        for (auto& existing : current_modules_) {
                            if (canonicalize_catalog_module_id(existing.id) == cid) {
                                existing = std::move(incoming);
                                updated = true;
                                break;
                            }
                        }
                        if (!updated) {
                            current_modules_.push_back(std::move(incoming));
                        }
                    }
                    for (auto& d : docks_) {
                        d->apply_modules(current_modules_);
                    }
                    flyout_.sync_module_snapshots(current_modules_);
                    break;
                case IncomingMsgType::AudioSpectrum:
                    current_spectrum_ = parsed->audio_spectrum;
                    for (auto& d : docks_) {
                        d->apply_audio_spectrum(current_spectrum_);
                    }
                    flyout_.sync_audio_spectrum(current_spectrum_);
                    for (auto& n : notches_) {
                        if (n) n->apply_audio_spectrum(current_spectrum_);
                    }
                    break;
                case IncomingMsgType::WindowState:
                    for (auto& d : docks_) {
                        if (parsed->monitor_id == "all" || parsed->monitor_id == d->monitor().id) {
                            d->apply_runtime_state(parsed->window_state);
                        }
                    }
                    break;
                case IncomingMsgType::FlyoutData:
                    flyout_.apply_flyout_data_json(parsed->flyout_target, parsed->flyout_data);
                    break;
                case IncomingMsgType::FlyoutToggle: {
                    std::string mod_id;
                    FlyoutTarget ft = parse_flyout_target(parsed->flyout_target, &mod_id);
                    if (is_core_native_flyout(ft) && !should_use_gili_flyout(ft)) {
                        break;
                    }
                    if (ft != FlyoutTarget::None && !docks_.empty()) {
                        // Prefer dock on the monitor containing the cursor, fallback to primary dock
                        DockWindow* target_dock = docks_[0].get();
                        POINT pt{};
                        if (GetCursorPos(&pt)) {
                            for (auto& d : docks_) {
                                const auto& b = d->monitor().bounds;
                                if (pt.x >= b.left && pt.x < b.right && pt.y >= b.top && pt.y < b.bottom) {
                                    target_dock = d.get();
                                    break;
                                }
                            }
                        }
                        RectF trig{};
                        bool has_trig = target_dock->find_flyout_trigger_rect(parsed->flyout_target, trig);
                        if (!pipe_.is_connected()) {
                            flyout_.populate_standalone_demo_data(ft);
                        } else if (ft == FlyoutTarget::Start) {
                            flyout_.seed_start_pinned_from_dock(current_apps_);
                        }
                        auto pal = target_dock->effective_palette();
                        flyout_.open(ft, mod_id, has_trig ? &trig : nullptr, target_dock->monitor(), current_cfg_, pal);
                        for (auto& d : docks_) d->refresh_visibility_now();
                        if (pipe_.is_connected() && flyout_.is_visible()) {
                            pipe_.send_line(build_flyout_request_data_message(parsed->flyout_target));
                        }
                    }
                    break;
                }
                case IncomingMsgType::FlyoutClose:
                    flyout_.close(true);
                    for (auto& d : docks_) d->refresh_visibility_now();
                    break;
                case IncomingMsgType::PopoverStoreSync:
                    flyout_.apply_popover_store_json(parsed->flyout_data);
                    break;
                case IncomingMsgType::NotchConfigSync: {
                    const auto* cfg_obj = parsed->notch_payload.get("config");
                    bool has_real_cfg = (cfg_obj && cfg_obj->is_object() && !cfg_obj->as_object().empty());
                    if (has_real_cfg || !last_notch_config_payload_.is_object()) {
                        last_notch_config_payload_ = parsed->notch_payload;
                    } else if (const auto* stores_obj = parsed->notch_payload.get("stores"); stores_obj && stores_obj->is_object()) {
                        JsonObject merged = last_notch_config_payload_.as_object();
                        merged["stores"] = *stores_obj;
                        last_notch_config_payload_ = JsonValue(std::move(merged));
                    }
                    std::string next_target = active_notch_target_mon_;
                    if (has_real_cfg) {
                        std::string tm = cfg_obj->get_string("targetMonitor", "");
                        if (!tm.empty()) next_target = tm;
                    }
                    if (!opts_.demo_notch) {
                        sync_notch_windows(next_target);
                    }
                    for (auto& n : notches_) {
                        if (n) n->apply_notch_config_json(parsed->notch_payload);
                    }
                    sync_notch_dock_edge_offsets();
                    break;
                }
                case IncomingMsgType::NotchDataSync:
                    if (parsed->notch_payload.is_object()) {
                        if (!last_notch_data_payload_.is_object()) {
                            last_notch_data_payload_ = parsed->notch_payload;
                        } else {
                            JsonObject merged = last_notch_data_payload_.as_object();
                            for (const auto& kv : parsed->notch_payload.as_object()) {
                                merged[kv.first] = kv.second;
                            }
                            last_notch_data_payload_ = JsonValue(std::move(merged));
                        }
                    }
                    for (auto& n : notches_) {
                        if (n) n->apply_notch_data_json(parsed->notch_payload);
                    }
                    break;
                case IncomingMsgType::NotchToastEvent:
                    if (NotchWindow* target = find_notch_for_cursor()) {
                        target->apply_notch_toast_json(parsed->notch_payload);
                    }
                    break;
                case IncomingMsgType::NotchControlCmd: {
                    const std::string cmd = parsed->notch_payload.is_object()
                        ? parsed->notch_payload.get_string("cmd", "")
                        : std::string{};
                    if (cmd == "toggle_visibility" || cmd == "add_shelf_item" || cmd == "set_miniplayer_open") {
                        for (auto& n : notches_) {
                            if (n) n->apply_notch_cmd_json(parsed->notch_payload);
                        }
                    } else if (cmd == "set_compact") {
                        NotchWindow* fg_notch = find_notch_for_foreground_window();
                        JsonObject uncompact_obj;
                        uncompact_obj["cmd"] = "set_compact";
                        uncompact_obj["compact"] = false;
                        JsonValue uncompact_msg(std::move(uncompact_obj));
                        for (auto& n : notches_) {
                            if (!n) continue;
                            if (n.get() == fg_notch) {
                                n->apply_notch_cmd_json(parsed->notch_payload);
                            } else {
                                n->apply_notch_cmd_json(uncompact_msg);
                            }
                        }
                    } else if (cmd == "open_quick_todo" || cmd == "open_quick_note") {
                        NotchWindow* target = find_notch_for_cursor();
                        JsonObject close_obj;
                        close_obj["cmd"] = "close_quick_capture";
                        JsonValue close_msg(std::move(close_obj));
                        for (auto& n : notches_) {
                            if (n && n.get() != target) {
                                n->apply_notch_cmd_json(close_msg);
                            }
                        }
                        if (target) {
                            target->apply_notch_cmd_json(parsed->notch_payload);
                        }
                    } else if (NotchWindow* target = find_notch_for_cursor()) {
                        target->apply_notch_cmd_json(parsed->notch_payload);
                    }
                    break;
                }
                case IncomingMsgType::StandbyOpen: {
                    StandbyOpenRequest req = parse_standby_open_json(parsed->standby_payload);
                    if (!standby_) {
                        standby_ = std::make_unique<StandbyWindow>();
                        standby_->set_action_callback([this](const StandbyActionEvent& ev) {
                            if (pipe_.is_connected()) {
                                pipe_.send_line(build_standby_action_message(ev));
                            }
                        });
                        standby_->set_closed_callback([this](const std::string& reason) {
                            if (pipe_.is_connected()) {
                                pipe_.send_line(build_standby_closed_message(reason));
                            }
                            if (controller_hwnd_) {
                                PostMessageW(controller_hwnd_, kWmStandbyCleanup, 0, 0);
                            }
                        });
                    }
                    bool use_ext_media = (!notches_.empty() && notches_[0] != nullptr);
                    if (standby_->create_or_update(hinst_, dcomp_, req, use_ext_media, false)) {
                        standby_->apply_telemetry(current_telemetry_);
                        if (!notches_.empty() && notches_[0]) {
                            standby_->apply_external_media(notches_[0]->media_state());
                        }
                        if (pipe_.is_connected() && standby_->hwnd()) {
                            pipe_.send_line(build_standby_opened_message(reinterpret_cast<int64_t>(standby_->hwnd())));
                        }
                    } else {
                        standby_.reset();
                    }
                    break;
                }
                case IncomingMsgType::StandbyClose:
                    if (standby_) {
                        bool smooth = parsed->standby_payload.get_bool("smooth", true);
                        standby_->request_close(smooth, smooth ? "smooth_close" : "destroy");
                    }
                    break;
                case IncomingMsgType::StandbyConfigSync:
                    if (standby_ && standby_->is_open()) {
                        if (const auto* cfg_v = parsed->standby_payload.get("config"); cfg_v && cfg_v->is_object()) {
                            StandbyConfig cfg = parse_standby_config_json(*cfg_v);
                            StandbyLaunchContext ctx{};
                            const StandbyLaunchContext* ctx_ptr = nullptr;
                            if (const auto* cv = parsed->standby_payload.get("context"); cv && cv->is_object()) {
                                ctx = parse_standby_context_json(*cv);
                                ctx_ptr = &ctx;
                            }
                            standby_->apply_config(cfg, ctx_ptr);
                        }
                    }
                    break;
                case IncomingMsgType::StandbyDataSync:
                    if (standby_ && standby_->is_open()) {
                        standby_->apply_data(parsed->standby_payload);
                    }
                    break;
                case IncomingMsgType::StandbyDeepEco:
                    if (standby_ && standby_->is_open()) {
                        bool act = parsed->standby_payload.get_bool("active", false);
                        bool dim = parsed->standby_payload.get_bool("dimEnabled", true);
                        standby_->apply_deep_eco(act, dim);
                    }
                    break;
                case IncomingMsgType::Ping:
                    pipe_.send_line(build_pong_message(parsed->ping_seq));
                    break;
                case IncomingMsgType::Shutdown:
                    PostQuitMessage(0);
                    return;
                case IncomingMsgType::Unknown:
                default:
                    break;
            }
        }
    }

    static LRESULT CALLBACK controller_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        SidecarApp* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = static_cast<SidecarApp*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        } else {
            self = reinterpret_cast<SidecarApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        if (self) {
            if (msg == kWmIpcMessage) {
                self->process_ipc_messages();
                return 0;
            }
            if (msg == kWmStandbyCleanup) {
                if (self->standby_ && !self->standby_->is_open()) {
                    self->standby_.reset();
                }
                return 0;
            }
            if (msg == kWmIpcDisconnected) {
                PostQuitMessage(0);
                return 0;
            }
            if (msg == WM_HOTKEY && wp == 1) {
                PostQuitMessage(0);
                return 0;
            }
            if (msg == WM_DISPLAYCHANGE) {
                if (self->flyout_.is_visible()) {
                    self->flyout_.close(false);
                }
                // Pause DXGI capture during HDMI mode negotiation and coalesce burst of WM_DISPLAYCHANGE broadcasts
                // so we never call SHAppBarMessage / DuplicateOutput synchronously inside SendMessage(WM_DISPLAYCHANGE).
                BackdropCapture::invalidate_all_shared_dxgi(450);
                SetTimer(hwnd, kDisplayChangeTimer, 500, nullptr);
                return 0;
            }
            if (msg == WM_TIMER) {
                if (wp == kDisplayChangeTimer) {
                    KillTimer(hwnd, kDisplayChangeTimer);
                    self->dcomp_.ensure_healthy();
                    self->rebuild_dock_windows();
                    if (!self->notches_.empty() && !self->opts_.demo_notch) {
                        self->sync_notch_windows(self->active_notch_target_mon_);
                    }
                    return 0;
                }
                if (wp == kStandaloneQuitTimer) {
                    PostQuitMessage(0);
                    return 0;
                }
                if (wp == kStandaloneSpectrumTimer && self->opts_.standalone) {
                    self->demo_phase_ += 0.22f;
                    self->current_spectrum_.is_playing = true;
                    self->current_spectrum_.has_live_data = true;
                    for (size_t b = 0; b < 16; ++b) {
                        float wave = 0.45f
                            + 0.32f * std::sin(self->demo_phase_ * 1.4f + static_cast<float>(b) * 0.55f)
                            + 0.18f * std::cos(self->demo_phase_ * 2.3f - static_cast<float>(b) * 0.35f);
                        self->current_spectrum_.bands[b] = std::clamp(wave, 0.14f, 0.96f);
                    }
                    for (auto& d : self->docks_) {
                        d->apply_audio_spectrum(self->current_spectrum_);
                    }
                    return 0;
                }
                if (wp == kStandaloneRefreshTimer && self->opts_.standalone) {
                    SetTimer(hwnd, kStandaloneRefreshTimer, 2000, nullptr);
                    self->current_apps_ = enumerate_standalone_dock_apps();
                    self->current_telemetry_ = query_standalone_telemetry();
                    for (auto& d : self->docks_) {
                        d->apply_telemetry(self->current_telemetry_);
                        d->apply_apps(self->current_apps_);
                    }
                    return 0;
                }
                if (wp == kPrewarmFlyoutsTimer) {
                    KillTimer(hwnd, kPrewarmFlyoutsTimer);
                    if (self->pipe_.is_connected()) {
                        self->pipe_.send_line(build_flyout_request_data_message("start"));
                        self->pipe_.send_line(build_flyout_request_data_message("search"));
                    }
                    return 0;
                }
                if (wp == kDailyModuleRolloverTimer) {
                    self->flyout_.refresh_countdown_if_day_changed();
                    return 0;
                }
                if (wp == kParentCheckTimer && self->parent_handle_) {
                    if (WaitForSingleObject(self->parent_handle_, 0) == WAIT_OBJECT_0) {
                        PostQuitMessage(0);
                        return 0;
                    }
                }
            }
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
};

} // namespace

int run_sidecar_exe(HINSTANCE hinst) {
    auto opts = parse_cli_args();
    SidecarApp app(hinst, std::move(opts));
    return app.run();
}

int run_sidecar_inproc(
    HINSTANCE hinst,
    bool enable_notch,
    PipeClient::InprocOutgoingCb outgoing_cb,
    std::function<void(PipeClient*)> on_pipe_ready,
    std::function<void()> on_pipe_teardown
) {
    CliOptions opts{};
    opts.in_process = true;
    opts.enable_notch = enable_notch;
    opts.inproc_cb = outgoing_cb;
    opts.on_pipe_ready = std::move(on_pipe_ready);
    opts.on_pipe_teardown = std::move(on_pipe_teardown);
    SidecarApp app(hinst, std::move(opts));
    return app.run();
}

} // namespace gili
