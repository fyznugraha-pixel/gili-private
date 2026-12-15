#include "sidecar_app.h"
#include "core/crash_guard.h"

#include <Windows.h>
#include <ole2.h>
#include <timeapi.h>
#include <winrt/base.h>

#include <atomic>
#include <cstdio>
#include <exception>
#include <mutex>
#include <string>
#include <thread>

namespace {

HMODULE g_dll_module = nullptr;
std::mutex g_lifecycle_mu;
std::mutex g_pipe_mu;
gili::PipeClient* g_active_pipe = nullptr;
std::atomic<bool> g_running{ false };
std::atomic<bool> g_stop_requested{ false };
std::thread g_ui_thread;

} // namespace

BOOL APIENTRY DllMain(HMODULE hmodule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_dll_module = hmodule;
        DisableThreadLibraryCalls(hmodule);
    }
    return TRUE;
}

extern "C" {

__declspec(dllexport) int gili_ui_start(int enable_notch, gili::PipeClient::InprocOutgoingCb outgoing_cb) {
    if (!outgoing_cb) return 0;
    std::lock_guard<std::mutex> lock(g_lifecycle_mu);
    if (g_running.load(std::memory_order_acquire)) {
        return 1;
    }
    if (g_ui_thread.joinable()) {
        g_ui_thread.join();
    }

    {
        std::lock_guard<std::mutex> plock(g_pipe_mu);
        g_stop_requested.store(false, std::memory_order_release);
    }
    g_running.store(true, std::memory_order_release);
    HINSTANCE hinst = g_dll_module ? reinterpret_cast<HINSTANCE>(g_dll_module) : GetModuleHandleW(nullptr);
    bool notch_flag = (enable_notch != 0);

    g_ui_thread = std::thread([hinst, notch_flag, outgoing_cb]() {
        gili::install_cpp_crash_guards("gili_ui_dll", false);
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        HRESULT ole_hr = OleInitialize(nullptr);
        timeBeginPeriod(1);

        bool exited_with_error = false;
        std::string error_detail;
        try {
            gili::run_sidecar_inproc(
                hinst,
                notch_flag,
                outgoing_cb,
                [](gili::PipeClient* pipe) {
                    std::lock_guard<std::mutex> plock(g_pipe_mu);
                    g_active_pipe = pipe;
                    if (pipe && g_stop_requested.load(std::memory_order_acquire)) {
                        pipe->push_incoming_line("{\"type\":\"shutdown\"}");
                    }
                },
                []() {
                    std::lock_guard<std::mutex> plock(g_pipe_mu);
                    g_active_pipe = nullptr;
                }
            );
        } catch (const winrt::hresult_error& ex) {
            exited_with_error = true;
            char buf[256]{};
            std::string m = winrt::to_string(ex.message());
            std::snprintf(buf, sizeof(buf), "winrt::hresult_error hr=0x%08X (%s)",
                static_cast<unsigned int>(static_cast<int32_t>(ex.code())), m.c_str());
            error_detail = buf;
            gili::crash_guard_log("gili_ui_dll", error_detail.c_str());
        } catch (const std::exception& ex) {
            exited_with_error = true;
            error_detail = ex.what();
            gili::crash_guard_log("gili_ui_dll", error_detail.c_str());
        } catch (...) {
            exited_with_error = true;
            error_detail = "unknown C++ exception in UI thread";
            gili::crash_guard_log("gili_ui_dll", error_detail.c_str());
        }

        {
            std::lock_guard<std::mutex> plock(g_pipe_mu);
            g_active_pipe = nullptr;
        }
        timeEndPeriod(1);
        if (SUCCEEDED(ole_hr)) {
            OleUninitialize();
        }
        winrt::uninit_apartment();
        g_running.store(false, std::memory_order_release);
        if (exited_with_error) {
            static constexpr char kErrExitMsg[] = "{\"type\":\"inproc_exited\",\"reason\":\"exception\"}\n";
            outgoing_cb(kErrExitMsg, sizeof(kErrExitMsg) - 1);
        } else {
            static constexpr char kCleanExitMsg[] = "{\"type\":\"inproc_exited\",\"reason\":\"clean\"}\n";
            outgoing_cb(kCleanExitMsg, sizeof(kCleanExitMsg) - 1);
        }
    });
    return 1;
}

__declspec(dllexport) int gili_ui_send(const char* utf8_line, size_t len) {
    if (!utf8_line || len == 0) return 0;
    std::lock_guard<std::mutex> plock(g_pipe_mu);
    if (!g_active_pipe) return 0;
    g_active_pipe->push_incoming_line(std::string(utf8_line, len));
    return 1;
}

__declspec(dllexport) int gili_ui_is_running() {
    return g_running.load(std::memory_order_acquire) ? 1 : 0;
}

__declspec(dllexport) void gili_ui_stop() {
    std::lock_guard<std::mutex> lock(g_lifecycle_mu);
    {
        std::lock_guard<std::mutex> plock(g_pipe_mu);
        g_stop_requested.store(true, std::memory_order_release);
        if (g_active_pipe) {
            g_active_pipe->push_incoming_line("{\"type\":\"shutdown\"}");
        }
    }
    if (g_ui_thread.joinable()) {
        g_ui_thread.join();
    }
    g_running.store(false, std::memory_order_release);
}

} // extern "C"
