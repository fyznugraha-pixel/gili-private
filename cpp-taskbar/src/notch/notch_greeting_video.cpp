#include "notch/notch_greeting_video.h"

#include <Windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gili {

namespace {

bool file_exists_w(const std::wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring parent_dir_w(const std::wstring& p) {
    size_t pos = p.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return {};
    return p.substr(0, pos);
}

// Center-crops to square (CSS object-cover) and scales into kFrameDim x kFrameDim premultiplied BGRA (A=0xFF).
// Note: scanline0 points to row 0 (top row); stride may be negative for bottom-up DIBs (IMF2DBuffer::Lock2D convention).
void pack_square_cover_bgra(
    const uint8_t* scanline0,
    int src_w,
    int src_h,
    int src_stride,
    uint32_t dst_dim,
    std::vector<uint8_t>& dst
) {
    dst.resize(static_cast<size_t>(dst_dim) * dst_dim * 4u);

    int crop_side = std::min(src_w, src_h);
    int crop_x0 = (src_w - crop_side) / 2;
    int crop_y0 = (src_h - crop_side) / 2;

    for (uint32_t dy = 0; dy < dst_dim; ++dy) {
        float sy_f = static_cast<float>(crop_y0) + (static_cast<float>(dy) + 0.5f) * static_cast<float>(crop_side) / static_cast<float>(dst_dim) - 0.5f;
        int sy0 = std::clamp(static_cast<int>(std::floor(sy_f)), 0, src_h - 1);
        int sy1 = std::min(sy0 + 1, src_h - 1);
        float fy = std::clamp(sy_f - static_cast<float>(sy0), 0.0f, 1.0f);

        const uint8_t* row0 = scanline0 + static_cast<ptrdiff_t>(sy0) * static_cast<ptrdiff_t>(src_stride);
        const uint8_t* row1 = scanline0 + static_cast<ptrdiff_t>(sy1) * static_cast<ptrdiff_t>(src_stride);

        uint8_t* out_row = dst.data() + static_cast<size_t>(dy) * dst_dim * 4u;
        for (uint32_t dx = 0; dx < dst_dim; ++dx) {
            float sx_f = static_cast<float>(crop_x0) + (static_cast<float>(dx) + 0.5f) * static_cast<float>(crop_side) / static_cast<float>(dst_dim) - 0.5f;
            int sx0 = std::clamp(static_cast<int>(std::floor(sx_f)), 0, src_w - 1);
            int sx1 = std::min(sx0 + 1, src_w - 1);
            float fx = std::clamp(sx_f - static_cast<float>(sx0), 0.0f, 1.0f);

            const uint8_t* p00 = row0 + static_cast<size_t>(sx0) * 4u;
            const uint8_t* p10 = row0 + static_cast<size_t>(sx1) * 4u;
            const uint8_t* p01 = row1 + static_cast<size_t>(sx0) * 4u;
            const uint8_t* p11 = row1 + static_cast<size_t>(sx1) * 4u;

            float w00 = (1.0f - fx) * (1.0f - fy);
            float w10 = fx * (1.0f - fy);
            float w01 = (1.0f - fx) * fy;
            float w11 = fx * fy;

            uint8_t* o = out_row + static_cast<size_t>(dx) * 4u;
            o[0] = static_cast<uint8_t>(std::clamp(std::lround(p00[0] * w00 + p10[0] * w10 + p01[0] * w01 + p11[0] * w11), 0L, 255L));
            o[1] = static_cast<uint8_t>(std::clamp(std::lround(p00[1] * w00 + p10[1] * w10 + p01[1] * w01 + p11[1] * w11), 0L, 255L));
            o[2] = static_cast<uint8_t>(std::clamp(std::lround(p00[2] * w00 + p10[2] * w10 + p01[2] * w01 + p11[2] * w11), 0L, 255L));
            o[3] = 255u; // Force opaque alpha (MFVideoFormat_RGB32 sets byte 3 to 0)
        }
    }
}

} // namespace

NotchGreetingVideo::~NotchGreetingVideo() {
    clear();
}

void NotchGreetingVideo::clear() {
    frame_bmp_ = nullptr;
    frames_.clear();
    uploaded_frame_idx_ = -1;
    loaded_attempted_ = false;
    duration_ms_ = 0;
    if (mf_started_) {
        MFShutdown();
        mf_started_ = false;
    }
}

std::wstring NotchGreetingVideo::resolve_video_path(bool is_light) const {
    const std::wstring fname = is_light ? L"gili-greating-light.mp4" : L"logo-greating.mp4";

    wchar_t exe_path[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    std::wstring dir = (n > 0) ? parent_dir_w(std::wstring(exe_path, n)) : L"";

    // Walk up up to 4 parent directories looking for public/<fname>, dist/<fname>, resources/<fname>, or direct <fname>
    std::wstring cur = dir;
    for (int depth = 0; depth < 5 && !cur.empty(); ++depth) {
        std::wstring candidates[4] = {
            cur + L"\\public\\" + fname,
            cur + L"\\dist\\" + fname,
            cur + L"\\resources\\" + fname,
            cur + L"\\" + fname
        };
        for (const auto& c : candidates) {
            if (file_exists_w(c)) return c;
        }
        cur = parent_dir_w(cur);
    }

    // Fallback: current working directory
    wchar_t cwd[MAX_PATH]{};
    if (GetCurrentDirectoryW(MAX_PATH, cwd) > 0) {
        std::wstring c1 = std::wstring(cwd) + L"\\public\\" + fname;
        if (file_exists_w(c1)) return c1;
    }
    return {};
}

bool NotchGreetingVideo::ensure_decoded(bool is_light) {
    if (loaded_attempted_ && loaded_light_ == is_light) {
        return !frames_.empty();
    }

    loaded_attempted_ = true;
    loaded_light_ = is_light;
    frames_.clear();
    uploaded_frame_idx_ = -1;
    duration_ms_ = 0;

    std::wstring path = resolve_video_path(is_light);
    if (path.empty()) return false;

    if (!mf_started_) {
        if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET))) return false;
        mf_started_ = true;
    }

    winrt::com_ptr<IMFAttributes> attrs;
    if (FAILED(MFCreateAttributes(attrs.put(), 1)) || !attrs) return false;
    attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);

    winrt::com_ptr<IMFSourceReader> reader;
    if (FAILED(MFCreateSourceReaderFromURL(path.c_str(), attrs.get(), reader.put())) || !reader) {
        return false;
    }

    winrt::com_ptr<IMFMediaType> out_type;
    if (FAILED(MFCreateMediaType(out_type.put())) || !out_type) return false;
    out_type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    out_type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    if (FAILED(reader->SetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), nullptr, out_type.get()))) {
        return false;
    }

    winrt::com_ptr<IMFMediaType> actual_type;
    if (FAILED(reader->GetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), actual_type.put())) || !actual_type) {
        return false;
    }

    UINT32 vw = 0, vh = 0;
    if (FAILED(MFGetAttributeSize(actual_type.get(), MF_MT_FRAME_SIZE, &vw, &vh)) || vw == 0 || vh == 0) {
        return false;
    }
    INT32 default_stride = static_cast<INT32>(vw * 4u);
    UINT32 stride_u32 = 0;
    if (SUCCEEDED(actual_type->GetUINT32(MF_MT_DEFAULT_STRIDE, &stride_u32))) {
        default_stride = static_cast<INT32>(stride_u32);
    }

    // Decode up to 240 frames (~8s @ 30fps or 4s @ 60fps) into compact 100x100 BGRA frames
    constexpr size_t kMaxFrames = 240;
    uint64_t last_ts = 0;
    while (frames_.size() < kMaxFrames) {
        DWORD stream_idx = 0;
        DWORD flags = 0;
        LONGLONG ll_time = 0;
        winrt::com_ptr<IMFSample> sample;
        HRESULT hr = reader->ReadSample(
            static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM),
            0, &stream_idx, &flags, &ll_time, sample.put()
        );
        if (FAILED(hr) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) break;
        if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
            winrt::com_ptr<IMFMediaType> new_type;
            if (SUCCEEDED(reader->GetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), new_type.put())) && new_type) {
                MFGetAttributeSize(new_type.get(), MF_MT_FRAME_SIZE, &vw, &vh);
                if (SUCCEEDED(new_type->GetUINT32(MF_MT_DEFAULT_STRIDE, &stride_u32))) {
                    default_stride = static_cast<INT32>(stride_u32);
                } else {
                    default_stride = static_cast<INT32>(vw * 4u);
                }
            }
        }
        if (!sample) continue;

        winrt::com_ptr<IMFMediaBuffer> buf;
        if (FAILED(sample->ConvertToContiguousBuffer(buf.put())) || !buf) continue;

        // Prefer IMF2DBuffer::Lock2D so padded H.264 decoder pitch is exact (zero diagonal stride shear!)
        winrt::com_ptr<IMF2DBuffer> buf2d;
        if (SUCCEEDED(buf->QueryInterface(IID_PPV_ARGS(buf2d.put()))) && buf2d) {
            BYTE* scan0 = nullptr;
            LONG pitch = 0;
            if (SUCCEEDED(buf2d->Lock2D(&scan0, &pitch)) && scan0 && pitch != 0) {
                DecodedFrame f{};
                f.timestamp_ms = (ll_time > 0) ? static_cast<uint64_t>(ll_time / 10000LL) : last_ts;
                last_ts = f.timestamp_ms;
                pack_square_cover_bgra(scan0, static_cast<int>(vw), static_cast<int>(vh), static_cast<int>(pitch), kFrameDim, f.bgra);
                frames_.push_back(std::move(f));
                buf2d->Unlock2D();
                continue;
            }
        }

        BYTE* data = nullptr;
        DWORD max_len = 0, cur_len = 0;
        if (SUCCEEDED(buf->Lock(&data, &max_len, &cur_len)) && data) {
            int abs_stride = default_stride < 0 ? -default_stride : default_stride;
            // Derive actual row stride from contiguous buffer size if padded beyond vw * 4
            if (vh > 0 && cur_len > static_cast<DWORD>(abs_stride) * vh && (cur_len % vh) == 0) {
                int inferred = static_cast<int>(cur_len / vh);
                default_stride = (default_stride < 0) ? -inferred : inferred;
                abs_stride = inferred;
            }
            if (cur_len >= static_cast<DWORD>(abs_stride) * vh) {
                const uint8_t* scan0 = (default_stride < 0)
                    ? (data + static_cast<size_t>(vh - 1) * static_cast<size_t>(abs_stride))
                    : data;
                DecodedFrame f{};
                f.timestamp_ms = (ll_time > 0) ? static_cast<uint64_t>(ll_time / 10000LL) : last_ts;
                last_ts = f.timestamp_ms;
                pack_square_cover_bgra(scan0, static_cast<int>(vw), static_cast<int>(vh), default_stride, kFrameDim, f.bgra);
                frames_.push_back(std::move(f));
            }
            buf->Unlock();
        }
    }

    if (frames_.empty()) return false;
    uint64_t avg_step = (frames_.size() > 1)
        ? std::max<uint64_t>(16u, (frames_.back().timestamp_ms - frames_.front().timestamp_ms) / (frames_.size() - 1))
        : 33u;
    duration_ms_ = std::max<uint64_t>(avg_step, frames_.back().timestamp_ms + avg_step);
    return true;
}

ID2D1Bitmap1* NotchGreetingVideo::frame_bitmap_for_time(ID2D1DeviceContext* dc, bool is_light, uint64_t elapsed_ms) {
    if (!dc) return nullptr;
    if (!ensure_decoded(is_light)) return nullptr;
    if (frames_.empty() || duration_ms_ == 0) return nullptr;

    uint64_t loop_ms = elapsed_ms % duration_ms_;
    int best_idx = 0;
    for (int i = 0; i < static_cast<int>(frames_.size()); ++i) {
        if (frames_[static_cast<size_t>(i)].timestamp_ms <= loop_ms) {
            best_idx = i;
        } else {
            break;
        }
    }

    if (!frame_bmp_) {
        D2D1_BITMAP_PROPERTIES1 bp{};
        bp.pixelFormat = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
        bp.dpiX = 96.0f;
        bp.dpiY = 96.0f;
        bp.bitmapOptions = D2D1_BITMAP_OPTIONS_NONE;
        if (FAILED(dc->CreateBitmap(D2D1::SizeU(kFrameDim, kFrameDim), nullptr, 0, bp, frame_bmp_.put())) || !frame_bmp_) {
            return nullptr;
        }
        uploaded_frame_idx_ = -1;
    }

    if (uploaded_frame_idx_ != best_idx) {
        const auto& fr = frames_[static_cast<size_t>(best_idx)];
        D2D1_RECT_U dst_rc = D2D1::RectU(0, 0, kFrameDim, kFrameDim);
        if (SUCCEEDED(frame_bmp_->CopyFromMemory(&dst_rc, fr.bgra.data(), kFrameDim * 4u))) {
            uploaded_frame_idx_ = best_idx;
        }
    }
    return frame_bmp_.get();
}

} // namespace gili
