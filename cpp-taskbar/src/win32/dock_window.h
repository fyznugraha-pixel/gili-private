#pragma once

#include "anim/easing.h"
#include "core/dock_items.h"
#include "core/dock_modules.h"
#include "core/types.h"
#include "ipc/protocol.h"
#include "layout/dock_layout.h"
#include "layout/dock_morph.h"
#include "render/backdrop_capture.h"
#include "render/dcomp_host.h"
#include "render/window_backdrop_compositor.h"
#include "widgets/core_widgets.h"
#include "widgets/overlay_popups.h"
#include "win32/capture_detector.h"

#include <Windows.h>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace gili {

struct DockCallbacks {
    std::function<void(const std::string& target, const RectF& trigger_rect)> on_flyout_trigger;
    std::function<void(const std::string& action, const DockAppItem& app, int64_t hwnd, const RectF& anchor_rect)> on_app_action;
    std::function<void(const std::vector<std::string>& ordered_ids)> on_reorder_apps;
    std::function<void(const std::string& module_id, const std::string& action, const RectF& trigger_rect)> on_module_action;
    std::function<void(const std::vector<ModuleSlotConfig>& modules)> on_reorder_modules;
    std::function<void(const std::vector<PreviewSlotSpec>& slots)> on_preview_sync;
    std::function<void()> on_preview_clear;
    std::function<void(float dock_w_css, float dock_h_css)> on_bounds_changed;
};

class DockWindow {
public:
    DockWindow(
        DCompSharedDevice& shared_device,
        MonitorDescriptor monitor,
        std::string label,
        DockCallbacks callbacks
    );
    ~DockWindow();

    bool create(HINSTANCE hinst);
    void destroy();

    void apply_config(const NavbarConfig& cfg);
    void apply_apps(std::vector<DockAppItem> apps);
    void apply_telemetry(const SystemTrayTelemetry& telemetry);
    void apply_modules(const std::vector<ModuleSnapshot>& modules);
    void apply_audio_spectrum(const AudioSpectrumState& spectrum);
    void apply_runtime_state(const DockWindowRuntimeState& state);
    void update_monitor(const MonitorDescriptor& monitor);

    const MonitorDescriptor& monitor() const { return monitor_; }
    const std::string& label() const { return label_; }
    float dock_width_css() const { return body_w_css_; }
    float dock_height_css() const { return body_h_css_; }
    HWND hwnd() const { return hwnd_; }
    bool is_gaussian_blur_active() const { return surface_.is_gaussian_blur_active(); }
    bool is_host_backdrop_active() const { return surface_.is_host_backdrop_active(); }
    bool is_edge_refract_active() const { return surface_.is_edge_refract_active(); }
    bool is_optical_shader_active() const { return surface_.is_optical_shader_active(); }
    int optical_stage() const { return surface_.optical_stage(); }
    bool is_dxgi_capture_ready() const { return capture_.is_ready() && capture_.has_valid_frame(); }
    int32_t dxgi_last_hr() const { return capture_.last_hr(); }
    int32_t last_refract_hr() const { return surface_.last_refract_hr(); }
    GlassSurfacePalette effective_palette() const;
    bool find_flyout_trigger_rect(const std::string& target, RectF& out_screen_rect) const;
    void refresh_visibility_now();

private:
    static constexpr UINT_PTR kAnimTimerId = 1;
    static constexpr UINT_PTR kClockTimerId = 2;
    static constexpr UINT_PTR kBackdropRefreshTimerId = 3;
    static constexpr UINT_PTR kOpticalCaptureTimerId = 4;
    static constexpr UINT_PTR kTooltipTimerId = 5;
    static constexpr UINT_PTR kPreviewOpenTimerId = 6;
    static constexpr UINT_PTR kPreviewCloseTimerId = 7;
    static constexpr UINT_PTR kCaptureDetectTimerId = 8;
    static constexpr UINT_PTR kAutoHidePollTimerId = 9;
    static constexpr UINT kWmAppBarReapply = WM_APP + 78;

    DCompSharedDevice& shared_;
    MonitorDescriptor monitor_;
    std::string label_;
    DockCallbacks callbacks_;

    HINSTANCE hinst_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND appbar_hwnd_ = nullptr;
    bool appbar_registered_ = false;
    UINT appbar_edge_ = 0xFFFFFFFFu;
    RECT appbar_rect_{};
    BackdropCapture capture_;
    WindowBackdropCompositor win_compositor_;
    CaptureDetector capture_detector_;
    DCompWindowSurface surface_;
    DockTooltipWindow tooltip_;
    AppContextMenuWindow context_menu_;
    WindowPreviewPopup preview_popup_;

    NavbarConfig cfg_{};
    DockWindowRuntimeState runtime_state_{};
    DockWindowRuntimeState ipc_runtime_state_{};
    std::vector<DockAppItem> apps_;
    SystemTrayTelemetry telemetry_{};
    std::unordered_map<std::string, ModuleSnapshot> module_snapshots_;
    DockLayoutResult target_layout_{};
    DockLayoutResult layout_{};
    DockLayoutMorph layout_morph_{};
    float stable_canvas_w_css_ = 0.0f;
    float stable_canvas_h_css_ = 0.0f;
    float morph_inset_x_css_ = 0.0f;
    float morph_inset_y_css_ = 0.0f;
    bool has_initial_layout_ = false;
    DockPosition last_morph_pos_ = DockPosition::Bottom;
    DockShape last_morph_shape_ = DockShape::Floating;
    DockInteractionRenderState interaction_{};

    int win_screen_x_ = 0;
    int win_screen_y_ = 0;
    int win_w_px_ = 0;
    int win_h_px_ = 0;
    int surface_base_ox_px_ = 0;
    int surface_base_oy_px_ = 0;
    float body_w_css_ = 560.0f;
    float body_h_css_ = 48.0f;
    float surface_w_css_ = 560.0f;
    float surface_h_css_ = 48.0f;
    DockSurfaceMetrics last_metrics_{};
    int last_clock_minute_ = -1;
    int last_clock_second_ = -1;
    ULONGLONG last_backdrop_change_ms_ = 0;
    ULONGLONG last_luma_sample_ms_ = 0;
    ULONGLONG screenshot_freeze_until_ms_ = 0;
    ULONGLONG live_record_grace_until_ms_ = 0;
    ULONGLONG exclude_ready_at_ms_ = 0;
    UINT current_capture_interval_ms_ = 0;
    int capture_first_frame_retries_ = 0;
    bool capture_excluded_ = false;
    bool manual_capture_safe_ = false;
    bool capture_safe_active_ = false;
    bool mag_anim_active_ = false;
    bool headroom_region_expanded_ = false;
    bool sliding_region_unclipped_ = false;
    bool hidden_clickthrough_ = false;
    bool has_sampled_luma_ = false;
    bool adaptive_light_backdrop_ = false;

    // 0.0 = fully visible, 1.0 = fully slid off-screen
    TimedTransition slide_anim_;
    // 1.0 = visible, 0.0 = hidden in fullscreen
    TimedTransition fullscreen_opacity_anim_;
    // 0.0 = dark glass modules, 1.0 = light glass modules (smooth adaptive blend)
    TimedTransition light_blend_anim_;
    SpringValue pill_x_;
    SpringValue pill_y_;
    SpringValue pill_w_;
    SpringValue pill_h_;
    bool pill_spring_active_ = false;

    // Drag-to-reorder state for all apps (pinned + running) and all dock modules
    int drag_candidate_app_ = -1;
    int drag_candidate_mod_ = -1;
    float drag_start_x_ = 0.0f;
    float drag_start_y_ = 0.0f;
    float drag_grab_offset_x_ = 0.0f;
    float drag_grab_offset_y_ = 0.0f;
    bool is_dragging_app_ = false;
    bool is_dragging_mod_ = false;
    bool did_reorder_apps_ = false;
    bool did_reorder_mods_ = false;
    ULONGLONG last_swap_ms_ = 0;
    std::vector<std::string> custom_app_order_;

    // Pending hover timers
    int pending_tooltip_item_ = -1;
    int pending_preview_app_ = -1;
    bool preview_synced_with_rust_ = false;

    ULONGLONG last_tick_ms_ = 0;
    bool anim_timer_running_ = false;
    bool hovered_ = false;
    bool tracking_mouse_ = false;
    bool has_app_hover_cursor_ = false;
    float app_hover_cursor_main_ = 0.0f;

    void recompute_layout();
    void update_stable_canvas_and_inset(float cur_w, float cur_h, float req_w, float req_h, bool force_reset);
    void recompute_geometry_and_render(bool defer_appbar_sync = false);
    void update_appbar_reservation();
    void remove_appbar_reservation();
    void update_window_hit_region(bool force = false);
    void redraw_content();
    bool update_adaptive_luma(bool force);
    bool apply_luma_value(float luma);
    float effective_light_blend(bool optical_active) const;
    void enter_capture_safe_immediately(CaptureTriggerKind kind);
    void tick_capture_safe_compositor(bool force_redraw);
    void tick_optical_capture(bool force_redraw);
    void set_capture_timer_interval(UINT interval_ms);
    void update_visibility_targets();
    void poll_auto_hide_state();
    void start_anim_timer();
    void stop_anim_timer();
    void step_animations();
    void current_slide_offset_px(float& out_ox, float& out_oy) const;
    void apply_current_transform();
    bool should_auto_hide_now() const;
    bool probe_monitor_fullscreen() const;
    int hit_test_current_items(float bx, float by) const;

    RectF item_screen_rect_css(const RectF& body_rel_rect) const;
    void update_hover_state(float body_x, float body_y);
    void clear_hover_state();
    void hide_preview_and_notify();
    void trigger_item_click(const DockHitItem& item, bool shift_down, float click_bx, float click_by);

    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK appbar_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
};

} // namespace gili
