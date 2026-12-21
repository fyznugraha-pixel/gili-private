#include "render/backdrop_capture.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

namespace gili {

struct SharedDxgiOutput {
    ID3D11Device* device = nullptr;
    RectI output_bounds{};
    winrt::com_ptr<IDXGIOutputDuplication> duplication;
    winrt::com_ptr<ID3D11Texture2D> desktop_tex;
    int desktop_w = 0;
    int desktop_h = 0;
    DXGI_FORMAT desktop_fmt = DXGI_FORMAT_UNKNOWN;
    bool has_desktop_frame = false;
    uint64_t frame_seq = 0;
    std::vector<RECT> last_dirty_rects;
    bool last_had_move_rects = false;
    bool dead = false;
};

namespace {

std::mutex g_dxgi_pool_mu;
std::vector<std::weak_ptr<SharedDxgiOutput>> g_dxgi_pool;
std::atomic<ULONGLONG> g_dxgi_cooldown_until_ms{ 0 };

void bump_dxgi_cooldown(UINT cooldown_ms) {
    if (cooldown_ms == 0) return;
    const ULONGLONG target = GetTickCount64() + static_cast<ULONGLONG>(cooldown_ms);
    ULONGLONG cur = g_dxgi_cooldown_until_ms.load(std::memory_order_acquire);
    while (cur < target && !g_dxgi_cooldown_until_ms.compare_exchange_weak(cur, target, std::memory_order_acq_rel)) {
    }
}

std::shared_ptr<SharedDxgiOutput> find_shared_dxgi(ID3D11Device* dev, const RectI& bounds) {
    std::lock_guard<std::mutex> lk(g_dxgi_pool_mu);
    std::shared_ptr<SharedDxgiOutput> found;
    for (auto it = g_dxgi_pool.begin(); it != g_dxgi_pool.end();) {
        auto sp = it->lock();
        if (!sp || sp->dead || !sp->duplication) {
            it = g_dxgi_pool.erase(it);
            continue;
        }
        if (!found && sp->device == dev
            && sp->output_bounds.left == bounds.left
            && sp->output_bounds.top == bounds.top
            && sp->output_bounds.right == bounds.right
            && sp->output_bounds.bottom == bounds.bottom) {
            found = sp;
        }
        ++it;
    }
    return found;
}

void register_shared_dxgi(const std::shared_ptr<SharedDxgiOutput>& sp) {
    std::lock_guard<std::mutex> lk(g_dxgi_pool_mu);
    g_dxgi_pool.push_back(sp);
}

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

void BackdropCapture::invalidate_all_shared_dxgi(UINT cooldown_ms) {
    bump_dxgi_cooldown(cooldown_ms);
    std::vector<std::shared_ptr<SharedDxgiOutput>> to_release;
    {
        std::lock_guard<std::mutex> lk(g_dxgi_pool_mu);
        for (auto& wp : g_dxgi_pool) {
            if (auto sp = wp.lock()) {
                sp->dead = true;
                to_release.push_back(std::move(sp));
            }
        }
        g_dxgi_pool.clear();
    }
    for (auto& sp : to_release) {
        sp->duplication = nullptr;
        sp->desktop_tex = nullptr;
        sp->has_desktop_frame = false;
    }
}

bool BackdropCapture::is_dxgi_in_cooldown() {
    const ULONGLONG until = g_dxgi_cooldown_until_ms.load(std::memory_order_acquire);
    return until != 0 && GetTickCount64() < until;
}

BackdropCapture::~BackdropCapture() {
    shutdown();
}

bool BackdropCapture::is_ready() const {
    if (shared_dupl_) {
        return !shared_dupl_->dead && shared_dupl_->duplication != nullptr;
    }
    return gdi_fallback_ready_;
}

bool BackdropCapture::is_using_gdi_fallback() const {
    return shared_dupl_ == nullptr && gdi_fallback_ready_;
}

bool BackdropCapture::try_init_dxgi(
    ID3D11Device* d3d_device,
    const RectI& monitor_bounds,
    bool& out_can_fallback,
    bool& out_transient
) {
    out_can_fallback = false;
    out_transient = false;
    if (!d3d_device || is_dxgi_in_cooldown()) return false;

    // Share one IDXGIOutputDuplication per (device, monitor) so Taskbar and Notch both get
    // zero-copy GPU desktop frames instead of the second caller failing DuplicateOutput into GDI fallback.
    if (auto existing = find_shared_dxgi(d3d_device, monitor_bounds)) {
        shared_dupl_ = std::move(existing);
        output_bounds_ = shared_dupl_->output_bounds;
        last_seen_seq_ = 0;
        last_hr_ = S_OK;
        return true;
    }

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

    // The adapter owned by the long-lived device belongs to a stale DXGI factory after display hotplug and
    // does not list newly attached outputs. Re-resolve the same GPU (by LUID) from a fresh factory.
    {
        DXGI_ADAPTER_DESC cur_desc{};
        winrt::com_ptr<IDXGIFactory1> fresh_factory;
        if (SUCCEEDED(adapter->GetDesc(&cur_desc))
            && SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(fresh_factory.put()))) && fresh_factory) {
            for (UINT ai = 0; ; ++ai) {
                winrt::com_ptr<IDXGIAdapter1> cand;
                if (fresh_factory->EnumAdapters1(ai, cand.put()) == DXGI_ERROR_NOT_FOUND) break;
                if (!cand) continue;
                DXGI_ADAPTER_DESC1 cd{};
                if (SUCCEEDED(cand->GetDesc1(&cd))
                    && cd.AdapterLuid.LowPart == cur_desc.AdapterLuid.LowPart
                    && cd.AdapterLuid.HighPart == cur_desc.AdapterLuid.HighPart) {
                    adapter = cand.as<IDXGIAdapter>();
                    break;
                }
            }
        }
    }

    winrt::com_ptr<IDXGIOutput> matched_output;
    RectI matched_bounds{};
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
                matched_bounds = RectI{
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
    // never duplicate the wrong monitor - fall back cleanly to GDI BitBlt for exact coordinates.
    if (!matched_output) {
        last_hr_ = DXGI_ERROR_NOT_FOUND;
        out_can_fallback = true;
        out_transient = true;
        return false;
    }

    winrt::com_ptr<IDXGIOutput1> out1;
    hr = matched_output->QueryInterface(IID_PPV_ARGS(out1.put()));
    if (FAILED(hr) || !out1) {
        last_hr_ = hr;
        return false;
    }

    winrt::com_ptr<IDXGIOutputDuplication> dupl;
    hr = out1->DuplicateOutput(d3d_device, dupl.put());
    last_hr_ = hr;
    if (SUCCEEDED(hr) && dupl != nullptr) {
        output_bounds_ = matched_bounds;
        auto sp = std::make_shared<SharedDxgiOutput>();
        sp->device = d3d_device;
        sp->output_bounds = output_bounds_;
        sp->duplication = std::move(dupl);
        register_shared_dxgi(sp);
        shared_dupl_ = std::move(sp);
        last_seen_seq_ = 0;
        return true;
    }

    out_can_fallback = true;
    out_transient = (hr == E_ACCESSDENIED || hr == DXGI_ERROR_NOT_CURRENTLY_AVAILABLE
        || hr == DXGI_ERROR_SESSION_DISCONNECTED || hr == DXGI_ERROR_ACCESS_LOST
        || hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET);
    return false;
}

bool BackdropCapture::initialize(ID3D11Device* d3d_device, const RectI& monitor_bounds) {
    shutdown();
    requested_bounds_ = monitor_bounds;
    dxgi_retry_pending_ = false;
    dxgi_retry_attempts_ = 0;
    if (!d3d_device || is_dxgi_in_cooldown()) return false;

    bool can_fallback = false;
    bool transient = false;
    if (try_init_dxgi(d3d_device, monitor_bounds, can_fallback, transient)) {
        return true;
    }
    if (!can_fallback) {
        return false;
    }
    gdi_fallback_ready_ = true;
    if (transient) {
        dxgi_retry_pending_ = true;
        dxgi_retry_attempts_ = 1;
        next_dxgi_retry_ms_ = GetTickCount64() + 2000;
    }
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
    shared_dupl_.reset();
    last_seen_seq_ = 0;
    crop_screen_x_ = 0;
    crop_screen_y_ = 0;
    crop_w_ = 0;
    crop_h_ = 0;
    crop_fmt_ = DXGI_FORMAT_UNKNOWN;
    has_frame_ = false;
    dxgi_retry_pending_ = false;
    dxgi_retry_attempts_ = 0;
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
    if (shared_dupl_ && (shared_dupl_->dead || !shared_dupl_->duplication
        || shared_dupl_->device != d3d_device)) {
        // Another consumer already lost this duplication; drop our reference so the caller re-initializes
        shutdown();
        return false;
    }
    if (is_dxgi_in_cooldown()) return false;
    if (!shared_dupl_ && gdi_fallback_ready_ && dxgi_retry_pending_
        && GetTickCount64() >= next_dxgi_retry_ms_) {
        // Probe DXGI without tearing down the active GDI DIB so failed retries don't force BitBlt bursts
        bool can_fallback = false;
        bool transient = false;
        if (try_init_dxgi(d3d_device, requested_bounds_, can_fallback, transient)) {
            free_gdi_dib();
            gdi_pixels_.clear();
            gdi_fallback_ready_ = false;
            has_gdi_frame_ = false;
            last_gdi_hash_ = 0;
            dxgi_retry_pending_ = false;
            dxgi_retry_attempts_ = 0;
        } else {
            static constexpr int kMaxDxgiRetries = 4;
            if (transient && dxgi_retry_attempts_ < kMaxDxgiRetries) {
                const ULONGLONG delay_ms = 2000ULL << dxgi_retry_attempts_; // 4s, 8s, 16s
                ++dxgi_retry_attempts_;
                next_dxgi_retry_ms_ = GetTickCount64() + delay_ms;
            } else {
                dxgi_retry_pending_ = false;
            }
        }
    }
    if (!shared_dupl_) {
        if (gdi_fallback_ready_) {
            return acquire_region_gdi(screen_x, screen_y, width_px, height_px, out_changed);
        }
        return false;
    }

    // Keep first capture timeout short (8ms) so HDMI mode switches never stall the UI thread
    UINT timeout_ms = shared_dupl_->has_desktop_frame ? 0u : 8u;
    DXGI_OUTDUPL_FRAME_INFO frame_info{};
    winrt::com_ptr<IDXGIResource> desktop_res;
    HRESULT hr = shared_dupl_->duplication->AcquireNextFrame(timeout_ms, &frame_info, desktop_res.put());

    if (hr == DXGI_ERROR_ACCESS_LOST || hr == DXGI_ERROR_INVALID_CALL
        || hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET
        || hr == DXGI_ERROR_SESSION_DISCONNECTED) {
        last_hr_ = hr;
        shared_dupl_->dead = true;
        shared_dupl_->duplication = nullptr;
        shared_dupl_->desktop_tex = nullptr;
        shared_dupl_->has_desktop_frame = false;
        bump_dxgi_cooldown(250);
        shutdown();
        return false;
    }

    if (SUCCEEDED(hr) && desktop_res) {
        winrt::com_ptr<ID3D11Texture2D> desktop_tex;
        if (SUCCEEDED(desktop_res->QueryInterface(IID_PPV_ARGS(desktop_tex.put()))) && desktop_tex) {
            const bool pixel_update = (frame_info.LastPresentTime.QuadPart != 0) || !shared_dupl_->has_desktop_frame;
            if (pixel_update) {
                D3D11_TEXTURE2D_DESC desc{};
                desktop_tex->GetDesc(&desc);
                const int dw = static_cast<int>(desc.Width);
                const int dh = static_cast<int>(desc.Height);
                if (!shared_dupl_->desktop_tex || shared_dupl_->desktop_w != dw
                    || shared_dupl_->desktop_h != dh || shared_dupl_->desktop_fmt != desc.Format) {
                    D3D11_TEXTURE2D_DESC copy_desc{};
                    copy_desc.Width = desc.Width;
                    copy_desc.Height = desc.Height;
                    copy_desc.MipLevels = 1;
                    copy_desc.ArraySize = 1;
                    copy_desc.Format = desc.Format;
                    copy_desc.SampleDesc.Count = 1;
                    copy_desc.Usage = D3D11_USAGE_DEFAULT;
                    copy_desc.BindFlags = 0;
                    shared_dupl_->desktop_tex = nullptr;
                    if (SUCCEEDED(d3d_device->CreateTexture2D(&copy_desc, nullptr, shared_dupl_->desktop_tex.put()))
                        && shared_dupl_->desktop_tex) {
                        shared_dupl_->desktop_w = dw;
                        shared_dupl_->desktop_h = dh;
                        shared_dupl_->desktop_fmt = desc.Format;
                    }
                }

                shared_dupl_->last_dirty_rects.clear();
                shared_dupl_->last_had_move_rects = true;
                if (shared_dupl_->has_desktop_frame && frame_info.TotalMetadataBufferSize > 0
                    && frame_info.TotalMetadataBufferSize <= 65536) {
                    std::vector<uint8_t> meta(frame_info.TotalMetadataBufferSize);
                    UINT move_bytes = 0;
                    HRESULT mhr = shared_dupl_->duplication->GetFrameMoveRects(
                        static_cast<UINT>(meta.size()),
                        reinterpret_cast<DXGI_OUTDUPL_MOVE_RECT*>(meta.data()),
                        &move_bytes
                    );
                    if (SUCCEEDED(mhr) && move_bytes == 0) {
                        UINT dirty_bytes = 0;
                        HRESULT dhr = shared_dupl_->duplication->GetFrameDirtyRects(
                            static_cast<UINT>(meta.size()),
                            reinterpret_cast<RECT*>(meta.data()),
                            &dirty_bytes
                        );
                        if (SUCCEEDED(dhr) && dirty_bytes >= sizeof(RECT)) {
                            const size_t count = dirty_bytes / sizeof(RECT);
                            const auto* rects = reinterpret_cast<const RECT*>(meta.data());
                            shared_dupl_->last_dirty_rects.assign(rects, rects + count);
                            shared_dupl_->last_had_move_rects = false;
                        }
                    }
                }

                if (shared_dupl_->desktop_tex) {
                    winrt::com_ptr<ID3D11DeviceContext> ctx;
                    d3d_device->GetImmediateContext(ctx.put());
                    if (ctx) {
                        ctx->CopyResource(shared_dupl_->desktop_tex.get(), desktop_tex.get());
                        shared_dupl_->has_desktop_frame = true;
                        ++shared_dupl_->frame_seq;
                        last_hr_ = S_OK;
                    }
                }
            }
        }
        shared_dupl_->duplication->ReleaseFrame();
    } else if (hr != DXGI_ERROR_WAIT_TIMEOUT) {
        last_hr_ = hr;
    }

    if (!shared_dupl_->has_desktop_frame || !shared_dupl_->desktop_tex
        || shared_dupl_->desktop_w <= 0 || shared_dupl_->desktop_h <= 0) {
        return has_frame_ && crop_srv_ != nullptr;
    }

    const int rel_x = std::clamp(screen_x - output_bounds_.left, 0, shared_dupl_->desktop_w - 1);
    const int rel_y = std::clamp(screen_y - output_bounds_.top, 0, shared_dupl_->desktop_h - 1);
    const int copy_w = std::clamp(width_px, 1, shared_dupl_->desktop_w - rel_x);
    const int copy_h = std::clamp(height_px, 1, shared_dupl_->desktop_h - rel_y);
    const int actual_screen_x = output_bounds_.left + rel_x;
    const int actual_screen_y = output_bounds_.top + rel_y;

    const bool rect_changed = !has_frame_ || !crop_srv_
        || crop_screen_x_ != actual_screen_x || crop_screen_y_ != actual_screen_y
        || crop_w_ != copy_w || crop_h_ != copy_h;
    const bool seq_changed = (last_seen_seq_ != shared_dupl_->frame_seq);

    if (!rect_changed && !seq_changed) {
        return true;
    }

    bool need_copy = true;
    if (!rect_changed && shared_dupl_->frame_seq == last_seen_seq_ + 1
        && !shared_dupl_->last_had_move_rects && !shared_dupl_->last_dirty_rects.empty()) {
        const int r_right = rel_x + copy_w;
        const int r_bottom = rel_y + copy_h;
        bool overlaps = false;
        for (const RECT& rc : shared_dupl_->last_dirty_rects) {
            if (rc.right > rel_x && rc.left < r_right && rc.bottom > rel_y && rc.top < r_bottom) {
                overlaps = true;
                break;
            }
        }
        if (!overlaps) {
            need_copy = false;
        }
    }

    last_seen_seq_ = shared_dupl_->frame_seq;
    if (!need_copy) {
        return true;
    }

    if (ensure_crop_texture(d3d_device, copy_w, copy_h, shared_dupl_->desktop_fmt)) {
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
            ctx->CopySubresourceRegion(crop_tex_.get(), 0, 0, 0, 0, shared_dupl_->desktop_tex.get(), 0, &box);
            crop_screen_x_ = actual_screen_x;
            crop_screen_y_ = actual_screen_y;
            has_frame_ = true;
            out_changed = true;
            last_hr_ = S_OK;
        }
    }
    return has_frame_ && crop_srv_ != nullptr;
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
