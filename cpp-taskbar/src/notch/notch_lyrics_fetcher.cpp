#include "notch/notch_lyrics_fetcher.h"

namespace gili {

NotchLyricsFetcher::~NotchLyricsFetcher() {
    stop();
}

void NotchLyricsFetcher::start(HWND notify_hwnd, UINT notify_msg) {
    if (worker_.joinable()) return;
    notify_hwnd_ = notify_hwnd;
    notify_msg_ = notify_msg;
    stop_flag_.store(false, std::memory_order_release);
    wake_event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    worker_ = std::thread([this]() { worker_loop(); });
}

void NotchLyricsFetcher::stop() {
    stop_flag_.store(true, std::memory_order_release);
    std::shared_ptr<std::atomic<bool>> prev_cancel;
    {
        std::lock_guard<std::mutex> lk(req_mu_);
        prev_cancel = std::move(active_cancel_);
        pending_.valid = false;
    }
    if (prev_cancel) {
        prev_cancel->store(true, std::memory_order_release);
        abort_lyrics_http_requests(prev_cancel.get());
    }
    abort_lyrics_http_requests(&stop_flag_);
    if (wake_event_) SetEvent(wake_event_);
    if (worker_.joinable()) worker_.join();
    if (wake_event_) {
        CloseHandle(wake_event_);
        wake_event_ = nullptr;
    }
}

void NotchLyricsFetcher::request_lyrics(
    const std::string& title,
    const std::string& artist,
    double duration_sec,
    const std::string& provider_id,
    bool force_refresh
) {
    std::string eff_provider = provider_id.empty() ? "auto" : provider_id;
    std::string track_key = title + "|" + artist;
    std::string cache_key = track_key + "|" + eff_provider;
    uint64_t seq = active_seq_.fetch_add(1, std::memory_order_acq_rel) + 1;

    {
        std::lock_guard<std::mutex> lk(res_mu_);
        if (force_refresh) {
            cache_.erase(cache_key);
        } else {
            auto it = cache_.find(cache_key);
            if (it != cache_.end()) {
                std::shared_ptr<std::atomic<bool>> prev_cancel;
                {
                    std::lock_guard<std::mutex> rlk(req_mu_);
                    prev_cancel = std::move(active_cancel_);
                    pending_.valid = false;
                }
                if (prev_cancel) {
                    prev_cancel->store(true, std::memory_order_release);
                    abort_lyrics_http_requests(prev_cancel.get());
                }
                latest_res_ = it->second;
                if (notify_hwnd_ && notify_msg_ != 0) {
                    PostMessageW(notify_hwnd_, notify_msg_, 0, 0);
                }
                return;
            }
        }
    }

    auto next_cancel = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::atomic<bool>> prev_cancel;
    {
        std::lock_guard<std::mutex> lk(req_mu_);
        prev_cancel = std::move(active_cancel_);
        active_cancel_ = next_cancel;
        pending_ = PendingRequest{ track_key, cache_key, title, artist, eff_provider, duration_sec, seq, next_cancel, true };
    }
    if (prev_cancel) {
        prev_cancel->store(true, std::memory_order_release);
        abort_lyrics_http_requests(prev_cancel.get());
    }
    if (wake_event_) SetEvent(wake_event_);
}

FetchedLyricsResult NotchLyricsFetcher::take_latest_result() {
    std::lock_guard<std::mutex> lk(res_mu_);
    return latest_res_;
}

void NotchLyricsFetcher::worker_loop() {
    while (!stop_flag_.load(std::memory_order_acquire)) {
        if (wake_event_) {
            WaitForSingleObject(wake_event_, INFINITE);
        } else {
            Sleep(200);
        }
        if (stop_flag_.load(std::memory_order_acquire)) break;

        PendingRequest req{};
        {
            std::lock_guard<std::mutex> lk(req_mu_);
            if (!pending_.valid) continue;
            req = std::move(pending_);
            pending_.valid = false;
        }

        const std::atomic<bool>& cancel_ref = req.cancel_flag ? *req.cancel_flag : stop_flag_;
        FetchedLyricsResult res = fetch_lyrics_via_providers(
            req.track_key, req.title, req.artist, req.duration_sec, req.provider_id, cancel_ref
        );
        if (stop_flag_.load(std::memory_order_acquire)) break;
        if (cancel_ref.load(std::memory_order_acquire)) continue;

        {
            std::lock_guard<std::mutex> lk(res_mu_);
            if (req.seq != active_seq_.load(std::memory_order_acquire)) {
                continue;
            }
            if (res.found || res.instrumental) {
                if (cache_.size() >= 96) cache_.clear();
                cache_[req.cache_key] = res;
            }
            latest_res_ = std::move(res);
        }
        if (notify_hwnd_ && notify_msg_ != 0) {
            PostMessageW(notify_hwnd_, notify_msg_, 0, 0);
        }
    }
}

} // namespace gili
