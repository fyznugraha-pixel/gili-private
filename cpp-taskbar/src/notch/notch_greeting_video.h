#pragma once

#include <d2d1_3.h>
#include <winrt/base.h>

#include <cstdint>
#include <string>
#include <vector>

namespace gili {

// Decodes and loops public/logo-greating.mp4 (Dark) or public/gili-greating-light.mp4 (Light)
// via Windows Media Foundation into compact 100x100 BGRA frames for 0.02ms/frame Direct2D rendering.
class NotchGreetingVideo {
public:
    NotchGreetingVideo() = default;
    ~NotchGreetingVideo();

    NotchGreetingVideo(const NotchGreetingVideo&) = delete;
    NotchGreetingVideo& operator=(const NotchGreetingVideo&) = delete;

    void clear();

    // Returns the ID2D1Bitmap1* for the frame at elapsed_ms (looping seamlessly), or nullptr if unavailable.
    ID2D1Bitmap1* frame_bitmap_for_time(ID2D1DeviceContext* dc, bool is_light, uint64_t elapsed_ms);

private:
    struct DecodedFrame {
        uint64_t timestamp_ms = 0;
        std::vector<uint8_t> bgra; // kFrameDim * kFrameDim * 4, A = 0xFF
    };

    static constexpr uint32_t kFrameDim = 100;

    bool ensure_decoded(bool is_light);
    std::wstring resolve_video_path(bool is_light) const;

    bool mf_started_ = false;
    bool loaded_attempted_ = false;
    bool loaded_light_ = false;
    uint64_t duration_ms_ = 0;
    std::vector<DecodedFrame> frames_;
    int uploaded_frame_idx_ = -1;
    winrt::com_ptr<ID2D1Bitmap1> frame_bmp_;
};

} // namespace gili
