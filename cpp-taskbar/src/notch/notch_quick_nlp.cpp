#include "notch/notch_quick_capture.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <vector>

namespace gili {

namespace {

int64_t filetime_to_epoch_ms(const FILETIME& ft) {
    ULARGE_INTEGER uli{};
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    constexpr uint64_t kEpochDiff100ns = 116444736000000000ULL;
    if (uli.QuadPart < kEpochDiff100ns) return 0;
    return static_cast<int64_t>((uli.QuadPart - kEpochDiff100ns) / 10000ULL);
}

int64_t local_systime_to_epoch_ms(const SYSTEMTIME& local_st) {
    FILETIME local_ft{};
    FILETIME utc_ft{};
    if (!SystemTimeToFileTime(&local_st, &local_ft)) return 0;
    if (!LocalFileTimeToFileTime(&local_ft, &utc_ft)) return 0;
    return filetime_to_epoch_ms(utc_ft);
}

SYSTEMTIME add_days_local(const SYSTEMTIME& base, int delta_days) {
    FILETIME local_ft{};
    if (!SystemTimeToFileTime(&base, &local_ft)) return base;
    ULARGE_INTEGER uli{};
    uli.LowPart = local_ft.dwLowDateTime;
    uli.HighPart = local_ft.dwHighDateTime;
    int64_t offset = static_cast<int64_t>(delta_days) * 86400LL * 10000000LL;
    uli.QuadPart = static_cast<uint64_t>(std::max<int64_t>(0, static_cast<int64_t>(uli.QuadPart) + offset));
    local_ft.dwLowDateTime = uli.LowPart;
    local_ft.dwHighDateTime = uli.HighPart;
    SYSTEMTIME out{};
    if (!FileTimeToSystemTime(&local_ft, &out)) return base;
    return out;
}

std::string to_lower_ascii(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

std::string trim_spaces(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string collapse_spaces(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    bool prev_space = false;
    for (char c : s) {
        if (c == ' ' || c == '\t') {
            if (!prev_space && !out.empty()) out.push_back(' ');
            prev_space = true;
        } else {
            out.push_back(c);
            prev_space = false;
        }
    }
    return trim_spaces(out);
}

bool is_word_char(char c) {
    unsigned char uc = static_cast<unsigned char>(c);
    return std::isalnum(uc) != 0 || c == '\'';
}

struct Token {
    std::string lower;
    size_t start = 0;
    size_t end = 0;
};

std::vector<Token> tokenize_lower(const std::string& text) {
    std::vector<Token> toks;
    size_t i = 0;
    const size_t n = text.size();
    while (i < n) {
        while (i < n && !is_word_char(text[i]) && text[i] != ':' && text[i] != '.') ++i;
        if (i >= n) break;
        size_t start = i;
        while (i < n && (is_word_char(text[i]) || text[i] == ':' || text[i] == '.')) ++i;
        size_t end = i;
        while (end > start && (text[end - 1] == '.' || text[end - 1] == ':')) --end;
        if (end > start) {
            toks.push_back({ to_lower_ascii(text.substr(start, end - start)), start, end });
        }
    }
    return toks;
}

int parse_period_default_hour(const std::string& w) {
    if (w == "pagi" || w == "morning") return 9;
    if (w == "siang") return 13;
    if (w == "sore" || w == "afternoon") return 16;
    if (w == "malam" || w == "evening" || w == "night") return 20;
    return -1;
}

bool is_period_word(const std::string& w) {
    return parse_period_default_hour(w) >= 0 || w == "am" || w == "pm";
}

int apply_period_to_hour(int hour, const std::string& period) {
    if (period == "pm" || period == "sore" || period == "malam" || period == "evening" || period == "night") {
        if (hour >= 1 && hour <= 11) return hour + 12;
    } else if (period == "siang" || period == "afternoon") {
        if (hour >= 1 && hour <= 5) return hour + 12;
    } else if (period == "am") {
        if (hour == 12) return 0;
    }
    return hour;
}

bool parse_hm_token(const std::string& tok, int& out_h, int& out_m, std::string& out_suffix) {
    out_h = -1;
    out_m = 0;
    out_suffix.clear();
    if (tok.empty() || !std::isdigit(static_cast<unsigned char>(tok[0]))) return false;

    size_t i = 0;
    int h = 0;
    int h_digits = 0;
    while (i < tok.size() && std::isdigit(static_cast<unsigned char>(tok[i])) && h_digits < 2) {
        h = h * 10 + (tok[i] - '0');
        ++i;
        ++h_digits;
    }
    if (h_digits == 0 || h > 23) return false;

    bool has_sep = false;
    int m = 0;
    if (i < tok.size() && (tok[i] == ':' || tok[i] == '.')) {
        has_sep = true;
        ++i;
        int m_digits = 0;
        while (i < tok.size() && std::isdigit(static_cast<unsigned char>(tok[i])) && m_digits < 2) {
            m = m * 10 + (tok[i] - '0');
            ++i;
            ++m_digits;
        }
        if (m_digits != 2 || m > 59) return false;
    }

    if (i < tok.size()) {
        std::string rest = tok.substr(i);
        if (rest == "am" || rest == "pm") {
            out_suffix = rest;
        } else {
            return false;
        }
    }

    if (!has_sep && out_suffix.empty()) {
        // Bare number: caller only accepts if preceded by jam/pukul/at or followed by period word.
        out_h = h;
        out_m = 0;
        return true;
    }

    out_h = h;
    out_m = m;
    return true;
}

int parse_weekday(const std::string& w) {
    if (w == "minggu" || w == "ahad" || w == "sunday" || w == "sun") return 0;
    if (w == "senin" || w == "monday" || w == "mon") return 1;
    if (w == "selasa" || w == "tuesday" || w == "tue") return 2;
    if (w == "rabu" || w == "wednesday" || w == "wed") return 3;
    if (w == "kamis" || w == "thursday" || w == "thu") return 4;
    if (w == "jumat" || w == "jum'at" || w == "friday" || w == "fri") return 5;
    if (w == "sabtu" || w == "saturday" || w == "sat") return 6;
    return -1;
}

std::string format_hhmm(int h, int m) {
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "%02d:%02d", std::clamp(h, 0, 23), std::clamp(m, 0, 59));
    return buf;
}

void fill_due_labels(
    const SYSTEMTIME& target,
    const SYSTEMTIME& now,
    bool has_time,
    bool is_id_lang,
    std::string& out_badge,
    std::string& out_time,
    std::string& out_chip,
    bool& out_upcoming
) {
    static const char* kDaysId[7] = { "Min", "Sen", "Sel", "Rab", "Kam", "Jum", "Sab" };
    static const char* kDaysEn[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    static const char* kMonthsId[12] = { "Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des" };
    static const char* kMonthsEn[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

    SYSTEMTIME tomorrow = add_days_local(now, 1);
    bool is_today = (target.wYear == now.wYear && target.wMonth == now.wMonth && target.wDay == now.wDay);
    bool is_tomorrow = (target.wYear == tomorrow.wYear && target.wMonth == tomorrow.wMonth && target.wDay == tomorrow.wDay);

    out_upcoming = !is_today;
    out_time = has_time ? format_hhmm(target.wHour, target.wMinute) : "";

    if (is_today) {
        out_badge = "Today";
        std::string lbl = is_id_lang ? "Hari ini" : "Today";
        out_chip = has_time ? (lbl + " \xC2\xB7 " + out_time) : lbl;
    } else if (is_tomorrow) {
        out_badge = "Tomorrow";
        std::string lbl = is_id_lang ? "Besok" : "Tomorrow";
        out_chip = has_time ? (lbl + " \xC2\xB7 " + out_time) : lbl;
    } else {
        int dow = std::clamp<int>(target.wDayOfWeek, 0, 6);
        int mon = std::clamp<int>(target.wMonth - 1, 0, 11);
        out_badge = kDaysEn[dow];
        char date_buf[48]{};
        std::snprintf(
            date_buf, sizeof(date_buf), "%s, %d %s",
            is_id_lang ? kDaysId[dow] : kDaysEn[dow],
            static_cast<int>(target.wDay),
            is_id_lang ? kMonthsId[mon] : kMonthsEn[mon]
        );
        out_chip = has_time ? (std::string(date_buf) + " \xC2\xB7 " + out_time) : std::string(date_buf);
    }
}

} // namespace

QuickTodoNlpResult parse_quick_todo_nlp(
    const std::string& text,
    bool is_id_lang,
    const SYSTEMTIME* ref_local
) {
    QuickTodoNlpResult res{};
    res.clean_text = trim_spaces(text);
    if (res.clean_text.empty()) return res;

    SYSTEMTIME now{};
    if (ref_local) {
        now = *ref_local;
    } else {
        GetLocalTime(&now);
    }

    auto toks = tokenize_lower(text);
    if (toks.empty()) return res;

    bool found_day = false;
    int day_offset = 0;
    int default_hour = -1;
    size_t day_tok_start = 0;
    size_t day_tok_end = 0; // inclusive token index

    for (size_t i = 0; i < toks.size(); ++i) {
        const std::string& w = toks[i].lower;
        if (w == "hari" && i + 1 < toks.size() && toks[i + 1].lower == "ini") {
            found_day = true;
            day_offset = 0;
            day_tok_start = i;
            day_tok_end = i + 1;
            break;
        }
        if (w == "today") {
            found_day = true;
            day_offset = 0;
            day_tok_start = i;
            day_tok_end = i;
            break;
        }
        if ((w == "pagi" || w == "siang" || w == "sore" || w == "malam") &&
            i + 1 < toks.size() && toks[i + 1].lower == "ini") {
            found_day = true;
            day_offset = 0;
            default_hour = parse_period_default_hour(w);
            day_tok_start = i;
            day_tok_end = i + 1;
            break;
        }
        if (w == "besok" && i + 1 < toks.size() && toks[i + 1].lower == "lusa") {
            found_day = true;
            day_offset = 2;
            day_tok_start = i;
            day_tok_end = i + 1;
            break;
        }
        if (w == "besok" || w == "tomorrow") {
            found_day = true;
            day_offset = 1;
            day_tok_start = i;
            day_tok_end = i;
            if (i + 1 < toks.size()) {
                int ph = parse_period_default_hour(toks[i + 1].lower);
                if (ph >= 0) {
                    default_hour = ph;
                    day_tok_end = i + 1;
                }
            }
            break;
        }
        if (w == "lusa") {
            found_day = true;
            day_offset = 2;
            day_tok_start = i;
            day_tok_end = i;
            break;
        }
        if (w == "akhir" && i + 1 < toks.size() && toks[i + 1].lower == "pekan") {
            found_day = true;
            int delta = (6 - static_cast<int>(now.wDayOfWeek) + 7) % 7;
            day_offset = (delta == 0) ? 7 : delta;
            day_tok_start = i;
            day_tok_end = i + 1;
            break;
        }
        if (w == "weekend") {
            found_day = true;
            int delta = (6 - static_cast<int>(now.wDayOfWeek) + 7) % 7;
            day_offset = (delta == 0) ? 7 : delta;
            day_tok_start = i;
            day_tok_end = i;
            break;
        }
        int wd = parse_weekday(w);
        if (wd >= 0) {
            found_day = true;
            int delta = (wd - static_cast<int>(now.wDayOfWeek) + 7) % 7;
            day_offset = (delta == 0) ? 7 : delta;
            day_tok_start = i;
            day_tok_end = i;
            if (i + 1 < toks.size()) {
                int ph = parse_period_default_hour(toks[i + 1].lower);
                if (ph >= 0) {
                    default_hour = ph;
                    day_tok_end = i + 1;
                }
            }
            break;
        }
    }

    // Look for an explicit time token across the sentence.
    bool found_time = false;
    int parsed_hour = 0;
    int parsed_min = 0;
    size_t time_tok_start = 0;
    size_t time_tok_end = 0;

    for (size_t i = 0; i < toks.size(); ++i) {
        const std::string& w = toks[i].lower;
        bool has_prefix = (w == "jam" || w == "pukul" || w == "at");
        size_t num_idx = has_prefix ? (i + 1) : i;
        if (num_idx >= toks.size()) continue;

        int h = -1;
        int m = 0;
        std::string suf;
        if (!parse_hm_token(toks[num_idx].lower, h, m, suf)) continue;

        bool has_colon_or_ampm = (toks[num_idx].lower.find(':') != std::string::npos) ||
                                 (toks[num_idx].lower.find('.') != std::string::npos) ||
                                 !suf.empty();
        std::string trailing_period;
        size_t end_tok = num_idx;
        if (suf.empty() && num_idx + 1 < toks.size() && is_period_word(toks[num_idx + 1].lower)) {
            trailing_period = toks[num_idx + 1].lower;
            end_tok = num_idx + 1;
        }

        if (!has_prefix && !has_colon_or_ampm && trailing_period.empty()) {
            continue;
        }

        std::string effective_period = !suf.empty() ? suf : trailing_period;
        parsed_hour = std::clamp(apply_period_to_hour(h, effective_period), 0, 23);
        parsed_min = std::clamp(m, 0, 59);
        found_time = true;
        time_tok_start = i;
        time_tok_end = end_tok;
        break;
    }

    if (!found_day && !found_time) {
        return res;
    }

    SYSTEMTIME target = add_days_local(now, found_day ? day_offset : 0);
    bool has_explicit_time = false;

    if (found_time) {
        target.wHour = static_cast<WORD>(parsed_hour);
        target.wMinute = static_cast<WORD>(parsed_min);
        target.wSecond = 0;
        target.wMilliseconds = 0;
        has_explicit_time = true;
        // If only a time was given and it has already passed today, schedule for tomorrow.
        if (!found_day && (parsed_hour < now.wHour || (parsed_hour == now.wHour && parsed_min <= now.wMinute))) {
            target = add_days_local(target, 1);
        }
    } else if (default_hour >= 0) {
        target.wHour = static_cast<WORD>(default_hour);
        target.wMinute = 0;
        target.wSecond = 0;
        target.wMilliseconds = 0;
        has_explicit_time = true;
    } else {
        target.wHour = 23;
        target.wMinute = 59;
        target.wSecond = 0;
        target.wMilliseconds = 0;
        has_explicit_time = false;
    }

    size_t match_start = 0;
    size_t match_end = 0;
    if (found_day && found_time) {
        match_start = std::min(toks[day_tok_start].start, toks[time_tok_start].start);
        match_end = std::max(toks[day_tok_end].end, toks[time_tok_end].end);
    } else if (found_day) {
        match_start = toks[day_tok_start].start;
        match_end = toks[day_tok_end].end;
    } else {
        match_start = toks[time_tok_start].start;
        match_end = toks[time_tok_end].end;
    }

    // Build clean_text by removing matched tokens cleanly (preserving text between non-adjacent matches if any)
    std::string stripped;
    if (found_day && found_time && (time_tok_start > day_tok_end + 1 || day_tok_start > time_tok_end + 1)) {
        size_t s1 = toks[day_tok_start].start;
        size_t e1 = toks[day_tok_end].end;
        size_t s2 = toks[time_tok_start].start;
        size_t e2 = toks[time_tok_end].end;
        if (s1 > s2) { std::swap(s1, s2); std::swap(e1, e2); }
        stripped = text.substr(0, s1) + " " + text.substr(e1, s2 - e1) + " " + text.substr(e2);
    } else {
        stripped = text.substr(0, match_start) + " " + text.substr(match_end);
    }

    res.has_date = true;
    res.has_time = has_explicit_time;
    res.start_idx = match_start;
    res.end_idx = match_end;
    res.raw_matched = text.substr(match_start, match_end - match_start);
    res.clean_text = collapse_spaces(stripped);
    if (res.clean_text.empty()) {
        res.clean_text = trim_spaces(text);
    }
    res.due_at_ms = local_systime_to_epoch_ms(target);
    fill_due_labels(target, now, has_explicit_time, is_id_lang, res.due_badge, res.due_time, res.chip_label, res.is_upcoming);
    return res;
}

void quick_todo_toggle_preset(
    NotchQuickCaptureState& st,
    int preset_idx,
    bool is_id_lang,
    const SYSTEMTIME* ref_local
) {
    if (st.manual_preset == preset_idx) {
        st.manual_preset = -1;
        st.manual_due_at_ms = 0;
        st.manual_has_time = false;
        st.manual_due_badge.clear();
        st.manual_due_time.clear();
        st.manual_chip_label.clear();
        st.manual_is_upcoming = false;
        return;
    }

    SYSTEMTIME now{};
    if (ref_local) now = *ref_local;
    else GetLocalTime(&now);

    int delta_days = 0;
    if (preset_idx == 1) {
        delta_days = 1;
    } else if (preset_idx == 2) {
        int d = (6 - static_cast<int>(now.wDayOfWeek) + 7) % 7;
        delta_days = (d == 0) ? 7 : d;
    }

    SYSTEMTIME target = add_days_local(now, delta_days);
    target.wHour = 23;
    target.wMinute = 59;
    target.wSecond = 0;
    target.wMilliseconds = 0;

    st.manual_preset = preset_idx;
    st.custom_picker_open = false;
    st.manual_due_at_ms = local_systime_to_epoch_ms(target);
    st.manual_has_time = false;
    fill_due_labels(
        target, now, false, is_id_lang,
        st.manual_due_badge, st.manual_due_time, st.manual_chip_label, st.manual_is_upcoming
    );
}

namespace {

void apply_custom_picker_due(
    NotchQuickCaptureState& st,
    const SYSTEMTIME& now,
    bool is_id_lang
) {
    SYSTEMTIME target = add_days_local(now, st.custom_day_offset);
    target.wHour = static_cast<WORD>(std::clamp(st.custom_hour, 0, 23));
    target.wMinute = static_cast<WORD>(std::clamp(st.custom_minute, 0, 59));
    target.wSecond = 0;
    target.wMilliseconds = 0;

    st.manual_preset = 3;
    st.manual_due_at_ms = local_systime_to_epoch_ms(target);
    st.manual_has_time = true;
    fill_due_labels(
        target, now, true, is_id_lang,
        st.manual_due_badge, st.manual_due_time, st.manual_chip_label, st.manual_is_upcoming
    );

    // Date-only label for the day stepper pill
    std::string dummy_badge, dummy_time;
    bool dummy_up = false;
    fill_due_labels(target, now, false, is_id_lang, dummy_badge, dummy_time, st.custom_day_label, dummy_up);
}

} // namespace

void quick_todo_toggle_custom_picker(
    NotchQuickCaptureState& st,
    bool is_id_lang,
    const SYSTEMTIME* ref_local
) {
    if (st.custom_picker_open) {
        st.custom_picker_open = false;
        return;
    }

    SYSTEMTIME now{};
    if (ref_local) now = *ref_local;
    else GetLocalTime(&now);

    st.custom_picker_open = true;
    if (st.manual_preset != 3) {
        int total_m = static_cast<int>(now.wHour) * 60 + static_cast<int>(now.wMinute);
        int rounded_m = ((total_m / 15) + 1) * 15;
        st.custom_day_offset = (st.manual_preset == 1) ? 1 : (st.manual_preset == 2 ? ((6 - static_cast<int>(now.wDayOfWeek) + 7) % 7 ? (6 - static_cast<int>(now.wDayOfWeek) + 7) % 7 : 7) : 0);
        if (st.custom_day_offset == 0 && rounded_m >= 1440) {
            st.custom_day_offset = 1;
            rounded_m = 9 * 60;
        }
        if (st.custom_day_offset > 0) {
            st.custom_hour = 9;
            st.custom_minute = 0;
        } else {
            st.custom_hour = (rounded_m / 60) % 24;
            st.custom_minute = rounded_m % 60;
        }
    }
    apply_custom_picker_due(st, now, is_id_lang);
}

void quick_todo_step_custom_picker(
    NotchQuickCaptureState& st,
    int delta_days,
    int delta_minutes,
    bool is_id_lang,
    const SYSTEMTIME* ref_local
) {
    SYSTEMTIME now{};
    if (ref_local) now = *ref_local;
    else GetLocalTime(&now);

    int total_m = st.custom_hour * 60 + st.custom_minute + delta_minutes;
    int day_carry = 0;
    while (total_m < 0) { total_m += 1440; --day_carry; }
    while (total_m >= 1440) { total_m -= 1440; ++day_carry; }
    st.custom_day_offset = std::clamp(st.custom_day_offset + delta_days + day_carry, 0, 365);
    st.custom_hour = total_m / 60;
    st.custom_minute = total_m % 60;
    apply_custom_picker_due(st, now, is_id_lang);
}

} // namespace gili
