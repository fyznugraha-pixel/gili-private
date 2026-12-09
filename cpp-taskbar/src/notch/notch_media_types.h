#pragma once

#include "anim/easing.h"

#include <array>
#include <string>
#include <vector>

namespace gili {

struct NotchLyricWord {
    double time_sec = 0.0;
    double end_time_sec = 0.0; // <= 0 means infer from next word / line end
    std::string text;
};

struct NotchLyricLine {
    double time_sec = 0.0;
    std::string text;
    std::vector<NotchLyricWord> words;
    bool is_real_word_timing = false;
};

struct NotchLyricsProviderMeta {
    const char* id = "";
    const char* name = "";
    const char* badge = "";
};

enum class NotchWordGlowPhase {
    Future,
    Active,
    Past
};

struct NotchWordVisualAnim {
    NotchWordGlowPhase phase = NotchWordGlowPhase::Future;
    float color_t = 0.0f; // 0..1 (180ms ease-out from baseColor to fillColor)
    float glow_t = 0.0f;  // 0..1 (240ms ease-out: 0 future, 1.0 active, 0.24 past)
};

struct NotchQueueTrackItem {
    std::string title;
    std::string artist;
    std::string album_art_data_url;
};

struct NotchMediaState {
    bool has_media = false;
    std::string title;
    std::string artist;
    std::string album;
    std::string album_art_path; // Local file path or data:image/...;base64,... URL from live SMTC
    std::string app_source = "Spotify";
    double duration_sec = 0.0;
    double position_sec = 0.0;
    bool is_playing = false;
    int volume_pct = 72; // 0..100
    bool show_lyrics = true;
    bool miniplayer_open = false;
    bool lyrics_synced = true;
    bool lyrics_loading = false;
    bool lyrics_instrumental = false;
    double lyrics_offset_sec = 0.0;
    std::string selected_lyrics_provider = "auto";
    std::string active_lyrics_provider_id = "betterlyrics";
    std::string lyrics_provider = "Better Lyrics";
    bool provider_dropdown_open = false;
    std::vector<NotchLyricLine> lyrics;
    std::vector<std::string> queue_titles;
    std::vector<NotchQueueTrackItem> queue_history;
    int replaying_history_index = -1;
    std::array<float, 16> spectrum{};
};

enum class NotchMediaHitZone {
    None,
    ToggleLyrics,
    Prev,
    PlayPause,
    Next,
    ToggleMiniPlayer,
    SeekBar,
    VolumeBar,
    LyricLine,
    LyricsOffsetMinus,
    LyricsOffsetReset,
    LyricsOffsetPlus,
    LyricsProviderBtn,
    LyricsProviderItem,
    LyricsProviderBackdrop,
    LyricsRefreshBtn,
    LyricsShareBtn,
    LyricsFallbackChip,
    QueueOpenAppBtn,
    QueueHistoryItem,
    QueueHistoryOpenBtn
};

struct NotchMediaHitResult {
    NotchMediaHitZone zone = NotchMediaHitZone::None;
    int lyric_line_index = -1;
    int provider_item_index = -1;
    int queue_item_index = -1;
    float bar_ratio = 0.0f; // 0..1 for SeekBar / VolumeBar
};

struct NotchMediaInteraction {
    NotchMediaHitZone hovered = NotchMediaHitZone::None;
    int hovered_lyric_idx = -1;
    int hovered_provider_idx = -1;
    int hovered_queue_idx = -1;
    bool is_seeking = false;
    float seek_ratio = 0.0f;
    bool is_dragging_volume = false;
    SpringValue lyrics_scroll_y{};
    uint64_t user_scroll_until_ms = 0;
    bool scroll_initialized = false;
    int prev_active_lyric_idx = -1;
    int curr_active_lyric_idx = -1;
    float lyric_line_trans_t = 1.0f; // 0..1 over 300ms (LyricsView.tsx duration-300)
    float plain_lyrics_scroll_y = 0.0f;
    float queue_scroll_y = 0.0f;
    float viz_phase = 0.0f;
};

// Pure headless helpers (unit-tested in gili_taskbar_tests)
const std::array<NotchLyricsProviderMeta, 7>& notch_lyrics_providers_meta();
std::string format_lyrics_provider_badge(const NotchMediaState& media);
int find_active_lyric_line_index(const std::vector<NotchLyricLine>& lines, double time_sec);
float compute_syllable_word_progress(const NotchLyricWord& word, double fallback_end_sec, double time_sec);
NotchWordGlowPhase compute_word_glow_phase(const NotchLyricWord& word, double fallback_end_sec, double time_sec);
NotchWordVisualAnim compute_word_visual_anim(const NotchLyricWord& word, double fallback_end_sec, double time_sec);
NotchWordVisualAnim compute_line_glow_anim(double line_start_sec, double time_sec);
std::string format_media_mmss(double seconds);
void populate_demo_media_with_syllable_lyrics(NotchMediaState& out);

} // namespace gili
