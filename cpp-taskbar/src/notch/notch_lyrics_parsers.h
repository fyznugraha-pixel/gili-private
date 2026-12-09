#pragma once

#include "notch/notch_media_types.h"

#include <string>
#include <vector>

namespace gili {

// 1:1 port of src/services/lyrics/utils.ts + wordParsers.ts + krcParser.ts + betterLyricsProvider.ts
std::string clean_lyrics_title(const std::string& title);
std::string clean_lyrics_artist(const std::string& artist);
bool lyrics_is_same_track(const std::string& candidate_title, const std::string& wanted_title);
bool lyrics_is_dummy_line(const std::string& text);
bool lyrics_has_actual_content(const std::vector<NotchLyricLine>& lines);
bool lyrics_has_real_word_timing(const std::vector<NotchLyricLine>& lines);

std::vector<NotchLyricLine> parse_ttml_synced_lines(const std::string& ttml);
std::vector<NotchLyricLine> parse_lrc_synced_lines(const std::string& lrc);
std::vector<NotchLyricLine> parse_yrc_synced_lines(const std::string& yrc);
std::string decode_krc_payload_utf8(const std::string& base64_krc);
std::vector<NotchLyricLine> parse_krc_synced_lines(const std::string& krc_text);
std::vector<NotchLyricLine> parse_genius_html_lines(const std::string& html);

} // namespace gili
