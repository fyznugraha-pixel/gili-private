#include "notch/notch_clipboard_panel.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <winrt/base.h>

namespace gili {
namespace {

bool pt_in_rect(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

std::wstring to_wide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

std::string lower_ascii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool is_url_text(const std::string& s) {
    std::string l = lower_ascii(s);
    size_t pos = l.find_first_not_of(" \t\r\n");
    if (pos == std::string::npos) return false;
    return l.compare(pos, 7, "http://") == 0 || l.compare(pos, 8, "https://") == 0;
}

void draw_clip_text(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const std::wstring& text,
    float font_size,
    DWRITE_FONT_WEIGHT weight,
    const D2D1_RECT_F& rect,
    D2D1_COLOR_F color,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING,
    bool wrap = false
) {
    if (!dc || !dwrite || text.empty()) return;
    float scaled_size = (font_size >= 9.0f) ? (font_size * notch_get_global_font_scale()) : font_size;
    winrt::com_ptr<IDWriteTextFormat> fmt;
    if (FAILED(dwrite->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL, scaled_size, L"en-us", fmt.put()))) return;
    fmt->SetTextAlignment(align);
    fmt->SetParagraphAlignment(wrap ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fmt->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    if (!wrap) {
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

std::vector<const NotchClipItem*> filtered_sorted_clips(const NotchClipboardState& st) {
    std::string q = lower_ascii(st.search_query);
    std::vector<const NotchClipItem*> out;
    for (const auto& it : st.items) {
        if (!q.empty()) {
            bool match = (lower_ascii(it.text).find(q) != std::string::npos);
            if (!match && it.type == NotchClipType::Image) {
                std::string kw = "image screenshot gambar foto";
                match = (kw.find(q) != std::string::npos);
            }
            if (!match) continue;
        }
        out.push_back(&it);
    }
    std::stable_sort(out.begin(), out.end(), [](const NotchClipItem* a, const NotchClipItem* b) {
        return a->pinned && !b->pinned;
    });
    return out;
}

float item_card_height(const NotchClipItem& it) {
    if (it.type == NotchClipType::Image) {
        return it.text.empty() ? 98.0f : 132.0f;
    }
    return 62.0f;
}

struct ClipRects {
    D2D1_RECT_F search_box{};
    D2D1_RECT_F search_clear{};
    D2D1_RECT_F btn_clear_all{};
    D2D1_RECT_F list_clip{};
};

ClipRects compute_clip_rects(const D2D1_RECT_F& cr, bool has_items) {
    ClipRects r{};
    float l = cr.left + 22.0f;
    float rt = cr.right - 22.0f;
    float ty = cr.top + 3.0f;
    float th = 26.0f;
    if (has_items) {
        r.btn_clear_all = D2D1::RectF(rt - 66.0f, ty, rt, ty + th);
        r.search_box = D2D1::RectF(l, ty, r.btn_clear_all.left - 8.0f, ty + th);
    } else {
        r.search_box = D2D1::RectF(l, ty, rt, ty + th);
    }
    r.search_clear = D2D1::RectF(r.search_box.right - 22.0f, ty, r.search_box.right, ty + th);
    r.list_clip = D2D1::RectF(l, ty + th + 7.0f, rt, cr.bottom - 3.0f);
    return r;
}

} // namespace

void populate_demo_clipboard_state(NotchClipboardState& st) {
    st.items = {
        { 1, NotchClipType::Text, "https://github.com/gili-os/native-notch-directcomp", "2m ago", true, 0, 0 },
        { 2, NotchClipType::Text, "cmake --build cpp-taskbar/build --config Release && ctest --output-on-failure", "8m ago", false, 0, 0 },
        { 3, NotchClipType::Image, "Gili Native C++ Sidecar — 144Hz Shared D3D11 Compositor", "14m ago", false, 1920, 1080 },
        { 4, NotchClipType::Text, "Smooth spring stiffness: 290, damping: 24, mass: 0.76", "32m ago", false, 0, 0 }
    };
    st.next_id = 10;
    st.search_query.clear();
    st.search_focused = false;
    st.scroll_y = 0.0f;
    st.scroll_target_y = 0.0f;
}

void clip_add_text_from_os(NotchClipboardState& st, const std::string& text) {
    if (text.empty()) return;
    if (st.ignore_next_clip_event) {
        st.ignore_next_clip_event = false;
        return;
    }
    // Deduplicate if identical text already exists (promote to top)
    bool was_pinned = false;
    for (auto it = st.items.begin(); it != st.items.end(); ++it) {
        if (it->type == NotchClipType::Text && it->text == text) {
            was_pinned = it->pinned;
            st.items.erase(it);
            break;
        }
    }
    st.items.insert(st.items.begin(), { st.next_id++, NotchClipType::Text, text, tr("Baru saja", "Just now"), was_pinned, 0, 0 });
    if (st.items.size() > 40) st.items.resize(40);
    st.scroll_target_y = 0.0f;
}

void clip_copy_item_to_os(NotchClipboardState& st, int item_id, bool ocr_only, HWND hwnd) {
    for (const auto& it : st.items) {
        if (it.id == item_id) {
            std::wstring w = to_wide(it.text);
            if (!w.empty() && OpenClipboard(hwnd)) {
                st.ignore_next_clip_event = true;
                EmptyClipboard();
                HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
                if (h) {
                    void* p = GlobalLock(h);
                    if (p) { std::memcpy(p, w.c_str(), (w.size() + 1) * sizeof(wchar_t)); GlobalUnlock(h); }
                    SetClipboardData(CF_UNICODETEXT, h);
                }
                CloseClipboard();
            }
            if (ocr_only) {
                st.copied_ocr_id = item_id;
                st.copied_ocr_until_ms = GetTickCount64() + 1500;
            } else {
                st.copied_id = item_id;
                st.copied_until_ms = GetTickCount64() + 1500;
            }
            break;
        }
    }
}

void clip_toggle_pin(NotchClipboardState& st, int item_id) {
    for (auto& it : st.items) {
        if (it.id == item_id) { it.pinned = !it.pinned; break; }
    }
}

void clip_delete_item(NotchClipboardState& st, int item_id) {
    st.items.erase(std::remove_if(st.items.begin(), st.items.end(),
        [item_id](const NotchClipItem& it) { return it.id == item_id; }), st.items.end());
}

float clip_compute_max_scroll_y(const D2D1_RECT_F& content_rect, const NotchClipboardState& st) {
    ClipRects rc = compute_clip_rects(content_rect, !st.items.empty());
    auto list = filtered_sorted_clips(st);
    float total_h = 0.0f;
    for (const auto* it : list) total_h += item_card_height(*it) + 6.0f;
    float visible_h = rc.list_clip.bottom - rc.list_clip.top;
    return std::max(0.0f, total_h - visible_h);
}

void draw_notch_clipboard_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchClipboardState& st,
    const NotchClipInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    ClipRects rc = compute_clip_rects(content_rect, !st.items.empty());
    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.08f, 0.10f, 0.14f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.30f, 0.34f, 0.42f, alpha) : D2D1::ColorF(1, 1, 1, 0.72f * alpha);
    D2D1_COLOR_F dim = is_light ? D2D1::ColorF(0.42f, 0.46f, 0.54f, alpha) : D2D1::ColorF(1, 1, 1, 0.56f * alpha);
    D2D1_COLOR_F ios_blue = D2D1::ColorF(0.039f, 0.518f, 1.0f, alpha); // #0a84ff
    D2D1_COLOR_F amber = D2D1::ColorF(0.988f, 0.827f, 0.302f, alpha);   // amber-300
    D2D1_COLOR_F purple = D2D1::ColorF(0.847f, 0.706f, 0.996f, alpha);  // purple-300
    D2D1_COLOR_F green = D2D1::ColorF(0.204f, 0.780f, 0.349f, alpha);   // #34c759
    D2D1_COLOR_F red = D2D1::ColorF(1.0f, 0.271f, 0.227f, alpha);       // #ff453a

    winrt::com_ptr<ID2D1SolidColorBrush> bar_bg, bar_brd, focus_brd, red_bg, red_brd, card_bg, card_hov, card_brd,
        pin_brd, copy_bg, copy_brd, amb_bg, blu_bg, pur_bg, grn_bg, subtle_pill, ocr_bg;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.36f * alpha), bar_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), bar_brd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.039f, 0.518f, 1.0f, 0.60f * alpha), focus_brd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.937f, 0.267f, 0.267f, 0.12f * alpha), red_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.937f, 0.267f, 0.267f, 0.24f * alpha), red_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.045f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), card_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.09f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.48f * alpha), card_hov.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.10f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), card_brd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.984f, 0.749f, 0.141f, 0.38f * alpha), pin_brd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.039f, 0.518f, 1.0f, 0.15f * alpha), copy_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.039f, 0.518f, 1.0f, 0.52f * alpha), copy_brd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.984f, 0.749f, 0.141f, 0.20f * alpha), amb_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.039f, 0.518f, 1.0f, 0.20f * alpha), blu_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.659f, 0.333f, 0.969f, 0.20f * alpha), pur_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.204f, 0.780f, 0.349f, 0.22f * alpha), grn_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.10f * alpha), subtle_pill.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.04f * alpha) : D2D1::ColorF(1, 1, 1, 0.05f * alpha), ocr_bg.put());

    // 1. Top Search & Clear Bar
    if (bar_bg && bar_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.search_box, 11.0f, 11.0f), bar_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.search_box, 11.0f, 11.0f), st.search_focused ? focus_brd.get() : bar_brd.get(), 1.0f);
    }
    draw_lucide_icon(dc, LucideIcon::Search, rc.search_box.left + 14.0f, (rc.search_box.top + rc.search_box.bottom) * 0.5f, 12.0f, sub, 2.0f);
    std::wstring sq = st.search_query.empty() ? std::wstring(trw(L"Cari riwayat papan klip...", L"Search clipboard history...")) : to_wide(st.search_query);
    if (st.search_focused) sq = to_wide(st.search_query) + L"|";
    draw_clip_text(dc, dwrite, sq, 11.2f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(rc.search_box.left + 28.0f, rc.search_box.top, rc.search_box.right - 24.0f, rc.search_box.bottom),
        (st.search_query.empty() && !st.search_focused) ? dim : fg);
    if (!st.search_query.empty()) {
        draw_lucide_icon(dc, LucideIcon::X, rc.search_box.right - 12.0f, (rc.search_box.top + rc.search_box.bottom) * 0.5f, 10.5f, sub, 2.0f);
    }

    if (!st.items.empty() && red_bg && red_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(rc.btn_clear_all, 11.0f, 11.0f), red_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(rc.btn_clear_all, 11.0f, 11.0f), red_brd.get(), 1.0f);
        draw_lucide_icon(dc, LucideIcon::Trash2, rc.btn_clear_all.left + 14.0f, (rc.btn_clear_all.top + rc.btn_clear_all.bottom) * 0.5f, 11.0f, red, 2.0f);
        draw_clip_text(dc, dwrite, trw(L"Hapus", L"Clear"), 10.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(rc.btn_clear_all.left + 24.0f, rc.btn_clear_all.top, rc.btn_clear_all.right - 6.0f, rc.btn_clear_all.bottom), red);
    }

    // 2. Scrollable Clipboard History List
    auto list = filtered_sorted_clips(st);
    dc->PushAxisAlignedClip(rc.list_clip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    if (st.items.empty()) {
        float cx = (rc.list_clip.left + rc.list_clip.right) * 0.5f;
        float cy = (rc.list_clip.top + rc.list_clip.bottom) * 0.5f;
        D2D1_RECT_F ib = D2D1::RectF(cx - 20.0f, cy - 38.0f, cx + 20.0f, cy + 2.0f);
        if (ocr_bg && bar_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(ib, 13.0f, 13.0f), ocr_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(ib, 13.0f, 13.0f), bar_brd.get(), 1.0f);
        }
        draw_lucide_icon(dc, LucideIcon::ClipboardList, cx, cy - 18.0f, 18.0f, dim, 1.9f);
        draw_clip_text(dc, dwrite, trw(L"Belum ada riwayat papan klip", L"No clipboard history"), 12.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(rc.list_clip.left, cy + 8.0f, rc.list_clip.right, cy + 24.0f), fg, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_clip_text(dc, dwrite, trw(L"Teks dan gambar yang disalin akan muncul otomatis di sini", L"Copied text and images will appear here automatically"), 10.2f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(rc.list_clip.left, cy + 25.0f, rc.list_clip.right, cy + 40.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else if (list.empty()) {
        float cy = (rc.list_clip.top + rc.list_clip.bottom) * 0.5f;
        draw_clip_text(dc, dwrite, trw(L"Item tidak ditemukan", L"No matching items"), 12.0f, DWRITE_FONT_WEIGHT_MEDIUM,
            D2D1::RectF(rc.list_clip.left, cy - 14.0f, rc.list_clip.right, cy + 2.0f), sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_clip_text(dc, dwrite, trw(L"Coba kata kunci pencarian lain", L"Try a different search keyword"), 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(rc.list_clip.left, cy + 4.0f, rc.list_clip.right, cy + 20.0f), dim, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else {
        uint64_t now_ms = GetTickCount64();
        float y = rc.list_clip.top - st.scroll_y;
        for (const auto* it : list) {
            float ch = item_card_height(*it);
            D2D1_RECT_F c = D2D1::RectF(rc.list_clip.left, y, rc.list_clip.right, y + ch);
            bool is_copied = (st.copied_id == it->id && now_ms < st.copied_until_ms);
            bool is_ocr_copied = (st.copied_ocr_id == it->id && now_ms < st.copied_ocr_until_ms);
            bool hov = (inter.hovered_item_id == it->id);

            if (is_copied && copy_bg && copy_brd) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), copy_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), copy_brd.get(), 1.2f);
            } else {
                if (card_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), (hov && card_hov) ? card_hov.get() : card_bg.get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(c, 14.0f, 14.0f), it->pinned ? pin_brd.get() : card_brd.get(), 1.0f);
            }

            // Header Row: [Pinned] [Type Badge] [Timestamp] ... [Copied] [Pin] [Copy] [Trash2]
            float bx = c.left + 10.0f;
            float hy = c.top + 8.0f;
            if (it->pinned && amb_bg) {
                D2D1_RECT_F prc = D2D1::RectF(bx, hy, bx + 56.0f, hy + 16.0f);
                dc->FillRoundedRectangle(D2D1::RoundedRect(prc, 8.0f, 8.0f), amb_bg.get());
                draw_lucide_icon(dc, LucideIcon::Pin, prc.left + 10.0f, hy + 8.0f, 9.0f, amber, 2.0f);
                draw_clip_text(dc, dwrite, trw(L"Semat", L"Pinned"), 9.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(prc.left + 18.0f, prc.top, prc.right - 4.0f, prc.bottom), amber);
                bx = prc.right + 6.0f;
            }

            if (it->type == NotchClipType::Image && pur_bg) {
                std::wstring dim_lbl = (it->img_w > 0 && it->img_h > 0)
                    ? (std::to_wstring(it->img_w) + L"\u00D7" + std::to_wstring(it->img_h)) : std::wstring(trw(L"Gambar", L"Image"));
                D2D1_RECT_F trc = D2D1::RectF(bx, hy, bx + 78.0f, hy + 16.0f);
                dc->FillRoundedRectangle(D2D1::RoundedRect(trc, 8.0f, 8.0f), pur_bg.get());
                draw_lucide_icon(dc, LucideIcon::Image, trc.left + 11.0f, hy + 8.0f, 9.5f, purple, 2.0f);
                draw_clip_text(dc, dwrite, dim_lbl, 9.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(trc.left + 20.0f, trc.top, trc.right - 4.0f, trc.bottom), purple);
                bx = trc.right + 7.0f;
            } else {
                bool url = is_url_text(it->text);
                std::wstring lbl = url ? std::wstring(trw(L"Tautan", L"Link")) : (std::to_wstring(it->text.size()) + trw(L" kar", L" chars"));
                float bw = url ? (is_id_ui() ? 56.0f : 48.0f) : 68.0f;
                D2D1_RECT_F trc = D2D1::RectF(bx, hy, bx + bw, hy + 16.0f);
                dc->FillRoundedRectangle(D2D1::RoundedRect(trc, 8.0f, 8.0f), url ? blu_bg.get() : subtle_pill.get());
                draw_lucide_icon(dc, url ? LucideIcon::Link2 : LucideIcon::FileText, trc.left + 11.0f, hy + 8.0f, 9.5f, url ? ios_blue : sub, 2.0f);
                draw_clip_text(dc, dwrite, lbl, 9.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    D2D1::RectF(trc.left + 20.0f, trc.top, trc.right - 4.0f, trc.bottom), url ? ios_blue : sub);
                bx = trc.right + 7.0f;
            }

            draw_clip_text(dc, dwrite, to_wide(it->time_label), 9.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                D2D1::RectF(bx, hy, bx + 70.0f, hy + 16.0f), dim);

            // Right Action Buttons: [Pin] [Copy] [Trash2]
            D2D1_RECT_F del_rc = D2D1::RectF(c.right - 32.0f, c.top + 6.0f, c.right - 8.0f, c.top + 30.0f);
            D2D1_RECT_F cpy_rc = D2D1::RectF(del_rc.left - 27.0f, c.top + 6.0f, del_rc.left - 3.0f, c.top + 30.0f);
            D2D1_RECT_F pin_rc = D2D1::RectF(cpy_rc.left - 27.0f, c.top + 6.0f, cpy_rc.left - 3.0f, c.top + 30.0f);

            if (is_copied) {
                draw_clip_text(dc, dwrite, trw(L"Disalin", L"Copied"), 9.8f, DWRITE_FONT_WEIGHT_BOLD,
                    D2D1::RectF(pin_rc.left - 54.0f, hy, pin_rc.left - 6.0f, hy + 16.0f), green, DWRITE_TEXT_ALIGNMENT_TRAILING);
            }
            if (it->pinned && amb_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(pin_rc, 7.0f, 7.0f), amb_bg.get());
            else if (inter.hovered == NotchClipHitZone::ItemPinBtn && inter.hovered_item_id == it->id && subtle_pill) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(pin_rc, 7.0f, 7.0f), subtle_pill.get());
            }
            draw_lucide_icon(dc, LucideIcon::Pin, (pin_rc.left + pin_rc.right) * 0.5f, (pin_rc.top + pin_rc.bottom) * 0.5f, 11.0f, it->pinned ? amber : sub, 2.0f);

            if (is_copied && grn_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(cpy_rc, 7.0f, 7.0f), grn_bg.get());
            else if (inter.hovered == NotchClipHitZone::ItemCopyBtn && inter.hovered_item_id == it->id && subtle_pill) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(cpy_rc, 7.0f, 7.0f), subtle_pill.get());
            }
            draw_lucide_icon(dc, is_copied ? LucideIcon::Check : LucideIcon::Copy,
                (cpy_rc.left + cpy_rc.right) * 0.5f, (cpy_rc.top + cpy_rc.bottom) * 0.5f, 11.5f, is_copied ? green : sub, 2.0f);

            bool del_hov = (inter.hovered == NotchClipHitZone::ItemDeleteBtn && inter.hovered_item_id == it->id);
            if (del_hov && red_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(del_rc, 7.0f, 7.0f), red_bg.get());
            draw_lucide_icon(dc, LucideIcon::Trash2, (del_rc.left + del_rc.right) * 0.5f, (del_rc.top + del_rc.bottom) * 0.5f, 11.5f, del_hov ? red : dim, 2.0f);

            // Body Content
            if (it->type == NotchClipType::Image) {
                D2D1_RECT_F thumb = D2D1::RectF(c.left + 10.0f, c.top + 32.0f, c.right - 10.0f, c.top + 78.0f);
                winrt::com_ptr<ID2D1SolidColorBrush> th_bg;
                dc->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 0.42f * alpha), th_bg.put());
                if (th_bg && card_brd) {
                    dc->FillRoundedRectangle(D2D1::RoundedRect(thumb, 10.0f, 10.0f), th_bg.get());
                    dc->DrawRoundedRectangle(D2D1::RoundedRect(thumb, 10.0f, 10.0f), card_brd.get(), 1.0f);
                }
                draw_lucide_icon(dc, LucideIcon::Image, (thumb.left + thumb.right) * 0.5f - 46.0f, (thumb.top + thumb.bottom) * 0.5f, 15.0f, purple, 1.9f);
                draw_clip_text(dc, dwrite, trw(L"Pratinjau Gambar", L"Screenshot Preview"), 10.5f, DWRITE_FONT_WEIGHT_MEDIUM,
                    D2D1::RectF((thumb.left + thumb.right) * 0.5f - 32.0f, thumb.top, thumb.right - 10.0f, thumb.bottom), sub);

                if (!it->text.empty()) {
                    D2D1_RECT_F ocr = D2D1::RectF(c.left + 10.0f, thumb.bottom + 5.0f, c.right - 10.0f, c.bottom - 7.0f);
                    if (ocr_bg && card_brd) {
                        dc->FillRoundedRectangle(D2D1::RoundedRect(ocr, 9.0f, 9.0f), ocr_bg.get());
                        dc->DrawRoundedRectangle(D2D1::RoundedRect(ocr, 9.0f, 9.0f), card_brd.get(), 1.0f);
                    }
                    draw_lucide_icon(dc, LucideIcon::FileText, ocr.left + 12.0f, ocr.top + 11.0f, 10.0f, purple, 2.0f);
                    draw_clip_text(dc, dwrite, trw(L"Teks OCR", L"OCR Extracted"), 9.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                        D2D1::RectF(ocr.left + 21.0f, ocr.top + 3.0f, ocr.left + 110.0f, ocr.top + 19.0f), purple);
                    D2D1_RECT_F ocr_btn = D2D1::RectF(ocr.right - 74.0f, ocr.top + 3.0f, ocr.right - 5.0f, ocr.top + 19.0f);
                    dc->FillRoundedRectangle(D2D1::RoundedRect(ocr_btn, 6.0f, 6.0f), is_ocr_copied ? grn_bg.get() : pur_bg.get());
                    draw_clip_text(dc, dwrite, is_ocr_copied ? trw(L"Disalin", L"Copied") : trw(L"Salin teks", L"Copy text"), 9.0f, DWRITE_FONT_WEIGHT_MEDIUM,
                        ocr_btn, is_ocr_copied ? green : purple, DWRITE_TEXT_ALIGNMENT_CENTER);
                    draw_clip_text(dc, dwrite, to_wide(it->text), 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
                        D2D1::RectF(ocr.left + 8.0f, ocr.top + 20.0f, ocr.right - 8.0f, ocr.bottom - 3.0f), D2D1::ColorF(1, 1, 1, 0.72f * alpha));
                }
            } else {
                draw_clip_text(dc, dwrite, to_wide(it->text), 11.2f, DWRITE_FONT_WEIGHT_NORMAL,
                    D2D1::RectF(c.left + 10.0f, c.top + 30.0f, c.right - 12.0f, c.bottom - 6.0f),
                    hov ? fg : D2D1::ColorF(1, 1, 1, 0.80f * alpha), DWRITE_TEXT_ALIGNMENT_LEADING, true);
            }

            y += ch + 6.0f;
        }
    }
    dc->PopAxisAlignedClip();
}

NotchClipHitResult hit_test_notch_clipboard_panel(
    const D2D1_RECT_F& content_rect,
    const NotchClipboardState& st,
    float x_dip,
    float y_dip
) {
    ClipRects rc = compute_clip_rects(content_rect, !st.items.empty());
    if (!st.search_query.empty() && pt_in_rect(rc.search_clear, x_dip, y_dip)) return { NotchClipHitZone::SearchClearBtn, -1 };
    if (pt_in_rect(rc.search_box, x_dip, y_dip)) return { NotchClipHitZone::SearchBox, -1 };
    if (!st.items.empty() && pt_in_rect(rc.btn_clear_all, x_dip, y_dip)) return { NotchClipHitZone::ClearAllBtn, -1 };

    if (pt_in_rect(rc.list_clip, x_dip, y_dip)) {
        auto list = filtered_sorted_clips(st);
        float y = rc.list_clip.top - st.scroll_y;
        for (const auto* it : list) {
            float ch = item_card_height(*it);
            D2D1_RECT_F c = D2D1::RectF(rc.list_clip.left, y, rc.list_clip.right, y + ch);
            if (pt_in_rect(c, x_dip, y_dip)) {
                D2D1_RECT_F del_rc = D2D1::RectF(c.right - 32.0f, c.top + 6.0f, c.right - 8.0f, c.top + 30.0f);
                D2D1_RECT_F cpy_rc = D2D1::RectF(del_rc.left - 27.0f, c.top + 6.0f, del_rc.left - 3.0f, c.top + 30.0f);
                D2D1_RECT_F pin_rc = D2D1::RectF(cpy_rc.left - 27.0f, c.top + 6.0f, cpy_rc.left - 3.0f, c.top + 30.0f);
                if (pt_in_rect(del_rc, x_dip, y_dip)) return { NotchClipHitZone::ItemDeleteBtn, it->id };
                if (pt_in_rect(cpy_rc, x_dip, y_dip)) return { NotchClipHitZone::ItemCopyBtn, it->id };
                if (pt_in_rect(pin_rc, x_dip, y_dip)) return { NotchClipHitZone::ItemPinBtn, it->id };
                if (it->type == NotchClipType::Image && !it->text.empty()) {
                    D2D1_RECT_F ocr_btn = D2D1::RectF(c.right - 84.0f, c.top + 86.0f, c.right - 15.0f, c.top + 106.0f);
                    if (pt_in_rect(ocr_btn, x_dip, y_dip)) return { NotchClipHitZone::ItemCopyOcrBtn, it->id };
                }
                return { NotchClipHitZone::ItemBody, it->id };
            }
            y += ch + 6.0f;
        }
    }
    return {};
}

} // namespace gili
