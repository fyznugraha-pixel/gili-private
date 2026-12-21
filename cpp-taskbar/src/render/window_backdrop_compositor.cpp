#include "render/window_backdrop_compositor.h"

#include <dwmapi.h>
#include <algorithm>
#include <cstring>

namespace gili {

namespace {

constexpr UINT kPwRenderFullContent = 0x00000002;

uint64_t hash_bgra_strip(const uint8_t* bgra, int w, int h) {
    if (!bgra || w <= 0 || h <= 0) return 0;
    uint64_t hval = 14695981039346656037ULL;
    const int step_x = std::max(1, w / 28);
    const int step_y = std::max(1, h / 8);
    for (int y = 0; y < h; y += step_y) {
        const uint8_t* row = bgra + static_cast<size_t>(y) * static_cast<size_t>(w) * 4;
        for (int x = 0; x < w; x += step_x) {
            uint32_t px = 0;
            std::memcpy(&px, row + static_cast<size_t>(x) * 4, 4);
            hval ^= px;
            hval *= 1099511628211ULL;
        }
    }
    return hval;
}

bool get_window_visual_rect(HWND hwnd, RECT& out_rc) {
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &out_rc, sizeof(out_rc)))) {
        if (out_rc.right > out_rc.left && out_rc.bottom > out_rc.top) {
            return true;
        }
    }
    return GetWindowRect(hwnd, &out_rc) != FALSE;
}

bool is_compositable_window(HWND hwnd, DWORD self_pid) {
    if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) return false;

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0 || pid == self_pid) return false;

    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if ((ex & WS_EX_TOOLWINDOW) != 0) return false;

    int cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
        return false;
    }

    // Skip shell desktop hosts so the cached wallpaper serves cleanly as layer 0
    wchar_t cls[64]{};
    GetClassNameW(hwnd, cls, 64);
    if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0
        || wcscmp(cls, L"Shell_TrayWnd") == 0 || wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0
        || wcscmp(cls, L"EdgeUiInputWndClass") == 0 || wcscmp(cls, L"EdgeUiInputTopWndClass") == 0) {
        return false;
    }

    // Skip invisible 0-alpha layered windows
    if ((ex & WS_EX_LAYERED) != 0) {
        BYTE alpha = 255;
        DWORD flags = 0;
        if (GetLayeredWindowAttributes(hwnd, nullptr, &alpha, &flags) && (flags & LWA_ALPHA) != 0 && alpha < 8) {
            return false;
        }
    }

    return true;
}

bool is_window_fully_opaque(HWND hwnd) {
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if ((ex & WS_EX_LAYERED) != 0) return false;
    return true;
}

} // namespace

WindowBackdropCompositor::~WindowBackdropCompositor() {
    shutdown();
}

void WindowBackdropCompositor::shutdown() {
    free_dibs();
    wp_bgra_.clear();
    wp_bgra_.shrink_to_fit();
    strip_pixels_.clear();
    strip_pixels_.shrink_to_fit();
    cached_wp_path_.clear();
    wp_w_ = 0;
    wp_h_ = 0;
    strip_w_ = 0;
    strip_h_ = 0;
    last_hash_ = 0;
    wic_ = nullptr;
}

void WindowBackdropCompositor::invalidate_wallpaper() {
    cached_wp_path_.clear();
    wp_bgra_.clear();
    wp_w_ = 0;
    wp_h_ = 0;
}

void WindowBackdropCompositor::free_dibs() {
    if (comp_dc_) {
        if (comp_old_) { SelectObject(comp_dc_, comp_old_); comp_old_ = nullptr; }
        DeleteDC(comp_dc_);
        comp_dc_ = nullptr;
    }
    if (comp_dib_) { DeleteObject(comp_dib_); comp_dib_ = nullptr; }
    comp_bits_ = nullptr;
    comp_w_ = 0;
    comp_h_ = 0;

    if (win_dc_) {
        if (win_old_) { SelectObject(win_dc_, win_old_); win_old_ = nullptr; }
        DeleteDC(win_dc_);
        win_dc_ = nullptr;
    }
    if (win_dib_) { DeleteObject(win_dib_); win_dib_ = nullptr; }
    win_w_ = 0;
    win_h_ = 0;
}

bool WindowBackdropCompositor::ensure_comp_dib(int w, int h) {
    if (comp_dc_ && comp_dib_ && comp_bits_ && comp_w_ == w && comp_h_ == h) return true;
    if (comp_dc_) {
        if (comp_old_) { SelectObject(comp_dc_, comp_old_); comp_old_ = nullptr; }
        DeleteDC(comp_dc_);
        comp_dc_ = nullptr;
    }
    if (comp_dib_) { DeleteObject(comp_dib_); comp_dib_ = nullptr; }
    comp_bits_ = nullptr;

    HDC sdc = GetDC(nullptr);
    comp_dc_ = CreateCompatibleDC(sdc);
    ReleaseDC(nullptr, sdc);
    if (!comp_dc_) return false;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    comp_dib_ = CreateDIBSection(comp_dc_, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!comp_dib_ || !bits) return false;
    comp_old_ = SelectObject(comp_dc_, comp_dib_);
    comp_bits_ = static_cast<uint8_t*>(bits);
    comp_w_ = w;
    comp_h_ = h;
    return true;
}

bool WindowBackdropCompositor::ensure_win_dib(int w, int h) {
    if (win_dc_ && win_dib_ && win_w_ >= w && win_h_ >= h) return true;
    if (win_dc_) {
        if (win_old_) { SelectObject(win_dc_, win_old_); win_old_ = nullptr; }
        DeleteDC(win_dc_);
        win_dc_ = nullptr;
    }
    if (win_dib_) { DeleteObject(win_dib_); win_dib_ = nullptr; }

    HDC sdc = GetDC(nullptr);
    win_dc_ = CreateCompatibleDC(sdc);
    ReleaseDC(nullptr, sdc);
    if (!win_dc_) return false;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    win_dib_ = CreateDIBSection(win_dc_, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!win_dib_) return false;
    win_old_ = SelectObject(win_dc_, win_dib_);
    win_w_ = w;
    win_h_ = h;
    return true;
}

bool WindowBackdropCompositor::ensure_wallpaper_cache(const RectI& monitor_bounds) {
    const int mon_w = std::max(1, monitor_bounds.width());
    const int mon_h = std::max(1, monitor_bounds.height());

    wchar_t path_buf[MAX_PATH]{};
    SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, path_buf, 0);
    std::wstring wp_path(path_buf);

    if (!wp_bgra_.empty() && wp_w_ == mon_w && wp_h_ == mon_h && cached_wp_path_ == wp_path) {
        return true;
    }

    cached_wp_path_ = wp_path;
    cached_wp_bounds_ = monitor_bounds;
    wp_w_ = mon_w;
    wp_h_ = mon_h;
    wp_bgra_.assign(static_cast<size_t>(mon_w) * static_cast<size_t>(mon_h) * 4, 0);

    // Default fallback fill: Windows solid desktop color
    COLORREF desk_col = GetSysColor(COLOR_DESKTOP);
    uint8_t dr = GetRValue(desk_col);
    uint8_t dg = GetGValue(desk_col);
    uint8_t db = GetBValue(desk_col);
    for (size_t i = 0; i < wp_bgra_.size(); i += 4) {
        wp_bgra_[i + 0] = db;
        wp_bgra_[i + 1] = dg;
        wp_bgra_[i + 2] = dr;
        wp_bgra_[i + 3] = 255;
    }

    if (wp_path.empty()) return true;

    if (!wic_) {
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic_.put()));
    }
    if (!wic_) return true;

    winrt::com_ptr<IWICBitmapDecoder> dec;
    if (FAILED(wic_->CreateDecoderFromFilename(wp_path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, dec.put())) || !dec) {
        return true;
    }
    winrt::com_ptr<IWICBitmapFrameDecode> frame;
    if (FAILED(dec->GetFrame(0, frame.put())) || !frame) return true;

    UINT img_w = 0, img_h = 0;
    frame->GetSize(&img_w, &img_h);
    if (img_w == 0 || img_h == 0) return true;

    // Aspect-fill scaling (same as Windows "Fill" wallpaper fit)
    double scale = std::max(static_cast<double>(mon_w) / img_w, static_cast<double>(mon_h) / img_h);
    UINT scaled_w = std::max<UINT>(static_cast<UINT>(mon_w), static_cast<UINT>(std::lround(img_w * scale)));
    UINT scaled_h = std::max<UINT>(static_cast<UINT>(mon_h), static_cast<UINT>(std::lround(img_h * scale)));

    winrt::com_ptr<IWICBitmapScaler> scaler;
    if (FAILED(wic_->CreateBitmapScaler(scaler.put())) || !scaler) return true;
    if (FAILED(scaler->Initialize(frame.get(), scaled_w, scaled_h, WICBitmapInterpolationModeFant))) return true;

    winrt::com_ptr<IWICFormatConverter> conv;
    if (FAILED(wic_->CreateFormatConverter(conv.put())) || !conv) return true;
    if (FAILED(conv->Initialize(scaler.get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        return true;
    }

    WICRect crop{};
    crop.X = static_cast<INT>((scaled_w - static_cast<UINT>(mon_w)) / 2);
    crop.Y = static_cast<INT>((scaled_h - static_cast<UINT>(mon_h)) / 2);
    crop.Width = mon_w;
    crop.Height = mon_h;
    conv->CopyPixels(&crop, static_cast<UINT>(mon_w * 4), static_cast<UINT>(wp_bgra_.size()), wp_bgra_.data());
    return true;
}

bool WindowBackdropCompositor::compose_strip(
    const RectI& monitor_bounds,
    int cap_left,
    int cap_top,
    int cap_w,
    int cap_h,
    bool& out_changed
) {
    out_changed = false;
    if (cap_w <= 0 || cap_h <= 0) return false;
    if (!ensure_comp_dib(cap_w, cap_h)) return false;

    ensure_wallpaper_cache(monitor_bounds);

    // 1. Blit cached wallpaper strip as layer 0 (clamped cleanly across monitor boundaries / negative coords)
    if (wp_w_ > 0 && wp_h_ > 0 && wp_bgra_.size() >= static_cast<size_t>(wp_w_) * static_cast<size_t>(wp_h_) * 4) {
        for (int y = 0; y < cap_h; ++y) {
            const int my = std::clamp((cap_top + y) - monitor_bounds.top, 0, wp_h_ - 1);
            uint8_t* dst_row = comp_bits_ + static_cast<size_t>(y) * static_cast<size_t>(cap_w) * 4;
            const uint8_t* wp_row = wp_bgra_.data() + static_cast<size_t>(my) * static_cast<size_t>(wp_w_) * 4;

            const int left_pad = std::clamp(monitor_bounds.left - cap_left, 0, cap_w);
            for (int x = 0; x < left_pad; ++x) {
                std::memcpy(dst_row + static_cast<size_t>(x) * 4, wp_row, 4);
            }

            const int src_x = std::clamp(cap_left + left_pad - monitor_bounds.left, 0, wp_w_ - 1);
            const int copy_w = std::min(cap_w - left_pad, wp_w_ - src_x);
            if (copy_w > 0) {
                std::memcpy(
                    dst_row + static_cast<size_t>(left_pad) * 4,
                    wp_row + static_cast<size_t>(src_x) * 4,
                    static_cast<size_t>(copy_w) * 4
                );
            }

            const int right_start = left_pad + std::max(0, copy_w);
            const uint8_t* right_px = wp_row + static_cast<size_t>(wp_w_ - 1) * 4;
            for (int x = right_start; x < cap_w; ++x) {
                std::memcpy(dst_row + static_cast<size_t>(x) * 4, right_px, 4);
            }
        }
    }

    // 2. Collect visible top-level windows overlapping the dock strip (top-to-bottom Z-order)
    struct OverlapWin {
        HWND hwnd;
        RECT bounds;
    };
    struct EnumCtx {
        RECT strip_rc;
        DWORD self_pid;
        std::vector<OverlapWin> list;
    };
    EnumCtx ctx{
        RECT{ cap_left, cap_top, cap_left + cap_w, cap_top + cap_h },
        GetCurrentProcessId(),
        {}
    };

    EnumWindows([](HWND hwnd, LPARAM lp) -> BOOL {
        auto* c = reinterpret_cast<EnumCtx*>(lp);
        if (!is_compositable_window(hwnd, c->self_pid)) return TRUE;

        RECT wrc{};
        if (!get_window_visual_rect(hwnd, wrc)) return TRUE;

        RECT inter{};
        if (!IntersectRect(&inter, &wrc, &c->strip_rc)) return TRUE;

        c->list.push_back({ hwnd, wrc });
        // Stop once an opaque window completely covers the strip (no need to paint buried windows)
        if (is_window_fully_opaque(hwnd)
            && wrc.left <= c->strip_rc.left && wrc.top <= c->strip_rc.top
            && wrc.right >= c->strip_rc.right && wrc.bottom >= c->strip_rc.bottom) {
            return FALSE;
        }
        return (c->list.size() < 4) ? TRUE : FALSE;
    }, reinterpret_cast<LPARAM>(&ctx));

    // 3. Paint overlapping windows back-to-front onto comp_dc_
    for (auto it = ctx.list.rbegin(); it != ctx.list.rend(); ++it) {
        if (IsHungAppWindow(it->hwnd)) continue;
        RECT raw_rc{};
        if (!GetWindowRect(it->hwnd, &raw_rc)) continue;
        int ww = raw_rc.right - raw_rc.left;
        int wh = raw_rc.bottom - raw_rc.top;
        if (ww <= 0 || wh <= 0 || ww > 7680 || wh > 4320) continue;

        if (!ensure_win_dib(ww, wh)) continue;
        if (!PrintWindow(it->hwnd, win_dc_, kPwRenderFullContent)) {
            if (!PrintWindow(it->hwnd, win_dc_, 0)) continue;
        }

        RECT inter{};
        if (!IntersectRect(&inter, &raw_rc, &ctx.strip_rc)) continue;
        int dst_x = inter.left - cap_left;
        int dst_y = inter.top - cap_top;
        int src_x = inter.left - raw_rc.left;
        int src_y = inter.top - raw_rc.top;
        int blt_w = inter.right - inter.left;
        int blt_h = inter.bottom - inter.top;
        BitBlt(comp_dc_, dst_x, dst_y, blt_w, blt_h, win_dc_, src_x, src_y, SRCCOPY);
    }

    GdiFlush();

    uint64_t h = hash_bgra_strip(comp_bits_, cap_w, cap_h);
    if (strip_w_ == cap_w && strip_h_ == cap_h && !strip_pixels_.empty() && h == last_hash_) {
        out_changed = false;
        return true;
    }

    const size_t total = static_cast<size_t>(cap_w) * static_cast<size_t>(cap_h) * 4;
    strip_pixels_.resize(total);
    std::memcpy(strip_pixels_.data(), comp_bits_, total);
    strip_w_ = cap_w;
    strip_h_ = cap_h;
    last_hash_ = h;
    out_changed = true;
    return true;
}

float WindowBackdropCompositor::sample_average_luma() const {
    if (strip_w_ <= 0 || strip_h_ <= 0 || strip_pixels_.size() < static_cast<size_t>(strip_w_) * static_cast<size_t>(strip_h_) * 4) {
        return -1.0f;
    }
    double sum = 0.0;
    int count = 0;
    for (int ry = 0; ry < 3; ++ry) {
        int y = std::clamp((strip_h_ * (ry + 1)) / 4, 0, strip_h_ - 1);
        for (int rx = 0; rx < 12; ++rx) {
            int x = std::clamp((strip_w_ * (rx + 1)) / 13, 0, strip_w_ - 1);
            size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(strip_w_) + static_cast<size_t>(x)) * 4;
            float b = strip_pixels_[idx + 0] / 255.0f;
            float g = strip_pixels_[idx + 1] / 255.0f;
            float r = strip_pixels_[idx + 2] / 255.0f;
            sum += 0.299 * r + 0.587 * g + 0.114 * b;
            ++count;
        }
    }
    return (count > 0) ? static_cast<float>(sum / count) : -1.0f;
}

} // namespace gili
