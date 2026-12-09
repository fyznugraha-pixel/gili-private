#pragma once

#include "notch/notch_media_types.h"

#include <atomic>
#include <string>
#include <vector>

namespace gili {

struct FetchedLyricsResult {
    std::string track_key;
    std::string requested_provider_id = "auto";
    std::string provider_id;
    std::string provider_name;
    std::vector<NotchLyricLine> lines;
    bool synced = false;
    bool instrumental = false;
    bool found = false;
};

// 1:1 port of src/services/lyrics/index.ts & autoStrategy.ts:
// Supports "auto" (3-tier: Better Lyrics -> KuGou -> NetEase -> QQ Music -> Genius -> LRCLIB)
// and direct provider selection ("betterlyrics", "kugou", "netease", "lrclib", "qqmusic", "genius").
FetchedLyricsResult fetch_lyrics_via_providers(
    const std::string& track_key,
    const std::string& raw_title,
    const std::string& raw_artist,
    double duration_sec,
    const std::string& provider_id,
    const std::atomic<bool>& stop_flag
);

void abort_lyrics_http_requests(const std::atomic<bool>* stop_flag);

} // namespace gili
