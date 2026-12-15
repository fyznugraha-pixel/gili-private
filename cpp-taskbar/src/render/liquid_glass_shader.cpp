#include "render/liquid_glass_shader.h"

#include <d3dcompiler.h>
#include <windows.ui.composition.interop.h>

#include <algorithm>
#include <cstring>

namespace gili {

namespace wuc = winrt::Windows::UI::Composition;

namespace {

struct alignas(16) LiquidGlassCB {
    float surface_size[2];
    float body_origin[2];
    float body_size[2];
    float radii[2];      // x = corner_radius_px, y = ear_radius_px
    float pad_and_blur[4]; // x = pad_left_px, y = center_blur_px, z = edge_refract_px, w = rim_width_px
    float modes[4];      // x = shape_mode, y = pos_mode, z = is_light, w = src_is_rgba
    float src_size[2];
    float pad_extra[2];  // x = pad_top_px, y = 0
};

constexpr const char* kLiquidGlassHlsl = R"HLSL(
Texture2D<float4> gBackdrop : register(t0);
SamplerState gLinearClamp : register(s0);

cbuffer GlassParams : register(b0) {
    float2 uSurfaceSize;
    float2 uBodyOrigin;
    float2 uBodySize;
    float2 uRadii;       // x = rb, y = re
    float4 uOptics;      // x = padPx, y = centerBlurPx, z = edgeRefractPx, w = rimWidthPx
    float4 uModes;       // x = shape(0=float,1=anch,2=fw), y = pos(0=bot,1=top,2=left,3=right), z = isLight, w = srcRgba
    float2 uSrcSize;
    float2 uPadExtra;    // x = padTopPx
};

struct VSOut {
    float4 pos : SV_Position;
    float2 uv  : TEXCOORD0;
};

VSOut VSMain(uint vid : SV_VertexID) {
    VSOut o;
    // Clockwise fullscreen triangle in D3D11 NDC: (-1,-1) -> (-1,+3) -> (+3,-1)
    float2 p = float2((vid == 2) ? 3.0 : -1.0, (vid == 1) ? 3.0 : -1.0);
    o.pos = float4(p, 0.0, 1.0);
    o.uv = float2((p.x + 1.0) * 0.5, (1.0 - p.y) * 0.5);
    return o;
}

float sdRoundedBox(float2 p, float2 halfSize, float r) {
    float rr = min(r, min(halfSize.x, halfSize.y));
    float2 q = abs(p) - (halfSize - rr);
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - rr;
}

// Signed distance to the exact dock shape (negative inside, 0 on exposed glass perimeter).
// When extendBezel is true, the bezel-flush edge of Anchored/FullWidth docks is pushed outward
// so the screen-edge boundary has zero fake rim refraction and merges seamlessly into the bezel.
float sdDockImpl(float2 px, bool extendBezel) {
    int shape = (int)(uModes.x + 0.5);
    int pos   = (int)(uModes.y + 0.5);
    float rb = uRadii.x;
    float re = uRadii.y;

    float2 bodyCenter = uBodyOrigin + uBodySize * 0.5;
    float2 halfBody = uBodySize * 0.5;

    if (shape == 2) {
        float2 c = bodyCenter;
        float2 h = halfBody;
        if (extendBezel) {
            if (pos == 0) { c.y += 24.0; h.y += 24.0; c.x += 0.0; h.x += 24.0; }
            else if (pos == 1) { c.y -= 24.0; h.y += 24.0; h.x += 24.0; }
            else if (pos == 2) { c.x -= 24.0; h.x += 24.0; h.y += 24.0; }
            else { c.x += 24.0; h.x += 24.0; h.y += 24.0; }
        }
        return sdRoundedBox(px - c, h, 0.0);
    }
    if (shape == 0) {
        return sdRoundedBox(px - bodyCenter, halfBody, rb);
    }

    float ext = extendBezel ? max(rb, 28.0) : rb;
    float2 extCenter = bodyCenter;
    float2 extHalf = halfBody;
    if (pos == 0) { extCenter.y += ext * 0.5; extHalf.y += ext * 0.5; }
    else if (pos == 1) { extCenter.y -= ext * 0.5; extHalf.y += ext * 0.5; }
    else if (pos == 2) { extCenter.x -= ext * 0.5; extHalf.x += ext * 0.5; }
    else { extCenter.x += ext * 0.5; extHalf.x += ext * 0.5; }

    float dBody = sdRoundedBox(px - extCenter, extHalf, rb);
    if (!extendBezel) {
        float dBounds = sdRoundedBox(px - uSurfaceSize * 0.5, uSurfaceSize * 0.5, 0.0);
        dBody = max(dBody, dBounds);
    }

    if (re < 0.5) {
        return dBody;
    }

    // Seamless concave ear fillets: extend each ear box inward by +re into the body so
    // there is ZERO internal wall at bodyLeft/bodyRight (or bodyTop/bodyBottom)
    float dEar = 1e6;
    if (pos == 0) {
        float bl = uBodyOrigin.x;
        float br = uBodyOrigin.x + uBodySize.x;
        float bh = uBodyOrigin.y + uBodySize.y;
        float bExt = extendBezel ? 28.0 : 0.0;
        float earH = re + bExt;
        float earCy = bh - re + earH * 0.5;
        float2 earBoxL = float2(bl, earCy);
        float2 earBoxR = float2(br, earCy);
        float dL = max(sdRoundedBox(px - earBoxL, float2(re, earH * 0.5), 0.0), -(length(px - float2(bl - re, bh - re)) - re));
        float dR = max(sdRoundedBox(px - earBoxR, float2(re, earH * 0.5), 0.0), -(length(px - float2(br + re, bh - re)) - re));
        dEar = min(dL, dR);
    } else if (pos == 1) {
        float bl = uBodyOrigin.x;
        float br = uBodyOrigin.x + uBodySize.x;
        float bt = uBodyOrigin.y;
        float bExt = extendBezel ? 28.0 : 0.0;
        float earH = re + bExt;
        float earCy = bt + re - earH * 0.5;
        float2 earBoxL = float2(bl, earCy);
        float2 earBoxR = float2(br, earCy);
        float dL = max(sdRoundedBox(px - earBoxL, float2(re, earH * 0.5), 0.0), -(length(px - float2(bl - re, bt + re)) - re));
        float dR = max(sdRoundedBox(px - earBoxR, float2(re, earH * 0.5), 0.0), -(length(px - float2(br + re, bt + re)) - re));
        dEar = min(dL, dR);
    } else if (pos == 2) {
        float bt = uBodyOrigin.y;
        float bb = uBodyOrigin.y + uBodySize.y;
        float bl = uBodyOrigin.x;
        float bExt = extendBezel ? 28.0 : 0.0;
        float earW = re + bExt;
        float earCx = bl + re - earW * 0.5;
        float2 earBoxT = float2(earCx, bt);
        float2 earBoxB = float2(earCx, bb);
        float dT = max(sdRoundedBox(px - earBoxT, float2(earW * 0.5, re), 0.0), -(length(px - float2(bl + re, bt - re)) - re));
        float dB = max(sdRoundedBox(px - earBoxB, float2(earW * 0.5, re), 0.0), -(length(px - float2(bl + re, bb + re)) - re));
        dEar = min(dT, dB);
    } else {
        float bt = uBodyOrigin.y;
        float bb = uBodyOrigin.y + uBodySize.y;
        float bw = uBodyOrigin.x + uBodySize.x;
        float bExt = extendBezel ? 28.0 : 0.0;
        float earW = re + bExt;
        float earCx = bw - re + earW * 0.5;
        float2 earBoxT = float2(earCx, bt);
        float2 earBoxB = float2(earCx, bb);
        float dT = max(sdRoundedBox(px - earBoxT, float2(earW * 0.5, re), 0.0), -(length(px - float2(bw - re, bt - re)) - re));
        float dB = max(sdRoundedBox(px - earBoxB, float2(earW * 0.5, re), 0.0), -(length(px - float2(bw - re, bb + re)) - re));
        dEar = min(dT, dB);
    }

    return min(dBody, dEar);
}

float3 sampleTex(float2 srcPx) {
    float2 uv = clamp(srcPx / max(uSrcSize, float2(1.0, 1.0)), float2(0.001, 0.001), float2(0.999, 0.999));
    float4 s = gBackdrop.Sample(gLinearClamp, uv);
    return (uModes.w > 0.5) ? s.bgr : s.rgb;
}

// Continuous 13-tap true 1D Gaussian kernel (when run H then V = 169-tap silky smooth 2D Gaussian, zero ghosting!)
float3 sampleGaussian1D(float2 centerPx, float2 axis, float sigma) {
    if (sigma < 0.35) {
        return sampleTex(centerPx);
    }
    float invTwoSigma2 = 1.0 / (2.0 * sigma * sigma);
    float3 acc = sampleTex(centerPx);
    float wSum = 1.0;
    [unroll]
    for (int k = 1; k <= 6; ++k) {
        // Step at 0.45*sigma per tap so neighboring bilinear taps overlap smoothly with zero ringing
        float offset = (float)k * max(0.75, sigma * 0.45);
        float w = exp(-(offset * offset) * invTwoSigma2);
        acc += (sampleTex(centerPx + axis * offset) + sampleTex(centerPx - axis * offset)) * w;
        wSum += 2.0 * w;
    }
    return acc / wSum;
}

// Pass 1: Horizontal separable Gaussian blur across the captured backdrop strip
float4 PSBlurH(VSOut i) : SV_Target {
    float2 srcPx = i.uv * uSrcSize;
    float sigma = uOptics.y;
    float3 c = sampleGaussian1D(srcPx, float2(1.0, 0.0), sigma);
    return float4(c, 1.0);
}

float3 boostVibrancy(float3 col, float sat) {
    float lum = dot(col, float3(0.299, 0.587, 0.114));
    return saturate(lerp(float3(lum, lum, lum), col, sat));
}

// Pass 2: Vertical separable Gaussian blur + tight optical edge refraction + clean silky glass finish
float4 PSMain(VSOut i) : SV_Target {
    float2 px = i.uv * uSurfaceSize;
    float dClip = sdDockImpl(px, false);

    // Smooth 1px anti-aliased shape mask
    float mask = saturate(0.5 - dClip);
    if (mask <= 0.001) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }

    // Optical SDF ignores bezel-touching edge so only exposed curved rims refract
    float d = sdDockImpl(px, true);
    float2 eps = float2(1.0, 0.0);
    float2 grad = float2(
        sdDockImpl(px + eps.xy, true) - sdDockImpl(px - eps.xy, true),
        sdDockImpl(px + eps.yx, true) - sdDockImpl(px - eps.yx, true)
    );
    float gLen = max(length(grad), 1e-4);
    float2 nrm = grad / gLen;

    float padLeft = uOptics.x;
    float padTop = uPadExtra.x;
    float sigmaV = uOptics.y;
    float refractMax = uOptics.z;
    float rimWidth = max(uOptics.w, 4.0);

    // t = 0 right at the glass edge, t = 1 in the flat smooth interior
    float t = saturate((-d) / rimWidth);
    float edgeFactor = 1.0 - t;

    // Taper refraction smoothly to 0 across the thin concave ear tips so they never clamp/smear
    // the monitor bezel edge pixel row into white streaks
    float earTaper = 1.0;
    int shapeMode = (int)(uModes.x + 0.5);
    int posMode = (int)(uModes.y + 0.5);
    if (shapeMode == 1 && uRadii.y > 0.5) {
        if (posMode == 0 || posMode == 1) {
            float inL = saturate((px.x - uBodyOrigin.x) / max(uRadii.x, 8.0));
            float inR = saturate(((uBodyOrigin.x + uBodySize.x) - px.x) / max(uRadii.x, 8.0));
            earTaper = min(inL, inR);
        } else {
            float inT = saturate((px.y - uBodyOrigin.y) / max(uRadii.x, 8.0));
            float inB = saturate(((uBodyOrigin.y + uBodySize.y) - px.y) / max(uRadii.x, 8.0));
            earTaper = min(inT, inB);
        }
    }

    // Balanced curved-bezel refraction concentrated inside the outer ~11px rim band
    float curveSlope = pow(edgeFactor, 1.65) * earTaper;
    float refractMag = curveSlope * refractMax;
    float2 baseSrcPx = px + float2(padLeft, padTop);
    float2 disp = -nrm * refractMag;

    // Vertical Gaussian pass completes true silky 2D Gaussian blur (zero double-text/ringing!)
    float chromaSplit = pow(edgeFactor, 2.0) * 1.8 * earTaper;
    float3 col;
    if (chromaSplit > 0.10) {
        float3 cR = sampleGaussian1D(baseSrcPx + disp - nrm * chromaSplit, float2(0.0, 1.0), sigmaV);
        float3 cG = sampleGaussian1D(baseSrcPx + disp, float2(0.0, 1.0), sigmaV);
        float3 cB = sampleGaussian1D(baseSrcPx + disp + nrm * chromaSplit, float2(0.0, 1.0), sigmaV);
        col = float3(cR.r, cG.g, cB.b);
    } else {
        col = sampleGaussian1D(baseSrcPx + disp, float2(0.0, 1.0), sigmaV);
    }

    // Clean Apple optical vibrancy boost
    col = boostVibrancy(col, lerp(1.12, 1.28, edgeFactor));

    // True crystal-clear iOS Liquid Glass: directional corner/shoulder specular catchlights
    // instead of a uniform flat bar across the entire top edge.
    float normX = saturate((px.x - uBodyOrigin.x) / max(uBodySize.x, 1.0));
    float sideBias = smoothstep(0.15, 0.92, abs(normX - 0.5) * 2.0);

    // Dual diagonal studio catchlights hugging the curved top-left & top-right corners
    float2 lightTL = normalize(float2(-0.76, -0.65));
    float2 lightTR = normalize(float2(0.80, -0.60));
    if (posMode == 1) {
        lightTL.y = -lightTL.y;
        lightTR.y = -lightTR.y;
    }
    float specTL = pow(saturate(dot(nrm, lightTL)), 4.5);
    float specTR = pow(saturate(dot(nrm, lightTR)), 5.5);

    float rimTight = pow(edgeFactor, 2.5);
    float rimCrisp = pow(edgeFactor, 3.8);
    // Keep Full-Width top edge completely free of a glowing white line; reserve catchlights for Floating/Anchored
    float specScale = (shapeMode == 2) ? 0.0 : 1.0;
    float cornerCatchlight = (specTL * 0.44 + specTR * 0.30) * rimTight * specScale;
    // Whisper-thin optical edge across the center, brightening naturally near corners/sides
    float splitEdgeSheen = rimCrisp * lerp(0.035, 0.14, sideBias) * specScale;

    float3 lightSpec = float3(0.97, 0.99, 1.0);
    // Ultra-light 3.5% crystal clarity sheen so background passes through crystal-clear
    col = lerp(col, lightSpec, 0.035);
    col = saturate(col + lightSpec * (cornerCatchlight + splitEdgeSheen) * earTaper);

    return float4(col * mask, mask);
}
)HLSL";

} // namespace

bool LiquidGlassShaderPass::initialize(ID3D11Device* d3d_device) {
    if (!d3d_device) return false;
    if (owner_device_ && owner_device_ != d3d_device) {
        shutdown();
    }
    if (owner_device_ == d3d_device && vs_ && ps_ && ps_blur_h_ && cbuf_ && sampler_ && rasterizer_) {
        return true;
    }

    winrt::com_ptr<ID3DBlob> vs_blob;
    winrt::com_ptr<ID3DBlob> ps_h_blob;
    winrt::com_ptr<ID3DBlob> ps_blob;
    winrt::com_ptr<ID3DBlob> err_blob;

    UINT flags = D3DCOMPILE_OPTIMIZATION_LEVEL3;
    HRESULT hr = D3DCompile(
        kLiquidGlassHlsl, std::strlen(kLiquidGlassHlsl), "liquid_glass.hlsl",
        nullptr, nullptr, "VSMain", "vs_5_0", flags, 0, vs_blob.put(), err_blob.put()
    );
    if (FAILED(hr) || !vs_blob) return false;

    err_blob = nullptr;
    hr = D3DCompile(
        kLiquidGlassHlsl, std::strlen(kLiquidGlassHlsl), "liquid_glass.hlsl",
        nullptr, nullptr, "PSBlurH", "ps_5_0", flags, 0, ps_h_blob.put(), err_blob.put()
    );
    if (FAILED(hr) || !ps_h_blob) return false;

    err_blob = nullptr;
    hr = D3DCompile(
        kLiquidGlassHlsl, std::strlen(kLiquidGlassHlsl), "liquid_glass.hlsl",
        nullptr, nullptr, "PSMain", "ps_5_0", flags, 0, ps_blob.put(), err_blob.put()
    );
    if (FAILED(hr) || !ps_blob) return false;

    if (FAILED(d3d_device->CreateVertexShader(vs_blob->GetBufferPointer(), vs_blob->GetBufferSize(), nullptr, vs_.put()))) {
        shutdown();
        return false;
    }
    if (FAILED(d3d_device->CreatePixelShader(ps_h_blob->GetBufferPointer(), ps_h_blob->GetBufferSize(), nullptr, ps_blur_h_.put()))) {
        shutdown();
        return false;
    }
    if (FAILED(d3d_device->CreatePixelShader(ps_blob->GetBufferPointer(), ps_blob->GetBufferSize(), nullptr, ps_.put()))) {
        shutdown();
        return false;
    }

    D3D11_BUFFER_DESC cbd{};
    cbd.ByteWidth = sizeof(LiquidGlassCB);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(d3d_device->CreateBuffer(&cbd, nullptr, cbuf_.put()))) {
        shutdown();
        return false;
    }

    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(d3d_device->CreateSamplerState(&sd, sampler_.put()))) {
        shutdown();
        return false;
    }

    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(d3d_device->CreateRasterizerState(&rd, rasterizer_.put()))) {
        shutdown();
        return false;
    }
    rd.ScissorEnable = TRUE;
    if (FAILED(d3d_device->CreateRasterizerState(&rd, scissor_rasterizer_.put()))) {
        shutdown();
        return false;
    }

    owner_device_ = d3d_device;
    return true;
}

void LiquidGlassShaderPass::shutdown() {
    owner_device_ = nullptr;
    out_d2d_bmp_ = nullptr;
    out_rtv_ = nullptr;
    out_tex_ = nullptr;
    out_d2d_dc_ = nullptr;
    out_w_ = 0;
    out_h_ = 0;
    comp_brush_ = nullptr;
    comp_surface_ = nullptr;
    rtv_ = nullptr;
    swap_chain_ = nullptr;
    blur_h_srv_ = nullptr;
    blur_h_rtv_ = nullptr;
    blur_h_tex_ = nullptr;
    blur_h_valid_ = false;
    src_srv_ = nullptr;
    src_tex_ = nullptr;
    scissor_rasterizer_ = nullptr;
    rasterizer_ = nullptr;
    sampler_ = nullptr;
    cbuf_ = nullptr;
    ps_blur_h_ = nullptr;
    ps_ = nullptr;
    vs_ = nullptr;
    swap_w_ = 0;
    swap_h_ = 0;
    src_tex_w_ = 0;
    src_tex_h_ = 0;
    blur_h_w_ = 0;
    blur_h_h_ = 0;
}

wuc::CompositionSurfaceBrush LiquidGlassShaderPass::ensure_surface_brush(
    ID3D11Device* d3d_device,
    const wuc::Compositor& comp,
    int px_w,
    int px_h
) {
    if (!d3d_device || !comp || px_w <= 0 || px_h <= 0) return nullptr;
    if (comp_brush_ && swap_chain_ && swap_w_ == px_w && swap_h_ == px_h) {
        return comp_brush_;
    }

    comp_brush_ = nullptr;
    comp_surface_ = nullptr;
    rtv_ = nullptr;
    swap_chain_ = nullptr;

    winrt::com_ptr<IDXGIDevice> dxgi_dev;
    if (FAILED(d3d_device->QueryInterface(IID_PPV_ARGS(dxgi_dev.put())))) return nullptr;
    winrt::com_ptr<IDXGIAdapter> adapter;
    if (FAILED(dxgi_dev->GetAdapter(adapter.put()))) return nullptr;
    winrt::com_ptr<IDXGIFactory2> factory;
    if (FAILED(adapter->GetParent(IID_PPV_ARGS(factory.put())))) return nullptr;

    DXGI_SWAP_CHAIN_DESC1 scd{};
    scd.Width = static_cast<UINT>(px_w);
    scd.Height = static_cast<UINT>(px_h);
    scd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 2;
    scd.Scaling = DXGI_SCALING_STRETCH;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    scd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

    if (FAILED(factory->CreateSwapChainForComposition(d3d_device, &scd, nullptr, swap_chain_.put())) || !swap_chain_) {
        return nullptr;
    }

    winrt::com_ptr<ID3D11Texture2D> backbuf;
    if (FAILED(swap_chain_->GetBuffer(0, IID_PPV_ARGS(backbuf.put())))) return nullptr;
    if (FAILED(d3d_device->CreateRenderTargetView(backbuf.get(), nullptr, rtv_.put()))) return nullptr;

    try {
        auto interop = comp.as<ABI::Windows::UI::Composition::ICompositorInterop>();
        ABI::Windows::UI::Composition::ICompositionSurface* raw_surf = nullptr;
        if (FAILED(interop->CreateCompositionSurfaceForSwapChain(swap_chain_.get(), &raw_surf)) || !raw_surf) {
            return nullptr;
        }
        comp_surface_ = wuc::ICompositionSurface(raw_surf, winrt::take_ownership_from_abi);
        comp_brush_ = comp.CreateSurfaceBrush(comp_surface_);
        comp_brush_.Stretch(wuc::CompositionStretch::Fill);
        swap_w_ = px_w;
        swap_h_ = px_h;
        return comp_brush_;
    } catch (...) {
        return nullptr;
    }
}

bool LiquidGlassShaderPass::ensure_source_texture(ID3D11Device* d3d_device, int w, int h) {
    if (src_tex_ && src_srv_ && src_tex_w_ == w && src_tex_h_ == h) {
        return true;
    }
    src_srv_ = nullptr;
    src_tex_ = nullptr;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = static_cast<UINT>(w);
    td.Height = static_cast<UINT>(h);
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DYNAMIC;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    if (FAILED(d3d_device->CreateTexture2D(&td, nullptr, src_tex_.put()))) return false;
    if (FAILED(d3d_device->CreateShaderResourceView(src_tex_.get(), nullptr, src_srv_.put()))) return false;
    src_tex_w_ = w;
    src_tex_h_ = h;
    return true;
}

bool LiquidGlassShaderPass::ensure_blur_h_target(ID3D11Device* d3d_device, int w, int h) {
    if (blur_h_tex_ && blur_h_rtv_ && blur_h_srv_ && blur_h_w_ == w && blur_h_h_ == h) {
        return true;
    }
    blur_h_srv_ = nullptr;
    blur_h_rtv_ = nullptr;
    blur_h_tex_ = nullptr;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = static_cast<UINT>(w);
    td.Height = static_cast<UINT>(h);
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    if (FAILED(d3d_device->CreateTexture2D(&td, nullptr, blur_h_tex_.put()))) return false;
    if (FAILED(d3d_device->CreateRenderTargetView(blur_h_tex_.get(), nullptr, blur_h_rtv_.put()))) return false;
    if (FAILED(d3d_device->CreateShaderResourceView(blur_h_tex_.get(), nullptr, blur_h_srv_.put()))) return false;
    blur_h_w_ = w;
    blur_h_h_ = h;
    return true;
}

bool LiquidGlassShaderPass::render_from_srv(
    ID3D11Device* d3d_device,
    ID3D11ShaderResourceView* src_srv,
    int src_w,
    int src_h,
    const LiquidGlassShaderParams& params
) {
    if (!d3d_device || !vs_ || !ps_ || !ps_blur_h_ || !swap_chain_ || !rtv_ || !src_srv || src_w <= 0 || src_h <= 0) {
        return false;
    }
    if (!ensure_blur_h_target(d3d_device, src_w, src_h)) {
        return false;
    }

    winrt::com_ptr<ID3D11DeviceContext> ctx;
    d3d_device->GetImmediateContext(ctx.put());
    if (!ctx) return false;

    // Update optical constant buffer
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(cbuf_.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        LiquidGlassCB cb{};
        cb.surface_size[0] = params.surface_w_px;
        cb.surface_size[1] = params.surface_h_px;
        cb.body_origin[0] = params.body_left_px;
        cb.body_origin[1] = params.body_top_px;
        cb.body_size[0] = params.body_w_px;
        cb.body_size[1] = params.body_h_px;
        cb.radii[0] = params.corner_radius_px;
        cb.radii[1] = params.ear_radius_px;
        cb.pad_and_blur[0] = params.pad_left_px;
        cb.pad_and_blur[1] = params.center_blur_px;
        cb.pad_and_blur[2] = params.edge_refract_px;
        cb.pad_and_blur[3] = params.rim_width_px;
        cb.modes[0] = static_cast<float>(params.shape_mode);
        cb.modes[1] = static_cast<float>(params.position_mode);
        cb.modes[2] = params.is_light ? 1.0f : 0.0f;
        cb.modes[3] = params.src_is_rgba ? 1.0f : 0.0f;
        cb.src_size[0] = static_cast<float>(src_w);
        cb.src_size[1] = static_cast<float>(src_h);
        cb.pad_extra[0] = params.pad_top_px;
        cb.pad_extra[1] = 0.0f;
        std::memcpy(mapped.pData, &cb, sizeof(cb));
        ctx->Unmap(cbuf_.get(), 0);
    }

    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(vs_.get(), nullptr, 0);
    ctx->RSSetState(rasterizer_.get());
    ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFFu);

    ID3D11Buffer* cbs[1] = { cbuf_.get() };
    ctx->PSSetConstantBuffers(0, 1, cbs);
    ID3D11SamplerState* samps[1] = { sampler_.get() };
    ctx->PSSetSamplers(0, 1, samps);

    ID3D11ShaderResourceView* null_srv[1] = { nullptr };

    // Pass 1: Horizontal true 1D Gaussian blur -> blur_h_tex_
    {
        ID3D11RenderTargetView* h_rtvs[1] = { blur_h_rtv_.get() };
        ctx->OMSetRenderTargets(1, h_rtvs, nullptr);

        D3D11_VIEWPORT vp_h{};
        vp_h.Width = static_cast<float>(src_w);
        vp_h.Height = static_cast<float>(src_h);
        vp_h.MinDepth = 0.0f;
        vp_h.MaxDepth = 1.0f;
        ctx->RSSetViewports(1, &vp_h);

        ctx->PSSetShader(ps_blur_h_.get(), nullptr, 0);
        ID3D11ShaderResourceView* srvs[1] = { src_srv };
        ctx->PSSetShaderResources(0, 1, srvs);
        ctx->Draw(3, 0);
        ctx->PSSetShaderResources(0, 1, null_srv);
    }

    // Pass 2: Vertical Gaussian blur + tight optical rim refraction -> DirectComposition SwapChain
    // (blur_h_tex_ is already BGRA in hardware order, so flip src_is_rgba=0 if needed)
    if (params.src_is_rgba) {
        if (SUCCEEDED(ctx->Map(cbuf_.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            LiquidGlassCB cb{};
            cb.surface_size[0] = params.surface_w_px;
            cb.surface_size[1] = params.surface_h_px;
            cb.body_origin[0] = params.body_left_px;
            cb.body_origin[1] = params.body_top_px;
            cb.body_size[0] = params.body_w_px;
            cb.body_size[1] = params.body_h_px;
            cb.radii[0] = params.corner_radius_px;
            cb.radii[1] = params.ear_radius_px;
            cb.pad_and_blur[0] = params.pad_left_px;
            cb.pad_and_blur[1] = params.center_blur_px;
            cb.pad_and_blur[2] = params.edge_refract_px;
            cb.pad_and_blur[3] = params.rim_width_px;
            cb.modes[0] = static_cast<float>(params.shape_mode);
            cb.modes[1] = static_cast<float>(params.position_mode);
            cb.modes[2] = params.is_light ? 1.0f : 0.0f;
            cb.modes[3] = 0.0f;
            cb.src_size[0] = static_cast<float>(src_w);
            cb.src_size[1] = static_cast<float>(src_h);
            cb.pad_extra[0] = params.pad_top_px;
            cb.pad_extra[1] = 0.0f;
            std::memcpy(mapped.pData, &cb, sizeof(cb));
            ctx->Unmap(cbuf_.get(), 0);
        }
    }

    {
        ID3D11RenderTargetView* rtvs[1] = { rtv_.get() };
        ctx->OMSetRenderTargets(1, rtvs, nullptr);

        D3D11_VIEWPORT vp{};
        vp.Width = static_cast<float>(swap_w_);
        vp.Height = static_cast<float>(swap_h_);
        vp.MinDepth = 0.0f;
        vp.MaxDepth = 1.0f;
        ctx->RSSetViewports(1, &vp);

        const float clear_col[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        ctx->ClearRenderTargetView(rtv_.get(), clear_col);

        ctx->PSSetShader(ps_.get(), nullptr, 0);
        ID3D11ShaderResourceView* srvs[1] = { blur_h_srv_.get() };
        ctx->PSSetShaderResources(0, 1, srvs);
        ctx->Draw(3, 0);
        ctx->PSSetShaderResources(0, 1, null_srv);
    }

    return SUCCEEDED(swap_chain_->Present(0, 0));
}

bool LiquidGlassShaderPass::upload_and_render(
    ID3D11Device* d3d_device,
    const uint8_t* src_pixels,
    int src_w,
    int src_h,
    const LiquidGlassShaderParams& params
) {
    if (!d3d_device || !src_pixels || src_w <= 0 || src_h <= 0) return false;
    if (!ensure_source_texture(d3d_device, src_w, src_h)) return false;

    winrt::com_ptr<ID3D11DeviceContext> ctx;
    d3d_device->GetImmediateContext(ctx.put());
    if (!ctx) return false;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(src_tex_.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        const size_t src_stride = static_cast<size_t>(src_w) * 4;
        auto* dst = static_cast<uint8_t*>(mapped.pData);
        for (int y = 0; y < src_h; ++y) {
            std::memcpy(dst + static_cast<size_t>(y) * mapped.RowPitch, src_pixels + static_cast<size_t>(y) * src_stride, src_stride);
        }
        ctx->Unmap(src_tex_.get(), 0);
    } else {
        return false;
    }

    return render_from_srv(d3d_device, src_srv_.get(), src_w, src_h, params);
}

bool LiquidGlassShaderPass::ensure_output_bitmap(
    ID3D11Device* d3d_device,
    ID2D1DeviceContext* d2d_dc,
    int px_w,
    int px_h
) {
    if (!d3d_device || !d2d_dc || px_w <= 0 || px_h <= 0) return false;
    if (out_tex_ && out_rtv_ && out_d2d_bmp_ && out_d2d_dc_ == d2d_dc && out_w_ == px_w && out_h_ == px_h) {
        return true;
    }

    out_d2d_bmp_ = nullptr;
    out_rtv_ = nullptr;
    out_tex_ = nullptr;
    out_d2d_dc_ = nullptr;
    out_w_ = 0;
    out_h_ = 0;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = static_cast<UINT>(px_w);
    td.Height = static_cast<UINT>(px_h);
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    if (FAILED(d3d_device->CreateTexture2D(&td, nullptr, out_tex_.put())) || !out_tex_) return false;
    if (FAILED(d3d_device->CreateRenderTargetView(out_tex_.get(), nullptr, out_rtv_.put())) || !out_rtv_) {
        out_tex_ = nullptr;
        return false;
    }

    winrt::com_ptr<IDXGISurface> dxgi_surf;
    if (FAILED(out_tex_->QueryInterface(IID_PPV_ARGS(dxgi_surf.put()))) || !dxgi_surf) {
        out_rtv_ = nullptr;
        out_tex_ = nullptr;
        return false;
    }

    D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f,
        96.0f
    );
    if (FAILED(d2d_dc->CreateBitmapFromDxgiSurface(dxgi_surf.get(), &bp, out_d2d_bmp_.put())) || !out_d2d_bmp_) {
        out_rtv_ = nullptr;
        out_tex_ = nullptr;
        return false;
    }

    out_d2d_dc_ = d2d_dc;
    out_w_ = px_w;
    out_h_ = px_h;
    return true;
}

bool LiquidGlassShaderPass::prepare_blur_h_from_srv(
    ID3D11Device* d3d_device,
    ID3D11ShaderResourceView* src_srv,
    int src_w,
    int src_h,
    float center_blur_px,
    bool src_is_rgba
) {
    if (!d3d_device || !vs_ || !ps_blur_h_ || !src_srv || src_w <= 0 || src_h <= 0) return false;
    if (!ensure_blur_h_target(d3d_device, src_w, src_h)) return false;

    winrt::com_ptr<ID3D11DeviceContext> ctx;
    d3d_device->GetImmediateContext(ctx.put());
    if (!ctx) return false;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(cbuf_.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        LiquidGlassCB cb{};
        cb.pad_and_blur[1] = center_blur_px;
        cb.modes[3] = src_is_rgba ? 1.0f : 0.0f;
        cb.src_size[0] = static_cast<float>(src_w);
        cb.src_size[1] = static_cast<float>(src_h);
        std::memcpy(mapped.pData, &cb, sizeof(cb));
        ctx->Unmap(cbuf_.get(), 0);
    }

    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(vs_.get(), nullptr, 0);
    ctx->RSSetState(rasterizer_.get());
    ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFFu);

    ID3D11Buffer* cbs[1] = { cbuf_.get() };
    ctx->PSSetConstantBuffers(0, 1, cbs);
    ID3D11SamplerState* samps[1] = { sampler_.get() };
    ctx->PSSetSamplers(0, 1, samps);

    ID3D11RenderTargetView* h_rtvs[1] = { blur_h_rtv_.get() };
    ctx->OMSetRenderTargets(1, h_rtvs, nullptr);

    D3D11_VIEWPORT vp_h{};
    vp_h.Width = static_cast<float>(src_w);
    vp_h.Height = static_cast<float>(src_h);
    vp_h.MinDepth = 0.0f;
    vp_h.MaxDepth = 1.0f;
    ctx->RSSetViewports(1, &vp_h);

    ctx->PSSetShader(ps_blur_h_.get(), nullptr, 0);
    ID3D11ShaderResourceView* srvs[1] = { src_srv };
    ctx->PSSetShaderResources(0, 1, srvs);
    ctx->Draw(3, 0);

    ID3D11ShaderResourceView* null_srv[1] = { nullptr };
    ID3D11RenderTargetView* null_rtv[1] = { nullptr };
    ctx->PSSetShaderResources(0, 1, null_srv);
    ctx->OMSetRenderTargets(1, null_rtv, nullptr);
    blur_h_valid_ = true;
    return true;
}

bool LiquidGlassShaderPass::prepare_blur_h_from_pixels(
    ID3D11Device* d3d_device,
    const uint8_t* src_pixels,
    int src_w,
    int src_h,
    float center_blur_px,
    bool src_is_rgba
) {
    if (!d3d_device || !src_pixels || src_w <= 0 || src_h <= 0) return false;
    if (!ensure_source_texture(d3d_device, src_w, src_h)) return false;

    winrt::com_ptr<ID3D11DeviceContext> ctx;
    d3d_device->GetImmediateContext(ctx.put());
    if (!ctx) return false;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(src_tex_.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        const size_t src_stride = static_cast<size_t>(src_w) * 4;
        auto* dst = static_cast<uint8_t*>(mapped.pData);
        for (int y = 0; y < src_h; ++y) {
            std::memcpy(dst + static_cast<size_t>(y) * mapped.RowPitch, src_pixels + static_cast<size_t>(y) * src_stride, src_stride);
        }
        ctx->Unmap(src_tex_.get(), 0);
    } else {
        return false;
    }

    return prepare_blur_h_from_srv(d3d_device, src_srv_.get(), src_w, src_h, center_blur_px, src_is_rgba);
}

ID2D1Bitmap1* LiquidGlassShaderPass::render_to_d2d_bitmap(
    ID3D11Device* d3d_device,
    ID2D1DeviceContext* d2d_dc,
    int px_w,
    int px_h,
    const RECT& scissor_px,
    const LiquidGlassShaderParams& params
) {
    if (!d3d_device || !d2d_dc || !vs_ || !ps_ || !blur_h_valid_ || !blur_h_srv_ || blur_h_w_ <= 0 || blur_h_h_ <= 0) {
        return nullptr;
    }
    if (!ensure_output_bitmap(d3d_device, d2d_dc, px_w, px_h)) {
        return nullptr;
    }

    D3D11_RECT sc{};
    sc.left = std::clamp(static_cast<LONG>(scissor_px.left), 0L, static_cast<LONG>(px_w));
    sc.top = std::clamp(static_cast<LONG>(scissor_px.top), 0L, static_cast<LONG>(px_h));
    sc.right = std::clamp(static_cast<LONG>(scissor_px.right), sc.left, static_cast<LONG>(px_w));
    sc.bottom = std::clamp(static_cast<LONG>(scissor_px.bottom), sc.top, static_cast<LONG>(px_h));
    if (sc.right <= sc.left || sc.bottom <= sc.top) {
        return out_d2d_bmp_.get();
    }

    winrt::com_ptr<ID3D11DeviceContext> ctx;
    d3d_device->GetImmediateContext(ctx.put());
    if (!ctx) return nullptr;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(cbuf_.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        LiquidGlassCB cb{};
        cb.surface_size[0] = params.surface_w_px;
        cb.surface_size[1] = params.surface_h_px;
        cb.body_origin[0] = params.body_left_px;
        cb.body_origin[1] = params.body_top_px;
        cb.body_size[0] = params.body_w_px;
        cb.body_size[1] = params.body_h_px;
        cb.radii[0] = params.corner_radius_px;
        cb.radii[1] = params.ear_radius_px;
        cb.pad_and_blur[0] = params.pad_left_px;
        cb.pad_and_blur[1] = params.center_blur_px;
        cb.pad_and_blur[2] = params.edge_refract_px;
        cb.pad_and_blur[3] = params.rim_width_px;
        cb.modes[0] = static_cast<float>(params.shape_mode);
        cb.modes[1] = static_cast<float>(params.position_mode);
        cb.modes[2] = params.is_light ? 1.0f : 0.0f;
        cb.modes[3] = 0.0f; // blur_h_tex_ is already BGRA hardware order
        cb.src_size[0] = static_cast<float>(blur_h_w_);
        cb.src_size[1] = static_cast<float>(blur_h_h_);
        cb.pad_extra[0] = params.pad_top_px;
        cb.pad_extra[1] = 0.0f;
        std::memcpy(mapped.pData, &cb, sizeof(cb));
        ctx->Unmap(cbuf_.get(), 0);
    }

    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(vs_.get(), nullptr, 0);
    ctx->RSSetState(scissor_rasterizer_.get());
    ctx->RSSetScissorRects(1, &sc);
    ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFFu);

    ID3D11Buffer* cbs[1] = { cbuf_.get() };
    ctx->PSSetConstantBuffers(0, 1, cbs);
    ID3D11SamplerState* samps[1] = { sampler_.get() };
    ctx->PSSetSamplers(0, 1, samps);

    ID3D11RenderTargetView* rtvs[1] = { out_rtv_.get() };
    ctx->OMSetRenderTargets(1, rtvs, nullptr);

    D3D11_VIEWPORT vp{};
    vp.Width = static_cast<float>(px_w);
    vp.Height = static_cast<float>(px_h);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    ctx->RSSetViewports(1, &vp);

    ctx->PSSetShader(ps_.get(), nullptr, 0);
    ID3D11ShaderResourceView* srvs[1] = { blur_h_srv_.get() };
    ctx->PSSetShaderResources(0, 1, srvs);
    ctx->Draw(3, 0);

    // Unbind RTV + SRV before D2D draws out_d2d_bmp_ on the same immediate context
    ID3D11ShaderResourceView* null_srv[1] = { nullptr };
    ID3D11RenderTargetView* null_rtv[1] = { nullptr };
    ctx->PSSetShaderResources(0, 1, null_srv);
    ctx->OMSetRenderTargets(1, null_rtv, nullptr);
    ctx->RSSetState(rasterizer_.get());
    return out_d2d_bmp_.get();
}

} // namespace gili
