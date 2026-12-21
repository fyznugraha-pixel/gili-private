#include "win32/capture_detector.h"

#include <dwmapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <chrono>
#include <cwctype>
#include <string>
#include <unordered_map>

namespace gili {

std::mutex CaptureDetector::s_registry_mu_;
std::vector<CaptureDetector*> CaptureDetector::s_instances_;
HHOOK CaptureDetector::s_kb_hook_ = nullptr;

namespace {

std::wstring to_lower_wide(std::wstring s) {
    for (auto& ch : s) ch = static_cast<wchar_t>(towlower(ch));
    return s;
}

// Dedicated active recorder/encoder processes that do not stay resident idle in background.
bool is_known_live_recorder_exe(const std::wstring& lower_exe) {
    static const wchar_t* kRecorderExes[] = {
        L"obs64.exe",
        L"obs32.exe",
        L"streamlabs obs.exe",
        L"streamlabs desktop.exe",
        L"bdcam.exe",
        L"bandicam.exe",
        L"camrecorder.exe",
        L"camtasia.exe",
        L"loom.exe",
        L"medalencoder.exe",
        L"xsplit.core.exe",
        L"twitchstudio.exe",
        L"action.exe",
        L"bcastdvr.exe",
        L"ocam.exe",
        L"movaviscreenrecorder.exe",
        L"icecreamscreenrecorder.exe",
        L"debut.exe",
        L"apowerrec.exe",
        L"screenrecorder.exe",
    };
    for (const wchar_t* name : kRecorderExes) {
        if (lower_exe == name) return true;
    }
    return false;
}

// Apps that may stay resident in background (like Win11 SnippingTool.exe) —
// only count them as active when they have a VISIBLE, non-cloaked window on screen!
bool is_visible_capture_tool_exe(const std::wstring& lower_exe) {
    static const wchar_t* kVisibleToolExes[] = {
        L"snippingtool.exe",
        L"sharex.exe",
        L"screentogif.exe",
        L"screenrec.exe",
        L"cap.exe",
        L"snagit32.exe",
        L"snagit64.exe",
        L"snagitcapture.exe",
        L"gamebar.exe",
        L"lightshot.exe",
        L"greenshot.exe",
        L"flameshot.exe",
        L"picpick.exe",
    };
    for (const wchar_t* name : kVisibleToolExes) {
        if (lower_exe == name) return true;
    }
    return false;
}

std::wstring query_pid_exe_lower(DWORD pid, std::unordered_map<DWORD, std::wstring>& cache) {
    if (pid == 0) return {};
    auto it = cache.find(pid);
    if (it != cache.end()) return it->second;

    std::wstring result;
    HANDLE hproc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hproc) {
        wchar_t path_buf[MAX_PATH * 2]{};
        DWORD sz = static_cast<DWORD>(std::size(path_buf));
        if (QueryFullProcessImageNameW(hproc, 0, path_buf, &sz) && sz > 0) {
            std::wstring full(path_buf, sz);
            size_t slash = full.find_last_of(L"\\/");
            result = to_lower_wide(slash != std::wstring::npos ? full.substr(slash + 1) : full);
        }
        CloseHandle(hproc);
    }
    cache.emplace(pid, result);
    return result;
}

struct WindowScanState {
    bool live_recorder = false;
    bool snipping_overlay = false;
    std::unordered_map<DWORD, std::wstring> pid_exe_cache;
};

WindowScanState scan_capture_windows() {
    WindowScanState res{};
    EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
        if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) return TRUE;

        DWORD cloaked = 0;
        if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
            return TRUE;
        }

        RECT rc{};
        if (!GetWindowRect(hwnd, &rc) || (rc.right - rc.left) < 16 || (rc.bottom - rc.top) < 16) {
            return TRUE;
        }

        auto* out = reinterpret_cast<WindowScanState*>(lp);

        wchar_t cls[96]{};
        GetClassNameW(hwnd, cls, 96);
        if (wcscmp(cls, L"Microsoft-Windows-SnipperToolbar") == 0
            || wcscmp(cls, L"Microsoft-Windows-SnipperEditor") == 0
            || wcscmp(cls, L"ScreenClippingHost") == 0) {
            out->snipping_overlay = true;
        }

        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        std::wstring exe = query_pid_exe_lower(pid, out->pid_exe_cache);
        const bool is_topmost = (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
        if (exe == L"screenclippinghost.exe") {
            out->snipping_overlay = true;
        } else if (!exe.empty() && is_visible_capture_tool_exe(exe)) {
            // Only treat SnippingTool / GameBar / ShareX as actively recording when their
            // floating TOPMOST recording bar / region overlay is on screen — NEVER when the
            // normal screenshot editor/viewer window is simply left open!
            if (is_topmost) {
                out->live_recorder = true;
            }
        }

        wchar_t title[160]{};
        int len = GetWindowTextW(hwnd, title, 160);
        if (len > 0) {
            std::wstring lower = to_lower_wide(std::wstring(title, static_cast<size_t>(len)));
            if (lower.find(L"sharing your screen") != std::wstring::npos
                || lower.find(L"membagikan layar") != std::wstring::npos
                || lower.find(L"is sharing a window") != std::wstring::npos
                || lower.find(L"is sharing your screen") != std::wstring::npos
                || lower.find(L"screen recording") != std::wstring::npos
                || lower.find(L"perekaman layar") != std::wstring::npos) {
                out->live_recorder = true;
            } else if (lower.find(L"screen snipping") != std::wstring::npos
                || lower.find(L"screen clipping") != std::wstring::npos) {
                out->snipping_overlay = true;
            }
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&res));
    return res;
}

bool scan_live_recorder_processes() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (is_known_live_recorder_exe(to_lower_wide(pe.szExeFile))) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

} // namespace

CaptureDetector::~CaptureDetector() {
    stop();
}

void CaptureDetector::start(InstantTriggerCallback on_instant_trigger) {
    stop();
    {
        std::lock_guard<std::mutex> lk(s_registry_mu_);
        on_instant_trigger_ = std::move(on_instant_trigger);
        if (std::find(s_instances_.begin(), s_instances_.end(), this) == s_instances_.end()) {
            s_instances_.push_back(this);
        }
        if (!s_kb_hook_) {
            s_kb_hook_ = SetWindowsHookExW(WH_KEYBOARD_LL, &CaptureDetector::low_level_kb_proc, GetModuleHandleW(nullptr), 0);
        }
    }

    stop_worker_.store(false, std::memory_order_release);
    worker_ = std::thread([this]() { poll_loop(); });
}

void CaptureDetector::stop() {
    // Unhook WH_KEYBOARD_LL first so global Windows input can never stall while joining worker_
    {
        std::lock_guard<std::mutex> lk(s_registry_mu_);
        s_instances_.erase(std::remove(s_instances_.begin(), s_instances_.end(), this), s_instances_.end());
        on_instant_trigger_ = nullptr;
        if (s_instances_.empty() && s_kb_hook_) {
            UnhookWindowsHookEx(s_kb_hook_);
            s_kb_hook_ = nullptr;
        }
    }
    stop_worker_.store(true, std::memory_order_release);
    if (worker_.joinable()) {
        worker_.join();
    }
}

void CaptureDetector::poll_loop() {
    int tick = 0;
    bool proc_rec_cached = false;
    ULONGLONG last_rec_seen_ms = 0;

    while (!stop_worker_.load(std::memory_order_acquire)) {
        auto win_res = scan_capture_windows();
        if ((tick % 4) == 0) {
            proc_rec_cached = scan_live_recorder_processes();
        }
        ++tick;

        ULONGLONG now = GetTickCount64();
        bool rec_now = win_res.live_recorder || proc_rec_cached;
        if (rec_now) {
            last_rec_seen_ms = now;
        }
        // Hold live-record state briefly (1.2s) so toolbar transitions never flicker WDA_EXCLUDEFROMCAPTURE.
        bool rec_held = rec_now || (last_rec_seen_ms != 0 && (now - last_rec_seen_ms) < 1200);

        live_recorder_active_.store(rec_held, std::memory_order_relaxed);
        snipping_overlay_visible_.store(win_res.snipping_overlay, std::memory_order_relaxed);

        for (int i = 0; i < 5 && !stop_worker_.load(std::memory_order_acquire); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
}

LRESULT CALLBACK CaptureDetector::low_level_kb_proc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN)) {
        const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lp);
        const bool win_down = ((GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000) != 0;
        const bool shift_down = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        const bool alt_down = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;

        bool matched = false;
        CaptureTriggerKind kind = CaptureTriggerKind::Screenshot;
        if (kb->vkCode == VK_SNAPSHOT) {
            matched = true;
            kind = CaptureTriggerKind::Screenshot;
        } else if (kb->vkCode == 'S' && win_down && shift_down) {
            matched = true;
            kind = CaptureTriggerKind::Screenshot;
        } else if (kb->vkCode == 'R' && win_down && (shift_down || alt_down)) {
            matched = true;
            kind = CaptureTriggerKind::LiveRecord;
        } else if (kb->vkCode == VK_F9) {
            matched = true;
            kind = CaptureTriggerKind::ToggleManual;
        }

        if (matched) {
            std::vector<InstantTriggerCallback> cbs;
            {
                std::lock_guard<std::mutex> lk(s_registry_mu_);
                cbs.reserve(s_instances_.size());
                for (auto* inst : s_instances_) {
                    if (inst && inst->on_instant_trigger_) {
                        cbs.push_back(inst->on_instant_trigger_);
                    }
                }
            }
            for (const auto& cb : cbs) {
                cb(kind);
            }
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

} // namespace gili
