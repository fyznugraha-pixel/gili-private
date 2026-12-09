#pragma once

#include <array>
#include <d2d1_3.h>
#include <dwrite.h>
#include <string>
#include <vector>

namespace gili {

enum class NotchWaterSubView {
    Capsule,
    Streak,
    History,
    Settings
};

enum class NotchWaterSettingsTab {
    General = 0,
    Reminders = 1,
    StreakData = 2
};

struct NotchWaterSettings {
    int daily_target_ml = 2500;
    int default_cup_ml = 250;
    bool unit_oz = false;
    bool reminder_enabled = true;
    int interval_idx = 2; // 0:1h, 1:1.5h, 2:2h, 3:3h
    bool dnd_focus = true;
    int snooze_idx = 1; // 0:5m, 1:10m, 2:15m
    int streak_threshold_pct = 80; // 50..100
    bool auto_use_freeze = true;
};

struct NotchWaterRecord {
    int id = 0;
    int hour = 9;
    int minute = 0;
    int amount_ml = 250;
    bool is_manual = false;
};

struct NotchWaterState {
    NotchWaterSubView sub_view = NotchWaterSubView::Capsule;
    NotchWaterSettingsTab settings_tab = NotchWaterSettingsTab::General;
    NotchWaterSettings settings{};

    int current_streak = 0;
    int best_streak = 0;
    int freeze_count = 0;
    std::array<int, 7> week_ml = { 0, 0, 0, 0, 0, 0, 0 }; // Mon..Sun (last = today)
    std::vector<NotchWaterRecord> today_records;
    int next_record_id = 1;

    // History view state
    bool history_month_mode = false;
    bool history_show_logs = false;
    float history_logs_scroll_y = 0.0f;

    // Streak checkpoints horizontal scroll
    float streak_scroll_x = 0.0f;
    float streak_scroll_target_x = 0.0f;

    // Settings 2-step reset confirmation
    bool confirm_reset = false;

    // Smooth wave animation + slosh energy
    float wave_phase = 0.0f;
    float slosh_energy = 0.0f;
    float anim_percent = 0.0f;
};

enum class NotchWaterHitZone {
    None,
    // Capsule View
    WaterCapsule,
    StreakPill,
    ReminderTogglePill,
    CupMinusBtn,
    CupPlusBtn,
    DrinkBtn,
    OpenHistoryBtn,
    OpenSettingsBtn,
    // Sub-View common
    SubBackBtn,
    // Streak View
    StreakFlame,
    StreakScrollLeft,
    StreakScrollRight,
    // History View
    HistoryTabWeek,
    HistoryTabMonth,
    HistoryOpenSettingsBtn,
    HistoryDayBar,
    HistoryAddManualBtn,
    HistoryDeleteRecordBtn,
    // Settings View
    SettingsTabGeneral,
    SettingsTabReminders,
    SettingsTabStreak,
    SetTargetMinus,
    SetTargetPlus,
    SetCupPreset,       // index 0..3 (150, 250, 350, 500)
    SetUnitMl,
    SetUnitOz,
    SetReminderSwitch,
    SetIntervalPreset,  // index 0..3 (1h, 1.5h, 2h, 3h)
    SetDndFocusSwitch,
    SetSnoozePreset,    // index 0..2 (5m, 10m, 15m)
    SetThresholdSlider,
    SetFreezeSwitch,
    SetClearHistoryBtn,
    SetClearCancelBtn,
    SetClearConfirmBtn
};

struct NotchWaterHitResult {
    NotchWaterHitZone zone = NotchWaterHitZone::None;
    int index = -1;
    float slider_ratio = 0.0f;
};

struct NotchWaterInteraction {
    NotchWaterHitZone hovered = NotchWaterHitZone::None;
    int hovered_index = -1;
};

void populate_demo_water_state(NotchWaterState& st);
inline int water_today_total_ml(const NotchWaterState& st) {
    int sum = 0;
    for (const auto& r : st.today_records) sum += r.amount_ml;
    return sum;
}
int water_today_percent(const NotchWaterState& st);
void water_log_drink(NotchWaterState& st, int amount_ml, bool manual = false);
void water_adjust_cup(NotchWaterState& st, int delta_ml);
void water_adjust_target(NotchWaterState& st, int delta_ml);
void water_delete_record(NotchWaterState& st, int rec_id);
void water_reset_all(NotchWaterState& st);
bool water_step_animation(NotchWaterState& st, float dt);

// Main dispatcher (draws Capsule View or delegates to Sub-Views)
void draw_notch_water_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchWaterState& state,
    const NotchWaterInteraction& inter,
    bool is_light,
    float alpha
);

NotchWaterHitResult hit_test_notch_water_panel(
    const D2D1_RECT_F& content_rect,
    const NotchWaterState& state,
    float x_dip,
    float y_dip
);

// Sub-view implementations (in notch_water_subviews.cpp)
void draw_notch_water_subview(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchWaterState& state,
    const NotchWaterInteraction& inter,
    bool is_light,
    float alpha
);

NotchWaterHitResult hit_test_notch_water_subview(
    const D2D1_RECT_F& content_rect,
    const NotchWaterState& state,
    float x_dip,
    float y_dip
);

} // namespace gili
