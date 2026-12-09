#include "render/backdrop_capture.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gili {

namespace {

uint64_t fast_bgra_hash(const uint8_t* bgra, int width, int height) {
    uint64_t h = 14695981039346656037ULL;
    const int step_y = std::max(1, height / 16);
    const int step_x = std::max(1, width / 32);
    const size_t stride = static_cast<size_t>(width) * 4;
    for (int y = 0; y < height; y += step_y) {
        const uint8_t* row = bgra + static_cast<size_t>(y) * stride;
        for (int x = 0; x < width; x += step_x) {
            uint32_t px = 0;
            std::memcpy(&px, row + static_cast<size_t>(x) * 4, 4);
            h ^= static_cast<uint64_t>(px);
            h *= 1099511628211ULL;
        }
    }
    return h;
}

} // namespace

BackdropCapture::~BackdropCapture() {
    shutdown();
}

bool BackdropCapture::initialize(ID3D11Device* d3d_device, const RectI& monitor_bounds) {
    shutdown();
    if (!d3d_device) return false;

    winrt::com_ptr<IDXGIDevice> dxgi_dev;
    HRESULT hr = d3d_device->QueryInterface(IID_PPV_ARGS(dxgi_dev.put()));
    if (FAILED(hr) || !dxgi_dev) {
        last_hr_ = hr;
        return false;
    }

    winrt::com_ptr<IDXGIAdapter> adapter;
    hr = dxgi_dev->GetAdapter(adapter.put());
    if (FAILED(hr) || !adapter) {
        last_hr_ = hr;
        return false;
    }

    winrt::com_ptr<IDXGIOutput> matched_output;
    for (UINT i = 0; ; ++i) {
        winrt::com_ptr<IDXGIOutput> out;
        if (adapter->EnumOutputs(i, out.put()) == DXGI_ERROR_NOT_FOUND) break;
        if (!out) continue;
        DXGI_OUTPUT_DESC desc{};
        if (SUCCEEDED(out->GetDesc(&desc))) {
            if (desc.DesktopCoordinates.left == monitor_bounds.left
                && desc.DesktopCoordinates.top == monitor_bounds.top
                && desc.DesktopCoordinates.right == monitor_bounds.right
                && desc.DesktopCoordinates.bottom == monitor_bounds.bottom) {
                matched_output = out;
                output_bounds_ = RectI{
                    desc.DesktopCoordinates.left,
                    desc.DesktopCoordinates.top,
                    desc.DesktopCoordinates.right,
                    desc.DesktopCoordinates.bottom,
                };
                break;
            }
        }
    }

    // If this monitor is attached to a different GPU adapter (Optimus / multi-GPU),
    // never duplicate the wrong monitor — fall back cleanly to GDI BitBlt for exact coordinates.
    if (!matched_output) {
        last_hr_ = DXGI_ERROR_NOT_FOUND;
        gdi_fallback_ready_ = true;
        return true;
    }

    winrt::com_ptr<IDXGIOutput1> out1;
    hr = matched_output->QueryInterface(IID_PPV_ARGS(out1.put()));
    if (FAILED(hr) || !out1) {
        last_hr_ = hr;
        return false;
    }

    hr = out1->DuplicateOutput(d3d_device, duplication_.put());
    last_hr_ = hr;
    if (SUCCEEDED(hr) && duplication_ != nullptr) {
        return true;
    }

    // Automatic BitBlt strip fallback when DXGI duplication is blocked (e.g. hybrid GPU / E_ACCESSDENIED)
    gdi_fallback_ready_ = true;
    return true;
}

void BackdropCapture::free_gdi_dib() {
    if (gdi_mem_dc_ && gdi_old_bmp_) {
        SelectObject(gdi_mem_dc_, gdi_old_bmp_);
        gdi_old_bmp_ = nullptr;
    }
    if (gdi_dib_) {
        DeleteObject(gdi_dib_);
        gdi_dib_ = nullptr;
    }
    if (gdi_mem_dc_) {
        DeleteDC(gdi_mem_dc_);
        gdi_mem_dc_ = nullptr;
    }
    gdi_bits_ = nullptr;
    gdi_w_ = 0;
    gdi_h_ = 0;
}

bool BackdropCapture::ensure_gdi_dib(int w, int h) {
    if (gdi_mem_dc_ && gdi_dib_ && gdi_bits_ && gdi_w_ == w && gdi_h_ == h) {
        return true;
    }
    free_gdi_dib();
    HDC screen_dc = GetDC(nullptr);
    gdi_mem_dc_ = CreateCompatibleDC(screen_dc);
    ReleaseDC(nullptr, screen_dc);
    if (!gdi_mem_dc_) return false;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    gdi_dib_ = CreateDIBSection(gdi_mem_dc_, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!gdi_dib_ || !bits) {
        free_gdi_dib();
        return false;
    }
    gdi_old_bmp_ = SelectObject(gdi_mem_dc_, gdi_dib_);
    gdi_bits_ = static_cast<uint8_t*>(bits);
    gdi_w_ = w;
    gdi_h_ = h;
    last_gdi_hash_ = 0;
    return true;
}

bool BackdropCapture::acquire_region_gdi(
    int screen_x,
    int screen_y,
    int width_px,
    int height_px,
    bool& out_changed
) {
    out_changed = false;
    if (!ensure_gdi_dib(width_px, height_px)) return false;

    HDC screen_dc = GetDC(nullptr);
    if (!screen_dc) {
        last_hr_ = 0x7001;
        return false;
    }
    BOOL ok = BitBlt(gdi_mem_dc_, 0, 0, width_px, height_px, screen_dc, screen_x, screen_y, SRCCOPY);
    DWORD err = ok ? 0 : GetLastError();
    ReleaseDC(nullptr, screen_dc);
    if (!ok) {
        last_hr_ = static_cast<int32_t>(err ? err : 0x7002);
        return false;
    }

    const uint64_t h = fast_bgra_hash(gdi_bits_, width_px, height_px);
    if (has_gdi_frame_ && crop_screen_x_ == screen_x && crop_screen_y_ == screen_y
        && crop_w_ == width_px && crop_h_ == height_px && h == last_gdi_hash_) {
        out_changed = false;
        return true;
    }

    const size_t total = static_cast<size_t>(width_px) * static_cast<size_t>(height_px) * 4;
    gdi_pixels_.resize(total);
    std::memcpy(gdi_pixels_.data(), gdi_bits_, total);
    crop_screen_x_ = screen_x;
    crop_screen_y_ = screen_y;
    crop_w_ = width_px;
    crop_h_ = height_px;
    last_gdi_hash_ = h;
    has_gdi_frame_ = true;
    out_changed = true;
    return true;
}

void BackdropCapture::shutdown() {
    free_gdi_dib();
    gdi_pixels_.clear();
    gdi_fallback_ready_ = false;
    has_gdi_frame_ = false;
    crop_srv_ = nullptr;
    crop_tex_ = nullptr;
    luma_staging_tex_[0] = nullptr;
    luma_staging_tex_[1] = nullptr;
    luma_write_idx_ = 0;
    luma_primed_ = false;
    duplication_ = nullptr;
    crop_screen_x_ = 0;
    crop_screen_y_ = 0;
    crop_w_ = 0;
    crop_h_ = 0;
    crop_fmt_ = DXGI_FORMAT_UNKNOWN;
    has_frame_ = false;
}

bool BackdropCapture::ensure_crop_texture(ID3D11Device* d3d_device, int w, int h, DXGI_FORMAT fmt) {
    if (crop_tex_ && crop_srv_ && crop_w_ == w && crop_h_ == h && crop_fmt_ == fmt) {
        return true;
    }
    crop_srv_ = nullptr;
    crop_tex_ = nullptr;
    if (crop_fmt_ != fmt) {
        luma_staging_tex_[0] = nullptr;
        luma_staging_tex_[1] = nullptr;
        luma_write_idx_ = 0;
        luma_primed_ = false;
    }

    D3D11_TEXTURE2D_DESC td{};
    td.Width = static_cast<UINT>(w);
    td.Height = static_cast<UINT>(h);
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = fmt;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    HRESULT hr = d3d_device->CreateTexture2D(&td, nullptr, crop_tex_.put());
    if (FAILED(hr) || !crop_tex_) {
        last_hr_ = hr;
        return false;
    }
    hr = d3d_device->CreateShaderResourceView(crop_tex_.get(), nullptr, crop_srv_.put());
    if (FAILED(hr) || !crop_srv_) {
        last_hr_ = hr;
        crop_tex_ = nullptr;
        return false;
    }
    crop_w_ = w;
    crop_h_ = h;
    crop_fmt_ = fmt;
    return true;
}

bool BackdropCapture::acquire_region(
    ID3D11Device* d3d_device,
    int screen_x,
    int screen_y,
    int width_px,
    int height_px,
    bool& out_changed
) {
    out_changed = false;
    if (!d3d_device || width_px <= 0 || height_px <= 0) return false;
    if (!duplication_) {
        if (gdi_fallback_ready_) {
            return acquire_region_gdi(screen_x, screen_y, width_px, height_px, out_changed);
        }
        return false;
    }

    // First capture waits up to 35ms so initial desktop frame arrives immediately; subsequent polls are non-blocking (0ms)
    UINT timeout_ms = has_frame_ ? 0u : 35u;
    DXGI_OUTDUPL_FRAME_INFO frame_info{};
    winrt::com_ptr<IDXGIResource> desktop_res;
    HRESULT hr = duplication_->AcquireNextFrame(timeout_ms, &frame_info, desktop_res.put());

    if (hr == DXGI_ERROR_WAIT_TIMEOUT) {
        return has_frame_ && crop_srv_ != nullptr;
    }
    if (hr == DXGI_ERROR_ACCESS_LOST || hr == DXGI_ERROR_INVALID_CALL) {
        last_hr_ = hr;
        shutdown();
        return false;
    }
    if (FAILED(hr) || !desktop_res) {
        last_hr_ = hr;
        return has_frame_ && crop_srv_ != nullptr;
    }

    winrt::com_ptr<ID3D11Texture2D> desktop_tex;
    bool copied = false;
    if (SUCCEEDED(desktop_res->QueryInterface(IID_PPV_ARGS(desktop_tex.put()))) && desktop_tex) {
        D3D11_TEXTURE2D_DESC desc{};
        desktop_tex->GetDesc(&desc);

        int rel_x = std::clamp(screen_x - output_bounds_.left, 0, static_cast<int>(desc.Width) - 1);
        int rel_y = std::clamp(screen_y - output_bounds_.top, 0, static_cast<int>(desc.Height) - 1);
        int copy_w = std::clamp(width_px, 1, static_cast<int>(desc.Width) - rel_x);
        int copy_h = std::clamp(height_px, 1, static_cast<int>(desc.Height) - rel_y);
        const int actual_screen_x = output_bounds_.left + rel_x;
        const int actual_screen_y = output_bounds_.top + rel_y;

        bool need_copy = true;
        if (has_frame_ && crop_srv_ && crop_screen_x_ == actual_screen_x && crop_screen_y_ == actual_screen_y
            && crop_w_ == copy_w && crop_h_ == copy_h) {
            if (frame_info.LastPresentTime.QuadPart == 0) {
                // Mouse-pointer-only update; desktop pixels behind the dock did not change.
                need_copy = false;
            } else if (frame_info.TotalMetadataBufferSize > 0 && frame_info.TotalMetadataBufferSize <= 65536) {
                std::vector<uint8_t> meta(frame_info.TotalMetadataBufferSize);
                UINT move_bytes = 0;
                HRESULT mhr = duplication_->GetFrameMoveRects(
                    static_cast<UINT>(meta.size()),
                    reinterpret_cast<DXGI_OUTDUPL_MOVE_RECT*>(meta.data()),
                    &move_bytes
                );
                if (SUCCEEDED(mhr) && move_bytes == 0) {
                    UINT dirty_bytes = 0;
                    HRESULT dhr = duplication_->GetFrameDirtyRects(
                        static_cast<UINT>(meta.size()),
                        reinterpret_cast<RECT*>(meta.data()),
                        &dirty_bytes
                    );
                    if (SUCCEEDED(dhr) && dirty_bytes >= sizeof(RECT)) {
                        const size_t count = dirty_bytes / sizeof(RECT);
                        const auto* rects = reinterpret_cast<const RECT*>(meta.data());
                        const int r_right = rel_x + copy_w;
                        const int r_bottom = rel_y + copy_h;
                        bool overlaps = false;
                        for (size_t i = 0; i < count; ++i) {
                            if (rects[i].right > rel_x && rects[i].left < r_right
                                && rects[i].bottom > rel_y && rects[i].top < r_bottom) {
                                overlaps = true;
                                break;
                            }
                        }
                        if (!overlaps) {
                            need_copy = false;
                        }
                    }
                }
            }
        }

        if (need_copy && ensure_crop_texture(d3d_device, copy_w, copy_h, desc.Format)) {
            winrt::com_ptr<ID3D11DeviceContext> ctx;
            d3d_device->GetImmediateContext(ctx.put());
            if (ctx) {
                D3D11_BOX box{};
                box.left = static_cast<UINT>(rel_x);
                box.top = static_cast<UINT>(rel_y);
                box.front = 0;
                box.right = static_cast<UINT>(rel_x + copy_w);
                box.bottom = static_cast<UINT>(rel_y + copy_h);
                box.back = 1;
                ctx->CopySubresourceRegion(crop_tex_.get(), 0, 0, 0, 0, desktop_tex.get(), 0, &box);
                crop_screen_x_ = actual_screen_x;
                crop_screen_y_ = actual_screen_y;
                copied = true;
                has_frame_ = true;
                out_changed = true;
                last_hr_ = S_OK;
            }
        }
    }

    duplication_->ReleaseFrame();
    return copied || (has_frame_ && crop_srv_ != nullptr);
}

float BackdropCapture::sample_average_luma(ID3D11Device* d3d_device) {
    if (crop_w_ <= 0 || crop_h_ <= 0) return -1.0f;

    if (is_using_gdi_fallback()) {
        if (!has_gdi_frame_ || gdi_pixels_.size() < static_cast<size_t>(crop_w_) * static_cast<size_t>(crop_h_) * 4) {
            return -1.0f;
        }
        double sum = 0.0;
        int count = 0;
        for (int ry = 0; ry < 3; ++ry) {
            int y = std::clamp((crop_h_ * (ry + 1)) / 4, 0, crop_h_ - 1);
            for (int rx = 0; rx < 12; ++rx) {
                int x = std::clamp((crop_w_ * (rx + 1)) / 13, 0, crop_w_ - 1);
                size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(crop_w_) + static_cast<size_t>(x)) * 4;
                float b = gdi_pixels_[idx + 0] / 255.0f;
                float g = gdi_pixels_[idx + 1] / 255.0f;
                float r = gdi_pixels_[idx + 2] / 255.0f;
                sum += 0.299 * r + 0.587 * g + 0.114 * b;
                ++count;
            }
        }
        return (count > 0) ? static_cast<float>(sum / count) : -1.0f;
    }

    if (!d3d_device || !has_frame_ || !crop_tex_) return -1.0f;

    const bool is_bgra8 = (crop_fmt_ == DXGI_FORMAT_B8G8R8A8_UNORM || crop_fmt_ == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB);
    const bool is_rgba8 = (crop_fmt_ == DXGI_FORMAT_R8G8B8A8_UNORM || crop_fmt_ == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);
    const bool is_r10g10b10a2 = (crop_fmt_ == DXGI_FORMAT_R10G10B10A2_UNORM);
    const bool is_fp16 = (crop_fmt_ == DXGI_FORMAT_R16G16B16A16_FLOAT);
    if (!is_bgra8 && !is_rgba8 && !is_r10g10b10a2 && !is_fp16) {
        return -1.0f;
    }

    constexpr int kSamples = 12;
    if (!luma_staging_tex_[0] || !luma_staging_tex_[1]) {
        D3D11_TEXTURE2D_DESC cdesc{};
        crop_tex_->GetDesc(&cdesc);
        D3D11_TEXTURE2D_DESC sd{};
        sd.Width = kSamples;
        sd.Height = 1;
        sd.MipLevels = 1;
        sd.ArraySize = 1;
        sd.Format = cdesc.Format;
        sd.SampleDesc.Count = 1;
        sd.Usage = D3D11_USAGE_STAGING;
        sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        for (int b = 0; b < 2; ++b) {
            if (FAILED(d3d_device->CreateTexture2D(&sd, nullptr, luma_staging_tex_[b].put())) || !luma_staging_tex_[b]) {
                return -1.0f;
            }
        }
        luma_write_idx_ = 0;
        luma_primed_ = false;
    }

    winrt::com_ptr<ID3D11DeviceContext> ctx;
    d3d_device->GetImmediateContext(ctx.put());
    if (!ctx) return -1.0f;

    // Issue async GPU copy into current write slot
    int write_slot = luma_write_idx_;
    int read_slot = 1 - luma_write_idx_;
    int mid_y = std::clamp(crop_h_ / 2, 0, crop_h_ - 1);
    for (int i = 0; i < kSamples; ++i) {
        int sx = std::clamp((crop_w_ * (i + 1)) / (kSamples + 1), 0, crop_w_ - 1);
        D3D11_BOX box{
            static_cast<UINT>(sx),
            static_cast<UINT>(mid_y),
            0,
            static_cast<UINT>(sx + 1),
            static_cast<UINT>(mid_y + 1),
            1
        };
        ctx->CopySubresourceRegion(luma_staging_tex_[write_slot].get(), 0, static_cast<UINT>(i), 0, 0, crop_tex_.get(), 0, &box);
    }
    luma_write_idx_ = read_slot;

    // Non-blocking read from previous frame's slot (ZERO GPU pipeline stall!)
    if (!luma_primed_) {
        luma_primed_ = true;
        return -1.0f;
    }

    D3D11_MAPPED_SUBRESOURCE mapped{};
    HRESULT hr = ctx->Map(luma_staging_tex_[read_slot].get(), 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
    if (FAILED(hr) || !mapped.pData) {
        return -1.0f;
    }

    auto half_to_float = [](uint16_t h) -> float {
        const uint32_t sign = static_cast<uint32_t>(h & 0x8000u) << 16;
        const uint32_t exp = (h >> 10) & 0x1Fu;
        const uint32_t mant = h & 0x03FFu;
        uint32_t bits = 0;
        if (exp == 0) {
            if (mant == 0) {
                bits = sign;
            } else {
                uint32_t m = mant;
                uint32_t e = 113;
                while ((m & 0x0400u) == 0) {
                    m <<= 1;
                    --e;
                }
                bits = sign | (e << 23) | ((m & 0x03FFu) << 13);
            }
        } else if (exp == 31) {
            bits = sign | 0x7F800000u | (mant << 13);
        } else {
            bits = sign | ((exp + 112) << 23) | (mant << 13);
        }
        float out = 0.0f;
        std::memcpy(&out, &bits, sizeof(out));
        return out;
    };

    double sum = 0.0;
    if (is_bgra8 || is_rgba8) {
        const auto* px = static_cast<const uint8_t*>(mapped.pData);
        for (int i = 0; i < kSamples; ++i) {
            float c0 = px[i * 4 + 0] / 255.0f;
            float g = px[i * 4 + 1] / 255.0f;
            float c2 = px[i * 4 + 2] / 255.0f;
            float r = is_rgba8 ? c0 : c2;
            float b = is_rgba8 ? c2 : c0;
            sum += 0.299 * r + 0.587 * g + 0.114 * b;
        }
    } else if (is_r10g10b10a2) {
        const auto* px = static_cast<const uint32_t*>(mapped.pData);
        for (int i = 0; i < kSamples; ++i) {
            uint32_t v = px[i];
            float r = static_cast<float>(v & 0x3FFu) / 1023.0f;
            float g = static_cast<float>((v >> 10) & 0x3FFu) / 1023.0f;
            float b = static_cast<float>((v >> 20) & 0x3FFu) / 1023.0f;
            sum += 0.299 * r + 0.587 * g + 0.114 * b;
        }
    } else if (is_fp16) {
        const auto* px = static_cast<const uint16_t*>(mapped.pData);
        for (int i = 0; i < kSamples; ++i) {
            float r = std::clamp(half_to_float(px[i * 4 + 0]), 0.0f, 1.0f);
            float g = std::clamp(half_to_float(px[i * 4 + 1]), 0.0f, 1.0f);
            float b = std::clamp(half_to_float(px[i * 4 + 2]), 0.0f, 1.0f);
            double lin = 0.2126 * r + 0.7152 * g + 0.0722 * b;
            sum += std::pow(std::clamp(lin, 0.0, 1.0), 1.0 / 2.2);
        }
    }
    ctx->Unmap(luma_staging_tex_[read_slot].get(), 0);
    return static_cast<float>(sum / kSamples);
}

} // namespace gili
