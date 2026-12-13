#pragma once

#include <array>
#include <d2d1_3.h>
#include <dwrite.h>
#include <string>
#include <vector>

namespace gili {

enum class NotchPrayerId : int {
    Fajr = 0,
    Dhuhr = 1,
    Asr = 2,
    Maghrib = 3,
    Isha = 4
};

enum class NotchPrayerSubView {
    Main,
    Reminders,
    Location
};

struct NotchPrayerCity {
    std::string name;
    std::string admin;
    int offset_min = 0; // relative to Jakarta baseline for realistic schedule shift
};

struct NotchPrayerSettings {
    bool reminder_enabled = true;
    bool pre_reminder_enabled = false;
    int pre_reminder_minutes = 5; // 5, 10, 15
    bool also_at_adzan = true;
    int adzan_volume = 70; // 0..100
    std::array<bool, 5> enabled_prayers = { true, true, true, true, true };
    int calc_method_idx = 0; // 0: Kemenag RI, 1: MWL, 2: Makkah
};

struct NotchPrayerState {
    NotchPrayerSubView sub_view = NotchPrayerSubView::Main;
    NotchPrayerSettings settings{};

    std::string location_name = "Jakarta";
    bool is_custom_city = false;
    int city_offset_min = 0;
    std::string hijri_date = "16 Jumadil Akhir 1448";

    // Timings in minutes from midnight (0..1439)
    int imsak_min = 4 * 60 + 1;
    int sunrise_min = 5 * 60 + 31;
    std::array<int, 5> prayer_mins = {
        4 * 60 + 11,   // Fajr 04:11
        11 * 60 + 51,  // Dhuhr 11:51
        15 * 60 + 14,  // Asr 15:14
        17 * 60 + 58,  // Maghrib 17:58
        19 * 60 + 13   // Isha 19:13
    };
    std::array<bool, 5> completed = { false, false, false, false, false };

    // Audio preview + Location search state
    bool audio_preview_playing = false;
    std::string city_query;
    bool search_focused = false;
    float search_scroll_y = 0.0f;
};

struct NotchPrayerComputedStatus {
    int next_idx = 1; // 0..4
    bool is_tomorrow = false;
    int remaining_min = 90;
    float ring_fraction = 0.65f; // 0.06..0.98
    float day_progress_pct = 40.0f; // 0..100
    std::array<float, 5> milestone_pcts = { 0.0f, 50.0f, 72.0f, 92.0f, 100.0f };
    bool is_night = false;
    D2D1_COLOR_F celestial_color = D2D1::ColorF(0.984f, 0.749f, 0.141f, 1.0f);
    D2D1_COLOR_F celestial_glow = D2D1::ColorF(0.984f, 0.749f, 0.141f, 0.55f);
};

enum class NotchPrayerHitZone {
    None,
    // Custom Header Row
    HeaderPrevBtn,
    HeaderNotifBtn,
    HeaderLocationPill,
    HeaderTitleArea,
    HeaderRemindersPill,
    HeaderSettingsBtn,
    HeaderNextBtn,
    HeaderSubBackBtn,
    HeaderAllRemindersSwitch,
    HeaderCalcMethodBtn,    // index 0..2
    HeaderAutoGpsBtn,
    // Main View
    PrayerRowNotifBtn,      // index 0..4
    PrayerRowCompleteBtn,   // index 0..4
    // Reminders Sub-View
    RemPrayerSwitch,        // index 0..4
    RemPreBeforeBtn,        // index 0..3 (0, 5, 10, 15)
    RemAlsoAtAdzanSwitch,
    RemTestAlertBtn,
    RemPlayAudioBtn,
    RemVolumeSlider,
    RemCalcMethodBtn,       // index 0..2
    // Location Sub-View
    LocSearchBox,
    LocSearchClearBtn,
    LocCityItem             // index into preset or filtered cities
};

struct NotchPrayerHitResult {
    NotchPrayerHitZone zone = NotchPrayerHitZone::None;
    int index = -1;
    float slider_ratio = 0.0f;
};

struct NotchPrayerInteraction {
    NotchPrayerHitZone hovered = NotchPrayerHitZone::None;
    int hovered_index = -1;
    bool dragging_volume = false;
};

const std::vector<NotchPrayerCity>& prayer_preset_cities();
void populate_demo_prayer_state(NotchPrayerState& st);
std::string prayer_format_hhmm(int minutes_from_midnight);
std::string prayer_format_countdown(int remaining_minutes);
const wchar_t* prayer_display_name(int idx);
int prayer_enabled_count(const NotchPrayerState& st);
NotchPrayerComputedStatus prayer_compute_live_status(const NotchPrayerState& st);
void prayer_recompute_timings(NotchPrayerState& st, int city_offset_min);
void prayer_select_city(NotchPrayerState& st, const std::string& name, int offset_min, bool custom);
void prayer_toggle_completed(NotchPrayerState& st, int idx);
void prayer_toggle_single_notif(NotchPrayerState& st, int idx);
void prayer_toggle_all_reminders(NotchPrayerState& st);
void prayer_set_calc_method(NotchPrayerState& st, int method_idx);
std::vector<int> prayer_filtered_city_indices(const std::string& query);
float compute_prayer_volume_ratio(const D2D1_RECT_F& content_rect, float x_dip);

void draw_notch_prayer_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchPrayerState& state,
    const NotchPrayerInteraction& inter,
    bool has_prev,
    bool has_next,
    int unread_notifs,
    bool is_light,
    float alpha,
    bool show_settings_button = true
);

NotchPrayerHitResult hit_test_notch_prayer_panel(
    const D2D1_RECT_F& content_rect,
    const NotchPrayerState& state,
    float x_dip,
    float y_dip,
    bool show_settings_button = true
);

// Sub-views (in notch_prayer_subviews.cpp)
void draw_notch_prayer_subview(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchPrayerState& state,
    const NotchPrayerInteraction& inter,
    bool is_light,
    float alpha
);

NotchPrayerHitResult hit_test_notch_prayer_subview(
    const D2D1_RECT_F& body_rect,
    const NotchPrayerState& state,
    float x_dip,
    float y_dip
);

} // namespace gili
