#pragma once

#include "core/dock_modules.h"
#include "flyouts/flyout_types.h"
#include "flyouts/flyout_ui.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace gili {

struct PopoverTodoItem {
    std::string id;
    std::string text;
    bool done = false;
};

struct PopoverHabitItem {
    std::string id;
    std::string name;
    int streak = 0;
    bool done_today = false;
};

struct PopoverSnippetItem {
    std::string id;
    std::string title;
    std::string body;
};

struct PopoverAmbientTrack {
    std::string id;
    std::string label;
    bool active = false;
    float volume = 0.65f;
};

struct PopoverAiQuotaProvider {
    std::string id;
    std::string name;
    std::string short_code;
    std::string status; // "live" | "local_tokens" | "hook_ready" | "not_detected"
    std::string source;
    std::string primary_label;
    float primary_remaining_pct = -1.0f; // < 0 means unavailable
    std::string primary_reset_text;
    std::string secondary_label;
    float secondary_remaining_pct = -1.0f;
    std::string secondary_reset_text;
    float context_used_pct = -1.0f;
    uint64_t tokens_5h = 0;
    uint64_t tokens_today = 0;
    std::string model_name;
    bool hook_installed = false;
    bool hook_supported = false;
    bool enabled_in_bar = true;
    std::string detail_text;
};

struct PopoverEventItem {
    std::string time_str;
    std::string title;
    std::string location;
    bool done = false;
};

struct PopoverClassItem {
    std::string time;
    std::string subject;
    std::string room;
};

struct PopoverCalendarEntry {
    int year = 0;
    int month = 0;
    int day = 0;
    std::string date;
    std::string title;
    std::string kind; // "national" | "international" | "google"
    std::string time;
};

struct PopoverDriveInfo {
    std::string letter;
    uint64_t used_gb = 0;
    uint64_t total_gb = 1;
};

struct CatalogPopoverState {
    // Batch 1: Productivity & Habits (synced live from user storage — never hardcoded developer tasks)
    std::vector<PopoverEventItem> events;
    std::vector<PopoverTodoItem> todos;
    bool todo_filter_active_only = false;
    bool todo_show_completed = false;

    int pomo_mode = 0; // 0=Fokus, 1=Istirahat, 2=Panjang
    int pomo_focus_sec = 25 * 60;
    int pomo_short_sec = 5 * 60;
    int pomo_long_sec = 15 * 60;
    int pomo_seconds_left = 25 * 60;
    bool pomo_running = false;
    int pomo_sessions_done = 1;

    std::string quick_note = "Catatan cepat Gili OS...\nKetik langsung di sini.";
    bool note_caret_visible = true;

    std::vector<std::string> clipboard_items;
    std::string copied_feedback;

    int water_ml = 1250;
    int water_goal_ml = 2000;

    int mini_cal_year = 0;
    int mini_cal_month = 0;
    int mini_cal_selected_day = 0;
    int mini_cal_page = 0;
    int mini_cal_loaded_year = 0;
    int mini_cal_loaded_month = 0;
    std::string mini_cal_country_code = "ID";
    std::string mini_cal_country_name = "Indonesia";
    bool mini_cal_google_connected = false;
    bool mini_cal_loaded = false;
    std::vector<PopoverCalendarEntry> mini_cal_entries;

    std::vector<PopoverHabitItem> habits = {
        { "h1", "Minum 2L Air", 7, true },
        { "h2", "Olahraga 20 Menit", 4, false },
        { "h3", "Baca Buku 15 Menit", 12, true },
        { "h4", "Tidur Sebelum 23:00", 3, false },
    };

    // Batch 2: Utilities & Workflows
    std::string countdown_title;
    int countdown_year = 0;
    int countdown_month = 0;
    int countdown_day = 0;
    int countdown_view_year = 0;
    int countdown_view_month = 0;
    bool countdown_editing_title = false;
    bool countdown_caret_visible = true;

    int calc_tab = 0; // 0=Kalkulator, 1=Konverter
    std::string calc_display = "0";
    double calc_accum = 0.0;
    char calc_op = 0;
    bool calc_fresh = true;
    int conv_mode = 0; // 0=C->F, 1=km->mi, 2=kg->lb
    double conv_input = 25.0;

    std::vector<PopoverSnippetItem> snippets = {
        { "s1", "Email Balasan Cepat", "Terima kasih infonya, segera saya cek dan kabari kembali." },
        { "s2", "Format Tanggal ISO", "2026-12-05" },
        { "s3", "Alamat Meeting", "https://meet.google.com/gili-daily" },
    };

    std::vector<std::string> drop_files;
    std::vector<PopoverClassItem> classes;
    bool class_adding = false;
    int class_scroll = 0;
    int class_active_field = 0; // 0=subject, 1=time, 2=room
    std::string class_input_subject;
    std::string class_input_time;
    std::string class_input_room;
    bool class_caret_visible = true;
    uint64_t temp_cleaned_until_ms = 0;

    // Batch 3: System & Hardware
    int active_desktop = 0;
    int total_desktops = 4;
    bool focus_dnd = false;
    int focus_minutes = 25;
    int focus_seconds_left = 25 * 60;
    bool focus_running = false;
    bool hotspot_on = false;
    bool vpn_on = false;
    bool mic_muted = false;
    std::vector<PopoverDriveInfo> drives;

    // Batch 4 & 5: Media, Lifestyle & Wellness
    int quote_index = 0;
    std::vector<PopoverAmbientTrack> ambient_tracks = {
        { "rain", "Hujan Deras", false, 0.70f },
        { "cafe", "Suasana Kafe", false, 0.55f },
        { "waves", "Ombak Pantai", false, 0.60f },
        { "forest", "Hutan Pagi", false, 0.50f },
    };
    int mood_index = 1; // 0..4
    std::string mood_date;
    int eye_seconds_left = 20 * 60;
    bool eye_running = false;
    bool eye_on_break = false;

    // AI Quota (Claude, Antigravity, Codex)
    std::vector<PopoverAiQuotaProvider> ai_quota_providers = {
        { "claude", "Claude", "CL", "hook_ready", "none", "5 Jam", -1.0f, "", "7 Hari", -1.0f, "", -1.0f, 0, 0, "", false, true, true, "Pasang Hook untuk % kuota" },
        { "antigravity", "Antigravity", "AG", "hook_ready", "none", "5 Jam", -1.0f, "", "Mingguan", -1.0f, "", -1.0f, 0, 0, "", false, true, true, "Pasang Hook untuk % kuota" },
        { "codex", "Codex", "CX", "hook_ready", "session_log", "5 Jam", -1.0f, "", "7 Hari", -1.0f, "", -1.0f, 0, 0, "", true, false, true, "Auto-baca sesi Codex" },
    };
    std::string ai_quota_summary = "AI Quota";

    // Live snapshots + spectrum + audio sessions mirrored from Dock/Rust
    std::string active_module_view = "compact";
    std::unordered_map<std::string, ModuleSnapshot> live_snapshots;
    AudioSpectrumState spectrum{};
    std::vector<AudioSessionData> audio_sessions;
    std::vector<AudioEndpointData> audio_endpoints;
    std::vector<AudioEndpointData> input_endpoints;
    std::vector<float> gpu_history;
    float master_volume = 0.72f;
    bool master_muted = false;
    float mic_volume = 0.80f;
};

using PopoverActionFn = std::function<void(const FlyoutActionEvent&)>;
using PopoverSnapshotEmitFn = std::function<void(const ModuleSnapshot&)>;
using PopoverCloseFn = std::function<void()>;

// Shared popover UI helpers (popover_common.cpp)
ModuleSnapshot popover_build_mixer_snapshot(
    float master_volume,
    bool master_muted,
    const std::vector<AudioSessionData>& sessions
);
void popover_copy_to_clipboard(const std::string& utf8_text);
std::string popover_read_system_clipboard();
void popover_draw_ring_gauge(
    FlyoutDrawCtx& ctx,
    float cx,
    float cy,
    float radius,
    float stroke_w,
    float ratio_0_1,
    D2D1_COLOR_F col
);
void popover_open_uri(const std::string& uri_or_path);
void popover_draw_header(
    FlyoutDrawCtx& ctx,
    const std::string& title,
    const std::string& badge_text,
    D2D1_COLOR_F accent_col
);
void popover_draw_view_switcher(
    const std::string& canonical_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act
);
void popover_draw_accent_btn(
    FlyoutDrawCtx& ctx,
    const RectF& r,
    const std::string& label,
    D2D1_COLOR_F fill_col,
    bool hovered,
    bool pressed,
    float rad = 10.0f
);
void popover_draw_progress_bar(
    FlyoutDrawCtx& ctx,
    const D2D1_RECT_F& r,
    float ratio_0_1,
    D2D1_COLOR_F fill_col
);
struct PopoverCountdownInfo {
    int diff_days = 0;
    int rem_days = 0;
    int rem_hours = 0;
    int rem_mins = 0;
    int rem_secs = 0;
    float progress = 0.5f;
};
void popover_ensure_countdown_defaults(CatalogPopoverState& st);
void popover_set_countdown_offset_days(CatalogPopoverState& st, int offset_days);
PopoverCountdownInfo popover_compute_countdown_info(int target_year, int target_month, int target_day);
ModuleSnapshot popover_build_countdown_snapshot(const CatalogPopoverState& st);
float compute_countdown_popover_height(const CatalogPopoverState& st);

std::string popover_format_mmss(int total_sec);
const ModuleSnapshot* popover_find_live(const CatalogPopoverState& st, const std::string& canonical_id);
void popover_draw_media_cover_art(
    FlyoutDrawCtx& ctx,
    const D2D1_RECT_F& r,
    float radius,
    const std::string& cache_key,
    const std::string& thumbnail_data_url
);
// kind: 0=prev, 1=play, 2=pause, 3=next
void popover_draw_media_transport_glyph(
    FlyoutDrawCtx& ctx,
    float cx,
    float cy,
    float size_px,
    int kind,
    D2D1_COLOR_F col
);
// kind: 0=sunny, 1=partly_cloudy, 2=rain_drizzle
void popover_draw_weather_art(
    FlyoutDrawCtx& ctx,
    float cx,
    float cy,
    float size_px,
    int kind
);

// Modular batch renderers (8 modules each)
float draw_popover_batch_1(
    const std::string& mod_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act,
    const PopoverSnapshotEmitFn& emit_snap,
    const PopoverCloseFn& close_fn
);
float draw_popover_batch_2(
    const std::string& mod_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act,
    const PopoverSnapshotEmitFn& emit_snap,
    const PopoverCloseFn& close_fn
);
float draw_popover_batch_3(
    const std::string& mod_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act,
    const PopoverSnapshotEmitFn& emit_snap,
    const PopoverCloseFn& close_fn
);
float draw_popover_batch_4(
    const std::string& mod_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act,
    const PopoverSnapshotEmitFn& emit_snap,
    const PopoverCloseFn& close_fn
);
float draw_popover_batch_5(
    const std::string& mod_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act,
    const PopoverSnapshotEmitFn& emit_snap,
    const PopoverCloseFn& close_fn
);

// Central router + 1-second ticker + default sizes
void get_catalog_popover_size(const std::string& canonical_id, float& out_w, float& out_h);
float compute_mini_calendar_popover_height(const CatalogPopoverState& st);
int mini_calendar_total_pages(const CatalogPopoverState& st);
ModuleSnapshot popover_build_class_schedule_snapshot(const CatalogPopoverState& st);
float compute_class_schedule_popover_height(const CatalogPopoverState& st);
bool popover_commit_class_input(CatalogPopoverState& st);
void get_catalog_popover_size_for_state(
    const std::string& canonical_id,
    const CatalogPopoverState& st,
    float& out_w,
    float& out_h
);
float draw_catalog_module_popover(
    const std::string& raw_module_id,
    FlyoutDrawCtx& ctx,
    CatalogPopoverState& st,
    std::vector<FlyoutHitControl>& ctrls,
    const PopoverActionFn& emit_act,
    const PopoverSnapshotEmitFn& emit_snap,
    const PopoverCloseFn& close_fn
);
bool has_active_popover_timers(const CatalogPopoverState& st);
bool tick_catalog_popover_timers(
    CatalogPopoverState& st,
    const PopoverSnapshotEmitFn& emit_snap,
    bool piped_mode = false,
    const PopoverActionFn& emit_act = nullptr
);

} // namespace gili
