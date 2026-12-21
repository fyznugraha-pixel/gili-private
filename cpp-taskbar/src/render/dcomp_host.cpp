#include "render/dcomp_host.h"
#include "render/concave_ears.h"

#include <DispatcherQueue.h>
#include <dxgi1_2.h>
#include <windows.foundation.h>
#include <windows.graphics.effects.interop.h>
#include <windows.ui.composition.interop.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.Effects.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

namespace wuc = winrt::Windows::UI::Composition;
namespace wfn = winrt::Windows::Foundation::Numerics;

namespace {

// CLSID_D2D1GaussianBlur = {1feb6d69-2fe6-4ac9-8c58-1d7f93e7a6a5}
constexpr GUID kClsidD2D1GaussianBlur = {
    0x1feb6d69, 0x2fe6, 0x4ac9, { 0x8c, 0x58, 0x1d, 0x7f, 0x93, 0xe7, 0xa6, 0xa5 }
};

// CLSID_D2D1Saturation = {5cb2d9cf-327d-459f-a0ce-40c0b2086bf7}
constexpr GUID kClsidD2D1Saturation = {
    0x5cb2d9cf, 0x327d, 0x459f, { 0xa0, 0xce, 0x40, 0xc0, 0xb2, 0x08, 0x6b, 0xf7 }
};

// CLSID_D2D1Exposure = {b56c8cfa-f634-41ee-bee0-ffa617106004}
constexpr GUID kClsidD2D1Exposure = {
    0xb56c8cfa, 0xf634, 0x41ee, { 0xbe, 0xe0, 0xff, 0xa6, 0x17, 0x10, 0x60, 0x04 }
};

struct ExposureEffect
    : winrt::implements<
          ExposureEffect,
          winrt::Windows::Graphics::Effects::IGraphicsEffect,
          winrt::Windows::Graphics::Effects::IGraphicsEffectSource,
          ABI::Windows::Graphics::Effects::IGraphicsEffectD2D1Interop> {
    float exposure = 0.28f;
    winrt::hstring name{ L"EdgeRefractExposure" };
    winrt::Windows::Graphics::Effects::IGraphicsEffectSource source{ nullptr };

    winrt::hstring Name() const { return name; }
    void Name(winrt::hstring const& value) { name = value; }

    HRESULT __stdcall GetEffectId(GUID* id) noexcept override {
        if (!id) return E_POINTER;
        *id = kClsidD2D1Exposure;
        return S_OK;
    }

    HRESULT __stdcall GetNamedPropertyMapping(
        LPCWSTR,
        UINT*,
        ABI::Windows::Graphics::Effects::GRAPHICS_EFFECT_PROPERTY_MAPPING*
    ) noexcept override {
        return E_NOTIMPL;
    }

    HRESULT __stdcall GetPropertyCount(UINT* count) noexcept override {
        if (!count) return E_POINTER;
        *count = 1;
        return S_OK;
    }

    HRESULT __stdcall GetProperty(UINT index, ABI::Windows::Foundation::IPropertyValue** value) noexcept override {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (index != 0) return E_INVALIDARG;
        try {
            auto boxed = winrt::Windows::Foundation::PropertyValue::CreateSingle(exposure);
            auto pv = boxed.as<winrt::Windows::Foundation::IPropertyValue>();
            winrt::copy_to_abi(pv, *reinterpret_cast<void**>(value));
            return (*value != nullptr) ? S_OK : E_FAIL;
        } catch (...) {
            return E_FAIL;
        }
    }

    HRESULT __stdcall GetSource(UINT index, ABI::Windows::Graphics::Effects::IGraphicsEffectSource** out) noexcept override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (index != 0 || !source) return E_INVALIDARG;
        winrt::copy_to_abi(source, *reinterpret_cast<void**>(out));
        return S_OK;
    }

    HRESULT __stdcall GetSourceCount(UINT* count) noexcept override {
        if (!count) return E_POINTER;
        *count = 1;
        return S_OK;
    }
};

struct SaturationEffect
    : winrt::implements<
          SaturationEffect,
          winrt::Windows::Graphics::Effects::IGraphicsEffect,
          winrt::Windows::Graphics::Effects::IGraphicsEffectSource,
          ABI::Windows::Graphics::Effects::IGraphicsEffectD2D1Interop> {
    float saturation = 1.42f;
    winrt::hstring name{ L"LiquidSaturation" };
    winrt::Windows::Graphics::Effects::IGraphicsEffectSource source{ nullptr };

    winrt::hstring Name() const { return name; }
    void Name(winrt::hstring const& value) { name = value; }

    HRESULT __stdcall GetEffectId(GUID* id) noexcept override {
        if (!id) return E_POINTER;
        *id = kClsidD2D1Saturation;
        return S_OK;
    }

    HRESULT __stdcall GetNamedPropertyMapping(
        LPCWSTR,
        UINT*,
        ABI::Windows::Graphics::Effects::GRAPHICS_EFFECT_PROPERTY_MAPPING*
    ) noexcept override {
        return E_NOTIMPL;
    }

    HRESULT __stdcall GetPropertyCount(UINT* count) noexcept override {
        if (!count) return E_POINTER;
        *count = 1;
        return S_OK;
    }

    HRESULT __stdcall GetProperty(UINT index, ABI::Windows::Foundation::IPropertyValue** value) noexcept override {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (index != 0) return E_INVALIDARG;
        try {
            auto boxed = winrt::Windows::Foundation::PropertyValue::CreateSingle(saturation);
            auto pv = boxed.as<winrt::Windows::Foundation::IPropertyValue>();
            winrt::copy_to_abi(pv, *reinterpret_cast<void**>(value));
            return (*value != nullptr) ? S_OK : E_FAIL;
        } catch (...) {
            return E_FAIL;
        }
    }

    HRESULT __stdcall GetSource(UINT index, ABI::Windows::Graphics::Effects::IGraphicsEffectSource** out) noexcept override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (index != 0 || !source) return E_INVALIDARG;
        winrt::copy_to_abi(source, *reinterpret_cast<void**>(out));
        return S_OK;
    }

    HRESULT __stdcall GetSourceCount(UINT* count) noexcept override {
        if (!count) return E_POINTER;
        *count = 1;
        return S_OK;
    }
};

struct GaussianBlurEffect
    : winrt::implements<
          GaussianBlurEffect,
          winrt::Windows::Graphics::Effects::IGraphicsEffect,
          winrt::Windows::Graphics::Effects::IGraphicsEffectSource,
          ABI::Windows::Graphics::Effects::IGraphicsEffectD2D1Interop> {
    float blur_sigma = 24.0f;
    winrt::hstring name{ L"GaussianBlur" };
    winrt::Windows::Graphics::Effects::IGraphicsEffectSource source{ nullptr };

    winrt::hstring Name() const { return name; }
    void Name(winrt::hstring const& value) { name = value; }

    HRESULT __stdcall GetEffectId(GUID* id) noexcept override {
        if (!id) return E_POINTER;
        *id = kClsidD2D1GaussianBlur;
        return S_OK;
    }

    HRESULT __stdcall GetNamedPropertyMapping(
        LPCWSTR,
        UINT*,
        ABI::Windows::Graphics::Effects::GRAPHICS_EFFECT_PROPERTY_MAPPING*
    ) noexcept override {
        return E_NOTIMPL;
    }

    HRESULT __stdcall GetPropertyCount(UINT* count) noexcept override {
        if (!count) return E_POINTER;
        *count = 3;
        return S_OK;
    }

    HRESULT __stdcall GetProperty(UINT index, ABI::Windows::Foundation::IPropertyValue** value) noexcept override {
        if (!value) return E_POINTER;
        *value = nullptr;
        try {
            winrt::Windows::Foundation::IInspectable boxed{ nullptr };
            if (index == 0) {
                boxed = winrt::Windows::Foundation::PropertyValue::CreateSingle(blur_sigma);
            } else if (index == 1) {
                boxed = winrt::Windows::Foundation::PropertyValue::CreateUInt32(1); // D2D1_GAUSSIANBLUR_OPTIMIZATION_BALANCED
            } else if (index == 2) {
                boxed = winrt::Windows::Foundation::PropertyValue::CreateUInt32(1); // D2D1_BORDER_MODE_HARD
            } else {
                return E_INVALIDARG;
            }
            auto pv = boxed.as<winrt::Windows::Foundation::IPropertyValue>();
            winrt::copy_to_abi(pv, *reinterpret_cast<void**>(value));
            return (*value != nullptr) ? S_OK : E_FAIL;
        } catch (...) {
            return E_FAIL;
        }
    }

    HRESULT __stdcall GetSource(UINT index, ABI::Windows::Graphics::Effects::IGraphicsEffectSource** out) noexcept override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (index != 0 || !source) return E_INVALIDARG;
        winrt::copy_to_abi(source, *reinterpret_cast<void**>(out));
        return S_OK;
    }

    HRESULT __stdcall GetSourceCount(UINT* count) noexcept override {
        if (!count) return E_POINTER;
        *count = 1;
        return S_OK;
    }
};

wuc::CompositionEffectBrush create_gaussian_backdrop_brush(const wuc::Compositor& comp, float sigma, float saturation = 1.0f) {
    try {
        wuc::CompositionEffectSourceParameter src_param(L"source");
        auto blur = winrt::make_self<GaussianBlurEffect>();
        blur->blur_sigma = sigma;
        blur->source = src_param.as<winrt::Windows::Graphics::Effects::IGraphicsEffectSource>();

        wuc::CompositionEffectFactory factory{ nullptr };
        if (saturation > 1.01f) {
            auto sat = winrt::make_self<SaturationEffect>();
            sat->saturation = saturation;
            sat->source = blur.as<winrt::Windows::Graphics::Effects::IGraphicsEffectSource>();
            factory = comp.CreateEffectFactory(*sat);
        } else {
            factory = comp.CreateEffectFactory(*blur);
        }
        auto brush = factory.CreateBrush();
        auto host_backdrop = comp.CreateHostBackdropBrush();
        brush.SetSourceParameter(L"source", host_backdrop);
        return brush;
    } catch (const winrt::hresult_error& e) {
        wchar_t msg[256]{};
        std::swprintf(msg, 256, L"[gili-taskbar] create_gaussian_backdrop_brush failed hr=0x%08X %ls\n",
            static_cast<unsigned int>(e.code().value), e.message().c_str());
        OutputDebugStringW(msg);
        return nullptr;
    } catch (...) {
        OutputDebugStringW(L"[gili-taskbar] create_gaussian_backdrop_brush failed (unknown)\n");
        return nullptr;
    }
}

wuc::CompositionEffectBrush create_edge_refract_brush(
    const wuc::Compositor& comp,
    int,
    int,
    bool,
    float blur_sigma,
    int32_t* out_hr = nullptr
) {
    if (out_hr) *out_hr = 0;
    try {
        wuc::CompositionEffectSourceParameter src_param(L"source");

        // Perimeter optical refraction band: deeper edge lens bloom + vivid chromatic saturation + caustic gain
        auto blur = winrt::make_self<GaussianBlurEffect>();
        blur->blur_sigma = blur_sigma;
        blur->source = src_param.as<winrt::Windows::Graphics::Effects::IGraphicsEffectSource>();

        auto sat = winrt::make_self<SaturationEffect>();
        sat->saturation = 1.92f;
        sat->source = blur.as<winrt::Windows::Graphics::Effects::IGraphicsEffectSource>();

        auto exp = winrt::make_self<ExposureEffect>();
        exp->exposure = 0.28f;
        exp->source = sat.as<winrt::Windows::Graphics::Effects::IGraphicsEffectSource>();

        auto factory = comp.CreateEffectFactory(*exp);
        auto brush = factory.CreateBrush();
        auto host_backdrop = comp.CreateHostBackdropBrush();
        brush.SetSourceParameter(L"source", host_backdrop);
        return brush;
    } catch (const winrt::hresult_error& e) {
        if (out_hr) *out_hr = e.code().value;
        return nullptr;
    } catch (...) {
        if (out_hr) *out_hr = E_FAIL;
        return nullptr;
    }
}

} // namespace

bool DCompSharedDevice::initialize() {
    if (compositor_) return true;

    if (!dq_controller_) {
        DispatcherQueueOptions dq_opts{};
        dq_opts.dwSize = sizeof(DispatcherQueueOptions);
        dq_opts.threadType = DQTYPE_THREAD_CURRENT;
        dq_opts.apartmentType = DQTAT_COM_NONE;
        ABI::Windows::System::IDispatcherQueueController* raw_dqc = nullptr;
        if (FAILED(CreateDispatcherQueueController(dq_opts, &raw_dqc)) || !raw_dqc) {
            return false;
        }
        dq_controller_ = winrt::Windows::System::DispatcherQueueController(raw_dqc, winrt::take_ownership_from_abi);
    }

    UINT d3d_flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };

    // On dual-GPU Optimus laptops (Intel iGPU + NVIDIA dGPU), pick the adapter that owns
    // the active desktop IDXGIOutput so DXGI Desktop Duplication stays 0-copy on the GPU.
    winrt::com_ptr<IDXGIAdapter1> display_adapter;
    winrt::com_ptr<IDXGIFactory1> dxgi_factory;
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(dxgi_factory.put()))) && dxgi_factory) {
        for (UINT i = 0; ; ++i) {
            winrt::com_ptr<IDXGIAdapter1> cand;
            if (dxgi_factory->EnumAdapters1(i, cand.put()) == DXGI_ERROR_NOT_FOUND) break;
            if (!cand) continue;
            DXGI_ADAPTER_DESC1 adesc{};
            if (SUCCEEDED(cand->GetDesc1(&adesc)) && (adesc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0) {
                continue;
            }
            winrt::com_ptr<IDXGIOutput> out0;
            if (SUCCEEDED(cand->EnumOutputs(0, out0.put())) && out0) {
                display_adapter = cand;
                break;
            }
        }
    }

    HRESULT hr = E_FAIL;
    if (display_adapter) {
        hr = D3D11CreateDevice(
            display_adapter.get(),
            D3D_DRIVER_TYPE_UNKNOWN,
            nullptr,
            d3d_flags,
            levels,
            ARRAYSIZE(levels),
            D3D11_SDK_VERSION,
            d3d_device_.put(),
            nullptr,
            nullptr
        );
    }
    if (FAILED(hr) || !d3d_device_) {
        hr = D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_HARDWARE,
            nullptr,
            d3d_flags,
            levels,
            ARRAYSIZE(levels),
            D3D11_SDK_VERSION,
            d3d_device_.put(),
            nullptr,
            nullptr
        );
    }
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            d3d_flags,
            levels,
            ARRAYSIZE(levels),
            D3D11_SDK_VERSION,
            d3d_device_.put(),
            nullptr,
            nullptr
        );
    }
    if (FAILED(hr) || !d3d_device_) return false;

    D2D1_FACTORY_OPTIONS fopts{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &fopts, d2d_factory_.put_void()))) {
        return false;
    }

    winrt::com_ptr<IDXGIDevice> dxgi_device;
    if (FAILED(d3d_device_->QueryInterface(IID_PPV_ARGS(dxgi_device.put())))) return false;
    if (FAILED(d2d_factory_->CreateDevice(dxgi_device.get(), d2d_device_.put()))) return false;

    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dwrite_factory_.put())))) {
        return false;
    }

    try {
        compositor_ = wuc::Compositor();
        auto interop = compositor_.as<ABI::Windows::UI::Composition::ICompositorInterop>();
        ABI::Windows::UI::Composition::ICompositionGraphicsDevice* raw_gd = nullptr;
        if (FAILED(interop->CreateGraphicsDevice(d2d_device_.get(), &raw_gd)) || !raw_gd) {
            return false;
        }
        graphics_device_ = wuc::CompositionGraphicsDevice(raw_gd, winrt::take_ownership_from_abi);
    } catch (...) {
        return false;
    }

    ++device_gen_;
    return true;
}

bool DCompSharedDevice::check_and_recover_device_lost(HRESULT hr) {
    bool lost = (hr == D2DERR_RECREATE_TARGET || hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET);
    if (!lost && d3d_device_) {
        HRESULT reason = d3d_device_->GetDeviceRemovedReason();
        if (FAILED(reason)) {
            lost = true;
        }
    }
    if (!lost) return false;

    BackdropCapture::invalidate_all_shared_dxgi(300);
    graphics_device_ = nullptr;
    compositor_ = nullptr;
    dwrite_factory_ = nullptr;
    d2d_device_ = nullptr;
    d2d_factory_ = nullptr;
    d3d_device_ = nullptr;
    return initialize();
}

bool DCompSharedDevice::ensure_healthy() {
    if (!is_ready() || !d3d_device_) {
        BackdropCapture::invalidate_all_shared_dxgi(300);
        return initialize();
    }
    HRESULT reason = d3d_device_->GetDeviceRemovedReason();
    if (FAILED(reason)) {
        return check_and_recover_device_lost(reason);
    }
    return true;
}

void DCompSharedDevice::shutdown() {
    BackdropCapture::invalidate_all_shared_dxgi(0);
    graphics_device_ = nullptr;
    compositor_ = nullptr;
    dwrite_factory_ = nullptr;
    d2d_device_ = nullptr;
    d2d_factory_ = nullptr;
    d3d_device_ = nullptr;
    dq_controller_ = nullptr;
}

wuc::CompositionEffectBrush DCompSharedDevice::create_gaussian_blur_brush(float sigma, float saturation) const {
    if (!compositor_) return nullptr;
    return create_gaussian_backdrop_brush(compositor_, sigma, saturation);
}

wuc::CompositionEffectBrush DCompSharedDevice::create_edge_refract_brush(float sigma) const {
    if (!compositor_) return nullptr;
    return ::gili::create_edge_refract_brush(compositor_, 0, 0, false, sigma, nullptr);
}

bool DCompWindowSurface::attach(DCompSharedDevice& shared, HWND hwnd) {
    if (!shared.is_ready() || !hwnd) return false;
    detach();
    attached_hwnd_ = hwnd;
    seen_device_gen_ = shared.device_generation();

    try {
        auto desktop_interop = shared.compositor().as<ABI::Windows::UI::Composition::Desktop::ICompositorDesktopInterop>();
        ABI::Windows::UI::Composition::Desktop::IDesktopWindowTarget* raw_target = nullptr;
        if (FAILED(desktop_interop->CreateDesktopWindowTarget(hwnd, FALSE, &raw_target)) || !raw_target) {
            return false;
        }
        target_ = wuc::Desktop::DesktopWindowTarget(raw_target, winrt::take_ownership_from_abi);

        root_visual_ = shared.compositor().CreateContainerVisual();
        backdrop_visual_ = shared.compositor().CreateSpriteVisual();
        edge_refract_visual_ = shared.compositor().CreateSpriteVisual();
        content_visual_ = shared.compositor().CreateSpriteVisual();

        edge_refract_visual_.IsVisible(false);
        root_visual_.Children().InsertAtBottom(backdrop_visual_);
        root_visual_.Children().InsertAbove(edge_refract_visual_, backdrop_visual_);
        root_visual_.Children().InsertAtTop(content_visual_);
        target_.Root(root_visual_);
        return true;
    } catch (...) {
        detach();
        return false;
    }
}

void DCompWindowSurface::detach() {
    glass_renderer_.shutdown();
    liquid_shader_.shutdown();
    optical_shader_active_ = false;
    blur_pair_[0] = nullptr;
    blur_pair_[1] = nullptr;
    edge_refract_pair_[0] = nullptr;
    edge_refract_pair_[1] = nullptr;
    fallback_host_brush_ = nullptr;
    edge_composite_mask_ = nullptr;
    edge_mask_brush_ = nullptr;
    edge_mask_surface_ = nullptr;
    cached_blur_sigma_ = -1.0f;
    cached_refract_w_ = 0;
    cached_refract_h_ = 0;
    surface_brush_ = nullptr;
    drawing_surface_ = nullptr;
    offscreen_bmp_ = nullptr;
    offscreen_dc_ = nullptr;
    content_visual_ = nullptr;
    edge_refract_visual_ = nullptr;
    backdrop_visual_ = nullptr;
    root_visual_ = nullptr;
    target_ = nullptr;
    surface_px_w_ = 0;
    surface_px_h_ = 0;
}

void DCompWindowSurface::ensure_blur_brushes(DCompSharedDevice& shared, float sigma) {
    if (std::abs(cached_blur_sigma_ - sigma) < 0.05f && blur_pair_[0] && blur_pair_[1]) {
        return;
    }
    float alt = (sigma + 0.03f <= 36.0f) ? (sigma + 0.03f) : (sigma - 0.03f);
    blur_pair_[0] = create_gaussian_backdrop_brush(shared.compositor(), sigma, 1.32f);
    blur_pair_[1] = create_gaussian_backdrop_brush(shared.compositor(), alt, 1.32f);
    cached_blur_sigma_ = sigma;
    blur_phase_ = 0;
}

void DCompWindowSurface::ensure_edge_refract_brushes(DCompSharedDevice& shared, int px_w, int px_h, bool is_vertical) {
    if (cached_refract_w_ == px_w && cached_refract_h_ == px_h && edge_refract_pair_[0] && edge_refract_pair_[1]) {
        return;
    }
    edge_refract_pair_[0] = create_edge_refract_brush(shared.compositor(), px_w, px_h, is_vertical, 11.0f, &last_refract_hr_);
    edge_refract_pair_[1] = create_edge_refract_brush(shared.compositor(), px_w, px_h, is_vertical, 11.05f, nullptr);
    cached_refract_w_ = px_w;
    cached_refract_h_ = px_h;
}

bool DCompWindowSurface::ensure_drawing_surface(DCompSharedDevice& shared, int px_w, int px_h) {
    if (px_w <= 0 || px_h <= 0) return false;
    if (drawing_surface_ && edge_mask_surface_ && surface_px_w_ == px_w && surface_px_h_ == px_h) {
        return true;
    }
    try {
        winrt::Windows::Foundation::Size sz{ static_cast<float>(px_w), static_cast<float>(px_h) };
        drawing_surface_ = shared.graphics_device().CreateDrawingSurface(
            sz,
            winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
            winrt::Windows::Graphics::DirectX::DirectXAlphaMode::Premultiplied
        );
        surface_brush_ = shared.compositor().CreateSurfaceBrush(drawing_surface_);
        surface_brush_.Stretch(wuc::CompositionStretch::Fill);
        content_visual_.Brush(surface_brush_);

        edge_mask_surface_ = shared.graphics_device().CreateDrawingSurface(
            sz,
            winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
            winrt::Windows::Graphics::DirectX::DirectXAlphaMode::Premultiplied
        );
        edge_mask_brush_ = shared.compositor().CreateSurfaceBrush(edge_mask_surface_);
        edge_mask_brush_.Stretch(wuc::CompositionStretch::Fill);
        edge_composite_mask_ = shared.compositor().CreateMaskBrush();
        edge_composite_mask_.Mask(edge_mask_brush_);

        // Private fixed-(0,0) offscreen target prevents WinRT atlas offset_pt hopping from causing 1px DirectWrite text jitter at fractional DPI (e.g. 125%)
        if (!offscreen_dc_ && shared.d2d_device()) {
            shared.d2d_device()->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, offscreen_dc_.put());
        }
        offscreen_bmp_ = nullptr;
        if (offscreen_dc_) {
            D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
                D2D1_BITMAP_OPTIONS_TARGET,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                96.0f,
                96.0f
            );
            offscreen_dc_->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(px_w), static_cast<UINT32>(px_h)), nullptr, 0, &bp, offscreen_bmp_.put());
        }

        surface_px_w_ = px_w;
        surface_px_h_ = px_h;
        return true;
    } catch (...) {
        return false;
    }
}

void DCompWindowSurface::render_edge_refraction_mask(
    DCompSharedDevice& shared,
    const NavbarConfig& cfg,
    float body_w,
    float body_h,
    float ear_r,
    float dpr
) {
    if (!edge_mask_surface_) return;
    const float pop_headroom = compute_dock_pop_headroom(cfg);
    auto fill_geom = build_dock_fill_geometry(
        shared.d2d_factory(), body_w, body_h, ear_r, cfg.corner_radius, cfg.shape, cfg.position, dpr, 0.0f, pop_headroom
    );
    auto outline_geom = build_dock_outline_geometry(
        shared.d2d_factory(), body_w, body_h, ear_r, cfg.corner_radius, cfg.shape, cfg.position, dpr, pop_headroom
    );
    if (!fill_geom || !outline_geom) return;

    auto surf_interop = edge_mask_surface_.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
    winrt::com_ptr<ID2D1DeviceContext> dc;
    POINT offset_pt{};
    if (FAILED(surf_interop->BeginDraw(nullptr, IID_PPV_ARGS(dc.put()), &offset_pt)) || !dc) return;

    dc->SetDpi(96.0f * dpr, 96.0f * dpr);
    dc->SetTransform(D2D1::Matrix3x2F::Translation(offset_pt.x / dpr, offset_pt.y / dpr));
    dc->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));

    const auto m = compute_dock_surface_metrics(body_w, body_h, ear_r, cfg.corner_radius, cfg.shape, cfg.position, dpr, pop_headroom);
    winrt::com_ptr<ID2D1Layer> clip_layer;
    dc->CreateLayer(nullptr, clip_layer.put());
    dc->PushLayer(D2D1::LayerParameters(D2D1::RectF(0.0f, 0.0f, m.total_w, m.total_h), fill_geom.get()), clip_layer.get());

    // Soft multi-band feathered edge mask: 100% refraction on outer ~4px rim, fading smoothly to 0% toward crystal center
    struct Band { float stroke_w; float alpha; };
    constexpr Band kBands[] = {
        { 22.0f, 0.14f },
        { 15.0f, 0.24f },
        { 10.0f, 0.42f },
        {  6.0f, 0.68f },
        {  3.0f, 0.92f },
    };
    for (const auto& b : kBands) {
        winrt::com_ptr<ID2D1SolidColorBrush> br;
        dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, b.alpha), br.put());
        if (br) {
            dc->DrawGeometry(outline_geom.get(), br.get(), b.stroke_w);
        }
    }

    dc->PopLayer();
    surf_interop->EndDraw();
}

void DCompWindowSurface::render(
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
    bool optical_shader_active,
    float adaptive_light_blend
) {
    if (shared.device_generation() != seen_device_gen_ && attached_hwnd_) {
        attach(shared, attached_hwnd_);
    }
    if (!shared.is_ready() || !root_visual_ || body_w <= 0.0f || body_h <= 0.0f) return;
    last_offset_x_px_ = offset_x_px;
    last_offset_y_px_ = offset_y_px;
    last_opacity_ = opacity;

    const float ear_r = compute_ear_radius(cfg);
    const float pop_headroom = compute_dock_pop_headroom(cfg);
    const auto pal = compute_dock_glass_palette(cfg);
    const float alloc_w = (morph_canvas_w_css_ > 0.0f) ? morph_canvas_w_css_ : body_w;
    const float alloc_h = (morph_canvas_h_css_ > 0.0f) ? morph_canvas_h_css_ : body_h;
    const auto m = compute_dock_surface_metrics(alloc_w, alloc_h, ear_r, cfg.corner_radius, cfg.shape, cfg.position, dpr, pop_headroom);

    const int px_w = std::max(1, static_cast<int>(std::round(m.total_w * dpr)));
    const int px_h = std::max(1, static_cast<int>(std::round(m.total_h * dpr)));
    if (!ensure_drawing_surface(shared, px_w, px_h)) return;

    root_visual_.Size(wfn::float2{ static_cast<float>(px_w), static_cast<float>(px_h) });
    backdrop_visual_.Size(wfn::float2{ static_cast<float>(px_w), static_cast<float>(px_h) });
    edge_refract_visual_.Size(wfn::float2{ static_cast<float>(px_w), static_cast<float>(px_h) });
    content_visual_.Size(wfn::float2{ static_cast<float>(px_w), static_cast<float>(px_h) });

    optical_shader_active_ = optical_shader_active && pal.use_native_blur && cfg.style == DockStyle::Liquid;

    // Layer 0: Either HLSL Optical Refraction SwapChain (true clear-center + curved rim warp) OR DWM HostBackdrop fallback
    if (optical_shader_active_) {
        backdrop_visual_.Offset(wfn::float3{ 0.0f, 0.0f, 0.0f });
        backdrop_visual_.Clip(nullptr);
        backdrop_visual_.Opacity(1.0f);
        edge_refract_visual_.IsVisible(false);
    } else if (pal.use_native_blur) {
        backdrop_visual_.Offset(wfn::float3{ morph_inset_x_css_ * dpr, morph_inset_y_css_ * dpr, 0.0f });
        // Exact 1:1 parity with Rust backdrop_blur.rs: blur_sigma = clamp(blur * 0.35, 6.0, 36.0)
        ensure_blur_brushes(shared, pal.blur_sigma);
        bool has_brush = false;
        if (blur_pair_[blur_phase_]) {
            backdrop_visual_.Brush(blur_pair_[blur_phase_]);
            has_brush = true;
        } else {
            try {
                if (!fallback_host_brush_) {
                    fallback_host_brush_ = shared.compositor().CreateHostBackdropBrush();
                }
                if (fallback_host_brush_) {
                    backdrop_visual_.Brush(fallback_host_brush_);
                    has_brush = true;
                }
            } catch (...) {
            }
        }
        backdrop_visual_.IsVisible(has_brush);

        if (has_brush) {
            auto clip_d2d = build_dock_fill_geometry(
                shared.d2d_factory(),
                body_w * dpr,
                body_h * dpr,
                ear_r * dpr,
                cfg.corner_radius * dpr,
                cfg.shape,
                cfg.position,
                1.0f,
                0.0f,
                pop_headroom * dpr
            );
            if (clip_d2d) {
                auto comp_path = make_composition_path_from_d2d(clip_d2d.get());
                if (comp_path) {
                    auto path_geom = shared.compositor().CreatePathGeometry(comp_path);
                    auto geom_clip = shared.compositor().CreateGeometricClip(path_geom);
                    backdrop_visual_.Clip(geom_clip);
                }
            }
        }

        // Keep edge_refract_visual_ off in DWM mode for 1:1 parity with Rust backdrop_blur.rs
        edge_refract_visual_.IsVisible(false);
    } else {
        backdrop_visual_.IsVisible(false);
        backdrop_visual_.Brush(nullptr);
        edge_refract_visual_.IsVisible(false);
    }

    // Layer 1: Direct2D glass surface + optical overlays + dock chrome
    redraw_content_only(shared, cfg, body_w, body_h, dpr, layout, apps, telemetry, interaction, adaptive_light_blend);

    update_transform(offset_x_px, offset_y_px, opacity);
}

void DCompWindowSurface::redraw_content_only(
    DCompSharedDevice& shared,
    const NavbarConfig& cfg,
    float body_w,
    float body_h,
    float dpr,
    const DockLayoutResult& layout,
    const std::vector<DockAppItem>& apps,
    const SystemTrayTelemetry& telemetry,
    const DockInteractionRenderState& interaction,
    float adaptive_light_blend
) {
    if (!shared.is_ready() || body_w <= 0.0f || body_h <= 0.0f) return;
    if (attached_hwnd_ && (shared.device_generation() != seen_device_gen_ || !drawing_surface_)) {
        render(shared, cfg, body_w, body_h, dpr, last_offset_x_px_, last_offset_y_px_, last_opacity_, layout, apps, telemetry, interaction, optical_shader_active_, adaptive_light_blend);
        return;
    }
    if (!drawing_surface_) return;
    const float ear_r = compute_ear_radius(cfg);
    auto pal = compute_dock_glass_palette(cfg);
    if (adaptive_light_blend >= 0.0f) {
        pal.light_blend = std::clamp(adaptive_light_blend, 0.0f, 1.0f);
        pal.is_light = (pal.light_blend >= 0.5f);
        pal.is_custom_light = pal.is_light;
    }
    if (offscreen_dc_ && offscreen_bmp_ && surface_px_w_ > 0 && surface_px_h_ > 0) {
        offscreen_dc_->SetTarget(offscreen_bmp_.get());
        offscreen_dc_->BeginDraw();
        offscreen_dc_->SetUnitMode(D2D1_UNIT_MODE_DIPS);
        offscreen_dc_->SetDpi(96.0f * dpr, 96.0f * dpr);
        offscreen_dc_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        offscreen_dc_->SetTransform(D2D1::Matrix3x2F::Identity());
        offscreen_dc_->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
        if (morph_inset_x_css_ != 0.0f || morph_inset_y_css_ != 0.0f) {
            offscreen_dc_->SetTransform(D2D1::Matrix3x2F::Translation(morph_inset_x_css_, morph_inset_y_css_));
        }
        glass_renderer_.render_dock_surface(
            offscreen_dc_.get(),
            shared.d2d_factory(),
            shared.dwrite_factory(),
            cfg,
            pal,
            body_w,
            body_h,
            ear_r,
            dpr,
            layout,
            apps,
            telemetry,
            interaction,
            optical_shader_active_
        );
        HRESULT end_hr = offscreen_dc_->EndDraw();
        offscreen_dc_->SetTarget(nullptr);

        if (end_hr == D2DERR_RECREATE_TARGET || end_hr == DXGI_ERROR_DEVICE_REMOVED || end_hr == DXGI_ERROR_DEVICE_RESET) {
            if (shared.check_and_recover_device_lost(end_hr) && attached_hwnd_) {
                attach(shared, attached_hwnd_);
            }
            return;
        }
        if (SUCCEEDED(end_hr)) {
            auto surf_interop = drawing_surface_.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
            winrt::com_ptr<ID2D1DeviceContext> dc;
            POINT offset_pt{};
            if (SUCCEEDED(surf_interop->BeginDraw(nullptr, IID_PPV_ARGS(dc.put()), &offset_pt)) && dc) {
                dc->SetUnitMode(D2D1_UNIT_MODE_PIXELS);
                dc->SetTransform(D2D1::Matrix3x2F::Identity());
                dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
                D2D1_RECT_F dst = D2D1::RectF(
                    static_cast<float>(offset_pt.x),
                    static_cast<float>(offset_pt.y),
                    static_cast<float>(offset_pt.x + surface_px_w_),
                    static_cast<float>(offset_pt.y + surface_px_h_)
                );
                dc->DrawBitmap(offscreen_bmp_.get(), &dst, 1.0f, D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR, nullptr);
                dc->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
                dc->SetUnitMode(D2D1_UNIT_MODE_DIPS);
                HRESULT p_hr = surf_interop->EndDraw();
                if (FAILED(p_hr) && shared.check_and_recover_device_lost(p_hr) && attached_hwnd_) {
                    attach(shared, attached_hwnd_);
                }
            }
            return;
        }
    }

    auto surf_interop = drawing_surface_.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
    winrt::com_ptr<ID2D1DeviceContext> dc;
    POINT offset_pt{};
    if (SUCCEEDED(surf_interop->BeginDraw(nullptr, IID_PPV_ARGS(dc.put()), &offset_pt)) && dc) {
        dc->SetDpi(96.0f * dpr, 96.0f * dpr);
        dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        dc->SetTransform(D2D1::Matrix3x2F::Translation(offset_pt.x / dpr + morph_inset_x_css_, offset_pt.y / dpr + morph_inset_y_css_));
        dc->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
        glass_renderer_.render_dock_surface(
            dc.get(),
            shared.d2d_factory(),
            shared.dwrite_factory(),
            cfg,
            pal,
            body_w,
            body_h,
            ear_r,
            dpr,
            layout,
            apps,
            telemetry,
            interaction,
            optical_shader_active_
        );
        HRESULT p_hr = surf_interop->EndDraw();
        if (FAILED(p_hr) && shared.check_and_recover_device_lost(p_hr) && attached_hwnd_) {
            attach(shared, attached_hwnd_);
        }
    }
}

bool DCompWindowSurface::update_optical_refraction(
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
    float visual_offset_x_px,
    float visual_offset_y_px
) {
    out_pixels_changed = false;
    if (!shared.is_ready() || !shared.d3d_device()) return false;
    if (attached_hwnd_ && shared.device_generation() != seen_device_gen_) {
        capture.shutdown();
        if (!attach(shared, attached_hwnd_)) return false;
    }
    if (!backdrop_visual_) return false;

    const auto pal = compute_dock_glass_palette(cfg);
    if (!pal.use_native_blur || cfg.style != DockStyle::Liquid) {
        optical_shader_active_ = false;
        return false;
    }

    if (!liquid_shader_.initialize(shared.d3d_device())) {
        optical_stage_ = 1;
        optical_shader_active_ = false;
        return false;
    }

    const float ear_r = compute_ear_radius(cfg);
    const float pop_headroom = compute_dock_pop_headroom(cfg);
    const float alloc_w = (morph_canvas_w_css_ > 0.0f) ? morph_canvas_w_css_ : body_w;
    const float alloc_h = (morph_canvas_h_css_ > 0.0f) ? morph_canvas_h_css_ : body_h;
    const auto m = compute_dock_surface_metrics(alloc_w, alloc_h, ear_r, cfg.corner_radius, cfg.shape, cfg.position, dpr, pop_headroom);
    const auto m_cur = compute_dock_surface_metrics(body_w, body_h, ear_r, cfg.corner_radius, cfg.shape, cfg.position, dpr, pop_headroom);
    const int px_w = std::max(1, static_cast<int>(std::round(m.total_w * dpr)));
    const int px_h = std::max(1, static_cast<int>(std::round(m.total_h * dpr)));
    const int pad_px = static_cast<int>(std::round(28.0f * dpr));
    const int v_left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int v_top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int v_right = v_left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int v_bottom = v_top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if (v_right <= v_left || v_bottom <= v_top) return false;

    const float visual_x = static_cast<float>(win_screen_x) + visual_offset_x_px;
    const float visual_y = static_cast<float>(win_screen_y) + visual_offset_y_px;
    const int vis_l = static_cast<int>(std::floor(visual_x));
    const int vis_t = static_cast<int>(std::floor(visual_y));
    const int vis_r = static_cast<int>(std::ceil(visual_x)) + px_w;
    const int vis_b = static_cast<int>(std::ceil(visual_y)) + px_h;

    const int cap_left = std::clamp(vis_l - pad_px, v_left, v_right - 1);
    const int cap_top = std::clamp(vis_t - pad_px, v_top, v_bottom - 1);
    const int cap_right = std::clamp(vis_r + pad_px, cap_left + 1, v_right);
    const int cap_bottom = std::clamp(vis_b + pad_px, cap_top + 1, v_bottom);
    const int cap_w = cap_right - cap_left;
    const int cap_h = cap_bottom - cap_top;

    bool changed = false;
    if (!capture.acquire_region(shared.d3d_device(), cap_left, cap_top, cap_w, cap_h, changed)) {
        optical_stage_ = 2;
        return false;
    }

    const bool offset_changed = std::abs(visual_offset_x_px - last_optical_ox_px_) > 0.05f
        || std::abs(visual_offset_y_px - last_optical_oy_px_) > 0.05f
        || std::abs(body_w - last_optical_body_w_) > 0.05f
        || std::abs(body_h - last_optical_body_h_) > 0.05f
        || std::abs(morph_inset_x_css_ - last_optical_inset_x_) > 0.05f
        || std::abs(morph_inset_y_css_ - last_optical_inset_y_) > 0.05f;
    out_pixels_changed = changed;
    if (!changed && !offset_changed && !force_redraw && optical_shader_active_) {
        return true;
    }

    auto shader_brush = liquid_shader_.ensure_surface_brush(shared.d3d_device(), shared.compositor(), px_w, px_h);
    if (!shader_brush) {
        optical_stage_ = 3;
        return false;
    }

    LiquidGlassShaderParams sp{};
    sp.surface_w_px = static_cast<float>(px_w);
    sp.surface_h_px = static_cast<float>(px_h);
    sp.body_left_px = (m_cur.body_left + morph_inset_x_css_) * dpr;
    sp.body_top_px = (m_cur.body_top + morph_inset_y_css_) * dpr;
    sp.body_w_px = body_w * dpr;
    sp.body_h_px = body_h * dpr;
    sp.corner_radius_px = m_cur.rb * dpr;
    sp.ear_radius_px = m_cur.re * dpr;
    // Anchor HLSL sampling to the visual's true world-space screen position so auto-hide slide glides over live backdrop
    sp.pad_left_px = visual_x - static_cast<float>(capture.frame_screen_x());
    sp.pad_top_px = visual_y - static_cast<float>(capture.frame_screen_y());
    // Subtle silky 2D Gaussian blur in center + 12px curved rim optical refraction
    sp.center_blur_px = std::clamp(pal.effective_blur * 0.036f, 1.6f, 4.2f) * dpr;
    sp.edge_refract_px = 16.0f * dpr;
    sp.rim_width_px = 12.0f * dpr;
    sp.shape_mode = (cfg.shape == DockShape::Anchored) ? 1 : (cfg.shape == DockShape::FullWidth ? 2 : 0);
    sp.position_mode = (cfg.position == DockPosition::Top) ? 1
        : (cfg.position == DockPosition::Left ? 2 : (cfg.position == DockPosition::Right ? 3 : 0));
    sp.is_light = pal.is_custom_light;
    sp.src_is_rgba = false;

    bool rendered = false;
    if (capture.is_using_gdi_fallback()) {
        rendered = liquid_shader_.upload_and_render(
            shared.d3d_device(),
            capture.gdi_pixels().data(),
            capture.frame_width(),
            capture.frame_height(),
            sp
        );
    } else {
        rendered = liquid_shader_.render_from_srv(
            shared.d3d_device(),
            capture.srv(),
            capture.frame_width(),
            capture.frame_height(),
            sp
        );
    }
    if (!rendered) {
        optical_stage_ = 4;
        return false;
    }
    optical_stage_ = 10;
    last_optical_ox_px_ = visual_offset_x_px;
    last_optical_oy_px_ = visual_offset_y_px;
    last_optical_body_w_ = body_w;
    last_optical_body_h_ = body_h;
    last_optical_inset_x_ = morph_inset_x_css_;
    last_optical_inset_y_ = morph_inset_y_css_;

    backdrop_visual_.Offset(wfn::float3{ 0.0f, 0.0f, 0.0f });
    backdrop_visual_.Clip(nullptr);
    backdrop_visual_.Opacity(1.0f);
    backdrop_visual_.Brush(shader_brush);
    backdrop_visual_.IsVisible(true);
    edge_refract_visual_.IsVisible(false);
    optical_shader_active_ = true;
    return true;
}

bool DCompWindowSurface::update_optical_refraction_from_pixels(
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
    float visual_offset_x_px,
    float visual_offset_y_px
) {
    if (!shared.is_ready() || !shared.d3d_device() || !bgra_pixels || cap_w <= 0 || cap_h <= 0) {
        return false;
    }
    if (attached_hwnd_ && shared.device_generation() != seen_device_gen_) {
        if (!attach(shared, attached_hwnd_)) return false;
    }
    if (!backdrop_visual_) return false;

    const auto pal = compute_dock_glass_palette(cfg);
    if (!pal.use_native_blur || cfg.style != DockStyle::Liquid) {
        optical_shader_active_ = false;
        return false;
    }
    if (!liquid_shader_.initialize(shared.d3d_device())) {
        optical_stage_ = 1;
        optical_shader_active_ = false;
        return false;
    }

    const float ear_r = compute_ear_radius(cfg);
    const float pop_headroom = compute_dock_pop_headroom(cfg);
    const float alloc_w = (morph_canvas_w_css_ > 0.0f) ? morph_canvas_w_css_ : body_w;
    const float alloc_h = (morph_canvas_h_css_ > 0.0f) ? morph_canvas_h_css_ : body_h;
    const auto m = compute_dock_surface_metrics(alloc_w, alloc_h, ear_r, cfg.corner_radius, cfg.shape, cfg.position, dpr, pop_headroom);
    const auto m_cur = compute_dock_surface_metrics(body_w, body_h, ear_r, cfg.corner_radius, cfg.shape, cfg.position, dpr, pop_headroom);
    const int px_w = std::max(1, static_cast<int>(std::round(m.total_w * dpr)));
    const int px_h = std::max(1, static_cast<int>(std::round(m.total_h * dpr)));

    auto shader_brush = liquid_shader_.ensure_surface_brush(shared.d3d_device(), shared.compositor(), px_w, px_h);
    if (!shader_brush) {
        optical_stage_ = 3;
        return false;
    }

    LiquidGlassShaderParams sp{};
    sp.surface_w_px = static_cast<float>(px_w);
    sp.surface_h_px = static_cast<float>(px_h);
    sp.body_left_px = (m_cur.body_left + morph_inset_x_css_) * dpr;
    sp.body_top_px = (m_cur.body_top + morph_inset_y_css_) * dpr;
    sp.body_w_px = body_w * dpr;
    sp.body_h_px = body_h * dpr;
    sp.corner_radius_px = m_cur.rb * dpr;
    sp.ear_radius_px = m_cur.re * dpr;
    sp.pad_left_px = static_cast<float>(win_screen_x) + visual_offset_x_px - static_cast<float>(cap_left);
    sp.pad_top_px = static_cast<float>(win_screen_y) + visual_offset_y_px - static_cast<float>(cap_top);
    sp.center_blur_px = std::clamp(pal.effective_blur * 0.036f, 1.6f, 4.2f) * dpr;
    sp.edge_refract_px = 16.0f * dpr;
    sp.rim_width_px = 12.0f * dpr;
    sp.shape_mode = (cfg.shape == DockShape::Anchored) ? 1 : (cfg.shape == DockShape::FullWidth ? 2 : 0);
    sp.position_mode = (cfg.position == DockPosition::Top) ? 1
        : (cfg.position == DockPosition::Left ? 2 : (cfg.position == DockPosition::Right ? 3 : 0));
    sp.is_light = pal.is_custom_light;
    sp.src_is_rgba = false;

    if (!liquid_shader_.upload_and_render(shared.d3d_device(), bgra_pixels, cap_w, cap_h, sp)) {
        optical_stage_ = 4;
        return false;
    }
    optical_stage_ = 11;
    last_optical_ox_px_ = visual_offset_x_px;
    last_optical_oy_px_ = visual_offset_y_px;
    last_optical_body_w_ = body_w;
    last_optical_body_h_ = body_h;
    last_optical_inset_x_ = morph_inset_x_css_;
    last_optical_inset_y_ = morph_inset_y_css_;

    backdrop_visual_.Offset(wfn::float3{ 0.0f, 0.0f, 0.0f });
    backdrop_visual_.Clip(nullptr);
    backdrop_visual_.Opacity(1.0f);
    backdrop_visual_.Brush(shader_brush);
    backdrop_visual_.IsVisible(true);
    edge_refract_visual_.IsVisible(false);
    optical_shader_active_ = true;
    return true;
}

void DCompWindowSurface::set_morph_canvas(float canvas_w_css, float canvas_h_css, float inset_x_css, float inset_y_css) {
    morph_canvas_w_css_ = canvas_w_css;
    morph_canvas_h_css_ = canvas_h_css;
    morph_inset_x_css_ = inset_x_css;
    morph_inset_y_css_ = inset_y_css;
}

void DCompWindowSurface::clear_morph_canvas() {
    morph_canvas_w_css_ = 0.0f;
    morph_canvas_h_css_ = 0.0f;
    morph_inset_x_css_ = 0.0f;
    morph_inset_y_css_ = 0.0f;
}

void DCompWindowSurface::update_transform(float offset_x_px, float offset_y_px, float opacity) {
    last_offset_x_px_ = offset_x_px;
    last_offset_y_px_ = offset_y_px;
    last_opacity_ = opacity;
    if (!root_visual_) return;
    root_visual_.Offset(wfn::float3{ offset_x_px, offset_y_px, 0.0f });
    root_visual_.Opacity(std::clamp(opacity, 0.0f, 1.0f));
}

void DCompWindowSurface::invalidate_backdrop(DCompSharedDevice& shared) {
    if (optical_shader_active_) return;
    if (!shared.is_ready() || !backdrop_visual_ || !backdrop_visual_.IsVisible()) return;
    opacity_phase_ = !opacity_phase_;
    backdrop_visual_.Opacity(opacity_phase_ ? 0.996f : 1.0f);
    if (!blur_pair_[0] || !blur_pair_[1]) return;
    blur_phase_ = 1 - blur_phase_;
    try {
        auto fresh_host = shared.compositor().CreateHostBackdropBrush();
        blur_pair_[blur_phase_].SetSourceParameter(L"source", fresh_host);
        backdrop_visual_.Brush(blur_pair_[blur_phase_]);
        if (edge_refract_visual_ && edge_refract_visual_.IsVisible() && edge_refract_pair_[blur_phase_] && edge_composite_mask_) {
            auto fresh_edge_host = shared.compositor().CreateHostBackdropBrush();
            edge_refract_pair_[blur_phase_].SetSourceParameter(L"source", fresh_edge_host);
            edge_composite_mask_.Source(edge_refract_pair_[blur_phase_]);
            edge_refract_visual_.Opacity(opacity_phase_ ? 0.996f : 1.0f);
        }
    } catch (...) {
    }
}

} // namespace gili
