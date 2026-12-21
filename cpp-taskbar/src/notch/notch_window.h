#pragma once

#include "anim/easing.h"
#include "ipc/protocol.h"
#include "notch/notch_ai_chat_panel.h"
#include "notch/notch_backdrop_luma.h"
#include "notch/notch_clipboard_panel.h"
#include "notch/notch_control_panel.h"
#include "notch/notch_drop_target.h"
#include "notch/notch_dropshelf_panel.h"
#include "notch/notch_idle_overlays.h"
#include "notch/notch_liquid_glass.h"
#include "notch/notch_lyrics_fetcher.h"
#include "notch/notch_media_artwork.h"
#include "notch/notch_greeting_video.h"
#include "notch/notch_media_types.h"
#include "notch/notch_smtc_monitor.h"
#include "notch/notch_notes_panel.h"
#include "notch/notch_notif_panel.h"
#include "notch/notch_panel_frame.h"
#include "notch/notch_pomodoro_panel.h"
#include "notch/notch_prayer_types.h"
#include "notch/notch_settings_types.h"
#include "notch/notch_sysmon_panel.h"
#include "notch/notch_todo_panel.h"
#include "notch/notch_types.h"
#include "notch/notch_volume_mixer_panel.h"
#include "notch/notch_water_types.h"
#include "render/dcomp_host.h"
#include "win32/monitor_manager.h"

#include <Windows.h>
#include <atomic>
#include <functional>
#include <thread>
#include <winrt/Windows.UI.Composition.Desktop.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/base.h>

namespace gili {

// Native DirectComposition + Direct2D Dynamic Island / Notch window sharing DCompSharedDevice with Taskbar.
class NotchWindow {
public:
    NotchWindow() = default;
    ~NotchWindow();

    NotchWindow(const NotchWindow&) = delete;
    NotchWindow& operator=(const NotchWindow&) = delete;

    bool create(
        HINSTANCE hinst,
        DCompSharedDevice& shared,
        const MonitorDescriptor& mon,
        const NotchConfig& cfg,
        bool demo_mode = false,
        bool is_secondary = false
    );
    void destroy();

    void apply_config(const NotchConfig& cfg);
    void apply_idle_state(const NotchIdleState& state);
    void trigger_hud(NotchHudKind kind, int level, bool muted, const std::string& label, uint32_t duration_ms = 2200);
    void set_expanded(bool expanded);
    void set_active_tab(int tab_idx);
    int neighbor_tab(int step) const;
    void apply_default_open_tab();
    void refresh_tab_layout();
    void set_active_tab_flags_only();
    void set_control_preview_overlay(const std::string& kind);
    void start_live_media();
    bool is_expanded() const { return expanded_; }
    bool save_snapshot_png(const std::wstring& path);
    HWND hwnd() const { return hwnd_; }

    using ActionCallback = std::function<void(const NotchActionEvent&)>;
    using MediaUpdateCallback = std::function<void(const NotchMediaState&)>;
    using MediaControlCallback = std::function<void(SmtcControlKind, double)>;
    using LyricsRequestCallback = std::function<void(const std::string&, bool)>;
    using QueueReplayCallback = std::function<void(int)>;
    void set_action_callback(ActionCallback cb) { action_cb_ = std::move(cb); }
    void set_media_update_callback(MediaUpdateCallback cb) { media_update_cb_ = std::move(cb); }
    void set_media_control_callback(MediaControlCallback cb) { media_control_cb_ = std::move(cb); }
    void set_lyrics_request_callback(LyricsRequestCallback cb) { lyrics_request_cb_ = std::move(cb); }
    void set_queue_replay_callback(QueueReplayCallback cb) { queue_replay_cb_ = std::move(cb); }
    void apply_external_media(const NotchMediaState& media);
    void send_media_control(SmtcControlKind kind, double seek_sec = 0.0);
    void request_lyrics_refresh(const std::string& provider, bool force_refresh);
    void replay_queue_index(int display_idx) { start_queue_replay(display_idx); }
    const NotchMediaState& media_state() const { return media_; }
    const MonitorDescriptor& monitor() const { return mon_; }
    NotchPosition position() const { return cfg_.position; }
    const std::string& target_monitor_id() const { return cfg_.target_monitor_id; }
    void set_dock_edge_inset_px(int px);
    void update_monitor(const MonitorDescriptor& mon);
    void apply_notch_config_json(const JsonValue& payload);
    void apply_notch_data_json(const JsonValue& payload);
    void apply_notch_toast_json(const JsonValue& payload);
    void apply_notch_cmd_json(const JsonValue& payload);
    void apply_audio_spectrum(const AudioSpectrumState& spec);
    void apply_telemetry(const SystemTrayTelemetry& tel);
    void ignore_next_clipboard_event() { clip_.ignore_next_clip_event = true; }

private:
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_message(UINT msg, WPARAM wp, LPARAM lp);

    bool attach_dcomp();
    void detach_dcomp();
    void update_window_placement();
    void update_spring_targets(bool snap_immediately);
    void ensure_vsync_thread();
    void shutdown_vsync_thread();
    void start_anim_timer();
    void stop_anim_timer();
    void tick_animation();
    void tick_media_playback();
    void handle_smtc_update();
    void handle_lyrics_update();
    void start_queue_replay(int display_idx);
    void tick_queue_replay();
    void stop_queue_replay();
    bool refresh_clock_if_needed();
    void poll_auto_compact_state();
    bool is_auto_compact_active() const;
    NotchIdleMode resolve_idle_mode() const;
    bool is_interactive_toast_mode(NotchIdleMode mode) const;
    void ensure_media_timer_state();
    void check_idle_toast_expiry();
    void show_idle_notif(
        NotchIdleNotifKind kind,
        const std::string& app,
        const std::string& title,
        const std::string& body,
        bool compact_pill,
        uint32_t duration_ms = 4200,
        bool is_night = false,
        const std::string& notif_id = "",
        const std::string& aumid = "",
        uint32_t windows_id = 0
    );
    void show_water_toast(NotchWaterToastKind kind, int logged_ml = 250, uint32_t duration_ms = 8000);
    void show_prayer_toast(bool is_prayer_time, int prayer_idx, int mins_left = 5, uint32_t duration_ms = 12000);
    bool is_quick_capture_active() const { return quick_capture_.kind != NotchQuickCaptureKind::None; }
    void open_quick_capture(NotchQuickCaptureKind kind, const std::string& shortcut_label = "");
    void close_quick_capture();
    void commit_quick_capture();
    void undo_quick_capture();
    void set_quick_capture_activatable(bool activatable);
    bool is_geometry_animating() const;
    RECT compute_hit_rect_px(float body_x, float body_y, float body_w, float body_h, float re, float extra_pad_dip) const;
    void apply_hit_region_rect(const RECT& next_rc);
    void ensure_hit_region_covers_px(const RECT& needed_rc);
    void update_hit_region(float body_x, float body_y, float body_w, float body_h, float re);
    void set_hit_region_for_state(bool expanded_box);
    bool is_cursor_at_compact_edge(float cx_dip, float cy_dip) const;
    void request_render();
    void ensure_render_surfaces(int px_w, int px_h);
    float expanded_content_scale() const;
    D2D1_POINT_2F expanded_scale_pivot(const D2D1_RECT_F& body_rect) const;
    D2D1_RECT_F unscaled_expanded_body_rect(const D2D1_RECT_F& body_rect) const;
    void map_expanded_hit_point(float& x_dip, float& y_dip) const;
    void compute_active_expanded_dimensions(float& tw, float& th, float& trb, float& tre) const;
    void draw_active_panel_body(ID2D1DeviceContext* dc, const D2D1_RECT_F& cr, float panel_a);
    void draw_expanded_panel_contents(ID2D1DeviceContext* dc, const D2D1_RECT_F& body_rect, float nav_extra_h, float panel_a, bool apply_slide);
    void capture_tab_transition_snapshot(float dir);
    D2D1_RECT_F compute_stable_expanded_rect(float nav_extra_h) const;
    bool is_morphing_expand() const;
    void render_frame();
    void set_optical_capture_timer(UINT interval_ms);
    void tick_optical_backdrop();
    D2D1_RECT_F media_content_rect() const;
    D2D1_RECT_F ai_chat_expanded_content_rect() const;
    bool is_tab_swipe_disabled() const;
    bool is_auto_close_blocked() const;
    void schedule_auto_collapse();
    void cancel_auto_collapse();
    void sync_frame_visibility();
    void handle_demo_button(int idx);
    void refresh_os_light_theme();
    bool resolve_is_light() const;
    void sync_canvas_bounds();
    void clear_shelf_transfer_state();
    void reset_pointer_drag_state();
    void on_file_drag_enter();
    void on_file_drag_leave();
    void on_file_drop(std::vector<std::string> paths);
    void begin_shelf_file_drag_out(bool selected_group, int file_id);
    void ensure_topmost_if_needed();
    bool has_focused_text_input() const;
    void focus_notch_text_input();
    void release_notch_text_input_if_unfocused();
    std::string read_os_clipboard_utf8() const;
    void set_ai_chat_tall_expanded(bool tall);
    void send_ai_chat_prompt();
    void emit_action(
        const std::string& action,
        const std::string& id = "",
        const std::string& extra = "",
        double value = 0.0,
        bool flag = false,
        uint32_t pid = 0,
        JsonValue payload = {}
    );
    void sync_config_to_host();
    void sync_store_section_to_host(const std::string& section);
    void dispatch_smtc_control(SmtcControlKind kind, double seek_sec = 0.0);

    ActionCallback action_cb_;
    MediaControlCallback media_control_cb_;
    LyricsRequestCallback lyrics_request_cb_;
    QueueReplayCallback queue_replay_cb_;
    bool is_secondary_instance_ = false;
    bool suppress_host_sync_ = false;
    bool has_received_initial_config_ = false;
    bool pending_initial_reveal_ = false;
    bool cached_os_light_theme_ = false;
    NotchBackdropLuma backdrop_luma_;
    int backdrop_luma_tick_ = 0;
    void refresh_backdrop_luma();
    int dock_edge_inset_px_ = 0;

    HINSTANCE hinst_ = nullptr;
    HWND hwnd_ = nullptr;
    DCompSharedDevice* shared_ = nullptr;
    MonitorDescriptor mon_{};
    NotchConfig cfg_{};
    NotchIdleState idle_{};
    NotchHudState hud_{};
    NotchIdleNotifState idle_notif_{};
    NotchWaterToastState water_toast_{};
    NotchPrayerToastState prayer_toast_{};
    NotchQuickCaptureState quick_capture_{};
    NotchQuickCaptureInteraction quick_capture_inter_{};
    NotchPomoAlertState pomo_alert_{};
    NotchIdleOverlayInteraction idle_ov_inter_{};
    int demo_notif_cycle_ = 0;
    int demo_water_cycle_ = 0;
    int demo_prayer_cycle_ = 0;
    NotchMediaState media_{};
    NotchMediaInteraction media_inter_{};
    NotchControlState control_{};
    NotchControlInteraction control_inter_{};
    NotchTodoState todo_{};
    NotchTodoInteraction todo_inter_{};
    NotchPomoState pomo_{};
    NotchPomoInteraction pomo_inter_{};
    NotchDropShelfState shelf_{};
    NotchShelfInteraction shelf_inter_{};
    NotchSysMonState sysmon_{};
    NotchSysInteraction sysmon_inter_{};
    NotchVolumeMixerState mixer_{};
    NotchMixerInteraction mixer_inter_{};
    NotchNotifState notifs_{};
    NotchNotifInteraction notif_inter_{};
    NotchNotesState notes_{};
    NotchNotesInteraction notes_inter_{};
    NotchClipboardState clip_{};
    NotchClipInteraction clip_inter_{};
    NotchWaterState water_{};
    NotchWaterInteraction water_inter_{};
    NotchPrayerState prayer_{};
    NotchPrayerInteraction prayer_inter_{};
    NotchAiChatState ai_chat_{};
    NotchAiChatInteraction ai_chat_inter_{};
    bool ai_has_unread_reply_ = false;
    NotchSettingsState settings_{};
    NotchSettingsInteraction settings_inter_{};
    PanelFrameState frame_state_{};
    SpringValue anim_bottom_nav_{};
    SpringValue anim_tab_slide_{};
    uint64_t bottom_nav_leave_at_ms_ = 0;
    uint64_t close_grace_until_ms_ = 0;
    bool cursor_in_body_ = false;
    bool collapse_timer_active_ = false;
    bool click_outside_timer_active_ = false;
    bool outside_mouse_was_down_ = false;
    uint64_t expanded_opened_at_ms_ = 0;
    uint64_t collapsed_at_ms_ = 0;
    bool auto_compact_triggered_ = false;
    bool host_compact_override_ = false;
    bool compact_hover_timer_active_ = false;

    // Global pan/swipe + horizontal touchpad swipe state (1:1 PanelNavHeader.tsx)
    bool pan_active_ = false;
    float pan_start_x_ = 0.0f;
    float pan_start_y_ = 0.0f;
    uint64_t last_swipe_ms_ = 0;
    uint64_t last_hwheel_ms_ = 0;
    float hwheel_accum_ = 0.0f;
    int hwheel_locked_dir_ = 0;
    uint64_t last_nav_wheel_ms_ = 0;
    float nav_wheel_accum_ = 0.0f;

    bool demo_mode_ = false;
    bool os_backdrop_allowed_ = true;
    bool expanded_ = false;
    bool expand_morph_in_flight_ = false;
    bool drag_over_ = false;
    bool drag_opened_from_idle_ = false;
    bool is_shelf_dragging_out_ = false;
    bool file_dialog_open_ = false;
    bool ole_drop_registered_ = false;
    NotchOleDropTarget* ole_drop_target_ = nullptr;
    std::vector<std::string> outgoing_shelf_paths_;
    SpringValue anim_drag_overlay_{};
    float drag_overlay_bounce_sec_ = 0.0f;
    bool hovering_ = false;
    uint32_t seen_device_gen_ = 0;
    DWORD last_clipboard_seq_ = 0;
    bool anim_timer_active_ = false;
    bool media_timer_active_ = false;
    UINT media_timer_interval_ms_ = 0;
    LARGE_INTEGER last_media_qpc_{};
    bool has_last_media_qpc_ = false;

    float canvas_w_dip_ = 860.0f;
    float canvas_h_dip_ = 488.0f;
    float dpr_ = 1.0f;
    LARGE_INTEGER qpc_freq_{};
    LARGE_INTEGER last_qpc_{};
    bool has_last_qpc_ = false;

    SpringValue anim_w_{};
    SpringValue anim_h_{};
    SpringValue anim_rb_{};
    SpringValue anim_re_{};
    SpringValue anim_inset_{};
    SpringValue anim_expand_{};
    SpringValue anim_compact_{};

    // Cached body rect in DIPs for hit-testing
    D2D1_RECT_F last_body_rect_{};
    float last_nav_extra_h_ = 0.0f;
    RECT last_rgn_rect_{};

    // Offscreen D2D render target + outgoing tab snapshot for GPU cross-slide
    winrt::com_ptr<ID2D1DeviceContext> offscreen_dc_;
    winrt::com_ptr<ID2D1Bitmap1> offscreen_bmp_;
    winrt::com_ptr<ID2D1Bitmap1> tab_prev_bmp_;
    D2D1_RECT_F tab_prev_cr_{};
    bool tab_trans_valid_ = false;
    float tab_trans_t_ = 1.0f;
    float tab_trans_dir_ = 1.0f;
    NotchMediaArtworkCache media_artwork_;
    NotchGreetingVideo greeting_video_;
    NotchSmtcMonitor smtc_monitor_;
    NotchLyricsFetcher lyrics_fetcher_;
    MediaUpdateCallback media_update_cb_;
    bool live_media_enabled_ = false;
    std::string live_track_key_;
    std::vector<NotchQueueTrackItem> session_timeline_;
    int timeline_pos_ = -1;
    bool replay_active_ = false;
    std::string replay_target_title_;
    bool replay_go_next_ = false;
    int replay_steps_remaining_ = 0;
    int replay_phase_ = 0;
    bool replay_retried_restart_ = false;
    std::string replay_title_before_;
    uint64_t replay_deadline_ms_ = 0;

    // Hardware DWM VSync pacer (never starved by WM_MOUSEMOVE, 0% CPU when idle).
    // Shared state allows bounded shutdown wait + safe detach if DwmFlush stalls during HDMI mode switches.
    struct VsyncShared {
        HANDLE wake_event = nullptr;
        HANDLE done_event = nullptr;
        HWND target_hwnd = nullptr;
        std::atomic<bool> active{ false };
        std::atomic<bool> stop{ false };
        std::atomic<bool> posted{ false };
        std::atomic<UINT> frame_interval_ms{ 8 };
        ~VsyncShared() {
            if (wake_event) { CloseHandle(wake_event); wake_event = nullptr; }
            if (done_event) { CloseHandle(done_event); done_event = nullptr; }
        }
    };
    std::thread vsync_thread_;
    std::shared_ptr<VsyncShared> vsync_shared_;

    // DirectComposition visual tree (zero duplicate GPU devices)
    NotchLiquidGlassBackdrop liquid_glass_;
    int win_screen_x_ = 0;
    int win_screen_y_ = 0;
    UINT current_optical_timer_ms_ = 0;
    bool last_optical_active_ = false;
    winrt::Windows::UI::Composition::Desktop::DesktopWindowTarget target_{ nullptr };
    winrt::Windows::UI::Composition::ContainerVisual root_visual_{ nullptr };
    winrt::Windows::UI::Composition::SpriteVisual backdrop_visual_{ nullptr };
    winrt::Windows::UI::Composition::SpriteVisual content_visual_{ nullptr };
    winrt::Windows::UI::Composition::CompositionDrawingSurface drawing_surface_{ nullptr };
    winrt::Windows::UI::Composition::CompositionSurfaceBrush surface_brush_{ nullptr };
    winrt::Windows::UI::Composition::CompositionEffectBrush blur_brush_{ nullptr };
    int surface_px_w_ = 0;
    int surface_px_h_ = 0;
    float cached_blur_sigma_ = -1.0f;
    UINT frame_interval_ms_ = 8;
    bool render_pending_ = false;
    LARGE_INTEGER last_render_qpc_{};
    bool has_last_render_qpc_ = false;
    RECT last_drawn_px_rc_{};
    bool has_last_drawn_px_rc_ = false;
    float last_clip_bx_ = -1.0f, last_clip_by_ = -1.0f, last_clip_bw_ = -1.0f, last_clip_bh_ = -1.0f;
    float last_clip_rb_ = -1.0f, last_clip_re_ = -1.0f;
    NotchShape last_clip_shape_ = NotchShape::Notch;
    NotchPosition last_clip_pos_ = NotchPosition::Top;
    bool has_cached_clip_ = false;

    winrt::com_ptr<ID2D1PathGeometry> cached_fill_geo_dip_;
    winrt::com_ptr<ID2D1PathGeometry> cached_outline_geo_dip_;
    float cached_geo_bx_ = -1.0f, cached_geo_by_ = -1.0f, cached_geo_bw_ = -1.0f, cached_geo_bh_ = -1.0f;
    float cached_geo_rb_ = -1.0f, cached_geo_re_ = -1.0f;
    NotchShape cached_geo_shape_ = NotchShape::Notch;
    NotchPosition cached_geo_pos_ = NotchPosition::Top;
    bool has_cached_geo_ = false;
    float last_idle_measured_w_ = 0.0f;
};

} // namespace gili
