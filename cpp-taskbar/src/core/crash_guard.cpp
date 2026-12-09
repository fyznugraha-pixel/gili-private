#include "core/crash_guard.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <vector>

namespace gili {
namespace {

constexpr uint64_t kMaxCrashLogBytes = 2u * 1024u * 1024u;
constexpr size_t kMaxMinidumpFiles = 5;

std::mutex g_log_mu;
std::atomic<bool> g_installed{ false };
std::atomic<bool> g_handling_seh{ false };
std::atomic<uint64_t> g_last_wndproc_log_ms{ 0 };
std::atomic<uint32_t> g_wndproc_suppressed{ 0 };
const char* g_component_name = "gili_cpp";
LPTOP_LEVEL_EXCEPTION_FILTER g_prev_seh_filter = nullptr;

std::filesystem::path resolve_crash_log_dir() {
    wchar_t buf[MAX_PATH]{};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    }
    if (n == 0 || n >= MAX_PATH) return {};
    std::filesystem::path dir = std::filesystem::path(buf) / L"com.faiz.gili" / L"logs";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

std::string utc_iso_now() {
    SYSTEMTIME st{};
    GetSystemTime(&st);
    char buf[40]{};
    std::snprintf(buf, sizeof(buf), "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return buf;
}

void write_log_line_unlocked(const std::string& line) {
    auto dir = resolve_crash_log_dir();
    if (dir.empty()) return;
    auto path = dir / L"crash.log";
    std::error_code ec;
    if (std::filesystem::exists(path, ec) && std::filesystem::file_size(path, ec) > kMaxCrashLogBytes) {
        auto old_path = dir / L"crash.log.old";
        std::filesystem::remove(old_path, ec);
        std::filesystem::rename(path, old_path, ec);
    }
    HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string payload = line + "\r\n";
    DWORD written = 0;
    WriteFile(h, payload.data(), static_cast<DWORD>(payload.size()), &written, nullptr);
    CloseHandle(h);
}

#pragma pack(push, 4)
struct MiniDumpExceptionInfo {
    DWORD thread_id;
    PEXCEPTION_POINTERS exception_pointers;
    BOOL client_pointers;
};
#pragma pack(pop)

using MiniDumpWriteDumpFn = BOOL(WINAPI*)(
    HANDLE, DWORD, HANDLE, DWORD, const MiniDumpExceptionInfo*, const void*, const void*
);

void prune_old_dumps(const std::filesystem::path& dir) {
    std::error_code ec;
    std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> dumps;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        auto name = entry.path().filename().wstring();
        if (name.size() > 10 && name.rfind(L"crash_", 0) == 0 && name.ends_with(L".dmp")) {
            dumps.emplace_back(entry.last_write_time(ec), entry.path());
        }
    }
    if (dumps.size() <= kMaxMinidumpFiles) return;
    std::sort(dumps.begin(), dumps.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (size_t i = kMaxMinidumpFiles; i < dumps.size(); ++i) {
        std::filesystem::remove(dumps[i].second, ec);
    }
}

std::string try_write_cpp_minidump(PEXCEPTION_POINTERS ep) {
    auto dir = resolve_crash_log_dir();
    if (dir.empty()) return {};
    HMODULE dbghelp = LoadLibraryW(L"dbghelp.dll");
    if (!dbghelp) return {};
    auto write_dump = reinterpret_cast<MiniDumpWriteDumpFn>(GetProcAddress(dbghelp, "MiniDumpWriteDump"));
    if (!write_dump) return {};

    SYSTEMTIME st{};
    GetSystemTime(&st);
    wchar_t fname[96]{};
    std::swprintf(fname, 96, L"crash_%04u%02u%02u_%02u%02u%02u_%lu.dmp",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, GetCurrentProcessId());
    auto dump_path = dir / fname;
    HANDLE h = CreateFileW(dump_path.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
        nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};

    MiniDumpExceptionInfo mei{};
    mei.thread_id = GetCurrentThreadId();
    mei.exception_pointers = ep;
    mei.client_pointers = FALSE;
    BOOL ok = write_dump(GetCurrentProcess(), GetCurrentProcessId(), h, 0, &mei, nullptr, nullptr);
    CloseHandle(h);
    if (!ok) {
        std::error_code ec;
        std::filesystem::remove(dump_path, ec);
        return {};
    }
    prune_old_dumps(dir);
    return dump_path.string();
}

std::string resolve_module_offset(void* addr) {
    HMODULE hmod = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            static_cast<LPCWSTR>(addr), &hmod) || !hmod) {
        return "unknown_module";
    }
    wchar_t buf[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(hmod, buf, MAX_PATH);
    std::filesystem::path p(buf, buf + std::min<DWORD>(n, MAX_PATH));
    auto offset = reinterpret_cast<uintptr_t>(addr) - reinterpret_cast<uintptr_t>(hmod);
    char out[256]{};
    std::snprintf(out, sizeof(out), "%s+0x%llX",
        p.filename().string().c_str(), static_cast<unsigned long long>(offset));
    return out;
}

LONG WINAPI cpp_unhandled_exception_filter(PEXCEPTION_POINTERS ep) {
    if (g_handling_seh.exchange(true, std::memory_order_acq_rel)) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    DWORD code = (ep && ep->ExceptionRecord) ? ep->ExceptionRecord->ExceptionCode : 0;
    void* addr = (ep && ep->ExceptionRecord) ? ep->ExceptionRecord->ExceptionAddress : nullptr;
    std::string mod = resolve_module_offset(addr);
    std::string dmp = try_write_cpp_minidump(ep);

    char detail[512]{};
    std::snprintf(detail, sizeof(detail), "component=%s code=0x%08lX addr=0x%llX module=%s%s%s",
        g_component_name, code, static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(addr)),
        mod.c_str(), dmp.empty() ? "" : " dump=", dmp.c_str());
    write_log_line_unlocked(crash_guard_format_entry("cpp_seh_unhandled", detail));

    if (g_prev_seh_filter) {
        return g_prev_seh_filter(ep);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void cpp_terminate_handler() {
    std::string reason = "std::terminate called without active exception";
    if (auto ep = std::current_exception()) {
        try {
            std::rethrow_exception(ep);
        } catch (const std::exception& ex) {
            reason = std::string("uncaught std::exception: ") + ex.what();
        } catch (...) {
            reason = "uncaught non-std C++ exception";
        }
    }
    char detail[512]{};
    std::snprintf(detail, sizeof(detail), "component=%s %s", g_component_name, reason.c_str());
    write_log_line_unlocked(crash_guard_format_entry("cpp_terminate", detail));
    std::abort();
}

} // namespace

std::string crash_guard_format_entry(const char* source, const char* detail) {
    std::string iso = utc_iso_now();
    char prefix[160]{};
    std::snprintf(prefix, sizeof(prefix), "[%s] pid=%lu tid=%lu [%s] ",
        iso.c_str(), GetCurrentProcessId(), GetCurrentThreadId(), source ? source : "cpp");
    return std::string(prefix) + (detail ? detail : "");
}

void crash_guard_log(const char* source, const char* detail) {
    std::lock_guard<std::mutex> lock(g_log_mu);
    write_log_line_unlocked(crash_guard_format_entry(source, detail));
}

void crash_guard_log_wndproc_exception(const char* window_name, UINT msg, const char* detail) {
    uint64_t now = GetTickCount64();
    uint64_t prev = g_last_wndproc_log_ms.load(std::memory_order_relaxed);
    if (prev != 0 && now - prev < 1500) {
        g_wndproc_suppressed.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    g_last_wndproc_log_ms.store(now, std::memory_order_relaxed);
    uint32_t suppressed = g_wndproc_suppressed.exchange(0, std::memory_order_relaxed);
    char buf[512]{};
    std::snprintf(buf, sizeof(buf), "window=%s msg=0x%04X err=%s (suppressed=%u)",
        window_name ? window_name : "unknown", msg, detail ? detail : "unknown", suppressed);
    crash_guard_log("cpp_wndproc", buf);
}

void install_cpp_crash_guards(const char* component_name, bool install_seh_filter) {
    if (component_name && *component_name) {
        g_component_name = component_name;
    }
    if (g_installed.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    std::set_terminate(&cpp_terminate_handler);
    if (install_seh_filter) {
        g_prev_seh_filter = SetUnhandledExceptionFilter(&cpp_unhandled_exception_filter);
    }
}

} // namespace gili
