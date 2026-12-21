#include "win32/dock_window.h"
#include "core/crash_guard.h"
#include "core/glass_math.h"

#include <dwmapi.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>

namespace gili {

namespace {

constexpr wchar_t kDockWindowClass[] = L"GiliCppTaskbarDockClass";
constexpr wchar_t kAppBarWindowClass[] = L"GiliCppTaskbarAppBarClass";
constexpr UINT kWmAppBarCallback = WM_APP + 77;
constexpr DWORD kDwmwaUseHostBackdropBrush = 17;

void enable_host_backdrop_dwm(HWND hwnd) {
    DWMNCRENDERINGPOLICY ncrp = DWMNCRP_DISABLED;
    DwmSetWindowAttribute(hwnd, DWMWA_NCRENDERING_POLICY, &ncrp, sizeof(ncrp));

    // Mandatory on Windows 10/11 so WinRT HostBackdropBrush samples the real desktop behind HWND
    BOOL use_host_backdrop = TRUE;
    DwmSetWindowAttribute(hwnd, kDwmwaUseHostBackdropBrush, &use_host_backdrop, sizeof(use_host_backdrop));

    MARGINS margins = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);
}

void ensure_dock_window_class(HINSTANCE hinst, WNDPROC proc) {
    static bool registered = false;
    if (registered) return;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = proc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kDockWindowClass;
    if (RegisterClassExW(&wc) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
        registered = true;
    }
}

} // namespace

DockWindow::DockWindow(
    DCompSharedDevice& shared_device,
    MonitorDescriptor monitor,
    std::string label,
    DockCallbacks callbacks
)
    : shared_(shared_device),
      monitor_(std::move(monitor)),
      label_(std::move(label)),
      callbacks_(std::move(callbacks)) {
    slide_anim_.snap(0.0f);
    fullscreen_opacity_anim_.snap(1.0f);
}

DockWindow::~DockWindow() {
    destroy();
}

bool DockWindow::create(HINSTANCE hinst) {
    if (hwnd_) return true;
    hinst_ = hinst;
    ensure_dock_window_class(hinst, &DockWindow::wnd_proc);

    DWORD ex_style = WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST;
    hwnd_ = CreateWindowExW(
        ex_style,
        kDockWindowClass,
        L"Gili Native Taskbar",
        WS_POPUP,
        monitor_.bounds.left,
        monitor_.bounds.top,
        1,
        1,
        nullptr,
        nullptr,
        hinst,
        this
    );
    if (!hwnd_) return false;

    enable_host_backdrop_dwm(hwnd_);

    if (!surface_.attach(shared_, hwnd_)) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        return false;
    }

    tooltip_.create(hinst, shared_);
    context_menu_.create(
        hinst,
        shared_,
        [this](const DockAppItem& app, const ContextMenuAction& action) {
            if (callbacks_.on_app_action) {
                callbacks_.on_app_action(action.id, app, action.hwnd, RectF{});
            }
            update_visibility_targets();
        },
        [this]() {
            update_visibility_targets();
        }
    );
    preview_popup_.create(
        hinst,
        shared_,
        [this](int64_t hwnd) {
            hide_preview_and_notify();
            update_visibility_targets();
            if (callbacks_.on_app_action) {
                DockAppItem stub{};
                callbacks_.on_app_action("activate_only", stub, hwnd, RectF{});
            }
        },
        [this](int64_t hwnd) {
            hide_preview_and_notify();
            update_visibility_targets();
            if (callbacks_.on_app_action) {
                DockAppItem stub{};
                callbacks_.on_app_action("close_hwnd", stub, hwnd, RectF{});
            }
        },
        [this](bool preview_hovered) {
            if (preview_hovered) {
                KillTimer(hwnd_, kPreviewCloseTimerId);
            } else {
                if (!preview_popup_.is_visible()) {
                    hide_preview_and_notify();
                    update_visibility_targets();
                } else {
                    SetTimer(hwnd_, kPreviewCloseTimerId, 200, nullptr);
                }
            }
        },
        [this](const std::vector<PreviewSlotSpec>& slots) {
            if (slots.empty()) {
                if (preview_synced_with_rust_) {
                    preview_synced_with_rust_ = false;
                    if (callbacks_.on_preview_clear) callbacks_.on_preview_clear();
                }
                return;
            }
            preview_synced_with_rust_ = true;
            if (callbacks_.on_preview_sync) callbacks_.on_preview_sync(slots);
        }
    );
    preview_popup_.set_dock_hwnd(hwnd_);

    SetTimer(hwnd_, kClockTimerId, 1000, nullptr);
    SetTimer(hwnd_, kBackdropRefreshTimerId, 400, nullptr);
    SetTimer(hwnd_, kCaptureDetectTimerId, 200, nullptr);
    SetTimer(hwnd_, kAutoHidePollTimerId, 120, nullptr);
    capture_detector_.start([this](CaptureTriggerKind kind) {
        enter_capture_safe_immediately(kind);
    });
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    recompute_geometry_and_render();
    return true;
}

void DockWindow::destroy() {
    remove_appbar_reservation();
    if (hwnd_) {
        capture_detector_.stop();
        stop_anim_timer();
        KillTimer(hwnd_, kClockTimerId);
        KillTimer(hwnd_, kBackdropRefreshTimerId);
        KillTimer(hwnd_, kTooltipTimerId);
        KillTimer(hwnd_, kPreviewOpenTimerId);
        KillTimer(hwnd_, kPreviewCloseTimerId);
        KillTimer(hwnd_, kCaptureDetectTimerId);
        KillTimer(hwnd_, kAutoHidePollTimerId);
        set_capture_timer_interval(0);
        tooltip_.destroy();
        context_menu_.destroy();
        preview_popup_.destroy();
        win_compositor_.shutdown();
        capture_.shutdown();
        surface_.detach();
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void DockWindow::apply_config(const NavbarConfig& cfg) {
    if (is_dragging_mod_) return;
    cfg_ = cfg;
    if (cfg_.modules.empty()) {
        cfg_.modules = {
            { "start", 1, true, "compact", "" },
            { "search", 1, true, "compact", "" },
            { "pinnedApps", 2, true, "compact", "" },
            { "runningApps", 2, true, "compact", "" },
            { "hiddenTray", 3, true, "compact", "" },
            { "systemIcons", 3, true, "compact", "" },
            { "notifications", 3, true, "compact", "" },
            { "clockDate", 3, true, "compact", "" },
        };
    }
    tooltip_.hide();
    context_menu_.hide();
    hide_preview_and_notify();
    has_app_hover_cursor_ = false;
    hovered_ = false;
    mag_anim_active_ = false;
    interaction_.app_mag_anim.clear();
    update_visibility_targets();
    poll_auto_hide_state();
    if (hwnd_) {
        const bool need_fast_clock = clock_style_uses_seconds(cfg_.clock_style)
            && (!cfg_.is_vertical() || cfg_.clock_style == ClockDisplayStyle::AnalogOnly);
        SetTimer(hwnd_, kClockTimerId, need_fast_clock ? 250u : 1000u, nullptr);
    }
    recompute_geometry_and_render();
    update_window_hit_region(true);
}

void DockWindow::apply_apps(std::vector<DockAppItem> apps) {
    if (is_dragging_app_) return;
    if (!custom_app_order_.empty()) {
        std::unordered_map<std::string, size_t> rank;
        rank.reserve(custom_app_order_.size());
        for (size_t i = 0; i < custom_app_order_.size(); ++i) {
            rank.emplace(custom_app_order_[i], i);
        }
        const size_t fallback_base = custom_app_order_.size();
        std::stable_sort(apps.begin(), apps.end(), [&](const DockAppItem& a, const DockAppItem& b) {
            auto ita = rank.find(a.id);
            auto itb = rank.find(b.id);
            size_t ra = (ita != rank.end()) ? ita->second : fallback_base;
            size_t rb = (itb != rank.end()) ? itb->second : fallback_base;
            return ra < rb;
        });
    }
    apps_ = std::move(apps);
    if (preview_popup_.is_visible()) {
        const std::string& cur_id = preview_popup_.current_app_id();
        bool still_has_windows = false;
        for (const auto& a : apps_) {
            if (a.id == cur_id && !a.windows.empty()) {
                still_has_windows = true;
                break;
            }
        }
        if (!still_has_windows) {
            hide_preview_and_notify();
        }
    }
    const DockLayoutResult prev_target = target_layout_;
    const DockLayoutResult prev_rendered = layout_;
    recompute_layout();
    if (!DockLayoutMorph::layouts_equal(prev_target, target_layout_)) {
        target_layout_ = prev_target;
        layout_ = prev_rendered;
        recompute_geometry_and_render();
    } else if (!layout_morph_.active) {
        redraw_content();
    }
}

void DockWindow::apply_telemetry(const SystemTrayTelemetry& telemetry) {
    auto vol_tier = [](float v, bool muted) -> int {
        if (muted || v <= 0.005f) return 0;
        if (v < 0.45f) return 1;
        return 2;
    };
    const bool bat_changed = (telemetry.battery_present != telemetry_.battery_present);
    const bool visual_changed = bat_changed
        || (telemetry.battery_percent != telemetry_.battery_percent)
        || (telemetry.battery_charging != telemetry_.battery_charging)
        || (telemetry.wifi_connected != telemetry_.wifi_connected)
        || (telemetry.unread_notifs != telemetry_.unread_notifs)
        || (vol_tier(telemetry.volume, telemetry.muted) != vol_tier(telemetry_.volume, telemetry_.muted));
    telemetry_ = telemetry;
    if (bat_changed) {
        recompute_geometry_and_render();
    } else if (visual_changed) {
        redraw_content();
    }
}

void DockWindow::apply_modules(const std::vector<ModuleSnapshot>& modules) {
    for (const auto& s : modules) {
        if (s.id.empty()) continue;
        module_snapshots_[canonicalize_catalog_module_id(s.id)] = s;
    }
    interaction_.module_snapshots = &module_snapshots_;
    const DockLayoutResult prev_target = target_layout_;
    const DockLayoutResult prev_rendered = layout_;
    recompute_layout();
    if (!DockLayoutMorph::layouts_equal(prev_target, target_layout_)) {
        target_layout_ = prev_target;
        layout_ = prev_rendered;
        recompute_geometry_and_render();
    } else if (!layout_morph_.active) {
        redraw_content();
    }
}

void DockWindow::apply_audio_spectrum(const AudioSpectrumState& spectrum) {
    interaction_.audio_spectrum = spectrum;
    bool has_viz = false;
    for (const auto& it : layout_.items) {
        if (it.kind == DockElementKind::CatalogModule
            && (it.id == "visualizer" || it.id == "sedang_diputar")) {
            has_viz = true;
            break;
        }
    }
    if (has_viz) {
        redraw_content();
    }
}

void DockWindow::apply_runtime_state(const DockWindowRuntimeState& state) {
    ipc_runtime_state_ = state;
    runtime_state_.is_fullscreen = state.is_fullscreen || probe_monitor_fullscreen();
    if (!cfg_.auto_hide) {
        runtime_state_.has_open_flyout = state.has_open_flyout;
        runtime_state_.active_flyout_target = state.active_flyout_target;
    } else {
        runtime_state_.has_open_flyout = runtime_state_.has_open_flyout || state.has_open_flyout;
    }
    update_visibility_targets();
}

void DockWindow::update_monitor(const MonitorDescriptor& monitor) {
    monitor_ = monitor;
    recompute_geometry_and_render();
}

void DockWindow::refresh_visibility_now() {
    poll_auto_hide_state();
}

namespace {

std::string query_window_exe_lower(HWND w) {
    if (!w) return {};
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid == 0) return {};
    HANDLE hproc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hproc) return {};
    wchar_t buf[MAX_PATH * 2]{};
    DWORD len = static_cast<DWORD>(sizeof(buf) / sizeof(buf[0]));
    std::string out;
    if (QueryFullProcessImageNameW(hproc, 0, buf, &len) && len > 0) {
        std::wstring full(buf, len);
        size_t sep = full.find_last_of(L"\\/");
        std::wstring base = (sep != std::wstring::npos) ? full.substr(sep + 1) : full;
        out.reserve(base.size());
        for (wchar_t ch : base) {
            if (ch >= L'A' && ch <= L'Z') out.push_back(static_cast<char>(ch - L'A' + L'a'));
            else if (ch < 128) out.push_back(static_cast<char>(ch));
        }
    }
    CloseHandle(hproc);
    return out;
}

bool is_native_shell_flyout_window(HWND w) {
    if (!w || !IsWindowVisible(w)) return false;
    wchar_t cls[96]{};
    GetClassNameW(w, cls, 96);
    if (wcscmp(cls, L"ControlCenterWindow") == 0
        || wcscmp(cls, L"XamlExplorerHostIslandWindow") == 0
        || wcscmp(cls, L"TopLevelWindowForOverflowXamlIsland") == 0
        || wcscmp(cls, L"NotifyIconOverflowWindow") == 0) {
        return true;
    }
    std::string exe = query_window_exe_lower(w);
    if (exe == "startmenuexperiencehost.exe"
        || exe == "searchhost.exe"
        || exe == "searchapp.exe"
        || exe == "shellexperiencehost.exe") {
        return true;
    }
    if (wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0 && exe == "explorer.exe") {
        return true;
    }
    return false;
}

bool is_window_on_monitor_bounds(HWND w, const RectI& mon_bounds) {
    if (!w) return false;
    HMONITOR hmon = MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!hmon || !GetMonitorInfoW(hmon, &mi)) return true;
    return mi.rcMonitor.left == mon_bounds.left && mi.rcMonitor.top == mon_bounds.top;
}

bool is_any_gili_flyout_open(HWND self_hwnd, const RectI& mon_bounds) {
    struct FlyoutProbe {
        HWND self_hwnd;
        RectI mon_bounds;
        bool open;
    } fprobe{ self_hwnd, mon_bounds, false };
    EnumThreadWindows(GetCurrentThreadId(), [](HWND w, LPARAM lp) -> BOOL {
        auto* p = reinterpret_cast<FlyoutProbe*>(lp);
        if (w == p->self_hwnd || !IsWindowVisible(w)) return TRUE;
        wchar_t cls[64]{};
        GetClassNameW(w, cls, 64);
        if (wcscmp(cls, L"GiliCppTaskbarDockClass") == 0
            || wcscmp(cls, L"GiliCppTaskbarTooltipClass") == 0
            || wcscmp(cls, L"GiliDockTooltipClass") == 0
            || wcscmp(cls, L"GiliNativeNotchWindowClass") == 0
            || wcscmp(cls, L"GiliStandbyWindowClass") == 0) {
            return TRUE;
        }
        RECT r{};
        if (GetWindowRect(w, &r) && (r.right - r.left) >= 140 && (r.bottom - r.top) >= 120
            && is_window_on_monitor_bounds(w, p->mon_bounds)) {
            p->open = true;
            return FALSE;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&fprobe));
    return fprobe.open;
}

} // namespace

bool DockWindow::probe_monitor_fullscreen() const {
    if (!hwnd_) return false;

    HWND fg = GetForegroundWindow();
    if (is_native_shell_flyout_window(fg) && is_window_on_monitor_bounds(fg, monitor_.bounds)) {
        return false;
    }

    const auto& mb = monitor_.bounds;
    struct FsProbe {
        DWORD self_pid;
        RECT mon_rect;
        bool found;
    } probe{
        GetCurrentProcessId(),
        RECT{ mb.left, mb.top, mb.right, mb.bottom },
        false
    };

    auto is_desktop_or_shell_class = [](const wchar_t* cls) -> bool {
        return wcscmp(cls, L"Progman") == 0
            || wcscmp(cls, L"WorkerW") == 0
            || wcscmp(cls, L"Shell_TrayWnd") == 0
            || wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0
            || wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0
            || wcscmp(cls, L"EdgeUiInputTopWndClass") == 0
            || wcscmp(cls, L"ControlCenterWindow") == 0
            || wcscmp(cls, L"XamlExplorerHostIslandWindow") == 0;
    };

    auto check_wnd = [&](HWND w, const RECT& mon_rect, DWORD self_pid) -> bool {
        if (!w || !IsWindowVisible(w) || IsIconic(w)) return false;
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        if (pid == self_pid) return false;

        LONG_PTR ex = GetWindowLongPtrW(w, GWL_EXSTYLE);
        if ((ex & WS_EX_TOOLWINDOW) != 0) return false;
        if ((ex & WS_EX_NOACTIVATE) != 0) return false;
        if (((ex & WS_EX_TRANSPARENT) != 0) && ((ex & WS_EX_LAYERED) != 0)) return false;

        DWORD cloaked = 0;
        if (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
            return false;
        }

        wchar_t cls[64]{};
        GetClassNameW(w, cls, 64);
        if (is_desktop_or_shell_class(cls)) {
            return false;
        }

        // Maximized windows (including frameless/borderless Electron/MSIX apps like ChatGPT Desktop)
        // are maximized desktop apps, not exclusive fullscreen.
        if (IsZoomed(w)) return false;

        LONG_PTR style = GetWindowLongPtrW(w, GWL_STYLE);
        bool has_chrome = ((style & WS_CAPTION) == WS_CAPTION) && ((style & WS_THICKFRAME) != 0);
        if (has_chrome) return false;

        RECT wr{};
        if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &wr, sizeof(wr)))) {
            if (!GetWindowRect(w, &wr)) return false;
        }
        bool covers_mon = (wr.left <= mon_rect.left + 2)
            && (wr.top <= mon_rect.top + 2)
            && (wr.right >= mon_rect.right - 2)
            && (wr.bottom >= mon_rect.bottom - 2);
        return covers_mon;
    };

    if (check_wnd(fg, probe.mon_rect, probe.self_pid)) {
        return true;
    }

    POINT mon_pt{ (mb.left + mb.right) / 2, (mb.top + mb.bottom) / 2 };
    HMONITOR self_mon = MonitorFromPoint(mon_pt, MONITOR_DEFAULTTONEAREST);
    HMONITOR fg_mon = fg ? MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST) : nullptr;

    QUERY_USER_NOTIFICATION_STATE quns = QUNS_ACCEPTS_NOTIFICATIONS;
    if (SUCCEEDED(SHQueryUserNotificationState(&quns))
        && (quns == QUNS_RUNNING_D3D_FULL_SCREEN || quns == QUNS_PRESENTATION_MODE)
        && fg != nullptr
        && fg_mon == self_mon) {
        wchar_t cls[64]{};
        GetClassNameW(fg, cls, 64);
        DWORD fg_pid = 0;
        GetWindowThreadProcessId(fg, &fg_pid);
        if (fg_pid != probe.self_pid && !is_desktop_or_shell_class(cls) && !is_native_shell_flyout_window(fg)) {
            return true;
        }
    }

    // If the foreground window is already on this monitor and wasn't fullscreen (e.g. Start Menu,
    // desktop, or a normal window raised in front), do not hide the dock for background windows behind it.
    if (fg != nullptr && fg_mon == self_mon) {
        DWORD fg_pid = 0;
        GetWindowThreadProcessId(fg, &fg_pid);
        if (fg_pid != probe.self_pid) {
            return false;
        }
    }

    EnumWindows([](HWND w, LPARAM lp) -> BOOL {
        auto* p = reinterpret_cast<FsProbe*>(lp);
        if (!IsWindowVisible(w) || IsIconic(w)) return TRUE;
        DWORD pid = 0;
        GetWindowThreadProcessId(w, &pid);
        if (pid == p->self_pid) return TRUE;
        LONG_PTR ex = GetWindowLongPtrW(w, GWL_EXSTYLE);
        if ((ex & WS_EX_TOOLWINDOW) != 0) return TRUE;
        if ((ex & WS_EX_NOACTIVATE) != 0) return TRUE;
        if (((ex & WS_EX_TRANSPARENT) != 0) && ((ex & WS_EX_LAYERED) != 0)) return TRUE;
        DWORD cloaked = 0;
        if (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
            return TRUE;
        }
        wchar_t cls[64]{};
        GetClassNameW(w, cls, 64);
        if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0) {
            if (FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr) != nullptr) {
                return FALSE;
            }
            return TRUE;
        }
        if (wcscmp(cls, L"Shell_TrayWnd") == 0
            || wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0
            || wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0
            || wcscmp(cls, L"EdgeUiInputTopWndClass") == 0
            || wcscmp(cls, L"ControlCenterWindow") == 0
            || wcscmp(cls, L"XamlExplorerHostIslandWindow") == 0) {
            return TRUE;
        }
        RECT wr{};
        if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &wr, sizeof(wr)))) {
            if (!GetWindowRect(w, &wr)) return TRUE;
        }
        RECT inter{};
        if (!IntersectRect(&inter, &wr, &p->mon_rect)) return TRUE;
        if ((inter.right - inter.left) < 120 || (inter.bottom - inter.top) < 80) return TRUE;

        LONG_PTR style = GetWindowLongPtrW(w, GWL_STYLE);
        bool has_chrome = ((style & WS_CAPTION) == WS_CAPTION) && ((style & WS_THICKFRAME) != 0);
        if (IsZoomed(w) || has_chrome) {
            // A normal/maximized window sits in front on this monitor; stop scanning behind it.
            return FALSE;
        }
        if (wr.left <= p->mon_rect.left + 2
            && wr.top <= p->mon_rect.top + 2
            && wr.right >= p->mon_rect.right - 2
            && wr.bottom >= p->mon_rect.bottom - 2) {
            p->found = true;
            return FALSE;
        }
        return FALSE;
    }, reinterpret_cast<LPARAM>(&probe));
    return probe.found;
}

bool DockWindow::should_auto_hide_now() const {
    if (!cfg_.auto_hide) return false;
    if (hovered_ || runtime_state_.is_cursor_hitting || runtime_state_.has_open_flyout
        || context_menu_.is_visible() || preview_popup_.is_visible()) {
        return false;
    }
    if (cfg_.auto_hide_mode == AutoHideMode::MaxSize) {
        return true;
    }
    return runtime_state_.is_window_overlapping;
}

void DockWindow::poll_auto_hide_state() {
    if (!hwnd_) return;

    HWND fg_now = GetForegroundWindow();
    const bool native_shell_open = is_native_shell_flyout_window(fg_now)
        && is_window_on_monitor_bounds(fg_now, monitor_.bounds);
    const bool flyout_open = is_any_gili_flyout_open(hwnd_, monitor_.bounds) || native_shell_open || ipc_runtime_state_.has_open_flyout;
    const bool fs_now = !flyout_open && (ipc_runtime_state_.is_fullscreen || probe_monitor_fullscreen());

    if (!cfg_.auto_hide) {
        bool fs_changed = (fs_now != runtime_state_.is_fullscreen);
        bool flyout_changed = (flyout_open != runtime_state_.has_open_flyout);
        bool other_changed = runtime_state_.is_cursor_hitting || runtime_state_.is_window_overlapping;
        runtime_state_.is_fullscreen = fs_now;
        runtime_state_.is_cursor_hitting = false;
        runtime_state_.is_window_overlapping = false;
        runtime_state_.has_open_flyout = flyout_open;
        if (!fs_now && hidden_clickthrough_ && slide_anim_.current_val < 0.92f && fullscreen_opacity_anim_.current_val > 0.02f) {
            LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
            SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex & ~WS_EX_TRANSPARENT);
            hidden_clickthrough_ = false;
            update_window_hit_region(true);
        }
        if (fs_changed || flyout_changed || other_changed) {
            update_visibility_targets();
        }
        return;
    }

    POINT pt{};
    GetCursorPos(&pt);
    const auto& mb = monitor_.bounds;
    const float dpr = std::max(1.0f, monitor_.dpi_scale);

    const LONG ear_pad_px = (cfg_.shape == DockShape::Anchored && last_metrics_.re > 0.5f)
        ? static_cast<LONG>(std::ceil(last_metrics_.re * dpr))
        : 0;
    const LONG bar_l = win_screen_x_ + surface_base_ox_px_ + static_cast<LONG>(std::floor((last_metrics_.body_left + morph_inset_x_css_) * dpr));
    const LONG bar_t = win_screen_y_ + surface_base_oy_px_ + static_cast<LONG>(std::floor((last_metrics_.body_top + morph_inset_y_css_) * dpr));
    const LONG bar_r = bar_l + static_cast<LONG>(std::ceil(body_w_css_ * dpr));
    const LONG bar_b = bar_t + static_cast<LONG>(std::ceil(body_h_css_ * dpr));

    constexpr LONG kEdgeBandPx = 2;
    const bool on_mon = (pt.x >= mb.left && pt.x < mb.right && pt.y >= mb.top && pt.y < mb.bottom);
    bool at_edge = false;
    bool in_revealed_zone = false;
    const bool is_revealed = (slide_anim_.target_val < 0.5f);
    if (on_mon) {
        switch (cfg_.position) {
            case DockPosition::Bottom:
                at_edge = (pt.y >= mb.bottom - kEdgeBandPx);
                in_revealed_zone = is_revealed && (pt.x >= bar_l - ear_pad_px && pt.x <= bar_r + ear_pad_px && pt.y >= bar_t && pt.y < mb.bottom);
                break;
            case DockPosition::Top:
                at_edge = (pt.y < mb.top + kEdgeBandPx);
                in_revealed_zone = is_revealed && (pt.x >= bar_l - ear_pad_px && pt.x <= bar_r + ear_pad_px && pt.y >= mb.top && pt.y <= bar_b);
                break;
            case DockPosition::Left:
                at_edge = (pt.x < mb.left + kEdgeBandPx);
                in_revealed_zone = is_revealed && (pt.y >= bar_t - ear_pad_px && pt.y <= bar_b + ear_pad_px && pt.x >= mb.left && pt.x <= bar_r);
                break;
            case DockPosition::Right:
                at_edge = (pt.x >= mb.right - kEdgeBandPx);
                in_revealed_zone = is_revealed && (pt.y >= bar_t - ear_pad_px && pt.y <= bar_b + ear_pad_px && pt.x >= bar_l && pt.x < mb.right);
                break;
        }
    }
    bool cursor_hit = at_edge || in_revealed_zone;

    bool overlapping = false;
    if (cfg_.auto_hide_mode == AutoHideMode::Normal) {
        POINT mon_pt{ (mb.left + mb.right) / 2, (mb.top + mb.bottom) / 2 };
        HMONITOR self_mon = MonitorFromPoint(mon_pt, MONITOR_DEFAULTTONEAREST);
        struct OverlapProbe {
            DWORD self_pid;
            HMONITOR self_mon;
            RECT mon_rect;
            RECT bar_rect;
            bool overlapping;
        } oprobe{
            GetCurrentProcessId(),
            self_mon,
            RECT{ mb.left, mb.top, mb.right, mb.bottom },
            RECT{ bar_l, bar_t, bar_r, bar_b },
            false
        };
        EnumWindows([](HWND w, LPARAM lp) -> BOOL {
            auto* p = reinterpret_cast<OverlapProbe*>(lp);
            if (!IsWindowVisible(w) || IsIconic(w)) return TRUE;
            DWORD pid = 0;
            GetWindowThreadProcessId(w, &pid);
            if (pid == p->self_pid) return TRUE;
            LONG_PTR ex = GetWindowLongPtrW(w, GWL_EXSTYLE);
            if ((ex & WS_EX_TOOLWINDOW) != 0) return TRUE;
            if ((ex & WS_EX_NOACTIVATE) != 0) return TRUE;
            if (((ex & WS_EX_TRANSPARENT) != 0) && ((ex & WS_EX_LAYERED) != 0)) return TRUE;

            DWORD cloaked = 0;
            if (SUCCEEDED(DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
                return TRUE;
            }

            wchar_t cls[64]{};
            GetClassNameW(w, cls, 64);
            if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0) {
                // Stop scanning once we reach the desktop host in Z-order (e.g. raised during Win+D Show Desktop)
                if (FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr) != nullptr) {
                    return FALSE;
                }
                return TRUE;
            }
            if (wcscmp(cls, L"Shell_TrayWnd") == 0
                || wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0
                || wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0
                || wcscmp(cls, L"EdgeUiInputTopWndClass") == 0
                || wcscmp(cls, L"ControlCenterWindow") == 0
                || wcscmp(cls, L"XamlExplorerHostIslandWindow") == 0) {
                return TRUE;
            }

            RECT wr{};
            if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &wr, sizeof(wr)))) {
                if (!GetWindowRect(w, &wr)) return TRUE;
            }
            if ((wr.right - wr.left) < 120 || (wr.bottom - wr.top) < 80) return TRUE;

            RECT mon_inter{};
            if (!IntersectRect(&mon_inter, &wr, &p->mon_rect)) return TRUE;
            if ((mon_inter.right - mon_inter.left) < 120 || (mon_inter.bottom - mon_inter.top) < 80) return TRUE;

            RECT bar_inter{};
            const bool zoomed_on_this_mon = IsZoomed(w) && (MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST) == p->self_mon);
            if (zoomed_on_this_mon || IntersectRect(&bar_inter, &wr, &p->bar_rect)) {
                p->overlapping = true;
                return FALSE;
            }
            return TRUE;
        }, reinterpret_cast<LPARAM>(&oprobe));
        overlapping = oprobe.overlapping;
    }

    bool changed = (fs_now != runtime_state_.is_fullscreen)
        || (cursor_hit != runtime_state_.is_cursor_hitting)
        || (overlapping != runtime_state_.is_window_overlapping)
        || (flyout_open != runtime_state_.has_open_flyout);
    if (changed) {
        runtime_state_.is_fullscreen = fs_now;
        runtime_state_.is_cursor_hitting = cursor_hit;
        runtime_state_.is_window_overlapping = overlapping;
        runtime_state_.has_open_flyout = flyout_open;
        update_visibility_targets();
    }
}

void DockWindow::update_visibility_targets() {
    update_appbar_reservation();
    const bool effective_fs = runtime_state_.is_fullscreen && !runtime_state_.has_open_flyout;
    const bool hiding = should_auto_hide_now();
    float target_slide = hiding ? 1.0f : 0.0f;
    float target_fs_opacity = effective_fs ? 0.0f : 1.0f;

    slide_anim_.smooth_in_out = hiding;
    slide_anim_.set_target(target_slide, hiding ? 460.0f : 340.0f);
    fullscreen_opacity_anim_.set_target(target_fs_opacity, 200.0f);

    if (hwnd_) {
        // Restore Win32 hit region BEFORE the reveal animation begins, or unclip during slide-out
        // so floating docks glide cleanly all the way to the monitor edge instead of clipping mid-air.
        if (!hiding && !effective_fs) {
            if (hidden_clickthrough_) {
                LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
                SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex & ~WS_EX_TRANSPARENT);
                hidden_clickthrough_ = false;
                update_window_hit_region(true);
            }
            if (runtime_state_.has_open_flyout || fullscreen_opacity_anim_.current_val < 0.99f || slide_anim_.current_val > 0.05f) {
                SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
        } else if (slide_anim_.active) {
            update_window_hit_region(true);
        }
    }

    // Resume live 60-120fps HLSL Liquid Glass capture immediately when revealing from auto-hide or fullscreen!
    if (!hiding && !effective_fs
        && cfg_.optical_refraction && cfg_.style == DockStyle::Liquid
        && current_capture_interval_ms_ == 0) {
        tick_optical_capture(true);
        set_capture_timer_interval(capture_.is_using_gdi_fallback() ? 16u : 8u);
    }

    if (slide_anim_.active || fullscreen_opacity_anim_.active || pill_spring_active_ || mag_anim_active_ || layout_morph_.active) {
        start_anim_timer();
    } else {
        apply_current_transform();
    }
}

void DockWindow::start_anim_timer() {
    if (!hwnd_ || anim_timer_running_) return;
    last_tick_ms_ = GetTickCount64();
    SetTimer(hwnd_, kAnimTimerId, 8, nullptr);
    anim_timer_running_ = true;
}

void DockWindow::stop_anim_timer() {
    if (!hwnd_ || !anim_timer_running_) return;
    KillTimer(hwnd_, kAnimTimerId);
    anim_timer_running_ = false;
}

void DockWindow::step_animations() {
    ULONGLONG now = GetTickCount64();
    float dt_ms = static_cast<float>(now - last_tick_ms_);
    last_tick_ms_ = now;
    float dt_sec = std::clamp(dt_ms / 1000.0f, 0.001f, 0.05f);

    const bool s_was_active = slide_anim_.active;
    const bool f_was_active = fullscreen_opacity_anim_.active;
    const bool l_was_active = light_blend_anim_.active;
    bool s_active = slide_anim_.step(dt_ms);
    bool f_active = fullscreen_opacity_anim_.step(dt_ms);
    bool l_active = light_blend_anim_.step(dt_ms);
    if (s_was_active || f_was_active) {
        apply_current_transform();
        // Keep Liquid Glass refracted backdrop world-locked during auto-hide slide down/up (including final snap)
        if (s_was_active && cfg_.optical_refraction && cfg_.style == DockStyle::Liquid
            && !runtime_state_.is_fullscreen && slide_anim_.current_val < 0.99f) {
            tick_optical_capture(true);
        }
        if (s_was_active && !s_active) {
            update_window_hit_region(true);
        }
    }

    bool need_redraw = l_was_active;
    if (layout_morph_.active) {
        const float dpr = std::max(1.0f, monitor_.dpi_scale);
        const float prev_canvas_w = stable_canvas_w_css_;
        const float prev_canvas_h = stable_canvas_h_css_;
        bool still_morphing = layout_morph_.step(
            dt_ms,
            target_layout_,
            cfg_.position,
            dpr,
            layout_,
            is_dragging_app_ ? interaction_.dragging_app_index : -1,
            is_dragging_mod_ ? interaction_.dragging_module_slot : -1
        );
        body_w_css_ = layout_.body_w_css;
        body_h_css_ = layout_.body_h_css;

        if (!still_morphing) {
            // Check if the completed morph needs to shrink stable_canvas (e.g. thickness decrease or >340px shrink).
            // If so, run a full geometry + HWND + DComp re-sync; otherwise keep the SAME stable canvas (zero jump!).
            update_stable_canvas_and_inset(body_w_css_, body_h_css_, body_w_css_, body_h_css_, false);
            const bool canvas_resized = (std::abs(stable_canvas_w_css_ - prev_canvas_w) > 0.5f)
                || (std::abs(stable_canvas_h_css_ - prev_canvas_h) > 0.5f);
            if (canvas_resized) {
                recompute_geometry_and_render(true);
            } else {
                float ox = 0.0f, oy = 0.0f;
                current_slide_offset_px(ox, oy);
                const float slide_t = slide_anim_.current_val;
                float slide_opacity = (slide_t >= 0.995f) ? 0.0f : std::clamp(1.0f - slide_t * slide_t * slide_t * 0.85f, 0.0f, 1.0f);
                float opacity = slide_opacity * fullscreen_opacity_anim_.current_val;
                if (surface_.is_optical_shader_active()) {
                    redraw_content();
                    if (capture_safe_active_) tick_capture_safe_compositor(true);
                    else tick_optical_capture(true);
                } else {
                    surface_.render(
                        shared_, cfg_, body_w_css_, body_h_css_, dpr, ox, oy, opacity,
                        layout_, apps_, telemetry_, interaction_, false,
                        effective_light_blend(false)
                    );
                }
                update_window_hit_region(true);
            }
            need_redraw = false;
            if (callbacks_.on_bounds_changed) {
                callbacks_.on_bounds_changed(body_w_css_, body_h_css_);
            }
        } else {
            update_stable_canvas_and_inset(body_w_css_, body_h_css_, body_w_css_, body_h_css_, false);

            float ox = 0.0f, oy = 0.0f;
            current_slide_offset_px(ox, oy);
            const float slide_t = slide_anim_.current_val;
            float slide_opacity = (slide_t >= 0.995f) ? 0.0f : std::clamp(1.0f - slide_t * slide_t * slide_t * 0.85f, 0.0f, 1.0f);
            float opacity = slide_opacity * fullscreen_opacity_anim_.current_val;

            if (surface_.is_optical_shader_active()) {
                // Submit D2D content immediately before HLSL SwapChain present so both stay lockstep with zero 1-frame phase jitter
                redraw_content();
                if (capture_safe_active_) {
                    tick_capture_safe_compositor(true);
                } else {
                    tick_optical_capture(true);
                }
                need_redraw = false;
            } else {
                surface_.render(
                    shared_, cfg_, body_w_css_, body_h_css_, dpr, ox, oy, opacity,
                    layout_, apps_, telemetry_, interaction_, false,
                    effective_light_blend(false)
                );
                need_redraw = false;
            }
        }
    }

    if (pill_spring_active_) {
        bool px = pill_x_.step(dt_sec, kHoverPillSpring);
        bool py = pill_y_.step(dt_sec, kHoverPillSpring);
        bool pw = pill_w_.step(dt_sec, kHoverPillSpring);
        bool ph = pill_h_.step(dt_sec, kHoverPillSpring);
        interaction_.hover_pill_rect = RectF{ pill_x_.position, pill_y_.position, pill_w_.position, pill_h_.position };
        pill_spring_active_ = (px || py || pw || ph);
        need_redraw = true;
    }

    if (mag_anim_active_) {
        if (interaction_.app_mag_anim.size() != apps_.size()) {
            interaction_.app_mag_anim.assign(apps_.size(), AppMagnifyTransform{});
        }
        const float alpha = 1.0f - std::exp(-dt_sec * 18.0f);
        bool any_moving = false;
        for (size_t i = 0; i < apps_.size(); ++i) {
            AppMagnifyTransform target{};
            if (has_app_hover_cursor_ && interaction_.hovered_app_index >= 0) {
                const RectF* slot_rect = nullptr;
                for (const auto& it : layout_.items) {
                    if (it.kind == DockElementKind::AppSlot && it.app_index == static_cast<int>(i)) {
                        slot_rect = &it.rect_css;
                        break;
                    }
                }
                if (slot_rect) {
                    target = compute_app_magnification_continuous(*slot_rect, app_hover_cursor_main_, cfg_.magnify, cfg_.position);
                }
            }
            auto& cur = interaction_.app_mag_anim[i];
            cur.scale += (target.scale - cur.scale) * alpha;
            cur.offset_x += (target.offset_x - cur.offset_x) * alpha;
            cur.offset_y += (target.offset_y - cur.offset_y) * alpha;
            if (std::abs(cur.scale - target.scale) > 0.0015f
                || std::abs(cur.offset_x - target.offset_x) > 0.04f
                || std::abs(cur.offset_y - target.offset_y) > 0.04f) {
                any_moving = true;
            } else {
                cur = target;
            }
        }
        mag_anim_active_ = any_moving;
        need_redraw = true;
        if (!mag_anim_active_) {
            update_window_hit_region();
        }
    }

    if (need_redraw) {
        redraw_content();
    }

    if (!s_active && !f_active && !l_active && !pill_spring_active_ && !mag_anim_active_ && !layout_morph_.active) {
        stop_anim_timer();
    }
}

void DockWindow::current_slide_offset_px(float& out_ox, float& out_oy) const {
    const float dpr = std::max(1.0f, monitor_.dpi_scale);
    const float slide_t = slide_anim_.current_val;
    const float edge_gap = cfg_.is_edge_flush() ? 0.0f : std::clamp(cfg_.distance_from_edge, 0.0f, 40.0f);
    const bool horiz = (cfg_.position == DockPosition::Bottom || cfg_.position == DockPosition::Top);
    const float body_thick = horiz
        ? std::max(body_h_css_, std::max(cfg_.taskbar_height, 36.0f))
        : std::max(body_w_css_, std::max(cfg_.taskbar_height, 36.0f));
    const float travel_px = (body_thick + edge_gap + 10.0f) * dpr;

    out_ox = static_cast<float>(surface_base_ox_px_);
    out_oy = static_cast<float>(surface_base_oy_px_);
    switch (cfg_.position) {
        case DockPosition::Bottom: out_oy += travel_px * slide_t; break;
        case DockPosition::Top: out_oy -= travel_px * slide_t; break;
        case DockPosition::Left: out_ox -= travel_px * slide_t; break;
        case DockPosition::Right: out_ox += travel_px * slide_t; break;
    }
}

void DockWindow::apply_current_transform() {
    const float slide_t = slide_anim_.current_val;
    float ox = 0.0f;
    float oy = 0.0f;
    current_slide_offset_px(ox, oy);

    float slide_opacity = (slide_t >= 0.995f) ? 0.0f : std::clamp(1.0f - slide_t * slide_t * slide_t * 0.85f, 0.0f, 1.0f);
    float combined_opacity = slide_opacity * fullscreen_opacity_anim_.current_val;
    surface_.update_transform(ox, oy, combined_opacity);

    if (hwnd_) {
        // Use an empty 0x0 Win32 window region ONLY once fully off-screen/hidden, while WS_EX_TRANSPARENT
        // lets clicks pass through during slide-out without prematurely clipping the animation.
        const bool is_hiding_slide = (cfg_.auto_hide && slide_anim_.target_val >= 0.5f && slide_t > 0.01f);
        const bool want_empty_rgn = (slide_t >= 0.995f) || (combined_opacity <= 0.01f);
        const bool want_ex_transparent = want_empty_rgn || is_hiding_slide;
        LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
        const bool has_ex_transparent = (ex & WS_EX_TRANSPARENT) != 0;
        if (want_ex_transparent != has_ex_transparent) {
            SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, want_ex_transparent ? (ex | WS_EX_TRANSPARENT) : (ex & ~WS_EX_TRANSPARENT));
        }
        if (want_empty_rgn != hidden_clickthrough_) {
            hidden_clickthrough_ = want_empty_rgn;
            update_window_hit_region(true);
        }
    }
}

void DockWindow::recompute_layout() {
    const float dpr = std::max(1.0f, monitor_.dpi_scale);
    const float mon_w_css = static_cast<float>(monitor_.bounds.width()) / dpr;
    const float mon_h_css = static_cast<float>(monitor_.bounds.height()) / dpr;
    interaction_.module_snapshots = &module_snapshots_;
    target_layout_ = compute_dock_layout(cfg_, apps_, telemetry_, mon_w_css, mon_h_css, &module_snapshots_);
    if (!layout_morph_.active) {
        layout_ = target_layout_;
    }
}

void DockWindow::update_stable_canvas_and_inset(
    float cur_w,
    float cur_h,
    float req_w,
    float req_h,
    bool force_reset
) {
    const float dpr = std::max(1.0f, monitor_.dpi_scale);
    const float mon_w_css = static_cast<float>(monitor_.bounds.width()) / dpr;
    const float mon_h_css = static_cast<float>(monitor_.bounds.height()) / dpr;
    const float ear_r = compute_ear_radius(cfg_);
    const float max_body_w = std::max(180.0f, mon_w_css - ear_r * 2.0f);
    const float max_body_h = std::max(180.0f, mon_h_css - ear_r * 2.0f);

    if (cfg_.shape == DockShape::FullWidth) {
        stable_canvas_w_css_ = cur_w;
        stable_canvas_h_css_ = cur_h;
        morph_inset_x_css_ = 0.0f;
        morph_inset_y_css_ = 0.0f;
        surface_.clear_morph_canvas();
        return;
    }

    const bool is_vert = cfg_.is_vertical();
    if (!is_vert) {
        const float need_w = std::min(max_body_w, std::max(cur_w, req_w));
        const bool need_grow = (stable_canvas_w_css_ < need_w - 0.5f);
        const bool exceeds_monitor = (stable_canvas_w_css_ > max_body_w + 0.5f);
        const bool too_huge = (!layout_morph_.active && stable_canvas_w_css_ > need_w + 340.0f);
        if (force_reset || stable_canvas_w_css_ <= 0.0f || need_grow || exceeds_monitor || too_huge) {
            // Allocate generous 160px headroom bucketed to 64px so Pill <-> Icon morphs NEVER reallocate surface/SwapChain
            float bucketed = std::ceil((need_w + 160.0f) / 64.0f) * 64.0f;
            stable_canvas_w_css_ = std::min(max_body_w, std::max(need_w, bucketed));
        }
        const float need_h = std::max(cur_h, req_h);
        if (force_reset || stable_canvas_h_css_ < need_h - 0.5f || (!layout_morph_.active && stable_canvas_h_css_ > need_h + 0.5f)) {
            stable_canvas_h_css_ = need_h;
        }
    } else {
        const float need_h = std::min(max_body_h, std::max(cur_h, req_h));
        const bool need_grow = (stable_canvas_h_css_ < need_h - 0.5f);
        const bool exceeds_monitor = (stable_canvas_h_css_ > max_body_h + 0.5f);
        const bool too_huge = (!layout_morph_.active && stable_canvas_h_css_ > need_h + 340.0f);
        if (force_reset || stable_canvas_h_css_ <= 0.0f || need_grow || exceeds_monitor || too_huge) {
            float bucketed = std::ceil((need_h + 160.0f) / 64.0f) * 64.0f;
            stable_canvas_h_css_ = std::min(max_body_h, std::max(need_h, bucketed));
        }
        const float need_w = std::max(cur_w, req_w);
        if (force_reset || stable_canvas_w_css_ < need_w - 0.5f || (!layout_morph_.active && stable_canvas_w_css_ > need_w + 0.5f)) {
            stable_canvas_w_css_ = need_w;
        }
    }

    const float dw = std::max(0.0f, stable_canvas_w_css_ - cur_w);
    const float dh = std::max(0.0f, stable_canvas_h_css_ - cur_h);
    float raw_ix = 0.0f;
    float raw_iy = 0.0f;
    switch (cfg_.position) {
        case DockPosition::Bottom:
            raw_ix = dw * 0.5f;
            raw_iy = dh;
            break;
        case DockPosition::Top:
            raw_ix = dw * 0.5f;
            raw_iy = 0.0f;
            break;
        case DockPosition::Left:
            raw_ix = 0.0f;
            raw_iy = dh * 0.5f;
            break;
        case DockPosition::Right:
            raw_ix = dw;
            raw_iy = dh * 0.5f;
            break;
    }
    morph_inset_x_css_ = std::round(raw_ix * dpr) / dpr;
    morph_inset_y_css_ = std::round(raw_iy * dpr) / dpr;
    surface_.set_morph_canvas(stable_canvas_w_css_, stable_canvas_h_css_, morph_inset_x_css_, morph_inset_y_css_);
}

float DockWindow::effective_light_blend(bool optical_active) const {
    if (optical_active && has_sampled_luma_) {
        return std::clamp(light_blend_anim_.current_val, 0.0f, 1.0f);
    }
    return -1.0f;
}

GlassSurfacePalette DockWindow::effective_palette() const {
    auto pal = compute_dock_glass_palette(cfg_);
    float lb = effective_light_blend(surface_.is_optical_shader_active());
    if (lb >= 0.0f) {
        pal.light_blend = lb;
        pal.is_light = (lb >= 0.5f);
        pal.is_custom_light = pal.is_light;
    }
    return pal;
}

bool DockWindow::apply_luma_value(float luma) {
    if (luma < 0.0f) return false;
    last_luma_sample_ms_ = GetTickCount64();
    bool next_light = adaptive_light_backdrop_;
    if (!has_sampled_luma_) {
        has_sampled_luma_ = true;
        next_light = (luma >= 0.52f);
        adaptive_light_backdrop_ = next_light;
        light_blend_anim_.snap(next_light ? 1.0f : 0.0f);
        return true;
    } else if (!adaptive_light_backdrop_ && luma > 0.56f) {
        next_light = true;
    } else if (adaptive_light_backdrop_ && luma < 0.45f) {
        next_light = false;
    }
    if (next_light != adaptive_light_backdrop_) {
        adaptive_light_backdrop_ = next_light;
        light_blend_anim_.set_target(next_light ? 1.0f : 0.0f, 220.0f);
        start_anim_timer();
        return true;
    }
    return false;
}

bool DockWindow::update_adaptive_luma(bool force) {
    ULONGLONG now = GetTickCount64();
    if (!force && has_sampled_luma_ && (now - last_luma_sample_ms_ < 65)) {
        return false;
    }
    float luma = capture_safe_active_
        ? win_compositor_.sample_average_luma()
        : capture_.sample_average_luma(shared_.d3d_device());
    return apply_luma_value(luma);
}

void DockWindow::enter_capture_safe_immediately(CaptureTriggerKind kind) {
    if (!hwnd_ || !cfg_.optical_refraction || cfg_.style != DockStyle::Liquid) return;
    ULONGLONG now = GetTickCount64();
    if (kind == CaptureTriggerKind::ToggleManual) {
        manual_capture_safe_ = !manual_capture_safe_;
        if (manual_capture_safe_) {
            if (capture_excluded_) {
                SetWindowDisplayAffinity(hwnd_, WDA_NONE);
                capture_excluded_ = false;
            }
            capture_safe_active_ = true;
            set_capture_timer_interval(45);
        }
        return;
    }

    if (kind == CaptureTriggerKind::LiveRecord) {
        if (capture_excluded_) {
            SetWindowDisplayAffinity(hwnd_, WDA_NONE);
            capture_excluded_ = false;
        }
        live_record_grace_until_ms_ = std::max(live_record_grace_until_ms_, now + 6000);
        capture_safe_active_ = true;
        set_capture_timer_interval(45);
        return;
    }

    // Synchronous PrintScreen / Win+Shift+S path: flip to WDA_NONE BEFORE Snipping Tool freezes screen!
    // Keeps the already-rendered 60fps HLSL Liquid Glass frame frozen on screen (0% CPU, zero PrintWindow stutter!).
    if (capture_excluded_) {
        SetWindowDisplayAffinity(hwnd_, WDA_NONE);
        capture_excluded_ = false;
    }
    screenshot_freeze_until_ms_ = std::max(screenshot_freeze_until_ms_, now + 4500);
    set_capture_timer_interval(120);
}

void DockWindow::tick_capture_safe_compositor(bool force_redraw) {
    const float dpr = std::max(1.0f, monitor_.dpi_scale);
    const int px_w = std::max(1, static_cast<int>(std::round(surface_w_css_ * dpr)));
    const int px_h = std::max(1, static_cast<int>(std::round(surface_h_css_ * dpr)));
    const int pad_px = static_cast<int>(std::round(28.0f * dpr));
    const int v_left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int v_top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int v_right = v_left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int v_bottom = v_top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (v_right <= v_left || v_bottom <= v_top) return;

    float slide_ox = 0.0f;
    float slide_oy = 0.0f;
    current_slide_offset_px(slide_ox, slide_oy);
    const float vis_x = static_cast<float>(win_screen_x_) + slide_ox;
    const float vis_y = static_cast<float>(win_screen_y_) + slide_oy;
    const int vis_l = static_cast<int>(std::floor(vis_x));
    const int vis_t = static_cast<int>(std::floor(vis_y));
    const int vis_r = static_cast<int>(std::ceil(vis_x)) + px_w;
    const int vis_b = static_cast<int>(std::ceil(vis_y)) + px_h;

    const int cap_left = std::clamp(vis_l - pad_px, v_left, v_right - 1);
    const int cap_top = std::clamp(vis_t - pad_px, v_top, v_bottom - 1);
    const int cap_right = std::clamp(vis_r + pad_px, cap_left + 1, v_right);
    const int cap_bottom = std::clamp(vis_b + pad_px, cap_top + 1, v_bottom);
    const int cap_w = cap_right - cap_left;
    const int cap_h = cap_bottom - cap_top;

    bool changed = false;
    if (!win_compositor_.compose_strip(monitor_.bounds, cap_left, cap_top, cap_w, cap_h, changed)) {
        set_capture_timer_interval(120);
        return;
    }

    const bool was_active = surface_.is_optical_shader_active();
    if (changed || force_redraw || !was_active) {
        if (surface_.update_optical_refraction_from_pixels(
                shared_,
                win_compositor_.pixels().data(),
                cap_left,
                cap_top,
                cap_w,
                cap_h,
                cfg_,
                win_screen_x_,
                win_screen_y_,
                body_w_css_,
                body_h_css_,
                dpr,
                slide_ox,
                slide_oy)) {
            bool flipped = update_adaptive_luma(!was_active || !has_sampled_luma_);
            if (!was_active || flipped) {
                redraw_content();
            }
        }
    }

    ULONGLONG now = GetTickCount64();
    if (changed) {
        last_backdrop_change_ms_ = now;
        set_capture_timer_interval(45);
    } else if (now - last_backdrop_change_ms_ >= 450) {
        set_capture_timer_interval(350);
    }
}

void DockWindow::redraw_content() {
    if (!hwnd_) return;
    const float dpr = std::max(1.0f, monitor_.dpi_scale);
    surface_.redraw_content_only(
        shared_, cfg_, body_w_css_, body_h_css_, dpr, layout_, apps_, telemetry_, interaction_,
        effective_light_blend(surface_.is_optical_shader_active())
    );
}

void DockWindow::update_window_hit_region(bool force) {
    if (!hwnd_ || win_w_px_ <= 0 || win_h_px_ <= 0) return;
    if (hidden_clickthrough_) {
        headroom_region_expanded_ = false;
        sliding_region_unclipped_ = false;
        HRGN empty_rgn = CreateRectRgn(0, 0, 0, 0);
        if (empty_rgn && !SetWindowRgn(hwnd_, empty_rgn, FALSE)) {
            DeleteObject(empty_rgn);
        }
        return;
    }
    const bool want_unclipped_slide = slide_anim_.active || slide_anim_.current_val > 0.005f;
    if (want_unclipped_slide) {
        if (!force && sliding_region_unclipped_) return;
        sliding_region_unclipped_ = true;
        headroom_region_expanded_ = false;
        SetWindowRgn(hwnd_, nullptr, FALSE);
        return;
    }

    const bool want_expanded = hovered_ || mag_anim_active_ || is_dragging_app_ || is_dragging_mod_ || layout_morph_.active;
    if (!force && !sliding_region_unclipped_ && want_expanded == headroom_region_expanded_) return;
    sliding_region_unclipped_ = false;
    headroom_region_expanded_ = want_expanded;

    const float dpr = std::max(1.0f, monitor_.dpi_scale);
    if (want_expanded) {
        // Expand cross-axis headroom for magnification pop while keeping the main axis tight to the dock body
        // (or full surface while morphing) so empty morph_inset padding beside the dock stays 100% click-through.
        const int surf_w_px = std::max(1, static_cast<int>(std::round(surface_w_css_ * dpr)));
        const int surf_h_px = std::max(1, static_cast<int>(std::round(surface_h_css_ * dpr)));
        int r_l = surface_base_ox_px_;
        int r_t = surface_base_oy_px_;
        int r_r = surface_base_ox_px_ + surf_w_px;
        int r_b = surface_base_oy_px_ + surf_h_px;
        if (!layout_morph_.active && !is_dragging_app_ && !is_dragging_mod_) {
            const float ear_pad = (cfg_.shape == DockShape::Anchored) ? last_metrics_.re : 0.0f;
            if (!cfg_.is_vertical()) {
                r_l = surface_base_ox_px_ + static_cast<int>(std::floor((last_metrics_.body_left + morph_inset_x_css_ - ear_pad - 2.0f) * dpr));
                r_r = surface_base_ox_px_ + static_cast<int>(std::ceil((last_metrics_.body_left + morph_inset_x_css_ + body_w_css_ + ear_pad + 2.0f) * dpr));
            } else {
                r_t = surface_base_oy_px_ + static_cast<int>(std::floor((last_metrics_.body_top + morph_inset_y_css_ - ear_pad - 2.0f) * dpr));
                r_b = surface_base_oy_px_ + static_cast<int>(std::ceil((last_metrics_.body_top + morph_inset_y_css_ + body_h_css_ + ear_pad + 2.0f) * dpr));
            }
        }
        HRGN rgn = CreateRectRgn(r_l, r_t, std::max(r_l + 1, r_r), std::max(r_t + 1, r_b));
        if (rgn && !SetWindowRgn(hwnd_, rgn, FALSE)) {
            DeleteObject(rgn);
        }
        return;
    }

    const int r_l = surface_base_ox_px_ + static_cast<int>(std::floor((last_metrics_.body_left + morph_inset_x_css_) * dpr));
    const int r_t = surface_base_oy_px_ + static_cast<int>(std::floor((last_metrics_.body_top + morph_inset_y_css_) * dpr));
    const int r_r = surface_base_ox_px_ + static_cast<int>(std::ceil((last_metrics_.body_left + morph_inset_x_css_ + body_w_css_) * dpr));
    const int r_b = surface_base_oy_px_ + static_cast<int>(std::ceil((last_metrics_.body_top + morph_inset_y_css_ + body_h_css_) * dpr));
    HRGN rgn = CreateRectRgn(r_l, r_t, std::max(r_l + 1, r_r), std::max(r_t + 1, r_b));
    // Preserve Anchored concave ears in the non-hovered window region while subtracting the transparent outer quarter-circles
    // so DComp never clips the concave tips yet transparent desktop space outside the curves stays click-through.
    if (rgn && cfg_.shape == DockShape::Anchored && last_metrics_.re > 0.5f) {
        const int re_px = static_cast<int>(std::ceil(last_metrics_.re * dpr));
        const int cut_r = std::max(1, re_px - static_cast<int>(std::ceil(1.5f * dpr)));
        auto diff_circle = [](HRGN target, int cx, int cy, int rad) {
            HRGN cut = CreateEllipticRgn(cx - rad, cy - rad, cx + rad + 1, cy + rad + 1);
            if (cut) {
                CombineRgn(target, target, cut, RGN_DIFF);
                DeleteObject(cut);
            }
        };
        HRGN ear_rgn = nullptr;
        switch (cfg_.position) {
            case DockPosition::Bottom:
                ear_rgn = CreateRectRgn(
                    r_l - re_px,
                    std::max(r_t, r_b - re_px - 1),
                    r_r + re_px,
                    r_b
                );
                if (ear_rgn) {
                    diff_circle(ear_rgn, r_l - re_px, r_b - re_px, cut_r);
                    diff_circle(ear_rgn, r_r + re_px, r_b - re_px, cut_r);
                }
                break;
            case DockPosition::Top:
                ear_rgn = CreateRectRgn(
                    r_l - re_px,
                    r_t,
                    r_r + re_px,
                    std::min(r_b, r_t + re_px + 1)
                );
                if (ear_rgn) {
                    diff_circle(ear_rgn, r_l - re_px, r_t + re_px, cut_r);
                    diff_circle(ear_rgn, r_r + re_px, r_t + re_px, cut_r);
                }
                break;
            case DockPosition::Left:
                ear_rgn = CreateRectRgn(
                    r_l,
                    r_t - re_px,
                    std::min(r_r, r_l + re_px + 1),
                    r_b + re_px
                );
                if (ear_rgn) {
                    diff_circle(ear_rgn, r_l + re_px, r_t - re_px, cut_r);
                    diff_circle(ear_rgn, r_l + re_px, r_b + re_px, cut_r);
                }
                break;
            case DockPosition::Right:
                ear_rgn = CreateRectRgn(
                    std::max(r_l, r_r - re_px - 1),
                    r_t - re_px,
                    r_r,
                    r_b + re_px
                );
                if (ear_rgn) {
                    diff_circle(ear_rgn, r_r - re_px, r_t - re_px, cut_r);
                    diff_circle(ear_rgn, r_r - re_px, r_b + re_px, cut_r);
                }
                break;
        }
        if (ear_rgn) {
            CombineRgn(rgn, rgn, ear_rgn, RGN_OR);
            DeleteObject(ear_rgn);
        }
    }
    if (rgn && !SetWindowRgn(hwnd_, rgn, FALSE)) {
        DeleteObject(rgn);
    }
}

LRESULT CALLBACK DockWindow::appbar_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    } else if (msg == kWmAppBarCallback && wp == ABN_POSCHANGED) {
        HWND owner = reinterpret_cast<HWND>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (owner) PostMessageW(owner, kWmAppBarReapply, 0, 0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void DockWindow::remove_appbar_reservation() {
    if (appbar_registered_ && appbar_hwnd_) {
        APPBARDATA abd{};
        abd.cbSize = sizeof(abd);
        abd.hWnd = appbar_hwnd_;
        SHAppBarMessage(ABM_REMOVE, &abd);
        appbar_registered_ = false;
        appbar_edge_ = 0xFFFFFFFFu;
        appbar_rect_ = RECT{};
    }
    if (appbar_hwnd_) {
        DestroyWindow(appbar_hwnd_);
        appbar_hwnd_ = nullptr;
    }
}

void DockWindow::update_appbar_reservation() {
    // Match native Windows 11 taskbar: reserve monitor work area ONLY in Full-Width mode when Auto-Hide is OFF and not fullscreen
    const bool want_reserve = (cfg_.shape == DockShape::FullWidth)
        && !cfg_.auto_hide
        && !runtime_state_.is_fullscreen
        && hwnd_ != nullptr;

    if (!want_reserve) {
        remove_appbar_reservation();
        return;
    }
    if (!appbar_registered_ && runtime_state_.has_open_flyout) {
        return;
    }

    const float dpr = std::max(1.0f, monitor_.dpi_scale);
    const int thickness_px = std::max(32, static_cast<int>(std::round(std::clamp(cfg_.taskbar_height, 36.0f, 64.0f) * dpr)));
    UINT edge = ABE_BOTTOM;
    RECT rc{};
    rc.left = monitor_.bounds.left;
    rc.top = monitor_.bounds.top;
    rc.right = monitor_.bounds.right;
    rc.bottom = monitor_.bounds.bottom;

    switch (cfg_.position) {
        case DockPosition::Bottom:
            edge = ABE_BOTTOM;
            rc.top = rc.bottom - thickness_px;
            break;
        case DockPosition::Top:
            edge = ABE_TOP;
            rc.bottom = rc.top + thickness_px;
            break;
        case DockPosition::Left:
            edge = ABE_LEFT;
            rc.right = rc.left + thickness_px;
            break;
        case DockPosition::Right:
            edge = ABE_RIGHT;
            rc.left = rc.right - thickness_px;
            break;
    }

    if (appbar_registered_ && appbar_edge_ == edge
        && appbar_rect_.left == rc.left && appbar_rect_.top == rc.top
        && appbar_rect_.right == rc.right && appbar_rect_.bottom == rc.bottom) {
        return;
    }

    if (appbar_registered_ && appbar_edge_ != edge) {
        remove_appbar_reservation();
    }

    if (!appbar_hwnd_) {
        static bool ab_class_reg = false;
        if (!ab_class_reg) {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = &DockWindow::appbar_wnd_proc;
            wc.hInstance = hinst_;
            wc.lpszClassName = kAppBarWindowClass;
            RegisterClassExW(&wc);
            ab_class_reg = true;
        }
        // Real top-level hidden tool window (not HWND_MESSAGE) so Shell ABM_SETPOS reserves monitor work area reliably
        appbar_hwnd_ = CreateWindowExW(
            WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
            kAppBarWindowClass,
            L"GiliTaskbarAppBar",
            WS_POPUP,
            rc.left, rc.top, 0, 0,
            nullptr, nullptr, hinst_, hwnd_
        );
        if (!appbar_hwnd_) return;
    }

    APPBARDATA abd{};
    abd.cbSize = sizeof(abd);
    abd.hWnd = appbar_hwnd_;
    abd.uCallbackMessage = kWmAppBarCallback;
    if (!appbar_registered_) {
        if (!SHAppBarMessage(ABM_NEW, &abd)) {
            return;
        }
        appbar_registered_ = true;
    }

    abd.uEdge = edge;
    abd.rc = rc;
    SHAppBarMessage(ABM_QUERYPOS, &abd);
    // Preserve exact reserved thickness after ABM_QUERYPOS adjustment
    switch (edge) {
        case ABE_BOTTOM: abd.rc.top = abd.rc.bottom - thickness_px; break;
        case ABE_TOP: abd.rc.bottom = abd.rc.top + thickness_px; break;
        case ABE_LEFT: abd.rc.right = abd.rc.left + thickness_px; break;
        case ABE_RIGHT: abd.rc.left = abd.rc.right - thickness_px; break;
    }
    SHAppBarMessage(ABM_SETPOS, &abd);

    appbar_edge_ = edge;
    appbar_rect_ = abd.rc;
}

void DockWindow::recompute_geometry_and_render(bool defer_appbar_sync) {
    if (!hwnd_) return;

    const DockLayoutResult prev_target = target_layout_;
    const DockLayoutResult prev_rendered = layout_;
    const float prev_w = body_w_css_;
    const float prev_h = body_h_css_;
    recompute_layout();

    const bool pos_or_shape_changed = (cfg_.position != last_morph_pos_) || (cfg_.shape != last_morph_shape_);
    const bool fullwidth_dims_changed = (cfg_.shape == DockShape::FullWidth)
        && (std::abs(target_layout_.body_w_css - prev_w) > 0.5f || std::abs(target_layout_.body_h_css - prev_h) > 0.5f);
    const bool can_morph = has_initial_layout_
        && !pos_or_shape_changed
        && !fullwidth_dims_changed
        && !runtime_state_.is_fullscreen
        && !is_dragging_app_
        && !is_dragging_mod_;
    const float morph_dur = cfg_.genie_animation ? 240.0f : 130.0f;

    const bool keep_active_morph = can_morph && layout_morph_.active
        && DockLayoutMorph::layouts_equal(prev_target, target_layout_);

    if (defer_appbar_sync) {
        PostMessageW(hwnd_, kWmAppBarReapply, 0, 0);
    } else {
        update_appbar_reservation();
    }

    const float dpr = std::max(1.0f, monitor_.dpi_scale);
    if (keep_active_morph) {
        // Preserve in-flight morph timeline without restarting it, while still allowing style/blur/edge-gap updates below
        body_w_css_ = layout_.body_w_css;
        body_h_css_ = layout_.body_h_css;
        update_stable_canvas_and_inset(body_w_css_, body_h_css_, layout_morph_.env_body_w, layout_morph_.env_body_h, false);
    } else if (can_morph && layout_morph_.start_or_retarget(prev_rendered, target_layout_, morph_dur)) {
        interaction_.hover_pill_visible = false;
        pill_spring_active_ = false;
        layout_morph_.step(0.0f, target_layout_, cfg_.position, dpr, layout_);
        body_w_css_ = layout_.body_w_css;
        body_h_css_ = layout_.body_h_css;
        update_stable_canvas_and_inset(body_w_css_, body_h_css_, layout_morph_.env_body_w, layout_morph_.env_body_h, false);
        start_anim_timer();
    } else {
        layout_morph_.cancel();
        layout_ = target_layout_;
        body_w_css_ = layout_.body_w_css;
        body_h_css_ = layout_.body_h_css;
        update_stable_canvas_and_inset(body_w_css_, body_h_css_, body_w_css_, body_h_css_, pos_or_shape_changed || !has_initial_layout_);
    }
    has_initial_layout_ = true;
    last_morph_pos_ = cfg_.position;
    last_morph_shape_ = cfg_.shape;

    const float geom_body_w = (stable_canvas_w_css_ > 0.0f) ? stable_canvas_w_css_ : body_w_css_;
    const float geom_body_h = (stable_canvas_h_css_ > 0.0f) ? stable_canvas_h_css_ : body_h_css_;
    const float ear_r = compute_ear_radius(cfg_);
    const float pop_headroom = compute_dock_pop_headroom(cfg_);
    const auto metrics = compute_dock_surface_metrics(
        geom_body_w, geom_body_h, ear_r, cfg_.corner_radius, cfg_.shape, cfg_.position, dpr, pop_headroom
    );
    last_metrics_ = metrics;
    surface_w_css_ = metrics.total_w;
    surface_h_css_ = metrics.total_h;

    const float edge_gap_css = cfg_.is_edge_flush() ? 0.0f : std::clamp(cfg_.distance_from_edge, 0.0f, 40.0f);
    const int surf_w_px = std::max(1, static_cast<int>(std::round(surface_w_css_ * dpr)));
    const int surf_h_px = std::max(1, static_cast<int>(std::round(surface_h_css_ * dpr)));
    const int edge_gap_px = static_cast<int>(std::round(edge_gap_css * dpr));

    // Span the HWND along the monitor main axis (zero GDI cost with WS_EX_NOREDIRECTIONBITMAP,
    // click-through outside dock via SetWindowRgn) so width/height morphs move the visual atomically
    // inside DirectComposition with zero Win32 SetWindowPos tearing or shake.
    int win_x = monitor_.bounds.left;
    int win_y = monitor_.bounds.top;
    int win_w_px = surf_w_px;
    int win_h_px = surf_h_px;
    int base_ox_px = 0;
    int base_oy_px = 0;
    switch (cfg_.position) {
        case DockPosition::Bottom:
            win_w_px = std::max(surf_w_px, static_cast<int>(monitor_.bounds.width()));
            win_h_px = surf_h_px + edge_gap_px;
            win_x = monitor_.bounds.left;
            win_y = monitor_.bounds.bottom - win_h_px;
            base_ox_px = (win_w_px - surf_w_px) / 2;
            break;
        case DockPosition::Top:
            win_w_px = std::max(surf_w_px, static_cast<int>(monitor_.bounds.width()));
            win_h_px = surf_h_px + edge_gap_px;
            win_x = monitor_.bounds.left;
            win_y = monitor_.bounds.top;
            base_ox_px = (win_w_px - surf_w_px) / 2;
            base_oy_px = edge_gap_px;
            break;
        case DockPosition::Left:
            win_w_px = surf_w_px + edge_gap_px;
            win_h_px = std::max(surf_h_px, static_cast<int>(monitor_.bounds.height()));
            win_x = monitor_.bounds.left;
            win_y = monitor_.bounds.top;
            base_ox_px = edge_gap_px;
            base_oy_px = (win_h_px - surf_h_px) / 2;
            break;
        case DockPosition::Right:
            win_w_px = surf_w_px + edge_gap_px;
            win_h_px = std::max(surf_h_px, static_cast<int>(monitor_.bounds.height()));
            win_x = monitor_.bounds.right - win_w_px;
            win_y = monitor_.bounds.top;
            base_oy_px = (win_h_px - surf_h_px) / 2;
            break;
    }

    const bool hwnd_changed = (win_x != win_screen_x_ || win_y != win_screen_y_
        || win_w_px != win_w_px_ || win_h_px != win_h_px_);
    const bool base_changed = (base_ox_px != surface_base_ox_px_ || base_oy_px != surface_base_oy_px_);
    surface_base_ox_px_ = base_ox_px;
    surface_base_oy_px_ = base_oy_px;
    if (hwnd_changed) {
        SetWindowPos(
            hwnd_,
            HWND_TOPMOST,
            win_x,
            win_y,
            win_w_px,
            win_h_px,
            SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOZORDER
        );
        win_screen_x_ = win_x;
        win_screen_y_ = win_y;
        win_w_px_ = win_w_px;
        win_h_px_ = win_h_px;
        update_window_hit_region(true);
    } else if (base_changed || std::abs(body_w_css_ - prev_w) > 0.5f || std::abs(body_h_css_ - prev_h) > 0.5f) {
        update_window_hit_region(true);
    }

    const float slide_t = slide_anim_.current_val;
    float ox = 0.0f;
    float oy = 0.0f;
    current_slide_offset_px(ox, oy);
    float slide_opacity = (slide_t >= 0.995f) ? 0.0f : std::clamp(1.0f - slide_t * slide_t * slide_t * 0.85f, 0.0f, 1.0f);
    float opacity = slide_opacity * fullscreen_opacity_anim_.current_val;

    // Hybrid optical refraction:
    // - Normal: 60fps zero-copy DXGI GPU capture
    // - Screenshot (PrintScreen / Win+Shift+S / visible snipping overlay): WDA_NONE frozen HLSL frame (0% CPU)
    // - Live screen recorder (OBS / screen-sharing banner / F9 toggle): WDA_NONE Per-Window Compositor
    bool pixels_changed = false;
    bool optical_ok = false;
    const ULONGLONG now_ms = GetTickCount64();
    const bool in_ss_freeze = (now_ms < screenshot_freeze_until_ms_) || capture_detector_.is_snipping_overlay_visible();
    const bool want_live_record_safe = manual_capture_safe_
        || (now_ms < live_record_grace_until_ms_)
        || capture_detector_.is_live_recorder_active();
    if (cfg_.optical_refraction && cfg_.style == DockStyle::Liquid && !runtime_state_.is_fullscreen) {
        if (in_ss_freeze && !want_live_record_safe) {
            if (capture_excluded_) {
                SetWindowDisplayAffinity(hwnd_, WDA_NONE);
                capture_excluded_ = false;
            }
            optical_ok = surface_.is_optical_shader_active();
        } else if (want_live_record_safe) {
            if (capture_excluded_) {
                SetWindowDisplayAffinity(hwnd_, WDA_NONE);
                capture_excluded_ = false;
            }
            if (capture_.is_ready()) capture_.shutdown();
            capture_safe_active_ = true;
            tick_capture_safe_compositor(true);
            optical_ok = surface_.is_optical_shader_active();
        } else {
            if (capture_safe_active_) {
                capture_safe_active_ = false;
                win_compositor_.shutdown();
            }
            if (!capture_.is_ready()) {
                capture_.initialize(shared_.d3d_device(), monitor_.bounds);
            }
            if (capture_.is_ready()) {
                if (!capture_excluded_) {
                    SetWindowDisplayAffinity(hwnd_, WDA_EXCLUDEFROMCAPTURE);
                    capture_excluded_ = true;
                    exclude_ready_at_ms_ = now_ms + 80;
                }
                if (now_ms >= exclude_ready_at_ms_) {
                    optical_ok = surface_.update_optical_refraction(
                        shared_, capture_, cfg_, win_screen_x_, win_screen_y_, body_w_css_, body_h_css_, dpr, true, pixels_changed, ox, oy
                    );
                }
            }
        }
    } else {
        if (capture_.is_ready()) capture_.shutdown();
        if (capture_safe_active_) {
            capture_safe_active_ = false;
            win_compositor_.shutdown();
        }
    }

    if ((!optical_ok && capture_excluded_ && now_ms >= exclude_ready_at_ms_ && !(capture_.is_ready() && !capture_.has_valid_frame()))
        || (!cfg_.optical_refraction && capture_excluded_)) {
        SetWindowDisplayAffinity(hwnd_, WDA_NONE);
        capture_excluded_ = false;
    }

    if (optical_ok) {
        update_adaptive_luma(true);
    }

    surface_.render(
        shared_, cfg_, body_w_css_, body_h_css_, dpr, ox, oy, opacity,
        layout_, apps_, telemetry_, interaction_, optical_ok,
        effective_light_blend(optical_ok)
    );

    if (optical_ok) {
        last_backdrop_change_ms_ = now_ms;
        set_capture_timer_interval(capture_.is_using_gdi_fallback() ? 16u : 8u);
    } else if (cfg_.optical_refraction && cfg_.style == DockStyle::Liquid && !runtime_state_.is_fullscreen) {
        if (BackdropCapture::is_dxgi_in_cooldown()) {
            // HDMI/display settling: retry shortly and keep the current glass frame instead of flashing
            set_capture_timer_interval(150);
        } else {
            set_capture_timer_interval(now_ms < exclude_ready_at_ms_ ? 40 : 1000);
            if (now_ms >= exclude_ready_at_ms_) {
                surface_.invalidate_backdrop(shared_);
            }
        }
    } else {
        set_capture_timer_interval(0);
        surface_.invalidate_backdrop(shared_);
    }

    if (callbacks_.on_bounds_changed && (std::abs(prev_w - body_w_css_) > 0.5f || std::abs(prev_h - body_h_css_) > 0.5f)) {
        callbacks_.on_bounds_changed(body_w_css_, body_h_css_);
    }
}

void DockWindow::set_capture_timer_interval(UINT interval_ms) {
    if (!hwnd_) return;
    if (interval_ms == 0) {
        if (current_capture_interval_ms_ != 0) {
            KillTimer(hwnd_, kOpticalCaptureTimerId);
            current_capture_interval_ms_ = 0;
        }
        return;
    }
    if (current_capture_interval_ms_ != interval_ms) {
        SetTimer(hwnd_, kOpticalCaptureTimerId, interval_ms, nullptr);
        current_capture_interval_ms_ = interval_ms;
    }
}

void DockWindow::tick_optical_capture(bool force_redraw) {
    if (!hwnd_ || !cfg_.optical_refraction || cfg_.style != DockStyle::Liquid) {
        set_capture_timer_interval(0);
        return;
    }
    if (runtime_state_.is_fullscreen || (slide_anim_.current_val > 0.98f && !slide_anim_.active)) {
        set_capture_timer_interval(0);
        return;
    }

    const ULONGLONG now_check = GetTickCount64();
    const bool want_live_record_safe = manual_capture_safe_
        || (now_check < live_record_grace_until_ms_)
        || capture_detector_.is_live_recorder_active();
    const bool in_ss_freeze = (now_check < screenshot_freeze_until_ms_) || capture_detector_.is_snipping_overlay_visible();

    if (want_live_record_safe) {
        if (capture_excluded_) {
            SetWindowDisplayAffinity(hwnd_, WDA_NONE);
            capture_excluded_ = false;
        }
        if (capture_.is_ready()) {
            capture_.shutdown();
        }
        bool entering = !capture_safe_active_;
        capture_safe_active_ = true;
        tick_capture_safe_compositor(force_redraw || entering);
        return;
    }

    if (in_ss_freeze) {
        // Screenshot freeze: keep the exact 60fps HLSL frame visible with WDA_NONE at 0% CPU
        if (capture_excluded_) {
            SetWindowDisplayAffinity(hwnd_, WDA_NONE);
            capture_excluded_ = false;
        }
        set_capture_timer_interval(120);
        return;
    }

    if (capture_safe_active_) {
        // Leaving Capture-Safe Mode: free per-window compositor RAM immediately & return to 0-copy DXGI
        capture_safe_active_ = false;
        win_compositor_.shutdown();
    }

    if (!capture_excluded_) {
        SetWindowDisplayAffinity(hwnd_, WDA_EXCLUDEFROMCAPTURE);
        capture_excluded_ = true;
        capture_.shutdown();
        exclude_ready_at_ms_ = now_check + 160;
        set_capture_timer_interval(50);
        return;
    }
    if (now_check < exclude_ready_at_ms_) return;

    if (!capture_.is_ready()) {
        if (BackdropCapture::is_dxgi_in_cooldown()) {
            set_capture_timer_interval(150);
            return;
        }
        capture_.initialize(shared_.d3d_device(), monitor_.bounds);
        if (!capture_.is_ready()) {
            set_capture_timer_interval(1000);
            return;
        }
    }

    const bool was_active = surface_.is_optical_shader_active();
    const float dpr = std::max(1.0f, monitor_.dpi_scale);
    float slide_ox = 0.0f;
    float slide_oy = 0.0f;
    current_slide_offset_px(slide_ox, slide_oy);
    bool changed = false;
    bool ok = surface_.update_optical_refraction(
        shared_, capture_, cfg_, win_screen_x_, win_screen_y_, body_w_css_, body_h_css_, dpr, force_redraw || !was_active, changed, slide_ox, slide_oy
    );
    if (!ok) {
        if (was_active) {
            recompute_geometry_and_render();
        } else if (surface_.optical_stage() == 2 && capture_.is_ready() && !capture_.has_valid_frame() && capture_first_frame_retries_ < 6) {
            ++capture_first_frame_retries_;
            set_capture_timer_interval(120);
        } else {
            capture_first_frame_retries_ = 0;
            if (capture_excluded_) {
                SetWindowDisplayAffinity(hwnd_, WDA_NONE);
                capture_excluded_ = false;
            }
            set_capture_timer_interval(1000);
        }
        return;
    }
    capture_first_frame_retries_ = 0;

    bool luma_flipped = update_adaptive_luma(!was_active || !has_sampled_luma_ || changed);
    if (!was_active || luma_flipped) {
        redraw_content();
    }

    ULONGLONG now = GetTickCount64();
    const UINT active_ms = capture_.is_using_gdi_fallback() ? 16u : 8u;
    const UINT idle_ms = capture_.is_using_gdi_fallback() ? 250u : 150u;
    if (changed) {
        last_backdrop_change_ms_ = now;
        set_capture_timer_interval(active_ms);
    } else if (now - last_backdrop_change_ms_ >= 450) {
        set_capture_timer_interval(idle_ms);
    }
}

RectF DockWindow::item_screen_rect_css(const RectF& body_rel_rect) const {
    const float dpr = std::max(1.0f, monitor_.dpi_scale);
    const float win_x_css = static_cast<float>(win_screen_x_ + surface_base_ox_px_) / dpr;
    const float win_y_css = static_cast<float>(win_screen_y_ + surface_base_oy_px_) / dpr;
    return RectF{
        win_x_css + last_metrics_.body_left + morph_inset_x_css_ + body_rel_rect.x,
        win_y_css + last_metrics_.body_top + morph_inset_y_css_ + body_rel_rect.y,
        body_rel_rect.width,
        body_rel_rect.height
    };
}

bool DockWindow::find_flyout_trigger_rect(const std::string& target, RectF& out_screen_rect) const {
    auto matches = [&](DockElementKind k) -> bool {
        if (target == "start") return k == DockElementKind::StartButton;
        if (target == "search") return k == DockElementKind::SearchButton;
        if (target == "tray") return k == DockElementKind::HiddenTrayButton;
        if (target == "volume") return k == DockElementKind::VolumeButton;
        if (target == "quickSettings") return k == DockElementKind::WifiButton || k == DockElementKind::BatteryButton;
        if (target == "notificationsCalendar") return k == DockElementKind::ClockDateButton || k == DockElementKind::NotificationsButton;
        return false;
    };
    for (const auto& it : layout_.items) {
        if (matches(it.kind)) {
            out_screen_rect = item_screen_rect_css(it.rect_css);
            return true;
        }
    }
    return false;
}

void DockWindow::hide_preview_and_notify() {
    if (hwnd_) {
        KillTimer(hwnd_, kPreviewOpenTimerId);
        KillTimer(hwnd_, kPreviewCloseTimerId);
    }
    pending_preview_app_ = -1;
    bool was_open = preview_popup_.is_visible();
    bool had_remote = preview_synced_with_rust_;
    preview_synced_with_rust_ = false;
    preview_popup_.hide();
    if ((was_open || had_remote) && callbacks_.on_preview_clear) {
        callbacks_.on_preview_clear();
    }
}

int DockWindow::hit_test_current_items(float bx, float by) const {
    const float bridge = (interaction_.hovered_app_index >= 0) ? 14.0f : 8.0f;
    return hit_test_dock_items(layout_.items, bx, by, bridge);
}

void DockWindow::update_hover_state(float body_x, float body_y) {
    int hit = hit_test_current_items(body_x, body_y);
    int new_app = -1;
    if (hit >= 0 && hit < static_cast<int>(layout_.items.size())) {
        const auto& it = layout_.items[static_cast<size_t>(hit)];
        if (it.kind == DockElementKind::AppSlot) {
            new_app = it.app_index;
        }
    }

    const float cursor_main = cfg_.is_vertical() ? body_y : body_x;
    const bool cursor_moved_on_app = (new_app >= 0)
        && (!has_app_hover_cursor_ || std::abs(cursor_main - app_hover_cursor_main_) >= 0.5f);
    if (new_app >= 0) {
        has_app_hover_cursor_ = true;
        app_hover_cursor_main_ = cursor_main;
    } else {
        has_app_hover_cursor_ = false;
    }

    bool changed = (hit != interaction_.hovered_item_index) || (new_app != interaction_.hovered_app_index);
    if (!changed) {
        if (cursor_moved_on_app && !apps_.empty()) {
            mag_anim_active_ = true;
            start_anim_timer();
        }
        return;
    }

    interaction_.hovered_item_index = hit;
    interaction_.hovered_app_index = new_app;
    if (!apps_.empty()) {
        mag_anim_active_ = true;
        start_anim_timer();
    }

    if (hit >= 0) {
        const auto& hit_item = layout_.items[static_cast<size_t>(hit)];
        const auto& target = hit_item.rect_css;
        if (hit_item.kind == DockElementKind::CatalogModule) {
            interaction_.hover_pill_visible = false;
            pill_spring_active_ = false;
        } else if (!interaction_.hover_pill_visible) {
            pill_x_.snap(target.x);
            pill_y_.snap(target.y);
            pill_w_.snap(target.width);
            pill_h_.snap(target.height);
            interaction_.hover_pill_rect = target;
            interaction_.hover_pill_visible = true;
            pill_spring_active_ = false;
        } else {
            pill_x_.target = target.x;
            pill_y_.target = target.y;
            pill_w_.target = target.width;
            pill_h_.target = target.height;
            pill_spring_active_ = true;
            start_anim_timer();
        }

        // Tooltip scheduling (120ms for apps, 150ms for Start/Search/Tray/Clock)
        KillTimer(hwnd_, kTooltipTimerId);
        pending_tooltip_item_ = hit;
        if (!context_menu_.is_visible() && !is_dragging_app_) {
            const auto& item = layout_.items[static_cast<size_t>(hit)];
            bool has_preview = (cfg_.window_previews
                && item.kind == DockElementKind::AppSlot
                && item.app_index >= 0
                && item.app_index < static_cast<int>(apps_.size())
                && !apps_[static_cast<size_t>(item.app_index)].windows.empty());
            if (has_preview) {
                tooltip_.hide();
                KillTimer(hwnd_, kPreviewCloseTimerId);
                pending_preview_app_ = item.app_index;
                UINT delay = preview_popup_.is_visible() ? 45u : 150u;
                SetTimer(hwnd_, kPreviewOpenTimerId, delay, nullptr);
            } else {
                KillTimer(hwnd_, kPreviewOpenTimerId);
                pending_preview_app_ = -1;
                if (preview_popup_.is_visible() && !preview_popup_.is_hovered()) {
                    SetTimer(hwnd_, kPreviewCloseTimerId, 220, nullptr);
                }
                UINT tdelay = (item.kind == DockElementKind::AppSlot) ? 120u : 150u;
                SetTimer(hwnd_, kTooltipTimerId, tdelay, nullptr);
            }
        }
    } else {
        interaction_.hover_pill_visible = false;
        pill_spring_active_ = false;
        KillTimer(hwnd_, kTooltipTimerId);
        KillTimer(hwnd_, kPreviewOpenTimerId);
        pending_tooltip_item_ = -1;
        pending_preview_app_ = -1;
        tooltip_.hide();
        if (preview_popup_.is_visible() && !preview_popup_.is_hovered()) {
            SetTimer(hwnd_, kPreviewCloseTimerId, 220, nullptr);
        }
    }

    redraw_content();
}

void DockWindow::clear_hover_state() {
    interaction_.hovered_item_index = -1;
    interaction_.hovered_app_index = -1;
    interaction_.pressed_item_index = -1;
    interaction_.hover_pill_visible = false;
    pill_spring_active_ = false;
    has_app_hover_cursor_ = false;
    if (!apps_.empty()) {
        mag_anim_active_ = true;
        start_anim_timer();
    }
    KillTimer(hwnd_, kTooltipTimerId);
    KillTimer(hwnd_, kPreviewOpenTimerId);
    pending_tooltip_item_ = -1;
    pending_preview_app_ = -1;
    tooltip_.hide();
    if (preview_popup_.is_visible() && !preview_popup_.is_hovered()) {
        SetTimer(hwnd_, kPreviewCloseTimerId, 220, nullptr);
    }
    redraw_content();
}

void DockWindow::trigger_item_click(const DockHitItem& item, bool shift_down, float click_bx, float click_by) {
    (void)click_by;
    RectF screen_r = item_screen_rect_css(item.rect_css);
    tooltip_.hide();

    switch (item.kind) {
        case DockElementKind::CatalogModule: {
            hide_preview_and_notify();
            std::string act = "click";
            if (item.module_is_pill && item.rect_css.width > 12.0f) {
                const float right_dist = (item.rect_css.x + item.rect_css.width) - click_bx;
                if (item.id == "kontrol_media") {
                    float rel = (click_bx - item.rect_css.x) / item.rect_css.width;
                    if (rel < 0.333f) act = "media_prev";
                    else if (rel > 0.666f) act = "media_next";
                    else act = "media_play_pause";
                } else if (item.id == "pomodoro" && right_dist >= 0.0f && right_dist <= 36.0f) {
                    act = "toggle_play_pause";
                } else if (item.id == "sedang_diputar" && right_dist >= 0.0f && right_dist <= 36.0f) {
                    act = "media_play_pause";
                } else if (item.id == "mode_fokus" && right_dist >= 0.0f && right_dist <= 40.0f) {
                    act = "toggle_focus";
                }
            }
            if (callbacks_.on_module_action) {
                callbacks_.on_module_action(item.id, act, screen_r);
            }
            break;
        }
        case DockElementKind::StartButton:
            hide_preview_and_notify();
            if (callbacks_.on_flyout_trigger) callbacks_.on_flyout_trigger("start", screen_r);
            break;
        case DockElementKind::SearchButton:
            hide_preview_and_notify();
            if (callbacks_.on_flyout_trigger) callbacks_.on_flyout_trigger("search", screen_r);
            break;
        case DockElementKind::HiddenTrayButton:
            hide_preview_and_notify();
            if (callbacks_.on_flyout_trigger) callbacks_.on_flyout_trigger("tray", screen_r);
            break;
        case DockElementKind::WifiButton:
        case DockElementKind::BatteryButton:
            hide_preview_and_notify();
            if (callbacks_.on_flyout_trigger) callbacks_.on_flyout_trigger("quickSettings", screen_r);
            break;
        case DockElementKind::VolumeButton:
            hide_preview_and_notify();
            if (callbacks_.on_flyout_trigger) callbacks_.on_flyout_trigger("volume", screen_r);
            break;
        case DockElementKind::NotificationsButton:
        case DockElementKind::ClockDateButton:
            hide_preview_and_notify();
            if (callbacks_.on_flyout_trigger) callbacks_.on_flyout_trigger("notificationsCalendar", screen_r);
            break;
        case DockElementKind::AppSlot: {
            if (item.app_index < 0 || item.app_index >= static_cast<int>(apps_.size())) break;
            const auto& app = apps_[static_cast<size_t>(item.app_index)];
            if (shift_down) {
                hide_preview_and_notify();
                if (callbacks_.on_app_action) callbacks_.on_app_action("new_instance", app, 0, screen_r);
            } else if (!app.is_running || app.windows.empty()) {
                hide_preview_and_notify();
                if (callbacks_.on_app_action) callbacks_.on_app_action("launch", app, 0, screen_r);
            } else if (app.windows.size() == 1) {
                hide_preview_and_notify();
                if (callbacks_.on_app_action) {
                    callbacks_.on_app_action("activate_or_toggle", app, app.windows[0].hwnd, screen_r);
                }
            } else {
                // Multi-window app: toggle live preview tray so user can choose exact window
                KillTimer(hwnd_, kPreviewOpenTimerId);
                if (preview_popup_.is_visible() && preview_popup_.current_app_id() == app.id) {
                    hide_preview_and_notify();
                } else {
                    const auto pal = effective_palette();
                    preview_popup_.show(app, screen_r, monitor_, cfg_, pal);
                }
            }
            break;
        }
        case DockElementKind::None:
        default:
            break;
    }
}

LRESULT CALLBACK DockWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    DockWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<DockWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<DockWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) {
        return crash_guard_wndproc("DockWindow", hwnd, msg, wp, lp, [&]() {
            return self->handle_message(hwnd, msg, wp, lp);
        });
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT DockWindow::handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    const float dpr = std::max(1.0f, monitor_.dpi_scale);

    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;

        case WM_ERASEBKGND:
            return 1;

        case WM_TIMER:
            if (wp == kAnimTimerId) {
                step_animations();
                return 0;
            }
            if (wp == kClockTimerId) {
                SYSTEMTIME st{};
                GetLocalTime(&st);
                const bool show_sec = clock_style_uses_seconds(cfg_.clock_style)
                    && (!cfg_.is_vertical() || cfg_.clock_style == ClockDisplayStyle::AnalogOnly);
                const bool sec_changed = show_sec && (st.wSecond != last_clock_second_);
                if (st.wMinute != last_clock_minute_ || sec_changed) {
                    last_clock_minute_ = st.wMinute;
                    last_clock_second_ = st.wSecond;
                    redraw_content();
                }
                return 0;
            }
            if (wp == kBackdropRefreshTimerId) {
                surface_.invalidate_backdrop(shared_);
                return 0;
            }
            if (wp == kOpticalCaptureTimerId) {
                if (!layout_morph_.active) {
                    tick_optical_capture(false);
                }
                return 0;
            }
            if (wp == kCaptureDetectTimerId) {
                // Non-blocking atomic check (0.00ms on UI thread; background thread does all process/window scanning)
                if (cfg_.optical_refraction && cfg_.style == DockStyle::Liquid && !runtime_state_.is_fullscreen) {
                    if (capture_detector_.is_live_recorder_active() || capture_detector_.is_snipping_overlay_visible()) {
                        if (capture_excluded_) {
                            SetWindowDisplayAffinity(hwnd_, WDA_NONE);
                            capture_excluded_ = false;
                        }
                        if (capture_detector_.is_live_recorder_active() && !capture_safe_active_) {
                            set_capture_timer_interval(45);
                        }
                    }
                }
                return 0;
            }
            if (wp == kAutoHidePollTimerId) {
                poll_auto_hide_state();
                return 0;
            }
            if (wp == kTooltipTimerId) {
                KillTimer(hwnd_, kTooltipTimerId);
                if (hovered_ && !context_menu_.is_visible() && !is_dragging_app_
                    && pending_tooltip_item_ >= 0
                    && pending_tooltip_item_ < static_cast<int>(layout_.items.size())) {
                    const auto& it = layout_.items[static_cast<size_t>(pending_tooltip_item_)];
                    if (!it.tooltip_title.empty()) {
                        const auto pal = effective_palette();
                        tooltip_.show(it.tooltip_title, it.is_active, item_screen_rect_css(it.rect_css), monitor_, cfg_, pal);
                    }
                }
                return 0;
            }
            if (wp == kPreviewOpenTimerId) {
                KillTimer(hwnd_, kPreviewOpenTimerId);
                int target_app = pending_preview_app_;
                pending_preview_app_ = -1;
                if (cfg_.window_previews
                    && hovered_ && !context_menu_.is_visible() && !is_dragging_app_
                    && target_app >= 0
                    && target_app < static_cast<int>(apps_.size())) {
                    const auto& app = apps_[static_cast<size_t>(target_app)];
                    if (!app.windows.empty()) {
                        for (const auto& it : layout_.items) {
                            if (it.kind == DockElementKind::AppSlot && it.app_index == target_app) {
                                const auto pal = effective_palette();
                                preview_popup_.show(app, item_screen_rect_css(it.rect_css), monitor_, cfg_, pal);
                                break;
                            }
                        }
                    }
                }
                return 0;
            }
            if (wp == kPreviewCloseTimerId) {
                KillTimer(hwnd_, kPreviewCloseTimerId);
                if (!preview_popup_.is_hovered() && (!hovered_ || interaction_.hovered_app_index < 0)) {
                    hide_preview_and_notify();
                    update_visibility_targets();
                }
                return 0;
            }
            break;

        case WM_NCHITTEST:
            if (hidden_clickthrough_ || (cfg_.auto_hide && slide_anim_.target_val >= 0.5f)) {
                return HTTRANSPARENT;
            }
            return DefWindowProcW(hwnd_, msg, wp, lp);

        case WM_MOUSEMOVE: {
            if (hidden_clickthrough_ || (cfg_.auto_hide && slide_anim_.target_val >= 0.5f)) {
                return 0;
            }
            if (!tracking_mouse_) {
                TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd_, 0 };
                TrackMouseEvent(&tme);
                tracking_mouse_ = true;
            }
            if (!hovered_) {
                hovered_ = true;
                update_visibility_targets();
                update_window_hit_region();
            }

            const float x_css = static_cast<float>(static_cast<short>(LOWORD(lp)) - surface_base_ox_px_) / dpr;
            const float y_css = static_cast<float>(static_cast<short>(HIWORD(lp)) - surface_base_oy_px_) / dpr;
            const float bx = x_css - last_metrics_.body_left - morph_inset_x_css_;
            const float by = y_css - last_metrics_.body_top - morph_inset_y_css_;

            if (!is_dragging_app_ && !is_dragging_mod_) {
                const bool has_mag_app = (interaction_.hovered_app_index >= 0);
                const float pop_margin = has_mag_app ? 14.0f : 0.0f;
                const float ear_margin = (cfg_.shape == DockShape::Anchored) ? (last_metrics_.re + 2.0f) : 2.0f;
                const bool in_dead_headroom =
                    (cfg_.position == DockPosition::Bottom && (by < -pop_margin || bx < -ear_margin || bx > body_w_css_ + ear_margin))
                    || (cfg_.position == DockPosition::Top && (by > body_h_css_ + pop_margin || bx < -ear_margin || bx > body_w_css_ + ear_margin))
                    || (cfg_.position == DockPosition::Left && (bx > body_w_css_ + pop_margin || by < -ear_margin || by > body_h_css_ + ear_margin))
                    || (cfg_.position == DockPosition::Right && (bx < -pop_margin || by < -ear_margin || by > body_h_css_ + ear_margin));
                if (in_dead_headroom) {
                    hovered_ = false;
                    clear_hover_state();
                    update_visibility_targets();
                    update_window_hit_region();
                    return 0;
                }
            }

            auto find_app_slot_rect = [&](int app_idx, RectF& out_rect) -> bool {
                for (const auto& it : layout_.items) {
                    if (it.kind == DockElementKind::AppSlot && it.app_index == app_idx) {
                        out_rect = it.rect_css;
                        return true;
                    }
                }
                return false;
            };

            auto find_module_union_rect = [&](int slot_idx, RectF& out_rect) -> bool {
                bool found = false;
                float l = 1e9f, t = 1e9f, r = -1e9f, b = -1e9f;
                for (const auto& it : layout_.items) {
                    if (it.module_slot_index == slot_idx) {
                        found = true;
                        l = std::min(l, it.rect_css.x);
                        t = std::min(t, it.rect_css.y);
                        r = std::max(r, it.rect_css.x + it.rect_css.width);
                        b = std::max(b, it.rect_css.y + it.rect_css.height);
                    }
                }
                if (found) {
                    out_rect = RectF{ l, t, std::max(1.0f, r - l), std::max(1.0f, b - t) };
                }
                return found;
            };

            const bool is_vert = cfg_.is_vertical();

            if (drag_candidate_app_ >= 0) {
                float dx = bx - drag_start_x_;
                float dy = by - drag_start_y_;
                if (!is_dragging_app_ && std::hypot(dx, dy) > 7.0f) {
                    if (layout_morph_.active) {
                        layout_morph_.cancel();
                        layout_ = target_layout_;
                    }
                    is_dragging_app_ = true;
                    interaction_.dragging_app_index = drag_candidate_app_;
                    interaction_.hover_pill_visible = false;
                    pill_spring_active_ = false;
                    has_app_hover_cursor_ = false;
                    tooltip_.hide();
                    hide_preview_and_notify();
                }
                if (is_dragging_app_) {
                    ULONGLONG now = GetTickCount64();
                    if (now - last_swap_ms_ >= 55 && drag_candidate_app_ < static_cast<int>(apps_.size())) {
                        const float cursor_main = is_vert ? by : bx;
                        int target_app = -1;
                        for (const auto& it : layout_.items) {
                            if (it.kind != DockElementKind::AppSlot || it.app_index < 0 || it.app_index == drag_candidate_app_) continue;
                            float center = is_vert
                                ? (it.rect_css.y + it.rect_css.height * 0.5f)
                                : (it.rect_css.x + it.rect_css.width * 0.5f);
                            if (it.app_index > drag_candidate_app_ && cursor_main > center) {
                                target_app = it.app_index;
                            } else if (it.app_index < drag_candidate_app_ && cursor_main < center) {
                                target_app = it.app_index;
                                break;
                            }
                        }
                        if (target_app >= 0 && target_app < static_cast<int>(apps_.size()) && target_app != drag_candidate_app_) {
                            auto moving = std::move(apps_[static_cast<size_t>(drag_candidate_app_)]);
                            apps_.erase(apps_.begin() + drag_candidate_app_);
                            apps_.insert(apps_.begin() + target_app, std::move(moving));
                            drag_candidate_app_ = target_app;
                            interaction_.dragging_app_index = drag_candidate_app_;
                            did_reorder_apps_ = true;
                            last_swap_ms_ = now;
                            custom_app_order_.clear();
                            custom_app_order_.reserve(apps_.size());
                            for (const auto& a : apps_) custom_app_order_.push_back(a.id);
                            recompute_layout();
                        }
                    }
                    RectF cur_slot{};
                    if (find_app_slot_rect(drag_candidate_app_, cur_slot)) {
                        interaction_.drag_offset_x = is_vert ? 0.0f : (bx - drag_grab_offset_x_ - cur_slot.x);
                        interaction_.drag_offset_y = is_vert ? (by - drag_grab_offset_y_ - cur_slot.y) : 0.0f;
                    }
                    redraw_content();
                    return 0;
                }
            }

            if (drag_candidate_mod_ >= 0) {
                float dx = bx - drag_start_x_;
                float dy = by - drag_start_y_;
                if (!is_dragging_mod_ && std::hypot(dx, dy) > 7.0f) {
                    if (layout_morph_.active) {
                        layout_morph_.cancel();
                        layout_ = target_layout_;
                    }
                    is_dragging_mod_ = true;
                    interaction_.dragging_module_slot = drag_candidate_mod_;
                    interaction_.hover_pill_visible = false;
                    pill_spring_active_ = false;
                    has_app_hover_cursor_ = false;
                    tooltip_.hide();
                    hide_preview_and_notify();
                }
                if (is_dragging_mod_) {
                    ULONGLONG now = GetTickCount64();
                    if (now - last_swap_ms_ >= 65 && drag_candidate_mod_ < static_cast<int>(cfg_.modules.size())) {
                        struct VisualSlot {
                            int slot_idx = -1;
                            RectF rect{};
                            int zone = 1;
                        };
                        std::vector<VisualSlot> vis;
                        for (const auto& it : layout_.items) {
                            if (it.module_slot_index < 0) continue;
                            auto vit = std::find_if(vis.begin(), vis.end(), [&](const VisualSlot& v) {
                                return v.slot_idx == it.module_slot_index;
                            });
                            if (vit == vis.end()) {
                                vis.push_back(VisualSlot{ it.module_slot_index, it.rect_css, it.zone });
                            } else {
                                float l = std::min(vit->rect.x, it.rect_css.x);
                                float t = std::min(vit->rect.y, it.rect_css.y);
                                float r = std::max(vit->rect.x + vit->rect.width, it.rect_css.x + it.rect_css.width);
                                float b = std::max(vit->rect.y + vit->rect.height, it.rect_css.y + it.rect_css.height);
                                vit->rect = RectF{ l, t, r - l, b - t };
                            }
                        }
                        std::sort(vis.begin(), vis.end(), [&](const VisualSlot& a, const VisualSlot& b) {
                            return is_vert ? (a.rect.y < b.rect.y) : (a.rect.x < b.rect.x);
                        });

                        int cur_vis = -1;
                        for (int vi = 0; vi < static_cast<int>(vis.size()); ++vi) {
                            if (vis[static_cast<size_t>(vi)].slot_idx == drag_candidate_mod_) {
                                cur_vis = vi;
                                break;
                            }
                        }

                        if (cur_vis >= 0) {
                            const float cursor_main = is_vert ? by : bx;
                            int move_dir = 0; // +1 right/down, -1 left/up
                            int target_vis = -1;
                            if (cur_vis + 1 < static_cast<int>(vis.size())) {
                                const auto& nr = vis[static_cast<size_t>(cur_vis + 1)].rect;
                                float ncenter = is_vert ? (nr.y + nr.height * 0.5f) : (nr.x + nr.width * 0.5f);
                                if (cursor_main > ncenter) {
                                    move_dir = 1;
                                    target_vis = cur_vis + 1;
                                }
                            }
                            if (move_dir == 0 && cur_vis > 0) {
                                const auto& pr = vis[static_cast<size_t>(cur_vis - 1)].rect;
                                float pcenter = is_vert ? (pr.y + pr.height * 0.5f) : (pr.x + pr.width * 0.5f);
                                if (cursor_main < pcenter) {
                                    move_dir = -1;
                                    target_vis = cur_vis - 1;
                                }
                            }

                            if (move_dir != 0 && target_vis >= 0) {
                                const int target_slot_orig = vis[static_cast<size_t>(target_vis)].slot_idx;
                                const int target_zone = vis[static_cast<size_t>(target_vis)].zone;

                                // Normalize non-FullWidth modules by group so array order matches visual order
                                if (cfg_.shape != DockShape::FullWidth) {
                                    const std::string drag_id = cfg_.modules[static_cast<size_t>(drag_candidate_mod_)].id;
                                    const std::string tgt_id = cfg_.modules[static_cast<size_t>(target_slot_orig)].id;
                                    std::stable_sort(cfg_.modules.begin(), cfg_.modules.end(), [](const ModuleSlotConfig& a, const ModuleSlotConfig& b) {
                                        int ga = (a.group == 1 || a.group == 3) ? a.group : 2;
                                        int gb = (b.group == 1 || b.group == 3) ? b.group : 2;
                                        return ga < gb;
                                    });
                                    for (int m = 0; m < static_cast<int>(cfg_.modules.size()); ++m) {
                                        if (cfg_.modules[static_cast<size_t>(m)].id == drag_id) drag_candidate_mod_ = m;
                                    }
                                    int tgt_slot = -1;
                                    for (int m = 0; m < static_cast<int>(cfg_.modules.size()); ++m) {
                                        if (cfg_.modules[static_cast<size_t>(m)].id == tgt_id) {
                                            tgt_slot = m;
                                            break;
                                        }
                                    }
                                    if (tgt_slot >= 0 && tgt_slot != drag_candidate_mod_) {
                                        auto moving = cfg_.modules[static_cast<size_t>(drag_candidate_mod_)];
                                        moving.group = cfg_.modules[static_cast<size_t>(tgt_slot)].group;
                                        cfg_.modules.erase(cfg_.modules.begin() + drag_candidate_mod_);
                                        if (drag_candidate_mod_ < tgt_slot) --tgt_slot;
                                        int insert_at = (move_dir > 0) ? (tgt_slot + 1) : tgt_slot;
                                        insert_at = std::clamp(insert_at, 0, static_cast<int>(cfg_.modules.size()));
                                        cfg_.modules.insert(cfg_.modules.begin() + insert_at, std::move(moving));
                                        // Keep pinnedApps and runningApps adjacent with identical group
                                        const std::string& moved_id = cfg_.modules[static_cast<size_t>(insert_at)].id;
                                        if (moved_id == "pinnedApps" || moved_id == "runningApps") {
                                            const char* companion = (moved_id == "pinnedApps") ? "runningApps" : "pinnedApps";
                                            int moved_group = cfg_.modules[static_cast<size_t>(insert_at)].group;
                                            int comp_idx = -1;
                                            for (int m = 0; m < static_cast<int>(cfg_.modules.size()); ++m) {
                                                if (cfg_.modules[static_cast<size_t>(m)].id == companion) {
                                                    comp_idx = m;
                                                    break;
                                                }
                                            }
                                            if (comp_idx >= 0 && comp_idx != insert_at) {
                                                auto comp = cfg_.modules[static_cast<size_t>(comp_idx)];
                                                comp.group = moved_group;
                                                cfg_.modules.erase(cfg_.modules.begin() + comp_idx);
                                                if (comp_idx < insert_at) --insert_at;
                                                int comp_pos = std::clamp(insert_at + 1, 0, static_cast<int>(cfg_.modules.size()));
                                                cfg_.modules.insert(cfg_.modules.begin() + comp_pos, std::move(comp));
                                            }
                                        }
                                        drag_candidate_mod_ = insert_at;
                                        interaction_.dragging_module_slot = drag_candidate_mod_;
                                        did_reorder_mods_ = true;
                                        last_swap_ms_ = now;
                                        recompute_layout();
                                    }
                                } else if (target_slot_orig >= 0 && target_slot_orig != drag_candidate_mod_) {
                                    int tgt_slot = target_slot_orig;
                                    auto moving = cfg_.modules[static_cast<size_t>(drag_candidate_mod_)];
                                    moving.fw_zone = (target_zone == 0) ? "left" : (target_zone == 2 ? "right" : "center");
                                    cfg_.modules.erase(cfg_.modules.begin() + drag_candidate_mod_);
                                    if (drag_candidate_mod_ < tgt_slot) --tgt_slot;
                                    int insert_at = (move_dir > 0) ? (tgt_slot + 1) : tgt_slot;
                                    insert_at = std::clamp(insert_at, 0, static_cast<int>(cfg_.modules.size()));
                                    cfg_.modules.insert(cfg_.modules.begin() + insert_at, std::move(moving));
                                    const std::string& moved_id = cfg_.modules[static_cast<size_t>(insert_at)].id;
                                    if (moved_id == "pinnedApps" || moved_id == "runningApps") {
                                        const char* companion = (moved_id == "pinnedApps") ? "runningApps" : "pinnedApps";
                                        std::string moved_zone = cfg_.modules[static_cast<size_t>(insert_at)].fw_zone;
                                        int comp_idx = -1;
                                        for (int m = 0; m < static_cast<int>(cfg_.modules.size()); ++m) {
                                            if (cfg_.modules[static_cast<size_t>(m)].id == companion) {
                                                comp_idx = m;
                                                break;
                                            }
                                        }
                                        if (comp_idx >= 0 && comp_idx != insert_at) {
                                            auto comp = cfg_.modules[static_cast<size_t>(comp_idx)];
                                            comp.fw_zone = moved_zone;
                                            cfg_.modules.erase(cfg_.modules.begin() + comp_idx);
                                            if (comp_idx < insert_at) --insert_at;
                                            int comp_pos = std::clamp(insert_at + 1, 0, static_cast<int>(cfg_.modules.size()));
                                            cfg_.modules.insert(cfg_.modules.begin() + comp_pos, std::move(comp));
                                        }
                                    }
                                    drag_candidate_mod_ = insert_at;
                                    interaction_.dragging_module_slot = drag_candidate_mod_;
                                    did_reorder_mods_ = true;
                                    last_swap_ms_ = now;
                                    recompute_layout();
                                }
                            }
                        }
                    }
                    RectF cur_union{};
                    if (find_module_union_rect(drag_candidate_mod_, cur_union)) {
                        interaction_.drag_offset_x = is_vert ? 0.0f : (bx - drag_grab_offset_x_ - cur_union.x);
                        interaction_.drag_offset_y = is_vert ? (by - drag_grab_offset_y_ - cur_union.y) : 0.0f;
                    }
                    redraw_content();
                    return 0;
                }
            }

            update_hover_state(bx, by);
            return 0;
        }

        case WM_MOUSELEAVE:
            tracking_mouse_ = false;
            if (hovered_) {
                hovered_ = false;
                update_visibility_targets();
            }
            if (!is_dragging_app_ && !is_dragging_mod_) {
                clear_hover_state();
            }
            update_window_hit_region();
            return 0;

        case WM_LBUTTONDOWN: {
            if (hidden_clickthrough_ || (cfg_.auto_hide && slide_anim_.target_val >= 0.5f)) {
                return 0;
            }
            context_menu_.hide();
            const float x_css = static_cast<float>(static_cast<short>(LOWORD(lp)) - surface_base_ox_px_) / dpr;
            const float y_css = static_cast<float>(static_cast<short>(HIWORD(lp)) - surface_base_oy_px_) / dpr;
            const float bx = x_css - last_metrics_.body_left - morph_inset_x_css_;
            const float by = y_css - last_metrics_.body_top - morph_inset_y_css_;
            int hit = hit_test_current_items(bx, by);
            if (hit < 0 && preview_popup_.is_visible()) {
                hide_preview_and_notify();
            }
            interaction_.pressed_item_index = hit;
            if (hit >= 0 && hit < static_cast<int>(layout_.items.size())) {
                const auto& it = layout_.items[static_cast<size_t>(hit)];
                if (it.kind == DockElementKind::AppSlot
                    && it.app_index >= 0
                    && it.app_index < static_cast<int>(apps_.size())) {
                    drag_candidate_app_ = it.app_index;
                    drag_start_x_ = bx;
                    drag_start_y_ = by;
                    drag_grab_offset_x_ = bx - it.rect_css.x;
                    drag_grab_offset_y_ = by - it.rect_css.y;
                    is_dragging_app_ = false;
                    did_reorder_apps_ = false;
                    SetCapture(hwnd_);
                } else if (it.module_slot_index >= 0
                    && it.module_slot_index < static_cast<int>(cfg_.modules.size())) {
                    float ul = 1e9f, ut = 1e9f;
                    for (const auto& item : layout_.items) {
                        if (item.module_slot_index == it.module_slot_index) {
                            ul = std::min(ul, item.rect_css.x);
                            ut = std::min(ut, item.rect_css.y);
                        }
                    }
                    drag_candidate_mod_ = it.module_slot_index;
                    drag_start_x_ = bx;
                    drag_start_y_ = by;
                    drag_grab_offset_x_ = bx - ul;
                    drag_grab_offset_y_ = by - ut;
                    is_dragging_mod_ = false;
                    did_reorder_mods_ = false;
                    SetCapture(hwnd_);
                }
            }
            redraw_content();
            return 0;
        }

        case WM_LBUTTONUP: {
            // Capture and reset drag flags BEFORE ReleaseCapture(), because ReleaseCapture()
            // dispatches WM_CAPTURECHANGED synchronously on the same stack.
            bool was_dragging_app = is_dragging_app_;
            bool did_reorder_app = did_reorder_apps_;
            bool was_dragging_mod = is_dragging_mod_;
            bool did_reorder_mod = did_reorder_mods_;
            drag_candidate_app_ = -1;
            drag_candidate_mod_ = -1;
            is_dragging_app_ = false;
            is_dragging_mod_ = false;
            did_reorder_apps_ = false;
            did_reorder_mods_ = false;
            interaction_.dragging_app_index = -1;
            interaction_.dragging_module_slot = -1;
            interaction_.drag_offset_x = 0.0f;
            interaction_.drag_offset_y = 0.0f;
            interaction_.pressed_item_index = -1;

            if (GetCapture() == hwnd_) ReleaseCapture();
            if (hidden_clickthrough_ || (cfg_.auto_hide && slide_anim_.target_val >= 0.5f)) {
                return 0;
            }
            const float x_css = static_cast<float>(static_cast<short>(LOWORD(lp)) - surface_base_ox_px_) / dpr;
            const float y_css = static_cast<float>(static_cast<short>(HIWORD(lp)) - surface_base_oy_px_) / dpr;
            const float bx = x_css - last_metrics_.body_left - morph_inset_x_css_;
            const float by = y_css - last_metrics_.body_top - morph_inset_y_css_;

            if (was_dragging_app) {
                if (did_reorder_app && callbacks_.on_reorder_apps) {
                    std::vector<std::string> ordered;
                    ordered.reserve(apps_.size());
                    for (const auto& a : apps_) {
                        ordered.push_back(a.id);
                    }
                    callbacks_.on_reorder_apps(ordered);
                }
                redraw_content();
                return 0;
            }

            if (was_dragging_mod) {
                if (did_reorder_mod && callbacks_.on_reorder_modules) {
                    callbacks_.on_reorder_modules(cfg_.modules);
                }
                redraw_content();
                return 0;
            }

            int hit = hit_test_current_items(bx, by);
            if (hit >= 0 && hit < static_cast<int>(layout_.items.size())) {
                bool shift_down = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                trigger_item_click(layout_.items[static_cast<size_t>(hit)], shift_down, bx, by);
            }
            redraw_content();
            return 0;
        }

        case WM_MBUTTONUP: {
            if (hidden_clickthrough_ || (cfg_.auto_hide && slide_anim_.target_val >= 0.5f)) {
                return 0;
            }
            const float x_css = static_cast<float>(static_cast<short>(LOWORD(lp)) - surface_base_ox_px_) / dpr;
            const float y_css = static_cast<float>(static_cast<short>(HIWORD(lp)) - surface_base_oy_px_) / dpr;
            const float bx = x_css - last_metrics_.body_left - morph_inset_x_css_;
            const float by = y_css - last_metrics_.body_top - morph_inset_y_css_;
            int hit = hit_test_current_items(bx, by);
            if (hit >= 0 && hit < static_cast<int>(layout_.items.size())) {
                const auto& it = layout_.items[static_cast<size_t>(hit)];
                if (it.kind == DockElementKind::AppSlot
                    && it.app_index >= 0
                    && it.app_index < static_cast<int>(apps_.size())
                    && callbacks_.on_app_action) {
                    callbacks_.on_app_action("new_instance", apps_[static_cast<size_t>(it.app_index)], 0, item_screen_rect_css(it.rect_css));
                }
            }
            return 0;
        }

        case WM_RBUTTONUP: {
            if (hidden_clickthrough_ || (cfg_.auto_hide && slide_anim_.target_val >= 0.5f)) {
                return 0;
            }
            const float x_css = static_cast<float>(static_cast<short>(LOWORD(lp)) - surface_base_ox_px_) / dpr;
            const float y_css = static_cast<float>(static_cast<short>(HIWORD(lp)) - surface_base_oy_px_) / dpr;
            const float bx = x_css - last_metrics_.body_left - morph_inset_x_css_;
            const float by = y_css - last_metrics_.body_top - morph_inset_y_css_;
            int hit = hit_test_current_items(bx, by);
            if (hit >= 0 && hit < static_cast<int>(layout_.items.size())) {
                const auto& it = layout_.items[static_cast<size_t>(hit)];
                if (it.kind == DockElementKind::AppSlot
                    && it.app_index >= 0
                    && it.app_index < static_cast<int>(apps_.size())) {
                    tooltip_.hide();
                    hide_preview_and_notify();
                    const auto pal = effective_palette();
                    context_menu_.show(apps_[static_cast<size_t>(it.app_index)], item_screen_rect_css(it.rect_css), monitor_, cfg_, pal);
                } else if (it.kind == DockElementKind::CatalogModule
                    && !it.id.empty()
                    && callbacks_.on_module_action) {
                    tooltip_.hide();
                    hide_preview_and_notify();
                    callbacks_.on_module_action(it.id, "context", item_screen_rect_css(it.rect_css));
                }
            }
            return 0;
        }

        case WM_CAPTURECHANGED:
            if (is_dragging_app_ || is_dragging_mod_ || drag_candidate_app_ >= 0 || drag_candidate_mod_ >= 0) {
                bool commit_app = did_reorder_apps_;
                bool commit_mod = did_reorder_mods_;
                drag_candidate_app_ = -1;
                drag_candidate_mod_ = -1;
                is_dragging_app_ = false;
                is_dragging_mod_ = false;
                did_reorder_apps_ = false;
                did_reorder_mods_ = false;
                interaction_.dragging_app_index = -1;
                interaction_.dragging_module_slot = -1;
                interaction_.drag_offset_x = 0.0f;
                interaction_.drag_offset_y = 0.0f;
                interaction_.pressed_item_index = -1;
                if (commit_app && callbacks_.on_reorder_apps) {
                    std::vector<std::string> ordered;
                    ordered.reserve(apps_.size());
                    for (const auto& a : apps_) ordered.push_back(a.id);
                    callbacks_.on_reorder_apps(ordered);
                }
                if (commit_mod && callbacks_.on_reorder_modules) {
                    callbacks_.on_reorder_modules(cfg_.modules);
                }
                redraw_content();
            }
            return 0;

        case WM_SETTINGCHANGE:
            if (wp == SPI_SETDESKWALLPAPER) {
                win_compositor_.invalidate_wallpaper();
            }
            return 0;

        case WM_CLOSE:
            PostQuitMessage(0);
            return 0;

        case kWmAppBarReapply:
            update_appbar_reservation();
            return 0;

        case WM_DISPLAYCHANGE:
            capture_.shutdown();
            exclude_ready_at_ms_ = GetTickCount64() + 450;
            set_capture_timer_interval(250);
            return 0;

        case WM_DPICHANGED: {
            UINT new_dpi = HIWORD(wp);
            monitor_.dpi_scale = std::max(1.0f, static_cast<float>(new_dpi) / 96.0f);
            HMONITOR hmon = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi{ sizeof(mi) };
            if (hmon && GetMonitorInfoW(hmon, &mi)) {
                monitor_.bounds = RectI{ mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right, mi.rcMonitor.bottom };
                monitor_.work_area = RectI{ mi.rcWork.left, mi.rcWork.top, mi.rcWork.right, mi.rcWork.bottom };
            }
            capture_.shutdown();
            exclude_ready_at_ms_ = GetTickCount64() + 400;
            recompute_geometry_and_render(true);
            return 0;
        }

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace gili
