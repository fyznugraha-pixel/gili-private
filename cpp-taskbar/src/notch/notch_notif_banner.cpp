#include "notch/notch_notif_banner.h"
#include "notch/notch_idle_glyphs.h"

#include <winrt/base.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace gili {
namespace {

constexpr float kBannerPadLeft = 14.0f;
constexpr float kBannerIconSize = 32.0f;
constexpr float kBannerIconGap = 10.0f;
constexpr float kBannerPadRight = 16.0f;
constexpr float kBannerChromeW = kBannerPadLeft + kBannerIconSize + kBannerIconGap + kBannerPadRight;
constexpr float kBannerMaxTextW = 388.0f; // 460 - 72
constexpr float kBannerSingleLineMaxW = 345.0f;

std::wstring utf8_to_wide_nb(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

std::string trim_ascii(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) ++start;
    size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) --end;
    return s.substr(start, end - start);
}

std::string normalize_title_utf8(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    bool prev_space = false;
    for (char c : trim_ascii(raw)) {
        if (c == '\r' || c == '\n' || c == '\t' || c == ' ') {
            if (!prev_space) out.push_back(' ');
            prev_space = true;
        } else {
            out.push_back(c);
            prev_space = false;
        }
    }
    return out;
}

std::vector<std::string> split_body_lines(const std::string& raw) {
    std::vector<std::string> lines;
    size_t pos = 0;
    while (pos <= raw.size()) {
        size_t nl = raw.find('\n', pos);
        std::string part = (nl == std::string::npos) ? raw.substr(pos) : raw.substr(pos, nl - pos);
        part = trim_ascii(part);
        if (!part.empty()) lines.push_back(std::move(part));
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }
    return lines;
}

std::string join_lines(const std::vector<std::string>& lines, const char* sep) {
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i > 0) out += sep;
        out += lines[i];
    }
    return out;
}

bool create_layout(
    IDWriteFactory* dwrite,
    const std::wstring& text,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    float max_w,
    float max_h,
    DWRITE_WORD_WRAPPING wrap,
    DWRITE_PARAGRAPH_ALIGNMENT valign,
    bool with_ellipsis,
    winrt::com_ptr<IDWriteTextLayout>& out_layout,
    DWRITE_TEXT_METRICS& out_metrics,
    std::vector<DWRITE_LINE_METRICS>& out_lines
) {
    if (!dwrite) return false;
    float scaled_sz = (font_size >= 9.0f) ? (font_size * notch_get_global_font_scale()) : font_size;
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, scaled_sz, L"en-US", fmt.put())) || !fmt) {
        return false;
    }
    fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    fmt->SetParagraphAlignment(valign);
    fmt->SetWordWrapping(wrap);
    if (with_ellipsis) {
        DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
        winrt::com_ptr<IDWriteInlineObject> ellipsis;
        if (SUCCEEDED(dwrite->CreateEllipsisTrimmingSign(fmt.get(), ellipsis.put())) && ellipsis) {
            fmt->SetTrimming(&trim, ellipsis.get());
        }
    }
    out_layout = nullptr;
    if (FAILED(dwrite->CreateTextLayout(
            text.c_str(), static_cast<UINT32>(text.size()), fmt.get(),
            std::max(1.0f, max_w), std::max(1.0f, max_h), out_layout.put())) || !out_layout) {
        return false;
    }
    if (FAILED(out_layout->GetMetrics(&out_metrics))) return false;
    UINT32 actual_lines = 0;
    out_layout->GetLineMetrics(nullptr, 0, &actual_lines);
    out_lines.resize(actual_lines);
    if (actual_lines > 0) {
        out_layout->GetLineMetrics(out_lines.data(), actual_lines, &actual_lines);
        out_lines.resize(actual_lines);
    }
    return true;
}

void trim_wide_surrogate_back(std::wstring& s) {
    if (s.empty()) return;
    if (s.size() >= 2) {
        wchar_t lo = s.back();
        wchar_t hi = s[s.size() - 2];
        if (lo >= 0xDC00 && lo <= 0xDFFF && hi >= 0xD800 && hi <= 0xDBFF) {
            s.pop_back();
        }
    }
    s.pop_back();
}

std::wstring clamp_wrapped_to_two_lines(
    IDWriteFactory* dwrite,
    const std::wstring& body_w,
    float font_size,
    float wrap_w,
    DWRITE_TEXT_METRICS& io_metrics,
    std::vector<DWRITE_LINE_METRICS>& io_lines
) {
    if (io_lines.size() <= 2) return body_w;
    size_t keep = static_cast<size_t>(io_lines[0].length) + static_cast<size_t>(io_lines[1].length);
    keep = std::min(keep, body_w.size());
    std::wstring trimmed = body_w.substr(0, keep);
    while (!trimmed.empty() && (trimmed.back() == L' ' || trimmed.back() == L'\r' || trimmed.back() == L'\n')) {
        trimmed.pop_back();
    }
    // Step back until appended ellipsis fits within 2 wrapped lines cleanly.
    for (int iter = 0; iter < 16; ++iter) {
        std::wstring candidate = trimmed + L"\u2026";
        winrt::com_ptr<IDWriteTextLayout> lay;
        DWRITE_TEXT_METRICS m{};
        std::vector<DWRITE_LINE_METRICS> lines;
        if (!create_layout(dwrite, candidate, font_size, DWRITE_FONT_WEIGHT_MEDIUM,
                wrap_w, 240.0f, DWRITE_WORD_WRAPPING_WRAP, DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
                false, lay, m, lines)) {
            return candidate;
        }
        if (lines.size() <= 2) {
            io_metrics = m;
            io_lines = std::move(lines);
            return candidate;
        }
        if (trimmed.empty()) break;
        trim_wide_surrogate_back(trimmed);
        while (!trimmed.empty() && (trimmed.back() == L' ' || trimmed.back() == L'\r' || trimmed.back() == L'\n')) {
            trimmed.pop_back();
        }
    }
    return trimmed + L"\u2026";
}

struct CachedBannerLayoutEntry {
    IDWriteFactory* dwrite = nullptr;
    int font_scale_q = 0;
    bool compact_pill = false;
    bool has_progress = false;
    bool has_dismiss = false;
    bool has_open_app = false;
    std::string title;
    std::string body;
    NotchNotifBannerLayout layout;
};

CachedBannerLayoutEntry& cached_banner_entry() {
    static CachedBannerLayoutEntry entry;
    return entry;
}

} // namespace

void notch_clear_notif_banner_cache() {
    cached_banner_entry() = CachedBannerLayoutEntry{};
}

NotchNotifBannerLayout compute_notch_notif_banner_layout(
    const NotchIdleNotifState& notif,
    IDWriteFactory* dwrite
) {
    int font_scale_q = static_cast<int>(std::round(notch_get_global_font_scale() * 1000.0f));
    bool has_progress = (notif.expires_at_ms > notif.created_ms && notif.duration_ms > 0);
    bool has_dismiss = notif.has_banner_dismiss();
    bool has_open_app = notif.has_banner_open_app();
    auto& cache = cached_banner_entry();
    if (cache.dwrite == dwrite &&
        cache.font_scale_q == font_scale_q &&
        cache.compact_pill == notif.compact_pill &&
        cache.has_progress == has_progress &&
        cache.has_dismiss == has_dismiss &&
        cache.has_open_app == has_open_app &&
        cache.title == notif.title &&
        cache.body == notif.body) {
        return cache.layout;
    }

    const float pad_right = has_open_app ? 68.0f : (has_dismiss ? 40.0f : kBannerPadRight);
    const float chrome_w = kBannerPadLeft + kBannerIconSize + kBannerIconGap + pad_right;
    const float max_text_w = std::max(140.0f, 460.0f - chrome_w);
    const float single_line_max_w = std::min(kBannerSingleLineMaxW, max_text_w);

    NotchNotifBannerLayout L{};
    L.pad_left = kBannerPadLeft;
    L.icon_size = kBannerIconSize;
    L.icon_gap = kBannerIconGap;
    L.pad_right = pad_right;
    L.bottom_reserve = has_progress ? 2.5f : 0.0f;

    std::string title_u8 = normalize_title_utf8(notif.title);
    auto body_lines = split_body_lines(notif.body);
    std::string inline_u8 = join_lines(body_lines, " \xC2\xB7 ");
    std::string multiline_u8 = join_lines(body_lines, "\n");

    L.title_w = utf8_to_wide_nb(title_u8);
    L.has_title = !L.title_w.empty();
    L.has_body = !inline_u8.empty();

    float scale = notch_get_global_font_scale();
    if (!dwrite) {
        L.single_row = notif.compact_pill || !L.has_body;
        L.body_w = utf8_to_wide_nb(inline_u8);
        float est_tw = static_cast<float>(L.title_w.size()) * 7.0f * scale;
        float est_bw = static_cast<float>(L.body_w.size()) * 6.2f * scale;
        if (L.single_row) {
            float needed = notif.compact_pill ? (est_tw + (L.has_body ? 8.0f + est_bw : 0.0f)) : est_tw;
            L.pill_w = std::clamp(std::ceil(needed + chrome_w), 156.0f, notif.compact_pill ? 420.0f : 460.0f);
            L.pill_h = std::ceil(std::max(48.0f, 38.0f * scale + L.bottom_reserve));
        } else {
            L.multiline = (body_lines.size() > 1 && est_bw > 215.0f) || (est_bw > single_line_max_w);
            float target = L.multiline ? std::clamp(std::max(est_tw, est_bw * 0.56f), 220.0f, max_text_w) : std::max(est_tw, est_bw);
            L.pill_w = std::clamp(std::ceil(target + chrome_w), 184.0f, 460.0f);
            L.pill_h = L.multiline ? 74.0f : 58.0f;
        }
        L.text_w = std::max(40.0f, L.pill_w - chrome_w);
        L.corner_rb_island = std::min(26.0f, L.pill_h * 0.43f);
        L.corner_rb_notch = 18.0f;
        L.ear_re = L.multiline ? 16.0f : 14.0f;
        return L;
    }

    winrt::com_ptr<IDWriteTextLayout> title_lay;
    DWRITE_TEXT_METRICS title_m{};
    std::vector<DWRITE_LINE_METRICS> title_lines;
    float title_full_w = 0.0f;
    if (L.has_title && create_layout(dwrite, L.title_w, 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            2000.0f, 60.0f, DWRITE_WORD_WRAPPING_NO_WRAP, DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
            false, title_lay, title_m, title_lines)) {
        title_full_w = std::ceil(title_m.widthIncludingTrailingWhitespace);
        L.title_h = std::ceil(title_m.height);
    } else {
        L.title_h = std::ceil(17.5f * scale);
    }
    L.title_width = title_full_w;

    // Compact inline pill or title-only notification -> balanced single row
    if (notif.compact_pill || !L.has_body) {
        L.single_row = true;
        L.body_font_size = 13.0f;
        L.body_w = utf8_to_wide_nb(inline_u8);
        float body_full_w = L.has_body
            ? measure_dwrite_text_width(dwrite, L.body_w, L"Segoe UI", L.body_font_size, DWRITE_FONT_WEIGHT_SEMI_BOLD)
            : 0.0f;
        float needed = title_full_w;
        if (notif.compact_pill && L.has_body) {
            needed += (L.has_title ? L.inline_gap : 0.0f) + body_full_w;
        }
        float min_w = notif.compact_pill ? 156.0f : 168.0f;
        float max_w = notif.compact_pill ? 420.0f : 460.0f;
        L.pill_w = std::clamp(std::ceil(needed + chrome_w), min_w, max_w);
        L.text_w = std::max(40.0f, L.pill_w - chrome_w);
        L.pill_h = std::ceil(std::max(48.0f, L.title_h + 22.0f + L.bottom_reserve));
        L.corner_rb_island = std::min(24.0f, L.pill_h * 0.50f);
        L.corner_rb_notch = 16.0f;
        L.ear_re = 14.0f;
        cache = CachedBannerLayoutEntry{ dwrite, font_scale_q, notif.compact_pill, has_progress, has_dismiss, has_open_app, notif.title, notif.body, L };
        return L;
    }

    // Standard notification banner with body: measure single-line width first
    std::wstring inline_w_str = utf8_to_wide_nb(inline_u8);
    winrt::com_ptr<IDWriteTextLayout> inline_lay;
    DWRITE_TEXT_METRICS inline_m{};
    std::vector<DWRITE_LINE_METRICS> inline_lm;
    float inline_full_w = 0.0f;
    float inline_line_h = std::ceil(16.5f * scale);
    if (create_layout(dwrite, inline_w_str, 12.5f, DWRITE_FONT_WEIGHT_MEDIUM,
            2400.0f, 60.0f, DWRITE_WORD_WRAPPING_NO_WRAP, DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
            false, inline_lay, inline_m, inline_lm)) {
        inline_full_w = std::ceil(inline_m.widthIncludingTrailingWhitespace);
        inline_line_h = std::ceil(inline_m.height);
    }

    bool explicit_multiline = (body_lines.size() > 1 && inline_full_w > 215.0f);
    bool long_single_line = (inline_full_w > single_line_max_w);
    L.multiline = explicit_multiline || long_single_line;

    if (!L.multiline) {
        L.body_font_size = 12.5f;
        L.body_w = std::move(inline_w_str);
        L.body_h = inline_line_h;
        L.row_gap = 1.0f;
        float needed = std::clamp(std::max(title_full_w, inline_full_w), 112.0f, max_text_w);
        L.pill_w = std::clamp(std::ceil(needed + chrome_w), 184.0f, 460.0f);
        L.text_w = L.pill_w - chrome_w;
        L.pad_top = 10.5f;
        L.pad_bottom = has_progress ? 12.5f : 10.5f;
        float content_h = (L.has_title ? (L.title_h + L.row_gap) : 0.0f) + L.body_h;
        L.pill_h = std::ceil(std::max(56.0f, content_h + L.pad_top + L.pad_bottom));
        L.corner_rb_island = std::min(24.0f, L.pill_h * 0.42f);
        L.corner_rb_notch = 18.0f;
        L.ear_re = 15.0f;
    } else {
        L.body_font_size = 12.0f;
        L.row_gap = 1.5f;
        std::wstring source_w = explicit_multiline ? utf8_to_wide_nb(multiline_u8) : inline_w_str;

        float wrap_w = max_text_w;
        if (explicit_multiline) {
            float max_seg_w = 0.0f;
            for (const auto& seg : body_lines) {
                float sw = measure_dwrite_text_width(dwrite, utf8_to_wide_nb(seg), L"Segoe UI", L.body_font_size, DWRITE_FONT_WEIGHT_MEDIUM);
                max_seg_w = std::max(max_seg_w, sw);
            }
            wrap_w = std::clamp(std::ceil(std::max(title_full_w, max_seg_w)), 180.0f, max_text_w);
        } else {
            float full_12_w = measure_dwrite_text_width(dwrite, source_w, L"Segoe UI", L.body_font_size, DWRITE_FONT_WEIGHT_MEDIUM);
            wrap_w = std::clamp(std::ceil(std::max({ title_full_w, full_12_w * 0.56f, 220.0f })), 220.0f, max_text_w);
        }

        winrt::com_ptr<IDWriteTextLayout> body_lay;
        DWRITE_TEXT_METRICS bm{};
        std::vector<DWRITE_LINE_METRICS> blines;
        create_layout(dwrite, source_w, L.body_font_size, DWRITE_FONT_WEIGHT_MEDIUM,
            wrap_w, 240.0f, DWRITE_WORD_WRAPPING_WRAP, DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
            false, body_lay, bm, blines);

        // If prose exceeded 2 lines at target width, widen toward max pill width before truncating.
        if (!explicit_multiline && blines.size() > 2 && wrap_w < max_text_w) {
            wrap_w = max_text_w;
            create_layout(dwrite, source_w, L.body_font_size, DWRITE_FONT_WEIGHT_MEDIUM,
                wrap_w, 240.0f, DWRITE_WORD_WRAPPING_WRAP, DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
                false, body_lay, bm, blines);
        }

        std::wstring final_body = clamp_wrapped_to_two_lines(dwrite, source_w, L.body_font_size, wrap_w, bm, blines);

        // Tighten horizontal pill width to hug the actual wrapped lines without triggering extra wrapping.
        float longest_w = std::ceil(std::max(title_full_w, bm.widthIncludingTrailingWhitespace) + 2.0f);
        float tight_w = std::clamp(longest_w, 180.0f, wrap_w);
        if (tight_w < wrap_w - 4.0f) {
            winrt::com_ptr<IDWriteTextLayout> check_lay;
            DWRITE_TEXT_METRICS check_m{};
            std::vector<DWRITE_LINE_METRICS> check_lines;
            if (create_layout(dwrite, final_body, L.body_font_size, DWRITE_FONT_WEIGHT_MEDIUM,
                    tight_w, 240.0f, DWRITE_WORD_WRAPPING_WRAP, DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
                    false, check_lay, check_m, check_lines) &&
                check_lines.size() <= std::max<size_t>(1, blines.size())) {
                wrap_w = tight_w;
                bm = check_m;
                blines = std::move(check_lines);
            }
        }

        L.body_w = std::move(final_body);
        L.text_w = std::clamp(wrap_w, 140.0f, max_text_w);
        L.pill_w = std::clamp(std::ceil(L.text_w + chrome_w), 184.0f, 460.0f);
        L.body_h = std::ceil(bm.height);
        L.pad_top = 11.0f;
        L.pad_bottom = has_progress ? 12.5f : 11.0f;
        float content_h = (L.has_title ? (L.title_h + L.row_gap) : 0.0f) + L.body_h;
        L.pill_h = std::ceil(std::max(58.0f, content_h + L.pad_top + L.pad_bottom));
        L.corner_rb_island = std::min(26.0f, L.pill_h * 0.36f);
        L.corner_rb_notch = 18.0f;
        L.ear_re = 16.0f;
    }

    cache = CachedBannerLayoutEntry{ dwrite, font_scale_q, notif.compact_pill, has_progress, has_dismiss, has_open_app, notif.title, notif.body, L };
    return L;
}

void draw_notch_notif_banner_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& body_rect,
    const NotchNotifBannerLayout& layout,
    D2D1_COLOR_F title_col,
    D2D1_COLOR_F body_col
) {
    if (!dc || !dwrite) return;
    float tl = body_rect.left + layout.pad_left + layout.icon_size + layout.icon_gap;
    float tr = body_rect.right - layout.pad_right;
    if (tr <= tl + 12.0f) return;

    float avail_w = tr - tl;
    float top_y = body_rect.top;
    float bot_y = body_rect.bottom - layout.bottom_reserve;
    if (bot_y <= top_y + 8.0f) return;

    winrt::com_ptr<ID2D1SolidColorBrush> title_br, body_br;
    if (FAILED(dc->CreateSolidColorBrush(title_col, title_br.put())) || !title_br) return;
    if (FAILED(dc->CreateSolidColorBrush(body_col, body_br.put())) || !body_br) return;

    D2D1_DRAW_TEXT_OPTIONS draw_opts = D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT;
    D2D1_MATRIX_3X2_F xf{};
    dc->GetTransform(&xf);
    if (std::abs(xf.m11 - 1.0f) > 0.001f || std::abs(xf.m22 - 1.0f) > 0.001f ||
        std::abs(xf.dx) > 0.001f || std::abs(xf.dy) > 0.001f) {
        draw_opts |= D2D1_DRAW_TEXT_OPTIONS_NO_SNAP;
    }

    dc->PushAxisAlignedClip(D2D1::RectF(tl, top_y, tr, bot_y), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    if (layout.single_row) {
        float row_h = bot_y - top_y;
        float title_box_w = layout.has_body
            ? std::min(avail_w, std::max(32.0f, layout.title_width))
            : avail_w;
        if (layout.has_body && layout.has_title && title_box_w > avail_w * 0.68f && avail_w > 110.0f) {
            title_box_w = avail_w * 0.65f;
        }
        if (layout.has_title) {
            winrt::com_ptr<IDWriteTextLayout> tlay;
            DWRITE_TEXT_METRICS tm{};
            std::vector<DWRITE_LINE_METRICS> tlm;
            if (create_layout(dwrite, layout.title_w, 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    title_box_w, row_h, DWRITE_WORD_WRAPPING_NO_WRAP, DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
                    true, tlay, tm, tlm)) {
                dc->DrawTextLayout(D2D1::Point2F(tl, top_y), tlay.get(), title_br.get(), draw_opts);
            }
        }
        float body_x = layout.has_title ? (tl + title_box_w + layout.inline_gap) : tl;
        if (layout.has_body && body_x + 12.0f < tr) {
            winrt::com_ptr<IDWriteTextLayout> blay;
            DWRITE_TEXT_METRICS bm{};
            std::vector<DWRITE_LINE_METRICS> blm;
            if (create_layout(dwrite, layout.body_w, layout.body_font_size, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    tr - body_x, row_h, DWRITE_WORD_WRAPPING_NO_WRAP, DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
                    true, blay, bm, blm)) {
                dc->DrawTextLayout(D2D1::Point2F(body_x, top_y), blay.get(), body_br.get(), draw_opts);
            }
        }
    } else {
        float block_h = (layout.has_title ? layout.title_h : 0.0f) +
                        ((layout.has_title && layout.has_body) ? layout.row_gap : 0.0f) +
                        (layout.has_body ? layout.body_h : 0.0f);
        float y = top_y + std::max(0.0f, ((bot_y - top_y) - block_h) * 0.5f);
        // Keep text flow locked to target layout width during expand morphs to avoid mid-animation re-wraps.
        float render_w = std::max(avail_w, layout.text_w);
        if (layout.has_title) {
            winrt::com_ptr<IDWriteTextLayout> tlay;
            DWRITE_TEXT_METRICS tm{};
            std::vector<DWRITE_LINE_METRICS> tlm;
            if (create_layout(dwrite, layout.title_w, 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    render_w, layout.title_h + 2.0f, DWRITE_WORD_WRAPPING_NO_WRAP, DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
                    true, tlay, tm, tlm)) {
                dc->DrawTextLayout(D2D1::Point2F(tl, y), tlay.get(), title_br.get(), draw_opts);
            }
            y += layout.title_h + layout.row_gap;
        }
        if (layout.has_body) {
            DWRITE_WORD_WRAPPING wrap = layout.multiline ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP;
            winrt::com_ptr<IDWriteTextLayout> blay;
            DWRITE_TEXT_METRICS bm{};
            std::vector<DWRITE_LINE_METRICS> blm;
            if (create_layout(dwrite, layout.body_w, layout.body_font_size, DWRITE_FONT_WEIGHT_MEDIUM,
                    render_w, layout.body_h + 4.0f, wrap, DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
                    !layout.multiline, blay, bm, blm)) {
                dc->DrawTextLayout(D2D1::Point2F(tl, y), blay.get(), body_br.get(), draw_opts);
            }
        }
    }

    dc->PopAxisAlignedClip();
}

} // namespace gili
