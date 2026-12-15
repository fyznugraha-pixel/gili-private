#pragma once

#include <Windows.h>

namespace gili {

// Samples thin strips of desktop pixels just outside the Notch body to decide whether the
// app behind it is bright (white document, light browser page). Used so translucent Notch
// surfaces can switch to dark text instead of disappearing on a light backdrop.
class NotchBackdropLuma {
public:
    ~NotchBackdropLuma();

    // Returns true when the bright/dark verdict flipped.
    bool update(const RECT& body_screen_px, const RECT& monitor_bounds);

    bool is_bright() const { return bright_; }

    // Returns true when a bright verdict was cleared.
    bool clear();

private:
    bool ensure_dib();
    bool strip_luma(const RECT& strip, double& out_luma);

    HDC mem_dc_ = nullptr;
    HBITMAP dib_ = nullptr;
    HGDIOBJ old_bmp_ = nullptr;
    unsigned char* bits_ = nullptr;
    bool bright_ = false;
};

} // namespace gili
