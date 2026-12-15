#include "widgets/overlay_popups.h"
#include "core/i18n.h"

#include <windows.ui.composition.interop.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.Graphics.DirectX.h>

#include <algorithm>
#include <cmath>

namespace gili {

namespace wuc = winrt::Windows::UI::Composition;
namespace wfn = winrt::Windows::Foundation::Numerics;

namespace {

constexpr DWORD kPopupDwmwaHostBackdrop = 17;

void enable_popup_host_backdrop_dwm(HWND hwnd) {
    DWMNCRENDERINGPOLICY ncrp = DWMNCRP_DISABLED;
    DwmSetWindowAttribute(hwnd, DWMWA_NCRENDERING_POLICY, &ncrp, sizeof(ncrp));
    BOOL use_host = TRUE;
    DwmSetWindowAttribute(hwnd, kPopupDwmwaHostBackdrop, &use_host, sizeof(use_host));
    MARGINS m = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &m);
}

constexpr wchar_t kTooltipClass[] = L"GiliCppTaskbarTooltipClass";
constexpr wchar_t kContextMenuClass[] = L"GiliCppTaskbarContextMenuClass";
constexpr wchar_t kPreviewPopupClass[] = L"GiliCppTaskbarPreviewPopupClass";
constexpr wchar_t kThumbHostClass[] = L"GiliCppTaskbarThumbHostClass";

LRESULT CALLBACK thumb_host_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK tooltip_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(hwnd, msg, wp, lp);
}

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

D2D1_COLOR_F rgba(float r, float g, float b, float a) {
    return D2D1::ColorF(r, g, b, a);
}

void draw_popup_surface_matching_taskbar(
    ID2D1RenderTarget* rt,
    float w_css,
    float h_css,
    float rad,
    const GlassSurfacePalette& pal
) {
    if (!rt) return;
    D2D1_ROUNDED_RECT frame = D2D1::RoundedRect(D2D1::RectF(0.5f, 0.5f, w_css - 0.5f, h_css - 0.5f), rad, rad);
    const bool is_light = pal.is_custom_light;

    if (pal.is_translucent) {
        // Airy 144Hz Liquid Glass wash over real DWM blurred backdrop (matches taskbar & flyouts 1:1)
        const float op = std::clamp(pal.effective_opacity, 0.20f, 1.0f);
        D2D1_GRADIENT_STOP stops[3]{};
        if (is_light) {
            stops[0] = { 0.0f, rgba(1.0f, 1.0f, 1.0f, std::clamp(op * 0.34f, 0.16f, 0.50f)) };
            stops[1] = { 0.5f, rgba(0.97f, 0.98f, 1.0f, std::clamp(op * 0.26f, 0.12f, 0.42f)) };
            stops[2] = { 1.0f, rgba(0.94f, 0.96f, 0.99f, std::clamp(op * 0.32f, 0.15f, 0.48f)) };
        } else {
            stops[0] = { 0.0f, rgba(pal.bg_stop0.r, pal.bg_stop0.g, pal.bg_stop0.b, std::clamp(op * 0.32f, 0.16f, 0.50f)) };
            stops[1] = { 0.5f, rgba(pal.bg_stop1.r, pal.bg_stop1.g, pal.bg_stop1.b, std::clamp(op * 0.38f, 0.20f, 0.56f)) };
            stops[2] = { 1.0f, rgba(pal.bg_stop2.r, pal.bg_stop2.g, pal.bg_stop2.b, std::clamp(op * 0.44f, 0.24f, 0.62f)) };
        }
        winrt::com_ptr<ID2D1GradientStopCollection> gsc;
        if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 3, gsc.put())) && gsc) {
            winrt::com_ptr<ID2D1LinearGradientBrush> br;
            if (SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(0, h_css)), gsc.get(), br.put())) && br) {
                rt->FillRoundedRectangle(frame, br.get());
            }
        }
        // Specular diagonal glass lustre veil
        D2D1_GRADIENT_STOP sheen[3] = {
            { 0.0f, rgba(1.0f, 1.0f, 1.0f, is_light ? 0.30f : 0.22f) },
            { 0.42f, rgba(1.0f, 1.0f, 1.0f, 0.04f) },
            { 1.0f, rgba(1.0f, 1.0f, 1.0f, is_light ? 0.14f : 0.10f) },
        };
        winrt::com_ptr<ID2D1GradientStopCollection> sgsc;
        if (SUCCEEDED(rt->CreateGradientStopCollection(sheen, 3, sgsc.put())) && sgsc) {
            winrt::com_ptr<ID2D1LinearGradientBrush> sbr;
            if (SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(w_css * 0.55f, h_css)), sgsc.get(), sbr.put())) && sbr) {
                rt->FillRoundedRectangle(frame, sbr.get());
            }
        }
        // 135-deg Liquid Glass prismatic bevel stroke
        D2D1_GRADIENT_STOP bev[4] = {
            { 0.0f, rgba(1.0f, 1.0f, 1.0f, is_light ? 0.90f : 0.52f) },
            { 0.35f, rgba(1.0f, 1.0f, 1.0f, is_light ? 0.28f : 0.14f) },
            { 0.70f, rgba(1.0f, 1.0f, 1.0f, is_light ? 0.40f : 0.18f) },
            { 1.0f, rgba(1.0f, 1.0f, 1.0f, is_light ? 0.85f : 0.46f) },
        };
        winrt::com_ptr<ID2D1GradientStopCollection> bgsc;
        if (SUCCEEDED(rt->CreateGradientStopCollection(bev, 4, bgsc.put())) && bgsc) {
            winrt::com_ptr<ID2D1LinearGradientBrush> bbr;
            if (SUCCEEDED(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(w_css, h_css)), bgsc.get(), bbr.put())) && bbr) {
                rt->DrawRoundedRectangle(frame, bbr.get(), 1.35f);
            }
        }
        winrt::com_ptr<ID2D1SolidColorBrush> outer_br;
        D2D1_COLOR_F outer_col = is_light ? rgba(0.06f, 0.09f, 0.16f, 0.12f) : rgba(0.0f, 0.0f, 0.0f, 0.26f);
        if (SUCCEEDED(rt->CreateSolidColorBrush(outer_col, outer_br.put())) && outer_br) {
            rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(0.25f, 0.25f, w_css - 0.25f, h_css - 0.25f), rad, rad), outer_br.get(), 0.75f);
        }
    } else {
        winrt::com_ptr<ID2D1SolidColorBrush> bg_br, bd_br;
        D2D1_COLOR_F solid = rgba(pal.bg_stop0.r, pal.bg_stop0.g, pal.bg_stop0.b, std::clamp(pal.bg_stop0.a, 0.96f, 1.0f));
        if (SUCCEEDED(rt->CreateSolidColorBrush(solid, bg_br.put())) && bg_br) {
            rt->FillRoundedRectangle(frame, bg_br.get());
        }
        D2D1_COLOR_F bd_col = is_light ? rgba(0.0f, 0.0f, 0.0f, 0.14f) : rgba(1.0f, 1.0f, 1.0f, 0.16f);
        if (SUCCEEDED(rt->CreateSolidColorBrush(bd_col, bd_br.put())) && bd_br) {
            rt->DrawRoundedRectangle(frame, bd_br.get(), 1.0f);
        }
    }
}

void register_popup_class(HINSTANCE hinst, const wchar_t* name, WNDPROC proc) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = proc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = name;
    RegisterClassExW(&wc);
}

void compute_popup_origin(
    const RectF& anchor_screen_css,
    float popup_w_css,
    float popup_h_css,
    float gap_css,
    const MonitorDescriptor& mon,
    DockPosition pos,
    int& out_x_px,
    int& out_y_px
) {
    const float dpr = std::max(1.0f, mon.dpi_scale);
    const float mon_l = static_cast<float>(mon.bounds.left) / dpr;
    const float mon_t = static_cast<float>(mon.bounds.top) / dpr;
    const float mon_r = static_cast<float>(mon.bounds.right) / dpr;
    const float mon_b = static_cast<float>(mon.bounds.bottom) / dpr;

    float x = anchor_screen_css.x + (anchor_screen_css.width - popup_w_css) * 0.5f;
    float y = anchor_screen_css.y - popup_h_css - gap_css;
    switch (pos) {
        case DockPosition::Bottom:
            x = anchor_screen_css.x + (anchor_screen_css.width - popup_w_css) * 0.5f;
            y = anchor_screen_css.y - popup_h_css - gap_css;
            break;
        case DockPosition::Top:
            x = anchor_screen_css.x + (anchor_screen_css.width - popup_w_css) * 0.5f;
            y = anchor_screen_css.y + anchor_screen_css.height + gap_css;
            break;
        case DockPosition::Left:
            x = anchor_screen_css.x + anchor_screen_css.width + gap_css;
            y = anchor_screen_css.y + (anchor_screen_css.height - popup_h_css) * 0.5f;
            break;
        case DockPosition::Right:
            x = anchor_screen_css.x - popup_w_css - gap_css;
            y = anchor_screen_css.y + (anchor_screen_css.height - popup_h_css) * 0.5f;
            break;
    }

    x = std::clamp(x, mon_l + 8.0f, std::max(mon_l + 8.0f, mon_r - popup_w_css - 8.0f));
    y = std::clamp(y, mon_t + 8.0f, std::max(mon_t + 8.0f, mon_b - popup_h_css - 8.0f));
    out_x_px = static_cast<int>(std::round(x * dpr));
    out_y_px = static_cast<int>(std::round(y * dpr));
}

bool hit_rect(const RectF& r, float x, float y) {
    return x >= r.x && x <= r.x + r.width && y >= r.y && y <= r.y + r.height;
}

struct WindowVisualSize {
    int width_px = 0;
    int height_px = 0;
    int full_w_px = 0;
    int full_h_px = 0;
    int crop_left = 0;
    int crop_top = 0;
    int crop_right = 0;
    int crop_bottom = 0;
    bool can_crop = false;
};

WindowVisualSize query_window_visual_size(HWND src_hwnd) {
    WindowVisualSize out{};
    if (!src_hwnd || !IsWindow(src_hwnd)) return out;

    if (IsIconic(src_hwnd)) {
        WINDOWPLACEMENT wp{};
        wp.length = sizeof(wp);
        if (GetWindowPlacement(src_hwnd, &wp)) {
            if (wp.showCmd == SW_SHOWMAXIMIZED || (wp.flags & WPF_RESTORETOMAXIMIZED) != 0) {
                HMONITOR hmon = MonitorFromWindow(src_hwnd, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi{};
                mi.cbSize = sizeof(mi);
                if (hmon && GetMonitorInfoW(hmon, &mi)) {
                    out.width_px = mi.rcWork.right - mi.rcWork.left;
                    out.height_px = mi.rcWork.bottom - mi.rcWork.top;
                    return out;
                }
            }
            out.width_px = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
            out.height_px = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
            return out;
        }
        return out;
    }

    RECT win_rc{};
    const bool has_win = GetWindowRect(src_hwnd, &win_rc) != FALSE;
    RECT ext_rc{};
    const bool has_ext = SUCCEEDED(DwmGetWindowAttribute(
        src_hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &ext_rc, sizeof(ext_rc)
    ));

    if (has_ext && (ext_rc.right - ext_rc.left) > 16 && (ext_rc.bottom - ext_rc.top) > 16) {
        out.width_px = ext_rc.right - ext_rc.left;
        out.height_px = ext_rc.bottom - ext_rc.top;
        if (has_win) {
            out.full_w_px = win_rc.right - win_rc.left;
            out.full_h_px = win_rc.bottom - win_rc.top;
            out.crop_left = std::max<int>(0, ext_rc.left - win_rc.left);
            out.crop_top = std::max<int>(0, ext_rc.top - win_rc.top);
            out.crop_right = std::max<int>(0, win_rc.right - ext_rc.right);
            out.crop_bottom = std::max<int>(0, win_rc.bottom - ext_rc.bottom);
            out.can_crop = (out.crop_left + out.crop_top + out.crop_right + out.crop_bottom) > 0;
        }
        return out;
    }
    if (has_win && (win_rc.right - win_rc.left) > 16 && (win_rc.bottom - win_rc.top) > 16) {
        out.width_px = win_rc.right - win_rc.left;
        out.height_px = win_rc.bottom - win_rc.top;
        out.full_w_px = out.width_px;
        out.full_h_px = out.height_px;
    }
    return out;
}

} // namespace

// --- LayeredD2DCanvas ---

bool LayeredD2DCanvas::ensure(ID2D1Factory* factory, int w, int h) {
    if (!factory || w <= 0 || h <= 0) return false;
    if (mem_dc && dib && dc_rt && px_w == w && px_h == h) return true;
    release();

    HDC screen_dc = GetDC(nullptr);
    mem_dc = CreateCompatibleDC(screen_dc);
    ReleaseDC(nullptr, screen_dc);
    if (!mem_dc) return false;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h; // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    dib = CreateDIBSection(mem_dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dib || !bits) {
        release();
        return false;
    }
    old_bmp = SelectObject(mem_dc, dib);

    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f,
        96.0f
    );
    if (FAILED(factory->CreateDCRenderTarget(&props, dc_rt.put())) || !dc_rt) {
        release();
        return false;
    }

    RECT rc{ 0, 0, w, h };
    if (FAILED(dc_rt->BindDC(mem_dc, &rc))) {
        release();
        return false;
    }

    px_w = w;
    px_h = h;
    return true;
}

void LayeredD2DCanvas::release() {
    dc_rt = nullptr;
    if (mem_dc) {
        if (old_bmp) {
            SelectObject(mem_dc, old_bmp);
            old_bmp = nullptr;
        }
        DeleteDC(mem_dc);
        mem_dc = nullptr;
    }
    if (dib) {
        DeleteObject(dib);
        dib = nullptr;
    }
    bits = nullptr;
    px_w = 0;
    px_h = 0;
}

bool LayeredD2DCanvas::present(HWND hwnd, int screen_x, int screen_y) {
    if (!hwnd || !mem_dc || px_w <= 0 || px_h <= 0) return false;
    POINT dst{ screen_x, screen_y };
    SIZE sz{ px_w, px_h };
    POINT src{ 0, 0 };
    BLENDFUNCTION bf{};
    bf.BlendOp = AC_SRC_OVER;
    bf.SourceConstantAlpha = 255;
    bf.AlphaFormat = AC_SRC_ALPHA;
    return UpdateLayeredWindow(hwnd, nullptr, &dst, &sz, mem_dc, &src, 0, &bf, ULW_ALPHA) != FALSE;
}

// --- DCompPopupCanvas ---

bool DCompPopupCanvas::attach(DCompSharedDevice& shared, HWND target_hwnd) {
    release();
    if (!shared.is_ready() || !target_hwnd) return false;
    dcomp = &shared;
    hwnd = target_hwnd;
    enable_popup_host_backdrop_dwm(hwnd);
    try {
        auto interop = dcomp->compositor().as<ABI::Windows::UI::Composition::Desktop::ICompositorDesktopInterop>();
        ABI::Windows::UI::Composition::Desktop::IDesktopWindowTarget* raw_target = nullptr;
        if (FAILED(interop->CreateDesktopWindowTarget(hwnd, FALSE, &raw_target)) || !raw_target) {
            release();
            return false;
        }
        target = wuc::Desktop::DesktopWindowTarget(raw_target, winrt::take_ownership_from_abi);
        root_visual = dcomp->compositor().CreateContainerVisual();
        backdrop_visual = dcomp->compositor().CreateSpriteVisual();
        content_visual = dcomp->compositor().CreateSpriteVisual();
        root_visual.Children().InsertAtBottom(backdrop_visual);
        root_visual.Children().InsertAtTop(content_visual);
        target.Root(root_visual);
        seen_device_gen = shared.device_generation();
        return true;
    } catch (...) {
        release();
        return false;
    }
}

void DCompPopupCanvas::release() {
    blur_brush = nullptr;
    cached_sigma = -1.0f;
    drawing_surface = nullptr;
    content_visual = nullptr;
    backdrop_visual = nullptr;
    root_visual = nullptr;
    target = nullptr;
    px_w = 0;
    px_h = 0;
}

bool DCompPopupCanvas::begin_draw(
    int w,
    int h,
    float corner_rad_css,
    float dpr,
    const GlassSurfacePalette& pal,
    winrt::com_ptr<ID2D1DeviceContext>& out_dc
) {
    if (!dcomp || !dcomp->is_ready() || !hwnd || w <= 0 || h <= 0) return false;
    if (dcomp->device_generation() != seen_device_gen || !root_visual) {
        if (!attach(*dcomp, hwnd)) return false;
    }
    try {
        const float pw = static_cast<float>(w);
        const float ph = static_cast<float>(h);
        if (!drawing_surface || px_w != w || px_h != h) {
            root_visual.Size(wfn::float2{ pw, ph });
            backdrop_visual.Size(wfn::float2{ pw, ph });
            content_visual.Size(wfn::float2{ pw, ph });

            auto geo = dcomp->compositor().CreateRoundedRectangleGeometry();
            geo.Size(wfn::float2{ pw, ph });
            geo.CornerRadius(wfn::float2{ corner_rad_css * dpr, corner_rad_css * dpr });
            backdrop_visual.Clip(dcomp->compositor().CreateGeometricClip(geo));

            drawing_surface = dcomp->graphics_device().CreateDrawingSurface(
                winrt::Windows::Foundation::Size{ pw, ph },
                winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
                winrt::Windows::Graphics::DirectX::DirectXAlphaMode::Premultiplied
            );
            auto sb = dcomp->compositor().CreateSurfaceBrush(drawing_surface);
            sb.Stretch(wuc::CompositionStretch::Fill);
            content_visual.Brush(sb);
            px_w = w;
            px_h = h;
        }

        if (pal.use_native_blur) {
            const float sigma = std::clamp(pal.effective_blur * 0.085f, 2.5f, 7.5f);
            if (!blur_brush || std::abs(cached_sigma - sigma) >= 0.05f) {
                blur_brush = dcomp->create_gaussian_blur_brush(sigma, 1.46f);
                cached_sigma = sigma;
            }
            if (blur_brush) backdrop_visual.Brush(blur_brush);
            else backdrop_visual.Brush(dcomp->compositor().CreateHostBackdropBrush());
            backdrop_visual.IsVisible(true);
        } else {
            backdrop_visual.Brush(nullptr);
            backdrop_visual.IsVisible(false);
        }

        auto interop = drawing_surface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
        POINT offset{};
        HRESULT bhr = interop->BeginDraw(nullptr, __uuidof(ID2D1DeviceContext), out_dc.put_void(), &offset);
        if (FAILED(bhr) || !out_dc) {
            if (dcomp->check_and_recover_device_lost(bhr)) {
                attach(*dcomp, hwnd);
            }
            return false;
        }
        out_dc->SetDpi(96.0f * dpr, 96.0f * dpr);
        out_dc->SetTransform(D2D1::Matrix3x2F::Translation(
            static_cast<float>(offset.x) / dpr,
            static_cast<float>(offset.y) / dpr
        ));
        return true;
    } catch (...) {
        return false;
    }
}

void DCompPopupCanvas::end_draw_and_position(int screen_x, int screen_y, bool show_noactivate) {
    if (!drawing_surface || !hwnd) return;
    try {
        auto interop = drawing_surface.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
        HRESULT ehr = interop->EndDraw();
        if (FAILED(ehr) && dcomp && dcomp->check_and_recover_device_lost(ehr)) {
            attach(*dcomp, hwnd);
            return;
        }
    } catch (...) {
    }
    UINT flags = SWP_NOACTIVATE | (show_noactivate ? SWP_SHOWWINDOW : SWP_NOZORDER);
    SetWindowPos(hwnd, HWND_TOPMOST, screen_x, screen_y, px_w, px_h, flags);
}

// --- DockTooltipWindow ---

DockTooltipWindow::~DockTooltipWindow() {
    destroy();
}

bool DockTooltipWindow::create(HINSTANCE hinst, DCompSharedDevice& dcomp) {
    dcomp_ = &dcomp;
    register_popup_class(hinst, kTooltipClass, tooltip_wnd_proc);

    hwnd_ = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TRANSPARENT,
        kTooltipClass,
        L"Gili Tooltip",
        WS_POPUP,
        0, 0, 1, 1,
        nullptr, nullptr, hinst, nullptr
    );
    if (!hwnd_) return false;
    dcomp_canvas_.attach(dcomp, hwnd_);

    if (IDWriteFactory* dw = dcomp.dwrite_factory()) {
        dw->CreateTextFormat(
            L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_MEDIUM,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"en-US", title_fmt_.put()
        );
        if (title_fmt_) {
            title_fmt_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            title_fmt_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            winrt::com_ptr<IDWriteInlineObject> ellipsis;
            if (SUCCEEDED(dw->CreateEllipsisTrimmingSign(title_fmt_.get(), ellipsis.put())) && ellipsis) {
                DWRITE_TRIMMING trimming{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
                title_fmt_->SetTrimming(&trimming, ellipsis.get());
            }
        }
        dw->CreateTextFormat(
            L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 9.5f, L"en-US", badge_fmt_.put()
        );
        if (badge_fmt_) {
            badge_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            badge_fmt_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            badge_fmt_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
    }
    return true;
}

void DockTooltipWindow::destroy() {
    dcomp_canvas_.release();
    title_fmt_ = nullptr;
    badge_fmt_ = nullptr;
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    visible_ = false;
}

void DockTooltipWindow::show(
    const std::string& title,
    bool is_active,
    const RectF& anchor_screen_css,
    const MonitorDescriptor& mon,
    const NavbarConfig& cfg,
    const GlassSurfacePalette& pal
) {
    if (!hwnd_ || !dcomp_ || !dcomp_->is_ready() || title.empty()) return;

    const float dpr = std::max(1.0f, mon.dpi_scale);
    std::wstring wtitle = utf8_to_wide(title);

    float text_w = static_cast<float>(title.size()) * 6.8f;
    winrt::com_ptr<IDWriteTextLayout> layout;
    if (IDWriteFactory* dw = dcomp_->dwrite_factory(); title_fmt_ && dw
        && SUCCEEDED(dw->CreateTextLayout(wtitle.c_str(), static_cast<UINT32>(wtitle.size()), title_fmt_.get(), 240.0f, 24.0f, layout.put())) && layout) {
        DWRITE_TEXT_METRICS tm{};
        if (SUCCEEDED(layout->GetMetrics(&tm))) {
            text_w = std::min(220.0f, tm.widthIncludingTrailingWhitespace);
        }
    }

    const float badge_w = is_active ? 44.0f : 0.0f;
    const float badge_gap = is_active ? 7.0f : 0.0f;
    const float pad_x = 12.0f;
    const float w_css = std::clamp(pad_x * 2.0f + text_w + badge_gap + badge_w, 48.0f, 300.0f);
    const float h_css = 29.0f;

    const int px_w = std::max(1, static_cast<int>(std::round(w_css * dpr)));
    const int px_h = std::max(1, static_cast<int>(std::round(h_css * dpr)));

    int sx = 0, sy = 0;
    compute_popup_origin(anchor_screen_css, w_css, h_css, 10.0f, mon, cfg.position, sx, sy);

    winrt::com_ptr<ID2D1DeviceContext> dc;
    if (!dcomp_canvas_.begin_draw(px_w, px_h, 9.0f, dpr, pal, dc)) return;
    auto* rt = dc.get();
    rt->Clear(rgba(0.0f, 0.0f, 0.0f, 0.0f));

    const bool is_light = pal.is_custom_light;
    D2D1_COLOR_F ink_col = is_light ? rgba(0.08f, 0.09f, 0.12f, 0.95f) : rgba(1.0f, 1.0f, 1.0f, 0.95f);
    auto accent = parse_hex_color(cfg.accent).value_or(ColorF{ 0.22f, 0.51f, 0.96f, 1.0f });

    winrt::com_ptr<ID2D1SolidColorBrush> ink_br, acc_br, acc_bg;
    rt->CreateSolidColorBrush(ink_col, ink_br.put());
    rt->CreateSolidColorBrush(rgba(accent.r, accent.g, accent.b, 0.95f), acc_br.put());
    rt->CreateSolidColorBrush(rgba(accent.r, accent.g, accent.b, 0.18f), acc_bg.put());

    draw_popup_surface_matching_taskbar(rt, w_css, h_css, 9.0f, pal);

    if (title_fmt_ && ink_br) {
        rt->DrawTextW(
            wtitle.c_str(),
            static_cast<UINT32>(wtitle.size()),
            title_fmt_.get(),
            D2D1::RectF(pad_x, 0.0f, pad_x + text_w + 4.0f, h_css),
            ink_br.get(),
            D2D1_DRAW_TEXT_OPTIONS_CLIP
        );
    }

    if (is_active && badge_fmt_ && acc_bg && acc_br) {
        float bx = pad_x + text_w + badge_gap;
        D2D1_ROUNDED_RECT bpill = D2D1::RoundedRect(D2D1::RectF(bx, 6.0f, bx + badge_w, h_css - 6.0f), 5.0f, 5.0f);
        rt->FillRoundedRectangle(bpill, acc_bg.get());
        rt->DrawTextW(L"Active", 6, badge_fmt_.get(), bpill.rect, acc_br.get());
    }

    dcomp_canvas_.end_draw_and_position(sx, sy, true);
    visible_ = true;
    last_title_ = title;
    last_active_ = is_active;
}

void DockTooltipWindow::hide() {
    if (!hwnd_ || !visible_) return;
    ShowWindow(hwnd_, SW_HIDE);
    visible_ = false;
}

// --- AppContextMenuWindow ---

AppContextMenuWindow::~AppContextMenuWindow() {
    destroy();
}

bool AppContextMenuWindow::create(
    HINSTANCE hinst,
    DCompSharedDevice& dcomp,
    SelectCallback on_select,
    DismissCallback on_dismiss
) {
    dcomp_ = &dcomp;
    on_select_ = std::move(on_select);
    on_dismiss_ = std::move(on_dismiss);
    register_popup_class(hinst, kContextMenuClass, &AppContextMenuWindow::wnd_proc);

    hwnd_ = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        kContextMenuClass,
        L"Gili App Menu",
        WS_POPUP,
        0, 0, 1, 1,
        nullptr, nullptr, hinst, this
    );
    if (!hwnd_) return false;
    dcomp_canvas_.attach(dcomp, hwnd_);

    if (IDWriteFactory* dw = dcomp.dwrite_factory()) {
        dw->CreateTextFormat(
            L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.0f, L"en-US", header_fmt_.put()
        );
        if (header_fmt_) {
            header_fmt_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            header_fmt_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
        dw->CreateTextFormat(
            L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_REGULAR,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"en-US", item_fmt_.put()
        );
        if (item_fmt_) {
            item_fmt_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            item_fmt_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
    }
    return true;
}

void AppContextMenuWindow::destroy() {
    hide();
    dcomp_canvas_.release();
    header_fmt_ = nullptr;
    item_fmt_ = nullptr;
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void AppContextMenuWindow::show(
    const DockAppItem& app,
    const RectF& anchor_screen_css,
    const MonitorDescriptor& mon,
    const NavbarConfig& cfg,
    const GlassSurfacePalette& pal
) {
    if (!hwnd_ || !dcomp_ || !dcomp_->is_ready()) return;

    if (visible_ && app_.id == app.id) {
        hide();
        return;
    }
    if (!last_dismissed_app_id_.empty() && last_dismissed_app_id_ == app.id) {
        ULONGLONG elapsed = GetTickCount64() - last_dismissed_tick_;
        POINT now_pt{};
        GetCursorPos(&now_pt);
        bool same_spot = (std::abs(now_pt.x - last_dismissed_pt_.x) <= 44)
            && (std::abs(now_pt.y - last_dismissed_pt_.y) <= 44);
        if (elapsed < 450 || (same_spot && elapsed < 1000)) {
            last_dismissed_app_id_.clear();
            return;
        }
    }
    last_dismissed_app_id_.clear();

    app_ = app;
    cfg_ = cfg;
    pal_ = pal;
    dpr_ = std::max(1.0f, mon.dpi_scale);
    hovered_index_ = -1;
    actions_.clear();
    item_rects_css_.clear();

    actions_.push_back(ContextMenuAction{ "new_instance", tr("Buka jendela baru", "Open new window"), false, 0 });
    if (app.is_pinned) {
        actions_.push_back(ContextMenuAction{ "unpin", tr("Lepas dari taskbar", "Unpin from taskbar"), false, 0 });
    } else {
        actions_.push_back(ContextMenuAction{ "pin", tr("Sematkan ke taskbar", "Pin to taskbar"), false, 0 });
    }
    if (app.windows.size() == 1) {
        actions_.push_back(ContextMenuAction{ "close_hwnd", tr("Tutup jendela", "Close window"), true, app.windows[0].hwnd });
    } else if (app.windows.size() > 1) {
        actions_.push_back(ContextMenuAction{
            "close_all",
            std::string(tr("Tutup semua jendela (", "Close all windows (")) + std::to_string(app.windows.size()) + ")",
            true,
            0
        });
    }

    const float header_h = 30.0f;
    const float row_h = 30.0f;
    const float pad = 6.0f;
    win_w_css_ = 204.0f;
    win_h_css_ = pad + header_h + 6.0f + static_cast<float>(actions_.size()) * row_h + pad;

    float cur_y = pad + header_h + 6.0f;
    for (size_t i = 0; i < actions_.size(); ++i) {
        item_rects_css_.push_back(RectF{ pad, cur_y, win_w_css_ - pad * 2.0f, row_h });
        cur_y += row_h;
    }

    compute_popup_origin(anchor_screen_css, win_w_css_, win_h_css_, 10.0f, mon, cfg.position, win_x_, win_y_);
    render();
    const int px_w = std::max(1, static_cast<int>(std::round(win_w_css_ * dpr_)));
    const int px_h = std::max(1, static_cast<int>(std::round(win_h_css_ * dpr_)));
    SetWindowPos(hwnd_, HWND_TOPMOST, win_x_, win_y_, px_w, px_h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    visible_ = true;
    mouse_was_down_ = ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000) != 0;
    SetTimer(hwnd_, kDismissPollTimer, 30, nullptr);
}

void AppContextMenuWindow::hide() {
    if (!hwnd_ || !visible_) return;
    last_dismissed_app_id_ = app_.id;
    last_dismissed_tick_ = GetTickCount64();
    GetCursorPos(&last_dismissed_pt_);
    KillTimer(hwnd_, kDismissPollTimer);
    ShowWindow(hwnd_, SW_HIDE);
    visible_ = false;
    hovered_index_ = -1;
}

void AppContextMenuWindow::render() {
    if (!hwnd_ || !dcomp_ || !dcomp_->is_ready()) return;
    const int px_w = std::max(1, static_cast<int>(std::round(win_w_css_ * dpr_)));
    const int px_h = std::max(1, static_cast<int>(std::round(win_h_css_ * dpr_)));
    winrt::com_ptr<ID2D1DeviceContext> dc;
    if (!dcomp_canvas_.begin_draw(px_w, px_h, 12.0f, dpr_, pal_, dc)) return;
    auto* rt = dc.get();
    rt->Clear(rgba(0.0f, 0.0f, 0.0f, 0.0f));

    const bool is_light = pal_.is_custom_light;
    D2D1_COLOR_F div_col = is_light ? rgba(0.0f, 0.0f, 0.0f, 0.08f) : rgba(1.0f, 1.0f, 1.0f, 0.10f);
    D2D1_COLOR_F ink_col = is_light ? rgba(0.08f, 0.09f, 0.12f, 0.95f) : rgba(1.0f, 1.0f, 1.0f, 0.94f);
    D2D1_COLOR_F sub_col = is_light ? rgba(0.18f, 0.20f, 0.24f, 0.72f) : rgba(1.0f, 1.0f, 1.0f, 0.64f);
    D2D1_COLOR_F hov_col = is_light ? rgba(0.0f, 0.0f, 0.0f, 0.08f) : rgba(1.0f, 1.0f, 1.0f, 0.12f);
    D2D1_COLOR_F red_col = rgba(0.96f, 0.36f, 0.38f, 0.96f);
    D2D1_COLOR_F red_hov = rgba(0.94f, 0.27f, 0.29f, 0.18f);

    winrt::com_ptr<ID2D1SolidColorBrush> div_br, ink_br, sub_br, hov_br, red_br, red_hov_br;
    rt->CreateSolidColorBrush(div_col, div_br.put());
    rt->CreateSolidColorBrush(ink_col, ink_br.put());
    rt->CreateSolidColorBrush(sub_col, sub_br.put());
    rt->CreateSolidColorBrush(hov_col, hov_br.put());
    rt->CreateSolidColorBrush(red_col, red_br.put());
    rt->CreateSolidColorBrush(red_hov, red_hov_br.put());

    draw_popup_surface_matching_taskbar(rt, win_w_css_, win_h_css_, 12.0f, pal_);

    if (header_fmt_ && sub_br) {
        std::wstring title = utf8_to_wide(app_.name);
        rt->DrawTextW(
            title.c_str(),
            static_cast<UINT32>(title.size()),
            header_fmt_.get(),
            D2D1::RectF(14.0f, 6.0f, win_w_css_ - 14.0f, 36.0f),
            sub_br.get(),
            D2D1_DRAW_TEXT_OPTIONS_CLIP
        );
    }
    if (div_br) {
        rt->DrawLine(D2D1::Point2F(10.0f, 38.5f), D2D1::Point2F(win_w_css_ - 10.0f, 38.5f), div_br.get(), 1.0f);
    }

    for (size_t i = 0; i < actions_.size() && i < item_rects_css_.size(); ++i) {
        const auto& act = actions_[i];
        const auto& r = item_rects_css_[i];
        const bool is_hov = (static_cast<int>(i) == hovered_index_);
        if (is_hov) {
            auto* hbr = act.destructive ? red_hov_br.get() : hov_br.get();
            if (hbr) {
                rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.x + r.width, r.y + r.height), 7.0f, 7.0f), hbr);
            }
        }
        if (item_fmt_) {
            std::wstring lbl = utf8_to_wide(act.label);
            auto* tbr = act.destructive ? red_br.get() : ink_br.get();
            if (tbr) {
                rt->DrawTextW(
                    lbl.c_str(),
                    static_cast<UINT32>(lbl.size()),
                    item_fmt_.get(),
                    D2D1::RectF(r.x + 10.0f, r.y, r.x + r.width - 10.0f, r.y + r.height),
                    tbr,
                    D2D1_DRAW_TEXT_OPTIONS_CLIP
                );
            }
        }
    }

    dcomp_canvas_.end_draw_and_position(win_x_, win_y_, false);
}

LRESULT CALLBACK AppContextMenuWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AppContextMenuWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<AppContextMenuWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<AppContextMenuWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->handle_message(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT AppContextMenuWindow::handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;

        case WM_MOUSEMOVE: {
            float x = static_cast<float>(static_cast<short>(LOWORD(lp))) / dpr_;
            float y = static_cast<float>(static_cast<short>(HIWORD(lp))) / dpr_;
            int hit = -1;
            for (size_t i = 0; i < item_rects_css_.size(); ++i) {
                if (hit_rect(item_rects_css_[i], x, y)) {
                    hit = static_cast<int>(i);
                    break;
                }
            }
            if (hit != hovered_index_) {
                hovered_index_ = hit;
                render();
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            float x = static_cast<float>(static_cast<short>(LOWORD(lp))) / dpr_;
            float y = static_cast<float>(static_cast<short>(HIWORD(lp))) / dpr_;
            int hit = -1;
            for (size_t i = 0; i < item_rects_css_.size(); ++i) {
                if (hit_rect(item_rects_css_[i], x, y)) {
                    hit = static_cast<int>(i);
                    break;
                }
            }
            if (hit >= 0 && hit < static_cast<int>(actions_.size())) {
                auto chosen = actions_[static_cast<size_t>(hit)];
                auto app_copy = app_;
                hide();
                if (on_select_) on_select_(app_copy, chosen);
            } else {
                hide();
                if (on_dismiss_) on_dismiss_();
            }
            return 0;
        }

        case WM_TIMER:
            if (wp == kDismissPollTimer && visible_) {
                if ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0) {
                    hide();
                    if (on_dismiss_) on_dismiss_();
                    return 0;
                }
                bool down = ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000) != 0;
                if (down && !mouse_was_down_) {
                    POINT pt{};
                    GetCursorPos(&pt);
                    RECT rc{};
                    GetWindowRect(hwnd_, &rc);
                    if (!PtInRect(&rc, pt)) {
                        hide();
                        if (on_dismiss_) on_dismiss_();
                        return 0;
                    }
                }
                mouse_was_down_ = down;
                return 0;
            }
            break;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// --- WindowPreviewPopup ---

WindowPreviewPopup::~WindowPreviewPopup() {
    destroy();
}

bool WindowPreviewPopup::create(
    HINSTANCE hinst,
    DCompSharedDevice& dcomp,
    ActivateCallback on_activate,
    CloseCallback on_close,
    HoverChangeCallback on_hover_change,
    SlotsSyncCallback on_slots_sync
) {
    hinst_ = hinst;
    dcomp_ = &dcomp;
    on_activate_ = std::move(on_activate);
    on_close_ = std::move(on_close);
    on_hover_change_ = std::move(on_hover_change);
    on_slots_sync_ = std::move(on_slots_sync);
    register_popup_class(hinst, kPreviewPopupClass, &WindowPreviewPopup::wnd_proc);
    register_popup_class(hinst, kThumbHostClass, &thumb_host_wnd_proc);

    hwnd_ = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
        kPreviewPopupClass,
        L"Gili Window Preview",
        WS_POPUP,
        0, 0, 1, 1,
        nullptr, nullptr, hinst, this
    );
    if (!hwnd_) return false;
    dcomp_canvas_.attach(dcomp, hwnd_);

    if (IDWriteFactory* dw = dcomp.dwrite_factory()) {
        dw->CreateTextFormat(
            L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_MEDIUM,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.0f, L"en-US", title_fmt_.put()
        );
        if (title_fmt_) {
            title_fmt_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            title_fmt_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            winrt::com_ptr<IDWriteInlineObject> ellipsis;
            if (SUCCEEDED(dw->CreateEllipsisTrimmingSign(title_fmt_.get(), ellipsis.put())) && ellipsis) {
                DWRITE_TRIMMING trimming{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
                title_fmt_->SetTrimming(&trimming, ellipsis.get());
            }
        }
        dw->CreateTextFormat(
            L"Segoe UI Variable Text", nullptr, DWRITE_FONT_WEIGHT_REGULAR,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 10.0f, L"en-US", meta_fmt_.put()
        );
        if (meta_fmt_) {
            meta_fmt_->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            meta_fmt_->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            meta_fmt_->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
    }
    return true;
}

void WindowPreviewPopup::destroy() {
    hide();
    clear_native_dwm_thumbnails();
    for (int i = 0; i < 4; ++i) {
        if (thumb_hosts_[i]) {
            DestroyWindow(thumb_hosts_[i]);
            thumb_hosts_[i] = nullptr;
        }
    }
    dcomp_canvas_.release();
    title_fmt_ = nullptr;
    meta_fmt_ = nullptr;
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void WindowPreviewPopup::show(
    const DockAppItem& app,
    const RectF& anchor_screen_css,
    const MonitorDescriptor& mon,
    const NavbarConfig& cfg,
    const GlassSurfacePalette& pal
) {
    if (!hwnd_ || !dcomp_ || !dcomp_->is_ready() || app.windows.empty()) {
        hide();
        return;
    }

    app_ = app;
    cfg_ = cfg;
    pal_ = pal;
    dpr_ = std::max(1.0f, mon.dpi_scale);
    hovered_card_ = -1;
    hovered_close_ = -1;
    cards_.clear();

    const size_t visible_count = std::min<size_t>(app.windows.size(), 4);
    const bool has_overflow = app.windows.size() > 4;
    const float max_thumb_w = 210.0f;
    const float max_thumb_h = 122.0f;
    const float min_card_w = 112.0f;
    const float min_thumb_h = 56.0f;
    const float header_h = 28.0f;
    const float card_pad_x = 6.0f;
    const float card_pad_b = 6.0f;
    const float gap = 8.0f;
    const float pad = 8.0f;
    const float overflow_h = has_overflow ? 22.0f : 0.0f;

    struct CardMeasure {
        float thumb_w = 180.0f;
        float thumb_h = 102.0f;
        float card_w = 192.0f;
    };
    std::vector<CardMeasure> measures;
    measures.reserve(visible_count);
    float max_row_thumb_h = min_thumb_h;

    for (size_t i = 0; i < visible_count; ++i) {
        CardMeasure m{};
        HWND src_hwnd = reinterpret_cast<HWND>(app.windows[i].hwnd);
        WindowVisualSize vs = query_window_visual_size(src_hwnd);
        if (vs.width_px > 16 && vs.height_px > 16) {
            float win_w_css = static_cast<float>(vs.width_px) / dpr_;
            float win_h_css = static_cast<float>(vs.height_px) / dpr_;
            float fit = std::min(max_thumb_w / win_w_css, max_thumb_h / win_h_css);
            fit = std::min(fit, 0.42f);
            m.thumb_w = std::clamp(std::round(win_w_css * fit), 48.0f, max_thumb_w);
            m.thumb_h = std::clamp(std::round(win_h_css * fit), min_thumb_h, max_thumb_h);
        } else {
            m.thumb_w = 180.0f;
            m.thumb_h = 102.0f;
        }
        m.card_w = std::max(min_card_w, m.thumb_w + card_pad_x * 2.0f);
        max_row_thumb_h = std::max(max_row_thumb_h, m.thumb_h);
        measures.push_back(m);
    }

    const float card_h = header_h + max_row_thumb_h + card_pad_b;
    float total_cards_w = 0.0f;
    for (const auto& m : measures) total_cards_w += m.card_w;
    if (visible_count > 1) total_cards_w += static_cast<float>(visible_count - 1) * gap;

    win_w_css_ = pad * 2.0f + total_cards_w;
    win_h_css_ = pad * 2.0f + card_h + (has_overflow ? (6.0f + overflow_h) : 0.0f);

    float cx = pad;
    for (size_t i = 0; i < visible_count; ++i) {
        const auto& m = measures[i];
        CardHit c{};
        c.hwnd = app.windows[i].hwnd;
        c.card_rect_css = RectF{ cx, pad, m.card_w, card_h };
        c.close_rect_css = RectF{ cx + m.card_w - 24.0f, pad + 4.0f, 20.0f, 20.0f };
        float thumb_x = cx + std::round((m.card_w - m.thumb_w) * 0.5f);
        float thumb_y = pad + header_h + std::round((max_row_thumb_h - m.thumb_h) * 0.5f);
        c.thumb_rect_css = RectF{ thumb_x, thumb_y, m.thumb_w, m.thumb_h };
        cards_.push_back(c);
        cx += m.card_w + gap;
    }

    compute_popup_origin(anchor_screen_css, win_w_css_, win_h_css_, 12.0f, mon, cfg.position, win_x_, win_y_);
    render();
    const int px_w = std::max(1, static_cast<int>(std::round(win_w_css_ * dpr_)));
    const int px_h = std::max(1, static_cast<int>(std::round(win_h_css_ * dpr_)));
    SetWindowPos(hwnd_, HWND_TOPMOST, win_x_, win_y_, px_w, px_h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    visible_ = true;
    mouse_was_down_ = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0)
        || ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
    outside_since_ms_ = 0;
    SetTimer(hwnd_, kDismissPollTimer, 90, nullptr);

    const bool all_native_ok = sync_native_dwm_thumbnails();

    // Only fall back to Rust GiliDwmPreview overlay if native C++ DWM thumbnails could not register,
    // avoiding duplicate topmost overlays over thumb_hosts_.
    if (all_native_ok) {
        if (used_rust_fallback_) {
            used_rust_fallback_ = false;
            if (on_slots_sync_) on_slots_sync_({});
        }
    } else if (on_slots_sync_) {
        std::vector<PreviewSlotSpec> slots;
        slots.reserve(cards_.size());
        for (const auto& c : cards_) {
            PreviewSlotSpec s{};
            s.hwnd = c.hwnd;
            s.x = win_x_ + static_cast<int32_t>(std::round(c.thumb_rect_css.x * dpr_));
            s.y = win_y_ + static_cast<int32_t>(std::round(c.thumb_rect_css.y * dpr_));
            s.width = std::max(1, static_cast<int32_t>(std::round(c.thumb_rect_css.width * dpr_)));
            s.height = std::max(1, static_cast<int32_t>(std::round(c.thumb_rect_css.height * dpr_)));
            slots.push_back(s);
        }
        used_rust_fallback_ = true;
        on_slots_sync_(slots);
    }
}

void WindowPreviewPopup::hide() {
    clear_native_dwm_thumbnails();
    used_rust_fallback_ = false;
    if (hwnd_) {
        KillTimer(hwnd_, kDismissPollTimer);
    }
    if (!hwnd_ || !visible_) return;
    ShowWindow(hwnd_, SW_HIDE);
    visible_ = false;
    hovered_ = false;
    tracking_mouse_ = false;
    mouse_was_down_ = false;
    outside_since_ms_ = 0;
    hovered_card_ = -1;
    hovered_close_ = -1;
    app_ = {};
}

void WindowPreviewPopup::clear_native_dwm_thumbnails() {
    for (int i = 0; i < 4; ++i) {
        if (thumb_handles_[i]) {
            DwmUnregisterThumbnail(thumb_handles_[i]);
            thumb_handles_[i] = nullptr;
        }
        if (thumb_hosts_[i]) {
            ShowWindow(thumb_hosts_[i], SW_HIDE);
        }
    }
}

bool WindowPreviewPopup::sync_native_dwm_thumbnails() {
    clear_native_dwm_thumbnails();
    if (!hinst_ || !visible_) return false;

    const size_t count = std::min<size_t>(cards_.size(), 4);
    if (count == 0) return true;
    size_t registered_count = 0;
    for (size_t i = 0; i < count; ++i) {
        HWND src_hwnd = reinterpret_cast<HWND>(cards_[i].hwnd);
        if (!src_hwnd || !IsWindow(src_hwnd)) continue;

        if (!thumb_hosts_[i]) {
            thumb_hosts_[i] = CreateWindowExW(
                WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST,
                kThumbHostClass,
                L"",
                WS_POPUP | WS_CLIPSIBLINGS,
                0, 0, 1, 1,
                nullptr, nullptr, hinst_, nullptr
            );
            if (!thumb_hosts_[i]) continue;
            SetLayeredWindowAttributes(thumb_hosts_[i], 0, 255, LWA_ALPHA);
            DWMNCRENDERINGPOLICY ncrp = DWMNCRP_DISABLED;
            DwmSetWindowAttribute(thumb_hosts_[i], DWMWA_NCRENDERING_POLICY, &ncrp, sizeof(ncrp));
            BOOL disable_trans = TRUE;
            DwmSetWindowAttribute(thumb_hosts_[i], DWMWA_TRANSITIONS_FORCEDISABLED, &disable_trans, sizeof(disable_trans));
            DWM_WINDOW_CORNER_PREFERENCE corner = DWMWCP_ROUNDSMALL;
            DwmSetWindowAttribute(thumb_hosts_[i], DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
        }

        const auto& tr = cards_[i].thumb_rect_css;
        int sx = win_x_ + static_cast<int>(std::round(tr.x * dpr_));
        int sy = win_y_ + static_cast<int>(std::round(tr.y * dpr_));
        int sw = std::max(1, static_cast<int>(std::round(tr.width * dpr_)));
        int sh = std::max(1, static_cast<int>(std::round(tr.height * dpr_)));

        HTHUMBNAIL hthumb = nullptr;
        if (FAILED(DwmRegisterThumbnail(thumb_hosts_[i], src_hwnd, &hthumb)) || !hthumb) {
            continue;
        }
        thumb_handles_[i] = hthumb;

        SIZE src_sz{};
        int host_x = sx;
        int host_y = sy;
        int host_w = sw;
        int host_h = sh;
        RECT src_rc{};
        bool use_src_rc = false;

        if (SUCCEEDED(DwmQueryThumbnailSourceSize(hthumb, &src_sz)) && src_sz.cx > 0 && src_sz.cy > 0) {
            int eff_w = src_sz.cx;
            int eff_h = src_sz.cy;

            WindowVisualSize vs = query_window_visual_size(src_hwnd);
            if (vs.can_crop
                && std::abs(src_sz.cx - vs.full_w_px) <= 4
                && std::abs(src_sz.cy - vs.full_h_px) <= 4) {
                RECT candidate{
                    vs.crop_left,
                    vs.crop_top,
                    src_sz.cx - vs.crop_right,
                    src_sz.cy - vs.crop_bottom
                };
                if ((candidate.right - candidate.left) > 16 && (candidate.bottom - candidate.top) > 16) {
                    src_rc = candidate;
                    use_src_rc = true;
                    eff_w = src_rc.right - src_rc.left;
                    eff_h = src_rc.bottom - src_rc.top;
                }
            }

            float scale = std::min(static_cast<float>(sw) / eff_w, static_cast<float>(sh) / eff_h);
            int dw = std::max(1, static_cast<int>(std::round(eff_w * scale)));
            int dh = std::max(1, static_cast<int>(std::round(eff_h * scale)));
            host_x = sx + (sw - dw) / 2;
            host_y = sy + (sh - dh) / 2;
            host_w = dw;
            host_h = dh;
        }

        DWM_THUMBNAIL_PROPERTIES props{};
        props.dwFlags = DWM_TNP_VISIBLE | DWM_TNP_RECTDESTINATION | DWM_TNP_OPACITY | DWM_TNP_SOURCECLIENTAREAONLY;
        props.fVisible = TRUE;
        props.opacity = 255;
        props.fSourceClientAreaOnly = FALSE;
        props.rcDestination = RECT{ 0, 0, host_w, host_h };
        if (use_src_rc) {
            props.dwFlags |= DWM_TNP_RECTSOURCE;
            props.rcSource = src_rc;
        }

        if (SUCCEEDED(DwmUpdateThumbnailProperties(hthumb, &props))) {
            SetWindowPos(thumb_hosts_[i], HWND_TOPMOST, host_x, host_y, host_w, host_h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            ++registered_count;
        } else {
            DwmUnregisterThumbnail(hthumb);
            thumb_handles_[i] = nullptr;
        }
    }
    if (registered_count != count) {
        clear_native_dwm_thumbnails();
        return false;
    }
    return true;
}

void WindowPreviewPopup::render() {
    if (!hwnd_ || !dcomp_ || !dcomp_->is_ready()) return;
    const int px_w = std::max(1, static_cast<int>(std::round(win_w_css_ * dpr_)));
    const int px_h = std::max(1, static_cast<int>(std::round(win_h_css_ * dpr_)));
    winrt::com_ptr<ID2D1DeviceContext> dc;
    if (!dcomp_canvas_.begin_draw(px_w, px_h, 14.0f, dpr_, pal_, dc)) return;
    auto* rt = dc.get();
    rt->Clear(rgba(0.0f, 0.0f, 0.0f, 0.0f));

    const bool is_light = pal_.is_custom_light;
    D2D1_COLOR_F card_bg = is_light ? rgba(0.0f, 0.0f, 0.0f, 0.05f) : rgba(1.0f, 1.0f, 1.0f, 0.06f);
    D2D1_COLOR_F card_hov = is_light ? rgba(0.0f, 0.0f, 0.0f, 0.10f) : rgba(1.0f, 1.0f, 1.0f, 0.12f);
    D2D1_COLOR_F slot_bg = is_light ? rgba(0.10f, 0.12f, 0.18f, 0.08f) : rgba(0.0f, 0.0f, 0.0f, 0.34f);
    D2D1_COLOR_F ink_col = is_light ? rgba(0.08f, 0.09f, 0.12f, 0.95f) : rgba(1.0f, 1.0f, 1.0f, 0.94f);
    D2D1_COLOR_F sub_col = is_light ? rgba(0.20f, 0.22f, 0.28f, 0.68f) : rgba(1.0f, 1.0f, 1.0f, 0.56f);

    winrt::com_ptr<ID2D1SolidColorBrush> card_br, hov_br, slot_br, ink_br, sub_br, close_hov_br;
    rt->CreateSolidColorBrush(card_bg, card_br.put());
    rt->CreateSolidColorBrush(card_hov, hov_br.put());
    rt->CreateSolidColorBrush(slot_bg, slot_br.put());
    rt->CreateSolidColorBrush(ink_col, ink_br.put());
    rt->CreateSolidColorBrush(sub_col, sub_br.put());
    rt->CreateSolidColorBrush(rgba(0.92f, 0.28f, 0.30f, 0.86f), close_hov_br.put());

    draw_popup_surface_matching_taskbar(rt, win_w_css_, win_h_css_, 14.0f, pal_);

    for (size_t i = 0; i < cards_.size() && i < app_.windows.size(); ++i) {
        const auto& c = cards_[i];
        const auto& w = app_.windows[i];
        const bool is_card_hov = (static_cast<int>(i) == hovered_card_);
        const bool is_close_hov = (static_cast<int>(i) == hovered_close_);

        D2D1_ROUNDED_RECT cr = D2D1::RoundedRect(D2D1::RectF(c.card_rect_css.x, c.card_rect_css.y, c.card_rect_css.x + c.card_rect_css.width, c.card_rect_css.y + c.card_rect_css.height), 10.0f, 10.0f);
        if (is_card_hov && hov_br) rt->FillRoundedRectangle(cr, hov_br.get());
        else if (card_br) rt->FillRoundedRectangle(cr, card_br.get());

        // Thumbnail slot backdrop (live DWM thumbnail composites directly over this rect when Rust preview host is active)
        if (slot_br) {
            D2D1_ROUNDED_RECT sr = D2D1::RoundedRect(D2D1::RectF(c.thumb_rect_css.x, c.thumb_rect_css.y, c.thumb_rect_css.x + c.thumb_rect_css.width, c.thumb_rect_css.y + c.thumb_rect_css.height), 6.0f, 6.0f);
            rt->FillRoundedRectangle(sr, slot_br.get());
        }

        // Window title
        if (title_fmt_ && ink_br) {
            std::wstring wt = utf8_to_wide(w.title.empty() ? app_.name : w.title);
            rt->DrawTextW(
                wt.c_str(),
                static_cast<UINT32>(wt.size()),
                title_fmt_.get(),
                D2D1::RectF(c.card_rect_css.x + 8.0f, c.card_rect_css.y + 4.0f, c.close_rect_css.x - 4.0f, c.card_rect_css.y + 24.0f),
                ink_br.get(),
                D2D1_DRAW_TEXT_OPTIONS_CLIP
            );
        }

        // Close button (X)
        if (is_close_hov && close_hov_br) {
            D2D1_ROUNDED_RECT xr = D2D1::RoundedRect(D2D1::RectF(c.close_rect_css.x, c.close_rect_css.y, c.close_rect_css.x + c.close_rect_css.width, c.close_rect_css.y + c.close_rect_css.height), 5.0f, 5.0f);
            rt->FillRoundedRectangle(xr, close_hov_br.get());
        }
        auto* xbr = is_close_hov ? ink_br.get() : sub_br.get();
        if (xbr) {
            winrt::com_ptr<ID2D1StrokeStyle> round_cap;
            winrt::com_ptr<ID2D1Factory> fac;
            rt->GetFactory(fac.put());
            if (fac) {
                D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
                    D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
                fac->CreateStrokeStyle(sp, nullptr, 0, round_cap.put());
            }
            float xcx = c.close_rect_css.x + c.close_rect_css.width * 0.5f;
            float xcy = c.close_rect_css.y + c.close_rect_css.height * 0.5f;
            rt->DrawLine(D2D1::Point2F(xcx - 3.4f, xcy - 3.4f), D2D1::Point2F(xcx + 3.4f, xcy + 3.4f), xbr, 1.5f, round_cap.get());
            rt->DrawLine(D2D1::Point2F(xcx + 3.4f, xcy - 3.4f), D2D1::Point2F(xcx - 3.4f, xcy + 3.4f), xbr, 1.5f, round_cap.get());
        }
    }

    if (app_.windows.size() > 4 && meta_fmt_ && sub_br) {
        std::wstring more = L"+" + std::to_wstring(app_.windows.size() - 4) + L" more windows";
        rt->DrawTextW(
            more.c_str(),
            static_cast<UINT32>(more.size()),
            meta_fmt_.get(),
            D2D1::RectF(8.0f, win_h_css_ - 26.0f, win_w_css_ - 8.0f, win_h_css_ - 6.0f),
            sub_br.get()
        );
    }

    dcomp_canvas_.end_draw_and_position(win_x_, win_y_, false);
}

LRESULT CALLBACK WindowPreviewPopup::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    WindowPreviewPopup* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<WindowPreviewPopup*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<WindowPreviewPopup*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->handle_message(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT WindowPreviewPopup::handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;

        case WM_MOUSEMOVE: {
            if (!tracking_mouse_) {
                TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd_, 0 };
                TrackMouseEvent(&tme);
                tracking_mouse_ = true;
            }
            if (!hovered_) {
                hovered_ = true;
                if (on_hover_change_) on_hover_change_(true);
            }
            float x = static_cast<float>(static_cast<short>(LOWORD(lp))) / dpr_;
            float y = static_cast<float>(static_cast<short>(HIWORD(lp))) / dpr_;
            int hit_card = -1;
            int hit_close = -1;
            for (size_t i = 0; i < cards_.size(); ++i) {
                if (hit_rect(cards_[i].close_rect_css, x, y)) {
                    hit_card = static_cast<int>(i);
                    hit_close = static_cast<int>(i);
                    break;
                }
                if (hit_rect(cards_[i].card_rect_css, x, y)) {
                    hit_card = static_cast<int>(i);
                    break;
                }
            }
            if (hit_card != hovered_card_ || hit_close != hovered_close_) {
                hovered_card_ = hit_card;
                hovered_close_ = hit_close;
                render();
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            tracking_mouse_ = false;
            hovered_ = false;
            if (hovered_card_ != -1 || hovered_close_ != -1) {
                hovered_card_ = -1;
                hovered_close_ = -1;
                render();
            }
            if (on_hover_change_) on_hover_change_(false);
            return 0;

        case WM_TIMER:
            if (wp == kDismissPollTimer && visible_) {
                if ((GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0) {
                    hide();
                    if (on_hover_change_) on_hover_change_(false);
                    return 0;
                }
                POINT pt{};
                GetCursorPos(&pt);
                RECT pop_rc{};
                GetWindowRect(hwnd_, &pop_rc);
                RECT pop_pad = pop_rc;
                InflateRect(&pop_pad, 14, 14);
                bool in_popup = (PtInRect(&pop_pad, pt) != FALSE);
                bool in_dock = false;
                if (dock_hwnd_ && IsWindow(dock_hwnd_)) {
                    RECT dock_rc{};
                    if (GetWindowRect(dock_hwnd_, &dock_rc)) {
                        InflateRect(&dock_rc, 8, 12);
                        in_dock = (PtInRect(&dock_rc, pt) != FALSE);
                    }
                }

                const bool down = ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0)
                    || ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0);
                if (down && !mouse_was_down_ && !in_popup && !in_dock) {
                    hide();
                    if (on_hover_change_) on_hover_change_(false);
                    return 0;
                }
                mouse_was_down_ = down;

                if (!in_popup && !in_dock) {
                    hovered_ = false;
                    ULONGLONG now = GetTickCount64();
                    if (outside_since_ms_ == 0) {
                        outside_since_ms_ = now;
                    } else if (now - outside_since_ms_ >= 280) {
                        hide();
                        if (on_hover_change_) on_hover_change_(false);
                        return 0;
                    }
                } else {
                    outside_since_ms_ = 0;
                }
                return 0;
            }
            break;

        case WM_LBUTTONUP: {
            float x = static_cast<float>(static_cast<short>(LOWORD(lp))) / dpr_;
            float y = static_cast<float>(static_cast<short>(HIWORD(lp))) / dpr_;
            for (size_t i = 0; i < cards_.size(); ++i) {
                if (hit_rect(cards_[i].close_rect_css, x, y)) {
                    int64_t target = cards_[i].hwnd;
                    hide();
                    if (on_close_) on_close_(target);
                    return 0;
                }
                if (hit_rect(cards_[i].card_rect_css, x, y)) {
                    int64_t target = cards_[i].hwnd;
                    hide();
                    if (on_activate_) on_activate_(target);
                    return 0;
                }
            }
            hide();
            if (on_hover_change_) on_hover_change_(false);
            return 0;
        }

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace gili
