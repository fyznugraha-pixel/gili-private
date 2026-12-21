#pragma once

#include <Windows.h>
#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

namespace gili {

inline constexpr UINT kWmIpcMessage = WM_APP + 10;
inline constexpr UINT kWmIpcDisconnected = WM_APP + 11;

class PipeClient {
public:
    using InprocOutgoingCb = void(*)(const char* utf8_line, size_t len);

    PipeClient() = default;
    ~PipeClient();

    bool connect(const std::wstring& pipe_name, HWND notify_hwnd);
    bool connect_inproc(HWND notify_hwnd, InprocOutgoingCb outgoing_cb);
    void push_incoming_line(std::string line);
    void disconnect();
    bool is_connected() const { return connected_.load(std::memory_order_acquire); }

    bool send_line(const std::string& json_line);
    bool pop_message(std::string& out_line);

private:
    HANDLE pipe_ = INVALID_HANDLE_VALUE;
    HANDLE stop_event_ = nullptr;
    HWND notify_hwnd_ = nullptr;
    InprocOutgoingCb inproc_cb_ = nullptr;
    bool inproc_mode_ = false;
    std::atomic<bool> running_{ false };
    std::atomic<bool> connected_{ false };
    std::atomic<bool> notify_posted_{ false };
    std::thread reader_thread_;
    std::mutex write_mutex_;
    std::mutex queue_mutex_;
    std::deque<std::string> incoming_queue_;

    void reader_loop();
    void post_ipc_notify();
};

} // namespace gili
