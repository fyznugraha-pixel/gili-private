#include "notch/notch_ai_markdown.h"

#include <Windows.h>
#include <algorithm>
#include <cctype>
#include <cwctype>

namespace gili {
namespace {

std::string wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::string trim_ascii(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string lower_ascii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool is_word_char(wchar_t c) {
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'_';
}

bool is_escapable(wchar_t c) {
    return c == L'\\' || c == L'*' || c == L'_' || c == L'`' || c == L'~' || c == L'[' || c == L']';
}

bool is_safe_http_url(const std::string& url) {
    if (url.size() < 9) return false;
    std::string low = lower_ascii(url);
    if (low.rfind("https://", 0) != 0 && low.rfind("http://", 0) != 0) return false;
    for (char c : url) {
        if (std::isspace(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

size_t find_inline_close(const std::wstring& s, size_t from, const wchar_t* delim, size_t dlen, bool word_boundary) {
    if (from >= s.size() || std::iswspace(s[from])) return std::wstring::npos;
    size_t i = from;
    while (i + dlen <= s.size()) {
        if (s[i] == L'\\' && i + 1 < s.size()) {
            i += 2;
            continue;
        }
        if (s[i] == L'`') {
            size_t end_tick = s.find(L'`', i + 1);
            if (end_tick != std::wstring::npos && end_tick > i + 1) {
                i = end_tick + 1;
                continue;
            }
        }
        if (s.compare(i, dlen, delim) == 0) {
            if (i > from && !std::iswspace(s[i - 1])) {
                if (!word_boundary || (i + dlen >= s.size() || !is_word_char(s[i + dlen]))) {
                    return i;
                }
            }
            i += dlen;
            continue;
        }
        ++i;
    }
    return std::wstring::npos;
}

void parse_inline_into(
    const std::wstring& src,
    std::wstring& out_text,
    std::vector<AiMdInlineSpan>& out_spans,
    bool bold,
    bool italic,
    bool strike,
    int depth
) {
    if (src.empty()) return;
    if (depth >= 4) {
        uint32_t st = static_cast<uint32_t>(out_text.size());
        out_text += src;
        if (bold || italic || strike) {
            out_spans.push_back({ st, static_cast<uint32_t>(src.size()), bold, italic, strike, false, false, {} });
        }
        return;
    }

    auto emit_plain = [&](wchar_t ch) {
        uint32_t st = static_cast<uint32_t>(out_text.size());
        out_text.push_back(ch);
        if (bold || italic || strike) {
            if (!out_spans.empty()) {
                auto& prev = out_spans.back();
                if (!prev.code && !prev.is_link && prev.bold == bold && prev.italic == italic &&
                    prev.strike == strike && (prev.start + prev.length == st)) {
                    prev.length += 1;
                    return;
                }
            }
            out_spans.push_back({ st, 1, bold, italic, strike, false, false, {} });
        }
    };

    const size_t n = src.size();
    size_t i = 0;
    while (i < n) {
        wchar_t ch = src[i];
        if (ch == L'\\' && i + 1 < n && is_escapable(src[i + 1])) {
            emit_plain(src[i + 1]);
            i += 2;
            continue;
        }

        // Inline code: `code`
        if (ch == L'`') {
            size_t close = src.find(L'`', i + 1);
            if (close != std::wstring::npos && close > i + 1 && (close - i) < 200) {
                std::wstring inner = src.substr(i + 1, close - (i + 1));
                if (inner.find(L'\n') == std::wstring::npos) {
                    uint32_t st = static_cast<uint32_t>(out_text.size());
                    out_text += inner;
                    out_spans.push_back({ st, static_cast<uint32_t>(inner.size()), false, false, false, true, false, {} });
                    i = close + 1;
                    continue;
                }
            }
        }

        // Markdown link: [label](https://...)
        if (ch == L'[') {
            size_t rb = src.find(L']', i + 1);
            if (rb != std::wstring::npos && rb + 1 < n && src[rb + 1] == L'(') {
                size_t rp = src.find(L')', rb + 2);
                if (rp != std::wstring::npos) {
                    std::wstring label_w = src.substr(i + 1, rb - (i + 1));
                    std::string href = trim_ascii(wide_to_utf8(src.substr(rb + 2, rp - (rb + 2))));
                    if (!label_w.empty() && is_safe_http_url(href)) {
                        uint32_t st = static_cast<uint32_t>(out_text.size());
                        std::vector<AiMdInlineSpan> dummy;
                        parse_inline_into(label_w, out_text, dummy, false, false, false, depth + 1);
                        uint32_t len = static_cast<uint32_t>(out_text.size()) - st;
                        if (len > 0) {
                            out_spans.push_back({ st, len, bold, italic, strike, false, true, href });
                        }
                        i = rp + 1;
                        continue;
                    }
                }
            }
        }

        // Bold+Italic: ***text***
        if (i + 2 < n && src.compare(i, 3, L"***") == 0) {
            size_t close = find_inline_close(src, i + 3, L"***", 3, false);
            if (close != std::wstring::npos) {
                parse_inline_into(src.substr(i + 3, close - (i + 3)), out_text, out_spans, true, true, strike, depth + 1);
                i = close + 3;
                continue;
            }
        }

        // Bold: **text**
        if (i + 1 < n && src.compare(i, 2, L"**") == 0) {
            size_t close = find_inline_close(src, i + 2, L"**", 2, false);
            if (close != std::wstring::npos) {
                parse_inline_into(src.substr(i + 2, close - (i + 2)), out_text, out_spans, true, italic, strike, depth + 1);
                i = close + 2;
                continue;
            }
        }

        // Bold: __text__
        if (i + 1 < n && src.compare(i, 2, L"__") == 0 && (i == 0 || !is_word_char(src[i - 1]))) {
            size_t close = find_inline_close(src, i + 2, L"__", 2, true);
            if (close != std::wstring::npos) {
                parse_inline_into(src.substr(i + 2, close - (i + 2)), out_text, out_spans, true, italic, strike, depth + 1);
                i = close + 2;
                continue;
            }
        }

        // Strikethrough: ~~text~~
        if (i + 1 < n && src.compare(i, 2, L"~~") == 0) {
            size_t close = find_inline_close(src, i + 2, L"~~", 2, false);
            if (close != std::wstring::npos) {
                parse_inline_into(src.substr(i + 2, close - (i + 2)), out_text, out_spans, bold, italic, true, depth + 1);
                i = close + 2;
                continue;
            }
        }

        // Italic: *text*
        if (ch == L'*' && !(i + 1 < n && src[i + 1] == L'*')) {
            size_t close = find_inline_close(src, i + 1, L"*", 1, false);
            if (close != std::wstring::npos) {
                parse_inline_into(src.substr(i + 1, close - (i + 1)), out_text, out_spans, bold, true, strike, depth + 1);
                i = close + 1;
                continue;
            }
        }

        // Italic: _text_
        if (ch == L'_' && !(i + 1 < n && src[i + 1] == L'_') && (i == 0 || !is_word_char(src[i - 1]))) {
            size_t close = find_inline_close(src, i + 1, L"_", 1, true);
            if (close != std::wstring::npos) {
                parse_inline_into(src.substr(i + 1, close - (i + 1)), out_text, out_spans, bold, true, strike, depth + 1);
                i = close + 1;
                continue;
            }
        }

        emit_plain(ch);
        ++i;
    }
}

bool is_hr_line(const std::string& line) {
    size_t i = 0;
    while (i < line.size() && line[i] == ' ') ++i;
    if (i > 3 || i >= line.size()) return false;
    char sym = line[i];
    if (sym != '-' && sym != '*' && sym != '_') return false;
    int count = 0;
    for (; i < line.size(); ++i) {
        if (line[i] == sym) ++count;
        else if (line[i] != ' ' && line[i] != '\t') return false;
    }
    return count >= 3;
}

bool try_parse_heading(const std::string& line, int& level, std::string& text) {
    size_t i = 0;
    while (i < line.size() && line[i] == ' ') ++i;
    if (i > 3) return false;
    int hashes = 0;
    while (i < line.size() && line[i] == '#' && hashes < 6) {
        ++hashes;
        ++i;
    }
    if (hashes == 0 || i >= line.size() || line[i] != ' ') return false;
    std::string rest = trim_ascii(line.substr(i + 1));
    while (!rest.empty() && rest.back() == '#') rest.pop_back();
    rest = trim_ascii(rest);
    if (rest.empty()) return false;
    level = std::clamp(hashes, 1, 3);
    text = std::move(rest);
    return true;
}

bool try_parse_list_item(const std::string& line, int& indent, std::wstring& marker, std::string& text) {
    size_t sp = 0;
    while (sp < line.size() && (line[sp] == ' ' || line[sp] == '\t')) {
        sp += (line[sp] == '\t') ? 2 : 1;
    }
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i >= line.size()) return false;

    // Unordered: -, *, +
    if ((line[i] == '-' || line[i] == '*' || line[i] == '+') && i + 1 < line.size() && line[i + 1] == ' ') {
        std::string rest = trim_ascii(line.substr(i + 2));
        if (rest.empty()) return false;
        indent = std::clamp(static_cast<int>(sp / 2), 0, 2);
        marker = L"\u2022";
        text = std::move(rest);
        return true;
    }

    // Ordered: 1. or 1)
    size_t d = i;
    while (d < line.size() && std::isdigit(static_cast<unsigned char>(line[d]))) ++d;
    if (d > i && (d - i) <= 3 && d + 1 < line.size() && (line[d] == '.' || line[d] == ')') && line[d + 1] == ' ') {
        std::string rest = trim_ascii(line.substr(d + 2));
        if (rest.empty()) return false;
        indent = std::clamp(static_cast<int>(sp / 2), 0, 2);
        marker = ai_md_utf8_to_wide(line.substr(i, d - i) + ".");
        text = std::move(rest);
        return true;
    }
    return false;
}

bool try_parse_blockquote(const std::string& line, std::string& text) {
    size_t i = 0;
    while (i < line.size() && line[i] == ' ') ++i;
    if (i > 3 || i >= line.size() || line[i] != '>') return false;
    ++i;
    if (i < line.size() && line[i] == ' ') ++i;
    text = line.substr(i);
    return true;
}

bool is_fence_open(const std::string& line, std::string& lang) {
    size_t i = 0;
    while (i < line.size() && line[i] == ' ') ++i;
    if (i + 2 >= line.size() || line.compare(i, 3, "```") != 0) return false;
    std::string rest = trim_ascii(line.substr(i + 3));
    if (rest.find('`') != std::string::npos) return false;
    lang = rest;
    return true;
}

bool is_fence_close(const std::string& line) {
    return trim_ascii(line) == "```";
}

} // namespace

std::wstring ai_md_utf8_to_wide(const std::string& utf8) {
    if (utf8.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), static_cast<int>(utf8.size()), out.data(), len);
    return out;
}

std::vector<AiMdBlock> parse_ai_markdown_blocks(const std::string& markdown_utf8) {
    std::vector<AiMdBlock> blocks;
    if (markdown_utf8.empty()) return blocks;

    // Split into lines (normalizing \r\n -> \n)
    std::vector<std::string> lines;
    std::string cur;
    for (char c : markdown_utf8) {
        if (c == '\r') continue;
        if (c == '\n') {
            lines.push_back(std::move(cur));
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    lines.push_back(std::move(cur));

    std::vector<std::string> para_buf;
    auto flush_para = [&]() {
        if (para_buf.empty()) return;
        AiMdBlock blk{};
        blk.kind = AiMdBlockKind::Paragraph;
        for (size_t k = 0; k < para_buf.size(); ++k) {
            if (k > 0) blk.display_text.push_back(L'\n');
            parse_inline_into(ai_md_utf8_to_wide(para_buf[k]), blk.display_text, blk.spans, false, false, false, 0);
        }
        if (!blk.display_text.empty()) blocks.push_back(std::move(blk));
        para_buf.clear();
    };

    size_t idx = 0;
    while (idx < lines.size()) {
        const std::string& line = lines[idx];
        std::string fence_lang;
        if (is_fence_open(line, fence_lang)) {
            flush_para();
            std::string low_lang = lower_ascii(fence_lang);
            std::string code_body;
            ++idx;
            while (idx < lines.size() && !is_fence_close(lines[idx])) {
                if (!code_body.empty()) code_body.push_back('\n');
                code_body += lines[idx];
                ++idx;
            }
            if (idx < lines.size() && is_fence_close(lines[idx])) ++idx;

            // Hide any stray gili_action fenced block from raw display
            if (low_lang == "gili_action" || low_lang == "gili-action") {
                continue;
            }
            AiMdBlock blk{};
            blk.kind = AiMdBlockKind::CodeBlock;
            blk.code_language = fence_lang.empty() ? "code" : fence_lang;
            blk.raw_code_utf8 = code_body;
            blk.display_text = ai_md_utf8_to_wide(code_body);
            blocks.push_back(std::move(blk));
            continue;
        }

        if (trim_ascii(line).empty()) {
            flush_para();
            ++idx;
            continue;
        }

        if (is_hr_line(line)) {
            flush_para();
            AiMdBlock blk{};
            blk.kind = AiMdBlockKind::HorizontalRule;
            blocks.push_back(std::move(blk));
            ++idx;
            continue;
        }

        int h_level = 0;
        std::string h_text;
        if (try_parse_heading(line, h_level, h_text)) {
            flush_para();
            AiMdBlock blk{};
            blk.kind = AiMdBlockKind::Heading;
            blk.heading_level = h_level;
            parse_inline_into(ai_md_utf8_to_wide(h_text), blk.display_text, blk.spans, true, false, false, 0);
            blocks.push_back(std::move(blk));
            ++idx;
            continue;
        }

        std::string q_text;
        if (try_parse_blockquote(line, q_text)) {
            flush_para();
            AiMdBlock blk{};
            blk.kind = AiMdBlockKind::Blockquote;
            bool first = true;
            while (idx < lines.size() && try_parse_blockquote(lines[idx], q_text)) {
                if (!first) blk.display_text.push_back(L'\n');
                first = false;
                parse_inline_into(ai_md_utf8_to_wide(q_text), blk.display_text, blk.spans, false, true, false, 0);
                ++idx;
            }
            blocks.push_back(std::move(blk));
            continue;
        }

        int l_indent = 0;
        std::wstring l_marker;
        std::string l_text;
        if (try_parse_list_item(line, l_indent, l_marker, l_text)) {
            flush_para();
            AiMdBlock blk{};
            blk.kind = AiMdBlockKind::ListItem;
            blk.list_indent = l_indent;
            blk.list_marker = std::move(l_marker);
            parse_inline_into(ai_md_utf8_to_wide(l_text), blk.display_text, blk.spans, false, false, false, 0);
            blocks.push_back(std::move(blk));
            ++idx;
            continue;
        }

        para_buf.push_back(line);
        ++idx;
    }
    flush_para();
    return blocks;
}

} // namespace gili
