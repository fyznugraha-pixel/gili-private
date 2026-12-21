#include "flyouts/flyout_window.h"
#include "anim/easing.h"
#include "core/crash_guard.h"
#include "flyouts/flyout_os_scanner.h"
#include "notch/notch_app_logos.h"
#include "win32/standalone_apps.h"

#include <dwmapi.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <windows.ui.composition.interop.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.Graphics.DirectX.h>

#include <algorithm>
#include <cmath>

namespace gili {

namespace wuc = winrt::Windows::UI::Composition;
namespace wfn = winrt::Windows::Foundation::Numerics;

namespace {

constexpr wchar_t kFlyoutClassName[] = L"GiliNativeFlyoutWindow";
constexpr DWORD kDwmwaUseHostBackdropBrush = 17;
constexpr WORD kVkMaskUnassigned = 0xE8;
constexpr ULONG_PTR kGiliHotkeyExtraInfo = 0x47494C49; // "GILI"

bool is_ignorable_win_combo_vk(WPARAM wp) {
    return wp == 0 || wp == kVkMaskUnassigned || wp == VK_PACKET || wp == 0xFF;
}

// Masks a Win key-down that bypassed WH_KEYBOARD_LL so releasing solo Win never opens native Start.
void send_win_mask_tap() {
    INPUT inputs[2]{};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = kVkMaskUnassigned;
    inputs[0].ki.dwExtraInfo = kGiliHotkeyExtraInfo;
    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = kVkMaskUnassigned;
    inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
    inputs[1].ki.dwExtraInfo = kGiliHotkeyExtraInfo;
    SendInput(2, inputs, sizeof(INPUT));
}

std::string flyout_target_name(FlyoutTarget target, const std::string& module_id) {
    switch (target) {
        case FlyoutTarget::Start: return "start";
        case FlyoutTarget::Search: return "search";
        case FlyoutTarget::QuickSettings: return "quickSettings";
        case FlyoutTarget::Volume: return "volume";
        case FlyoutTarget::NotificationsCalendar: return "notificationsCalendar";
        case FlyoutTarget::Tray: return "tray";
        case FlyoutTarget::CatalogModule: return module_id.empty() ? "module" : ("module:" + module_id);
        case FlyoutTarget::None:
        default: return "";
    }
}

// Fast one-shot (<0.5ms) 12x8 luminance sample of the desktop behind a flyout rect so Liquid Glass text adapts automatically
float sample_desktop_rect_luma(int phys_x, int phys_y, int phys_w, int phys_h) {
    if (phys_w <= 4 || phys_h <= 4) return -1.0f;
    HDC screen_dc = GetDC(nullptr);
    if (!screen_dc) return -1.0f;
    HDC mem_dc = CreateCompatibleDC(screen_dc);
    if (!mem_dc) {
        ReleaseDC(nullptr, screen_dc);
        return -1.0f;
    }
    constexpr int kW = 12;
    constexpr int kH = 8;
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = kW;
    bmi.bmiHeader.biHeight = -kH;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(mem_dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    float avg_luma = -1.0f;
    if (dib && bits) {
        HGDIOBJ old = SelectObject(mem_dc, dib);
        SetStretchBltMode(mem_dc, COLORONCOLOR);
        if (StretchBlt(mem_dc, 0, 0, kW, kH, screen_dc, phys_x, phys_y, phys_w, phys_h, SRCCOPY)) {
            const uint8_t* px = static_cast<const uint8_t*>(bits);
            double sum = 0.0;
            constexpr int kTotal = kW * kH;
            for (int i = 0; i < kTotal; ++i) {
                float b = static_cast<float>(px[i * 4 + 0]);
                float g = static_cast<float>(px[i * 4 + 1]);
                float r = static_cast<float>(px[i * 4 + 2]);
                sum += (0.299f * r + 0.587f * g + 0.114f * b) / 255.0f;
            }
            avg_luma = static_cast<float>(sum / static_cast<double>(kTotal));
        }
        SelectObject(mem_dc, old);
        DeleteObject(dib);
    }
    DeleteDC(mem_dc);
    ReleaseDC(nullptr, screen_dc);
    return avg_luma;
}

void enable_flyout_host_backdrop_dwm(HWND hwnd) {
    DWMNCRENDERINGPOLICY ncrp = DWMNCRP_DISABLED;
    DwmSetWindowAttribute(hwnd, DWMWA_NCRENDERING_POLICY, &ncrp, sizeof(ncrp));
    // Required on Windows 10/11 so WinRT HostBackdropBrush samples live desktop behind HWND instead of opaque grey
    BOOL use_host_backdrop = TRUE;
    DwmSetWindowAttribute(hwnd, kDwmwaUseHostBackdropBrush, &use_host_backdrop, sizeof(use_host_backdrop));
    MARGINS margins = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);
}

void register_flyout_class(HINSTANCE hinst, WNDPROC proc) {
    static bool registered = false;
    if (registered) return;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = proc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kFlyoutClassName;
    if (RegisterClassExW(&wc)) {
        registered = true;
    }
}

uint64_t query_qpc() {
    LARGE_INTEGER li{};
    QueryPerformanceCounter(&li);
    return static_cast<uint64_t>(li.QuadPart);
}

std::string wide_to_utf8(const wchar_t* ws) {
    if (!ws || !*ws) return {};
    int wlen = static_cast<int>(std::wcslen(ws));
    int needed = WideCharToMultiByte(CP_UTF8, 0, ws, wlen, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    int written = WideCharToMultiByte(CP_UTF8, 0, ws, wlen, out.data(), needed, nullptr, nullptr);
    if (written <= 0) return {};
    out.resize(static_cast<size_t>(written));
    return out;
}

std::string utf16_char_to_utf8(wchar_t ch) {
    wchar_t buf[2] = { ch, 0 };
    return wide_to_utf8(buf);
}

void pop_utf8_codepoint(std::string& s) {
    if (s.empty()) return;
    while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) {
        s.pop_back();
    }
    if (!s.empty()) s.pop_back();
}

void truncate_utf8_bytes(std::string& s, size_t max_bytes) {
    if (s.size() <= max_bytes) return;
    size_t cut = max_bytes;
    while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) {
        --cut;
    }
    s.resize(cut);
}

// Ensures Start/Search flyout immediately receives keyboard input (WM_CHAR) even when opened
// from the WS_EX_NOACTIVATE taskbar window or while another app holds foreground focus.
void force_foreground_focus(HWND hwnd) {
    if (!hwnd) return;
    HWND fg = GetForegroundWindow();
    DWORD fg_tid = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    DWORD my_tid = GetCurrentThreadId();
    bool attached = (fg_tid != 0 && fg_tid != my_tid)
        && (AttachThreadInput(fg_tid, my_tid, TRUE) != FALSE);
    BringWindowToTop(hwnd);
    SetForegroundWindow(hwnd);
    SetActiveWindow(hwnd);
    SetFocus(hwnd);
    if (attached) {
        AttachThreadInput(fg_tid, my_tid, FALSE);
    }
}

std::string read_clipboard_utf8(HWND hwnd) {
    std::string out;
    if (!OpenClipboard(hwnd)) return out;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        const wchar_t* ws = static_cast<const wchar_t*>(GlobalLock(h));
        if (ws) {
            out = wide_to_utf8(ws);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    // Keep single-line clean query
    for (char& c : out) {
        if (c == '\r' || c == '\n' || c == '\t') c = ' ';
    }
    truncate_utf8_bytes(out, 120);
    return out;
}

void query_live_windows_audio_for_standalone(VolumeFlyoutState& out) {
    out.endpoints.clear();
    winrt::com_ptr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(enumerator.put()))) || !enumerator) {
        return;
    }

    std::wstring default_id;
    winrt::com_ptr<IMMDevice> def_dev;
    if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, def_dev.put())) && def_dev) {
        LPWSTR wid = nullptr;
        if (SUCCEEDED(def_dev->GetId(&wid)) && wid) {
            default_id = wid;
            CoTaskMemFree(wid);
        }
        winrt::com_ptr<IAudioEndpointVolume> ep_vol;
        if (SUCCEEDED(def_dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(ep_vol.put()))) && ep_vol) {
            float lvl = 0.72f;
            BOOL muted = FALSE;
            if (SUCCEEDED(ep_vol->GetMasterVolumeLevelScalar(&lvl))) out.master_volume = std::clamp(lvl, 0.0f, 1.0f);
            if (SUCCEEDED(ep_vol->GetMute(&muted))) out.master_muted = (muted != FALSE);
        }
    }

    winrt::com_ptr<IMMDeviceCollection> col;
    if (SUCCEEDED(enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, col.put())) && col) {
        UINT count = 0;
        col->GetCount(&count);
        for (UINT i = 0; i < count && i < 8; ++i) {
            winrt::com_ptr<IMMDevice> dev;
            if (FAILED(col->Item(i, dev.put())) || !dev) continue;
            AudioEndpointData ep{};
            LPWSTR wid = nullptr;
            if (SUCCEEDED(dev->GetId(&wid)) && wid) {
                ep.id = wide_to_utf8(wid);
                ep.is_default = (default_id == wid);
                CoTaskMemFree(wid);
            }
            winrt::com_ptr<IPropertyStore> store;
            if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, store.put())) && store) {
                PROPVARIANT pv{};
                PropVariantInit(&pv);
                if (SUCCEEDED(store->GetValue(PKEY_Device_FriendlyName, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal) {
                    ep.name = wide_to_utf8(pv.pwszVal);
                }
                PropVariantClear(&pv);
                if (SUCCEEDED(store->GetValue(PKEY_Device_DeviceDesc, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal) {
                    ep.desc = wide_to_utf8(pv.pwszVal);
                }
                PropVariantClear(&pv);
            }
            if (ep.name.empty()) ep.name = "Audio Output";
            std::string low = ep.name;
            for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (low.find("headphone") != std::string::npos || low.find("ear") != std::string::npos) ep.device_type = "headphones";
            else if (low.find("bluetooth") != std::string::npos || low.find("buds") != std::string::npos) ep.device_type = "bluetooth";
            else if (low.find("hdmi") != std::string::npos || low.find("display") != std::string::npos) ep.device_type = "display";
            else ep.device_type = "speaker";
            out.endpoints.push_back(std::move(ep));
        }
    }
}

void set_live_windows_master_volume_standalone(float level, bool apply_mute, bool muted) {
    winrt::com_ptr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(enumerator.put()))) || !enumerator) {
        return;
    }
    winrt::com_ptr<IMMDevice> def_dev;
    if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, def_dev.put())) && def_dev) {
        winrt::com_ptr<IAudioEndpointVolume> ep_vol;
        if (SUCCEEDED(def_dev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(ep_vol.put()))) && ep_vol) {
            if (apply_mute) {
                ep_vol->SetMute(muted ? TRUE : FALSE, nullptr);
            } else {
                ep_vol->SetMasterVolumeLevelScalar(std::clamp(level, 0.0f, 1.0f), nullptr);
                if (level > 0.0f) ep_vol->SetMute(FALSE, nullptr);
            }
        }
    }
}

} // namespace

NativeFlyoutWindow::~NativeFlyoutWindow() {
    destroy();
}

bool NativeFlyoutWindow::create(
    HINSTANCE hinst,
    DCompSharedDevice& dcomp,
    ActionCallback on_action,
    CloseCallback on_close,
    SnapshotCallback on_snapshot
) {
    destroy();
    hinst_ = hinst;
    dcomp_ = &dcomp;
    on_action_ = std::move(on_action);
    on_close_ = std::move(on_close);
    on_snapshot_ = std::move(on_snapshot);

    LARGE_INTEGER freq{};
    QueryPerformanceFrequency(&freq);
    qpc_freq_ms_ = (freq.QuadPart > 0) ? (static_cast<double>(freq.QuadPart) / 1000.0) : 1.0;

    register_flyout_class(hinst_, &NativeFlyoutWindow::wnd_proc);

    hwnd_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP,
        kFlyoutClassName,
        L"Gili Native Flyout",
        WS_POPUP,
        -10000, -10000, 10, 10,
        nullptr, nullptr, hinst_, this
    );
    if (!hwnd_) return false;

    enable_flyout_host_backdrop_dwm(hwnd_);
    if (!reattach_dcomp_visuals()) {
        destroy();
        return false;
    }
    return true;
}

bool NativeFlyoutWindow::reattach_dcomp_visuals() {
    if (!hwnd_ || !dcomp_ || !dcomp_->is_ready()) return false;
    icon_cache_.shutdown();
    if (seen_device_gen_ != 0 && seen_device_gen_ != dcomp_->device_generation()) {
        notch_clear_app_logo_cache();
    }
    round_stroke_ = nullptr;
    blur_pair_[0] = nullptr;
    blur_pair_[1] = nullptr;
    edge_refract_pair_[0] = nullptr;
    edge_refract_pair_[1] = nullptr;
    cached_blur_sigma_ = -1.0f;
    edge_composite_mask_ = nullptr;
    edge_mask_brush_ = nullptr;
    edge_mask_surface_ = nullptr;
    drawing_surface_ = nullptr;
    content_visual_ = nullptr;
    edge_refract_visual_ = nullptr;
    backdrop_visual_ = nullptr;
    root_visual_ = nullptr;
    target_ = nullptr;

    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND
    );
    if (dcomp_->d2d_factory()) {
        dcomp_->d2d_factory()->CreateStrokeStyle(sp, nullptr, 0, round_stroke_.put());
    }

    try {
        auto desktop_interop = dcomp_->compositor().as<ABI::Windows::UI::Composition::Desktop::ICompositorDesktopInterop>();
        ABI::Windows::UI::Composition::Desktop::IDesktopWindowTarget* raw_target = nullptr;
        if (FAILED(desktop_interop->CreateDesktopWindowTarget(hwnd_, FALSE, &raw_target)) || !raw_target) {
            return false;
        }
        target_ = wuc::Desktop::DesktopWindowTarget(raw_target, winrt::take_ownership_from_abi);
        root_visual_ = dcomp_->compositor().CreateContainerVisual();
        backdrop_visual_ = dcomp_->compositor().CreateSpriteVisual();
        edge_refract_visual_ = dcomp_->compositor().CreateSpriteVisual();
        content_visual_ = dcomp_->compositor().CreateSpriteVisual();
        edge_refract_visual_.IsVisible(false);
        root_visual_.Children().InsertAtBottom(backdrop_visual_);
        root_visual_.Children().InsertAbove(edge_refract_visual_, backdrop_visual_);
        root_visual_.Children().InsertAtTop(content_visual_);
        target_.Root(root_visual_);
        seen_device_gen_ = dcomp_->device_generation();
        return true;
    } catch (...) {
        return false;
    }
}

void NativeFlyoutWindow::destroy() {
    if (hwnd_) {
        KillTimer(hwnd_, kAnimTimerId);
        KillTimer(hwnd_, kDismissPollTimerId);
        KillTimer(hwnd_, kFocusTickTimerId);
        KillTimer(hwnd_, kCaretBlinkTimerId);
        KillTimer(hwnd_, kBackdropRefreshTimerId);
    }
    text_cache_.clear();
    icon_cache_.shutdown();
    round_stroke_ = nullptr;
    blur_pair_[0] = nullptr;
    blur_pair_[1] = nullptr;
    edge_refract_pair_[0] = nullptr;
    edge_refract_pair_[1] = nullptr;
    cached_blur_sigma_ = -1.0f;
    edge_composite_mask_ = nullptr;
    edge_mask_brush_ = nullptr;
    edge_mask_surface_ = nullptr;
    drawing_surface_ = nullptr;
    content_visual_ = nullptr;
    edge_refract_visual_ = nullptr;
    backdrop_visual_ = nullptr;
    root_visual_ = nullptr;
    target_ = nullptr;
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    visible_ = false;
    closing_ = false;
    animating_ = false;
    morph_active_ = false;
    win_key_down_in_wnd_ = false;
    win_key_interrupted_in_wnd_ = false;
    notify_visibility(false, "");
}

void NativeFlyoutWindow::apply_config(const NavbarConfig& cfg, const GlassSurfacePalette& glass_pal) {
    const bool start_style_changed = (cfg_.start_menu_style != cfg.start_menu_style);
    const bool search_style_changed = (cfg_.search_flyout_style != cfg.search_flyout_style);
    const bool qs_style_changed = (cfg_.quick_settings_style != cfg.quick_settings_style);
    const bool anchor_changed = (cfg_.position != cfg.position)
        || (std::abs(cfg_.taskbar_height - cfg.taskbar_height) > 0.5f)
        || (std::abs(cfg_.distance_from_edge - cfg.distance_from_edge) > 0.5f)
        || (cfg_.shape != cfg.shape);
    cfg_ = cfg;
    glass_pal_ = glass_pal;
    if (visible_ && !closing_ && backdrop_visual_ && dcomp_ && dcomp_->is_ready()) {
        if (anchor_changed
            || (start_style_changed && active_target_ == FlyoutTarget::Start)
            || (search_style_changed && active_target_ == FlyoutTarget::Search)
            || (qs_style_changed && active_target_ == FlyoutTarget::QuickSettings)) {
            sync_dynamic_flyout_size();
        }
        apply_backdrop_brushes();
        render_content();
    }
}

void NativeFlyoutWindow::sync_module_snapshots(const std::vector<ModuleSnapshot>& mods) {
    for (const auto& m : mods) {
        if (m.id.empty()) continue;
        const std::string cid = canonicalize_catalog_module_id(m.id);
        popover_state_.live_snapshots[cid] = m;

        if (cid == "to_do_fokus" && m.has_items) {
            popover_state_.todos.clear();
            for (const auto& it : m.items) {
                popover_state_.todos.push_back({ it.id, it.title, it.done });
            }
        } else if (cid == "acara_berikutnya" && m.has_items) {
            popover_state_.events.clear();
            for (const auto& it : m.items) {
                popover_state_.events.push_back({ it.sub.empty() ? "Hari ini" : it.sub, it.title, "Jadwal", it.done });
            }
        } else if (cid == "pomodoro") {
            popover_state_.pomo_mode = std::clamp(m.active_index, 0, 2);
            popover_state_.pomo_running = m.active;
            if (!m.tooltip.empty()) {
                int fs = 0, ss = 0, ls = 0;
                if (sscanf_s(m.tooltip.c_str(), "%d,%d,%d", &fs, &ss, &ls) == 3) {
                    popover_state_.pomo_focus_sec = std::clamp(fs, 60, 5400);
                    popover_state_.pomo_short_sec = std::clamp(ss, 60, 1800);
                    popover_state_.pomo_long_sec = std::clamp(ls, 300, 3600);
                }
            }
            if (m.total_count >= 0 && (!m.primary_text.empty() || m.total_count > 0)) {
                popover_state_.pomo_seconds_left = m.total_count;
            }
            if (!m.badge_text.empty()) {
                int sess = std::atoi(m.badge_text.c_str());
                if (sess > 0) popover_state_.pomo_sessions_done = sess;
            }
        } else if (cid == "water_tracker" && m.total_count >= 250) {
            popover_state_.water_ml = std::max(0, m.active_index);
            popover_state_.water_goal_ml = std::max(250, m.total_count);
        } else if (cid == "streak_kebiasaan" && m.has_items && !m.items.empty()) {
            popover_state_.habits.clear();
            for (const auto& it : m.items) {
                int streak_val = std::max(0, std::atoi(it.sub.c_str()));
                popover_state_.habits.push_back({ it.id, it.title, streak_val, it.done });
            }
        } else if (cid == "catat_cepat" && m.has_items) {
            const bool editing_note_now = visible_
                && active_target_ == FlyoutTarget::CatalogModule
                && canonicalize_catalog_module_id(active_module_id_) == "catat_cepat";
            if (!editing_note_now) {
                if (m.items.empty()) {
                    popover_state_.quick_note.clear();
                } else {
                    const auto& top = m.items[0];
                    popover_state_.quick_note = !top.sub.empty() ? top.sub : top.title;
                }
            }
        } else if (cid == "clipboard" && m.has_items) {
            popover_state_.clipboard_items.clear();
            for (const auto& it : m.items) {
                if (!it.title.empty()) {
                    popover_state_.clipboard_items.push_back(it.title);
                }
            }
        } else if (cid == "drop_zone_mini" && m.has_items) {
            popover_state_.drop_files.clear();
            for (const auto& it : m.items) {
                const std::string entry = !it.sub.empty() ? it.sub : it.title;
                if (!entry.empty()) {
                    popover_state_.drop_files.push_back(entry);
                }
            }
        } else if (cid == "gpu_suhu" && m.progress >= 0.0f) {
            popover_state_.gpu_history.push_back(std::clamp(m.progress, 0.04f, 1.0f));
            if (popover_state_.gpu_history.size() > 14) {
                popover_state_.gpu_history.erase(popover_state_.gpu_history.begin());
            }
        }
    }
    if (visible_ && active_target_ == FlyoutTarget::CatalogModule) {
        sync_dynamic_flyout_size();
        render_content();
    }
}

void NativeFlyoutWindow::refresh_countdown_if_day_changed() {
    SYSTEMTIME st_now{};
    GetLocalTime(&st_now);
    const int day_key = st_now.wYear * 10000 + st_now.wMonth * 100 + st_now.wDay;
    if (last_countdown_day_key_ == 0) {
        last_countdown_day_key_ = day_key;
        return;
    }
    if (day_key == last_countdown_day_key_) return;
    last_countdown_day_key_ = day_key;
    popover_ensure_countdown_defaults(popover_state_);
    ModuleSnapshot cs = popover_build_countdown_snapshot(popover_state_);
    popover_state_.live_snapshots["hitung_mundur"] = cs;
    if (on_snapshot_) on_snapshot_(cs);
    if (visible_ && active_target_ == FlyoutTarget::CatalogModule
        && canonicalize_catalog_module_id(active_module_id_) == "hitung_mundur") {
        render_content();
    }
}

void NativeFlyoutWindow::sync_audio_spectrum(const AudioSpectrumState& spec) {
    popover_state_.spectrum = spec;
    if (visible_ && active_target_ == FlyoutTarget::CatalogModule
        && canonicalize_catalog_module_id(active_module_id_) == "visualizer") {
        render_content();
    }
}

void NativeFlyoutWindow::apply_app_audio_delta(
    uint32_t pid,
    const std::string& name,
    double volume_0_1,
    bool has_vol,
    bool muted,
    bool has_mute
) {
    auto to_low = [](std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    const std::string target_low = to_low(name);
    auto patch_list = [&](std::vector<AudioSessionData>& list) -> bool {
        bool any = false;
        for (auto& s : list) {
            bool match = (pid != 0 && s.pid == pid)
                || (!target_low.empty() && (to_low(s.name) == target_low || to_low(s.display_name) == target_low));
            if (match) {
                if (has_vol) s.volume = std::clamp(static_cast<float>(volume_0_1), 0.0f, 1.0f);
                if (has_mute) s.muted = muted;
                any = true;
            }
        }
        return any;
    };
    bool changed = patch_list(volume_state_.sessions);
    changed |= patch_list(popover_state_.audio_sessions);
    if (changed && visible_ && (active_target_ == FlyoutTarget::Volume || active_target_ == FlyoutTarget::CatalogModule)) {
        render_content();
    }
}

void NativeFlyoutWindow::set_tray_state(TrayFlyoutState state) {
    tray_state_ = std::move(state);
    if (visible_ && active_target_ == FlyoutTarget::Tray) {
        sync_dynamic_flyout_size();
        render_content();
    }
}

void NativeFlyoutWindow::set_volume_state(VolumeFlyoutState state) {
    volume_state_ = std::move(state);
    popover_state_.master_volume = volume_state_.master_volume;
    popover_state_.master_muted = volume_state_.master_muted;
    popover_state_.mic_volume = volume_state_.mic_volume;
    popover_state_.mic_muted = volume_state_.mic_muted;
    popover_state_.audio_sessions = volume_state_.sessions;
    popover_state_.audio_endpoints = volume_state_.endpoints;
    popover_state_.input_endpoints = volume_state_.input_endpoints;

    if (on_snapshot_) {
        auto ms = popover_build_mixer_snapshot(volume_state_.master_volume, volume_state_.master_muted, volume_state_.sessions);
        popover_state_.live_snapshots["mixer_suara"] = ms;
        on_snapshot_(ms);
    }

    if (visible_ && (active_target_ == FlyoutTarget::Volume || active_target_ == FlyoutTarget::CatalogModule)) {
        sync_dynamic_flyout_size();
        render_content();
    }
}

void NativeFlyoutWindow::set_quick_settings_state(QuickSettingsFlyoutState state) {
    qs_state_ = std::move(state);
    if (visible_ && active_target_ == FlyoutTarget::QuickSettings) {
        sync_dynamic_flyout_size();
        render_content();
    }
}

void NativeFlyoutWindow::set_notif_calendar_state(NotifCalendarFlyoutState state) {
    nc_state_ = std::move(state);
    if (visible_ && active_target_ == FlyoutTarget::NotificationsCalendar) {
        render_content();
    }
}

void NativeFlyoutWindow::set_start_state(StartFlyoutState state) {
    start_state_ = std::move(state);
    if (visible_ && active_target_ == FlyoutTarget::Start) {
        render_content();
    }
}

void NativeFlyoutWindow::set_search_state(SearchFlyoutState state) {
    std::string keep_q = search_state_.query;
    std::string keep_tab = search_state_.active_tab;
    int keep_sel = search_state_.selected_index;
    search_state_ = std::move(state);
    if (!keep_q.empty() && search_state_.query.empty()) {
        search_state_.query = keep_q;
    }
    if (!keep_tab.empty()) {
        search_state_.active_tab = keep_tab;
    }
    search_state_.selected_index = keep_sel;
    if (visible_ && active_target_ == FlyoutTarget::Search) {
        render_content();
    }
}

void NativeFlyoutWindow::switch_to_search(const std::string& initial_tab, const std::string& initial_query) {
    start_state_.ctx_menu.visible = false;
    search_state_.ctx_menu.visible = false;
    search_state_.active_tab = initial_tab.empty() ? "all" : initial_tab;
    search_state_.query = initial_query;
    search_state_.selected_index = 0;
    search_state_.caret_visible = true;
    if (search_state_.all_apps.empty() && !start_state_.pinned_apps.empty()) {
        search_state_.all_apps = start_state_.pinned_apps;
    }
    switch_target_in_place(FlyoutTarget::Search);
    if (piped_mode_ && on_request_data_ && !search_apps_hydrated_) {
        on_request_data_("search");
    }
    if (hwnd_) {
        force_foreground_focus(hwnd_);
        SetTimer(hwnd_, kCaretBlinkTimerId, 530, nullptr);
    }
}

void NativeFlyoutWindow::execute_selected_search_result() {
    auto results = build_search_results(search_state_);
    if (results.empty()) return;
    int idx = std::clamp(search_state_.selected_index, 0, static_cast<int>(results.size()) - 1);
    const auto& e = results[static_cast<size_t>(idx)];
    if (!search_state_.query.empty()) {
        search_state_.history.erase(std::remove(search_state_.history.begin(), search_state_.history.end(), search_state_.query), search_state_.history.end());
        search_state_.history.insert(search_state_.history.begin(), search_state_.query);
        if (search_state_.history.size() > 6) search_state_.history.resize(6);
    }
    FlyoutActionEvent ev{};
    ev.target = "search";
    ev.id = e.id;
    ev.extra = e.target;
    if (e.kind == "app") ev.action = "launch_app";
    else if (e.kind == "file") ev.action = "open_file";
    else if (e.kind == "setting") ev.action = "open_setting";
    else ev.action = "open_web";
    if (on_action_) on_action_(ev);
    close(true);
}

void NativeFlyoutWindow::switch_target_in_place(FlyoutTarget next_target) {
    const RectF prev_rect = current_visual_screen_rect_css();
    const bool was_visible = visible_ && !closing_;
    active_target_ = next_target;
    active_module_id_.clear();
    scroll_y_ = 0.0f;
    hovered_id_.clear();
    pressed_id_.clear();
    dragging_slider_id_.clear();
    dragging_slider_cb_ = nullptr;
    if (hwnd_ && GetCapture() == hwnd_) ReleaseCapture();
    start_state_.show_power_menu = false;
    start_state_.confirm_power.clear();
    start_state_.ctx_menu.visible = false;
    search_state_.ctx_menu.visible = false;
    if (!piped_mode_) {
        populate_standalone_demo_data(next_target);
    }

    float dw = 400.0f;
    float dh = 420.0f;
    compute_current_target_size(next_target, "", dw, dh);
    placement_ = compute_target_placement(
        next_target, dw, dh, active_mon_,
        has_last_trigger_ ? &last_trigger_css_ : nullptr
    );
    ensure_surface_and_backdrop();
    render_content();
    if (was_visible) {
        start_morph_from(prev_rect, true);
    } else {
        SetWindowPos(hwnd_, HWND_TOPMOST, placement_.phys_x, placement_.phys_y, placement_.phys_w, placement_.phys_h, SWP_NOACTIVATE);
    }
    if (next_target == FlyoutTarget::Search) {
        search_state_.caret_visible = true;
        SetTimer(hwnd_, kCaretBlinkTimerId, 530, nullptr);
    } else {
        KillTimer(hwnd_, kCaretBlinkTimerId);
    }
    notify_visibility(true, flyout_target_name(next_target, active_module_id_));
    if (piped_mode_ && on_request_data_) {
        on_request_data_(flyout_target_name(next_target, active_module_id_));
    }
}

void NativeFlyoutWindow::seed_start_pinned_from_dock(const std::vector<DockAppItem>& dock_apps) {
    start_state_.show_power_menu = false;
    start_state_.confirm_power.clear();
    if (start_state_.username.empty()) {
        start_state_.username = query_windows_username();
    }
    if (!start_state_.pinned_apps.empty()) return;
    start_state_.pinned_apps.reserve(std::min<size_t>(dock_apps.size(), 24));
    for (const auto& app : dock_apps) {
        if (!app.is_pinned) continue;
        start_state_.pinned_apps.push_back({
            app.id,
            app.name,
            app.lnk_path,
            app.target_path,
            app.arguments,
            app.icon_data_url
        });
        if (start_state_.pinned_apps.size() >= 24) break;
    }
}

void NativeFlyoutWindow::populate_standalone_demo_data(FlyoutTarget target) {
    if (target == FlyoutTarget::Tray) {
        tray_state_.is_loading = false;
        tray_state_.load_error = false;
        tray_state_.items = {
            { 101, 0, "Gili OS", "gili.exe", "", "gili", "Gili OS", "", true, false, false, false },
            { 102, 0, "NVIDIA", "nvtray.exe", "", "nv", "NVIDIA Settings", "", true, false, false, false },
            { 103, 0, "Discord", "Discord.exe", "", "disc", "Discord", "", false, true, false, true },
            { 104, 0, "Spotify", "Spotify.exe", "", "spot", "Spotify", "", false, true, false, true },
            { 105, 0, "Steam", "steam.exe", "", "steam", "Steam", "", true, false, false, true },
            { 106, 0, "OneDrive", "OneDrive.exe", "", "od", "OneDrive", "", true, false, false, false },
            { 107, 0, "ShareX", "ShareX.exe", "", "sx", "ShareX", "", true, false, false, true },
            { 108, 0, "Bluetooth", "bttray.exe", "", "bt", "Bluetooth Devices", "", true, false, false, false },
        };
    } else if (target == FlyoutTarget::Volume) {
        query_live_windows_audio_for_standalone(volume_state_);
        if (volume_state_.endpoints.empty()) {
            volume_state_.endpoints = {
                { "ep1", "Speakers (Realtek High Definition)", "Built-in Audio", "speaker", true },
                { "ep2", "AirPods Pro", "Bluetooth Stereo", "bluetooth", false },
            };
        }
        volume_state_.spatial = { "Windows Sonic untuk Headphone", false, true };
        volume_state_.sessions = {
            { 201, "Spotify", "Spotify", "", 0.84f, false },
            { 202, "Chrome", "Chrome", "", 0.65f, false },
            { 203, "Discord", "Discord", "", 0.92f, false },
        };
    } else if (target == FlyoutTarget::QuickSettings) {
        VolumeFlyoutState tmp_vol{};
        query_live_windows_audio_for_standalone(tmp_vol);
        qs_state_.master_volume = tmp_vol.master_volume;
        qs_state_.master_muted = tmp_vol.master_muted;

        SYSTEM_POWER_STATUS sps{};
        if (GetSystemPowerStatus(&sps) && sps.BatteryLifePercent <= 100) {
            qs_state_.battery_pct = sps.BatteryLifePercent;
            qs_state_.battery_charging = (sps.ACLineStatus == 1);
        } else {
            qs_state_.battery_pct = 100;
            qs_state_.battery_charging = true;
        }
        if (qs_state_.wifi_nets.empty()) {
            qs_state_.wifi_ssid = "Wi-Fi";
            qs_state_.wifi_nets = {
                { "Wi-Fi Utama", 92, true, true },
                { "Office 5G", 74, true, false },
                { "Guest Wi-Fi", 58, false, false },
            };
        }
        if (qs_state_.bt_devices.empty()) {
            qs_state_.bt_devices = {
                { "AirPods Pro", "AA:BB:CC:01", true, 88 },
                { "MX Master 3S", "AA:BB:CC:02", true, 64 },
                { "Keychron K2", "AA:BB:CC:03", false, -1 },
            };
            qs_state_.bt_connected_name = "AirPods Pro";
        }
    } else if (target == FlyoutTarget::NotificationsCalendar) {
        if (nc_state_.notifications.empty()) {
            nc_state_.notifications = {
                { "n1", "Gili OS", "Taskbar C++ Native Aktif", "Semua 40 modul & flyout berjalan langsung di DirectComposition.", "07:18" },
                { "n2", "Kalender", "Daily Standup", "Mulai dalam 15 menit di ruang rapat utama.", "07:05" },
            };
        }
    } else if (target == FlyoutTarget::Start) {
        start_state_.show_power_menu = false;
        start_state_.confirm_power.clear();
        start_state_.username = query_windows_username();
        if (start_state_.pinned_apps.empty()) {
            // Put real Windows 11 Taskbar pinned apps (including UWP/Store apps) first, then Start Menu apps
            std::vector<StartAppItem> merged;
            for (const auto& dock_app : enumerate_standalone_dock_apps()) {
                if (!dock_app.is_pinned) continue;
                merged.push_back({ dock_app.id, dock_app.name, dock_app.lnk_path, dock_app.target_path, dock_app.arguments });
            }
            auto scanned_start = scan_windows_start_apps(64);
            for (const auto& s : scanned_start) {
                bool dup = false;
                for (const auto& ex : merged) {
                    if (_stricmp(ex.name.c_str(), s.name.c_str()) == 0) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) merged.push_back(s);
                if (merged.size() >= 18) break;
            }
            if (!merged.empty()) {
                start_state_.pinned_apps = std::move(merged);
                if (search_state_.all_apps.empty()) {
                    search_state_.all_apps = std::move(scanned_start);
                }
            }
        }
        if (start_state_.recent_files.empty()) {
            start_state_.recent_files = scan_windows_recent_files(6);
        }
    } else if (target == FlyoutTarget::Search) {
        if (search_state_.all_apps.empty()) {
            search_state_.all_apps = scan_windows_start_apps(300);
        }
        if (search_state_.recent_files.empty()) {
            search_state_.recent_files = scan_windows_recent_files(10);
        }
        if (search_state_.history.empty()) {
            search_state_.history = { "Pengaturan Wi-Fi", "Visual Studio Code", "Terminal" };
        }
    }
}

void NativeFlyoutWindow::open(
    FlyoutTarget target,
    const std::string& module_id,
    const RectF* trigger_screen_css,
    const MonitorDescriptor& mon,
    const NavbarConfig& cfg,
    const GlassSurfacePalette& glass_pal
) {
    if (!hwnd_ || !dcomp_ || !dcomp_->is_ready()) return;

    if (target == FlyoutTarget::Start && last_win_key_toggle_qpc_ > 0) {
        double since_win_ms = static_cast<double>(query_qpc() - last_win_key_toggle_qpc_) / qpc_freq_ms_;
        if (since_win_ms >= 0.0 && since_win_ms < 220.0) {
            return;
        }
    }

    // 2nd click on the same trigger ALWAYS toggles closed (never re-opens from mousedown-dismiss race)
    if (visible_ && active_target_ == target && active_module_id_ == module_id) {
        if (!closing_) {
            close(true);
        }
        return;
    }
    if (last_dismissed_target_ == target && last_dismissed_module_id_ == module_id && last_dismissed_qpc_ > 0) {
        double since_ms = static_cast<double>(query_qpc() - last_dismissed_qpc_) / qpc_freq_ms_;
        POINT now_pt{};
        GetCursorPos(&now_pt);
        bool same_spot = (std::abs(now_pt.x - last_dismissed_cursor_.x) <= 44)
            && (std::abs(now_pt.y - last_dismissed_cursor_.y) <= 44);
        if (since_ms < 220.0 || (same_spot && since_ms < 450.0)) {
            last_dismissed_target_ = FlyoutTarget::None;
            last_dismissed_module_id_.clear();
            return;
        }
    }
    last_dismissed_target_ = FlyoutTarget::None;
    last_dismissed_module_id_.clear();

    // Allow GPU morph when switching between two different flyouts even if kDismissPollTimerId just started closing
    // on taskbar button mousedown (~60-150ms before DockWindow's WM_LBUTTONUP calls open()).
    const double since_close_ms = (last_dismissed_qpc_ > 0)
        ? (static_cast<double>(query_qpc() - last_dismissed_qpc_) / qpc_freq_ms_)
        : 9999.0;
    const bool recent_switch_dismiss = closing_ && visible_ && (since_close_ms >= 0.0 && since_close_ms < 250.0);
    const bool morph_switch = visible_ && (!closing_ || recent_switch_dismiss)
        && (active_target_ != target || active_module_id_ != module_id);
    const RectF prev_rect = morph_switch ? current_visual_screen_rect_css() : RectF{};
    if (recent_switch_dismiss) {
        closing_ = false;
        animating_ = false;
    }

    active_target_ = target;
    active_module_id_ = module_id;
    start_state_.show_power_menu = false;
    start_state_.confirm_power.clear();
    dragging_slider_cb_ = nullptr;
    if (hwnd_ && GetCapture() == hwnd_) ReleaseCapture();
    if (target == FlyoutTarget::CatalogModule && canonicalize_catalog_module_id(module_id) == "kalender_mini") {
        popover_state_.mini_cal_year = 0;
        popover_state_.mini_cal_month = 0;
        popover_state_.mini_cal_selected_day = 0;
        popover_state_.mini_cal_page = 0;
    }
    if (target == FlyoutTarget::CatalogModule && canonicalize_catalog_module_id(module_id) == "hitung_mundur") {
        popover_ensure_countdown_defaults(popover_state_);
        popover_state_.countdown_view_year = popover_state_.countdown_year;
        popover_state_.countdown_view_month = popover_state_.countdown_month;
        popover_state_.countdown_editing_title = false;
        popover_state_.countdown_caret_visible = true;
    }
    if (target == FlyoutTarget::CatalogModule && canonicalize_catalog_module_id(module_id) == "jadwal_kelas") {
        popover_state_.class_adding = false;
        popover_state_.class_active_field = 0;
        popover_state_.class_caret_visible = true;
    }
    start_state_.ctx_menu.visible = false;
    search_state_.ctx_menu.visible = false;
    active_mon_ = mon;
    has_last_trigger_ = (trigger_screen_css != nullptr);
    if (trigger_screen_css) last_trigger_css_ = *trigger_screen_css;
    cfg_ = cfg;
    glass_pal_ = glass_pal;
    scroll_y_ = 0.0f;
    hovered_id_.clear();
    pressed_id_.clear();
    dragging_slider_id_.clear();

    float dw = 360.0f;
    float dh = 420.0f;
    compute_current_target_size(target, module_id, dw, dh);
    placement_ = compute_target_placement(target, dw, dh, mon, trigger_screen_css);

    // Auto-adapt Liquid Glass flyout text to dark/light based on actual brightness behind the flyout
    if (cfg_.style == DockStyle::Liquid && glass_pal_.is_translucent) {
        float luma = sample_desktop_rect_luma(placement_.phys_x, placement_.phys_y, placement_.phys_w, placement_.phys_h);
        if (luma >= 0.0f) {
            bool light_bg = (luma >= 0.54f);
            glass_pal_.is_light = light_bg;
            glass_pal_.is_custom_light = light_bg;
        }
    }

    if (morph_switch) {
        ensure_surface_and_backdrop();
        render_content();
        visible_ = true;
        closing_ = false;
        {
            float post_w = placement_.log_w;
            float post_h = placement_.log_h;
            compute_current_target_size(target, module_id, post_w, post_h);
            if (std::abs(post_w - placement_.log_w) > 0.5f || std::abs(post_h - placement_.log_h) > 0.5f) {
                placement_ = compute_target_placement(target, post_w, post_h, mon, trigger_screen_css);
                ensure_surface_and_backdrop();
                render_content();
            }
        }
        start_morph_from(prev_rect, true);
    } else {
        morph_active_ = false;
        SetWindowPos(
            hwnd_, HWND_TOPMOST,
            placement_.phys_x, placement_.phys_y,
            placement_.phys_w, placement_.phys_h,
            SWP_NOACTIVATE
        );

        ensure_surface_and_backdrop();
        render_content();

        visible_ = true;
        closing_ = false;
        {
            float post_w = placement_.log_w;
            float post_h = placement_.log_h;
            compute_current_target_size(target, module_id, post_w, post_h);
            if (std::abs(post_w - placement_.log_w) > 0.5f || std::abs(post_h - placement_.log_h) > 0.5f) {
                placement_ = compute_target_placement(target, post_w, post_h, mon, trigger_screen_css);
                SetWindowPos(hwnd_, HWND_TOPMOST, placement_.phys_x, placement_.phys_y, placement_.phys_w, placement_.phys_h, SWP_NOACTIVATE);
                ensure_surface_and_backdrop();
                render_content();
            }
        }
        start_anim(false);
        ShowWindow(hwnd_, SW_SHOW);
    }
    win_key_down_in_wnd_ = false;
    win_key_interrupted_in_wnd_ = false;
    mouse_was_down_ = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);

    force_foreground_focus(hwnd_);
    notify_visibility(true, flyout_target_name(target, module_id));
    SetTimer(hwnd_, kDismissPollTimerId, 32, nullptr);
    SetTimer(hwnd_, kFocusTickTimerId, 1000, nullptr);
    if (target == FlyoutTarget::Search
        || (target == FlyoutTarget::CatalogModule
            && (canonicalize_catalog_module_id(module_id) == "hitung_mundur"
                || canonicalize_catalog_module_id(module_id) == "jadwal_kelas"))) {
        search_state_.caret_visible = true;
        popover_state_.countdown_caret_visible = true;
        popover_state_.class_caret_visible = true;
        SetTimer(hwnd_, kCaretBlinkTimerId, 530, nullptr);
    } else {
        KillTimer(hwnd_, kCaretBlinkTimerId);
    }
}

void NativeFlyoutWindow::close(bool animate) {
    if (!visible_ || closing_) return;
    win_key_down_in_wnd_ = false;
    win_key_interrupted_in_wnd_ = false;
    dragging_slider_id_.clear();
    dragging_slider_cb_ = nullptr;
    if (hwnd_ && GetCapture() == hwnd_) ReleaseCapture();
    start_state_.show_power_menu = false;
    start_state_.confirm_power.clear();
    start_state_.ctx_menu.visible = false;
    search_state_.ctx_menu.visible = false;
    last_dismissed_target_ = active_target_;
    last_dismissed_module_id_ = active_module_id_;
    last_dismissed_qpc_ = query_qpc();
    GetCursorPos(&last_dismissed_cursor_);
    notify_visibility(false, "");
    if (!animate) {
        finish_hide();
        return;
    }
    if (morph_active_) {
        finish_morph();
    }
    closing_ = true;
    start_anim(true);
}

void NativeFlyoutWindow::finish_hide() {
    if (active_target_ != FlyoutTarget::None && last_dismissed_target_ == FlyoutTarget::None) {
        last_dismissed_target_ = active_target_;
        last_dismissed_module_id_ = active_module_id_;
        last_dismissed_qpc_ = query_qpc();
        GetCursorPos(&last_dismissed_cursor_);
    }
    if (hwnd_) {
        KillTimer(hwnd_, kAnimTimerId);
        KillTimer(hwnd_, kDismissPollTimerId);
        if (!nc_state_.focus_running && !has_active_popover_timers(popover_state_)) {
            KillTimer(hwnd_, kFocusTickTimerId);
        }
        KillTimer(hwnd_, kCaretBlinkTimerId);
        KillTimer(hwnd_, kBackdropRefreshTimerId);
        ShowWindow(hwnd_, SW_HIDE);
    }
    visible_ = false;
    closing_ = false;
    animating_ = false;
    morph_active_ = false;
    win_key_down_in_wnd_ = false;
    win_key_interrupted_in_wnd_ = false;
    active_target_ = FlyoutTarget::None;
    active_module_id_.clear();
    dragging_slider_id_.clear();
    dragging_slider_cb_ = nullptr;
    notify_visibility(false, "");
    if (on_close_) on_close_();
}

void NativeFlyoutWindow::notify_visibility(bool open, const std::string& target) {
    const std::string next_target = open ? target : std::string();
    if (notified_visible_ == open && notified_target_ == next_target) {
        return;
    }
    notified_visible_ = open;
    notified_target_ = next_target;
    if (on_visibility_) {
        on_visibility_(open, next_target);
    }
}

void NativeFlyoutWindow::render_edge_refraction_mask() {
    if (!edge_mask_surface_ || !dcomp_ || !dcomp_->is_ready()) return;
    auto interop = edge_mask_surface_.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
    winrt::com_ptr<ID2D1DeviceContext> dc;
    POINT offset{};
    if (FAILED(interop->BeginDraw(nullptr, __uuidof(ID2D1DeviceContext), dc.put_void(), &offset)) || !dc) {
        return;
    }

    dc->SetDpi(96.0f * placement_.dpr, 96.0f * placement_.dpr);
    dc->SetTransform(D2D1::Matrix3x2F::Translation(
        static_cast<float>(offset.x) / placement_.dpr,
        static_cast<float>(offset.y) / placement_.dpr
    ));
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));

    const float w = placement_.log_w;
    const float h = placement_.log_h;
    const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(D2D1::RectF(0.5f, 0.5f, w - 0.5f, h - 0.5f), 24.0f, 24.0f);
    winrt::com_ptr<ID2D1RoundedRectangleGeometry> fill_geo;
    if (SUCCEEDED(dcomp_->d2d_factory()->CreateRoundedRectangleGeometry(rr, fill_geo.put())) && fill_geo) {
        winrt::com_ptr<ID2D1Layer> clip_layer;
        dc->CreateLayer(nullptr, clip_layer.put());
        dc->PushLayer(D2D1::LayerParameters(D2D1::RectF(0, 0, w, h), fill_geo.get()), clip_layer.get());

        struct Band { float sw; float alpha; };
        constexpr Band kBands[] = {
            { 14.0f, 0.14f },
            {  9.0f, 0.28f },
            {  5.5f, 0.52f },
            {  2.6f, 0.85f },
        };
        for (const auto& b : kBands) {
            winrt::com_ptr<ID2D1SolidColorBrush> br;
            if (SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, b.alpha), br.put())) && br) {
                dc->DrawRoundedRectangle(rr, br.get(), b.sw);
            }
        }
        dc->PopLayer();
    }
    interop->EndDraw();
}

void NativeFlyoutWindow::apply_backdrop_brushes() {
    if (!dcomp_ || !dcomp_->is_ready() || !backdrop_visual_) return;
    try {
        if (glass_pal_.use_native_blur) {
            // Pure 144Hz zero-capture DWM Liquid Glass: airy crystal blur (2.5..7.5px) + vibrant saturation + luminous edge refraction ring
            const float sigma = std::clamp(glass_pal_.effective_blur * 0.085f, 2.5f, 7.5f);
            if (std::abs(cached_blur_sigma_ - sigma) >= 0.05f || !blur_pair_[0] || !blur_pair_[1]) {
                float alt = sigma + 0.04f;
                blur_pair_[0] = dcomp_->create_gaussian_blur_brush(sigma, 1.46f);
                blur_pair_[1] = dcomp_->create_gaussian_blur_brush(alt, 1.46f);
                cached_blur_sigma_ = sigma;
                blur_phase_ = 0;
            }
            if (!edge_refract_pair_[0] || !edge_refract_pair_[1]) {
                edge_refract_pair_[0] = dcomp_->create_edge_refract_brush(1.8f);
                edge_refract_pair_[1] = dcomp_->create_edge_refract_brush(1.85f);
            }

            if (blur_pair_[blur_phase_]) {
                backdrop_visual_.Brush(blur_pair_[blur_phase_]);
            } else {
                backdrop_visual_.Brush(dcomp_->compositor().CreateHostBackdropBrush());
            }
            backdrop_visual_.IsVisible(true);

            if (edge_refract_visual_ && edge_composite_mask_ && edge_refract_pair_[blur_phase_]) {
                render_edge_refraction_mask();
                edge_composite_mask_.Source(edge_refract_pair_[blur_phase_]);
                edge_refract_visual_.Brush(edge_composite_mask_);
                edge_refract_visual_.Opacity(0.75f);
                edge_refract_visual_.IsVisible(true);
            }
            if (hwnd_) {
                SetTimer(hwnd_, kBackdropRefreshTimerId, 250, nullptr);
            }
        } else {
            backdrop_visual_.Brush(nullptr);
            backdrop_visual_.IsVisible(false);
            if (edge_refract_visual_) {
                edge_refract_visual_.Brush(nullptr);
                edge_refract_visual_.IsVisible(false);
            }
            if (hwnd_) {
                KillTimer(hwnd_, kBackdropRefreshTimerId);
            }
        }
    } catch (...) {
    }
}

void NativeFlyoutWindow::ensure_surface_and_backdrop() {
    if (!dcomp_ || !dcomp_->is_ready()) return;
    if (dcomp_->device_generation() != seen_device_gen_ || !root_visual_) {
        if (!reattach_dcomp_visuals()) return;
    }
    try {
        const float pw = static_cast<float>(placement_.phys_w);
        const float ph = static_cast<float>(placement_.phys_h);
        const float rad_px = 24.0f * placement_.dpr;

        root_visual_.Size(wfn::float2{ pw, ph });
        backdrop_visual_.Size(wfn::float2{ pw, ph });
        if (edge_refract_visual_) edge_refract_visual_.Size(wfn::float2{ pw, ph });
        content_visual_.Size(wfn::float2{ pw, ph });

        auto clip_geo = dcomp_->compositor().CreateRoundedRectangleGeometry();
        clip_geo.Size(wfn::float2{ pw, ph });
        clip_geo.CornerRadius(wfn::float2{ rad_px, rad_px });
        auto clip = dcomp_->compositor().CreateGeometricClip(clip_geo);
        backdrop_visual_.Clip(clip);
        if (edge_refract_visual_) edge_refract_visual_.Clip(clip);

        winrt::Windows::Foundation::Size sz{ pw, ph };
        drawing_surface_ = dcomp_->graphics_device().CreateDrawingSurface(
            sz,
            winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
            winrt::Windows::Graphics::DirectX::DirectXAlphaMode::Premultiplied
        );
        auto brush = dcomp_->compositor().CreateSurfaceBrush(drawing_surface_);
        brush.Stretch(wuc::CompositionStretch::Fill);
        content_visual_.Brush(brush);

        edge_mask_surface_ = dcomp_->graphics_device().CreateDrawingSurface(
            sz,
            winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
            winrt::Windows::Graphics::DirectX::DirectXAlphaMode::Premultiplied
        );
        edge_mask_brush_ = dcomp_->compositor().CreateSurfaceBrush(edge_mask_surface_);
        edge_mask_brush_.Stretch(wuc::CompositionStretch::Fill);
        edge_composite_mask_ = dcomp_->compositor().CreateMaskBrush();
        edge_composite_mask_.Mask(edge_mask_brush_);

        apply_backdrop_brushes();
    } catch (...) {
    }
}

void NativeFlyoutWindow::compute_current_target_size(
    FlyoutTarget target,
    const std::string& module_id,
    float& out_w,
    float& out_h
) const {
    if (target == FlyoutTarget::CatalogModule) {
        get_catalog_popover_size_for_state(canonicalize_catalog_module_id(module_id), popover_state_, out_w, out_h);
    } else if (target == FlyoutTarget::Start) {
        compute_start_flyout_size(cfg_.start_menu_style, out_w, out_h);
    } else if (target == FlyoutTarget::Search) {
        compute_search_flyout_size(cfg_.search_flyout_style, search_state_, out_w, out_h);
    } else if (target == FlyoutTarget::QuickSettings) {
        compute_quick_settings_flyout_size(cfg_.quick_settings_style, qs_state_, out_w, out_h);
    } else if (target == FlyoutTarget::Tray) {
        compute_tray_flyout_size(tray_state_, out_w, out_h);
    } else if (target == FlyoutTarget::Volume) {
        compute_volume_flyout_size(volume_state_, out_w, out_h);
    } else {
        get_flyout_default_size(target, module_id, qs_state_.has_media, out_w, out_h);
    }
}

FlyoutPlacement NativeFlyoutWindow::compute_target_placement(
    FlyoutTarget target,
    float desired_w,
    float desired_h,
    const MonitorDescriptor& mon,
    const RectF* trigger_screen_css
) const {
    const float dpr = std::max(1.0f, mon.dpi_scale);
    float left = static_cast<float>(mon.work_area.left) / dpr;
    float top = static_cast<float>(mon.work_area.top) / dpr;
    float right = static_cast<float>(mon.work_area.right) / dpr;
    float bottom = static_cast<float>(mon.work_area.bottom) / dpr;

    const float mon_left = static_cast<float>(mon.bounds.left) / dpr;
    const float mon_top = static_cast<float>(mon.bounds.top) / dpr;
    const float mon_right = static_cast<float>(mon.bounds.right) / dpr;
    const float mon_bottom = static_cast<float>(mon.bounds.bottom) / dpr;

    // Reserve actual Gili Taskbar thickness + edge gap; compute_flyout_placement adds the 12px visual margin
    const bool center_win11 = (target == FlyoutTarget::Start || target == FlyoutTarget::Search);
    const float bar_thickness = std::clamp(cfg_.taskbar_height, 36.0f, 64.0f);
    const float edge_offset = cfg_.is_edge_flush() ? 0.0f : std::max(0.0f, cfg_.distance_from_edge);
    const float bar_extent = edge_offset + bar_thickness;

    if (mon_right > mon_left && mon_bottom > mon_top) {
        if (cfg_.position == DockPosition::Bottom) {
            float dock_top = mon_bottom - bar_extent;
            if (dock_top > top + 180.0f) bottom = std::min(bottom, dock_top);
        } else if (cfg_.position == DockPosition::Top) {
            float dock_bottom = mon_top + bar_extent;
            if (bottom > dock_bottom + 180.0f) top = std::max(top, dock_bottom);
        } else if (cfg_.position == DockPosition::Left) {
            float dock_right = mon_left + bar_extent;
            if (right > dock_right + 220.0f) left = std::max(left, dock_right);
        } else if (cfg_.position == DockPosition::Right) {
            float dock_left = mon_right - bar_extent;
            if (dock_left > left + 220.0f) right = std::min(right, dock_left);
        }
    }

    RectF work_css{ left, top, std::max(200.0f, right - left), std::max(160.0f, bottom - top) };

    // Center Start & all Search flyout styles neatly adjacent to the taskbar
    const RectF* effective_trigger = center_win11 ? nullptr : trigger_screen_css;
    return compute_flyout_placement(cfg_.position, desired_w, desired_h, work_css, effective_trigger, dpr);
}

void NativeFlyoutWindow::sync_dynamic_flyout_size() {
    if (!hwnd_ || !visible_ || closing_ || active_target_ == FlyoutTarget::None) return;
    float dw = placement_.log_w;
    float dh = placement_.log_h;
    compute_current_target_size(active_target_, active_module_id_, dw, dh);

    FlyoutPlacement next = compute_target_placement(
        active_target_, dw, dh, active_mon_,
        has_last_trigger_ ? &last_trigger_css_ : nullptr
    );
    const bool size_changed = (std::abs(next.log_w - placement_.log_w) > 0.5f
        || std::abs(next.log_h - placement_.log_h) > 0.5f);
    const bool pos_changed = (next.phys_x != placement_.phys_x || next.phys_y != placement_.phys_y);
    if (!size_changed && !pos_changed) return;

    const RectF prev_rect = current_visual_screen_rect_css();
    placement_ = next;
    if (size_changed) {
        ensure_surface_and_backdrop();
    }
    render_content();
    start_morph_from(prev_rect, false);
}

void NativeFlyoutWindow::render_content() {
    if (!dcomp_ || !dcomp_->is_ready()) return;
    if (dcomp_->device_generation() != seen_device_gen_ || !drawing_surface_) {
        ensure_surface_and_backdrop();
    }
    if (!drawing_surface_) return;
    auto interop = drawing_surface_.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
    winrt::com_ptr<ID2D1DeviceContext> dc;
    POINT offset{};
    HRESULT bhr = interop->BeginDraw(nullptr, __uuidof(ID2D1DeviceContext), dc.put_void(), &offset);
    if (FAILED(bhr) || !dc) {
        if (dcomp_->check_and_recover_device_lost(bhr)) {
            reattach_dcomp_visuals();
            ensure_surface_and_backdrop();
        }
        return;
    }

    dc->SetDpi(96.0f * placement_.dpr, 96.0f * placement_.dpr);
    dc->SetTransform(D2D1::Matrix3x2F::Translation(
        static_cast<float>(offset.x) / placement_.dpr,
        static_cast<float>(offset.y) / placement_.dpr
    ));
    dc->Clear(D2D1::ColorF(0, 0, 0, 0));

    FlyoutPalette fpal = build_flyout_palette(cfg_, glass_pal_);
    flyout_draw_shell_surface(
        dc.get(), dcomp_->d2d_factory(),
        placement_.log_w, placement_.log_h, 24.0f,
        cfg_, glass_pal_, fpal
    );

    FlyoutDrawCtx ctx{};
    ctx.dc = dc.get();
    ctx.factory = dcomp_->d2d_factory();
    ctx.dwrite = dcomp_->dwrite_factory();
    ctx.round_stroke = round_stroke_.get();
    ctx.icon_cache = &icon_cache_;
    ctx.pal = fpal;
    ctx.width = placement_.log_w;
    ctx.height = placement_.log_h;
    ctx.scroll_y = scroll_y_;
    ctx.hovered_id = hovered_id_;
    ctx.pressed_id = pressed_id_;
    ctx.text_cache = &text_cache_;

    controls_.clear();
    auto dispatch_act = [this](const FlyoutActionEvent& ev) {
        // Apply immediate standalone Windows master volume only when not piped (Rust handles WASAPI async when piped)
        if (!piped_mode_) {
            if ((ev.target == "volume" || ev.target == "quickSettings") && ev.action == "set_master_volume") {
                set_live_windows_master_volume_standalone(static_cast<float>(ev.value), false, false);
            } else if ((ev.target == "volume" || ev.target == "quickSettings") && ev.action == "set_master_mute") {
                const float cur_vol = (ev.target == "quickSettings") ? qs_state_.master_volume : volume_state_.master_volume;
                set_live_windows_master_volume_standalone(cur_vol, true, ev.flag);
            }
        }
        if ((ev.target == "volume" || ev.target == "quickSettings") && on_snapshot_
            && (ev.action == "set_master_volume" || ev.action == "set_master_mute"
                || ev.action == "set_app_volume" || ev.action == "set_app_mute")) {
            if (ev.target == "quickSettings") {
                volume_state_.master_volume = qs_state_.master_volume;
                volume_state_.master_muted = qs_state_.master_muted;
            } else {
                qs_state_.master_volume = volume_state_.master_volume;
                qs_state_.master_muted = volume_state_.master_muted;
            }
            popover_state_.master_volume = volume_state_.master_volume;
            popover_state_.master_muted = volume_state_.master_muted;
            popover_state_.audio_sessions = volume_state_.sessions;
            auto ms = popover_build_mixer_snapshot(volume_state_.master_volume, volume_state_.master_muted, volume_state_.sessions);
            popover_state_.live_snapshots["mixer_suara"] = ms;
            on_snapshot_(ms);
        }
        if (ev.action == "set_module_view" && !ev.id.empty()) {
            const std::string cid = canonicalize_catalog_module_id(ev.id);
            const std::string next_view = (ev.extra == "full") ? "full" : "compact";
            popover_state_.active_module_view = next_view;
            for (auto& m : cfg_.modules) {
                if (canonicalize_catalog_module_id(m.id) == cid) {
                    m.view = next_view;
                }
            }
        }
        if (on_action_) on_action_(ev);
    };
    auto close_fn = [this]() { close(true); };

    if (active_target_ == FlyoutTarget::Tray) {
        max_scroll_y_ = draw_tray_flyout(ctx, tray_state_, controls_, dispatch_act, close_fn);
    } else if (active_target_ == FlyoutTarget::Volume) {
        max_scroll_y_ = draw_volume_flyout(ctx, volume_state_, controls_, dispatch_act, [this]() { switch_target_in_place(FlyoutTarget::QuickSettings); });
    } else if (active_target_ == FlyoutTarget::QuickSettings) {
        max_scroll_y_ = draw_quick_settings_flyout(ctx, qs_state_, cfg_.quick_settings_style, controls_, dispatch_act, [this]() { switch_target_in_place(FlyoutTarget::Volume); }, close_fn);
    } else if (active_target_ == FlyoutTarget::NotificationsCalendar) {
        max_scroll_y_ = draw_notif_calendar_flyout(ctx, nc_state_, controls_, dispatch_act, close_fn);
    } else if (active_target_ == FlyoutTarget::Start) {
        max_scroll_y_ = draw_start_flyout(
            ctx, start_state_, cfg_.start_menu_style, controls_, dispatch_act,
            [this](const std::string& tab, const std::string& q) { switch_to_search(tab, q); },
            close_fn
        );
    } else if (active_target_ == FlyoutTarget::Search) {
        max_scroll_y_ = draw_search_flyout(ctx, search_state_, cfg_.search_flyout_style, controls_, dispatch_act, close_fn);
    } else if (active_target_ == FlyoutTarget::CatalogModule) {
        const std::string active_cid = canonicalize_catalog_module_id(active_module_id_);
        popover_state_.active_module_view = "compact";
        for (const auto& m : cfg_.modules) {
            if (canonicalize_catalog_module_id(m.id) == active_cid) {
                popover_state_.active_module_view = (m.view == "full") ? "full" : "compact";
                break;
            }
        }
        auto emit_snap = [this](const ModuleSnapshot& s) {
            const std::string cid = canonicalize_catalog_module_id(s.id);
            popover_state_.live_snapshots[cid] = s;
            if (on_snapshot_) on_snapshot_(s);
            if ((cid == "jadwal_kelas" || cid == "hitung_mundur") && on_close_) {
                on_close_();
            }
        };
        max_scroll_y_ = draw_catalog_module_popover(
            active_module_id_, ctx, popover_state_, controls_, dispatch_act, emit_snap, close_fn
        );
    } else {
        max_scroll_y_ = 0.0f;
        flyout_draw_text(ctx, "Gili Native Flyout", D2D1::RectF(16, 16, ctx.width - 16, ctx.height - 16), 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD, fpal.text, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    const float clamped_scroll = std::clamp(scroll_y_, 0.0f, max_scroll_y_);
    const bool scroll_clamped = std::abs(clamped_scroll - scroll_y_) > 0.5f;
    scroll_y_ = clamped_scroll;
    HRESULT ehr = interop->EndDraw();
    if (FAILED(ehr) && dcomp_->check_and_recover_device_lost(ehr)) {
        reattach_dcomp_visuals();
        ensure_surface_and_backdrop();
        return;
    }
    if (scroll_clamped) {
        render_content();
    }
}

void NativeFlyoutWindow::start_anim(bool is_exit) {
    morph_active_ = false;
    if (content_visual_) content_visual_.Opacity(1.0f);
    anim_start_qpc_ = query_qpc();
    animating_ = true;
    apply_anim_frame();
    if (hwnd_) {
        SetTimer(hwnd_, kAnimTimerId, 7, nullptr); // ~144Hz GPU transform updates
    }
    (void)is_exit;
}

RectF NativeFlyoutWindow::current_visual_screen_rect_css() const {
    if (!morph_active_) {
        return RectF{ placement_.log_x, placement_.log_y, placement_.log_w, placement_.log_h };
    }
    const float elapsed_ms = static_cast<float>(static_cast<double>(query_qpc() - morph_start_qpc_) / qpc_freq_ms_);
    const float raw_t = std::clamp(elapsed_ms / std::max(1.0f, morph_duration_ms_), 0.0f, 1.0f);
    const float e = ease_dock_out(raw_t);
    auto lerpf = [](float a, float b, float t) { return a + (b - a) * t; };
    return RectF{
        lerpf(morph_from_css_.x, morph_to_css_.x, e),
        lerpf(morph_from_css_.y, morph_to_css_.y, e),
        lerpf(morph_from_css_.width, morph_to_css_.width, e),
        lerpf(morph_from_css_.height, morph_to_css_.height, e)
    };
}

void NativeFlyoutWindow::start_morph_from(const RectF& from_screen_css, bool fade_content) {
    if (!hwnd_ || !root_visual_) return;
    const RectF to{ placement_.log_x, placement_.log_y, placement_.log_w, placement_.log_h };

    // Clamp excessive cross-monitor slide travel so the morph union HWND stays nimble
    RectF from = from_screen_css;
    if (from.width < 10.0f || from.height < 10.0f) {
        from = to;
    } else {
        float dx = from.x - to.x;
        float dy = from.y - to.y;
        if (std::abs(dx) > 320.0f) from.x = to.x + std::clamp(dx, -260.0f, 260.0f);
        if (std::abs(dy) > 260.0f) from.y = to.y + std::clamp(dy, -200.0f, 200.0f);
    }

    const bool same_rect = (std::abs(from.x - to.x) < 1.0f
        && std::abs(from.y - to.y) < 1.0f
        && std::abs(from.width - to.width) < 1.0f
        && std::abs(from.height - to.height) < 1.0f);
    if (same_rect && !fade_content) {
        finish_morph();
        return;
    }

    const float u_left = std::floor(std::min(from.x, to.x));
    const float u_top = std::floor(std::min(from.y, to.y));
    const float u_right = std::ceil(std::max(from.x + from.width, to.x + to.width));
    const float u_bottom = std::ceil(std::max(from.y + from.height, to.y + to.height));

    morph_from_css_ = from;
    morph_to_css_ = to;
    morph_union_css_ = RectF{ u_left, u_top, std::max(1.0f, u_right - u_left), std::max(1.0f, u_bottom - u_top) };
    morph_fade_content_ = fade_content;
    morph_duration_ms_ = cfg_.genie_animation ? 240.0f : 135.0f;
    morph_start_qpc_ = query_qpc();
    morph_active_ = true;
    animating_ = false;

    const float dpr = std::max(1.0f, placement_.dpr);
    SetWindowPos(
        hwnd_, HWND_TOPMOST,
        static_cast<int>(std::round(morph_union_css_.x * dpr)),
        static_cast<int>(std::round(morph_union_css_.y * dpr)),
        std::max(1, static_cast<int>(std::round(morph_union_css_.width * dpr))),
        std::max(1, static_cast<int>(std::round(morph_union_css_.height * dpr))),
        SWP_NOACTIVATE
    );
    apply_morph_frame();
    SetTimer(hwnd_, kAnimTimerId, 7, nullptr);
}

void NativeFlyoutWindow::apply_morph_frame() {
    if (!root_visual_ || !morph_active_) return;
    const float elapsed_ms = static_cast<float>(static_cast<double>(query_qpc() - morph_start_qpc_) / qpc_freq_ms_);
    const float raw_t = std::clamp(elapsed_ms / std::max(1.0f, morph_duration_ms_), 0.0f, 1.0f);
    const float e = ease_dock_out(raw_t);
    auto lerpf = [](float a, float b, float t) { return a + (b - a) * t; };

    const float cur_x = lerpf(morph_from_css_.x, morph_to_css_.x, e);
    const float cur_y = lerpf(morph_from_css_.y, morph_to_css_.y, e);
    const float cur_w = lerpf(morph_from_css_.width, morph_to_css_.width, e);
    const float cur_h = lerpf(morph_from_css_.height, morph_to_css_.height, e);
    morph_cur_css_ = RectF{ cur_x, cur_y, cur_w, cur_h };

    const float dpr = std::max(1.0f, placement_.dpr);
    const float sx = std::max(0.05f, cur_w / std::max(1.0f, morph_to_css_.width));
    const float sy = std::max(0.05f, cur_h / std::max(1.0f, morph_to_css_.height));

    root_visual_.CenterPoint(wfn::float3{ 0.0f, 0.0f, 0.0f });
    root_visual_.Scale(wfn::float3{ sx, sy, 1.0f });
    root_visual_.Offset(wfn::float3{
        (cur_x - morph_union_css_.x) * dpr,
        (cur_y - morph_union_css_.y) * dpr,
        0.0f
    });
    root_visual_.Opacity(1.0f);

    if (content_visual_) {
        if (morph_fade_content_) {
            float cf = std::clamp((raw_t - 0.08f) / 0.52f, 0.25f, 1.0f);
            content_visual_.Opacity(cf);
        } else {
            content_visual_.Opacity(1.0f);
        }
    }

    if (raw_t >= 1.0f) {
        finish_morph();
    }
}

void NativeFlyoutWindow::finish_morph() {
    morph_active_ = false;
    if (hwnd_ && !animating_) {
        KillTimer(hwnd_, kAnimTimerId);
    }
    if (hwnd_) {
        SetWindowPos(
            hwnd_, HWND_TOPMOST,
            placement_.phys_x, placement_.phys_y,
            placement_.phys_w, placement_.phys_h,
            SWP_NOACTIVATE
        );
    }
    if (root_visual_) {
        root_visual_.CenterPoint(wfn::float3{ 0.0f, 0.0f, 0.0f });
        root_visual_.Scale(wfn::float3{ 1.0f, 1.0f, 1.0f });
        root_visual_.Offset(wfn::float3{ 0.0f, 0.0f, 0.0f });
        root_visual_.Opacity(1.0f);
    }
    if (content_visual_) {
        content_visual_.Opacity(1.0f);
    }
}

void NativeFlyoutWindow::client_to_content_css(LPARAM lp, float& out_x, float& out_y) const {
    const float dpr = std::max(1.0f, placement_.dpr);
    out_x = static_cast<float>(static_cast<short>(LOWORD(lp))) / dpr;
    out_y = static_cast<float>(static_cast<short>(HIWORD(lp))) / dpr;
    if (morph_active_) {
        const float sx = std::max(0.05f, morph_cur_css_.width / std::max(1.0f, morph_to_css_.width));
        const float sy = std::max(0.05f, morph_cur_css_.height / std::max(1.0f, morph_to_css_.height));
        out_x = (out_x - (morph_cur_css_.x - morph_union_css_.x)) / sx;
        out_y = (out_y - (morph_cur_css_.y - morph_union_css_.y)) / sy;
    }
}

void NativeFlyoutWindow::apply_anim_frame() {
    if (!root_visual_) return;
    const float elapsed_ms = static_cast<float>(static_cast<double>(query_qpc() - anim_start_qpc_) / qpc_freq_ms_);
    const bool use_genie = cfg_.genie_animation;
    bool finished = false;
    FlyoutAnimSample s = evaluate_flyout_animation(elapsed_ms, closing_, use_genie, cfg_.position, &finished);

    const float cx = use_genie ? (placement_.origin_x * placement_.dpr) : (placement_.phys_w * 0.5f);
    const float cy = use_genie ? (placement_.origin_y * placement_.dpr) : (placement_.phys_h * 0.5f);

    root_visual_.CenterPoint(wfn::float3{ cx, cy, 0.0f });
    root_visual_.Scale(wfn::float3{ s.scale_x, s.scale_y, 1.0f });
    root_visual_.Offset(wfn::float3{ s.tx_css * placement_.dpr, s.ty_css * placement_.dpr, 0.0f });
    root_visual_.Opacity(s.opacity);

    if (finished) {
        animating_ = false;
        if (hwnd_) KillTimer(hwnd_, kAnimTimerId);
        if (closing_) {
            finish_hide();
        }
    }
}

int NativeFlyoutWindow::hit_test_control(float css_x, float css_y) const {
    for (size_t i = 0; i < controls_.size(); ++i) {
        const auto& r = controls_[i].rect;
        if (css_x >= r.x && css_x <= r.x + r.width && css_y >= r.y && css_y <= r.y + r.height) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void NativeFlyoutWindow::update_hover(float css_x, float css_y) {
    int idx = hit_test_control(css_x, css_y);
    std::string next = (idx >= 0) ? controls_[static_cast<size_t>(idx)].id : std::string();
    if (next != hovered_id_) {
        hovered_id_ = next;
        // Only auto-preview hovered results in split-pane styles; Spotlight/Compact put action buttons in a bottom footer
        // where crossing lower rows on the way down would hijack selected_index before clicking Open/Folder/Admin.
        const bool has_side_preview = (cfg_.search_flyout_style == SearchFlyoutStyle::Panel
            || cfg_.search_flyout_style == SearchFlyoutStyle::SpotlightSplit);
        if (active_target_ == FlyoutTarget::Search && has_side_preview && next.rfind("search_res_", 0) == 0) {
            try {
                search_state_.selected_index = std::stoi(next.substr(11));
            } catch (...) {
            }
        }
        render_content();
    }
}

LRESULT CALLBACK NativeFlyoutWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    NativeFlyoutWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<NativeFlyoutWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<NativeFlyoutWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) {
        return crash_guard_wndproc("NativeFlyoutWindow", hwnd, msg, wp, lp, [&]() {
            return self->handle_message(hwnd, msg, wp, lp);
        });
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT NativeFlyoutWindow::handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_TIMER:
            if (wp == kAnimTimerId) {
                if (morph_active_) {
                    apply_morph_frame();
                    return 0;
                }
                if (animating_) {
                    apply_anim_frame();
                    return 0;
                }
            }
            if (wp == kBackdropRefreshTimerId && visible_ && !closing_ && glass_pal_.use_native_blur) {
                blur_phase_ = 1 - blur_phase_;
                if (backdrop_visual_ && blur_pair_[blur_phase_]) {
                    backdrop_visual_.Brush(blur_pair_[blur_phase_]);
                }
                if (edge_refract_visual_ && edge_composite_mask_ && edge_refract_pair_[blur_phase_]) {
                    edge_composite_mask_.Source(edge_refract_pair_[blur_phase_]);
                }
                return 0;
            }
            if (wp == kCaretBlinkTimerId && visible_) {
                if (active_target_ == FlyoutTarget::Search) {
                    search_state_.caret_visible = !search_state_.caret_visible;
                    render_content();
                    return 0;
                }
                if (active_target_ == FlyoutTarget::CatalogModule
                    && canonicalize_catalog_module_id(active_module_id_) == "hitung_mundur"
                    && popover_state_.countdown_editing_title) {
                    popover_state_.countdown_caret_visible = !popover_state_.countdown_caret_visible;
                    render_content();
                    return 0;
                }
                if (active_target_ == FlyoutTarget::CatalogModule
                    && canonicalize_catalog_module_id(active_module_id_) == "jadwal_kelas"
                    && popover_state_.class_adding) {
                    popover_state_.class_caret_visible = !popover_state_.class_caret_visible;
                    render_content();
                    return 0;
                }
            }
            if (wp == kFocusTickTimerId) {
                bool need_redraw = false;
                if (nc_state_.focus_running) {
                    if (nc_state_.focus_seconds_left > 0) {
                        --nc_state_.focus_seconds_left;
                    } else {
                        nc_state_.focus_running = false;
                        nc_state_.dnd_active = false;
                        if (on_action_) {
                            on_action_({ "notificationsCalendar", "toggle_focus_session", "", "", static_cast<double>(nc_state_.focus_minutes), false, 0, 0 });
                        }
                    }
                    if (visible_ && active_target_ == FlyoutTarget::NotificationsCalendar) need_redraw = true;
                }
                auto emit_snap = [this](const ModuleSnapshot& s) {
                    popover_state_.live_snapshots[canonicalize_catalog_module_id(s.id)] = s;
                    if (on_snapshot_) on_snapshot_(s);
                };
                if (tick_catalog_popover_timers(popover_state_, emit_snap, piped_mode_, on_action_) && visible_ && active_target_ == FlyoutTarget::CatalogModule) {
                    need_redraw = true;
                }
                if (visible_ && active_target_ == FlyoutTarget::CatalogModule) {
                    std::string cid = canonicalize_catalog_module_id(active_module_id_);
                    if (cid == "jam_dunia" || cid == "progres_hari" || cid == "waktu_sholat" || cid == "hitung_mundur") {
                        need_redraw = true;
                    }
                }
                if (need_redraw) render_content();
                return 0;
            }
            if (wp == kDismissPollTimerId && visible_ && !closing_) {
                bool ldown = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
                bool rdown = ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
                bool any_down = ldown || rdown;
                if (any_down && !mouse_was_down_ && dragging_slider_id_.empty()) {
                    POINT pt{};
                    GetCursorPos(&pt);
                    RECT wr{};
                    GetWindowRect(hwnd, &wr);
                    if (!PtInRect(&wr, pt)) {
                        close(true);
                    }
                }
                mouse_was_down_ = any_down;
                return 0;
            }
            break;

        case WM_CHAR: {
            wchar_t ch = static_cast<wchar_t>(wp);
            if (active_target_ == FlyoutTarget::Start) {
                if (ch >= 0x20 && ch != 0x7F) {
                    switch_to_search("all", utf16_char_to_utf8(ch));
                    return 0;
                }
            } else if (active_target_ == FlyoutTarget::Search) {
                if (ch == 0x08) {
                    search_state_.ctx_menu.visible = false;
                    pop_utf8_codepoint(search_state_.query);
                    search_state_.selected_index = 0;
                    search_state_.caret_visible = true;
                    scroll_y_ = 0.0f;
                    sync_dynamic_flyout_size();
                    render_content();
                    return 0;
                }
                if (ch >= 0x20 && ch != 0x7F && search_state_.query.size() < 120) {
                    search_state_.ctx_menu.visible = false;
                    search_state_.query += utf16_char_to_utf8(ch);
                    search_state_.selected_index = 0;
                    search_state_.caret_visible = true;
                    scroll_y_ = 0.0f;
                    sync_dynamic_flyout_size();
                    render_content();
                    return 0;
                }
            } else if (active_target_ == FlyoutTarget::CatalogModule
                && canonicalize_catalog_module_id(active_module_id_) == "catat_cepat") {
                bool note_changed = false;
                if (ch == 0x08) {
                    pop_utf8_codepoint(popover_state_.quick_note);
                    note_changed = true;
                } else if (ch == '\r') {
                    if (popover_state_.quick_note.size() < 400) {
                        popover_state_.quick_note.push_back('\n');
                        note_changed = true;
                    }
                } else if (ch >= 0x20 && ch != 0x7F && popover_state_.quick_note.size() < 400) {
                    popover_state_.quick_note += utf16_char_to_utf8(ch);
                    note_changed = true;
                }
                if (note_changed) {
                    ModuleSnapshot ns = make_default_module_snapshot("catat_cepat");
                    size_t nl = popover_state_.quick_note.find('\n');
                    std::string first_line = (nl != std::string::npos) ? popover_state_.quick_note.substr(0, nl) : popover_state_.quick_note;
                    truncate_utf8_bytes(first_line, 24);
                    ns.primary_text = first_line.empty() ? "Catat cepat" : first_line;
                    ns.secondary_text = popover_state_.quick_note.empty() ? "0" : "1";
                    popover_state_.live_snapshots["catat_cepat"] = ns;
                    if (on_snapshot_) on_snapshot_(ns);
                    if (on_action_) {
                        on_action_({ "module:catat_cepat", "update_note", "", popover_state_.quick_note, 0.0, false, 0, 0 });
                    }
                    render_content();
                    return 0;
                }
            } else if (active_target_ == FlyoutTarget::CatalogModule
                && canonicalize_catalog_module_id(active_module_id_) == "hitung_mundur") {
                bool title_changed = false;
                if (ch == '\r') {
                    popover_state_.countdown_editing_title = false;
                    render_content();
                    return 0;
                } else if (ch == 0x08) {
                    popover_state_.countdown_editing_title = true;
                    pop_utf8_codepoint(popover_state_.countdown_title);
                    title_changed = true;
                } else if (ch >= 0x20 && ch != 0x7F && popover_state_.countdown_title.size() < 36) {
                    popover_state_.countdown_editing_title = true;
                    popover_state_.countdown_title += utf16_char_to_utf8(ch);
                    title_changed = true;
                }
                if (title_changed) {
                    popover_state_.countdown_caret_visible = true;
                    ModuleSnapshot cs = popover_build_countdown_snapshot(popover_state_);
                    popover_state_.live_snapshots["hitung_mundur"] = cs;
                    if (on_snapshot_) on_snapshot_(cs);
                    render_content();
                    return 0;
                }
            } else if (active_target_ == FlyoutTarget::CatalogModule
                && canonicalize_catalog_module_id(active_module_id_) == "jadwal_kelas"
                && popover_state_.class_adding) {
                std::string* target_field = &popover_state_.class_input_subject;
                size_t max_len = 40;
                if (popover_state_.class_active_field == 1) {
                    target_field = &popover_state_.class_input_time;
                    max_len = 22;
                } else if (popover_state_.class_active_field == 2) {
                    target_field = &popover_state_.class_input_room;
                    max_len = 22;
                }
                if (ch == '\r') {
                    if (popover_state_.class_active_field < 2) {
                        ++popover_state_.class_active_field;
                        popover_state_.class_caret_visible = true;
                        render_content();
                    } else if (popover_commit_class_input(popover_state_)) {
                        ModuleSnapshot cs = popover_build_class_schedule_snapshot(popover_state_);
                        popover_state_.live_snapshots["jadwal_kelas"] = cs;
                        if (on_snapshot_) on_snapshot_(cs);
                        if (on_close_) on_close_();
                        sync_dynamic_flyout_size();
                        render_content();
                    } else {
                        render_content();
                    }
                    return 0;
                } else if (ch == 0x08) {
                    pop_utf8_codepoint(*target_field);
                    popover_state_.class_caret_visible = true;
                    render_content();
                    return 0;
                } else if (ch >= 0x20 && ch != 0x7F && target_field->size() < max_len) {
                    *target_field += utf16_char_to_utf8(ch);
                    popover_state_.class_caret_visible = true;
                    render_content();
                    return 0;
                }
            }
            break;
        }

        case WM_SYSCOMMAND:
            if (((wp & 0xFFF0) == SC_TASKLIST) && cfg_.use_gili_start && visible_ && !closing_) {
                win_key_down_in_wnd_ = false;
                win_key_interrupted_in_wnd_ = false;
                last_win_key_toggle_qpc_ = query_qpc();
                if (active_target_ == FlyoutTarget::Start) {
                    close(true);
                } else {
                    switch_target_in_place(FlyoutTarget::Start);
                }
                return 0;
            }
            break;

        case WM_SYSKEYDOWN:
        case WM_KEYDOWN:
            if (wp == VK_LWIN || wp == VK_RWIN) {
                if (cfg_.use_gili_start && visible_ && !closing_) {
                    const bool extra_mod = ((GetKeyState(VK_CONTROL) & 0x8000) != 0)
                        || ((GetKeyState(VK_MENU) & 0x8000) != 0)
                        || ((GetKeyState(VK_SHIFT) & 0x8000) != 0);
                    if (!win_key_down_in_wnd_) {
                        win_key_down_in_wnd_ = true;
                        win_key_interrupted_in_wnd_ = extra_mod;
                        if (!extra_mod) {
                            send_win_mask_tap();
                        }
                    } else if (extra_mod) {
                        win_key_interrupted_in_wnd_ = true;
                    }
                    return 0;
                }
                break;
            }
            if (win_key_down_in_wnd_ && !is_ignorable_win_combo_vk(wp)) {
                win_key_interrupted_in_wnd_ = true;
            }
            if (msg == WM_SYSKEYDOWN) {
                break;
            }
            if (wp == VK_ESCAPE) {
                if (active_target_ == FlyoutTarget::Start && start_state_.ctx_menu.visible) {
                    start_state_.ctx_menu.visible = false;
                    render_content();
                    return 0;
                }
                if (active_target_ == FlyoutTarget::Search && search_state_.ctx_menu.visible) {
                    search_state_.ctx_menu.visible = false;
                    render_content();
                    return 0;
                }
                if (active_target_ == FlyoutTarget::CatalogModule
                    && canonicalize_catalog_module_id(active_module_id_) == "hitung_mundur"
                    && popover_state_.countdown_editing_title) {
                    popover_state_.countdown_editing_title = false;
                    render_content();
                    return 0;
                }
                if (active_target_ == FlyoutTarget::CatalogModule
                    && canonicalize_catalog_module_id(active_module_id_) == "jadwal_kelas"
                    && popover_state_.class_adding) {
                    popover_state_.class_adding = false;
                    sync_dynamic_flyout_size();
                    render_content();
                    return 0;
                }
                if (active_target_ == FlyoutTarget::Start && start_state_.show_power_menu) {
                    start_state_.show_power_menu = false;
                    start_state_.confirm_power.clear();
                    render_content();
                    return 0;
                }
                close(true);
                return 0;
            }
            if (wp == VK_TAB
                && active_target_ == FlyoutTarget::CatalogModule
                && canonicalize_catalog_module_id(active_module_id_) == "jadwal_kelas"
                && popover_state_.class_adding) {
                bool shift = ((GetKeyState(VK_SHIFT) & 0x8000) != 0);
                popover_state_.class_active_field = (popover_state_.class_active_field + (shift ? 2 : 1)) % 3;
                popover_state_.class_caret_visible = true;
                render_content();
                return 0;
            }
            if (active_target_ == FlyoutTarget::CatalogModule
                && canonicalize_catalog_module_id(active_module_id_) == "jadwal_kelas"
                && popover_state_.class_adding
                && ((GetKeyState(VK_CONTROL) & 0x8000) != 0) && wp == 'V') {
                std::string clip = read_clipboard_utf8(hwnd);
                for (char& c : clip) {
                    if (c == '\r' || c == '\n' || c == '\t') c = ' ';
                }
                if (!clip.empty()) {
                    std::string* field = &popover_state_.class_input_subject;
                    size_t max_len = 40;
                    if (popover_state_.class_active_field == 1) {
                        field = &popover_state_.class_input_time;
                        max_len = 22;
                    } else if (popover_state_.class_active_field == 2) {
                        field = &popover_state_.class_input_room;
                        max_len = 22;
                    }
                    *field += clip;
                    truncate_utf8_bytes(*field, max_len);
                    popover_state_.class_caret_visible = true;
                    render_content();
                }
                return 0;
            }
            if (active_target_ == FlyoutTarget::Start) {
                bool ctrl = ((GetKeyState(VK_CONTROL) & 0x8000) != 0);
                if (ctrl && wp == 'V') {
                    std::string clip = read_clipboard_utf8(hwnd);
                    if (!clip.empty()) {
                        switch_to_search("all", clip);
                    }
                    return 0;
                }
            }
            if (active_target_ == FlyoutTarget::Search) {
                bool ctrl = ((GetKeyState(VK_CONTROL) & 0x8000) != 0);
                if (ctrl && wp == 'V') {
                    std::string clip = read_clipboard_utf8(hwnd);
                    if (!clip.empty()) {
                        search_state_.ctx_menu.visible = false;
                        search_state_.query += clip;
                        truncate_utf8_bytes(search_state_.query, 120);
                        search_state_.selected_index = 0;
                        search_state_.caret_visible = true;
                        scroll_y_ = 0.0f;
                        sync_dynamic_flyout_size();
                        render_content();
                    }
                    return 0;
                }
                if (wp == VK_DOWN || wp == VK_UP) {
                    if (search_state_.query.empty() && search_state_.active_tab == "all") {
                        return 0;
                    }
                    search_state_.ctx_menu.visible = false;
                    auto res = build_search_results(search_state_);
                    if (!res.empty()) {
                        int n = static_cast<int>(res.size());
                        if (wp == VK_DOWN) search_state_.selected_index = (search_state_.selected_index + 1) % n;
                        else search_state_.selected_index = (search_state_.selected_index - 1 + n) % n;
                        // Keep selected row visible inside the search list scroll viewport
                        const float row_h = (cfg_.search_flyout_style == SearchFlyoutStyle::Panel) ? 50.0f : 48.0f;
                        const float row_gap = 6.0f;
                        const bool show_sections = (search_state_.active_tab == "all");
                        float item_top = 4.0f;
                        std::string prev_kind;
                        for (int i = 0; i <= search_state_.selected_index; ++i) {
                            const auto& e = res[static_cast<size_t>(i)];
                            if (show_sections && e.kind != prev_kind) {
                                if (!prev_kind.empty()) item_top += 10.0f;
                                item_top += 24.0f;
                                prev_kind = e.kind;
                            }
                            if (i < search_state_.selected_index) {
                                item_top += row_h + row_gap;
                            }
                        }
                        const float chrome_h = (cfg_.search_flyout_style == SearchFlyoutStyle::Spotlight)
                            ? 174.0f
                            : (cfg_.search_flyout_style == SearchFlyoutStyle::Compact
                                ? 170.0f
                                : (cfg_.search_flyout_style == SearchFlyoutStyle::SpotlightSplit ? 138.0f : 142.0f));
                        const float view_h = std::max(80.0f, placement_.log_h - chrome_h);
                        const float item_bot = item_top + row_h + row_gap;
                        if (search_state_.selected_index == 0) {
                            scroll_y_ = 0.0f;
                        } else if (item_top < scroll_y_) {
                            scroll_y_ = std::max(0.0f, item_top - 4.0f);
                        } else if (item_bot > scroll_y_ + view_h) {
                            scroll_y_ = std::max(0.0f, item_bot - view_h);
                        }
                        render_content();
                    }
                    return 0;
                }
                if (wp == VK_RETURN) {
                    if (!(search_state_.query.empty() && search_state_.active_tab == "all")) {
                        execute_selected_search_result();
                    }
                    return 0;
                }
            }
            if (active_target_ == FlyoutTarget::Volume) {
                if (wp == VK_RIGHT || wp == VK_UP) {
                    volume_state_.master_volume = std::clamp(volume_state_.master_volume + 0.05f, 0.0f, 1.0f);
                    volume_state_.master_muted = false;
                    if (!piped_mode_) set_live_windows_master_volume_standalone(volume_state_.master_volume, false, false);
                    if (on_action_) on_action_({ "volume", "set_master_volume", "", "", volume_state_.master_volume, false, 0, 0 });
                    render_content();
                    return 0;
                }
                if (wp == VK_LEFT || wp == VK_DOWN) {
                    volume_state_.master_volume = std::clamp(volume_state_.master_volume - 0.05f, 0.0f, 1.0f);
                    if (!piped_mode_) set_live_windows_master_volume_standalone(volume_state_.master_volume, false, false);
                    if (on_action_) on_action_({ "volume", "set_master_volume", "", "", volume_state_.master_volume, false, 0, 0 });
                    render_content();
                    return 0;
                }
                if (wp == 'M') {
                    volume_state_.master_muted = !volume_state_.master_muted;
                    if (!piped_mode_) set_live_windows_master_volume_standalone(volume_state_.master_volume, true, volume_state_.master_muted);
                    if (on_action_) on_action_({ "volume", "set_master_mute", "", "", 0.0, volume_state_.master_muted, 0, 0 });
                    render_content();
                    return 0;
                }
            }
            break;

        case WM_SYSKEYUP:
        case WM_KEYUP:
            if ((wp == VK_LWIN || wp == VK_RWIN) && win_key_down_in_wnd_) {
                const bool other_win_down = ((wp != VK_LWIN) && ((GetAsyncKeyState(VK_LWIN) & 0x8000) != 0))
                    || ((wp != VK_RWIN) && ((GetAsyncKeyState(VK_RWIN) & 0x8000) != 0));
                if (!other_win_down) {
                    const bool extra_mod = ((GetKeyState(VK_CONTROL) & 0x8000) != 0)
                        || ((GetKeyState(VK_MENU) & 0x8000) != 0)
                        || ((GetKeyState(VK_SHIFT) & 0x8000) != 0);
                    const bool solo = !win_key_interrupted_in_wnd_ && !extra_mod;
                    win_key_down_in_wnd_ = false;
                    win_key_interrupted_in_wnd_ = false;
                    if (solo && cfg_.use_gili_start && visible_ && !closing_) {
                        last_win_key_toggle_qpc_ = query_qpc();
                        if (active_target_ == FlyoutTarget::Start) {
                            close(true);
                        } else {
                            switch_target_in_place(FlyoutTarget::Start);
                        }
                    }
                }
                return 0;
            }
            break;

        case WM_MOUSEMOVE: {
            float mx = 0.0f, my = 0.0f;
            client_to_content_css(lp, mx, my);
            if (!dragging_slider_id_.empty() && dragging_slider_cb_) {
                float norm = dragging_slider_vertical_
                    ? std::clamp(1.0f - (my - dragging_slider_rect_.y) / std::max(1.0f, dragging_slider_rect_.height), 0.0f, 1.0f)
                    : std::clamp((mx - dragging_slider_rect_.x) / std::max(1.0f, dragging_slider_rect_.width), 0.0f, 1.0f);
                dragging_slider_cb_(norm);
                render_content();
                return 0;
            }
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            update_hover(mx, my);
            return 0;
        }

        case WM_MOUSELEAVE:
            if (!hovered_id_.empty()) {
                hovered_id_.clear();
                render_content();
            }
            return 0;

        case WM_LBUTTONDOWN: {
            float mx = 0.0f, my = 0.0f;
            client_to_content_css(lp, mx, my);
            int idx = hit_test_control(mx, my);
            if (idx >= 0) {
                const auto& ctrl = controls_[static_cast<size_t>(idx)];
                pressed_id_ = ctrl.id;
                if (ctrl.is_slider && ctrl.on_drag) {
                    dragging_slider_id_ = ctrl.id;
                    dragging_slider_rect_ = ctrl.rect;
                    dragging_slider_vertical_ = ctrl.is_vertical_slider;
                    dragging_slider_cb_ = ctrl.on_drag;
                    SetCapture(hwnd);
                    float norm = ctrl.is_vertical_slider
                        ? std::clamp(1.0f - (my - ctrl.rect.y) / std::max(1.0f, ctrl.rect.height), 0.0f, 1.0f)
                        : std::clamp((mx - ctrl.rect.x) / std::max(1.0f, ctrl.rect.width), 0.0f, 1.0f);
                    dragging_slider_cb_(norm);
                }
                render_content();
            }
            return 0;
        }

        case WM_CAPTURECHANGED:
            if (!dragging_slider_id_.empty() || dragging_slider_cb_) {
                dragging_slider_id_.clear();
                dragging_slider_cb_ = nullptr;
                pressed_id_.clear();
                if (visible_ && !closing_) render_content();
            }
            return 0;

        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE && visible_ && !closing_) {
                close(true);
            }
            return 0;

        case WM_LBUTTONUP: {
            float mx = 0.0f, my = 0.0f;
            client_to_content_css(lp, mx, my);
            if (!dragging_slider_id_.empty()) {
                dragging_slider_id_.clear();
                dragging_slider_cb_ = nullptr;
                ReleaseCapture();
                pressed_id_.clear();
                render_content();
                return 0;
            }
            int idx = hit_test_control(mx, my);
            std::string was_pressed = pressed_id_;
            pressed_id_.clear();
            if (idx >= 0 && controls_[static_cast<size_t>(idx)].id == was_pressed) {
                auto cb = controls_[static_cast<size_t>(idx)].on_click;
                if (cb) cb();
            }
            if (visible_ && !closing_) {
                sync_dynamic_flyout_size();
                render_content();
            }
            return 0;
        }

        case WM_RBUTTONUP: {
            float mx = 0.0f, my = 0.0f;
            client_to_content_css(lp, mx, my);
            int idx = hit_test_control(mx, my);
            if (idx >= 0 && controls_[static_cast<size_t>(idx)].on_right_click) {
                auto cb = controls_[static_cast<size_t>(idx)].on_right_click;
                cb();
                if (visible_ && !closing_) render_content();
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            short delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (active_target_ == FlyoutTarget::CatalogModule
                && canonicalize_catalog_module_id(active_module_id_) == "kalender_mini") {
                int total_pages = mini_calendar_total_pages(popover_state_);
                if (total_pages > 1 && delta != 0) {
                    int next_p = std::clamp(popover_state_.mini_cal_page + (delta < 0 ? 1 : -1), 0, total_pages - 1);
                    if (next_p != popover_state_.mini_cal_page) {
                        popover_state_.mini_cal_page = next_p;
                        render_content();
                    }
                }
                return 0;
            }
            if (active_target_ == FlyoutTarget::CatalogModule
                && canonicalize_catalog_module_id(active_module_id_) == "hitung_mundur"
                && delta != 0) {
                if (delta < 0) {
                    if (popover_state_.countdown_view_year < 2199 || popover_state_.countdown_view_month < 12) {
                        if (++popover_state_.countdown_view_month > 12) {
                            popover_state_.countdown_view_month = 1;
                            ++popover_state_.countdown_view_year;
                        }
                    }
                } else {
                    if (popover_state_.countdown_view_year > 1970 || popover_state_.countdown_view_month > 1) {
                        if (--popover_state_.countdown_view_month < 1) {
                            popover_state_.countdown_view_month = 12;
                            --popover_state_.countdown_view_year;
                        }
                    }
                }
                sync_dynamic_flyout_size();
                render_content();
                return 0;
            }
            if (active_target_ == FlyoutTarget::CatalogModule
                && canonicalize_catalog_module_id(active_module_id_) == "jadwal_kelas"
                && delta != 0) {
                popover_state_.class_scroll = std::max(0, popover_state_.class_scroll + (delta < 0 ? 1 : -1));
                render_content();
                return 0;
            }
            if (max_scroll_y_ > 0.5f) {
                scroll_y_ = std::clamp(scroll_y_ - (static_cast<float>(delta) / 120.0f) * 34.0f, 0.0f, max_scroll_y_);
                render_content();
            }
            return 0;
        }

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace gili
