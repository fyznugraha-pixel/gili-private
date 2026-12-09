#pragma once

#include "core/types.h"

#include <d3d11.h>
#include <dxgi1_2.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/base.h>

#include <cstdint>

namespace gili {

struct LiquidGlassShaderParams {
    float surface_w_px = 0.0f;
    float surface_h_px = 0.0f;
    float body_left_px = 0.0f;
    float body_top_px = 0.0f;
    float body_w_px = 0.0f;
    float body_h_px = 0.0f;
    float corner_radius_px = 15.0f;
    float ear_radius_px = 30.0f;
    float pad_left_px = 16.0f;
    float pad_top_px = 16.0f;
    float center_blur_px = 1.6f;
    float edge_refract_px = 11.0f;
    float rim_width_px = 14.0f;
    int shape_mode = 0; // 0=floating, 1=anchored, 2=fullWidth
    int position_mode = 0; // 0=bottom, 1=top, 2=left, 3=right
    bool is_light = false;
    bool src_is_rgba = false;
};

// Direct3D 11 HLSL Liquid Glass optical refraction renderer bound to a DirectComposition SwapChain.
class LiquidGlassShaderPass {
public:
    bool initialize(ID3D11Device* d3d_device);
    void shutdown();

    bool is_ready() const { return ps_ != nullptr && vs_ != nullptr; }

    // Ensures swapchain + CompositionSurfaceBrush matches physical dock surface size.
    winrt::Windows::UI::Composition::CompositionSurfaceBrush ensure_surface_brush(
        ID3D11Device* d3d_device,
        const winrt::Windows::UI::Composition::Compositor& comp,
        int px_w,
        int px_h
    );

    bool render_from_srv(
        ID3D11Device* d3d_device,
        ID3D11ShaderResourceView* src_srv,
        int src_w,
        int src_h,
        const LiquidGlassShaderParams& params
    );

    bool upload_and_render(
        ID3D11Device* d3d_device,
        const uint8_t* src_pixels,
        int src_w,
        int src_h,
        const LiquidGlassShaderParams& params
    );

private:
    ID3D11Device* owner_device_ = nullptr;
    winrt::com_ptr<ID3D11VertexShader> vs_;
    winrt::com_ptr<ID3D11PixelShader> ps_blur_h_;
    winrt::com_ptr<ID3D11PixelShader> ps_;
    winrt::com_ptr<ID3D11Buffer> cbuf_;
    winrt::com_ptr<ID3D11SamplerState> sampler_;
    winrt::com_ptr<ID3D11RasterizerState> rasterizer_;

    winrt::com_ptr<ID3D11Texture2D> src_tex_;
    winrt::com_ptr<ID3D11ShaderResourceView> src_srv_;
    int src_tex_w_ = 0;
    int src_tex_h_ = 0;

    // Intermediate GPU render target for Pass 1 (horizontal separable Gaussian blur)
    winrt::com_ptr<ID3D11Texture2D> blur_h_tex_;
    winrt::com_ptr<ID3D11RenderTargetView> blur_h_rtv_;
    winrt::com_ptr<ID3D11ShaderResourceView> blur_h_srv_;
    int blur_h_w_ = 0;
    int blur_h_h_ = 0;

    winrt::com_ptr<IDXGISwapChain1> swap_chain_;
    winrt::com_ptr<ID3D11RenderTargetView> rtv_;
    winrt::Windows::UI::Composition::ICompositionSurface comp_surface_{ nullptr };
    winrt::Windows::UI::Composition::CompositionSurfaceBrush comp_brush_{ nullptr };
    int swap_w_ = 0;
    int swap_h_ = 0;

    bool ensure_source_texture(ID3D11Device* d3d_device, int w, int h);
    bool ensure_blur_h_target(ID3D11Device* d3d_device, int w, int h);
};

} // namespace gili
