#include "standby/standby_window.h"
#include "core/crash_guard.h"
#include "standby/standby_clock_view.h"
#include "standby/standby_media_view.h"
#include "standby/standby_weather_view.h"
#include "standby/standby_widgets_left.h"
#include "standby/standby_widgets_right.h"

#include <ShellScalingApi.h>
#include <dwmapi.h>
#include <windows.ui.composition.interop.h>
#include <windowsx.h>
#include <wincodec.h>

#include <algorithm>
#include <cmath>

namespace gili {

namespace {

namespace wuc = winrt::Windows::UI::Composition;
namespace wfn = winrt::Windows::Foundation::Numerics;
namespace wgd = winrt::Windows::Graphics::DirectX;

float monitor_dpr_for_rect(const StandbyMonitorRect& r) {
    RECT wr{ r.left, r.top, r.left + r.width, r.top + r.height };
    HMONITOR hmon = MonitorFromRect(&wr, MONITOR_DEFAULTTONEAREST);
    UINT dx = 96, dy = 96;
    if (hmon && SUCCEEDED(GetDpiForMonitor(hmon, MDT_EFFECTIVE_DPI, &dx, &dy)) && dx > 0) {
        return std::clamp(static_cast<float>(dx) / 96.0f, 1.0f, 3.0f);
    }
    return 1.0f;
}

D2D1_COLOR_F dominant_tint_from_media(const NotchMediaState& media) {
    // Stable subtle hue derived from track title/artist when no histogram extraction is needed
    uint32_t h = 2166136261u;
    for (unsigned char c : media.title) { h ^= c; h *= 16777619u; }
    for (unsigned char c : media.artist) { h ^= c; h *= 16777619u; }
    static constexpr D2D1_COLOR_F kTints[6] = {
        { 0.24f, 0.16f, 0.38f, 1.0f },
        { 0.14f, 0.28f, 0.42f, 1.0f },
        { 0.36f, 0.18f, 0.22f, 1.0f },
        { 0.14f, 0.32f, 0.26f, 1.0f },
        { 0.38f, 0.24f, 0.14f, 1.0f },
        { 0.20f, 0.22f, 0.40f, 1.0f },
    };
    return kTints[h % 6];
}

} // namespace

StandbyWindow::~StandbyWindow() {
    destroy();
}

bool StandbyWindow::create_or_update(
    HINSTANCE hinst,
    DCompSharedDevice& shared,
    const StandbyOpenRequest& req,
    bool use_external_media_feed,
    bool demo_mode
) {
    hinst_ = hinst;
    shared_ = &shared;
    demo_mode_ = demo_mode;
    use_external_media_ = use_external_media_feed;
    mon_ = req.monitor;
    cfg_ = req.config;
    ctx_ = req.context;
    closing_ = false;
    night_override_ = -1;
    has_wake_anchor_ = false;
    has_last_mouse_pt_ = false;
    opened_ms_ = GetTickCount64();
    QueryPerformanceFrequency(&qpc_freq_);
    has_last_tick_qpc_ = false;
    lyrics_motion_.scroll_initialized = false;
    lyrics_motion_.prev_active_idx = -1;
    lyrics_motion_.curr_active_idx = -1;
    lyrics_motion_.line_trans_t = 1.0f;
    widget_lyrics_init_ = false;
    hud_visible_ = !ctx_.close_on_activity;
    hud_alpha_ = hud_visible_ ? 1.0f : 0.0f;

    if (req.has_data) {
        apply_standby_data_json(req.initial_data, data_);
    }

    dpr_ = monitor_dpr_for_rect(mon_);
    px_w_ = std::max<int32_t>(320, mon_.width);
    px_h_ = std::max<int32_t>(240, mon_.height);
    width_dip_ = static_cast<float>(px_w_) / dpr_;
    height_dip_ = static_cast<float>(px_h_) / dpr_;

    if (hwnd_) {
        HWND insert_after = req.top_most ? HWND_TOPMOST : HWND_NOTOPMOST;
        UINT flags = SWP_SHOWWINDOW | (req.should_focus ? 0u : SWP_NOACTIVATE);
        SetWindowPos(hwnd_, insert_after, mon_.left, mon_.top, px_w_, px_h_, flags);
        ensure_surfaces();
        if (req.should_focus) {
            SetForegroundWindow(hwnd_);
            SetFocus(hwnd_);
        }
        target_stage_alpha_ = 1.0f;
        if (!req.animate) stage_alpha_ = 1.0f;
        if (hud_visible_) {
            SetTimer(hwnd_, kHudHideTimerId, 4500, nullptr);
        }
        sync_timer_cadence();
        render_frame();
        return true;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &StandbyWindow::wnd_proc;
    wc.hInstance = hinst_;
    wc.lpszClassName = kClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);

    DWORD ex_style = WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP;
    if (req.top_most) ex_style |= WS_EX_TOPMOST;

    hwnd_ = CreateWindowExW(
        ex_style,
        kClassName,
        L"Gili StandBy",
        WS_POPUP,
        mon_.left, mon_.top, px_w_, px_h_,
        nullptr, nullptr, hinst_, this
    );
    if (!hwnd_) return false;

    if (!attach_dcomp() || !ensure_surfaces()) {
        destroy();
        return false;
    }

    stage_alpha_ = req.animate ? 0.02f : 1.0f;
    target_stage_alpha_ = 1.0f;

    if (!demo_mode_ && !use_external_media_ && !own_media_started_) {
        own_smtc_.start(hwnd_, kMsgStandbySmtc);
        own_lyrics_.start(hwnd_, kMsgStandbyLyrics);
        own_media_started_ = true;
    }

    ShowWindow(hwnd_, req.should_focus ? SW_SHOW : SW_SHOWNOACTIVATE);
    if (req.should_focus) {
        SetForegroundWindow(hwnd_);
        SetFocus(hwnd_);
    }

    if (cfg_.burn_in_protection) {
        SetTimer(hwnd_, kBurnInTimerId, 60000, nullptr);
    }
    if (hud_visible_) {
        SetTimer(hwnd_, kHudHideTimerId, 4500, nullptr);
    }
    QueryPerformanceFrequency(&qpc_freq_);
    has_last_tick_qpc_ = false;
    ensure_vsync_thread();
    sync_timer_cadence();
    render_frame();
    return true;
}

bool StandbyWindow::attach_dcomp() {
    if (!shared_ || !shared_->is_ready() || !hwnd_) return false;
    auto desktop_interop = shared_->compositor().as<ABI::Windows::UI::Composition::Desktop::ICompositorDesktopInterop>();
    if (!desktop_interop) return false;
    ABI::Windows::UI::Composition::Desktop::IDesktopWindowTarget* raw_target = nullptr;
    if (FAILED(desktop_interop->CreateDesktopWindowTarget(hwnd_, FALSE, &raw_target)) || !raw_target) {
        return false;
    }
    target_ = wuc::Desktop::DesktopWindowTarget(raw_target, winrt::take_ownership_from_abi);
    root_visual_ = shared_->compositor().CreateContainerVisual();
    content_visual_ = shared_->compositor().CreateSpriteVisual();
    root_visual_.Children().InsertAtTop(content_visual_);
    target_.Root(root_visual_);
    seen_device_gen_ = shared_->device_generation();
    return true;
}

bool StandbyWindow::ensure_surfaces() {
    if (!shared_ || !shared_->is_ready() || !content_visual_) return false;
    if (!drawing_surface_) {
        drawing_surface_ = shared_->graphics_device().CreateDrawingSurface(
            { static_cast<float>(px_w_), static_cast<float>(px_h_) },
            wgd::DirectXPixelFormat::B8G8R8A8UIntNormalized,
            wgd::DirectXAlphaMode::Premultiplied
        );
        surface_brush_ = shared_->compositor().CreateSurfaceBrush(drawing_surface_);
        surface_brush_.Stretch(wuc::CompositionStretch::Fill);
        content_visual_.Brush(surface_brush_);
    } else {
        auto sz = drawing_surface_.Size();
        if (static_cast<int32_t>(sz.Width) != px_w_ || static_cast<int32_t>(sz.Height) != px_h_) {
            drawing_surface_.Resize({ px_w_, px_h_ });
        }
    }
    content_visual_.Size({ static_cast<float>(px_w_), static_cast<float>(px_h_) });
    content_visual_.CenterPoint({ static_cast<float>(px_w_) * 0.5f, static_cast<float>(px_h_) * 0.5f, 0.0f });

    if (!offscreen_dc_) {
        shared_->d2d_device()->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, offscreen_dc_.put());
    }
    if (offscreen_dc_) {
        bool recreate = !offscreen_bmp_;
        if (offscreen_bmp_) {
            auto ps = offscreen_bmp_->GetPixelSize();
            if (static_cast<int32_t>(ps.width) != px_w_ || static_cast<int32_t>(ps.height) != px_h_) {
                recreate = true;
            }
        }
        if (recreate) {
            offscreen_bmp_ = nullptr;
            D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
                D2D1_BITMAP_OPTIONS_TARGET,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                96.0f * dpr_, 96.0f * dpr_
            );
            offscreen_dc_->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(px_w_), static_cast<UINT32>(px_h_)), nullptr, 0, bp, offscreen_bmp_.put());
        }
    }
    return drawing_surface_ != nullptr;
}

void StandbyWindow::detach_dcomp() {
    sb_clear_render_caches();
    standby_clear_media_layout_cache();
    if (target_) target_.Root(nullptr);
    artwork_.clear();
    offscreen_bmp_ = nullptr;
    offscreen_dc_ = nullptr;
    surface_brush_ = nullptr;
    drawing_surface_ = nullptr;
    content_visual_ = nullptr;
    root_visual_ = nullptr;
    target_ = nullptr;
}

void StandbyWindow::request_close(bool smooth, const std::string& reason) {
    if (!hwnd_) return;
    close_reason_ = reason;
    if (!smooth) {
        std::string r = close_reason_;
        destroy();
        if (closed_cb_) closed_cb_(r);
        return;
    }
    closing_ = true;
    target_stage_alpha_ = 0.0f;
    sync_timer_cadence();
}

void StandbyWindow::destroy() {
    if (own_media_started_) {
        own_smtc_.stop();
        own_lyrics_.stop();
        own_media_started_ = false;
    }
    shutdown_vsync_thread();
    if (hwnd_) {
        KillTimer(hwnd_, kTickTimerId);
        KillTimer(hwnd_, kHudHideTimerId);
        KillTimer(hwnd_, kBurnInTimerId);
        current_timer_ms_ = 0;
    }
    detach_dcomp();
    if (hwnd_) {
        HWND h = hwnd_;
        hwnd_ = nullptr;
        SetWindowLongPtrW(h, GWLP_USERDATA, 0);
        DestroyWindow(h);
    }
    hits_.clear();
    closing_ = false;
}

void StandbyWindow::apply_config(const StandbyConfig& cfg, const StandbyLaunchContext* ctx) {
    bool night_mode_changed = (cfg_.night_mode != cfg.night_mode);
    cfg_ = cfg;
    if (night_mode_changed) night_override_ = -1;
    if (ctx) ctx_ = *ctx;
    if (hwnd_) {
        bool force_top = (ctx_.trigger != "secondary_permanent");
        HWND insert_after = (force_top || cfg_.always_on_top) ? HWND_TOPMOST : HWND_NOTOPMOST;
        SetWindowPos(hwnd_, insert_after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        if (cfg_.burn_in_protection) {
            SetTimer(hwnd_, kBurnInTimerId, 60000, nullptr);
        } else {
            KillTimer(hwnd_, kBurnInTimerId);
            burn_in_dx_ = 0.0f;
            burn_in_dy_ = 0.0f;
        }
        sync_timer_cadence();
        render_frame();
    }
}

void StandbyWindow::apply_data(const JsonValue& data_obj) {
    apply_standby_data_json(data_obj, data_);
    if (hwnd_) render_frame();
}

void StandbyWindow::apply_deep_eco(bool active, bool dim_enabled) {
    deep_eco_ = active;
    cfg_.screensaver_dim_enabled = dim_enabled;
    if (cfg_.burn_in_protection) {
        compute_standby_burn_in_offset(burn_in_step_, deep_eco_, burn_in_dx_, burn_in_dy_);
    }
    sync_timer_cadence();
    if (hwnd_) render_frame();
}

void StandbyWindow::apply_external_media(const NotchMediaState& media) {
    bool track_changed = (media.title != media_.title || media.artist != media_.artist);
    media_ = media;
    if (track_changed) {
        lyrics_motion_.scroll_initialized = false;
        lyrics_motion_.prev_active_idx = -1;
        lyrics_motion_.curr_active_idx = -1;
        lyrics_motion_.line_trans_t = 1.0f;
        widget_lyrics_init_ = false;
    }
    if (hwnd_) {
        sync_timer_cadence();
        render_frame();
    }
}

void StandbyWindow::apply_telemetry(const SystemTrayTelemetry& tel) {
    bool changed = (data_.battery_present != tel.battery_present)
        || (tel.battery_present && (data_.battery_percent != tel.battery_percent || data_.battery_charging != tel.battery_charging));
    data_.battery_present = tel.battery_present;
    if (tel.battery_present) {
        data_.battery_percent = tel.battery_percent;
        data_.battery_charging = tel.battery_charging;
    }
    if (changed && hwnd_) {
        render_frame();
    }
}

void StandbyWindow::ensure_vsync_thread() {
    if (vsync_thread_.joinable() || !hwnd_) return;
    auto st = std::make_shared<VsyncShared>();
    st->wake_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    st->done_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    st->target_hwnd = hwnd_;
    if (!st->wake_event || !st->done_event) return;
    vsync_shared_ = st;
    vsync_thread_ = std::thread([st]() {
        while (!st->stop.load(std::memory_order_acquire)) {
            WaitForSingleObject(st->wake_event, INFINITE);
            if (st->stop.load(std::memory_order_acquire)) break;
            if (FAILED(DwmFlush())) {
                Sleep(16);
            }
            if (st->stop.load(std::memory_order_acquire)) break;
            if (st->active.load(std::memory_order_acquire)) {
                bool expected = false;
                if (st->posted.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
                    PostMessageW(st->target_hwnd, kMsgStandbyVsyncTick, 0, 0);
                }
            }
        }
        SetEvent(st->done_event);
    });
}

void StandbyWindow::shutdown_vsync_thread() {
    auto st = std::move(vsync_shared_);
    if (st) {
        st->active.store(false, std::memory_order_release);
        st->stop.store(true, std::memory_order_release);
        if (st->wake_event) SetEvent(st->wake_event);
    }
    if (vsync_thread_.joinable()) {
        if (st && st->done_event && WaitForSingleObject(st->done_event, 120) == WAIT_OBJECT_0) {
            vsync_thread_.join();
        } else {
            vsync_thread_.detach();
        }
    }
}

void StandbyWindow::sync_timer_cadence() {
    if (!hwnd_) return;
    bool animating = closing_
        || std::abs(stage_alpha_ - target_stage_alpha_) > 0.01f
        || std::abs(hud_alpha_ - (hud_visible_ ? 1.0f : 0.0f)) > 0.01f
        || std::abs(left_slide_y_) > 0.2f
        || std::abs(right_slide_y_) > 0.2f
        || lyrics_anim_active_
        || std::abs(lyrics_motion_.scroll_y.position - lyrics_motion_.scroll_y.target) > 0.4f;

    bool live_media = !deep_eco_ && media_.has_media && media_.is_playing
        && (cfg_.active_screen == StandbyScreen::Media
            || (cfg_.active_screen == StandbyScreen::Widgets && cfg_.right_widget == StandbyRightWidget::Media));

    bool use_vsync = (animating || live_media);
    if (use_vsync) {
        if (vsync_shared_ && !vsync_shared_->active.exchange(true, std::memory_order_acq_rel)) {
            QueryPerformanceCounter(&last_tick_qpc_);
            has_last_tick_qpc_ = true;
            if (vsync_shared_->wake_event) SetEvent(vsync_shared_->wake_event);
        }
        if (current_timer_ms_ != 0) {
            KillTimer(hwnd_, kTickTimerId);
            current_timer_ms_ = 0;
        }
        return;
    }

    if (vsync_shared_ && vsync_shared_->active.exchange(false, std::memory_order_acq_rel) && vsync_shared_->wake_event) {
        ResetEvent(vsync_shared_->wake_event);
    }
    if (!has_last_tick_qpc_) {
        QueryPerformanceCounter(&last_tick_qpc_);
        has_last_tick_qpc_ = true;
    }

    UINT desired = (deep_eco_ && !cfg_.show_seconds) ? 5000u : 1000u;
    if (desired != current_timer_ms_) {
        SetTimer(hwnd_, kTickTimerId, desired, nullptr);
        current_timer_ms_ = desired;
    }
}

void StandbyWindow::bump_hud() {
    if (ctx_.close_on_activity || !hwnd_) return;
    hud_visible_ = true;
    POINT pt{};
    RECT wr{};
    if (GetCursorPos(&pt) && GetWindowRect(hwnd_, &wr) && PtInRect(&wr, pt)) {
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    }
    SetTimer(hwnd_, kHudHideTimerId, 4500, nullptr);
    sync_timer_cadence();
}

void StandbyWindow::emit_action(const StandbyActionEvent& ev) {
    if (action_cb_) action_cb_(ev);
}

void StandbyWindow::persist_config_change() {
    StandbyActionEvent ev;
    ev.action = "save_config";
    ev.payload = standby_config_to_json(cfg_);
    emit_action(ev);
}

void StandbyWindow::cycle_screen(int delta) {
    int cur = static_cast<int>(cfg_.active_screen);
    int nxt = (cur + delta + 4) % 4;
    cfg_.active_screen = static_cast<StandbyScreen>(nxt);
    bump_hud();
    persist_config_change();
    sync_timer_cadence();
    render_frame();
}

void StandbyWindow::cycle_left_widget(int delta) {
    int cur = static_cast<int>(cfg_.left_widget);
    int nxt = (cur + delta + 4) % 4;
    cfg_.left_widget = static_cast<StandbyLeftWidget>(nxt);
    left_slide_y_ = (delta > 0) ? 26.0f : -26.0f;
    bump_hud();
    persist_config_change();
    sync_timer_cadence();
    render_frame();
}

void StandbyWindow::cycle_right_widget(int delta) {
    int cur = static_cast<int>(cfg_.right_widget);
    int nxt = (cur + delta + 5) % 5;
    cfg_.right_widget = static_cast<StandbyRightWidget>(nxt);
    right_slide_y_ = (delta > 0) ? 26.0f : -26.0f;
    bump_hud();
    persist_config_change();
    sync_timer_cadence();
    render_frame();
}

void StandbyWindow::cycle_clock_style() {
    int nxt = (static_cast<int>(cfg_.clock_style) + 1) % 4;
    cfg_.clock_style = static_cast<StandbyClockStyle>(nxt);
    bump_hud();
    persist_config_change();
    render_frame();
}

void StandbyWindow::step_tick() {
    uint64_t now = GetTickCount64();
    LARGE_INTEGER now_qpc{};
    QueryPerformanceCounter(&now_qpc);
    float raw_dt = 0.016f;
    if (has_last_tick_qpc_ && qpc_freq_.QuadPart > 0) {
        raw_dt = static_cast<float>(static_cast<double>(now_qpc.QuadPart - last_tick_qpc_.QuadPart) /
                                    static_cast<double>(qpc_freq_.QuadPart));
    }
    last_tick_qpc_ = now_qpc;
    has_last_tick_qpc_ = true;
    float wall_dt = std::clamp(raw_dt, 0.001f, 10.0f);
    float dt = std::clamp(raw_dt, 0.001f, 0.033f);

    if (closing_) {
        stage_alpha_ = std::max(0.0f, stage_alpha_ - dt / 0.23f);
        if (stage_alpha_ <= 0.01f) {
            std::string r = close_reason_;
            destroy();
            if (closed_cb_) closed_cb_(r);
            return;
        }
    } else if (stage_alpha_ < target_stage_alpha_) {
        stage_alpha_ = std::min(target_stage_alpha_, stage_alpha_ + dt / 0.34f);
    }

    float hud_t = (hud_visible_ && !ctx_.close_on_activity) ? 1.0f : 0.0f;
    if (std::abs(hud_alpha_ - hud_t) > 0.005f) {
        float k = std::min(1.0f, dt * 8.0f);
        hud_alpha_ += (hud_t - hud_alpha_) * k;
        if (std::abs(hud_alpha_ - hud_t) <= 0.01f) hud_alpha_ = hud_t;
    }

    float slide_k = std::min(1.0f, dt * 13.0f);
    if (std::abs(left_slide_y_) > 0.2f) {
        left_slide_y_ *= (1.0f - slide_k);
        if (std::abs(left_slide_y_) <= 0.25f) left_slide_y_ = 0.0f;
    }
    if (std::abs(right_slide_y_) > 0.2f) {
        right_slide_y_ *= (1.0f - slide_k);
        if (std::abs(right_slide_y_) <= 0.25f) right_slide_y_ = 0.0f;
    }

    if (media_.has_media && media_.is_playing) {
        if (media_.duration_sec > 0.5) {
            media_.position_sec = std::min(media_.duration_sec, media_.position_sec + static_cast<double>(wall_dt));
        }
        if (!deep_eco_) {
            anim_phase_ += dt;
        }
    }

    if (data_.pomo_running && data_.pomo_remaining_sec > 0) {
        pomo_accum_sec_ += wall_dt;
        int whole = static_cast<int>(pomo_accum_sec_);
        if (whole > 0) {
            pomo_accum_sec_ -= static_cast<float>(whole);
            data_.pomo_remaining_sec = std::max(0, data_.pomo_remaining_sec - whole);
        }
    } else {
        pomo_accum_sec_ = 0.0f;
    }

    lyrics_anim_active_ = false;
    if (cfg_.active_screen == StandbyScreen::Media) {
        lyrics_anim_active_ = step_standby_lyrics_motion(
            shared_ ? shared_->dwrite_factory() : nullptr,
            width_dip_,
            height_dip_,
            media_,
            lyrics_motion_,
            now,
            user_scroll_until_ms_,
            dt
        );
    } else if (cfg_.active_screen == StandbyScreen::Widgets && cfg_.right_widget == StandbyRightWidget::Media) {
        if (media_.has_media && media_.lyrics_synced && !media_.lyrics.empty()) {
            int active_idx = find_active_lyric_line_index(media_.lyrics, media_.position_sec + media_.lyrics_offset_sec + 0.14);
            if (active_idx < 0) active_idx = 0;
            float tgt = static_cast<float>(active_idx);
            if (!widget_lyrics_init_) {
                widget_lyrics_spring_.snap(tgt);
                widget_lyrics_init_ = true;
            } else {
                widget_lyrics_spring_.target = tgt;
                if (widget_lyrics_spring_.step(dt, SpringParams{ 125.0f, 22.8f, 1.0f })) {
                    lyrics_anim_active_ = true;
                }
            }
        } else {
            widget_lyrics_init_ = false;
        }
    }

    sync_timer_cadence();
    render_frame();
}

void StandbyWindow::render_to_dc(ID2D1DeviceContext* dc, float stage_a, POINT atlas_offset) {
    if (!dc || !shared_) return;
    auto* dwrite = shared_->dwrite_factory();

    SYSTEMTIME st{};
    GetLocalTime(&st);

    bool night = is_standby_night_active(cfg_.night_mode, static_cast<int>(st.wHour), night_override_);
    StandbyPalette pal = resolve_standby_palette(cfg_, night);

    bool dim_active = deep_eco_ && cfg_.screensaver_dim_enabled && (ctx_.close_on_activity || !hud_visible_);
    float eff_alpha = stage_a * (dim_active ? 0.66f : 1.0f);

    StandbyFrameInput in{};
    in.width = width_dip_;
    in.height = height_dip_;
    in.alpha = eff_alpha;
    in.deep_eco = deep_eco_;
    in.screensaver_dim = dim_active;
    in.hud_visible = hud_visible_;
    in.hud_alpha = hud_alpha_;
    in.anim_phase = anim_phase_;
    in.local_year = st.wYear;
    in.local_month = st.wMonth;
    in.local_day = st.wDay;
    in.local_wday = st.wDayOfWeek;
    in.local_hour = st.wHour;
    in.local_min = st.wMinute;
    in.local_sec = st.wSecond;
    in.hover_x = hover_x_;
    in.hover_y = hover_y_;

    hits_.clear();
    dc->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, stage_a));

    const float ox_dip = static_cast<float>(atlas_offset.x) / std::max(1.0f, dpr_);
    const float oy_dip = static_cast<float>(atlas_offset.y) / std::max(1.0f, dpr_);
    D2D1_MATRIX_3X2_F atlas_xf = D2D1::Matrix3x2F::Translation(ox_dip, oy_dip);
    D2D1_MATRIX_3X2_F root_xf = D2D1::Matrix3x2F::Translation(burn_in_dx_ + ox_dip, burn_in_dy_ + oy_dip);
    dc->SetTransform(root_xf);

    D2D1_COLOR_F tint = dominant_tint_from_media(media_);

    if (night) {
        in.hud_bg_luma = 0.0f;
        in.dots_bg_luma = 0.0f;
    } else {
        float base_l = sb_color_luma(pal.bg);
        if (cfg_.active_screen == StandbyScreen::Media && media_.has_media && !media_.title.empty()) {
            auto calc_media_band_luma = [&](float cover_luma, float radial_a, float vig_a) -> float {
                if (!artwork_.ambient_bitmap() || in.deep_eco) {
                    return sb_color_luma(tint) * 0.25f;
                }
                // Estimate actual perceived brightness behind the top/bottom liquid-glass pill over bright album covers
                float cover_l = std::clamp(cover_luma, 0.0f, 1.0f);
                float tint_l = sb_color_luma(tint);
                float blended = cover_l * (1.0f - radial_a * 0.30f) + tint_l * (radial_a * 0.30f);
                return std::clamp(blended * (1.0f - vig_a * 0.28f), 0.0f, 1.0f);
            };
            in.hud_bg_luma = std::max(base_l, calc_media_band_luma(artwork_.top_luma(), 0.52f, 0.32f));
            in.dots_bg_luma = std::max(base_l, calc_media_band_luma(artwork_.bottom_luma(), 0.62f, 0.42f));
        } else {
            in.hud_bg_luma = base_l;
            in.dots_bg_luma = base_l;
        }
    }

    switch (cfg_.active_screen) {
        case StandbyScreen::Widgets: {
            // Optional right-side ambient media glow when right widget is Media in Day Mode
            if (!night && !dim_active && cfg_.right_widget == StandbyRightWidget::Media && media_.has_media && !media_.title.empty()) {
                D2D1_GRADIENT_STOP stops[3]{};
                stops[0].position = 0.0f;
                stops[0].color = D2D1::ColorF(tint.r, tint.g, tint.b, 0.22f * eff_alpha);
                stops[1].position = 0.34f;
                stops[1].color = D2D1::ColorF(tint.r, tint.g, tint.b, 0.08f * eff_alpha);
                stops[2].position = 1.0f;
                stops[2].color = D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f);
                winrt::com_ptr<ID2D1GradientStopCollection> gsc;
                winrt::com_ptr<ID2D1RadialGradientBrush> rbr;
                if (SUCCEEDED(dc->CreateGradientStopCollection(stops, 3, gsc.put())) && gsc) {
                    float rad = std::max(width_dip_, height_dip_) * 0.45f;
                    D2D1_RADIAL_GRADIENT_BRUSH_PROPERTIES rgp = D2D1::RadialGradientBrushProperties(
                        D2D1::Point2F(width_dip_ * 0.74f, height_dip_ * 0.50f), D2D1::Point2F(0.0f, 0.0f), rad, rad);
                    if (SUCCEEDED(dc->CreateRadialGradientBrush(rgp, gsc.get(), rbr.put())) && rbr) {
                        dc->FillRectangle(D2D1::RectF(0.0f, 0.0f, width_dip_, height_dip_), rbr.get());
                    }
                }
            }

            float pad_x = std::clamp(width_dip_ * 0.062f, 44.0f, 96.0f);
            float stage_l = pad_x;
            float stage_r = std::max(stage_l + 480.0f, width_dip_ - pad_x);
            float gap = std::clamp(width_dip_ * 0.042f, 36.0f, 72.0f);
            float col_w = (stage_r - stage_l - gap) * 0.5f;
            float slot_t = std::max(84.0f, height_dip_ * 0.115f);
            float slot_b = height_dip_ - std::max(68.0f, height_dip_ * 0.095f);
            if (slot_b < slot_t + 300.0f) {
                float slot_h = std::max(300.0f, height_dip_ * 0.78f);
                slot_t = (height_dip_ - slot_h) * 0.5f;
                slot_b = slot_t + slot_h;
            }

            bool show_rails = !ctx_.close_on_activity && hud_alpha_ > 0.02f;
            D2D1_RECT_F left_rc = D2D1::RectF(stage_l, slot_t, stage_l + col_w, slot_b);
            D2D1_RECT_F right_rc = D2D1::RectF(stage_l + col_w + gap, slot_t, stage_r, slot_b);

            draw_standby_left_slot(dc, dwrite, left_rc, cfg_, data_, pal, in, show_rails, left_slide_y_, hits_);
            draw_standby_right_slot(dc, dwrite, right_rc, cfg_, data_, media_, artwork_.cover_bitmap(), pal, in, show_rails, right_slide_y_, hits_,
                widget_lyrics_init_ ? widget_lyrics_spring_.position : -1.0f);
            break;
        }
        case StandbyScreen::Clock:
            draw_standby_clock_screen(dc, dwrite, cfg_, data_, media_, artwork_.cover_bitmap(), pal, in, hits_);
            break;
        case StandbyScreen::Media:
            draw_standby_media_screen(
                dc, dwrite, data_, media_, artwork_.cover_bitmap(), artwork_.ambient_bitmap(),
                tint, lyrics_motion_, pal, in, hits_
            );
            break;
        case StandbyScreen::Weather:
            draw_standby_weather_screen(dc, dwrite, data_, pal, in, hits_);
            break;
    }

    dc->SetTransform(atlas_xf);
    draw_standby_hud(dc, dwrite, cfg_, ctx_, data_, pal, in, hits_);
}

void StandbyWindow::render_frame() {
    if (shared_ && shared_->device_generation() != seen_device_gen_ && hwnd_) {
        detach_dcomp();
        attach_dcomp();
        ensure_surfaces();
    }
    if (!hwnd_ || !drawing_surface_ || !offscreen_dc_) return;

    // Decode cover + pre-blurred ambient mesh outside BeginDraw
    if (media_.has_media && !media_.title.empty()) {
        artwork_.ensure_ready(offscreen_dc_.get(), media_, demo_mode_);
    } else {
        artwork_.clear();
    }

    auto interop = drawing_surface_.as<ABI::Windows::UI::Composition::ICompositionDrawingSurfaceInterop>();
    if (!interop) return;
    ID2D1DeviceContext* raw_dc = nullptr;
    POINT offset{};
    HRESULT bhr = interop->BeginDraw(nullptr, IID_PPV_ARGS(&raw_dc), &offset);
    if (FAILED(bhr) || !raw_dc) {
        if (shared_ && shared_->check_and_recover_device_lost(bhr) && hwnd_) {
            detach_dcomp();
            attach_dcomp();
            ensure_surfaces();
        }
        return;
    }
    winrt::com_ptr<ID2D1DeviceContext> dc;
    dc.attach(raw_dc);
    dc->SetUnitMode(D2D1_UNIT_MODE_DIPS);
    dc->SetDpi(96.0f * dpr_, 96.0f * dpr_);
    dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    render_to_dc(dc.get(), 1.0f, offset);
    sb_release_dc_brush();

    HRESULT ehr = interop->EndDraw();
    if (FAILED(ehr) && shared_ && shared_->check_and_recover_device_lost(ehr) && hwnd_) {
        detach_dcomp();
        attach_dcomp();
        ensure_surfaces();
        return;
    }

    if (content_visual_) {
        float sc = closing_ ? (0.972f + 0.028f * stage_alpha_) : (1.0f + 0.032f * (1.0f - stage_alpha_));
        content_visual_.Opacity(std::clamp(stage_alpha_, 0.0f, 1.0f));
        content_visual_.Scale(wfn::float3{ sc, sc, 1.0f });
    }
}

void StandbyWindow::populate_demo_data(bool force_night) {
    if (force_night) {
        night_override_ = 1;
    }
    data_.is_id_lang = false;
    data_.has_weather = true;
    data_.weather_city = "Jakarta";
    data_.weather_temp = "29\xC2\xB0";
    data_.weather_cond = "Partly Cloudy";
    data_.weather_code = 2;
    data_.has_prayer = true;
    data_.hijri_date = "26 Jumadil Akhir 1448 H";
    data_.prayer_completed_mask = 0b00011; // Fajr & Dhuhr done
    data_.pomo_mode = "focus";
    data_.pomo_remaining_sec = 1245;
    data_.pomo_total_sec = 1500;
    data_.pomo_running = true;
    data_.todos = {
        { "t1", "Finish StandBy C++ native renderer", false },
        { "t2", "Verify zero WebView2 in Task Manager", false },
        { "t3", "Review OLED Night Mode contrast", false },
    };
    data_.todo_done_count = 2;
    data_.todo_total_count = 5;
    data_.water_ml = 1500;
    data_.water_goal_ml = 2200;
    data_.water_cup_ml = 250;
    data_.cpu_usage = 18.0f;
    data_.cpu_ghz = 3.6f;
    data_.mem_usage = 54.0f;
    data_.mem_used_gb = 8.6f;
    data_.mem_total_gb = 16.0f;
    data_.battery_present = true;
    data_.battery_percent = 88;
    data_.battery_charging = true;
    populate_demo_media_with_syllable_lyrics(media_);
}

bool StandbyWindow::save_snapshot_png(const std::wstring& path) {
    if (!offscreen_dc_ || !offscreen_bmp_) return false;
    if (media_.has_media && !media_.title.empty()) {
        artwork_.ensure_ready(offscreen_dc_.get(), media_, true);
    }

    offscreen_dc_->SetTarget(offscreen_bmp_.get());
    offscreen_dc_->BeginDraw();
    offscreen_dc_->SetUnitMode(D2D1_UNIT_MODE_DIPS);
    offscreen_dc_->SetDpi(96.0f * dpr_, 96.0f * dpr_);
    offscreen_dc_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    offscreen_dc_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    render_to_dc(offscreen_dc_.get(), 1.0f);
    sb_release_dc_brush();
    if (FAILED(offscreen_dc_->EndDraw())) return false;

    D2D1_BITMAP_PROPERTIES1 cpu_bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)
    );
    winrt::com_ptr<ID2D1Bitmap1> cpu_bmp;
    if (FAILED(offscreen_dc_->CreateBitmap(D2D1::SizeU(static_cast<UINT32>(px_w_), static_cast<UINT32>(px_h_)), nullptr, 0, cpu_bp, cpu_bmp.put())) || !cpu_bmp) {
        return false;
    }
    if (FAILED(cpu_bmp->CopyFromBitmap(nullptr, offscreen_bmp_.get(), nullptr))) return false;
    D2D1_MAPPED_RECT map{};
    if (FAILED(cpu_bmp->Map(D2D1_MAP_OPTIONS_READ, &map))) return false;

    winrt::com_ptr<IWICImagingFactory> wic;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wic.put()));
    bool ok = false;
    if (SUCCEEDED(hr) && wic) {
        winrt::com_ptr<IWICStream> stream;
        winrt::com_ptr<IWICBitmapEncoder> enc;
        winrt::com_ptr<IWICBitmapFrameEncode> frame;
        if (SUCCEEDED(wic->CreateStream(stream.put())) &&
            SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
            SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, enc.put())) &&
            SUCCEEDED(enc->Initialize(stream.get(), WICBitmapEncoderNoCache)) &&
            SUCCEEDED(enc->CreateNewFrame(frame.put(), nullptr)) &&
            SUCCEEDED(frame->Initialize(nullptr)) &&
            SUCCEEDED(frame->SetSize(static_cast<UINT>(px_w_), static_cast<UINT>(px_h_)))) {
            WICPixelFormatGUID pf = GUID_WICPixelFormat32bppPBGRA;
            frame->SetPixelFormat(&pf);
            if (SUCCEEDED(frame->WritePixels(static_cast<UINT>(px_h_), map.pitch, map.pitch * static_cast<UINT>(px_h_), map.bits)) &&
                SUCCEEDED(frame->Commit()) &&
                SUCCEEDED(enc->Commit())) {
                ok = true;
            }
        }
    }
    cpu_bmp->Unmap();
    return ok;
}

void StandbyWindow::handle_click(float x_dip, float y_dip) {
    if (ctx_.close_on_activity) {
        if (GetTickCount64() - opened_ms_ >= 500) {
            request_close(true, "user_click");
        }
        return;
    }
    bump_hud();

    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (x_dip < it->rect.left || x_dip > it->rect.right || y_dip < it->rect.top || y_dip > it->rect.bottom) {
            continue;
        }
        switch (it->kind) {
            case StandbyHitKind::SwitchScreen:
                cfg_.active_screen = static_cast<StandbyScreen>(std::clamp(it->index, 0, 3));
                persist_config_change();
                sync_timer_cadence();
                render_frame();
                return;
            case StandbyHitKind::ToggleNight: {
                SYSTEMTIME st{};
                GetLocalTime(&st);
                bool cur_n = is_standby_night_active(cfg_.night_mode, static_cast<int>(st.wHour), night_override_);
                night_override_ = cur_n ? 0 : 1;
                render_frame();
                return;
            }
            case StandbyHitKind::OpenSettings: {
                StandbyActionEvent ev;
                ev.action = "open_settings";
                ev.flag = !ctx_.is_secondary_monitor;
                emit_action(ev);
                if (!ctx_.is_secondary_monitor) {
                    request_close(true, "open_settings");
                }
                return;
            }
            case StandbyHitKind::Dismiss:
                request_close(true, "user_close_btn");
                return;
            case StandbyHitKind::LeftPrev:
                cycle_left_widget(-1);
                return;
            case StandbyHitKind::LeftNext:
                cycle_left_widget(1);
                return;
            case StandbyHitKind::LeftSelectDot:
                cfg_.left_widget = static_cast<StandbyLeftWidget>(std::clamp(it->index, 0, 3));
                persist_config_change();
                render_frame();
                return;
            case StandbyHitKind::RightPrev:
                cycle_right_widget(-1);
                return;
            case StandbyHitKind::RightNext:
                cycle_right_widget(1);
                return;
            case StandbyHitKind::RightSelectDot:
                cfg_.right_widget = static_cast<StandbyRightWidget>(std::clamp(it->index, 0, 4));
                persist_config_change();
                render_frame();
                return;
            case StandbyHitKind::ClockCycleStyle:
                cycle_clock_style();
                return;
            case StandbyHitKind::ClockOpenMedia:
                cfg_.active_screen = StandbyScreen::Media;
                persist_config_change();
                sync_timer_cadence();
                render_frame();
                return;
            case StandbyHitKind::PomoToggle:
            case StandbyHitKind::PomoReset: {
                StandbyActionEvent ev;
                ev.action = "pomo_cmd";
                ev.id = (it->kind == StandbyHitKind::PomoToggle) ? "toggle" : "reset";
                emit_action(ev);
                return;
            }
            case StandbyHitKind::TodoToggle: {
                StandbyActionEvent ev;
                ev.action = "todo_toggle";
                ev.id = it->id;
                emit_action(ev);
                return;
            }
            case StandbyHitKind::WaterAdd: {
                data_.water_ml += data_.water_cup_ml;
                StandbyActionEvent ev;
                ev.action = "water_add";
                ev.value = static_cast<double>(data_.water_cup_ml);
                emit_action(ev);
                render_frame();
                return;
            }
            case StandbyHitKind::PrayerToggle: {
                int idx = std::clamp(it->index, 0, 4);
                data_.prayer_completed_mask ^= static_cast<uint8_t>(1u << idx);
                StandbyActionEvent ev;
                ev.action = "prayer_toggle";
                ev.value = static_cast<double>(idx);
                emit_action(ev);
                render_frame();
                return;
            }
            case StandbyHitKind::MediaPrev:
            case StandbyHitKind::MediaPlayPause:
            case StandbyHitKind::MediaNext: {
                const char* cmd = (it->kind == StandbyHitKind::MediaPrev) ? "prev"
                    : (it->kind == StandbyHitKind::MediaNext ? "next" : "toggle");
                StandbyActionEvent ev;
                ev.action = "smtc_action";
                ev.id = cmd;
                emit_action(ev);
                return;
            }
            case StandbyHitKind::MediaSeekBar: {
                float rw = std::max(1.0f, it->rect.right - it->rect.left);
                float ratio = std::clamp((x_dip - it->rect.left) / rw, 0.0f, 1.0f);
                if (media_.duration_sec > 0.5) {
                    double sec = static_cast<double>(ratio) * media_.duration_sec;
                    media_.position_sec = sec;
                    user_scroll_until_ms_ = 0;
                    StandbyActionEvent ev;
                    ev.action = "smtc_seek";
                    ev.value = sec;
                    emit_action(ev);
                    step_tick();
                }
                return;
            }
            case StandbyHitKind::MediaSeekLine: {
                media_.position_sec = it->value;
                user_scroll_until_ms_ = 0;
                StandbyActionEvent ev;
                ev.action = "smtc_seek";
                ev.value = it->value;
                emit_action(ev);
                step_tick();
                return;
            }
            case StandbyHitKind::None:
                break;
        }
    }
}

void StandbyWindow::handle_wheel(float x_dip, float y_dip, int delta) {
    if (ctx_.close_on_activity) {
        if (GetTickCount64() - opened_ms_ >= 500) {
            request_close(true, "user_wheel");
        }
        return;
    }
    bump_hud();

    float dy = -static_cast<float>(delta) * (96.0f / 120.0f);
    if (cfg_.active_screen == StandbyScreen::Widgets) {
        uint64_t now = GetTickCount64();
        if (x_dip < width_dip_ * 0.5f) {
            int step = left_wheel_.consume(0.0f, dy, now);
            if (step != 0) cycle_left_widget(step);
        } else {
            int step = right_wheel_.consume(0.0f, dy, now);
            if (step != 0) cycle_right_widget(step);
        }
    } else if (cfg_.active_screen == StandbyScreen::Media && x_dip > width_dip_ * 0.40f) {
        lyrics_motion_.scroll_y.target = std::max(0.0f, lyrics_motion_.scroll_y.target + dy * 0.75f);
        user_scroll_until_ms_ = GetTickCount64() + 2600;
        sync_timer_cadence();
        render_frame();
    }
    (void)y_dip;
}

void StandbyWindow::handle_key_down(WPARAM vk) {
    if (ctx_.close_on_activity) {
        if (GetTickCount64() - opened_ms_ >= 500) {
            request_close(true, "user_key");
        }
        return;
    }
    if (vk == VK_ESCAPE) {
        request_close(true, "user_esc");
        return;
    }
    if (vk == VK_RIGHT) {
        cycle_screen(1);
        return;
    }
    if (vk == VK_LEFT) {
        cycle_screen(-1);
        return;
    }
    if (vk == 'N') {
        SYSTEMTIME st{};
        GetLocalTime(&st);
        bool cur_n = is_standby_night_active(cfg_.night_mode, static_cast<int>(st.wHour), night_override_);
        night_override_ = cur_n ? 0 : 1;
        bump_hud();
        render_frame();
        return;
    }
    if (vk == VK_SPACE) {
        StandbyActionEvent ev;
        ev.action = "smtc_action";
        ev.id = "toggle";
        emit_action(ev);
        bump_hud();
        return;
    }
    bump_hud();
}

LRESULT CALLBACK StandbyWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    StandbyWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<StandbyWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<StandbyWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

    return crash_guard_wndproc("StandbyWindow", hwnd, msg, wp, lp, [&]() -> LRESULT {
    switch (msg) {
        case kMsgStandbyVsyncTick:
            if (self->vsync_shared_) {
                self->vsync_shared_->posted.store(false, std::memory_order_release);
                if (self->vsync_shared_->active.load(std::memory_order_acquire)) {
                    self->step_tick();
                }
            }
            return 0;
        case WM_TIMER:
            if (wp == kTickTimerId) {
                self->step_tick();
                return 0;
            }
            if (wp == kHudHideTimerId) {
                KillTimer(hwnd, kHudHideTimerId);
                self->hud_visible_ = false;
                POINT cur_pt{};
                if (GetCursorPos(&cur_pt) && ScreenToClient(hwnd, &cur_pt)) {
                    self->last_mouse_pt_ = cur_pt;
                    self->has_last_mouse_pt_ = true;
                }
                if (GetCursorPos(&cur_pt)) {
                    RECT wrc{};
                    if (GetWindowRect(hwnd, &wrc) && PtInRect(&wrc, cur_pt)) {
                        SetCursor(nullptr);
                    }
                }
                self->sync_timer_cadence();
                return 0;
            }
            if (wp == kBurnInTimerId) {
                self->burn_in_step_ = (self->burn_in_step_ + 1) % 8;
                compute_standby_burn_in_offset(self->burn_in_step_, self->deep_eco_, self->burn_in_dx_, self->burn_in_dy_);
                self->render_frame();
                return 0;
            }
            break;
        case WM_MOUSEMOVE: {
            int px = GET_X_LPARAM(lp);
            int py = GET_Y_LPARAM(lp);
            if (self->ctx_.close_on_activity) {
                if (GetTickCount64() - self->opened_ms_ >= 850) {
                    if (!self->has_wake_anchor_) {
                        self->wake_anchor_ = POINT{ px, py };
                        self->has_wake_anchor_ = true;
                    } else {
                        float dx = static_cast<float>(px - self->wake_anchor_.x);
                        float dy = static_cast<float>(py - self->wake_anchor_.y);
                        if (std::hypot(dx, dy) > 12.0f) {
                            self->request_close(true, "user_mouse");
                            return 0;
                        }
                    }
                }
                return 0;
            }
            // Windows posts synthetic 0px WM_MOUSEMOVE whenever a sibling window updates SetWindowRgn
            // (e.g. Idle Notch resizing on lyric line changes) or desk speakers cause 1-3px optical jitter.
            // Require real pointer travel (>= 8px to wake hidden HUD, >= 6px to extend visible HUD).
            if (!self->has_last_mouse_pt_) {
                self->last_mouse_pt_ = POINT{ px, py };
                self->has_last_mouse_pt_ = true;
                self->hover_x_ = static_cast<float>(px) / self->dpr_;
                self->hover_y_ = static_cast<float>(py) / self->dpr_;
                return 0;
            }
            int mdx = px - self->last_mouse_pt_.x;
            int mdy = py - self->last_mouse_pt_.y;
            int dist2 = mdx * mdx + mdy * mdy;
            bool was_hud_visible = self->hud_visible_;
            if (!was_hud_visible) {
                if (dist2 < 64) { // < 8px: ignore synthetic WM_MOUSEMOVE & micro-jitter
                    return 0;
                }
                self->last_mouse_pt_ = POINT{ px, py };
                self->hover_x_ = static_cast<float>(px) / self->dpr_;
                self->hover_y_ = static_cast<float>(py) / self->dpr_;
                self->bump_hud();
            } else {
                if (dist2 == 0) {
                    return 0;
                }
                self->hover_x_ = static_cast<float>(px) / self->dpr_;
                self->hover_y_ = static_cast<float>(py) / self->dpr_;
                if (dist2 >= 36) { // >= 6px deliberate movement resets auto-hide timer
                    self->last_mouse_pt_ = POINT{ px, py };
                    self->bump_hud();
                }
            }

            int hk = -1;
            int hi = -1;
            std::string hid;
            for (auto it = self->hits_.rbegin(); it != self->hits_.rend(); ++it) {
                if (self->hover_x_ >= it->rect.left && self->hover_x_ <= it->rect.right
                    && self->hover_y_ >= it->rect.top && self->hover_y_ <= it->rect.bottom) {
                    hk = static_cast<int>(it->kind);
                    hi = it->index;
                    hid = it->id;
                    break;
                }
            }
            bool hover_changed = (hk != self->last_hover_kind_ || hi != self->last_hover_index_ || hid != self->last_hover_id_);
            self->last_hover_kind_ = hk;
            self->last_hover_index_ = hi;
            self->last_hover_id_ = std::move(hid);
            if (!was_hud_visible || hover_changed) {
                self->render_frame();
            }
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lp) == HTCLIENT) {
                bool hide_cursor = self->ctx_.close_on_activity || !self->hud_visible_;
                SetCursor(hide_cursor ? nullptr : LoadCursorW(nullptr, IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_LBUTTONDOWN: {
            float x = static_cast<float>(GET_X_LPARAM(lp)) / self->dpr_;
            float y = static_cast<float>(GET_Y_LPARAM(lp)) / self->dpr_;
            self->handle_click(x, y);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT pt{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            ScreenToClient(hwnd, &pt);
            self->handle_wheel(static_cast<float>(pt.x) / self->dpr_, static_cast<float>(pt.y) / self->dpr_, GET_WHEEL_DELTA_WPARAM(wp));
            return 0;
        }
        case WM_KEYDOWN:
            self->handle_key_down(wp);
            return 0;
        case kMsgStandbySmtc: {
            SmtcMediaSnapshot snap = self->own_smtc_.latest_snapshot();
            bool track_changed = (snap.title != self->media_.title || snap.artist != self->media_.artist);
            self->media_.has_media = snap.has_media;
            self->media_.title = snap.title;
            self->media_.artist = snap.artist;
            self->media_.album = snap.album;
            self->media_.album_art_path = snap.album_art_data_url;
            self->media_.app_source = snap.app_source;
            self->media_.duration_sec = snap.duration_sec;
            self->media_.position_sec = snap.position_sec;
            self->media_.is_playing = snap.is_playing;
            if (!snap.has_media || snap.title.empty()) {
                self->media_.lyrics.clear();
                self->media_.lyrics_loading = false;
                self->media_.lyrics_synced = false;
                self->media_.lyrics_instrumental = false;
                self->lyrics_motion_.scroll_initialized = false;
                self->widget_lyrics_init_ = false;
            } else if (track_changed) {
                self->media_.lyrics.clear();
                self->media_.lyrics_loading = true;
                self->lyrics_motion_.scroll_initialized = false;
                self->lyrics_motion_.prev_active_idx = -1;
                self->lyrics_motion_.curr_active_idx = -1;
                self->lyrics_motion_.line_trans_t = 1.0f;
                self->widget_lyrics_init_ = false;
                self->own_lyrics_.request_lyrics(snap.title, snap.artist, snap.duration_sec, "auto", false);
            }
            self->sync_timer_cadence();
            self->render_frame();
            return 0;
        }
        case kMsgStandbyLyrics: {
            FetchedLyricsResult res = self->own_lyrics_.take_latest_result();
            if (!res.track_key.empty()) {
                self->media_.lyrics_loading = false;
                self->media_.lyrics_synced = res.synced;
                self->media_.lyrics_instrumental = res.instrumental;
                self->media_.lyrics = std::move(res.lines);
                self->lyrics_motion_.scroll_initialized = false;
                self->lyrics_motion_.prev_active_idx = -1;
                self->lyrics_motion_.curr_active_idx = -1;
                self->lyrics_motion_.line_trans_t = 1.0f;
                self->widget_lyrics_init_ = false;
                self->sync_timer_cadence();
                self->render_frame();
            }
            return 0;
        }
        case WM_CLOSE:
            self->request_close(true, "wm_close");
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
    });
}

} // namespace gili
