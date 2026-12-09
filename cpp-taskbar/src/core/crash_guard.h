#pragma once

#include <Windows.h>
#include <cstdio>
#include <exception>
#include <string>

namespace gili {

// Installs std::set_terminate handler and optionally a process-wide SEH UnhandledExceptionFilter
// (set install_seh_filter=false when hosted in-process inside gili.exe so Rust's SEH filter stays primary).
void install_cpp_crash_guards(const char* component_name, bool install_seh_filter);

// Appends a timestamped UTF-8 crash/fault line to %APPDATA%\com.faiz.gili\logs\crash.log.
void crash_guard_log(const char* source, const char* detail);

// Rate-limited logger for WndProc boundary exceptions (avoids 144Hz log spam on repeated faults).
void crash_guard_log_wndproc_exception(const char* window_name, UINT msg, const char* detail);

// Formats a single crash log line (exposed for unit tests).
std::string crash_guard_format_entry(const char* source, const char* detail);

// Wraps a Win32 WndProc body so C++ exceptions never unwind across user32.dll.
template <typename Fn>
LRESULT crash_guard_wndproc(
    const char* window_name,
    HWND hwnd,
    UINT msg,
    WPARAM wp,
    LPARAM lp,
    Fn&& fn
) noexcept {
    try {
        return fn();
    }
#ifdef WINRT_BASE_H
    catch (const winrt::hresult_error& ex) {
        char buf[256]{};
        std::string msg_u8 = winrt::to_string(ex.message());
        std::snprintf(buf, sizeof(buf), "winrt::hresult_error hr=0x%08X (%s)",
            static_cast<unsigned int>(static_cast<int32_t>(ex.code())), msg_u8.c_str());
        crash_guard_log_wndproc_exception(window_name, msg, buf);
    }
#endif
    catch (const std::exception& ex) {
        crash_guard_log_wndproc_exception(window_name, msg, ex.what());
    } catch (...) {
        crash_guard_log_wndproc_exception(window_name, msg, "unknown C++ exception");
    }
    if (hwnd && GetCapture() == hwnd) {
        ReleaseCapture();
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace gili
