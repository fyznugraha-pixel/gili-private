#include "notch/notch_notes_panel.h"
#include "core/i18n.h"
#include "notch/notch_idle_glyphs.h"
#include "notch/notch_lucide_icons.h"

#include <Windows.h>
#include <algorithm>
#include <cctype>
#include <sstream>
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

D2D1_COLOR_F note_color(int idx, float alpha) {
    switch (idx % 4) {
        case 1: return D2D1::ColorF(0.204f, 0.765f, 0.627f, alpha); // Emerald #34C3A0
        case 2: return D2D1::ColorF(0.961f, 0.710f, 0.192f, alpha); // Amber #F5B531
        case 3: return D2D1::ColorF(1.000f, 0.482f, 0.447f, alpha); // Coral #FF7B72
        default: return D2D1::ColorF(0.220f, 0.510f, 0.965f, alpha); // Blue #3882F6
    }
}

void draw_note_text(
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

int count_words(const NotchNoteItem& n) {
    std::string src = n.title + " ";
    if (n.is_checklist) {
        for (const auto& c : n.checklist) src += c.text + " ";
    } else {
        src += n.content;
    }
    std::istringstream iss(src);
    std::string tok;
    int count = 0;
    while (iss >> tok) ++count;
    return count;
}

std::string preview_text(const NotchNoteItem& n) {
    if (n.is_checklist && !n.checklist.empty()) {
        std::string out;
        for (size_t i = 0; i < n.checklist.size(); ++i) {
            if (i > 0) out += " \u00B7 ";
            out += (n.checklist[i].checked ? "\u2713 " : "\u25CB ") + n.checklist[i].text;
        }
        return out;
    }
    return n.content;
}

std::vector<const NotchNoteItem*> filtered_sorted_notes(const NotchNotesState& st) {
    std::string q = lower_ascii(st.search_query);
    std::vector<const NotchNoteItem*> out;
    for (const auto& n : st.notes) {
        if (!q.empty()) {
            std::string hay = lower_ascii(n.title + " " + preview_text(n));
            if (hay.find(q) == std::string::npos) continue;
        }
        out.push_back(&n);
    }
    std::stable_sort(out.begin(), out.end(), [](const NotchNoteItem* a, const NotchNoteItem* b) {
        return a->pinned && !b->pinned;
    });
    return out;
}

struct CardsRects {
    D2D1_RECT_F toolbar_prev{};
    D2D1_RECT_F toolbar_next{};
    D2D1_RECT_F search_box{};
    D2D1_RECT_F search_clear{};
    D2D1_RECT_F btn_new{};
    D2D1_RECT_F row_clip{};
    D2D1_RECT_F scroll_left{};
    D2D1_RECT_F scroll_right{};
};

CardsRects compute_cards_rects(const D2D1_RECT_F& cr) {
    CardsRects r{};
    float l = cr.left + 22.0f;
    float rt = cr.right - 22.0f;
    float ty = cr.top + 3.0f;
    float th = 26.0f;
    r.btn_new = D2D1::RectF(rt - 72.0f, ty, rt, ty + th);
    r.search_box = D2D1::RectF(r.btn_new.left - 186.0f, ty, r.btn_new.left - 6.0f, ty + th);
    r.search_clear = D2D1::RectF(r.search_box.right - 22.0f, ty, r.search_box.right, ty + th);
    r.toolbar_next = D2D1::RectF(r.search_box.left - 32.0f, ty, r.search_box.left - 6.0f, ty + th);
    r.toolbar_prev = D2D1::RectF(r.toolbar_next.left - 30.0f, ty, r.toolbar_next.left - 4.0f, ty + th);
    r.row_clip = D2D1::RectF(l, ty + th + 8.0f, rt, cr.bottom - 3.0f);
    float mid_y = r.row_clip.top + 66.0f;
    r.scroll_left = D2D1::RectF(l + 2.0f, mid_y - 14.0f, l + 30.0f, mid_y + 14.0f);
    r.scroll_right = D2D1::RectF(rt - 30.0f, mid_y - 14.0f, rt - 2.0f, mid_y + 14.0f);
    return r;
}

struct EditorRects {
    D2D1_RECT_F btn_back{};
    D2D1_RECT_F btn_pin{};
    D2D1_RECT_F btn_copy{};
    D2D1_RECT_F btn_delete{};
    D2D1_RECT_F btn_done{};
    D2D1_RECT_F title_box{};
    D2D1_RECT_F body_box{};
    D2D1_RECT_F fmt_btns[4]{};
    D2D1_RECT_F color_dots[4]{};
};

EditorRects compute_editor_rects(const D2D1_RECT_F& cr) {
    EditorRects r{};
    float l = cr.left + 22.0f;
    float rt = cr.right - 22.0f;
    float ty = cr.top + 2.0f;

    r.btn_back = D2D1::RectF(l, ty, l + 84.0f, ty + 28.0f);
    r.btn_done = D2D1::RectF(rt - 58.0f, ty, rt, ty + 28.0f);
    r.btn_delete = D2D1::RectF(r.btn_done.left - 34.0f, ty, r.btn_done.left - 6.0f, ty + 28.0f);
    r.btn_copy = D2D1::RectF(r.btn_delete.left - 34.0f, ty, r.btn_delete.left - 6.0f, ty + 28.0f);
    r.btn_pin = D2D1::RectF(r.btn_copy.left - 34.0f, ty, r.btn_copy.left - 6.0f, ty + 28.0f);

    r.title_box = D2D1::RectF(l, ty + 32.0f, rt, ty + 54.0f);
    float bot_y = cr.bottom - 30.0f;
    r.body_box = D2D1::RectF(l, ty + 68.0f, rt, bot_y - 6.0f);

    float fx = l + 3.0f;
    for (int i = 0; i < 4; ++i) {
        r.fmt_btns[i] = D2D1::RectF(fx, bot_y + 2.0f, fx + 28.0f, bot_y + 26.0f);
        fx += 30.0f;
    }
    float cx = fx + 14.0f;
    for (int i = 0; i < 4; ++i) {
        r.color_dots[i] = D2D1::RectF(cx, bot_y + 5.0f, cx + 18.0f, bot_y + 23.0f);
        cx += 26.0f;
    }
    return r;
}

} // namespace

float notes_compute_max_scroll_x(const D2D1_RECT_F& content_rect, const NotchNotesState& st) {
    CardsRects cr = compute_cards_rects(content_rect);
    auto list = filtered_sorted_notes(st);
    float total_w = static_cast<float>(list.size()) * 206.0f - 10.0f;
    float visible_w = cr.row_clip.right - cr.row_clip.left;
    return std::max(0.0f, total_w - visible_w);
}

bool notes_is_point_in_cards_row(const D2D1_RECT_F& content_rect, float x_dip, float y_dip) {
    CardsRects cr = compute_cards_rects(content_rect);
    return pt_in_rect(cr.row_clip, x_dip, y_dip);
}

void populate_demo_notes_state(NotchNotesState& st) {
    st.notes = {
        { 1, "Gili Native Notch Roadmap", "All 9 core panels running on shared D3D11 + DirectComposition at 144Hz.\nZero WebView overhead on idle.", 0, true, false, {}, "09:20" },
        { 2, "Release Checklist", "", 1, true, true, { { 1, "Verify SVG app logos", true }, { 2, "Test drag-drop shelf", true }, { 3, "Benchmark RAM usage", false } }, "08:55" },
        { 3, "Design Tokens", "Surface: #101015\nBorder: #1e1e25\nPrimary Accent: #3882F6", 2, false, false, {}, "Yesterday" },
        { 4, "Quick Ideas", "Add Ctrl+Shift+N global quick note hotkey wired directly to C++ sidecar.", 3, false, false, {}, "Sat, 5 Des" }
    };
    st.next_id = 10;
    st.editing_note_id = -1;
    st.focused_field = NotchNoteEditField::None;
    st.search_query.clear();
    st.scroll_x = 0.0f;
    st.scroll_target_x = 0.0f;
    st.focused_check_idx = -1;
}

NotchNoteItem* notes_find_by_id(NotchNotesState& st, int id) {
    for (auto& n : st.notes) if (n.id == id) return &n;
    return nullptr;
}

int notes_create_new(NotchNotesState& st) {
    int id = st.next_id++;
    st.notes.insert(st.notes.begin(), { id, "", "", 0, false, false, {}, tr("Baru saja", "Now") });
    st.editing_note_id = id;
    st.focused_field = NotchNoteEditField::Title;
    return id;
}

void notes_toggle_pin(NotchNotesState& st, int id) {
    if (auto* n = notes_find_by_id(st, id)) n->pinned = !n->pinned;
}

void notes_request_delete(NotchNotesState& st, int id) {
    if (st.armed_delete_id != id) {
        st.armed_delete_id = id;
        st.armed_delete_until_ms = GetTickCount64() + 3000;
        return;
    }
    st.armed_delete_id = -1;
    st.notes.erase(std::remove_if(st.notes.begin(), st.notes.end(),
        [id](const NotchNoteItem& n) { return n.id == id; }), st.notes.end());
    if (st.editing_note_id == id) {
        st.editing_note_id = -1;
        st.focused_field = NotchNoteEditField::None;
    }
}

void notes_toggle_checklist_mode(NotchNoteItem& n) {
    if (n.is_checklist) {
        std::string joined;
        for (size_t i = 0; i < n.checklist.size(); ++i) {
            if (i > 0) joined += "\n";
            joined += n.checklist[i].text;
        }
        n.is_checklist = false;
        n.content = joined;
    } else {
        n.checklist.clear();
        std::istringstream iss(n.content);
        std::string line;
        int cid = 1;
        while (std::getline(iss, line)) {
            if (!line.empty()) n.checklist.push_back({ cid++, line, false });
        }
        if (n.checklist.empty()) n.checklist.push_back({ 1, tr("Item ceklis baru", "New checklist item"), false });
        n.is_checklist = true;
    }
}

void notes_copy_active_to_clipboard(NotchNotesState& st, HWND hwnd) {
    auto* n = notes_find_by_id(st, st.editing_note_id);
    if (!n) return;
    std::string text = n->title + "\r\n" + (n->is_checklist ? preview_text(*n) : n->content);
    std::wstring w = to_wide(text);
    if (OpenClipboard(hwnd)) {
        EmptyClipboard();
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
        if (h) {
            void* p = GlobalLock(h);
            if (p) { std::memcpy(p, w.c_str(), (w.size() + 1) * sizeof(wchar_t)); GlobalUnlock(h); }
            SetClipboardData(CF_UNICODETEXT, h);
        }
        CloseClipboard();
    }
    st.copied = true;
    st.copied_until_ms = GetTickCount64() + 1400;
}

void draw_notch_notes_panel(
    ID2D1DeviceContext* dc,
    IDWriteFactory* dwrite,
    const D2D1_RECT_F& content_rect,
    const NotchNotesState& st,
    const NotchNotesInteraction& inter,
    bool is_light,
    float alpha
) {
    if (!dc || !dwrite || alpha <= 0.02f) return;

    D2D1_COLOR_F fg = is_light ? D2D1::ColorF(0.08f, 0.10f, 0.14f, alpha) : D2D1::ColorF(1, 1, 1, alpha);
    D2D1_COLOR_F sub = is_light ? D2D1::ColorF(0.32f, 0.36f, 0.44f, alpha) : D2D1::ColorF(1, 1, 1, 0.72f * alpha);
    D2D1_COLOR_F dim = is_light ? D2D1::ColorF(0.45f, 0.49f, 0.56f, alpha) : D2D1::ColorF(1, 1, 1, 0.56f * alpha);
    D2D1_COLOR_F blue = D2D1::ColorF(0.220f, 0.510f, 0.965f, alpha); // #3882F6
    D2D1_COLOR_F emerald = D2D1::ColorF(0.204f, 0.765f, 0.627f, alpha);
    D2D1_COLOR_F coral = D2D1::ColorF(1.000f, 0.482f, 0.447f, alpha);

    // 1. Editor / Detail Sub-View (1:1 MiniNotePanel.tsx:380-643)
    const NotchNoteItem* active = nullptr;
    if (st.editing_note_id >= 0) {
        for (const auto& n : st.notes) if (n.id == st.editing_note_id) { active = &n; break; }
    }
    if (active) {
        EditorRects er = compute_editor_rects(content_rect);
        winrt::com_ptr<ID2D1SolidColorBrush> circ_bg, blue_br, blue_tint, rose_br, bar_bg, bar_brd, active_fmt, white_br;
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.06f * alpha) : D2D1::ColorF(1, 1, 1, 0.12f * alpha), circ_bg.put());
        dc->CreateSolidColorBrush(blue, blue_br.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.510f, 0.965f, 0.20f * alpha), blue_tint.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(0.882f, 0.114f, 0.282f, alpha), rose_br.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), bar_bg.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), bar_brd.put());
        dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.20f * alpha), active_fmt.put());
        dc->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, alpha), white_br.put());

        // Top Bar: [<] Note ... [Pin] [Copy] [Trash2] [Done]
        if (circ_bg) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(er.btn_back.left + 14.0f, er.btn_back.top + 14.0f), 14.0f, 14.0f), circ_bg.get());
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, er.btn_back.left + 14.0f, er.btn_back.top + 14.0f, 14.0f, fg, 2.1f);
        draw_note_text(dc, dwrite, trw(L"Catatan", L"Note"), 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            D2D1::RectF(er.btn_back.left + 34.0f, er.btn_back.top, er.btn_back.right, er.btn_back.bottom), fg);

        auto draw_circ = [&](const D2D1_RECT_F& rc, ID2D1SolidColorBrush* fill, LucideIcon ic, D2D1_COLOR_F ic_col) {
            float cx = (rc.left + rc.right) * 0.5f, cy = (rc.top + rc.bottom) * 0.5f;
            if (fill) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 14.0f, 14.0f), fill);
            draw_lucide_icon(dc, ic, cx, cy, 13.0f, ic_col, 2.0f);
        };
        draw_circ(er.btn_pin, active->pinned ? blue_tint.get() : circ_bg.get(), LucideIcon::Pin, active->pinned ? blue : sub);
        bool show_copied = st.copied && GetTickCount64() < st.copied_until_ms;
        draw_circ(er.btn_copy, circ_bg.get(), show_copied ? LucideIcon::Check : LucideIcon::Copy, show_copied ? emerald : sub);
        bool armed = (st.armed_delete_id == active->id);
        draw_circ(er.btn_delete, armed ? rose_br.get() : circ_bg.get(), LucideIcon::Trash2, armed ? fg : coral);
        if (blue_br) dc->FillRoundedRectangle(D2D1::RoundedRect(er.btn_done, 14.0f, 14.0f), blue_br.get());
        draw_note_text(dc, dwrite, trw(L"Selesai", L"Done"), 11.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD, er.btn_done, D2D1::ColorF(1, 1, 1, alpha), DWRITE_TEXT_ALIGNMENT_CENTER);

        // Title + Metadata
        std::wstring title_w = active->title.empty() ? std::wstring(trw(L"Judul catatan...", L"Note title...")) : to_wide(active->title);
        if (st.focused_field == NotchNoteEditField::Title) title_w += L"|";
        draw_note_text(dc, dwrite, title_w, 15.0f, DWRITE_FONT_WEIGHT_BOLD, er.title_box, active->title.empty() ? dim : fg);

        std::wstring meta = std::wstring(trw(L"Diubah ", L"Edited ")) + to_wide(active->time_label) + L" \u00B7 " + std::to_wstring(count_words(*active)) + trw(L" kata", L" words");
        draw_note_text(dc, dwrite, meta, 10.2f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(er.title_box.left, er.title_box.bottom, er.title_box.right, er.title_box.bottom + 14.0f), sub);

        // Body: Checklist or Multiline Text
        if (active->is_checklist) {
            float cy = er.body_box.top;
            for (size_t i = 0; i < active->checklist.size() && cy + 20.0f <= er.body_box.bottom + 2.0f; ++i) {
                const auto& chk = active->checklist[i];
                float cx = er.body_box.left + 9.0f;
                float my = cy + 10.0f;
                if (chk.checked && blue_br) {
                    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, my), 8.5f, 8.5f), blue_br.get());
                    draw_lucide_icon(dc, LucideIcon::Check, cx, my, 10.0f, D2D1::ColorF(1, 1, 1, alpha), 2.8f);
                } else if (bar_brd) {
                    dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, my), 8.5f, 8.5f), bar_brd.get(), 1.5f);
                }
                std::wstring item_w = to_wide(chk.text);
                if (st.focused_field == NotchNoteEditField::Body && st.focused_check_idx == static_cast<int>(i)) {
                    item_w += L"|";
                }
                draw_note_text(dc, dwrite, item_w.empty() ? std::wstring(trw(L"Item ceklis...", L"Checklist item...")) : item_w, 12.8f, DWRITE_FONT_WEIGHT_MEDIUM,
                    D2D1::RectF(er.body_box.left + 26.0f, cy, er.body_box.right, cy + 20.0f),
                    (chk.checked || item_w.empty()) ? dim : fg);
                cy += 23.0f;
            }
        } else {
            std::wstring body_w = active->content.empty() ? std::wstring(trw(L"Tulis sesuatu...", L"Write something...")) : to_wide(active->content);
            if (st.focused_field == NotchNoteEditField::Body) body_w += L"|";
            draw_note_text(dc, dwrite, body_w, 12.8f, DWRITE_FONT_WEIGHT_NORMAL, er.body_box, active->content.empty() ? dim : fg, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        }

        // Bottom Formatting Group + 4 Color Dots + Autosaved Esc
        D2D1_RECT_F fmt_bar = D2D1::RectF(er.fmt_btns[0].left - 3.0f, er.fmt_btns[0].top - 2.0f, er.fmt_btns[3].right + 3.0f, er.fmt_btns[0].bottom + 2.0f);
        if (bar_bg && bar_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(fmt_bar, 9.0f, 9.0f), bar_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(fmt_bar, 9.0f, 9.0f), bar_brd.get(), 1.0f);
        }
        const LucideIcon ficons[4] = { LucideIcon::ListTodo, LucideIcon::List, LucideIcon::Bold, LucideIcon::Link2 };
        for (int i = 0; i < 4; ++i) {
            bool act = (i == 0 && active->is_checklist);
            if (act && active_fmt) dc->FillRoundedRectangle(D2D1::RoundedRect(er.fmt_btns[i], 7.0f, 7.0f), active_fmt.get());
            draw_lucide_icon(dc, ficons[i], (er.fmt_btns[i].left + er.fmt_btns[i].right) * 0.5f,
                (er.fmt_btns[i].top + er.fmt_btns[i].bottom) * 0.5f, 13.5f, act ? fg : sub, 2.0f);
        }
        for (int i = 0; i < 4; ++i) {
            float dcx = (er.color_dots[i].left + er.color_dots[i].right) * 0.5f;
            float dcy = (er.color_dots[i].top + er.color_dots[i].bottom) * 0.5f;
            winrt::com_ptr<ID2D1SolidColorBrush> cbr;
            dc->CreateSolidColorBrush(note_color(i, alpha), cbr.put());
            if (active->color_idx == i && white_br) {
                dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(dcx, dcy), 10.5f, 10.5f), white_br.get(), 1.6f);
            }
            if (cbr) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(dcx, dcy), 8.0f, 8.0f), cbr.get());
        }

        // Right status: Check Autosaved [Esc]
        D2D1_RECT_F esc_rc = D2D1::RectF(er.btn_done.right - 28.0f, fmt_bar.top + 4.0f, er.btn_done.right, fmt_bar.bottom - 4.0f);
        if (bar_bg && bar_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(esc_rc, 5.0f, 5.0f), bar_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(esc_rc, 5.0f, 5.0f), bar_brd.get(), 1.0f);
        }
        draw_note_text(dc, dwrite, L"Esc", 9.5f, DWRITE_FONT_WEIGHT_NORMAL, esc_rc, sub, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_note_text(dc, dwrite, trw(L"Tersimpan", L"Autosaved"), 10.8f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(esc_rc.left - 66.0f, fmt_bar.top, esc_rc.left - 6.0f, fmt_bar.bottom), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
        draw_lucide_icon(dc, LucideIcon::Check, esc_rc.left - 68.0f, (fmt_bar.top + fmt_bar.bottom) * 0.5f, 12.0f, emerald, 2.4f);
        return;
    }

    // 2. Horizontal Swipe Cards View (1:1 MiniNotePanel.tsx:645-881)
    CardsRects cr = compute_cards_rects(content_rect);
    winrt::com_ptr<ID2D1SolidColorBrush> bar_bg, bar_brd, card_bg, card_brd, pin_brd, blue_br, blue_tint, act_btn_bg, rose_br, dark_circ;
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.05f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), bar_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), bar_brd.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.045f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.34f * alpha), card_bg.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.12f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), card_brd.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.510f, 0.965f, 0.78f * alpha), pin_brd.put());
    dc->CreateSolidColorBrush(blue, blue_br.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.220f, 0.510f, 0.965f, 0.20f * alpha), blue_tint.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(1, 1, 1, 0.14f * alpha), act_btn_bg.put());
    dc->CreateSolidColorBrush(D2D1::ColorF(0.882f, 0.114f, 0.282f, alpha), rose_br.put());
    dc->CreateSolidColorBrush(is_light ? D2D1::ColorF(0, 0, 0, 0.08f * alpha) : D2D1::ColorF(0.06f, 0.07f, 0.10f, 0.55f * alpha), dark_circ.put());

    int pinned_cnt = 0;
    for (const auto& n : st.notes) if (n.pinned) ++pinned_cnt;
    std::wstring cnt_lbl = std::to_wstring(st.notes.size()) + (is_id_ui() ? L" catatan" : (st.notes.size() == 1 ? L" note" : L" notes"));
    draw_note_text(dc, dwrite, cnt_lbl, 12.2f, DWRITE_FONT_WEIGHT_BOLD,
        D2D1::RectF(cr.row_clip.left, cr.search_box.top, cr.row_clip.left + 74.0f, cr.search_box.bottom), fg);
    if (pinned_cnt > 0) {
        float pin_x = cr.row_clip.left + (is_id_ui() ? 68.0f : 58.0f);
        draw_note_text(dc, dwrite, L"\u00B7 " + std::to_wstring(pinned_cnt) + trw(L" disemat", L" pinned"), 11.0f, DWRITE_FONT_WEIGHT_NORMAL,
            D2D1::RectF(pin_x, cr.search_box.top, cr.search_box.left - 8.0f, cr.search_box.bottom), sub);
    }

    // Toolbar Navigation Chevrons (< >) next to Search when overflowed (1:1 MiniNotePanel.tsx:663-686)
    auto list = filtered_sorted_notes(st);
    const float card_w = 196.0f;
    const float card_h = std::min(130.0f, cr.row_clip.bottom - cr.row_clip.top - 2.0f);
    const float gap = 10.0f;
    float total_w = static_cast<float>(list.size()) * (card_w + gap) - gap;
    float visible_w = cr.row_clip.right - cr.row_clip.left;
    bool can_left = st.scroll_x > 6.0f;
    bool can_right = (st.scroll_x + visible_w) < (total_w - 6.0f);
    if (can_left || can_right) {
        if (bar_bg && bar_brd) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(cr.toolbar_prev, 8.0f, 8.0f), bar_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(cr.toolbar_prev, 8.0f, 8.0f), bar_brd.get(), 1.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(cr.toolbar_next, 8.0f, 8.0f), bar_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(cr.toolbar_next, 8.0f, 8.0f), bar_brd.get(), 1.0f);
        }
        D2D1_COLOR_F dis_ic = D2D1::ColorF(1, 1, 1, 0.20f * alpha);
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, (cr.toolbar_prev.left + cr.toolbar_prev.right) * 0.5f,
            (cr.toolbar_prev.top + cr.toolbar_prev.bottom) * 0.5f, 13.0f,
            can_left ? (inter.hovered == NotchNotesHitZone::ToolbarScrollLeftBtn ? fg : sub) : dis_ic, 2.0f);
        draw_lucide_icon(dc, LucideIcon::ChevronRight, (cr.toolbar_next.left + cr.toolbar_next.right) * 0.5f,
            (cr.toolbar_next.top + cr.toolbar_next.bottom) * 0.5f, 13.0f,
            can_right ? (inter.hovered == NotchNotesHitZone::ToolbarScrollRightBtn ? fg : sub) : dis_ic, 2.0f);
    }

    // Search Box + [+ New] Button
    if (bar_bg && bar_brd) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(cr.search_box, 9.0f, 9.0f), bar_bg.get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(cr.search_box, 9.0f, 9.0f),
            st.focused_field == NotchNoteEditField::Search ? pin_brd.get() : bar_brd.get(), 1.0f);
    }
    draw_lucide_icon(dc, LucideIcon::Search, cr.search_box.left + 13.0f, (cr.search_box.top + cr.search_box.bottom) * 0.5f, 12.0f, sub, 2.0f);
    std::wstring sq = st.search_query.empty() ? std::wstring(trw(L"Cari catatan...", L"Search notes...")) : to_wide(st.search_query);
    if (st.focused_field == NotchNoteEditField::Search) sq = to_wide(st.search_query) + L"|";
    draw_note_text(dc, dwrite, sq, 11.0f, DWRITE_FONT_WEIGHT_NORMAL,
        D2D1::RectF(cr.search_box.left + 25.0f, cr.search_box.top, cr.search_box.right - 22.0f, cr.search_box.bottom),
        st.search_query.empty() && st.focused_field != NotchNoteEditField::Search ? dim : fg);
    if (!st.search_query.empty()) {
        draw_lucide_icon(dc, LucideIcon::X, cr.search_box.right - 11.0f, (cr.search_box.top + cr.search_box.bottom) * 0.5f, 11.0f, sub, 2.0f);
    }

    if (blue_br) dc->FillRoundedRectangle(D2D1::RoundedRect(cr.btn_new, 9.0f, 9.0f), blue_br.get());
    draw_lucide_icon(dc, LucideIcon::Plus, cr.btn_new.left + 15.0f, (cr.btn_new.top + cr.btn_new.bottom) * 0.5f, 12.5f, D2D1::ColorF(1, 1, 1, alpha), 2.4f);
    draw_note_text(dc, dwrite, trw(L"Baru", L"New"), 11.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD,
        D2D1::RectF(cr.btn_new.left + 25.0f, cr.btn_new.top, cr.btn_new.right - 6.0f, cr.btn_new.bottom), D2D1::ColorF(1, 1, 1, alpha));

    // Horizontal Note Cards Row
    dc->PushAxisAlignedClip(cr.row_clip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    if (list.empty()) {
        D2D1_RECT_F emp = D2D1::RectF(cr.row_clip.left, cr.row_clip.top, cr.row_clip.right, cr.row_clip.top + card_h);
        if (card_brd) dc->DrawRoundedRectangle(D2D1::RoundedRect(emp, 16.0f, 16.0f), card_brd.get(), 1.0f);
        draw_note_text(dc, dwrite, st.search_query.empty() ? trw(L"Belum ada catatan. Klik + Baru untuk mulai.", L"No notes yet. Click + New to start.") : trw(L"Catatan tidak ditemukan", L"No matching notes found"),
            12.0f, DWRITE_FONT_WEIGHT_MEDIUM, emp, sub, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else {
        float x = cr.row_clip.left - st.scroll_x;
        float y = cr.row_clip.top;
        for (const auto* n : list) {
            D2D1_RECT_F c = D2D1::RectF(x, y, x + card_w, y + card_h);
            bool hov = (inter.hovered_id == n->id && (inter.hovered == NotchNotesHitZone::CardBody ||
                        inter.hovered == NotchNotesHitZone::CardPinBtn || inter.hovered == NotchNotesHitZone::CardDeleteBtn));
            if (card_bg) dc->FillRoundedRectangle(D2D1::RoundedRect(c, 16.0f, 16.0f), card_bg.get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(c, 16.0f, 16.0f), n->pinned ? pin_brd.get() : card_brd.get(), 1.0f);

            // Header: Color Dot + Pin | Timestamp or Hover Actions
            winrt::com_ptr<ID2D1SolidColorBrush> dbr;
            dc->CreateSolidColorBrush(note_color(n->color_idx, alpha), dbr.put());
            if (dbr) dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(c.left + 15.0f, c.top + 17.0f), 4.8f, 4.8f), dbr.get());
            if (n->pinned) {
                draw_lucide_icon(dc, LucideIcon::Pin, c.left + 29.0f, c.top + 17.0f, 11.0f, sub, 2.0f);
            }
            if (hov) {
                D2D1_RECT_F del_rc = D2D1::RectF(c.right - 30.0f, c.top + 7.0f, c.right - 8.0f, c.top + 29.0f);
                D2D1_RECT_F pin_rc = D2D1::RectF(del_rc.left - 26.0f, c.top + 7.0f, del_rc.left - 4.0f, c.top + 29.0f);
                bool armed = (st.armed_delete_id == n->id);
                dc->FillRoundedRectangle(D2D1::RoundedRect(pin_rc, 6.0f, 6.0f), n->pinned ? blue_tint.get() : act_btn_bg.get());
                draw_lucide_icon(dc, LucideIcon::Pin, (pin_rc.left + pin_rc.right) * 0.5f, (pin_rc.top + pin_rc.bottom) * 0.5f, 11.0f, n->pinned ? blue : fg, 2.0f);
                dc->FillRoundedRectangle(D2D1::RoundedRect(del_rc, 6.0f, 6.0f), armed ? rose_br.get() : act_btn_bg.get());
                draw_lucide_icon(dc, LucideIcon::Trash2, (del_rc.left + del_rc.right) * 0.5f, (del_rc.top + del_rc.bottom) * 0.5f, 11.0f, armed ? fg : coral, 2.0f);
            } else {
                draw_note_text(dc, dwrite, to_wide(n->time_label), 10.0f, DWRITE_FONT_WEIGHT_NORMAL,
                    D2D1::RectF(c.left + 44.0f, c.top + 8.0f, c.right - 11.0f, c.top + 26.0f), sub, DWRITE_TEXT_ALIGNMENT_TRAILING);
            }

            // Title + 3-line preview
            std::wstring tw = n->title.empty() ? std::wstring(trw(L"Tanpa Judul", L"Untitled Note")) : to_wide(n->title);
            draw_note_text(dc, dwrite, tw, 12.8f, DWRITE_FONT_WEIGHT_BOLD,
                D2D1::RectF(c.left + 11.0f, c.top + 31.0f, c.right - 11.0f, c.top + 49.0f), fg);
            std::wstring pw = to_wide(preview_text(*n));
            if (pw.empty()) pw = trw(L"Tulis sesuatu...", L"Write something...");
            draw_note_text(dc, dwrite, pw, 11.2f, DWRITE_FONT_WEIGHT_NORMAL,
                D2D1::RectF(c.left + 11.0f, c.top + 52.0f, c.right - 11.0f, c.bottom - 10.0f), sub, DWRITE_TEXT_ALIGNMENT_LEADING, true);
            x += card_w + gap;
        }
    }
    dc->PopAxisAlignedClip();

    // Floating scroll chevrons
    if (can_left && dark_circ && card_brd) {
        float cx = (cr.scroll_left.left + cr.scroll_left.right) * 0.5f;
        float cy = (cr.scroll_left.top + cr.scroll_left.bottom) * 0.5f;
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 14.0f, 14.0f), dark_circ.get());
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 14.0f, 14.0f), card_brd.get(), 1.0f);
        draw_lucide_icon(dc, LucideIcon::ChevronLeft, cx, cy, 14.0f, fg, 2.2f);
    }
    if (can_right && dark_circ && card_brd) {
        float cx = (cr.scroll_right.left + cr.scroll_right.right) * 0.5f;
        float cy = (cr.scroll_right.top + cr.scroll_right.bottom) * 0.5f;
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 14.0f, 14.0f), dark_circ.get());
        dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 14.0f, 14.0f), card_brd.get(), 1.0f);
        draw_lucide_icon(dc, LucideIcon::ChevronRight, cx, cy, 14.0f, fg, 2.2f);
    }
}

NotchNotesHitResult hit_test_notch_notes_panel(
    const D2D1_RECT_F& content_rect,
    const NotchNotesState& st,
    float x_dip,
    float y_dip
) {
    const NotchNoteItem* active = nullptr;
    if (st.editing_note_id >= 0) {
        for (const auto& n : st.notes) if (n.id == st.editing_note_id) { active = &n; break; }
    }
    if (active) {
        EditorRects er = compute_editor_rects(content_rect);
        if (pt_in_rect(er.btn_back, x_dip, y_dip)) return { NotchNotesHitZone::EditorBackBtn, active->id };
        if (pt_in_rect(er.btn_pin, x_dip, y_dip)) return { NotchNotesHitZone::EditorPinBtn, active->id };
        if (pt_in_rect(er.btn_copy, x_dip, y_dip)) return { NotchNotesHitZone::EditorCopyBtn, active->id };
        if (pt_in_rect(er.btn_delete, x_dip, y_dip)) return { NotchNotesHitZone::EditorDeleteBtn, active->id };
        if (pt_in_rect(er.btn_done, x_dip, y_dip)) return { NotchNotesHitZone::EditorDoneBtn, active->id };
        if (pt_in_rect(er.title_box, x_dip, y_dip)) return { NotchNotesHitZone::EditorTitleBox, active->id };
        if (pt_in_rect(er.body_box, x_dip, y_dip)) {
            if (active->is_checklist) {
                float cy = er.body_box.top;
                for (size_t i = 0; i < active->checklist.size(); ++i) {
                    if (y_dip >= cy && y_dip <= cy + 21.0f) {
                        if (x_dip <= er.body_box.left + 24.0f) {
                            return { NotchNotesHitZone::EditorChecklistToggleItem, static_cast<int>(i) };
                        }
                        return { NotchNotesHitZone::EditorChecklistFocusText, static_cast<int>(i) };
                    }
                    cy += 23.0f;
                }
            }
            return { NotchNotesHitZone::EditorBodyBox, active->id };
        }
        if (pt_in_rect(er.fmt_btns[0], x_dip, y_dip)) return { NotchNotesHitZone::FmtChecklistBtn, 0 };
        if (pt_in_rect(er.fmt_btns[1], x_dip, y_dip)) return { NotchNotesHitZone::FmtBulletBtn, 1 };
        if (pt_in_rect(er.fmt_btns[2], x_dip, y_dip)) return { NotchNotesHitZone::FmtBoldBtn, 2 };
        if (pt_in_rect(er.fmt_btns[3], x_dip, y_dip)) return { NotchNotesHitZone::FmtLinkBtn, 3 };
        for (int i = 0; i < 4; ++i) {
            if (pt_in_rect(er.color_dots[i], x_dip, y_dip)) return { NotchNotesHitZone::ColorDotBtn, i };
        }
        return {};
    }

    CardsRects cr = compute_cards_rects(content_rect);
    if (!st.search_query.empty() && pt_in_rect(cr.search_clear, x_dip, y_dip)) return { NotchNotesHitZone::SearchClearBtn, -1 };
    if (pt_in_rect(cr.search_box, x_dip, y_dip)) return { NotchNotesHitZone::SearchBox, -1 };
    if (pt_in_rect(cr.btn_new, x_dip, y_dip)) return { NotchNotesHitZone::NewNoteBtn, -1 };

    auto list = filtered_sorted_notes(st);
    const float card_w = 196.0f;
    const float card_h = std::min(130.0f, cr.row_clip.bottom - cr.row_clip.top - 2.0f);
    const float gap = 10.0f;
    float total_w = static_cast<float>(list.size()) * (card_w + gap) - gap;
    float visible_w = cr.row_clip.right - cr.row_clip.left;
    bool can_left = st.scroll_x > 6.0f;
    bool can_right = (st.scroll_x + visible_w) < (total_w - 6.0f);
    if ((can_left || can_right) && can_left && pt_in_rect(cr.toolbar_prev, x_dip, y_dip)) return { NotchNotesHitZone::ToolbarScrollLeftBtn, -1 };
    if ((can_left || can_right) && can_right && pt_in_rect(cr.toolbar_next, x_dip, y_dip)) return { NotchNotesHitZone::ToolbarScrollRightBtn, -1 };
    if (can_left && pt_in_rect(cr.scroll_left, x_dip, y_dip)) return { NotchNotesHitZone::ScrollLeftBtn, -1 };
    if (can_right && pt_in_rect(cr.scroll_right, x_dip, y_dip)) return { NotchNotesHitZone::ScrollRightBtn, -1 };

    if (pt_in_rect(cr.row_clip, x_dip, y_dip)) {
        float x = cr.row_clip.left - st.scroll_x;
        float y = cr.row_clip.top;
        for (const auto* n : list) {
            D2D1_RECT_F c = D2D1::RectF(x, y, x + card_w, y + card_h);
            if (pt_in_rect(c, x_dip, y_dip)) {
                D2D1_RECT_F del_rc = D2D1::RectF(c.right - 30.0f, c.top + 7.0f, c.right - 8.0f, c.top + 29.0f);
                D2D1_RECT_F pin_rc = D2D1::RectF(del_rc.left - 26.0f, c.top + 7.0f, del_rc.left - 4.0f, c.top + 29.0f);
                if (pt_in_rect(del_rc, x_dip, y_dip)) return { NotchNotesHitZone::CardDeleteBtn, n->id };
                if (pt_in_rect(pin_rc, x_dip, y_dip)) return { NotchNotesHitZone::CardPinBtn, n->id };
                return { NotchNotesHitZone::CardBody, n->id };
            }
            x += card_w + gap;
        }
    }
    return {};
}

} // namespace gili
