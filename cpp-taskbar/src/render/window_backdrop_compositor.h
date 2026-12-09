#pragma once

#include "core/types.h"

#include <Windows.h>
#include <wincodec.h>
#include <winrt/base.h>

#include <cstdint>
#include <string>
#include <vector>

namespace gili {

// Composes the exact desktop strip behind the taskbar from the cached wallpaper plus
// only the overlapping application windows beneath the dock (strictly excluding our own process).
// Allows the taskbar HWND to stay WDA_NONE (100% visible in screenshots & OBS) with zero feedback loop.
class WindowBackdropCompositor {
public:
    WindowBackdropCompositor() = default;
    ~WindowBackdropCompositor();

    void shutdown();
    void invalidate_wallpaper();

    bool compose_strip(
        const RectI& monitor_bounds,
        int cap_left,
        int cap_top,
        int cap_w,
        int cap_h,
        bool& out_changed
    );

    const std::vector<uint8_t>& pixels() const { return strip_pixels_; }
    int width() const { return strip_w_; }
    int height() const { return strip_h_; }
    bool has_frame() const { return !strip_pixels_.empty() && strip_w_ > 0 && strip_h_ > 0; }
    float sample_average_luma() const;

private:
    winrt::com_ptr<IWICImagingFactory> wic_;
    std::wstring cached_wp_path_;
    RectI cached_wp_bounds_{};
    std::vector<uint8_t> wp_bgra_;
    int wp_w_ = 0;
    int wp_h_ = 0;

    HDC comp_dc_ = nullptr;
    HBITMAP comp_dib_ = nullptr;
    HGDIOBJ comp_old_ = nullptr;
    uint8_t* comp_bits_ = nullptr;
    int comp_w_ = 0;
    int comp_h_ = 0;

    HDC win_dc_ = nullptr;
    HBITMAP win_dib_ = nullptr;
    HGDIOBJ win_old_ = nullptr;
    int win_w_ = 0;
    int win_h_ = 0;

    std::vector<uint8_t> strip_pixels_;
    int strip_w_ = 0;
    int strip_h_ = 0;
    uint64_t last_hash_ = 0;

    bool ensure_wallpaper_cache(const RectI& monitor_bounds);
    bool ensure_comp_dib(int w, int h);
    bool ensure_win_dib(int w, int h);
    void free_dibs();
};

} // namespace gili
