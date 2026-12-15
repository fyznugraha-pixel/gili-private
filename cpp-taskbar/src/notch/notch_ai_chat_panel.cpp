#include "notch/notch_ai_chat_panel.h"
#include "core/i18n.h"
#include "notch/notch_ai_markdown.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <list>
#include <memory>
#include <unordered_map>
#include <winrt/base.h>

namespace gili {
namespace {

bool pt_in_r(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

uint64_t fnv1a_hash(const std::string& s) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

struct CachedLinkRect {
    D2D1_RECT_F local_rc{}; // relative to block text origin
    std::string href;
};

struct CachedCodePillRect {
    D2D1_RECT_F local_rc{}; // relative to block text origin
};

struct CachedBlockLayout {
    AiMdBlockKind kind = AiMdBlockKind::Paragraph;
    int heading_level = 0;
    int list_indent = 0;
    std::wstring list_marker;
    std::string code_language;
    std::string raw_code_utf8;
    float y_offset = 0.0f;
    float height = 0.0f;
    float width = 0.0f;
    float text_x_offset = 0.0f;
    float text_y_offset = 0.0f;
    winrt::com_ptr<IDWriteTextLayout> layout;
    std::vector<CachedLinkRect> link_rects;
    std::vector<CachedCodePillRect> inline_code_rects;
};

struct CachedMsgBlocks {
    std::vector<CachedBlockLayout> blocks;
    float content_w = 48.0f;
    float content_h = 16.0f;
};

struct LayoutCacheSlot {
    std::shared_ptr<const CachedMsgBlocks> blocks;
    std::list<std::string>::iterator lru_it;
};

struct AiLayoutCache {
    static constexpr size_t kMaxEntries = 128;
    IDWriteFactory* factory = nullptr;
    std::unordered_map<std::string, LayoutCacheSlot> map;
    std::list<std::string> lru;
};

AiLayoutCache& ai_layout_cache() {
    thread_local AiLayoutCache cache;
    return cache;
}

winrt::com_ptr<IDWriteTextLayout> make_dwrite_layout(
    IDWriteFactory* dwrite,
    const std::wstring& text,
    const wchar_t* family,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    float max_w,
    const std::vector<AiMdInlineSpan>* spans = nullptr
) {
    if (!dwrite || text.empty() || max_w <= 8.0f) return nullptr;
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(
            family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, font_size, L"en-us", fmt.put()))) {
        return nullptr;
    }
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);

    winrt::com_ptr<IDWriteTextLayout> layout;
    if (FAILED(dwrite->CreateTextLayout(
            text.c_str(), static_cast<UINT32>(text.size()),
            fmt.get(), max_w, 4096.0f, layout.put()))) {
        return nullptr;
    }

    if (spans) {
        for (const auto& sp : *spans) {
            if (sp.length == 0) continue;
            DWRITE_TEXT_RANGE range{ sp.start, sp.length };
            if (sp.bold) layout->SetFontWeight(DWRITE_FONT_WEIGHT_SEMI_BOLD, range);
            if (sp.italic) layout->SetFontStyle(DWRITE_FONT_STYLE_ITALIC, range);
            if (sp.strike) layout->SetStrikethrough(TRUE, range);
            if (sp.code) {
                layout->SetFontFamilyName(L"Consolas", range);
                layout->SetFontSize(std::max(9.5f, font_size - 0.9f), range);
            }
            if (sp.is_link) {
                layout->SetUnderline(TRUE, range);
            }
        }
    }
    return layout;
}

void collect_span_hit_rects(
    IDWriteTextLayout* layout,
    const std::vector<AiMdInlineSpan>& spans,
    std::vector<CachedLinkRect>& out_links,
    std::vector<CachedCodePillRect>& out_codes
) {
    if (!layout || spans.empty()) return;
    for (const auto& sp : spans) {
        if ((!sp.is_link && !sp.code) || sp.length == 0) continue;
        UINT32 count = 0;
        layout->HitTestTextRange(sp.start, sp.length, 0.0f, 0.0f, nullptr, 0, &count);
        if (count == 0) continue;
        std::vector<DWRITE_HIT_TEST_METRICS> metrics(count);
        if (FAILED(layout->HitTestTextRange(sp.start, sp.length, 0.0f, 0.0f, metrics.data(), count, &count))) {
            continue;
        }
        for (UINT32 i = 0; i < count; ++i) {
            D2D1_RECT_F r = D2D1::RectF(
                metrics[i].left,
                metrics[i].top,
                metrics[i].left + metrics[i].width,
                metrics[i].top + metrics[i].height
            );
            if (sp.is_link) {
                out_links.push_back({ r, sp.href });
            } else if (sp.code) {
                out_codes.push_back({ D2D1::RectF(r.left - 2.0f, r.top, r.right + 2.0f, r.bottom) });
            }
        }
    }
}

std::shared_ptr<const CachedMsgBlocks> get_or_build_msg_blocks(
    IDWriteFactory* dwrite,
    const NotchAiMessage& msg,
    float max_text_w,
    bool is_user
) {
    if (!dwrite || msg.content.empty()) return nullptr;

    auto& cache = ai_layout_cache();
    if (cache.factory != dwrite) {
        cache.map.clear();
        cache.lru.clear();
        cache.factory = dwrite;
    }

    const float scale = notch_get_global_font_scale();
    const int width_q = static_cast<int>(std::round(max_text_w));
    const int scale_q = static_cast<int>(std::round(scale * 100.0f));
    const uint64_t chash = fnv1a_hash(msg.content);

    char key_buf[96];
    std::snprintf(
        key_buf, sizeof(key_buf), "%s|%llu|%d|%d|%d",
        msg.id.c_str(), static_cast<unsigned long long>(chash), width_q, scale_q, is_user ? 1 : 0
    );
    std::string key(key_buf);
    if (auto it = cache.map.find(key); it != cache.map.end()) {
        cache.lru.splice(cache.lru.begin(), cache.lru, it->second.lru_it);
        return it->second.blocks;
    }

    auto built = std::make_shared<CachedMsgBlocks>();
    const float base_size = 11.8f * scale;

    if (is_user) {
        CachedBlockLayout cb{};
        cb.kind = AiMdBlockKind::Paragraph;
        cb.layout = make_dwrite_layout(dwrite, ai_md_utf8_to_wide(msg.content), L"Segoe UI", base_size, DWRITE_FONT_WEIGHT_NORMAL, max_text_w);
        if (cb.layout) {
            DWRITE_TEXT_METRICS tm{};
            if (SUCCEEDED(cb.layout->GetMetrics(&tm))) {
                cb.width = std::clamp(tm.widthIncludingTrailingWhitespace + 2.0f, 32.0f, max_text_w);
                cb.height = std::max(16.0f, tm.height + 1.0f);
            }
        }
        built->content_w = cb.width;
        built->content_h = cb.height;
        built->blocks.push_back(std::move(cb));
    } else {
        auto parsed = parse_ai_markdown_blocks(msg.content);
        float y = 0.0f;
        float max_w_used = 48.0f;
        const float block_gap = 6.0f;

        for (size_t i = 0; i < parsed.size(); ++i) {
            const auto& blk = parsed[i];
            CachedBlockLayout cb{};
            cb.kind = blk.kind;
            cb.heading_level = blk.heading_level;
            cb.list_indent = blk.list_indent;
            cb.list_marker = blk.list_marker;
            cb.code_language = blk.code_language;
            cb.raw_code_utf8 = blk.raw_code_utf8;
            cb.y_offset = y;

            switch (blk.kind) {
                case AiMdBlockKind::HorizontalRule: {
                    cb.width = max_text_w;
                    cb.height = 8.0f;
                    max_w_used = max_text_w;
                    break;
                }
                case AiMdBlockKind::Heading: {
                    float hsz = (blk.heading_level == 1 ? 14.2f : (blk.heading_level == 2 ? 13.0f : 12.2f)) * scale;
                    cb.layout = make_dwrite_layout(dwrite, blk.display_text, L"Segoe UI", hsz, DWRITE_FONT_WEIGHT_SEMI_BOLD, max_text_w, &blk.spans);
                    if (cb.layout) {
                        DWRITE_TEXT_METRICS tm{};
                        if (SUCCEEDED(cb.layout->GetMetrics(&tm))) {
                            cb.width = std::min(max_text_w, tm.widthIncludingTrailingWhitespace + 2.0f);
                            cb.height = std::max(18.0f, tm.height + 2.0f);
                        }
                        collect_span_hit_rects(cb.layout.get(), blk.spans, cb.link_rects, cb.inline_code_rects);
                    }
                    max_w_used = std::max(max_w_used, cb.width);
                    break;
                }
                case AiMdBlockKind::CodeBlock: {
                    float code_pad_x = 9.0f;
                    float header_h = 22.0f;
                    float code_max_w = std::max(40.0f, max_text_w - code_pad_x * 2.0f);
                    std::wstring disp = blk.display_text.empty() ? L" " : blk.display_text;
                    cb.layout = make_dwrite_layout(dwrite, disp, L"Consolas", 10.9f * scale, DWRITE_FONT_WEIGHT_NORMAL, code_max_w);
                    float code_h = 16.0f;
                    if (cb.layout) {
                        DWRITE_TEXT_METRICS tm{};
                        if (SUCCEEDED(cb.layout->GetMetrics(&tm))) {
                            code_h = std::max(16.0f, tm.height + 2.0f);
                        }
                    }
                    cb.text_x_offset = code_pad_x;
                    cb.text_y_offset = header_h + 7.0f;
                    cb.width = max_text_w;
                    cb.height = header_h + code_h + 14.0f;
                    max_w_used = max_text_w;
                    break;
                }
                case AiMdBlockKind::ListItem: {
                    float indent_px = static_cast<float>(blk.list_indent) * 12.0f;
                    float marker_w = (blk.list_marker.size() > 2) ? 22.0f : 15.0f;
                    cb.text_x_offset = indent_px + marker_w;
                    float avail = std::max(40.0f, max_text_w - cb.text_x_offset);
                    cb.layout = make_dwrite_layout(dwrite, blk.display_text, L"Segoe UI", base_size, DWRITE_FONT_WEIGHT_NORMAL, avail, &blk.spans);
                    if (cb.layout) {
                        DWRITE_TEXT_METRICS tm{};
                        if (SUCCEEDED(cb.layout->GetMetrics(&tm))) {
                            cb.width = std::min(max_text_w, cb.text_x_offset + tm.widthIncludingTrailingWhitespace + 2.0f);
                            cb.height = std::max(16.0f, tm.height + 1.0f);
                        }
                        collect_span_hit_rects(cb.layout.get(), blk.spans, cb.link_rects, cb.inline_code_rects);
                    }
                    max_w_used = std::max(max_w_used, cb.width);
                    break;
                }
                case AiMdBlockKind::Blockquote: {
                    cb.text_x_offset = 10.0f;
                    cb.text_y_offset = 2.0f;
                    float avail = std::max(40.0f, max_text_w - cb.text_x_offset);
                    cb.layout = make_dwrite_layout(dwrite, blk.display_text, L"Segoe UI", base_size, DWRITE_FONT_WEIGHT_NORMAL, avail, &blk.spans);
                    if (cb.layout) {
                        DWRITE_TEXT_METRICS tm{};
                        if (SUCCEEDED(cb.layout->GetMetrics(&tm))) {
                            cb.width = std::min(max_text_w, cb.text_x_offset + tm.widthIncludingTrailingWhitespace + 2.0f);
                            cb.height = std::max(16.0f, tm.height + 4.0f);
                        }
                        collect_span_hit_rects(cb.layout.get(), blk.spans, cb.link_rects, cb.inline_code_rects);
                    }
                    max_w_used = std::max(max_w_used, cb.width);
                    break;
                }
                case AiMdBlockKind::Paragraph:
                default: {
                    cb.layout = make_dwrite_layout(dwrite, blk.display_text, L"Segoe UI", base_size, DWRITE_FONT_WEIGHT_NORMAL, max_text_w, &blk.spans);
                    if (cb.layout) {
                        DWRITE_TEXT_METRICS tm{};
                        if (SUCCEEDED(cb.layout->GetMetrics(&tm))) {
                            cb.width = std::min(max_text_w, tm.widthIncludingTrailingWhitespace + 2.0f);
                            cb.height = std::max(16.0f, tm.height + 1.0f);
                        }
                        collect_span_hit_rects(cb.layout.get(), blk.spans, cb.link_rects, cb.inline_code_rects);
                    }
                    max_w_used = std::max(max_w_used, cb.width);
                    break;
                }
            }

            float next_gap = block_gap;
            if (blk.kind == AiMdBlockKind::ListItem && i + 1 < parsed.size() && parsed[i + 1].kind == AiMdBlockKind::ListItem) {
                next_gap = 3.0f;
            }
            y += cb.height + next_gap;
            built->blocks.push_back(std::move(cb));
        }

        built->content_w = std::clamp(max_w_used, 48.0f, max_text_w);
        built->content_h = std::max(16.0f, y - block_gap);
    }

    if (cache.lru.size() >= AiLayoutCache::kMaxEntries) {
        cache.map.erase(cache.lru.back());
        cache.lru.pop_back();
    }
    cache.lru.push_front(key);
    std::shared_ptr<const CachedMsgBlocks> res = built;
    cache.map.emplace(std::move(key), LayoutCacheSlot{ res, cache.lru.begin() });
    return res;
}

void draw_single_line_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& text,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rect,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING,
    bool ellipsis = true,
    const wchar_t* family = L"Segoe UI"
) {
    if (!dc || !dwrite || text.empty()) return;
    float scaled = (font_size >= 9.0f) ? (font_size * notch_get_global_font_scale()) : font_size;
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(
            family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, scaled, L"en-us", fmt.put()))) {
        return;
    }
    fmt->SetTextAlignment(align);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    if (ellipsis) {
        DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
        winrt::com_ptr<IDWriteInlineObject> ell;
        if (SUCCEEDED(dwrite->CreateEllipsisTrimmingSign(fmt.get(), ell.put()))) {
            fmt->SetTrimming(&trim, ell.get());
        }
    }
    winrt::com_ptr<ID2D1SolidColorBrush> br;
    if (SUCCEEDED(dc->CreateSolidColorBrush(color, br.put()))) {
        dc->DrawText(text.c_str(), static_cast<UINT32>(text.size()), fmt.get(), rect, br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
}

struct AiChatRects {
    D2D1_RECT_F model_pill{};
    D2D1_RECT_F btn_history{};
    D2D1_RECT_F btn_new_chat{};
    D2D1_RECT_F btn_popout{};
    D2D1_RECT_F hist_back{};
    D2D1_RECT_F hist_clip{};
    D2D1_RECT_F msg_clip{};
    D2D1_RECT_F error_bar{};
    D2D1_RECT_F clip_bar{};
    D2D1_RECT_F clip_clear{};
    D2D1_RECT_F input_bar{};
    D2D1_RECT_F btn_attach{};
    D2D1_RECT_F input_text_rc{};
    D2D1_RECT_F btn_send{};
    D2D1_RECT_F setup_cta{};
    D2D1_RECT_F starter_chips[3]{};
    D2D1_RECT_F dropdown_panel{};
    D2D1_RECT_F dropdown_manage{};
    std::vector<D2D1_RECT_F> dropdown_items;
};

struct ActionCardBox {
    int action_idx = 0;
    D2D1_RECT_F card_rc{};
    D2D1_RECT_F open_btn_rc{};
    std::string tab_target;
};

struct BubbleLayout {
    int msg_idx = 0;
    bool is_user = false;
    bool has_footer = false;
    bool has_retry = false;
    D2D1_RECT_F bubble_rc{};
    D2D1_RECT_F content_origin{};
    D2D1_RECT_F copy_btn_rc{};
    D2D1_RECT_F retry_btn_rc{};
    std::shared_ptr<const CachedMsgBlocks> blocks;
    std::vector<ActionCardBox> action_cards;
};

AiChatRects compute_ai_chat_rects(
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& cr,
    const NotchAiChatState& st
) {
    AiChatRects r{};
    const float l = cr.left + 20.0f;
    const float rt = cr.right - 20.0f;
    const float top_y = cr.top + 2.0f;
    const float top_h = 26.0f;

    const bool ready = st.has_api_key || st.gili_free_available;
    const float popout_w = ready ? 58.0f : 84.0f;
    r.btn_popout = D2D1::RectF(rt - popout_w, top_y, rt, top_y + top_h);

    float cursor_x = r.btn_popout.left - 6.0f;
    r.btn_new_chat = D2D1::RectF(cursor_x - 26.0f, top_y, cursor_x, top_y + top_h);
    cursor_x = r.btn_new_chat.left - 6.0f;

    const float hist_w = st.conversations.empty() ? 26.0f : 42.0f;
    r.btn_history = D2D1::RectF(cursor_x - hist_w, top_y, cursor_x, top_y + top_h);
    cursor_x = r.btn_history.left - 8.0f;

    r.hist_back = D2D1::RectF(l, top_y, l + 68.0f, top_y + top_h);
    r.hist_clip = D2D1::RectF(l, top_y + top_h + 8.0f, rt, cr.bottom - 4.0f);

    std::string pill_lbl = !st.active_model_label.empty()
        ? st.active_model_label
        : (ready ? std::string("AI Ready") : tr("Belum Terhubung", "Not Connected"));
    float text_w = dwrite
        ? measure_dwrite_text_width(dwrite, ai_md_utf8_to_wide(pill_lbl), L"Segoe UI", 11.2f, DWRITE_FONT_WEIGHT_MEDIUM)
        : 120.0f;
    float pill_w = std::clamp(text_w + 42.0f, 114.0f, std::max(114.0f, std::min(250.0f, cursor_x - l)));
    r.model_pill = D2D1::RectF(l, top_y, l + pill_w, top_y + top_h);

    const float input_h = 36.0f;
    r.input_bar = D2D1::RectF(l, cr.bottom - 3.0f - input_h, rt, cr.bottom - 3.0f);
    r.btn_attach = D2D1::RectF(r.input_bar.left + 5.0f, r.input_bar.top + 5.0f, r.input_bar.left + 31.0f, r.input_bar.bottom - 5.0f);
    r.btn_send = D2D1::RectF(r.input_bar.right - 31.0f, r.input_bar.top + 5.0f, r.input_bar.right - 5.0f, r.input_bar.bottom - 5.0f);
    r.input_text_rc = D2D1::RectF(r.btn_attach.right + 7.0f, r.input_bar.top + 2.0f, r.btn_send.left - 7.0f, r.input_bar.bottom - 2.0f);

    float msg_bottom = r.input_bar.top - 7.0f;
    if (!st.attached_clipboard.empty()) {
        r.clip_bar = D2D1::RectF(l, msg_bottom - 22.0f, rt, msg_bottom);
        r.clip_clear = D2D1::RectF(r.clip_bar.right - 22.0f, r.clip_bar.top, r.clip_bar.right, r.clip_bar.bottom);
        msg_bottom = r.clip_bar.top - 5.0f;
    }
    if (!st.error_banner.empty()) {
        r.error_bar = D2D1::RectF(l, msg_bottom - 22.0f, rt, msg_bottom);
        msg_bottom = r.error_bar.top - 5.0f;
    }

    r.msg_clip = D2D1::RectF(l, top_y + top_h + 7.0f, rt, std::max(top_y + top_h + 44.0f, msg_bottom));

    const float cx = (r.msg_clip.left + r.msg_clip.right) * 0.5f;
    const float cy = (r.msg_clip.top + r.msg_clip.bottom) * 0.5f;
    const float msg_h = r.msg_clip.bottom - r.msg_clip.top;
    const bool compact_empty = (msg_h < 136.0f);
    if (compact_empty) {
        r.setup_cta = D2D1::RectF(cx - 82.0f, cy + 12.0f, cx + 82.0f, cy + 38.0f);
    } else {
        r.setup_cta = D2D1::RectF(cx - 86.0f, cy + 32.0f, cx + 86.0f, cy + 62.0f);
    }

    const float chip_gap = 8.0f;
    const float total_chip_w = std::min(520.0f, (r.msg_clip.right - r.msg_clip.left) - 12.0f);
    const float chip_w = (total_chip_w - chip_gap * 2.0f) / 3.0f;
    const float chip_x0 = cx - total_chip_w * 0.5f;
    const float chip_y = compact_empty ? (cy + 12.0f) : (cy + 28.0f);
    const float chip_h = compact_empty ? 25.0f : 28.0f;
    for (int i = 0; i < 3; ++i) {
        float x0 = chip_x0 + static_cast<float>(i) * (chip_w + chip_gap);
        r.starter_chips[i] = D2D1::RectF(x0, chip_y, x0 + chip_w, chip_y + chip_h);
    }

    if (st.model_dropdown_open) {
        const float item_h = 27.0f;
        const float footer_h = 28.0f;
        const float drop_top = r.model_pill.bottom + 5.0f;
        const float avail_drop_h = std::max(54.0f, (cr.bottom - 4.0f) - drop_top);
        const size_t max_fit = std::clamp(
            static_cast<size_t>(std::max(1.0f, std::floor((avail_drop_h - (footer_h + 20.0f)) / item_h))),
            static_cast<size_t>(1),
            static_cast<size_t>(6)
        );
        const size_t visible_count = std::min<size_t>(st.available_models.size(), max_fit);
        const float drop_w = std::min(264.0f, (rt - l) - 8.0f);
        const float drop_h = 8.0f + static_cast<float>(visible_count) * item_h + (visible_count > 0 ? 6.0f : 0.0f) + footer_h + 6.0f;
        r.dropdown_panel = D2D1::RectF(l, drop_top, l + drop_w, drop_top + drop_h);

        float iy = drop_top + 6.0f;
        r.dropdown_items.reserve(visible_count);
        for (size_t i = 0; i < visible_count; ++i) {
            r.dropdown_items.push_back(D2D1::RectF(l + 5.0f, iy, l + drop_w - 5.0f, iy + item_h - 2.0f));
            iy += item_h;
        }
        if (visible_count > 0) iy += 5.0f;
        r.dropdown_manage = D2D1::RectF(l + 5.0f, iy, l + drop_w - 5.0f, iy + footer_h - 2.0f);
    }
    return r;
}

std::vector<BubbleLayout> compute_bubble_layouts(
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& msg_clip,
    const NotchAiChatState& st,
    float& out_total_height
) {
    std::vector<BubbleLayout> out;
    out_total_height = 0.0f;
    if (st.messages.empty()) return out;

    const float area_w = std::max(100.0f, (msg_clip.right - msg_clip.left) - 8.0f);
    const float max_user_w = area_w * 0.76f;
    const float max_ast_w = area_w * 0.90f;
    const float pad_x = 12.0f;
    const float pad_y = 9.0f;
    const float gap_y = 8.0f;

    float y = 2.0f;
    out.reserve(st.messages.size());

    for (size_t idx = 0; idx < st.messages.size(); ++idx) {
        const auto& m = st.messages[idx];
        const bool is_last = (idx + 1 == st.messages.size());
        BubbleLayout bl{};
        bl.msg_idx = static_cast<int>(idx);
        bl.is_user = (m.role == "user");

        const float max_bub_w = bl.is_user ? max_user_w : max_ast_w;
        const float max_text_w = std::max(40.0f, max_bub_w - pad_x * 2.0f);

        float text_w = 56.0f;
        float text_h = 16.0f;
        if (!m.content.empty()) {
            bl.blocks = get_or_build_msg_blocks(dwrite, m, max_text_w, bl.is_user);
            if (bl.blocks) {
                text_w = bl.blocks->content_w;
                text_h = bl.blocks->content_h;
            }
        } else if (m.is_streaming) {
            text_w = 54.0f;
            text_h = 16.0f;
        } else {
            text_h = 0.0f;
        }

        const float action_h = m.actions.empty() ? 0.0f : (static_cast<float>(m.actions.size()) * 32.0f + (text_h > 0.0f ? 6.0f : 0.0f));
        bl.has_retry = (!bl.is_user && is_last && !m.is_streaming && st.can_retry);
        bl.has_footer = (!bl.is_user && !m.is_streaming && (!m.content.empty() || bl.has_retry));
        const float footer_h = bl.has_footer ? 22.0f : 0.0f;
        const float min_bub_w = !m.actions.empty() ? std::min(max_bub_w, 290.0f)
            : (bl.has_footer ? (bl.has_retry ? 196.0f : 148.0f) : 56.0f);
        const float bub_w = std::clamp(text_w + pad_x * 2.0f, min_bub_w, max_bub_w);
        const float bub_h = pad_y * 2.0f + text_h + action_h + footer_h;

        float bx0 = bl.is_user ? (msg_clip.right - 6.0f - bub_w) : msg_clip.left;
        bl.bubble_rc = D2D1::RectF(bx0, y, bx0 + bub_w, y + bub_h);
        bl.content_origin = D2D1::RectF(bx0 + pad_x, y + pad_y, bx0 + bub_w - pad_x, y + pad_y + text_h);

        if (!m.actions.empty()) {
            float ay = bl.content_origin.bottom + (text_h > 0.0f ? 6.0f : 0.0f);
            for (size_t ai = 0; ai < m.actions.size(); ++ai) {
                ActionCardBox ac{};
                ac.action_idx = static_cast<int>(ai);
                ac.tab_target = m.actions[ai].tab_target;
                ac.card_rc = D2D1::RectF(bx0 + pad_x, ay, bx0 + bub_w - pad_x, ay + 27.0f);
                if (!ac.tab_target.empty()) {
                    ac.open_btn_rc = D2D1::RectF(ac.card_rc.right - 56.0f, ac.card_rc.top + 3.0f, ac.card_rc.right - 4.0f, ac.card_rc.bottom - 3.0f);
                }
                bl.action_cards.push_back(std::move(ac));
                ay += 32.0f;
            }
        }

        if (bl.has_footer) {
            float fy = bl.bubble_rc.bottom - 22.0f;
            bl.copy_btn_rc = D2D1::RectF(bl.bubble_rc.right - 56.0f, fy, bl.bubble_rc.right - 8.0f, fy + 17.0f);
            if (bl.has_retry) {
                bl.retry_btn_rc = D2D1::RectF(bl.copy_btn_rc.left - 60.0f, fy, bl.copy_btn_rc.left - 4.0f, fy + 17.0f);
            }
        }

        y += bub_h + gap_y;
        out.push_back(std::move(bl));
    }

    out_total_height = std::max(0.0f, y - 2.0f);
    return out;
}

LucideIcon icon_for_action_type(const std::string& type) {
    if (type.find("todo") != std::string::npos) return LucideIcon::ListTodo;
    if (type.find("note") != std::string::npos) return LucideIcon::FileText;
    if (type.find("pomodoro") != std::string::npos) return LucideIcon::Timer;
    if (type.find("music") != std::string::npos) return LucideIcon::Music2;
    if (type.find("water") != std::string::npos) return LucideIcon::Droplet;
    if (type.find("prayer") != std::string::npos) return LucideIcon::Moon;
    if (type.find("system") != std::string::npos) return LucideIcon::Sliders;
    return LucideIcon::ExternalLink;
}

D2D1_COLOR_F accent_for_action_type(const std::string& type, float alpha) {
    if (type.find("todo") != std::string::npos) return D2D1::ColorF(0.204f, 0.780f, 0.349f, alpha);
    if (type.find("note") != std::string::npos) return D2D1::ColorF(0.918f, 0.702f, 0.031f, alpha);
    if (type.find("pomodoro") != std::string::npos) return D2D1::ColorF(1.0f, 0.624f, 0.039f, alpha);
    if (type.find("music") != std::string::npos) return D2D1::ColorF(1.0f, 0.216f, 0.373f, alpha);
    if (type.find("water") != std::string::npos) return D2D1::ColorF(0.055f, 0.647f, 0.914f, alpha);
    if (type.find("prayer") != std::string::npos) return D2D1::ColorF(0.063f, 0.725f, 0.506f, alpha);
    return D2D1::ColorF(0.039f, 0.518f, 1.0f, alpha);
}

const wchar_t* starter_chip_label(int idx) {
    switch (idx) {
        case 0: return trw(L"Ringkas papan klip", L"Summarize clipboard");
        case 1: return trw(L"Tambah tugas cepat", L"Quick add a task");
        case 2:
        default: return trw(L"Catat ide di Note", L"Save a quick note");
    }
}

std::string upper_ascii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

} // namespace

void notch_clear_ai_chat_layout_cache() {
    auto& cache = ai_layout_cache();
    cache.map.clear();
    cache.lru.clear();
    cache.factory = nullptr;
}

void populate_demo_ai_chat_state(NotchAiChatState& st) {
    st.has_api_key = true;
    st.gili_free_available = false;
    st.using_gili_free = false;
    st.can_retry = true;
    st.active_conv_id = "demo_1";
    st.active_provider = "openai";
    st.active_model_id = "gpt-4o-mini";
    st.active_model_label = "GPT-4o Mini";
    st.available_models = {
        { "openai", "gpt-4o-mini", "GPT-4o Mini", false },
        { "claude", "claude-3-5-sonnet-latest", "Claude Sonnet 3.5", false },
        { "gemini", "gemini-2.5-flash", "Gemini 2.5 Flash", false }
    };
    st.conversations = {
        { "demo_1", "Native C++ Notch Demo", "Added task and rendered markdown...", 2, 1, true }
    };
    NotchAiMessage m1{ "d1", "user", "Tambahkan tugas review PR jam 19:00 dan jelaskan contoh Rust singkat", "", false, false, {} };
    NotchAiMessage m2{
        "d2",
        "assistant",
        "### Siap, tugas ditambahkan!\n\n- **Native Direct2D** dengan *rich markdown* dan `inline code`\n- Terhubung langsung ke semua tab Notch\n\n```rust\nfn greet(name: &str) {\n    println!(\"Halo, {name}!\");\n}\n```",
        "GPT-4o Mini",
        false,
        false,
        { { "add_todo", true, "Tugas ditambahkan: \"Review PR\"", "todo" } }
    };
    st.messages = { std::move(m1), std::move(m2) };
    st.is_streaming = false;
    st.error_banner.clear();
    st.has_synced_once = true;
}

std::string ai_chat_starter_prompt(int chip_idx) {
    if (is_id_ui()) {
        switch (chip_idx) {
            case 0: return "Ringkas isi papan klip ini jadi poin-poin singkat.";
            case 1: return "Tambahkan ke To-Do List: ";
            case 2:
            default: return "Buatkan Mini Note berjudul ";
        }
    }
    switch (chip_idx) {
        case 0: return "Summarize this clipboard text into concise bullet points.";
        case 1: return "Add to my To-Do List: ";
        case 2:
        default: return "Create a Mini Note titled ";
    }
}

float ai_chat_compute_max_scroll_y(
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchAiChatState& state
) {
    AiChatRects rc = compute_ai_chat_rects(dwrite, content_rect, state);
    float total_h = 0.0f;
    compute_bubble_layouts(dwrite, rc.msg_clip, state, total_h);
    float visible_h = std::max(1.0f, rc.msg_clip.bottom - rc.msg_clip.top);
    return std::max(0.0f, total_h - visible_h);
}

float ai_chat_compute_history_max_scroll_y(
    const D2D1_RECT_F& content_rect,
    const NotchAiChatState& state
) {
    AiChatRects rc = compute_ai_chat_rects(nullptr, content_rect, state);
    float total_h = static_cast<float>(state.conversations.size()) * 54.0f;
    float visible_h = std::max(1.0f, rc.hist_clip.bottom - rc.hist_clip.top);
    return std::max(0.0f, total_h - visible_h);
}

void draw_notch_ai_chat_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchAiChatState& st,
    const NotchAiChatInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    AiChatRects rc = compute_ai_chat_rects(dwrite, content_rect, st);
    const bool ready = st.has_api_key || st.gili_free_available;
    const uint64_t now_ms = GetTickCount64();

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.08f, 0.10f, 0.14f, alpha) : D2D1::ColorF(1, 1, 1, 0.95f * alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.30f, 0.34f, 0.42f, alpha) : D2D1::ColorF(1, 1, 1, 0.68f * alpha);
    D2D1_COLOR_F dim = is_light ? D2D1::ColorF(0.45f, 0.49f, 0.56f, alpha) : D2D1::ColorF(1, 1, 1, 0.46f * alpha);
    D2D1_COLOR_F blue = D2D1::ColorF(0.039f, 0.518f, 1.0f, alpha);
    D2D1_COLOR_F link_col = is_light ? D2D1::ColorF(0.145f, 0.388f, 0.922f, alpha) : D2D1::ColorF(0.376f, 0.647f, 0.980f, alpha);
    D2D1_COLOR_F green = D2D1::ColorF(0.188f, 0.820f, 0.345f, alpha);
    D2D1_COLOR_F amber = D2D1::ColorF(1.0f, 0.624f, 0.039f, alpha);
    D2D1_COLOR_F red = D2D1::ColorF(1.0f, 0.271f, 0.227f, alpha);

    winrt::com_ptr<ID2D1SolidColorBrush> pill_bg, pill_hov, pill_brd, blue_br, blue_soft, blue_brd,
        user_bub, ast_bub, ast_brd, err_bg, err_brd, fg_br, sub_br, white_br, green_br, amber_br, red_bg,
        input_bg, focus_brd, drop_bg, drop_brd, scroll_br, code_card_bg, code_hdr_bg, inline_code_bg, quote_bar_br, hr_br;

    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.36f * alpha), pill_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), pill_hov.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.15f * alpha), pill_brd.put());
    dc->CreateSolidColorBrush(blue, blue_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.039f, 0.518f, 1.0f, 0.16f * alpha), blue_soft.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.039f, 0.518f, 1.0f, 0.46f * alpha), blue_brd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.039f, 0.518f, 1.0f, 0.90f * alpha), user_bub.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.055f * alpha) : D2D1::ColorF(0.07f, 0.08f, 0.12f, 0.48f * alpha), ast_bub.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.11f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), ast_brd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.271f, 0.227f, 0.15f * alpha), err_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.271f, 0.227f, 0.42f * alpha), err_brd.put());
    dc->CreateSolidColorBrush(fg, fg_br.put());
    dc->CreateSolidColorBrush(sub, sub_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), white_br.put());
    dc->CreateSolidColorBrush(green, green_br.put());
    dc->CreateSolidColorBrush(amber, amber_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(1.0f, 0.271f, 0.227f, 0.22f * alpha), red_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.055f * alpha) : D2D1::ColorF(0.05f, 0.06f, 0.09f, 0.50f * alpha), input_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.039f, 0.518f, 1.0f, 0.72f * alpha), focus_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0.96f, 0.97f, 0.99f, 0.97f * alpha) : D2D1::ColorF(0.09f, 0.10f, 0.14f, 0.97f * alpha), drop_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.16f * alpha) : D2D1::ColorF(1, 1, 1, 0.20f * alpha), drop_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.18f * alpha) : D2D1::ColorF(1, 1, 1, 0.22f * alpha), scroll_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.055f * alpha) : D2D1::ColorF(0.02f, 0.03f, 0.05f, 0.62f * alpha), code_card_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(1, 1, 1, 0.06f * alpha), code_hdr_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.11f * alpha), inline_code_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.510f, 0.965f, 0.70f * alpha), quote_bar_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), hr_br.put());

    // History Sub-View
    if (st.history_open) {
        if (pill_bg && pill_brd) {
            bool hov_back = (inter.hovered == NotchAiChatHitZone::HistoryBackBtn);
            dc->FillRoundedRectangle(D2D1::RoundedRect(rc.hist_back, 13.0f, 13.0f), hov_back ? pill_hov.get() : pill_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.hist_back, 13.0f, 13.0f), pill_brd.get(), 1.0f);
            float by = (rc.hist_back.top + rc.hist_back.bottom) * 0.5f;
            draw_lucide_icon(dc, LucideIcon::ChevronLeft, rc.hist_back.left + 12.0f, by, 12.0f, hov_back ? fg : sub, 2.0f);
            draw_single_line_text(
                dc, dwrite, trw(L"Kembali", L"Back"), 10.8f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(rc.hist_back.left + 21.0f, rc.hist_back.top, rc.hist_back.right - 6.0f, rc.hist_back.bottom),
                hov_back ? fg : sub
            );
        }

        draw_single_line_text(
            dc, dwrite, trw(L"Riwayat Obrolan", L"Chat History"), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(rc.hist_back.right + 8.0f, rc.hist_back.top, rc.btn_new_chat.left - 8.0f, rc.hist_back.bottom),
            fg, DWRITE_TEXT_ALIGNMENT_CENTER
        );

        if (pill_bg && pill_brd) {
            bool hov_new = (inter.hovered == NotchAiChatHitZone::NewChatBtn);
            dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_new_chat, 13.0f, 13.0f), hov_new ? pill_hov.get() : pill_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.btn_new_chat, 13.0f, 13.0f), pill_brd.get(), 1.0f);
            draw_lucide_icon(
                dc, LucideIcon::Plus,
                (rc.btn_new_chat.left + rc.btn_new_chat.right) * 0.5f,
                (rc.btn_new_chat.top + rc.btn_new_chat.bottom) * 0.5f,
                12.5f, hov_new ? fg : sub, 2.1f
            );

            bool hov_pop = (inter.hovered == NotchAiChatHitZone::PopOutBtn);
            dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_popout, 13.0f, 13.0f), hov_pop ? pill_hov.get() : pill_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.btn_popout, 13.0f, 13.0f), pill_brd.get(), 1.0f);
            float py = (rc.btn_popout.top + rc.btn_popout.bottom) * 0.5f;
            draw_lucide_icon(dc, LucideIcon::ExternalLink, rc.btn_popout.left + 13.0f, py, 11.0f, hov_pop ? fg : sub, 2.0f);
            draw_single_line_text(
                dc, dwrite, L"Full", 10.6f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(rc.btn_popout.left + 23.0f, rc.btn_popout.top, rc.btn_popout.right - 6.0f, rc.btn_popout.bottom),
                hov_pop ? fg : sub
            );
        }

        dc->PushAxisAlignedClip(rc.hist_clip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        if (st.conversations.empty()) {
            float cy = (rc.hist_clip.top + rc.hist_clip.bottom) * 0.5f;
            draw_single_line_text(
                dc, dwrite, trw(L"Belum ada riwayat percakapan tersimpan", L"No saved conversations yet"),
                11.8f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(rc.hist_clip.left, cy - 12.0f, rc.hist_clip.right, cy + 12.0f),
                sub, DWRITE_TEXT_ALIGNMENT_CENTER
            );
        } else {
            float y = rc.hist_clip.top - st.history_scroll_y;
            for (size_t i = 0; i < st.conversations.size(); ++i) {
                const auto& c = st.conversations[i];
                D2D1_RECT_F card = D2D1::RectF(rc.hist_clip.left, y, rc.hist_clip.right - 4.0f, y + 48.0f);
                D2D1_RECT_F del_rc = D2D1::RectF(card.right - 30.0f, card.top + 10.0f, card.right - 6.0f, card.bottom - 10.0f);
                if (card.bottom >= rc.hist_clip.top && card.top <= rc.hist_clip.bottom) {
                    bool hov = (inter.hovered == NotchAiChatHitZone::HistoryItem && inter.hovered_index == static_cast<int>(i));
                    bool hov_del = (inter.hovered == NotchAiChatHitZone::HistoryDeleteBtn && inter.hovered_index == static_cast<int>(i));
                    ID2D1SolidColorBrush* bg = c.active ? blue_soft.get() : (hov ? pill_hov.get() : ast_bub.get());
                    ID2D1SolidColorBrush* brd = c.active ? blue_brd.get() : ast_brd.get();
                    if (bg) dc->FillRoundedRectangle(D2D1::RoundedRect(card, 11.0f, 11.0f), bg);
                    if (brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(card, 11.0f, 11.0f), brd, 1.0f);

                    std::wstring count_tag = std::to_wstring(c.message_count) + (is_id_ui() ? L" pesan" : L" msgs");
                    draw_single_line_text(
                        dc, dwrite, ai_md_utf8_to_wide(c.title), 11.6f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                        D2D1::RectF(card.left + 12.0f, card.top + 6.0f, del_rc.left - 62.0f, card.top + 23.0f),
                        c.active ? link_col : fg
                    );
                    draw_single_line_text(
                        dc, dwrite, count_tag, 9.8f, DWRITE_FONT_WEIGHT_NORMAL,
                        D2D1::RectF(del_rc.left - 60.0f, card.top + 6.0f, del_rc.left - 4.0f, card.top + 23.0f),
                        dim, DWRITE_TEXT_ALIGNMENT_TRAILING
                    );
                    draw_single_line_text(
                        dc, dwrite, ai_md_utf8_to_wide(c.preview), 10.3f, DWRITE_FONT_WEIGHT_NORMAL,
                        D2D1::RectF(card.left + 12.0f, card.top + 24.0f, del_rc.left - 8.0f, card.bottom - 5.0f),
                        sub
                    );

                    if (hov_del && red_bg) {
                        dc->FillRoundedRectangle(D2D1::RoundedRect(del_rc, 7.0f, 7.0f), red_bg.get());
                    }
                    draw_lucide_icon(
                        dc, LucideIcon::Trash2,
                        (del_rc.left + del_rc.right) * 0.5f,
                        (del_rc.top + del_rc.bottom) * 0.5f,
                        12.0f, hov_del ? red : dim, 2.0f
                    );
                }
                y += 54.0f;
            }
        }
        dc->PopAxisAlignedClip();
        return;
    }

    // 1. Top Action Bar: Model Pill | History | New Chat | Pop-out Full AI
    if (pill_bg && pill_brd) {
        bool hov_pill = (inter.hovered == NotchAiChatHitZone::ModelPill) || st.model_dropdown_open;
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.model_pill, 13.0f, 13.0f), hov_pill ? pill_hov.get() : pill_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.model_pill, 13.0f, 13.0f), st.model_dropdown_open ? focus_brd.get() : pill_brd.get(), 1.0f);
    }
    float pill_cy = (rc.model_pill.top + rc.model_pill.bottom) * 0.5f;
    if (ready && green_br) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rc.model_pill.left + 12.0f, pill_cy), 3.4f, 3.4f), green_br.get());
    } else if (amber_br) {
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rc.model_pill.left + 12.0f, pill_cy), 3.4f, 3.4f), amber_br.get());
    }
    std::string pill_lbl = !st.active_model_label.empty()
        ? st.active_model_label
        : (ready ? std::string("AI Ready") : tr("Belum Terhubung", "Not Connected"));
    draw_single_line_text(
        dc, dwrite, ai_md_utf8_to_wide(pill_lbl), 11.2f, DWRITE_FONT_WEIGHT_MEDIUM,
        D2D1::RectF(rc.model_pill.left + 21.0f, rc.model_pill.top, rc.model_pill.right - 20.0f, rc.model_pill.bottom),
        fg
    );
    draw_lucide_icon(
        dc, st.model_dropdown_open ? LucideIcon::ChevronUp : LucideIcon::ChevronDown,
        rc.model_pill.right - 12.0f, pill_cy, 11.0f, sub, 2.0f
    );

    if (pill_bg && pill_brd) {
        // History button
        bool hov_h = (inter.hovered == NotchAiChatHitZone::HistoryBtn);
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_history, 13.0f, 13.0f), hov_h ? pill_hov.get() : pill_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.btn_history, 13.0f, 13.0f), pill_brd.get(), 1.0f);
        float hcy = (rc.btn_history.top + rc.btn_history.bottom) * 0.5f;
        if (st.conversations.empty()) {
            draw_lucide_icon(dc, LucideIcon::Clock, (rc.btn_history.left + rc.btn_history.right) * 0.5f, hcy, 11.5f, hov_h ? fg : sub, 2.0f);
        } else {
            draw_lucide_icon(dc, LucideIcon::Clock, rc.btn_history.left + 12.5f, hcy, 11.0f, hov_h ? fg : sub, 2.0f);
            draw_single_line_text(
                dc, dwrite, std::to_wstring(st.conversations.size()), 10.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(rc.btn_history.left + 20.0f, rc.btn_history.top, rc.btn_history.right - 4.0f, rc.btn_history.bottom),
                hov_h ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER, false
            );
        }

        // New Chat button
        bool hov_n = (inter.hovered == NotchAiChatHitZone::NewChatBtn);
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_new_chat, 13.0f, 13.0f), hov_n ? pill_hov.get() : pill_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.btn_new_chat, 13.0f, 13.0f), pill_brd.get(), 1.0f);
        draw_lucide_icon(
            dc, LucideIcon::Plus,
            (rc.btn_new_chat.left + rc.btn_new_chat.right) * 0.5f,
            (rc.btn_new_chat.top + rc.btn_new_chat.bottom) * 0.5f,
            12.2f, hov_n ? fg : sub, 2.1f
        );

        // Pop-out Full / API Key button
        bool hov_p = (inter.hovered == NotchAiChatHitZone::PopOutBtn);
        ID2D1SolidColorBrush* bg_use = (!ready && blue_soft) ? blue_soft.get() : (hov_p ? pill_hov.get() : pill_bg.get());
        ID2D1SolidColorBrush* brd_use = (!ready && blue_brd) ? blue_brd.get() : pill_brd.get();
        D2D1_COLOR_F tc = !ready ? blue : (hov_p ? fg : sub);
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_popout, 13.0f, 13.0f), bg_use);
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.btn_popout, 13.0f, 13.0f), brd_use, 1.0f);
        float py = (rc.btn_popout.top + rc.btn_popout.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::ExternalLink, rc.btn_popout.left + 13.0f, py, 11.0f, tc, 2.0f);
        draw_single_line_text(
            dc, dwrite, ready ? L"Full" : L"API Key", 10.6f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(rc.btn_popout.left + 23.0f, rc.btn_popout.top, rc.btn_popout.right - 6.0f, rc.btn_popout.bottom),
            tc
        );
    }

    // 2. Scrollable Conversation Viewport
    dc->PushAxisAlignedClip(rc.msg_clip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    if (st.messages.empty()) {
        const float cx = (rc.msg_clip.left + rc.msg_clip.right) * 0.5f;
        const float cy = (rc.msg_clip.top + rc.msg_clip.bottom) * 0.5f;
        const bool compact_empty = ((rc.msg_clip.bottom - rc.msg_clip.top) < 136.0f);

        if (compact_empty) {
            std::wstring title_w = ready
                ? trw(L"Tanya AI & kontrol semua tab Notch", L"Ask AI & control all Notch tabs")
                : trw(L"Hubungkan AI di Notch", L"Connect AI in Notch");
            float tw = measure_dwrite_text_width(dwrite, title_w, L"Segoe UI", 12.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
            float row_w = std::min(rc.msg_clip.right - rc.msg_clip.left - 8.0f, 24.0f + 8.0f + tw);
            float rx = cx - row_w * 0.5f;
            float row_cy = cy - 25.0f;
            D2D1_RECT_F badge = D2D1::RectF(rx, row_cy - 11.0f, rx + 22.0f, row_cy + 11.0f);
            if (blue_soft && blue_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(badge, 7.0f, 7.0f), blue_soft.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(badge, 7.0f, 7.0f), blue_brd.get(), 1.0f);
            }
            draw_lucide_icon(dc, LucideIcon::MessageCircle, rx + 11.0f, row_cy, 12.5f, blue, 2.0f);
            draw_single_line_text(
                dc, dwrite, title_w, 12.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                D2D1::RectF(rx + 30.0f, row_cy - 10.0f, rx + row_w + 4.0f, row_cy + 10.0f), fg
            );

            if (!ready) {
                draw_single_line_text(
                    dc, dwrite,
                    trw(L"Tambahkan API key OpenAI, Claude, Gemini, DeepSeek, atau proxy lokal", L"Add an OpenAI, Claude, Gemini, DeepSeek, or local proxy key"),
                    10.2f, DWRITE_FONT_WEIGHT_NORMAL,
                    D2D1::RectF(rc.msg_clip.left + 12.0f, cy - 11.0f, rc.msg_clip.right - 12.0f, cy + 5.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER
                );
                if (blue_br) {
                    bool hov_cta = (inter.hovered == NotchAiChatHitZone::SetupKeyBtn);
                    winrt::com_ptr<ID2D1SolidColorBrush> cta_br;
                    dc->CreateSolidColorBrush(hov_cta ? D2D1::ColorF(0.14f, 0.58f, 1.0f, alpha) : blue, cta_br.put());
                    if (cta_br) dc->FillRoundedRectangle(D2D1::RoundedRect(rc.setup_cta, 10.0f, 10.0f), cta_br.get());
                    draw_single_line_text(
                        dc, dwrite, trw(L"Hubungkan API Key", L"Connect API Key"), 11.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                        rc.setup_cta, D2D1::ColorF(1, 1, 1, alpha), DWRITE_TEXT_ALIGNMENT_CENTER
                    );
                }
            } else {
                std::wstring sub_txt = ai_md_utf8_to_wide(pill_lbl) + std::wstring(
                    trw(L" \u00B7 Klik kolom chat di bawah untuk mulai percakapan", L" \u00B7 Click the chat box below to start chatting")
                );
                draw_single_line_text(
                    dc, dwrite, sub_txt, 10.2f, DWRITE_FONT_WEIGHT_NORMAL,
                    D2D1::RectF(rc.msg_clip.left + 6.0f, cy - 11.0f, rc.msg_clip.right - 6.0f, cy + 5.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER
                );
                for (int i = 0; i < 3; ++i) {
                    bool hov = (inter.hovered == NotchAiChatHitZone::EmptyStarterChip && inter.hovered_index == i);
                    if (pill_bg && pill_brd) {
                        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.starter_chips[i], 9.0f, 9.0f), hov ? pill_hov.get() : pill_bg.get());
                        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.starter_chips[i], 9.0f, 9.0f), hov ? blue_brd.get() : pill_brd.get(), 1.0f);
                    }
                    draw_single_line_text(
                        dc, dwrite, starter_chip_label(i), 10.3f, DWRITE_FONT_WEIGHT_MEDIUM,
                        D2D1::RectF(rc.starter_chips[i].left + 8.0f, rc.starter_chips[i].top, rc.starter_chips[i].right - 8.0f, rc.starter_chips[i].bottom),
                        hov ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER
                    );
                }
            }
        } else {
            D2D1_RECT_F badge = D2D1::RectF(cx - 20.0f, cy - 62.0f, cx + 20.0f, cy - 22.0f);
            if (blue_soft && blue_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(badge, 13.0f, 13.0f), blue_soft.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(badge, 13.0f, 13.0f), blue_brd.get(), 1.0f);
            }
            draw_lucide_icon(dc, LucideIcon::MessageCircle, cx, cy - 42.0f, 18.0f, blue, 2.0f);

            if (!ready) {
                draw_single_line_text(
                    dc, dwrite, trw(L"Hubungkan AI di Notch", L"Connect AI in Notch"), 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(rc.msg_clip.left, cy - 15.0f, rc.msg_clip.right, cy + 5.0f), fg, DWRITE_TEXT_ALIGNMENT_CENTER
                );
                draw_single_line_text(
                    dc, dwrite,
                    trw(L"Tambahkan API key OpenAI, Claude, Gemini, DeepSeek, atau proxy lokal", L"Add an OpenAI, Claude, Gemini, DeepSeek, or local proxy key"),
                    10.6f, DWRITE_FONT_WEIGHT_NORMAL,
                    D2D1::RectF(rc.msg_clip.left + 12.0f, cy + 5.0f, rc.msg_clip.right - 12.0f, cy + 23.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER
                );
                if (blue_br) {
                    bool hov_cta = (inter.hovered == NotchAiChatHitZone::SetupKeyBtn);
                    winrt::com_ptr<ID2D1SolidColorBrush> cta_br;
                    dc->CreateSolidColorBrush(hov_cta ? D2D1::ColorF(0.14f, 0.58f, 1.0f, alpha) : blue, cta_br.put());
                    if (cta_br) dc->FillRoundedRectangle(D2D1::RoundedRect(rc.setup_cta, 11.0f, 11.0f), cta_br.get());
                    draw_single_line_text(
                        dc, dwrite, trw(L"Hubungkan API Key", L"Connect API Key"), 11.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                        rc.setup_cta, D2D1::ColorF(1, 1, 1, alpha), DWRITE_TEXT_ALIGNMENT_CENTER
                    );
                }
            } else {
                draw_single_line_text(
                    dc, dwrite, trw(L"Tanya AI & kontrol semua tab Notch", L"Ask AI & control all Notch tabs"), 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(rc.msg_clip.left, cy - 15.0f, rc.msg_clip.right, cy + 5.0f), fg, DWRITE_TEXT_ALIGNMENT_CENTER
                );
                std::wstring sub_txt = ai_md_utf8_to_wide(pill_lbl) + std::wstring(
                    trw(L" \u00B7 Terhubung ke To-Do, Note, Pomodoro, Air, Sholat & Musik", L" \u00B7 Connected to To-Do, Notes, Pomodoro, Water, Prayer & Media")
                );
                draw_single_line_text(
                    dc, dwrite, sub_txt, 10.4f, DWRITE_FONT_WEIGHT_NORMAL,
                    D2D1::RectF(rc.msg_clip.left + 6.0f, cy + 5.0f, rc.msg_clip.right - 6.0f, cy + 22.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER
                );

                for (int i = 0; i < 3; ++i) {
                    bool hov = (inter.hovered == NotchAiChatHitZone::EmptyStarterChip && inter.hovered_index == i);
                    if (pill_bg && pill_brd) {
                        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.starter_chips[i], 10.0f, 10.0f), hov ? pill_hov.get() : pill_bg.get());
                        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.starter_chips[i], 10.0f, 10.0f), hov ? blue_brd.get() : pill_brd.get(), 1.0f);
                    }
                    draw_single_line_text(
                        dc, dwrite, starter_chip_label(i), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                        D2D1::RectF(rc.starter_chips[i].left + 8.0f, rc.starter_chips[i].top, rc.starter_chips[i].right - 8.0f, rc.starter_chips[i].bottom),
                        hov ? fg : sub, DWRITE_TEXT_ALIGNMENT_CENTER
                    );
                }
            }
        }
    } else {
        float total_h = 0.0f;
        auto bubbles = compute_bubble_layouts(dwrite, rc.msg_clip, st, total_h);
        const float y_shift = rc.msg_clip.top - st.scroll_y;

        for (const auto& bl : bubbles) {
            const auto& m = st.messages[static_cast<size_t>(bl.msg_idx)];
            D2D1_RECT_F brc = bl.bubble_rc;
            brc.top += y_shift;
            brc.bottom += y_shift;
            if (brc.bottom < rc.msg_clip.top - 10.0f || brc.top > rc.msg_clip.bottom + 10.0f) continue;

            if (bl.is_user) {
                if (user_bub) dc->FillRoundedRectangle(D2D1::RoundedRect(brc, 13.0f, 13.0f), user_bub.get());
            } else {
                ID2D1SolidColorBrush* bg = m.is_error ? err_bg.get() : ast_bub.get();
                ID2D1SolidColorBrush* brd = m.is_error ? err_brd.get() : ast_brd.get();
                if (bg) dc->FillRoundedRectangle(D2D1::RoundedRect(brc, 13.0f, 13.0f), bg);
                if (brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(brc, 13.0f, 13.0f), brd, 1.0f);
            }

            if (bl.blocks && !bl.blocks->blocks.empty()) {
                const float ox = bl.content_origin.left;
                const float oy = bl.content_origin.top + y_shift;

                for (size_t bi = 0; bi < bl.blocks->blocks.size(); ++bi) {
                    const auto& blk = bl.blocks->blocks[bi];
                    const float by = oy + blk.y_offset;

                    if (blk.kind == AiMdBlockKind::HorizontalRule) {
                        if (hr_br) {
                            dc->DrawLine(D2D1::Point2F(ox, by + 4.0f), D2D1::Point2F(ox + blk.width, by + 4.0f), hr_br.get(), 1.0f);
                        }
                        continue;
                    }

                    if (blk.kind == AiMdBlockKind::CodeBlock) {
                        D2D1_RECT_F ccard = D2D1::RectF(ox, by, ox + blk.width, by + blk.height);
                        D2D1_RECT_F chdr = D2D1::RectF(ccard.left, ccard.top, ccard.right, ccard.top + 22.0f);
                        D2D1_RECT_F ccopy = D2D1::RectF(chdr.right - 56.0f, chdr.top + 3.0f, chdr.right - 5.0f, chdr.bottom - 3.0f);

                        if (code_card_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(ccard, 9.0f, 9.0f), code_card_bg.get());
                        if (code_hdr_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(chdr, 9.0f, 9.0f), code_hdr_bg.get());
                        if (ast_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(ccard, 9.0f, 9.0f), ast_brd.get(), 1.0f);

                        draw_single_line_text(
                            dc, dwrite, ai_md_utf8_to_wide(upper_ascii(blk.code_language)), 9.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                            D2D1::RectF(chdr.left + 9.0f, chdr.top, ccopy.left - 6.0f, chdr.bottom), dim,
                            DWRITE_TEXT_ALIGNMENT_LEADING, true, L"Consolas"
                        );

                        std::string code_key = m.id + "#c" + std::to_string(bi);
                        bool c_copied = (st.copied_code_key == code_key && now_ms < st.copied_code_until_ms);
                        bool c_hov = (inter.hovered == NotchAiChatHitZone::CodeCopyBtn && inter.hovered_key == code_key);
                        if (c_hov && pill_hov) dc->FillRoundedRectangle(D2D1::RoundedRect(ccopy, 5.0f, 5.0f), pill_hov.get());
                        D2D1_COLOR_F cc = c_copied ? green : (c_hov ? fg : sub);
                        float ccy = (ccopy.top + ccopy.bottom) * 0.5f;
                        draw_lucide_icon(dc, c_copied ? LucideIcon::Check : LucideIcon::Copy, ccopy.left + 8.5f, ccy, 9.5f, cc, 2.0f);
                        draw_single_line_text(
                            dc, dwrite, c_copied ? trw(L"Disalin", L"Copied") : trw(L"Salin", L"Copy"), 9.3f, DWRITE_FONT_WEIGHT_MEDIUM,
                            D2D1::RectF(ccopy.left + 16.0f, ccopy.top, ccopy.right - 2.0f, ccopy.bottom), cc
                        );

                        if (blk.layout && fg_br) {
                            dc->DrawTextLayout(
                                D2D1::Point2F(ox + blk.text_x_offset, by + blk.text_y_offset),
                                blk.layout.get(), fg_br.get(), D2D1_DRAW_TEXT_OPTIONS_CLIP
                            );
                        }
                        continue;
                    }

                    if (blk.kind == AiMdBlockKind::Blockquote && quote_bar_br) {
                        dc->FillRoundedRectangle(
                            D2D1::RoundedRect(D2D1::RectF(ox, by + 2.0f, ox + 2.8f, by + blk.height - 2.0f), 1.4f, 1.4f),
                            quote_bar_br.get()
                        );
                    }

                    if (blk.kind == AiMdBlockKind::ListItem) {
                        float mx = ox + static_cast<float>(blk.list_indent) * 12.0f;
                        draw_single_line_text(
                            dc, dwrite, blk.list_marker, 11.4f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                            D2D1::RectF(mx, by, ox + blk.text_x_offset, by + 17.0f), sub,
                            DWRITE_TEXT_ALIGNMENT_LEADING, false
                        );
                    }

                    const float tx = ox + blk.text_x_offset;
                    const float ty = by + blk.text_y_offset;

                    // Draw subtle rounded pill behind inline `code` spans
                    if (!bl.is_user && inline_code_bg) {
                        for (const auto& cr_pill : blk.inline_code_rects) {
                            D2D1_RECT_F pr = D2D1::RectF(
                                tx + cr_pill.local_rc.left, ty + cr_pill.local_rc.top,
                                tx + cr_pill.local_rc.right, ty + cr_pill.local_rc.bottom
                            );
                            dc->FillRoundedRectangle(D2D1::RoundedRect(pr, 4.0f, 4.0f), inline_code_bg.get());
                        }
                    }

                    if (blk.layout) {
                        ID2D1SolidColorBrush* tbr = bl.is_user
                            ? white_br.get()
                            : (blk.kind == AiMdBlockKind::Blockquote ? sub_br.get() : fg_br.get());
                        if (tbr) {
                            dc->DrawTextLayout(D2D1::Point2F(tx, ty), blk.layout.get(), tbr, D2D1_DRAW_TEXT_OPTIONS_CLIP);
                        }
                        if (!bl.is_user && !blk.link_rects.empty()) {
                            winrt::com_ptr<ID2D1SolidColorBrush> lbr;
                            if (SUCCEEDED(dc->CreateSolidColorBrush(link_col, lbr.put()))) {
                                for (const auto& lr : blk.link_rects) {
                                    float ly = ty + lr.local_rc.bottom - 1.2f;
                                    dc->DrawLine(D2D1::Point2F(tx + lr.local_rc.left, ly), D2D1::Point2F(tx + lr.local_rc.right, ly), lbr.get(), 1.15f);
                                }
                            }
                        }
                    }
                }
            } else if (m.is_streaming) {
                float dot_y = brc.top + 16.0f;
                float phase = static_cast<float>(now_ms % 900) / 900.0f * 6.283185f;
                for (int d = 0; d < 3; ++d) {
                    float a = 0.30f + 0.65f * (0.5f + 0.5f * std::sin(phase - static_cast<float>(d) * 1.15f));
                    winrt::com_ptr<ID2D1SolidColorBrush> dbr;
                    D2D1_COLOR_F dc_col = is_light ? D2D1::ColorF(0.15f, 0.20f, 0.30f, a * alpha) : D2D1::ColorF(1, 1, 1, a * alpha);
                    if (SUCCEEDED(dc->CreateSolidColorBrush(dc_col, dbr.put()))) {
                        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(brc.left + 16.0f + static_cast<float>(d) * 11.0f, dot_y), 3.0f, 3.0f), dbr.get());
                    }
                }
            }

            // Interactive Notch Action Cards (To-Do, Note, Pomodoro, Water, Prayer, Music, Control)
            for (const auto& ac : bl.action_cards) {
                const auto& ar = m.actions[static_cast<size_t>(ac.action_idx)];
                D2D1_RECT_F crc = ac.card_rc;
                crc.top += y_shift;
                crc.bottom += y_shift;
                D2D1_COLOR_F accent = ar.success ? accent_for_action_type(ar.action_type, alpha) : red;

                winrt::com_ptr<ID2D1SolidColorBrush> abg, abrd;
                dc->CreateSolidColorBrush(D2D1::ColorF(accent.r, accent.g, accent.b, 0.14f * alpha), abg.put());
                dc->CreateSolidColorBrush(D2D1::ColorF(accent.r, accent.g, accent.b, 0.36f * alpha), abrd.put());
                if (abg) dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 9.0f, 9.0f), abg.get());
                if (abrd) dc->DrawRoundedRectangle(D2D1::RoundedRect(crc, 9.0f, 9.0f), abrd.get(), 1.0f);

                float acy = (crc.top + crc.bottom) * 0.5f;
                draw_lucide_icon(dc, icon_for_action_type(ar.action_type), crc.left + 13.0f, acy, 12.0f, accent, 2.0f);
                float msg_right = ac.tab_target.empty() ? (crc.right - 8.0f) : (ac.open_btn_rc.left - 6.0f);
                draw_single_line_text(
                    dc, dwrite, ai_md_utf8_to_wide(ar.message), 10.6f, DWRITE_FONT_WEIGHT_MEDIUM,
                    D2D1::RectF(crc.left + 25.0f, crc.top, msg_right, crc.bottom), fg
                );

                if (!ac.tab_target.empty()) {
                    D2D1_RECT_F ob = ac.open_btn_rc;
                    ob.top += y_shift;
                    ob.bottom += y_shift;
                    std::string akey = m.id + "#a" + std::to_string(ac.action_idx);
                    bool hov_o = (inter.hovered == NotchAiChatHitZone::ActionCardBtn && inter.hovered_key == akey);
                    if (hov_o ? pill_hov : pill_bg) {
                        dc->FillRoundedRectangle(D2D1::RoundedRect(ob, 6.0f, 6.0f), hov_o ? pill_hov.get() : pill_bg.get());
                    }
                    draw_single_line_text(
                        dc, dwrite, trw(L"Buka", L"Open"), 9.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                        D2D1::RectF(ob.left + 4.0f, ob.top, ob.right - 13.0f, ob.bottom), fg, DWRITE_TEXT_ALIGNMENT_CENTER
                    );
                    draw_lucide_icon(dc, LucideIcon::ChevronRight, ob.right - 8.5f, (ob.top + ob.bottom) * 0.5f, 10.0f, fg, 2.2f);
                }
            }

            // Message Footer: Model label | Retry | Copy
            if (bl.has_footer) {
                D2D1_RECT_F copy_rc = bl.copy_btn_rc;
                copy_rc.top += y_shift;
                copy_rc.bottom += y_shift;
                float left_limit = bl.has_retry ? (bl.retry_btn_rc.left - 6.0f) : (copy_rc.left - 6.0f);

                if (!m.model_name.empty()) {
                    draw_single_line_text(
                        dc, dwrite, ai_md_utf8_to_wide(m.model_name), 9.6f, DWRITE_FONT_WEIGHT_NORMAL,
                        D2D1::RectF(brc.left + 12.0f, copy_rc.top, left_limit, copy_rc.bottom), dim
                    );
                }

                if (bl.has_retry) {
                    D2D1_RECT_F rrc = bl.retry_btn_rc;
                    rrc.top += y_shift;
                    rrc.bottom += y_shift;
                    bool hov_r = (inter.hovered == NotchAiChatHitZone::RetryBtn);
                    if (hov_r && pill_hov) dc->FillRoundedRectangle(D2D1::RoundedRect(rrc, 6.0f, 6.0f), pill_hov.get());
                    D2D1_COLOR_F rc_col = m.is_error ? link_col : (hov_r ? fg : dim);
                    float rcy = (rrc.top + rrc.bottom) * 0.5f;
                    draw_lucide_icon(dc, LucideIcon::RotateCcw, rrc.left + 9.0f, rcy, 9.8f, rc_col, 2.0f);
                    draw_single_line_text(
                        dc, dwrite, trw(L"Ulangi", L"Retry"), 9.6f, DWRITE_FONT_WEIGHT_MEDIUM,
                        D2D1::RectF(rrc.left + 17.0f, rrc.top, rrc.right - 2.0f, rrc.bottom), rc_col
                    );
                }

                bool copied = (!m.id.empty() && st.copied_msg_id == m.id && now_ms < st.copied_until_ms);
                bool hov_copy = (inter.hovered == NotchAiChatHitZone::MessageCopyBtn && inter.hovered_key == m.id);
                if (hov_copy && pill_hov) dc->FillRoundedRectangle(D2D1::RoundedRect(copy_rc, 6.0f, 6.0f), pill_hov.get());
                D2D1_COLOR_F cc = copied ? green : (hov_copy ? fg : dim);
                float ccy = (copy_rc.top + copy_rc.bottom) * 0.5f;
                draw_lucide_icon(dc, copied ? LucideIcon::Check : LucideIcon::Copy, copy_rc.left + 9.0f, ccy, 10.0f, cc, 2.0f);
                draw_single_line_text(
                    dc, dwrite, copied ? trw(L"Disalin", L"Copied") : trw(L"Salin", L"Copy"),
                    9.6f, DWRITE_FONT_WEIGHT_MEDIUM,
                    D2D1::RectF(copy_rc.left + 17.0f, copy_rc.top, copy_rc.right - 2.0f, copy_rc.bottom), cc
                );
            }
        }

        float visible_h = std::max(1.0f, rc.msg_clip.bottom - rc.msg_clip.top);
        if (total_h > visible_h + 2.0f && scroll_br) {
            float max_s = total_h - visible_h;
            float ratio = std::clamp(st.scroll_y / max_s, 0.0f, 1.0f);
            float thumb_h = std::clamp((visible_h / total_h) * visible_h, 24.0f, visible_h * 0.7f);
            float thumb_y = rc.msg_clip.top + ratio * (visible_h - thumb_h);
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rc.msg_clip.right - 3.0f, thumb_y, rc.msg_clip.right, thumb_y + thumb_h), 1.5f, 1.5f), scroll_br.get());
        }
    }

    dc->PopAxisAlignedClip();

    // 3. Optional Error Banner
    if (!st.error_banner.empty() && err_bg && err_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.error_bar, 8.0f, 8.0f), err_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.error_bar, 8.0f, 8.0f), err_brd.get(), 1.0f);
        draw_single_line_text(
            dc, dwrite, ai_md_utf8_to_wide(st.error_banner), 10.2f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(rc.error_bar.left + 10.0f, rc.error_bar.top, rc.error_bar.right - 10.0f, rc.error_bar.bottom), red
        );
    }

    // 4. Optional Attached Clipboard Chip
    if (!st.attached_clipboard.empty() && blue_soft && blue_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.clip_bar, 8.0f, 8.0f), blue_soft.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.clip_bar, 8.0f, 8.0f), blue_brd.get(), 1.0f);
        float ccy = (rc.clip_bar.top + rc.clip_bar.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::ClipboardList, rc.clip_bar.left + 12.0f, ccy, 11.0f, blue, 2.0f);
        std::string preview = st.attached_clipboard;
        for (char& c : preview) if (c == '\r' || c == '\n' || c == '\t') c = ' ';
        draw_single_line_text(
            dc, dwrite, ai_md_utf8_to_wide(preview), 10.2f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(rc.clip_bar.left + 23.0f, rc.clip_bar.top, rc.clip_clear.left - 4.0f, rc.clip_bar.bottom), fg
        );
        draw_lucide_icon(
            dc, LucideIcon::X,
            (rc.clip_clear.left + rc.clip_clear.right) * 0.5f, ccy, 10.0f,
            (inter.hovered == NotchAiChatHitZone::ClearAttachBtn) ? fg : sub, 2.0f
        );
    }

    // 5. Bottom Prompt Input Bar with exact mid-string cursor & Ctrl+A selection
    if (input_bg && pill_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.input_bar, 12.0f, 12.0f), input_bg.get());
        dc->DrawRoundedRectangle(
            D2D1::RoundedRect(rc.input_bar, 12.0f, 12.0f),
            st.input_focused ? focus_brd.get() : pill_brd.get(),
            st.input_focused ? 1.25f : 1.0f
        );
    }

    {
        bool has_clip = !st.attached_clipboard.empty();
        bool hov = (inter.hovered == NotchAiChatHitZone::AttachClipboardBtn);
        if (has_clip && blue_soft) dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_attach, 8.0f, 8.0f), blue_soft.get());
        else if (hov && pill_hov) dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_attach, 8.0f, 8.0f), pill_hov.get());
        draw_lucide_icon(
            dc, LucideIcon::ClipboardList,
            (rc.btn_attach.left + rc.btn_attach.right) * 0.5f,
            (rc.btn_attach.top + rc.btn_attach.bottom) * 0.5f,
            13.0f, has_clip ? blue : (hov ? fg : sub), 2.0f
        );
    }

    {
        bool show_placeholder = st.input_text.empty() && !st.input_focused;
        if (st.input_focused && st.input_all_selected && !st.input_text.empty() && blue_soft) {
            D2D1_RECT_F sel = D2D1::RectF(rc.input_text_rc.left - 2.0f, rc.input_text_rc.top + 5.0f, rc.input_text_rc.right, rc.input_text_rc.bottom - 5.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(sel, 5.0f, 5.0f), blue_soft.get());
        }

        std::wstring disp;
        if (show_placeholder) {
            disp = trw(L"Tanya AI atau suruh atur To-Do, Note, Pomodoro...", L"Ask AI or control To-Do, Notes, Pomodoro...");
        } else if (st.input_focused && !st.input_all_selected) {
            size_t cur = std::min(st.input_cursor, st.input_text.size());
            std::wstring left_w = ai_md_utf8_to_wide(st.input_text.substr(0, cur));
            std::wstring right_w = ai_md_utf8_to_wide(st.input_text.substr(cur));
            disp = left_w + L"|" + right_w;
        } else {
            disp = ai_md_utf8_to_wide(st.input_text);
        }

        float avail_w = std::max(20.0f, rc.input_text_rc.right - rc.input_text_rc.left);
        float measured_w = measure_dwrite_text_width(dwrite, disp, L"Segoe UI", 11.8f, DWRITE_FONT_WEIGHT_NORMAL);
        DWRITE_TEXT_ALIGNMENT align = (!show_placeholder && measured_w > avail_w && st.input_cursor >= st.input_text.size())
            ? DWRITE_TEXT_ALIGNMENT_TRAILING
            : DWRITE_TEXT_ALIGNMENT_LEADING;
        draw_single_line_text(
            dc, dwrite, disp, 11.8f, DWRITE_FONT_WEIGHT_NORMAL,
            rc.input_text_rc, show_placeholder ? dim : fg, align, show_placeholder
        );
    }

    {
        bool can_send = !st.input_text.empty() || !st.attached_clipboard.empty();
        bool hov = (inter.hovered == NotchAiChatHitZone::SendOrStopBtn);
        float scx = (rc.btn_send.left + rc.btn_send.right) * 0.5f;
        float scy = (rc.btn_send.top + rc.btn_send.bottom) * 0.5f;
        if (st.is_streaming) {
            if (red_bg && err_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_send, 13.0f, 13.0f), red_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.btn_send, 13.0f, 13.0f), err_brd.get(), 1.0f);
            }
            draw_lucide_icon(dc, LucideIcon::Square, scx, scy, 10.5f, red, 2.2f);
        } else if (can_send && blue_br) {
            winrt::com_ptr<ID2D1SolidColorBrush> sbr;
            dc->CreateSolidColorBrush(hov ? D2D1::ColorF(0.14f, 0.58f, 1.0f, alpha) : blue, sbr.put());
            if (sbr) dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_send, 13.0f, 13.0f), sbr.get());
            draw_lucide_icon(dc, LucideIcon::ArrowUp, scx, scy, 13.0f, D2D1::ColorF(1, 1, 1, alpha), 2.3f);
        } else {
            if (pill_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_send, 13.0f, 13.0f), pill_bg.get());
            draw_lucide_icon(dc, LucideIcon::ArrowUp, scx, scy, 13.0f, dim, 2.1f);
        }
    }

    // 6. Floating Model Selector Dropdown
    if (st.model_dropdown_open && drop_bg && drop_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.dropdown_panel, 12.0f, 12.0f), drop_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.dropdown_panel, 12.0f, 12.0f), drop_brd.get(), 1.0f);

        for (size_t i = 0; i < rc.dropdown_items.size() && i < st.available_models.size(); ++i) {
            const auto& opt = st.available_models[i];
            const auto& irc = rc.dropdown_items[i];
            bool active = (opt.provider == st.active_provider && opt.model_id == st.active_model_id);
            bool hov = (inter.hovered == NotchAiChatHitZone::ModelDropdownItem && inter.hovered_index == static_cast<int>(i));

            if (active && blue_soft) dc->FillRoundedRectangle(D2D1::RoundedRect(irc, 8.0f, 8.0f), blue_soft.get());
            else if (hov && pill_hov) dc->FillRoundedRectangle(D2D1::RoundedRect(irc, 8.0f, 8.0f), pill_hov.get());
            draw_single_line_text(
                dc, dwrite, ai_md_utf8_to_wide(opt.label), 11.0f,
                active ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(irc.left + 9.0f, irc.top, irc.right - 24.0f, irc.bottom),
                active ? blue : fg
            );
            if (active) {
                draw_lucide_icon(dc, LucideIcon::Check, irc.right - 12.0f, (irc.top + irc.bottom) * 0.5f, 11.5f, blue, 2.2f);
            }
        }

        if (!rc.dropdown_items.empty() && pill_brd) {
            float div_y = rc.dropdown_manage.top - 3.0f;
            dc->DrawLine(D2D1::Point2F(rc.dropdown_panel.left + 8.0f, div_y), D2D1::Point2F(rc.dropdown_panel.right - 8.0f, div_y), pill_brd.get(), 1.0f);
        }

        bool hov_mgr = (inter.hovered == NotchAiChatHitZone::ModelDropdownManageBtn);
        if (hov_mgr && pill_hov) dc->FillRoundedRectangle(D2D1::RoundedRect(rc.dropdown_manage, 8.0f, 8.0f), pill_hov.get());
        float my = (rc.dropdown_manage.top + rc.dropdown_manage.bottom) * 0.5f;
        draw_lucide_icon(dc, LucideIcon::ExternalLink, rc.dropdown_manage.left + 13.0f, my, 11.0f, sub, 2.0f);
        draw_single_line_text(
            dc, dwrite, trw(L"Kelola API Key & Model...", L"Manage API Keys & Models..."),
            10.8f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(rc.dropdown_manage.left + 25.0f, rc.dropdown_manage.top, rc.dropdown_manage.right - 8.0f, rc.dropdown_manage.bottom),
            hov_mgr ? fg : sub
        );
    }
}

NotchAiChatHitResult hit_test_notch_ai_chat_panel(
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchAiChatState& st,
    float x_dip,
    float y_dip
) {
    AiChatRects rc = compute_ai_chat_rects(dwrite, content_rect, st);
    const bool ready = st.has_api_key || st.gili_free_available;

    if (st.history_open) {
        if (pt_in_r(rc.hist_back, x_dip, y_dip)) return { NotchAiChatHitZone::HistoryBackBtn, -1, {}, {} };
        if (pt_in_r(rc.btn_new_chat, x_dip, y_dip)) return { NotchAiChatHitZone::NewChatBtn, -1, {}, {} };
        if (pt_in_r(rc.btn_popout, x_dip, y_dip)) return { NotchAiChatHitZone::PopOutBtn, -1, {}, {} };
        if (pt_in_r(rc.hist_clip, x_dip, y_dip)) {
            float y = rc.hist_clip.top - st.history_scroll_y;
            for (size_t i = 0; i < st.conversations.size(); ++i) {
                D2D1_RECT_F card = D2D1::RectF(rc.hist_clip.left, y, rc.hist_clip.right - 4.0f, y + 48.0f);
                D2D1_RECT_F del_rc = D2D1::RectF(card.right - 30.0f, card.top + 10.0f, card.right - 6.0f, card.bottom - 10.0f);
                if (pt_in_r(del_rc, x_dip, y_dip)) {
                    return { NotchAiChatHitZone::HistoryDeleteBtn, static_cast<int>(i), {}, st.conversations[i].id };
                }
                if (pt_in_r(card, x_dip, y_dip)) {
                    return { NotchAiChatHitZone::HistoryItem, static_cast<int>(i), {}, st.conversations[i].id };
                }
                y += 54.0f;
            }
        }
        return {};
    }

    if (st.model_dropdown_open) {
        for (size_t i = 0; i < rc.dropdown_items.size(); ++i) {
            if (pt_in_r(rc.dropdown_items[i], x_dip, y_dip)) {
                return { NotchAiChatHitZone::ModelDropdownItem, static_cast<int>(i), {}, {} };
            }
        }
        if (pt_in_r(rc.dropdown_manage, x_dip, y_dip)) return { NotchAiChatHitZone::ModelDropdownManageBtn, -1, {}, {} };
        if (pt_in_r(rc.model_pill, x_dip, y_dip)) return { NotchAiChatHitZone::ModelPill, -1, {}, {} };
        if (pt_in_r(rc.dropdown_panel, x_dip, y_dip)) return { NotchAiChatHitZone::None, -1, {}, {} };
    }

    if (pt_in_r(rc.model_pill, x_dip, y_dip)) return { NotchAiChatHitZone::ModelPill, -1, {}, {} };
    if (pt_in_r(rc.btn_history, x_dip, y_dip)) return { NotchAiChatHitZone::HistoryBtn, -1, {}, {} };
    if (pt_in_r(rc.btn_new_chat, x_dip, y_dip)) return { NotchAiChatHitZone::NewChatBtn, -1, {}, {} };
    if (pt_in_r(rc.btn_popout, x_dip, y_dip)) return { NotchAiChatHitZone::PopOutBtn, -1, {}, {} };

    if (!st.attached_clipboard.empty() && pt_in_r(rc.clip_clear, x_dip, y_dip)) {
        return { NotchAiChatHitZone::ClearAttachBtn, -1, {}, {} };
    }
    if (pt_in_r(rc.btn_send, x_dip, y_dip)) return { NotchAiChatHitZone::SendOrStopBtn, -1, {}, {} };
    if (pt_in_r(rc.btn_attach, x_dip, y_dip)) return { NotchAiChatHitZone::AttachClipboardBtn, -1, {}, {} };
    if (pt_in_r(rc.input_bar, x_dip, y_dip)) return { NotchAiChatHitZone::InputBox, -1, {}, {} };

    if (pt_in_r(rc.msg_clip, x_dip, y_dip)) {
        if (st.messages.empty()) {
            if (!ready) {
                if (pt_in_r(rc.setup_cta, x_dip, y_dip)) return { NotchAiChatHitZone::SetupKeyBtn, -1, {}, {} };
            } else {
                for (int i = 0; i < 3; ++i) {
                    if (pt_in_r(rc.starter_chips[i], x_dip, y_dip)) {
                        return { NotchAiChatHitZone::EmptyStarterChip, i, {}, {} };
                    }
                }
            }
            return { NotchAiChatHitZone::MessageArea, -1, {}, {} };
        }

        float total_h = 0.0f;
        auto bubbles = compute_bubble_layouts(dwrite, rc.msg_clip, st, total_h);
        const float y_shift = rc.msg_clip.top - st.scroll_y;

        for (const auto& bl : bubbles) {
            const auto& m = st.messages[static_cast<size_t>(bl.msg_idx)];
            D2D1_RECT_F brc = bl.bubble_rc;
            brc.top += y_shift;
            brc.bottom += y_shift;
            if (!pt_in_r(brc, x_dip, y_dip)) continue;

            // Check footer buttons (Copy & Retry)
            if (bl.has_footer) {
                D2D1_RECT_F copy_rc = bl.copy_btn_rc;
                copy_rc.top += y_shift;
                copy_rc.bottom += y_shift;
                if (pt_in_r(copy_rc, x_dip, y_dip)) {
                    return { NotchAiChatHitZone::MessageCopyBtn, bl.msg_idx, m.id, {} };
                }
                if (bl.has_retry) {
                    D2D1_RECT_F rrc = bl.retry_btn_rc;
                    rrc.top += y_shift;
                    rrc.bottom += y_shift;
                    if (pt_in_r(rrc, x_dip, y_dip)) {
                        return { NotchAiChatHitZone::RetryBtn, bl.msg_idx, m.id, {} };
                    }
                }
            }

            // Check Action Cards (jump straight to To-Do / Note / Pomodoro / etc.)
            for (const auto& ac : bl.action_cards) {
                if (ac.tab_target.empty()) continue;
                D2D1_RECT_F crc = ac.card_rc;
                crc.top += y_shift;
                crc.bottom += y_shift;
                if (pt_in_r(crc, x_dip, y_dip)) {
                    std::string akey = m.id + "#a" + std::to_string(ac.action_idx);
                    return { NotchAiChatHitZone::ActionCardBtn, ac.action_idx, akey, ac.tab_target };
                }
            }

            // Check Code Block Copy buttons & clickable Markdown Links
            if (bl.blocks) {
                const float ox = bl.content_origin.left;
                const float oy = bl.content_origin.top + y_shift;
                for (size_t bi = 0; bi < bl.blocks->blocks.size(); ++bi) {
                    const auto& blk = bl.blocks->blocks[bi];
                    const float by = oy + blk.y_offset;
                    if (blk.kind == AiMdBlockKind::CodeBlock) {
                        D2D1_RECT_F ccopy = D2D1::RectF(ox + blk.width - 56.0f, by + 3.0f, ox + blk.width - 5.0f, by + 19.0f);
                        if (pt_in_r(ccopy, x_dip, y_dip)) {
                            std::string ckey = m.id + "#c" + std::to_string(bi);
                            return { NotchAiChatHitZone::CodeCopyBtn, static_cast<int>(bi), ckey, blk.raw_code_utf8 };
                        }
                    }
                    if (!blk.link_rects.empty()) {
                        const float tx = ox + blk.text_x_offset;
                        const float ty = by + blk.text_y_offset;
                        for (const auto& lr : blk.link_rects) {
                            D2D1_RECT_F abs_lr = D2D1::RectF(
                                tx + lr.local_rc.left, ty + lr.local_rc.top,
                                tx + lr.local_rc.right, ty + lr.local_rc.bottom
                            );
                            if (pt_in_r(abs_lr, x_dip, y_dip)) {
                                return { NotchAiChatHitZone::MarkdownLink, bl.msg_idx, m.id, lr.href };
                            }
                        }
                    }
                }
            }
        }
        return { NotchAiChatHitZone::MessageArea, -1, {}, {} };
    }

    return {};
}

} // namespace gili
