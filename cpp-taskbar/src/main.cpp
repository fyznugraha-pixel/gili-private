#include "sidecar_app.h"
#include "core/crash_guard.h"

#include <Windows.h>
#include <ole2.h>
#include <timeapi.h>
#include <winrt/base.h>

#include <cstdio>
#include <exception>

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE, PWSTR, int) {
    gili::install_cpp_crash_guards("gili-taskbar", true);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    HRESULT ole_hr = OleInitialize(nullptr);
    timeBeginPeriod(1);

    int rc = 1;
    try {
        rc = gili::run_sidecar_exe(hinst);
    } catch (const winrt::hresult_error& ex) {
        char buf[256]{};
        std::string m = winrt::to_string(ex.message());
        std::snprintf(buf, sizeof(buf), "winrt::hresult_error hr=0x%08X (%s)",
            static_cast<unsigned int>(static_cast<int32_t>(ex.code())), m.c_str());
        gili::crash_guard_log("gili-taskbar", buf);
    } catch (const std::exception& ex) {
        gili::crash_guard_log("gili-taskbar", ex.what());
    } catch (...) {
        gili::crash_guard_log("gili-taskbar", "unknown C++ exception in wWinMain");
    }

    timeEndPeriod(1);
    if (SUCCEEDED(ole_hr)) {
        OleUninitialize();
    }
    return rc;
}
