#pragma once

#include "core/dock_items.h"
#include "core/glass_math.h"
#include "core/types.h"
#include "ipc/protocol.h"
#include "render/dcomp_host.h"

#include <Windows.h>
#include <d2d1_3.h>
#include <dwmapi.h>
#include <dwrite.h>
#include <winrt/Windows.UI.Composition.Desktop.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/base.h>

#include <functional>
#include <string>
#include <vector>

namespace gili {

struct LayeredD2DCanvas {
    HDC mem_dc = nullptr;
    HBITMAP dib = nullptr;
    HGDIOBJ old_bmp = nullptr;
    void* bits = nullptr;
    int px_w = 0;
    int px_h = 0;
    winrt::com_ptr<ID2D1DCRenderTarget> dc_rt;

    bool ensure(ID2D1Factory* factory, int w, int h);
    void release();
    bool present(HWND hwnd, int screen_x, int screen_y);
};

// Shared 144Hz zero-capture WinRT DirectComposition Liquid Glass + Solid surface for overlay popups
struct DCompPopupCanvas {
    DCompSharedDevice* dcomp = nullptr;
    HWND hwnd = nullptr;
    winrt::Windows::UI::Composition::Desktop::DesktopWindowTarget target{ nullptr };
    winrt::Windows::UI::Composition::ContainerVisual root_visual{ nullptr };
    winrt::Windows::UI::Composition::SpriteVisual backdrop_visual{ nullptr };
    winrt::Windows::UI::Composition::SpriteVisual content_visual{ nullptr };
    winrt::Windows::UI::Composition::CompositionDrawingSurface drawing_surface{ nullptr };
    winrt::Windows::UI::Composition::CompositionEffectBrush blur_brush{ nullptr };
    float cached_sigma = -1.0f;
    uint32_t seen_device_gen = 0;
    int px_w = 0;
    int px_h = 0;

    bool attach(DCompSharedDevice& shared, HWND target_hwnd);
    void release();
    bool begin_draw(
        int w,
        int h,
        float corner_rad_css,
        float dpr,
        const GlassSurfacePalette& pal,
        winrt::com_ptr<ID2D1DeviceContext>& out_dc
    );
    void end_draw_and_position(int screen_x, int screen_y, bool show_noactivate);
};

class DockTooltipWindow {
public:
    DockTooltipWindow() = default;
    ~DockTooltipWindow();

    bool create(HINSTANCE hinst, DCompSharedDevice& dcomp);
    void destroy();

    void show(
        const std::string& title,
        bool is_active,
        const RectF& anchor_screen_css,
        const MonitorDescriptor& mon,
        const NavbarConfig& cfg,
        const GlassSurfacePalette& pal
    );
    void hide();
    bool is_visible() const { return visible_; }

private:
    HINSTANCE hinst_ = nullptr;
    HWND hwnd_ = nullptr;
    DCompSharedDevice* dcomp_ = nullptr;
    DCompPopupCanvas dcomp_canvas_;
    winrt::com_ptr<IDWriteTextFormat> title_fmt_;
    winrt::com_ptr<IDWriteTextFormat> badge_fmt_;
    bool visible_ = false;
    std::string last_title_;
    bool last_active_ = false;
};

struct ContextMenuAction {
    std::string id; // "new_instance", "pin", "unpin", "close_all", "close_hwnd"
    std::string label;
    bool destructive = false;
    int64_t hwnd = 0;
};

class AppContextMenuWindow {
public:
    using SelectCallback = std::function<void(const DockAppItem& app, const ContextMenuAction& action)>;
    using DismissCallback = std::function<void()>;

    AppContextMenuWindow() = default;
    ~AppContextMenuWindow();

    bool create(
        HINSTANCE hinst,
        DCompSharedDevice& dcomp,
        SelectCallback on_select,
        DismissCallback on_dismiss
    );
    void destroy();

    void show(
        const DockAppItem& app,
        const RectF& anchor_screen_css,
        const MonitorDescriptor& mon,
        const NavbarConfig& cfg,
        const GlassSurfacePalette& pal
    );
    void hide();
    bool is_visible() const { return visible_; }
    HWND hwnd() const { return hwnd_; }

private:
    static constexpr UINT_PTR kDismissPollTimer = 50;

    HINSTANCE hinst_ = nullptr;
    HWND hwnd_ = nullptr;
    DCompSharedDevice* dcomp_ = nullptr;
    SelectCallback on_select_;
    DismissCallback on_dismiss_;
    DCompPopupCanvas dcomp_canvas_;
    winrt::com_ptr<IDWriteTextFormat> header_fmt_;
    winrt::com_ptr<IDWriteTextFormat> item_fmt_;

    bool visible_ = false;
    bool mouse_was_down_ = false;
    std::string last_dismissed_app_id_;
    ULONGLONG last_dismissed_tick_ = 0;
    POINT last_dismissed_pt_{};
    DockAppItem app_{};
    std::vector<ContextMenuAction> actions_;
    std::vector<RectF> item_rects_css_;
    int hovered_index_ = -1;
    float dpr_ = 1.0f;
    int win_x_ = 0;
    int win_y_ = 0;
    float win_w_css_ = 200.0f;
    float win_h_css_ = 120.0f;
    GlassSurfacePalette pal_{};
    NavbarConfig cfg_{};

    void render();
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
};

class WindowPreviewPopup {
public:
    using ActivateCallback = std::function<void(int64_t hwnd)>;
    using CloseCallback = std::function<void(int64_t hwnd)>;
    using HoverChangeCallback = std::function<void(bool hovered)>;
    using SlotsSyncCallback = std::function<void(const std::vector<PreviewSlotSpec>& slots)>;

    WindowPreviewPopup() = default;
    ~WindowPreviewPopup();

    bool create(
        HINSTANCE hinst,
        DCompSharedDevice& dcomp,
        ActivateCallback on_activate,
        CloseCallback on_close,
        HoverChangeCallback on_hover_change,
        SlotsSyncCallback on_slots_sync
    );
    void destroy();

    void show(
        const DockAppItem& app,
        const RectF& anchor_screen_css,
        const MonitorDescriptor& mon,
        const NavbarConfig& cfg,
        const GlassSurfacePalette& pal
    );
    void hide();
    bool is_visible() const { return visible_; }
    bool is_hovered() const { return hovered_; }
    void set_dock_hwnd(HWND dock_hwnd) { dock_hwnd_ = dock_hwnd; }
    const std::string& current_app_id() const { return app_.id; }

private:
    static constexpr UINT_PTR kDismissPollTimer = 51;

    struct CardHit {
        int64_t hwnd = 0;
        RectF card_rect_css{};
        RectF close_rect_css{};
        RectF thumb_rect_css{};
    };

    HINSTANCE hinst_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND dock_hwnd_ = nullptr;
    HWND thumb_hosts_[4]{ nullptr, nullptr, nullptr, nullptr };
    HTHUMBNAIL thumb_handles_[4]{ nullptr, nullptr, nullptr, nullptr };
    DCompSharedDevice* dcomp_ = nullptr;
    ActivateCallback on_activate_;
    CloseCallback on_close_;
    HoverChangeCallback on_hover_change_;
    SlotsSyncCallback on_slots_sync_;
    DCompPopupCanvas dcomp_canvas_;
    winrt::com_ptr<IDWriteTextFormat> title_fmt_;
    winrt::com_ptr<IDWriteTextFormat> meta_fmt_;

    bool visible_ = false;
    bool hovered_ = false;
    bool tracking_mouse_ = false;
    bool mouse_was_down_ = false;
    bool used_rust_fallback_ = false;
    ULONGLONG outside_since_ms_ = 0;
    DockAppItem app_{};
    std::vector<CardHit> cards_;
    int hovered_card_ = -1;
    int hovered_close_ = -1;
    float dpr_ = 1.0f;
    int win_x_ = 0;
    int win_y_ = 0;
    float win_w_css_ = 220.0f;
    float win_h_css_ = 140.0f;
    GlassSurfacePalette pal_{};
    NavbarConfig cfg_{};

    void render();
    bool sync_native_dwm_thumbnails();
    void clear_native_dwm_thumbnails();
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
};

} // namespace gili
