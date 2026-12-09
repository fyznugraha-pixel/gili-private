#pragma once

#include <Windows.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace gili {

enum class CaptureTriggerKind {
    Screenshot,
    LiveRecord,
    ToggleManual,
};

// Detects screenshot triggers (PrintScreen / Win+Shift+S / visible ScreenClippingHost)
// and active live screen recorders (Win11 Snipping Tool Record, Game Bar, OBS, ShareX, Loom,
// screen-sharing banners) on a background thread so the dock UI thread NEVER stalls.
class CaptureDetector {
public:
    using InstantTriggerCallback = std::function<void(CaptureTriggerKind kind)>;

    CaptureDetector() = default;
    ~CaptureDetector();

    void start(InstantTriggerCallback on_instant_trigger);
    void stop();

    // Non-blocking atomic reads (0.00ms on UI thread).
    bool is_live_recorder_active() const { return live_recorder_active_.load(std::memory_order_relaxed); }
    bool is_snipping_overlay_visible() const { return snipping_overlay_visible_.load(std::memory_order_relaxed); }

private:
    InstantTriggerCallback on_instant_trigger_;

    std::atomic<bool> stop_worker_{ false };
    std::atomic<bool> live_recorder_active_{ false };
    std::atomic<bool> snipping_overlay_visible_{ false };
    std::thread worker_;

    void poll_loop();
    static LRESULT CALLBACK low_level_kb_proc(int code, WPARAM wp, LPARAM lp);
    static std::mutex s_registry_mu_;
    static std::vector<CaptureDetector*> s_instances_;
    static HHOOK s_kb_hook_;
};

} // namespace gili
