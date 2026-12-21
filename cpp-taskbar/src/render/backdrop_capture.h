#pragma once

#include "core/types.h"

#include <Windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <winrt/base.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace gili {

struct SharedDxgiOutput;

// Zero-copy GPU desktop backdrop capture using DXGI 1.2 Output Duplication.
// Copies only the small dock region inside VRAM into a D3D11 ShaderResourceView.
class BackdropCapture {
public:
    BackdropCapture() = default;
    ~BackdropCapture();

    bool initialize(ID3D11Device* d3d_device, const RectI& monitor_bounds);
    void shutdown();

    // Invalidate all pooled DXGI output duplications (e.g. on WM_DISPLAYCHANGE or D3D device loss)
    // and optionally pause DXGI re-initialization for cooldown_ms while Windows settles display mode.
    static void invalidate_all_shared_dxgi(UINT cooldown_ms = 0);
    static bool is_dxgi_in_cooldown();

    // Captures [screen_x..screen_x+w, screen_y..screen_y+h] on GPU.
    // Returns true if srv() holds a valid frame; out_changed is true only when desktop pixels updated.
    bool acquire_region(
        ID3D11Device* d3d_device,
        int screen_x,
        int screen_y,
        int width_px,
        int height_px,
        bool& out_changed
    );

    // True only while a live DXGI duplication (or the GDI fallback) can actually serve frames.
    bool is_ready() const;
    bool has_valid_frame() const { return (has_frame_ && crop_srv_ != nullptr) || (has_gdi_frame_ && !gdi_pixels_.empty()); }
    bool is_using_gdi_fallback() const;
    ID3D11ShaderResourceView* srv() const { return crop_srv_.get(); }
    const std::vector<uint8_t>& gdi_pixels() const { return gdi_pixels_; }
    int frame_width() const { return crop_w_; }
    int frame_height() const { return crop_h_; }
    int frame_screen_x() const { return crop_screen_x_; }
    int frame_screen_y() const { return crop_screen_y_; }
    int32_t last_hr() const { return last_hr_; }

    // Samples perceived luminance [0..1] of the captured desktop strip behind the dock (-1 if unavailable).
    float sample_average_luma(ID3D11Device* d3d_device);

private:
    std::shared_ptr<SharedDxgiOutput> shared_dupl_;
    uint64_t last_seen_seq_ = 0;
    winrt::com_ptr<ID3D11Texture2D> crop_tex_;
    winrt::com_ptr<ID3D11ShaderResourceView> crop_srv_;
    winrt::com_ptr<ID3D11Texture2D> luma_staging_tex_[2];
    int luma_write_idx_ = 0;
    bool luma_primed_ = false;

    // Lightweight BitBlt fallback when DXGI DuplicateOutput is unavailable (e.g. hybrid GPU / E_ACCESSDENIED)
    bool gdi_fallback_ready_ = false;
    bool has_gdi_frame_ = false;
    HDC gdi_mem_dc_ = nullptr;
    HBITMAP gdi_dib_ = nullptr;
    HGDIOBJ gdi_old_bmp_ = nullptr;
    uint8_t* gdi_bits_ = nullptr;
    int gdi_w_ = 0;
    int gdi_h_ = 0;
    uint64_t last_gdi_hash_ = 0;
    std::vector<uint8_t> gdi_pixels_;

    RectI output_bounds_{};
    RectI requested_bounds_{};
    bool dxgi_retry_pending_ = false;
    int dxgi_retry_attempts_ = 0;
    ULONGLONG next_dxgi_retry_ms_ = 0;
    int crop_screen_x_ = 0;
    int crop_screen_y_ = 0;
    int crop_w_ = 0;
    int crop_h_ = 0;
    DXGI_FORMAT crop_fmt_ = DXGI_FORMAT_UNKNOWN;
    bool has_frame_ = false;
    int32_t last_hr_ = 0;

    bool try_init_dxgi(ID3D11Device* d3d_device, const RectI& monitor_bounds, bool& out_can_fallback, bool& out_transient);
    bool ensure_crop_texture(ID3D11Device* d3d_device, int w, int h, DXGI_FORMAT fmt);
    bool ensure_gdi_dib(int w, int h);
    void free_gdi_dib();
    bool acquire_region_gdi(int screen_x, int screen_y, int width_px, int height_px, bool& out_changed);
};

} // namespace gili
