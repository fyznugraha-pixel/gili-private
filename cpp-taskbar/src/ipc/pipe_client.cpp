#include "ipc/pipe_client.h"

namespace gili {

namespace {

struct ScopedEvent {
    HANDLE handle = nullptr;
    ScopedEvent() : handle(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
    ~ScopedEvent() {
        if (handle) CloseHandle(handle);
    }
};

} // namespace

PipeClient::~PipeClient() {
    disconnect();
}

bool PipeClient::connect(const std::wstring& pipe_name, HWND notify_hwnd) {
    disconnect();
    notify_hwnd_ = notify_hwnd;

    HANDLE h = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 40; ++attempt) {
        // FILE_FLAG_OVERLAPPED is mandatory for concurrent ReadFile + WriteFile on a duplex Named Pipe
        h = CreateFileW(
            pipe_name.c_str(),
            GENERIC_READ | GENERIC_WRITE,
            0,
            nullptr,
            OPEN_EXISTING,
            FILE_FLAG_OVERLAPPED,
            nullptr
        );
        if (h != INVALID_HANDLE_VALUE) break;
        DWORD err = GetLastError();
        if (err == ERROR_PIPE_BUSY) {
            WaitNamedPipeW(pipe_name.c_str(), 150);
        } else {
            Sleep(50);
        }
    }

    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }

    DWORD mode = PIPE_READMODE_BYTE;
    SetNamedPipeHandleState(h, &mode, nullptr, nullptr);

    pipe_ = h;
    stop_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    running_.store(true, std::memory_order_release);
    connected_.store(true, std::memory_order_release);
    reader_thread_ = std::thread([this]() { reader_loop(); });
    return true;
}

bool PipeClient::connect_inproc(HWND notify_hwnd, InprocOutgoingCb outgoing_cb) {
    disconnect();
    if (!notify_hwnd || !outgoing_cb) return false;
    notify_hwnd_ = notify_hwnd;
    inproc_cb_ = outgoing_cb;
    inproc_mode_ = true;
    running_.store(true, std::memory_order_release);
    connected_.store(true, std::memory_order_release);
    return true;
}

void PipeClient::push_incoming_line(std::string line) {
    if (!connected_.load(std::memory_order_acquire)) return;
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
        line.pop_back();
    }
    if (line.empty()) return;
    bool need_post = false;
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        incoming_queue_.push_back(std::move(line));
        need_post = !notify_posted_.exchange(true, std::memory_order_acq_rel);
    }
    if (need_post) {
        post_ipc_notify();
    }
}

void PipeClient::post_ipc_notify() {
    // Re-arm the coalescing flag when the wake message can't be delivered, otherwise the UI thread
    // would never be notified again.
    if (!notify_hwnd_ || !PostMessageW(notify_hwnd_, kWmIpcMessage, 0, 0)) {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        notify_posted_.store(false, std::memory_order_release);
    }
}

void PipeClient::disconnect() {
    running_.store(false, std::memory_order_release);
    connected_.store(false, std::memory_order_release);
    inproc_mode_ = false;
    inproc_cb_ = nullptr;
    if (stop_event_) {
        SetEvent(stop_event_);
    }
    if (pipe_ != INVALID_HANDLE_VALUE) {
        CancelIoEx(pipe_, nullptr);
    }
    if (reader_thread_.joinable()) {
        reader_thread_.join();
    }
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        incoming_queue_.clear();
        notify_posted_.store(false, std::memory_order_release);
    }
    {
        std::lock_guard<std::mutex> lock(write_mutex_);
        if (pipe_ != INVALID_HANDLE_VALUE) {
            CloseHandle(pipe_);
            pipe_ = INVALID_HANDLE_VALUE;
        }
    }
    if (stop_event_) {
        CloseHandle(stop_event_);
        stop_event_ = nullptr;
    }
}

bool PipeClient::send_line(const std::string& json_line) {
    if (!connected_.load(std::memory_order_acquire)) {
        return false;
    }
    if (inproc_mode_) {
        auto cb = inproc_cb_;
        if (!cb) return false;
        cb(json_line.data(), json_line.size());
        return true;
    }
    if (pipe_ == INVALID_HANDLE_VALUE) {
        return false;
    }
    std::string payload = json_line;
    payload.push_back('\n');

    std::lock_guard<std::mutex> lock(write_mutex_);
    if (pipe_ == INVALID_HANDLE_VALUE) return false;

    ScopedEvent write_ev;
    if (!write_ev.handle) return false;

    const char* ptr = payload.data();
    size_t remaining = payload.size();
    while (remaining > 0) {
        ResetEvent(write_ev.handle);
        OVERLAPPED ov{};
        ov.hEvent = write_ev.handle;

        DWORD chunk = static_cast<DWORD>(remaining > 65536 ? 65536 : remaining);
        DWORD written = 0;
        BOOL ok = WriteFile(pipe_, ptr, chunk, &written, &ov);
        if (!ok) {
            DWORD err = GetLastError();
            if (err != ERROR_IO_PENDING) {
                return false;
            }
            if (WaitForSingleObject(write_ev.handle, 250) != WAIT_OBJECT_0) {
                CancelIoEx(pipe_, &ov);
                DWORD ignored = 0;
                GetOverlappedResult(pipe_, &ov, &ignored, TRUE);
                return false;
            }
            if (!GetOverlappedResult(pipe_, &ov, &written, FALSE)) {
                return false;
            }
        }
        if (written == 0) return false;
        ptr += written;
        remaining -= written;
    }
    return true;
}

bool PipeClient::pop_message(std::string& out_line) {
    std::lock_guard<std::mutex> lock(queue_mutex_);
    if (incoming_queue_.empty()) {
        notify_posted_.store(false, std::memory_order_release);
        return false;
    }
    out_line = std::move(incoming_queue_.front());
    incoming_queue_.pop_front();
    return true;
}

void PipeClient::reader_loop() {
    char buf[4096];
    std::string carry;
    carry.reserve(4096);
    ScopedEvent read_ev;
    if (!read_ev.handle) return;

    while (running_.load(std::memory_order_acquire) && pipe_ != INVALID_HANDLE_VALUE) {
        ResetEvent(read_ev.handle);
        OVERLAPPED ov{};
        ov.hEvent = read_ev.handle;

        DWORD bytes_read = 0;
        BOOL ok = ReadFile(pipe_, buf, sizeof(buf), &bytes_read, &ov);
        if (!ok) {
            DWORD err = GetLastError();
            if (err != ERROR_IO_PENDING) {
                break;
            }
            if (stop_event_) {
                HANDLE wait_handles[2] = { read_ev.handle, stop_event_ };
                DWORD wres = WaitForMultipleObjects(2, wait_handles, FALSE, INFINITE);
                if (wres != WAIT_OBJECT_0) {
                    CancelIoEx(pipe_, &ov);
                    DWORD ignored = 0;
                    GetOverlappedResult(pipe_, &ov, &ignored, TRUE);
                    break;
                }
            }
            if (!GetOverlappedResult(pipe_, &ov, &bytes_read, TRUE)) {
                break;
            }
        }
        if (bytes_read == 0) {
            break;
        }

        carry.append(buf, bytes_read);
        size_t pos = 0;
        while (true) {
            size_t nl = carry.find('\n', pos);
            if (nl == std::string::npos) break;
            std::string line = carry.substr(pos, nl - pos);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (!line.empty()) {
                bool need_post = false;
                {
                    std::lock_guard<std::mutex> lock(queue_mutex_);
                    incoming_queue_.push_back(std::move(line));
                    need_post = !notify_posted_.exchange(true, std::memory_order_acq_rel);
                }
                if (need_post) {
                    post_ipc_notify();
                }
            }
            pos = nl + 1;
        }
        if (pos > 0) {
            carry.erase(0, pos);
        }
    }

    connected_.store(false, std::memory_order_release);
    if (running_.load(std::memory_order_acquire) && notify_hwnd_) {
        PostMessageW(notify_hwnd_, kWmIpcDisconnected, 0, 0);
    }
}

} // namespace gili
