#include "notch/notch_backdrop_luma.h"

#include <algorithm>

namespace gili {

namespace {

constexpr int kSampleW = 8;
constexpr int kSampleH = 2;
constexpr int kStripGapPx = 6;
constexpr int kStripThicknessPx = 8;
constexpr double kBrightEnter = 0.62;
constexpr double kBrightExit = 0.50;

RECT clip_to(const RECT& r, const RECT& bounds) {
    RECT out{
        std::max(r.left, bounds.left),
        std::max(r.top, bounds.top),
        std::min(r.right, bounds.right),
        std::min(r.bottom, bounds.bottom)
    };
    return out;
}

} // namespace

NotchBackdropLuma::~NotchBackdropLuma() {
    if (mem_dc_ && old_bmp_) SelectObject(mem_dc_, old_bmp_);
    if (dib_) DeleteObject(dib_);
    if (mem_dc_) DeleteDC(mem_dc_);
}

bool NotchBackdropLuma::ensure_dib() {
    if (mem_dc_ && dib_ && bits_) return true;
    HDC screen = GetDC(nullptr);
    if (!screen) return false;
    mem_dc_ = CreateCompatibleDC(screen);
    ReleaseDC(nullptr, screen);
    if (!mem_dc_) return false;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = kSampleW;
    bmi.bmiHeader.biHeight = -kSampleH;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* raw = nullptr;
    dib_ = CreateDIBSection(mem_dc_, &bmi, DIB_RGB_COLORS, &raw, nullptr, 0);
    if (!dib_ || !raw) return false;
    bits_ = static_cast<unsigned char*>(raw);
    old_bmp_ = SelectObject(mem_dc_, dib_);
    SetStretchBltMode(mem_dc_, HALFTONE);
    SetBrushOrgEx(mem_dc_, 0, 0, nullptr);
    return true;
}

bool NotchBackdropLuma::strip_luma(const RECT& strip, double& out_luma) {
    const int w = strip.right - strip.left;
    const int h = strip.bottom - strip.top;
    if (w < 2 || h < 2) return false;

    HDC screen = GetDC(nullptr);
    if (!screen) return false;
    const BOOL ok = StretchBlt(mem_dc_, 0, 0, kSampleW, kSampleH, screen, strip.left, strip.top, w, h, SRCCOPY);
    ReleaseDC(nullptr, screen);
    if (!ok) return false;

    double sum = 0.0;
    for (int i = 0; i < kSampleW * kSampleH; ++i) {
        const unsigned char* px = bits_ + i * 4;
        sum += (0.2126 * px[2] + 0.7152 * px[1] + 0.0722 * px[0]) / 255.0;
    }
    out_luma = sum / static_cast<double>(kSampleW * kSampleH);
    return true;
}

bool NotchBackdropLuma::update(const RECT& body, const RECT& bounds) {
    if (!ensure_dib()) return false;

    const RECT strips[4] = {
        { body.left - kStripGapPx - kStripThicknessPx, body.top, body.left - kStripGapPx, body.bottom },
        { body.right + kStripGapPx, body.top, body.right + kStripGapPx + kStripThicknessPx, body.bottom },
        { body.left, body.bottom + kStripGapPx, body.right, body.bottom + kStripGapPx + kStripThicknessPx },
        { body.left, body.top - kStripGapPx - kStripThicknessPx, body.right, body.top - kStripGapPx },
    };

    double total = 0.0;
    int used = 0;
    for (const RECT& s : strips) {
        double luma = 0.0;
        if (strip_luma(clip_to(s, bounds), luma)) {
            total += luma;
            ++used;
        }
    }
    if (used == 0) return false;

    const double avg = total / used;
    const bool prev = bright_;
    if (!bright_ && avg >= kBrightEnter) bright_ = true;
    else if (bright_ && avg <= kBrightExit) bright_ = false;
    return bright_ != prev;
}

bool NotchBackdropLuma::clear() {
    const bool was = bright_;
    bright_ = false;
    return was;
}

} // namespace gili
