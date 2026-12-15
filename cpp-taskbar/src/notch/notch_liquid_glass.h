#pragma once

#include "notch/notch_types.h"
#include "render/backdrop_capture.h"
#include "render/dcomp_host.h"
#include "render/liquid_glass_shader.h"
#include "render/window_backdrop_compositor.h"
#include "win32/capture_detector.h"
#include "win32/monitor_manager.h"

#include <Windows.h>
#include <d2d1_1.h>
#include <vector>

namespace gili {

// Manages live HLSL Liquid Glass optical refraction for NotchWindow (1:1 with Taskbar Liquid Glass)
// using a zero-copy DXGI-backed ID2D1Bitmap1 composited atomically inside NotchWindow's offscreen_dc_.
// Eliminates multi-surface SwapChain desync ("double" outline) and per-frame geometric clip stalls.
class NotchLiquidGlassBackdrop {
public:
    NotchLiquidGlassBackdrop() = default;
    ~NotchLiquidGlassBackdrop();

    NotchLiquidGlassBackdrop(const NotchLiquidGlassBackdrop&) = delete;
    NotchLiquidGlassBackdrop& operator=(const NotchLiquidGlassBackdrop&) = delete;

    void attach(HWND hwnd, const MonitorDescriptor& mon);
    void shutdown(HWND hwnd);
    void on_device_lost();
    void on_monitor_changed(const MonitorDescriptor& mon);
    void invalidate_wallpaper() { win_compositor_.invalidate_wallpaper(); }
    void handle_capture_detect_tick(HWND hwnd, bool want_optical);

    // Lightweight background poll invoked by kNotchOpticalCaptureTimerId when Notch is settled.
    // Returns true if desktop pixels behind Notch changed or warm-up finished and Notch should redraw.
    bool poll_desktop(
        DCompSharedDevice& shared,
        HWND hwnd,
        int win_screen_x,
        int win_screen_y,
        int surface_px_w,
        int surface_px_h,
        float bx_dip,
        float by_dip,
        float bw_dip,
        float bh_dip,
        float re_dip,
        float dpr,
        const NotchConfig& cfg,
        bool want_optical,
        UINT& out_recommended_timer_ms
    );

    // Returns a zero-copy ID2D1Bitmap1 containing the scissor-rendered HLSL Liquid Glass for this exact frame.
    // During active spring animations, skips desktop recapture & Pass 1 completely when cached blur covers the rect.
    ID2D1Bitmap1* render_bitmap(
        DCompSharedDevice& shared,
        ID2D1DeviceContext* d2d_dc,
        HWND hwnd,
        int win_screen_x,
        int win_screen_y,
        int surface_px_w,
        int surface_px_h,
        const RECT& scissor_px,
        float bx_dip,
        float by_dip,
        float bw_dip,
        float bh_dip,
        float rb_dip,
        float re_dip,
        float dpr,
        const NotchConfig& cfg,
        bool is_light,
        bool want_optical,
        bool is_animating,
        UINT& out_recommended_timer_ms
    );

    bool is_active() const { return optical_active_; }
    void deactivate(HWND hwnd);

private:
    void enter_capture_safe_immediately(HWND hwnd, CaptureTriggerKind kind);
    static int resolve_position_mode(NotchPosition pos);
    bool grab_gdi_strip(int screen_x, int screen_y, int w, int h);
    void free_gdi_dib();
    bool blur_covers(int l, int t, int r, int b) const;
    bool capture_and_prepare_blur(
        DCompSharedDevice& shared,
        HWND hwnd,
        int cap_left,
        int cap_top,
        int cap_w,
        int cap_h,
        int full_l,
        int full_t,
        int full_w,
        int full_h,
        float center_blur_px,
        bool want_live_record_safe,
        bool prefer_full_canvas,
        bool force_blur_refresh,
        bool& out_pixels_changed,
        UINT& out_recommended_timer_ms
    );

    MonitorDescriptor mon_{};
    BackdropCapture capture_;
    WindowBackdropCompositor win_compositor_;
    CaptureDetector capture_detector_;
    LiquidGlassShaderPass liquid_shader_;

    // Reusable GDI DIB for zero-alloc one-shot expand captures and DXGI recovery
    HDC gdi_dc_ = nullptr;
    HBITMAP gdi_dib_ = nullptr;
    HGDIOBJ gdi_old_bmp_ = nullptr;
    uint8_t* gdi_bits_ = nullptr;
    int gdi_dib_w_ = 0;
    int gdi_dib_h_ = 0;
    std::vector<uint8_t> gdi_pixels_;
    int gdi_x_ = 0;
    int gdi_y_ = 0;
    int gdi_w_ = 0;
    int gdi_h_ = 0;
    bool gdi_valid_ = false;

    // Screen bounds & blur sigma of the currently prepared Pass 1 (blur_h_tex_)
    int blur_src_x_ = 0;
    int blur_src_y_ = 0;
    int blur_src_w_ = 0;
    int blur_src_h_ = 0;
    float blur_prepared_sigma_ = -1.0f;
    uint64_t blur_revision_ = 0;

    uint32_t seen_device_gen_ = 0;
    bool optical_active_ = false;
    bool capture_excluded_ = false;
    bool capture_safe_active_ = false;
    bool manual_capture_safe_ = false;
    ULONGLONG exclude_ready_at_ms_ = 0;
    ULONGLONG screenshot_freeze_until_ms_ = 0;
    ULONGLONG live_record_grace_until_ms_ = 0;
    ULONGLONG last_backdrop_change_ms_ = 0;

    // Last rendered Pass 2 geometry/params cache (0.00ms GPU reuse when only UI/hover/clock repaints)
    ID2D1DeviceContext* last_d2d_dc_ = nullptr;
    uint64_t last_rendered_blur_rev_ = 0;
    int last_win_x_ = 0;
    int last_win_y_ = 0;
    int last_surf_w_ = 0;
    int last_surf_h_ = 0;
    float last_bx_ = -1.0f;
    float last_by_ = -1.0f;
    float last_bw_ = -1.0f;
    float last_bh_ = -1.0f;
    float last_rb_ = -1.0f;
    float last_re_ = -1.0f;
    float last_blur_ = -1.0f;
    int last_shape_mode_ = -1;
    int last_pos_mode_ = -1;
    bool last_is_light_ = false;
    RECT last_scissor_px_{};
};

} // namespace gili
