#pragma once

#include <Windows.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <queue>
#include <string>
#include <thread>

namespace gili {

struct SmtcMediaSnapshot {
    bool has_media = false;
    bool is_playing = false;
    std::string title;
    std::string artist;
    std::string album;
    std::string app_source;
    std::string album_art_data_url; // Cached data:image/...;base64,... decoded from SMTC Thumbnail
    double duration_sec = 0.0;
    double position_sec = 0.0;
    uint64_t sampled_tick_ms = 0;
};

enum class SmtcControlKind {
    TogglePlayPause,
    Play,
    Pause,
    Next,
    Prev,
    Seek
};

// Live Windows SMTC (GlobalSystemMediaTransportControls) background monitor + OS media controller.
// Runs on a dedicated MTA worker thread so WinRT async calls never block DirectComposition VSync.
class NotchSmtcMonitor {
public:
    NotchSmtcMonitor() = default;
    ~NotchSmtcMonitor();

    NotchSmtcMonitor(const NotchSmtcMonitor&) = delete;
    NotchSmtcMonitor& operator=(const NotchSmtcMonitor&) = delete;

    void start(HWND notify_hwnd, UINT notify_msg);
    void stop();

    void send_control(SmtcControlKind kind, double seek_sec = 0.0);
    SmtcMediaSnapshot latest_snapshot() const;

private:
    struct PendingCmd {
        SmtcControlKind kind = SmtcControlKind::TogglePlayPause;
        double seek_sec = 0.0;
    };

    void worker_loop();

    HWND notify_hwnd_ = nullptr;
    UINT notify_msg_ = 0;
    HANDLE wake_event_ = nullptr;
    std::atomic<bool> stop_flag_{ false };
    std::thread worker_;

    mutable std::mutex snap_mu_;
    SmtcMediaSnapshot snap_{};

    std::mutex cmd_mu_;
    std::queue<PendingCmd> cmds_;
};

} // namespace gili
