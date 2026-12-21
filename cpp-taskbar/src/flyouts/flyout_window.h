#pragma once

#include "core/json_lite.h"
#include "core/types.h"
#include "flyouts/flyout_notif_calendar.h"
#include "flyouts/flyout_quick_settings.h"
#include "flyouts/flyout_search.h"
#include "flyouts/flyout_start.h"
#include "flyouts/flyout_tray.h"
#include "flyouts/flyout_types.h"
#include "flyouts/flyout_ui.h"
#include "flyouts/flyout_volume.h"
#include "popovers/popover_types.h"
#include "render/dcomp_host.h"
#include "render/icon_cache.h"

#include <Windows.h>
#include <d2d1_3.h>
#include <dwrite.h>
#include <winrt/Windows.UI.Composition.Desktop.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/base.h>

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace gili {

class NativeFlyoutWindow {
public:
    using ActionCallback = std::function<void(const FlyoutActionEvent&)>;
    using SnapshotCallback = std::function<void(const ModuleSnapshot&)>;
    using CloseCallback = std::function<void()>;
    using VisibilityCallback = std::function<void(bool open, const std::string& target)>;
    using RequestDataCallback = std::function<void(const std::string& target)>;

    NativeFlyoutWindow() = default;
    ~NativeFlyoutWindow();

    bool create(
        HINSTANCE hinst,
        DCompSharedDevice& dcomp,
        ActionCallback on_action,
        CloseCallback on_close,
        SnapshotCallback on_snapshot = nullptr
    );
    void destroy();

    void open(
        FlyoutTarget target,
        const std::string& module_id,
        const RectF* trigger_screen_css,
        const MonitorDescriptor& mon,
        const NavbarConfig& cfg,
        const GlassSurfacePalette& glass_pal
    );
    void close(bool animate = true);
    void apply_config(const NavbarConfig& cfg, const GlassSurfacePalette& glass_pal);

    bool is_visible() const { return visible_; }
    FlyoutTarget active_target() const { return active_target_; }
    HWND hwnd() const { return hwnd_; }

    void set_tray_state(TrayFlyoutState state);
    void set_volume_state(VolumeFlyoutState state);
    void set_quick_settings_state(QuickSettingsFlyoutState state);
    void set_notif_calendar_state(NotifCalendarFlyoutState state);
    void set_start_state(StartFlyoutState state);
    void set_search_state(SearchFlyoutState state);
    void apply_flyout_data_json(const std::string& target_str, const JsonValue& data);
    void apply_popover_store_json(const JsonValue& store_obj);
    JsonValue export_popover_store_json() const;
    void sync_module_snapshots(const std::vector<ModuleSnapshot>& mods);
    void refresh_countdown_if_day_changed();
    bool has_live_countdown_snapshot() const {
        return popover_state_.live_snapshots.find("hitung_mundur") != popover_state_.live_snapshots.end();
    }
    bool has_live_class_schedule_snapshot() const {
        return popover_state_.live_snapshots.find("jadwal_kelas") != popover_state_.live_snapshots.end();
    }
    void sync_audio_spectrum(const AudioSpectrumState& spec);
    void apply_app_audio_delta(uint32_t pid, const std::string& name, double volume_0_1, bool has_vol, bool muted, bool has_mute);
    void set_piped_mode(bool piped) { piped_mode_ = piped; }
    void set_visibility_callback(VisibilityCallback cb) { on_visibility_ = std::move(cb); }
    void set_request_data_callback(RequestDataCallback cb) { on_request_data_ = std::move(cb); }
    void seed_start_pinned_from_dock(const std::vector<DockAppItem>& dock_apps);
    void populate_standalone_demo_data(FlyoutTarget target);

private:
    static constexpr UINT_PTR kAnimTimerId = 61;
    static constexpr UINT_PTR kDismissPollTimerId = 62;
    static constexpr UINT_PTR kFocusTickTimerId = 63;
    static constexpr UINT_PTR kCaretBlinkTimerId = 64;
    static constexpr UINT_PTR kBackdropRefreshTimerId = 65;

    HINSTANCE hinst_ = nullptr;
    DCompSharedDevice* dcomp_ = nullptr;
    HWND hwnd_ = nullptr;
    ActionCallback on_action_;
    CloseCallback on_close_;
    SnapshotCallback on_snapshot_;
    VisibilityCallback on_visibility_;
    RequestDataCallback on_request_data_;

    winrt::Windows::UI::Composition::Desktop::DesktopWindowTarget target_{ nullptr };
    winrt::Windows::UI::Composition::ContainerVisual root_visual_{ nullptr };
    winrt::Windows::UI::Composition::SpriteVisual backdrop_visual_{ nullptr };
    winrt::Windows::UI::Composition::SpriteVisual edge_refract_visual_{ nullptr };
    winrt::Windows::UI::Composition::SpriteVisual content_visual_{ nullptr };
    winrt::Windows::UI::Composition::CompositionDrawingSurface drawing_surface_{ nullptr };
    winrt::Windows::UI::Composition::CompositionDrawingSurface edge_mask_surface_{ nullptr };
    winrt::Windows::UI::Composition::CompositionSurfaceBrush edge_mask_brush_{ nullptr };
    winrt::Windows::UI::Composition::CompositionMaskBrush edge_composite_mask_{ nullptr };
    winrt::Windows::UI::Composition::CompositionEffectBrush blur_pair_[2]{ nullptr, nullptr };
    winrt::Windows::UI::Composition::CompositionEffectBrush edge_refract_pair_[2]{ nullptr, nullptr };
    float cached_blur_sigma_ = -1.0f;
    int blur_phase_ = 0;
    winrt::com_ptr<ID2D1StrokeStyle> round_stroke_;
    std::unordered_map<uint64_t, winrt::com_ptr<IDWriteTextFormat>> text_cache_;
    IconCache icon_cache_;

    bool visible_ = false;
    bool closing_ = false;
    bool animating_ = false;
    bool morph_active_ = false;
    bool morph_fade_content_ = false;
    uint64_t morph_start_qpc_ = 0;
    float morph_duration_ms_ = 240.0f;
    RectF morph_from_css_{};
    RectF morph_to_css_{};
    RectF morph_union_css_{};
    RectF morph_cur_css_{};
    bool piped_mode_ = false;
    bool mouse_was_down_ = false;
    bool notified_visible_ = false;
    std::string notified_target_;
    bool win_key_down_in_wnd_ = false;
    bool win_key_interrupted_in_wnd_ = false;
    uint64_t last_win_key_toggle_qpc_ = 0;
    bool search_apps_hydrated_ = false;
    int last_countdown_day_key_ = 0;
    uint32_t seen_device_gen_ = 0;
    uint64_t anim_start_qpc_ = 0;
    double qpc_freq_ms_ = 1.0;

    FlyoutTarget last_dismissed_target_ = FlyoutTarget::None;
    std::string last_dismissed_module_id_;
    uint64_t last_dismissed_qpc_ = 0;
    POINT last_dismissed_cursor_{};

    FlyoutTarget active_target_ = FlyoutTarget::None;
    std::string active_module_id_;
    MonitorDescriptor active_mon_{};
    bool has_last_trigger_ = false;
    RectF last_trigger_css_{};
    NavbarConfig cfg_{};
    GlassSurfacePalette glass_pal_{};
    FlyoutPlacement placement_{};
    float scroll_y_ = 0.0f;
    float max_scroll_y_ = 0.0f;

    std::string hovered_id_;
    std::string pressed_id_;
    std::string dragging_slider_id_;
    RectF dragging_slider_rect_{};
    bool dragging_slider_vertical_ = false;
    std::function<void(float)> dragging_slider_cb_;
    std::vector<FlyoutHitControl> controls_;

    TrayFlyoutState tray_state_{};
    VolumeFlyoutState volume_state_{};
    QuickSettingsFlyoutState qs_state_{};
    NotifCalendarFlyoutState nc_state_{};
    StartFlyoutState start_state_{};
    SearchFlyoutState search_state_{};
    CatalogPopoverState popover_state_{};

    void switch_target_in_place(FlyoutTarget next_target);
    void switch_to_search(const std::string& initial_tab, const std::string& initial_query);
    void execute_selected_search_result();

    bool reattach_dcomp_visuals();
    void ensure_surface_and_backdrop();
    void compute_current_target_size(FlyoutTarget target, const std::string& module_id, float& out_w, float& out_h) const;
    FlyoutPlacement compute_target_placement(
        FlyoutTarget target,
        float desired_w,
        float desired_h,
        const MonitorDescriptor& mon,
        const RectF* trigger_screen_css
    ) const;
    void sync_dynamic_flyout_size();
    void apply_backdrop_brushes();
    void render_edge_refraction_mask();
    void render_content();
    void apply_anim_frame();
    void start_anim(bool is_exit);
    RectF current_visual_screen_rect_css() const;
    void start_morph_from(const RectF& from_screen_css, bool fade_content);
    void apply_morph_frame();
    void finish_morph();
    void client_to_content_css(LPARAM lp, float& out_x, float& out_y) const;
    void finish_hide();
    void notify_visibility(bool open, const std::string& target);
    void update_hover(float css_x, float css_y);
    int hit_test_control(float css_x, float css_y) const;

    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
};

} // namespace gili
