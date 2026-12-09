#include "notch/notch_lyrics_parsers.h"
#include "notch/notch_lyrics_inflate.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <sstream>

namespace gili {

namespace {

std::string trim_copy(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string to_lower_ascii(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

std::string strip_utf8_bom(std::string s) {
    if (s.size() >= 3 &&
        static_cast<unsigned char>(s[0]) == 0xEF &&
        static_cast<unsigned char>(s[1]) == 0xBB &&
        static_cast<unsigned char>(s[2]) == 0xBF) {
        s.erase(0, 3);
    }
    return s;
}

std::string unescape_html_xml_entities(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '&') {
            if (in.compare(i, 5, "&amp;") == 0) { out.push_back('&'); i += 4; continue; }
            if (in.compare(i, 4, "&lt;") == 0) { out.push_back('<'); i += 3; continue; }
            if (in.compare(i, 4, "&gt;") == 0) { out.push_back('>'); i += 3; continue; }
            if (in.compare(i, 6, "&quot;") == 0) { out.push_back('"'); i += 5; continue; }
            if (in.compare(i, 6, "&apos;") == 0) { out.push_back('\''); i += 5; continue; }
            if (in.compare(i, 5, "&#39;") == 0) { out.push_back('\''); i += 4; continue; }
            if (in.compare(i, 6, "&#x27;") == 0) { out.push_back('\''); i += 5; continue; }
        }
        out.push_back(in[i]);
    }
    return out;
}

std::string normalize_match_key(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (c >= 'A' && c <= 'Z') out.push_back(static_cast<char>(c - 'A' + 'a'));
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out.push_back(static_cast<char>(c));
        else if (c >= 0x80) out.push_back(static_cast<char>(c));
    }
    return out;
}

bool contains_ci_word(const std::string& haystack_lower, const char* kw) {
    size_t klen = std::char_traits<char>::length(kw);
    size_t pos = 0;
    while ((pos = haystack_lower.find(kw, pos)) != std::string::npos) {
        bool left_ok = (pos == 0 || !std::isalnum(static_cast<unsigned char>(haystack_lower[pos - 1])));
        bool right_ok = (pos + klen >= haystack_lower.size() ||
                         !std::isalnum(static_cast<unsigned char>(haystack_lower[pos + klen])));
        if (left_ok && right_ok) return true;
        pos += klen;
    }
    return false;
}

double parse_ttml_time(const std::string& s) {
    std::string t = trim_copy(s);
    if (t.empty()) return -1.0;
    if (t.back() == 's') {
        try { return std::stod(t.substr(0, t.size() - 1)); } catch (...) { return -1.0; }
    }
    double parts[3] = { 0, 0, 0 };
    int count = 0;
    size_t start = 0;
    while (count < 3 && start <= t.size()) {
        size_t colon = t.find(':', start);
        std::string tok = (colon == std::string::npos) ? t.substr(start) : t.substr(start, colon - start);
        try { parts[count++] = std::stod(tok); } catch (...) { return -1.0; }
        if (colon == std::string::npos) break;
        start = colon + 1;
    }
    if (count == 3) return parts[0] * 3600.0 + parts[1] * 60.0 + parts[2];
    if (count == 2) return parts[0] * 60.0 + parts[1];
    if (count == 1) return parts[0];
    return -1.0;
}

std::string extract_xml_attr(const std::string& tag, const std::string& name) {
    std::string needle = name + "=\"";
    size_t p = tag.find(needle);
    if (p == std::string::npos) return {};
    size_t val_start = p + needle.size();
    size_t val_end = tag.find('"', val_start);
    if (val_end == std::string::npos) return {};
    return tag.substr(val_start, val_end - val_start);
}

bool parse_lrc_clock_str(const std::string& tag, double& out_sec) {
    size_t colon = tag.find(':');
    if (colon == std::string::npos || colon == 0 || colon > 3) return false;
    for (size_t i = 0; i < colon; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(tag[i]))) return false;
    }
    std::string rest = tag.substr(colon + 1);
    if (rest.size() < 2 || !std::isdigit(static_cast<unsigned char>(rest[0])) || !std::isdigit(static_cast<unsigned char>(rest[1]))) {
        return false;
    }
    int mins = 0;
    int secs = 0;
    double frac = 0.0;
    try {
        mins = std::stoi(tag.substr(0, colon));
        secs = std::stoi(rest.substr(0, 2));
        if (rest.size() > 3 && (rest[2] == '.' || rest[2] == ':')) {
            std::string fstr = rest.substr(3);
            if (!fstr.empty()) {
                int fval = std::stoi(fstr);
                if (fstr.size() == 1) frac = fval / 10.0;
                else if (fstr.size() == 2) frac = fval / 100.0;
                else frac = fval / 1000.0;
            }
        }
    } catch (...) {
        return false;
    }
    out_sec = static_cast<double>(mins) * 60.0 + static_cast<double>(secs) + frac;
    return true;
}

// Normalizes word token spacing cleanly (joining syllables when no space separates them, preserving clean words)
std::vector<NotchLyricWord> normalize_word_tokens(const std::vector<NotchLyricWord>& raw_tokens) {
    std::vector<NotchLyricWord> out;
    out.reserve(raw_tokens.size());
    for (const auto& tok : raw_tokens) {
        bool has_leading_ws = (!tok.text.empty() && std::isspace(static_cast<unsigned char>(tok.text.front())));
        bool has_trailing_ws = (!tok.text.empty() && std::isspace(static_cast<unsigned char>(tok.text.back())));
        std::string core = trim_copy(tok.text);
        if (core.empty()) {
            if (!out.empty() && !out.back().text.empty() && out.back().text.back() != ' ') {
                out.back().text.push_back(' ');
            }
            continue;
        }
        if (has_leading_ws && !out.empty() && !out.back().text.empty() && out.back().text.back() != ' ') {
            out.back().text.push_back(' ');
        }
        double prev_t = out.empty() ? 0.0 : out.back().time_sec;
        double start_t = std::max(prev_t, tok.time_sec);
        double end_t = (tok.end_time_sec > 0.0) ? std::max(start_t, tok.end_time_sec) : 0.0;
        out.push_back(NotchLyricWord{ start_t, end_t, has_trailing_ws ? (core + " ") : core });
    }
    if (!out.empty()) {
        while (!out.back().text.empty() && out.back().text.back() == ' ') {
            out.back().text.pop_back();
        }
    }
    for (size_t i = 0; i + 1 < out.size(); ++i) {
        if (out[i].end_time_sec <= 0.0) {
            out[i].end_time_sec = std::max(out[i].time_sec, out[i + 1].time_sec);
        }
    }
    return out;
}

// Merges sub-word syllable spans without separating spaces into clean whole words (so discrete whole-word highlight stays clean)
std::vector<NotchLyricWord> merge_syllables_into_whole_words(const std::vector<NotchLyricWord>& tokens) {
    std::vector<NotchLyricWord> merged;
    merged.reserve(tokens.size());
    bool start_new = true;
    for (const auto& tok : tokens) {
        bool ends_with_space = (!tok.text.empty() && tok.text.back() == ' ');
        std::string clean = trim_copy(tok.text);
        if (clean.empty()) {
            start_new = true;
            continue;
        }
        if (start_new || merged.empty()) {
            merged.push_back(NotchLyricWord{ tok.time_sec, tok.end_time_sec, clean });
        } else {
            merged.back().text += clean;
            if (tok.end_time_sec > merged.back().end_time_sec) {
                merged.back().end_time_sec = tok.end_time_sec;
            }
        }
        start_new = ends_with_space;
    }
    return merged;
}

std::string join_words_text(const std::vector<NotchLyricWord>& words) {
    std::string out;
    for (size_t i = 0; i < words.size(); ++i) {
        if (i > 0) out.push_back(' ');
        out += words[i].text;
    }
    return trim_copy(out);
}

bool parse_enhanced_lrc_words(const std::string& body, double line_time, std::string& clean_text, std::vector<NotchLyricWord>& out_words) {
    out_words.clear();
    struct Tag { size_t start; size_t end; double time; };
    std::vector<Tag> tags;
    size_t pos = 0;
    while ((pos = body.find('<', pos)) != std::string::npos) {
        size_t close = body.find('>', pos + 1);
        if (close == std::string::npos) break;
        double t = 0.0;
        if (parse_lrc_clock_str(body.substr(pos + 1, close - pos - 1), t)) {
            tags.push_back(Tag{ pos, close + 1, t });
        }
        pos = close + 1;
    }
    if (tags.empty()) {
        clean_text = trim_copy(body);
        return false;
    }

    std::vector<NotchLyricWord> raw;
    if (tags[0].start > 0) {
        std::string prefix = body.substr(0, tags[0].start);
        if (!trim_copy(prefix).empty()) {
            raw.push_back(NotchLyricWord{ line_time, tags[0].time, prefix });
        }
    }
    for (size_t i = 0; i < tags.size(); ++i) {
        size_t seg_end = (i + 1 < tags.size()) ? tags[i + 1].start : body.size();
        std::string seg = body.substr(tags[i].end, seg_end - tags[i].end);
        if (seg.empty()) {
            if (!raw.empty()) raw.back().end_time_sec = std::max(raw.back().time_sec, tags[i].time);
            continue;
        }
        raw.push_back(NotchLyricWord{ tags[i].time, 0.0, seg });
    }
    auto norm = normalize_word_tokens(raw);
    out_words = merge_syllables_into_whole_words(norm);
    clean_text = join_words_text(out_words);
    return !out_words.empty();
}

} // namespace

std::string clean_lyrics_title(const std::string& title) {
    if (title.empty()) return {};
    std::string out = title;

    static constexpr const char* kBracketNoise[] = {
        "feat", "ft", "official", "audio", "video", "lyric", "lyrics",
        "visualizer", "mv", "performance", "special clip", "color coded",
        "remix", "version", "remastered", "deluxe", "live", "explicit", "4k", "hd"
    };

    // Strip parenthesized / bracketed noise segments
    for (int pass = 0; pass < 4; ++pass) {
        bool stripped = false;
        for (size_t i = 0; i < out.size(); ++i) {
            char open = out[i];
            if (open != '(' && open != '[') continue;
            char close = (open == '(') ? ')' : ']';
            size_t j = out.find(close, i + 1);
            if (j == std::string::npos) continue;
            std::string inner_l = to_lower_ascii(out.substr(i + 1, j - i - 1));
            bool noise = false;
            for (const char* kw : kBracketNoise) {
                if (contains_ci_word(inner_l, kw)) { noise = true; break; }
            }
            if (noise) {
                out.erase(i, j - i + 1);
                stripped = true;
                break;
            }
        }
        if (!stripped) break;
    }

    // Strip " | ..." suffix
    if (size_t pipe = out.find('|'); pipe != std::string::npos) {
        out.erase(pipe);
    }
    // Strip " - Official ..." / " - Remastered ..." / " - Live ..."
    std::string lower = to_lower_ascii(out);
    static constexpr const char* kDashNoise[] = {
        " - official", " - lyric video", " - music video", " - visualizer",
        " - remastered", " - deluxe", " - live", " feat.", " feat ", " ft.", " ft ", " featuring "
    };
    for (const char* pat : kDashNoise) {
        if (size_t p = lower.find(pat); p != std::string::npos) {
            out.erase(p);
            lower = to_lower_ascii(out);
        }
    }
    return trim_copy(out);
}

std::string clean_lyrics_artist(const std::string& artist) {
    if (artist.empty()) return {};
    std::string trimmed = trim_copy(artist);
    std::string lower = to_lower_ascii(trimmed);
    static constexpr const char* kBrowsers[] = {
        "brave", "brave browser", "google chrome", "chrome",
        "microsoft edge", "edge", "firefox", "mozilla firefox",
        "opera", "vivaldi", "zen browser", "youtube"
    };
    for (const char* b : kBrowsers) {
        if (lower == b) return {};
    }
    if (lower.size() > 8 && lower.rfind(" - topic") == lower.size() - 8) {
        trimmed.erase(trimmed.size() - 8);
    }
    lower = to_lower_ascii(trimmed);
    if (lower.size() > 4 && lower.rfind("vevo") == lower.size() - 4) {
        trimmed.erase(trimmed.size() - 4);
    }
    return trim_copy(trimmed);
}

bool lyrics_is_same_track(const std::string& candidate_title, const std::string& wanted_title) {
    if (candidate_title.empty() || wanted_title.empty()) return true;
    std::string ca = clean_lyrics_title(candidate_title);
    std::string cb = clean_lyrics_title(wanted_title);
    std::string a = normalize_match_key(ca.empty() ? candidate_title : ca);
    std::string b = normalize_match_key(cb.empty() ? wanted_title : cb);
    if (a.empty() || b.empty()) return true;
    return (a.find(b) != std::string::npos) || (b.find(a) != std::string::npos);
}

bool lyrics_is_dummy_line(const std::string& text) {
    std::string trimmed = trim_copy(text);
    if (trimmed.size() < 2) return true;
    std::string lower = to_lower_ascii(trimmed);
    static constexpr const char* kDummyPrefixes[] = {
        "instrumental", "no lyrics", "written by", "composed by",
        "arranged by", "lyrics by", "produced by", "mixed by",
        "mastered by", "vocals by",
        "\xE7\xBA\xAF\xE9\x9F\xB3\xE4\xB9\x90",             // 纯音乐
        "\xE6\x9A\x82\xE6\x97\xA0\xE6\xAD\x8C\xE8\xAF\x8D", // 暂无歌词
        "\xE6\xB2\xA1\xE6\x9C\x89\xE6\xAD\x8C\xE8\xAF\x8D", // 没有歌词
        "\xE4\xBD\x9C\xE8\xAF\x8D",                         // 作词
        "\xE4\xBD\x9C\xE6\x9B\xB2",                         // 作曲
        "\xE7\xBC\x96\xE6\x9B\xB2",                         // 编曲
        "\xE5\x88\xB6\xE4\xBD\x9C\xE4\xBA\xBA"              // 制作人
    };
    for (const char* p : kDummyPrefixes) {
        size_t n = std::char_traits<char>::length(p);
        if (lower.compare(0, n, p) == 0 || trimmed.compare(0, n, p) == 0) {
            return true;
        }
    }
    return false;
}

bool lyrics_has_actual_content(const std::vector<NotchLyricLine>& lines) {
    int meaningful = 0;
    for (const auto& l : lines) {
        if (!lyrics_is_dummy_line(l.text)) {
            if (++meaningful >= 2) return true;
        }
    }
    return false;
}

bool lyrics_has_real_word_timing(const std::vector<NotchLyricLine>& lines) {
    int count = 0;
    for (const auto& l : lines) {
        if (l.is_real_word_timing && !l.words.empty()) {
            if (++count >= 2) return true;
        }
    }
    return false;
}

std::vector<NotchLyricLine> parse_ttml_synced_lines(const std::string& ttml) {
    std::vector<NotchLyricLine> lines;
    size_t pos = 0;
    while ((pos = ttml.find("<p", pos)) != std::string::npos) {
        if (pos + 2 < ttml.size() && !std::isspace(static_cast<unsigned char>(ttml[pos + 2])) && ttml[pos + 2] != '>') {
            pos += 2;
            continue;
        }
        size_t tag_end = ttml.find('>', pos);
        if (tag_end == std::string::npos) break;
        size_t close_p = ttml.find("</p>", tag_end);
        if (close_p == std::string::npos) break;

        std::string open_tag = ttml.substr(pos, tag_end - pos + 1);
        double p_begin = parse_ttml_time(extract_xml_attr(open_tag, "begin"));
        std::string inner = ttml.substr(tag_end + 1, close_p - (tag_end + 1));

        NotchLyricLine line{};
        line.time_sec = p_begin >= 0.0 ? p_begin : 0.0;

        // Parse real syllable/word <span> tags inside <p> (preserving whitespace between spans!)
        std::vector<NotchLyricWord> raw_tokens;
        size_t sp = 0;
        size_t last_close_end = 0;
        while ((sp = inner.find("<span", sp)) != std::string::npos) {
            size_t st_end = inner.find('>', sp);
            if (st_end == std::string::npos) break;
            size_t sp_close = inner.find("</span>", st_end);
            if (sp_close == std::string::npos) break;

            std::string span_tag = inner.substr(sp, st_end - sp + 1);
            // Skip background vocal / translation metadata spans without timing
            std::string role = extract_xml_attr(span_tag, "ttm:role");
            if (role == "x-translation" || role == "x-roman") {
                sp = sp_close + 7;
                last_close_end = sp;
                continue;
            }
            double w_begin = parse_ttml_time(extract_xml_attr(span_tag, "begin"));
            double w_end = parse_ttml_time(extract_xml_attr(span_tag, "end"));
            std::string raw_w = unescape_html_xml_entities(inner.substr(st_end + 1, sp_close - (st_end + 1)));

            // Check whether whitespace exists in source XML between previous </span> and this <span>
            bool sep_before = false;
            if (!raw_tokens.empty() && sp > last_close_end) {
                std::string between = inner.substr(last_close_end, sp - last_close_end);
                for (char c : between) {
                    if (std::isspace(static_cast<unsigned char>(c))) { sep_before = true; break; }
                }
            }
            if (!trim_copy(raw_w).empty() && w_begin >= 0.0) {
                if (sep_before && !raw_tokens.empty() && !raw_tokens.back().text.empty() && raw_tokens.back().text.back() != ' ') {
                    raw_tokens.back().text.push_back(' ');
                }
                raw_tokens.push_back(NotchLyricWord{ w_begin, w_end > w_begin ? w_end : 0.0, raw_w });
                if (p_begin < 0.0 && raw_tokens.size() == 1) line.time_sec = w_begin;
            }
            sp = sp_close + 7;
            last_close_end = sp;
        }

        if (!raw_tokens.empty()) {
            auto norm = normalize_word_tokens(raw_tokens);
            line.words = merge_syllables_into_whole_words(norm);
            line.text = join_words_text(line.words);
            line.is_real_word_timing = !line.words.empty();
        } else {
            // Line-timed TTML only: DO NOT fabricate synthetic word timings!
            std::string plain;
            bool in_tag = false;
            for (char c : inner) {
                if (c == '<') in_tag = true;
                else if (c == '>') in_tag = false;
                else if (!in_tag) plain.push_back(c);
            }
            line.text = trim_copy(unescape_html_xml_entities(plain));
            line.is_real_word_timing = false;
        }

        if (!line.text.empty() && (p_begin >= 0.0 || !line.words.empty()) && !lyrics_is_dummy_line(line.text)) {
            lines.push_back(std::move(line));
        }
        pos = close_p + 4;
    }

    std::sort(lines.begin(), lines.end(), [](const NotchLyricLine& a, const NotchLyricLine& b) {
        return a.time_sec < b.time_sec;
    });
    return lines;
}

std::vector<NotchLyricLine> parse_lrc_synced_lines(const std::string& lrc) {
    std::vector<NotchLyricLine> lines;
    std::istringstream iss(strip_utf8_bom(lrc));
    std::string raw_line;
    while (std::getline(iss, raw_line)) {
        std::string trimmed = trim_copy(raw_line);
        if (trimmed.empty()) continue;

        std::vector<double> stamps;
        size_t pos = 0;
        while (pos < trimmed.size() && trimmed[pos] == '[') {
            size_t close = trimmed.find(']', pos);
            if (close == std::string::npos) break;
            double t = 0.0;
            if (parse_lrc_clock_str(trimmed.substr(pos + 1, close - pos - 1), t)) {
                stamps.push_back(t);
            }
            pos = close + 1;
        }
        if (stamps.empty()) continue;

        std::string body = trim_copy(trimmed.substr(pos));
        if (body.empty()) continue;

        std::string clean_txt;
        std::vector<NotchLyricWord> enh_words;
        bool has_enh = parse_enhanced_lrc_words(body, stamps[0], clean_txt, enh_words);
        if (clean_txt.empty()) continue;

        for (double t : stamps) {
            NotchLyricLine line{};
            line.time_sec = t;
            line.text = clean_txt;
            if (has_enh) {
                double delta = t - stamps[0];
                line.words = enh_words;
                for (auto& w : line.words) {
                    w.time_sec = std::max(0.0, w.time_sec + delta);
                    if (w.end_time_sec > 0.0) w.end_time_sec = std::max(0.0, w.end_time_sec + delta);
                }
                line.is_real_word_timing = true;
            } else {
                // Standard line-timed LRC: keep words empty & is_real_word_timing = false (honest full-line highlight)
                line.is_real_word_timing = false;
            }
            lines.push_back(std::move(line));
        }
    }
    std::sort(lines.begin(), lines.end(), [](const NotchLyricLine& a, const NotchLyricLine& b) {
        return a.time_sec < b.time_sec;
    });
    return lines;
}

std::vector<NotchLyricLine> parse_yrc_synced_lines(const std::string& yrc) {
    std::vector<NotchLyricLine> lines;
    std::istringstream iss(strip_utf8_bom(yrc));
    std::string raw_line;
    while (std::getline(iss, raw_line)) {
        std::string trimmed = trim_copy(raw_line);
        if (trimmed.empty() || trimmed[0] == '{' || trimmed[0] != '[') continue;
        size_t close_b = trimmed.find(']');
        if (close_b == std::string::npos) continue;
        std::string hdr = trimmed.substr(1, close_b - 1);
        size_t comma = hdr.find(',');
        if (comma == std::string::npos) continue;

        double line_start_sec = 0.0;
        double line_dur_sec = 0.0;
        try {
            line_start_sec = std::stod(hdr.substr(0, comma)) / 1000.0;
            line_dur_sec = std::stod(hdr.substr(comma + 1)) / 1000.0;
        } catch (...) {
            continue;
        }

        std::string body = trimmed.substr(close_b + 1);
        std::vector<NotchLyricWord> raw_tokens;
        size_t pos = 0;
        while ((pos = body.find('(', pos)) != std::string::npos) {
            size_t close_p = body.find(')', pos + 1);
            if (close_p == std::string::npos) break;
            std::string tup = body.substr(pos + 1, close_p - pos - 1);
            size_t c1 = tup.find(',');
            size_t c2 = (c1 != std::string::npos) ? tup.find(',', c1 + 1) : std::string::npos;
            if (c1 == std::string::npos || c2 == std::string::npos) {
                pos = close_p + 1;
                continue;
            }
            double w_start = 0.0, w_dur = 0.0;
            try {
                w_start = std::max(line_start_sec, std::stod(tup.substr(0, c1)) / 1000.0);
                w_dur = std::max(0.0, std::stod(tup.substr(c1 + 1, c2 - c1 - 1)) / 1000.0);
            } catch (...) {
                pos = close_p + 1;
                continue;
            }
            size_t next_open = body.find('(', close_p + 1);
            std::string tok_txt = (next_open == std::string::npos)
                ? body.substr(close_p + 1)
                : body.substr(close_p + 1, next_open - (close_p + 1));
            if (!tok_txt.empty()) {
                raw_tokens.push_back(NotchLyricWord{ w_start, w_start + w_dur, tok_txt });
            }
            pos = (next_open == std::string::npos) ? body.size() : next_open;
        }

        auto norm = normalize_word_tokens(raw_tokens);
        auto words = merge_syllables_into_whole_words(norm);
        std::string clean_txt = join_words_text(words);
        if (clean_txt.empty() || words.empty() || lyrics_is_dummy_line(clean_txt)) continue;

        if (line_dur_sec > 0.0 && words.back().end_time_sec <= words.back().time_sec) {
            words.back().end_time_sec = std::max(words.back().time_sec, line_start_sec + line_dur_sec);
        }
        lines.push_back(NotchLyricLine{ line_start_sec, clean_txt, std::move(words), true });
    }

    std::sort(lines.begin(), lines.end(), [](const NotchLyricLine& a, const NotchLyricLine& b) {
        return a.time_sec < b.time_sec;
    });
    return lines;
}

std::string decode_krc_payload_utf8(const std::string& base64_krc) {
    static constexpr uint8_t kKrcXorKey[16] = {
        64, 71, 97, 119, 94, 50, 116, 71, 81, 54, 49, 45, 206, 210, 110, 105
    };
    auto raw = decode_base64_bytes(base64_krc);
    if (raw.size() <= 4) return {};
    if (raw[0] != 'k' || raw[1] != 'r' || raw[2] != 'c' || raw[3] != '1') return {};

    size_t payload_len = raw.size() - 4;
    std::vector<uint8_t> xored(payload_len);
    for (size_t i = 0; i < payload_len; ++i) {
        xored[i] = static_cast<uint8_t>(raw[i + 4] ^ kKrcXorKey[i & 15u]);
    }
    std::vector<uint8_t> inflated;
    if (!inflate_zlib_bytes(xored.data(), xored.size(), inflated)) return {};
    return strip_utf8_bom(std::string(reinterpret_cast<const char*>(inflated.data()), inflated.size()));
}

std::vector<NotchLyricLine> parse_krc_synced_lines(const std::string& krc_text) {
    std::vector<NotchLyricLine> lines;
    if (krc_text.empty()) return lines;

    double offset_sec = 0.0;
    std::istringstream iss(strip_utf8_bom(krc_text));
    std::string raw_line;
    while (std::getline(iss, raw_line)) {
        std::string trimmed = trim_copy(raw_line);
        if (trimmed.empty() || trimmed[0] != '[') continue;
        size_t close_b = trimmed.find(']');
        if (close_b == std::string::npos) continue;
        std::string hdr = trimmed.substr(1, close_b - 1);
        std::string hdr_l = to_lower_ascii(hdr);
        if (hdr_l.compare(0, 7, "offset:") == 0) {
            try {
                offset_sec = -std::stod(hdr.substr(7)) / 1000.0;
            } catch (...) {}
            continue;
        }
        size_t comma = hdr.find(',');
        if (comma == std::string::npos) continue;

        double line_start_sec = 0.0, line_dur_sec = 0.0;
        try {
            line_start_sec = std::max(0.0, std::stod(hdr.substr(0, comma)) / 1000.0 + offset_sec);
            line_dur_sec = std::max(0.0, std::stod(hdr.substr(comma + 1)) / 1000.0);
        } catch (...) {
            continue;
        }

        std::string body = trimmed.substr(close_b + 1);
        std::vector<NotchLyricWord> raw_tokens;
        size_t pos = 0;
        while ((pos = body.find('<', pos)) != std::string::npos) {
            size_t close_a = body.find('>', pos + 1);
            if (close_a == std::string::npos) break;
            std::string tup = body.substr(pos + 1, close_a - pos - 1);
            size_t c1 = tup.find(',');
            size_t c2 = (c1 != std::string::npos) ? tup.find(',', c1 + 1) : std::string::npos;
            if (c1 == std::string::npos || c2 == std::string::npos) {
                pos = close_a + 1;
                continue;
            }
            double rel_sec = 0.0, dur_sec = 0.0;
            try {
                rel_sec = std::stod(tup.substr(0, c1)) / 1000.0;
                dur_sec = std::max(0.0, std::stod(tup.substr(c1 + 1, c2 - c1 - 1)) / 1000.0);
            } catch (...) {
                pos = close_a + 1;
                continue;
            }
            size_t next_open = body.find('<', close_a + 1);
            std::string tok_txt = (next_open == std::string::npos)
                ? body.substr(close_a + 1)
                : body.substr(close_a + 1, next_open - (close_a + 1));
            if (!tok_txt.empty()) {
                double ws = std::max(line_start_sec, line_start_sec + rel_sec);
                raw_tokens.push_back(NotchLyricWord{ ws, ws + dur_sec, tok_txt });
            }
            pos = (next_open == std::string::npos) ? body.size() : next_open;
        }

        auto norm = normalize_word_tokens(raw_tokens);
        auto words = merge_syllables_into_whole_words(norm);
        std::string clean_txt = join_words_text(words);
        if (clean_txt.empty() || words.empty() || lyrics_is_dummy_line(clean_txt)) continue;

        if (line_dur_sec > 0.0 && words.back().end_time_sec <= words.back().time_sec) {
            words.back().end_time_sec = std::max(words.back().time_sec, line_start_sec + line_dur_sec);
        }
        lines.push_back(NotchLyricLine{ line_start_sec, clean_txt, std::move(words), true });
    }

    std::sort(lines.begin(), lines.end(), [](const NotchLyricLine& a, const NotchLyricLine& b) {
        return a.time_sec < b.time_sec;
    });
    return lines;
}

std::vector<NotchLyricLine> parse_genius_html_lines(const std::string& html) {
    std::vector<NotchLyricLine> lines;
    if (html.empty()) return lines;

    std::string combined;
    size_t pos = 0;
    const std::string marker = "data-lyrics-container=\"true\"";
    while ((pos = html.find(marker, pos)) != std::string::npos) {
        size_t tag_end = html.find('>', pos + marker.size());
        if (tag_end == std::string::npos) break;
        // Track nested <div> depth so inner divs don't cut the container short
        int depth = 1;
        size_t cur = tag_end + 1;
        size_t close_div = std::string::npos;
        while (cur < html.size() && depth > 0) {
            size_t next_open = html.find("<div", cur);
            size_t next_close = html.find("</div>", cur);
            if (next_close == std::string::npos) break;
            if (next_open != std::string::npos && next_open < next_close) {
                ++depth;
                cur = next_open + 4;
            } else {
                --depth;
                if (depth == 0) {
                    close_div = next_close;
                    break;
                }
                cur = next_close + 6;
            }
        }
        if (close_div == std::string::npos) break;
        combined += html.substr(tag_end + 1, close_div - (tag_end + 1));
        combined.push_back('\n');
        pos = close_div + 6;
    }

    if (combined.empty()) return lines;

    // Convert <br> to newline, strip remaining HTML tags
    std::string text;
    text.reserve(combined.size());
    for (size_t i = 0; i < combined.size(); ++i) {
        if (combined[i] == '<') {
            size_t gt = combined.find('>', i + 1);
            if (gt == std::string::npos) break;
            std::string tag_l = to_lower_ascii(combined.substr(i + 1, gt - i - 1));
            if (tag_l.compare(0, 2, "br") == 0) {
                text.push_back('\n');
            }
            i = gt;
        } else {
            text.push_back(combined[i]);
        }
    }
    text = unescape_html_xml_entities(text);

    std::istringstream iss(text);
    std::string ln;
    int idx = 0;
    while (std::getline(iss, ln)) {
        std::string t = trim_copy(ln);
        if (t.empty() || t[0] == '[') continue;
        lines.push_back(NotchLyricLine{ static_cast<double>(idx++), t, {}, false });
    }
    return lines;
}

} // namespace gili
