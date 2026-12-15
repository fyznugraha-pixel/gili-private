#pragma once

#include "anim/easing.h"
#include "notch/notch_media_types.h"
#include "notch/notch_pomodoro_panel.h"
#include "notch/notch_prayer_types.h"
#include "notch/notch_quick_capture.h"
#include "notch/notch_types.h"
#include "notch/notch_water_types.h"

#include <d2d1_3.h>
#include <dwrite.h>

#include <cstdint>
#include <string>

namespace gili {

// Exact 1:1 idle variant priority tree from src/App.tsx:5400-5460
enum class NotchIdleMode {
    QuickTodo,
    QuickNote,
    PrayerToast,
    WaterToast,
    NotifGreeting,
    NotifHud,
    NotifBanner,
    PomoCompleteAlert,
    Compact,
    PomoIdle,
    LyricsIdle,
    MediaIdle,
    StandardIdle
};

enum class NotchIdleNotifKind {
    None,
    Greeting,
    Message,
    Clipboard,
    Device,
    Reminder,
    System,
    AiReady
};

struct NotchIdleNotifState {
    NotchIdleNotifKind kind = NotchIdleNotifKind::None;
    std::string notif_id;     // Sidecar notif id (e.g. "notif_12") for read/dismiss sync
    std::string app_name;     // e.g. "WhatsApp", "Clipboard", "Bluetooth"
    std::string aumid;        // Windows AppUserModelId for reliable app activation
    uint32_t windows_id = 0;  // WinRT UserNotification::Id for Action Center dismiss sync
    std::string title;        // Bold headline or sender
    std::string body;         // Subtitle / preview / status value
    bool is_night = false;    // For Greeting (indigo night vs amber day)
    bool compact_pill = false;// True for 48px single-row pills (clipboard/device/small)
    bool greeting_expanded = false; // 1:1 GreetingNotification.tsx stage 1 (compact 76px) -> stage 2 (expanded)
    float greeting_expand_t = 0.0f; // 0..1 smooth stage 2 slide/fade progress
    uint64_t greeting_stage2_ms = 0;
    uint64_t created_ms = 0;
    uint64_t expires_at_ms = 0;
    uint32_t duration_ms = 4200;

    bool has_banner_dismiss() const {
        return (kind == NotchIdleNotifKind::Message || kind == NotchIdleNotifKind::AiReady) && !compact_pill;
    }

    bool has_banner_open_app() const {
        return kind == NotchIdleNotifKind::Message && !compact_pill &&
            (!aumid.empty() || (!app_name.empty() && app_name != "Gili" && app_name != "Windows"));
    }
};

enum class NotchWaterToastKind {
    None,
    TimeToDrink,
    Logged,
    StreakThreatened,
    StreakIncreased
};

struct NotchWaterToastState {
    NotchWaterToastKind kind = NotchWaterToastKind::None;
    int logged_amount_ml = 250;
    uint64_t expires_at_ms = 0;
};

struct NotchPrayerToastState {
    bool active = false;
    bool is_prayer_time = false; // false = Pre-Reminder (448x68), true = Adzan Now (680x242)
    int prayer_index = 1;        // 0=Fajr..4=Isha
    int minutes_left = 5;
    std::string location_name = "Jakarta";
    uint64_t expires_at_ms = 0;
    float orbit_t = 0.72f;          // Normalized position [0..1] along the curved celestial orbit
    float orbit_elapsed_sec = 0.0f; // Elapsed seconds since alert opened for choreographed glide
};

struct NotchPomoAlertState {
    bool active = false;
    bool finished_focus = true;
    int next_duration_min = 5;
    int cycle_session = 2;
    int sessions_per_cycle = 4;
    int today_focus_min = 50;
    std::string task_title;
};

enum class NotchIdleOverlayHitZone {
    None,
    Body,
    MediaVisualizerToggle,
    WaterPrimaryBtn,
    WaterSecondaryBtn,
    PrayerPrimaryBtn,
    PrayerSecondaryBtn,
    PrayerMuteBtn,
    PrayerStripTab,
    PomoAlertSkipBtn,
    PomoAlertAcceptBtn,
    NotifOpenAppBtn,
    NotifDismissBtn,
    AiThinkingBadge
};

struct NotchIdleOverlayHitResult {
    NotchIdleOverlayHitZone zone = NotchIdleOverlayHitZone::None;
};

inline constexpr float kIdleLyricRowPitch = 16.5f;

struct NotchIdleOverlayInteraction {
    NotchIdleOverlayHitZone hovered = NotchIdleOverlayHitZone::None;
    int prev_lyric_line_idx = -1;
    int last_lyric_line_idx = -1;
    float lyric_fade_t = 1.0f;      // 0..1 transition progress
    SpringValue idle_lyric_scroll{}; // Pixel-space vertical scroll (active_idx * kIdleLyricRowPitch) for sub-0.02px settling
    bool idle_lyric_scroll_init = false;
    float lyric_marquee_sec = 0.0f; // ScrollingText smooth horizontal pan timer for long lines
    float lyric_loading_phase = 0.0f;
};

// Computes exact 1:1 React dimensions for any active idle mode (shared by spring targets & HRGN).
void compute_idle_mode_dimensions(
    NotchIdleMode mode,
    const NotchConfig& cfg,
    const NotchIdleState& idle,
    const NotchMediaState& media,
    const NotchIdleNotifState& notif,
    const NotchWaterToastState& water_toast,
    const NotchPrayerToastState& prayer_toast,
    IDWriteFactory* dwrite,
    float& out_w,
    float& out_h,
    float& out_rb,
    float& out_re,
    const NotchQuickCaptureState* quick_capture = nullptr
);

// Media Idle Pill (175-300x48) & Live Syllable Word-Fill Lyrics Idle Pill (160-560x44-48)
void draw_notch_media_idle_pill(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchConfig& cfg,
    const NotchMediaState& media,
    const NotchMediaInteraction& media_inter,
    ID2D1Bitmap1* cover_bitmap,
    bool is_light,
    float alpha,
    bool ai_thinking = false,
    float ai_thinking_phase = 0.0f
);

void draw_notch_lyrics_idle_pill(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchConfig& cfg,
    const NotchMediaState& media,
    const NotchMediaInteraction& media_inter,
    const NotchIdleOverlayInteraction& ov_inter,
    ID2D1Bitmap1* cover_bitmap,
    bool is_light,
    float alpha,
    bool ai_thinking = false,
    float ai_thinking_phase = 0.0f
);

// Pomodoro Idle Pill (280x40) & Session Complete Alert Card (520x112)
void draw_notch_pomo_idle_pill(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchConfig& cfg,
    const NotchPomoState& pomo,
    const std::string& focused_task,
    bool is_light,
    float alpha
);

void draw_notch_pomo_complete_alert(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchPomoAlertState& alert,
    const NotchIdleOverlayInteraction& inter,
    bool is_light,
    float alpha
);

// Uniform HUD Pill (250x48), Greeting Notification (52px), & Notification Banner (48/68/82px)
void draw_notch_uniform_hud_pill(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchHudState& hud,
    bool is_light,
    float alpha
);

void draw_notch_greeting_notif(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchIdleNotifState& notif,
    ID2D1Bitmap1* logo_video_bmp,
    bool is_light,
    float alpha
);

void draw_notch_idle_notif_banner(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchIdleNotifState& notif,
    bool is_light,
    float alpha,
    const NotchIdleOverlayInteraction* inter = nullptr
);

// Water Reminder Toasts (4 variants) & Prayer Reminder Toasts (Pre-Reminder 448x68 + Adzan Hero 680x242)
void draw_notch_water_toast(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchWaterToastState& toast,
    const NotchWaterState& water,
    const NotchIdleOverlayInteraction& inter,
    bool is_light,
    float alpha
);

void draw_notch_prayer_toast(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchPrayerToastState& toast,
    const NotchPrayerState& prayer,
    const NotchIdleOverlayInteraction& inter,
    bool is_light,
    float alpha
);

NotchIdleOverlayHitResult hit_test_notch_idle_overlay(
    NotchIdleMode mode,
    const D2D1_RECT_F& body_rect,
    const NotchWaterToastState& water_toast,
    const NotchPrayerToastState& prayer_toast,
    float x_dip,
    float y_dip,
    const NotchIdleNotifState* notif = nullptr,
    bool ai_thinking = false
);

} // namespace gili
