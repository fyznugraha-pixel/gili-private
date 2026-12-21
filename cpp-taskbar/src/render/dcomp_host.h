#pragma once

#include "core/glass_math.h"
#include "core/types.h"
#include "render/backdrop_capture.h"
#include "render/liquid_glass_shader.h"
#include "render/surface_glass.h"

#include <Windows.h>
#include <d2d1_3.h>
#include <d3d11.h>
#include <dwrite.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Composition.Desktop.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/base.h>

namespace gili {

// Shared GPU + WinRT Compositor device owned by the UI thread across all monitor dock windows.
class DCompSharedDevice {
public:
    bool initialize();
    void shutdown();
    bool check_and_recover_device_lost(HRESULT hr = S_OK);
    bool ensure_healthy();
    uint32_t device_generation() const { return device_gen_; }

    bool is_ready() const { return compositor_ != nullptr; }
    ID3D11Device* d3d_device() const { return d3d_device_.get(); }
    ID2D1Factory1* d2d_factory() const { return d2d_factory_.get(); }
    ID2D1Device* d2d_device() const { return d2d_device_.get(); }
    IDWriteFactory* dwrite_factory() const { return dwrite_factory_.get(); }
    const winrt::Windows::UI::Composition::Compositor& compositor() const { return compositor_; }
    const winrt::Windows::UI::Composition::CompositionGraphicsDevice& graphics_device() const {
        return graphics_device_;
    }
    winrt::Windows::UI::Composition::CompositionEffectBrush create_gaussian_blur_brush(float sigma, float saturation = 1.0f) const;
    winrt::Windows::UI::Composition::CompositionEffectBrush create_edge_refract_brush(float sigma = 2.0f) const;

private:
    winrt::Windows::System::DispatcherQueueController dq_controller_{ nullptr };
    winrt::Windows::UI::Composition::Compositor compositor_{ nullptr };
    winrt::Windows::UI::Composition::CompositionGraphicsDevice graphics_device_{ nullptr };
    winrt::com_ptr<ID3D11Device> d3d_device_;
    winrt::com_ptr<ID2D1Factory1> d2d_factory_;
    winrt::com_ptr<ID2D1Device> d2d_device_;
    winrt::com_ptr<IDWriteFactory> dwrite_factory_;
    uint32_t device_gen_ = 0;
};

// Single-tree hardware compositor surface for one dock HWND (HostBackdrop GaussianBlur + Direct2D content).
class DCompWindowSurface {
public:
    bool attach(DCompSharedDevice& shared, HWND hwnd);
    void detach();

    void render(
        DCompSharedDevice& shared,
        const NavbarConfig& cfg,
        float body_w,
        float body_h,
        float dpr,
        float offset_x_px,
        float offset_y_px,
        float opacity,
        const DockLayoutResult& layout,
        const std::vector<DockAppItem>& apps,
        const SystemTrayTelemetry& telemetry,
        const DockInteractionRenderState& interaction,
        bool optical_shader_active = false,
        float adaptive_light_blend = -1.0f
    );

    void redraw_content_only(
        DCompSharedDevice& shared,
        const NavbarConfig& cfg,
        float body_w,
        float body_h,
        float dpr,
        const DockLayoutResult& layout,
        const std::vector<DockAppItem>& apps,
        const SystemTrayTelemetry& telemetry,
        const DockInteractionRenderState& interaction,
        float adaptive_light_blend = -1.0f
    );

    bool update_optical_refraction(
        DCompSharedDevice& shared,
        BackdropCapture& capture,
        const NavbarConfig& cfg,
        int win_screen_x,
        int win_screen_y,
        float body_w,
        float body_h,
        float dpr,
        bool force_redraw,
        bool& out_pixels_changed,
        float visual_offset_x_px = 0.0f,
        float visual_offset_y_px = 0.0f
    );

    bool update_optical_refraction_from_pixels(
        DCompSharedDevice& shared,
        const uint8_t* bgra_pixels,
        int cap_left,
        int cap_top,
        int cap_w,
        int cap_h,
        const NavbarConfig& cfg,
        int win_screen_x,
        int win_screen_y,
        float body_w,
        float body_h,
        float dpr,
        float visual_offset_x_px = 0.0f,
        float visual_offset_y_px = 0.0f
    );

    void update_transform(float offset_x_px, float offset_y_px, float opacity);
    void set_morph_canvas(float canvas_w_css, float canvas_h_css, float inset_x_css, float inset_y_css);
    void clear_morph_canvas();
    void invalidate_backdrop(DCompSharedDevice& shared);
    bool is_gaussian_blur_active() const { return blur_pair_[0] != nullptr; }
    bool is_host_backdrop_active() const { return backdrop_visual_ && backdrop_visual_.IsVisible() && backdrop_visual_.Brush() != nullptr; }
    bool is_edge_refract_active() const { return edge_refract_visual_ && edge_refract_visual_.IsVisible() && edge_refract_pair_[0] != nullptr; }
    bool is_optical_shader_active() const { return optical_shader_active_; }
    int optical_stage() const { return optical_stage_; }
    int32_t last_refract_hr() const { return last_refract_hr_; }

private:
    HWND attached_hwnd_ = nullptr;
    uint32_t seen_device_gen_ = 0;
    winrt::Windows::UI::Composition::Desktop::DesktopWindowTarget target_{ nullptr };
    winrt::Windows::UI::Composition::ContainerVisual root_visual_{ nullptr };
    winrt::Windows::UI::Composition::SpriteVisual backdrop_visual_{ nullptr };
    winrt::Windows::UI::Composition::SpriteVisual edge_refract_visual_{ nullptr };
    winrt::Windows::UI::Composition::SpriteVisual content_visual_{ nullptr };
    winrt::Windows::UI::Composition::CompositionDrawingSurface drawing_surface_{ nullptr };
    winrt::Windows::UI::Composition::CompositionSurfaceBrush surface_brush_{ nullptr };
    winrt::Windows::UI::Composition::CompositionDrawingSurface edge_mask_surface_{ nullptr };
    winrt::Windows::UI::Composition::CompositionSurfaceBrush edge_mask_brush_{ nullptr };
    winrt::Windows::UI::Composition::CompositionMaskBrush edge_composite_mask_{ nullptr };

    // Alternating dual-sigma HostBackdrop GaussianBlur pair for reliable dwmcore invalidation
    winrt::Windows::UI::Composition::CompositionEffectBrush blur_pair_[2]{ nullptr, nullptr };
    winrt::Windows::UI::Composition::CompositionEffectBrush edge_refract_pair_[2]{ nullptr, nullptr };
    winrt::Windows::UI::Composition::CompositionBackdropBrush fallback_host_brush_{ nullptr };
    float cached_blur_sigma_ = -1.0f;
    int cached_refract_w_ = 0;
    int cached_refract_h_ = 0;
    int32_t last_refract_hr_ = 0;
    int blur_phase_ = 0;
    bool opacity_phase_ = false;
    int surface_px_w_ = 0;
    int surface_px_h_ = 0;
    bool optical_shader_active_ = false;
    int optical_stage_ = 0;
    float last_optical_ox_px_ = 0.0f;
    float last_optical_oy_px_ = 0.0f;
    float last_optical_body_w_ = 0.0f;
    float last_optical_body_h_ = 0.0f;
    float last_optical_inset_x_ = 0.0f;
    float last_optical_inset_y_ = 0.0f;
    float morph_canvas_w_css_ = 0.0f;
    float morph_canvas_h_css_ = 0.0f;
    float morph_inset_x_css_ = 0.0f;
    float morph_inset_y_css_ = 0.0f;
    float last_offset_x_px_ = 0.0f;
    float last_offset_y_px_ = 0.0f;
    float last_opacity_ = 1.0f;

    LiquidGlassShaderPass liquid_shader_;
    SurfaceGlassRenderer glass_renderer_;
    winrt::com_ptr<ID2D1DeviceContext> offscreen_dc_;
    winrt::com_ptr<ID2D1Bitmap1> offscreen_bmp_;

    void ensure_blur_brushes(DCompSharedDevice& shared, float sigma);
    void ensure_edge_refract_brushes(DCompSharedDevice& shared, int px_w, int px_h, bool is_vertical);
    bool ensure_drawing_surface(DCompSharedDevice& shared, int px_w, int px_h);
    void render_edge_refraction_mask(
        DCompSharedDevice& shared,
        const NavbarConfig& cfg,
        float body_w,
        float body_h,
        float ear_r,
        float dpr
    );
};

} // namespace gili
