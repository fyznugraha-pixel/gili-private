#pragma once

#include "notch/notch_lyrics_providers.h"

#include <Windows.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

namespace gili {

// Non-blocking background WinHTTP lyrics fetcher using the 1:1 React 6-provider engine.
class NotchLyricsFetcher {
public:
    NotchLyricsFetcher() = default;
    ~NotchLyricsFetcher();

    NotchLyricsFetcher(const NotchLyricsFetcher&) = delete;
    NotchLyricsFetcher& operator=(const NotchLyricsFetcher&) = delete;

    void start(HWND notify_hwnd, UINT notify_msg);
    void stop();

    void request_lyrics(
        const std::string& title,
        const std::string& artist,
        double duration_sec,
        const std::string& provider_id = "auto",
        bool force_refresh = false
    );
    FetchedLyricsResult take_latest_result();

private:
    struct PendingRequest {
        std::string track_key;
        std::string cache_key;
        std::string title;
        std::string artist;
        std::string provider_id;
        double duration_sec = 0.0;
        uint64_t seq = 0;
        std::shared_ptr<std::atomic<bool>> cancel_flag;
        bool valid = false;
    };

    void worker_loop();

    HWND notify_hwnd_ = nullptr;
    UINT notify_msg_ = 0;
    HANDLE wake_event_ = nullptr;
    std::atomic<bool> stop_flag_{ false };
    std::atomic<uint64_t> active_seq_{ 0 };
    std::thread worker_;

    std::mutex req_mu_;
    PendingRequest pending_{};
    std::shared_ptr<std::atomic<bool>> active_cancel_;

    std::mutex res_mu_;
    FetchedLyricsResult latest_res_{};
    std::unordered_map<std::string, FetchedLyricsResult> cache_;
};

} // namespace gili
