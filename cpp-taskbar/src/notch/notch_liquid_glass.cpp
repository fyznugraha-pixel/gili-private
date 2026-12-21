#include "notch/notch_liquid_glass.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gili {

NotchLiquidGlassBackdrop::~NotchLiquidGlassBackdrop() {
    free_gdi_dib();
}

void NotchLiquidGlassBackdrop::free_gdi_dib() {
    if (gdi_dc_ && gdi_old_bmp_) {
        SelectObject(gdi_dc_, gdi_old_bmp_);
        gdi_old_bmp_ = nullptr;
    }
    if (gdi_dib_) {
        DeleteObject(gdi_dib_);
        gdi_dib_ = nullptr;
    }
    if (gdi_dc_) {
        DeleteDC(gdi_dc_);
        gdi_dc_ = nullptr;
    }
    gdi_bits_ = nullptr;
    gdi_dib_w_ = 0;
    gdi_dib_h_ = 0;
    gdi_pixels_.clear();
    gdi_valid_ = false;
}

bool NotchLiquidGlassBackdrop::grab_gdi_strip(int screen_x, int screen_y, int w, int h) {
    if (w <= 0 || h <= 0) return false;
    if (!gdi_dc_ || !gdi_dib_ || !gdi_bits_ || gdi_dib_w_ != w || gdi_dib_h_ != h) {
        free_gdi_dib();
        HDC screen_dc = GetDC(nullptr);
        gdi_dc_ = CreateCompatibleDC(screen_dc);
        ReleaseDC(nullptr, screen_dc);
        if (!gdi_dc_) return false;

        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = w;
        bmi.bmiHeader.biHeight = -h;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        void* bits = nullptr;
        gdi_dib_ = CreateDIBSection(gdi_dc_, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!gdi_dib_ || !bits) {
            free_gdi_dib();
            return false;
        }
        gdi_old_bmp_ = SelectObject(gdi_dc_, gdi_dib_);
        gdi_bits_ = static_cast<uint8_t*>(bits);
        gdi_dib_w_ = w;
        gdi_dib_h_ = h;
    }

    HDC screen_dc = GetDC(nullptr);
    if (!screen_dc) return false;
    BOOL ok = BitBlt(gdi_dc_, 0, 0, w, h, screen_dc, screen_x, screen_y, SRCCOPY);
    ReleaseDC(nullptr, screen_dc);
    if (!ok) return false;

    const size_t total = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;
    gdi_pixels_.resize(total);
    std::memcpy(gdi_pixels_.data(), gdi_bits_, total);
    gdi_x_ = screen_x;
    gdi_y_ = screen_y;
    gdi_w_ = w;
    gdi_h_ = h;
    gdi_valid_ = true;
    return true;
}

bool NotchLiquidGlassBackdrop::blur_covers(int l, int t, int r, int b) const {
    return liquid_shader_.has_prepared_blur_h()
        && blur_src_x_ <= l
        && blur_src_y_ <= t
        && (blur_src_x_ + blur_src_w_) >= r
        && (blur_src_y_ + blur_src_h_) >= b;
}

void NotchLiquidGlassBackdrop::attach(HWND hwnd, const MonitorDescriptor& mon) {
    mon_ = mon;
    if (hwnd) {
        capture_detector_.start([this, hwnd](CaptureTriggerKind kind) {
            enter_capture_safe_immediately(hwnd, kind);
        });
    }
}

void NotchLiquidGlassBackdrop::shutdown(HWND hwnd) {
    capture_detector_.stop();
    deactivate(hwnd);
    free_gdi_dib();
    liquid_shader_.shutdown();
    seen_device_gen_ = 0;
}

void NotchLiquidGlassBackdrop::on_device_lost() {
    capture_.shutdown();
    liquid_shader_.shutdown();
    gdi_valid_ = false;
    blur_prepared_sigma_ = -1.0f;
    blur_src_w_ = 0;
    blur_src_h_ = 0;
    optical_active_ = false;
    last_d2d_dc_ = nullptr;
    last_scissor_px_ = RECT{};
    seen_device_gen_ = 0;
}

void NotchLiquidGlassBackdrop::on_monitor_changed(const MonitorDescriptor& mon) {
    mon_ = mon;
    if (capture_.is_ready()) {
        capture_.shutdown();
    }
    liquid_shader_.invalidate_blur_h();
    gdi_valid_ = false;
    last_scissor_px_ = RECT{};
    blur_src_w_ = 0;
    blur_src_h_ = 0;
    last_bw_ = -1.0f;
    exclude_ready_at_ms_ = std::max(exclude_ready_at_ms_, GetTickCount64() + 350);
}

void NotchLiquidGlassBackdrop::deactivate(HWND hwnd) {
    if (capture_.is_ready()) capture_.shutdown();
    if (capture_safe_active_) {
        capture_safe_active_ = false;
        win_compositor_.shutdown();
    }
    liquid_shader_.invalidate_blur_h();
    gdi_valid_ = false;
    last_scissor_px_ = RECT{};
    blur_src_w_ = 0;
    blur_src_h_ = 0;
    blur_prepared_sigma_ = -1.0f;
    if (capture_excluded_ && hwnd) {
        SetWindowDisplayAffinity(hwnd, WDA_NONE);
        capture_excluded_ = false;
    }
    optical_active_ = false;
    last_bw_ = -1.0f;
}

int NotchLiquidGlassBackdrop::resolve_position_mode(NotchPosition pos) {
    switch (pos) {
        case NotchPosition::Bottom:
        case NotchPosition::BottomLeft:
        case NotchPosition::BottomRight:
            return 0;
        case NotchPosition::Left:
            return 2;
        case NotchPosition::Right:
            return 3;
        case NotchPosition::Top:
        case NotchPosition::TopLeft:
        case NotchPosition::TopRight:
        default:
            return 1;
    }
}

void NotchLiquidGlassBackdrop::enter_capture_safe_immediately(HWND hwnd, CaptureTriggerKind kind) {
    if (!hwnd || !optical_active_) return;
    const ULONGLONG now = GetTickCount64();
    if (kind == CaptureTriggerKind::ToggleManual) {
        manual_capture_safe_ = !manual_capture_safe_;
        if (manual_capture_safe_) {
            if (capture_excluded_) {
                SetWindowDisplayAffinity(hwnd, WDA_NONE);
                capture_excluded_ = false;
            }
            capture_safe_active_ = true;
        }
        return;
    }
    if (kind == CaptureTriggerKind::LiveRecord) {
        if (capture_excluded_) {
            SetWindowDisplayAffinity(hwnd, WDA_NONE);
            capture_excluded_ = false;
        }
        live_record_grace_until_ms_ = std::max(live_record_grace_until_ms_, now + 6000);
        capture_safe_active_ = true;
        return;
    }
    // PrintScreen / Win+Shift+S: flip to WDA_NONE immediately while keeping the current blurred desktop texture frozen
    if (capture_excluded_) {
        SetWindowDisplayAffinity(hwnd, WDA_NONE);
        capture_excluded_ = false;
    }
    screenshot_freeze_until_ms_ = std::max(screenshot_freeze_until_ms_, now + 4500);
}

void NotchLiquidGlassBackdrop::handle_capture_detect_tick(HWND hwnd, bool want_optical) {
    if (!hwnd || !want_optical) return;
    if (capture_detector_.is_live_recorder_active() || capture_detector_.is_snipping_overlay_visible()) {
        if (capture_excluded_) {
            SetWindowDisplayAffinity(hwnd, WDA_NONE);
            capture_excluded_ = false;
        }
    }
}

bool NotchLiquidGlassBackdrop::capture_and_prepare_blur(
    DCompSharedDevice& shared,
    HWND hwnd,
    int cap_left,
    int cap_top,
    int cap_w,
    int cap_h,
    int full_l,
    int full_t,
    int full_w,
    int full_h,
    float center_blur_px,
    bool want_live_record_safe,
    bool prefer_full_canvas,
    bool force_blur_refresh,
    bool& out_pixels_changed,
    UINT& out_recommended_timer_ms
) {
    out_pixels_changed = false;
    const ULONGLONG now_ms = GetTickCount64();
    const int req_l = prefer_full_canvas ? full_l : cap_left;
    const int req_t = prefer_full_canvas ? full_t : cap_top;
    const int req_w = prefer_full_canvas ? full_w : cap_w;
    const int req_h = prefer_full_canvas ? full_h : cap_h;
    const int cap_right = cap_left + cap_w;
    const int cap_bottom = cap_top + cap_h;

    if (want_live_record_safe) {
        if (capture_excluded_) {
            SetWindowDisplayAffinity(hwnd, WDA_NONE);
            capture_excluded_ = false;
        }
        if (capture_.is_ready()) capture_.shutdown();
        capture_safe_active_ = true;

        bool changed = false;
        if (!win_compositor_.compose_strip(mon_.bounds, req_l, req_t, req_w, req_h, changed)) {
            out_recommended_timer_ms = 120;
            return false;
        }
        out_pixels_changed = changed;
        if (!changed && !force_blur_refresh && blur_covers(cap_left, cap_top, cap_right, cap_bottom)) {
            out_recommended_timer_ms = (now_ms - last_backdrop_change_ms_ >= 450) ? 280u : 50u;
            return true;
        }
        if (!liquid_shader_.prepare_blur_h_from_pixels(shared.d3d_device(), win_compositor_.pixels().data(), req_w, req_h, center_blur_px, false)) {
            out_recommended_timer_ms = 250;
            return false;
        }
        blur_src_x_ = req_l;
        blur_src_y_ = req_t;
        blur_src_w_ = req_w;
        blur_src_h_ = req_h;
        blur_prepared_sigma_ = center_blur_px;
        ++blur_revision_;
        if (changed) last_backdrop_change_ms_ = now_ms;
        out_pixels_changed = true;
        out_recommended_timer_ms = changed ? 50u : 280u;
        return true;
    }

    if (capture_safe_active_) {
        capture_safe_active_ = false;
        win_compositor_.shutdown();
    }
    if (BackdropCapture::is_dxgi_in_cooldown()) {
        out_recommended_timer_ms = 200;
        return false;
    }
    if (!capture_.is_ready()) {
        capture_.initialize(shared.d3d_device(), mon_.bounds);
    }
    if (!capture_.is_ready()) {
        out_recommended_timer_ms = 500;
        return false;
    }
    if (!capture_excluded_) {
        SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE);
        capture_excluded_ = true;
        exclude_ready_at_ms_ = now_ms + 80;
    }
    if (now_ms < exclude_ready_at_ms_) {
        out_recommended_timer_ms = 40;
        return false;
    }

    bool changed = false;
    const bool acquired = capture_.acquire_region(shared.d3d_device(), req_l, req_t, req_w, req_h, changed);
    if (changed) {
        gdi_valid_ = false;
    }
    const int need_l = prefer_full_canvas ? full_l : cap_left;
    const int need_t = prefer_full_canvas ? full_t : cap_top;
    const int need_r = prefer_full_canvas ? (full_l + full_w) : cap_right;
    const int need_b = prefer_full_canvas ? (full_t + full_h) : cap_bottom;
    const bool dxgi_covers = acquired && (capture_.is_using_gdi_fallback()
        || (capture_.frame_screen_x() <= need_l
            && capture_.frame_screen_y() <= need_t
            && capture_.frame_screen_x() + capture_.frame_width() >= need_r
            && capture_.frame_screen_y() + capture_.frame_height() >= need_b));

    if (dxgi_covers) {
        const UINT active_ms = capture_.is_using_gdi_fallback() ? 16u : 8u;
        const UINT idle_ms = capture_.is_using_gdi_fallback() ? 140u : 50u;
        if (!changed && !force_blur_refresh && blur_covers(need_l, need_t, need_r, need_b)) {
            out_recommended_timer_ms = (now_ms - last_backdrop_change_ms_ >= 450) ? idle_ms : active_ms;
            return true;
        }
        bool ok = false;
        if (capture_.is_using_gdi_fallback()) {
            ok = liquid_shader_.prepare_blur_h_from_pixels(
                shared.d3d_device(),
                capture_.gdi_pixels().data(),
                capture_.frame_width(),
                capture_.frame_height(),
                center_blur_px,
                false
            );
        } else {
            ok = liquid_shader_.prepare_blur_h_from_srv(
                shared.d3d_device(),
                capture_.srv(),
                capture_.frame_width(),
                capture_.frame_height(),
                center_blur_px,
                false
            );
        }
        if (ok) {
            blur_src_x_ = capture_.frame_screen_x();
            blur_src_y_ = capture_.frame_screen_y();
            blur_src_w_ = capture_.frame_width();
            blur_src_h_ = capture_.frame_height();
            blur_prepared_sigma_ = center_blur_px;
            ++blur_revision_;
            if (changed) last_backdrop_change_ms_ = now_ms;
            out_pixels_changed = true;
            out_recommended_timer_ms = changed ? active_ms : idle_ms;
            return true;
        }
    }

    // Either Notch expanded on a static desktop (DXGI WAIT_TIMEOUT) or DXGI lost access momentarily:
    // grab ONE clean full-canvas BitBlt strip (WDA_EXCLUDEFROMCAPTURE is active) so spring morph runs at 120fps.
    const bool gdi_covers = gdi_valid_
        && gdi_x_ <= need_l && gdi_y_ <= need_t
        && (gdi_x_ + gdi_w_) >= need_r
        && (gdi_y_ + gdi_h_) >= need_b;
    bool gdi_just_grabbed = false;
    if (!gdi_covers || !acquired || changed) {
        gdi_just_grabbed = grab_gdi_strip(full_l, full_t, full_w, full_h);
    }
    if (gdi_valid_) {
        if (!gdi_just_grabbed && !force_blur_refresh && blur_covers(need_l, need_t, need_r, need_b)) {
            out_pixels_changed = false;
            out_recommended_timer_ms = 220u;
            return true;
        }
        if (liquid_shader_.prepare_blur_h_from_pixels(shared.d3d_device(), gdi_pixels_.data(), gdi_w_, gdi_h_, center_blur_px, false)) {
            blur_src_x_ = gdi_x_;
            blur_src_y_ = gdi_y_;
            blur_src_w_ = gdi_w_;
            blur_src_h_ = gdi_h_;
            blur_prepared_sigma_ = center_blur_px;
            ++blur_revision_;
            if (gdi_just_grabbed) last_backdrop_change_ms_ = now_ms;
            out_pixels_changed = true;
            out_recommended_timer_ms = 220u;
            return true;
        }
    }

    out_recommended_timer_ms = 120u;
    return false;
}

bool NotchLiquidGlassBackdrop::poll_desktop(
    DCompSharedDevice& shared,
    HWND hwnd,
    int win_screen_x,
    int win_screen_y,
    int surface_px_w,
    int surface_px_h,
    float bx_dip,
    float by_dip,
    float bw_dip,
    float bh_dip,
    float re_dip,
    float dpr,
    const NotchConfig& cfg,
    bool want_optical,
    UINT& out_recommended_timer_ms
) {
    out_recommended_timer_ms = 0;
    if (!want_optical || !hwnd || !shared.is_ready() || !shared.d3d_device()
        || surface_px_w <= 0 || surface_px_h <= 0 || bw_dip <= 1.0f || bh_dip <= 1.0f) {
        bool was_active = optical_active_;
        deactivate(hwnd);
        return was_active;
    }
    if (seen_device_gen_ != 0 && shared.device_generation() != seen_device_gen_) {
        on_device_lost();
    }
    seen_device_gen_ = shared.device_generation();

    const ULONGLONG now_ms = GetTickCount64();
    const bool in_ss_freeze = (now_ms < screenshot_freeze_until_ms_) || capture_detector_.is_snipping_overlay_visible();
    const bool want_live_record_safe = manual_capture_safe_
        || (now_ms < live_record_grace_until_ms_)
        || capture_detector_.is_live_recorder_active();
    if (in_ss_freeze && !want_live_record_safe) {
        if (capture_excluded_) {
            SetWindowDisplayAffinity(hwnd, WDA_NONE);
            capture_excluded_ = false;
        }
        out_recommended_timer_ms = 120;
        return false;
    }

    if (!liquid_shader_.initialize(shared.d3d_device())) {
        bool was_active = optical_active_;
        deactivate(hwnd);
        return was_active;
    }

    const int pad_px = static_cast<int>(std::ceil(28.0f * dpr));
    const int ear_pad_px = static_cast<int>(std::ceil(re_dip * dpr));
    const bool has_mon_bounds = (mon_.bounds.right > mon_.bounds.left && mon_.bounds.bottom > mon_.bounds.top);
    const int v_left = has_mon_bounds ? mon_.bounds.left : GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int v_top = has_mon_bounds ? mon_.bounds.top : GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int v_right = has_mon_bounds ? mon_.bounds.right : (v_left + GetSystemMetrics(SM_CXVIRTUALSCREEN));
    const int v_bottom = has_mon_bounds ? mon_.bounds.bottom : (v_top + GetSystemMetrics(SM_CYVIRTUALSCREEN));
    if (v_right <= v_left || v_bottom <= v_top) {
        out_recommended_timer_ms = 500;
        return false;
    }

    const int cap_left = std::clamp(win_screen_x + static_cast<int>(std::floor(bx_dip * dpr)) - ear_pad_px - pad_px, v_left, v_right - 1);
    const int cap_top = std::clamp(win_screen_y + static_cast<int>(std::floor(by_dip * dpr)) - ear_pad_px - pad_px, v_top, v_bottom - 1);
    const int cap_right = std::clamp(win_screen_x + static_cast<int>(std::ceil((bx_dip + bw_dip) * dpr)) + ear_pad_px + pad_px, cap_left + 1, v_right);
    const int cap_bottom = std::clamp(win_screen_y + static_cast<int>(std::ceil((by_dip + bh_dip) * dpr)) + ear_pad_px + pad_px, cap_top + 1, v_bottom);

    const int full_l = std::clamp(win_screen_x - pad_px, v_left, v_right - 1);
    const int full_t = std::clamp(win_screen_y - pad_px, v_top, v_bottom - 1);
    const int full_r = std::clamp(win_screen_x + surface_px_w + pad_px, full_l + 1, v_right);
    const int full_b = std::clamp(win_screen_y + surface_px_h + pad_px, full_t + 1, v_bottom);

    const float center_blur_px = std::clamp(0.4f + (cfg.blur / 100.0f) * 3.8f, 0.4f, 4.2f) * dpr;
    const bool sigma_changed = std::abs(center_blur_px - blur_prepared_sigma_) > 0.04f;
    const bool need_blur = !blur_covers(cap_left, cap_top, cap_right, cap_bottom) || sigma_changed;

    bool pixels_changed = false;
    const bool ok = capture_and_prepare_blur(
        shared, hwnd,
        cap_left, cap_top, cap_right - cap_left, cap_bottom - cap_top,
        full_l, full_t, full_r - full_l, full_b - full_t,
        center_blur_px,
        want_live_record_safe,
        false,
        need_blur,
        pixels_changed,
        out_recommended_timer_ms
    );
    return (ok && (pixels_changed || !optical_active_));
}

ID2D1Bitmap1* NotchLiquidGlassBackdrop::render_bitmap(
    DCompSharedDevice& shared,
    ID2D1DeviceContext* d2d_dc,
    HWND hwnd,
    int win_screen_x,
    int win_screen_y,
    int surface_px_w,
    int surface_px_h,
    const RECT& scissor_px,
    float bx_dip,
    float by_dip,
    float bw_dip,
    float bh_dip,
    float rb_dip,
    float re_dip,
    float dpr,
    const NotchConfig& cfg,
    bool is_light,
    bool want_optical,
    bool is_animating,
    UINT& out_recommended_timer_ms
) {
    out_recommended_timer_ms = 0;
    if (!want_optical || !hwnd || !d2d_dc || !shared.is_ready() || !shared.d3d_device()
        || surface_px_w <= 0 || surface_px_h <= 0 || bw_dip <= 1.0f || bh_dip <= 1.0f) {
        deactivate(hwnd);
        return nullptr;
    }

    if (seen_device_gen_ != 0 && shared.device_generation() != seen_device_gen_) {
        on_device_lost();
    }
    seen_device_gen_ = shared.device_generation();

    if (!liquid_shader_.initialize(shared.d3d_device())) {
        deactivate(hwnd);
        return nullptr;
    }

    const int pad_px = static_cast<int>(std::ceil(28.0f * dpr));
    const int ear_pad_px = static_cast<int>(std::ceil(re_dip * dpr));
    const bool has_mon_bounds = (mon_.bounds.right > mon_.bounds.left && mon_.bounds.bottom > mon_.bounds.top);
    const int v_left = has_mon_bounds ? mon_.bounds.left : GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int v_top = has_mon_bounds ? mon_.bounds.top : GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int v_right = has_mon_bounds ? mon_.bounds.right : (v_left + GetSystemMetrics(SM_CXVIRTUALSCREEN));
    const int v_bottom = has_mon_bounds ? mon_.bounds.bottom : (v_top + GetSystemMetrics(SM_CYVIRTUALSCREEN));
    if (v_right <= v_left || v_bottom <= v_top) {
        out_recommended_timer_ms = 500;
        return optical_active_ ? liquid_shader_.output_d2d_bitmap() : nullptr;
    }

    const int cap_left = std::clamp(win_screen_x + static_cast<int>(std::floor(bx_dip * dpr)) - ear_pad_px - pad_px, v_left, v_right - 1);
    const int cap_top = std::clamp(win_screen_y + static_cast<int>(std::floor(by_dip * dpr)) - ear_pad_px - pad_px, v_top, v_bottom - 1);
    const int cap_right = std::clamp(win_screen_x + static_cast<int>(std::ceil((bx_dip + bw_dip) * dpr)) + ear_pad_px + pad_px, cap_left + 1, v_right);
    const int cap_bottom = std::clamp(win_screen_y + static_cast<int>(std::ceil((by_dip + bh_dip) * dpr)) + ear_pad_px + pad_px, cap_top + 1, v_bottom);

    const int full_l = std::clamp(win_screen_x - pad_px, v_left, v_right - 1);
    const int full_t = std::clamp(win_screen_y - pad_px, v_top, v_bottom - 1);
    const int full_r = std::clamp(win_screen_x + surface_px_w + pad_px, full_l + 1, v_right);
    const int full_b = std::clamp(win_screen_y + surface_px_h + pad_px, full_t + 1, v_bottom);

    const ULONGLONG now_ms = GetTickCount64();
    const bool in_ss_freeze = (now_ms < screenshot_freeze_until_ms_) || capture_detector_.is_snipping_overlay_visible();
    const bool want_live_record_safe = manual_capture_safe_
        || (now_ms < live_record_grace_until_ms_)
        || capture_detector_.is_live_recorder_active();

    const float center_blur_px = std::clamp(0.4f + (cfg.blur / 100.0f) * 3.8f, 0.4f, 4.2f) * dpr;
    const bool covers = blur_covers(cap_left, cap_top, cap_right, cap_bottom);
    const bool sigma_changed = std::abs(center_blur_px - blur_prepared_sigma_) > 0.04f;

    if (in_ss_freeze && !want_live_record_safe) {
        if (capture_excluded_) {
            SetWindowDisplayAffinity(hwnd, WDA_NONE);
            capture_excluded_ = false;
        }
        out_recommended_timer_ms = 120;
    } else if (!covers || sigma_changed || !liquid_shader_.has_prepared_blur_h()) {
        // Capture ONLY when needed (startup, blur slider drag, or Frame 1 of expand/grow):
        // when animating & expanding, capture full canvas ONCE so all remaining spring frames cost 0 captures!
        bool dummy_changed = false;
        capture_and_prepare_blur(
            shared, hwnd,
            cap_left, cap_top, cap_right - cap_left, cap_bottom - cap_top,
            full_l, full_t, full_r - full_l, full_b - full_t,
            center_blur_px,
            want_live_record_safe,
            is_animating,
            true,
            dummy_changed,
            out_recommended_timer_ms
        );
        if (is_animating && liquid_shader_.has_prepared_blur_h()) {
            out_recommended_timer_ms = 0;
        }
    } else {
        // Already have a valid blurred desktop texture covering the current Notch rect!
        // Skip recapture & Pass 1 completely; schedule quiet background poll when settled.
        if (is_animating) {
            out_recommended_timer_ms = 0;
        } else if (want_live_record_safe) {
            out_recommended_timer_ms = (now_ms - last_backdrop_change_ms_ >= 450) ? 280u : 50u;
        } else {
            const UINT active_ms = capture_.is_using_gdi_fallback() ? 16u : 8u;
            const UINT idle_ms = capture_.is_using_gdi_fallback() ? 140u : 50u;
            out_recommended_timer_ms = (now_ms - last_backdrop_change_ms_ >= 450) ? idle_ms : active_ms;
        }
    }

    if (!liquid_shader_.has_prepared_blur_h()) {
        if (out_recommended_timer_ms == 0) out_recommended_timer_ms = 40;
        return nullptr;
    }

    const int shape_mode = (cfg.shape == NotchShape::Notch) ? 1 : 0;
    const int pos_mode = resolve_position_mode(cfg.position);
    const bool scissor_uncovered =
        scissor_px.left < last_scissor_px_.left || scissor_px.top < last_scissor_px_.top
        || scissor_px.right > last_scissor_px_.right || scissor_px.bottom > last_scissor_px_.bottom;
    const bool pass2_dirty = !optical_active_
        || scissor_uncovered
        || d2d_dc != last_d2d_dc_
        || blur_revision_ != last_rendered_blur_rev_
        || win_screen_x != last_win_x_ || win_screen_y != last_win_y_
        || surface_px_w != last_surf_w_ || surface_px_h != last_surf_h_
        || std::abs(bx_dip - last_bx_) > 0.05f || std::abs(by_dip - last_by_) > 0.05f
        || std::abs(bw_dip - last_bw_) > 0.05f || std::abs(bh_dip - last_bh_) > 0.05f
        || std::abs(rb_dip - last_rb_) > 0.05f || std::abs(re_dip - last_re_) > 0.05f
        || std::abs(cfg.blur - last_blur_) > 0.2f
        || shape_mode != last_shape_mode_ || pos_mode != last_pos_mode_
        || is_light != last_is_light_;

    if (!pass2_dirty && liquid_shader_.output_d2d_bitmap() != nullptr) {
        return liquid_shader_.output_d2d_bitmap();
    }

    LiquidGlassShaderParams sp{};
    sp.surface_w_px = static_cast<float>(surface_px_w);
    sp.surface_h_px = static_cast<float>(surface_px_h);
    sp.body_left_px = bx_dip * dpr;
    sp.body_top_px = by_dip * dpr;
    sp.body_w_px = bw_dip * dpr;
    sp.body_h_px = bh_dip * dpr;
    sp.corner_radius_px = rb_dip * dpr;
    sp.ear_radius_px = re_dip * dpr;
    sp.pad_left_px = static_cast<float>(win_screen_x - blur_src_x_);
    sp.pad_top_px = static_cast<float>(win_screen_y - blur_src_y_);
    sp.center_blur_px = center_blur_px;
    sp.edge_refract_px = 16.0f * dpr;
    sp.rim_width_px = 12.0f * dpr;
    sp.shape_mode = shape_mode;
    sp.position_mode = pos_mode;
    sp.is_light = is_light;
    sp.src_is_rgba = false;

    ID2D1Bitmap1* bmp = liquid_shader_.render_to_d2d_bitmap(
        shared.d3d_device(),
        d2d_dc,
        surface_px_w,
        surface_px_h,
        scissor_px,
        sp
    );
    if (!bmp) {
        if (out_recommended_timer_ms == 0) out_recommended_timer_ms = 120;
        return nullptr;
    }

    optical_active_ = true;
    last_d2d_dc_ = d2d_dc;
    last_rendered_blur_rev_ = blur_revision_;
    last_win_x_ = win_screen_x;
    last_win_y_ = win_screen_y;
    last_surf_w_ = surface_px_w;
    last_surf_h_ = surface_px_h;
    last_bx_ = bx_dip;
    last_by_ = by_dip;
    last_bw_ = bw_dip;
    last_bh_ = bh_dip;
    last_rb_ = rb_dip;
    last_re_ = re_dip;
    last_blur_ = cfg.blur;
    last_shape_mode_ = shape_mode;
    last_pos_mode_ = pos_mode;
    last_is_light_ = is_light;
    last_scissor_px_ = scissor_px;
    return bmp;
}

} // namespace gili
