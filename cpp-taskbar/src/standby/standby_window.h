#pragma once

#include "notch/notch_lyrics_fetcher.h"
#include "notch/notch_media_artwork.h"
#include "notch/notch_media_types.h"
#include "notch/notch_smtc_monitor.h"
#include "render/dcomp_host.h"
#include "standby/standby_ipc.h"
#include "standby/standby_media_view.h"
#include "standby/standby_render_common.h"
#include "standby/standby_types.h"
#include "standby/standby_wheel_gesture.h"

#include <Windows.h>
#include <d2d1_3.h>
#include <winrt/Windows.UI.Composition.Desktop.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/base.h>

#include <atomic>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace gili {

class StandbyWindow {
public:
    using ActionCallback = std::function<void(const StandbyActionEvent&)>;
    using ClosedCallback = std::function<void(const std::string&)>;

    StandbyWindow() = default;
    ~StandbyWindow();

    bool create_or_update(
        HINSTANCE hinst,
        DCompSharedDevice& shared,
        const StandbyOpenRequest& req,
        bool use_external_media_feed,
        bool demo_mode = false
    );
    void request_close(bool smooth, const std::string& reason = "host_close");
    void destroy();

    void apply_config(const StandbyConfig& cfg, const StandbyLaunchContext* ctx = nullptr);
    void apply_data(const JsonValue& data_obj);
    void apply_deep_eco(bool active, bool dim_enabled);
    void apply_external_media(const NotchMediaState& media);
    void apply_telemetry(const SystemTrayTelemetry& tel);

    void set_action_callback(ActionCallback cb) { action_cb_ = std::move(cb); }
    void set_closed_callback(ClosedCallback cb) { closed_cb_ = std::move(cb); }

    bool is_open() const { return hwnd_ != nullptr; }
    HWND hwnd() const { return hwnd_; }

    void populate_demo_data(bool force_night = false);
    bool save_snapshot_png(const std::wstring& path);

private:
    static constexpr wchar_t kClassName[] = L"GiliStandbyWindowClass";
    static constexpr UINT_PTR kTickTimerId = 610;
    static constexpr UINT_PTR kHudHideTimerId = 611;
    static constexpr UINT_PTR kBurnInTimerId = 612;
    static constexpr UINT kMsgStandbySmtc = WM_APP + 61;
    static constexpr UINT kMsgStandbyLyrics = WM_APP + 62;
    static constexpr UINT kMsgStandbyVsyncTick = WM_APP + 63;

    HINSTANCE hinst_ = nullptr;
    DCompSharedDevice* shared_ = nullptr;
    HWND hwnd_ = nullptr;
    bool demo_mode_ = false;
    bool use_external_media_ = false;
    float dpr_ = 1.0f;
    float width_dip_ = 1920.0f;
    float height_dip_ = 1080.0f;
    int32_t px_w_ = 1920;
    int32_t px_h_ = 1080;

    StandbyMonitorRect mon_{};
    StandbyConfig cfg_{};
    StandbyLaunchContext ctx_{};
    StandbyDataState data_{};
    NotchMediaState media_{};
    NotchMediaArtworkCache artwork_;
    NotchSmtcMonitor own_smtc_;
    NotchLyricsFetcher own_lyrics_;
    bool own_media_started_ = false;

    int night_override_ = -1; // -1 auto/config, 0 force day, 1 force night
    bool deep_eco_ = false;
    int burn_in_step_ = 0;
    float burn_in_dx_ = 0.0f;
    float burn_in_dy_ = 0.0f;

    // Smooth enter/exit/HUD/widget transitions
    bool closing_ = false;
    std::string close_reason_ = "closed";
    float stage_alpha_ = 0.0f;
    float target_stage_alpha_ = 1.0f;
    float hud_alpha_ = 1.0f;
    bool hud_visible_ = true;
    float left_slide_y_ = 0.0f;
    float right_slide_y_ = 0.0f;
    float anim_phase_ = 0.0f;
    float pomo_accum_sec_ = 0.0f;
    StandbyLyricsMotion lyrics_motion_{};
    SpringValue widget_lyrics_spring_{};
    bool widget_lyrics_init_ = false;
    bool lyrics_anim_active_ = false;
    uint64_t opened_ms_ = 0;
    uint64_t user_scroll_until_ms_ = 0;
    LARGE_INTEGER last_tick_qpc_{};
    LARGE_INTEGER qpc_freq_{};
    bool has_last_tick_qpc_ = false;
    struct VsyncShared {
        HANDLE wake_event = nullptr;
        HANDLE done_event = nullptr;
        HWND target_hwnd = nullptr;
        std::atomic<bool> active{ false };
        std::atomic<bool> stop{ false };
        std::atomic<bool> posted{ false };
        ~VsyncShared() {
            if (wake_event) { CloseHandle(wake_event); wake_event = nullptr; }
            if (done_event) { CloseHandle(done_event); done_event = nullptr; }
        }
    };
    std::thread vsync_thread_;
    std::shared_ptr<VsyncShared> vsync_shared_;
    bool has_wake_anchor_ = false;
    POINT wake_anchor_{};
    bool has_last_mouse_pt_ = false;
    POINT last_mouse_pt_{};
    float hover_x_ = -1.0f;
    float hover_y_ = -1.0f;
    int last_hover_kind_ = -1;
    int last_hover_index_ = -1;
    std::string last_hover_id_;
    uint32_t seen_device_gen_ = 0;
    UINT current_timer_ms_ = 0;

    StandbyWheelGesture left_wheel_;
    StandbyWheelGesture right_wheel_;
    std::vector<StandbyHitZone> hits_;

    winrt::Windows::UI::Composition::Desktop::DesktopWindowTarget target_{ nullptr };
    winrt::Windows::UI::Composition::ContainerVisual root_visual_{ nullptr };
    winrt::Windows::UI::Composition::SpriteVisual content_visual_{ nullptr };
    winrt::Windows::UI::Composition::CompositionDrawingSurface drawing_surface_{ nullptr };
    winrt::Windows::UI::Composition::CompositionSurfaceBrush surface_brush_{ nullptr };
    winrt::com_ptr<ID2D1DeviceContext> offscreen_dc_;
    winrt::com_ptr<ID2D1Bitmap1> offscreen_bmp_;

    ActionCallback action_cb_;
    ClosedCallback closed_cb_;

    bool attach_dcomp();
    void detach_dcomp();
    bool ensure_surfaces();
    void ensure_vsync_thread();
    void shutdown_vsync_thread();
    void sync_timer_cadence();
    void bump_hud();
    void emit_action(const StandbyActionEvent& ev);
    void persist_config_change();
    void step_tick();
    void render_to_dc(ID2D1DeviceContext* dc, float stage_a, POINT atlas_offset = POINT{ 0, 0 });
    void render_frame();
    void handle_click(float x_dip, float y_dip);
    void handle_wheel(float x_dip, float y_dip, int delta);
    void handle_key_down(WPARAM vk);
    void cycle_screen(int delta);
    void cycle_left_widget(int delta);
    void cycle_right_widget(int delta);
    void cycle_clock_style();

    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
};

} // namespace gili
