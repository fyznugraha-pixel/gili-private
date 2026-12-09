#include "notch/notch_media_types.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gili {

const std::array<NotchLyricsProviderMeta, 7>& notch_lyrics_providers_meta() {
    static const std::array<NotchLyricsProviderMeta, 7> kProviders = {{
        { "auto", "Auto Fallback", "Auto" },
        { "betterlyrics", "Better Lyrics", "Better Lyrics" },
        { "kugou", "KuGou", "KuGou" },
        { "netease", "NetEase", "NetEase" },
        { "lrclib", "LRCLIB", "LRCLIB" },
        { "qqmusic", "QQ Music", "QQ Music" },
        { "genius", "Genius", "Genius" }
    }};
    return kProviders;
}

std::string format_lyrics_provider_badge(const NotchMediaState& media) {
    const auto& providers = notch_lyrics_providers_meta();
    if (media.selected_lyrics_provider == "auto") {
        if (!media.active_lyrics_provider_id.empty()) {
            for (const auto& p : providers) {
                if (media.active_lyrics_provider_id == p.id) {
                    return std::string("Auto: ") + p.badge;
                }
            }
        }
        return "Auto";
    }
    for (const auto& p : providers) {
        if (media.selected_lyrics_provider == p.id) {
            return p.badge;
        }
    }
    return "Auto";
}

int find_active_lyric_line_index(const std::vector<NotchLyricLine>& lines, double time_sec) {
    if (lines.empty()) return -1;
    int active = -1;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        if (time_sec >= lines[static_cast<size_t>(i)].time_sec - 0.04) {
            active = i;
        } else {
            break;
        }
    }
    return active < 0 ? 0 : active;
}

float compute_syllable_word_progress(const NotchLyricWord& word, double fallback_end_sec, double time_sec) {
    if (time_sec < word.time_sec) return 0.0f;
    double end_t = (word.end_time_sec > word.time_sec + 0.02)
        ? word.end_time_sec
        : std::max(word.time_sec + 0.08, fallback_end_sec);
    if (time_sec >= end_t) return 1.0f;
    double span = std::max(0.06, end_t - word.time_sec);
    return std::clamp(static_cast<float>((time_sec - word.time_sec) / span), 0.0f, 1.0f);
}

NotchWordGlowPhase compute_word_glow_phase(const NotchLyricWord& word, double fallback_end_sec, double time_sec) {
    // 1:1 WordFillLyricsLine.tsx getWordGlowPhase: discrete whole-word states (no mid-word clip sweep)
    if (time_sec < word.time_sec) return NotchWordGlowPhase::Future;
    double end_t = (word.end_time_sec > word.time_sec + 0.02)
        ? word.end_time_sec
        : std::max(word.time_sec + 0.06, fallback_end_sec);
    if (time_sec >= end_t) return NotchWordGlowPhase::Past;
    return NotchWordGlowPhase::Active;
}

NotchWordVisualAnim compute_word_visual_anim(const NotchLyricWord& word, double fallback_end_sec, double time_sec) {
    // 1:1 WordFillLyricsLine.tsx: color 180ms ease-out, text-shadow 240ms ease-out (active=1.0, past=0.24)
    auto ease_out_cubic = [](double x) -> float {
        double c = std::clamp(x, 0.0, 1.0);
        double inv = 1.0 - c;
        return static_cast<float>(1.0 - inv * inv * inv);
    };

    NotchWordVisualAnim out{};
    out.phase = compute_word_glow_phase(word, fallback_end_sec, time_sec);
    if (time_sec < word.time_sec) {
        return out;
    }

    double end_t = (word.end_time_sec > word.time_sec + 0.02)
        ? word.end_time_sec
        : std::max(word.time_sec + 0.06, fallback_end_sec);

    out.color_t = ease_out_cubic((time_sec - word.time_sec) / 0.18);
    if (time_sec < end_t) {
        out.glow_t = ease_out_cubic((time_sec - word.time_sec) / 0.24);
    } else {
        float peak = ease_out_cubic((end_t - word.time_sec) / 0.24);
        float settle = ease_out_cubic((time_sec - end_t) / 0.24);
        out.glow_t = peak + (0.24f - peak) * settle;
    }
    return out;
}

NotchWordVisualAnim compute_line_glow_anim(double line_start_sec, double time_sec) {
    auto ease_out_cubic = [](double x) -> float {
        double c = std::clamp(x, 0.0, 1.0);
        double inv = 1.0 - c;
        return static_cast<float>(1.0 - inv * inv * inv);
    };
    NotchWordVisualAnim out{};
    out.phase = NotchWordGlowPhase::Active;
    double dt = std::max(0.0, time_sec - line_start_sec);
    out.color_t = ease_out_cubic(dt / 0.18);
    out.glow_t = 0.60f * ease_out_cubic(dt / 0.24);
    return out;
}

std::string format_media_mmss(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0.0) seconds = 0.0;
    int total = static_cast<int>(std::floor(seconds));
    int mins = total / 60;
    int secs = total % 60;
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "%d:%02d", mins, secs);
    return std::string(buf);
}

void populate_demo_media_with_syllable_lyrics(NotchMediaState& out) {
    out.has_media = true;
    out.title = "Midnight City";
    out.artist = "M83";
    out.album = "Hurry Up, We're Dreaming";
    out.app_source = "Spotify";
    out.duration_sec = 42.0;
    out.position_sec = 1.45;
    out.is_playing = true;
    out.volume_pct = 74;
    out.show_lyrics = true;
    out.miniplayer_open = false;
    out.lyrics_synced = true;
    out.lyrics_loading = false;
    out.lyrics_instrumental = false;
    out.lyrics_offset_sec = 0.0;
    out.selected_lyrics_provider = "auto";
    out.active_lyrics_provider_id = "betterlyrics";
    out.lyrics_provider = "Better Lyrics";
    out.provider_dropdown_open = false;

    out.queue_titles = {
        "Midnight City — M83",
        "Wait — M83",
        "Intro — M83",
        "Outro — M83"
    };
    out.queue_history = {
        { "Wait", "M83", "" },
        { "Intro", "M83", "" },
        { "Outro", "M83", "" }
    };

    out.lyrics = {
        {
            0.0,
            "Waiting in a car, waiting for a ride in the dark",
            {
                { 0.0, 0.75, "Waiting" }, { 0.75, 1.05, "in" }, { 1.05, 1.30, "a" }, { 1.30, 2.05, "car," },
                { 2.15, 2.85, "waiting" }, { 2.85, 3.15, "for" }, { 3.15, 3.40, "a" }, { 3.40, 4.05, "ride" },
                { 4.05, 4.35, "in" }, { 4.35, 4.65, "the" }, { 4.65, 5.60, "dark" }
            },
            true
        },
        {
            5.8,
            "The night city grows, look and see her eyes",
            {
                { 5.8, 6.20, "The" }, { 6.20, 6.95, "night" }, { 6.95, 7.65, "city" }, { 7.65, 8.60, "grows," },
                { 8.75, 9.30, "look" }, { 9.30, 9.65, "and" }, { 9.65, 10.20, "see" }, { 10.20, 10.65, "her" },
                { 10.65, 11.70, "eyes" }
            },
            true
        },
        {
            12.0,
            "They glow like neon lights across the boulevard",
            {
                { 12.0, 12.45, "They" }, { 12.45, 13.10, "glow" }, { 13.10, 13.55, "like" }, { 13.55, 14.30, "neon" },
                { 14.30, 15.10, "lights" }, { 15.20, 15.95, "across" }, { 15.95, 16.30, "the" }, { 16.30, 17.80, "boulevard" }
            },
            true
        },
        {
            18.2,
            "Looking at the sky, feeling every beat come alive",
            {
                { 18.2, 18.95, "Looking" }, { 18.95, 19.30, "at" }, { 19.30, 19.65, "the" }, { 19.65, 20.60, "sky," },
                { 20.80, 21.55, "feeling" }, { 21.55, 22.25, "every" }, { 22.25, 22.90, "beat" },
                { 22.90, 23.45, "come" }, { 23.45, 24.60, "alive" }
            },
            true
        },
        {
            25.0,
            "The city is my church, it wraps me in its blinding twilight",
            {
                { 25.0, 25.40, "The" }, { 25.40, 26.05, "city" }, { 26.05, 26.40, "is" }, { 26.40, 26.85, "my" },
                { 26.85, 27.95, "church," }, { 28.10, 28.45, "it" }, { 28.45, 29.10, "wraps" },
                { 29.10, 29.55, "me" }, { 29.55, 30.00, "in" }, { 30.00, 31.60, "twilight" }
            },
            true
        },
        {
            32.0,
            "Driving through the mist until the morning light",
            {
                { 32.0, 32.85, "Driving" }, { 32.85, 33.45, "through" }, { 33.45, 33.80, "the" }, { 33.80, 34.80, "mist" },
                { 35.00, 35.75, "until" }, { 35.75, 36.15, "the" }, { 36.15, 37.10, "morning" }, { 37.10, 38.60, "light" }
            },
            true
        }
    };
}

} // namespace gili
